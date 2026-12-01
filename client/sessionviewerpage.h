// VIEW: an ended session (AppController::Page::SessionViewer). For the
// educator it is the review page (in review) and stays editable after
// publishing; for students it opens once published.
//
// Left: the confusion timeline (click a bar to play that moment) and the
// video player. The educator also gets the Recording card: Find recording
// from the course's linked Panopto folder (a one-time setup card links it),
// or paste a link + "session starts at"; and Publish.
// Right: the questions with their answers (search box + "Unanswered only"),
// clicking a question plays its moment, and an answer box. Who may answer,
// edit or delete is decided by the server; the page offers the buttons
// that make sense for getRole() and the user's own items.

#pragma once

#include "basepage.h"

#include <QUrl>

class QCheckBox;
class QEvent;
class QGroupBox;
class QLineEdit;
class QPlainTextEdit;
class QPushButton;
class QTreeWidget;
class QTreeWidgetItem;
class QVBoxLayout;
class TimelineWidget;
class VideoPlayer;

class SessionViewerPage : public BasePage {
    Q_OBJECT

public:
    explicit SessionViewerPage(AppController* controller, QWidget* parent = nullptr);

    void refresh() override;
    bool showError(const QString& request, Error error) override;
    void play(const QUrl& url);  // AppController::playRecording

private:
    void refreshRecordingCard(const Session& session, bool educator);
    void refreshQuestions(const Session& session, bool educator);
    void updateButtons();
    int selectedQuestionId() const;  // the question, or the question of the selected answer
    int selectedAnswerId() const;    // 0 unless an answer row is selected
    void onItemClicked(QTreeWidgetItem* item);
    void editAnswer();
    void deleteAnswer();
    void deleteQuestion();
    void onNotice(AppController::Notice notice);
    // Re-wraps the question rows for the list's width and makes the list
    // exactly as tall as its rows, so no empty gap sits under it.
    void fitQuestionList();
    bool eventFilter(QObject* watched, QEvent* event) override;

    int shownSessionId = 0;

    QLabel* titleLabel;
    QLabel* statusLabel;
    QPushButton* publishButton;
    QLabel* publishError;

    QVBoxLayout* leftLayout;  // timeline, video and the Recording box
    TimelineWidget* timeline;
    QLabel* peakLabel;
    VideoPlayer* player;
    QLabel* playerHint;  // under the video: "Paused at the first Lost press or question..."

    // Recording card (educator).
    QGroupBox* recordingBox;
    QLabel* recordingLabel;
    QPushButton* removeRecordingButton;
    QPushButton* changeRecordingButton;  // shows changeArea when a recording is attached
    QWidget* changeArea;                 // setup, Find recording and paste a link
    bool changingRecording = false;
    QGroupBox* setupBox;  // shown while the course has no Panopto folder
    QLineEdit* lectureLinkEdit;
    QLabel* folderLabel;
    QPushButton* findButton;
    QLineEdit* urlEdit;
    QLineEdit* startsAtEdit;
    QLabel* recordingError;

    // Questions.
    QLineEdit* searchEdit;
    QCheckBox* unansweredBox;
    QTreeWidget* questionTree;
    QLabel* emptyLabel;
    QPushButton* deleteQuestionButton;
    QPushButton* editAnswerButton;
    QPushButton* deleteAnswerButton;
    QPlainTextEdit* answerEdit;
    QPushButton* answerButton;
    QLabel* questionError;
};
