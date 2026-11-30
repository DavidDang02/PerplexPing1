#include "icons.h"

#include <QPainter>
#include <QPainterPath>
#include <QPixmap>

namespace Icons {

QIcon makeJoinIcon(const QColor& color, int size, qreal dpr) {
    QPixmap pixmap(QSize(size, size) * dpr);
    pixmap.setDevicePixelRatio(dpr);
    pixmap.fill(Qt::transparent);
    QPainter p(&pixmap);
    p.setRenderHint(QPainter::Antialiasing);
    const qreal s = size;
    p.setPen(QPen(color, s * 0.085, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);

    // The doorway: open on the left, rounded on the right.
    const qreal left = s * 0.34, right = s * 0.84, top = s * 0.14, bottom = s * 0.86;
    const qreal r = s * 0.12;
    QPainterPath door;
    door.moveTo(left, top);
    door.lineTo(right - r, top);
    door.arcTo(QRectF(right - 2 * r, top, 2 * r, 2 * r), 90, -90);
    door.lineTo(right, bottom - r);
    door.arcTo(QRectF(right - 2 * r, bottom - 2 * r, 2 * r, 2 * r), 0, -90);
    door.lineTo(left, bottom);
    p.drawPath(door);

    // The arrow, going in.
    p.drawLine(QPointF(s * 0.14, s * 0.50), QPointF(s * 0.60, s * 0.50));
    QPainterPath head;
    head.moveTo(s * 0.44, s * 0.32);
    head.lineTo(s * 0.61, s * 0.50);
    head.lineTo(s * 0.44, s * 0.68);
    p.drawPath(head);
    return QIcon(pixmap);  // Qt greys it out itself when the button is disabled
}

}  // namespace Icons
