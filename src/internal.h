#include <string.h>

#ifndef SJ_DEBUG
#ifdef NDEBUG
#define SJ_DEBUG 0
#else
#define SJ_DEBUG 1
#endif
#endif

#if SJ_DEBUG && !defined(SJ_NO_STDIO)
#include <stdio.h>
#define SJ_LOG(...) (fprintf(stderr, "shoji: " __VA_ARGS__), (void)fputc('\n', stderr))
#else
#define SJ_LOG(...) ((void)0)
#endif

#ifndef SJ_EVENT_QUEUE
#define SJ_EVENT_QUEUE 64
#endif
#ifndef SJ_MAX_BINDINGS
#define SJ_MAX_BINDINGS 64
#endif
#ifndef SJ_MAX_DIRTY
#define SJ_MAX_DIRTY 8
#endif
#ifndef SJ_DRAWLIST_SLOTS
#define SJ_DRAWLIST_SLOTS 512
#endif
#ifndef SJ_MAX_CLIP
#define SJ_MAX_CLIP 8
#endif
#ifndef SJ_CORNER_CACHE
#define SJ_CORNER_CACHE 4
#endif
#ifndef SJ_MAX_RADIUS
#define SJ_MAX_RADIUS 32
#endif
#ifndef SJ_MAX_STYLES
#define SJ_MAX_STYLES 16
#endif
#ifndef SJ_MAX_WIDGETS
#define SJ_MAX_WIDGETS 4096
#endif
#ifndef SJ_ERRMSG_MAX
#define SJ_ERRMSG_MAX 128
#endif
#ifndef SJ_DCLICK_MS
#define SJ_DCLICK_MS 500
#endif
#ifndef SJ_UNDO_BYTES
#define SJ_UNDO_BYTES 256             /* 0 compiles undo out */
#endif
#ifndef SJ_BLINK_MS
#define SJ_BLINK_MS 530               /* 0: a solid caret, no timer */
#endif
#define SJ__BLINK_FOR_MS 10000        /* then the caret stays solid and the timer stops */
/* Widgets an app does not use can be left out: SJ_NO_TEXTFIELD, SJ_NO_SLIDER,
   SJ_NO_RADIO, SJ_NO_SCROLL, SJ_NO_LIST (list and dropdown), SJ_NO_TABS,
   SJ_NO_IMAGE, SJ_NO_DIALOG. A layout that uses one then fails to load. */

/* Logical px */
#define SJ__ROW_PAD     4             /* list row: above and below the text */
#define SJ__BAR_W       8             /* scroll bar, drawn over the content edge */
#define SJ__BAR_MIN     20            /* shortest thumb */
#define SJ__SCROLL_MIN  100           /* scroll viewport without a size */
#define SJ__LIST_W      200
#define SJ__POPUP_ROWS  8
#define SJ__TAB_PAD     12
#define SJ__WHEEL_LINES 3             /* per notch */
#define SJ__SCROLL_NEST 4             /* scroll areas nested deeper show no content */
#define SJ__DLG_MARGIN 16             /* least space around a dialog, logical px */
#define SJ__DLG_RADIUS 8

#ifndef SJ_TEXT_DEFAULT_CAP
#define SJ_TEXT_DEFAULT_CAP 64
#endif

#if (SJ_EVENT_QUEUE & (SJ_EVENT_QUEUE - 1)) != 0 || SJ_EVENT_QUEUE < 8
#error "SJ_EVENT_QUEUE must be a power of two >= 8"
#endif
#if SJ_MAX_BINDINGS > 255
#error "SJ_MAX_BINDINGS must be <= 255"
#endif
#if SJ_MAX_RADIUS > 64
#error "SJ_MAX_RADIUS must be <= 64"
#endif
#if SJ_MAX_WIDGETS > 65534
#error "SJ_MAX_WIDGETS must be <= 65534"
#endif

#define SJ__NONE 0xFFFFu
#define SJ__ALIGN 8

/* RAM per node; the matching sj_node_desc is const and may sit in ROM.
   Rects are physical px in window coordinates. ext and dyn are offsets in
   4-byte units, 0 = none. */
typedef struct sj__node {
    int16_t  x, y, w, h;
    int16_t  mw, mh;
    uint16_t state;
    uint16_t ext;
    uint16_t dyn;
    uint8_t  dirty;
    uint8_t  bind;    /* binding slot + 1 */
} sj__node;

typedef char sj__chk_node[sizeof(sj__node) == 20 ? 1 : -1];
typedef char sj__chk_desc[sizeof(sj_node_desc) == 28 ? 1 : -1];

/* Disabled is two bits so that enabling a parent leaves a child disabled on
   its own disabled. */
#define SJ__S_HIDDEN  0x01u
#define SJ__S_DIS     0x02u
#define SJ__S_DIS_INH 0x04u
#define SJ__S_SELECT  0x08u

/* Invariant: a node with any dirty bit has SJ__D_CHILD on all its ancestors. */
#define SJ__D_PAINT   0x01u
#define SJ__D_LAYOUT  0x02u
#define SJ__D_CHILD   0x04u
#define SJ__D_TOUCHED 0x08u
#define SJ__D_ARRANGE 0x10u

#define SJ__T_FOCUS     0x01u
#define SJ__T_HOVER     0x02u
#define SJ__T_CAPTURE   0x04u
#define SJ__T_CONTAINER 0x08u
#define SJ__T_INT       0x10u
#define SJ__T_TEXT      0x20u

typedef struct sj__binding {
    void    *ptr;
    size_t   size;
    int32_t  id;
    uint16_t node;
    uint8_t  kind;
    uint8_t  _pad;
} sj__binding;

enum { SJ__B_FREE, SJ__B_INT, SJ__B_TEXT, SJ__B_ITEMS };   /* ITEMS: size is the count */

/* int, like the variables apps bind (int32_t is long on some embedded toolchains) */
typedef struct sj__ext_value {
    int own;      /* the value while nothing is bound */
    int press;    /* slider: value when the drag started */
    int grab;     /* slider: pointer offset from the thumb centre, px */
} sj__ext_value;

/* own comes first in every ext with a value: sj__value_ptr reads it */
typedef struct sj__ext_scroll {
    int16_t sx, sy;                   /* px the content is shifted */
    int16_t grab;                     /* thumb drag: pointer offset in the thumb */
    uint8_t drag;                     /* 0, or 1 + axis while dragging a thumb */
    uint8_t _pad;
} sj__ext_scroll;

typedef struct sj__ext_list {
    int  own;
    int32_t top;                      /* px scrolled; lists are not limited to int16 */
    const char *const *items;         /* sj_bind_items, or NULL: the .sj items */
    int32_t count;
    int16_t hover;                    /* row under the pointer, -1 = none */
    int16_t grab;                     /* thumb drag offset, -1 = not dragging */
} sj__ext_list;

typedef struct sj__ext_tabs {
    int     own;
    int16_t hover;                    /* tab label under the pointer, -1 = none */
    int16_t shown;                    /* the page that is showing */
} sj__ext_tabs;

typedef struct sj__ext_image { const sj_image *img; } sj__ext_image;
typedef struct sj__ext_dialog { uint16_t prev; } sj__ext_dialog;   /* focus before it opened */

#define SJ__EXT(c, i, T) ((T *)(void *)((c)->ext + (size_t)(c)->nodes[i].ext * 8))

/* sj_set_text record in the dyn pool, followed by cap bytes */
typedef struct sj__dyn {
    uint16_t cap, len, node, _pad;
} sj__dyn;

enum { SJ__SK_LABEL, SJ__SK_BUTTON, SJ__SK_CHECK, SJ__SK_SLIDER, SJ__SK_TEXTFIELD, SJ__SK_LIST,
       SJ__SK_COUNT };

/* Colors are 0xAARRGGBB; sizes are logical px, scaled when read. */
typedef struct sj__style {
    uint32_t bg, bg_hover, bg_press, fg, border, accent, accent_fg;
    uint8_t  font_size, pad_x, pad_y, radius, border_w;
    uint8_t  kind, variant, used;
} sj__style;

typedef struct sj__variant {
    uint16_t  mask;
    sj__style s;
} sj__variant;

#define SJ__SF_BG        0x01u
#define SJ__SF_FG        0x02u
#define SJ__SF_BORDER    0x04u
#define SJ__SF_FONT_SIZE 0x08u
#define SJ__SF_BORDER_W  0x10u
#define SJ__SF_HOVER     0x20u
#define SJ__SF_PRESS     0x40u
#define SJ__SF_ACCENT    0x80u
#define SJ__SF_PAD       0x100u
#define SJ__SF_RADIUS    0x200u

typedef struct sj__theme {
    uint32_t window_bg, ink, muted, placeholder, surface, focus, disabled_fg, disabled_bg, scrim;
    uint8_t  focus_w, focus_gap, check_size, check_gap, thumb, track_h;
    uint8_t  button_min_w, hover_k, press_k, field_chars;
    uint16_t slider_w;
    sj__style kind[SJ__SK_COUNT];
    sj__variant variant[SJ_STYLE_COUNT];
} sj__theme;

enum { SJ__OP_RECT = 1, SJ__OP_RRECT, SJ__OP_BORDER, SJ__OP_TEXT, SJ__OP_ICON,
       SJ__OP_CLIP_PUSH, SJ__OP_CLIP_POP, SJ__OP_IMAGE };

enum { SJ__ICON_CHECK };

/* One 16-byte slot; TEXT takes a second slot for the string. Device px. */
typedef struct sj__cmd {
    uint8_t  op, a;
    uint16_t b;
    int16_t  x, y, w, h;
    uint32_t c;
} sj__cmd;

typedef struct sj__cmd_text {
    const char *s;   /* valid until the list is flushed */
    uint16_t    len;
    int16_t     base;
} sj__cmd_text;

typedef union sj__slot { sj__cmd cmd; sj__cmd_text text; const sj_image *img; } sj__slot;

typedef struct sj__raster {
    sj_surface s;
    sj_rect    clip;
    sj_rect    stack[SJ_MAX_CLIP];
    uint8_t    depth, overflow;
} sj__raster;

typedef uint32_t sj__pixel;

typedef struct sj__glyph {
    uint16_t off;
    uint8_t  w, h;
    int8_t   xoff, yoff;   /* from pen and baseline to the ink box's top-left */
    uint8_t  adv, flags;
} sj__glyph;

enum { SJ__MODE_NONE, SJ__MODE_WINDOW, SJ__MODE_OFFSCREEN };

/* Memory: [ctx | persistent tables | layout region, grows up to lo ... hi,
   scratch grows down]. Node indexes are uint16_t, SJ__NONE = no node. */
#define SJ__UNDO_RECS 16

/* Replaced [pos, pos+del) with ins bytes; data = deleted then inserted bytes at off. */
typedef struct sj__undo_rec { uint16_t pos, del, ins, off; } sj__undo_rec;

/* The focused text field's state; only one field edits at a time. Offsets are
   bytes on code point boundaries, anchor..cursor is the selection. */
typedef struct sj__edit {
    uint16_t node, cursor, anchor;
    int16_t  scroll;                  /* px the text is shifted left */
    uint8_t  caret_on, typing;        /* typing: the last undo record may grow */
    uint8_t  primary, ime_on;         /* primary: selection changed, offer it */
    uint16_t paste_node;
    uint32_t blink_next, blink_stop;  /* ms; blink_next 0 = no timer */
    sj_rect  ime_rect;
    const char *pre;                  /* IME composition, owned by the backend */
    uint16_t pre_len, pre_caret;      /* bytes */
#if SJ_UNDO_BYTES
    uint8_t      nrec, cur;           /* records below cur are undoable */
    uint16_t     used;
    sj__undo_rec rec[SJ__UNDO_RECS];
    char         bytes[SJ_UNDO_BYTES];
#endif
} sj__edit;

struct sj_ctx {
    unsigned char *base, *end, *layout_base, *lo, *hi;
    size_t peak;

    const sj_node_desc *desc;
    const int32_t      *args;
    const char         *strings;
    uint32_t            strings_size;
    uint16_t            n_args;
    uint16_t            n;
    sj__node           *nodes;
    uint16_t           *idmap;        /* node + 1, 0 = empty */
    uint32_t            idmap_mask;
    unsigned char      *ext;
    unsigned char      *dyn;          /* records run up to lo */
    uint8_t             layout_pending;
    uint8_t             moved;        /* a rect changed since the last SJ_LAYOUT */

    sj_event    *ev;
    uint32_t     ev_head, ev_tail;
    sj__binding *binds;
    sj_rect      damage[SJ_MAX_DIRTY]; /* pairwise disjoint */
    int          n_damage;
    sj__slot    *dl;
    int          dl_n;
    sj_rect      dl_cull;
    sj__raster   r;
    unsigned char *corner;
    uint8_t      corner_r[SJ_CORNER_CACHE], corner_age[SJ_CORNER_CACHE];
    uint8_t      corner_clock;
    sj__style    styles[SJ_MAX_STYLES];
    const sj__theme *theme;
    sj_font          font;                 /* advance NULL: the bitmap font */

    uint16_t hot, active, focus;
    uint8_t  focus_visible, key_press, move_pending, mouse_in;
    int16_t  mx, my;
    int16_t  click_x, click_y;
    uint32_t click_time;
    int      clicks;
    int      mods;
    sj__edit ed;
    uint8_t  win_active, cursor;
    uint16_t popup;                   /* the dropdown whose list is open, or SJ__NONE */
    sj_rect  popup_r;
    int32_t  popup_top;               /* px scrolled */
    int16_t  popup_hover;             /* highlighted row */
    const sj_style_desc *user_styles;
    uint16_t n_user_styles;

    uint8_t    mode, open, quit;
    uint8_t    close_pending;         /* 1 queued, 2 polled */
    int16_t    win_w, win_h;          /* physical px */
    uint16_t   scale;                 /* 256 = 1x */
    int16_t    min_w, min_h;          /* physical px, last sent to the backend */
    sj_surface fb;
    sj_target  target;

    sj_stats stats;
    char     err[SJ_ERRMSG_MAX];
    uint8_t  has_err;
};

#define SJ__MIN(a, b) ((a) < (b) ? (a) : (b))
#define SJ__MAX(a, b) ((a) > (b) ? (a) : (b))

static const sj__theme *sj__theme_default(void);
static const sj__theme *sj__theme_for(const sj_node_desc *window);

static int16_t  sj__c16(int v);
static int      sj__px(const sj_ctx *c, int logical);
static int      sj__zoom(const sj_ctx *c);
static void     sj__error(sj_ctx *c, const char *fmt, const char *s, long v);
static void    *sj__alloc_layout(sj_ctx *c, size_t n);
static void    *sj__alloc_scratch(sj_ctx *c, size_t n);
static uint16_t sj__find(const sj_ctx *c, int id);
static void     sj__mark(sj_ctx *c, unsigned i, unsigned bits);
static void     sj__mark_layout(sj_ctx *c, unsigned i);
static void     sj__damage(sj_ctx *c, sj_rect r);
static void     sj__damage_node(sj_ctx *c, unsigned i);
static int      sj__outset(const sj_ctx *c);
static void     sj__emit(sj_ctx *c, int type, int id, int value, int mods);
static const char *sj__node_text(const sj_ctx *c, unsigned i, int *len);
static int     *sj__value_ptr(sj_ctx *c, unsigned i);
static int      sj__disabled(const sj_ctx *c, unsigned i);
static void     sj__set_hot(sj_ctx *c, uint16_t n);
static void     sj__set_focus(sj_ctx *c, uint16_t n, int visible);
static uint32_t sj__now(sj_ctx *c);
static void     sj__edit_focus(sj_ctx *c, uint16_t from, uint16_t to, int keyboard);
#ifndef SJ_NO_TEXTFIELD
static int      sj__edit_key(sj_ctx *c, unsigned i, int key, int mods);
static void     sj__edit_press(sj_ctx *c, unsigned i, int extend);
static void     sj__edit_drag(sj_ctx *c, unsigned i);
static sj_rect  sj__field_inner(sj_ctx *c, unsigned i);
static int      sj__field_arg(const sj_ctx *c, unsigned i, unsigned k);
static void     sj__field_draw_text(sj_ctx *c, unsigned i, sj_rect in, int fp, int x, uint32_t fg,
                                    const char *s, int n);
static void     sj__edit_draw(sj_ctx *c, unsigned i, sj_rect inner, uint32_t fg);
static void     sj__edit_touched(sj_ctx *c, unsigned i);
#endif
static void     sj__edit_middle(sj_ctx *c, unsigned i);
static void     sj__edit_wake(sj_ctx *c);
static int32_t  sj__edit_frame(sj_ctx *c);
static sj_rect  sj__node_rect(const sj_ctx *c, unsigned i);
static sj_rect  sj__intersect(sj_rect a, sj_rect b);
static sj_rect  sj__inflate(sj_rect r, int d);
static int32_t  sj__area(sj_rect r);

static int      sj__utf8_next(const char *s, int len, int *i);
static const sj__glyph *sj__glyph_for(int cp);
static int      sj__text_width(const sj_ctx *c, int px, const char *s, int len);
static int      sj__advance(const sj_ctx *c, int px, int cp);
static int      sj__line_height(const sj_ctx *c, int px);
static int      sj__ascent(const sj_ctx *c, int px);

static void     sj__layout(sj_ctx *c);

static void     sj__render(sj_ctx *c);
static void     sj__dl_rect(sj_ctx *c, sj_rect r, uint32_t color);
static void     sj__dl_rrect(sj_ctx *c, sj_rect r, int radius, uint32_t color);
static void     sj__dl_border(sj_ctx *c, sj_rect r, int radius, int thick, uint32_t color);
static void     sj__dl_text(sj_ctx *c, sj_rect box, int px, int base, uint32_t color,
                            const char *s, int len);
static void     sj__dl_icon(sj_ctx *c, sj_rect r, int icon, uint32_t color);
static void     sj__dl_clip_push(sj_ctx *c, sj_rect r);
static void     sj__dl_clip_pop(sj_ctx *c);

static unsigned sj__traits(unsigned kind);
static void     sj__w_init(sj_ctx *c, unsigned i);
static void     sj__w_measure(sj_ctx *c, unsigned i, int *w, int *h);
static void     sj__w_draw(sj_ctx *c, unsigned i);
static void     sj__draw_select(sj_ctx *c, unsigned i);
static void     sj__w_sync(sj_ctx *c, unsigned i);
static void     sj__w_press(sj_ctx *c, unsigned i);
static void     sj__w_drag(sj_ctx *c, unsigned i);
static void     sj__w_release(sj_ctx *c, unsigned i, int inside);
static int      sj__w_key(sj_ctx *c, unsigned i, int key, int mods, int repeat);
static void     sj__w_key_up(sj_ctx *c, unsigned i);
static int      sj__w_wheel(sj_ctx *c, unsigned i, int dx, int dy);
static void     sj__w_hover(sj_ctx *c, unsigned i);
static void     sj__place(sj_ctx *c, unsigned i, int x, int y, int w, int h);
#ifndef SJ_NO_SCROLL
static void     sj__scroll_measure(sj_ctx *c, unsigned i, int *w, int *h);
static void     sj__scroll_arrange(sj_ctx *c, unsigned i);
static sj_rect  sj__scroll_view(const sj_ctx *c, unsigned i);
static int      sj__scroll_bar_at(const sj_ctx *c, unsigned i, int x, int y);
static void     sj__scroll_bars(sj_ctx *c, unsigned i);
static void     sj__scroll_to(sj_ctx *c, unsigned n);
#endif
#ifndef SJ_NO_DIALOG
static void     sj__dialog_measure(sj_ctx *c, unsigned i, int *w, int *h);
static int      sj__dialog_title_h(sj_ctx *c, unsigned i);
static void     sj__dialog_place(sj_ctx *c);
static void     sj__dialog_shown(sj_ctx *c, unsigned i, int on);
#endif
#ifndef SJ_NO_TABS
static void     sj__tabs_measure(sj_ctx *c, unsigned i, int *w, int *h);
static void     sj__tabs_arrange(sj_ctx *c, unsigned i);
#endif
#ifndef SJ_NO_LIST
static void     sj__popup_close(sj_ctx *c);
static void     sj__popup_draw(sj_ctx *c);
static void     sj__popup_move(sj_ctx *c);
static void     sj__popup_wheel(sj_ctx *c, int dy);
static int      sj__popup_row_at(sj_ctx *c, int x, int y);
static void     sj__popup_pick(sj_ctx *c, int k);
static int      sj__dropdown_key(sj_ctx *c, unsigned i, int key, int mods, int repeat);
#endif
