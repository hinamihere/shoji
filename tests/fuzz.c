/* Fuzzes the .sj parser and the core behind it: any text sj2c accepts must
 * load, lay out, draw and take input without a sanitizer complaint.
 *
 *     fuzz [-n runs] [-s seed] file.sj...   mutates the files; the input being
 *                                           tried is in fuzz-last.sj
 *     fuzz -r file.sj...                    runs the files as they are
 *     clang -fsanitize=fuzzer,address,undefined -DFUZZ_LIBFUZZER ...
 *                                           the same check under libFuzzer
 */
#define SJ_NO_BACKEND
#define SHOJI_IMPLEMENTATION
#include "../shoji.h"
#define SJ2C_NO_MAIN
#include "../tools/sj2c.c"

#define W 320
#define H 240

static unsigned char mem[256 * 1024];
static uint32_t px[W * H];
static uint32_t clock_ms;
static uint32_t fuzz_time(void *u) { (void)u; return clock_ms += 50; }

static void surface(sj_ctx *ui, int w, int h, int scale)
{
    sj_surface s;
    s.pixels = px; s.stride = w * 4; s.x0 = s.y0 = 0; s.w = (int16_t)w; s.h = (int16_t)h;
    sj_push_resize(ui, (int16_t)w, (int16_t)h, (uint16_t)scale, &s);
}

static int one(const char *text, size_t size)   /* 1: it parsed */
{
    sj_layout_static L;
    sj_target t;
    sj_event ev;
    sj_ctx *ui;
    int k;
    if (size > 1 << 16 || !sj2c_parse("fuzz", text, (long)size)) return 0;
    strings[strings_len] = 0;
    L.version = SJ_FORMAT_VERSION;
    L.n_nodes = (uint16_t)n_nodes;
    L.n_args = (uint16_t)n_args;
    L.nodes = nodes;
    L.args = args;
    L.strings = strings;
    L.strings_size = (uint32_t)strings_len + 1;
    L.styles = n_out ? out_styles : NULL;
    L.n_styles = (uint16_t)n_out;
    ui = sj_init(mem, sizeof mem);
    memset(&t, 0, sizeof t);
    t.time_ms = fuzz_time;
    sj_set_target(ui, &t);
    if (!sj_load_static(ui, &L)) {
        const char *e = sj_error(ui);
        if (strstr(e, "out of memory") || strstr(e, "too many")) return 1;
        fprintf(stderr, "fuzz: sj2c accepted a layout the core rejects: %s\n", e);
        abort();
    }
    surface(ui, W, H, 256);
    sj_frame(ui);
    for (k = 0; k < 4; k++) {
        sj_push_key(ui, SJ_KEY_TAB, 0, 1);
        sj_push_key(ui, k & 1 ? SJ_KEY_DOWN : SJ_KEY_SPACE, 0, 1);
        sj_push_key(ui, SJ_KEY_SPACE, 0, 0);
        sj_push_text(ui, "x\xC3\xA9", 3);
        sj_frame(ui);
    }
    for (k = 0; k < n_nodes; k++) {               /* every widget shown, every dialog open */
        if (nodes[k].id) sj_show(ui, nodes[k].id, 1);
        if (nodes[k].id) sj_enable(ui, nodes[k].id, k & 1);
    }
    sj_frame(ui);
    sj_push_mouse_move(ui, W / 2, H / 2);
    sj_push_mouse_button(ui, W / 2, H / 2, SJ_BUTTON_LEFT, 1, 0);
    sj_push_mouse_move(ui, W / 3, H / 3);
    sj_push_mouse_button(ui, W / 3, H / 3, SJ_BUTTON_LEFT, 0, 0);
    sj_push_wheel(ui, 0, 240);
    sj_push_key(ui, SJ_KEY_ESCAPE, 0, 1);
    sj_push_key(ui, SJ_KEY_ENTER, 0, 1);
    sj_frame(ui);
    surface(ui, W / 2, H / 2, 512);               /* smaller than the layout, at 2x */
    sj_frame(ui);
    while (sj_poll(ui, &ev)) {}
    return 1;
}

#ifdef FUZZ_LIBFUZZER
int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);
int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    sj2c_quiet = 1;
    (void)one((const char *)data, size);
    return 0;
}
#else

static uint32_t rng = 2463534242u;
static uint32_t rnd(uint32_t n) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return n ? rng % n : 0; }

#define MAX_IN (1 << 14)
#define MAX_SEEDS 16

static char *seed[MAX_SEEDS];
static long seed_len[MAX_SEEDS];

/* A few edits: bytes flipped, keywords and tokens dropped in, ranges cut,
   copied or taken from another seed. */
static size_t mutate(char *b, size_t n, int n_seeds)
{
    static const char *const toks[] = { "{", "}", "\"", "\"x\"", "\"\\n\"", "0", "1", "255", "-1", "99999",
        "#f00", "#12345678", ":", " ", "\n", "A", "B", "# c\n", "\xC3", "\xE6\x97\xA5" };
    int edits = 1 + (int)(rnd(8) == 0) * (int)rnd(4), e;   /* mostly one: more inputs still parse */
    for (e = 0; e < edits; e++) {
        size_t at = rnd((uint32_t)n + 1), len = 1 + rnd(16);
        const char *ins = NULL;
        size_t ins_len = 0;
        switch (rnd(6)) {
        case 0: if (n) b[rnd((uint32_t)n)] = (char)rnd(256); continue;
        case 1: ins = keywords[rnd(sizeof keywords / sizeof keywords[0] - 1)]; break;
        case 2: ins = toks[rnd(sizeof toks / sizeof toks[0])]; break;
        case 3:                                   /* cut */
            if (at + len > n) len = n - at;
            memmove(b + at, b + at + len, n - at - len);
            n -= len;
            continue;
        case 4:                                   /* copy from this input */
            if (!n) continue;
            { size_t from = rnd((uint32_t)n); if (from + len > n) len = n - from; ins = b + from; ins_len = len; }
            break;
        default: {                                /* splice from another seed */
            int s = (int)rnd((uint32_t)n_seeds);
            size_t from = rnd((uint32_t)seed_len[s]);
            len = 1 + rnd(64);
            if (from + len > (size_t)seed_len[s]) len = (size_t)seed_len[s] - from;
            ins = seed[s] + from;
            ins_len = len;
        }
        }
        if (!ins_len) ins_len = strlen(ins);
        if (n + ins_len + 1 > MAX_IN) continue;
        {
            char tmp[256];
            if (ins_len > sizeof tmp) ins_len = sizeof tmp;
            memcpy(tmp, ins, ins_len);            /* ins may point into b */
            memmove(b + at + ins_len, b + at, n - at);
            memcpy(b + at, tmp, ins_len);
            n += ins_len;
        }
    }
    return n;
}

int main(int argc, char **argv)
{
    static char buf[MAX_IN];
    long runs = 20000, r;
    int n_seeds = 0, k, ok = 0, replay = 0;
    for (k = 1; k < argc; k++) {
        if (!strcmp(argv[k], "-n") && k + 1 < argc) runs = atol(argv[++k]);
        else if (!strcmp(argv[k], "-s") && k + 1 < argc) rng = (uint32_t)atol(argv[++k]) | 1u;
        else if (!strcmp(argv[k], "-r")) replay = 1;
        else if (n_seeds < MAX_SEEDS && (seed[n_seeds] = read_file(argv[k], &seed_len[n_seeds])) &&
                 seed_len[n_seeds] < MAX_IN / 2)
            n_seeds++;
    }
    if (!n_seeds) { fputs("usage: fuzz [-n runs] [-s seed] [-r] file.sj...\n", stderr); return 2; }
    if (replay) {
        for (k = 0; k < n_seeds; k++) printf("fuzz: %s\n", one(seed[k], (size_t)seed_len[k]) ? "parsed, ran clean" : "did not parse");
        return 0;
    }
    sj2c_quiet = 1;
    for (r = 0; r < runs; r++) {
        int s = (int)rnd((uint32_t)n_seeds);
        size_t n;
        FILE *f;
        memcpy(buf, seed[s], (size_t)seed_len[s]);
        n = mutate(buf, (size_t)seed_len[s], n_seeds);
        if ((f = fopen("fuzz-last.sj", "wb"))) { fwrite(buf, 1, n, f); fclose(f); }
        ok += one(buf, n);
    }
    remove("fuzz-last.sj");
    printf("fuzz: %ld inputs, %d parsed, no failures\n", runs, ok);
    return 0;
}
#endif
