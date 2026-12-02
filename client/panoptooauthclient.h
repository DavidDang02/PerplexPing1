// CONTROLLER (external system): the real PanoptoClient, for SCU's Panopto.
// Ported from the Nov 9 spike that matched a CSCI 187 lecture end to end.
//
// Sign-in is the OAuth 2 implicit flow, for a Panopto API client of type
// "JavaScript Web Application" (the type that has no client secret):
//   1. open https://<host>/Panopto/oauth2/connect/authorize in the browser
//      (the SCU sign-in page; the app never sees the password) asking for
//      response_type=token,
//   2. Panopto redirects to http://localhost:<port>/callback with the token
//      after a '#'; browsers don't send that part, so a tiny local web
//      server answers with a page that passes it back on /relay,
//   3. check the state, keep the token until expires_in runs out.
// No client secret is used or read (the course's rule: API keys stay off the
// front end and off GitHub). The token stays in memory for this run of the
// app only.
//
// Settings (not secret, but kept out of the repo): PANOPTO_HOST,
// PANOPTO_CLIENT_ID and optionally PANOPTO_REDIRECT_URL, from the
// environment or from a git-ignored .env file in the folder the app starts
// in. Any other line of that file (e.g. a client secret) is ignored.

#pragma once

#include <QByteArray>
#include <QDateTime>
#include <QHash>
#include <QJsonObject>
#include <QNetworkAccessManager>
#include <QString>
#include <QTcpServer>
#include <QTimer>
#include <QUrl>

#include "panoptoclient.h"

class QTcpSocket;

class PanoptoOAuthClient : public PanoptoClient {
    Q_OBJECT

public:
    struct Settings {
        QString host;      // e.g. "santaclarauniversity.hosted.panopto.com"
        QString clientId;
        QUrl redirect{QStringLiteral("http://localhost:8080/callback")};
        bool isComplete() const { return !host.isEmpty() && !clientId.isEmpty(); }
    };

    // Reads the settings from the environment, then from `envFile` for any
    // still missing. Only the three PANOPTO_ keys above are read.
    static Settings loadSettings(const QString& envFile = QStringLiteral(".env"));

    explicit PanoptoOAuthClient(Settings settings, QObject* parent = nullptr);

    bool isSignedIn() const override;
    void signIn(DoneHandler done) override;
    void findFolderOfLink(const QString& lectureLink, FolderHandler done) override;
    void listRecordings(const QString& folderId, RecordingsHandler done) override;

    // The recording id in a Viewer.aspx?id=... (or Embed.aspx?id=...) link,
    // "" if there is none.
    static QString getLectureId(const QString& lectureLink);
    // Panopto's folder-session list -> candidates. SCU's Panopto writes the
    // local wall-clock start time with a "Z" (e.g. "14:15:00Z" for a 2:15 PM
    // lecture), so the date and time are read as local time; an empty
    // Duration becomes Recording::kDefaultDurationSeconds.
    static std::vector<RecordingCandidate> parseRecordings(const QJsonObject& page);
    // The sign-in page to open: implicit flow (response_type=token, scope
    // "api"), this client id and redirect, and `state` to check on return.
    static QUrl makeAuthorizeUrl(const Settings& settings, const QString& state);

private:
    using JsonHandler = std::function<void(Error error, const QJsonObject& body)>;

    // How long to wait for the browser sign-in before giving up.
    static constexpr int kSignInTimeoutMs = 3 * 60 * 1000;
    // A token's lifetime when Panopto doesn't say (expires_in).
    static constexpr int kDefaultTokenSeconds = 60 * 60;

    void onCallback(QTcpSocket* socket);
    void finishSignIn(Error error);
    void get(const QString& path, JsonHandler done);

    Settings settings;
    QString token;
    QDateTime tokenExpires;  // isSignedIn() is false from then on
    QString expectedState;  // only the latest attempt's; cleared when it ends
    QTcpServer catcher;
    QTimer signInTimer;     // gives up if the browser tab is closed
    QHash<QTcpSocket*, QByteArray> buffers;
    QNetworkAccessManager net;
    std::vector<DoneHandler> waitingForSignIn;
};
