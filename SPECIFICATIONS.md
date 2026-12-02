# Specifications

How the code is organized. What users can do and every rule (U1, S9, ...) is in [REQUIREMENTS.md](REQUIREMENTS.md). Every message between the app and the server (requests, replies, pushes) and their fields are named in `server/protocol.h`.

## Architecture

PerplexPing is two programs that talk over a WebSocket:

```
 app (one per person)                                   perplexping_server (one per class)
 ┌──────────────────────────────────────────┐           ┌──────────────────────────────────────────┐
 │ View      MainWindow + pages, ViewText    │           │ PerplexServer   sockets, routing, pushes  │
 │   │ slot calls      ▲ signals + getters   │           │   │ one AppModel per connection           │
 │ Controller AppController                  │  JSON     │ AppModel   every rule (Permissions,       │
 │   │                 ▲                     │ ════════▶ │   │        Validation, Visibility)        │
 │ ServerClient (WebSocket)                  │ ◀════════ │ Database   SQLite, no rules               │
 │                                          │ reply/push│                                           │
 └──────────────────────────────────────────┘           └──────────────────────────────────────────┘
        shared by both: data classes, Protocol, Error, Validation, Filters (server/)
```

- **MVC.** The model (data classes + AppModel + Database) runs on the server. The app holds the view and the controller. The app never touches the database.
- **Rules live in one place.** `Permissions` answers yes/no for "may this person do this", `Validation` checks every length and format, `Visibility` removes what a person may not see before anything is sent. `AppModel` calls them in this order: logged in → find the thing → Permissions → Validation → save.
- **The controller holds no rules and builds no text.** It sends a request, and only changes what it shows after the server confirms. All user-facing sentences are in `ViewText` (view layer).
- **Live updates are pushed.** After any change, the server replies to the sender and pushes the change to every other connection that can see it, each copy redacted for its recipient.
- **One copy of the shared classes.** The files in `server/` that both sides need are compiled into both programs (`SHARED_SOURCES` in `CMakeLists.txt`), so the app and the server can't disagree about a session or an error code.

## A request, end to end

A student presses **I'm Lost**:

1. The page calls `AppController::pressLost()`.
2. The controller sends `{"id":12,"type":"addLost","sessionId":7}` through `ServerClient`, and ignores a second press until the reply comes.
3. `PerplexServer` decodes it and calls that connection's `AppModel::addLost(7)`.
4. `AppModel` checks: logged in (U9) → session exists and you're in its course (S6) → `Permissions::canAddInput` (student, live: I1, I2) → 5-second cooldown (I8) → `Database::addLostPing`.
5. The server replies `{"id":12,"type":"addLost","ok":true,"data":{...ping...}}` and pushes `lostAdded` to the educator's apps (students don't see each other's presses, V1).
6. The controller adds the ping to its open session, emits `notice(LostSent)` and `stateChanged()`; the page redraws from `getOpenSession()`.

A failure takes the same path back: `{"ok":false,"code":"LostTooSoon"}` → `requestFailed("addLost", Error::LostTooSoon)` → the page shows `ViewText::getErrorText(...)`.

## Session life

```
 startSession        endSession             publishSession
 ──────────▶  live  ───────────▶ in_review ───────────────▶ published
              students press Lost   educator answers,          everyone sees
              and ask; educator     removes questions,         timeline, Q&A,
              watches (read-only)   attaches the recording     video; answers
```

## Files

```
server/    model, database, server, and the shared classes
client/    the app: controller, ServerClient, view
tests/     doctest suites (see Tests)
```

### Shared (compiled into both programs)
| File | What it is |
|---|---|
| `error.h/.cpp` | `Error`: every reason a request can fail, and its network code ("QuestionTooLong"). `Result<T>`: a value or an error. |
| `user.h/.cpp` | `User` (id, name, email; no educator flag), `AuthorState` (shown / hidden / deleted), `Participant`. |
| `course.h/.cpp` | `Course` (name, code, toggles, educator, the viewer's role), `CourseRole`, `CourseMember` (id, name, role), `CourseDetail` (a course with its session list and its members, educator first). |
| `session.h/.cpp` | `Session` (status, code, whether the code is required, times, recording, its Lost pings and questions in time order) and `SessionSummary` (one row of a course's list). Refuses new items after the end. |
| `lostping.h/.cpp`, `sessionquestion.h/.cpp`, `answer.h/.cpp` | One press; one question with its answers; one answer. |
| `recording.h/.cpp` | `Recording`: session seconds → video seconds, the link at a moment (10 s lead-in), `parseTime("4:30")`, and the in-app (embed) form of a Panopto link. |
| `validation.h/.cpp` | Every limit and format check (U1, U3, U6, C2, S2, I3, A3, R2, R3). |
| `protocol.h/.cpp` | Message names and fields, and model ⇄ JSON for every class. A session has a full form (with items) and a details-only form. |
| `filters.h/.cpp` | `Filters` (search sessions and questions: every word, any case, answers included) and `Timeline` (one-minute buckets, the peak minute). |

### Server only
| File | What it is |
|---|---|
| `perplexserver.h/.cpp` | `PerplexServer`: the WebSocket server. One `AppModel` per connection, routes each request, sends one reply, pushes changes to the right connections, sends the participant list to the educator, logs out every device of a deleted account. |
| `appmodel.h/.cpp` | `AppModel`: every action (accounts, courses, sessions, inputs, answers, recordings). Knows who is logged in on its connection. Takes a clock, so tests fake time. |
| `permissions.h/.cpp` | `Permissions` (yes/no per action) and `Visibility` (removes names, codes and other students' items per viewer). |
| `database.h/.cpp`, `schema.sql` | `Database`: SQLite through Qt SQL. Prepared statements only, foreign keys on, a transaction for multi-step writes, adds missing columns on open, refuses an old M2 file. |
| `passwordhasher.h/.cpp` | Salted PBKDF2-HMAC-SHA256. |
| `joincodes.h` | Random course and session codes. |
| `server_main.cpp` | `perplexping_server --host --port --db`. |

### App only
| File | What it is |
|---|---|
| `serverclient.h/.cpp` | `ServerClient`: the one WebSocket. `send(type, fields, onReply)` never blocks; the reply handler runs exactly once (a `ServerUnreachable` reply if there's no connection, it drops, or 10 s pass). Reconnects every 2 s. |
| `appcontroller.h/.cpp` | `AppController`: one slot per user action, one getter per thing a page shows, signals for page changes, redraws, errors, notices and video jumps. Applies pushes, logs back in after a reconnect, filters by the search boxes. Remembers session codes typed this login (S13) and keeps each user's per-course notification settings (in `QSettings` when given one, else in memory), dropping the bell notifications they turned off. |
| `viewtext.h/.cpp` | `ViewText`: every sentence the pages show (times, durations, offsets, status, roles, authors, notices, one sentence per error). |
| `mainwindow.h/.cpp` | `MainWindow`: switches pages on `pageChanged`, shows the "Can't reach the server" banner and the notice line, and the full-window "Your educator has ended the session" message with a "Return to course" button (on `notice(SessionEndedByEducator)`). |
| `loginpage.h/.cpp` | `LoginPage`: username, password, email; Log In and Create Account. |
| `navbar.h/.cpp` | `NavBar`: the top bar. Inside a course: the people list (list icon; members and roles, educator first); always: the bell and the account menu. Under it, inside a course, a second row: the path (My Courses › course › session; each earlier step is a link back to it) and, at the right, the cog ("Course settings" / "Notification settings") that opens CourseSettingsMenu. |
| `coursesettingsmenu.h/.cpp` | `CourseSettingsMenu`: the dropdown of the cog in the nav bar's course row. Educator: course name, Anonymous, Questions shared, Save, Delete Course. Everyone: the notification boxes for their role. |
| `coursepage.h/.cpp` | `CoursePage`: the course code (click to copy), the session list, Start Session (with Require the session code), and Join for the live session (asks for the code when required). |
| `educatorlivepage.h/.cpp` | `EducatorLivePage`: the session code (click to copy), counts, timeline so far, students connected (left half), a ticking timer and End Session (right half). |
| `coursespage.h/.cpp` | `CoursesPage`: My Courses (cards), Join a course by code, Create a course. |
| `studentlivepage.h/.cpp` | `StudentLivePage`: the large I'm Lost button, the question box, and the student's own presses and questions (edit, delete). |
| `sessionviewerpage.h/.cpp` | `SessionViewerPage`: a session after it ended. Timeline, video, questions and answers (search, Unanswered only), answer box, the educator's Remove Question / Publish, and the Recording card (paste link and start; **Change…** prefills both, **Cancel** keeps the recording). A click off the selected row or Esc deselects it. Clicking a bar flashes that minute's questions; clicking a question flashes its bar. |
| `timelinewidget.h/.cpp` | `TimelineWidget`: the timeline bars (Lost red, questions blue, peak outlined), the playhead (where the video is), the flash of one bar, and `makeLegend` for the colour key next to each timeline heading. `startFlash` is the two-pulse animation the question list shares, so both flash in step. |
| `videoplayer.h/.cpp` | `VideoPlayer`: plays a Panopto link inside the app (Qt WebEngine and Panopto's Embed API), cued or playing; opens Panopto's sign-in in a small window the first time; reports the video position (polled every 500 ms only while it is on screen). |
| `accountdialog.h/.cpp` | `AccountDialog`: change password, change email, delete account. |
| `basepage.h/.cpp`, `cardlist.h/.cpp`, `confirmdialog.h/.cpp`, `uifonts.h`, `wheelscroll.h` | Shared view pieces: page base class with the error line and confirmations, the card lists, the red/blue confirm box, fonts and colours (light/dark), smooth wheel scrolling. |
| `icons.h/.cpp` | Drawn icons, e.g. the join icon on Join Course and Join. |
| `main.cpp` | `app --host --port`: builds ServerClient, AppController (with a `QSettings` for notification settings) and MainWindow. |

## Database

`server/schema.sql`, `PRAGMA user_version = 2`.

| Table | Key columns |
|---|---|
| Users | user_id, user_name (unique, nocase), user_email (unique, nocase), password_hash, password_salt, password_iterations, created_time |
| Courses | course_id, course_name, course_join_code (unique), is_anonymous, questions_shared, educator_id → Users, created_time |
| CourseMembers (students) | (course_id, user_id), joined_time |
| Sessions | session_id, course_id, host_id, session_name, join_code, requires_code, status, start_date, end_date, published_at, recording_url, recording_offset |
| SessionLostPings | ping_id, session_id, user_id, ping_time |
| SessionQuestions | question_id, session_id, user_id, question_time, question_text, edited_time |
| Answers | answer_id, question_id, user_id, answer_text, answer_time, edited_time |

`requires_code` (0/1, default 0) is added to an older v2 file when it is opened. Files from before Dec 1 still have `Courses.panopto_folder_id` and `Sessions.recording_source` (auto-match, removed); they are ignored, except that `recording_source` is set to 'manual' with each recording so those files' CHECK still holds.

User 1:N Courses (as educator). User M:N Courses (as student, through CourseMembers). Course 1:N Sessions. Session 1:N SessionLostPings and 1:N SessionQuestions. SessionQuestion 1:N Answers. Deleting a course or session deletes everything under it; deleting a user keeps their items with no author ("Deleted user").

Times are stored as UTC ISO 8601 text to the second.

## Recordings (Panopto)

The educator pastes the lecture's recording link and where the session starts in it (`AppController::attachRecording`; rules R1-R3). The app holds no Panopto credentials or API keys, and the server only stores the link and offset.

1. **Play a moment** (`AppController::jumpTo`): emits `playRecording(link at that moment, 10 s early)`; the view's `VideoPlayer` plays it inside the app through Panopto's Embed API. Panopto's own sign-in opens in a small window the first time; its cookies are kept, so it is asked once.
2. **Auto-match was removed (Dec 1).** An earlier version signed in to the Panopto API and matched recordings by time. Usability testing showed the setup confused educators, and it needed a Panopto API client per school, so pasting the link is the only way now.

## Tests

`ctest --test-dir build` runs three programs. GitHub Actions runs them on every push.

| Program | What it covers |
|---|---|
| `db_tests` | Every Database method on a fresh in-memory database per test; foreign-key cascades; adding the missing `requires_code` column to an older file; saving recordings in a file from before Dec 1; refusing an M2 file. |
| `server_tests` | Validation limits, every data class and its JSON, Permissions/Visibility, every AppModel rule by id, the time maths, search and timeline, and the real server over sockets with several fake apps (live pushes, redaction per recipient, logout everywhere). |
| `app_tests` | ViewText (a sentence for every error and notice), and **end-to-end flows**: the real AppController + ServerClient against a real server, with an educator and two students (whole lecture to published timeline and video jump, double press, bad input, edit/delete, laptop + phone in sync, deletions moving everyone, anonymity, search, server down and back, account deleted on another device, the people list (named even in an anonymous course), code-required sessions, question-answered and session-published notifications and their on/off settings, an unanswered question announced once and not after being muted). `server_tests` also cover the session-went-live and unanswered-for-24-hours pushes. |
