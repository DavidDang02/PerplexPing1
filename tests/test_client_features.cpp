// The client's newer features, checked through their public API: which
// pushes reach the bell (and the settings that turn them off), the
// timeline's playhead, flash and bar clicks, the session viewer's flashing
// questions, deselecting and Recording card, and the NavBar's path row and
// cog. Widgets are driven with the same events a click or key sends; the
// page tests run against a real server like tests/test_e2e.cpp.

#include "doctest.h"

#include <QApplication>
#include <QCoreApplication>
#include <QElapsedTimer>
#include <QHostAddress>
#include <QImage>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QShortcut>
#include <QSqlDatabase>
#include <QSqlQuery>
#include <QToolButton>
#include <QTreeWidget>

#include <algorithm>
#include <functional>
#include <memory>
#include <vector>

#include "appcontroller.h"
#include "database.h"
#include "navbar.h"
#include "passwordhasher.h"
#include "perplexserver.h"
#include "protocol.h"
#include "serverclient.h"
#include "sessionviewerpage.h"
#include "timelinewidget.h"
#include "videoplayer.h"

namespace {

using Page = AppController::Page;
using Kind = AppNotification::Kind;

bool waitFor(const std::function<bool()>& done, int ms = 3000) {
    QElapsedTimer timer;
    timer.start();
    while (!done() && timer.elapsed() < ms) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
    }
    return done();
}

void settle(int ms = 150) {
    waitFor([] { return false; }, ms);
}

// One running copy of the app, as one person (as in tests/test_e2e.cpp).
struct App {
    ServerClient client;
    AppController controller;

    explicit App(int port)
        : client(QUrl(QStringLiteral("ws://127.0.0.1:%1").arg(port))), controller(&client) {
        client.start();
        REQUIRE(waitFor([this] { return controller.isConnected(); }));
    }
    AppController* operator->() { return &controller; }
    void signUp(const QString& name) {
        controller.registerUser(name, QStringLiteral("password123"), name + QStringLiteral("@scu.edu"));
        REQUIRE(waitFor([this] { return controller.getPage() == Page::Courses; }));
    }
    const Session& open() const {
        REQUIRE(controller.getOpenSession().has_value());
        return *controller.getOpenSession();
    }
    int count(Kind kind) const {
        const auto& all = controller.getNotifications();
        return static_cast<int>(std::count_if(all.begin(), all.end(),
                                              [&](const AppNotification& n) { return n.kind == kind; }));
    }
};

// A server on a free port with its own in-memory database.
struct Server {
    Database db{":memory:"};
    std::unique_ptr<PerplexServer> server;
    int port = 0;
    Server() {
        REQUIRE(db.open().isOk());
        server = std::make_unique<PerplexServer>(0, &db, nullptr, QHostAddress::LocalHost,
                                                 PasswordHasher::kTestIterations);
        REQUIRE(server->listen());
        port = server->port();
    }
};

// prof made "CSCI 187" and started "Lecture 1: Recursion"; ana and bob
// joined it by its code.
struct Lecture {
    Server server;
    std::unique_ptr<App> prof, ana, bob;
    QString sessionCode;
    QString courseCode;

    Lecture() {
        prof = std::make_unique<App>(server.port);
        ana = std::make_unique<App>(server.port);
        bob = std::make_unique<App>(server.port);
        prof->signUp(QStringLiteral("prof"));
        ana->signUp(QStringLiteral("ana"));
        bob->signUp(QStringLiteral("bob"));
        (*prof)->createCourse(QStringLiteral("CSCI 187"), false, true);
        REQUIRE(waitFor([&] { return (*prof)->getPage() == Page::Course; }));
        courseCode = QString::fromStdString((*prof)->getOpenCourse()->course.getJoinCode());
        (*prof)->startSession(QStringLiteral("Lecture 1: Recursion"));
        REQUIRE(waitFor([&] { return (*prof)->getPage() == Page::EducatorLive; }));
        sessionCode = QString::fromStdString(prof->open().getJoinCode());
        (*ana)->joinSession(sessionCode);
        (*bob)->joinSession(sessionCode);
        REQUIRE(waitFor([&] { return (*ana)->getPage() == Page::StudentLive; }));
        REQUIRE(waitFor([&] { return (*bob)->getPage() == Page::StudentLive; }));
    }
    int courseId() { return (*prof)->getOpenCourse()->course.getId(); }
};

// The test server's database, for moving times by hand (only one is open).
QSqlDatabase serverDb() {
    for (const QString& name : QSqlDatabase::connectionNames()) {
        if (name.startsWith(QStringLiteral("perplexping_"))) {
            return QSqlDatabase::database(name);
        }
    }
    return {};
}

// A real press of the left mouse button (press + release), the way a click
// arrives: through the application's event filters.
void click(QWidget* widget, QPoint at) {
    const QPointF local(at);
    const QPointF global(widget->mapToGlobal(at));
    QMouseEvent press(QEvent::MouseButtonPress, local, global, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(widget, &press);
    QMouseEvent release(QEvent::MouseButtonRelease, local, global, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
    QApplication::sendEvent(widget, &release);
}
void click(QWidget* widget) {
    click(widget, widget->rect().center());
}

template <typename T>
T* findByText(QWidget* parent, const QString& text, bool visibleOnly = false) {
    for (T* w : parent->findChildren<T*>()) {
        if (w->text().trimmed() == text && (!visibleOnly || w->isVisible())) {
            return w;
        }
    }
    return nullptr;
}

QLineEdit* findByPlaceholder(QWidget* parent, const QString& placeholder) {
    for (QLineEdit* edit : parent->findChildren<QLineEdit*>()) {
        if (edit->placeholderText() == placeholder) {
            return edit;
        }
    }
    return nullptr;
}

// The bars' colours (timelinewidget.cpp): a column with either is part of a bar.
bool isBarColor(QRgb c) {
    return c == qRgb(0xd9, 0x48, 0x41) || c == qRgb(0x3b, 0x7d, 0xd8);
}

// The bars as drawn: each one's [first, last] pixel column, left to right.
std::vector<std::pair<int, int>> barColumns(QWidget* timeline) {
    const QImage image = timeline->grab().toImage().convertToFormat(QImage::Format_RGB32);
    const qreal dpr = image.devicePixelRatio();
    std::vector<std::pair<int, int>> bars;
    int start = -1;
    for (int x = 0; x <= image.width(); ++x) {
        bool hit = false;
        for (int y = 0; x < image.width() && y < image.height() && !hit; ++y) {
            hit = isBarColor(image.pixel(x, y));
        }
        if (hit && start < 0) {
            start = x;
        } else if (!hit && start >= 0) {
            bars.emplace_back(int(start / dpr), int((x - 1) / dpr));
            start = -1;
        }
    }
    return bars;
}

// The pixel columns (in widget pixels) where two renders differ; empty if equal.
std::vector<int> changedColumns(const QImage& a, const QImage& b) {
    std::vector<int> columns;
    if (a.size() != b.size()) {
        return {-1};
    }
    for (int x = 0; x < a.width(); ++x) {
        for (int y = 0; y < a.height(); ++y) {
            if (a.pixel(x, y) != b.pixel(x, y)) {
                columns.push_back(int(x / a.devicePixelRatio()));
                break;
            }
        }
    }
    return columns;
}

QImage render(QWidget* w) {
    return w->grab().toImage().convertToFormat(QImage::Format_RGB32);
}

double middle(const std::vector<int>& columns) {
    return columns.empty() ? -1 : (columns.front() + columns.back()) / 2.0;
}

// Whether any pixel inside `rect` (widget pixels) differs between two renders.
bool differsIn(const QImage& a, const QImage& b, const QRect& rect) {
    const qreal dpr = a.devicePixelRatio();
    const QRect r(QPoint(int(rect.left() * dpr), int(rect.top() * dpr)),
                  QPoint(int((rect.right() + 1) * dpr) - 1, int((rect.bottom() + 1) * dpr) - 1));
    for (int x = std::max(0, r.left()); x <= std::min(a.width() - 1, r.right()); ++x) {
        for (int y = std::max(0, r.top()); y <= std::min(a.height() - 1, r.bottom()); ++y) {
            if (a.pixel(x, y) != b.pixel(x, y)) {
                return true;
            }
        }
    }
    return false;
}

}  // namespace

// ======================= Notifications (the bell) =======================

TEST_CASE("Bell: a student hears when a session of the course starts, unless that course's setting is off") {
    Lecture l;
    App& prof = *l.prof;
    App& ana = *l.ana;
    App& bob = *l.bob;
    const int courseId = l.courseId();
    // They joined Lecture 1 after it started: that one isn't news.
    CHECK(ana.count(Kind::SessionStarted) == 0);

    // Bob turns only "a session started" off for this course.
    NotificationSettings settings = bob->getNotificationSettings(courseId);
    settings.sessionStarted = false;
    bob->setNotificationSettings(courseId, settings);

    prof->endSession();
    REQUIRE(waitFor([&] { return prof->getPage() == Page::SessionViewer; }));
    REQUIRE(waitFor([&] { return ana->getPage() == Page::Course; }));
    prof->leaveSession();
    REQUIRE(waitFor([&] { return prof->getPage() == Page::Course; }));
    prof->startSession(QStringLiteral("Lecture 2: Trees"));
    REQUIRE(waitFor([&] { return prof->getPage() == Page::EducatorLive; }));

    REQUIRE(waitFor([&] { return ana.count(Kind::SessionStarted) == 1; }));
    const AppNotification& n = ana->getNotifications().front();
    CHECK(n.kind == Kind::SessionStarted);
    CHECK(n.courseId == courseId);
    CHECK(n.courseName == "CSCI 187");
    CHECK(n.sessionName == "Lecture 2: Trees");
    CHECK(n.sessionId == 0);  // it opens the course page
    settle(200);
    CHECK(bob.count(Kind::SessionStarted) == 0);
    CHECK(prof.count(Kind::SessionStarted) == 0);  // the educator who started it isn't told
}

TEST_CASE("Bell: the educator hears who joined the course, unless \"student joined the course\" is off") {
    Lecture l;
    App& prof = *l.prof;
    const int courseId = l.courseId();
    REQUIRE(waitFor([&] { return prof.count(Kind::StudentJoinedCourse) == 2; }));  // ana and bob

    NotificationSettings settings = prof->getNotificationSettings(courseId);
    settings.studentJoinedCourse = false;
    prof->setNotificationSettings(courseId, settings);

    App cat(l.server.port);
    cat.signUp(QStringLiteral("cat"));
    cat->joinCourse(l.courseCode);
    REQUIRE(waitFor([&] { return cat->getPage() == Page::Course; }));
    // The course reloads for prof (cat is listed), but the bell stays quiet.
    REQUIRE(waitFor([&] { return prof->getOpenCourse() && prof->getOpenCourse()->members.size() == 4; }));
    settle(200);
    CHECK(prof.count(Kind::StudentJoinedCourse) == 2);

    // Back on: the next one is news again, with the course's name.
    settings.studentJoinedCourse = true;
    prof->setNotificationSettings(courseId, settings);
    App dan(l.server.port);
    dan.signUp(QStringLiteral("dan"));
    dan->joinCourse(l.courseCode);
    REQUIRE(waitFor([&] { return prof.count(Kind::StudentJoinedCourse) == 3; }));
    const AppNotification& n = prof->getNotifications().front();
    CHECK(n.kind == Kind::StudentJoinedCourse);
    CHECK(n.studentName == "dan");
    CHECK(n.courseName == "CSCI 187");
    CHECK(n.courseId == courseId);
}

TEST_CASE("Bell: each setting holds back only its own push, only for its own course") {
    Lecture l;
    App& prof = *l.prof;
    const int courseId = l.courseId();
    const int otherCourse = courseId + 1000;
    REQUIRE(waitFor([&] { return prof->getNotifications().size() == 4; }));  // the joins
    prof->clearNotifications();

    // What the server sends, made by hand so every kind can be tried.
    auto push = [&](const QString& type, int course) {
        QJsonObject message = Protocol::makeMessage(type);
        message[Protocol::Field::kCourseId] = course;
        message[Protocol::Field::kSessionId] = 77;
        message[Protocol::Field::kName] = QStringLiteral("someone");
        message[Protocol::Field::kText] = QStringLiteral("Why?");
        emit prof.client.pushReceived(message);
    };
    struct Case {
        QString type;
        Kind kind;
        bool NotificationSettings::*setting;
    };
    const std::vector<Case> cases = {
        {Protocol::Reply::kSessionStarted, Kind::SessionStarted, &NotificationSettings::sessionStarted},
        {Protocol::Reply::kStudentJoined, Kind::StudentJoinedCourse, &NotificationSettings::studentJoinedCourse},
        {Protocol::Reply::kQuestionAnswered, Kind::QuestionAnswered, &NotificationSettings::questionAnswered},
        {Protocol::Reply::kSessionPublished, Kind::SessionPublished, &NotificationSettings::sessionPublished},
    };
    for (const Case& c : cases) {
        CAPTURE(c.type.toStdString());
        // Only this one off, for this course.
        NotificationSettings settings;
        settings.*(c.setting) = false;
        prof->setNotificationSettings(courseId, settings);
        const int before = prof.count(c.kind);
        push(c.type, courseId);
        CHECK(prof.count(c.kind) == before);
        // The others still arrive.
        for (const Case& other : cases) {
            if (other.type != c.type) {
                const int otherBefore = prof.count(other.kind);
                push(other.type, courseId);
                CHECK(prof.count(other.kind) == otherBefore + 1);
            }
        }
        // Another course's settings are its own (all on).
        push(c.type, otherCourse);
        CHECK(prof.count(c.kind) == before + 1);
        // Back on: it arrives.
        prof->setNotificationSettings(courseId, NotificationSettings{});
        push(c.type, courseId);
        CHECK(prof.count(c.kind) == before + 2);
    }
    // A question answered carries its question and session.
    const AppNotification* answered = nullptr;
    for (const AppNotification& n : prof->getNotifications()) {
        if (n.kind == Kind::QuestionAnswered) {
            answered = &n;
            break;
        }
    }
    REQUIRE(answered);
    CHECK(answered->questionText == "Why?");
    CHECK(answered->sessionId == 77);
    CHECK(answered->sessionName == "someone");
}

TEST_CASE("Bell: a student who turned off \"question answered\" still hears the session was published") {
    Lecture l;
    App& prof = *l.prof;
    App& ana = *l.ana;
    const int courseId = l.courseId();
    NotificationSettings settings;
    settings.questionAnswered = false;
    ana->setNotificationSettings(courseId, settings);

    ana->askQuestion(QStringLiteral("Why does the base case stop it?"));
    (*l.bob)->askQuestion(QStringLiteral("What is a stack frame?"));
    REQUIRE(waitFor([&] { return prof.open().getQuestionCount() == 2; }));
    prof->endSession();
    REQUIRE(waitFor([&] { return prof->getPage() == Page::SessionViewer; }));
    prof->publishSession();
    REQUIRE(waitFor([&] { return ana.count(Kind::SessionPublished) == 1; }));
    for (const SessionQuestion& q : prof.open().getQuestions()) {
        prof->addAnswer(q.getId(), QStringLiteral("answer"));
    }
    REQUIRE(waitFor([&] { return l.bob->count(Kind::QuestionAnswered) == 1; }));
    settle(200);
    CHECK(ana.count(Kind::QuestionAnswered) == 0);
}

// ======================= Timeline widget =======================

TEST_CASE("Timeline: the playhead line moves with the video and is cleared") {
    TimelineWidget timeline;
    timeline.resize(600, 200);
    timeline.setMinimumSpanSeconds(600);
    timeline.setBuckets({{0, 1, 0}, {60, 0, 1}}, 0);
    timeline.show();
    const QImage none = render(&timeline);

    // Each position draws a line in one narrow place, further right later on.
    std::vector<double> at;
    for (double seconds : {150.0, 300.0, 450.0}) {
        timeline.setPlayhead(seconds);
        const std::vector<int> changed = changedColumns(none, render(&timeline));
        REQUIRE_FALSE(changed.empty());
        CHECK(changed.back() - changed.front() <= 6);
        at.push_back(middle(changed));
    }
    CHECK(at[0] < at[1]);
    CHECK(at[1] < at[2]);
    CHECK(std::abs((at[1] - at[0]) - (at[2] - at[1])) <= 2);  // evenly spaced in time

    timeline.clearPlayhead();
    CHECK(changedColumns(none, render(&timeline)).empty());
    // Past the end of the x-axis (or before its start) nothing is drawn.
    timeline.setPlayhead(5000);
    CHECK(changedColumns(none, render(&timeline)).empty());
    timeline.setPlayhead(-5);
    CHECK(changedColumns(none, render(&timeline)).empty());
}

TEST_CASE("Timeline: flashAt outlines the bar holding that moment, then fades") {
    TimelineWidget timeline;
    timeline.resize(600, 200);
    timeline.setBuckets({{0, 1, 0}, {60, 2, 1}, {120, 1, 1}}, 1);
    timeline.show();
    const std::vector<std::pair<int, int>> bars = barColumns(&timeline);
    REQUIRE(bars.size() == 3);
    const QImage still = render(&timeline);

    // The outline is drawn around the bar's column, a few pixels wider.
    auto flashedBar = [&](long long seconds) {
        timeline.flashAt(seconds);
        std::vector<int> changed;
        waitFor([&] {
            changed = changedColumns(still, render(&timeline));
            return !changed.empty();
        }, TimelineWidget::kFlashMs);
        const double x = middle(changed);
        for (int i = 0; i < 3; ++i) {
            if (x >= bars[i].first - 4 && x <= bars[i].second + 4) {
                return i;
            }
        }
        return -1;
    };
    CHECK(flashedBar(0) == 0);
    CHECK(flashedBar(59) == 0);
    CHECK(flashedBar(60) == 1);
    CHECK(flashedBar(130) == 2);
    CHECK(flashedBar(100000) == 2);  // past the end: the last bar

    // After two pulses it is gone.
    CHECK(waitFor([&] { return changedColumns(still, render(&timeline)).empty(); },
                  TimelineWidget::kFlashMs + 1000));

    // Before the start, or with no bars, nothing flashes.
    timeline.flashAt(-1);
    settle(300);
    CHECK(changedColumns(still, render(&timeline)).empty());
    TimelineWidget empty;
    empty.resize(600, 200);
    const QImage blank = render(&empty);
    empty.flashAt(10);
    settle(300);
    CHECK(changedColumns(blank, render(&empty)).empty());
}

TEST_CASE("Timeline: clicking a bar sends its [from, to) span; nothing off the bars or when not clickable") {
    TimelineWidget timeline;
    timeline.resize(600, 200);
    timeline.setBuckets({{0, 1, 0}, {60, 2, 1}, {120, 1, 1}}, 1);
    timeline.show();
    const std::vector<std::pair<int, int>> bars = barColumns(&timeline);
    REQUIRE(bars.size() == 3);
    std::vector<std::pair<long long, long long>> clicked;
    QObject::connect(&timeline, &TimelineWidget::barClicked,
                     [&](long long from, long long to) { clicked.emplace_back(from, to); });
    const int y = timeline.height() / 2;
    auto clickBar = [&](int i) { click(&timeline, QPoint((bars[i].first + bars[i].second) / 2, y)); };

    clickBar(1);
    clickBar(2);
    clickBar(0);
    using Span = std::pair<long long, long long>;
    CHECK(clicked == std::vector<Span>{{60, 120}, {120, 180}, {0, 60}});

    // The y-axis gutter at the left isn't a bar.
    click(&timeline, QPoint(2, y));
    CHECK(clicked.size() == 3);

    // The educator's live view: not clickable.
    timeline.setClickable(false);
    clickBar(1);
    CHECK(clicked.size() == 3);
}

// ======================= Session viewer =======================

namespace {
// prof's review page for Lecture 1, with a recording attached (so the
// timeline is clickable). ana's question is at ~0:00 and bob's at ~3:20
// (the session's start and ana's question are moved 3:20 back in the
// database, so they fall in different bars; not a whole minute, so the
// late one isn't on the last bar's closing edge).
struct ReviewPage {
    Lecture l;
    std::unique_ptr<SessionViewerPage> page;
    int early = 0, late = 0;  // question ids

    explicit ReviewPage(bool withRecording = true) {
        App& prof = *l.prof;
        (*l.ana)->askQuestion(QStringLiteral("early question?"));
        REQUIRE(waitFor([&] { return prof.open().getQuestionCount() == 1; }));
        (*l.bob)->askQuestion(QStringLiteral("late question?"));
        REQUIRE(waitFor([&] { return prof.open().getQuestionCount() == 2; }));
        for (const SessionQuestion& q : prof.open().getQuestions()) {
            (q.getText() == "early question?" ? early : late) = q.getId();
        }
        REQUIRE(early != 0);
        REQUIRE(late != 0);
        const int sessionId = prof.open().getId();
        QSqlDatabase db = serverDb();
        REQUIRE(db.isOpen());
        QSqlQuery move(db);
        REQUIRE(move.exec(QStringLiteral(
            "UPDATE Sessions SET start_date = strftime('%Y-%m-%dT%H:%M:%SZ', start_date, '-200 seconds')"
            " WHERE session_id = %1").arg(sessionId)));
        REQUIRE(move.exec(QStringLiteral(
            "UPDATE SessionQuestions SET question_time = strftime('%Y-%m-%dT%H:%M:%SZ', question_time, '-200 seconds')"
            " WHERE question_id = %1").arg(early)));

        prof->endSession();
        REQUIRE(waitFor([&] { return prof->getPage() == Page::SessionViewer; }));
        // Opened afresh, so the moved times are what the page shows.
        prof->leaveSession();
        REQUIRE(waitFor([&] { return prof->getPage() == Page::Course; }));
        prof->openSession(sessionId);
        REQUIRE(waitFor([&] { return prof->getPage() == Page::SessionViewer && prof->getOpenSession(); }));
        REQUIRE(waitFor([&] { return prof.open().getQuestionCount() == 2; }));
        const Session& s = prof.open();
        REQUIRE(s.getOffsetSeconds(s.findQuestion(early)->getTime()) < 60);
        REQUIRE(s.getOffsetSeconds(s.findQuestion(late)->getTime()) >= 180);

        page = std::make_unique<SessionViewerPage>(&prof.controller);
        QObject::connect(&prof.controller, &AppController::stateChanged, page.get(),
                         [p = page.get()] { p->refresh(); });
        page->resize(1400, 900);
        page->show();
        page->refresh();
        if (withRecording) {
            prof->attachRecording(QStringLiteral("https://scu.hosted.panopto.com/Panopto/Pages/Viewer.aspx?id=abc"),
                                  QStringLiteral("0:10"));
            REQUIRE(waitFor([&] { return prof.open().getRecording() != nullptr; }));
        }
        settle(100);
    }
    App& prof() { return *l.prof; }
    TimelineWidget* timeline() { return page->findChild<TimelineWidget*>(); }
    QTreeWidget* tree() { return page->findChild<QTreeWidget*>(); }
    QTreeWidgetItem* row(int questionId) {
        QTreeWidget* t = tree();
        for (int i = 0; i < t->topLevelItemCount(); ++i) {
            if (t->topLevelItem(i)->data(0, Qt::UserRole).toInt() == questionId) {
                return t->topLevelItem(i);
            }
        }
        return nullptr;
    }
};
}  // namespace

TEST_CASE("Session viewer: clicking a timeline bar flashes only the questions asked in that bar") {
    ReviewPage v;
    TimelineWidget* timeline = v.timeline();
    QTreeWidget* tree = v.tree();
    REQUIRE(timeline);
    REQUIRE(tree);
    REQUIRE(v.row(v.early));
    REQUIRE(v.row(v.late));
    const QRect earlyRect = tree->visualItemRect(v.row(v.early));
    const QRect lateRect = tree->visualItemRect(v.row(v.late));
    const QImage still = render(tree->viewport());

    int played = 0;
    QObject::connect(&v.prof().controller, &AppController::playRecording, [&] { ++played; });
    std::vector<std::pair<long long, long long>> spans;
    QObject::connect(timeline, &TimelineWidget::barClicked,
                     [&](long long from, long long to) { spans.emplace_back(from, to); });
    const std::vector<std::pair<int, int>> bars = barColumns(timeline);
    REQUIRE(bars.size() == 2);  // the empty minutes between have no bar drawn
    auto clickBar = [&](const std::pair<int, int>& bar) {
        click(timeline, QPoint((bar.first + bar.second) / 2, timeline->height() / 2));
    };
    // Waits for the outline to show on one of the two rows and says which.
    auto flashed = [&](bool& early, bool& late) {
        early = late = false;
        waitFor([&] {
            const QImage now = render(tree->viewport());
            early = differsIn(still, now, earlyRect);
            late = differsIn(still, now, lateRect);
            return early || late;
        }, TimelineWidget::kFlashMs);
    };

    bool early = false, late = false;
    clickBar(bars.front());
    REQUIRE(spans.size() == 1);
    CHECK(spans.back() == std::pair<long long, long long>{0, 60});
    flashed(early, late);
    CHECK(early);
    CHECK_FALSE(late);
    // The bar click also plays that moment.
    CHECK(played == 1);

    // Let it fade, then the later bar.
    CHECK(waitFor([&] { return !differsIn(still, render(tree->viewport()), tree->viewport()->rect()); },
                  TimelineWidget::kFlashMs + 1000));
    clickBar(bars.back());
    REQUIRE(spans.size() == 2);
    CHECK(spans.back().first >= 180);
    flashed(early, late);
    CHECK_FALSE(early);
    CHECK(late);
}

TEST_CASE("Session viewer: the playhead follows the video, less where the session starts in it") {
    ReviewPage v;
    TimelineWidget* timeline = v.timeline();
    VideoPlayer* player = v.page->findChild<VideoPlayer*>();
    REQUIRE(timeline);
    REQUIRE(player);
    const QImage none = render(timeline);

    // The recording starts the session at 0:10, so video 1:10 is session 1:00.
    emit player->positionChanged(70.0);
    const QImage fromVideo = render(timeline);
    CHECK_FALSE(changedColumns(none, fromVideo).empty());
    timeline->setPlayhead(60.0);
    CHECK(changedColumns(fromVideo, render(timeline)).empty());

    // No video any more: the line goes.
    emit player->positionChanged(-1);
    CHECK(changedColumns(none, render(timeline)).empty());
}

TEST_CASE("Session viewer: a click off the selected question, or Esc, lets go of it; the answer box keeps it") {
    ReviewPage v(/*withRecording=*/false);
    QTreeWidget* tree = v.tree();
    REQUIRE(tree);
    auto* answerEdit = v.page->findChild<QPlainTextEdit*>();
    REQUIRE(answerEdit);
    QPushButton* post = findByText<QPushButton>(v.page.get(), "Post Answer");
    REQUIRE(post);
    QLabel* heading = findByText<QLabel>(v.page.get(), "Questions");
    REQUIRE(heading);

    // Click the question's row: selected, so an answer can be typed.
    auto select = [&] {
        click(tree->viewport(), tree->visualItemRect(v.row(v.early)).center());
        REQUIRE(tree->currentItem() == v.row(v.early));
        CHECK(answerEdit->isEnabled());
        CHECK(post->isEnabled());
    };
    select();

    // Clicking into the answer box (or its button) keeps it.
    click(answerEdit->viewport());
    CHECK(tree->currentItem() == v.row(v.early));
    click(post);
    CHECK(tree->currentItem() == v.row(v.early));
    // Another row moves the selection there.
    click(tree->viewport(), tree->visualItemRect(v.row(v.late)).center());
    CHECK(tree->currentItem() == v.row(v.late));

    // A click on empty space lets go: nothing selected, the box is off.
    click(heading);
    CHECK(tree->currentItem() == nullptr);
    CHECK(tree->selectedItems().isEmpty());
    CHECK_FALSE(answerEdit->isEnabled());
    CHECK_FALSE(post->isEnabled());

    // Esc does too.
    select();
    QShortcut* escape = nullptr;
    for (QShortcut* s : v.page->findChildren<QShortcut*>()) {
        if (s->key() == QKeySequence(Qt::Key_Escape)) {
            escape = s;
        }
    }
    REQUIRE(escape);
    emit escape->activated();
    CHECK(tree->currentItem() == nullptr);
    CHECK_FALSE(answerEdit->isEnabled());
}

TEST_CASE("Session viewer: the Recording card's Change… starts from the attached link and Cancel keeps it") {
    ReviewPage v(/*withRecording=*/false);
    App& prof = v.prof();
    SessionViewerPage* page = v.page.get();
    QPushButton* change = findByText<QPushButton>(page, "Change…");
    QPushButton* cancel = findByText<QPushButton>(page, "Cancel");
    QPushButton* attach = findByText<QPushButton>(page, "Attach");
    QLineEdit* link = findByPlaceholder(page, "https://…");
    QLineEdit* startsAt = findByPlaceholder(page, "e.g. 4:30 (blank = 0:00)");
    REQUIRE(change);
    REQUIRE(cancel);
    REQUIRE(attach);
    REQUIRE(link);
    REQUIRE(startsAt);

    // No recording: the form is open, with nothing to cancel back to.
    CHECK(link->isVisible());
    CHECK_FALSE(cancel->isVisible());
    CHECK_FALSE(change->isVisible());

    const QString url = QStringLiteral("https://scu.hosted.panopto.com/Panopto/Pages/Viewer.aspx?id=abc");
    link->setText(url);
    startsAt->setText(QStringLiteral("0:10"));
    click(attach);
    REQUIRE(waitFor([&] { return prof.open().getRecording() != nullptr; }));
    settle();
    // Attached: the form folds away behind Change….
    CHECK(change->isVisible());
    CHECK_FALSE(link->isVisible());
    CHECK_FALSE(cancel->isVisible());

    // Change… opens it with the link and offset filled in.
    click(change);
    CHECK(link->isVisible());
    CHECK(cancel->isVisible());
    CHECK_FALSE(change->isVisible());
    CHECK(link->text() == QString::fromStdString(prof.open().getRecording()->getViewerUrl()));
    CHECK(link->text() == url);
    CHECK(startsAt->text() == "0:10");

    // Cancel folds it away; the recording is as it was.
    link->setText(QStringLiteral("https://example.com/other"));
    click(cancel);
    CHECK_FALSE(link->isVisible());
    CHECK_FALSE(cancel->isVisible());
    CHECK(change->isVisible());
    CHECK(link->text().isEmpty());
    CHECK(startsAt->text().isEmpty());
    settle();
    REQUIRE(prof.open().getRecording());
    CHECK(prof.open().getRecording()->getViewerUrl() == url.toStdString());
    CHECK(prof.open().getRecording()->getOffsetSeconds() == 10);

    // A session that starts before the video does: shown with a minus.
    prof->attachRecording(url, QStringLiteral("-1:30"));
    REQUIRE(waitFor([&] {
        return prof.open().getRecording() && prof.open().getRecording()->getOffsetSeconds() == -90;
    }));
    settle();
    click(change);
    CHECK(startsAt->text() == "-1:30");
}

// ======================= NavBar =======================

namespace {
// The path row's steps, left to right, as shown ("My Courses", "›", ...).
QStringList crumbs(NavBar& bar) {
    QPushButton* home = findByText<QPushButton>(&bar, "My Courses", true);
    if (!home) {
        return {};
    }
    QWidget* row = home->parentWidget();
    std::vector<QWidget*> steps;
    for (QWidget* w : row->findChildren<QWidget*>(Qt::FindDirectChildrenOnly)) {
        const bool step = qobject_cast<QPushButton*>(w) || qobject_cast<QLabel*>(w);
        if (step && w->isVisible() && w->y() <= home->y() + home->height() &&
            w->y() + w->height() >= home->y()) {
            steps.push_back(w);
        }
    }
    std::sort(steps.begin(), steps.end(), [](QWidget* a, QWidget* b) { return a->x() < b->x(); });
    QStringList out;
    for (QWidget* w : steps) {
        if (auto* b = qobject_cast<QPushButton*>(w)) {
            out << b->text();
        } else if (auto* l = qobject_cast<QLabel*>(w)) {
            out << l->text();
        }
    }
    return out;
}

QToolButton* cog(NavBar& bar) {
    for (QToolButton* b : bar.findChildren<QToolButton*>()) {
        if (b->text().contains("settings")) {
            return b;
        }
    }
    return nullptr;
}
}  // namespace

TEST_CASE("NavBar: the path row shows My Courses › course › session, and its steps go back") {
    Lecture l;
    App& prof = *l.prof;
    NavBar bar(&prof.controller);
    bar.resize(1200, 120);
    bar.show();
    bar.refresh();
    const QStringList inSession = {"My Courses", "›", "CSCI 187", "›", "Lecture 1: Recursion"};
    REQUIRE(waitFor([&] { return crumbs(bar) == inSession; }));
    // Only the earlier steps are links; where you are is plain text.
    CHECK(findByText<QPushButton>(&bar, "CSCI 187", true));
    CHECK_FALSE(findByText<QPushButton>(&bar, "Lecture 1: Recursion", true));

    // The course's name goes back to the course (the session keeps running).
    click(findByText<QPushButton>(&bar, "CSCI 187", true));
    REQUIRE(waitFor([&] { return prof->getPage() == Page::Course; }));
    const QStringList inCourse = {"My Courses", "›", "CSCI 187"};
    REQUIRE(waitFor([&] { return crumbs(bar) == inCourse; }));
    CHECK_FALSE(findByText<QPushButton>(&bar, "CSCI 187", true));
    CHECK(waitFor([&] { return (*l.ana)->getPage() == Page::StudentLive; }));

    // "My Courses" goes home, where the row is gone.
    click(findByText<QPushButton>(&bar, "My Courses", true));
    REQUIRE(waitFor([&] { return prof->getPage() == Page::Courses; }));
    CHECK(waitFor([&] { return crumbs(bar).isEmpty(); }));
    CHECK_FALSE(cog(bar)->isVisible());
}

TEST_CASE("NavBar: the cog says \"Course settings\" to the educator, \"Notification settings\" to a student") {
    Lecture l;
    NavBar profBar(&l.prof->controller);
    NavBar anaBar(&l.ana->controller);
    for (NavBar* bar : {&profBar, &anaBar}) {
        bar->resize(1200, 120);
        bar->show();
        bar->refresh();
    }
    REQUIRE(cog(profBar));
    REQUIRE(cog(anaBar));
    CHECK(cog(profBar)->isVisible());
    CHECK(cog(profBar)->text().trimmed() == "Course settings");
    CHECK(cog(anaBar)->isVisible());
    CHECK(cog(anaBar)->text().trimmed() == "Notification settings");
    // The student's path names the same course and session.
    CHECK(waitFor([&] {
        return crumbs(anaBar) == QStringList{"My Courses", "›", "CSCI 187", "›", "Lecture 1: Recursion"};
    }));
}
