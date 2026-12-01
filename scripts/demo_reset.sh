#!/bin/sh
# Puts the demo class back in one command: stops this repo's server, writes
# a fresh demo database, starts the server again (docs/DEMO_DATA.md).
#
#   scripts/demo_reset.sh                 # build/perplexping.db, port 8081
#   PORT=9000 scripts/demo_reset.sh
#   HOST=0.0.0.0 scripts/demo_reset.sh   # let other computers connect (e.g. over Tailscale)
#
# Run it from anywhere; it works on the repo it lives in. Build first
# (cmake -B build && cmake --build build). Everything in the database is
# replaced, so don't run it on a class you are using for real.
set -e
REPO="$(cd "$(dirname "$0")/.." && pwd)"
PORT="${PORT:-8081}"
HOST="${HOST:-localhost}"
DB="$REPO/build/perplexping.db"
SERVER="$REPO/build/perplexping_server"

if [ ! -x "$SERVER" ]; then
  echo "No $SERVER yet. Build first: cmake -B build && cmake --build build" >&2
  exit 1
fi

# Stop only this repo's server, so its database file is free.
pkill -f "^$SERVER" 2>/dev/null || true
sleep 1

python3 "$REPO/scripts/seed_demo.py" "$DB" --force

nohup "$SERVER" --host "$HOST" --port "$PORT" --db "$DB" > "$REPO/build/server.log" 2>&1 &
sleep 2
cat "$REPO/build/server.log"
echo "Demo server running on $HOST port $PORT. Log in with the accounts in docs/DEMO_DATA.md."
