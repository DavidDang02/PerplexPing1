#!/usr/bin/env python3
"""Fills a PerplexPing database with the demo class (docs/DEMO_DATA.md).

    python3 scripts/seed_demo.py build/perplexping.db           # a new file
    python3 scripts/seed_demo.py build/perplexping.db --force   # replace an existing one

Needs only python3 (no packages). The server must not be running on that
file. The new file gets the schema from server/schema.sql (what the server
itself runs on a new file). An existing file is never touched without
--force, and then it is deleted and written again.

Every account's password is Demo2026! (hashed the server's way: PBKDF2-SHA256,
random 16-byte salt, 100000 iterations). All names are made up.
"""
import argparse, hashlib, os, sqlite3, sys
from datetime import datetime, timedelta, timezone

REPO = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PASSWORD = b"Demo2026!"
ITER = 100000

def iso(t): return t.strftime("%Y-%m-%dT%H:%M:%SZ")

def user(c, name, created):
    salt = os.urandom(16).hex()
    h = hashlib.pbkdf2_hmac("sha256", PASSWORD, bytes.fromhex(salt), ITER, 32).hex()
    c.execute("INSERT INTO Users(user_name,user_email,password_hash,password_salt,password_iterations,created_time) VALUES(?,?,?,?,?,?)",
              (name, name.replace(".", "") + "@scu.edu", h, salt, ITER, iso(created)))
    return c.lastrowid

ap = argparse.ArgumentParser(description="Seed the PerplexPing demo class.")
ap.add_argument("db", help="the server's database file, e.g. build/perplexping.db")
ap.add_argument("--force", action="store_true",
                help="replace the file if it exists (everything in it is lost)")
args = ap.parse_args()
if os.path.exists(args.db):
    if not args.force:
        sys.exit(args.db + " already exists. Add --force to replace it (everything in it is lost).")
    for suffix in ("", "-wal", "-shm"):
        if os.path.exists(args.db + suffix):
            os.remove(args.db + suffix)
folder = os.path.dirname(os.path.abspath(args.db))
os.makedirs(folder, exist_ok=True)

con = sqlite3.connect(args.db); c = con.cursor()
with open(os.path.join(REPO, "server", "schema.sql")) as f:
    con.executescript(f.read())
con.execute("PRAGMA foreign_keys=ON")

U = lambda d: datetime(2026, 9, d, 17, 0, tzinfo=timezone.utc)
prof = user(c, "prof.rivera", U(20))
studs = [user(c, n, U(22 + i)) for i, n in enumerate(["maya.chen", "jordan.patel", "sam.okafor"])]
c.execute("INSERT INTO Courses(course_name,course_join_code,is_anonymous,questions_shared,educator_id,created_time) VALUES(?,?,0,1,?,?)",
          ("CSCI 187: Software Design", "K7RM4Q", prof, iso(U(20) + timedelta(minutes=10))))
course = c.lastrowid
for i, s in enumerate(studs):
    c.execute("INSERT INTO CourseMembers VALUES(?,?,?)", (course, s, iso(U(22 + i) + timedelta(minutes=5))))

# The lecture: Oct 26, 2026, 2:15 pm PDT, 64 min 50 s, published. Its
# Panopto recording starts with the lecture (offset 0), so a bar at 38:00
# plays 38:00 of the video.
RECORDING = ("https://santaclarauniversity.hosted.panopto.com/Panopto/Pages/Viewer.aspx"
             "?id=a73b4e9a-c0a3-440d-b809-b4c70165a4b7")
c.execute("""INSERT INTO Sessions(course_id,host_id,session_name,join_code,status,start_date,end_date,published_at,
                                  recording_url,recording_offset,recording_source,requires_code)
             VALUES(?,?,?,?,'published',?,?,?,?,0,'manual',0)""",
          (course, prof, "Database Design", "482915", "2026-10-26T21:15:00Z", "2026-10-26T22:19:50Z",
           "2026-10-26T23:30:00Z", RECORDING))
sess = c.lastrowid
# Who (0-2 = the students above) pressed I'm Lost when. The spike is at
# minutes 37-38 (the cardinality slide).
LOST = [(0, "21:19:30"), (1, "21:25:40"), (2, "21:36:40"), (0, "21:36:50"), (1, "21:52:20"),
        (2, "21:52:40"), (0, "21:52:55"), (1, "21:53:05"), (2, "21:53:15"), (0, "21:53:25"),
        (1, "21:53:40"), (2, "22:01:00"), (0, "22:03:30")]
for s, t in LOST:
    c.execute("INSERT INTO SessionLostPings(session_id,user_id,ping_time) VALUES(?,?,?)",
              (sess, studs[s], "2026-10-26T" + t + "Z"))
Q = [(0, "21:26:15", "What's the difference between an entity and an attribute?"),
     (2, "21:28:50", "Why do we link tables with an ID instead of the class name?"),
     (1, "21:36:55", "Does milk type belong in the Coffee table or the Order table?"),
     (1, "21:53:35", "Why does the foreign key go on the 'many' side of a one-to-many relationship?"),
     (0, "22:00:50", "When does a many-to-many relationship need its own table?")]
for s, t, text in Q:
    c.execute("INSERT INTO SessionQuestions(session_id,user_id,question_time,question_text) VALUES(?,?,?,?)",
              (sess, studs[s], "2026-10-26T" + t + "Z", text))
    if text.startswith("Why does the foreign key"):
        c.execute("INSERT INTO Answers(question_id,user_id,answer_text,answer_time) VALUES(?,?,?,?)",
                  (c.lastrowid, prof, "Each row on the 'many' side points to exactly one row on the 'one' side, "
                   "so the key fits in a single column there. Putting it on the 'one' side would need a list of keys.",
                   "2026-10-26T22:45:00Z"))
con.commit()
con.close()
print("Demo data written to " + args.db)
print("Course: CSCI 187: Software Design (course code K7RM4Q), one published session.")
print("Logins (password Demo2026! for all):")
print("  prof.rivera   educator")
print("  maya.chen     student")
print("  jordan.patel  student")
print("  sam.okafor    student")
