#include "mogram/asr/mogram_asr.h"

#include "mogram/lang/mogram_lang.h"
#include "mogram/settings/mogram_settings.h"

#include "base/unixtime.h"
#include "core/application.h"
#include "core/file_location.h"
#include "data/data_changes.h"
#include "data/data_document.h"
#include "data/data_document_media.h"
#include "data/data_media_types.h"
#include "data/data_session.h"
#include "main/main_domain.h"
#include "main/main_session.h"
#include "history/history_item.h"
#include "storage/cache/storage_cache_database.h"
#include "data/data_file_origin.h"
#include "ui/image/image_location.h"

#include "ffmpeg/ffmpeg_bytes_io_wrap.h"
#include "ffmpeg/ffmpeg_utility.h"
#include "media/media_audio_waveform.h"

extern "C" {
#include "mog_tinyasr.h" // Mogram: своя версия, имена не пересекаются с апстримной
}

#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QSemaphore>
#include <QtCore/QThread>
#include <QtCore/QThreadPool>

#include <zlib.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstring>
#include <deque>
#include <mutex>
#include <optional>
#include <set>
#include <thread>
#include <vector>

namespace Mogram::Asr {
namespace {

using namespace FFmpeg;

constexpr auto kKeyEnabled = "asr.enabled";
constexpr auto kKeyAutoNew = "asr.autoNew";
constexpr auto kAsrModelFile = "en-ru-uk.tzf";
constexpr auto kVadModelFile = "silero_vad.onnx";
constexpr auto kSampleRate = 16000;
constexpr auto kMaxRecordingSeconds = kMaxRecordingDurationMs / 1000;
constexpr auto kMaxSongThreads = 6;
constexpr auto kMaxPendingTasks = 24;
constexpr auto kMaxCachedResults = 4096;

[[nodiscard]] QString U(const char *text) {
	return QString::fromUtf8(Lang::Tr(text));
}

[[nodiscard]] QString ModelDir() {
	return cWorkingDir() + u"tdata/asr"_q;
}

// Распаковываем gzip из ресурса в каталог профиля один раз. Файл модели
// большой, поэтому держим её на диске, а не в Qt-ресурсе: так движок
// расходует меньше памяти и не копирует 38 МБ при каждом старте.
bool EnsureFile(const QString &resource, const QString &target) {
	if (QFile::exists(target)) {
		return true;
	}
	QFile input(resource);
	if (!input.open(QIODevice::ReadOnly)) {
		return false;
	}
	const auto compressed = input.readAll();
	z_stream stream{};
	if (inflateInit2(&stream, 16 + MAX_WBITS) != Z_OK) {
		return false;
	}
	const auto guard = gsl::finally([&] { inflateEnd(&stream); });
	stream.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(compressed.data()));
	stream.avail_in = compressed.size();
	QFile output(target);
	if (!output.open(QIODevice::WriteOnly)) {
		return false;
	}
	char buffer[64 * 1024];
	while (true) {
		stream.next_out = reinterpret_cast<Bytef*>(buffer);
		stream.avail_out = sizeof(buffer);
		const auto result = inflate(&stream, Z_NO_FLUSH);
		if (result != Z_OK && result != Z_STREAM_END) {
			return false;
		}
		const auto written = sizeof(buffer) - stream.avail_out;
		if (output.write(buffer, written) != qint64(written)) {
			return false;
		}
		if (result == Z_STREAM_END) {
			break;
		}
	}
	return output.flush();
}

// Decode audio into mono float PCM at the recognizer's sample rate.
std::vector<float> DecodePcm(
		FFmpeg::FormatPointer format,
		const auto &cancelled,
		size_t maxSamples = 0) {
	if (!format || cancelled()) {
		return {};
	}
	auto result = std::vector<float>();
	if (maxSamples && format->duration > 0) {
		result.reserve(std::min<size_t>(
			maxSamples,
			av_rescale(format->duration, kSampleRate, AV_TIME_BASE)));
	}
	if (avformat_find_stream_info(format.get(), nullptr) < 0) {
		return result;
	}
	const auto streamIndex = av_find_best_stream(
		format.get(), AVMEDIA_TYPE_AUDIO, -1, -1, nullptr, 0);
	if (streamIndex < 0) {
		return result;
	}
	const auto stream = format->streams[streamIndex];
	auto codec = FFmpeg::MakeCodecPointer({
		.parameters = stream->codecpar,
		.timeBase = stream->time_base,
	});
	if (!codec) {
		return result;
	}
	auto frame = FFmpeg::MakeFramePointer();
	if (!frame) {
		return result;
	}
	auto swr = FFmpeg::SwresamplePointer();
	auto packet = FFmpeg::Packet();
	auto eof = false;
	while (!cancelled()) {
		const auto received = avcodec_receive_frame(codec.get(), frame.get());
		if (received == 0) {
			auto mono = AVChannelLayout AV_CHANNEL_LAYOUT_MONO;
			swr = FFmpeg::MakeSwresamplePointer(
				&frame->ch_layout,
				AVSampleFormat(frame->format),
				frame->sample_rate,
				&mono,
				AV_SAMPLE_FMT_FLT,
				kSampleRate,
				&swr);
			if (!swr) {
				return {};
			}
			const auto oldSize = result.size();
			const auto available = swr_get_out_samples(swr.get(), frame->nb_samples);
			const auto capacity = (maxSamples && available > 0)
				? int(std::min<size_t>(available, maxSamples - oldSize + 1))
				: available;
			if (capacity <= 0) {
				continue;
			}
			result.resize(oldSize + capacity);
			auto out = reinterpret_cast<uint8_t*>(result.data() + oldSize);
			const auto samples = swr_convert(
				swr.get(), &out, capacity,
				(const uint8_t**)frame->extended_data, frame->nb_samples);
			if (samples < 0 || (maxSamples && oldSize + samples > maxSamples)) {
				return {};
			}
			result.resize(oldSize + samples);
			continue;
		} else if (received == AVERROR_EOF) {
			break;
		} else if (received != AVERROR(EAGAIN)) {
			return {};
		}
		if (eof) {
			if (avcodec_send_packet(codec.get(), nullptr) < 0) {
				return {};
			}
			continue;
		}
		av_packet_unref(&packet.fields());
		const auto read = av_read_frame(format.get(), &packet.fields());
		if (read == AVERROR_EOF) {
			eof = true;
			continue;
		} else if (read < 0) {
			return {};
		} else if (packet.fields().stream_index != streamIndex) {
			continue;
		}
		if (avcodec_send_packet(codec.get(), &packet.fields()) < 0) {
			return {};
		}
	}
	return cancelled() ? std::vector<float>() : std::move(result);
}

[[nodiscard]] auto BytesFormat(FFmpeg::ReadBytesWrap &wrap) {
	return FFmpeg::MakeFormatPointer(
		&wrap,
		&FFmpeg::ReadBytesWrap::Read,
		nullptr,
		&FFmpeg::ReadBytesWrap::Seek);
}

[[nodiscard]] auto BytesWrap(const QByteArray &bytes) {
	return FFmpeg::ReadBytesWrap{
		.size = bytes.size(),
		.data = reinterpret_cast<const uchar*>(bytes.constData()),
	};
}

// The recognizer emits a JSON array of final words per file piece:
//   [{"text":"привет","start":0.12,"end":0.5}, ...]
// There are no "commit" wrappers here: those belong to session events.
QJsonArray TranscriptWords(const char *json) {
	return QJsonDocument::fromJson(
		QByteArray::fromRawData(json, std::strlen(json))).array();
}

QString ParseTranscript(const char *json) {
	auto result = QString();
	for (const auto &value : TranscriptWords(json)) {
		const auto object = value.toObject();
		const auto text = object.value(u"text"_q).toString();
		if (text.isEmpty()) {
			continue;
		}
		if (!result.isEmpty() && !object.value(u"join"_q).toBool()) {
			result.append(u' ');
		}
		result.append(text);
	}
	return result.trimmed();
}

void AppendTimedWords(const char *json, std::vector<TimedWord> &words) {
	for (const auto &value : TranscriptWords(json)) {
		const auto object = value.toObject();
		const auto start = object.value(u"start"_q).toDouble(-1.);
		const auto end = object.value(u"end"_q).toDouble(-1.);
		if (!(start >= 0. && end > start && end <= kMaxRecordingSeconds)) {
			continue;
		}
		const auto startMs = qRound64(start * 1000.);
		const auto endMs = qRound64(end * 1000.);
		if (endMs <= startMs || (!words.empty() && startMs < words.back().endMs)) {
			continue;
		}
		auto text = object.value(u"text"_q).toString().trimmed();
		if (!text.isEmpty()) {
			words.push_back({
				startMs,
				endMs,
				std::move(text),
				object.value(u"join"_q).toBool(),
			});
		}
	}
}

struct SongWindowWorkers {
	QSemaphore finished;
	QThreadPool pool;
};

void RunSongWindows(void *user, size_t count, mog_tinyasr_task task, void *context) {
	auto &workers = *static_cast<SongWindowWorkers*>(user);
	for (auto i = size_t(1); i < count; ++i) {
		workers.pool.start([=, &workers] {
			task(context, i);
			workers.finished.release();
		});
	}
	task(context, 0);
	workers.finished.acquire(int(count - 1));
}

void Recognize(
		mog_tinyasr_models *models,
		std::vector<float> pcm,
		const char *languages,
		bool music,
		const auto &cancelled,
		const auto &consume,
		const QByteArray &lyrics = QByteArray()) {
	if (pcm.empty() || cancelled()) {
		return;
	}
	// Песни: шире поиск, а известный текст подсказывает модели слова песни.
	constexpr auto kSongBeam = 4;
	constexpr auto kLyricsBoost = 1.2f;
	const auto file = std::unique_ptr<mog_tinyasr_file, decltype(&mog_tinyasr_file_free)>(
		!music
			? mog_tinyasr_file_new(models, pcm.data(), pcm.size(), languages, 4)
			: lyrics.isEmpty()
			? mog_tinyasr_music_new(models, pcm.data(), pcm.size(), languages, kSongBeam)
			: mog_tinyasr_music_new_with_text(
				models,
				pcm.data(),
				pcm.size(),
				languages,
				kSongBeam,
				lyrics.constData(),
				kLyricsBoost),
		&mog_tinyasr_file_free);
	std::vector<float>().swap(pcm);
	if (!file || cancelled()) {
		return;
	}
	const auto workers = music
		? std::clamp(QThread::idealThreadCount(), 1, kMaxSongThreads)
		: 1;
	auto parallel = std::optional<SongWindowWorkers>();
	if (workers > 1) {
		parallel.emplace();
		parallel->pool.setMaxThreadCount(workers - 1);
	}
	if (music) {
		consume(nullptr, 0.f);
	}
	while (!cancelled()) {
		const auto piece = parallel
			? mog_tinyasr_music_next_parallel(file.get(), workers, &RunSongWindows, &*parallel)
			: mog_tinyasr_file_next(file.get());
		if (!piece || cancelled()) {
			break;
		}
		consume(piece, music ? mog_tinyasr_file_progress(file.get()) : 0.f);
	}
}

struct RecordingCallbacks {
	base::binary_guard guard;
	Fn<void(float)> progress;
	Fn<void(std::vector<TimedWord>)> done;
};

struct RecordingTask {
	QByteArray bytes;
	Core::FileLocation location;
	QByteArray languages;
	QByteArray lyrics; // UTF-8, пусто: текста нет
	std::shared_ptr<RecordingCallbacks> callbacks;
};

[[nodiscard]] std::vector<float> DecodeRecording(
		const RecordingTask &task,
		const auto &cancelled) {
	constexpr auto kMaxSamples = size_t(kMaxRecordingSeconds * kSampleRate);
	if (!task.bytes.isEmpty()) {
		auto wrap = BytesWrap(task.bytes);
		return DecodePcm(BytesFormat(wrap), cancelled, kMaxSamples);
	}
	if (!task.location.accessEnable()) {
		return {};
	}
	const auto access = gsl::finally([&] { task.location.accessDisable(); });
	auto wrap = FFmpeg::ReadFileWrap{ QFile(task.location.name()) };
	if (!wrap.file.open(QIODevice::ReadOnly)) {
		return {};
	}
	return DecodePcm(FFmpeg::MakeFormatPointer(
		&wrap,
		&FFmpeg::ReadFileWrap::Read,
		nullptr,
		&FFmpeg::ReadFileWrap::Seek), cancelled, kMaxSamples);
}

struct Task {
	FullMsgId id;
	Main::Session *owner = nullptr;
	QByteArray bytes;
	base::weak_ptr<Main::Session> session;

	Task(FullMsgId id, QByteArray bytes, not_null<Main::Session*> session)
	: id(id), owner(session.get()), bytes(std::move(bytes)), session(base::make_weak(session)) {
	}
};

bool AutoEnabled() {
	return Settings::Bool(kKeyEnabled) && Settings::Bool(kKeyAutoNew);
}

void TranscribeNewMessage(const Data::MessageUpdate &update) {
	const auto item = update.item;
	if (!AutoEnabled() || !item->isRegular() || !IsServerMsgId(item->id)) {
		return;
	}
	const auto media = item->media();
	const auto document = media ? media->document() : nullptr;
	if (!document || !document->isVoiceMessage() || media->ttlSeconds()) {
		return;
	}
	const auto session = &document->session();
	const auto id = item->fullId();
	auto &engine = Engine::Instance();
	if (engine.result(session, id)) {
		return;
	}
	if (const auto view = document->activeMediaView()) {
		const auto bytes = view->bytes();
		if (!bytes.isEmpty()) {
			engine.transcribe(session, id, bytes);
			return;
		}
	}

	// Upload stores the recording here even if its message has no media view.
	const auto weak = base::make_weak(session);
	session->data().cache().get(document->cacheKey(), [=](QByteArray &&bytes) {
		if (bytes.isEmpty() || bytes.startsWith("partial:")) {
			return;
		}
		crl::on_main(weak, [=, bytes = std::move(bytes)] {
			const auto current = session->data().message(id);
			const auto media = current ? current->media() : nullptr;
			if (AutoEnabled() && media && media->document() == document
				&& !media->ttlSeconds()) {
				Engine::Instance().transcribe(session, id, bytes);
			}
		});
	});
}

} // namespace

class Engine::Impl final {
public:
	Impl() = default;
	~Impl() {
		{
			std::lock_guard lock(_mutex);
			_stop = true;
		}
		_queueCondition.notify_one();
		if (_thread.joinable()) {
			_thread.join();
		}
		mog_tinyasr_free(_models.load());
	}

	bool init() {
		std::lock_guard lock(_modelMutex);
		if (_initialized) {
			return ready();
		}
		_initialized = true;
		const auto dir = ModelDir();
		if (!QDir().mkpath(dir)) {
			LOG(("[mogram-asr] cannot create model directory."));
			return false;
		}
		const auto asrPath = dir + '/' + kAsrModelFile;
		const auto vadPath = dir + '/' + kVadModelFile;
		if (!EnsureFile(u":/asr/"_q + kAsrModelFile + u".gz"_q, asrPath)
			|| !EnsureFile(u":/asr/"_q + kVadModelFile + u".gz"_q, vadPath)) {
			LOG(("[mogram-asr] cannot unpack model files."));
			return false;
		}
		QFile asrFile(asrPath);
		QFile vadFile(vadPath);
		if (!asrFile.open(QIODevice::ReadOnly) || !vadFile.open(QIODevice::ReadOnly)) {
			return false;
		}
		const auto asrBytes = asrFile.readAll();
		const auto vadBytes = vadFile.readAll();
		char error[512] = {};
		const auto models = mog_tinyasr_load(
			reinterpret_cast<const uint8_t*>(asrBytes.constData()), asrBytes.size(),
			reinterpret_cast<const uint8_t*>(vadBytes.constData()), vadBytes.size(),
			error, sizeof(error));
		if (!models) {
			LOG(("[mogram-asr] model load failed: %1").arg(QString::fromLatin1(error)));
			return false;
		}
		_models = models;
		return true;
	}

	[[nodiscard]] bool ready() const {
		return _models.load() != nullptr;
	}

	void enqueue(Task task) {
		{
			std::lock_guard lock(_mutex);
			if (_pending.size() >= kMaxPendingTasks
				|| resultExists(task.owner, task.id)
				|| !_pending.emplace(task.owner, task.id).second) {
				return;
			}
			_queue.push_back(std::move(task));
			startWorker();
		}
		_queueCondition.notify_one();
	}

	void enqueue(RecordingTask task) {
		{
			std::lock_guard lock(_mutex);
			_recording = std::move(task);
			startWorker();
		}
		_queueCondition.notify_one();
	}

	[[nodiscard]] std::optional<Result> result(
			not_null<Main::Session*> session,
			FullMsgId id) const {
		std::lock_guard lock(_mutex);
		const auto owner = _results.find(session.get());
		if (owner == end(_results)) {
			return std::nullopt;
		}
		const auto i = owner->second.find(id);
		if (i == end(owner->second) || i->second.session.get() != session.get()) {
			return std::nullopt;
		}
		return i->second.result;
	}

	void markShown(not_null<Main::Session*> session, FullMsgId id) {
		std::lock_guard lock(_mutex);
		const auto owner = _results.find(session.get());
		if (owner == end(_results)) {
			return;
		}
		auto i = owner->second.find(id);
		if (i != end(owner->second) && i->second.session.get() == session.get()) {
			i->second.result.shown = true;
		}
	}

private:
	void startWorker() {
		if (!_thread.joinable()) {
			_thread = std::thread([this] { Loop(); });
		}
	}

	void transcribeSong(RecordingTask task) {
		const auto &callbacks = task.callbacks;
		const auto cancelled = [&] { return _stop || !callbacks->guard.alive(); };
		auto words = std::vector<TimedWord>();
		if (!cancelled() && init()) {
			auto pcm = DecodeRecording(task, cancelled);
			task.bytes = {};
			Recognize(_models.load(), std::move(pcm), task.languages.constData(),
				true, cancelled, [&](const char *piece, float fraction) {
					if (piece) {
						AppendTimedWords(piece, words);
					}
					if (callbacks->progress) {
						crl::on_main([callbacks, fraction] {
							if (callbacks->guard.alive()) {
								callbacks->progress(fraction);
							}
						});
					}
				}, task.lyrics);
		}
		if (!cancelled()) {
			crl::on_main([callbacks, words = std::move(words)]() mutable {
				if (callbacks->guard.alive()) {
					callbacks->done(std::move(words));
				}
			});
		}
	}

	void Loop() {
		while (true) {
			std::optional<Task> current;
			std::optional<RecordingTask> recording;
			{
				std::unique_lock lock(_mutex);
				_queueCondition.wait(lock, [&] {
					return _stop || !_queue.empty() || _recording.has_value();
				});
				if (_stop) {
					return;
				}
				if (!_queue.empty()) {
					current.emplace(std::move(_queue.front()));
					_queue.pop_front();
				} else {
					recording = std::exchange(_recording, std::nullopt);
				}
			}
			if (recording) {
				transcribeSong(std::move(*recording));
				continue;
			}
			const auto task = &*current;
			auto transcript = QString();
			const auto cancelled = [&] { return _stop.load(); };
			auto wrap = BytesWrap(task->bytes);
			Recognize(_models.load(), DecodePcm(BytesFormat(wrap), cancelled),
				"ru,en", false, cancelled, [&](const char *piece, float) {
					const auto text = ParseTranscript(piece);
					if (!text.isEmpty()) {
						if (!transcript.isEmpty()) {
							transcript.append(u' ');
						}
						transcript.append(text);
					}
				});
			if (cancelled()) {
				return;
			}
			const auto failed = transcript.isEmpty();

			{
				std::lock_guard lock(_mutex);
				_pending.erase({ task->owner, task->id });
				if (const auto owner = task->session.get()) {
					auto &cache = _results[owner];
					const auto sequence = ++_nextResultSequence;
					cache[task->id] = CachedResult{
						.session = task->session,
						.result = Result{ .text = transcript, .failed = failed },
						.sequence = sequence,
					};
					_resultOrder.push_back({ owner, task->id, sequence });
					while (_resultOrder.size() > kMaxCachedResults) {
						const auto [oldOwner, oldId, oldSequence] = _resultOrder.front();
						_resultOrder.pop_front();
						const auto oldCache = _results.find(oldOwner);
						if (oldCache != end(_results)) {
							const auto oldResult = oldCache->second.find(oldId);
							if (oldResult != end(oldCache->second)
								&& oldResult->second.sequence == oldSequence) {
								oldCache->second.erase(oldResult);
							}
							if (oldCache->second.empty()) {
								_results.erase(oldCache);
							}
						}
					}
				}
			}
			crl::on_main(task->session, [id = task->id, session = task->session] {
				const auto strong = session.get();
				if (const auto item = strong->data().message(id)) {
					strong->data().requestItemResize(item);
				}
			});
		}
	}

	struct CachedResult {
		base::weak_ptr<Main::Session> session;
		Result result;
		uint64 sequence = 0;
	};
	struct ResultOrder {
		Main::Session *owner = nullptr;
		FullMsgId id;
		uint64 sequence = 0;
	};

	[[nodiscard]] bool resultExists(Main::Session *owner, FullMsgId id) const {
		const auto i = _results.find(owner);
		if (i == end(_results)) {
			return false;
		}
		const auto result = i->second.find(id);
		return result != end(i->second) && result->second.session.get() == owner;
	}

	mutable std::mutex _mutex;
	std::condition_variable _queueCondition;
	std::atomic<bool> _stop = false;
	std::deque<Task> _queue;
	std::optional<RecordingTask> _recording;
	std::set<std::pair<Main::Session*, FullMsgId>> _pending;
	std::map<Main::Session*, std::map<FullMsgId, CachedResult>> _results;
	std::deque<ResultOrder> _resultOrder;
	uint64 _nextResultSequence = 0;
	std::mutex _modelMutex;
	bool _initialized = false;
	std::atomic<mog_tinyasr_models*> _models = nullptr;
	std::thread _thread;
};

Engine::Engine() : _impl(std::make_unique<Impl>()) {
}
Engine::~Engine() = default;

Engine &Engine::Instance() {
	static Engine instance;
	return instance;
}

bool Engine::init() {
	return _impl->init();
}

bool Engine::ready() const {
	return _impl->ready();
}

void Engine::transcribe(not_null<Main::Session*> session, FullMsgId id, const QByteArray &bytes) {
	if (!ready() || bytes.isEmpty()) {
		return;
	}
	_impl->enqueue(Task(id, bytes, session));
}

void Engine::transcribeSong(
		QByteArray bytes,
		Core::FileLocation location,
		const char *languages,
		QString lyrics,
		base::binary_guard guard,
		Fn<void(float)> progress,
		Fn<void(std::vector<TimedWord>)> done) {
	_impl->enqueue(RecordingTask{
		std::move(bytes),
		std::move(location),
		languages ? QByteArray(languages) : QByteArray(),
		lyrics.toUtf8(),
		std::make_shared<RecordingCallbacks>(
			std::move(guard), std::move(progress), std::move(done)),
	});
}

std::optional<Result> Engine::result(
		not_null<Main::Session*> session,
		FullMsgId id) const {
	return _impl->result(session, id);
}

void Engine::markShown(not_null<Main::Session*> session, FullMsgId id) {
	_impl->markShown(session, id);
}

void RegisterSettings() {
	Settings::Register({
		.key = kKeyEnabled,
		.section = U(Lang::Tr("Распознавание речи")),
		.title = U(Lang::Tr("Распознавать голосовые сообщения на устройстве")),
		.description = U(Lang::Tr("Текст появляется под голосовым сообщением. Звук никуда не отправляется, модель лежит в клиенте.")),
		.kind = Settings::Kind::Bool,
		.defaultValue = true,
		.category = u"chats"_q,
		.sectionIcon = u"mic"_q,
	});
	Settings::Register({
		.key = kKeyAutoNew,
		.section = U(Lang::Tr("Распознавание речи")),
		.title = U(Lang::Tr("Распознавать новые сообщения автоматически")),
		.kind = Settings::Kind::Bool,
		.defaultValue = true,
		.dependsOn = kKeyEnabled,
		.category = u"chats"_q,
		.sectionIcon = u"mic"_q,
	});
}

void Start() {
	if (!Settings::Bool(kKeyEnabled)) {
		return;
	}
	if (!Engine::Instance().init()) {
		Settings::SetBool(kKeyEnabled, false);
		return;
	}
	static auto lifetime = rpl::lifetime();
	Core::App().domain().activeSessionValue(
	) | rpl::map([](Main::Session *session) {
		return session ? session->changes().messageUpdates(
			Data::MessageUpdate::Flag::NewAdded
			| Data::MessageUpdate::Flag::NewMaybeAdded
		) : rpl::never<Data::MessageUpdate>();
	}) | rpl::flatten_latest(
	) | rpl::on_next(TranscribeNewMessage, lifetime);
}

} // namespace Mogram::Asr
