// VIEW: the navigation bar across the top of every page after login
// (MainWindow shows it above the BasePages and hides it on the login page).
//
//   PerplexPing                Educator View       [people] [bell] [user]
//   ---------------------------------------------------------------------
//   My Courses › CSCI 187 › Lecture 5                  [cog Course settings]
//
//   * "PerplexPing" goes home to My Courses (AppController::goHome).
//   * In the middle, "Educator View" or "Student View" inside a course
//     (and its sessions); nothing on My Courses.
//   * The people icon, inside a course (and its sessions), lists who is in
//     it with their role: the educator first, then the students by name.
//   * The bell opens the notifications menu (see below).
//   * The second row shows only inside a course (and its sessions):
//     - The path (breadcrumbs) where you are. Each earlier step is a link:
//       "My Courses" goes home, the course's name goes back to the course
//       (leaveSession). The last step is where you are, not a link.
//     - At the right, the cog opens CourseSettingsMenu, because the
//       settings belong to this course: the course's settings and its
//       notifications (educator, "Course settings"), or which of its
//       notifications to get (student, "Notification settings").
//   * The bell opens the notifications menu: students joining (educator)
//     and sessions being published (student), newest first. A red badge
//     counts the unread ones; they count as read once the menu closes.
//     Clicking one goes to its course or session.
//   * The user icon opens the account menu: name, email, an Account
//     Management button (opens AccountDialog: email, password, delete
//     account) and a red Log Out.
//
// Like the pages, it keeps no copy of anything: it redraws from
// AppController's getters on stateChanged / notificationsChanged.

#pragma once

#include <QFrame>

#include "appcontroller.h"

class AccountDialog;
class CourseSettingsMenu;
class QHBoxLayout;
class QLabel;
class QListWidget;
class QPushButton;
class QToolButton;
class QTreeWidget;

class NavBar : public QFrame {
    Q_OBJECT

public:
    explicit NavBar(AppController* controller, QWidget* parent = nullptr);

    void refresh();  // the user menu and the bell badge
    // A failed request sent from Account Management (email, password,
    // delete account) or the cog's menu (course settings): shows it there
    // and returns true; false otherwise.
    bool showError(const QString& request, Error error);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;
    void changeEvent(QEvent* event) override;  // redraw the icons when the palette changes

private:
    QFrame* makePopup();
    // Under `anchor`, kept inside the app's window (narrowed and shortened
    // if the window is small). Closed again when the app loses focus or the
    // window moves or resizes (hidePopups).
    void showPopup(QFrame* popup, QWidget* anchor);
    void hidePopups();
    void refreshNotifications();
    void refreshMembers();  // the people list, from the open course
    void refreshPageControls();  // the role in the middle and the course row
    void refreshCrumbs();        // the path in the course row
    void updateIcons();

    AppController* controller;

    QPushButton* brandButton;
    QLabel* viewLabel;
    QToolButton* membersButton = nullptr;   // the people list
    QWidget* courseRow;                     // the second row, inside a course
    QHBoxLayout* crumbsLayout;              // the path, rebuilt when it changes
    QString shownCrumbs;                    // what the path shows now
    QToolButton* settingsButton = nullptr;  // the cog, at the course row's right
    QToolButton* bellButton = nullptr;  // null until the constructor makes them:
    QToolButton* userButton = nullptr;  // setStyleSheet calls changeEvent first

    CourseSettingsMenu* settingsMenu;

    // People menu.
    QFrame* membersPopup;
    QLabel* membersCountLabel;
    QTreeWidget* membersList;

    // Bell menu.
    QFrame* bellPopup;
    QListWidget* notificationList;
    QLabel* noNotificationsLabel;
    QPushButton* clearButton;

    // User menu.
    QFrame* userPopup;
    QLabel* nameLabel;
    QLabel* emailLabel;
    QPushButton* accountButton;     // "Account Management"
    AccountDialog* accountDialog;
    QPushButton* logoutButton;
};
