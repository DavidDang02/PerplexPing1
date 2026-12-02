#include "coursesettingsmenu.h"

#include <QCheckBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QVBoxLayout>

#include "confirmdialog.h"
#include "protocol.h"
#include "sessionquestion.h"
#include "uifonts.h"
#include "viewtext.h"

namespace Request = Protocol::Request;

namespace {

QLabel* makeTitle(const QString& text, QWidget* parent) {
    auto* label = new QLabel(text, parent);
    QFont font = label->font();
    font.setPointSize(UiFont::kSubheading);
    font.setBold(true);
    label->setFont(font);
    return label;
}

QLabel* makeHint(const QString& text, QWidget* parent) {
    auto* label = new QLabel(text, parent);
    label->setStyleSheet("color: palette(placeholder-text);");
    label->setWordWrap(true);
    return label;
}

}  // namespace

CourseSettingsMenu::CourseSettingsMenu(AppController* controller, QWidget* parent)
    : QFrame(parent, Qt::Popup), controller(controller) {
    setFrameShape(QFrame::StyledPanel);
    setAttribute(Qt::WA_NoMouseReplay);  // clicking the cog again just closes it
    setFixedWidth(720);

    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(16, 14, 16, 14);
    layout->setSpacing(6);

    // ---- Course Settings (educator) ----
    courseSection = new QWidget(this);
    auto* courseLayout = new QVBoxLayout(courseSection);
    courseLayout->setContentsMargins(0, 0, 0, 0);
    courseLayout->setSpacing(6);
    courseLayout->addWidget(makeTitle("Course Settings", courseSection));
    // A label above the box, so it reads as renaming the course.
    auto* courseNameLabel = new QLabel("Change course name", courseSection);
    courseNameEdit = new QLineEdit(courseSection);
    courseNameEdit->setPlaceholderText("Course name");
    courseNameLabel->setBuddy(courseNameEdit);
    courseLayout->addWidget(courseNameLabel);
    courseLayout->addWidget(courseNameEdit);
    anonymousBox = new QCheckBox("Anonymous: hide students' names from other students",
                                 courseSection);
    anonymousBox->setToolTip("You still see their names.");
    sharedBox = new QCheckBox("Questions shared: students see everyone's questions",
                              courseSection);
    sharedBox->setToolTip("Once a session is published.");
    courseLayout->addWidget(anonymousBox);
    courseLayout->addWidget(sharedBox);
    auto* buttons = new QHBoxLayout;
    saveButton = new QPushButton("Save Settings", courseSection);
    saveButton->setCursor(Qt::PointingHandCursor);
    deleteButton = new QPushButton("Delete Course…", courseSection);
    deleteButton->setStyleSheet(UiStyle::kDangerButton);  // like Log Out
    deleteButton->setCursor(Qt::PointingHandCursor);
    buttons->addWidget(saveButton);
    buttons->addStretch();
    buttons->addWidget(deleteButton);
    courseLayout->addSpacing(4);
    courseLayout->addLayout(buttons);
    settingsError = new QLabel(courseSection);
    UiStyle::setErrorBox(settingsError);
    settingsError->setWordWrap(true);
    settingsError->hide();
    courseLayout->addWidget(settingsError);
    auto* line = new QFrame(courseSection);
    line->setFrameShape(QFrame::HLine);
    line->setFrameShadow(QFrame::Sunken);
    courseLayout->addSpacing(8);
    courseLayout->addWidget(line);
    courseLayout->addSpacing(8);
    layout->addWidget(courseSection);

    // ---- Notifications (everyone) ----
    layout->addWidget(makeTitle("Notifications", this));
    layout->addWidget(makeHint("Which of this course's notifications show in the bell.", this));
    // Each role sees the ones it can get.
    sessionPostedBox = new QCheckBox("Session published", this);  // students
    sessionPostedBox->setToolTip("When a session of this course is published.");
    answeredBox = new QCheckBox("Your questions answered", this);  // students
    answeredBox->setToolTip("When someone answers a question you asked.");
    sessionLiveBox = new QCheckBox("Session went live", this);  // students
    sessionLiveBox->setToolTip("When your educator starts a session of this course.");
    joinedBox = new QCheckBox("Student joined a live session", this);  // educator
    joinedBox->setToolTip("When a student comes into a live session of this course.");
    joinedCourseBox = new QCheckBox("Student joined the course", this);  // educator
    joinedCourseBox->setToolTip("When a student joins this course with its course code.");
    unansweredBox = new QCheckBox(  // educator
        QString("Question unanswered for %1 hours").arg(SessionQuestion::kUnansweredAfter.count()), this);
    unansweredBox->setToolTip("When a student's question has had no answer for a day.");
    layout->addWidget(sessionLiveBox);
    layout->addWidget(sessionPostedBox);
    layout->addWidget(answeredBox);
    layout->addWidget(joinedCourseBox);
    layout->addWidget(joinedBox);
    layout->addWidget(unansweredBox);

    // ---- Wiring ----
    connect(saveButton, &QPushButton::clicked, this, &CourseSettingsMenu::save);
    connect(courseNameEdit, &QLineEdit::returnPressed, this, &CourseSettingsMenu::save);
    connect(deleteButton, &QPushButton::clicked, this, &CourseSettingsMenu::deleteCourse);
    for (QCheckBox* box : {sessionPostedBox, answeredBox, sessionLiveBox, joinedBox, joinedCourseBox,
                           unansweredBox}) {
        connect(box, &QCheckBox::toggled, this, &CourseSettingsMenu::saveNotifications);
    }
    connect(controller, &AppController::notice, this, [this](AppController::Notice notice) {
        if (notice == AppController::Notice::CourseUpdated) {
            // Not fillSettings here: the open course still holds the old
            // values until refreshCourse's reply arrives; refresh() fills
            // the boxes then.
            settingsError->hide();
        }
    });
}

void CourseSettingsMenu::refresh() {
    const auto& detail = controller->getOpenCourse();
    if (!detail) {
        hide();
        return;
    }
    const Course& course = detail->course;
    const bool educator = controller->getRole() == CourseRole::Educator;
    courseSection->setVisible(educator);

    if (course.getId() != shownCourseId) {
        shownCourseId = course.getId();
        settingsError->hide();
        fillSettings(course);
    } else if (shownSettings != std::make_tuple(course.getName(), course.isAnonymous(),
                                                course.areQuestionsShared())) {
        // Changed on the server (saved here, or by the educator elsewhere).
        fillSettings(course);
    }

    const NotificationSettings notifications = controller->getNotificationSettings(course.getId());
    // Each box, what it shows, and whether it is the educator's (or the students').
    const std::tuple<QCheckBox*, bool, bool> boxes[] = {
        {sessionLiveBox, notifications.sessionStarted, false},
        {sessionPostedBox, notifications.sessionPublished, false},
        {answeredBox, notifications.questionAnswered, false},
        {joinedCourseBox, notifications.studentJoinedCourse, true},
        {joinedBox, notifications.studentJoinedSession, true},
        {unansweredBox, notifications.questionUnanswered, true},
    };
    for (const auto& [box, checked, forEducator] : boxes) {
        const QSignalBlocker block(box);
        box->setChecked(checked);
        box->setVisible(forEducator == educator);
    }
    adjustSize();
}

bool CourseSettingsMenu::showError(const QString& request, Error error) {
    if (!isVisible() || (request != Request::kUpdateCourse && request != Request::kDeleteCourse)) {
        return false;
    }
    settingsError->setText(ViewText::getErrorText(error));
    settingsError->setVisible(error != Error::None);
    adjustSize();
    return true;
}

void CourseSettingsMenu::fillSettings(const Course& course) {
    shownSettings = {course.getName(), course.isAnonymous(), course.areQuestionsShared()};
    courseNameEdit->setText(QString::fromStdString(course.getName()));
    anonymousBox->setChecked(course.isAnonymous());
    sharedBox->setChecked(course.areQuestionsShared());
}

void CourseSettingsMenu::save() {
    settingsError->hide();
    controller->updateCourse(courseNameEdit->text(), anonymousBox->isChecked(),
                             sharedBox->isChecked());
}

void CourseSettingsMenu::deleteCourse() {
    const auto& detail = controller->getOpenCourse();
    if (!detail) {
        return;
    }
    const QString name = QString::fromStdString(detail->course.getName());
    hide();  // the question box goes over the window, not this menu
    if (confirmDestructive(parentWidget(), "Delete course",
                           "Delete \"" + name + "\" with all of its sessions, questions and "
                           "answers? Your students lose access too. This can't be undone.",
                           "Delete Course")) {
        controller->deleteCourse();
    }
}

void CourseSettingsMenu::saveNotifications() {
    if (shownCourseId == 0) {
        return;
    }
    NotificationSettings settings = controller->getNotificationSettings(shownCourseId);
    settings.sessionPublished = sessionPostedBox->isChecked();
    settings.questionAnswered = answeredBox->isChecked();
    settings.sessionStarted = sessionLiveBox->isChecked();
    settings.studentJoinedSession = joinedBox->isChecked();
    settings.studentJoinedCourse = joinedCourseBox->isChecked();
    settings.questionUnanswered = unansweredBox->isChecked();
    controller->setNotificationSettings(shownCourseId, settings);
}
