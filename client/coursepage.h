// VIEW: one course (AppController::Page::Course). Everyone sees:
//   * Join Live Session: a Join button for the course's live session, or the
//     grey line "No lecture is live right now." when there isn't one. If the educator
//     requires the session code, a student types it next to Join,
//   * Past Sessions: the ended ones as cards (with a search box); click one
//     to open it.
// The course's educator also sees the
// course code, starts a session, and renames or deletes sessions from a
// card's "⋯" menu (or a right-click on it). The
// course's settings are under the cog at the right of the row below the
// navigation bar (NavBar: "Course settings", CourseSettingsMenu).
// Which parts show is decided by getRole(); the server checks it again.

#pragma once

#include "basepage.h"

class QCheckBox;
class QGroupBox;
class QLineEdit;
class QListWidgetItem;
class CardList;
class QPushButton;
class QTimer;

class CoursePage : public BasePage {
    Q_OBJECT

public:
    explicit CoursePage(AppController* controller, QWidget* parent = nullptr);

    void refresh() override;
    bool showError(const QString& request, Error error) override;

private:
    int selectedSessionId() const;  // 0 if none
    void openSelected();
    void joinLiveSession();
    void refreshLiveSession(const CourseDetail& detail);  // the Join button and its label
    void copyCourseCode();
    void showCourseCode();  // the button's normal text
    // The "⋯" menu of a session card: Rename… and Delete….
    void showSessionMenu(QListWidgetItem* item, const QPoint& globalPos);
    void renameSelected();
    void deleteSelected();
    void onNotice(AppController::Notice notice);

    int shownCourseId = 0;  // the page was last drawn for this course

    QLabel* titleLabel;
    QLabel* createdLabel;  // "Course created on November 15, 2026"
    QWidget* codeRow;          // educator only
    QPushButton* codeButton;   // "Course code: K7M2QX"; a click copies the code
    QTimer* copiedTimer;       // puts the button's text back after "Copied!"

    QGroupBox* startBox;
    QLineEdit* sessionNameEdit;
    QCheckBox* requireCodeBox;  // students must type the session code to join
    QLabel* startError;

    QPushButton* joinButton;   // "Join", shown only while a session is live
    QLabel* noLiveLabel;       // "No lecture is live right now."
    QLabel* liveLabel;         // the live session's name and start time
    int liveSessionId = 0;     // what Join opens (0 = none)
    bool needsCode = false;    // Join sends the typed code (joinSession), not openSession
    QLineEdit* joinCodeEdit;   // the session code, shown only when needsCode
    QLabel* joinError;

    QLineEdit* searchEdit;
    CardList* sessionList;
    QLabel* emptyLabel;
    QLabel* sessionError;
};
