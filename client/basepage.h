// VIEW: what every page after login has in common. A page:
//   * redraws itself from AppController's getters in refresh() (MainWindow
//     calls it on pageChanged and stateChanged; a page keeps no copy of
//     courses or sessions),
//   * calls a controller slot when the user does something,
//   * shows a failed request next to the box it came from (showError),
//   * asks before anything destructive (confirm).

#pragma once

#include <QLabel>
#include <QString>
#include <QWidget>

#include "appcontroller.h"
#include "error.h"
#include "uifonts.h"

class BasePage : public QWidget {
    Q_OBJECT

public:
    explicit BasePage(AppController* controller, QWidget* parent = nullptr);

    // Redraw everything from the controller's getters.
    virtual void refresh() = 0;

    // A request from this page failed. Show the error next to its box and
    // return true, or return false to let MainWindow show it in the status
    // line.
    virtual bool showError(const QString& request, Error error);

    // Hide every error label on the page (called when the page is shown).
    virtual void clearErrors();

protected:
    // A hidden red label for errors, styled like the login page's.
    QLabel* makeErrorLabel();
    static void setError(QLabel* label, Error error);
    static void clearError(QLabel* label);
    // Shows a message the page itself found (not a server Error) in an
    // error label, e.g. "Type a course code first."
    static void setErrorText(QLabel* label, const QString& text);
    // A bold heading label (UiFont::kSubheading for a section inside a page).
    QLabel* makeHeading(const QString& text, int pointSize = UiFont::kHeading);
    // "Are you sure?" box with Cancel and a red button named `actionLabel`;
    // true only when that button is clicked. Required before every
    // destructive slot (CONTRACT.md 7, step 6). See confirmDestructive().
    bool confirm(const QString& title, const QString& text, const QString& actionLabel,
                 bool destructive = true);
    // Asks for a longer text (editing a question or an answer) in a dialog
    // wide enough to read it: a multi-line box that wraps. `ok` is false on
    // Cancel.
    QString askForText(const QString& title, const QString& label, const QString& text, bool* ok);

    AppController* controller;

private:
    QList<QLabel*> errorLabels;
};
