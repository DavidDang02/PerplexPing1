#include "mainwindow.h"

#include <algorithm>

#include <QHBoxLayout>
#include <QPushButton>
#include <QRegularExpression>
#include <QToolButton>
#include <QResizeEvent>
#include <QVBoxLayout>

#include "coursepage.h"
#include "coursespage.h"
#include "educatorlivepage.h"
#include "loginpage.h"
#include "navbar.h"
#include "protocol.h"
#include "sessionviewerpage.h"
#include "studentlivepage.h"
#include "uifonts.h"
#include "viewtext.h"

namespace {
// How long the app may be disconnected before the banner shows. Connecting
// at startup takes a moment; without this the banner flashes every launch.
constexpr int kBannerDelayMs = 3000;

// Notices that just say what happened to you rather than confirming
// something you did: shown in the neutral box, not the green one.
bool isInfoNotice(AppController::Notice notice) {
    using N = AppController::Notice;
    switch (notice) {
        case N::LoggedOut:
        case N::SessionJoined:
        case N::SessionEndedByEducator:
        case N::EducatorJoined:
        case N::LoggedOutElsewhere:
        case N::Reconnected:
            return true;
        default:
            return false;
    }
}
}  // namespace

MainWindow::MainWindow(AppController* controller, QWidget* parent)
    : QMainWindow(parent), controller(controller) {
    setWindowTitle("PerplexPing");
    resize(1440, 960);  // room for 20 pt text

    auto* central = new QWidget(this);
    auto* layout = new QVBoxLayout(central);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);

    navBar = new NavBar(controller, central);
    layout->addWidget(navBar);

    banner = new QLabel(ViewText::getErrorText(Error::ServerUnreachable), central);
    banner->setAlignment(Qt::AlignCenter);
    UiStyle::setErrorBox(banner, " font-weight: 600; border-radius: 0;");
    banner->hide();  // shown only if still disconnected after kBannerDelayMs
    layout->addWidget(banner);
    bannerDelay = new QTimer(this);
    bannerDelay->setSingleShot(true);
    bannerDelay->setInterval(kBannerDelayMs);
    connect(bannerDelay, &QTimer::timeout, banner, [this] {
        banner->setVisible(!this->controller->isConnected());
    });
    if (!controller->isConnected()) {
        bannerDelay->start();  // the first connection is usually up well before this
    }

    // ---- The status box: the last notice or error, near the top of the
    // page content so it isn't missed (green done, red error, grey info),
    // with an X to dismiss it ----
    statusBox = new QFrame(central);
    statusBox->setObjectName("StatusBox");
    auto* statusLayout = new QHBoxLayout(statusBox);
    statusLayout->setContentsMargins(12, 6, 6, 6);
    status = new QLabel(statusBox);
    status->setWordWrap(true);
    status->setTextInteractionFlags(Qt::TextSelectableByMouse);
    statusLayout->addWidget(status, 1);
    auto* dismissButton = new QToolButton(statusBox);
    dismissButton->setObjectName("DismissStatus");
    dismissButton->setText("✕");
    dismissButton->setToolTip("Dismiss");
    dismissButton->setCursor(Qt::PointingHandCursor);
    dismissButton->setAutoRaise(true);
    statusLayout->addWidget(dismissButton, 0, Qt::AlignTop);
    connect(dismissButton, &QToolButton::clicked, this, &MainWindow::clearStatus);
    // It floats as a small toast at the bottom left of the page (the main
    // buttons, Publish and End Session, are at the bottom right)
    // (placeStatusBox) instead of taking a row in the layout, so showing or
    // hiding it neither moves nor covers the page's title.
    statusBox->hide();
    statusTimer = new QTimer(this);
    statusTimer->setSingleShot(true);
    connect(statusTimer, &QTimer::timeout, this, &MainWindow::clearStatus);

    stack = new QStackedWidget(central);
    layout->addWidget(stack, 1);
    setCentralWidget(central);

    loginPage = new LoginPage(stack);
    pages.insert(AppController::Page::Login, loginPage);
    stack->addWidget(loginPage);
    connect(loginPage, &LoginPage::loginClicked, controller, [this] {
        this->controller->logIn(loginPage->username(), loginPage->password());
    });
    connect(loginPage, &LoginPage::registerClicked, controller, [this] {
        this->controller->registerUser(loginPage->username(), loginPage->password(), loginPage->email());
    });

    using P = AppController::Page;
    viewerPage = new SessionViewerPage(controller, stack);
    for (const auto& [page, widget] : std::initializer_list<std::pair<P, BasePage*>>{
             {P::Courses, new CoursesPage(controller, stack)},
             {P::Course, new CoursePage(controller, stack)},
             {P::StudentLive, new StudentLivePage(controller, stack)},
             {P::EducatorLive, new EducatorLivePage(controller, stack)},
             {P::SessionViewer, viewerPage}}) {
        pages.insert(page, widget);
        stack->addWidget(widget);
    }
    connect(controller, &AppController::playRecording, viewerPage, &SessionViewerPage::play);

    connect(controller, &AppController::pageChanged, this, &MainWindow::showPage);
    connect(controller, &AppController::connectionChanged, banner, [this](bool up) {
        if (up) {
            bannerDelay->stop();
            banner->hide();
        } else if (!banner->isVisible() && !bannerDelay->isActive()) {
            bannerDelay->start();
        }
    });
    // ---- Full-window message when the educator ends the session ----
    endedOverlay = new QFrame(this);
    endedOverlay->setObjectName("EndedOverlay");
    endedOverlay->setAutoFillBackground(true);
    endedOverlay->setStyleSheet("#EndedOverlay { background-color: palette(window); }");
    auto* overlayLayout = new QVBoxLayout(endedOverlay);
    overlayLayout->setSpacing(32);
    overlayLayout->addStretch(1);
    auto* endedLabel = new QLabel("Your educator has ended the session", endedOverlay);
    endedLabel->setAlignment(Qt::AlignCenter);
    endedLabel->setWordWrap(true);
    QFont endedFont = endedLabel->font();
    endedFont.setPointSize(40);
    endedFont.setBold(true);
    endedLabel->setFont(endedFont);
    overlayLayout->addWidget(endedLabel);
    auto* endedHint = new QLabel("It will be in Past Sessions once your educator publishes it.", endedOverlay);
    endedHint->setAlignment(Qt::AlignCenter);
    endedHint->setStyleSheet("color: palette(placeholder-text);");
    overlayLayout->addWidget(endedHint);
    auto* continueButton = new QPushButton("Return to course", endedOverlay);
    continueButton->setObjectName("ContinueButton");
    continueButton->setCursor(Qt::PointingHandCursor);
    continueButton->setMinimumSize(360, 96);
    continueButton->setStyleSheet(
        // The same solid blue as kPrimaryButton: palette(highlight) went pale
        // whenever the window wasn't the active one, so it looked disabled.
        QString("#ContinueButton { font-size:%1pt; font-weight:700; color: white;"
                " background-color: #2563eb; border: none; border-radius: 12px; }"
                "#ContinueButton:hover { background-color: #1d4ed8; }"
                "#ContinueButton:pressed { background-color: #1e40af; }")
            .arg(UiFont::kHeading));
    overlayLayout->addWidget(continueButton, 0, Qt::AlignHCenter);
    overlayLayout->addStretch(1);
    endedOverlay->hide();
    connect(continueButton, &QPushButton::clicked, endedOverlay, &QWidget::hide);

    connect(controller, &AppController::notice, this, [this](AppController::Notice notice) {
        showStatus(ViewText::getNoticeText(notice), isInfoNotice(notice) ? "info" : "success");
        if (notice == AppController::Notice::SessionEndedByEducator) {
            showSessionEnded();
        }
    });
    connect(controller, &AppController::requestFailed, this, [this](const QString& request, Error error) {
        if (request == Protocol::Request::kLogin || request == Protocol::Request::kRegister) {
            loginPage->showError(error);
            return;
        }
        if (navBar->showError(request, error)) {  // sent from Account Management
            clearStatus();
            return;
        }
        if (BasePage* page = currentPage(); page && page->showError(request, error)) {
            clearStatus();
            return;
        }
        showStatus(ViewText::getErrorText(error), "error");
    });
    connect(controller, &AppController::stateChanged, this, [this] {
        if (this->controller->getPage() == AppController::Page::Login) {
            return;
        }
        if (BasePage* page = currentPage()) {
            page->refresh();
        }
        if (const User* user = this->controller->getUser()) {
            setWindowTitle("PerplexPing: " + QString::fromStdString(user->getName()));
        }
    });

    showPage(controller->getPage());
}

void MainWindow::showStatus(const QString& text, const QString& kind) {
    if (text.isEmpty()) {
        clearStatus();
        return;
    }
    status->setText(text);
    statusKind = kind;
    styleStatusBox();
    statusBox->show();
    placeStatusBox();
    // Done and info messages go away by themselves; an error stays until
    // the next thing happens (another message, or another page).
    if (kind == "error") {
        statusTimer->stop();
    } else {
        statusTimer->start(kind == "success" ? kSuccessHideMs : kStatusHideMs);
    }
}

void MainWindow::clearStatus() {
    statusTimer->stop();
    status->clear();
    statusKind.clear();
    statusBox->hide();
}

void MainWindow::placeStatusBox() {
    if (statusBox->isHidden()) {
        return;
    }
    // A toast in the page's bottom-left corner, at most kToastWidth wide.
    const QRect page = stack->geometry();
    const int width = std::max(100, std::min(kToastWidth, page.width() - 32));
    const int height = statusBox->heightForWidth(width) > 0 ? statusBox->heightForWidth(width)
                                                            : statusBox->sizeHint().height();
    statusBox->setGeometry(page.left() + 16, page.bottom() - 16 - height + 1, width, height);
    statusBox->raise();
}

void MainWindow::styleStatusBox() {
    // The box takes the colors of UiStyle's error / success / info boxes
    // (for the current light or dark mode); the text and the X take its
    // text color.
    const QString box = UiStyle::boxStyle(statusKind);
    static const QRegularExpression kColor("(?:^|;)\\s*color:\\s*([^;]+);");
    const QString text = kColor.match(box).captured(1).trimmed();
    statusBox->setStyleSheet(
        "#StatusBox { " + box + " }"
        " #StatusBox QLabel { color: " + text + "; background: transparent; border: none;"
        " font-weight: 600; padding: 2px 4px; }"
        " #StatusBox QToolButton { color: " + text + "; border: none; background: transparent;"
        " padding: 2px 6px; }"
        " #StatusBox QToolButton:hover { background: rgba(127, 127, 127, 0.2); border-radius: 4px; }");
}

QString MainWindow::statusText() const {
    return statusBox->isHidden() ? QString() : status->text();
}

void MainWindow::showPage(AppController::Page page) {
    if (statusKind == "error") {
        clearStatus();  // an error belongs to the page it happened on
    }
    QTimer::singleShot(0, this, &MainWindow::placeStatusBox);  // the nav bar may come or go
    if (QWidget* widget = pages.value(page)) {
        if (auto* basePage = qobject_cast<BasePage*>(widget)) {
            basePage->clearErrors();
            basePage->refresh();
        }
        stack->setCurrentWidget(widget);
    }
    navBar->setVisible(page != AppController::Page::Login);
    navBar->refresh();
    if (page == AppController::Page::Login) {
        endedOverlay->hide();  // logged out meanwhile
        loginPage->clearFields();
        setWindowTitle("PerplexPing");
    }
}

void MainWindow::showSessionEnded() {
    endedOverlay->setGeometry(rect());
    endedOverlay->raise();
    endedOverlay->show();
    if (auto* button = endedOverlay->findChild<QPushButton*>("ContinueButton")) {
        button->setFocus();  // Enter or Space continues
    }
}

void MainWindow::resizeEvent(QResizeEvent* event) {
    QMainWindow::resizeEvent(event);
    QTimer::singleShot(0, this, &MainWindow::placeStatusBox);  // once the layout has the new size
    endedOverlay->setGeometry(rect());
}

BasePage* MainWindow::currentPage() const {
    return qobject_cast<BasePage*>(stack->currentWidget());
}
