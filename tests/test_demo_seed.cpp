// The demo seed (scripts/seed_demo.py, docs/DEMO_DATA.md) still fits the
// database: it runs into a temporary file, which the server's database layer
// opens and where prof.rivera can log in. Catches the schema and the seed
// drifting apart. Skipped (with a message) where python3 isn't installed.

#include "doctest.h"

#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>

#include "appmodel.h"
#include "database.h"

TEST_CASE("Demo seed: loads in the server's database and the demo logins work") {
    const QString python = QStandardPaths::findExecutable("python3");
    if (python.isEmpty()) {
        MESSAGE("python3 not found: demo seed test skipped");
        return;
    }
    QTemporaryDir dir;
    REQUIRE(dir.isValid());
    const QString dbPath = dir.filePath("demo.db");

    QProcess seed;
    seed.start(python, {QStringLiteral(PERPLEXPING_SOURCE_DIR "/scripts/seed_demo.py"), dbPath});
    REQUIRE(seed.waitForFinished(60000));
    INFO(seed.readAllStandardError().toStdString());
    REQUIRE(seed.exitCode() == 0);

    // A second run refuses to overwrite it without --force.
    QProcess again;
    again.start(python, {QStringLiteral(PERPLEXPING_SOURCE_DIR "/scripts/seed_demo.py"), dbPath});
    REQUIRE(again.waitForFinished(60000));
    CHECK(again.exitCode() != 0);

    {
        Database db(dbPath);
        REQUIRE(db.open().isOk());
        CHECK(db.getSchemaVersion() == 2);
        AppModel model(&db);
        for (const char* name : {"prof.rivera", "maya.chen", "jordan.patel", "sam.okafor"}) {
            CAPTURE(name);
            CHECK(model.logIn(name, "Demo2026!").isOk());
        }
        CHECK(model.logIn("prof.rivera", "wrong").error == Error::WrongLogin);

        const Result<User> prof = db.findUserByName("prof.rivera");
        REQUIRE(prof.isOk());
        const auto courses = db.listCoursesForUser(prof.value.getId());
        REQUIRE(courses.isOk());
        REQUIRE(courses.value.size() == 1);
        const auto sessions = db.listSessionsForCourse(courses.value[0].getId());
        REQUIRE(sessions.isOk());
        REQUIRE(sessions.value.size() == 1);
        const auto session = db.loadSession(sessions.value[0].id);
        REQUIRE(session.isOk());
        CHECK(session.value.getLostPings().size() == 13);
        REQUIRE(session.value.getRecording() != nullptr);  // the video jump is the main demo
        CHECK(session.value.getQuestionCount() == 5);
    }
}
