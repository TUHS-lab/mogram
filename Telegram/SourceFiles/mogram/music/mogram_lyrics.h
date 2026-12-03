// This file is part of Mogram, https://github.com/TUHS-lab/mogram
// (c) 2026 @tuhss (https://t.me/tuhss). GPLv3 with the attribution term
// of MOGRAM_NOTICE.md (section 7(b)): keep this notice when copying.
// mogram-id: 39e5d90b
// Mogram: тексты песен через открытый сервис LRCLIB (с временными метками).
#pragma once

#include "base/basic_types.h"

#include <QtCore/QString>
#include <QtCore/QStringList>

#include <vector>

class QImage;

namespace Mogram::Music {

struct Track;

struct LyricWord {
	qint64 startMs = 0;
	qint64 endMs = 0;
	int from = 0;
	int to = 0;
};

inline constexpr auto kUntimedLyricMs = qint64(-1);

struct LyricLine {
	qint64 timeMs = 0;
	QString text;
	std::vector<LyricWord> words = {};
	QString translation = {};
	QString romanization = {};
	qint64 untilMs = 0; // A known end before an untimed gap; 0 means no cutoff.
};

struct Lyrics {
	std::vector<LyricLine> lines;
	bool synced = false;
	bool found = false;
	bool unavailable = false;
};

enum class LyricsSyncStage {
	Idle,
	Preparing,
	Recognizing,
	Aligning,
};

struct LyricsSyncProgress {
	LyricsSyncStage stage = LyricsSyncStage::Idle;
	float fraction = 0.f; // Completed audio fraction, only during Recognizing.
};

// done вызывается в главном потоке; результат кэшируется по ключу трека.
void FetchLyrics(
	const QString &cacheKey,
	const QString &title,
	const QString &artist,
	qint64 durationMs,
	Fn<void(Lyrics)> done);

// Вызывает done в главном потоке: статичный текст приходит сразу, а если
// удалось расставить таймкоды, затем приходит синхронизированная версия.
// progress сообщает о фазе обработки в главном потоке.
void FetchPlaybackLyrics(
	const Track &track,
	Fn<void(Lyrics)> done,
	bool syncPlain = true,
	Fn<void(LyricsSyncProgress)> progress = nullptr);

// Обложка в высоком качестве из открытых каталогов (iTunes, затем Deezer),
// только если совпали название, исполнитель и длительность. Пустая, если нет.
void FetchArtwork(
	const QString &cacheKey,
	const QString &title,
	const QString &artist,
	qint64 durationMs,
	Fn<void(QImage)> done);

// Название без хвостов вроде "(Official Video)" и без имени исполнителя в начале.
[[nodiscard]] QString CleanTitle(const QString &title, const QString &artist);

} // namespace Mogram::Music
