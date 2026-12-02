// VIEW: the confusion timeline. One bar per Timeline::Bucket (Lost pings in
// red, questions stacked on top in blue); the peak bar is outlined. Hovering
// a bar shows its numbers (and tints it when bars are clickable); clicking
// one emits barClicked with the seconds into the session where it starts
// and ends (the page passes the start to AppController::jumpTo, and flashes
// the questions asked in that span). A vertical line shows
// where the video is (setPlayhead), and flashAt briefly outlines one bar
// (feedback for a question click). Draws only what it is handed.
//
//   Signals per minute
//    4 |        #
//      |   #    #  #
//    0 +---+----+----+----+--
//      0:00  10:00  20:00  30:00
//
// The x-axis has a tick and label every 10 minutes (every 5 under 20
// minutes); the y-axis shows 0 and the tallest bar's count.

#pragma once

#include <functional>
#include <vector>

#include <QWidget>

class QVariantAnimation;

#include "filters.h"

class TimelineWidget : public QWidget {
    Q_OBJECT

public:
    explicit TimelineWidget(QWidget* parent = nullptr);

    // `peakIndex` from Timeline::getPeakIndex (-1 for none).
    void setBuckets(const std::vector<Timeline::Bucket>& buckets, int peakIndex);
    // false: no hand cursor, no clicks (the educator's live view).
    void setClickable(bool clickable);
    // The x-axis covers at least this many seconds (the live view: 10
    // minutes), so the first bars of a new session stay thin. 0 = just the bars.
    void setMinimumSpanSeconds(long long seconds);
    // The tick marks along the x-axis, in seconds into the session, for a
    // timeline `spanSeconds` long: every 10 minutes, or every 5 under 20.
    static std::vector<long long> axisTicks(long long spanSeconds);
    // A small key for the bars' colours: "■ Lost pings  ■ Questions". Put it
    // by the timeline's heading.
    static QWidget* makeLegend(QWidget* parent);

    // The line where the video is, `sessionSeconds` into the session (not
    // drawn outside the x-axis). clearPlayhead() removes it.
    void setPlayhead(double sessionSeconds);
    void clearPlayhead();
    // Outlines the bar holding this moment, flashing twice (kFlashMs).
    void flashAt(long long sessionSeconds);
    static constexpr int kFlashMs = 1200;
    // The flash itself, shared with the question list so both pulse in
    // step: (re)starts `animation` (made on first use, owned by `owner`),
    // calls onStrength(0..1) each frame (two soft pulses over kFlashMs) and
    // onDone at the end.
    static void startFlash(QVariantAnimation*& animation, QObject* owner,
                           std::function<void(double)> onStrength, std::function<void()> onDone);

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

signals:
    // The bar covers [sessionSeconds, endSeconds).
    void barClicked(long long sessionSeconds, long long endSeconds);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void leaveEvent(QEvent* event) override;

private:
    int axisHeight() const;
    int titleHeight() const;  // "Signals per minute" above the bars
    int highestCount() const;
    long long bucketSeconds() const;
    long long spanSeconds() const;  // what the x-axis covers
    QFont axisFont() const;
    int barAt(int x) const;  // -1 if none
    QRectF plotArea() const;

    std::vector<Timeline::Bucket> buckets;
    int peakIndex = -1;
    bool clickable = true;
    long long minimumSpan = 0;
    int hoveredIndex = -1;
    bool hasPlayhead = false;
    double playheadSeconds = 0;
    int flashIndex = -1;       // the bar being flashed, -1 for none
    double flashStrength = 0;  // 0..1, how visible the outline is right now
    QVariantAnimation* flashAnimation = nullptr;
};
