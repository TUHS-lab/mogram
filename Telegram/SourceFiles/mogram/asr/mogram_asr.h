// This file is part of Mogram, https://github.com/TUHS-lab/mogram
// (c) 2026 @tuhss (https://t.me/tuhss). GPLv3 with the attribution term
// of MOGRAM_NOTICE.md (section 7(b)): keep this notice when copying.
// Mogram: локальное распознавание речи через tinyasr. Движок, модель,
// декодирование голосовых сообщений и доступ к результатам. Звук не уходит
// в сеть.
#pragma once

#include "base/binary_guard.h"
#include "base/weak_ptr.h"

#include <QtCore/QByteArray>
#include <QtCore/QString>

#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <vector>

namespace Main {
class Session;
} // namespace Main

struct FullMsgId;

namespace Core {
class FileLocation;
} // namespace Core

namespace Mogram::Asr {

inline constexpr auto kMaxRecordingDurationMs = 15 * 60 * 1000;

// Один результат на сообщение.
struct Result {
	QString text;
	bool failed = false;
	// Текст уже показан пользователю: повторно расшифровывать не нужно.
	bool shown = false;
};

struct TimedWord {
	qint64 startMs = 0;
	qint64 endMs = 0;
	QString text;
	bool join = false;
};

// Распознавание выполняется в фоновом потоке.
class Engine final {
public:
	static Engine &Instance();

	// Загружает модель и VAD из ресурсов клиента, один раз за процесс.
	bool init();
	[[nodiscard]] bool ready() const;

	// Ставит задачу в очередь расшифровки. bytes это содержимое .ogg/opus.
	void transcribe(not_null<Main::Session*> session, FullMsgId id, const QByteArray &bytes);

	// Песня в памяти или в локальном файле. languages ограничивает выбор
	// языка (коды через запятую; nullptr разрешает все языки модели).
	// progress сообщает обработанную долю аудио после подготовки. Оба колбэка
	// вызываются в главном потоке, пока задача не отменена.
	void transcribeSong(
		QByteArray bytes,
		Core::FileLocation location,
		const char *languages,
		QString lyrics, // известный текст песни (пусто: нет), подсказка распознаванию
		base::binary_guard guard,
		Fn<void(float)> progress,
		Fn<void(std::vector<TimedWord>)> done);

	[[nodiscard]] std::optional<Result> result(
		not_null<Main::Session*> session,
		FullMsgId id) const;
	void markShown(not_null<Main::Session*> session, FullMsgId id);

	~Engine();

private:
	Engine();
	class Impl;
	std::unique_ptr<Impl> _impl;

	Engine(const Engine&) = delete;
	Engine &operator=(const Engine&) = delete;
};

// Регистрирует настройку и подключает обработчик входящих сообщений.
void RegisterSettings();
void Start();

} // namespace Mogram::Asr
