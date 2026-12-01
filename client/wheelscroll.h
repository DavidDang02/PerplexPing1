// VIEW: makes the mouse wheel scroll a page's QScrollArea by a useful
// amount, wherever the pointer is inside it.
//
// Two problems this fixes on the session page: a wheel notch moved the page
// only a few pixels (QScrollArea's step follows its contents), and a wheel
// over some children never reached the scroll area at all (the video player
// is a web page that swallows wheel events). The filter sees every wheel
// event for a widget inside the area first and scrolls the area itself,
// unless a scrollable child under the pointer (a text box with a scroll
// bar) can still scroll that way.

#pragma once

#include <QAbstractScrollArea>
#include <QApplication>
#include <QScrollArea>
#include <QScrollBar>
#include <QWheelEvent>

class WheelScroller : public QObject {
public:
    // Pixels per wheel notch (a trackpad scrolls by its own pixel amounts).
    static constexpr int kNotchPixels = 60;

    // Installs a WheelScroller for `area`; it is deleted with the area.
    static void install(QScrollArea* area) {
        area->verticalScrollBar()->setSingleStep(kNotchPixels / 3);
        qApp->installEventFilter(new WheelScroller(area));
    }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override {
        if (event->type() != QEvent::Wheel || !watched->isWidgetType()) {
            return false;
        }
        auto* widget = static_cast<QWidget*>(watched);
        if (!area->isVisible() || !area->isAncestorOf(widget)) {
            return false;
        }
        auto* wheel = static_cast<QWheelEvent*>(event);
        const QPoint pixels = wheel->pixelDelta();
        const int dy = !pixels.isNull() ? pixels.y()
                                        : wheel->angleDelta().y() * kNotchPixels / 120;
        if (dy == 0) {
            return false;  // sideways: leave it to the widget
        }
        // A child that scrolls on its own (and can still go that way) keeps it.
        for (QWidget* w = widget; w && w != area; w = w->parentWidget()) {
            auto* inner = qobject_cast<QAbstractScrollArea*>(w);
            if (inner && inner != area) {
                QScrollBar* bar = inner->verticalScrollBar();
                if (bar->maximum() > 0 && ((dy > 0 && bar->value() > bar->minimum()) ||
                                           (dy < 0 && bar->value() < bar->maximum()))) {
                    return false;
                }
            }
        }
        QScrollBar* bar = area->verticalScrollBar();
        bar->setValue(bar->value() - dy);
        return true;
    }

private:
    explicit WheelScroller(QScrollArea* area) : QObject(area), area(area) {}

    QScrollArea* area;
};
