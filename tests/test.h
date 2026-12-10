/* Shared by the test programs: a tiny check macro and an offscreen UI with
   the settings form from the plan. */
#ifndef SJ_TEST_H
#define SJ_TEST_H

#include <stdio.h>
#include <string.h>

#define SJ_NO_BACKEND
#define SHOJI_IMPLEMENTATION
#include "../shoji.h"

static int t_fails, t_checks;

#define CHECK(x) do { t_checks++; if (!(x)) { t_fails++; \
    fprintf(stderr, "%s:%d: CHECK(%s) failed\n", __FILE__, __LINE__, #x); } } while (0)
#define CHECK_EQ(a, b) do { long a_ = (long)(a), b_ = (long)(b); t_checks++; if (a_ != b_) { \
    t_fails++; fprintf(stderr, "%s:%d: %s == %ld, expected %ld\n", __FILE__, __LINE__, #a, a_, b_); } } while (0)

enum {
    ID_NAME   = 0x35ddfb6e,
    ID_VOLUME = 0x7be19667,
    ID_NOTIFY = 0x74939884,
    ID_CANCEL = 0x17bbfe63,
    ID_SAVE   = 0x5fd13190
};

static const char settings_strings[] =
    "Settings\0" "Name\0" "Your name\0" "Volume\0" "Show notifications\0" "Cancel\0" "Save";

static const int32_t settings_args[] = { 0, 100, 5 };

/* window "Settings" { size 400 300  column { padding 12 gap 8 grow 1 ...
   row { align end gap 8  button ID_CANCEL cancel  button ID_SAVE default } } } */
static const sj_node_desc settings_nodes[] = {
    {SJ_K_WINDOW,    0, 0, 0, 0,             11, 0xFFFF, 0,      0,         400, 300, {0, 0, 0, 0},     0, 0, 0},
    {SJ_K_COLUMN,    0, 1, 0, 0,             11, 0,      0xFFFF, 0,         -1,  -1,  {12, 12, 12, 12}, 8, 0, 0},
    {SJ_K_LABEL,     0, 0, 0, 0,              3, 1,      9,      0,         -1,  -1,  {0, 0, 0, 0},     0, 0, 0},
    {SJ_K_TEXTFIELD, 0, 0, 0, 0,              4, 1,      14,     ID_NAME,   -1,  -1,  {0, 0, 0, 0},     0, 0, 0},
    {SJ_K_LABEL,     0, 0, 0, 0,              5, 1,      24,     0,         -1,  -1,  {0, 0, 0, 0},     0, 0, 0},
    {SJ_K_SLIDER,    0, 0, 0, 0,              6, 1,      0xFFFF, ID_VOLUME, -1,  -1,  {0, 0, 0, 0},     0, 3, 0},
    {SJ_K_CHECKBOX,  0, 0, 0, SJ_F_CHECKED,   7, 1,      31,     ID_NOTIFY, -1,  -1,  {0, 0, 0, 0},     0, 0, 0},
    {SJ_K_SPACER,    0, 1, 0, 0,              8, 1,      0xFFFF, 0,         -1,  -1,  {0, 0, 0, 0},     0, 0, 0},
    {SJ_K_ROW,       0, 0, SJ_AL(SJ_A_END, 0), 0, 11, 1, 0xFFFF, 0,         -1,  -1,  {0, 0, 0, 0},     8, 0, 0},
    {SJ_K_BUTTON,    0, 0, 0, SJ_F_CANCEL,   10, 8,      50,     ID_CANCEL, -1,  -1,  {0, 0, 0, 0},     0, 0, 0},
    {SJ_K_BUTTON,    0, 0, 0, SJ_F_DEFAULT,  11, 8,      57,     ID_SAVE,   -1,  -1,  {0, 0, 0, 0},     0, 0, 0},
};

static const sj_layout_static settings_layout = {
    SJ_FORMAT_VERSION, 11, 3, settings_nodes, settings_args, settings_strings, sizeof settings_strings
};

static uint32_t t_clock;
static uint32_t t_time(void *user) { (void)user; return t_clock; }

typedef struct t_ui {
    sj_ctx  *ui;
    uint32_t px[800 * 600];
    unsigned char mem[64 * 1024];
    int w, h;
} t_ui;

static inline sj_ctx *t_open(t_ui *t, const sj_layout_static *layout, int w, int h, int scale)
{
    sj_target target;
    sj_surface s;
    memset(&target, 0, sizeof target);
    target.time_ms = t_time;
    t->ui = sj_init(t->mem, sizeof t->mem);
    sj_set_target(t->ui, &target);
    if (layout) sj_load_static(t->ui, layout);
    s.pixels = t->px; s.stride = w * 4; s.x0 = 0; s.y0 = 0; s.w = (int16_t)w; s.h = (int16_t)h;
    t->w = w; t->h = h;
    sj_push_resize(t->ui, (int16_t)w, (int16_t)h, (uint16_t)scale, &s);
    sj_frame(t->ui);
    return t->ui;
}

static inline void t_click(sj_ctx *ui, int id)
{
    sj_rect r = sj_get_rect(ui, id);
    int16_t x = (int16_t)(r.x + r.w / 2), y = (int16_t)(r.y + r.h / 2);
    t_clock += 1000;
    sj_push_mouse_move(ui, x, y);
    sj_push_mouse_button(ui, x, y, SJ_BUTTON_LEFT, 1, 0);
    sj_push_mouse_button(ui, x, y, SJ_BUTTON_LEFT, 0, 0);
}

static inline void t_key(sj_ctx *ui, int key, int mods)
{
    sj_push_key(ui, key, mods, 1);
    sj_push_key(ui, key, mods, 0);
}

/* Pops one event and checks it; type 0 checks that the queue is empty. */
static inline void t_expect(sj_ctx *ui, int type, int id, int value, int line)
{
    sj_event ev;
    int got = sj_poll(ui, &ev);
    t_checks++;
    if (!type && !got) return;
    if (!type || !got || ev.type != type || ev.id != id || ev.value != value) {
        t_fails++;
        if (got) fprintf(stderr, "line %d: got event %d id %x value %d\n", line, ev.type, ev.id, ev.value);
        else fprintf(stderr, "line %d: no event\n", line);
    }
}
#define EXPECT(ui, type, id, value) t_expect(ui, type, id, value, __LINE__)
#define EXPECT_NONE(ui) t_expect(ui, 0, 0, 0, __LINE__)

#endif
