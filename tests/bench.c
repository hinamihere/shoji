/* How snappy is it: time from an input to finished pixels in the framebuffer,
 * offscreen, for the actions a user notices. Presenting to the screen is not
 * included.
 *
 *     bench [font.ttf]     the built-in bitmap font, or this TrueType font
 */
#define _POSIX_C_SOURCE 200809L
#define SJ_NO_BACKEND
#define SHOJI_IMPLEMENTATION
#include "../shoji.h"
#define SHOJI_TT_IMPLEMENTATION
#include "../backends/shoji_tt.h"
#include "settings.sj.h"
#include "gallery.sj.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define MAX_W 1600
#define MAX_H 1200
#define REPS 300
#define ROWS 800                              /* the stress layout: 4003 widgets */

static uint32_t px[MAX_W * MAX_H];
static unsigned char mem[4 << 20];
static sj_ctx *ui;
static int lw, lh, scale = 256;               /* logical size, scale256 */
static int use_tt;
static uint32_t clock_ms;

static uint32_t bench_time(void *u) { (void)u; return clock_ms += 16; }

static double now_us(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec * 1e6 + (double)t.tv_nsec / 1e3;
}

static void resize(int w, int h)              /* logical px */
{
    sj_surface s;
    int pw = w * scale / 256, ph = h * scale / 256;
    s.pixels = px; s.stride = pw * 4; s.x0 = s.y0 = 0; s.w = (int16_t)pw; s.h = (int16_t)ph;
    sj_push_resize(ui, (int16_t)pw, (int16_t)ph, (uint16_t)scale, &s);
}

static void open_ui(const sj_layout_static *L)
{
    sj_target t;
    ui = sj_init(mem, sizeof mem);
    memset(&t, 0, sizeof t);
    t.time_ms = bench_time;
    sj_set_target(ui, &t);
    if (use_tt) sj_tt_use(ui);
    sj_load_static(ui, L);
}

static void drain(void) { sj_event ev; while (sj_poll(ui, &ev)) {} }

static void center(int id, int16_t *x, int16_t *y)
{
    sj_rect r = sj_get_rect(ui, id);
    *x = (int16_t)(r.x + r.w / 2);
    *y = (int16_t)(r.y + r.h / 2);
}

static int cmp(const void *a, const void *b)
{
    double x = *(const double *)a, y = *(const double *)b;
    return x < y ? -1 : x > y;
}

static void op_startup(int k);

/* Runs op reps times; each call is one input and the frame after it. */
static void measure(const char *name, void (*op)(int k), int reps)
{
    static double v[REPS];
    sj_stats a, b;
    int k;
    sj_stats_get(ui, &a);
    for (k = 0; k < reps; k++) {
        double t0 = now_us();
        op(k);
        v[k] = now_us() - t0;
        drain();
    }
    sj_stats_get(ui, &b);
    qsort(v, (size_t)reps, sizeof v[0], cmp);
    printf("  %-34s %9.1f %9.1f %9lu\n", name, v[reps / 2], v[reps - 1],
           op == op_startup ? 0ul : (b.pixels - a.pixels) / (unsigned long)reps);
}

/* ---- actions ---------------------------------------------------------------- */

static const sj_layout_static *startup_layout;
static void op_startup(int k)
{
    (void)k;
    open_ui(startup_layout);
    resize(lw, lh);
    sj_frame(ui);
}

static int16_t ax, ay, bx, by;                /* two points to move between */
static void op_hover(int k)
{
    sj_push_mouse_move(ui, k & 1 ? ax : bx, k & 1 ? ay : by);
    sj_frame(ui);
}

static void op_click(int k)
{
    (void)k;
    sj_push_mouse_move(ui, ax, ay);
    sj_push_mouse_button(ui, ax, ay, SJ_BUTTON_LEFT, 1, 0);
    sj_push_mouse_button(ui, ax, ay, SJ_BUTTON_LEFT, 0, 0);
    clock_ms += 1000;                         /* no double clicks */
    sj_frame(ui);
}

static void op_drag(int k)
{
    sj_push_mouse_move(ui, (int16_t)(ax + (k % 40) * 4), ay);
    sj_frame(ui);
}

static void op_type(int k)
{
    if (k % 50 == 49) sj_push_key(ui, SJ_KEY_BACKSPACE, SJ_MOD_CTRL | SJ_MOD_WORD, 1);
    else sj_push_text(ui, k % 7 ? "a" : " ", 1);
    sj_frame(ui);
}

static void op_key(int k)
{
    sj_push_key(ui, k & 1 ? SJ_KEY_LEFT : SJ_KEY_RIGHT, 0, 1);
    sj_frame(ui);
}

static void op_wheel(int k)
{
    sj_push_mouse_move(ui, ax, ay);
    sj_push_wheel(ui, 0, (k / 20) & 1 ? -120 : 120);
    sj_frame(ui);
}

static void op_resize(int k)
{
    resize(lw - (k % 20) * 3, lh - (k % 20) * 2);
    sj_frame(ui);
}

static void op_dialog(int k)
{
    sj_show(ui, CONFIRM, !(k & 1));
    sj_frame(ui);
}

/* ---- stress layout: ROWS rows of label, text field, checkbox, slider in a scroll area ---- */

static sj_node_desc big_nodes[3 + ROWS * 5];
static int32_t big_args[3];
static const sj_layout_static *big_layout(void)
{
    static sj_layout_static L;
    int n = 0, r;
    sj_node_desc d;
    memset(&d, 0, sizeof d);
    d.text = 0xFFFF; d.w = d.h = SJ_AUTO;
    big_args[0] = 0; big_args[1] = 100; big_args[2] = 1;
    big_nodes[n] = d; big_nodes[n].kind = SJ_K_WINDOW; big_nodes[n].parent = 0xFFFF;
    big_nodes[n].w = 800; big_nodes[n].h = 600; n++;
    big_nodes[n] = d; big_nodes[n].kind = SJ_K_SCROLL; big_nodes[n].flags = SJ_F_SCROLL_Y;
    big_nodes[n].grow = 1; big_nodes[n].id = 1; n++;
    big_nodes[n] = d; big_nodes[n].kind = SJ_K_COLUMN; big_nodes[n].parent = 1; big_nodes[n].gap = 4;
    memset(big_nodes[n].pad, 8, 4); n++;
    for (r = 0; r < ROWS; r++) {
        int row = n;
        big_nodes[n] = d; big_nodes[n].kind = SJ_K_ROW; big_nodes[n].parent = 2; big_nodes[n].gap = 8; n++;
        big_nodes[n] = d; big_nodes[n].kind = SJ_K_LABEL; big_nodes[n].parent = (uint16_t)row;
        big_nodes[n].text = 0; big_nodes[n].end = (uint16_t)(n + 1); n++;
        big_nodes[n] = d; big_nodes[n].kind = SJ_K_TEXTFIELD; big_nodes[n].parent = (uint16_t)row;
        big_nodes[n].id = 1000 + r; big_nodes[n].grow = 1; big_nodes[n].end = (uint16_t)(n + 1); n++;
        big_nodes[n] = d; big_nodes[n].kind = SJ_K_CHECKBOX; big_nodes[n].parent = (uint16_t)row;
        big_nodes[n].text = 6; big_nodes[n].id = 3000 + r; big_nodes[n].end = (uint16_t)(n + 1); n++;
        big_nodes[n] = d; big_nodes[n].kind = SJ_K_SLIDER; big_nodes[n].parent = (uint16_t)row;
        big_nodes[n].nargs = 3; big_nodes[n].end = (uint16_t)(n + 1); n++;
        big_nodes[row].end = (uint16_t)n;
    }
    big_nodes[0].end = big_nodes[1].end = big_nodes[2].end = (uint16_t)n;
    L.version = SJ_FORMAT_VERSION;
    L.n_nodes = (uint16_t)n;
    L.n_args = 3;
    L.nodes = big_nodes;
    L.args = big_args;
    L.strings = "Field\0Done";
    L.strings_size = 11;
    return &L;
}

static void suite(void)
{
    static const char *items[10000];
    static char name[512];
    const sj_layout_static *big = big_layout();
    int k;
    printf("\n%dx, %dx%d logical (%dx%d px)%40s\n", scale / 256, lw, lh, lw * scale / 256, lh * scale / 256, "");
    printf("  %-34s %9s %9s %9s\n", "", "median us", "max us", "px/input");

    startup_layout = &settings_layout;
    measure("startup, settings", op_startup, 50);
    startup_layout = &gallery_layout;
    measure("startup, gallery", op_startup, 50);

    open_ui(&settings_layout);
    sj_bind_text(ui, ID_NAME, name, sizeof name);
    resize(lw, lh);
    sj_frame(ui);
    center(ID_SAVE, &ax, &ay);
    center(ID_CANCEL, &bx, &by);
    measure("hover between two buttons", op_hover, REPS);
    center(ID_NOTIFY, &ax, &ay);
    measure("click a checkbox", op_click, REPS);
    {
        sj_rect r = sj_get_rect(ui, ID_VOLUME);
        ax = (int16_t)(r.x + 4); ay = (int16_t)(r.y + r.h / 2);
        sj_push_mouse_move(ui, ax, ay);
        sj_push_mouse_button(ui, ax, ay, SJ_BUTTON_LEFT, 1, 0);
        measure("drag a slider", op_drag, REPS);
        sj_push_mouse_button(ui, ax, ay, SJ_BUTTON_LEFT, 0, 0);
    }
    sj_focus(ui, ID_NAME);
    measure("type into a text field", op_type, REPS);
    measure("resize the window", op_resize, REPS);

    open_ui(&gallery_layout);
    for (k = 0; k < 10000; k++) items[k] = k & 1 ? "a file with a longer name.txt" : "notes.txt";
    sj_bind_items(ui, FILES, items, 10000);
    resize(lw, lh);
    sj_frame(ui);
    center(FILES, &ax, &ay);
    measure("scroll a list of 10000", op_wheel, REPS);
    sj_focus(ui, PAGES);
    measure("switch tabs", op_key, REPS);
    measure("open and close a dialog", op_dialog, REPS);
    measure("resize the window (gallery)", op_resize, REPS);

    startup_layout = big;
    measure("startup, 800 rows", op_startup, 20);
    open_ui(big);
    resize(lw, lh);
    sj_frame(ui);
    center(1000, &ax, &ay);
    center(3000, &bx, &by);
    measure("hover, 800 rows", op_hover, REPS);
    sj_bind_text(ui, 1000, name, sizeof name);
    name[0] = 0;
    sj_focus(ui, 1000);
    measure("type, 800 rows", op_type, REPS);
    center(1, &ax, &ay);
    measure("scroll, 800 rows", op_wheel, REPS);
    measure("resize, 800 rows", op_resize, 100);
}

int main(int argc, char **argv)
{
    if (getenv("BENCH_PROFILE")) {            /* "dialog" or scrolling 800 rows forever, at 2x */
        int k = 0, dialog = !strcmp(getenv("BENCH_PROFILE"), "dialog");
        lw = 800; lh = 600;
        scale = 512;
        open_ui(dialog ? &gallery_layout : big_layout());
        resize(lw, lh);
        sj_frame(ui);
        center(1, &ax, &ay);
        for (;;) { if (dialog) op_dialog(k++); else op_wheel(k++); drain(); }
    }
    static char *font;
    if (argc > 1) {
        FILE *f = fopen(argv[1], "rb");
        long n;
        if (!f) { fprintf(stderr, "bench: cannot read %s\n", argv[1]); return 2; }
        fseek(f, 0, SEEK_END);
        n = ftell(f);
        fseek(f, 0, SEEK_SET);
        font = (char *)malloc((size_t)n);
        if (!font || fread(font, 1, (size_t)n, f) != (size_t)n || !sj_tt_add(font, n, 0)) {
            fprintf(stderr, "bench: %s is not a font\n", argv[1]);
            return 2;
        }
        fclose(f);
        use_tt = 1;
    }
    printf("font: %s", use_tt ? argv[1] : "built-in bitmap");
    lw = 800; lh = 600;
    scale = 256;
    suite();
    scale = 512;
    suite();
    return 0;
}
