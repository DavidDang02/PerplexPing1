// VIEW: plays a Panopto link (AppController::playRecording). With Qt
// WebEngine installed (CMake sets PERPLEXPING_HAS_WEBENGINE) it hosts
// Panopto's player inside the app through Panopto's Embed API, in a 16:9
// box, and seeks to the link's start time and plays. The web view keeps
// its cookies on disk (one named profile for the whole app), so a Panopto
// sign-in survives restarting the app.
// Without it (e.g. CI, which installs only qt6-base), it opens the link in
// the default browser instead, so the app still builds everywhere.

#pragma once

#include <QUrl>
#include <QWidget>

class QLabel;
class QStackedLayout;
class QTimer;

#ifdef PERPLEXPING_HAS_WEBENGINE
class QWebEngineView;
#endif

class VideoPlayer : public QWidget {
    Q_OBJECT

public:
    explicit VideoPlayer(QWidget* parent = nullptr);

    void play(const QUrl& url);
    // Loads the video at the link's start time, paused (nothing plays until
    // the user presses play or play() is called).
    void cue(const QUrl& url);
    // Back to the "nothing playing" message (e.g. another session opened).
    void clear(const QString& message);

    // Keeps the player 16:9 for its width, never below kMinHeight.
    static constexpr int kMinHeight = 360;
    bool hasHeightForWidth() const override;
    int heightForWidth(int width) const override;
    QSize sizeHint() const override;

    // How long "Loading recording..." may stay up if the player never says
    // it is ready.
    static constexpr int kLoadingTimeoutMs = 15000;
    bool isLoading() const;  // the "Loading recording..." cover is showing
    bool isShowingMessage() const;  // nothing is playing: the message is up

protected:
    void resizeEvent(QResizeEvent* event) override;

private:
    void load(const QUrl& url, bool autoplay);
    void showLoading();
    void hideLoading();

    QStackedLayout* stack;
    QLabel* message;
    QLabel* loading;      // "Loading recording..." on black, over the video
    QTimer* loadingTimer;  // hides it after kLoadingTimeoutMs
#ifdef PERPLEXPING_HAS_WEBENGINE
    QWebEngineView* web;
#endif
};
