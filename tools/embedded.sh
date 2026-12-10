#!/bin/sh
# The core is fit for a microcontroller: no floating point, and nothing from
# libc but memory and string basics (no malloc, no stdio). Checks the full core
# and the small profile.
# Usage: tools/embedded.sh [cc] [build-dir]
set -e
cc=${1:-cc}
o=${2:-build}
mkdir -p "$o"
small="-DSJ_NO_TEXTFIELD -DSJ_NO_LIST -DSJ_NO_TABS -DSJ_NO_SCROLL -DSJ_NO_IMAGE -DSJ_NO_DIALOG"
base="-std=c99 -O2 -fno-stack-protector -U_FORTIFY_SOURCE -D_FORTIFY_SOURCE=0"

# gcc refuses float code with -mgeneral-regs-only; clang on x86 ignores that
# flag, but with soft float any float turns into a __*sf*/__*df* call below.
printf 'int f(int x) { return (int)(x * 1.5); }\n' > "$o/emb-probe.c"
if ! $cc -O2 -mgeneral-regs-only -c -o "$o/emb-probe.o" "$o/emb-probe.c" 2>/dev/null; then
    nofloat=-mgeneral-regs-only
elif $cc -O2 -msoft-float -mno-sse -mno-80387 -c -o "$o/emb-probe.o" "$o/emb-probe.c" 2>/dev/null &&
     nm -u "$o/emb-probe.o" | grep -q 'muldf3'; then
    nofloat="-msoft-float -mno-sse -mno-80387"
else
    echo "embedded: $cc cannot check for floating point here; skipped"
    exit 0
fi

check() {
    printf '#define SHOJI_IMPLEMENTATION\n#define SJ_NO_BACKEND\n#define SJ_NO_STDIO\n#define NDEBUG\n#include "shoji.h"\n' |
        $cc $base $nofloat $2 -I. -x c -c -o "$o/emb-$1.o" - ||
        { echo "embedded: $1: the core uses floating point"; exit 1; }
    bad=$(nm -u "$o/emb-$1.o" | awk '{ print $NF }' | sed 's/^_//' |
          grep -vxE '_*(memcpy|memmove|memset|memcmp|strlen|bzero)' || true)
    [ -z "$bad" ] || { echo "embedded: $1: the core needs" $bad; exit 1; }
}
check full ""
check small "$small"
echo "embedded: no floating point, libc only for memory and strings"
