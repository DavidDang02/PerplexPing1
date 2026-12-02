# Demo data

A ready-made class for trying PerplexPing, or grading it, with nothing to
set up by hand: one educator, three students and a lecture that already
happened, so every page has something on it. Everything below works from a
fresh clone.

## What's in it

All names are made up. Every account has the password **`Demo2026!`**.

| Username | Role | Use it for |
|---|---|---|
| `prof.rivera` | Educator of the course | Starting, ending, reviewing and publishing sessions; answering questions |
| `maya.chen` | Student | Joining a live session, pressing I'm Lost, asking questions |
| `jordan.patel` | Student | A second student |
| `sam.okafor` | Student | A third student |

- **Course:** "CSCI 187: Software Design", course code `K7RM4Q`. All three
  students are already in it.
- **Past session:** "Database Design", a 65-minute lecture on Oct 26, 2026
  (2:15 pm), already published: 13 I'm Lost presses with a spike at minutes
  37–38 (the cardinality slide), 5 questions and 1 answer from the educator
  (on why the foreign key goes on the "many" side).
- **Recording:** the lecture's Panopto video is attached, starting with the
  session, so clicking a bar or a question plays that moment. Playing it
  needs a Santa Clara Panopto sign-in in the player the first time.
- A new live session can be started from the course page at any time.

The seed script needs only `python3` (no packages). macOS and Linux have it;
on Windows install it from python.org.

## 1. Install and build

**macOS**
```
xcode-select --install          # the C++ compiler (skip if already installed)
brew install qt cmake           # Homebrew: https://brew.sh
git clone https://github.com/DavidDang02/PerplexPing1
cd PerplexPing1
cmake -B build -DCMAKE_PREFIX_PATH="$(brew --prefix qt)"
cmake --build build
```

**Linux (Ubuntu)**
```
sudo apt install qt6-base-dev qt6-websockets-dev libqt6sql6-sqlite cmake g++ python3
git clone https://github.com/DavidDang02/PerplexPing1
cd PerplexPing1
cmake -B build && cmake --build build
```

**Windows:** install Qt and build as in the README (Qt Creator, or the Qt 6
MinGW prompt). The commands below then use `build\perplexping_server.exe`,
`build\app.exe` and `python` instead of `python3`.

## 2. Pick a setup

### A. Everything on one computer

```
python3 scripts/seed_demo.py build/demo.db
./build/perplexping_server --db build/demo.db &
./build/app &          # window 1: log in as prof.rivera (educator)
./build/app &          # window 2: log in as maya.chen (student)
```

`seed_demo.py` writes the demo class into a new file and prints the logins.
If the file already exists it stops, so nothing is overwritten by mistake;
add `--force` to replace it with a clean copy (everything in it is lost).
Each `./build/app &` opens one more window, which logs in on its own, so one
computer can be the educator and a student side by side.

Or the one-command version for a demo you want to reset often:
`scripts/demo_reset.sh` stops this folder's server, writes a fresh
`build/perplexping.db` and starts the server on port 8081
(`PORT=8082 scripts/demo_reset.sh` for another port).

### B. The server on another computer

On the computer that runs the server (it holds the database):
```
python3 scripts/seed_demo.py build/demo.db
./build/perplexping_server --host 0.0.0.0 --port 8081 --db build/demo.db
```
`--host 0.0.0.0` lets other computers connect (the default only accepts
this one). The one-command version: `HOST=0.0.0.0 scripts/demo_reset.sh`. On a Mac, allow the incoming connection if asked.

On each computer that runs the app, use the server computer's address:
```
./build/app --host 100.101.102.103 --port 8081
```
The address can be the server's Tailscale IP (`100.x.y.z`, shown by
`tailscale ip -4` on that computer), or its address on the same Wi-Fi.
Both computers must be on the same Tailscale network (or Wi-Fi). If the app
says **Can't reach the server**, check the address, and that the server is
running and was started with `--host 0.0.0.0`.

## 3. A tour that touches every part

1. **Before class.** Student: open the course: "No lecture is live right
   now." Educator: open the course: its course code and the past session.
2. **During class.** Educator: start a session. Student: join it, press
   **I'm Lost**, ask a question. Educator: watch the live timeline and the
   "Students here now" list, then **End Session**.
3. **After class.** Educator: review the session, answer the question,
   **Publish to Students**. Student: open the published session, read the
   answer, point at a timeline bar.

To start over, stop the server and run `python3 scripts/seed_demo.py
build/demo.db --force` (or `scripts/demo_reset.sh`).
