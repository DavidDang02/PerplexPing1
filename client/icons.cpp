#include "icons.h"

#include <QAction>
#include <QEvent>
#include <QLineEdit>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QToolButton>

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

QIcon makeEyeIcon(const QColor& color, int size, qreal dpr, bool crossed) {
    QPixmap pixmap(QSize(size, size) * dpr);
    pixmap.setDevicePixelRatio(dpr);
    pixmap.fill(Qt::transparent);
    QPainter p(&pixmap);
    p.setRenderHint(QPainter::Antialiasing);
    const qreal s = size;
    p.setPen(QPen(color, s * 0.08, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);

    // The almond: two curves meeting at the corners of the eye.
    QPainterPath eye;
    eye.moveTo(s * 0.06, s * 0.50);
    eye.quadTo(s * 0.50, s * 0.08, s * 0.94, s * 0.50);
    eye.quadTo(s * 0.50, s * 0.92, s * 0.06, s * 0.50);
    p.drawPath(eye);
    // The pupil.
    p.setBrush(color);
    p.drawEllipse(QPointF(s * 0.50, s * 0.50), s * 0.13, s * 0.13);

    if (crossed) {
        p.drawLine(QPointF(s * 0.14, s * 0.86), QPointF(s * 0.86, s * 0.14));
    }
    return QIcon(pixmap);
}

namespace {
// Keeps the eye's colour in step with light / dark mode, and hides the
// password again when the field is hidden.
class RevealHelper : public QObject {
public:
    RevealHelper(QLineEdit* edit, QAction* action) : QObject(edit), edit(edit), action(action) {
        edit->installEventFilter(this);
        QObject::connect(action, &QAction::triggered, this, [this] {
            setShown(this->edit->echoMode() == QLineEdit::Password);
        });
        update();
    }

    bool eventFilter(QObject* watched, QEvent* event) override {
        if (watched == edit) {
            if (event->type() == QEvent::Hide) {
                setShown(false);
            } else if (event->type() == QEvent::PaletteChange ||
                       event->type() == QEvent::StyleChange) {
                update();
            }
        }
        return QObject::eventFilter(watched, event);
    }

private:
    void setShown(bool shown) {
        edit->setEchoMode(shown ? QLineEdit::Normal : QLineEdit::Password);
        update();
    }

    void update() {
        const bool shown = edit->echoMode() == QLineEdit::Normal;
        // Eye when hidden ("show"), crossed-out eye when shown ("hide").
        action->setIcon(makeEyeIcon(edit->palette().color(QPalette::PlaceholderText), 18,
                                    edit->devicePixelRatioF(), shown));
        action->setToolTip(shown ? "Hide password" : "Show password");
    }

    QLineEdit* edit;
    QAction* action;
};
}  // namespace

void addRevealButton(QLineEdit* edit) {
    auto* action = edit->addAction(QIcon(), QLineEdit::TrailingPosition);
    new RevealHelper(edit, action);
    // The button Qt makes for the action: a hand cursor, so it reads as clickable.
    for (auto* button : edit->findChildren<QToolButton*>()) {
        if (button->defaultAction() == action) {
            button->setCursor(Qt::PointingHandCursor);
        }
    }
}

}  // namespace Icons
