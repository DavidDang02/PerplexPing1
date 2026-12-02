// VIEW: the dropdown under the cog in the navigation bar's course row, shown inside a course
// (its page and its sessions). It acts on the open course.
//
//   +--------------------------------------------------+
//   | Course Settings                  (educator only) |
//   | Change course name                               |
//   | [Course name                                   ] |
//   | [x] Anonymous: ...                               |
//   | [ ] Questions shared: ...                        |
//   | [Save Settings]               [Delete Course...] |
//   | ------------------------------------------------ |
//   | Notifications                                    |
//   | [x] Session went live               (students)   |
//   | [x] Session published               (students)   |
//   | [x] Your questions answered         (students)   |
//   | [x] Student joined the course       (educator)   |
//   | [x] Student joined a live session   (educator)   |
//   | [x] Question unanswered for 24 h    (educator)   |
//   +--------------------------------------------------+
//
// Course settings are saved with Save Settings (the server checks the
// educator again). The notification boxes apply as soon as they are
// clicked, for this user and course (AppController::setNotificationSettings).

#pragma once

#include <string>
#include <tuple>

#include <QFrame>

#include "appcontroller.h"

class QCheckBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QWidget;

class CourseSettingsMenu : public QFrame {
    Q_OBJECT

public:
    // A Qt::Popup: it closes by itself on a click anywhere else.
    explicit CourseSettingsMenu(AppController* controller, QWidget* parent);

    // Redraw from the open course (on stateChanged and before showing).
    void refresh();
    // A failed Save Settings or Delete Course sent from here: shows it and
    // returns true while the menu is open; false otherwise.
    bool showError(const QString& request, Error error);

private:
    void fillSettings(const Course& course);
    void save();
    void deleteCourse();
    void saveNotifications();

    AppController* controller;

    int shownCourseId = 0;  // the boxes were last filled for this course
    // The course's name, anonymous, questions shared when the boxes were last
    // filled. refresh() fills them again only when the server's values change,
    // so edits not yet saved survive a redraw.
    std::tuple<std::string, bool, bool> shownSettings;

    QWidget* courseSection;  // educator only
    QLineEdit* courseNameEdit;
    QCheckBox* anonymousBox;
    QCheckBox* sharedBox;
    QPushButton* saveButton;
    QPushButton* deleteButton;
    QLabel* settingsError;

    QCheckBox* sessionPostedBox;
    QCheckBox* answeredBox;
    QCheckBox* joinedBox;       // educator: students joining the live session
    QCheckBox* sessionLiveBox;  // students: a session went live
    QCheckBox* joinedCourseBox; // educator: students joining the course
    QCheckBox* unansweredBox;   // educator: a question unanswered for 24 hours
};
