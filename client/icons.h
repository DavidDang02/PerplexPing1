// VIEW: small icons drawn in code (no image files), in the colour given so
// they follow light / dark mode. Redraw them when the palette changes.

#pragma once

#include <QColor>
#include <QIcon>

namespace Icons {

// "Join": an arrow going into an open doorway, round-ended thick strokes,
// the doorway's corners rounded. `size` in device-independent pixels.
QIcon makeJoinIcon(const QColor& color, int size, qreal dpr);

}  // namespace Icons
