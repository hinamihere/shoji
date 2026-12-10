#!/bin/sh
# Runs a program on its own virtual X server. Usage: tests/xvfb.sh program [args]
set -u
command -v Xvfb >/dev/null || { echo "xvfb: no Xvfb; skipped"; exit 0; }
Xvfb :88 -screen 0 2048x1536x24 >/dev/null 2>&1 &
xvfb=$!
trap 'kill $xvfb 2>/dev/null' EXIT
sleep 1
DISPLAY=:88 "$@"
