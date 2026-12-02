#include "videoplayer.h"

#include <algorithm>
#include <memory>

#include <QDesktopServices>
#include <QHideEvent>
#include <QShowEvent>
#include <QLabel>
#include <QResizeEvent>
#include <QTimer>
#include <QRegularExpression>
#include <QUrlQuery>
#include <QStackedLayout>

#include "recording.h"

#ifdef PERPLEXPING_HAS_WEBENGINE
#include <QApplication>
#include <QLocale>
#include <QWebEnginePage>
#include <QWebEngineNewWindowRequest>
#include <QWebEngineProfile>
#include <QWebEngineSettings>
#include <QWebEngineView>

namespace {
// One disk-backed profile for every player in the app. Qt's default profile
// keeps nothing after the app quits, so Panopto asked to sign in every run.
// A named profile stores cookies and cache under the app's data folder
// (QStandardPaths::AppDataLocation, e.g. ~/Library/Application Support/PerplexPing).
QWebEngineProfile* sharedProfile() {
    static QWebEngineProfile* profile = [] {
        auto* created = new QWebEngineProfile("PerplexPing", qApp);
        created->setPersistentCookiesPolicy(QWebEngineProfile::ForcePersistentCookies);
        // A new profile sends no Accept-Language header. Panopto then serves
        // its player with an empty language (Panopto.lang = ''), and the
        // player crashes while starting up ("RangeError: Invalid language
        // tag"): it never creates its video, so it sits on the poster frame
        // and ignores seek and play. Send the Mac's language instead.
        QString language = QLocale::system().name().replace('_', '-');
        if (language.isEmpty() || language == "C") {
            language = "en-US";
        }
        const QString base = language.section('-', 0, 0);
        created->setHttpAcceptLanguage(base == language ? language : language + "," + base + ";q=0.9");
        // Clicking a bar or a question is the user's go-ahead to play, but
        // that click lands on our widgets, not inside the web page, so the
        // browser's autoplay rule would stop the video at its poster frame
        // and wait for a second click on Panopto's own play button.
        created->settings()->setAttribute(QWebEngineSettings::PlaybackRequiresUserGesture, false);
        return created;
    }();
    return profile;
}
// Panopto's Embed.aspx page, loaded on its own, sat on its first frame:
// it ignored autoplay=true and the start time. Instead we host the player
// through Panopto's official Embed API in a small page of our own and tell
// it to seek and play once the player says it is ready. The page is given
// the Panopto server as its base URL (see VideoPlayer::play), so the
// player's iframe is same-origin with it: the saved Panopto sign-in still
// applies, and the fallback below can reach into the iframe.
//
// Fallback: if the API never reports ready (8 s), or the video still isn't
// playing 5 s after it did, look inside the iframe ourselves. Press
// Panopto's own play control when it is showing (that keeps the slide and
// camera streams in sync); otherwise set the main video's time and play it.
// %1 = server name, %2 = session id, %3 = start seconds, %4 = autoplay
// (true: seek and play; false: only cue it there, paused).
const char* const kWrapperPage = R"HTML(<!DOCTYPE html>
<html><head><meta charset="utf-8">
<style>
html, body { margin: 0; height: 100%; background: #000; overflow: hidden; }
#player { width: 100%; height: 100%; }
#player iframe { width: 100%; height: 100%; border: 0; }
</style></head>
<body><div id="player"></div>
<script>
var SERVER = "%1", SESSION = "%2", START = %3, AUTOPLAY = %4;
var embedApi = null, readyAt = 0, done = false;

// Every iframe the API creates may autoplay and go full screen.
new MutationObserver(function () {
    document.querySelectorAll('iframe').forEach(function (f) {
        if (f.getAttribute('allow') !== 'autoplay; fullscreen') {
            f.setAttribute('allow', 'autoplay; fullscreen');
            f.setAttribute('allowfullscreen', '');
        }
    });
}).observe(document.documentElement, { childList: true, subtree: true });

function frameDoc() {
    var f = document.querySelector('#player iframe');
    try { return f ? f.contentDocument : null; } catch (e) { return null; }
}
function videos() {
    var d = frameDoc();
    return d ? Array.from(d.querySelectorAll('video')) : [];
}
function playing() {
    return videos().some(function (v) { return !v.paused && v.readyState >= 2; });
}
function mainVideo(list) {
    return list.reduce(function (best, v) {
        return (v.clientWidth * v.clientHeight > best.clientWidth * best.clientHeight) ? v : best;
    }, list[0]);
}

var tries = 0, pressedAt = 0;
function fallbackTick() {
    if (playing() || tries++ > 60) { done = true; markReady(); return; }
    setTimeout(fallbackTick, 500);
    if (Date.now() - pressedAt < 3000) { return; }  // let a press take effect
    var d = frameDoc();
    if (!d) { return; }
    var button = d.getElementById('splashPlayIconContainer') ||
                 d.getElementById('playIconContainer') ||
                 d.getElementById('playButton');
    var list = videos();
    var ready = list.filter(function (v) { return v.readyState >= 1; });
    if (ready.length) {
        var v = mainVideo(ready);
        if (Math.abs(v.currentTime - START) > 2) { v.currentTime = START; }
    }
    if (button && button.offsetParent) {
        button.click();
        pressedAt = Date.now();
    } else if (ready.length) {
        var p = mainVideo(ready).play();
        if (p && p.catch) { p.catch(function () {}); }
        pressedAt = Date.now();
    }
}
function startFallback() {
    if (done || playing()) { return; }
    done = true;  // run the fallback loop only once
    tries = 0;
    fallbackTick();
}

// The app asks where the video is (VideoPlayer::positionChanged).
function ppPosition() {
    try {
        if (embedApi && typeof embedApi.getCurrentTime === 'function') {
            var t = embedApi.getCurrentTime();
            if (typeof t === 'number' && isFinite(t) && t > 0) { return t; }
        }
    } catch (e) {}
    try {
        var list = videos().filter(function (v) { return v.readyState >= 1; });
        if (list.length) { return mainVideo(list).currentTime; }
    } catch (e) {}
    return -1;
}

// The app hides its "Loading recording..." cover when the title says so.
function markReady() { document.title = "pp-ready"; }

function onApiReady() {
    readyAt = Date.now();
    markReady();
    try {
        embedApi.seekTo(START);
        if (AUTOPLAY) { embedApi.playVideo(); }
    } catch (e) {}
    if (!AUTOPLAY) { done = true; return; }  // cued only: no play fallback
    setTimeout(function () { if (!playing()) { done = false; startFallback(); } }, 5000);
}

function create() {
    embedApi = new EmbedApi("player", {
        width: "100%", height: "100%",
        serverName: SERVER, sessionId: SESSION,
        videoParams: {
            interactivity: "none", showtitle: "false", showBrand: "false",
            offerviewer: "false", autoplay: String(AUTOPLAY), start: String(START)
        },
        events: { onReady: onApiReady }
    });
}

setTimeout(function () { if (!readyAt && AUTOPLAY) { startFallback(); } }, 8000);
</script>
<script src="https://developers.panopto.com/scripts/embedapi.min.js" onload="create()"
  onerror="document.getElementById('player').innerHTML='<iframe src=\'https://'+SERVER+'/Panopto/Pages/Embed.aspx?id='+SESSION+'&start='+START+'&autoplay='+AUTOPLAY+'&offerviewer=false&showtitle=false&showbrand=false&interactivity=none\'></iframe>'"></script>
</body></html>
)HTML";
}  // namespace
#endif

VideoPlayer::VideoPlayer(QWidget* parent) : QWidget(parent) {
    stack = new QStackedLayout(this);

    message = new QLabel(this);
    message->setAlignment(Qt::AlignCenter);
    message->setWordWrap(true);
    message->setStyleSheet("background:#111; color:#ddd; padding:12px;");
    stack->addWidget(message);

#ifdef PERPLEXPING_HAS_WEBENGINE
    web = new QWebEngineView(this);
    web->setPage(new QWebEnginePage(sharedProfile(), web));
    watchPopups(web->page());
    stack->addWidget(web);
    // The wrapper page sets its title to "pp-ready" once Panopto's player
    // says it is ready (EmbedApi onReady), or once the fallback has it playing.
    connect(web, &QWebEngineView::titleChanged, this, [this](const QString& title) {
        if (title == "pp-ready") {
            hideLoading();
        }
    });
#endif

    // "Loading recording..." over the video until the player is ready, at
    // most kLoadingTimeoutMs.
    loading = new QLabel("Loading recording...", this);
    loading->setAlignment(Qt::AlignCenter);
    loading->setStyleSheet("background:#000; color:#ddd;");
    loading->hide();
    loadingTimer = new QTimer(this);
    loadingTimer->setSingleShot(true);
    loadingTimer->setInterval(kLoadingTimeoutMs);
    connect(loadingTimer, &QTimer::timeout, this, &VideoPlayer::hideLoading);

    positionTimer = new QTimer(this);
    positionTimer->setInterval(kPositionPollMs);
#ifdef PERPLEXPING_HAS_WEBENGINE
    connect(positionTimer, &QTimer::timeout, this, [this] {
        // Our wrapper page has ppPosition(); a page loaded directly (not a
        // Panopto session link) is asked for its largest <video> instead.
        web->page()->runJavaScript(
            "(function () {"
            "  if (typeof ppPosition === 'function') { return ppPosition(); }"
            "  var best = null;"
            "  document.querySelectorAll('video').forEach(function (v) {"
            "    if (v.readyState >= 1 && (!best || v.clientWidth * v.clientHeight >"
            "        best.clientWidth * best.clientHeight)) { best = v; }"
            "  });"
            "  return best ? best.currentTime : -1;"
            "})()",
            [this](const QVariant& result) {
                if (stack->currentWidget() == web) {
                    bool ok = false;
                    const double seconds = result.toDouble(&ok);
                    reportPosition(ok ? seconds : -1);
                }
            });
    });
#endif
    message->setMinimumHeight(kMinHeight);
    QSizePolicy policy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    policy.setHeightForWidth(true);
    setSizePolicy(policy);
    setMinimumHeight(kMinHeight);
}

bool VideoPlayer::hasHeightForWidth() const {
    return true;
}

int VideoPlayer::heightForWidth(int width) const {
    return std::max(kMinHeight, width * 9 / 16);
}

QSize VideoPlayer::sizeHint() const {
    const int width = 640;
    return {width, heightForWidth(width)};
}

void VideoPlayer::play(const QUrl& url) {
    load(url, true);
}

void VideoPlayer::cue(const QUrl& url) {
    load(url, false);
}

#ifdef PERPLEXPING_HAS_WEBENGINE
void VideoPlayer::watchPopups(QWebEnginePage* page) {
    connect(page, &QWebEnginePage::newWindowRequested, this, &VideoPlayer::openPopup);
}

void VideoPlayer::openPopup(QWebEngineNewWindowRequest& request) {
    auto* popup = new QWebEngineView;  // its own window
    popup->setAttribute(Qt::WA_DeleteOnClose);
    // Not every new window is a sign-in (e.g. "Open in Panopto"): the
    // window takes the title of the page it shows.
    popup->setWindowTitle("Panopto");
    popup->resize(560, 720);
    auto* page = new QWebEnginePage(sharedProfile(), popup);  // same cookies as the player
    popup->setPage(page);
    watchPopups(page);  // the school's sign-in may open one more
    connect(page, &QWebEnginePage::titleChanged, popup, [popup](const QString& title) {
        popup->setWindowTitle(title.isEmpty() ? QStringLiteral("Panopto") : title);
    });
    // Was this window a sign-in? Panopto's login page, or the school's
    // single sign-on, says so in its address.
    auto signedIn = std::make_shared<bool>(false);
    connect(page, &QWebEnginePage::urlChanged, popup, [signedIn](const QUrl& url) {
        static const QRegularExpression kSignIn("login|signin|sign-in|auth|sso|saml",
                                                QRegularExpression::CaseInsensitiveOption);
        if (kSignIn.match(url.toString()).hasMatch()) {
            *signedIn = true;
        }
    });
    connect(page, &QWebEnginePage::windowCloseRequested, popup, &QWidget::close);
    // Gone before the shared profile is, if the app quits with it open.
    connect(qApp, &QCoreApplication::aboutToQuit, popup, [popup] { delete popup; });
    // After a sign-in, if the player still has no video, load it again so
    // it picks up the new sign-in and plays (the click was "sign in and
    // play"). Any other window closing leaves the player as it is.
    connect(popup, &QObject::destroyed, this, [this, signedIn] {
        if (!*signedIn) {
            return;
        }
        QTimer::singleShot(500, this, [this] {
            if (lastPosition < 0 && !lastUrl.isEmpty() && stack->currentWidget() == web) {
                load(lastUrl, true);
            }
        });
    });
    request.openIn(page);
    popup->show();
    popup->raise();
    popup->activateWindow();
}
#endif

void VideoPlayer::load(const QUrl& url, bool autoplay) {
    lastUrl = url;
#ifdef PERPLEXPING_HAS_WEBENGINE
    // A Panopto link names its session in id=<GUID> and may say where to
    // start in start=<seconds>. Anything else is loaded as it is.
    const QUrlQuery query(url);
    static const QRegularExpression kGuid(
        "^[0-9a-fA-F]{8}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{4}-[0-9a-fA-F]{12}$");
    const QString host = url.host();
    const QString sessionId = query.queryItemValue("id");
    showLoading();
    if (url.scheme() != "https" || host.isEmpty() || !kGuid.match(sessionId).hasMatch()) {
        // Not through our wrapper page, so no ready signal: done when loaded.
        connect(web, &QWebEngineView::loadFinished, this, &VideoPlayer::hideLoading,
                Qt::SingleShotConnection);
        std::string link = Recording::toEmbedLink(url.toString().toStdString());
        if (!autoplay) {  // the embed link asks to autoplay; a cue doesn't
            const size_t at = link.find("autoplay=true");
            if (at != std::string::npos) {
                link.replace(at, std::string("autoplay=true").size(), "autoplay=false");
            }
        }
        web->load(QUrl(QString::fromStdString(link)));
        stack->setCurrentWidget(web);
        positionTimer->start();
        return;
    }
    bool ok = false;
    const double start = query.queryItemValue("start").toDouble(&ok);
    const long long seconds = ok && start > 0 ? static_cast<long long>(start) : 0;
    // The base URL makes the page's origin the Panopto server (see kWrapperPage).
    web->setHtml(QString::fromUtf8(kWrapperPage)
                     .arg(host, sessionId, QString::number(seconds), autoplay ? "true" : "false"),
                 QUrl("https://" + host + "/"));
    stack->setCurrentWidget(web);
    positionTimer->start();
#else
    if (!autoplay) {  // no in-app player: wait for a click, then open the browser
        message->setText("Click a bar or a question to play that moment.");
        stack->setCurrentWidget(message);
        return;
    }
    QDesktopServices::openUrl(url);
    message->setText("Opened the recording in your browser.");
    stack->setCurrentWidget(message);
#endif
}

void VideoPlayer::showLoading() {
    loading->setGeometry(rect());
    loading->raise();
    loading->show();
    loadingTimer->start();
}

void VideoPlayer::hideLoading() {
    loadingTimer->stop();
    loading->hide();
}

void VideoPlayer::resizeEvent(QResizeEvent* event) {
    QWidget::resizeEvent(event);
    loading->setGeometry(rect());
}

void VideoPlayer::reportPosition(double videoSeconds) {
    if (videoSeconds < 0) {
        videoSeconds = -1;
    }
    if (videoSeconds != lastPosition) {
        lastPosition = videoSeconds;
        emit positionChanged(videoSeconds);
    }
}

void VideoPlayer::hideEvent(QHideEvent* event) {
    positionTimer->stop();
    QWidget::hideEvent(event);
}

void VideoPlayer::showEvent(QShowEvent* event) {
    QWidget::showEvent(event);
#ifdef PERPLEXPING_HAS_WEBENGINE
    if (stack->currentWidget() == web) {  // a video is loaded
        positionTimer->start();
    }
#endif
}

void VideoPlayer::clear(const QString& text) {
    hideLoading();
    positionTimer->stop();
    reportPosition(-1);
#ifdef PERPLEXPING_HAS_WEBENGINE
    web->setUrl(QUrl("about:blank"));
#endif
    message->setText(text);
    stack->setCurrentWidget(message);
}

bool VideoPlayer::isLoading() const {
    return !loading->isHidden();
}

bool VideoPlayer::isShowingMessage() const {
    return stack->currentWidget() == message;
}
