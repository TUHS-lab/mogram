// This file is part of Mogram, https://github.com/TUHS-lab/mogram
// (c) 2026 @tuhss (https://t.me/tuhss). GPLv3 with the attribution term
// of MOGRAM_NOTICE.md (section 7(b)): keep this notice when copying.
#include "mogram/music/mogram_lyrics.h"

#include "base/timer.h"
#include "core/application.h"
#include "data/data_document.h"
#include "core/file_location.h"
#include "data/data_document_media.h"
#include "data/data_file_origin.h"
#include "main/main_account.h"
#include "main/main_session.h"
#include "media/player/media_player_instance.h"
#include "media/streaming/media_streaming_loader.h"
#include "mogram/asr/mogram_asr.h"
#include "mogram/music/mogram_lyrics_alignment.h"
#include "mogram/music/mogram_soundcloud.h"
#include "mogram/settings/mogram_settings.h"

#include <crl/crl.h>

#include <QtCore/QBuffer>
#include <QtCore/QCoreApplication>
#include <QtCore/QCryptographicHash>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QSaveFile>
#include <QtCore/QStandardPaths>
#include <QtCore/QJsonObject>
#include <QtNetwork/QNetworkAccessManager>
#include <QtNetwork/QNetworkReply>

#include <cstring>
#include <map>
#include <tuple>

namespace Mogram::Music {
namespace {

constexpr auto kSong = AudioMsgId::Type::Song;
constexpr auto kMaxAudioBytes = int64(64 * 1024 * 1024);
constexpr auto kConcurrentAudioParts = 8;
constexpr auto kPartTimeout = crl::time(30000);
constexpr auto kMaxTranscriptBytes = 1024 * 1024;
constexpr auto kMaxDiskTranscripts = 96;
constexpr auto kMaxServerTranscriptBytes = 2 * 1024 * 1024;

[[nodiscard]] std::vector<Asr::TimedWord> ServerWords(const QByteArray &payload) {
	auto result = std::vector<Asr::TimedWord>();
	for (const auto &value : QJsonDocument::fromJson(payload).object().value(u"words"_q).toArray()) {
		const auto word = value.toObject();
		const auto start = word.value(u"startMs"_q).toInteger(-1);
		const auto end = word.value(u"endMs"_q).toInteger(-1);
		auto text = word.value(u"text"_q).toString().trimmed();
		if (!text.isEmpty() && start >= (result.empty() ? 0 : result.back().endMs)
			&& end > start && end <= Asr::kMaxRecordingDurationMs) {
			result.push_back({ start, end, std::move(text), word.value(u"join"_q).toBool() });
		}
	}
	return result;
}

[[nodiscard]] const char *SongLanguages(const QString &title, const QString &artist) {
	const auto clean = CleanTitle(title, artist);
	auto name = QStringView(clean);
	if (const auto bracket = name.indexOf(u'('); bracket > 0) {
		name = name.left(bracket);
	}
	if (const auto bracket = name.indexOf(u'['); bracket > 0) {
		name = name.left(bracket);
	}
	auto russian = false;
	auto ukrainian = false;
	auto cyrillic = false;
	for (const auto ch : name) {
		const auto lower = ch.toLower();
		russian |= QStringView(u"ыэъё").contains(lower);
		ukrainian |= QStringView(u"іїєґ").contains(lower);
		cyrillic |= ch.script() == QChar::Script_Cyrillic;
	}
	return (russian != ukrainian)
		? (russian ? "ru" : "uk")
		: (cyrillic ? "ru,uk" : nullptr);
}

// Язык по самому тексту песни надёжнее, чем по названию: латиница это
// английский, в кириллице решают буквы, которых нет в другом языке.
[[nodiscard]] const char *LyricsLanguages(
		const Lyrics &lyrics,
		const char *fallback) {
	auto latin = 0;
	auto cyrillic = 0;
	auto russian = 0;
	auto ukrainian = 0;
	for (const auto &line : lyrics.lines) {
		for (const auto ch : line.text) {
			if (!ch.isLetter()) {
				continue;
			}
			const auto lower = ch.toLower();
			if (ch.script() == QChar::Script_Latin) {
				++latin;
			} else if (ch.script() == QChar::Script_Cyrillic) {
				++cyrillic;
				russian += QStringView(u"ыэъё").contains(lower) ? 1 : 0;
				ukrainian += QStringView(u"іїєґ").contains(lower) ? 1 : 0;
			}
		}
	}
	if (latin + cyrillic < 40) {
		return fallback;
	} else if (latin > 4 * cyrillic) {
		return "en";
	} else if (cyrillic > 4 * latin) {
		return (ukrainian > 2 * russian + 2)
			? "uk"
			: (russian > 2 * ukrainian + 2)
			? "ru"
			: "ru,uk";
	}
	return fallback;
}

// Текст песни для подсказки распознаванию, без пометок вида [Припев].
[[nodiscard]] QString LyricsPlainText(const Lyrics &lyrics) {
	auto result = QString();
	for (const auto &line : lyrics.lines) {
		const auto label = QStringView(line.text).trimmed();
		if (label.isEmpty() || (label.startsWith(u'[') && label.endsWith(u']'))) {
			continue;
		}
		result.append(line.text).append(u'\n');
	}
	return result;
}

[[nodiscard]] Lyrics LyricsFromWords(const std::vector<Asr::TimedWord> &heard) {
	const auto words = CompensateAsrDelay(heard);
	auto result = Lyrics();
	for (const auto &word : words) {
		const auto startLine = [&] {
			if (result.lines.empty()) {
				return true;
			} else if (word.join) {
				return false;
			}
			const auto &line = result.lines.back();
			const auto gap = word.startMs - line.words.back().endMs;
			const auto phraseEnd = QStringView(u".?!…;:").contains(line.text.back());
			return gap >= 550
				|| phraseEnd
				|| line.words.size() >= 9
				|| line.text.size() + 1 + word.text.size() > 48
				|| (line.words.size() >= 3 && (gap >= 280 || line.text.back() == u','));
		}();
		if (startLine) {
			result.lines.push_back({ word.startMs });
		}
		auto &line = result.lines.back();
		if (!line.text.isEmpty() && !word.join) {
			line.text.append(u' ');
		}
		const auto from = int(line.text.size());
		line.text += word.text;
		line.words.push_back({ word.startMs, word.endMs, from, int(line.text.size()) });
	}
	result.found = result.synced = !result.lines.empty();
	return result;
}

[[nodiscard]] bool SameAudio(const AudioMsgId &a, const AudioMsgId &b) {
	return a.audio() == b.audio() && a.contextId() == b.contextId();
}

using AlignmentKey = std::vector<std::tuple<QString, QString, QString>>;

[[nodiscard]] AlignmentKey SourceText(const Lyrics &source) {
	auto result = AlignmentKey();
	result.reserve(source.lines.size());
	for (const auto &line : source.lines) {
		result.emplace_back(line.text, line.translation, line.romanization);
	}
	return result;
}

struct Alignment {
	std::optional<Lyrics> result;
	std::vector<Fn<void(Lyrics)>> waiting;
};

struct Transcript {
	const std::vector<Asr::TimedWord> words;
	Lyrics generated;
	std::map<AlignmentKey, Alignment> aligned;
};

using TranscriptPtr = std::shared_ptr<Transcript>;

[[nodiscard]] QString TranscriptKey(
		uint64 accountId,
		const QString &trackId,
		int durationMs,
		const char *languages) {
	const auto key = QJsonDocument(QJsonArray{
		QString::number(accountId),
		trackId,
		durationMs,
		QString::fromLatin1(languages),
	}).toJson(QJsonDocument::Compact);
	return QString::fromLatin1(
		QCryptographicHash::hash(key, QCryptographicHash::Sha256).toHex());
}

[[nodiscard]] QString TranscriptPath(const QString &key) {
	const auto base = QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
	return base.isEmpty()
		? QString()
		: base + u"/mogram_music/asr_lyrics_v1/"_q + key + u".json"_q;
}

crl::queue &TranscriptDiskQueue() {
	static const auto result = new crl::queue();
	return *result;
}

[[nodiscard]] TranscriptPtr ReadTranscript(const QString &path) {
	const auto info = QFileInfo(path);
	auto file = QFile(path);
	if (!info.isFile() || info.isSymLink()
		|| !file.open(QIODevice::ReadOnly) || file.size() > kMaxTranscriptBytes) {
		return {};
	}
	const auto bytes = file.read(kMaxTranscriptBytes + 1);
	if (bytes.size() > kMaxTranscriptBytes) {
		return {};
	}
	const auto rows = QJsonDocument::fromJson(bytes).array();
	if (rows.isEmpty()) {
		return {};
	}
	auto words = std::vector<Asr::TimedWord>();
	words.reserve(rows.size());
	auto previousEnd = qint64(0);
	for (const auto &row : rows) {
		const auto fields = row.toArray();
		if (fields.size() != 4 || !fields.at(3).isBool()) {
			return {};
		}
		const auto start = fields.at(0).toInteger(-1);
		const auto end = fields.at(1).toInteger(-1);
		auto text = fields.at(2).toString();
		if (start < previousEnd || end <= start || end > Asr::kMaxRecordingDurationMs
			|| text.trimmed().isEmpty()) {
			return {};
		}
		words.push_back({ start, end, std::move(text), fields.at(3).toBool() });
		previousEnd = end;
	}
	return std::make_shared<Transcript>(std::move(words));
}

void SaveTranscript(const QString &path, TranscriptPtr transcript) {
	if (path.isEmpty()) {
		return;
	}
	TranscriptDiskQueue().async([path, transcript = std::move(transcript)] {
		auto rows = QJsonArray();
		for (const auto &word : transcript->words) {
			rows.push_back(QJsonArray{ word.startMs, word.endMs, word.text, word.join });
		}
		const auto bytes = QJsonDocument(rows).toJson(QJsonDocument::Compact);
		if (bytes.size() > kMaxTranscriptBytes) {
			return;
		}
		const auto directory = QFileInfo(path).absoluteDir();
		if (!directory.mkpath(u"."_q)) {
			return;
		}
		auto file = QSaveFile(path);
		if (!file.open(QIODevice::WriteOnly)
			|| !file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner)
			|| file.write(bytes) != bytes.size()
			|| !file.commit()) {
			return;
		}
		const auto entries = directory.entryInfoList(
			{ u"*.json"_q }, QDir::Files | QDir::NoSymLinks, QDir::Time);
		for (auto i = kMaxDiskTranscripts; i < entries.size(); ++i) {
			QFile::remove(entries[i].absoluteFilePath());
		}
	});
}

std::map<QString, TranscriptPtr> &TranscriptCache() {
	static auto cache = std::map<QString, TranscriptPtr>();
	return cache;
}

void SyncPlainLyrics(
		TranscriptPtr transcript,
		AlignmentKey key,
		Lyrics source,
		const Fn<void(LyricsSyncProgress)> &progress,
		Fn<void(Lyrics)> done) {
	const auto entry = &transcript->aligned[std::move(key)];
	if (entry->result) {
		done(*entry->result);
		return;
	}
	const auto start = entry->waiting.empty();
	entry->waiting.push_back(std::move(done));
	if (start) {
		crl::async([transcript = std::move(transcript), entry,
				source = std::move(source)]() mutable {
			auto aligned = AlignLyrics(std::move(source), transcript->words);
			crl::on_main([transcript = std::move(transcript), entry,
					aligned = std::move(aligned)]() mutable {
				(void)transcript; // Keeps the map entry alive.
				entry->result = aligned.synced ? std::move(aligned) : Lyrics();
				const auto waiting = std::exchange(entry->waiting, {});
				for (const auto &done : waiting) {
					done(*entry->result);
				}
			});
		});
	}
	progress({ LyricsSyncStage::Aligning });
}

class Recognition;
std::unique_ptr<Recognition> &Active();

class Recognition final : public base::has_weak_ptr {
public:
	Recognition(
		QString key,
		const AudioMsgId &audio,
		const char *languages,
		QString lyrics,
		bool publicTrack,
		Fn<void(TranscriptPtr)> done,
		Fn<void(LyricsSyncProgress)> progress)
	: _key(std::move(key))
	, _path(TranscriptPath(_key))
	, _audio(audio)
	, _languages(languages)
	, _lyrics(std::move(lyrics))
	, _publicTrack(publicTrack)
	, _timeout([this] { finish({}); }) {
		_waiting.push_back({ std::move(done), std::move(progress) });
	}

	~Recognition() {
		if (_reply) {
			QObject::disconnect(_replyFinished);
			_reply->abort();
			_reply->deleteLater();
		}
	}

	[[nodiscard]] bool matches(const AudioMsgId &audio) const {
		return SameAudio(_audio, audio);
	}

	[[nodiscard]] bool matches(const AudioMsgId &audio, const QString &key) const {
		return _key == key && matches(audio);
	}

	void join(Fn<void(TranscriptPtr)> done, Fn<void(LyricsSyncProgress)> progress) {
		_waiting.push_back({ std::move(done), progress });
		if (_progress.stage != LyricsSyncStage::Idle) {
			progress(_progress);
		}
	}

	void start() {
		const auto document = _audio.audio();
		document->session().account().sessionChanges(
		) | rpl::on_next([this] { finish({}); }, _lifetime);
		Media::Player::instance()->trackChanged(
		) | rpl::on_next([this](AudioMsgId::Type type) {
			if (type == kSong && !matches(Media::Player::instance()->current(kSong))) {
				finish({});
			}
		}, _lifetime);

		if (_path.isEmpty()) {
			startAudio();
			return;
		}
		const auto loaded = crl::guard(this, [this](TranscriptPtr transcript) {
			if (transcript) {
				finish(std::move(transcript));
			} else {
				startAudio();
			}
		});
		TranscriptDiskQueue().async([path = _path, loaded] {
			crl::on_main([loaded, transcript = ReadTranscript(path)]() mutable {
				loaded(std::move(transcript));
			});
		});
	}

private:
	void setProgress(LyricsSyncProgress progress) {
		_progress = progress;
		const auto weak = base::make_weak(this);
		const auto count = _waiting.size();
		for (auto i = size_t(0); i != count; ++i) {
			const auto callback = _waiting[i].progress;
			callback(progress);
			if (!weak.get()) {
				return;
			}
		}
	}

	void startAudio() {
		const auto weak = base::make_weak(this);
		setProgress({ LyricsSyncStage::Preparing });
		if (!weak.get()) {
			return;
		}
		const auto document = _audio.audio();

		if (const auto media = document->activeMediaView()) {
			auto bytes = media->bytes();
			if (!bytes.isEmpty() && !bytes.startsWith("partial:")) {
				transcribe(std::move(bytes), {});
				return;
			}
		}
		const auto &location = document->location(true);
		if (!location.isEmpty() && !location.inMediaCache()) {
			transcribe({}, location);
			return;
		}
		_loader = document->createStreamingLoader(_audio.contextId(), true);
		if (!_loader || _loader->size() <= 0 || _loader->size() > kMaxAudioBytes) {
			finish({});
			return;
		}
		_bytes = QByteArray(_loader->size(), Qt::Uninitialized);
		_partsInFlight.reserve(kConcurrentAudioParts);
		_loader->parts() | rpl::on_next([this](Media::Streaming::LoadedPart part) {
			if (_partsInFlight.empty()) {
				return;
			}
			const auto size = int64(_bytes.size());
			if (!_partsInFlight.remove(part.offset)
				|| part.bytes.size() != std::min(
					Media::Streaming::Loader::kPartSize, size - part.offset)) {
				_partsInFlight.clear();
				_timeout.cancel();
				crl::on_main(this, [this] { finish({}); });
				return;
			}
			std::memcpy(_bytes.data() + part.offset, part.bytes.constData(), part.bytes.size());
			if (_nextOffset < size || !_partsInFlight.empty()) {
				loadMore();
			} else {
				_timeout.cancel();
				// Отпускаем загрузчик после выхода из его обработчика части.
				crl::on_main(this, [this] {
					_loader.reset();
					transcribe(std::move(_bytes), {});
				});
			}
		}, _lifetime);
		loadMore();
	}

public:
	void finish(TranscriptPtr result) {
		if (result) {
			auto &cache = TranscriptCache();
			if (cache.size() >= 64) {
				cache.erase(cache.begin());
			}
			cache[_key] = result;
		}
		auto waiting = std::move(_waiting);
		Active().reset();
		crl::on_main([waiting = std::move(waiting), result = std::move(result)] {
			for (const auto &listener : waiting) {
				listener.done(result);
			}
		});
	}

private:
	void loadMore() {
		_timeout.callOnce(kPartTimeout);
		while (_nextOffset < _bytes.size() && _partsInFlight.size() < kConcurrentAudioParts) {
			const auto offset = _nextOffset;
			_nextOffset += Media::Streaming::Loader::kPartSize;
			_partsInFlight.insert(offset);
			_loader->load(offset);
		}
	}

	void transcribe(QByteArray bytes, Core::FileLocation location) {
		if (bytes.size() > kMaxAudioBytes || location.size > kMaxAudioBytes) {
			finish({});
			return;
		}
		// Mogram: сервера mokaGram нет, звук не уходит с устройства.
		constexpr auto kRemoteServer = false;
		if (!kRemoteServer || !_publicTrack) {
			Asr::Engine::Instance().transcribeSong(
				std::move(bytes), std::move(location), _languages, _lyrics, _guard.make_guard(),
				[this](float fraction) {
					setProgress({ LyricsSyncStage::Recognizing, fraction });
				},
				[this](std::vector<Asr::TimedWord> words) {
					if (words.empty()) {
						finish({});
						return;
					}
					auto transcript = std::make_shared<Transcript>(std::move(words));
					SaveTranscript(_path, transcript);
					finish(std::move(transcript));
			});
			return;
		}
		if (!bytes.isEmpty()) {
			auto buffer = std::make_shared<QBuffer>();
			buffer->setData(std::move(bytes));
			buffer->open(QIODevice::ReadOnly);
			_upload = std::move(buffer);
		} else {
			if (!location.accessEnable()) {
				finish({});
				return;
			}
			const auto name = location.name();
			_upload = std::shared_ptr<QFile>(new QFile(name), [location = std::move(location)](QFile *file) {
				delete file;
				location.accessDisable();
			});
			if (!_upload->open(QIODevice::ReadOnly)
				|| _upload->size() <= 0 || _upload->size() > kMaxAudioBytes) {
				finish({});
				return;
			}
		}
		auto hash = QCryptographicHash(QCryptographicHash::Sha256);
		if (!hash.addData(_upload.get()) || !_upload->seek(0)) {
			finish({});
			return;
		}
		const auto weak = base::make_weak(this);
		setProgress({ LyricsSyncStage::Recognizing });
		if (!weak.get()) {
			return;
		}
		auto request = serverRequest(u"https://api.mog.wtf/v1/lyrics/cache"_q);
		request.setRawHeader("X-Lyrics-SHA256", hash.result().toHex());
		request.setTransferTimeout(5000);
		watchReply(network()->get(request), true);
	}

	static QNetworkAccessManager *network() {
		static const auto manager = new QNetworkAccessManager(QCoreApplication::instance());
		return manager;
	}

	QNetworkRequest serverRequest(const QString &url) const {
		auto request = QNetworkRequest(QUrl(url));
		request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,
			QNetworkRequest::ManualRedirectPolicy);
		if (_languages) {
			request.setRawHeader("X-Lyrics-Languages", _languages);
		}
		return request;
	}

	void submitAudio() {
		auto request = serverRequest(u"https://api.mog.wtf/v1/lyrics/transcribe"_q);
		request.setHeader(QNetworkRequest::ContentTypeHeader, u"application/octet-stream"_q);
		request.setHeader(QNetworkRequest::ContentLengthHeader, _upload->size());
		request.setTransferTimeout(180000);
		const auto reply = network()->post(request, _upload.get());
		QObject::connect(reply, &QObject::destroyed, [upload = std::move(_upload)] {});
		watchReply(reply, false);
	}

	void watchReply(QNetworkReply *reply, bool cacheLookup) {
		_reply = reply;
		reply->setReadBufferSize(kMaxServerTranscriptBytes + 1);
		QObject::connect(reply, &QNetworkReply::downloadProgress, reply, [reply](qint64 bytes, qint64 total) {
			if (bytes > kMaxServerTranscriptBytes || total > kMaxServerTranscriptBytes) {
				reply->abort();
			}
		});
		_replyFinished = QObject::connect(reply, &QNetworkReply::finished, reply, [this, reply, cacheLookup] {
			_reply = nullptr;
			reply->deleteLater();
			const auto status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
			if (cacheLookup && status == 404) {
				submitAudio();
				return;
			}
			auto words = (reply->error() == QNetworkReply::NoError && status == 200)
				? ServerWords(reply->read(kMaxServerTranscriptBytes))
				: std::vector<Asr::TimedWord>();
			if (words.empty()) {
				finish({});
				return;
			}
			auto transcript = std::make_shared<Transcript>(std::move(words));
			SaveTranscript(_path, transcript);
			finish(std::move(transcript));
		});
	}

	const QString _key;
	const QString _path;
	const AudioMsgId _audio;
	const char *const _languages;
	const QString _lyrics; // известный текст песни: подсказка распознаванию
	const bool _publicTrack;
	struct Listener {
		Fn<void(TranscriptPtr)> done;
		Fn<void(LyricsSyncProgress)> progress;
	};
	std::vector<Listener> _waiting;
	LyricsSyncProgress _progress;
	QByteArray _bytes;
	base::flat_set<int64> _partsInFlight;
	int64 _nextOffset = 0;
	std::unique_ptr<Media::Streaming::Loader> _loader;
	base::Timer _timeout;
	base::binary_guard _guard;
	std::shared_ptr<QIODevice> _upload;
	QNetworkReply *_reply = nullptr;
	QMetaObject::Connection _replyFinished;
	rpl::lifetime _lifetime;
};

std::unique_ptr<Recognition> &Active() {
	static auto active = std::unique_ptr<Recognition>();
	return active;
}

} // namespace

void FetchPlaybackLyrics(
		const Track &track,
		Fn<void(Lyrics)> done,
		bool syncPlain,
		Fn<void(LyricsSyncProgress)> progress) {
	const auto audio = Media::Player::instance()->current(kSong);
	const auto provider = Settings::Int(u"lyrics.provider"_q);
	const auto session = audio.audio()
		? base::make_weak(&audio.audio()->session())
		: base::weak_ptr<Main::Session>();
	const auto current = [=] {
		return !Core::Quitting()
			&& session.get()
			&& provider == Settings::Int(u"lyrics.provider"_q)
			&& SameAudio(audio, Media::Player::instance()->current(kSong));
	};
	FetchLyrics(track.id, track.title, track.artist, track.durationMs,
		[id = track.id, duration = track.durationMs, audio, current, syncPlain,
		 publicTrack = !track.videoId.isEmpty() || track.id.toULongLong() != 0,
		 languages = SongLanguages(track.title, track.artist),
		 done = std::move(done), progress = std::move(progress)](Lyrics source) {
			if (!current()) {
				return;
			}
			if (source.synced || (source.found && !syncPlain)
				|| duration > Asr::kMaxRecordingDurationMs) {
				done(std::move(source));
				return;
			}
			// С известным текстом язык берём из текста, а сам текст
			// подсказывает распознаванию слова песни.
			const auto languagesUsed = source.found
				? LyricsLanguages(source, languages)
				: languages;
			const auto lyricsHint = source.found
				? LyricsPlainText(source)
				: QString();
			const auto key = TranscriptKey(
				audio.audio()->session().uniqueId(), id, duration, languagesUsed)
				+ (lyricsHint.isEmpty() ? QString() : u"|hint"_q);
			const auto &cache = TranscriptCache();
			const auto i = cache.find(key);
			const auto cached = (i != cache.end()) ? i->second : nullptr;
			auto alignmentKey = AlignmentKey();
			if (source.found) {
				alignmentKey = SourceText(source);
				if (cached) {
					const auto entry = cached->aligned.find(alignmentKey);
					if (entry != cached->aligned.end() && entry->second.result) {
						const auto &result = *entry->second.result;
						done(result.synced ? result : std::move(source));
						return;
					}
				}
				done(source);
				if (!current()) {
					return;
				}
			}
			const auto report = [current, progress](LyricsSyncProgress value) {
				if (progress && current()) {
					progress(value);
				}
			};
			auto complete = [done, current, report](std::optional<Lyrics> lyrics) {
				if (!current()) {
					return;
				}
				report({});
				if (lyrics && current()) {
					done(std::move(*lyrics));
				}
			};
			auto useTranscript = [current, report, complete = std::move(complete),
					alignmentKey = std::move(alignmentKey), source = std::move(source)](
					TranscriptPtr transcript) mutable {
				if (!current()) {
					return;
				}
				if (source.found) {
					if (transcript) {
						SyncPlainLyrics(
							std::move(transcript), std::move(alignmentKey), std::move(source),
							report,
							[complete](Lyrics aligned) {
								complete(aligned.synced
									? std::optional(std::move(aligned))
									: std::nullopt);
							});
					} else {
						complete(std::nullopt);
					}
				} else if (transcript) {
					if (!transcript->generated.found) {
						transcript->generated = LyricsFromWords(transcript->words);
					}
					complete(transcript->generated);
				} else {
					complete(std::move(source));
				}
			};
			if (cached) {
				useTranscript(cached);
				return;
			}
			auto &active = Active();
			if (active && active->matches(audio, key)) {
				active->join(std::move(useTranscript), report);
				return;
			}
			if (active) {
				active->finish({});
			}
			active = std::make_unique<Recognition>(
				key, audio, languagesUsed, lyricsHint, publicTrack, std::move(useTranscript), report);
			active->start();
		});
}

} // namespace Mogram::Music
