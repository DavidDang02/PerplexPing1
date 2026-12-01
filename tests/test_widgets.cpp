// Small checks of view widgets that need no server: the confirm box's
// buttons, the login page's two modes and the timeline's axis ticks.

#include "doctest.h"

#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>

#include "confirmdialog.h"
#include "loginpage.h"
#include "timelinewidget.h"

namespace {
QPushButton* buttonNamed(QWidget* parent, const QString& text) {
    for (QPushButton* button : parent->findChildren<QPushButton*>()) {
        if (button->text() == text) {
            return button;
        }
    }
    return nullptr;
}
}  // namespace

TEST_CASE("Confirm box: Cancel is the default, the action button is named and red") {
    for (const QString& label : {QString("End Session"), QString("Delete Session"),
                                 QString("Delete Course"), QString("Delete Account"),
                                 QString("Remove Question"), QString("Delete Answer"),
                                 QString("Delete Question")}) {
        QPushButton* action = nullptr;
        QMessageBox* box = makeConfirmBox(nullptr, "Title", "Text", label, true, &action);
        REQUIRE(action != nullptr);
        CHECK(action->text() == label);
        CHECK(box->buttonRole(action) == QMessageBox::DestructiveRole);
        CHECK(action->styleSheet().contains("#d32f2f"));
        QPushButton* cancel = buttonNamed(box, "Cancel");
        REQUIRE(cancel != nullptr);
        CHECK(box->defaultButton() == cancel);
        CHECK(box->escapeButton() == cancel);
        CHECK(box->buttons().size() == 2);
        CHECK(box->text() == "Title");  // the bold first line (macOS shows no window title)
        CHECK(box->informativeText() == "Text");
        CHECK(box->icon() == QMessageBox::Warning);
        delete box;
    }
}

TEST_CASE("Confirm box: a non-destructive action (Publish) is blue, not red") {
    QPushButton* action = nullptr;
    QMessageBox* box = makeConfirmBox(nullptr, "Publish session", "Text", "Publish", false, &action);
    CHECK(box->buttonRole(action) == QMessageBox::AcceptRole);
    CHECK(action->styleSheet().contains("#2563eb"));
    CHECK_FALSE(action->styleSheet().contains("#d32f2f"));
    delete box;
}

TEST_CASE("Login page: Log In mode, Create Account mode and back") {
    LoginPage page;
    page.show();
    QPushButton* logIn = buttonNamed(&page, "Log In");
    QPushButton* create = buttonNamed(&page, "Create Account");
    QPushButton* toCreate = buttonNamed(&page, "New here? Create an account");
    REQUIRE(logIn);
    REQUIRE(create);
    REQUIRE(toCreate);
    QLineEdit* email = nullptr;
    for (QLineEdit* edit : page.findChildren<QLineEdit*>()) {
        if (edit->placeholderText() == "you@scu.edu") {
            email = edit;
        }
    }
    REQUIRE(email);

    // Starts on Log In: no email box, no Create Account button.
    CHECK_FALSE(page.isCreateMode());
    CHECK(logIn->isVisible());
    CHECK_FALSE(create->isVisible());
    CHECK_FALSE(email->isVisible());

    int logins = 0, registers = 0;
    QObject::connect(&page, &LoginPage::loginClicked, [&] { ++logins; });
    QObject::connect(&page, &LoginPage::registerClicked, [&] { ++registers; });

    toCreate->click();
    CHECK(page.isCreateMode());
    CHECK_FALSE(logIn->isVisible());
    CHECK(create->isVisible());
    CHECK(email->isVisible());
    CHECK(toCreate->text() == "Have an account? Log in");
    create->click();
    CHECK(registers == 1);

    // An error shows; switching modes hides it.
    page.showError(Error::WrongLogin);
    toCreate->click();
    CHECK_FALSE(page.isCreateMode());
    CHECK(toCreate->text() == "New here? Create an account");
    logIn->click();
    CHECK(logins == 1);

    // Logging out puts it back on Log In.
    page.setCreateMode(true);
    page.clearFields();
    CHECK_FALSE(page.isCreateMode());
}

TEST_CASE("Timeline: x-axis ticks every 10 minutes, every 5 under 20 minutes") {
    using V = std::vector<long long>;
    CHECK(TimelineWidget::axisTicks(10 * 60) == V{0, 300, 600});
    CHECK(TimelineWidget::axisTicks(19 * 60) == V{0, 300, 600, 900});
    CHECK(TimelineWidget::axisTicks(20 * 60) == V{0, 600, 1200});
    CHECK(TimelineWidget::axisTicks(75 * 60) == V{0, 600, 1200, 1800, 2400, 3000, 3600, 4200});
}
