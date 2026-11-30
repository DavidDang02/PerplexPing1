#include "educatorlivepage.h"

#include <chrono>

#include <QClipboard>
#include <QDateTime>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QTimer>
#include <QListWidget>
#include <QPushButton>
#include <QVBoxLayout>

#include "protocol.h"
#include "timelinewidget.h"
#include "uifonts.h"
#include "viewtext.h"

namespace Request = Protocol::Request;

EducatorLivePage::EducatorLivePage(AppController* controller, QWidget* parent)
    : BasePage(controller, parent) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(16, 12, 16, 12);

    titleLabel = makeHeading("");
    layout->addWidget(titleLabel);

    // The session code, large for the board: one click copies it (like the
    // course code on the course page).
    codeButton = new QPushButton(this);
    codeButton->setCursor(Qt::PointingHandCursor);
    codeButton->setToolTip("Click to copy the session code");
    codeButton->setStyleSheet(
        QString("QPushButton { font-size:%1pt; font-weight:700; padding:12px;"
                " border:2px dashed palette(mid); border-radius:8px; background: transparent; }"
                "QPushButton:hover { border-style: solid; border-color: palette(highlight); }"
                "QPushButton:pressed { background: palette(midlight); }")
            .arg(UiFont::kBrand));
    layout->addWidget(codeButton);
    codeHint = new QLabel(this);
    codeHint->setAlignment(Qt::AlignCenter);
    codeHint->setStyleSheet("color: palette(placeholder-text);");
    layout->addWidget(codeHint);
    copiedTimer = new QTimer(this);
    copiedTimer->setSingleShot(true);
    copiedTimer->setInterval(1500);
    connect(copiedTimer, &QTimer::timeout, this, &EducatorLivePage::showSessionCode);
    connect(codeButton, &QPushButton::clicked, this, &EducatorLivePage::copySessionCode);

    statusLabel = new QLabel(this);
    statusLabel->setAlignment(Qt::AlignCenter);
    layout->addWidget(statusLabel);

    auto* timelineHeader = new QHBoxLayout;
    timelineHeader->addWidget(makeHeading("Timeline so far", UiFont::kSubheading));
    timelineHeader->addStretch();
    timelineHeader->addWidget(TimelineWidget::makeLegend(this));
    layout->addLayout(timelineHeader);
    timeline = new TimelineWidget(this);
    timeline->setClickable(false);  // nothing to play while it's live
    layout->addWidget(timeline);

    // ---- Bottom: students on the left half, timer and End on the right ----
    auto* bottom = new QHBoxLayout;
    bottom->setSpacing(24);
    auto* left = new QVBoxLayout;
    participantsLabel = makeHeading("", UiFont::kSubheading);
    left->addWidget(participantsLabel);
    participantList = new QListWidget(this);
    left->addWidget(participantList, 1);
    bottom->addLayout(left, 1);

    auto* right = new QVBoxLayout;
    right->addStretch(1);
    auto* runningLabel = new QLabel("● Session running", this);
    runningLabel->setAlignment(Qt::AlignCenter);
    runningLabel->setStyleSheet(QString("color:#d93025; font-weight:700; font-size:%1pt;")
                                    .arg(UiFont::kSubheading));
    right->addWidget(runningLabel);
    timerLabel = new QLabel(this);
    timerLabel->setAlignment(Qt::AlignCenter);
    QFont timerFont = timerLabel->font();
    timerFont.setPointSize(88);
    timerFont.setBold(true);
#if QT_VERSION >= QT_VERSION_CHECK(6, 7, 0)
    // Same-width digits, so the time doesn't jiggle as it ticks.
    timerFont.setFeature(QFont::Tag("tnum"), 1);
#endif
    timerLabel->setFont(timerFont);
    right->addWidget(timerLabel);
    startedLabel = new QLabel(this);
    startedLabel->setAlignment(Qt::AlignCenter);
    startedLabel->setStyleSheet("color: palette(placeholder-text);");
    right->addWidget(startedLabel);
    right->addSpacing(16);
    auto* endButton = new QPushButton("End Session…", this);
    endButton->setMinimumHeight(2 * endButton->sizeHint().height());
    endButton->setMinimumWidth(320);
    endButton->setStyleSheet(UiStyle::kDangerButton);  // like Log Out and Delete Course
    endButton->setCursor(Qt::PointingHandCursor);
    right->addWidget(endButton, 0, Qt::AlignHCenter);
    endError = makeErrorLabel();
    right->addWidget(endError);
    right->addStretch(1);
    bottom->addLayout(right, 1);
    layout->addLayout(bottom, 1);

    ticker = new QTimer(this);
    ticker->setInterval(250);  // a few times a second, so it turns over on the second
    connect(ticker, &QTimer::timeout, this, &EducatorLivePage::updateTimer);

    connect(endButton, &QPushButton::clicked, this, [this] {
        if (confirm("End session",
                    "End the session for everyone? Students can't press I'm Lost or ask "
                    "anything after this. You'll review it next, then publish it.")) {
            clearError(endError);
            this->controller->endSession();
        }
    });
    connect(controller, &AppController::participantsChanged, this,
            &EducatorLivePage::refreshParticipants);
}

void EducatorLivePage::refresh() {
    const auto& session = controller->getOpenSession();
    if (!session) {
        return;
    }
    titleLabel->setText(QString::fromStdString(session->getName()));
    if (!copiedTimer->isActive()) {
        showSessionCode();
    }
    codeHint->setText(QString("Students join with this. Click it to copy.") +
                      (session->requiresCode() ? QString("  ·  Required to join.") : QString()));
    statusLabel->setText(ViewText::formatLiveCounts(*session));
    const auto startMs = std::chrono::duration_cast<std::chrono::milliseconds>(
        session->getStartTime().time_since_epoch());
    startedLabel->setText("Started at " +
                          QDateTime::fromMSecsSinceEpoch(startMs.count()).toString("h:mm AP"));
    updateTimer();

    const std::vector<Timeline::Bucket> buckets = controller->getTimeline();
    timeline->setBuckets(buckets, Timeline::getPeakIndex(buckets));
    refreshParticipants();
}

void EducatorLivePage::refreshParticipants() {
    const std::vector<Participant>& participants = controller->getParticipants();
    participantsLabel->setText(QString("Students here now: %1").arg(participants.size()));
    participantList->clear();
    for (const Participant& participant : participants) {
        // Named in every course: anonymous only hides names from classmates (C7).
        participantList->addItem(QString::fromStdString(participant.name));
    }
}

void EducatorLivePage::showSessionCode() {
    const auto& session = controller->getOpenSession();
    const QString code = session ? QString::fromStdString(session->getJoinCode()) : QString();
    codeButton->setText("Session code: " + code + "  ⧉");
}

void EducatorLivePage::copySessionCode() {
    const auto& session = controller->getOpenSession();
    if (!session || session->getJoinCode().empty()) {
        return;
    }
    QGuiApplication::clipboard()->setText(QString::fromStdString(session->getJoinCode()));
    codeButton->setText("Copied!  ✓");
    copiedTimer->start();  // back to the code shortly
}

void EducatorLivePage::updateTimer() {
    const auto& session = controller->getOpenSession();
    if (!session || !session->isLive()) {
        return;
    }
    const auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(
        Session::Clock::now() - session->getStartTime());
    timerLabel->setText(ViewText::formatOffset(elapsed.count()));  // 0:00 if the clocks disagree
}

void EducatorLivePage::showEvent(QShowEvent* event) {
    BasePage::showEvent(event);
    updateTimer();
    ticker->start();
}

void EducatorLivePage::hideEvent(QHideEvent* event) {
    BasePage::hideEvent(event);
    ticker->stop();
}

bool EducatorLivePage::showError(const QString& request, Error error) {
    if (request == Request::kEndSession) {
        setError(endError, error);
        return true;
    }
    return false;
}
