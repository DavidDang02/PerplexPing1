#include "sessionviewerpage.h"

#include <algorithm>
#include <cmath>
#include <functional>

#include <QApplication>
#include <QCheckBox>
#include <QEvent>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLineEdit>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QMouseEvent>
#include <QScrollBar>
#include <QShortcut>
#include <QSet>
#include <QSignalBlocker>
#include <QSplitter>
#include <QTimer>
#include <QStyledItemDelegate>
#include <QTextLayout>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>
#include <QVariantAnimation>
#include <QVBoxLayout>

#include <algorithm>

#include "protocol.h"
#include "timelinewidget.h"
#include "videoplayer.h"
#include "wheelscroll.h"
#include "viewtext.h"

namespace Request = Protocol::Request;

namespace {
// Tree rows keep their ids in these roles. A question row has kAnswerRole 0.
constexpr int kQuestionRole = Qt::UserRole;
constexpr int kAnswerRole = Qt::UserRole + 1;

// How wrapped text breaks: at spaces, and inside a word only if one word is
// wider than the line (a long link or "aaaa…").
QTextOption wrapOption() {
    QTextOption option(Qt::AlignLeft | Qt::AlignTop);
    option.setWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
    return option;
}

// The height `text` takes when wrapped to `width`.
qreal wrappedHeight(const QString& text, const QFont& font, qreal width) {
    QTextLayout layout(text, font);
    layout.setTextOption(wrapOption());
    qreal height = 0;
    layout.beginLayout();
    for (QTextLine line = layout.createLine(); line.isValid(); line = layout.createLine()) {
        line.setLineWidth(width);
        line.setPosition(QPointF(0, height));
        height += line.height();
    }
    layout.endLayout();
    return height;
}

// Questions and answers wrap onto more lines inside the list instead of
// running past its right edge. QTreeView's own word wrap neither grows the
// row nor breaks a long word, so this draws the text itself.
class WrappingDelegate : public QStyledItemDelegate {
public:
    // `flash` says how strongly a row is flashed right now (0 = not at all).
    WrappingDelegate(QTreeView* view, std::function<double(const QModelIndex&)> flash)
        : QStyledItemDelegate(view), view(view), flash(std::move(flash)) {}

    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override {
        QStyleOptionViewItem opt(option);
        initStyleOption(&opt, index);
        const QSize base = QStyledItemDelegate::sizeHint(option, index);
        // The row starts after one indent per level, plus the expand arrow.
        int depth = view->rootIsDecorated() ? 1 : 0;
        for (QModelIndex parent = index.parent(); parent.isValid(); parent = parent.parent()) {
            ++depth;
        }
        const int rowWidth = view->columnWidth(index.column()) - depth * view->indentation();
        opt.rect = QRect(0, 0, std::max(1, rowWidth), base.height());
        const QRect textRect = textArea(opt);
        const qreal textHeight = wrappedHeight(opt.text, opt.font, textRect.width());
        const int padding = base.height() - opt.fontMetrics.height();  // the style's top + bottom
        return QSize(rowWidth, std::max(base.height(), int(std::ceil(textHeight)) + padding));
    }

    void paint(QPainter* painter, const QStyleOptionViewItem& option,
               const QModelIndex& index) const override {
        QStyleOptionViewItem opt(option);
        initStyleOption(&opt, index);
        const QString text = opt.text;
        const QRect textRect = textArea(opt);
        // The style draws the row (selection, hover, focus) without text...
        opt.text.clear();
        QStyle* style = opt.widget ? opt.widget->style() : QApplication::style();
        style->drawControl(QStyle::CE_ItemViewItem, &opt, painter, opt.widget);
        // ...then the text, wrapped, in the row's colour.
        const bool selected = opt.state & QStyle::State_Selected;
        QColor color = opt.palette.color(selected ? QPalette::HighlightedText : QPalette::Text);
        if (!selected && index.data(Qt::ForegroundRole).canConvert<QBrush>()) {
            color = index.data(Qt::ForegroundRole).value<QBrush>().color();
        }
        painter->save();
        painter->setFont(opt.font);
        painter->setPen(color);
        const int padding = (opt.rect.height() - int(std::ceil(wrappedHeight(text, opt.font, textRect.width())))) / 2;
        painter->drawText(QRectF(textRect.left(), opt.rect.top() + std::max(0, padding),
                                 textRect.width(), opt.rect.height()),
                          text, wrapOption());
        // A flashing row (its timeline bar was clicked): the same bright
        // outline the timeline flashes, near-white in dark mode, grey in light.
        if (const double strength = flash ? flash(index) : 0; strength > 0) {
            QColor outline = UiStyle::isDark() ? QColor(250, 250, 250) : QColor(120, 120, 120);
            outline.setAlphaF(strength);
            painter->setRenderHint(QPainter::Antialiasing);
            painter->setBrush(Qt::NoBrush);
            painter->setPen(QPen(outline, 2));
            painter->drawRoundedRect(QRectF(opt.rect).adjusted(1.5, 1.5, -1.5, -1.5), 4, 4);
        }
        painter->restore();
    }

private:
    static QRect textArea(const QStyleOptionViewItem& opt) {
        QStyle* style = opt.widget ? opt.widget->style() : QApplication::style();
        return style->subElementRect(QStyle::SE_ItemViewItemText, &opt, opt.widget);
    }

    QTreeView* view;
    std::function<double(const QModelIndex&)> flash;
};
}  // namespace

SessionViewerPage::SessionViewerPage(AppController* controller, QWidget* parent)
    : BasePage(controller, parent) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(16, 12, 16, 12);

    // ---- Top: status (back is in the NavBar), then the title ----
    auto* top = new QHBoxLayout;
    top->addStretch();
    statusLabel = new QLabel(this);
    top->addWidget(statusLabel);
    layout->addLayout(top);
    titleLabel = makeHeading("");
    layout->addWidget(titleLabel);

    auto* splitter = new QSplitter(Qt::Horizontal, this);
    layout->addWidget(splitter, 1);

    // ================= Left: timeline, video, recording =================
    auto* leftScroll = new QScrollArea(splitter);
    leftScroll->setWidgetResizable(true);
    leftScroll->setFrameShape(QFrame::NoFrame);
    auto* left = new QWidget(leftScroll);
    leftLayout = new QVBoxLayout(left);
    leftLayout->setContentsMargins(0, 0, 8, 0);

    auto* timelineHeader = new QHBoxLayout;
    timelineHeader->addWidget(makeHeading("Confusion timeline", UiFont::kSubheading));
    timelineHeader->addStretch();
    timelineHeader->addWidget(TimelineWidget::makeLegend(left));
    leftLayout->addLayout(timelineHeader);
    timeline = new TimelineWidget(left);
    leftLayout->addWidget(timeline);
    peakLabel = new QLabel(left);
    peakLabel->setWordWrap(true);
    leftLayout->addWidget(peakLabel);

    player = new VideoPlayer(left);  // 16:9 for its width
    leftLayout->addWidget(player);
    playerHint = new QLabel(left);  // under the video: where it is paused, what to do
    playerHint->setWordWrap(true);
    playerHint->setStyleSheet("color: palette(placeholder-text);");
    playerHint->hide();
    leftLayout->addWidget(playerHint);

    // ---- Recording card (educator) ----
    recordingBox = new QGroupBox("Recording", left);
    auto* recordingLayout = new QVBoxLayout(recordingBox);
    auto* currentRow = new QHBoxLayout;
    recordingLabel = new QLabel(recordingBox);
    recordingLabel->setWordWrap(true);
    removeRecordingButton = new QPushButton("Remove…", recordingBox);
    changeRecordingButton = new QPushButton("Change…", recordingBox);
    currentRow->addWidget(recordingLabel, 1);
    currentRow->addWidget(changeRecordingButton);
    currentRow->addWidget(removeRecordingButton);
    recordingLayout->addLayout(currentRow);

    // Everything below is for attaching a recording. With one attached it
    // stays folded away behind "Change…".
    changeArea = new QWidget(recordingBox);
    auto* changeLayout = new QVBoxLayout(changeArea);
    changeLayout->setContentsMargins(0, 0, 0, 0);
    recordingLayout->addWidget(changeArea);

    // Paste the link and where the session starts in it.
    auto* manualLabel = new QLabel("Paste this lecture's recording link:", changeArea);
    changeLayout->addWidget(manualLabel);
    auto* manualForm = new QFormLayout;
    manualForm->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);  // full width, hints not cut
    urlEdit = new QLineEdit(changeArea);
    urlEdit->setPlaceholderText("https://…");
    startsAtEdit = new QLineEdit(changeArea);
    startsAtEdit->setPlaceholderText("e.g. 4:30 (blank = 0:00)");
    manualForm->addRow("Link", urlEdit);
    manualForm->addRow("Session starts at", startsAtEdit);
    changeLayout->addLayout(manualForm);
    auto* attachButton = new QPushButton("Attach", changeArea);
    // Cancel only while changing an attached recording: it folds the form
    // away again and keeps the recording as it was.
    cancelChangeButton = new QPushButton("Cancel", changeArea);
    auto* attachRow = new QHBoxLayout;
    attachRow->addStretch();
    attachRow->addWidget(cancelChangeButton);
    attachRow->addWidget(attachButton);
    changeLayout->addLayout(attachRow);
    recordingError = makeErrorLabel();
    recordingLayout->addWidget(recordingError);
    leftLayout->addWidget(recordingBox);
    leftLayout->addStretch();

    leftScroll->setWidget(left);
    splitter->addWidget(leftScroll);
    WheelScroller::install(leftScroll);  // a notch scrolls ~60 px, also over the video

    // ================= Right: questions and answers =================
    // The questions scroll; Publish sits under them, at the column's bottom.
    auto* rightColumn = new QWidget(splitter);
    auto* rightColumnLayout = new QVBoxLayout(rightColumn);
    rightColumnLayout->setContentsMargins(0, 0, 0, 0);
    auto* rightScroll = questionScroll = new QScrollArea(rightColumn);
    rightScroll->setWidgetResizable(true);
    rightScroll->setFrameShape(QFrame::NoFrame);
    rightScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    auto* right = new QWidget(rightScroll);
    auto* rightLayout = new QVBoxLayout(right);
    rightLayout->setContentsMargins(8, 0, 8, 0);
    rightLayout->addWidget(makeHeading("Questions", UiFont::kSubheading));
    auto* filterRow = new QHBoxLayout;
    searchEdit = new QLineEdit(right);
    searchEdit->setPlaceholderText("Search questions and answers…");
    searchEdit->setClearButtonEnabled(true);
    unansweredBox = new QCheckBox("Unanswered only", right);
    filterRow->addWidget(searchEdit, 1);
    rightLayout->addLayout(filterRow);
    rightLayout->addWidget(unansweredBox);  // own line: never squeezed by the search box

    questionTree = new QTreeWidget(right);
    questionTree->setHeaderHidden(true);
    questionTree->setWordWrap(true);
    questionTree->setUniformRowHeights(false);
    questionTree->setTextElideMode(Qt::ElideNone);
    questionTree->setItemDelegate(new WrappingDelegate(questionTree, [this](const QModelIndex& index) {
        // Question rows only (answers have an answer id).
        const bool flashing = index.data(kAnswerRole).toInt() == 0 &&
                              flashingQuestions.contains(index.data(kQuestionRole).toInt());
        return flashing ? questionFlash : 0.0;
    }));
    // Answers always show under their question: no expand arrows.
    questionTree->setRootIsDecorated(false);
    questionTree->setItemsExpandable(false);
    questionTree->setExpandsOnDoubleClick(false);
    // A question row plays its moment: a hand and a soft highlight under the mouse.
    questionTree->viewport()->setCursor(Qt::PointingHandCursor);
    questionTree->viewport()->setAttribute(Qt::WA_Hover);
    questionTree->setStyleSheet("QTreeWidget::item:hover { background-color: rgba(37, 99, 235, 0.10); }"
                                "QTreeWidget::item:selected { background-color: palette(highlight);"
                                " color: palette(highlighted-text); }");
    questionTree->header()->setStretchLastSection(true);
    questionTree->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    questionTree->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);  // as tall as its rows
    questionTree->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
    QFont listFont = questionTree->font();
    listFont.setPointSize(UiFont::kList);
    questionTree->setFont(listFont);
    questionTree->viewport()->installEventFilter(this);
    // A wider or narrower list wraps differently: measure the rows again.
    connect(questionTree->header(), &QHeaderView::sectionResized, questionTree,
            [this] { questionTree->doItemsLayout(); });
    rightLayout->addWidget(questionTree);
    emptyLabel = new QLabel(right);
    emptyLabel->setWordWrap(true);
    rightLayout->addWidget(emptyLabel);

    auto* itemButtons = new QHBoxLayout;
    deleteQuestionButton = new QPushButton("Remove Question…", right);
    editAnswerButton = new QPushButton("Edit Answer…", right);
    deleteAnswerButton = new QPushButton("Delete Answer…", right);
    itemButtons->addWidget(deleteQuestionButton);
    itemButtons->addStretch();
    itemButtons->addWidget(editAnswerButton);
    itemButtons->addWidget(deleteAnswerButton);
    rightLayout->addLayout(itemButtons);

    answerEdit = new QPlainTextEdit(right);
    answerEdit->setPlaceholderText("Pick a question, then type an answer…");
    answerEdit->setMaximumHeight(80);
    rightLayout->addWidget(answerEdit);
    answerButton = new QPushButton("Post Answer", right);
    answerButton->setStyleSheet(UiStyle::kPrimaryButton);
    rightLayout->addWidget(answerButton, 0, Qt::AlignRight);
    questionError = makeErrorLabel();
    rightLayout->addWidget(questionError);
    rightLayout->addStretch();

    rightScroll->setWidget(right);
    rightColumnLayout->addWidget(rightScroll, 1);
    WheelScroller::install(rightScroll);
    splitter->addWidget(rightColumn);
    // Never narrower than the questions' content (the three answer buttons),
    // which the scroll area would otherwise cut off at the right edge.
    rightColumn->setMinimumWidth(right->minimumSizeHint().width() +
                                 rightScroll->verticalScrollBar()->sizeHint().width());
    // Questions get a bit more room than before, so the three answer
    // buttons and the search box fit without being cut off.
    splitter->setStretchFactor(0, 5);
    splitter->setStretchFactor(1, 4);

    // ---- Bottom of the right column: Publish (educator, in review), the
    // last step. Only under the questions, so the left column keeps the
    // page's full height. ----
    publishError = makeErrorLabel();
    rightColumnLayout->addWidget(publishError);
    auto* bottom = new QHBoxLayout;
    bottom->setContentsMargins(8, 4, 8, 0);
    bottom->addStretch();
    publishButton = new QPushButton("Publish to Students", rightColumn);
    publishButton->setStyleSheet(UiStyle::kPrimaryButton);
    publishButton->setMinimumHeight(2 * publishButton->sizeHint().height());
    publishButton->setMinimumWidth(320);
    publishButton->setCursor(Qt::PointingHandCursor);
    bottom->addWidget(publishButton);
    rightColumnLayout->addLayout(bottom);

    // ---- Wiring ----
    connect(publishButton, &QPushButton::clicked, this, [this] {
        if (confirm("Publish session",
                    "Publish this session? Students will see the timeline and answers. "
                    "It can't be un-published.",
                    "Publish", false)) {
            clearError(publishError);
            this->controller->publishSession();
        }
    });

    connect(timeline, &TimelineWidget::barClicked, this, [this](long long from, long long to) {
        flashQuestions(from, to);
        this->controller->jumpTo(from);
    });
    // The line on the timeline follows the video: video seconds minus where
    // the session starts in the video.
    connect(player, &VideoPlayer::positionChanged, this, [this](double videoSeconds) {
        const auto& session = this->controller->getOpenSession();
        const Recording* recording = session ? session->getRecording() : nullptr;
        if (videoSeconds < 0 || !recording) {
            timeline->clearPlayhead();
        } else {
            timeline->setPlayhead(videoSeconds - recording->getOffsetSeconds());
        }
    });

    connect(attachButton, &QPushButton::clicked, this, [this] {
        clearError(recordingError);
        this->controller->attachRecording(urlEdit->text(), startsAtEdit->text());
    });
    connect(changeRecordingButton, &QPushButton::clicked, this, [this] {
        changingRecording = true;
        if (const auto& session = this->controller->getOpenSession()) {
            // Start from the attached link and offset, so a small fix (the
            // start time) doesn't mean pasting the link again.
            if (const Recording* recording = session->getRecording()) {
                const long long offset = recording->getOffsetSeconds();
                urlEdit->setText(QString::fromStdString(recording->getViewerUrl()));
                startsAtEdit->setText(offset < 0 ? "-" + ViewText::formatOffset(-offset)
                                                 : ViewText::formatOffset(offset));
            }
            refreshRecordingCard(*session, true);
        }
    });
    connect(cancelChangeButton, &QPushButton::clicked, this, [this] {
        changingRecording = false;
        urlEdit->clear();
        startsAtEdit->clear();
        clearError(recordingError);
        if (const auto& session = this->controller->getOpenSession()) {
            refreshRecordingCard(*session, true);
        }
    });
    connect(removeRecordingButton, &QPushButton::clicked, this, [this] {
        if (confirm("Remove recording", "Remove the recording from this session?",
                    "Remove Recording")) {
            clearError(recordingError);
            this->controller->removeRecording();
        }
    });

    auto search = [this] {
        this->controller->setQuestionSearch(searchEdit->text(), unansweredBox->isChecked());
    };
    connect(searchEdit, &QLineEdit::textChanged, this, search);
    connect(unansweredBox, &QCheckBox::toggled, this, search);

    connect(questionTree, &QTreeWidget::currentItemChanged, this, &SessionViewerPage::updateButtons);
    // Clicking off the selected question (or Esc) lets go of it, so it is
    // always clear whether an answer would go to a question (eventFilter).
    qApp->installEventFilter(this);
    auto* escape = new QShortcut(QKeySequence(Qt::Key_Escape), this);
    escape->setContext(Qt::WidgetWithChildrenShortcut);
    connect(escape, &QShortcut::activated, this, &SessionViewerPage::clearQuestionSelection);
    connect(questionTree, &QTreeWidget::itemClicked, this, &SessionViewerPage::onItemClicked);
    connect(deleteQuestionButton, &QPushButton::clicked, this, &SessionViewerPage::deleteQuestion);
    connect(editAnswerButton, &QPushButton::clicked, this, &SessionViewerPage::editAnswer);
    connect(deleteAnswerButton, &QPushButton::clicked, this, &SessionViewerPage::deleteAnswer);
    connect(answerButton, &QPushButton::clicked, this, [this] {
        if (const int questionId = selectedQuestionId()) {
            clearError(questionError);
            this->controller->addAnswer(questionId, answerEdit->toPlainText());
        }
    });

    connect(controller, &AppController::notice, this, &SessionViewerPage::onNotice);

    UiFont::styleSectionTitles(this);  // box titles as sub-headings
}

void SessionViewerPage::play(const QUrl& url) {
    player->play(url);
    playerHint->setText("Click any bar or question to jump to that moment.");
}

void SessionViewerPage::refresh() {
    const auto& session = controller->getOpenSession();
    if (!session) {
        return;
    }
    const bool educator = controller->getRole() == CourseRole::Educator;

    // Another session: reset the boxes and the player (the controller already
    // reset its search and toggle).
    if (session->getId() != shownSessionId) {
        shownSessionId = session->getId();
        const QSignalBlocker blockSearch(searchEdit);
        const QSignalBlocker blockToggle(unansweredBox);
        searchEdit->clear();
        unansweredBox->setChecked(false);
        answerEdit->clear();
        urlEdit->clear();
        startsAtEdit->clear();
        changingRecording = false;
        clearErrors();
        player->clear(QString());  // stop the last session's video; the text is set below
    }
    // The "nothing playing" message follows the recording, which can arrive
    // after the page first draws (the session's details load a moment later).
    // With a recording, the video opens PAUSED at the first Lost press or
    // question (with the usual lead-in), ready to play.
    if (player->isShowingMessage()) {
        if (const Recording* recording = session->getRecording()) {
            const long long first = Timeline::getFirstSignalSeconds(*session);
            player->cue(QUrl(QString::fromStdString(recording->getLinkAt(std::max(0LL, first)))));
            playerHint->setText(first >= 0
                                    ? "Paused at the first Lost press or question. Press play, or click any bar or question."
                                    : "Press play, or click any bar or question.");
        } else {
            player->clear("No recording attached yet.");
        }
    }
    playerHint->setVisible(session->getRecording() != nullptr && !playerHint->text().isEmpty());

    titleLabel->setText(QString::fromStdString(session->getName()));
    QString status = ViewText::formatStatus(session->getStatus());
    if (session->isEnded()) {
        status += "  ·  " + ViewText::formatClockTime(session->getStartTime()) + "  ·  " +
                  ViewText::formatDuration(session->getStartTime(), session->getEndTime());
    }
    statusLabel->setText(status);
    publishButton->setVisible(educator && session->isInReview());

    // ---- Timeline ----
    const std::vector<Timeline::Bucket> buckets = controller->getTimeline();
    const int peak = Timeline::getPeakIndex(buckets);
    timeline->setBuckets(buckets, peak);
    timeline->setClickable(session->getRecording() != nullptr);
    const long long width = buckets.size() > 1 ? buckets[1].startSeconds - buckets[0].startSeconds
                                               : Timeline::kBucketSeconds;
    QString peakText = peak >= 0 ? "Most confusing: " + ViewText::formatBucket(buckets[peak], width, false)
                                 : QString("Nobody pressed I'm Lost in this session.");
    if (session->getRecording()) {
        peakText += "\nClick a bar or a question to play that moment.";
    }
    peakLabel->setText(peakText);

    refreshRecordingCard(*session, educator);
    refreshQuestions(*session, educator);
}

void SessionViewerPage::refreshRecordingCard(const Session& session, bool educator) {
    recordingBox->setVisible(educator);
    if (!educator) {
        return;
    }
    const Recording* recording = session.getRecording();
    recordingLabel->setText(recording ? ViewText::formatRecording(*recording)
                                      : QString("No recording attached."));
    // No recording yet: attaching one is the next step, so the box goes
    // above the (empty) video. With one, the video comes first.
    const int playerIndex = leftLayout->indexOf(player);
    const int boxIndex = leftLayout->indexOf(recordingBox);
    if ((recording == nullptr) != (boxIndex < playerIndex)) {
        leftLayout->removeWidget(recordingBox);
        leftLayout->insertWidget(leftLayout->indexOf(player) + (recording ? 1 : 0), recordingBox);
    }
    removeRecordingButton->setVisible(recording != nullptr);
    changeRecordingButton->setVisible(recording != nullptr && !changingRecording);
    changeArea->setVisible(recording == nullptr || changingRecording);
    cancelChangeButton->setVisible(recording != nullptr && changingRecording);
}

void SessionViewerPage::refreshQuestions(const Session& session, bool educator) {
    const int keepQuestion = selectedQuestionId();
    const int keepAnswer = selectedAnswerId();
    const std::vector<SessionQuestion> questions = controller->getVisibleQuestions();
    {
        const QSignalBlocker block(questionTree);
        questionTree->clear();
        for (const SessionQuestion& question : questions) {
            auto* questionItem = new QTreeWidgetItem(questionTree);
            questionItem->setText(0, ViewText::formatViewerQuestion(session, question));
            questionItem->setData(0, kQuestionRole, question.getId());
            questionItem->setData(0, kAnswerRole, 0);
            QFont bold = questionItem->font(0);
            bold.setBold(true);
            questionItem->setFont(0, bold);
            if (question.getId() == keepQuestion && keepAnswer == 0) {
                questionTree->setCurrentItem(questionItem);
            }
            for (const Answer& answer : question.getAnswers()) {
                auto* answerItem = new QTreeWidgetItem(questionItem);
                answerItem->setText(0, ViewText::formatAnswerRow(answer));
                answerItem->setData(0, kQuestionRole, question.getId());
                answerItem->setData(0, kAnswerRole, answer.getId());
                if (answer.isByEducator()) {
                    // Green that stays readable on a dark background too.
                    const bool dark = questionTree->palette().color(QPalette::Base).lightness() < 128;
                    answerItem->setForeground(0, dark ? QColor(0x81, 0xc7, 0x84) : QColor(0x1b, 0x5e, 0x20));
                }
                if (answer.getId() == keepAnswer) {
                    questionTree->setCurrentItem(answerItem);
                }
            }
            questionItem->setExpanded(true);
        }
    }
    emptyLabel->setVisible(questions.empty());
    emptyLabel->setText(session.getQuestionCount() == 0 ? "No questions in this session."
                                                        : "No question matches your search.");
    questionTree->setVisible(!questions.empty());
    deleteQuestionButton->setVisible(educator);
    updateButtons();
    fitQuestionList();
}

void SessionViewerPage::fitQuestionList() {
    // Row heights depend on the width (the text wraps), so lay the rows out
    // again for the current width, then size the list to fit all of them.
    questionTree->doItemsLayout();
    int height = 0;
    for (QTreeWidgetItemIterator it(questionTree); *it; ++it) {
        height += questionTree->visualItemRect(*it).height();
    }
    questionTree->setFixedHeight(height + 2 * questionTree->frameWidth() + 4);
}

void SessionViewerPage::clearQuestionSelection() {
    if (questionTree->currentItem() == nullptr && questionTree->selectedItems().isEmpty()) {
        return;
    }
    questionTree->clearSelection();
    questionTree->setCurrentItem(nullptr);  // updateButtons: the answer box goes back to "Pick a question"
    updateButtons();
}

bool SessionViewerPage::keepsQuestionSelected(QWidget* clicked) const {
    // Clicks on a question or answer row, or on what acts on the selected
    // one (answer box, its buttons), keep it. So does scrolling.
    if (qobject_cast<QScrollBar*>(clicked)) {
        return true;
    }
    for (const QWidget* keep : {static_cast<QWidget*>(answerEdit), static_cast<QWidget*>(answerButton),
                                static_cast<QWidget*>(deleteQuestionButton),
                                static_cast<QWidget*>(editAnswerButton),
                                static_cast<QWidget*>(deleteAnswerButton)}) {
        if (clicked == keep || keep->isAncestorOf(clicked)) {
            return true;
        }
    }
    if (clicked == questionTree->viewport()) {
        return false;  // the empty space under the rows (checked by itemAt in eventFilter)
    }
    return questionTree->isAncestorOf(clicked);
}

bool SessionViewerPage::eventFilter(QObject* watched, QEvent* event) {
    if (event->type() == QEvent::MouseButtonPress && isVisible()) {
        auto* clicked = qobject_cast<QWidget*>(watched);
        if (clicked && clicked->window() == window() && isAncestorOf(clicked)) {
            bool keep = keepsQuestionSelected(clicked);
            if (clicked == questionTree->viewport()) {
                const auto* press = static_cast<QMouseEvent*>(event);
                keep = questionTree->itemAt(press->position().toPoint()) != nullptr;
            }
            if (!keep) {
                clearQuestionSelection();
            }
        }
    }
    if (watched == questionTree->viewport() && event->type() == QEvent::Resize) {
        // Wait until the resize is done; changing only the height can't loop.
        QTimer::singleShot(0, this, &SessionViewerPage::fitQuestionList);
    }
    return BasePage::eventFilter(watched, event);
}

void SessionViewerPage::updateButtons() {
    const auto& session = controller->getOpenSession();
    const User* user = controller->getUser();
    const bool educator = controller->getRole() == CourseRole::Educator;
    const int questionId = selectedQuestionId();
    const int answerId = selectedAnswerId();

    const SessionQuestion* question = session ? session->findQuestion(questionId) : nullptr;
    const Answer* answer = question && answerId ? question->findAnswer(answerId) : nullptr;
    const bool mine = answer && user && answer->isBy(user->getId());

    deleteQuestionButton->setEnabled(educator && question != nullptr);
    editAnswerButton->setEnabled(mine);
    deleteAnswerButton->setEnabled(mine || (educator && answer != nullptr));  // educator moderates
    answerEdit->setEnabled(question != nullptr);
    answerButton->setEnabled(question != nullptr);
}

int SessionViewerPage::selectedQuestionId() const {
    QTreeWidgetItem* item = questionTree->currentItem();
    return item ? item->data(0, kQuestionRole).toInt() : 0;
}

int SessionViewerPage::selectedAnswerId() const {
    QTreeWidgetItem* item = questionTree->currentItem();
    return item ? item->data(0, kAnswerRole).toInt() : 0;
}

void SessionViewerPage::onItemClicked(QTreeWidgetItem* item) {
    // A question click plays the moment it was asked.
    const auto& session = controller->getOpenSession();
    if (!item || !session || item->data(0, kAnswerRole).toInt() != 0) {
        return;
    }
    if (const SessionQuestion* question = session->findQuestion(item->data(0, kQuestionRole).toInt())) {
        const long long seconds = session->getOffsetSeconds(question->getTime());
        timeline->flashAt(seconds);  // shows where on the timeline it was asked
        controller->jumpTo(seconds);
    }
}

void SessionViewerPage::flashQuestions(long long from, long long to) {
    const auto& session = controller->getOpenSession();
    if (!session) {
        return;
    }
    flashingQuestions.clear();
    QTreeWidgetItem* first = nullptr;
    for (int i = 0; i < questionTree->topLevelItemCount(); ++i) {
        QTreeWidgetItem* item = questionTree->topLevelItem(i);
        const int id = item->data(0, kQuestionRole).toInt();
        const SessionQuestion* question = session->findQuestion(id);
        if (!question) {
            continue;
        }
        const long long seconds = session->getOffsetSeconds(question->getTime());
        if (seconds >= from && seconds < to) {
            flashingQuestions.insert(id);
            if (!first) {
                first = item;
            }
        }
    }
    if (!first) {
        return;
    }
    // The list is as tall as its rows and the column scrolls: bring the
    // first flashed question into view.
    const QRect row = questionTree->visualItemRect(first);
    const QPoint top = questionTree->viewport()->mapTo(questionScroll->widget(), row.topLeft());
    questionScroll->ensureVisible(top.x(), top.y() + row.height() / 2, 0, row.height() / 2 + 24);

    if (!questionFlashAnimation) {
        questionFlashAnimation = new QVariantAnimation(this);
        questionFlashAnimation->setStartValue(0.0);
        questionFlashAnimation->setEndValue(1.0);
        questionFlashAnimation->setDuration(TimelineWidget::kFlashMs);
        connect(questionFlashAnimation, &QVariantAnimation::valueChanged, this, [this](const QVariant& value) {
            // Two pulses, in step with the timeline's flash.
            questionFlash = std::abs(std::sin(2 * M_PI * value.toDouble()));
            questionTree->viewport()->update();
        });
        connect(questionFlashAnimation, &QVariantAnimation::finished, this, [this] {
            flashingQuestions.clear();
            questionFlash = 0;
            questionTree->viewport()->update();
        });
    }
    questionFlashAnimation->stop();
    questionFlashAnimation->start();
}

void SessionViewerPage::editAnswer() {
    const auto& session = controller->getOpenSession();
    const SessionQuestion* question = session ? session->findQuestion(selectedQuestionId()) : nullptr;
    const Answer* answer = question ? question->findAnswer(selectedAnswerId()) : nullptr;
    if (!answer) {
        return;
    }
    bool ok = false;
    const QString text = askForText("Edit answer", "Your answer:", QString::fromStdString(answer->getText()), &ok);
    if (ok) {
        clearError(questionError);
        controller->editAnswer(answer->getId(), text);
    }
}

void SessionViewerPage::deleteAnswer() {
    const int answerId = selectedAnswerId();
    if (answerId != 0 && confirm("Delete answer", "Delete this answer?", "Delete Answer")) {
        clearError(questionError);
        controller->deleteAnswer(answerId);
    }
}

void SessionViewerPage::deleteQuestion() {
    const int questionId = selectedQuestionId();
    if (questionId != 0 &&
        confirm("Remove question", "Remove this question and its answers from the session?",
                "Remove Question")) {
        clearError(questionError);
        controller->deleteQuestion(questionId);
    }
}

bool SessionViewerPage::showError(const QString& request, Error error) {
    if (request == Request::kPublishSession) {
        setError(publishError, error);
    } else if (request == Request::kAttachRecording || request == Request::kRemoveRecording) {
        setError(recordingError, error);
    } else if (request == Request::kAddAnswer || request == Request::kEditAnswer ||
               request == Request::kDeleteAnswer || request == Request::kDeleteQuestion) {
        setError(questionError, error);
    } else {
        return false;
    }
    return true;
}

void SessionViewerPage::onNotice(AppController::Notice notice) {
    using N = AppController::Notice;
    switch (notice) {
        case N::AnswerSent:
            answerEdit->clear();
            clearError(questionError);
            break;
        case N::AnswerUpdated:
        case N::AnswerDeleted:
        case N::QuestionDeleted:
            clearError(questionError);
            break;
        case N::RecordingAttached:
            changingRecording = false;
            urlEdit->clear();
            startsAtEdit->clear();
            clearError(recordingError);
            player->clear("Click a bar or a question to play that moment.");
            break;
        case N::RecordingRemoved:
            clearError(recordingError);
            player->clear("No recording attached yet.");
            break;
        case N::SessionPublished:
            clearError(publishError);
            break;
        default:
            break;
    }
}
