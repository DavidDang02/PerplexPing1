// VIEW: My Courses (AppController::Page::Courses), shown right after logging
// in. Lists the user's courses (as educator or student), opens one, joins a
// course by its course code, and creates a course. A live session is joined
// from its course page (CoursePage). Account Management and Log Out are in the NavBar's
// user menu.

#pragma once

#include "basepage.h"

class QCheckBox;
class QGroupBox;
class QLineEdit;
class CardList;
class QPushButton;

class CoursesPage : public BasePage {
    Q_OBJECT

public:
    explicit CoursesPage(AppController* controller, QWidget* parent = nullptr);

    void refresh() override;
    bool showError(const QString& request, Error error) override;

protected:
    void changeEvent(QEvent* event) override;  // redraw the join icons when the palette changes

private:
    void updateIcons();
    void openSelected();
    void onNotice(AppController::Notice notice);

    CardList* courseList;
    QLabel* emptyLabel;

    QLineEdit* courseCodeEdit;
    QPushButton* joinCourseButton = nullptr;   // with the join icon
    QLabel* joinCourseError;

    QPushButton* createToggle;  // "Create a course": shows and hides createBox
    QGroupBox* createBox;
    QLineEdit* newCourseEdit;
    QCheckBox* anonymousBox;
    QCheckBox* sharedBox;
    QLabel* createError;

};
