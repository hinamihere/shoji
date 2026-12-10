#!/bin/sh
# Builds shoji.h from src/shoji.h.in by inlining its #include "file" lines.
# Usage: tools/amalgamate.sh [src-dir] > shoji.h
set -e
src=${1:-src}
awk -v src="$src" '
/^#include "[a-z_]+\.[ch]"$/ {
    f = $2; gsub(/"/, "", f)
    print "/* ---- src/" f " ---- */"
    path = src "/" f
    while ((getline line < path) > 0) print line
    close(path)
    next
}
{ print }
' "$src/shoji.h.in"
