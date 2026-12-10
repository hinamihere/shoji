#include "test.h"

static t_ui T;

static void expect_rect(sj_ctx *ui, int id, int x, int y, int w, int h, int line)
{
    sj_rect r = sj_get_rect(ui, id);
    t_checks++;
    if (r.x != x || r.y != y || r.w != w || r.h != h) {
        t_fails++;
        fprintf(stderr, "line %d: rect of %x is %d,%d %dx%d, expected %d,%d %dx%d\n",
                line, id, r.x, r.y, r.w, r.h, x, y, w, h);
    }
}
#define EXPECT_RECT(ui, id, x, y, w, h) expect_rect(ui, id, x, y, w, h, __LINE__)

static void test_init(void)
{
    static unsigned char small[256];
    sj_ctx *ui;
    CHECK(sj_init(NULL, 1024) == NULL);
    CHECK(sj_init(small, sizeof small) == NULL);
    ui = sj_init(T.mem, sizeof T.mem);
    CHECK(ui != NULL);
    CHECK(sj_error(ui) == NULL);
    CHECK(!sj_load(ui, "settings.sj"));
    CHECK(sj_error(ui) != NULL);
    CHECK(!sj_wait(ui));                         /* no backend, no target */
}

static void test_ids(void)
{
    CHECK_EQ(sj_id_of("ID_VOLUME"), ID_VOLUME);
    CHECK_EQ(sj_id_of("ID_SAVE"), ID_SAVE);
    CHECK_EQ(sj_id_of("ID_NAME"), ID_NAME);
}

static void test_utf8(void)
{
    const char *s = "a\xC3\xA9\xE6\x97\xA5\xF0\x9F\x98\x80\xC0\xAF\xED\xA0\x80\xE6\x97";
    int len = (int)strlen(s), i = 0;
    CHECK_EQ(sj__utf8_next(s, len, &i), 'a');
    CHECK_EQ(sj__utf8_next(s, len, &i), 0xE9);
    CHECK_EQ(sj__utf8_next(s, len, &i), 0x65E5);
    CHECK_EQ(sj__utf8_next(s, len, &i), 0x1F600);
    CHECK_EQ(sj__utf8_next(s, len, &i), 0xFFFD);  /* overlong */
    CHECK_EQ(sj__utf8_next(s, len, &i), 0xFFFD);
    CHECK_EQ(sj__utf8_next(s, len, &i), 0xFFFD);  /* surrogate */
    while (i < len - 2) sj__utf8_next(s, len, &i);
    CHECK_EQ(sj__utf8_next(s, len, &i), 0xFFFD);  /* truncated */
    CHECK_EQ(i, len - 1);
}

static void test_damage(void)
{
    sj_ctx *ui = t_open(&T, NULL, 400, 300, 256);
    sj_rect r;
    int k, j, x;
    ui->n_damage = 0;
    for (k = 0; k < 40; k++) {
        r.x = (int16_t)(k * 37 % 380); r.y = (int16_t)(k * 53 % 280);
        r.w = 9; r.h = 7;
        sj__damage(ui, r);
        CHECK(ui->n_damage <= SJ_MAX_DIRTY);
        for (j = 0; j < ui->n_damage; j++)
            for (x = j + 1; x < ui->n_damage; x++) {
                sj_rect o = sj__intersect(ui->damage[j], ui->damage[x]);
                CHECK(o.w == 0 || o.h == 0);
            }
    }
    ui->n_damage = 0;
    r.x = 10; r.y = 10; r.w = 20; r.h = 20;
    sj__damage(ui, r);
    r.x = 15; r.y = 15; r.w = 5; r.h = 5;
    sj__damage(ui, r);
    CHECK_EQ(ui->n_damage, 1);
    r.x = -50; r.y = 290; r.w = 100; r.h = 100;
    sj__damage(ui, r);
    CHECK_EQ(ui->damage[1].x, 0);
    CHECK_EQ(ui->damage[1].h, 10);
    r.x = 0; r.y = 0; r.w = 400; r.h = 250;     /* over 3/4 of the window */
    sj__damage(ui, r);
    CHECK_EQ(ui->n_damage, 1);
    CHECK_EQ(ui->damage[0].w, 400);
    CHECK_EQ(ui->damage[0].h, 300);
}

static void test_events(void)
{
    sj_ctx *ui = t_open(&T, NULL, 100, 100, 256);
    int k;
    sj__emit(ui, SJ_CHANGE, 5, 1, 0);
    sj__emit(ui, SJ_CHANGE, 5, 2, 0);            /* coalesced */
    sj__emit(ui, SJ_CHANGE, 6, 3, 0);
    sj__emit(ui, SJ_WAKE, 0, 0, 0);
    sj__emit(ui, SJ_WAKE, 0, 0, 0);
    EXPECT(ui, SJ_CHANGE, 5, 2);
    EXPECT(ui, SJ_CHANGE, 6, 3);
    EXPECT(ui, SJ_WAKE, 0, 0);
    EXPECT_NONE(ui);
    for (k = 0; k < SJ_EVENT_QUEUE + 5; k++) sj__emit(ui, SJ_CLICK, k, 0, 0);
    sj_push_close(ui);                           /* never dropped */
    for (k = 0; k < SJ_EVENT_QUEUE - 1; k++) EXPECT(ui, SJ_CLICK, k, 0);
    EXPECT(ui, SJ_CLOSE, 0, 0);
    EXPECT_NONE(ui);
}

static void test_layout(void)
{
    sj_ctx *ui = t_open(&T, &settings_layout, 400, 300, 256);
    sj_stats st;
    unsigned long measured;
    EXPECT_RECT(ui, ID_NAME, 12, 45, 376, 25);
    EXPECT_RECT(ui, ID_VOLUME, 12, 111, 376, 25);
    EXPECT_RECT(ui, ID_NOTIFY, 12, 144, 376, 25);
    EXPECT_RECT(ui, ID_CANCEL, 236, 263, 72, 25);
    EXPECT_RECT(ui, ID_SAVE, 316, 263, 72, 25);

    /* a resize only arranges */
    sj_stats_get(ui, &st);
    measured = st.measured;
    sj_push_resize(ui, 500, 320, 256, &ui->fb);
    sj_frame(ui);
    sj_stats_get(ui, &st);
    CHECK_EQ(st.measured, measured);
    EXPECT_RECT(ui, ID_SAVE, 416, 283, 72, 25);

    /* hiding Save moves Cancel to the end; showing it moves it back */
    sj_show(ui, ID_SAVE, 0);
    sj_frame(ui);
    EXPECT_RECT(ui, ID_SAVE, 0, 0, 0, 0);
    EXPECT_RECT(ui, ID_CANCEL, 416, 283, 72, 25);
    sj_show(ui, ID_SAVE, 1);
    sj_frame(ui);
    EXPECT_RECT(ui, ID_CANCEL, 336, 283, 72, 25);
    EXPECT_RECT(ui, ID_SAVE, 416, 283, 72, 25);

    /* 2x: every logical size doubles */
    t_open(&T, &settings_layout, 800, 600, 512);
    EXPECT_RECT(T.ui, ID_NAME, 24, 90, 752, 50);
    EXPECT_RECT(T.ui, ID_SAVE, 632, 526, 144, 50);
}

static void test_distribute(void)
{
    sj__item it[3];
    int k;
    for (k = 0; k < 3; k++) { it[k].base = 10; it[k].grow = 1; it[k].lo = 0; it[k].hi = 32767; }
    sj__distribute(it, 3, 10);                   /* 10 = 3 + 3 + 4, nothing lost */
    CHECK_EQ(it[0].size + it[1].size + it[2].size, 40);
    CHECK_EQ(it[0].size, 13);
    CHECK_EQ(it[2].size, 14);
    it[1].hi = 12;                               /* frozen at max; the rest share the remainder */
    sj__distribute(it, 3, 10);
    CHECK_EQ(it[1].size, 12);
    CHECK_EQ(it[0].size + it[2].size, 28);
    it[1].hi = 32767;
    it[0].grow = 0;
    sj__distribute(it, 3, -30);                  /* shortfall only from growers, down to lo */
    CHECK_EQ(it[0].size, 10);
    CHECK_EQ(it[1].size, 0);
    CHECK_EQ(it[2].size, 0);
}

static void test_relayout_is_local(void)
{
    enum { N = 1000 };
    static sj_node_desc nodes[N + 2];
    static char strings[] = "x\0a longer label";
    static t_ui big;
    sj_layout_static L;
    sj_stats st;
    unsigned long measured;
    int k;
    memset(nodes, 0, sizeof nodes);
    nodes[0].kind = SJ_K_WINDOW; nodes[0].end = N + 2; nodes[0].parent = 0xFFFF; nodes[0].text = 0xFFFF;
    nodes[0].w = nodes[0].h = -1;
    nodes[1].kind = SJ_K_COLUMN; nodes[1].end = N + 2; nodes[1].parent = 0; nodes[1].text = 0xFFFF;
    nodes[1].w = nodes[1].h = -1;
    for (k = 2; k < N + 2; k++) {
        nodes[k].kind = SJ_K_LABEL; nodes[k].end = (uint16_t)(k + 1); nodes[k].parent = 1;
        nodes[k].text = 0; nodes[k].w = nodes[k].h = -1;
    }
    nodes[500].id = 77;
    L.version = SJ_FORMAT_VERSION; L.n_nodes = N + 2; L.n_args = 0;
    L.nodes = nodes; L.args = NULL; L.strings = strings; L.strings_size = sizeof strings;
    t_open(&big, &L, 400, 300, 256);
    sj_stats_get(big.ui, &st);
    measured = st.measured;
    sj_set_text(big.ui, 77, "changed");
    sj_frame(big.ui);
    sj_stats_get(big.ui, &st);
    CHECK_EQ(st.measured - measured, 3);         /* the label, the column, the window */
    CHECK(st.rects >= 1);
}

static void test_bind_and_click(void)
{
    sj_ctx *ui = t_open(&T, &settings_layout, 400, 300, 256);
    int notify = 0, volume = 40;
    char name[16] = "Ada";
    sj_bind_int(ui, ID_NOTIFY, &notify);
    sj_bind_int(ui, ID_VOLUME, &volume);
    sj_bind_text(ui, ID_NAME, name, sizeof name);
    sj_bind_int(ui, ID_SAVE, &volume);           /* wrong kind: ignored */
    sj_frame(ui);

    t_click(ui, ID_SAVE);
    EXPECT(ui, SJ_CLICK, ID_SAVE, 1);
    EXPECT_NONE(ui);

    t_click(ui, ID_NOTIFY);
    CHECK_EQ(notify, 1);
    EXPECT(ui, SJ_CHANGE, ID_NOTIFY, 1);
    notify = 0;
    sj_touch(ui, ID_NOTIFY);                     /* no echo */
    sj_frame(ui);
    EXPECT_NONE(ui);

    /* press outside the slider's thumb jumps, the drag follows, release submits */
    {
        sj_rect r = sj_get_rect(ui, ID_VOLUME);
        int16_t y = (int16_t)(r.y + r.h / 2);
        sj_push_mouse_button(ui, (int16_t)(r.x + 8), y, SJ_BUTTON_LEFT, 1, 0);
        CHECK_EQ(volume, 0);
        sj_push_mouse_move(ui, (int16_t)(r.x + r.w + 50), y);
        sj_frame(ui);
        CHECK_EQ(volume, 100);
        sj_push_mouse_button(ui, (int16_t)(r.x + r.w + 50), y, SJ_BUTTON_LEFT, 0, 0);
        EXPECT(ui, SJ_CHANGE, ID_VOLUME, 100);   /* coalesced */
        EXPECT(ui, SJ_SUBMIT, ID_VOLUME, 100);
        EXPECT_NONE(ui);
    }

    /* the slider has focus now: arrows step by 5 */
    t_key(ui, SJ_KEY_LEFT, 0);
    CHECK_EQ(volume, 95);
    EXPECT(ui, SJ_CHANGE, ID_VOLUME, 95);
    EXPECT(ui, SJ_SUBMIT, ID_VOLUME, 95);
    t_key(ui, SJ_KEY_HOME, 0);
    CHECK_EQ(volume, 0);
    EXPECT(ui, SJ_CHANGE, ID_VOLUME, 0);
    EXPECT(ui, SJ_SUBMIT, ID_VOLUME, 0);

    /* sj_set_text on a bound field writes the app's buffer */
    sj_set_text(ui, ID_NAME, "a name that is far too long");
    CHECK_EQ(strlen(name), 15);
    EXPECT_NONE(ui);
}

static void test_keyboard(void)
{
    sj_ctx *ui = t_open(&T, &settings_layout, 400, 300, 256);
    t_key(ui, SJ_KEY_TAB, 0);
    CHECK_EQ(ui->focus, 3);                      /* the text field */
    t_key(ui, SJ_KEY_TAB, SJ_MOD_SHIFT);
    CHECK_EQ(ui->focus, 10);                     /* wraps to Save */
    t_key(ui, SJ_KEY_TAB, 0);
    CHECK_EQ(ui->focus, 3);

    /* Enter in the field clicks the default button, with no SJ_SUBMIT */
    t_key(ui, SJ_KEY_ENTER, 0);
    EXPECT(ui, SJ_CLICK, ID_SAVE, 1);
    EXPECT_NONE(ui);
    t_key(ui, SJ_KEY_ESCAPE, 0);
    EXPECT(ui, SJ_CLICK, ID_CANCEL, 1);

    /* Space on a focused checkbox toggles on release */
    sj_focus(ui, ID_NOTIFY);
    sj_push_key(ui, SJ_KEY_SPACE, 0, 1);
    sj_push_key(ui, SJ_KEY_SPACE, 0, 2);
    EXPECT_NONE(ui);
    sj_push_key(ui, SJ_KEY_SPACE, 0, 0);
    EXPECT(ui, SJ_CHANGE, ID_NOTIFY, 0);

    /* unconsumed keys reach the app */
    t_key(ui, SJ_KEY_S, SJ_MOD_CTRL | SJ_MOD_SHORTCUT);
    EXPECT(ui, SJ_KEY, ID_NOTIFY, SJ_KEY_S);

    /* disabled widgets are skipped and do not click */
    sj_enable(ui, ID_SAVE, 0);
    sj_focus(ui, ID_CANCEL);
    t_key(ui, SJ_KEY_TAB, 0);
    CHECK_EQ(ui->focus, 3);
    t_click(ui, ID_SAVE);
    EXPECT_NONE(ui);
    sj_enable(ui, ID_SAVE, 1);
    t_click(ui, ID_SAVE);
    EXPECT(ui, SJ_CLICK, ID_SAVE, 1);

    /* without a default button Enter in a text field submits */
    sj_show(ui, ID_SAVE, 0);
    sj_focus(ui, ID_NAME);
    t_key(ui, SJ_KEY_ENTER, 0);
    EXPECT(ui, SJ_SUBMIT, ID_NAME, 0);
}

/* punctuation is typing in a text field and a shortcut elsewhere */
static void test_punctuation(void)
{
    sj_ctx *ui = t_open(&T, &settings_layout, 400, 300, 256);
    t_key(ui, SJ_KEY_SLASH, 0);
    EXPECT(ui, SJ_KEY, 0, SJ_KEY_SLASH);
    sj_focus(ui, ID_NAME);
    t_key(ui, SJ_KEY_SLASH, SJ_MOD_SHIFT);
    t_key(ui, SJ_KEY_MINUS, 0);
    EXPECT_NONE(ui);
    t_key(ui, SJ_KEY_COMMA, SJ_MOD_CTRL);
    EXPECT(ui, SJ_KEY, ID_NAME, SJ_KEY_COMMA);
}

static void test_layout_event(void)
{
    sj_ctx *ui = t_open(&T, &settings_layout, 400, 300, 256);
    sj_surface s;
    sj_frame(ui);                                /* nothing moved */
    EXPECT_NONE(ui);
    sj_set_text(ui, ID_NAME, "same size");       /* text fields keep their size */
    sj_frame(ui);
    EXPECT_NONE(ui);
    s.pixels = T.px; s.stride = 300 * 4; s.x0 = 0; s.y0 = 0; s.w = 300; s.h = 300;
    sj_push_resize(ui, 300, 300, 256, &s);
    sj_frame(ui);
    sj_show(ui, ID_SAVE, 0);
    sj_frame(ui);
    EXPECT(ui, SJ_LAYOUT, 0, 0);                 /* unread ones merge */
    EXPECT_NONE(ui);
    CHECK_EQ(sj_get_rect(ui, ID_SAVE).w, 0);
}

static void test_select(void)
{
    sj_ctx *ui = t_open(&T, &settings_layout, 400, 300, 256);
    sj_rect r = sj_get_rect(ui, ID_SAVE);
    int at = (r.y - 2) * 400 + r.x + r.w / 2;     /* in the ring: 1 px gap, 2 px wide */
    uint32_t bg = T.px[at];
    sj_select(ui, ID_SAVE, 1);
    sj_frame(ui);
    CHECK_EQ(T.px[at] & 0xFFFFFFu, 0x3B6EA8u);
    sj_focus(ui, ID_SAVE);                       /* both: the focus ring shows on top */
    sj_frame(ui);
    sj_select(ui, ID_SAVE, 0);
    sj_focus(ui, 0);
    sj_frame(ui);
    CHECK_EQ(T.px[at], bg);
    EXPECT_NONE(ui);
}

static void test_dark(void)
{
    static const sj_node_desc nodes[] = {
        { SJ_K_WINDOW, 0, 0, 0, SJ_F_DARK, 2, 0xFFFF, 0xFFFF, 0,  100, 50, {0, 0, 0, 0}, 0, 0, 0 },
        { SJ_K_BUTTON, 0, 0, 0, 0,         2, 0,      0xFFFF, 11, -1, -1, {0, 0, 0, 0}, 0, 0, 0 },
    };
    static const sj_layout_static L = { SJ_FORMAT_VERSION, 2, 0, nodes, NULL, "", 1, NULL, 0 };
    static const sj_style_desc st = { 0, 0, 0, 0, 0, 0, SJ_S_BG, 0xFF102030u, 0, 0, 0, 0, 0 };
    static sj_node_desc styled[2];
    static sj_layout_static S;
    t_open(&T, &L, 100, 50, 256);
    CHECK_EQ(T.px[100 * 49 + 99], 0x1B1B1Fu);
    t_open(&T, &settings_layout, 400, 300, 256);  /* and back */
    CHECK_EQ(T.px[400 * 299 + 399], 0xF7F6F3u);
    memcpy(styled, nodes, sizeof nodes);
    styled[0].style = SJ_STYLE_COUNT;              /* style window { bg } */
    S = L;
    S.nodes = styled;
    S.styles = &st;
    S.n_styles = 1;
    t_open(&T, &S, 100, 50, 256);
    CHECK_EQ(T.px[100 * 49 + 99], 0x102030u);
}

static void test_double_click(void)
{
    sj_ctx *ui = t_open(&T, &settings_layout, 400, 300, 256);
    sj_rect r = sj_get_rect(ui, ID_CANCEL);
    int16_t x = (int16_t)(r.x + 5), y = (int16_t)(r.y + 5);
    t_clock += 5000;
    sj_push_mouse_button(ui, x, y, SJ_BUTTON_LEFT, 1, 0);
    sj_push_mouse_button(ui, x, y, SJ_BUTTON_LEFT, 0, 0);
    t_clock += 200;
    sj_push_mouse_button(ui, x, y, SJ_BUTTON_LEFT, 1, 0);
    sj_push_mouse_button(ui, x, y, SJ_BUTTON_LEFT, 0, 0);
    EXPECT(ui, SJ_CLICK, ID_CANCEL, 1);
    EXPECT(ui, SJ_CLICK, ID_CANCEL, 2);
    /* a press dragged out of the button does not click */
    sj_push_mouse_button(ui, x, y, SJ_BUTTON_LEFT, 1, 0);
    sj_push_mouse_button(ui, 5, 5, SJ_BUTTON_LEFT, 0, 0);
    EXPECT_NONE(ui);
}

static void test_loop(void)
{
    sj_ctx *ui = t_open(&T, &settings_layout, 400, 300, 256);
    sj_event ev;
    CHECK(sj_wait(ui));
    sj_push_close(ui);
    CHECK(sj_wait(ui));                          /* SJ_CLOSE is delivered first */
    CHECK(sj_poll(ui, &ev) && ev.type == SJ_CLOSE);
    sj_cancel_close(ui);
    CHECK(sj_wait(ui));
    sj_push_close(ui);
    CHECK(sj_wait(ui));
    while (sj_poll(ui, &ev)) {}                  /* seen and ignored: the window closes */
    CHECK(!sj_wait(ui));
    ui = t_open(&T, &settings_layout, 400, 300, 256);
    sj_quit(ui);
    CHECK(!sj_wait(ui));
}

static void test_idle_frame_does_nothing(void)
{
    sj_ctx *ui = t_open(&T, &settings_layout, 400, 300, 256);
    sj_stats a, b;
    sj_stats_get(ui, &a);
    sj_frame(ui);
    sj_push_mouse_move(ui, 2, 2);                /* over nothing with a hover look */
    sj_frame(ui);
    sj_stats_get(ui, &b);
    CHECK_EQ(b.rects, a.rects);
    CHECK_EQ(b.measured, a.measured);
    sj_push_mouse_move(ui, (int16_t)(sj_get_rect(ui, ID_SAVE).x + 3), (int16_t)(sj_get_rect(ui, ID_SAVE).y + 3));
    sj_frame(ui);
    sj_stats_get(ui, &b);
    CHECK_EQ(b.rects, a.rects + 1);              /* only the button */
    CHECK(b.pixels - a.pixels < 100 * 40);
}

static char t_clip[64];
static int t_clip_which = -1, t_requested = -1;
static void t_clip_set(void *u, int which, const char *s, int n)
{
    (void)u;
    t_clip_which = which;
    memcpy(t_clip, s, (size_t)n);
    t_clip[n] = 0;
}
static void t_clip_request(void *u, int which) { (void)u; t_requested = which; }

static sj_ctx *t_open_edit(char *buf, size_t size)
{
    sj_ctx *ui = t_open(&T, &settings_layout, 400, 300, 256);
    sj_target target;
    memset(&target, 0, sizeof target);
    target.time_ms = t_time;
    target.clip_set = t_clip_set;
    target.clip_request = t_clip_request;
    sj_set_target(ui, &target);
    if (buf) sj_bind_text(ui, ID_NAME, buf, size);
    sj_frame(ui);
    t_click(ui, ID_NAME);
    sj_frame(ui);
    return ui;
}

static void t_drain(sj_ctx *ui) { sj_event ev; while (sj_poll(ui, &ev)) {} }

static void test_typing(void)
{
    char name[32] = "";
    sj_ctx *ui = t_open_edit(name, sizeof name);
    sj_push_key(ui, SJ_KEY_H, 0, 1);              /* its text comes separately */
    EXPECT_NONE(ui);
    sj_push_text(ui, "hello", -1);
    sj_push_text(ui, " ", 1);
    sj_push_text(ui, "world", 5);
    CHECK(!strcmp(name, "hello world"));
    EXPECT(ui, SJ_CHANGE, ID_NAME, 11);
    EXPECT_NONE(ui);

    t_key(ui, SJ_KEY_LEFT, SJ_MOD_SHIFT | SJ_MOD_CTRL | SJ_MOD_WORD | SJ_MOD_SHORTCUT);
    t_key(ui, SJ_KEY_BACKSPACE, 0);
    CHECK(!strcmp(name, "hello "));
    sj_push_text(ui, "a\x01\tb\xC3\xA9\xFF", -1);  /* controls and bad bytes are dropped */
    CHECK(!strcmp(name, "hello ab\xC3\xA9"));
    t_key(ui, SJ_KEY_BACKSPACE, 0);                /* a whole code point */
    CHECK(!strcmp(name, "hello ab"));
    t_key(ui, SJ_KEY_HOME, 0);
    t_key(ui, SJ_KEY_RIGHT, SJ_MOD_CTRL | SJ_MOD_WORD | SJ_MOD_SHORTCUT);
    t_key(ui, SJ_KEY_DELETE, SJ_MOD_CTRL | SJ_MOD_WORD | SJ_MOD_SHORTCUT);
    CHECK(!strcmp(name, "hello"));
    t_drain(ui);

    t_key(ui, SJ_KEY_Z, SJ_MOD_CTRL | SJ_MOD_SHORTCUT);
    CHECK(!strcmp(name, "hello ab"));
    t_key(ui, SJ_KEY_Z, SJ_MOD_CTRL | SJ_MOD_SHORTCUT);
    t_key(ui, SJ_KEY_Z, SJ_MOD_CTRL | SJ_MOD_SHORTCUT);
    t_key(ui, SJ_KEY_Z, SJ_MOD_CTRL | SJ_MOD_SHORTCUT);
    CHECK(!strcmp(name, "hello world"));
    t_key(ui, SJ_KEY_Z, SJ_MOD_CTRL | SJ_MOD_SHORTCUT);   /* " world" was one record */
    CHECK(!strcmp(name, "hello"));
    t_key(ui, SJ_KEY_Z, SJ_MOD_CTRL | SJ_MOD_SHORTCUT | SJ_MOD_SHIFT);
    CHECK(!strcmp(name, "hello world"));
    t_drain(ui);

    t_key(ui, SJ_KEY_ENTER, 0);                    /* the default button takes it */
    EXPECT(ui, SJ_CLICK, ID_SAVE, 1);
    t_key(ui, SJ_KEY_S, SJ_MOD_CTRL | SJ_MOD_SHORTCUT);   /* not ours: the app's */
    EXPECT(ui, SJ_KEY, ID_NAME, SJ_KEY_S);
}

static void test_capacity(void)
{
    char name[6] = "";
    sj_ctx *ui = t_open_edit(name, sizeof name);
    sj_push_text(ui, "ab\xE6\x97\xA5\xE6\x97\xA5", -1);
    CHECK(!strcmp(name, "ab\xE6\x97\xA5"));      /* only whole code points fit */
    sj_push_text(ui, "x", 1);
    CHECK(!strcmp(name, "ab\xE6\x97\xA5"));
    t_drain(ui);

    ui = t_open_edit(NULL, 0);                    /* unbound: arena storage */
    sj_push_text(ui, "free", 4);
    EXPECT(ui, SJ_CHANGE, ID_NAME, 4);
    t_key(ui, SJ_KEY_BACKSPACE, 0);
    EXPECT(ui, SJ_CHANGE, ID_NAME, 3);
}

static void test_clipboard(void)
{
    char name[32] = "one two";
    sj_ctx *ui = t_open_edit(name, sizeof name);
    t_key(ui, SJ_KEY_A, SJ_MOD_CTRL | SJ_MOD_SHORTCUT);
    t_key(ui, SJ_KEY_C, SJ_MOD_CTRL | SJ_MOD_SHORTCUT);
    CHECK_EQ(t_clip_which, SJ_CLIP_CLIPBOARD);
    CHECK(!strcmp(t_clip, "one two"));
    sj_frame(ui);
    CHECK_EQ(t_clip_which, SJ_CLIP_PRIMARY);      /* a selection is offered as PRIMARY */
    t_key(ui, SJ_KEY_X, SJ_MOD_CTRL | SJ_MOD_SHORTCUT);
    CHECK(!strcmp(name, ""));
    t_key(ui, SJ_KEY_V, SJ_MOD_CTRL | SJ_MOD_SHORTCUT);
    CHECK_EQ(t_requested, SJ_CLIP_CLIPBOARD);
    sj_push_paste(ui, "pasted\nline", -1);
    CHECK(!strcmp(name, "pastedline"));
    sj_push_paste(ui, "again", -1);               /* nothing was requested */
    CHECK(!strcmp(name, "pastedline"));
    t_key(ui, SJ_KEY_Z, SJ_MOD_CTRL | SJ_MOD_SHORTCUT);
    CHECK(!strcmp(name, ""));

    strcpy(name, "alpha beta");
    sj_touch(ui, ID_NAME);
    sj_frame(ui);
    {
        sj_rect r = sj_get_rect(ui, ID_NAME);
        int16_t x = (int16_t)(r.x + 8 + 6 * 8), y = (int16_t)(r.y + r.h / 2);  /* in "beta" */
        t_clock += 1000;
        sj_push_mouse_button(ui, x, y, SJ_BUTTON_LEFT, 1, 0);
        sj_push_mouse_button(ui, x, y, SJ_BUTTON_LEFT, 0, 0);
        t_clock += 100;
        sj_push_mouse_button(ui, x, y, SJ_BUTTON_LEFT, 1, 0);
        sj_push_mouse_button(ui, x, y, SJ_BUTTON_LEFT, 0, 0);
        sj_frame(ui);
        CHECK(!strcmp(t_clip, "beta"));            /* double-click selected the word */
        sj_push_mouse_button(ui, (int16_t)(r.x + 9), y, SJ_BUTTON_MIDDLE, 1, 0);
        CHECK_EQ(t_requested, SJ_CLIP_PRIMARY);
        sj_push_paste(ui, "X", 1);
        CHECK(!strcmp(name, "Xalpha beta"));
    }
}

static void test_scroll(void)
{
    char name[128] = "";
    sj_ctx *ui = t_open_edit(name, sizeof name);
    sj_rect in = sj__field_inner(ui, ui->ed.node), k;
    sj__ebuf b;
    int n;
    for (n = 0; n < 90; n++) sj_push_text(ui, n % 10 ? "x" : "|", 1);
    sj_frame(ui);
    sj__edit_load(ui, &b);
    k = sj__edit_caret(ui, &b);
    CHECK(ui->ed.scroll > 0);
    CHECK(k.x >= in.x && k.x + k.w <= in.x + in.w);
    CHECK_EQ(ui->ed.scroll, sj__text_width(ui, 14, name, 90) - in.w + k.w);   /* end flush right */
    t_key(ui, SJ_KEY_HOME, 0);
    sj_frame(ui);
    CHECK_EQ(ui->ed.scroll, 0);
    t_key(ui, SJ_KEY_TAB, 0);                      /* focus out: the start shows */
    sj_frame(ui);
    CHECK_EQ(ui->ed.node, SJ__NONE);
}

/* A font engine with 8 px advances at 14 px and a solid 4x6 glyph. */
static const uint8_t t_ink[24] = { 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255,
                                   255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255, 255 };
static void t_metrics(void *u, int px, int *a, int *lh) { (void)u; *a = px; *lh = px + px / 2; }
static int t_advance(void *u, int px, int cp) { (void)u; (void)cp; return px * 4 / 7; }
static int t_glyph(void *u, int px, int cp, sj_glyph *g)
{
    (void)u; (void)px;
    if (cp == ' ') return 0;
    g->a = t_ink; g->stride = 4; g->x = 1; g->y = -6; g->w = 4; g->h = 6;
    return 1;
}

static void test_font_engine(void)
{
    sj_ctx *ui = t_open(&T, &settings_layout, 400, 300, 256);
    sj_font f;
    sj_rect r;
    int k, ink = 0;
    memset(&f, 0, sizeof f);
    f.metrics = t_metrics; f.advance = t_advance; f.glyph = t_glyph;
    sj_set_font(ui, &f);
    sj_frame(ui);
    r = sj_get_rect(ui, ID_SAVE);
    CHECK_EQ(r.h, 21 + 2 * 6);                    /* line height 21 + pad_y */
    CHECK_EQ(r.w, 72);                            /* min width: 4 x 8 + 2 x 16 is less */
    r = sj_get_rect(ui, ID_NOTIFY);
    for (k = 0; k < r.w; k++) {                   /* the label's ink is the engine's */
        uint32_t px = T.px[(r.y + r.h / 2) * 400 + r.x + k];
        ink += px == 0x1F2328u;
    }
    CHECK(ink > 0);
    sj_set_font(ui, NULL);
    sj_frame(ui);
    CHECK_EQ(sj_get_rect(ui, ID_SAVE).h, 13 + 2 * 6);
}

static void test_tab_and_blink(void)
{
    char name[32] = "tabbed";
    sj_ctx *ui = t_open(&T, &settings_layout, 400, 300, 256);
    sj_stats a, b;
    int32_t t;
    sj_bind_text(ui, ID_NAME, name, sizeof name);
    CHECK_EQ(sj_frame(ui), -1);                   /* nothing focused, no timer */
    t_key(ui, SJ_KEY_TAB, 0);
    sj_push_text(ui, "new", 3);                    /* Tab selected all */
    CHECK(!strcmp(name, "new"));
    t = sj_frame(ui);
    CHECK(t > 0 && t <= SJ_BLINK_MS);
    sj_stats_get(ui, &a);
    t_clock += (uint32_t)t;
    sj_frame(ui);
    sj_stats_get(ui, &b);
    CHECK_EQ(b.rects, a.rects + 1);
    CHECK(b.pixels - a.pixels <= 16);              /* only the caret */
    t_clock += SJ__BLINK_FOR_MS;
    sj_frame(ui);
    CHECK_EQ(sj_frame(ui), -1);                   /* idle: solid caret, no timer */
    sj_push_focus(ui, 0);
    sj_push_text(ui, "!", 1);
    CHECK_EQ(sj_frame(ui), -1);                   /* inactive window: no blink */
    sj_push_focus(ui, 1);
    CHECK(sj_frame(ui) > 0);
}

/* ---- phase 2 widgets ---------------------------------------------------------- */

#include "gallery.sj.h"

static unsigned t_node(sj_ctx *ui, int id) { return sj__find(ui, id); }

static void t_click_at(sj_ctx *ui, int x, int y)
{
    t_clock += 1000;
    sj_push_mouse_move(ui, (int16_t)x, (int16_t)y);
    sj_push_mouse_button(ui, (int16_t)x, (int16_t)y, SJ_BUTTON_LEFT, 1, 0);
    sj_push_mouse_button(ui, (int16_t)x, (int16_t)y, SJ_BUTTON_LEFT, 0, 0);
}

static void test_radio(void)
{
    sj_ctx *ui = t_open(&T, &gallery_layout, 560, 420, 256);
    int size = -1;
    sj_bind_int(ui, SIZE, &size);
    sj_frame(ui);
    CHECK_EQ(size, -1);                          /* the app's variable wins */
    size = 5;
    sj_touch(ui, SIZE);
    t_click(ui, R_SMALL);
    EXPECT(ui, SJ_CHANGE, SIZE, 0);
    CHECK_EQ(size, 0);
    CHECK_EQ(ui->focus, t_node(ui, SIZE));       /* a radio press focuses its group */
    t_key(ui, SJ_KEY_DOWN, 0);
    EXPECT(ui, SJ_CHANGE, SIZE, 5);
    t_key(ui, SJ_KEY_DOWN, 0);
    EXPECT(ui, SJ_CHANGE, SIZE, 9);
    t_key(ui, SJ_KEY_DOWN, 0);                   /* wraps */
    EXPECT(ui, SJ_CHANGE, SIZE, 0);
    t_key(ui, SJ_KEY_UP, 0);
    EXPECT(ui, SJ_CHANGE, SIZE, 9);
    sj_enable(ui, R_SMALL, 0);
    t_key(ui, SJ_KEY_DOWN, 0);                   /* skips the disabled one */
    EXPECT(ui, SJ_CHANGE, SIZE, 5);
    t_click(ui, R_SMALL);
    EXPECT_NONE(ui);
    sj_bind_int(ui, SIZE, NULL);
    {                                            /* a horizontal group lays out in a row */
        unsigned g = t_node(ui, ALIGN);
        CHECK(ui->nodes[g + 1].y == ui->nodes[g + 2].y && ui->nodes[g + 2].x > ui->nodes[g + 1].x);
    }
}

static void test_dropdown(void)
{
    sj_ctx *ui = t_open(&T, &gallery_layout, 560, 420, 256);
    sj_rect r = sj_get_rect(ui, COLOR), p;
    int rh;
    CHECK_EQ(*sj__value_ptr(ui, t_node(ui, COLOR)), -1);
    t_click(ui, COLOR);
    CHECK_EQ(ui->popup, t_node(ui, COLOR));
    p = ui->popup_r;
    CHECK(p.y >= r.y + r.h && p.x == r.x && p.w >= r.w);
    rh = (p.h - 2) / 3;
    sj_frame(ui);
    t_click_at(ui, p.x + 10, p.y + 1 + rh + rh / 2);
    EXPECT(ui, SJ_CHANGE, COLOR, 1);
    CHECK_EQ(ui->popup, SJ__NONE);
    t_key(ui, SJ_KEY_SPACE, 0);                  /* keyboard: open, move, pick */
    CHECK_EQ(ui->popup, t_node(ui, COLOR));
    CHECK_EQ(ui->popup_hover, 1);
    t_key(ui, SJ_KEY_DOWN, 0);
    t_key(ui, SJ_KEY_ENTER, 0);
    EXPECT(ui, SJ_CHANGE, COLOR, 2);
    t_key(ui, SJ_KEY_SPACE, 0);
    t_key(ui, SJ_KEY_ESCAPE, 0);                 /* Escape closes it and nothing else */
    CHECK_EQ(ui->popup, SJ__NONE);
    EXPECT_NONE(ui);
    t_click(ui, COLOR);
    t_click(ui, QUIT);                           /* a press outside only closes the popup */
    CHECK_EQ(ui->popup, SJ__NONE);
    EXPECT_NONE(ui);
    t_key(ui, SJ_KEY_UP, 0);                     /* closed: arrows step through the items */
    EXPECT(ui, SJ_CHANGE, COLOR, 1);
    {                                            /* press, drag into the popup, release */
        r = sj_get_rect(ui, COLOR);
        sj_push_mouse_button(ui, (int16_t)(r.x + 5), (int16_t)(r.y + 5), SJ_BUTTON_LEFT, 1, 0);
        p = ui->popup_r;
        sj_push_mouse_move(ui, (int16_t)(p.x + 5), (int16_t)(p.y + 1 + rh / 2));
        sj_frame(ui);
        CHECK_EQ(ui->popup_hover, 0);
        sj_push_mouse_button(ui, (int16_t)(p.x + 5), (int16_t)(p.y + 1 + rh / 2), SJ_BUTTON_LEFT, 0, 0);
        EXPECT(ui, SJ_CHANGE, COLOR, 0);
    }
}

static const char *const t_items[] = {
    "item 0", "item 1", "item 2", "item 3", "item 4", "item 5", "item 6", "item 7", "item 8", "item 9",
    "item 10", "item 11", "item 12", "item 13", "item 14", "item 15", "item 16", "item 17", "item 18",
    "item 19", "item 20", "item 21", "item 22", "item 23", "item 24", "item 25", "item 26", "item 27",
    "item 28", "item 29"
};

static void test_list(void)
{
    sj_ctx *ui = t_open(&T, &gallery_layout, 560, 420, 256);
    unsigned n = t_node(ui, FILES);
    sj__ext_list *e = SJ__EXT(ui, n, sj__ext_list);
    sj_rect r = sj_get_rect(ui, FILES);
    int sel = -1, top;
    sj_bind_int(ui, FILES, &sel);
    sj_bind_items(ui, FILES, t_items, 30);
    sj_frame(ui);
    CHECK_EQ(sj__item_count(ui, n), 30);
    t_click_at(ui, r.x + 20, r.y + 5);
    EXPECT(ui, SJ_CHANGE, FILES, 0);
    CHECK_EQ(sel, 0);
    t_key(ui, SJ_KEY_END, 0);
    EXPECT(ui, SJ_CHANGE, FILES, 29);
    CHECK(e->top > 0);                           /* scrolled so the last row shows */
    top = e->top;
    sj_push_mouse_move(ui, (int16_t)(r.x + 20), (int16_t)(r.y + 20));
    sj_push_wheel(ui, 0, -120);
    CHECK(e->top < top);
    sj_push_wheel(ui, 0, -1200);
    CHECK_EQ(e->top, 0);
    t_click_at(ui, r.x + 20, r.y + 5);
    t_clock += 100;                              /* a double click submits */
    sj_push_mouse_button(ui, (int16_t)(r.x + 20), (int16_t)(r.y + 5), SJ_BUTTON_LEFT, 1, 0);
    sj_push_mouse_button(ui, (int16_t)(r.x + 20), (int16_t)(r.y + 5), SJ_BUTTON_LEFT, 0, 0);
    EXPECT(ui, SJ_CHANGE, FILES, 0);
    EXPECT(ui, SJ_SUBMIT, FILES, 0);
    sj_bind_items(ui, FILES, t_items, 3);        /* fewer items: the scroll comes back in range */
    e->top = 500;
    sj_frame(ui);
    CHECK_EQ(e->top, 0);
    sj_bind_items(ui, FILES, NULL, 0);
    sj_frame(ui);
    CHECK_EQ(sj__item_count(ui, n), 0);
    sj_bind_int(ui, FILES, NULL);
}

static void test_tabs_and_scroll(void)
{
    sj_ctx *ui = t_open(&T, &gallery_layout, 560, 420, 256);
    sj_rect first, deep, view;
    CHECK_EQ(sj_get_rect(ui, FIRST).w, 0);       /* the second page is hidden */
    CHECK(sj_get_rect(ui, SIZE).w > 0);
    sj_focus(ui, PAGES);
    t_key(ui, SJ_KEY_RIGHT, 0);
    EXPECT(ui, SJ_CHANGE, PAGES, 1);
    sj_frame(ui);
    CHECK_EQ(sj_get_rect(ui, SIZE).w, 0);
    first = sj_get_rect(ui, FIRST);
    CHECK(first.w > 0);
    view = sj__scroll_view(ui, t_node(ui, SCROLL));
    sj_push_mouse_move(ui, (int16_t)(first.x + 5), (int16_t)(first.y + 5));
    sj_push_wheel(ui, 0, 120);
    sj_frame(ui);
    CHECK(sj_get_rect(ui, FIRST).y < first.y);
    CHECK_EQ(sj__hit(ui, view.x + 2, view.y - 1) == t_node(ui, FIRST), 0);
    t_key(ui, SJ_KEY_TAB, 0);                    /* focus moves in: the area follows */
    CHECK_EQ(ui->focus, t_node(ui, DEEP));
    sj_frame(ui);
    deep = sj_get_rect(ui, DEEP);
    CHECK(deep.y >= view.y && deep.y + deep.h <= view.y + view.h);
    sj_push_wheel(ui, 0, 100000);               /* clamped at the end, padding below */
    sj_frame(ui);
    deep = sj_get_rect(ui, DEEP);
    CHECK_EQ(deep.y + deep.h + 6, view.y + view.h);
    {                                            /* a press on the bar track pages up */
        sj_rect bar = sj__scroll_track(ui, t_node(ui, SCROLL), 1);
        int before = SJ__EXT(ui, t_node(ui, SCROLL), sj__ext_scroll)->sy;
        CHECK(bar.w > 0);
        t_click_at(ui, bar.x + bar.w / 2, bar.y + 2);
        sj_frame(ui);
        CHECK(SJ__EXT(ui, t_node(ui, SCROLL), sj__ext_scroll)->sy < before);
    }
    EXPECT(ui, SJ_LAYOUT, 0, 0);                 /* one for the page and every scroll */
    EXPECT_NONE(ui);
    t_click_at(ui, sj_get_rect(ui, PAGES).x + 5, sj_get_rect(ui, PAGES).y + 5);
    EXPECT(ui, SJ_CHANGE, PAGES, 0);
    CHECK_EQ(ui->focus, t_node(ui, PAGES));
}

static void test_image_and_styles(void)
{
    static const uint32_t px[4] = { 0xFFFF0000u, 0xFFFF0000u, 0xFFFF0000u, 0xFFFF0000u };
    static const sj_image img = { 2, 2, 2, px };
    sj_ctx *ui = t_open(&T, &gallery_layout, 560, 420, 256);
    sj_rect r;
    sj_event ev;
    const sj__style *s;
    sj_bind_int(ui, PAGES, NULL);
    sj_focus(ui, PAGES);
    t_key(ui, SJ_KEY_END, 0);
    sj_set_image(ui, PICTURE, &img);
    sj_frame(ui);
    r = sj_get_rect(ui, PICTURE);
    CHECK(r.w > 0 && r.h > 0);
    CHECK_EQ(T.px[(r.y + r.h / 2) * 560 + r.x + r.w / 2] & 0xFFFFFF, 0xFF0000);
    while (sj_poll(ui, &ev)) {}
    t_click(ui, PICTURE);                        /* images take clicks, and double clicks */
    t_click_at(ui, r.x + r.w / 2, r.y + r.h / 2);
    EXPECT(ui, SJ_CLICK, PICTURE, 1);
    EXPECT(ui, SJ_CLICK, PICTURE, 1);
    t_clock += 100;
    sj_push_mouse_button(ui, (int16_t)(r.x + r.w / 2), (int16_t)(r.y + r.h / 2), SJ_BUTTON_LEFT, 1, 0);
    sj_push_mouse_button(ui, (int16_t)(r.x + r.w / 2), (int16_t)(r.y + r.h / 2), SJ_BUTTON_LEFT, 0, 0);
    EXPECT(ui, SJ_CLICK, PICTURE, 2);
    sj_set_image(ui, PICTURE, NULL);
    sj_frame(ui);
    CHECK(T.px[(r.y + r.h / 2) * 560 + r.x + r.w / 2] != 0xFF0000);

    s = sj__style_of(ui, t_node(ui, QUIT));       /* warn : danger, on top of style button */
    CHECK_EQ(s->radius, 12);
    CHECK_EQ(s->bg, ui->theme->variant[SJ_STYLE_DANGER].s.bg);
    CHECK_EQ(s->bg_hover, 0xFFE05545u);
    sj_focus(ui, PAGES);
    t_key(ui, SJ_KEY_HOME, 0);
    sj_frame(ui);
    s = sj__style_of(ui, t_node(ui, R_SMALL) - 2);  /* CARD's label */
    r = sj_get_rect(ui, CARD);
    CHECK_EQ(T.px[(r.y + 3) * 560 + r.x + r.w / 2], 0xE9EEF6);
    (void)s;
}

static void test_compiled_out(void)
{
    static const sj_node_desc nodes[] = {
        { SJ_K_WINDOW, 0, 0, 0, 0, 2, 0xFFFF, 0xFFFF, 0, 100, 100, {0, 0, 0, 0}, 0, 0, 0 },
        { SJ_K_RADIO,  0, 0, 0, 0, 2, 0,      0xFFFF, 0, -1, -1,  {0, 0, 0, 0}, 0, 0, 0 },
    };
    static const sj_layout_static L = { SJ_FORMAT_VERSION, 2, 0, nodes, NULL, "", 1, NULL, 0 };
    sj_ctx *ui = t_open(&T, NULL, 100, 100, 256);
    CHECK_EQ(sj_load_static(ui, &L), 0);         /* a radio outside a group */
    CHECK(sj_error(ui) != NULL);
}

static void test_dialog(void)
{
    static const sj_node_desc nodes[] = {
        { SJ_K_WINDOW, 0, 0, 0, 0,           4, 0xFFFF, 0xFFFF, 0,  200, 100, {0, 0, 0, 0}, 0, 0, 0 },
        { SJ_K_BUTTON, 0, 0, 0, 0,           2, 0,      0xFFFF, 11, -1, -1, {0, 0, 0, 0}, 0, 0, 0 },
        { SJ_K_DIALOG, 0, 0, 0, SJ_F_HIDDEN, 4, 0,      0xFFFF, 22, -1, -1, {8, 8, 8, 8}, 0, 0, 0 },
        { SJ_K_BUTTON, 0, 0, 0, 0,           4, 2,      0xFFFF, 33, -1, -1, {0, 0, 0, 0}, 0, 0, 0 },
    };
    static const sj_layout_static L = { SJ_FORMAT_VERSION, 4, 0, nodes, NULL, "", 1, NULL, 0 };
    sj_ctx *ui = t_open(&T, &gallery_layout, 560, 420, 256);
    uint32_t corner = T.px[5 * 560 + 5];
    sj_rect r, stay;
    CHECK_EQ(sj_get_rect(ui, CONFIRM).w, 0);
    sj_focus(ui, FILES);
    sj_show(ui, CONFIRM, 1);
    sj_frame(ui);
    r = sj_get_rect(ui, CONFIRM);
    stay = sj_get_rect(ui, STAY);
    CHECK(r.w > 0 && r.h > 0);
    CHECK_EQ(r.x, (560 - r.w) / 2);              /* centered at its measured size */
    CHECK_EQ(r.y, (420 - r.h) / 2);
    CHECK(stay.y > r.y + 16 && stay.y + stay.h <= r.y + r.h);  /* below the title */
    CHECK(T.px[5 * 560 + 5] != corner);          /* the scrim covers the window */
    CHECK_EQ(ui->focus, t_node(ui, STAY));       /* focus moves in */
    EXPECT(ui, SJ_LAYOUT, 0, 0);
    t_click(ui, R_LARGE);                         /* outside: swallowed */
    EXPECT_NONE(ui);
    t_key(ui, SJ_KEY_TAB, 0);
    CHECK_EQ(ui->focus, t_node(ui, LEAVE));
    t_key(ui, SJ_KEY_TAB, 0);                     /* Tab wraps inside the dialog */
    CHECK_EQ(ui->focus, t_node(ui, STAY));
    t_key(ui, SJ_KEY_ESCAPE, 0);                  /* the dialog's cancel, not the window's */
    EXPECT(ui, SJ_CLICK, STAY, 1);
    sj_show(ui, CONFIRM, 0);
    CHECK_EQ(ui->focus, t_node(ui, FILES));       /* and back */
    sj_frame(ui);
    CHECK_EQ(T.px[5 * 560 + 5], corner);
    EXPECT(ui, SJ_LAYOUT, 0, 0);
    t_key(ui, SJ_KEY_ESCAPE, 0);
    EXPECT(ui, SJ_CLICK, QUIT, 1);

    ui = t_open(&T, &L, 200, 100, 256);           /* no cancel button: Escape closes */
    sj_show(ui, 22, 1);
    sj_frame(ui);
    EXPECT(ui, SJ_LAYOUT, 0, 0);
    t_key(ui, SJ_KEY_ESCAPE, 0);
    EXPECT(ui, SJ_CLOSE, 22, 0);
    CHECK_EQ(ui->close_pending, 0);               /* the window stays */
    t_click(ui, 11);
    EXPECT_NONE(ui);
}

/* Field 5: password, maxlen 4, 10 chars wide. Field 6: plain. */
/* Found by the fuzzer: an empty list squeezed thinner than its border has a
   negative inner height, and its bar divided by the content, 0. Run under
   make sanitize. */
static void test_squeezed(void)
{
    static const sj_node_desc nodes[] = {
        { SJ_K_WINDOW, 0, 0, 0, 0, 2, 0xFFFF, 0xFFFF, 0, 50, 50, {0, 0, 0, 0}, 0, 0, 0 },
        { SJ_K_LIST,   0, 0, 0, 0, 2, 0,      0xFFFF, 7, -1, 1,  {0, 0, 0, 0}, 0, 1, 0 },
    };
    static const int32_t args[] = { 5 };
    static const sj_layout_static L = { SJ_FORMAT_VERSION, 2, 1, nodes, args, "", 1, NULL, 0 };
    sj_ctx *ui = t_open(&T, &L, 50, 50, 512);
    sj_frame(ui);
    CHECK(sj_error(ui) == NULL);
}

static void test_password(void)
{
    static const sj_node_desc nodes[] = {
        { SJ_K_WINDOW,    0, 0, 0, 0,             3, 0xFFFF, 0xFFFF, 0, 300, 100, {0, 0, 0, 0}, 0, 0, 0 },
        { SJ_K_TEXTFIELD, 0, 0, 0, SJ_F_PASSWORD, 2, 0,      0xFFFF, 5, -1, -1,   {0, 0, 0, 0}, 0, 2, 0 },
        { SJ_K_TEXTFIELD, 0, 0, 0, 0,             3, 0,      0xFFFF, 6, -1, -1,   {0, 0, 0, 0}, 0, 0, 0 },
    };
    static const int32_t args[] = { 4, 10 };
    static const sj_layout_static L = { SJ_FORMAT_VERSION, 3, 2, nodes, args, "", 1, NULL, 0 };
    static uint32_t snap[300 * 40];
    char pw[32] = "", plain[32] = "";
    sj_ctx *ui = t_open(&T, &L, 300, 100, 256);
    sj_target target;
    sj_rect r;
    int y;
    memset(&target, 0, sizeof target);
    target.time_ms = t_time;
    target.clip_set = t_clip_set;
    target.clip_request = t_clip_request;
    sj_set_target(ui, &target);
    sj_bind_text(ui, 5, pw, sizeof pw);
    sj_bind_text(ui, 6, plain, sizeof plain);
    sj_frame(ui);
    CHECK(ui->nodes[1].mw < ui->nodes[2].mw);     /* chars 10 against the theme's 20 */
    CHECK_EQ(ui->nodes[1].mw - 16, (ui->nodes[2].mw - 16) / 2);
    t_click(ui, 5);
    sj_push_text(ui, "hello", 5);                  /* maxlen 4 bytes */
    CHECK(!strcmp(pw, "hell"));
    sj_push_text(ui, "x", 1);
    CHECK(!strcmp(pw, "hell"));
    t_key(ui, SJ_KEY_A, SJ_MOD_CTRL | SJ_MOD_SHORTCUT);
    t_clip_which = -1;
    t_key(ui, SJ_KEY_C, SJ_MOD_CTRL | SJ_MOD_SHORTCUT);
    t_key(ui, SJ_KEY_X, SJ_MOD_CTRL | SJ_MOD_SHORTCUT);
    sj_frame(ui);
    CHECK_EQ(t_clip_which, -1);                    /* no copy, cut or PRIMARY */
    CHECK(!strcmp(pw, "hell"));
    sj_focus(ui, 0);
    sj_frame(ui);
    r = sj_get_rect(ui, 5);                        /* the same discs for any 4 characters */
    for (y = 0; y < r.h; y++) memcpy(snap + y * 300, T.px + (r.y + y) * 300 + r.x, (size_t)r.w * 4);
    strcpy(pw, "abcd");
    sj_touch(ui, 5);
    sj_frame(ui);
    for (y = 0; y < r.h; y++) CHECK(!memcmp(snap + y * 300, T.px + (r.y + y) * 300 + r.x, (size_t)r.w * 4));
    strcpy(pw, "ab");
    sj_touch(ui, 5);
    sj_frame(ui);
    for (y = 0; y < r.h && !memcmp(snap + y * 300, T.px + (r.y + y) * 300 + r.x, (size_t)r.w * 4); y++) {}
    CHECK(y < r.h);                                /* but fewer discs for fewer */
    t_drain(ui);
}

static void test_preedit(void)
{
    char buf[32] = "ab";
    sj_ctx *ui = t_open_edit(buf, sizeof buf);
    unsigned n = ui->ed.node;
    sj_rect r = sj_get_rect(ui, ID_NAME);
    uint32_t before[400];
    int k, changed = 0;
    CHECK(n != SJ__NONE);
    sj_frame(ui);
    for (k = 0; k < r.w && k < 400; k++) before[k] = T.px[(r.y + r.h / 2) * T.w + r.x + k];
    sj_push_preedit(ui, "\xE3\x81\x8B\xE3\x81\x84", 6, 3);   /* かい, caret after か */
    CHECK_EQ(ui->ed.pre_caret, 3);
    sj_frame(ui);
    for (k = 0; k < r.w && k < 400; k++) changed += before[k] != T.px[(r.y + r.h / 2) * T.w + r.x + k];
    CHECK(changed > 0);                          /* drawn, but not in the buffer */
    CHECK(!strcmp(buf, "ab"));
    sj_push_preedit(ui, "x", 1, 7);              /* the caret is clamped */
    CHECK_EQ(ui->ed.pre_caret, 1);
    sj_push_preedit(ui, NULL, 0, 0);
    sj_push_text(ui, "\xE4\xBC\x9A", 3);         /* the commit is ordinary text */
    CHECK(!strcmp(buf, "ab\xE4\xBC\x9A"));
    sj_push_preedit(ui, "y", 1, 1);
    sj_focus(ui, 0);                             /* leaving the field drops it */
    CHECK_EQ(ui->ed.pre_len, 0);
    sj_frame(ui);
}

int main(void)
{
    test_init();
    test_ids();
    test_utf8();
    test_damage();
    test_events();
    test_layout();
    test_distribute();
    test_relayout_is_local();
    test_bind_and_click();
    test_keyboard();
    test_punctuation();
    test_layout_event();
    test_select();
    test_dark();
    test_double_click();
    test_loop();
    test_idle_frame_does_nothing();
    test_typing();
    test_capacity();
    test_clipboard();
    test_scroll();
    test_font_engine();
    test_tab_and_blink();
    test_radio();
    test_dropdown();
    test_list();
    test_tabs_and_scroll();
    test_image_and_styles();
    test_compiled_out();
    test_preedit();
    test_dialog();
    test_password();
    test_squeezed();
    printf("unit: %d checks, %d failed\n", t_checks, t_fails);
    return t_fails != 0;
}
