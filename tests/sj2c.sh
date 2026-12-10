#!/bin/sh
# sj2c: errors point at the right place, and the output compiles.
# Usage: tests/sj2c.sh path/to/sj2c
set -u
sj2c=$1
dir=$(mktemp -d)
trap 'rm -rf "$dir"' EXIT
fails=0 checks=0

# expect_error 'source' 'line:col: error: text'
expect_error() {
    checks=$((checks + 1))
    printf '%s\n' "$1" > "$dir/t.sj"
    if "$sj2c" --check "$dir/t.sj" 2> "$dir/err"; then
        echo "sj2c: accepted: $1"; fails=$((fails + 1)); return
    fi
    grep -qF "t.sj:$2" "$dir/err" || {
        echo "sj2c: for: $1"; echo "  expected: $2"; echo "  got:      $(cat "$dir/err")"
        fails=$((fails + 1))
    }
}

expect_error 'window { label }'                       '1:16: error: expected a string, got '"'}'"
expect_error 'window { button "x" }'                  '1:17: error: expected an ID, got string "x"'
expect_error 'window { button B "a" button B "b" }'   '1:30: error: B is used twice'
expect_error 'window { column { label "a" gap 2 } }'  "1:29: error: 'gap' must come before the widgets"
expect_error 'window { label "a" grow 1 grow 2 }'     "1:27: error: 'grow' given twice"
expect_error 'window { slider S min 5 max 5 }'        "1:31: error: the slider's min must be below its max"
expect_error 'window { slider S value 200 }'          "1:29: error: the slider's value must be within min..max"
expect_error 'window { label "a" width 9000 }'        '1:26: error: the width must be 0..8000'
expect_error 'window { padding 1 2 3 }'               '1:24: error: padding takes 1, 2 or 4 numbers'
expect_error 'window { label "\q" }'                  '1:16: error: unknown escape \q'
expect_error 'window { label "a" style fancy }'       '1:26: error: unknown style'
expect_error 'window { radio R "a" }'                 '1:10: error: a radio belongs in radios { }'
expect_error 'window { radios R { label "a" } }'      '1:21: error: radios { } holds only radio'
expect_error 'window { radios R { radio "a" value 1 radio "b" value 1 } }' '1:59: error: two radios in R have the value 1'
expect_error 'window { radios R { radio "a" checked radio "b" checked } }' '1:59: error: more than one radio in R is checked'
expect_error 'window { scroll { label "a" label "b" } }' '1:29: error: a scroll holds one widget'
expect_error 'window { scroll { } }'                  '1:21: error: a scroll needs a widget inside'
expect_error 'window { tabs T { label "a" } }'        '1:19: error: tabs { } holds only tab'
expect_error 'window { textfield T maxlen 0 }'         '1:29: error: maxlen must be 1..65534'
expect_error 'window { textfield T chars 5 chars 6 }'  "1:30: error: 'chars' given twice"
expect_error 'window { label "a" password }'          "1:20: error: 'password' must come before the widgets"
expect_error 'dialog D { }'                           "1:1: error: dialogs come after the window"
expect_error 'window { } dialog { }'                  "1:19: error: expected an ID, got '{'"
expect_error 'window { } modal M { }'                 "1:12: error: a modal is written 'dialog"
expect_error 'window { column { dialog D { } } }'     '1:19: error: expected a widget'
expect_error 'window { } dialog D { } label "a"'      "1:25: error: expected 'dialog', got"
expect_error 'window { list L { label "a" } }'        '1:19: error: expected item or'
expect_error 'window { item "a" }'                    "1:10: error: 'item' belongs in a list or dropdown"
expect_error 'style s { bg #12 } window {}'           '1:14: error: a color is #rgb, #rrggbb or #rrggbbaa'
expect_error 'style s { hover { fg #fff } } window {}' '1:19: error: only bg can change on hover'
expect_error 'style s { bg #fff bg #000 } window {}'  "1:19: error: 'bg' given twice"
expect_error 'style s {} style s {} window {}'        '1:18: error: style s is defined twice'
expect_error 'style s : nope {} window {}'            '1:11: error: unknown base style'
expect_error 'window {} style s {}'                   '1:11: error: styles must come before the window'
expect_error 'style s { font x } window {}'           "1:11: error: 'font' in a style is not supported yet"
expect_error 'window {} window {}'                    '1:11: error: only one window per file'
expect_error 'window { label "a"'                     '2:1: error: missing'
expect_error 'shoji 2 window {}'                      '1:1: error: unknown format version'
expect_error '// only a comment'                      '2:1: error: no window in the file'
expect_error 'style window { fg #fff } window {}'     '1:7: error: only bg applies to the window'
expect_error 'window { repeat 0 { label "a" } }'     '1:17: error: the repeat count must be'
expect_error 'window { repeat 2 { } }'                '1:21: error: a repeat needs widgets inside'
expect_error 'window { label T0 "a" repeat 2 { label T "b" } }' '1:40: error: T0 is used twice'
expect_error 'window { theme blue }'                  "1:16: error: expected light or dark, got 'blue'"

# a style nothing uses is a warning
checks=$((checks + 1))
printf 'style a {} style b : a {} style button {} window { label "x" style b }\n' > "$dir/w.sj"
if "$sj2c" --check "$dir/w.sj" 2> "$dir/err"; then
    [ "$(cat "$dir/err")" = "$dir/w.sj:1:33: warning: style button is never used" ] ||
        { echo "sj2c: warnings: $(cat "$dir/err")"; fails=$((fails + 1)); }
else
    echo "sj2c: a warning failed the build"; fails=$((fails + 1))
fi

# every supported feature, compiled as C
checks=$((checks + 1))
cat > "$dir/all.sj" <<'SJ'
shoji 1
// comment
style button { radius 2 inset 4 10 }
style warn : danger { bg #c33 fg #ffffffee border #000 2 hover { bg #d44 } pressed { bg #a22 } }
style big : warn { fontsize 20 accent #0af }
style primary { radius 9 }
style window { bg #101014 }
window "All \u{2014} \"features\"" {
    size 320 fill  noresize  theme dark  padding 4 8  gap 2  align between stretch
    row ROW_1 grow 2 {
        padding 1 2 3 4
        label "x" min 10 20 max 0 40 self center hidden
        button B_1 "OK" style primary default width fill
        button B_2 "No" cancel disabled notab
    }
    column { label LBL "\t\\" }
    slider S_1 min -10 max 10 step 2 value 4 width 100
    textfield T_1 placeholder "type"
    textfield T_2 password maxlen 8 chars 12
    checkbox C_1 "c" checked
    spacer grow 3
    separator
    radios R_1 horizontal { radio "a" radio R_B "b" value 7 checked }
    scroll SC both { column { label "in" } }
    list L_1 rows 3 placeholder "none" { item "one" item "two" }
    list L_2
    dropdown D_1 style big { item "x" item "y" }
    tabs TB grow 1 { tab "One" { label "1" } tab "Two" TAB_2 { padding 4 label "2" } }
    image IMG size 32 32
    button B_3 "Warn" style warn
    repeat 2 { row { repeat 3 { image TILE size 8 8 } } }
}
SJ
if "$sj2c" -o "$dir/all.sj.h" "$dir/all.sj" 2> "$dir/err" && [ ! -s "$dir/err" ] &&
   printf '#include "shoji.h"\n#include "all.sj.h"\nconst void *p = &all_layout;\nconst int t[TILE_COUNT] = TILE_IDS;\nconst int last = TILE5;\n' > "$dir/use.c" &&
   ${CC:-cc} -std=c99 -pedantic -Wall -Werror -I. -I"$dir" -fsyntax-only "$dir/use.c"; then
    grep -qF '{-10, 10, 2, 4}' "$dir/all.sj.h" 2>/dev/null || grep -qF '10, 20, 0, 40, -10, 10, 2, 4' "$dir/all.sj.h" ||
        { echo "sj2c: unexpected args in all.sj.h"; fails=$((fails + 1)); }
    grep -qF 'all_styles, ' "$dir/all.sj.h" ||
        { echo "sj2c: no styles in all.sj.h"; fails=$((fails + 1)); }
    grep -qF 'SJ_F_DARK' "$dir/all.sj.h" ||
        { echo "sj2c: no SJ_F_DARK in all.sj.h"; fails=$((fails + 1)); }
else
    echo "sj2c: all.sj did not compile"; fails=$((fails + 1))
fi

echo "sj2c: $checks checks, $fails failed"
[ "$fails" -eq 0 ]
