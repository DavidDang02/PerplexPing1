#include "viewtext.h"

#include <chrono>

#include <QDateTime>

#include "validation.h"

namespace ViewText {

QString formatClockTime(Session::Clock::time_point time) {
  const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
      time.time_since_epoch());
  return QDateTime::fromMSecsSinceEpoch(ms.count()).toString("MMM d, h:mm AP");
}

QString formatDuration(Session::Clock::time_point start, Session::Clock::time_point end) {
  const auto minutes = std::chrono::duration_cast<std::chrono::minutes>(end - start);
  if (minutes.count() < 1) {
    return "<1 min";
  }
  if (minutes.count() < 60) {
    return QString("%1 min").arg(minutes.count());
  }
  return QString("%1 h %2 min").arg(minutes.count() / 60).arg(minutes.count() % 60);
}

QString formatOffset(long long seconds) {
  if (seconds < 0) {
    seconds = 0;
  }
  if (seconds >= 3600) {
    return QString("%1:%2:%3")
        .arg(seconds / 3600)
        .arg((seconds / 60) % 60, 2, 10, QChar('0'))
        .arg(seconds % 60, 2, 10, QChar('0'));
  }
  return QString("%1:%2").arg(seconds / 60).arg(seconds % 60, 2, 10, QChar('0'));
}

QString formatStatus(SessionStatus status) {
  switch (status) {
    case SessionStatus::Live:      return "Live now";
    case SessionStatus::InReview:  return "In review";
    case SessionStatus::Published: return "Published";
  }
  return "";
}

QString formatRole(CourseRole role) {
  switch (role) {
    case CourseRole::Educator: return "Educator";
    case CourseRole::Student:  return "Student";
    case CourseRole::None:     return "";
  }
  return "";
}

QString formatRoleView(CourseRole role) {
  return role == CourseRole::None ? QString() : formatRole(role) + " View";
}

QString formatMemberName(const CourseMember& member, int myUserId) {
  if (member.name.empty()) {
    return "Deleted user";
  }
  QString name = QString::fromStdString(member.name);
  if (member.userId != 0 && member.userId == myUserId) {
    name += " (you)";
  }
  return name;
}

QString formatMemberCounts(const std::vector<CourseMember>& members) {
  int educators = 0;
  int students = 0;
  for (const CourseMember& m : members) {
    (m.role == CourseRole::Educator ? educators : students) += 1;
  }
  auto count = [](int n, const char* one, const char* many) {
    return QString::number(n) + " " + (n == 1 ? one : many);
  };
  return count(educators, "educator", "educators") + "  ·  " + count(students, "student", "students");
}

QString formatAuthor(AuthorState state, const std::string& name) {
  switch (state) {
    case AuthorState::Known:   return QString::fromStdString(name);
    case AuthorState::Hidden:  return "Anonymous";
    case AuthorState::Deleted: return "Deleted user";
  }
  return "";
}

QString formatSessionRow(const SessionSummary& session) {
  QString row = QString::fromStdString(session.name) + "  ·  " + formatClockTime(session.startTime);
  if (session.isLive()) {
    return row + "  ·  " + formatStatus(session.status);
  }
  row += "  ·  " + formatDuration(session.startTime, session.endTime);
  if (session.isInReview() && session.lostCount == 0 && session.questionCount == 0 &&
      !session.hasRecording) {
    // A student's placeholder (S12) or an empty session: just the status.
    return row + "  ·  " + formatStatus(session.status);
  }
  // No lost count on a past session's card (it's on the session's page).
  return row + QString("  ·  Questions: %1  ·  %2")
                   .arg(session.questionCount)
                   .arg(formatStatus(session.status));
}

QString formatLiveCounts(const Session& session) {
  return QString("Lost: %1  ·  Questions: %2")
      .arg(session.getPressCount())
      .arg(session.getQuestionCount());
}

QString formatLiveStatus(const Session& session) {
  return QString("Live  ·  Lost: %1  ·  Questions: %2")
      .arg(session.getPressCount())
      .arg(session.getQuestionCount());
}

QString formatCourseRow(const Course& course) {
  QString row = QString::fromStdString(course.getName()) + "  ·  " + formatRole(course.getRole());
  if (course.getRole() == CourseRole::Educator && !course.getJoinCode().empty()) {
    row += "  ·  Course code " + QString::fromStdString(course.getJoinCode());
  }
  return row;
}

QString formatLiveSessionLabel(const SessionSummary& session) {
  const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
      session.startTime.time_since_epoch());
  return QString::fromStdString(session.name) + "  ·  started " +
         QDateTime::fromMSecsSinceEpoch(ms.count()).toString("h:mm AP");
}

QString formatCourseTitle(const Course& course) {
  QString title = QString::fromStdString(course.getName());
  if (course.getRole() == CourseRole::Student && !course.getEducatorName().empty()) {
    title += " - " + QString::fromStdString(course.getEducatorName());
  }
  return title;
}

QString formatCourseCreated(const Course& course) {
  if (course.getCreatedTime() == Session::Clock::time_point{}) {
    return "";  // not sent (an older server): say nothing rather than 1970
  }
  const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
      course.getCreatedTime().time_since_epoch());
  return "Course created on " +
         QDateTime::fromMSecsSinceEpoch(ms.count()).toString("MMMM d, yyyy");
}

QString formatCourseCardDetail(const Course& course) {
  if (course.getRole() == CourseRole::Educator && !course.getJoinCode().empty()) {
    return "Course code " + QString::fromStdString(course.getJoinCode());
  }
  return "";
}

QString formatSessionCardDetail(const SessionSummary& session) {
  QString when = formatClockTime(session.startTime);
  if (!session.isLive()) {
    when += "  ·  " + formatDuration(session.startTime, session.endTime);
  }
  const bool placeholder = session.isInReview() && session.lostCount == 0 &&
                           session.questionCount == 0 && !session.hasRecording;
  if (placeholder) {
    return when;
  }
  // No lost count on the card (the session's page and timeline have it).
  return when + QString("\nQuestions: %1").arg(session.questionCount);
}

static QString editedMark(bool edited) {
  return edited ? QString("  (edited)") : QString();
}

QString formatLostRow(const Session& session, const LostPing& ping) {
  return formatOffset(session.getOffsetSeconds(ping.getTime())) + "  ·  I'm lost";
}

QString formatQuestionRow(const Session& session, const SessionQuestion& question) {
  return formatOffset(session.getOffsetSeconds(question.getTime())) + "  ·  Q: " +
         QString::fromStdString(question.getText()) + editedMark(question.isEdited());
}

QString formatViewerQuestion(const Session& session, const SessionQuestion& question) {
  return formatOffset(session.getOffsetSeconds(question.getTime())) + "  ·  " +
         QString::fromStdString(question.getText()) + "  —  " +
         formatAuthor(question.getAuthorState(), question.getAuthorName()) +
         editedMark(question.isEdited());
}

QString formatLiveQuestion(const Session& session, const SessionQuestion& question) {
  return formatAuthor(question.getAuthorState(), question.getAuthorName()) + "  ·  " +
         formatOffset(session.getOffsetSeconds(question.getTime())) + "\n" +
         QString::fromStdString(question.getText()) + editedMark(question.isEdited());
}

QString formatAnswerRow(const Answer& answer) {
  QString who = formatAuthor(answer.getAuthorState(), answer.getAuthorName());
  if (answer.isByEducator()) {
    who += " (educator)";
  }
  return who + ": " + QString::fromStdString(answer.getText()) + editedMark(answer.isEdited());
}

QString formatBucket(const Timeline::Bucket& bucket, long long bucketSeconds, bool isPeak) {
  QString text = QString("%1–%2  ·  Lost: %3  ·  Questions: %4")
                     .arg(formatOffset(bucket.startSeconds))
                     .arg(formatOffset(bucket.startSeconds + bucketSeconds))
                     .arg(bucket.lostCount)
                     .arg(bucket.questionCount);
  if (isPeak) {
    text += "  ·  most confusing";
  }
  return text;
}

QString formatRecording(const Recording& recording) {
  const long long offset = recording.getOffsetSeconds();
  QString text = offset >= 0
                     ? "Session starts at " + formatOffset(offset) + " in the video"
                     : "Session starts " + formatOffset(-offset) + " before the video";
  text += recording.getSource() == RecordingSource::Panopto ? "  ·  matched from Panopto"
                                                            : "  ·  pasted link";
  return text;
}

QString formatTimeAgo(Session::Clock::time_point time, Session::Clock::time_point now) {
  const auto minutes = std::chrono::duration_cast<std::chrono::minutes>(now - time).count();
  if (minutes < 1) {
    return "Just now";
  }
  if (minutes < 60) {
    return QString("%1 min ago").arg(minutes);
  }
  if (minutes < 24 * 60) {
    return QString("%1 h ago").arg(minutes / 60);
  }
  return formatClockTime(time);
}

// A question for a notification line: one line, at most 60 characters.
static QString shortQuestion(const std::string& text) {
  QString question = QString::fromStdString(text).simplified();
  if (question.size() > 60) {
    question = question.left(57).trimmed() + "…";
  }
  return question;
}

QString formatNotification(const AppNotification& notification) {
  const QString course = notification.courseName.empty()
                             ? QString("your course")
                             : QString::fromStdString(notification.courseName);
  const QString student = notification.studentName.empty()
                              ? QString("A student")
                              : QString::fromStdString(notification.studentName);
  const QString session = QString::fromStdString(notification.sessionName);
  switch (notification.kind) {
    case AppNotification::Kind::StudentJoinedCourse:
      return student + " joined " + course;
    case AppNotification::Kind::StudentJoinedSession:
      return student + " joined your live session " + session;
    case AppNotification::Kind::SessionPublished:
      return "A new session was published in " + course + ": " + session;
    case AppNotification::Kind::QuestionAnswered:
      return "Your question \"" + shortQuestion(notification.questionText) + "\" was answered in " +
             session;
    case AppNotification::Kind::SessionStarted:
      return "A session just went live in " + course + ": " + session;
    case AppNotification::Kind::QuestionUnanswered:
      return "\"" + shortQuestion(notification.questionText) +
             "\" has gone unanswered for 24 hours in " + session;
  }
  return "";
}

QString getNoticeText(AppController::Notice notice) {
  using N = AppController::Notice;
  switch (notice) {
    case N::Registered:       return "Account created. Welcome!";
    case N::LoggedOut:        return "You're logged out.";
    case N::CourseCreated:    return "Course created. You can share its course code with your students.";
    case N::CourseJoined:     return "You joined the course.";
    case N::CourseUpdated:    return "Course settings saved.";
    case N::CourseDeleted:    return "The course was deleted.";
    case N::SessionStarted:   return "Session started. Share the session code with your class.";
    case N::SessionJoined:    return "You're in. Press I'm Lost whenever you're confused.";
    case N::LostSent:         return "Got it. Your instructor will see this moment on the timeline.";
    case N::QuestionSent:     return "Question sent.";
    case N::QuestionUpdated:  return "Question updated.";
    case N::QuestionDeleted:  return "Question deleted.";
    case N::SessionEndedByEducator:
      return "Your instructor ended the session. You'll see the timeline and answers once it's published.";
    case N::SessionEnded:     return "Session ended. Review it, then publish it to your students.";
    case N::SessionPublished: return "Published. Your students can see the timeline and answers now.";
    case N::SessionRenamed:   return "Session renamed.";
    case N::SessionDeleted:   return "The session was deleted.";
    case N::AnswerSent:       return "Answer posted.";
    case N::AnswerUpdated:    return "Answer updated.";
    case N::AnswerDeleted:    return "Answer deleted.";
    case N::RecordingAttached: return "Recording attached. Click the timeline to jump to that moment.";
    case N::RecordingRemoved: return "Recording removed.";
    case N::PanoptoLinked:    return "Panopto folder linked. Use Find recording after each class.";
    case N::PasswordChanged:  return "Password changed.";
    case N::EmailUpdated:     return "Email updated.";
    case N::AccountDeleted:   return "Your account was deleted.";
    case N::EducatorJoined:   return "You're watching your live session.";
    case N::LoggedOutElsewhere:
      return "Your password was changed on another device. Log in again.";
    case N::Reconnected:      return "Reconnected.";
  }
  return "";
}

QString getErrorText(Error error) {
  switch (error) {
    case Error::None:              return "";
    case Error::EmptyName:         return "Enter a username.";
    case Error::NameTooShort:
      return QString("Usernames need at least %1 characters.").arg(Validation::kMinNameLength);
    case Error::NameTooLong:
      return QString("Usernames can be at most %1 characters.").arg(Validation::kMaxNameLength);
    case Error::NameBadCharacters:
      return "Usernames can only use letters, numbers, dots, dashes and underscores.";
    case Error::NameTaken:         return "That username is already taken.";
    case Error::EmptyPassword:     return "Enter a password.";
    case Error::PasswordTooShort:
      return QString("Passwords need at least %1 characters.").arg(Validation::kMinPasswordLength);
    case Error::PasswordTooLong:
      return QString("Passwords can be at most %1 characters.").arg(Validation::kMaxPasswordLength);
    case Error::WrongLogin:        return "Wrong username or password.";
    case Error::NotLoggedIn:       return "Please log in again.";
    case Error::NoSuchSession:     return "That session doesn't exist.";
    case Error::SessionEnded:      return "This session has ended.";
    case Error::EmptyQuestion:     return "Type a question before sending.";
    case Error::QuestionTooLong:
      return QString("Questions can be at most %1 characters.").arg(Validation::kMaxQuestionLength);
    case Error::CourseHasLiveSession: return "A session is still running in this course. End it first.";
    case Error::StorageError:      return "Couldn't save. Please try again.";
    // ---- Protocol ----
    case Error::BadRequest:        return "The app sent something the server didn't understand. Please update the app.";
    case Error::UnknownRequest:    return "The server doesn't know this action. Please update the app or the server.";
    // ---- Accounts ----
    case Error::WrongPassword:     return "That password isn't right.";
    case Error::EmptyEmail:        return "Enter your school email.";
    case Error::EmailInvalid:      return "That doesn't look like an email address.";
    case Error::EmailNotSchool:
      return QString("Use your school email (ending in %1).").arg(Validation::kSchoolEmailDomain);
    case Error::EmailTaken:        return "That email already has an account.";
    case Error::HostingLiveSession: return "End your live session before deleting your account.";
    case Error::TeachesCourse:     return "You still teach a course. Delete your courses first, so none is left without an instructor.";
    // ---- Courses ----
    case Error::EmptyCourseName:   return "Enter a course name.";
    case Error::CourseNameTooLong:
      return QString("Course names can be at most %1 characters.").arg(Validation::kMaxCourseNameLength);
    case Error::NoSuchCourse:      return "That course doesn't exist, or you're not in it.";
    case Error::NoSuchCourseCode:  return "No course has that code. Check it with your instructor.";
    case Error::NotCourseEducator: return "Only the course's educator can do that.";
    // ---- Sessions ----
    case Error::EmptySessionName:  return "Enter a session name.";
    case Error::SessionNameTooLong:
      return QString("Session names can be at most %1 characters.").arg(Validation::kMaxSessionNameLength);
    case Error::NoSuchSessionCode: return "No live session in this course has that code. Check it, or it may have ended.";
    case Error::SessionNotEnded:   return "End the session first.";
    case Error::SessionNotPublished: return "Your instructor hasn't published this session yet.";
    case Error::SessionCodeRequired: return "Your instructor requires the session code. Type the code shown in class.";
    case Error::SessionAlreadyPublished: return "This session is already published.";
    // ---- Inputs ----
    case Error::NotAStudent:       return "Only students can send I'm Lost or questions.";
    case Error::LostTooSoon:       return "You just pressed I'm Lost. Wait a few seconds.";
    case Error::NoSuchInput:       return "That item doesn't exist anymore.";
    case Error::NotYourInput:      return "You can only change your own items.";
    // ---- Answers ----
    case Error::EmptyAnswer:       return "Type an answer before sending.";
    case Error::AnswerTooLong:
      return QString("Answers can be at most %1 characters.").arg(Validation::kMaxAnswerLength);
    case Error::NoSuchAnswer:      return "That answer doesn't exist anymore.";
    case Error::NotYourAnswer:     return "You can only change your own answers.";
    // ---- Recording ----
    case Error::RecordingUrlInvalid: return "Paste a full http(s) link to the recording.";
    case Error::RecordingOffsetInvalid: return "Type where the session starts in the video as m:ss or h:mm:ss (e.g. 4:30), within 24 hours.";
    case Error::RecordingNotReady: return "No recording found for this session yet. Panopto may still be processing it. Try again later, or paste the link.";
    case Error::PanoptoFolderInvalid: return "That isn't a Panopto folder.";
    case Error::PanoptoNotConfigured: return "Panopto isn't set up in this copy of the app. Paste the recording link instead.";
    case Error::PanoptoSignInFailed: return "Panopto sign-in didn't finish. Try again.";
    case Error::PanoptoLinkInvalid: return "Paste a link to one of this course's lectures in Panopto (it has Viewer.aspx?id= in it).";
    case Error::PanoptoUnreachable: return "Couldn't reach Panopto. Check your connection and try again.";
    case Error::PanoptoFolderNotLinked: return "Link this course's Panopto folder first.";
    case Error::PanoptoPortBusy: return "Another program on this computer is using port 8080, which Panopto sign-in needs. Close it and try again.";
    case Error::PanoptoNoAccess: return "Your Panopto account can't see that lecture or folder. Use a link from this course, or ask for access.";
    // ---- App ----
    case Error::ServerUnreachable: return "Can't reach the PerplexPing server. Reconnecting...";
  }
  // Every Error has a sentence above (tests check this); this is only
  // reached for a value outside the enum.
  return QString("Something went wrong (%1).").arg(QString::fromLatin1(getErrorCode(error)));
}

}  // namespace ViewText
