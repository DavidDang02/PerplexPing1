# Requirements

PerplexPing lets students tell their instructor, during a lecture, when they're lost, without raising a hand. Afterwards the instructor sees **where** the lecture lost people on a timeline, answers the questions, and lines the timeline up with the lecture recording on Panopto, so a click on a spike plays that moment of the video.

There are no "teacher accounts". Whoever creates a course is that course's **educator**; everyone who joins it is a **student** of it. The same account can teach one course and take another.

## What users can do

### Accounts (everyone)
- Create an account with a username, password and SCU email.
- Log in, log out. Be logged in on a laptop and a phone at once; both stay in sync.
- Change the password (needs the current one), change the email.
- Delete the account (needs the password). Every other device logged in as you is logged out.

### Courses
- Create a course (you become its educator). It gets a 6-character **course code**.
- Join a course by typing its code (you become a student of it).
- See **My Courses**: every course you teach or take. Inside a course, a path under the top bar (My Courses › course › session) shows where you are; click any step to go back to it.
- Educator: rename the course, switch **Anonymous** and **Questions shared** on or off, delete the course (after a confirmation), all from the course's **settings menu** (**Course settings**, the cog at the right of the row under the top bar, on the course page and its sessions). See the course code on the course page and click it to copy it.
- Everyone in a course: open the **people list** (the list icon in the top bar): every member with their role, the educator first, then the students by name.

### A lecture (session)
- Educator: start a session in the course. It gets a 6-digit **session code** to put on the board. When starting it, the educator can tick **Require the session code to join**, so only students who can see the board (in class) get in.
- Student: join the live session from the course page. If the educator requires the code, the course page asks for it and the code must be that course's live session code.
- Student, while live: press **I'm Lost**; ask a question; see, edit and delete their own presses and questions. Nobody else's are shown.
- Educator, while live: see the session code (click it to copy it), the counts, the timeline filling in, who is connected (left half), and a large **ticking timer** of how long the session has run, with when it started (right half). The live view is read-only.
- Educator: **End** the session (after a confirmation), from under the timer. Students' input is frozen; each student in it sees a full-window "Your educator has ended the session" message with one **Return to course** button, which goes to the course page.

### Review and publish (after the session)
- Educator, in review (students can't see the session yet): look at the timeline and its peak minute, answer questions, remove questions, attach the recording, rename or delete the session, then **Publish**.
- Everyone, once published: see the timeline, the questions (all of them if the course shares questions, otherwise only their own), and the answers; add answers; edit and delete their own answers.
- Click a moment on the timeline or a question: the recording plays from just before that moment. Clicking a bar also flashes the questions asked in that minute and scrolls to the first; clicking a question flashes its bar. While the video plays, a line on the timeline marks where it is.
- Answering: select a question (or an answer, to edit or delete it), then type. Clicking anywhere off the selected row, or pressing Esc, lets go of it, so it is always clear where an answer would go. Typing in the answer box, its buttons, and scrolling keep the selection.
- Every timeline has a small **legend** by its heading: a red square for Lost pings and a blue square for questions (the colours of the bars).
- Search the course's sessions by name; search the questions and answers of a session; show only unanswered questions.

### Notifications (the bell)
- Students: "A session just went live in *course*: *session*" (click: opens the course), "A new session was published in *course*: *session*", and "Your question "…" was answered in *session*".
- Educator: a student joined the course; a student joined the live session; "*question*" has gone unanswered for 24 hours in *session* (click: opens the session). The 24-hour check runs while the educator is logged in and once at login, covers questions that reached 24 hours within the last 7 days, and announces each question once per device. A question that reached 24 hours while that kind was turned off counts as announced, so turning it back on doesn't bring up a week of old questions at once.
- In each course's settings menu, each person turns their own kinds on or off: students see **Session went live**, **Session published** and **Your questions answered**; the educator sees **Student joined the course**, **Student joined a live session** and **Question unanswered for 24 hours**. They are on by default and are kept on that device, per account and course.

### The recording (educator)
- After a lecture, paste the recording link (e.g. from Panopto) and type where the session starts in the video (e.g. `4:30`). No sign-in or setup in the app; the recording plays inside the app.
- **Change…** opens the same form filled in with the attached link and start time, to fix one of them; **Cancel** closes it and keeps the recording as it was. **Remove…** takes the recording off (after a confirmation).

## Rules

Text is trimmed (spaces, tabs and line breaks at both ends) before it is checked or saved, except passwords. Lengths count characters, not bytes. The **server** checks every rule; the app only shows the result. Each rule has an id that the code's comments use.

### Accounts (U)
| # | Rule | Error |
|---|---|---|
| U1 | Username: 3–20 characters from `A-Z a-z 0-9 . _ -` | EmptyName, NameTooShort, NameTooLong, NameBadCharacters |
| U2 | Usernames are unique **ignoring case** ("Ana" = "ana"), shown as first typed. **Passwords are case-sensitive.** | NameTaken |
| U3 | Password: 8–64 characters, any characters, never trimmed | EmptyPassword, PasswordTooShort, PasswordTooLong |
| U4 | Passwords are stored only as salted PBKDF2-HMAC-SHA256 hashes, never in plain text, never logged | – |
| U5 | A failed login never says whether the name or the password was wrong | WrongLogin |
| U6 | Email is required: ≤254 characters, one `@`, no spaces, ends in `@scu.edu`, unique ignoring case | EmptyEmail, EmailInvalid, EmailNotSchool, EmailTaken |
| U7 | Changing the password needs the current one | WrongPassword |
| U8 | Deleting the account needs the password and is refused while you are running a live session or still teach a course (delete your courses first, so none is left without an educator). Your presses, questions and answers stay, shown as "Deleted user". | WrongPassword, HostingLiveSession, TeachesCourse |
| U9 | Everything except sign-up and log-in needs a login | NotLoggedIn |

### Courses (C)
| # | Rule | Error |
|---|---|---|
| C1 | Anyone logged in can create a course; the creator is its one educator | – |
| C2 | Course name: 1–60 characters (need not be unique) | EmptyCourseName, CourseNameTooLong |
| C3 | Course code: 6 characters from `A-Z 2-9` without `0 O 1 I`, unique | – |
| C4 | Joining with a code makes you a student (spaces at the ends and lower case are forgiven). Joining twice changes nothing. | NoSuchCourseCode |
| C5 | Someone not in a course can't see it or anything in it; they get the same answer as for something that doesn't exist | NoSuchCourse, NoSuchSession |
| C6 | Only the course's educator changes it, runs its sessions, or deletes it | NotCourseEducator |
| C7 | **Anonymous** (default off) hides each student's name from the other students; the educator still sees every name. **Questions shared** (default on) lets students see each other's questions once a session is published. Changes apply at once to every session. | – |
| C8 | Only the educator sees the course code | – |
| C9 | Every member sees the course's people list (educator first, then students by name) with names, in every course: Anonymous only covers what happens inside sessions (V3) | – |

### Sessions (S)
| # | Rule | Error |
|---|---|---|
| S1 | Only the educator starts a session | NotCourseEducator |
| S2 | Session name: 1–60 characters | EmptySessionName, SessionNameTooLong |
| S3 | At most one live session per course | CourseHasLiveSession |
| S4 | A live session's 6-digit code is shown only to the educator and stops working when it ends | – |
| S5 | A session code works only while that session is live. Typed on a course page, it must be **that** course's live session. | NoSuchSessionCode |
| S6 | Only members of the course open its sessions | NoSuchSession |
| S7 | Only the educator ends a live session; it goes to **in review**. Closing the app never ends a session. | SessionEnded |
| S8 | The educator renames a session at any time | S2 errors |
| S9 | The educator deletes a session (with everything in it) once it has ended; anyone who has it open is moved to the course page | SessionNotEnded |
| S10 | Every time is the **server's** clock, to the second | – |
| S11 | Status only moves live → in review → published. Publish is the educator's, from in review, with or without a recording. No un-publish. | SessionNotEnded, SessionAlreadyPublished |
| S12 | Students can't open a session in review; the list shows it as a placeholder with no counts | SessionNotPublished |
| S13 | **Requires code** (default off) is chosen when the session starts. While such a session is live, a student opens it only by typing its code; the app remembers a typed code until logout. The educator never needs it. | SessionCodeRequired |

### Lost presses and questions (I)
| # | Rule | Error |
|---|---|---|
| I1 | Only students send them, never the educator | NotAStudent |
| I2 | Only while the session is live | SessionEnded |
| I3 | Question: 1–500 characters | EmptyQuestion, QuestionTooLong |
| I4 | A student edits their own question while live | NotYourInput |
| I5 | A student deletes their own press or question while live | NotYourInput |
| I6 | Frozen when the session ends | SessionEnded |
| I7 | After it ends, the educator can remove any question (not while live) | SessionNotEnded |
| I8 | One I'm Lost press per student every 5 seconds | LostTooSoon |
| I9 | Removing a question removes its answers | – |

### Answers (A)
| # | Rule | Error |
|---|---|---|
| A1 | Nobody answers while live. In review: the educator. Published: everyone in the course. | SessionNotEnded |
| A2 | You can only answer a question you can see | NoSuchInput |
| A3 | Answer: 1–1000 characters; only its author edits it | EmptyAnswer, AnswerTooLong, NotYourAnswer |
| A4 | A question can have any number of answers | – |
| A5 | The educator's answers come first, then oldest first | – |
| A7 | An answer is deleted by its author or by the educator | NotYourAnswer |

### Who sees whose name (V)
| # | Rule |
|---|---|
| V1 | While live, a student sees only their own presses and questions |
| V2 | I'm Lost presses never show a name (except your own) |
| V3 | Questions and student answers show names in a named course. In an anonymous course, other students see "Anonymous" while the educator still sees the name; the educator's answers always show the name |
| V4 | A hidden name never leaves the server (it is removed per person before sending) |
| V5 | Only the educator sees who is connected to a live session, with names, in every course |
| V6 | The course's people list always shows names (C9); Anonymous applies only to questions, Lost presses and answers in sessions |

### Recording (R)
| # | Rule | Error |
|---|---|---|
| R1 | Only the educator attaches, replaces or removes it, once the session has ended | NotCourseEducator, SessionNotEnded |
| R2 | Link: 1–2048 characters, no spaces, starts with `https://` or `http://` | RecordingUrlInvalid |
| R3 | "Session starts at" is `m:ss`, `h:mm:ss` or seconds, may be negative, at most 24 h | RecordingOffsetInvalid |
| R4 | A moment opens the video 10 seconds before it, never before 0:00 | – |

### Network (N)
| # | Rule | Error |
|---|---|---|
| N1 | Every message is one JSON object with a `type`; unknown types, missing or wrong fields are refused, never guessed | BadRequest, UnknownRequest |
| N2 | Every request gets exactly one reply | – |
| N3 | If the server is down or doesn't answer within 10 s, the app says so, keeps trying every 2 s, and logs back in by itself when it is back | ServerUnreachable |

## Limits at a glance
| | Min | Max |
|---|---|---|
| Username | 3 | 20 |
| Password | 8 | 64 |
| Email | – | 254 |
| Course / session name | 1 | 60 |
| Question | 1 | 500 |
| Answer | 1 | 1000 |
| Recording link | 1 | 2048 |
| Time between Lost presses | 5 s | – |
| Recording offset | −24 h | +24 h |

## Not in this version (future work)
- Several educators or TAs per course.
- Email confirmation and password reset.
- Changing a username.
- Finding the recording automatically (tried with the Panopto API, removed Dec 1 after usability testing: setup was confusing and needed an API client per school).
- Turning **Requires code** on or off during a live session; checking the code again on each Lost press or question (today it is checked when the session is opened).
- Notification settings that follow the account to other devices.
