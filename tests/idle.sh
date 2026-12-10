#!/bin/sh
# An idle window costs nothing: after startup, the settings example makes no
# system calls at all. Needs Linux, Xvfb and strace; skipped otherwise.
# Usage: tests/idle.sh path/to/settings
set -u
app=$1
command -v Xvfb >/dev/null && command -v strace >/dev/null || { echo "idle: no Xvfb or strace; skipped"; exit 0; }
dir=$(mktemp -d)
Xvfb :87 -screen 0 800x600x24 >/dev/null 2>&1 &
xvfb=$!
trap 'kill $xvfb 2>/dev/null; rm -rf "$dir"' EXIT
sleep 1
DISPLAY=:87 strace -f -ttt -o "$dir/trace" "$app" >/dev/null 2>&1 &
pid=$!
sleep 5
pkill -P $pid 2>/dev/null                    # the app: strace then exits by itself
wait $pid 2>/dev/null
# calls between 2 s and 4 s after the first one: the window is up and nothing happens
n=$(awk 'NR == 1 { t0 = $2 } $2 > t0 + 2 && $2 < t0 + 4 { n++ } END { print n + 0 }' "$dir/trace")
if [ "$n" -ne 0 ]; then
    echo "idle: $n system calls while idle:"
    awk 'NR == 1 { t0 = $2 } $2 > t0 + 2 && $2 < t0 + 4' "$dir/trace" | head -5
    exit 1
fi
echo "idle: 0 system calls in 2 s"
