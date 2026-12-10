#!/bin/sh
# Code size of the core (shoji.h, no backend) at -Os: everything, and the
# small profile, a device with buttons and sliders but no text editing,
# lists, tabs, scroll areas or images. The 40 KB budget applies to small.
# Usage: tools/size.sh [cc] [build-dir]
set -e
cc=${1:-cc}
o=${2:-build}
small="-DSJ_NO_TEXTFIELD -DSJ_NO_LIST -DSJ_NO_TABS -DSJ_NO_SCROLL -DSJ_NO_IMAGE -DSJ_NO_DIALOG"
budget=40960
mkdir -p "$o"
measure() {
    printf '#define SHOJI_IMPLEMENTATION\n#define SJ_NO_BACKEND\n#define NDEBUG\n#include "shoji.h"\n' |
        $cc -std=c99 -Os $2 -I. -x c -c -o "$o/size-$1.o" -
    # the first column is text on GNU size and __TEXT on macOS
    size "$o/size-$1.o" | awk 'NR == 2 { print $1 }'
}
full=$(measure full "")
min=$(measure small "$small")
printf 'core, all widgets:   %6d bytes\n' "$full"
printf 'core, small profile: %6d bytes (budget %d)\n' "$min" "$budget"
[ "$min" -le "$budget" ] || { echo "over budget"; exit 1; }
