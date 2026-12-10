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
    test_double_click();
    test_loop();
    test_idle_frame_does_nothing();
    test_typing();
    test_capacity();
    test_clipboard();
    test_scroll();
    test_font_engine();
    test_tab_and_blink();
    printf("unit: %d checks, %d failed\n", t_checks, t_fails);
    return t_fails != 0;
}
