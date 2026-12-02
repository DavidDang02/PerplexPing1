// SERVER SIDE: PerplexServer owns a Qt WebSocketServer and a SQLite Database.
// Each connected client is tracked per socket. Incoming JSON messages use
// the contract protocol ({"type":"...", ...fields...}).

#pragma once

#include <functional>
#include <memory>
#include <optional>

#include <QHash>
#include <QHostAddress>
#include <QList>
#include <QJsonObject>
#include <QObject>
#include <QSet>
#include <QWebSocket>
#include <QWebSocketServer>

#include "appmodel.h"
#include "passwordhasher.h"

class Database;

struct ClientState {
    bool authenticated = false;
    int userId = -1;
    std::shared_ptr<AppModel> model;
    // The session this app is showing right now (0 = none). Set by
    // startSession / joinSession / openSession, cleared by closeSession and
    // logout. Live changes are pushed to every connection showing it.
    int openSessionId = 0;
    int openCourseId = 0;  // that session's course
    // Questions this connection was already told are unanswered (cleared
    // on login), so the regular check doesn't repeat them.
    QSet<int> notifiedQuestions;
};

class PerplexServer : public QObject {
    Q_OBJECT
public:
    explicit PerplexServer(int port, Database* db,
                           QObject* parent = nullptr,
                           const QHostAddress& host = QHostAddress::LocalHost,
                           int passwordIterations = PasswordHasher::kDefaultIterations);
    ~PerplexServer() override;

    bool listen();
    int port() const;
    QHostAddress host() const;
    QString lastError() const;

    // How often logged-in educators are checked for questions that have
    // just gone unanswered for 24 hours (they are also checked at login).
    static constexpr int kUnansweredCheckMs = 5 * 60 * 1000;

private slots:
    void onNewConnection();
    void onTextMessageReceived(const QString& message);
    void onClientDisconnected();

private:
    // Handler signature: receives the sender socket, client state, and the
    // full request message. Must fill `reply` with the response object.
    using Handler = std::function<void(QWebSocket*, ClientState&,
                                       const QJsonObject& request,
                                       QJsonObject& reply)>;

    void registerHandlers();
    // Sends {"type":"loggedOut","reason":reason} to every connection of this
    // user except `except`, and logs each of them out.
    void logOutOtherConnections(QWebSocket* except, int userId, const QString& reason);

    // ---- Live push (to everyone else allowed to see the change) ----
    // Builds the message for one recipient, or nothing if they may not see it.
    using PushBuilder = std::function<std::optional<QJsonObject>(const Viewer& viewer)>;
    // This connection's user and their role in the course, worked out now.
    Viewer getViewer(const ClientState& state, int courseId) const;
    // Sends to every logged-in connection except `except` that has this
    // session open. `build` runs once per recipient, so each one gets only
    // what Visibility lets them see.
    void pushToSession(QWebSocket* except, int sessionId, int courseId, const PushBuilder& build);
    // Every logged-in connection except `except` whose user is in this
    // course (its educator or a student).
    QList<QWebSocket*> getCourseConnections(QWebSocket* except, int courseId) const;
    // Sends {"type":"courseChanged","courseId":..}: the app reloads the course
    // page, and the session it shows (C7: toggles apply at once).
    void pushCourseChanged(QWebSocket* except, int courseId);
    // Sends {"type":"studentJoined","courseId":..,"userId":..,"name":..} to
    // the course educator's connections when `state`'s user joins the course
    // (by course code, or by session code the first time). The educator sees
    // the name in every course (C7). For the app's notifications.
    void pushStudentJoined(const ClientState& state, const Course& course);
    // Sends {"type":"sessionPublished","courseId":..,"sessionId":..,"name":..}
    // to the course's students' connections. For the app's notifications.
    void pushSessionPublished(QWebSocket* except, const Session& session);
    // Sends {"type":"questionAnswered","courseId":..,"sessionId":..,
    // "questionId":..,"name":<session name>,"text":<question>} to every
    // connection of the question's author when someone else answers it,
    // wherever they are in the app. Not while the session is in review (the
    // author can't open it until it is published). For the app's notifications.
    void pushQuestionAnswered(const QuestionChange& change, int answererId);
    // Sends {"type":"sessionStarted","courseId":..,"sessionId":..,"name":..}
    // to the course's students' connections when its educator starts a
    // session. For the app's notifications.
    void pushSessionStarted(QWebSocket* except, const Session& session);
    // Sends {"type":"questionUnanswered","courseId":..,"sessionId":..,
    // "questionId":..,"name":<session name>,"text":<question>} to this
    // connection for each question in a course its user teaches that has
    // had no answer for 24 hours (AppModel::getOverdueQuestions) and that
    // it wasn't sent yet. For the app's notifications.
    void pushUnansweredQuestions(QWebSocket* socket);
    // The same, queued so it goes out after the login reply.
    void pushUnansweredQuestionsLater(QWebSocket* socket);
    // Sets (or clears, with 0) the session this connection shows, and
    // updates the participant list of the session it left and joined.
    void setOpenSession(ClientState& state, int sessionId, int courseId);
    // Sends {"type":"participants","sessionId":..,"participants":[..]} to
    // the educator's connections showing this session: the students showing
    // it right now, with names in every course (V5). Queued,
    // so it goes out after the reply that caused it.
    void pushParticipantsLater(int sessionId, int courseId);

    Database* db_;
    QWebSocketServer* server_;
    int port_;
    QHostAddress host_;
    int passwordIterations_;
    QString lastError_;

    // Authentication state keyed by socket pointer.
    QHash<QWebSocket*, ClientState> clients_;

    // Request type string -> handler.
    QHash<QString, Handler> handlers_;
};

// Compatibility typedef
using SocketsServer = PerplexServer;