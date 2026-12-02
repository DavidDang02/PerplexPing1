# Requirements

PerplexPing lets students tell their instructor, during a lecture, when they're lost, without raising a hand. Afterwards the instructor sees **where** the lecture lost people on a timeline, answers the questions, and lines the timeline up with the lecture recording on Panopto, so a click on a spike plays that moment of the video.

There are no "teacher accounts". Whoever creates a course is that course's **educator**; everyone who joins it is a **student** of it. The same account can teach one course and take another.

## User requirements

Written as "The user should be able to …", one per line, grouped by what the user is trying to do. "Educator" and "student" are roles in a course, not account types. The rules further down give the exact limits and checks for each one, by id.

### Manage an account
- The user should be able to create an account with a username, password and SCU email.
- The user should be able to log in and log out.
- The user should be able to stay logged in on two computers at once, with both kept in sync.
- The user should be able to change their password (by giving the current one).
- The user should be able to change their email.
- The user should be able to delete their account (by giving the password), which logs out every other device signed in as them.

### Set up a course
- The user should be able to create a course and become its educator; the course gets a 6-character course code.
- The user should be able to join a course by typing its course code and become a student of it.
- The user should be able to see every course they teach or take in **My Courses**.
- The user should be able to see where they are (My Courses › course › session) and go back to any earlier step.
- The user should be able to see everyone in a course and their role, the educator first.
- The educator should be able to see and copy the course code.
- The educator should be able to rename the course.
- The educator should be able to make the course **Anonymous** (classmates don't see who asked what).
- The educator should be able to choose whether questions are **shared** with the whole class once published.
- The educator should be able to delete the course, after confirming.

### Run a live session
- The educator should be able to start a session, which gets a 6-digit session code to put on the board.
- The educator should be able to require the session code to join, so only students in the room can get in.
- The student should be able to join the live session from the course page (typing the session code if it is required).
- The student should be able to press **I'm Lost** at any moment.
- The student should be able to ask a question at any moment.
- The student should be able to see, edit and delete their own presses and questions while the session is live, and no one else's.
- The educator should be able to see and copy the session code during the session.
- The educator should be able to see live who is connected, how many Lost presses and questions there are, and the timeline filling in.
- The educator should be able to see how long the session has been running and when it started.
- The educator should be able to end the session, after confirming; students' input is then frozen and each student is told the session ended, with a **Return to course** button.

### Review and publish a session
- The educator should be able to review an ended session before students can see it.
- The educator should be able to see the timeline of Lost presses and questions per minute, with the most confusing minute marked.
- The educator should be able to answer, and remove, students' questions.
- The educator should be able to attach the lecture recording by pasting its link (e.g. Panopto) and the time the session starts in the video (e.g. `4:30`).
- The educator should be able to change or remove the attached recording (removing asks first).
- The educator should be able to rename or delete the session.
- The educator should be able to publish the session to the class.
- The user should be able to see a published session's timeline, questions (all of them if the course shares questions, otherwise only their own) and answers.
- The user should be able to pick which question to answer (or which of their answers to edit or delete), and let go of it by clicking elsewhere or pressing Esc.
- The user should be able to add answers, and edit and delete their own answers.
- The user should be able to click a moment on the timeline, or a question, to play the recording from just before that moment.
- The user should be able to see which questions were asked in a minute by clicking its bar, and which bar a question belongs to by clicking the question.
- The user should be able to tell Lost presses from questions on every timeline by its legend (red for Lost, blue for questions).
- The user should be able to search the course's sessions by name.
- The user should be able to search a session's questions and answers, and show only unanswered questions.

### Stay notified
- The student should be able to get a notification when a session goes live, when a session is published, and when their question is answered.
- The educator should be able to get a notification when a student joins the course, when a student joins the live session, and when a question has gone unanswered for 24 hours.
- The user should be able to open the related course or session from a notification.
- The user should be able to turn each kind of notification on or off, per course (kept on that device; on by default).
- The educator should be told about each unanswered question only once per device. The check runs at login and while logged in, and covers questions that reached 24 hours within the last 7 days; a question that reached 24 hours while that kind was turned off counts as already announced.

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
