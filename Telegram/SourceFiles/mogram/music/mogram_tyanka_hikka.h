// This file is part of Mogram, https://github.com/TUHS-lab/mogram
// (c) 2026 @tuhss (https://t.me/tuhss). GPLv3 with the attribution term
// of MOGRAM_NOTICE.md (section 7(b)): keep this notice when copying.
#pragma once

#include <QtCore/QString>

class HistoryItem;

namespace Mogram::Music {
struct Track;
} // namespace Mogram::Music

namespace Mogram::TyankaHikka {

enum class WaffleBark {
	Double,
	Single,
	Triple,
	Alternate,
};

void Start();
void Finish();
[[nodiscard]] bool IsArtist(const QString &name);
void Unlock();
void PlayWaffleBarks(const Music::Track &track, WaffleBark bark);
void OnOwnMessage();
void OnIncomingMessage(not_null<HistoryItem*> item);

} // namespace Mogram::TyankaHikka
