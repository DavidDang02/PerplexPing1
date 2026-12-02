// VIEW: small icons drawn in code (no image files), in the colour given so
// they follow light / dark mode. Redraw them when the palette changes.

#pragma once

#include <QColor>
#include <QIcon>

class QLineEdit;

namespace Icons {

// "Join": an arrow going into an open doorway, round-ended thick strokes,
// the doorway's corners rounded. `size` in device-independent pixels.
QIcon makeJoinIcon(const QColor& color, int size, qreal dpr);

// An eye (an almond outline and a round pupil); `crossed` adds a slash
// through it ("hide").
QIcon makeEyeIcon(const QColor& color, int size, qreal dpr, bool crossed);

// Puts an eye button at the right end of a password field: clicking it
// shows the characters (the eye turns crossed out), clicking again hides
// them. The field goes back to hidden whenever it is hidden (the page or
// dialog closes), so a shown password never stays shown.
void addRevealButton(QLineEdit* edit);

}  // namespace Icons
