// VIEW: the app's one window. Shows the navigation bar (NavBar) across the
// top after login, and the page AppController asks for
// (pageChanged) in a stack, a connection banner when the server can't be
// reached, and each notice or error in the status banner near the top. When the educator
// ends the live session a student is in, a full-window message says so,
// with one large "Return to course" button (the course page underneath).
//
// Each page is its own widget (LoginPage, then the BasePage subclasses).
// On pageChanged and stateChanged the current page redraws itself from the
// controller's getters; a failed request is shown next to its box on the
// current page, or in the status banner if the page has no box for it.

#pragma once

#include <QHash>
#include <QLabel>
#include <QMainWindow>
#include <QStackedWidget>
#include <QTimer>

#include "appcontroller.h"

class BasePage;
class LoginPage;
class NavBar;
class SessionViewerPage;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(AppController* controller, QWidget* parent = nullptr);

    // How long a message stays before it hides itself: a green "done"
    // message long enough to read, a grey info one shorter. (An error stays.)
    static constexpr int kSuccessHideMs = 10000;
    static constexpr int kStatusHideMs = 4000;
    // The status toast's widest; it sits at the page's bottom left.
    static constexpr int kToastWidth = 560;
    // The status banner's text ("" while hidden), for the tests.
    QString statusText() const;

protected:
    void resizeEvent(QResizeEvent* event) override;  // keeps the overlay over the whole window

private:
    void showPage(AppController::Page page);
    void showSessionEnded();  // the full-window "Your educator has ended the session"
    BasePage* currentPage() const;  // nullptr on the login page
    // The status toast at the bottom left: a notice (green done, grey info) or an
    // error (red), with an X to dismiss it. Hidden while there's nothing to
    // say. `kind`: "success", "error" or "info".
    void showStatus(const QString& text, const QString& kind);
    void clearStatus();
    void styleStatusBox();  // the box's colors for statusKind
    void placeStatusBox();  // over the top of the page; it takes no space of its own

    AppController* controller;
    NavBar* navBar;   // hidden on the login page
    QStackedWidget* stack;
    QLabel* banner;   // "Can't reach the server" while disconnected
    QTimer* bannerDelay;  // the banner waits this long, so startup and blips don't flash it
    QFrame* statusBox;  // the bordered box around the status line and its X
    QLabel* status;   // the last notice or error
    QString statusKind;  // "success", "error" or "info"; "" while hidden
    QTimer* statusTimer;  // hides a done message after kSuccessHideMs, info after kStatusHideMs
    QFrame* endedOverlay;  // "Your educator has ended the session" + Return to course
    LoginPage* loginPage;
    SessionViewerPage* viewerPage;
    QHash<AppController::Page, QWidget*> pages;
};
