# GNU make 3.81 or later.
CC     ?= cc
O      ?= build
WARN    = -std=c99 -pedantic -Wall -Wextra -Werror -Wshadow -Wstrict-prototypes \
          -Wmissing-prototypes -Wcast-align -Wvla -Wundef -Wconversion -Wsign-conversion \
          -Wdouble-promotion -Wwrite-strings
CFLAGS ?= -O2 -g
SAN     = -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer

SRC   = src/shoji.h.in $(wildcard src/*.c src/*.h)
TESTS = $(O)/unit $(O)/golden

all: shoji.h $(TESTS) $(O)/sj2c

shoji.h: $(SRC) tools/amalgamate.sh
	tools/amalgamate.sh src > $@

$(O)/sj2c: tools/sj2c.c shoji.h
	@mkdir -p $(O)
	$(CC) $(WARN) $(CFLAGS) $(CFLAGS_EXTRA) -I. -o $@ tools/sj2c.c

$(O)/%.sj.h: examples/%.sj $(O)/sj2c
	$(O)/sj2c -o $@ $<

# Tests do not use -Wconversion: it targets the library, not test code.
$(O)/%: tests/%.c tests/test.h shoji.h $(O)/settings.sj.h $(O)/gallery.sj.h
	@mkdir -p $(O) build/images
	$(CC) $(filter-out -Wconversion -Wsign-conversion,$(WARN)) $(CFLAGS) $(CFLAGS_EXTRA) -I$(O) -o $@ $<

# The library itself, with every warning, as a user would compile it.
$(O)/lib.o: shoji.h
	@mkdir -p $(O)
	printf '#define SHOJI_IMPLEMENTATION\n#define SJ_NO_BACKEND\n#include "shoji.h"\n' | \
		$(CC) $(WARN) $(CFLAGS) $(CFLAGS_EXTRA) -I. -x c -c -o $@ -

# With every widget switched off: the SJ_NO_ switches keep compiling.
$(O)/lib-min.o: shoji.h
	@mkdir -p $(O)
	printf '#define SHOJI_IMPLEMENTATION\n#define SJ_NO_BACKEND\n#include "shoji.h"\n' | \
		$(CC) $(WARN) $(CFLAGS) $(CFLAGS_EXTRA) -DSJ_NO_TEXTFIELD -DSJ_NO_SLIDER -DSJ_NO_RADIO \
		-DSJ_NO_SCROLL -DSJ_NO_LIST -DSJ_NO_TABS -DSJ_NO_IMAGE -DSJ_NO_DIALOG -I. -x c -c -o $@ -

check: $(O)/lib.o $(O)/lib-min.o $(TESTS) $(O)/sj2c
	$(O)/unit
	$(O)/golden
	tests/sj2c.sh $(O)/sj2c
	tools/embedded.sh "$(CC)" $(O)

# BENCH_FONT: a .ttf to time TrueType text instead of the bitmap font
bench: tests/bench.c shoji.h backends/shoji_tt.h $(O)/settings.sj.h $(O)/gallery.sj.h
	@mkdir -p $(O)
	$(CC) $(WARN) -O2 -I. -I$(O) -o $(O)/bench tests/bench.c -lm
	$(O)/bench $(BENCH_FONT)

# Linux: input to pixels through an X server, on a virtual one (Xvfb)
bench-x11: tests/bench_x11.c shoji.h backends/shoji_x11.h $(O)/settings.sj.h
	@mkdir -p $(O)
	$(CC) $(WARN) -O2 -I. -Ibackends -I$(O) -o $(O)/bench_x11 tests/bench_x11.c $(GUILIBS) -lXtst
	tests/xvfb.sh $(O)/bench_x11
	SJ_X11_NO_SHM=1 tests/xvfb.sh $(O)/bench_x11

# FUZZ_RUNS mutated inputs under the sanitizers
FUZZ_RUNS = 20000
fuzz: shoji.h tools/sj2c.c tests/fuzz.c
	@mkdir -p build/san
	$(CC) $(WARN) -O1 -g $(SAN) -I. -o build/san/fuzz tests/fuzz.c
	cd build/san && ./fuzz -n $(FUZZ_RUNS) ../../examples/*.sj

idle: $(O)/settings
	tests/idle.sh $(O)/settings

sanitize:
	$(MAKE) O=build/san CFLAGS="-O1 -g $(SAN)" check

golden-update: $(O)/golden
	@mkdir -p build/images
	$(O)/golden -u -w build/images

dist-check:
	tools/amalgamate.sh src | cmp -s - shoji.h || { echo "shoji.h is stale: run make"; exit 1; }

ifeq ($(shell uname),Darwin)
GUILIBS = -framework Cocoa -framework CoreText
GUIDEPS = backends/shoji_cocoa.h
else
GUILIBS = -lX11 -lXext -lfontconfig -lm
GUIDEPS = backends/shoji_x11.h
endif

examples: $(O)/settings $(O)/gallery $(O)/sjview

$(O)/sjview: tools/sjview.c tools/sj2c.c shoji.h $(GUIDEPS) backends/shoji_tt.h
	@mkdir -p $(O)
	$(CC) $(WARN) -D_POSIX_C_SOURCE=200809L $(CFLAGS) $(CFLAGS_EXTRA) -I. -Ibackends -o $@ tools/sjview.c $(GUILIBS) -lpthread

$(O)/settings: examples/settings.c shoji.h $(GUIDEPS) backends/shoji_tt.h $(O)/settings.sj.h
	@mkdir -p $(O)
	$(CC) $(WARN) -D_POSIX_C_SOURCE=200809L $(CFLAGS) $(CFLAGS_EXTRA) -I. -Ibackends -I$(O) -o $@ examples/settings.c $(GUILIBS)

$(O)/gallery: examples/gallery.c shoji.h $(GUIDEPS) backends/shoji_tt.h $(O)/gallery.sj.h
	@mkdir -p $(O)
	$(CC) $(WARN) -D_POSIX_C_SOURCE=200809L $(CFLAGS) $(CFLAGS_EXTRA) -I. -Ibackends -I$(O) -o $@ examples/gallery.c $(GUILIBS)

size: shoji.h
	tools/size.sh "$(CC)" $(O)

clean:
	rm -rf build

.PHONY: all check idle fuzz bench bench-x11 sanitize golden-update dist-check size clean examples
