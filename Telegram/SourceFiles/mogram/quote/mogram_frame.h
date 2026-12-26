// This file is part of Mogram, https://github.com/TUHS-lab/mogram
// (c) 2026 @tuhss (https://t.me/tuhss). GPLv3 with the attribution term
// of MOGRAM_NOTICE.md (section 7(b)): keep this notice when copying.
#pragma once

#include <QtCore/QPoint>
#include <QtGui/QImage>

namespace Mogram::Quote {

// Image pixels, independent of interface scale. Content is never cropped or resized.
[[nodiscard]] QImage FrameImage(const QImage &content, QPoint &offset);

} // namespace Mogram::Quote
