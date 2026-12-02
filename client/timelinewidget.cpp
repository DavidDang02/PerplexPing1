#include "timelinewidget.h"

#include <algorithm>
#include <cmath>

#include <QHBoxLayout>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QToolTip>
#include <QVariantAnimation>

#include "uifonts.h"
#include "viewtext.h"

namespace {
const QColor kLostColor(0xd9, 0x48, 0x41);
const QColor kQuestionColor(0x3b, 0x7d, 0xd8);

// One legend entry: a coloured square and its name.
void addLegendEntry(QHBoxLayout* layout, const QColor& color, const QString& text,
                    QWidget* parent) {
    auto* square = new QLabel(parent);
    square->setFixedSize(12, 12);
    square->setStyleSheet(QString("background-color: %1; border-radius: 2px;").arg(color.name()));
    // The normal text colour (no style sheet), so it follows light and dark
    // mode like the rest of the page's text.
    auto* label = new QLabel(text, parent);
    layout->addWidget(square);
    layout->addSpacing(2);
    layout->addWidget(label);
}
}  // namespace

QWidget* TimelineWidget::makeLegend(QWidget* parent) {
    auto* legend = new QWidget(parent);
    auto* layout = new QHBoxLayout(legend);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(4);
    addLegendEntry(layout, kLostColor, "Lost pings", legend);
    layout->addSpacing(12);
    addLegendEntry(layout, kQuestionColor, "Questions", legend);
    return legend;
}

TimelineWidget::TimelineWidget(QWidget* parent) : QWidget(parent) {
    setMouseTracking(true);
    setCursor(Qt::PointingHandCursor);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
}

void TimelineWidget::setPlayhead(double sessionSeconds) {
    if (hasPlayhead && playheadSeconds == sessionSeconds) {
        return;
    }
    hasPlayhead = true;
    playheadSeconds = sessionSeconds;
    update();
}

void TimelineWidget::clearPlayhead() {
    if (hasPlayhead) {
        hasPlayhead = false;
        update();
    }
}

void TimelineWidget::flashAt(long long sessionSeconds) {
    if (buckets.empty() || sessionSeconds < 0) {
        return;
    }
    flashIndex = std::min(static_cast<int>(sessionSeconds / std::max(1LL, bucketSeconds())),
                          static_cast<int>(buckets.size()) - 1);
    startFlash(
        flashAnimation, this,
        [this](double strength) {
            flashStrength = strength;
            update();
        },
        [this] {
            flashIndex = -1;
            flashStrength = 0;
            update();
        });
}

void TimelineWidget::startFlash(QVariantAnimation*& animation, QObject* owner,
                                std::function<void(double)> onStrength, std::function<void()> onDone) {
    if (!animation) {
        animation = new QVariantAnimation(owner);
        animation->setStartValue(0.0);
        animation->setEndValue(1.0);
        animation->setDuration(kFlashMs);
    }
    animation->stop();
    // Reconnected each time, so the latest callbacks are the ones used.
    QObject::disconnect(animation, nullptr, nullptr, nullptr);
    QObject::connect(animation, &QVariantAnimation::valueChanged, owner,
                     [onStrength](const QVariant& value) {
                         // Two soft pulses: up, down, up, down.
                         onStrength(std::abs(std::sin(2 * M_PI * value.toDouble())));
                     });
    QObject::connect(animation, &QVariantAnimation::finished, owner, onDone);
    animation->start();
}

void TimelineWidget::setBuckets(const std::vector<Timeline::Bucket>& newBuckets, int newPeak) {
    buckets = newBuckets;
    peakIndex = newPeak;
    update();
}

void TimelineWidget::setClickable(bool value) {
    clickable = value;
    setCursor(clickable ? Qt::PointingHandCursor : Qt::ArrowCursor);
    update();
}

void TimelineWidget::setMinimumSpanSeconds(long long seconds) {
    minimumSpan = std::max(0LL, seconds);
    update();
}

std::vector<long long> TimelineWidget::axisTicks(long long span) {
    const long long step = span < 20 * 60 ? 5 * 60 : 10 * 60;
    std::vector<long long> ticks;
    for (long long t = 0; t <= span; t += step) {
        ticks.push_back(t);
    }
    return ticks;
}

QFont TimelineWidget::axisFont() const {
    QFont font = this->font();
    font.setPointSize(UiFont::kList);
    return font;
}

QSize TimelineWidget::sizeHint() const {
    return {400, 130 + titleHeight() + axisHeight()};
}

QSize TimelineWidget::minimumSizeHint() const {
    return {150, 80 + titleHeight() + axisHeight()};
}

namespace {
constexpr double kMaxBarWidth = 40.0;
constexpr int kTickLength = 4;
}  // namespace

int TimelineWidget::axisHeight() const {
    return QFontMetrics(axisFont()).height() + kTickLength + 2;  // ticks and 0:00, 10:00, ...
}

int TimelineWidget::titleHeight() const {
    return QFontMetrics(axisFont()).height() + 2;
}

int TimelineWidget::highestCount() const {
    int highest = 1;
    for (const Timeline::Bucket& bucket : buckets) {
        highest = std::max(highest, bucket.lostCount + bucket.questionCount);
    }
    return highest;
}

long long TimelineWidget::bucketSeconds() const {
    return buckets.size() > 1 ? buckets[1].startSeconds - buckets[0].startSeconds
                              : Timeline::kBucketSeconds;
}

long long TimelineWidget::spanSeconds() const {
    const long long bars = static_cast<long long>(buckets.size()) * bucketSeconds();
    return std::max({bars, minimumSpan, 1LL});
}

QRectF TimelineWidget::plotArea() const {
    // Room on the left for the y-axis numbers ("0" and the highest count).
    const QFontMetrics metrics(axisFont());
    const int gutter = metrics.horizontalAdvance(QString::number(highestCount())) + 10;
    const double left = 4 + gutter;
    // Below the title, with room for half of the top number's height.
    const double top = 4 + titleHeight() + metrics.height() / 2.0 + 2;
    // Room on the right for half of the last x label.
    const double right = width() - 4 - metrics.horizontalAdvance("00:00") / 2.0;
    return QRectF(left, top, std::max(10.0, right - left), height() - top - 4 - axisHeight());
}

int TimelineWidget::barAt(int x) const {
    const QRectF area = plotArea();
    if (buckets.empty() || x < area.left() || x >= area.right()) {
        return -1;
    }
    const double slot = area.width() * bucketSeconds() / spanSeconds();
    const int index = static_cast<int>((x - area.left()) / slot);
    if (index < 0 || index >= static_cast<int>(buckets.size())) {
        return -1;  // the empty part of a live timeline's axis
    }
    return index;
}

void TimelineWidget::paintEvent(QPaintEvent*) {
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    const QRectF area = plotArea();
    // The app's own dark-mode check: this widget's palette can say "dark
    // text" in dark mode, which drew the axis black on a black page.
    const bool dark = UiStyle::isDark();
    const QColor axisColor = dark ? QColor(150, 150, 150) : palette().color(QPalette::Mid);
    const QColor labelColor = dark ? QColor(200, 200, 200) : palette().color(QPalette::PlaceholderText);
    const QColor peakColor = dark ? QColor(235, 235, 235) : palette().color(QPalette::Text);
    const QFont small = axisFont();
    const QFontMetrics metrics(small);
    painter.setFont(small);

    // ---- y-axis: title, 0 and the highest count ----
    const int highest = highestCount();
    painter.setPen(labelColor);
    painter.drawText(QRectF(4, 2, width() - 8, titleHeight()), Qt::AlignLeft | Qt::AlignVCenter,
                     "Signals per minute");
    const double gutterRight = area.left() - 6;
    painter.drawText(QRectF(0, area.bottom() - metrics.height() / 2.0, gutterRight, metrics.height()),
                     Qt::AlignRight | Qt::AlignVCenter, "0");
    if (!buckets.empty()) {
        painter.drawText(QRectF(0, area.top() - metrics.height() / 2.0, gutterRight, metrics.height()),
                         Qt::AlignRight | Qt::AlignVCenter, QString::number(highest));
    }
    painter.setPen(axisColor);
    painter.drawLine(QPointF(area.left(), area.top()), area.bottomLeft());
    painter.drawLine(QPointF(area.left() - 3, area.top()), QPointF(area.left(), area.top()));
    painter.drawLine(area.bottomLeft(), area.bottomRight());

    // ---- x-axis: a tick and a label every 10 minutes (5 if short) ----
    const long long span = spanSeconds();
    for (long long tick : axisTicks(span)) {
        const double x = area.left() + area.width() * tick / span;
        painter.setPen(axisColor);
        painter.drawLine(QPointF(x, area.bottom()), QPointF(x, area.bottom() + kTickLength));
        const QString label = ViewText::formatOffset(tick);
        const double w = metrics.horizontalAdvance(label);
        painter.setPen(labelColor);
        painter.drawText(QRectF(x - w / 2, area.bottom() + kTickLength + 1, w + 2, metrics.height()),
                         Qt::AlignLeft | Qt::AlignVCenter, label);
    }

    // ---- Where the video is: drawn last, over the bars ----
    auto drawPlayhead = [&] {
        if (hasPlayhead && playheadSeconds >= 0 && playheadSeconds <= span) {
            const double x = area.left() + area.width() * playheadSeconds / span;
            painter.setPen(QPen(UiStyle::isDark() ? Qt::white : Qt::black, 2));
            painter.drawLine(QPointF(x, area.top() - 2), QPointF(x, area.bottom()));
        }
    };

    if (buckets.empty()) {
        painter.setFont(font());
        painter.setPen(labelColor);
        painter.drawText(area, Qt::AlignCenter, "No activity yet");
        drawPlayhead();
        return;
    }

    // ---- The bars ----
    const double slot = area.width() * bucketSeconds() / span;
    const double gap = std::min(2.0, slot * 0.15);
    for (std::size_t i = 0; i < buckets.size(); ++i) {
        const Timeline::Bucket& bucket = buckets[i];
        const double x = area.left() + i * slot + gap / 2;
        // At most kMaxBarWidth wide, so a few bars never fill the width.
        const double w = std::clamp(slot - gap, 1.0, kMaxBarWidth);
        const double lostH = area.height() * bucket.lostCount / highest;
        const double questionH = area.height() * bucket.questionCount / highest;
        const bool hovered = clickable && static_cast<int>(i) == hoveredIndex;

        if (hovered) {
            // A soft column behind the bar under the mouse: "click to play".
            painter.setPen(Qt::NoPen);
            QColor shade = palette().color(QPalette::Highlight);
            shade.setAlpha(40);
            painter.setBrush(shade);
            painter.drawRect(QRectF(x, area.top(), w, area.height()));
        }
        painter.setPen(Qt::NoPen);
        painter.setBrush(hovered ? kLostColor.darker(115) : kLostColor);
        painter.drawRect(QRectF(x, area.bottom() - lostH, w, lostH));
        painter.setBrush(hovered ? kQuestionColor.darker(115) : kQuestionColor);
        painter.drawRect(QRectF(x, area.bottom() - lostH - questionH, w, questionH));

        if (static_cast<int>(i) == peakIndex) {
            painter.setBrush(Qt::NoBrush);
            painter.setPen(QPen(peakColor, 2));
            painter.drawRect(QRectF(x, area.top(), w, area.height()));
        }
        if (static_cast<int>(i) == flashIndex && flashStrength > 0) {
            // A bright outline around the whole column: near-white in dark
            // mode (the app's own dark-mode check: this widget's palette
            // can't be trusted to say); in light mode white wouldn't show
            // on the page, so a grey.
            QColor outline = UiStyle::isDark() ? QColor(250, 250, 250) : QColor(120, 120, 120);
            outline.setAlphaF(flashStrength);
            painter.setBrush(Qt::NoBrush);
            painter.setPen(QPen(outline, 3));
            painter.drawRoundedRect(QRectF(x - 3, area.top() - 3, w + 6, area.height() + 6), 3, 3);
        }
    }

    drawPlayhead();
}

void TimelineWidget::mouseMoveEvent(QMouseEvent* event) {
    const int index = barAt(static_cast<int>(event->position().x()));
    if (index != hoveredIndex) {
        hoveredIndex = index;
        update();
    }
    setCursor(clickable && index >= 0 ? Qt::PointingHandCursor : Qt::ArrowCursor);
    if (index < 0) {
        QToolTip::hideText();
        return;
    }
    // Keep the label inside the timeline: near the right edge it opens to
    // the left of the pointer instead of spilling into the next column.
    const QString text = ViewText::formatBucket(buckets[index], bucketSeconds(), index == peakIndex);
    const int labelWidth = QFontMetrics(QToolTip::font()).horizontalAdvance(text) + 24;
    QPoint at = event->globalPosition().toPoint() + QPoint(12, 16);
    const int right = mapToGlobal(QPoint(width(), 0)).x();
    if (at.x() + labelWidth > right) {
        at.setX(std::max(mapToGlobal(QPoint(0, 0)).x(), right - labelWidth));
    }
    QToolTip::showText(at, text, this);
}

void TimelineWidget::leaveEvent(QEvent* event) {
    QWidget::leaveEvent(event);
    if (hoveredIndex != -1) {
        hoveredIndex = -1;
        update();
    }
}

void TimelineWidget::mousePressEvent(QMouseEvent* event) {
    if (!clickable || event->button() != Qt::LeftButton) {
        return;
    }
    const int index = barAt(static_cast<int>(event->position().x()));
    if (index >= 0) {
        emit barClicked(buckets[index].startSeconds, buckets[index].startSeconds + bucketSeconds());
    }
}
