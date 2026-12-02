// VIEW: the app's font sizes, in points, in one place (and, in UiStyle,
// the shared widget styles). kBody is the default text size; only kList,
// for long wrapped question text, is smaller.
// applyTo() makes kBody the default for every widget, dialog and tooltip,
// so only text that should be larger sets a size.

#pragma once

#include <QApplication>
#include <QFont>
#include <QGroupBox>
#include <QTimer>
#include <QToolTip>
#include <QWidget>

namespace UiFont {

constexpr int kList = 18;        // long wrapped list text (the session page's questions)
constexpr int kBody = 20;        // labels, buttons, boxes, lists, hints, tooltips
constexpr int kSubheading = 22;  // bold: "Sessions", "Questions", ...
constexpr int kHeading = 26;     // bold: page titles ("My Courses", a course's name)
constexpr int kLarge = 28;       // the I'm Lost button
constexpr int kBrand = 32;       // "PerplexPing" in the nav bar and on the login page

inline void applyTo(QApplication& app) {
    QFont font = app.font();
    font.setPointSize(kBody);
    QApplication::setFont(font);
    QToolTip::setFont(font);
}

// Makes every titled box (QGroupBox) under `root` show its title like a
// sub-heading (kSubheading, bold) while what's inside stays body text. Qt
// draws a box's title in the box's own font, which its children would
// otherwise inherit, so the children get the body font back. Call it at the
// end of a constructor, once the boxes and their contents exist.
inline void styleSectionTitles(QWidget* root) {
    QFont title = QApplication::font();
    title.setPointSize(kSubheading);
    title.setBold(true);
    QFont body = QApplication::font();
    body.setPointSize(kBody);  // set both explicitly, or the children would
    body.setBold(false);       // still inherit the title's size and weight
    for (QGroupBox* box : root->findChildren<QGroupBox*>()) {
        if (box->title().isEmpty()) {
            continue;
        }
        box->setFont(title);
        for (QWidget* child : box->findChildren<QWidget*>(Qt::FindDirectChildrenOnly)) {
            const auto* inner = qobject_cast<QGroupBox*>(child);
            if (!inner || inner->title().isEmpty()) {
                child->setFont(body);  // a titled inner box gets its own turn
            }
        }
    }
}

}  // namespace UiFont

namespace UiStyle {

// A solid red button for actions that log out or destroy something (Log Out,
// Delete Course…). Darker red on hover and while pressed.
inline const char* const kDangerButton =
    "QPushButton { background-color: #d32f2f; color: white; font-weight: 600;"
    " border: none; border-radius: 6px; padding: 8px 16px; }"
    "QPushButton:hover { background-color: #b71c1c; }"
    "QPushButton:pressed { background-color: #8e1414; }";

// Text fields that read clearly in both light and dark mode: a visible
// border and room inside. Built from palette() colors, so it follows the system theme. Set on
// the main window by applyTo(). (Not on QApplication: an app-wide style
// sheet makes Qt drop the app font for widgets that have their own style
// sheet, so many labels shrank back to 13 pt.)
inline const char* const kInputs =
    "QLineEdit { border: 1px solid palette(placeholder-text); border-radius: 6px;"
    " padding: 6px 10px; background-color: palette(base); color: palette(text); }"
    "QLineEdit:focus { border: 2px solid palette(highlight); padding: 5px 9px; }"
    "QPlainTextEdit { border: 1px solid palette(placeholder-text); border-radius: 6px;"
    " padding: 4px 6px; background-color: palette(base); color: palette(text); }"
    "QPlainTextEdit:focus { border: 2px solid palette(highlight); padding: 3px 5px; }"
    "QLineEdit:disabled, QPlainTextEdit:disabled { color: palette(placeholder-text);"
    " border-color: palette(mid); }";

// Check boxes: unchecked a white box (the base color in dark mode) with a
// grey border; checked a blue box with a white checkmark (:/icons/check.svg);
// disabled, both faded. The blue is fixed, because palette(highlight) turns
// a dim gray-blue whenever the window isn't the active one.
inline const char* const kCheckBoxes =
    "QCheckBox { spacing: 8px; }"
    "QCheckBox::indicator { width: 18px; height: 18px; border: 2px solid #9aa0a6;"
    " border-radius: 4px; background-color: %1; }"
    "QCheckBox::indicator:hover { border-color: #2563eb; }"
    "QCheckBox::indicator:checked { background-color: #2563eb; border-color: #2563eb;"
    " image: url(:/icons/check.svg); }"
    "QCheckBox::indicator:disabled { border-color: rgba(154, 160, 166, 0.45);"
    " background-color: transparent; }"
    "QCheckBox::indicator:checked:disabled { background-color: rgba(37, 99, 235, 0.35);"
    " border-color: rgba(37, 99, 235, 0.0); }"
    "QCheckBox:disabled { color: rgba(128, 128, 128, 0.6); }";

// The app has three button styles: kPrimaryButton (solid blue, the main
// action), kButtons (secondary: a 1 px outline) and kDangerButton (solid
// red, destroys something).
//
// kButtons is every other button (Rename…, Edit Answer…, Close, ...): a
// clean outlined button, so it reads as the secondary choice next to a
// solid blue kPrimaryButton. Built from palette() colors (white with a
// subtle gray border in light mode, the dark base color in dark mode), and
// part of the main window's style sheet, so every plain button gets it.
// Disabled: the same solid outline, with text and border clearly faded.
// Buttons with their own style (kPrimaryButton, kDangerButton, ...) keep it.
inline const char* const kButtons =
    "QPushButton { border: 1px solid palette(placeholder-text); border-radius: 6px;"
    " padding: 7px 16px; background-color: palette(base); color: palette(text); }"
    "QPushButton:hover { border-color: palette(highlight); color: palette(highlight); }"
    "QPushButton:pressed { background-color: palette(midlight); }"
    "QPushButton:disabled { color: rgba(128, 128, 128, 0.5); background-color: transparent;"
    " border: 1px solid rgba(128, 128, 128, 0.3); }";

// A button that looks like a link ("New here? Create an account").
inline const char* const kLinkButton =
    "QPushButton { border: none; background: transparent; padding: 2px 4px;"
    " color: #2563eb; }"
    "QPushButton:hover { text-decoration: underline; }";

// The nav bar's icon buttons (people, settings, bell, account): no box,
// a soft round highlight under the mouse.
inline const char* const kIconButton =
    "QToolButton { border: none; border-radius: 8px; padding: 6px; background: transparent; }"
    "QToolButton:hover { background-color: rgba(128, 128, 128, 0.18); }"
    "QToolButton:pressed { background-color: rgba(128, 128, 128, 0.32); }";

// The main action of a page or box (Log In, Join, Start Session, Send
// Question, Post Answer, ...): solid blue, so it stands out from the plain
// buttons around it. Gray and flat while disabled.
inline const char* const kPrimaryButton =
    "QPushButton { background-color: #2563eb; color: white; font-weight: 600;"
    " border: none; border-radius: 6px; padding: 8px 18px; }"
    "QPushButton:hover { background-color: #1d4ed8; }"
    "QPushButton:pressed { background-color: #1e40af; }"
    "QPushButton:disabled { background-color: palette(mid); color: palette(placeholder-text); }";

// The student's I'm Lost button: big, blue (like the main buttons) and impossible to miss.
inline const char* const kLostButton =
    "QPushButton { background-color: #2563eb; color: white; font-weight: 700;"
    " border: none; border-radius: 10px; }"
    "QPushButton:hover { background-color: #1d4ed8; }"
    "QPushButton:pressed { background-color: #1e40af; }"
    "QPushButton:disabled { background-color: palette(mid); color: palette(placeholder-text); }";

// True when the system is in dark mode (the window background is dark).
inline bool isDark() {
    return QApplication::palette().color(QPalette::Window).lightness() < 128;
}

// The red error box (and the green "done" box) used next to forms. Light
// mode: pale red with dark red text. Dark mode: a dark tinted background
// with light text, instead of a bright pink box glaring out of a dark
// window. Use setErrorBox()/setSuccessBox() so the box follows a later
// switch between light and dark mode (watchTheme()).
inline QString errorBox() {
    return isDark() ? "color: #fecaca; background-color: #4c1414; border: 1px solid #dc2626;"
                      " border-radius: 6px; padding: 6px;"
                    : "color: #9b1c1c; background-color: #fdecec; border: 1px solid #e3a5a5;"
                      " border-radius: 6px; padding: 6px;";
}
inline QString successBox() {
    return isDark() ? "color: #bbf7d0; background-color: #133d1f; border: 1px solid #16a34a;"
                      " border-radius: 6px; padding: 6px;"
                    : "color: #1b5e20; background-color: #e8f5e9; border: 1px solid #a5d6a7;"
                      " border-radius: 6px; padding: 6px;";
}

// A neutral box for plain information ("You're logged out.").
inline QString infoBox() {
    return isDark() ? "color: #e5e7eb; background-color: #2a2d33; border: 1px solid #4b5563;"
                      " border-radius: 6px; padding: 6px;"
                    : "color: #1f2937; background-color: #f1f3f5; border: 1px solid #ced4da;"
                      " border-radius: 6px; padding: 6px;";
}

// The kinds of box: "error", "success" or "info".
inline QString boxStyle(const QString& kind) {
    return kind == "error" ? errorBox() : kind == "info" ? infoBox() : successBox();
}

// Gives `widget` the box style of `kind` ("error", "success", "info"), plus
// any `extra` style, and remembers it, so watchTheme() can redo it for the
// other mode.
inline void setBoxKind(QWidget* widget, const QString& kind, const QString& extra = QString()) {
    widget->setProperty("uiBox", kind);
    widget->setProperty("uiBoxExtra", extra);
    widget->setStyleSheet(boxStyle(kind) + extra);
}
inline void setBox(QWidget* widget, bool isError, const QString& extra = QString()) {
    setBoxKind(widget, isError ? "error" : "success", extra);
}
inline void setErrorBox(QWidget* widget, const QString& extra = QString()) {
    setBox(widget, true, extra);
}
inline void setSuccessBox(QWidget* widget) {
    setBox(widget, false);
}

// The main window's style sheet: text fields, check boxes and plain buttons.
inline QString windowSheet() {
    return QString(kInputs) + QString(kCheckBoxes).arg(isDark() ? "palette(base)" : "white") +
           kButtons;
}

// Sets windowSheet() on a window (the main window, Account Management), and
// marks it so watchTheme() builds the sheet again for the other mode.
inline void applyTo(QWidget* window) {
    window->setProperty("uiWindowSheet", true);
    window->setStyleSheet(windowSheet());
}

// Qt works out a style sheet's palette() colors once, when it is set, so a
// window opened in dark mode kept dark text boxes after the Mac switched to
// light mode. This sets every style sheet again whenever the system colors
// change, and redoes the error and success boxes for the new mode.
class ThemeWatcher : public QObject {
public:
    using QObject::QObject;

    static void restyleAll() {
        for (QWidget* widget : QApplication::allWidgets()) {
            const QString box = widget->property("uiBox").toString();
            if (!box.isEmpty()) {
                setBoxKind(widget, box, widget->property("uiBoxExtra").toString());
            } else if (widget->property("uiWindowSheet").toBool()) {
                widget->setStyleSheet(windowSheet());
            } else if (!widget->styleSheet().isEmpty()) {
                widget->setStyleSheet(widget->styleSheet());
            }
        }
    }

protected:
    bool eventFilter(QObject* watched, QEvent* event) override {
        if (watched == qApp && (event->type() == QEvent::ApplicationPaletteChange ||
                                event->type() == QEvent::ThemeChange) && !pending) {
            pending = true;  // one pass for the burst of events a switch sends
            QTimer::singleShot(0, this, [this] {
                pending = false;
                restyleAll();
            });
        }
        return QObject::eventFilter(watched, event);
    }

private:
    bool pending = false;
};

// Call once, after the QApplication exists.
inline void watchTheme(QApplication& app) {
    app.installEventFilter(new ThemeWatcher(&app));
}

}  // namespace UiStyle
