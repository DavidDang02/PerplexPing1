// Entry point for the app. This file must NEVER be listed in a test target
// in CMakeLists.txt: tests/test_main.cpp has its own main(), and two main()
// functions fail to link ("duplicate main").
//
//   ./app                      connects to ws://localhost:8081
//   ./app --host 10.0.0.5      another computer running perplexping_server
//   ./app --port 9000

#include <memory>

#include <QApplication>
#include <QCommandLineOption>
#include <QCommandLineParser>
#include <QMessageBox>
#include <QSettings>
#include <QUrl>

#include "appcontroller.h"
#include "mainwindow.h"
#include "panoptooauthclient.h"
#include "protocol.h"
#include "serverclient.h"
#include "uifonts.h"

int main(int argc, char* argv[]) {
    // The video player is started by a click on our own widgets, not inside
    // the web page, so let its media play without a click in the page.
    if (!qEnvironmentVariableIsSet("QTWEBENGINE_CHROMIUM_FLAGS")) {
        qputenv("QTWEBENGINE_CHROMIUM_FLAGS", "--autoplay-policy=no-user-gesture-required");
    }
    QApplication app(argc, argv);
    QApplication::setApplicationName("PerplexPing");
    QApplication::setApplicationVersion("1.0");
    UiFont::applyTo(app);  // 20 pt minimum everywhere
    UiStyle::watchTheme(app);  // restyle when the Mac switches light/dark mode

    QCommandLineParser parser;
    parser.setApplicationDescription("PerplexPing: tell your instructor when you're lost.");
    parser.addHelpOption();
    parser.addVersionOption();
    QCommandLineOption hostOption("host", "Server hostname or IP. Default: localhost.", "address", "localhost");
    QCommandLineOption portOption("port", QString("Server port. Default: %1.").arg(Protocol::kDefaultPort),
                                  "port", QString::number(Protocol::kDefaultPort));
    parser.addOption(hostOption);
    parser.addOption(portOption);
    parser.process(app);

    bool ok = false;
    const int port = parser.value(portOption).toInt(&ok);
    if (!ok || port < 1 || port > 65535) {
        QMessageBox::critical(nullptr, "PerplexPing",
                              "The port must be a number from 1 to 65535, not \"" +
                                  parser.value(portOption) + "\".");
        return 1;
    }
    QUrl url;
    url.setScheme("ws");
    url.setHost(parser.value(hostOption));
    url.setPort(port);

    // The app keeps running if the server isn't up yet: it shows
    // "Can't reach the server" and connects as soon as it can.
    ServerClient client(url);
    // Panopto is optional: without PANOPTO_HOST and PANOPTO_CLIENT_ID (in
    // the environment or .env) the app runs and "Find recording" says
    // Panopto isn't set up; pasting a link still works.
    const PanoptoOAuthClient::Settings panoptoSettings = PanoptoOAuthClient::loadSettings();
    std::unique_ptr<PanoptoOAuthClient> panopto;
    if (panoptoSettings.isComplete()) {
        panopto = std::make_unique<PanoptoOAuthClient>(panoptoSettings);
    }
    AppController controller(&client, panopto.get());
    // Notification settings, per user and course, kept between runs.
    QSettings settings("PerplexPing", "PerplexPing");
    controller.setSettingsStore(&settings);
    MainWindow window(&controller);
    UiStyle::applyTo(&window);  // text fields, check boxes and buttons, light and dark mode
    window.showMaximized();  // fills the screen; the restore size is MainWindow's 1440x960
    client.start();

    return app.exec();
}
