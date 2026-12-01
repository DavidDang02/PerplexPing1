#include "coursepage.h"

#include <algorithm>

#include <QIcon>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QCheckBox>
#include <QClipboard>
#include <QGuiApplication>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTimer>
#include <QVBoxLayout>

#include "cardlist.h"
#include "icons.h"
#include "protocol.h"
#include "viewtext.h"

namespace Request = Protocol::Request;

namespace {

}  // namespace

CoursePage::CoursePage(AppController* controller, QWidget* parent)
    : BasePage(controller, parent) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(16, 12, 16, 12);

    // ---- Top: course name, when it was created, course code (back and the role are in the NavBar) ----
    titleLabel = makeHeading("");
    layout->addWidget(titleLabel);
    createdLabel = new QLabel(this);
    createdLabel->setStyleSheet("color: palette(placeholder-text);");
    layout->addWidget(createdLabel);
    // The course code: one click copies it to the clipboard.
    codeRow = new QWidget(this);
    auto* codeLayout = new QHBoxLayout(codeRow);
    codeLayout->setContentsMargins(0, 0, 0, 0);
    codeButton = new QPushButton(codeRow);
    codeButton->setCursor(Qt::PointingHandCursor);
    codeButton->setToolTip("Click to copy the course code");
    codeButton->setStyleSheet(
        "QPushButton { font-weight: 600; padding: 4px 10px; border: 1px solid palette(placeholder-text);"
        " border-radius: 6px; background: transparent; }"
        "QPushButton:hover { border-color: palette(highlight); color: palette(highlight); }"
        "QPushButton:pressed { background: palette(midlight); }");
    auto* codeHint = new QLabel("Students join with this. Click it to copy.", codeRow);
    codeHint->setStyleSheet("color: palette(placeholder-text);");
    codeLayout->addWidget(codeButton);
    codeLayout->addWidget(codeHint);
    codeLayout->addStretch();
    layout->addWidget(codeRow);
    copiedTimer = new QTimer(this);
    copiedTimer->setSingleShot(true);
    copiedTimer->setInterval(1500);
    connect(copiedTimer, &QTimer::timeout, this, &CoursePage::showCourseCode);
    connect(codeButton, &QPushButton::clicked, this, &CoursePage::copyCourseCode);

    // ---- Start a session (educator) ----
    startBox = new QGroupBox("Start a session", this);
    auto* startLayout = new QVBoxLayout(startBox);
    auto* startRow = new QHBoxLayout;
    sessionNameEdit = new QLineEdit(startBox);
    sessionNameEdit->setPlaceholderText("Session name, e.g. Lecture 3: Recursion");
    auto* startButton = new QPushButton("Start Session", startBox);
    startButton->setStyleSheet(UiStyle::kPrimaryButton);
    startButton->setMinimumHeight(2 * startButton->sizeHint().height());
    startRow->addWidget(sessionNameEdit);
    startRow->addWidget(startButton);
    startLayout->addLayout(startRow);
    requireCodeBox = new QCheckBox("Require the session code to join (students must be in class to see it)",
                                   startBox);
    startLayout->addWidget(requireCodeBox);
    startError = makeErrorLabel();
    startLayout->addWidget(startError);
    layout->addWidget(startBox);

    // ---- Join Live Session ----
    layout->addWidget(makeHeading("Join Live Session", UiFont::kSubheading));
    auto* joinRow = new QHBoxLayout;
    joinButton = new QPushButton(this);
    joinButton->setStyleSheet(UiStyle::kPrimaryButton);
    joinButton->setMinimumHeight(2 * joinButton->sizeHint().height());
    joinButton->setMinimumWidth(260);
    const int iconSize = QFontMetrics(joinButton->font()).height() + 8;
    joinButton->setIconSize(QSize(iconSize, iconSize));  // drawn in refreshLiveSession
    joinButton->setCursor(Qt::PointingHandCursor);
    QFont joinFont = joinButton->font();
    joinFont.setBold(true);
    joinButton->setFont(joinFont);
    liveLabel = new QLabel(this);
    // The session code, when the educator requires it.
    joinCodeEdit = new QLineEdit(this);
    joinCodeEdit->setPlaceholderText("Session code");
    joinCodeEdit->setMaxLength(6);
    joinCodeEdit->setFixedWidth(220);
    joinCodeEdit->setMinimumHeight(joinButton->minimumHeight());
    QFont codeFont = joinCodeEdit->font();
    codeFont.setPointSize(UiFont::kSubheading);
    codeFont.setBold(true);
    joinCodeEdit->setFont(codeFont);
    // With no live lecture: a plain grey line instead of a dead button.
    noLiveLabel = new QLabel("No lecture is live right now.", this);
    noLiveLabel->setStyleSheet("color: palette(placeholder-text);");
    joinRow->addWidget(noLiveLabel);
    joinRow->addWidget(joinCodeEdit);
    joinRow->addWidget(joinButton);
    joinRow->addSpacing(12);
    joinRow->addWidget(liveLabel);
    joinRow->addStretch();
    layout->addLayout(joinRow);
    joinError = makeErrorLabel();
    layout->addWidget(joinError);

    // ---- Past Sessions (an educator renames or deletes a card from its "⋯" menu) ----
    layout->addWidget(makeHeading("Past Sessions", UiFont::kSubheading));
    searchEdit = new QLineEdit(this);
    searchEdit->setPlaceholderText("Search sessions by name…");
    searchEdit->setClearButtonEnabled(true);
    layout->addWidget(searchEdit);
    sessionList = new CardList(2, this);  // session cards; scrolls when they don't fit
    layout->addWidget(sessionList, 1);
    emptyLabel = new QLabel(this);
    emptyLabel->setWordWrap(true);
    layout->addWidget(emptyLabel);

    sessionError = makeErrorLabel();
    layout->addWidget(sessionError);
    // Takes the spare height only while the card list is hidden (no cards),
    // so "No past sessions yet." sits under the search box, not at the bottom.
    layout->addStretch();

    // ---- Wiring ----

    auto start = [this] {
        clearError(startError);
        this->controller->startSession(sessionNameEdit->text(), requireCodeBox->isChecked());
    };
    connect(startButton, &QPushButton::clicked, this, start);
    connect(sessionNameEdit, &QLineEdit::returnPressed, this, start);

    connect(searchEdit, &QLineEdit::textChanged, controller, &AppController::setSessionSearch);
    // One click (or Enter) on a card opens it, for everyone.
    connect(sessionList, &QListWidget::itemActivated, this, &CoursePage::openSelected);
    connect(sessionList, &QListWidget::itemClicked, this, &CoursePage::openSelected);
    // An educator's "⋯" button (or right-click) on a card: Rename… / Delete….
    connect(sessionList, &CardList::menuRequested, this, &CoursePage::showSessionMenu);
    connect(joinButton, &QPushButton::clicked, this, &CoursePage::joinLiveSession);
    connect(joinCodeEdit, &QLineEdit::returnPressed, this, &CoursePage::joinLiveSession);

    connect(controller, &AppController::notice, this, &CoursePage::onNotice);

    UiFont::styleSectionTitles(this);  // box titles as sub-headings
}

void CoursePage::refresh() {
    const auto& detail = controller->getOpenCourse();
    if (!detail) {
        return;
    }
    const Course& course = detail->course;
    const bool educator = controller->getRole() == CourseRole::Educator;

    titleLabel->setText(ViewText::formatCourseTitle(course));
    createdLabel->setText(ViewText::formatCourseCreated(course));
    createdLabel->setVisible(!createdLabel->text().isEmpty());
    codeRow->setVisible(educator && !course.getJoinCode().empty());
    if (!copiedTimer->isActive()) {
        showCourseCode();
    }

    startBox->setVisible(educator);
    sessionList->setMenuEnabled(educator);

    // A new course: the controller cleared its search, so clear the box too.
    if (course.getId() != shownCourseId) {
        shownCourseId = course.getId();
        const QSignalBlocker block(searchEdit);
        searchEdit->clear();
        sessionNameEdit->clear();
        joinCodeEdit->clear();
        requireCodeBox->setChecked(false);
        clearErrors();
    }

    refreshLiveSession(*detail);

    // ---- Past sessions (the live one is under Join), keeping the highlighted card ----
    const int selectedId = selectedSessionId();
    {
        const QSignalBlocker block(sessionList);
        sessionList->clear();
        for (const SessionSummary& session : controller->getVisibleSessions()) {
            if (session.isLive()) {
                continue;
            }
            auto* item = new QListWidgetItem(ViewText::formatSessionRow(session), sessionList);
            item->setData(Qt::UserRole, session.id);
            item->setData(CardList::kTitleRole, QString::fromStdString(session.name));
            item->setData(CardList::kDetailRole, ViewText::formatSessionCardDetail(session));
            item->setData(CardList::kBadgeRole, ViewText::formatStatus(session.status));
            item->setToolTip("Click to open");
            if (session.id == selectedId) {
                sessionList->setCurrentItem(item);
            }
        }
    }
    const bool anyPast = std::any_of(detail->sessions.begin(), detail->sessions.end(),
                                     [](const SessionSummary& s) { return !s.isLive(); });
    emptyLabel->setVisible(sessionList->count() == 0);
    sessionList->setVisible(sessionList->count() > 0);
    emptyLabel->setText(!anyPast ? (educator ? "No past sessions yet. Start one above when class begins."
                                             : "No past sessions yet.")
                                 : "No session matches your search.");
}

bool CoursePage::showError(const QString& request, Error error) {
    if (request == Request::kStartSession) {
        setError(startError, error);
    } else if (request == Request::kJoinSession ||
               (request == Request::kOpenSession && error == Error::SessionCodeRequired)) {
        setError(joinError, error);
    } else if (request == Request::kOpenSession || request == Request::kRenameSession ||
               request == Request::kDeleteSession) {
        setError(sessionError, error);
    } else {
        return false;
    }
    return true;
}

int CoursePage::selectedSessionId() const {
    QListWidgetItem* item = sessionList->currentItem();
    return item ? item->data(Qt::UserRole).toInt() : 0;
}

void CoursePage::showCourseCode() {
    const auto& detail = controller->getOpenCourse();
    const QString code = detail ? QString::fromStdString(detail->course.getJoinCode()) : QString();
    codeButton->setText("Course code: " + code + "  ⧉");
    codeButton->setMinimumWidth(codeButton->sizeHint().width());  // no jump on "Copied!"
}

void CoursePage::copyCourseCode() {
    const auto& detail = controller->getOpenCourse();
    if (!detail || detail->course.getJoinCode().empty()) {
        return;
    }
    QGuiApplication::clipboard()->setText(QString::fromStdString(detail->course.getJoinCode()));
    codeButton->setText("Copied!  ✓");
    copiedTimer->start();  // back to the code shortly
}

void CoursePage::refreshLiveSession(const CourseDetail& detail) {
    // The whole course, not just what the search box lets through.
    const auto live = std::find_if(detail.sessions.begin(), detail.sessions.end(),
                                   [](const SessionSummary& s) { return s.isLive(); });
    liveSessionId = live != detail.sessions.end() ? live->id : 0;
    // A student types the code when the educator requires it (once: the app
    // remembers it).
    needsCode = liveSessionId != 0 && live->requiresCode &&
                controller->getRole() != CourseRole::Educator &&
                !controller->knowsSessionCode(liveSessionId);
    // White, like the text on the blue button (UiStyle::kPrimaryButton).
    joinButton->setIcon(Icons::makeJoinIcon(Qt::white,
                                            joinButton->iconSize().width(), devicePixelRatioF()));
    joinButton->setText("Join");
    joinButton->setVisible(liveSessionId != 0);
    noLiveLabel->setVisible(liveSessionId == 0);
    joinCodeEdit->setVisible(needsCode);
    if (!needsCode) {
        joinCodeEdit->clear();
    }
    liveLabel->setText(liveSessionId == 0 ? QString()
                       : ViewText::formatLiveSessionLabel(*live) +
                             (needsCode ? QString("\nType the session code shown in class to join.")
                                        : QString()));
    liveLabel->setVisible(liveSessionId != 0);
}

void CoursePage::joinLiveSession() {
    if (liveSessionId == 0) {
        return;
    }
    clearError(joinError);
    if (needsCode && joinCodeEdit->text().trimmed().isEmpty()) {
        setErrorText(joinError, "Type the session code first.");
    } else if (needsCode) {
        controller->joinSession(joinCodeEdit->text());  // the server checks it's this course's
    } else {
        controller->openSession(liveSessionId);
    }
}

void CoursePage::openSelected() {
    if (const int id = selectedSessionId()) {
        clearError(sessionError);
        controller->openSession(id);
    }
}

void CoursePage::showSessionMenu(QListWidgetItem* item, const QPoint& globalPos) {
    if (!item || controller->getRole() != CourseRole::Educator) {
        return;
    }
    sessionList->setCurrentItem(item);
    QMenu menu(this);
    // The app's look: white (the base color in dark mode), a 1 px border,
    // rounded corners.
    menu.setWindowFlags(menu.windowFlags() | Qt::FramelessWindowHint | Qt::NoDropShadowWindowHint);
    menu.setAttribute(Qt::WA_TranslucentBackground);
    menu.setStyleSheet(
        "QMenu { background-color: palette(base); color: palette(text);"
        " border: 1px solid palette(mid); border-radius: 8px; padding: 4px; }"
        "QMenu::item { padding: 6px 20px; border-radius: 4px; background: transparent; }"
        "QMenu::item:selected { background-color: rgba(37, 99, 235, 0.14); color: palette(text); }");
    QAction* rename = menu.addAction("Rename…");
    QAction* remove = menu.addAction("Delete…");
    QAction* chosen = menu.exec(globalPos);
    if (chosen == rename) {
        renameSelected();
    } else if (chosen == remove) {
        deleteSelected();
    }
}

void CoursePage::renameSelected() {
    QListWidgetItem* item = sessionList->currentItem();
    if (item == nullptr) {
        return;
    }
    QString current;
    for (const SessionSummary& session : controller->getVisibleSessions()) {
        if (session.id == selectedSessionId()) {
            current = QString::fromStdString(session.name);
        }
    }
    bool ok = false;
    const QString name = QInputDialog::getText(this, "Rename session", "New name:",
                                               QLineEdit::Normal, current, &ok);
    if (ok) {
        clearError(sessionError);
        controller->renameSession(selectedSessionId(), name);  // empty too: the server says why
    }
}

void CoursePage::deleteSelected() {
    QListWidgetItem* item = sessionList->currentItem();
    if (item == nullptr) {
        return;
    }
    if (confirm("Delete session",
                "Delete this session with all of its Lost presses, questions and answers? "
                "This can't be undone.",
                "Delete Session")) {
        clearError(sessionError);
        controller->deleteSession(selectedSessionId());
    }
}

void CoursePage::onNotice(AppController::Notice notice) {
    using N = AppController::Notice;
    if (notice == N::SessionStarted) {
        sessionNameEdit->clear();
        clearError(startError);
    } else if (notice == N::SessionRenamed || notice == N::SessionDeleted) {
        clearError(sessionError);
    }
}
