// Generates main() for the test binary. This is the only file that defines
// DOCTEST_CONFIG_IMPLEMENT; defining it in a second file causes a
// "duplicate main" link error.
//
// doctest's ready-made main (DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN) is not used
// because Qt SQL needs a QCoreApplication to exist before a database opens.
#define DOCTEST_CONFIG_IMPLEMENT
#include "doctest.h"

#include <QCoreApplication>
#include <QSqlDatabase>

#ifdef PERPLEXPING_WIDGET_TESTS
#include <QApplication>
#endif

int main(int argc, char** argv) {
    QCoreApplication::addLibraryPath("/usr/lib64/qt6/plugins");
#ifdef PERPLEXPING_WIDGET_TESTS
    // app_tests also builds widgets (tests/test_widgets.cpp): a QApplication
    // with no windows on screen.
    if (!qEnvironmentVariableIsSet("QT_QPA_PLATFORM")) {
        qputenv("QT_QPA_PLATFORM", "offscreen");
    }
    QApplication app(argc, argv);
#else
    QCoreApplication app(argc, argv);
#endif

    doctest::Context ctx;
    ctx.applyCommandLine(argc, argv);
    // Return doctest's result, so a failing test makes CI fail.
    return ctx.run();
}
