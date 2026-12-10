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

enum { SJ__B_FREE, SJ__B_INT, SJ__B_TEXT };

/* int, like the variables apps bind (int32_t is long on some embedded toolchains) */
typedef struct sj__ext_value {
    int own;      /* the value while nothing is bound */
    int press;    /* slider: value when the drag started */
    int grab;     /* slider: pointer offset from the thumb centre, px */
} sj__ext_value;

/* sj_set_text record in the dyn pool, followed by cap bytes */
typedef struct sj__dyn {
    uint16_t cap, len, node, _pad;
} sj__dyn;

enum { SJ__SK_LABEL, SJ__SK_BUTTON, SJ__SK_CHECK, SJ__SK_SLIDER, SJ__SK_TEXTFIELD, SJ__SK_COUNT };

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

typedef struct sj__theme {
    uint32_t window_bg, ink, muted, placeholder, surface, focus, disabled_fg, disabled_bg;
    uint8_t  focus_w, focus_gap, check_size, check_gap, thumb, track_h;
    uint8_t  button_min_w, hover_k, press_k, field_chars;
    uint16_t slider_w;
    sj__style kind[SJ__SK_COUNT];
    sj__variant variant[SJ_STYLE_COUNT];
} sj__theme;

enum { SJ__OP_RECT = 1, SJ__OP_RRECT, SJ__OP_BORDER, SJ__OP_TEXT, SJ__OP_ICON,
       SJ__OP_CLIP_PUSH, SJ__OP_CLIP_POP };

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

typedef union sj__slot { sj__cmd cmd; sj__cmd_text text; } sj__slot;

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
static int      sj__edit_key(sj_ctx *c, unsigned i, int key, int mods);
static void     sj__edit_press(sj_ctx *c, unsigned i, int extend);
static void     sj__edit_drag(sj_ctx *c, unsigned i);
static void     sj__edit_middle(sj_ctx *c, unsigned i);
static void     sj__edit_wake(sj_ctx *c);
static sj_rect  sj__field_inner(sj_ctx *c, unsigned i);
static void     sj__edit_draw(sj_ctx *c, unsigned i, sj_rect inner, uint32_t fg);
static void     sj__edit_touched(sj_ctx *c, unsigned i);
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
static void     sj__w_sync(sj_ctx *c, unsigned i);
static void     sj__w_press(sj_ctx *c, unsigned i);
static void     sj__w_drag(sj_ctx *c, unsigned i);
static void     sj__w_release(sj_ctx *c, unsigned i, int inside);
static int      sj__w_key(sj_ctx *c, unsigned i, int key, int mods, int repeat);
static void     sj__w_key_up(sj_ctx *c, unsigned i);
