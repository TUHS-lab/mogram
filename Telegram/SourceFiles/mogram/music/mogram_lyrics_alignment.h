// This file is part of Mogram, https://github.com/TUHS-lab/mogram
// (c) 2026 @tuhss (https://t.me/tuhss). GPLv3 with the attribution term
// of MOGRAM_NOTICE.md (section 7(b)): keep this notice when copying.
#pragma once

#include "mogram/music/mogram_lyrics.h"

#include <span>

namespace Mogram::Asr {
struct TimedWord;
} // namespace Mogram::Asr

namespace Mogram::Music {

// Добавляет таймкоды к оригиналу. При слабом совпадении возвращает текст как есть.
[[nodiscard]] Lyrics AlignLyrics(Lyrics source, std::span<const Asr::TimedWord> heard);

// Трансдьюсер выдаёт слово позже, чем оно начинает звучать: время
// слов сдвигается раньше, чтобы строка загоралась вместе с голосом.
[[nodiscard]] std::vector<Asr::TimedWord> CompensateAsrDelay(
	std::span<const Asr::TimedWord> words);

} // namespace Mogram::Music
