#include "navbar.h"

#include <algorithm>
#include <cmath>
#include <functional>

#include <QApplication>
#include <QEvent>
#include <QFont>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QListWidget>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QPushButton>
#include <QHeaderView>
#include <QToolButton>
#include <QTreeWidget>
#include <QVBoxLayout>

#include "accountdialog.h"
#include "coursesettingsmenu.h"
#include "protocol.h"
#include "viewtext.h"
#include "uifonts.h"

namespace {

constexpr int kIconSize = 44;  // in step with 20 pt text

// A blank pixmap for drawing an icon, sharp on high-DPI screens.
QPixmap blankIcon(qreal dpr) {
    QPixmap pixmap(QSize(kIconSize, kIconSize) * dpr);
    pixmap.setDevicePixelRatio(dpr);
    pixmap.fill(Qt::transparent);
    return pixmap;
}

// The standard "account" icon: a head and shoulders inside a circle.
QIcon makeUserIcon(const QColor& color, qreal dpr) {
    QPixmap pixmap = blankIcon(dpr);
    QPainter p(&pixmap);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF circle(1.5, 1.5, kIconSize - 3, kIconSize - 3);
    p.setPen(QPen(color, 1.8));
    p.setBrush(Qt::NoBrush);
    p.drawEllipse(circle);

    QPainterPath clip;
    clip.addEllipse(circle);
    p.setClipPath(clip);
    p.setPen(Qt::NoPen);
    p.setBrush(color);
    p.drawEllipse(QPointF(kIconSize / 2.0, kIconSize * 0.40), kIconSize * 0.17, kIconSize * 0.17);
    p.drawEllipse(QPointF(kIconSize / 2.0, kIconSize * 0.98), kIconSize * 0.34, kIconSize * 0.30);
    return QIcon(pixmap);
}

// A list: three bullets, each with a line, for the people in a course.
QIcon makeListIcon(const QColor& color, qreal dpr) {
    QPixmap pixmap = blankIcon(dpr);
    QPainter p(&pixmap);
    p.setRenderHint(QPainter::Antialiasing);
    const qreal s = kIconSize;
    for (int i = 0; i < 3; ++i) {
        const qreal y = s * (0.28 + 0.22 * i);
        p.setPen(Qt::NoPen);
        p.setBrush(color);
        p.drawEllipse(QPointF(s * 0.20, y), s * 0.055, s * 0.055);
        p.setPen(QPen(color, 2.4, Qt::SolidLine, Qt::RoundCap));
        p.drawLine(QPointF(s * 0.34, y), QPointF(s * 0.82, y));
    }
    return QIcon(pixmap);
}

// A cog: a toothed wheel with a hole in the middle, for settings.
QIcon makeCogIcon(const QColor& color, qreal dpr) {
    QPixmap pixmap = blankIcon(dpr);
    QPainter p(&pixmap);
    p.setRenderHint(QPainter::Antialiasing);
    const qreal s = kIconSize;
    const QPointF c(s / 2.0, s / 2.0);
    const qreal outer = s * 0.40;  // tooth tips
    const qreal inner = s * 0.30;  // between the teeth
    constexpr int kTeeth = 8;
    constexpr qreal kPi = 3.14159265358979323846;
    // Each tooth: up the left flank, across the tip, down the right flank.
    QPainterPath wheel;
    for (int i = 0; i < kTeeth; ++i) {
        const qreal mid = 2 * kPi * i / kTeeth;
        const qreal step = 2 * kPi / kTeeth;
        const qreal a[4] = {mid - step * 0.30, mid - step * 0.17, mid + step * 0.17, mid + step * 0.30};
        const qreal r[4] = {inner, outer, outer, inner};
        for (int k = 0; k < 4; ++k) {
            const QPointF point(c.x() + r[k] * std::cos(a[k]), c.y() + r[k] * std::sin(a[k]));
            if (i == 0 && k == 0) {
                wheel.moveTo(point);
            } else {
                wheel.lineTo(point);
            }
        }
    }
    wheel.closeSubpath();
    p.setPen(QPen(color, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
    p.drawPath(wheel);
    p.drawEllipse(c, s * 0.12, s * 0.12);
    return QIcon(pixmap);
}

// A bell, with a red badge holding the unread count (none when 0).
QIcon makeBellIcon(const QColor& color, int unread, qreal dpr) {
    QPixmap pixmap = blankIcon(dpr);
    QPainter p(&pixmap);
    p.setRenderHint(QPainter::Antialiasing);
    const qreal s = kIconSize;

    QPainterPath bell;
    bell.moveTo(s * 0.20, s * 0.74);
    bell.cubicTo(s * 0.28, s * 0.64, s * 0.27, s * 0.56, s * 0.27, s * 0.44);
    bell.cubicTo(s * 0.27, s * 0.24, s * 0.38, s * 0.15, s * 0.50, s * 0.15);
    bell.cubicTo(s * 0.62, s * 0.15, s * 0.73, s * 0.24, s * 0.73, s * 0.44);
    bell.cubicTo(s * 0.73, s * 0.56, s * 0.72, s * 0.64, s * 0.80, s * 0.74);
    bell.closeSubpath();
    p.setPen(QPen(color, 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    p.setBrush(Qt::NoBrush);
    p.drawPath(bell);
    p.drawLine(QPointF(s * 0.50, s * 0.08), QPointF(s * 0.50, s * 0.15));  // the hook
    p.setPen(Qt::NoPen);
    p.setBrush(color);
    p.drawEllipse(QPointF(s * 0.50, s * 0.84), s * 0.08, s * 0.08);      // the clapper

    if (unread > 0) {
        const QString text = unread > 9 ? QStringLiteral("9+") : QString::number(unread);
        // The count is drawn at UiFont::kBody (1 pt = 1 px on screen), like all text.
        const qreal h = UiFont::kBody + 6;
        const qreal w = std::max(h, h * 0.6 * text.size() + 6);
        const QRectF badge(s - w, 0, w, h);
        p.setBrush(QColor("#d32f2f"));
        p.drawRoundedRect(badge, badge.height() / 2, badge.height() / 2);
        QFont font = p.font();
        font.setPixelSize(UiFont::kBody);
        font.setBold(true);
        p.setFont(font);
        p.setPen(Qt::white);
        p.drawText(badge, Qt::AlignCenter, text);
    }
    return QIcon(pixmap);
}

QToolButton* makeIconButton(const QString& tip, QWidget* parent) {
    auto* button = new QToolButton(parent);
    button->setAutoRaise(true);  // flat until hovered, like other apps' toolbars
    button->setStyleSheet(UiStyle::kIconButton);  // no grey box; a soft highlight on hover
    button->setIconSize(QSize(kIconSize, kIconSize));
    button->setToolTip(tip);
    button->setCursor(Qt::PointingHandCursor);
    button->setFocusPolicy(Qt::TabFocus);
    return button;
}

}  // namespace

NavBar::NavBar(AppController* controller, QWidget* parent)
    : QFrame(parent), controller(controller) {
    setObjectName("NavBar");
    setFrameShape(QFrame::NoFrame);
    setAutoFillBackground(true);

    // The bar's row, then a 1 px line separating it from the page below.
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(0, 0, 0, 0);
    outer->setSpacing(0);
    auto* layout = new QHBoxLayout;
    layout->setContentsMargins(16, 6, 12, 6);
    layout->setSpacing(4);
    outer->addLayout(layout);
    auto* separator = new QFrame(this);
    separator->setObjectName("NavBarSeparator");
    separator->setFixedHeight(1);
    separator->setStyleSheet("#NavBarSeparator { background-color: palette(mid); border: none; }");
    outer->addWidget(separator);

    // ---- The course row: the path at the left, the cog at the right ----
    courseRow = new QWidget(this);
    auto* courseRowOuter = new QVBoxLayout(courseRow);
    courseRowOuter->setContentsMargins(0, 0, 0, 0);
    courseRowOuter->setSpacing(0);
    auto* courseRowLayout = new QHBoxLayout;
    courseRowLayout->setContentsMargins(16, 4, 12, 4);
    courseRowLayout->setSpacing(4);
    courseRowOuter->addLayout(courseRowLayout);
    auto* courseRowLine = new QFrame(courseRow);
    courseRowLine->setObjectName("NavBarSeparator");
    courseRowLine->setFixedHeight(1);
    courseRowLine->setStyleSheet("#NavBarSeparator { background-color: palette(midlight); border: none; }");
    courseRowOuter->addWidget(courseRowLine);
    crumbsLayout = new QHBoxLayout;
    crumbsLayout->setSpacing(2);
    courseRowLayout->addLayout(crumbsLayout);
    courseRowLayout->addStretch();
    outer->addWidget(courseRow);
    courseRow->hide();

    // ---- Left: the app's name, which goes home ----
    brandButton = new QPushButton("PerplexPing", this);
    brandButton->setFlat(true);
    brandButton->setCursor(Qt::PointingHandCursor);
    brandButton->setToolTip("My Courses");
    brandButton->setFocusPolicy(Qt::TabFocus);
    QFont brandFont = brandButton->font();
    brandFont.setPointSize(UiFont::kBrand);
    brandFont.setBold(true);
    brandButton->setFont(brandFont);
    brandButton->setStyleSheet("QPushButton { border: none; padding: 2px 4px; text-align: left;"
                               " background: transparent; }"
                               "QPushButton:hover { color: palette(highlight); }");
    auto* left = new QHBoxLayout;
    left->setSpacing(8);
    left->addWidget(brandButton);
    left->addStretch();

    // ---- Middle: "Educator View" / "Student View" inside a course ----
    viewLabel = new QLabel(this);
    QFont viewFont = viewLabel->font();
    viewFont.setPointSize(UiFont::kSubheading);
    viewFont.setBold(true);
    viewLabel->setFont(viewFont);
    viewLabel->setAlignment(Qt::AlignCenter);

    // ---- Right: people (in a course), bell, then user ----
    membersButton = makeIconButton("People", this);
    bellButton = makeIconButton("Notifications", this);
    userButton = makeIconButton("Account", this);
    auto* right = new QHBoxLayout;
    right->addStretch();
    right->addWidget(membersButton);
    right->addWidget(bellButton);
    right->addWidget(userButton);

    // The cog with its words, at the right of the course row.
    settingsButton = makeIconButton("Course settings", courseRow);
    settingsButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    settingsButton->setIconSize(QSize(kIconSize * 2 / 3, kIconSize * 2 / 3));
    courseRowLayout->addWidget(settingsButton);

    // Three columns, the outer two always the same width, so the middle
    // label sits at the bar's centre whatever is on either side.
    layout->addLayout(left, 1);
    layout->addWidget(viewLabel);
    layout->addLayout(right, 1);

    // ---- Cog menu ----
    settingsMenu = new CourseSettingsMenu(controller, this);

    // ---- People menu ----
    membersPopup = makePopup();
    membersPopup->setFixedWidth(520);
    auto* membersLayout = new QVBoxLayout(membersPopup);
    membersLayout->setContentsMargins(12, 10, 12, 10);
    auto* membersTitle = new QLabel("People", membersPopup);
    QFont membersTitleFont = membersTitle->font();
    membersTitleFont.setPointSize(UiFont::kSubheading);
    membersTitleFont.setBold(true);
    membersTitle->setFont(membersTitleFont);
    membersLayout->addWidget(membersTitle);
    membersCountLabel = new QLabel(membersPopup);
    membersCountLabel->setStyleSheet("color: palette(placeholder-text);");
    membersLayout->addWidget(membersCountLabel);
    membersList = new QTreeWidget(membersPopup);
    membersList->setColumnCount(2);
    membersList->setHeaderLabels({"Name", "Role"});
    membersList->setRootIsDecorated(false);
    membersList->setSelectionMode(QAbstractItemView::NoSelection);
    membersList->setFocusPolicy(Qt::NoFocus);
    membersList->setFrameShape(QFrame::NoFrame);
    membersList->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    membersList->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    membersList->header()->setStretchLastSection(false);
    membersList->setFixedHeight(420);
    membersLayout->addWidget(membersList);

    // ---- Bell menu ----
    bellPopup = makePopup();
    bellPopup->setFixedWidth(520);
    auto* bellLayout = new QVBoxLayout(bellPopup);
    bellLayout->setContentsMargins(12, 10, 12, 10);
    auto* bellHeader = new QHBoxLayout;
    auto* bellTitle = new QLabel("Notifications", bellPopup);
    QFont titleFont = bellTitle->font();
    titleFont.setPointSize(UiFont::kSubheading);
    titleFont.setBold(true);
    bellTitle->setFont(titleFont);
    clearButton = new QPushButton("Clear all", bellPopup);
    clearButton->setFlat(true);
    clearButton->setCursor(Qt::PointingHandCursor);
    bellHeader->addWidget(bellTitle);
    bellHeader->addStretch();
    bellHeader->addWidget(clearButton);
    bellLayout->addLayout(bellHeader);
    notificationList = new QListWidget(bellPopup);
    notificationList->setWordWrap(true);
    notificationList->setFrameShape(QFrame::NoFrame);
    notificationList->setFixedHeight(420);
    notificationList->setCursor(Qt::PointingHandCursor);
    notificationList->setStyleSheet("QListWidget::item { padding: 6px 2px;"
                                    " border-bottom: 1px solid palette(midlight); }");
    bellLayout->addWidget(notificationList);
    noNotificationsLabel = new QLabel("No notifications yet.", bellPopup);
    noNotificationsLabel->setAlignment(Qt::AlignCenter);
    noNotificationsLabel->setStyleSheet("color: palette(placeholder-text); padding: 24px;");
    bellLayout->addWidget(noNotificationsLabel);

    // ---- User menu ----
    userPopup = makePopup();
    userPopup->setMinimumWidth(340);
    auto* userLayout = new QVBoxLayout(userPopup);
    userLayout->setContentsMargins(16, 14, 16, 14);
    userLayout->setSpacing(4);
    nameLabel = new QLabel(userPopup);
    QFont nameFont = nameLabel->font();
    nameFont.setPointSize(UiFont::kSubheading);
    nameFont.setBold(true);
    nameLabel->setFont(nameFont);
    emailLabel = new QLabel(userPopup);
    emailLabel->setStyleSheet("color: palette(placeholder-text);");
    emailLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    userLayout->addWidget(nameLabel);
    userLayout->addWidget(emailLabel);
    auto addLine = [this, userLayout] {
        auto* line = new QFrame(userPopup);
        line->setFrameShape(QFrame::HLine);
        line->setFrameShadow(QFrame::Sunken);
        userLayout->addSpacing(8);
        userLayout->addWidget(line);
        userLayout->addSpacing(8);
    };
    addLine();

    // ---- Account Management (email, password, delete), between two lines ----
    accountButton = new QPushButton("Account Management", userPopup);
    accountButton->setCursor(Qt::PointingHandCursor);
    userLayout->addWidget(accountButton);
    accountDialog = new AccountDialog(controller, this);
    addLine();
    logoutButton = new QPushButton("Log Out", userPopup);
    logoutButton->setCursor(Qt::PointingHandCursor);
    logoutButton->setStyleSheet(UiStyle::kDangerButton);
    userLayout->addWidget(logoutButton);

    // ---- Wiring ----
    connect(brandButton, &QPushButton::clicked, controller, &AppController::goHome);
    connect(bellButton, &QToolButton::clicked, this, [this] {
        refreshNotifications();
        showPopup(bellPopup, bellButton);
    });
    connect(membersButton, &QToolButton::clicked, this, [this] {
        refreshMembers();
        showPopup(membersPopup, membersButton);
    });
    connect(settingsButton, &QToolButton::clicked, this, [this] {
        settingsMenu->refresh();
        showPopup(settingsMenu, settingsButton);
    });
    connect(userButton, &QToolButton::clicked, this, [this] {
        refresh();
        showPopup(userPopup, userButton);
    });
    connect(accountButton, &QPushButton::clicked, this, [this] {
        userPopup->hide();
        accountDialog->showWindow();
    });
    connect(logoutButton, &QPushButton::clicked, this, [this] {
        userPopup->hide();
        this->controller->logOut();
    });
    connect(clearButton, &QPushButton::clicked, controller, &AppController::clearNotifications);
    connect(notificationList, &QListWidget::itemClicked, this, [this](QListWidgetItem* item) {
        const int index = notificationList->row(item);
        bellPopup->hide();
        this->controller->openNotification(index);
    });
    connect(controller, &AppController::notificationsChanged, this, [this] {
        updateIcons();
        if (bellPopup->isVisible()) {
            refreshNotifications();
        }
    });
    connect(controller, &AppController::stateChanged, this, &NavBar::refresh);
    // A Qt::Popup is its own window: without this it stays on screen over
    // other apps when you switch away.
    connect(qApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state) {
        if (state != Qt::ApplicationActive) {
            hidePopups();
        }
    });

    updateIcons();
    refreshNotifications();
}

QFrame* NavBar::makePopup() {
    // A Qt::Popup closes by itself on a click anywhere else, like a menu.
    auto* popup = new QFrame(this, Qt::Popup);
    popup->setFrameShape(QFrame::StyledPanel);
    popup->setAttribute(Qt::WA_NoMouseReplay);  // clicking the icon again just closes it
    popup->installEventFilter(this);
    return popup;
}

void NavBar::showPopup(QFrame* popup, QWidget* anchor) {
    QWidget* win = window();
    win->installEventFilter(this);  // close on move or resize (once per filter)

    // The window's inside, in screen coordinates, less a small margin.
    constexpr int kMargin = 8;
    const QRect inside = QRect(win->mapToGlobal(QPoint(0, 0)), win->size())
                             .adjusted(kMargin, 0, -kMargin, -kMargin);
    const int top = anchor->mapToGlobal(QPoint(0, anchor->height() + 4)).y();

    // Each popup's own width limits, remembered the first time, so a small
    // window can narrow it and a bigger one gives the width back.
    if (!popup->property("naturalMinWidth").isValid()) {
        popup->setProperty("naturalMinWidth", popup->minimumWidth());
        popup->setProperty("naturalMaxWidth", popup->maximumWidth());
    }
    const int availableWidth = std::max(0, inside.width());
    const int availableHeight = std::max(0, inside.bottom() - top);
    popup->setMinimumWidth(std::min(popup->property("naturalMinWidth").toInt(), availableWidth));
    popup->setMaximumWidth(std::min(popup->property("naturalMaxWidth").toInt(), availableWidth));
    popup->setMaximumHeight(availableHeight);  // lists inside scroll
    popup->adjustSize();

    // Right edge under the icon's right edge, kept inside the window.
    int x = anchor->mapToGlobal(QPoint(anchor->width(), 0)).x() - popup->width();
    x = std::max(inside.left(), std::min(x, inside.right() + 1 - popup->width()));
    popup->move(x, top);
    popup->show();
}

void NavBar::hidePopups() {
    bellPopup->hide();
    membersPopup->hide();
    userPopup->hide();
    settingsMenu->hide();
}

bool NavBar::showError(const QString& request, Error error) {
    return accountDialog->showError(request, error) || settingsMenu->showError(request, error);
}

bool NavBar::eventFilter(QObject* watched, QEvent* event) {
    // Notifications count as read once the menu closes (so the unread ones
    // stay bold while it is open).
    if (watched == bellPopup && event->type() == QEvent::Hide) {
        controller->markNotificationsRead();
    }
    // The window moved, resized or went away: the popups would be left
    // floating where it was.
    if (watched == window() && (event->type() == QEvent::Move || event->type() == QEvent::Resize ||
                                event->type() == QEvent::Hide ||
                                event->type() == QEvent::WindowStateChange)) {
        hidePopups();
    }
    return QFrame::eventFilter(watched, event);
}

void NavBar::changeEvent(QEvent* event) {
    if (event->type() == QEvent::PaletteChange || event->type() == QEvent::StyleChange) {
        updateIcons();
    }
    QFrame::changeEvent(event);
}

void NavBar::refreshCrumbs() {
    using Page = AppController::Page;
    const Page page = controller->getPage();
    const auto& detail = controller->getOpenCourse();
    const auto& session = controller->getOpenSession();
    const bool inSession = page == Page::StudentLive || page == Page::EducatorLive ||
                           page == Page::SessionViewer;
    const QString courseName = detail ? QString::fromStdString(detail->course.getName()) : QString();
    const QString sessionName = inSession && session ? QString::fromStdString(session->getName()) : QString();

    // Rebuilt only when it changes, so a link under the mouse isn't
    // replaced on every redraw.
    const QString key = courseName + QChar(0) + sessionName + QChar(0) + QString::number(inSession);
    if (key == shownCrumbs) {
        return;
    }
    shownCrumbs = key;
    // deleteLater: the link that was just clicked may be one of them.
    while (QLayoutItem* item = crumbsLayout->takeAt(0)) {
        if (QWidget* widget = item->widget()) {
            widget->hide();
            widget->deleteLater();
        }
        delete item;
    }

    // Long names are cut with "…"; the whole name is in the tooltip.
    constexpr int kMaxCrumbWidth = 420;
    auto fitted = [this](const QString& text) {
        return fontMetrics().elidedText(text, Qt::ElideRight, kMaxCrumbWidth);
    };
    auto addLink = [this, &fitted](const QString& text, const std::function<void()>& go) {
        auto* link = new QPushButton(fitted(text), courseRow);
        link->setToolTip(text);
        link->setCursor(Qt::PointingHandCursor);
        link->setFocusPolicy(Qt::TabFocus);
        link->setStyleSheet("QPushButton { border: none; background: transparent; padding: 2px 4px;"
                            " color: palette(link); }"
                            "QPushButton:hover { text-decoration: underline; }");
        connect(link, &QPushButton::clicked, this, go);
        crumbsLayout->addWidget(link);
    };
    auto addSeparator = [this] {
        auto* arrow = new QLabel("›", courseRow);
        arrow->setStyleSheet("color: palette(placeholder-text); padding: 0 4px;");
        crumbsLayout->addWidget(arrow);
    };
    auto addCurrent = [this, &fitted](const QString& text) {
        auto* here = new QLabel(fitted(text), courseRow);
        here->setToolTip(text);
        here->setStyleSheet("font-weight: 600; padding: 2px 4px;");
        crumbsLayout->addWidget(here);
    };

    addLink("My Courses", [this] { controller->goHome(); });
    addSeparator();
    const QString courseText = courseName.isEmpty() ? QString("Course") : courseName;
    if (inSession) {
        // The session keeps running when the educator steps out of it.
        addLink(courseText, [this] { controller->leaveSession(); });
        addSeparator();
        addCurrent(sessionName.isEmpty() ? QString("Session") : sessionName);
    } else {
        addCurrent(courseText);
    }
}

void NavBar::refreshPageControls() {
    using Page = AppController::Page;
    const Page page = controller->getPage();
    const bool inCourse = page != Page::Login && page != Page::Courses;
    viewLabel->setText(inCourse ? ViewText::formatRoleView(controller->getRole()) : QString());
    courseRow->setVisible(inCourse);
    if (inCourse) {
        refreshCrumbs();
        const bool educator = controller->getRole() == CourseRole::Educator;
        settingsButton->setText(educator ? " Course settings" : " Notification settings");
        settingsButton->setToolTip(educator ? "This course's settings and notifications"
                                            : "Which of this course's notifications you get");
    }
    membersButton->setVisible(inCourse);
    if (!inCourse) {
        membersPopup->hide();
    } else if (membersPopup->isVisible()) {
        refreshMembers();  // someone joined (courseChanged reloads the course)
    }
    if (!inCourse) {
        settingsMenu->hide();
    } else if (settingsMenu->isVisible()) {
        settingsMenu->refresh();
    }
}

void NavBar::refresh() {
    refreshPageControls();
    if (const User* user = controller->getUser()) {
        nameLabel->setText(QString::fromStdString(user->getName()));
        emailLabel->setText(QString::fromStdString(user->getEmail()));
        if (accountDialog->isVisible()) {
            accountDialog->refresh();
        }
    } else {
        nameLabel->clear();
        emailLabel->clear();
        accountDialog->hide();
        userPopup->hide();
        bellPopup->hide();
    }
}

void NavBar::refreshMembers() {
    membersList->clear();
    const auto& detail = controller->getOpenCourse();
    if (!detail) {
        membersCountLabel->clear();
        return;
    }
    const int me = controller->getUser() ? controller->getUser()->getId() : 0;
    // The server sends the educator first, then the students by name; keep
    // that, but make sure educators lead even if that ever changes.
    std::vector<CourseMember> members = detail->members;
    std::stable_sort(members.begin(), members.end(), [](const CourseMember& a, const CourseMember& b) {
        return (a.role == CourseRole::Educator) > (b.role == CourseRole::Educator);
    });
    for (const CourseMember& member : members) {
        auto* item = new QTreeWidgetItem(membersList, {ViewText::formatMemberName(member, me),
                                                       ViewText::formatRole(member.role)});
        if (member.role == CourseRole::Educator) {
            QFont font = item->font(0);
            font.setBold(true);
            item->setFont(0, font);
            item->setFont(1, font);
        }
    }
    membersCountLabel->setText(ViewText::formatMemberCounts(members));
}

void NavBar::refreshNotifications() {
    const std::vector<AppNotification>& notifications = controller->getNotifications();
    notificationList->clear();
    for (const AppNotification& n : notifications) {
        auto* item = new QListWidgetItem(
            ViewText::formatNotification(n) + "\n" + ViewText::formatTimeAgo(n.time), notificationList);
        if (!n.read) {
            QFont font = item->font();
            font.setBold(true);
            item->setFont(font);
        }
    }
    const bool empty = notifications.empty();
    notificationList->setVisible(!empty);
    noNotificationsLabel->setVisible(empty);
    clearButton->setEnabled(!empty);
    bellPopup->adjustSize();
}

void NavBar::updateIcons() {
    if (!bellButton || !userButton || !settingsButton || !membersButton) {
        return;  // still being built
    }
    const QColor color = palette().color(QPalette::WindowText);
    const qreal dpr = devicePixelRatioF();
    const int unread = controller->getUnreadCount();
    bellButton->setIcon(makeBellIcon(color, unread, dpr));
    bellButton->setToolTip(unread > 0 ? QString("Notifications (%1 unread)").arg(unread)
                                      : QString("Notifications"));
    userButton->setIcon(makeUserIcon(color, dpr));
    settingsButton->setIcon(makeCogIcon(color, dpr));
    membersButton->setIcon(makeListIcon(color, dpr));
}
