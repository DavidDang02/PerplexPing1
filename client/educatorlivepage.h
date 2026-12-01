// VIEW: a live session as its educator (AppController::Page::EducatorLive).
// Read-only while it runs: the session code to share, the counts, the
// timeline so far, and, side by side, who is connected (left half) and a
// large ticking timer showing how long it has been running with End
// Session under it (right half). End Session (asks first) moves it to
// review.

#pragma once

#include "basepage.h"

class QListWidget;
class QPushButton;
class QTimer;
class TimelineWidget;

class EducatorLivePage : public BasePage {
    Q_OBJECT

public:
    explicit EducatorLivePage(AppController* controller, QWidget* parent = nullptr);

    void refresh() override;
    bool showError(const QString& request, Error error) override;

protected:
    void showEvent(QShowEvent* event) override;  // the timer ticks only while shown
    void hideEvent(QHideEvent* event) override;

private:
    void refreshParticipants();
    void refreshQuestions(const Session& session);  // "Questions so far", newest first
    void updateTimer();  // the elapsed time since the session started
    void showSessionCode();  // the code button's normal text
    void copySessionCode();  // to the clipboard, then "Copied!" for a moment

    QLabel* titleLabel;
    QPushButton* codeButton;  // "Session code: 482913  ⧉"; a click copies the code
    QLabel* codeHint;         // "Click it to copy", and whether it's required to join
    QTimer* copiedTimer;      // puts the button's text back after "Copied!"
    QLabel* statusLabel;
    TimelineWidget* timeline;
    QLabel* participantsLabel;
    QListWidget* participantList;
    QLabel* questionsLabel;    // "Questions so far: 3"
    QListWidget* questionList;
    QLabel* timerLabel;     // "12:34", "1:02:05"
    QLabel* startedLabel;   // "Started at 2:15 PM"
    QTimer* ticker;
    QLabel* endError;
};
