#include "coursespage.h"

#include <QCheckBox>
#include <QEvent>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QVBoxLayout>

#include "cardlist.h"
#include "icons.h"
#include "protocol.h"
#include "viewtext.h"

namespace Request = Protocol::Request;

CoursesPage::CoursesPage(AppController* controller, QWidget* parent)
    : BasePage(controller, parent) {
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(16, 12, 16, 12);

    // ---- My Courses (the account menu and Log Out are in the NavBar) ----
    layout->addWidget(makeHeading("My Courses"));
    courseList = new CardList(1, this);  // course cards; scrolls when they don't fit
    // The cards take all the height the window has, so Join a course and
    // Create a course sit at the bottom of the window.
    layout->addWidget(courseList, 1);
    emptyLabel = new QLabel("You aren't in any courses yet. Join one with its course code, "
                            "or create your own below.", this);
    emptyLabel->setWordWrap(true);
    // With no courses, the hint stays at the top and takes the cards' place,
    // so the boxes are still at the bottom.
    layout->addWidget(emptyLabel, 1, Qt::AlignTop);

    // ---- Join a course (a live session is joined from its course page) ----
    auto* joinRow = new QHBoxLayout;

    auto* joinCourseBox = new QGroupBox("Join a course", this);
    auto* joinCourseLayout = new QVBoxLayout(joinCourseBox);
    auto* joinCourseRow = new QHBoxLayout;
    courseCodeEdit = new QLineEdit(joinCourseBox);
    courseCodeEdit->setPlaceholderText("Course code, e.g. K7M2QX");
    joinCourseButton = new QPushButton("Join Course", joinCourseBox);
    joinCourseButton->setStyleSheet(UiStyle::kPrimaryButton);
    joinCourseRow->addWidget(courseCodeEdit);
    joinCourseRow->addWidget(joinCourseButton);
    joinCourseLayout->addLayout(joinCourseRow);
    joinCourseError = makeErrorLabel();
    joinCourseLayout->addWidget(joinCourseError);
    joinRow->addWidget(joinCourseBox);

    layout->addLayout(joinRow);
    const int iconSize = QFontMetrics(joinCourseButton->font()).height();
    joinCourseButton->setIconSize(QSize(iconSize, iconSize));
    joinCourseButton->setCursor(Qt::PointingHandCursor);
    updateIcons();

    // ---- Create a course: an outline button that opens the form ----
    createToggle = new QPushButton("Create a course", this);
    createToggle->setCursor(Qt::PointingHandCursor);
    createToggle->setCheckable(true);
    layout->addWidget(createToggle, 0, Qt::AlignLeft);
    createBox = new QGroupBox("Create a course (you'll be its educator)", this);
    createBox->hide();  // until "Create a course" is clicked
    auto* createLayout = new QVBoxLayout(createBox);
    auto* createRow = new QHBoxLayout;
    newCourseEdit = new QLineEdit(createBox);
    newCourseEdit->setPlaceholderText("Course name, e.g. CSCI 187");
    auto* createButton = new QPushButton("Create", createBox);
    createButton->setStyleSheet(UiStyle::kPrimaryButton);
    auto* cancelCreate = new QPushButton("Cancel", createBox);
    cancelCreate->setCursor(Qt::PointingHandCursor);
    connect(cancelCreate, &QPushButton::clicked, this, [this] {
        clearError(createError);
        createToggle->setChecked(false);
    });
    createRow->addWidget(newCourseEdit);
    createRow->addWidget(createButton);
    createRow->addWidget(cancelCreate);
    createLayout->addLayout(createRow);
    auto* toggles = new QHBoxLayout;
    anonymousBox = new QCheckBox("Anonymous (hide students' names from classmates)", createBox);
    sharedBox = new QCheckBox("Share questions with the class once published", createBox);
    sharedBox->setChecked(true);
    toggles->addWidget(anonymousBox);
    toggles->addSpacing(32);  // keep the two options visibly apart
    toggles->addWidget(sharedBox);
    toggles->addStretch();
    createLayout->addLayout(toggles);
    createError = makeErrorLabel();
    createLayout->addWidget(createError);
    layout->addWidget(createBox);

    // ---- Wiring: every box is sent as typed, even empty (the server decides) ----
    // Double-click (or Enter on) a card to open it.
    connect(courseList, &QListWidget::itemActivated, this, &CoursesPage::openSelected);
    connect(courseList, &QListWidget::itemClicked, this, &CoursesPage::openSelected);  // one click opens
    // While the form is open its button hides; Cancel (or creating the
    // course) folds the form away and brings the button back.
    connect(createToggle, &QPushButton::toggled, this, [this](bool open) {
        createBox->setVisible(open);
        createToggle->setVisible(!open);
        if (open) {
            newCourseEdit->setFocus();
        }
    });

    auto joinCourse = [this] {
        clearError(joinCourseError);
        if (courseCodeEdit->text().trimmed().isEmpty()) {
            setErrorText(joinCourseError, "Type a course code first.");
            return;
        }
        this->controller->joinCourse(courseCodeEdit->text());
    };
    connect(joinCourseButton, &QPushButton::clicked, this, joinCourse);
    connect(courseCodeEdit, &QLineEdit::returnPressed, this, joinCourse);

    auto create = [this] {
        clearError(createError);
        this->controller->createCourse(newCourseEdit->text(), anonymousBox->isChecked(),
                                       sharedBox->isChecked());
    };
    connect(createButton, &QPushButton::clicked, this, create);
    connect(newCourseEdit, &QLineEdit::returnPressed, this, create);

    connect(controller, &AppController::notice, this, &CoursesPage::onNotice);

    UiFont::styleSectionTitles(this);  // box titles as sub-headings
}

void CoursesPage::refresh() {
    // Keep the highlighted course across redraws.
    const int selectedId = courseList->currentItem()
                               ? courseList->currentItem()->data(Qt::UserRole).toInt()
                               : 0;
    courseList->clear();
    for (const Course& course : controller->getCourses()) {
        auto* item = new QListWidgetItem(ViewText::formatCourseRow(course), courseList);
        item->setData(Qt::UserRole, course.getId());
        item->setData(CardList::kTitleRole, QString::fromStdString(course.getName()));
        item->setData(CardList::kBadgeRole, ViewText::formatRole(course.getRole()));
        item->setData(CardList::kDetailRole, ViewText::formatCourseCardDetail(course));
        item->setToolTip("Click to open");
        if (course.getId() == selectedId) {
            courseList->setCurrentItem(item);
        }
    }
    emptyLabel->setVisible(controller->getCourses().empty());
    courseList->setVisible(!controller->getCourses().empty());  // no empty box above the hint
}

bool CoursesPage::showError(const QString& request, Error error) {
    if (request == Request::kJoinCourse) {
        setError(joinCourseError, error);
    } else if (request == Request::kCreateCourse) {
        setError(createError, error);
    } else {
        return false;
    }
    return true;
}

void CoursesPage::openSelected() {
    if (QListWidgetItem* item = courseList->currentItem()) {
        controller->openCourse(item->data(Qt::UserRole).toInt());
    }
}

void CoursesPage::onNotice(AppController::Notice notice) {
    using N = AppController::Notice;
    switch (notice) {
        case N::CourseJoined:
            courseCodeEdit->clear();
            clearError(joinCourseError);
            break;
        case N::CourseCreated:
            newCourseEdit->clear();
            anonymousBox->setChecked(false);
            sharedBox->setChecked(true);
            clearError(createError);
            createToggle->setChecked(false);  // done: fold the form away
            break;
        case N::LoggedOut:
        case N::AccountDeleted:
        case N::LoggedOutElsewhere:
            courseCodeEdit->clear();
            newCourseEdit->clear();
            createToggle->setChecked(false);
            clearErrors();
            break;
        default:
            break;
    }
}

void CoursesPage::changeEvent(QEvent* event) {
    if (event->type() == QEvent::PaletteChange || event->type() == QEvent::StyleChange) {
        updateIcons();  // follow light / dark mode
    }
    BasePage::changeEvent(event);
}

void CoursesPage::updateIcons() {
    if (!joinCourseButton) {
        return;  // still being built
    }
    joinCourseButton->setIcon(Icons::makeJoinIcon(Qt::white,  // on the blue button
                                                   joinCourseButton->iconSize().width(),
                                                   devicePixelRatioF()));
}
