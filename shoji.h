/* shoji.h - a small retained-mode UI library in C99 - MIT-0
 *
 * Generated from src/ by tools/amalgamate.sh. Edit the files in src/.
 *
 * In exactly one C file:
 *     #define SHOJI_IMPLEMENTATION
 *     #include "shoji.h"
 */
#ifndef SHOJI_H
#define SHOJI_H

#include <stddef.h>
#include <stdint.h>

#ifndef SJ_API
#define SJ_API extern
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* ===== App API ======================================================== */

typedef struct sj_ctx sj_ctx;
typedef struct sj_image sj_image;

typedef struct sj_event {
    int type;   /* SJ_CLICK, SJ_CHANGE, SJ_SUBMIT, SJ_KEY, SJ_CLOSE, SJ_WAKE,   *
                 * SJ_LAYOUT: some sj_get_rect changed (moved, resized, shown) */
    int id;     /* which widget (the enum from your .sj.h); 0 = the window,    *
                 * or a dialog's ID: SJ_CLOSE on Escape when it has no cancel   */
    int value;  /* new value, click count, or key code (SJ_KEY_*)              */
    int mods;   /* SJ_MOD_SHIFT | SJ_MOD_CTRL | SJ_MOD_ALT | SJ_MOD_CMD        */
} sj_event;

enum { SJ_CLICK = 1, SJ_CHANGE, SJ_SUBMIT, SJ_KEY, SJ_CLOSE, SJ_WAKE, SJ_LAYOUT };
enum { SJ_MOD_SHIFT = 1, SJ_MOD_CTRL = 2, SJ_MOD_ALT = 4, SJ_MOD_CMD = 8 };

enum {
    SJ_KEY_NONE, SJ_KEY_TAB, SJ_KEY_ENTER, SJ_KEY_ESCAPE, SJ_KEY_BACKSPACE,
    SJ_KEY_DELETE, SJ_KEY_INSERT, SJ_KEY_LEFT, SJ_KEY_RIGHT, SJ_KEY_UP,
    SJ_KEY_DOWN, SJ_KEY_HOME, SJ_KEY_END, SJ_KEY_PAGE_UP, SJ_KEY_PAGE_DOWN,
    SJ_KEY_SPACE,
    SJ_KEY_A, SJ_KEY_B, SJ_KEY_C, SJ_KEY_D, SJ_KEY_E, SJ_KEY_F, SJ_KEY_G,
    SJ_KEY_H, SJ_KEY_I, SJ_KEY_J, SJ_KEY_K, SJ_KEY_L, SJ_KEY_M, SJ_KEY_N,
    SJ_KEY_O, SJ_KEY_P, SJ_KEY_Q, SJ_KEY_R, SJ_KEY_S, SJ_KEY_T, SJ_KEY_U,
    SJ_KEY_V, SJ_KEY_W, SJ_KEY_X, SJ_KEY_Y, SJ_KEY_Z,
    SJ_KEY_0, SJ_KEY_1, SJ_KEY_2, SJ_KEY_3, SJ_KEY_4, SJ_KEY_5, SJ_KEY_6,
    SJ_KEY_7, SJ_KEY_8, SJ_KEY_9,
    SJ_KEY_F1, SJ_KEY_F2, SJ_KEY_F3, SJ_KEY_F4, SJ_KEY_F5, SJ_KEY_F6,
    SJ_KEY_F7, SJ_KEY_F8, SJ_KEY_F9, SJ_KEY_F10, SJ_KEY_F11, SJ_KEY_F12,
    /* the keys of US punctuation: SJ_KEY_SLASH is also Shift+/ (?) */
    SJ_KEY_MINUS, SJ_KEY_EQUAL, SJ_KEY_LEFT_BRACKET, SJ_KEY_RIGHT_BRACKET, SJ_KEY_BACKSLASH,
    SJ_KEY_SEMICOLON, SJ_KEY_APOSTROPHE, SJ_KEY_GRAVE, SJ_KEY_COMMA, SJ_KEY_PERIOD, SJ_KEY_SLASH
};

/* every program */
SJ_API sj_ctx *sj_init(void *mem, size_t size);   /* NULL if mem is too small   */
SJ_API int     sj_load(sj_ctx *ui, const char *path); /* 1 ok, 0 failed (sj_error) */
SJ_API int     sj_wait(sj_ctx *ui);               /* draw, then sleep until something
                                                     happens; 0 when the window was
                                                     closed or sj_quit was called */
SJ_API int     sj_poll(sj_ctx *ui, sj_event *ev); /* 1 = got an event, 0 = none  */

/* binding: the widget reads and writes your variable */
SJ_API void sj_bind_int (sj_ctx *ui, int id, int *value);  /* checkbox, slider, radio group,
                                                             list, dropdown, tabs */
SJ_API void sj_bind_text(sj_ctx *ui, int id, char *buf, size_t size); /* text field, label */
SJ_API void sj_bind_items(sj_ctx *ui, int id, const char *const *items, int count);
                                                  /* list, dropdown: read, not copied */
SJ_API void sj_touch    (sj_ctx *ui, int id);     /* "I changed the bound variable" */

/* acting on a widget */
SJ_API void sj_set_text(sj_ctx *ui, int id, const char *text); /* id 0: window title */
SJ_API void sj_set_image(sj_ctx *ui, int id, const sj_image *img); /* kept, not copied; clicks */
SJ_API void sj_show    (sj_ctx *ui, int id, int on); /* also opens and closes dialogs */
SJ_API void sj_enable  (sj_ctx *ui, int id, int on);
SJ_API void sj_focus   (sj_ctx *ui, int id);      /* 0 clears the focus           */
SJ_API void sj_select  (sj_ctx *ui, int id, int on); /* a ring in the style's accent */

/* the rest */
SJ_API void        sj_wake (sj_ctx *ui);          /* the only thread-safe call    */
SJ_API void        sj_quit (sj_ctx *ui);          /* next sj_wait returns 0       */
SJ_API const char *sj_error(sj_ctx *ui);          /* last error, NULL if none     */

/* ===== Advanced API =================================================== */

typedef struct sj_rect { int16_t x, y, w, h; } sj_rect;

/* Pixels are 0xAARRGGBB, not premultiplied; stride in pixels. */
struct sj_image {
    int32_t         w, h, stride;
    const uint32_t *pixels;
};

/* A layout as sj2c emits it: nodes in preorder, so the children of node i
   are i+1 .. end-1. Sizes are logical px. */
typedef struct sj_node_desc {
    uint8_t  kind, style, grow, align;
    uint16_t flags;
    uint16_t end;
    uint16_t parent;    /* 0xFFFF for the root */
    uint16_t text;      /* offset into strings, 0xFFFF = none */
    int32_t  id;        /* 0 = anonymous */
    int16_t  w, h;      /* or SJ_AUTO, SJ_FILL */
    uint8_t  pad[4];    /* top right bottom left */
    uint8_t  gap;
    uint8_t  nargs;
    uint16_t args;
} sj_node_desc;

/* A style from a .sj file: fields with their SJ_S_* bit set replace the
   theme's, on top of the built-in variant base. Colors are 0xAARRGGBB. */
typedef struct sj_style_desc {
    uint8_t  base;      /* SJ_STYLE_*, 0 = none */
    uint8_t  font_size, pad_x, pad_y, radius, border_w;
    uint16_t set;
    uint32_t bg, bg_hover, bg_press, fg, border, accent;
} sj_style_desc;

enum { SJ_S_BG = 1, SJ_S_FG = 2, SJ_S_BORDER = 4, SJ_S_FONT_SIZE = 8, SJ_S_BORDER_W = 16,
       SJ_S_HOVER = 32, SJ_S_PRESS = 64, SJ_S_ACCENT = 128, SJ_S_PAD = 256, SJ_S_RADIUS = 512 };

typedef struct sj_layout_static {
    uint16_t             version;
    uint16_t             n_nodes;
    uint16_t             n_args;
    const sj_node_desc  *nodes;
    const int32_t       *args;
    const char          *strings;
    uint32_t             strings_size;
    const sj_style_desc *styles;      /* node style SJ_STYLE_COUNT + k is styles[k] */
    uint16_t             n_styles;
} sj_layout_static;

#define SJ_FORMAT_VERSION 2

enum {
    SJ_K_WINDOW, SJ_K_COLUMN, SJ_K_ROW, SJ_K_SPACER, SJ_K_LABEL, SJ_K_BUTTON,
    SJ_K_CHECKBOX, SJ_K_SLIDER, SJ_K_TEXTFIELD, SJ_K_RADIOGROUP, SJ_K_RADIO,
    SJ_K_SEPARATOR, SJ_K_SCROLL, SJ_K_LIST, SJ_K_DROPDOWN, SJ_K_TABS, SJ_K_TAB,
    SJ_K_IMAGE, SJ_K_DIALOG, SJ_K_COUNT
};
/* Args after the min/max ones, if any:
   slider min max step [value]; radio [value]; list rows item...; dropdown item...;
   text field [maxlen [chars]] (0: no limit, the theme's width)
   (items are offsets into strings) */

enum { SJ_STYLE_NONE, SJ_STYLE_PRIMARY, SJ_STYLE_DANGER, SJ_STYLE_FLAT,
       SJ_STYLE_MUTED, SJ_STYLE_TITLE, SJ_STYLE_COUNT };

/* SJ_A_DEFAULT is start on the main axis and stretch on the cross axis. */
enum { SJ_A_DEFAULT, SJ_A_START, SJ_A_CENTER, SJ_A_END, SJ_A_STRETCH, SJ_A_BETWEEN };
#define SJ_AL(main, cross) ((uint8_t)((main) | ((cross) << 3)))

#define SJ_F_HIDDEN   0x0001u
#define SJ_F_DISABLED 0x0002u
#define SJ_F_MINMAX   0x0004u  /* args start with min_w min_h max_w max_h */
#define SJ_F_CHECKED  0x0008u
#define SJ_F_DEFAULT  0x0010u
#define SJ_F_CANCEL   0x0020u
#define SJ_F_NOTAB    0x0040u
#define SJ_F_NORESIZE 0x0080u
#define SJ_F_SELF(a)  ((uint16_t)((a) << 8))
#define SJ_F_SCROLL_X 0x0800u  /* scroll: horizontal          */
#define SJ_F_SCROLL_Y 0x1000u  /* scroll: vertical            */
#define SJ_F_ROW      0x2000u  /* radio group: side by side   */
#define SJ_F_PASSWORD 0x4000u  /* text field: shows discs     */
#define SJ_F_DARK     0x8000u  /* window: the dark theme      */

#define SJ_AUTO (-1)
#define SJ_FILL (-2)

typedef struct sj_stats {
    size_t   mem_size, mem_used, mem_peak;   /* bytes */
    unsigned nodes;
    unsigned long frames, rects, pixels;     /* pixels: area of rendered damage */
    unsigned long measured, arranged;
} sj_stats;

SJ_API int     sj_load_static(sj_ctx *ui, const sj_layout_static *layout);
SJ_API int     sj_id_of(const char *name);          /* same hash as sj2c */
SJ_API sj_rect sj_get_rect(sj_ctx *ui, int id);     /* physical px; empty if hidden or absent */
SJ_API void    sj_cancel_close(sj_ctx *ui);         /* while handling SJ_CLOSE */
SJ_API void    sj_stats_get(sj_ctx *ui, sj_stats *out);

#ifdef __cplusplus
}
#endif
#endif /* SHOJI_H */

/* ===== Backend API: only for writing a platform backend ================= */
#if (defined(SJ_BACKEND_API) || defined(SHOJI_IMPLEMENTATION)) && !defined(SHOJI__BACKEND_H)
#define SHOJI__BACKEND_H
#ifdef __cplusplus
extern "C" {
#endif

/* Pixel (x, y) of the window is at
   (uint8_t *)pixels + (y - y0) * stride + (x - x0) * 4  (0x00RRGGBB, native order) */
typedef struct sj_surface {
    void    *pixels;
    int32_t  stride;
    int16_t  x0, y0, w, h;
} sj_surface;

typedef struct sj_plat_window {
    const char *title;       /* UTF-8 */
    int16_t     w, h;        /* logical px */
    int16_t     min_w, min_h;
    uint8_t     resizable;
} sj_plat_window;

enum { SJ_BUTTON_LEFT = 1, SJ_BUTTON_MIDDLE, SJ_BUTTON_RIGHT };
enum { SJ_CLIP_CLIPBOARD, SJ_CLIP_PRIMARY };
enum { SJ_CURSOR_ARROW, SJ_CURSOR_TEXT };
enum { SJ_MOD_SHORTCUT = 16,   /* Ctrl on X11, Cmd on macOS    */
       SJ_MOD_WORD     = 32 }; /* Ctrl on X11, Option on macOS */

/* Defined by the backend (shoji_x11.h, shoji_cocoa.h). Sizes are logical px. */
#ifndef SJ_NO_BACKEND
SJ_API int      sj_plat_open        (sj_ctx *ui, const sj_plat_window *win);
SJ_API void     sj_plat_close       (sj_ctx *ui);
SJ_API void     sj_plat_set_title   (sj_ctx *ui, const char *utf8);
SJ_API void     sj_plat_set_min_size(sj_ctx *ui, int16_t w, int16_t h);
SJ_API void     sj_plat_wait        (sj_ctx *ui, int32_t timeout_ms);
SJ_API void     sj_plat_wake        (sj_ctx *ui);
SJ_API uint32_t sj_plat_time_ms     (sj_ctx *ui);
SJ_API void     sj_plat_present     (sj_ctx *ui, const sj_rect *rects, int n);
SJ_API void     sj_plat_set_cursor  (sj_ctx *ui, int cursor);
SJ_API void     sj_plat_clip_set    (sj_ctx *ui, int which, const char *utf8, int len); /* copies */
SJ_API void     sj_plat_clip_request(sj_ctx *ui, int which); /* answer later: sj_push_paste */
SJ_API void     sj_plat_ime         (sj_ctx *ui, int on, sj_rect caret); /* off discards
                                                                           any composition */
#endif

/* Called by the backend. Positions are physical px; each call is handled at once. */
SJ_API void    sj_push_resize      (sj_ctx *ui, int16_t w, int16_t h, uint16_t scale256,
                                    const sj_surface *fb);
SJ_API void    sj_push_expose      (sj_ctx *ui, sj_rect r);
SJ_API void    sj_push_mouse_move  (sj_ctx *ui, int16_t x, int16_t y);
SJ_API void    sj_push_mouse_button(sj_ctx *ui, int16_t x, int16_t y, int button,
                                    int down, int mods);
SJ_API void    sj_push_mouse_leave (sj_ctx *ui);
SJ_API void    sj_push_wheel       (sj_ctx *ui, int dx, int dy); /* 120 per notch;
                                                     dy > 0 scrolls down */
SJ_API void    sj_push_key         (sj_ctx *ui, int key, int mods,
                                    int state); /* 0 up, 1 down, 2 repeat */
SJ_API void    sj_push_text        (sj_ctx *ui, const char *utf8, int len); /* typed */
SJ_API void    sj_push_paste       (sj_ctx *ui, const char *utf8, int len);
SJ_API void    sj_push_preedit     (sj_ctx *ui, const char *utf8, int len, int caret);
                                    /* IME composition shown at the caret, not yet text;
                                       kept until the next call; len 0 ends it */
SJ_API void    sj_push_focus       (sj_ctx *ui, int focused);
SJ_API void    sj_push_close       (sj_ctx *ui);
SJ_API void    sj_push_wake        (sj_ctx *ui);
SJ_API int32_t sj_frame            (sj_ctx *ui); /* lay out, render, present;
                                                    ms until the next timer or -1 */

/* A font engine, such as the TrueType one in shoji_tt.h. Sizes are device px;
   without one, text uses the built-in 6x13 bitmap font. */
typedef struct sj_glyph {
    const uint8_t *a;        /* 8-bit coverage, row by row */
    int32_t        stride;
    int16_t        x, y, w, h; /* box from the pen on the baseline; y < 0 is above */
} sj_glyph;

typedef struct sj_font {
    void  *user;
    void (*metrics)(void *user, int px, int *ascent, int *line_height);
    int  (*advance)(void *user, int px, int cp);
    int  (*glyph)(void *user, int px, int cp, sj_glyph *out); /* 0: no ink */
} sj_font;

SJ_API void sj_set_font(sj_ctx *ui, const sj_font *font); /* NULL: the bitmap font */

/* Offscreen target: render into a caller buffer instead of a window (tests,
   embedded). Set it before the first sj_wait, then hand over the buffer with
   sj_push_resize. Every hook may be NULL. */
typedef struct sj_target {
    void     (*push)(void *user, int x, int y, int w, int h,
                     const void *pixels, int stride);   /* a rendered rect */
    void     (*wait)(void *user, int32_t timeout_ms);   /* sleep, push input */
    void     (*wake)(void *user);                       /* thread-safe */
    uint32_t (*time_ms)(void *user);
    void     (*clip_set)(void *user, int which, const char *utf8, int len);
    void     (*clip_request)(void *user, int which);
    void      *user;
} sj_target;

SJ_API void sj_set_target(sj_ctx *ui, const sj_target *target);

#ifdef __cplusplus
}
#endif
#endif /* SHOJI__BACKEND_H */

/* ===== Implementation ================================================= */
#if defined(SHOJI_IMPLEMENTATION) && !defined(SHOJI__IMPLEMENTED)
#define SHOJI__IMPLEMENTED
/* ---- src/internal.h ---- */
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
/* ---- src/font.c ---- */
/* Built-in data: the misc-fixed 6x13 bitmap font and the icon masks. */

/* misc-fixed 6x13 ("-Misc-Fixed-Medium-R-SemiCondensed--13-120-75-75-C-60-ISO10646-1"),
 * public domain. U+0020-007E, U+00A0-00FF, U+FFFD, cropped to the ink box, 1 bit per pixel. */
static const uint8_t sj__font6x13_bits[1546] = {
    0x80,0x80,0x80,0x80,0x80,0x80,0x80,0x00,0x80,0xa0,0xa0,0xa0,0x50,0x50,0xf8,0x50,
    0xf8,0x50,0x50,0x20,0x78,0xa0,0xa0,0x70,0x28,0x28,0xf0,0x20,0x48,0xa8,0x50,0x10,
    0x20,0x40,0x50,0xa8,0x90,0x40,0xa0,0xa0,0x40,0xa0,0x98,0x90,0x68,0x80,0x80,0x80,
    0x20,0x40,0x40,0x80,0x80,0x80,0x80,0x80,0x40,0x40,0x20,0x80,0x40,0x40,0x20,0x20,
    0x20,0x20,0x20,0x40,0x40,0x80,0x20,0xa8,0x70,0xa8,0x20,0x20,0x20,0xf8,0x20,0x20,
    0x60,0x40,0x80,0xf8,0x40,0xe0,0x40,0x08,0x08,0x10,0x10,0x20,0x40,0x40,0x80,0x80,
    0x20,0x50,0x88,0x88,0x88,0x88,0x88,0x50,0x20,0x20,0x60,0xa0,0x20,0x20,0x20,0x20,
    0x20,0xf8,0x70,0x88,0x88,0x08,0x10,0x20,0x40,0x80,0xf8,0xf8,0x08,0x10,0x20,0x70,
    0x08,0x08,0x88,0x70,0x10,0x10,0x30,0x50,0x50,0x90,0xf8,0x10,0x10,0xf8,0x80,0x80,
    0xb0,0xc8,0x08,0x08,0x88,0x70,0x70,0x88,0x80,0x80,0xf0,0x88,0x88,0x88,0x70,0xf8,
    0x08,0x10,0x10,0x20,0x20,0x40,0x40,0x40,0x70,0x88,0x88,0x88,0x70,0x88,0x88,0x88,
    0x70,0x70,0x88,0x88,0x88,0x78,0x08,0x08,0x88,0x70,0x40,0xe0,0x40,0x00,0x00,0x40,
    0xe0,0x40,0x40,0xe0,0x40,0x00,0x00,0x60,0x40,0x80,0x08,0x10,0x20,0x40,0x80,0x40,
    0x20,0x10,0x08,0xf8,0x00,0x00,0xf8,0x80,0x40,0x20,0x10,0x08,0x10,0x20,0x40,0x80,
    0x70,0x88,0x88,0x08,0x10,0x20,0x20,0x00,0x20,0x70,0x88,0x88,0x98,0xa8,0xa8,0xb0,
    0x80,0x78,0x20,0x50,0x88,0x88,0x88,0xf8,0x88,0x88,0x88,0xf0,0x48,0x48,0x48,0x70,
    0x48,0x48,0x48,0xf0,0x70,0x88,0x80,0x80,0x80,0x80,0x80,0x88,0x70,0xf0,0x48,0x48,
    0x48,0x48,0x48,0x48,0x48,0xf0,0xf8,0x80,0x80,0x80,0xf0,0x80,0x80,0x80,0xf8,0xf8,
    0x80,0x80,0x80,0xf0,0x80,0x80,0x80,0x80,0x70,0x88,0x80,0x80,0x80,0x98,0x88,0x88,
    0x70,0x88,0x88,0x88,0x88,0xf8,0x88,0x88,0x88,0x88,0xe0,0x40,0x40,0x40,0x40,0x40,
    0x40,0x40,0xe0,0x38,0x10,0x10,0x10,0x10,0x10,0x10,0x90,0x60,0x88,0x88,0x90,0xa0,
    0xc0,0xa0,0x90,0x88,0x88,0x80,0x80,0x80,0x80,0x80,0x80,0x80,0x80,0xf8,0x88,0x88,
    0xd8,0xa8,0xa8,0x88,0x88,0x88,0x88,0x88,0xc8,0xc8,0xa8,0xa8,0x98,0x98,0x88,0x88,
    0x70,0x88,0x88,0x88,0x88,0x88,0x88,0x88,0x70,0xf0,0x88,0x88,0x88,0xf0,0x80,0x80,
    0x80,0x80,0x70,0x88,0x88,0x88,0x88,0x88,0x88,0xa8,0x70,0x08,0xf0,0x88,0x88,0x88,
    0xf0,0xa0,0x90,0x88,0x88,0x70,0x88,0x80,0x80,0x70,0x08,0x08,0x88,0x70,0xf8,0x20,
    0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x88,0x88,0x88,0x88,0x88,0x88,0x88,0x88,0x70,
    0x88,0x88,0x88,0x88,0x50,0x50,0x50,0x20,0x20,0x88,0x88,0x88,0x88,0xa8,0xa8,0xa8,
    0xa8,0x50,0x88,0x88,0x50,0x50,0x20,0x50,0x50,0x88,0x88,0x88,0x88,0x50,0x50,0x20,
    0x20,0x20,0x20,0x20,0xf8,0x08,0x10,0x10,0x20,0x40,0x40,0x80,0xf8,0xe0,0x80,0x80,
    0x80,0x80,0x80,0x80,0x80,0x80,0x80,0xe0,0x80,0x80,0x40,0x40,0x20,0x10,0x10,0x08,
    0x08,0xe0,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0x20,0xe0,0x20,0x50,0x88,0xf8,
    0x80,0x40,0x70,0x08,0x78,0x88,0x98,0x68,0x80,0x80,0x80,0xf0,0x88,0x88,0x88,0x88,
    0xf0,0x70,0x88,0x80,0x80,0x88,0x70,0x08,0x08,0x08,0x78,0x88,0x88,0x88,0x88,0x78,
    0x70,0x88,0xf8,0x80,0x88,0x70,0x30,0x48,0x40,0x40,0xf0,0x40,0x40,0x40,0x40,0x70,
    0x88,0x88,0x88,0x78,0x08,0x88,0x70,0x80,0x80,0x80,0xb0,0xc8,0x88,0x88,0x88,0x88,
    0x40,0x00,0xc0,0x40,0x40,0x40,0x40,0xe0,0x10,0x00,0x30,0x10,0x10,0x10,0x10,0x90,
    0x90,0x60,0x80,0x80,0x80,0x90,0xa0,0xc0,0xa0,0x90,0x88,0xc0,0x40,0x40,0x40,0x40,
    0x40,0x40,0x40,0xe0,0xd0,0xa8,0xa8,0xa8,0xa8,0x88,0xb0,0xc8,0x88,0x88,0x88,0x88,
    0x70,0x88,0x88,0x88,0x88,0x70,0xf0,0x88,0x88,0x88,0xf0,0x80,0x80,0x80,0x78,0x88,
    0x88,0x88,0x78,0x08,0x08,0x08,0xb0,0xc8,0x80,0x80,0x80,0x80,0x70,0x88,0x60,0x10,
    0x88,0x70,0x40,0x40,0xf0,0x40,0x40,0x40,0x48,0x30,0x88,0x88,0x88,0x88,0x98,0x68,
    0x88,0x88,0x88,0x50,0x50,0x20,0x88,0x88,0xa8,0xa8,0xa8,0x50,0x88,0x50,0x20,0x20,
    0x50,0x88,0x88,0x88,0x88,0x98,0x68,0x08,0x88,0x70,0xf8,0x10,0x20,0x40,0x80,0xf8,
    0x18,0x20,0x20,0x20,0x20,0xc0,0x20,0x20,0x20,0x20,0x18,0x80,0x80,0x80,0x80,0x80,
    0x80,0x80,0x80,0x80,0xc0,0x20,0x20,0x20,0x20,0x18,0x20,0x20,0x20,0x20,0xc0,0x48,
    0xa8,0x90,0x80,0x00,0x80,0x80,0x80,0x80,0x80,0x80,0x80,0x20,0x70,0xa8,0xa0,0xa0,
    0xa8,0x70,0x20,0x30,0x48,0x40,0x40,0xe0,0x40,0x40,0x48,0xb0,0x88,0x70,0x50,0x50,
    0x70,0x88,0x88,0x88,0x50,0x50,0xf8,0x20,0xf8,0x20,0x20,0x80,0x80,0x80,0x80,0x00,
    0x80,0x80,0x80,0x80,0x60,0x90,0x80,0x60,0x90,0x90,0x60,0x10,0x90,0x60,0xa0,0xa0,
    0x70,0x88,0xa8,0xd8,0xc8,0xd8,0xa8,0x88,0x70,0x70,0x08,0x78,0x88,0x78,0x00,0xf8,
    0x28,0x50,0xa0,0xa0,0x50,0x28,0xf8,0x08,0x08,0xe0,0x70,0x88,0xe8,0xd8,0xd8,0xe8,
    0xd8,0x88,0x70,0xf8,0x60,0x90,0x90,0x60,0x20,0x20,0xf8,0x20,0x20,0x00,0xf8,0x40,
    0xa0,0x20,0x40,0xe0,0x40,0xa0,0x40,0x20,0xc0,0x40,0x80,0x88,0x88,0x88,0x88,0x98,
    0xe8,0x80,0x80,0x78,0xe8,0xe8,0xe8,0xe8,0x68,0x28,0x28,0x28,0xc0,0x40,0x80,0x40,
    0xc0,0x40,0x40,0xe0,0x70,0x88,0x88,0x88,0x70,0x00,0xf8,0xa0,0x50,0x28,0x28,0x50,
    0xa0,0x40,0xc0,0x40,0x40,0xe0,0x08,0x18,0x28,0x38,0x08,0x40,0xc0,0x40,0x40,0xe0,
    0x10,0x28,0x08,0x10,0x38,0x40,0xa0,0x40,0x20,0xa0,0x48,0x18,0x28,0x38,0x08,0x20,
    0x00,0x20,0x20,0x40,0x80,0x88,0x88,0x70,0x40,0x20,0x00,0x20,0x50,0x88,0x88,0xf8,
    0x88,0x88,0x10,0x20,0x00,0x20,0x50,0x88,0x88,0xf8,0x88,0x88,0x30,0x48,0x00,0x20,
    0x50,0x88,0x88,0xf8,0x88,0x88,0x28,0x50,0x00,0x20,0x50,0x88,0x88,0xf8,0x88,0x88,
    0x50,0x50,0x00,0x20,0x50,0x88,0x88,0xf8,0x88,0x88,0x20,0x50,0x20,0x20,0x50,0x88,
    0x88,0xf8,0x88,0x88,0x58,0xa0,0xa0,0xa0,0xb0,0xe0,0xa0,0xa0,0xb8,0x70,0x88,0x80,
    0x80,0x80,0x80,0x80,0x88,0x70,0x20,0x40,0x40,0x20,0x00,0xf8,0x80,0x80,0xf0,0x80,
    0x80,0xf8,0x10,0x20,0x00,0xf8,0x80,0x80,0xf0,0x80,0x80,0xf8,0x30,0x48,0x00,0xf8,
    0x80,0x80,0xf0,0x80,0x80,0xf8,0x50,0x50,0x00,0xf8,0x80,0x80,0xf0,0x80,0x80,0xf8,
    0x80,0x40,0x00,0xe0,0x40,0x40,0x40,0x40,0x40,0xe0,0x20,0x40,0x00,0xe0,0x40,0x40,
    0x40,0x40,0x40,0xe0,0x60,0x90,0x00,0xe0,0x40,0x40,0x40,0x40,0x40,0xe0,0xa0,0xa0,
    0x00,0xe0,0x40,0x40,0x40,0x40,0x40,0xe0,0xf0,0x48,0x48,0x48,0xe8,0x48,0x48,0x48,
    0xf0,0x28,0x50,0x00,0x88,0x88,0xc8,0xa8,0x98,0x88,0x88,0x40,0x20,0x00,0x70,0x88,
    0x88,0x88,0x88,0x88,0x70,0x10,0x20,0x00,0x70,0x88,0x88,0x88,0x88,0x88,0x70,0x30,
    0x48,0x00,0x70,0x88,0x88,0x88,0x88,0x88,0x70,0x28,0x50,0x00,0x70,0x88,0x88,0x88,
    0x88,0x88,0x70,0x50,0x50,0x00,0x70,0x88,0x88,0x88,0x88,0x88,0x70,0x88,0x50,0x20,
    0x50,0x88,0x08,0x70,0x98,0x98,0xa8,0xa8,0xa8,0xc8,0xc8,0x70,0x80,0x40,0x20,0x00,
    0x88,0x88,0x88,0x88,0x88,0x88,0x70,0x10,0x20,0x00,0x88,0x88,0x88,0x88,0x88,0x88,
    0x70,0x30,0x48,0x00,0x88,0x88,0x88,0x88,0x88,0x88,0x70,0x50,0x50,0x00,0x88,0x88,
    0x88,0x88,0x88,0x88,0x70,0x10,0x20,0x00,0x88,0x88,0x50,0x20,0x20,0x20,0x20,0x80,
    0xf0,0x88,0x88,0x88,0xf0,0x80,0x80,0x80,0x60,0x90,0x90,0xa0,0xa0,0x90,0x88,0x88,
    0xb0,0x40,0x20,0x00,0x70,0x08,0x78,0x88,0x98,0x68,0x10,0x20,0x00,0x70,0x08,0x78,
    0x88,0x98,0x68,0x30,0x48,0x00,0x70,0x08,0x78,0x88,0x98,0x68,0x28,0x50,0x00,0x70,
    0x08,0x78,0x88,0x98,0x68,0x50,0x50,0x00,0x70,0x08,0x78,0x88,0x98,0x68,0x30,0x48,
    0x30,0x00,0x70,0x08,0x78,0x88,0x98,0x68,0x70,0x28,0x70,0xa0,0xa8,0x50,0x70,0x88,
    0x80,0x80,0x88,0x70,0x20,0x40,0x40,0x20,0x00,0x70,0x88,0xf8,0x80,0x88,0x70,0x10,
    0x20,0x00,0x70,0x88,0xf8,0x80,0x88,0x70,0x30,0x48,0x00,0x70,0x88,0xf8,0x80,0x88,
    0x70,0x50,0x50,0x00,0x70,0x88,0xf8,0x80,0x88,0x70,0x80,0x40,0x00,0xc0,0x40,0x40,
    0x40,0x40,0xe0,0x20,0x40,0x00,0xc0,0x40,0x40,0x40,0x40,0xe0,0x60,0x90,0x00,0xc0,
    0x40,0x40,0x40,0x40,0xe0,0xa0,0xa0,0x00,0xc0,0x40,0x40,0x40,0x40,0xe0,0x50,0x20,
    0x60,0x10,0x70,0x88,0x88,0x88,0x88,0x70,0x28,0x50,0x00,0xb0,0xc8,0x88,0x88,0x88,
    0x88,0x40,0x20,0x00,0x70,0x88,0x88,0x88,0x88,0x70,0x10,0x20,0x00,0x70,0x88,0x88,
    0x88,0x88,0x70,0x30,0x48,0x00,0x70,0x88,0x88,0x88,0x88,0x70,0x28,0x50,0x00,0x70,
    0x88,0x88,0x88,0x88,0x70,0x50,0x50,0x00,0x70,0x88,0x88,0x88,0x88,0x70,0x20,0x20,
    0x00,0xf8,0x00,0x20,0x20,0x08,0x70,0x98,0xa8,0xa8,0xc8,0x70,0x80,0x40,0x20,0x00,
    0x88,0x88,0x88,0x88,0x98,0x68,0x10,0x20,0x00,0x88,0x88,0x88,0x88,0x98,0x68,0x30,
    0x48,0x00,0x88,0x88,0x88,0x88,0x98,0x68,0x50,0x50,0x00,0x88,0x88,0x88,0x88,0x98,
    0x68,0x10,0x20,0x00,0x88,0x88,0x88,0x98,0x68,0x08,0x88,0x70,0x80,0x80,0xb0,0xc8,
    0x88,0x88,0xc8,0xb0,0x80,0x80,0x50,0x50,0x00,0x88,0x88,0x88,0x98,0x68,0x08,0x88,
    0x70,0x70,0xd8,0xa8,0xe8,0xd8,0xd8,0xf8,0xd8,0x70,
};
static const sj__glyph sj__font6x13_glyphs[192] = {
    {   0, 0,  0, 0,   0, 6, 0}, /* U+0020 */
    {   0, 1,  9, 2,  -9, 6, 0}, /* U+0021 */
    {   9, 3,  3, 1,  -9, 6, 0}, /* U+0022 */
    {  12, 5,  7, 0,  -8, 6, 0}, /* U+0023 */
    {  19, 5,  9, 0,  -9, 6, 0}, /* U+0024 */
    {  28, 5,  9, 0,  -9, 6, 0}, /* U+0025 */
    {  37, 5,  8, 0,  -8, 6, 0}, /* U+0026 */
    {  45, 1,  3, 2,  -9, 6, 0}, /* U+0027 */
    {  48, 3, 11, 1, -10, 6, 0}, /* U+0028 */
    {  59, 3, 11, 1, -10, 6, 0}, /* U+0029 */
    {  70, 5,  5, 0,  -9, 6, 0}, /* U+002A */
    {  75, 5,  5, 0,  -7, 6, 0}, /* U+002B */
    {  80, 3,  3, 1,  -2, 6, 0}, /* U+002C */
    {  83, 5,  1, 0,  -5, 6, 0}, /* U+002D */
    {  84, 3,  3, 1,  -2, 6, 0}, /* U+002E */
    {  87, 5,  9, 0,  -9, 6, 0}, /* U+002F */
    {  96, 5,  9, 0,  -9, 6, 0}, /* U+0030 */
    { 105, 5,  9, 0,  -9, 6, 0}, /* U+0031 */
    { 114, 5,  9, 0,  -9, 6, 0}, /* U+0032 */
    { 123, 5,  9, 0,  -9, 6, 0}, /* U+0033 */
    { 132, 5,  9, 0,  -9, 6, 0}, /* U+0034 */
    { 141, 5,  9, 0,  -9, 6, 0}, /* U+0035 */
    { 150, 5,  9, 0,  -9, 6, 0}, /* U+0036 */
    { 159, 5,  9, 0,  -9, 6, 0}, /* U+0037 */
    { 168, 5,  9, 0,  -9, 6, 0}, /* U+0038 */
    { 177, 5,  9, 0,  -9, 6, 0}, /* U+0039 */
    { 186, 3,  8, 1,  -7, 6, 0}, /* U+003A */
    { 194, 3,  8, 1,  -7, 6, 0}, /* U+003B */
    { 202, 5,  9, 0,  -9, 6, 0}, /* U+003C */
    { 211, 5,  4, 0,  -6, 6, 0}, /* U+003D */
    { 215, 5,  9, 0,  -9, 6, 0}, /* U+003E */
    { 224, 5,  9, 0,  -9, 6, 0}, /* U+003F */
    { 233, 5,  9, 0,  -9, 6, 0}, /* U+0040 */
    { 242, 5,  9, 0,  -9, 6, 0}, /* U+0041 */
    { 251, 5,  9, 0,  -9, 6, 0}, /* U+0042 */
    { 260, 5,  9, 0,  -9, 6, 0}, /* U+0043 */
    { 269, 5,  9, 0,  -9, 6, 0}, /* U+0044 */
    { 278, 5,  9, 0,  -9, 6, 0}, /* U+0045 */
    { 287, 5,  9, 0,  -9, 6, 0}, /* U+0046 */
    { 296, 5,  9, 0,  -9, 6, 0}, /* U+0047 */
    { 305, 5,  9, 0,  -9, 6, 0}, /* U+0048 */
    { 314, 3,  9, 1,  -9, 6, 0}, /* U+0049 */
    { 323, 5,  9, 0,  -9, 6, 0}, /* U+004A */
    { 332, 5,  9, 0,  -9, 6, 0}, /* U+004B */
    { 341, 5,  9, 0,  -9, 6, 0}, /* U+004C */
    { 350, 5,  9, 0,  -9, 6, 0}, /* U+004D */
    { 359, 5,  9, 0,  -9, 6, 0}, /* U+004E */
    { 368, 5,  9, 0,  -9, 6, 0}, /* U+004F */
    { 377, 5,  9, 0,  -9, 6, 0}, /* U+0050 */
    { 386, 5, 10, 0,  -9, 6, 0}, /* U+0051 */
    { 396, 5,  9, 0,  -9, 6, 0}, /* U+0052 */
    { 405, 5,  9, 0,  -9, 6, 0}, /* U+0053 */
    { 414, 5,  9, 0,  -9, 6, 0}, /* U+0054 */
    { 423, 5,  9, 0,  -9, 6, 0}, /* U+0055 */
    { 432, 5,  9, 0,  -9, 6, 0}, /* U+0056 */
    { 441, 5,  9, 0,  -9, 6, 0}, /* U+0057 */
    { 450, 5,  9, 0,  -9, 6, 0}, /* U+0058 */
    { 459, 5,  9, 0,  -9, 6, 0}, /* U+0059 */
    { 468, 5,  9, 0,  -9, 6, 0}, /* U+005A */
    { 477, 3, 11, 1, -10, 6, 0}, /* U+005B */
    { 488, 5,  9, 0,  -9, 6, 0}, /* U+005C */
    { 497, 3, 11, 1, -10, 6, 0}, /* U+005D */
    { 508, 5,  3, 0,  -9, 6, 0}, /* U+005E */
    { 511, 5,  1, 0,   0, 6, 0}, /* U+005F */
    { 512, 2,  2, 2, -10, 6, 0}, /* U+0060 */
    { 514, 5,  6, 0,  -6, 6, 0}, /* U+0061 */
    { 520, 5,  9, 0,  -9, 6, 0}, /* U+0062 */
    { 529, 5,  6, 0,  -6, 6, 0}, /* U+0063 */
    { 535, 5,  9, 0,  -9, 6, 0}, /* U+0064 */
    { 544, 5,  6, 0,  -6, 6, 0}, /* U+0065 */
    { 550, 5,  9, 0,  -9, 6, 0}, /* U+0066 */
    { 559, 5,  8, 0,  -6, 6, 0}, /* U+0067 */
    { 567, 5,  9, 0,  -9, 6, 0}, /* U+0068 */
    { 576, 3,  8, 1,  -8, 6, 0}, /* U+0069 */
    { 584, 4, 10, 0,  -8, 6, 0}, /* U+006A */
    { 594, 5,  9, 0,  -9, 6, 0}, /* U+006B */
    { 603, 3,  9, 1,  -9, 6, 0}, /* U+006C */
    { 612, 5,  6, 0,  -6, 6, 0}, /* U+006D */
    { 618, 5,  6, 0,  -6, 6, 0}, /* U+006E */
    { 624, 5,  6, 0,  -6, 6, 0}, /* U+006F */
    { 630, 5,  8, 0,  -6, 6, 0}, /* U+0070 */
    { 638, 5,  8, 0,  -6, 6, 0}, /* U+0071 */
    { 646, 5,  6, 0,  -6, 6, 0}, /* U+0072 */
    { 652, 5,  6, 0,  -6, 6, 0}, /* U+0073 */
    { 658, 5,  8, 0,  -8, 6, 0}, /* U+0074 */
    { 666, 5,  6, 0,  -6, 6, 0}, /* U+0075 */
    { 672, 5,  6, 0,  -6, 6, 0}, /* U+0076 */
    { 678, 5,  6, 0,  -6, 6, 0}, /* U+0077 */
    { 684, 5,  6, 0,  -6, 6, 0}, /* U+0078 */
    { 690, 5,  8, 0,  -6, 6, 0}, /* U+0079 */
    { 698, 5,  6, 0,  -6, 6, 0}, /* U+007A */
    { 704, 5, 11, 0, -10, 6, 0}, /* U+007B */
    { 715, 1,  9, 2,  -9, 6, 0}, /* U+007C */
    { 724, 5, 11, 0, -10, 6, 0}, /* U+007D */
    { 735, 5,  3, 0,  -9, 6, 0}, /* U+007E */
    {   0, 0,  0, 0,   0, 6, 0}, /* U+00A0 */
    { 738, 1,  9, 2,  -9, 6, 0}, /* U+00A1 */
    { 747, 5,  8, 0,  -9, 6, 0}, /* U+00A2 */
    { 755, 5,  9, 0,  -9, 6, 0}, /* U+00A3 */
    { 764, 5,  6, 0,  -7, 6, 0}, /* U+00A4 */
    { 770, 5,  9, 0,  -9, 6, 0}, /* U+00A5 */
    { 779, 1,  9, 2,  -9, 6, 0}, /* U+00A6 */
    { 788, 4, 10, 1, -10, 6, 0}, /* U+00A7 */
    { 798, 3,  2, 1, -10, 6, 0}, /* U+00A8 */
    { 800, 5,  9, 0, -10, 6, 0}, /* U+00A9 */
    { 809, 5,  7, 0,  -9, 6, 0}, /* U+00AA */
    { 816, 5,  6, 0,  -7, 6, 0}, /* U+00AB */
    { 822, 5,  3, 0,  -5, 6, 0}, /* U+00AC */
    { 825, 3,  1, 1,  -5, 6, 0}, /* U+00AD */
    { 826, 5,  9, 0, -10, 6, 0}, /* U+00AE */
    { 835, 5,  1, 0,  -9, 6, 0}, /* U+00AF */
    { 836, 4,  4, 1,  -9, 6, 0}, /* U+00B0 */
    { 840, 5,  7, 0,  -8, 6, 0}, /* U+00B1 */
    { 847, 3,  5, 0, -10, 6, 0}, /* U+00B2 */
    { 852, 3,  5, 0, -10, 6, 0}, /* U+00B3 */
    { 857, 2,  2, 2, -10, 6, 0}, /* U+00B4 */
    { 859, 5,  8, 0,  -6, 6, 0}, /* U+00B5 */
    { 867, 5,  9, 0,  -9, 6, 0}, /* U+00B6 */
    { 876, 2,  1, 2,  -5, 6, 0}, /* U+00B7 */
    { 877, 2,  2, 2,   0, 6, 0}, /* U+00B8 */
    { 879, 3,  5, 0, -10, 6, 0}, /* U+00B9 */
    { 884, 5,  7, 0,  -9, 6, 0}, /* U+00BA */
    { 891, 5,  6, 0,  -7, 6, 0}, /* U+00BB */
    { 897, 5, 10, 0, -10, 6, 0}, /* U+00BC */
    { 907, 5, 10, 0, -10, 6, 0}, /* U+00BD */
    { 917, 5, 10, 0, -10, 6, 0}, /* U+00BE */
    { 927, 5,  9, 0,  -9, 6, 0}, /* U+00BF */
    { 936, 5, 10, 0, -10, 6, 0}, /* U+00C0 */
    { 946, 5, 10, 0, -10, 6, 0}, /* U+00C1 */
    { 956, 5, 10, 0, -10, 6, 0}, /* U+00C2 */
    { 966, 5, 10, 0, -10, 6, 0}, /* U+00C3 */
    { 976, 5, 10, 0, -10, 6, 0}, /* U+00C4 */
    { 986, 5, 10, 0, -10, 6, 0}, /* U+00C5 */
    { 996, 5,  9, 0,  -9, 6, 0}, /* U+00C6 */
    {1005, 5, 11, 0,  -9, 6, 0}, /* U+00C7 */
    {1016, 5, 10, 0, -10, 6, 0}, /* U+00C8 */
    {1026, 5, 10, 0, -10, 6, 0}, /* U+00C9 */
    {1036, 5, 10, 0, -10, 6, 0}, /* U+00CA */
    {1046, 5, 10, 0, -10, 6, 0}, /* U+00CB */
    {1056, 3, 10, 1, -10, 6, 0}, /* U+00CC */
    {1066, 3, 10, 1, -10, 6, 0}, /* U+00CD */
    {1076, 4, 10, 1, -10, 6, 0}, /* U+00CE */
    {1086, 3, 10, 1, -10, 6, 0}, /* U+00CF */
    {1096, 5,  9, 0,  -9, 6, 0}, /* U+00D0 */
    {1105, 5, 10, 0, -10, 6, 0}, /* U+00D1 */
    {1115, 5, 10, 0, -10, 6, 0}, /* U+00D2 */
    {1125, 5, 10, 0, -10, 6, 0}, /* U+00D3 */
    {1135, 5, 10, 0, -10, 6, 0}, /* U+00D4 */
    {1145, 5, 10, 0, -10, 6, 0}, /* U+00D5 */
    {1155, 5, 10, 0, -10, 6, 0}, /* U+00D6 */
    {1165, 5,  5, 0,  -6, 6, 0}, /* U+00D7 */
    {1170, 5, 11, 0, -10, 6, 0}, /* U+00D8 */
    {1181, 5, 10, 0, -10, 6, 0}, /* U+00D9 */
    {1191, 5, 10, 0, -10, 6, 0}, /* U+00DA */
    {1201, 5, 10, 0, -10, 6, 0}, /* U+00DB */
    {1211, 5, 10, 0, -10, 6, 0}, /* U+00DC */
    {1221, 5, 10, 0, -10, 6, 0}, /* U+00DD */
    {1231, 5,  9, 0,  -9, 6, 0}, /* U+00DE */
    {1240, 5,  9, 0,  -9, 6, 0}, /* U+00DF */
    {1249, 5,  9, 0,  -9, 6, 0}, /* U+00E0 */
    {1258, 5,  9, 0,  -9, 6, 0}, /* U+00E1 */
    {1267, 5,  9, 0,  -9, 6, 0}, /* U+00E2 */
    {1276, 5,  9, 0,  -9, 6, 0}, /* U+00E3 */
    {1285, 5,  9, 0,  -9, 6, 0}, /* U+00E4 */
    {1294, 5, 10, 0, -10, 6, 0}, /* U+00E5 */
    {1304, 5,  6, 0,  -6, 6, 0}, /* U+00E6 */
    {1310, 5,  8, 0,  -6, 6, 0}, /* U+00E7 */
    {1318, 5,  9, 0,  -9, 6, 0}, /* U+00E8 */
    {1327, 5,  9, 0,  -9, 6, 0}, /* U+00E9 */
    {1336, 5,  9, 0,  -9, 6, 0}, /* U+00EA */
    {1345, 5,  9, 0,  -9, 6, 0}, /* U+00EB */
    {1354, 3,  9, 1,  -9, 6, 0}, /* U+00EC */
    {1363, 3,  9, 1,  -9, 6, 0}, /* U+00ED */
    {1372, 4,  9, 1,  -9, 6, 0}, /* U+00EE */
    {1381, 3,  9, 1,  -9, 6, 0}, /* U+00EF */
    {1390, 5, 10, 0, -10, 6, 0}, /* U+00F0 */
    {1400, 5,  9, 0,  -9, 6, 0}, /* U+00F1 */
    {1409, 5,  9, 0,  -9, 6, 0}, /* U+00F2 */
    {1418, 5,  9, 0,  -9, 6, 0}, /* U+00F3 */
    {1427, 5,  9, 0,  -9, 6, 0}, /* U+00F4 */
    {1436, 5,  9, 0,  -9, 6, 0}, /* U+00F5 */
    {1445, 5,  9, 0,  -9, 6, 0}, /* U+00F6 */
    {1454, 5,  7, 0,  -8, 6, 0}, /* U+00F7 */
    {1461, 5,  8, 0,  -7, 6, 0}, /* U+00F8 */
    {1469, 5,  9, 0,  -9, 6, 0}, /* U+00F9 */
    {1478, 5,  9, 0,  -9, 6, 0}, /* U+00FA */
    {1487, 5,  9, 0,  -9, 6, 0}, /* U+00FB */
    {1496, 5,  9, 0,  -9, 6, 0}, /* U+00FC */
    {1505, 5, 11, 0,  -9, 6, 0}, /* U+00FD */
    {1516, 5, 10, 0,  -8, 6, 0}, /* U+00FE */
    {1526, 5, 11, 0,  -9, 6, 0}, /* U+00FF */
    {1537, 5,  9, 0,  -9, 6, 0}, /* U+FFFD */
};

/* Font: ascent 11, descent 2, line height 13, advance 6. Drawn pixel-doubled
   (or more) when the scale is 2x or above. */
#define SJ__FONT_ASCENT 11
#define SJ__FONT_LINE   13
#define SJ__FONT_ADV    6

static const sj__glyph *sj__glyph_for(int cp)
{
    if (cp >= 0x20 && cp <= 0x7E) return &sj__font6x13_glyphs[cp - 0x20];
    if (cp >= 0xA0 && cp <= 0xFF) return &sj__font6x13_glyphs[cp - 0xA0 + 95];
    return &sj__font6x13_glyphs[191];                 /* U+FFFD */
}

/* Icons: 4-bit coverage, two pixels per byte, high nibble first. The 32 px
   masks are used once the target is 24 px or larger. */
static const uint8_t sj__icon_check16[128] = {
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x02,0x82,0x00,
    0x00,0x00,0x00,0x00,0x00,0x1d,0xf8,0x00,0x00,0x00,0x00,0x00,0x00,0xbf,0xe2,0x00,
    0x00,0x00,0x00,0x00,0x0a,0xff,0x40,0x00,0x00,0x28,0x20,0x00,0x8f,0xf6,0x00,0x00,
    0x00,0x8f,0xe2,0x06,0xff,0x80,0x00,0x00,0x00,0x2e,0xfe,0x6f,0xfa,0x00,0x00,0x00,
    0x00,0x02,0xef,0xff,0xb0,0x00,0x00,0x00,0x00,0x00,0x2e,0xfd,0x10,0x00,0x00,0x00,
    0x00,0x00,0x02,0x82,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
};
static const uint8_t sj__icon_check32[512] = {
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x22,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x08,0xff,0x80,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x7f,0xff,0xf2,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x05,0xff,0xff,0xf2,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x3e,0xff,0xff,0x90,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x02,0xef,0xff,0xfb,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x1d,0xff,0xff,0xd1,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0xbf,0xff,0xfe,0x20,0x00,0x00,0x00,
    0x00,0x00,0x00,0x22,0x00,0x00,0x00,0x00,0x09,0xff,0xff,0xe3,0x00,0x00,0x00,0x00,
    0x00,0x00,0x08,0xff,0x80,0x00,0x00,0x00,0x7f,0xff,0xff,0x50,0x00,0x00,0x00,0x00,
    0x00,0x00,0x2f,0xff,0xf8,0x00,0x00,0x05,0xff,0xff,0xf7,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x2f,0xff,0xff,0x80,0x00,0x3e,0xff,0xff,0x90,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x08,0xff,0xff,0xf8,0x02,0xef,0xff,0xfb,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x8f,0xff,0xff,0x9d,0xff,0xff,0xd1,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x08,0xff,0xff,0xff,0xff,0xfe,0x20,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x8f,0xff,0xff,0xff,0xe3,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x08,0xff,0xff,0xff,0x50,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x8f,0xff,0xf7,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x08,0xff,0x80,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x22,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
    0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
};
/* ---- src/text.c ---- */
/* UTF-8 and text measurement. */

/* Decodes the code point at s[*i] and advances *i. Invalid or truncated
   sequences give U+FFFD and advance by one byte, so the loop always ends. */
static int sj__utf8_next(const char *s, int len, int *i)
{
    const unsigned char *p = (const unsigned char *)s + *i;
    int n = len - *i, cp, need, k;
    unsigned b = p[0];
    if (b < 0x80) { *i += 1; return (int)b; }
    if      (b >= 0xC2 && b <= 0xDF) { need = 1; cp = (int)(b & 0x1F); }
    else if (b >= 0xE0 && b <= 0xEF) { need = 2; cp = (int)(b & 0x0F); }
    else if (b >= 0xF0 && b <= 0xF4) { need = 3; cp = (int)(b & 0x07); }
    else { *i += 1; return 0xFFFD; }
    if (n <= need) { *i += 1; return 0xFFFD; }
    for (k = 1; k <= need; k++) {
        if ((p[k] & 0xC0) != 0x80) { *i += 1; return 0xFFFD; }
        cp = (cp << 6) | (int)(p[k] & 0x3F);
    }
    if ((need == 2 && cp < 0x800) || (need == 3 && (cp < 0x10000 || cp > 0x10FFFF)) ||
        (cp >= 0xD800 && cp <= 0xDFFF)) {
        *i += 1;
        return 0xFFFD;
    }
    *i += need + 1;
    return cp;
}

/* The bitmap font is drawn at an integer zoom: floor(scale), at least 1. */
static int sj__zoom(const sj_ctx *c)
{
    int z = c->scale >> 8;
    return z < 1 ? 1 : z;
}

/* px is the font size in device px; the bitmap font ignores it and follows the scale. */
static int sj__line_height(const sj_ctx *c, int px)
{
    int a, lh;
    if (!c->font.advance) return SJ__FONT_LINE * sj__zoom(c);
    c->font.metrics(c->font.user, px, &a, &lh);
    return lh;
}

static int sj__ascent(const sj_ctx *c, int px)
{
    int a, lh;
    if (!c->font.advance) return SJ__FONT_ASCENT * sj__zoom(c);
    c->font.metrics(c->font.user, px, &a, &lh);
    return a;
}

static int sj__advance(const sj_ctx *c, int px, int cp)
{
    if (c->font.advance) return c->font.advance(c->font.user, px, cp);
    return sj__glyph_for(cp)->adv * sj__zoom(c);
}

/* Width of one line in px; stops at '\n'. */
static int sj__text_width(const sj_ctx *c, int px, const char *s, int len)
{
    int i = 0, w = 0;
    while (i < len && s[i] != '\n') w += sj__advance(c, px, sj__utf8_next(s, len, &i));
    return w;
}
/* ---- src/core.c ---- */
/* Context, memory, tree, binding, events, input dispatch and the loop. */

/* ---- small helpers -------------------------------------------------------- */

static int16_t sj__c16(int v)
{
    return (int16_t)(v < -32768 ? -32768 : v > 32767 ? 32767 : v);
}

/* logical px -> physical px */
static int sj__px(const sj_ctx *c, int v)
{
    return (v * (int)c->scale + 128) >> 8;
}

static unsigned char *sj__align(unsigned char *p)
{
    return p + ((SJ__ALIGN - (size_t)((uintptr_t)p % SJ__ALIGN)) % SJ__ALIGN);
}

static int sj__in_rect(sj_rect r, int x, int y)
{
    return x >= r.x && y >= r.y && x < r.x + r.w && y < r.y + r.h;
}

static sj_rect sj__node_rect(const sj_ctx *c, unsigned i)
{
    const sj__node *N = &c->nodes[i];
    sj_rect r;
    r.x = N->x; r.y = N->y; r.w = N->w; r.h = N->h;
    return r;
}

/* Keeps the last error as "message" with %s and %d replaced by s and v. */
static void sj__error(sj_ctx *c, const char *fmt, const char *s, long v)
{
    char *o = c->err, *e = c->err + SJ_ERRMSG_MAX - 1;
    char num[24];
    for (; *fmt && o < e; fmt++) {
        const char *src = NULL;
        if (fmt[0] == '%' && fmt[1] == 's') { src = s ? s : "(null)"; fmt++; }
        else if (fmt[0] == '%' && fmt[1] == 'd') {
            unsigned long u = v < 0 ? 0UL - (unsigned long)v : (unsigned long)v;
            char *p = num + sizeof num - 1;
            *p = 0;
            do { *--p = (char)('0' + u % 10); u /= 10; } while (u);
            if (v < 0) *--p = '-';
            src = p;
            fmt++;
        }
        if (src) { while (*src && o < e) *o++ = *src++; }
        else *o++ = *fmt;
    }
    *o = 0;
    c->has_err = 1;
    SJ_LOG("%s", c->err);
}

int sj_id_of(const char *name)
{
    uint32_t h = 2166136261u;
    if (!name) return 0;
    while (*name) h = (h ^ (unsigned char)*name++) * 16777619u;
    h &= 0x7FFFFFFFu;
    return h ? (int)h : 1;
}

/* ---- memory -------------------------------------------------------------------- */

static void sj__note_peak(sj_ctx *c)
{
    size_t used = (size_t)(c->lo - c->base) + (size_t)(c->end - c->hi);
    if (used > c->peak) c->peak = used;
}

static void *sj__alloc_layout(sj_ctx *c, size_t n)
{
    unsigned char *p = c->lo;
    n = (n + SJ__ALIGN - 1) & ~(size_t)(SJ__ALIGN - 1);
    if (n > (size_t)(c->hi - c->lo)) return NULL;
    c->lo += n;
    sj__note_peak(c);
    return p;
}

/* Scratch grows down from the top; the caller restores c->hi when done. */
static void *sj__alloc_scratch(sj_ctx *c, size_t n)
{
    n = (n + SJ__ALIGN - 1) & ~(size_t)(SJ__ALIGN - 1);
    if (n > (size_t)(c->hi - c->lo)) return NULL;
    c->hi -= n;
    sj__note_peak(c);
    return c->hi;
}

sj_ctx *sj_init(void *mem, size_t size)
{
    unsigned char *p, *end;
    sj_ctx *c;
    size_t need = sizeof(sj_ctx) + SJ_EVENT_QUEUE * sizeof(sj_event) +
                  SJ_MAX_BINDINGS * sizeof(sj__binding) +
                  SJ_DRAWLIST_SLOTS * sizeof(sj__slot) +
                  SJ_CORNER_CACHE * SJ_MAX_RADIUS * SJ_MAX_RADIUS + 6 * SJ__ALIGN;
    if (!mem || size < need) return NULL;
    end = (unsigned char *)mem + size;
    p = sj__align((unsigned char *)mem);
    c = (sj_ctx *)(void *)p;
    memset(c, 0, sizeof *c);
    c->base = (unsigned char *)mem;
    c->end = end;
    p = sj__align(p + sizeof *c);
    c->ev = (sj_event *)(void *)p;
    p = sj__align(p + SJ_EVENT_QUEUE * sizeof(sj_event));
    c->binds = (sj__binding *)(void *)p;
    memset(c->binds, 0, SJ_MAX_BINDINGS * sizeof(sj__binding));
    p = sj__align(p + SJ_MAX_BINDINGS * sizeof(sj__binding));
    c->dl = (sj__slot *)(void *)p;
    p = sj__align(p + SJ_DRAWLIST_SLOTS * sizeof(sj__slot));
    c->corner = p;
    p = sj__align(p + SJ_CORNER_CACHE * SJ_MAX_RADIUS * SJ_MAX_RADIUS);
    c->layout_base = c->lo = p;
    c->hi = end;
    sj__note_peak(c);
    c->hot = c->active = c->focus = SJ__NONE;
    c->ed.node = c->ed.paste_node = SJ__NONE;
    c->win_active = 1;
    c->scale = 256;
    c->theme = sj__theme_default();
    return c;
}

/* ---- tree ------------------------------------------------------------------------- */

static uint32_t sj__hash_slot(int id)
{
    uint32_t h = (uint32_t)id * 0x9E3779B1u;
    return h ^ (h >> 16);
}

/* id 0 is the window. */
static uint16_t sj__find(const sj_ctx *c, int id)
{
    uint32_t k;
    if (!c->n) return SJ__NONE;
    if (id == 0) return 0;
    for (k = sj__hash_slot(id) & c->idmap_mask;; k = (k + 1) & c->idmap_mask) {
        unsigned v = c->idmap[k];
        if (!v) return SJ__NONE;
        if (c->desc[v - 1].id == id) return (uint16_t)(v - 1);
    }
}

static void sj__mark(sj_ctx *c, unsigned i, unsigned bits)
{
    sj__node *N = c->nodes;
    unsigned p = c->desc[i].parent;
    N[i].dirty = (uint8_t)(N[i].dirty | bits);
    for (; p != SJ__NONE && !(N[p].dirty & SJ__D_CHILD); p = c->desc[p].parent)
        N[p].dirty = (uint8_t)(N[p].dirty | SJ__D_CHILD);
}

/* The node's measured size is stale, and so is every ancestor's. */
static void sj__mark_layout(sj_ctx *c, unsigned i)
{
    unsigned p;
    for (p = i; p != SJ__NONE && !(c->nodes[p].dirty & SJ__D_LAYOUT); p = c->desc[p].parent)
        c->nodes[p].dirty = (uint8_t)(c->nodes[p].dirty | SJ__D_LAYOUT);
    sj__mark(c, i, SJ__D_PAINT);
    c->layout_pending = 1;
}

static int sj__disabled(const sj_ctx *c, unsigned i)
{
    return (c->nodes[i].state & (SJ__S_DIS | SJ__S_DIS_INH)) != 0;
}

static int sj__hidden(const sj_ctx *c, unsigned i)
{
    for (; i != SJ__NONE; i = c->desc[i].parent)
        if (c->nodes[i].state & SJ__S_HIDDEN) return 1;
    return 0;
}

static int sj__inside(const sj_ctx *c, unsigned i, unsigned root)
{
    return i >= root && i < c->desc[root].end;
}

/* ---- damage ------------------------------------------------------------------------- */

#define SJ__SLACK 1024

static int32_t sj__area(sj_rect r) { return (int32_t)r.w * r.h; }

static sj_rect sj__union(sj_rect a, sj_rect b)
{
    int x0 = SJ__MIN(a.x, b.x), y0 = SJ__MIN(a.y, b.y);
    int x1 = SJ__MAX(a.x + a.w, b.x + b.w), y1 = SJ__MAX(a.y + a.h, b.y + b.h);
    sj_rect r;
    r.x = (int16_t)x0; r.y = (int16_t)y0;
    r.w = sj__c16(x1 - x0); r.h = sj__c16(y1 - y0);
    return r;
}

static sj_rect sj__intersect(sj_rect a, sj_rect b)
{
    int x0 = SJ__MAX(a.x, b.x), y0 = SJ__MAX(a.y, b.y);
    int x1 = SJ__MIN(a.x + a.w, b.x + b.w), y1 = SJ__MIN(a.y + a.h, b.y + b.h);
    sj_rect r;
    r.x = (int16_t)x0; r.y = (int16_t)y0;
    r.w = (int16_t)(x1 > x0 ? x1 - x0 : 0);
    r.h = (int16_t)(y1 > y0 ? y1 - y0 : 0);
    return r;
}

static sj_rect sj__inflate(sj_rect r, int d)
{
    r.x = sj__c16(r.x - d); r.y = sj__c16(r.y - d);
    r.w = sj__c16(r.w + 2 * d); r.h = sj__c16(r.h + 2 * d);
    return r;
}

/* Adds r to the damage list. The stored rects stay pairwise disjoint, so
   every pixel is rendered at most once per frame. */
static void sj__damage(sj_ctx *c, sj_rect r)
{
    sj_rect win;
    int32_t sum = 0;
    int k;
    win.x = 0; win.y = 0; win.w = c->win_w; win.h = c->win_h;
    r = sj__intersect(r, win);
    if (r.w <= 0 || r.h <= 0) return;
again:
    for (k = 0; k < c->n_damage; k++) {
        sj_rect d = c->damage[k], u = sj__union(d, r), x = sj__intersect(d, r);
        if (x.w == d.w && x.h == d.h && x.w == r.w && x.h == r.h) return;   /* same */
        if ((x.w > 0 && x.h > 0) || sj__area(u) <= sj__area(d) + sj__area(r) + SJ__SLACK) {
            if (x.w == r.w && x.h == r.h) return;                         /* d holds r */
            r = u;
            c->damage[k] = c->damage[--c->n_damage];
            goto again;
        }
    }
    if (c->n_damage == SJ_MAX_DIRTY) {
        int best = 0;
        int32_t cost = 0x7FFFFFFF;
        for (k = 0; k < c->n_damage; k++) {
            int32_t g = sj__area(sj__union(c->damage[k], r)) - sj__area(c->damage[k]);
            if (g < cost) { cost = g; best = k; }
        }
        r = sj__union(c->damage[best], r);
        c->damage[best] = c->damage[--c->n_damage];
        goto again;
    }
    c->damage[c->n_damage++] = r;
    for (k = 0; k < c->n_damage; k++) sum += sj__area(c->damage[k]);
    if (sum > sj__area(win) / 4 * 3) {          /* one big blit beats many small ones */
        c->damage[0] = win;
        c->n_damage = 1;
    }
}

/* Focus rings draw outside a widget's bounds; damage and culling include them. */
static int sj__outset(const sj_ctx *c)
{
    return sj__px(c, c->theme->focus_gap + c->theme->focus_w);
}

static void sj__damage_node(sj_ctx *c, unsigned i)
{
    sj__damage(c, sj__inflate(sj__node_rect(c, i), sj__outset(c)));
}

/* ---- events --------------------------------------------------------------------------- */

static void sj__emit(sj_ctx *c, int type, int id, int value, int mods)
{
    uint32_t used = c->ev_tail - c->ev_head;
    sj_event *e;
    if (used && (type == SJ_CHANGE || type == SJ_WAKE || type == SJ_LAYOUT)) {
        e = &c->ev[(c->ev_tail - 1) & (SJ_EVENT_QUEUE - 1)];
        if (e->type == type && e->id == id) { e->value = value; e->mods = mods; return; }
    }
    /* the last slot is kept for SJ_CLOSE */
    if (used >= SJ_EVENT_QUEUE - (type == SJ_CLOSE ? 0u : 1u)) {
        SJ_LOG("event queue full, event %d dropped", type);
        return;
    }
    e = &c->ev[c->ev_tail++ & (SJ_EVENT_QUEUE - 1)];
    e->type = type; e->id = id; e->value = value; e->mods = mods;
}

int sj_poll(sj_ctx *c, sj_event *ev)
{
    if (!c || c->ev_head == c->ev_tail) return 0;
    *ev = c->ev[c->ev_head++ & (SJ_EVENT_QUEUE - 1)];
    if (ev->type == SJ_CLOSE && !ev->id && c->close_pending) c->close_pending = 2;
    return 1;
}

/* ---- binding ----------------------------------------------------------------------------- */

/* every kind with SJ__T_INT keeps own first in its ext */
static int *sj__value_ptr(sj_ctx *c, unsigned i)
{
    const sj__node *N = &c->nodes[i];
    if (N->bind && c->binds[N->bind - 1].kind == SJ__B_INT) return (int *)c->binds[N->bind - 1].ptr;
    return &((sj__ext_value *)(void *)(c->ext + (size_t)N->ext * 8))->own;
}

static const char *sj__node_text(const sj_ctx *c, unsigned i, int *len)
{
    const sj__node *N = &c->nodes[i];
    const char *s = "";
    int n = 0;
    if (N->bind && c->binds[N->bind - 1].kind == SJ__B_TEXT) {
        const sj__binding *b = &c->binds[N->bind - 1];
        s = (const char *)b->ptr;
        while ((size_t)n + 1 < b->size && s[n]) n++;
    } else if (N->dyn) {
        const sj__dyn *d = (const sj__dyn *)(const void *)(c->dyn + ((size_t)N->dyn - 1) * 4);
        s = (const char *)(d + 1);
        n = d->len;
    } else if (c->desc[i].text != SJ__NONE) {
        s = c->strings + c->desc[i].text;
        n = (int)strlen(s);
    }
    *len = n;
    return s;
}

static int sj__bind_kind_ok(const sj_ctx *c, unsigned i, int kind)
{
    unsigned t = sj__traits(c->desc[i].kind);
    if (kind == SJ__B_ITEMS) return c->desc[i].kind == SJ_K_LIST || c->desc[i].kind == SJ_K_DROPDOWN;
    return kind == SJ__B_INT ? (t & SJ__T_INT) != 0 : (t & SJ__T_TEXT) != 0;
}

/* Items live in the widget's ext, not in node.bind: a list binds an int too. */
static void sj__attach_items(sj_ctx *c, unsigned i, const sj__binding *b)
{
#ifndef SJ_NO_LIST
    sj__ext_list *e = SJ__EXT(c, i, sj__ext_list);
    e->items = b ? (const char *const *)b->ptr : NULL;
    e->count = b ? (int32_t)b->size : 0;
    sj__mark(c, i, SJ__D_TOUCHED);
#else
    (void)c; (void)i; (void)b;
#endif
}

static void sj__bind(sj_ctx *c, int id, int kind, void *ptr, size_t size)
{
    sj__binding *b = NULL;
    uint16_t node;
    int k;
    if (!c) return;
    node = sj__find(c, id);
    if (node != SJ__NONE && !sj__bind_kind_ok(c, node, kind)) {
        SJ_LOG("cannot bind %s to widget %d", kind == SJ__B_INT ? "an int" : kind == SJ__B_TEXT ? "text"
               : "items", id);
        return;
    }
    for (k = 0; k < SJ_MAX_BINDINGS; k++)
        if (c->binds[k].kind != SJ__B_FREE && c->binds[k].id == id &&
            (c->binds[k].kind == SJ__B_ITEMS) == (kind == SJ__B_ITEMS)) { b = &c->binds[k]; break; }
    if (!b && ptr)
        for (k = 0; k < SJ_MAX_BINDINGS; k++)
            if (c->binds[k].kind == SJ__B_FREE) { b = &c->binds[k]; break; }
    if (!b || !ptr) {                             /* binding NULL unbinds */
        if (!b && ptr) SJ_LOG("all %d bindings are in use", SJ_MAX_BINDINGS);
        if (b) b->kind = SJ__B_FREE;
        if (node == SJ__NONE) return;
        if (kind == SJ__B_ITEMS) sj__attach_items(c, node, NULL);
        else { c->nodes[node].bind = 0; sj__mark(c, node, SJ__D_TOUCHED); }
        return;
    }
    b->ptr = ptr; b->size = size; b->id = id; b->kind = (uint8_t)kind; b->node = node;
    if (node != SJ__NONE && kind == SJ__B_ITEMS) {
        sj__attach_items(c, node, b);
    } else if (node != SJ__NONE) {
        c->nodes[node].bind = (uint8_t)(k + 1);
        sj__mark(c, node, SJ__D_TOUCHED);
    }
}

void sj_bind_int(sj_ctx *c, int id, int *value) { sj__bind(c, id, SJ__B_INT, value, 0); }

void sj_bind_items(sj_ctx *c, int id, const char *const *items, int count)
{
    union { const char *const *c; void *p; } u;   /* kept const: read, never written */
    u.c = items;
    if (count <= 0) count = 0;
    sj__bind(c, id, SJ__B_ITEMS, items || count ? u.p : NULL, (size_t)count);
}

void sj_bind_text(sj_ctx *c, int id, char *buf, size_t size)
{
    if (buf && size == 0) buf = NULL;
    sj__bind(c, id, SJ__B_TEXT, buf, size);
}

void sj_touch(sj_ctx *c, int id)
{
    uint16_t i;
    if (!c) return;
    i = sj__find(c, id);
    if (i != SJ__NONE) sj__mark(c, i, SJ__D_TOUCHED);
}

/* ---- loading -------------------------------------------------------------------------------- */

static size_t sj__ext_size(unsigned kind)
{
    size_t n = 0;
    switch (kind) {
    case SJ_K_CHECKBOX: case SJ_K_SLIDER: case SJ_K_RADIOGROUP: n = sizeof(sj__ext_value); break;
    case SJ_K_SCROLL:   n = sizeof(sj__ext_scroll); break;
    case SJ_K_LIST: case SJ_K_DROPDOWN: n = sizeof(sj__ext_list); break;
    case SJ_K_TABS:     n = sizeof(sj__ext_tabs); break;
    case SJ_K_IMAGE:    n = sizeof(sj__ext_image); break;
    case SJ_K_DIALOG:   n = sizeof(sj__ext_dialog); break;
    default: break;
    }
    return (n + 7) & ~(size_t)7;              /* ext slots are 8 bytes: some hold pointers */
}

/* Kinds this build leaves out. */
static int sj__kind_off(unsigned kind)
{
    switch (kind) {
#ifdef SJ_NO_TEXTFIELD
    case SJ_K_TEXTFIELD: return 1;
#endif
#ifdef SJ_NO_SLIDER
    case SJ_K_SLIDER: return 1;
#endif
#ifdef SJ_NO_RADIO
    case SJ_K_RADIOGROUP: case SJ_K_RADIO: return 1;
#endif
#ifdef SJ_NO_SCROLL
    case SJ_K_SCROLL: return 1;
#endif
#ifdef SJ_NO_LIST
    case SJ_K_LIST: case SJ_K_DROPDOWN: return 1;
#endif
#ifdef SJ_NO_TABS
    case SJ_K_TABS: case SJ_K_TAB: return 1;
#endif
#ifdef SJ_NO_DIALOG
    case SJ_K_DIALOG: return 1;
#endif
#ifdef SJ_NO_IMAGE
    case SJ_K_IMAGE: return 1;
#endif
    default: return 0;
    }
}

static int sj__check_layout(sj_ctx *c, const sj_layout_static *L)
{
    unsigned i, n;
    if (!L || !L->nodes || !L->n_nodes) { sj__error(c, "empty layout", NULL, 0); return 0; }
    if (L->version != SJ_FORMAT_VERSION) {
        sj__error(c, "layout format %d is not supported (sj2c is newer or older)", NULL, L->version);
        return 0;
    }
    n = L->n_nodes;
    if (n > SJ_MAX_WIDGETS) { sj__error(c, "too many nodes: %d", NULL, (long)n); return 0; }
    if (L->strings_size && L->strings[L->strings_size - 1] != 0) {
        sj__error(c, "string pool is not NUL-terminated", NULL, 0);
        return 0;
    }
    for (i = 0; i < n; i++) {
        const sj_node_desc *d = &L->nodes[i];
        unsigned p = d->parent;
        if (d->kind >= SJ_K_COUNT) { sj__error(c, "node %d: unknown kind", NULL, (long)i); return 0; }
        if (sj__kind_off(d->kind)) {
            sj__error(c, "node %d: this build leaves out its kind (an SJ_NO_ switch)", NULL, (long)i);
            return 0;
        }
        if (i && ((d->kind == SJ_K_RADIO) != (L->nodes[d->parent].kind == SJ_K_RADIOGROUP) ||
                  (d->kind == SJ_K_TAB) != (L->nodes[d->parent].kind == SJ_K_TABS) ||
                  (L->nodes[d->parent].kind == SJ_K_SCROLL && (i != d->parent + 1u ||
                                                                d->end != L->nodes[d->parent].end)))) {
            sj__error(c, "node %d: a radio needs a radio group, a tab needs tabs and a scroll one child",
                      NULL, (long)i);
            return 0;
        }
        if (i == 0) {
            if (d->kind != SJ_K_WINDOW || p != SJ__NONE || d->end != n) {
                sj__error(c, "node 0 must be the window and contain everything", NULL, 0);
                return 0;
            }
        } else if (p >= i || d->kind == SJ_K_WINDOW || !(sj__traits(L->nodes[p].kind) & SJ__T_CONTAINER) ||
                   d->end <= i || d->end > L->nodes[p].end || (d->kind == SJ_K_DIALOG && p != 0)) {
            sj__error(c, "node %d: bad parent or end", NULL, (long)i);
            return 0;
        }
        if (!(sj__traits(d->kind) & SJ__T_CONTAINER) && d->end != i + 1) {
            sj__error(c, "node %d: a leaf has children", NULL, (long)i);
            return 0;
        }
        if (d->text != SJ__NONE && d->text >= L->strings_size) {
            sj__error(c, "node %d: text offset out of range", NULL, (long)i);
            return 0;
        }
        if ((uint32_t)d->args + d->nargs > L->n_args ||
            ((d->flags & SJ_F_MINMAX) && d->nargs < 4)) {
            sj__error(c, "node %d: args out of range", NULL, (long)i);
            return 0;
        }
        if (d->style >= SJ_STYLE_COUNT + L->n_styles || d->id < 0 ||
            (d->style >= SJ_STYLE_COUNT && !L->styles)) {
            sj__error(c, "node %d: bad style or id", NULL, (long)i);
            return 0;
        }
    }
    return 1;
}

int sj_load_static(sj_ctx *c, const sj_layout_static *L)
{
    unsigned i, n, named = 0, cap = 8, k;
    size_t ext_bytes = 8;
    if (!c) return 0;
    if (!sj__check_layout(c, L)) return 0;
    n = L->n_nodes;
    for (i = 0; i < n; i++) {
        if (L->nodes[i].id) named++;
        ext_bytes += sj__ext_size(L->nodes[i].kind);
    }
    while (cap < named + named / 3 + 1) cap *= 2;

    /* the old tree goes away here */
    c->n = 0;
    c->lo = c->layout_base;
    sj__edit_focus(c, c->focus, SJ__NONE, 0);
    c->hot = c->active = c->focus = SJ__NONE;
    c->key_press = 0;
    c->nodes = (sj__node *)sj__alloc_layout(c, n * sizeof(sj__node));
    c->idmap = (uint16_t *)sj__alloc_layout(c, cap * sizeof(uint16_t));
    c->ext = (unsigned char *)sj__alloc_layout(c, ext_bytes);
    if (!c->nodes || !c->idmap || !c->ext) {
        c->lo = c->layout_base;
        sj__error(c, "out of memory loading %d nodes", NULL, (long)n);
        return 0;
    }
    c->dyn = c->lo;
    c->desc = L->nodes; c->args = L->args; c->n_args = L->n_args;
    c->strings = L->strings ? L->strings : ""; c->strings_size = L->strings_size;
    c->user_styles = L->styles; c->n_user_styles = L->n_styles;
    c->theme = sj__theme_for(&L->nodes[0]);
    memset(c->styles, 0, sizeof c->styles);       /* resolved styles may name the old ones */
    c->popup = SJ__NONE;
    c->idmap_mask = cap - 1;
    memset(c->idmap, 0, cap * sizeof(uint16_t));
    memset(c->ext, 0, ext_bytes);

    ext_bytes = 8;
    for (i = 0; i < n; i++) {
        const sj_node_desc *d = &L->nodes[i];
        sj__node *N = &c->nodes[i];
        memset(N, 0, sizeof *N);
        N->dirty = SJ__D_LAYOUT | SJ__D_CHILD;
        if (d->flags & SJ_F_HIDDEN) N->state |= SJ__S_HIDDEN;
        if (d->flags & SJ_F_DISABLED) N->state |= SJ__S_DIS;
        if (i && (c->nodes[d->parent].state & (SJ__S_DIS | SJ__S_DIS_INH))) N->state |= SJ__S_DIS_INH;
        if (sj__ext_size(d->kind)) {
            N->ext = (uint16_t)(ext_bytes / 8);
            ext_bytes += sj__ext_size(d->kind);
        }
        if (d->id) {
            uint32_t s;
            for (s = sj__hash_slot(d->id) & c->idmap_mask; c->idmap[s]; s = (s + 1) & c->idmap_mask) {
                if (c->desc[c->idmap[s] - 1].id == d->id) {
                    c->lo = c->layout_base;
                    sj__error(c, "node %d: duplicate id", NULL, (long)i);
                    return 0;
                }
            }
            c->idmap[s] = (uint16_t)(i + 1);
        }
    }
    c->n = (uint16_t)n;
    for (i = 0; i < n; i++) sj__w_init(c, i);
    c->nodes[0].dirty |= SJ__D_ARRANGE | SJ__D_PAINT;
    c->layout_pending = 1;

    for (k = 0; k < SJ_MAX_BINDINGS; k++) {
        sj__binding *b = &c->binds[k];
        if (b->kind == SJ__B_FREE) continue;
        b->node = sj__find(c, b->id);
        if (b->node != SJ__NONE && b->kind == SJ__B_ITEMS && sj__bind_kind_ok(c, b->node, b->kind)) {
            sj__attach_items(c, b->node, b);
        } else if (b->node != SJ__NONE && sj__bind_kind_ok(c, b->node, b->kind)) {
            c->nodes[b->node].bind = (uint8_t)(k + 1);
            c->nodes[b->node].dirty |= SJ__D_TOUCHED;
        } else {
            b->node = SJ__NONE;
        }
    }
    c->n_damage = 0;
    {
        sj_rect all;
        all.x = 0; all.y = 0; all.w = c->win_w; all.h = c->win_h;
        sj__damage(c, all);
    }
    c->stats.nodes = n;
    return 1;
}

/* ---- acting on widgets ------------------------------------------------------------------------- */

static sj__dyn *sj__dyn_at(sj_ctx *c, unsigned off)
{
    return (sj__dyn *)(void *)(c->dyn + ((size_t)off - 1) * 4);
}

/* Slides the live text records down over the dead ones. */
static void sj__dyn_compact(sj_ctx *c)
{
    unsigned char *p = c->dyn, *o = c->dyn;
    while (p < c->lo) {
        sj__dyn *d = (sj__dyn *)(void *)p;
        size_t size = sizeof *d + d->cap;
        unsigned off = (unsigned)((p - c->dyn) / 4) + 1;
        if (d->node < c->n && c->nodes[d->node].dyn == off) {
            if (o != p) memmove(o, p, size);
            c->nodes[((sj__dyn *)(void *)o)->node].dyn = (uint16_t)((o - c->dyn) / 4 + 1);
            o += size;
        }
        p += size;
    }
    c->lo = o;
}

/* Room for at least want bytes, so an unbound text field can be edited. */
static void sj__store_text(sj_ctx *c, unsigned i, const char *s, size_t len, size_t want)
{
    sj__node *N = &c->nodes[i];
    sj__dyn *d = N->dyn ? sj__dyn_at(c, N->dyn) : NULL;
    if (len > 0xFFF0u) len = 0xFFF0u;
    if (!d || d->cap < len || d->cap < want) {
        size_t cap = (SJ__MAX(len, want) + 7) & ~(size_t)7;
        if (cap < 16) cap = 16;
        d = (sj__dyn *)sj__alloc_layout(c, sizeof *d + cap);
        if (!d) {
            sj__dyn_compact(c);
            d = (sj__dyn *)sj__alloc_layout(c, sizeof *d + cap);
        }
        if (!d || (size_t)((unsigned char *)d - c->dyn) / 4 + 1 > 0xFFFFu) {
            sj__error(c, "out of memory for text of node %d", NULL, (long)i);
            return;
        }
        d->cap = (uint16_t)cap;
        d->node = (uint16_t)i;
        N->dyn = (uint16_t)(((unsigned char *)d - c->dyn) / 4 + 1);
    }
    memcpy(d + 1, s, len);
    d->len = (uint16_t)len;
}

void sj_set_text(sj_ctx *c, int id, const char *text)
{
    uint16_t i;
    size_t len;
    if (!c) return;
    i = sj__find(c, id);
    if (i == SJ__NONE) { SJ_LOG("sj_set_text: no widget %d", id); return; }
    if (!text) text = "";
    len = strlen(text);
    if (c->nodes[i].bind && c->binds[c->nodes[i].bind - 1].kind == SJ__B_TEXT) {
        sj__binding *b = &c->binds[c->nodes[i].bind - 1];
        char *buf = (char *)b->ptr;
        if (len > b->size - 1) {                  /* cut at a code point boundary */
            len = b->size - 1;
            while (len && ((unsigned char)text[len] & 0xC0) == 0x80) len--;
        }
        memmove(buf, text, len);
        buf[len] = 0;
    } else {
        sj__store_text(c, i, text, len, 0);
    }
    sj__mark_layout(c, i);
#ifndef SJ_NO_BACKEND
    if (i == 0 && c->mode == SJ__MODE_WINDOW && c->open) {
        int n;
        const char *t = sj__node_text(c, 0, &n);
        if (t[n] == 0) sj_plat_set_title(c, t);
    }
#endif
}

static void sj__drop_state_in(sj_ctx *c, unsigned root)
{
    if (c->focus != SJ__NONE && sj__inside(c, c->focus, root)) {
        sj__mark(c, c->focus, SJ__D_PAINT);
        sj__edit_focus(c, c->focus, SJ__NONE, 0);
        c->focus = SJ__NONE;
    }
    if (c->active != SJ__NONE && sj__inside(c, c->active, root)) {
        c->active = SJ__NONE;
        c->key_press = 0;
    }
    if (c->hot != SJ__NONE && sj__inside(c, c->hot, root)) c->hot = SJ__NONE;
#ifndef SJ_NO_LIST
    if (c->popup != SJ__NONE && sj__inside(c, c->popup, root)) sj__popup_close(c);
#endif
}

void sj_set_image(sj_ctx *c, int id, const sj_image *img)
{
    uint16_t i;
    if (!c) return;
    i = sj__find(c, id);
    if (i == SJ__NONE || c->desc[i].kind != SJ_K_IMAGE) { SJ_LOG("sj_set_image: no image %d", id); return; }
#ifndef SJ_NO_IMAGE
    SJ__EXT(c, i, sj__ext_image)->img = img;
    sj__mark(c, i, SJ__D_TOUCHED);
#else
    (void)img;
#endif
}

void sj_show(sj_ctx *c, int id, int on)
{
    uint16_t i;
    if (!c) return;
    i = sj__find(c, id);
    if (i == SJ__NONE || i == 0) { SJ_LOG("sj_show: no widget %d", id); return; }
    if (!on == !!(c->nodes[i].state & SJ__S_HIDDEN)) return;
    c->moved = 1;                             /* its sj_get_rect changes */
    if (on) {
        c->nodes[i].state &= (uint16_t)~SJ__S_HIDDEN;
        sj__mark(c, i, SJ__D_ARRANGE | SJ__D_PAINT);
    } else {
        if (!sj__hidden(c, i)) sj__damage_node(c, i);
        c->nodes[i].state |= SJ__S_HIDDEN;
        sj__drop_state_in(c, i);
    }
    sj__mark_layout(c, c->desc[i].parent);
#ifndef SJ_NO_DIALOG
    if (c->desc[i].kind == SJ_K_DIALOG) sj__dialog_shown(c, i, on);
#endif
}

void sj_enable(sj_ctx *c, int id, int on)
{
    uint16_t i;
    unsigned j;
    if (!c) return;
    i = sj__find(c, id);
    if (i == SJ__NONE) { SJ_LOG("sj_enable: no widget %d", id); return; }
    if (!on == !!(c->nodes[i].state & SJ__S_DIS)) return;
    if (on) c->nodes[i].state &= (uint16_t)~SJ__S_DIS;
    else c->nodes[i].state |= SJ__S_DIS;
    for (j = i + 1u; j < c->desc[i].end; j++) {        /* parents come first in preorder */
        sj__node *N = &c->nodes[j];
        if (sj__disabled(c, c->desc[j].parent)) N->state |= SJ__S_DIS_INH;
        else N->state &= (uint16_t)~SJ__S_DIS_INH;
    }
    if (!on) sj__drop_state_in(c, i);
    sj__mark(c, i, SJ__D_PAINT);
}

void sj_select(sj_ctx *c, int id, int on)
{
    uint16_t i;
    if (!c) return;
    i = sj__find(c, id);
    if (i == SJ__NONE || i == 0) { SJ_LOG("sj_select: no widget %d", id); return; }
    if (!on == !(c->nodes[i].state & SJ__S_SELECT)) return;
    c->nodes[i].state ^= SJ__S_SELECT;
    sj__mark(c, i, SJ__D_PAINT);
}

void sj_focus(sj_ctx *c, int id)
{
    uint16_t i;
    if (!c) return;
    if (id == 0) { sj__set_focus(c, SJ__NONE, c->focus_visible); return; }
    i = sj__find(c, id);
    if (i == SJ__NONE || !(sj__traits(c->desc[i].kind) & SJ__T_FOCUS) ||
        sj__disabled(c, i) || sj__hidden(c, i)) {
        SJ_LOG("sj_focus: widget %d cannot take the focus", id);
        return;
    }
    sj__set_focus(c, i, c->focus_visible);
}

void sj_quit(sj_ctx *c) { if (c) c->quit = 1; }
void sj_cancel_close(sj_ctx *c) { if (c) c->close_pending = 0; }
const char *sj_error(sj_ctx *c) { return c && c->has_err ? c->err : NULL; }

sj_rect sj_get_rect(sj_ctx *c, int id)
{
    sj_rect r;
    uint16_t i = c ? sj__find(c, id) : SJ__NONE;
    memset(&r, 0, sizeof r);
    if (i != SJ__NONE && !sj__hidden(c, i)) r = sj__node_rect(c, i);
    return r;
}

void sj_stats_get(sj_ctx *c, sj_stats *out)
{
    if (!out) return;
    memset(out, 0, sizeof *out);
    if (!c) return;
    *out = c->stats;
    out->mem_size = (size_t)(c->end - c->base);
    out->mem_used = (size_t)(c->lo - c->base) + (size_t)(c->end - c->hi);
    out->mem_peak = c->peak;
}

/* ---- input ------------------------------------------------------------------------------------- */

static uint32_t sj__now(sj_ctx *c)
{
#ifndef SJ_NO_BACKEND
    if (c->mode == SJ__MODE_WINDOW) return sj_plat_time_ms(c);
#endif
    return c->target.time_ms ? c->target.time_ms(c->target.user) : 0;
}

/* The top open dialog, else the window: input and Tab stay inside it. */
static unsigned sj__scope(const sj_ctx *c)
{
    unsigned top = 0;
#ifndef SJ_NO_DIALOG
    unsigned j;
    for (j = 1; j < c->n; j = c->desc[j].end)
        if (c->desc[j].kind == SJ_K_DIALOG && !(c->nodes[j].state & SJ__S_HIDDEN)) top = j;
#else
    (void)c;
#endif
    return top;
}

/* The deepest, last-drawn visible node under (x, y); none outside an open dialog. */
static uint16_t sj__hit(const sj_ctx *c, int x, int y)
{
    unsigned root = sj__scope(c), i = root;
    uint16_t best = SJ__NONE;
    while (i < c->desc[root].end) {
        if ((c->nodes[i].state & SJ__S_HIDDEN) || !sj__in_rect(sj__node_rect(c, i), x, y)) {
            i = c->desc[i].end;
            continue;
        }
        best = (uint16_t)i;
#ifndef SJ_NO_SCROLL
        if (c->desc[i].kind == SJ_K_SCROLL &&
            (sj__scroll_bar_at(c, i, x, y) || !sj__in_rect(sj__scroll_view(c, i), x, y))) {
            i = c->desc[i].end;
            continue;
        }
#endif
        i++;
    }
    return best;
}

static void sj__set_hot(sj_ctx *c, uint16_t n)
{
    if (n == c->hot) return;
    if (c->hot != SJ__NONE && (sj__traits(c->desc[c->hot].kind) & SJ__T_HOVER))
        sj__mark(c, c->hot, SJ__D_PAINT);
    if (n != SJ__NONE && (sj__traits(c->desc[n].kind) & SJ__T_HOVER))
        sj__mark(c, n, SJ__D_PAINT);
    c->hot = n;
}

static void sj__cancel_key_press(sj_ctx *c)
{
    if (!c->key_press) return;
    sj__mark(c, c->active, SJ__D_PAINT);
    c->active = SJ__NONE;
    c->key_press = 0;
}

static void sj__set_focus(sj_ctx *c, uint16_t n, int visible)
{
    if (n == c->focus) {
        if (!visible != !c->focus_visible && n != SJ__NONE) sj__mark(c, n, SJ__D_PAINT);
        c->focus_visible = (uint8_t)!!visible;
        return;
    }
    sj__cancel_key_press(c);
#ifndef SJ_NO_LIST
    sj__popup_close(c);
#endif
    if (c->focus != SJ__NONE) sj__mark(c, c->focus, SJ__D_PAINT);
    if (n != SJ__NONE) sj__mark(c, n, SJ__D_PAINT);
    sj__edit_focus(c, c->focus, n, visible);
    c->focus = n;
    c->focus_visible = (uint8_t)!!visible;
#ifndef SJ_NO_SCROLL
    if (visible && n != SJ__NONE) sj__scroll_to(c, n);
#endif
}

static void sj__flush_move(sj_ctx *c)
{
    uint16_t h;
    if (!c->move_pending) return;
    c->move_pending = 0;
    if (!c->n) return;
    h = c->mouse_in ? sj__hit(c, c->mx, c->my) : SJ__NONE;
#ifndef SJ_NO_LIST
    if (c->popup != SJ__NONE && c->mouse_in && sj__in_rect(c->popup_r, c->mx, c->my)) {
        h = SJ__NONE;                             /* the popup covers what is under it */
        if (c->active == SJ__NONE) sj__popup_move(c);
    }
#endif
    if (c->active != SJ__NONE && !c->key_press) {
        sj__w_drag(c, c->active);
        sj__set_hot(c, h == c->active ? h : SJ__NONE);
    } else {
        sj__set_hot(c, h);
    }
    if (c->hot != SJ__NONE) sj__w_hover(c, c->hot);
}

/* Next (dir > 0) or previous Tab stop in document order, wrapping. */
static uint16_t sj__tab_next(const sj_ctx *c, int dir)
{
    unsigned root = sj__scope(c), i = root;
    uint16_t first = SJ__NONE, last = SJ__NONE, before = SJ__NONE, after = SJ__NONE;
    while (i < c->desc[root].end) {
        if (c->nodes[i].state & SJ__S_HIDDEN) { i = c->desc[i].end; continue; }
        if ((sj__traits(c->desc[i].kind) & SJ__T_FOCUS) && !sj__disabled(c, i) &&
            !(c->desc[i].flags & SJ_F_NOTAB)) {
            if (first == SJ__NONE) first = (uint16_t)i;
            last = (uint16_t)i;
            if (i < c->focus) before = (uint16_t)i;
            else if (i > c->focus && after == SJ__NONE) after = (uint16_t)i;
        }
        i++;
    }
    if (dir > 0) return after != SJ__NONE ? after : first;
    return before != SJ__NONE ? before : last;
}

/* The enabled, visible button with the default or cancel flag. */
static uint16_t sj__flagged_button(const sj_ctx *c, unsigned flag)
{
    unsigned root = sj__scope(c), i = root;
    while (i < c->desc[root].end) {
        if (c->nodes[i].state & SJ__S_HIDDEN) { i = c->desc[i].end; continue; }
        if (c->desc[i].kind == SJ_K_BUTTON && (c->desc[i].flags & flag) && !sj__disabled(c, i))
            return (uint16_t)i;
        i++;
    }
    return SJ__NONE;
}

void sj_push_resize(sj_ctx *c, int16_t w, int16_t h, uint16_t scale256, const sj_surface *fb)
{
    sj_rect all;
    unsigned i;
    if (!c) return;
    sj__flush_move(c);
    c->win_w = w < 0 ? 0 : w;
    c->win_h = h < 0 ? 0 : h;
    if (fb) c->fb = *fb;
    if (scale256 && scale256 != c->scale) {
        c->scale = scale256;
        for (i = 0; i < c->n; i++) c->nodes[i].dirty |= SJ__D_LAYOUT | SJ__D_CHILD;
        c->layout_pending = 1;
    }
    if (c->n) sj__mark(c, 0, SJ__D_ARRANGE);
    c->n_damage = 0;
    all.x = 0; all.y = 0; all.w = c->win_w; all.h = c->win_h;
    sj__damage(c, all);
}

void sj_push_expose(sj_ctx *c, sj_rect r)
{
    if (c) sj__damage(c, r);
}

void sj_push_mouse_move(sj_ctx *c, int16_t x, int16_t y)
{
    if (!c) return;
    c->mx = x; c->my = y;
    c->mouse_in = 1;
    c->move_pending = 1;
}

void sj_push_mouse_leave(sj_ctx *c)
{
    if (!c) return;
    c->mouse_in = 0;
    c->move_pending = 1;
}

void sj_push_mouse_button(sj_ctx *c, int16_t x, int16_t y, int button, int down, int mods)
{
    uint16_t h;
    if (!c) return;
    c->mods = mods;
    sj_push_mouse_move(c, x, y);
    sj__flush_move(c);
    if (button == SJ_BUTTON_MIDDLE && down && c->n && c->active == SJ__NONE) {
        h = sj__hit(c, x, y);
        if (h != SJ__NONE && c->desc[h].kind == SJ_K_TEXTFIELD && !sj__disabled(c, h)) {
            sj__set_focus(c, h, 0);
            sj__edit_middle(c, h);
        }
    }
    if (button != SJ_BUTTON_LEFT || !c->n) return;
    h = c->hot != SJ__NONE ? c->hot : sj__hit(c, x, y);
    if (down) {
        uint32_t now = sj__now(c);
        int near = x - c->click_x <= 4 && c->click_x - x <= 4 && y - c->click_y <= 4 && c->click_y - y <= 4;
        int timed = c->mode == SJ__MODE_WINDOW || c->target.time_ms;
        c->clicks = (timed && near && c->clicks && (uint32_t)(now - c->click_time) < SJ_DCLICK_MS)
                    ? SJ__MIN(c->clicks + 1, 3) : 1;
        c->click_time = now; c->click_x = x; c->click_y = y;
        sj__cancel_key_press(c);
        if (c->active != SJ__NONE) return;           /* already captured */
#ifndef SJ_NO_LIST
        if (c->popup != SJ__NONE) {                  /* a press anywhere ends the popup */
            if (sj__in_rect(c->popup_r, x, y)) sj__popup_pick(c, sj__popup_row_at(c, x, y));
            else sj__popup_close(c);
            return;
        }
#endif
        h = sj__hit(c, x, y);
        if (h == SJ__NONE || sj__disabled(c, h)) return;
        if (sj__traits(c->desc[h].kind) & SJ__T_FOCUS) sj__set_focus(c, h, 0);
        else sj__set_focus(c, c->focus, 0);
        if (sj__traits(c->desc[h].kind) & SJ__T_CAPTURE) {
            c->active = h;
            sj__set_hot(c, h);
            sj__mark(c, h, SJ__D_PAINT);
            sj__w_press(c, h);
        }
    } else if (c->active != SJ__NONE && !c->key_press) {
        uint16_t a = c->active;
        c->active = SJ__NONE;
        sj__mark(c, a, SJ__D_PAINT);
        sj__w_release(c, a, sj__hit(c, x, y) == a);
        sj__set_hot(c, sj__hit(c, x, y));
    }
}

/* The innermost widget under the pointer that can still scroll takes it. */
void sj_push_wheel(sj_ctx *c, int dx, int dy)
{
    uint16_t h;
    if (!c || !c->n || (!dx && !dy)) return;
    sj__flush_move(c);
    if (!c->mouse_in || c->active != SJ__NONE) return;
#ifndef SJ_NO_LIST
    if (c->popup != SJ__NONE) {
        if (sj__in_rect(c->popup_r, c->mx, c->my)) sj__popup_wheel(c, dy);
        c->move_pending = 1;
        return;
    }
#endif
    for (h = sj__hit(c, c->mx, c->my); h != SJ__NONE; h = c->desc[h].parent)
        if (!sj__disabled(c, h) && sj__w_wheel(c, h, dx, dy)) break;
    c->move_pending = 1;
}

void sj_push_key(sj_ctx *c, int key, int mods, int state)
{
    uint16_t b;
    int app_mods = mods & (SJ_MOD_SHIFT | SJ_MOD_CTRL | SJ_MOD_ALT | SJ_MOD_CMD);
    if (!c) return;
    sj__flush_move(c);
    c->mods = mods;
    if (state == 0) {
        if (c->key_press && key == SJ_KEY_SPACE) {
            uint16_t a = c->active;
            c->active = SJ__NONE;
            c->key_press = 0;
            sj__mark(c, a, SJ__D_PAINT);
            sj__w_key_up(c, a);
        }
        return;
    }
    if (c->n && c->focus != SJ__NONE && !sj__disabled(c, c->focus) &&
        sj__w_key(c, c->focus, key, mods, state == 2))
        return;
    if (c->n) {
        if (key == SJ_KEY_ESCAPE && c->key_press) { sj__cancel_key_press(c); return; }
        if (key == SJ_KEY_TAB && !(app_mods & ~SJ_MOD_SHIFT)) {
            b = sj__tab_next(c, (app_mods & SJ_MOD_SHIFT) ? -1 : 1);
            if (b != SJ__NONE) sj__set_focus(c, b, 1);
            return;
        }
        if ((key == SJ_KEY_ENTER || key == SJ_KEY_ESCAPE) && state == 1 && !app_mods &&
            (b = sj__flagged_button(c, key == SJ_KEY_ENTER ? SJ_F_DEFAULT : SJ_F_CANCEL)) != SJ__NONE) {
            if (c->desc[b].id) sj__emit(c, SJ_CLICK, c->desc[b].id, 1, 0);
            return;
        }
        if (key == SJ_KEY_ESCAPE && state == 1 && !app_mods && (b = (uint16_t)sj__scope(c)) != 0) {
            sj__emit(c, SJ_CLOSE, c->desc[b].id, 0, 0);  /* a dialog without a cancel button */
            return;
        }
    }
    sj__emit(c, SJ_KEY, c->n && c->focus != SJ__NONE ? c->desc[c->focus].id : 0, key, app_mods);
}

void sj_push_focus(sj_ctx *c, int focused)
{
    if (!c) return;
    c->win_active = (uint8_t)!!focused;
    if (c->ed.node != SJ__NONE) {             /* the caret shows only in the active window */
        sj__mark(c, c->ed.node, SJ__D_PAINT);
        if (focused) sj__edit_wake(c);
    }
    if (focused) return;
#ifndef SJ_NO_LIST
    sj__popup_close(c);
#endif
    if (c->active != SJ__NONE) {             /* window lost the focus mid-press */
        uint16_t a = c->active;
        int keyed = c->key_press;
        c->active = SJ__NONE;
        c->key_press = 0;
        sj__mark(c, a, SJ__D_PAINT);
        if (!keyed) sj__w_release(c, a, 0);
    }
    c->mouse_in = 0;
    c->move_pending = 1;
}

void sj_push_close(sj_ctx *c)
{
    if (!c) return;
    sj__emit(c, SJ_CLOSE, 0, 0, 0);
    c->close_pending = 1;
}

void sj_push_wake(sj_ctx *c)
{
    if (c) sj__emit(c, SJ_WAKE, 0, 0, 0);
}

/* ---- the loop ------------------------------------------------------------------------------------ */

/* Every text size changes: the same full relayout as a new scale. */
void sj_set_font(sj_ctx *c, const sj_font *font)
{
    unsigned i;
    sj_rect all;
    if (!c) return;
    memset(&c->font, 0, sizeof c->font);
    if (font && font->metrics && font->advance && font->glyph) c->font = *font;
    for (i = 0; i < c->n; i++) c->nodes[i].dirty |= SJ__D_LAYOUT | SJ__D_CHILD | SJ__D_PAINT;
    c->layout_pending = 1;
    all.x = 0; all.y = 0; all.w = c->win_w; all.h = c->win_h;
    sj__damage(c, all);
}

void sj_set_target(sj_ctx *c, const sj_target *t)
{
    if (!c) return;
    memset(&c->target, 0, sizeof c->target);
    if (t) c->target = *t;
    c->mode = SJ__MODE_OFFSCREEN;
}

void sj_wake(sj_ctx *c)
{
    if (!c) return;
#ifndef SJ_NO_BACKEND
    if (c->mode != SJ__MODE_OFFSCREEN) { sj_plat_wake(c); return; }
#endif
    if (c->target.wake) c->target.wake(c->target.user);
}

/* Calls sync on every node the app touched. */
static void sj__sync_pass(sj_ctx *c)
{
    unsigned i = 0;
    while (i < c->n) {
        sj__node *N = &c->nodes[i];
        if (!N->dirty) { i = c->desc[i].end; continue; }
        if (N->dirty & SJ__D_TOUCHED) {
            N->dirty &= (uint8_t)~SJ__D_TOUCHED;
            sj__w_sync(c, i);
        }
        i = (N->dirty & SJ__D_CHILD) ? i + 1 : c->desc[i].end;
    }
}

/* Turns paint marks into damage and clears every dirty bit. */
static void sj__collect_pass(sj_ctx *c)
{
    unsigned i = 0, hidden_end = 0;
    while (i < c->n) {
        sj__node *N = &c->nodes[i];
        unsigned bits = N->dirty;
        if (!bits) { i = c->desc[i].end; continue; }
        N->dirty = 0;
        if ((N->state & SJ__S_HIDDEN) && hidden_end <= i) hidden_end = c->desc[i].end;
        if ((bits & SJ__D_PAINT) && i >= hidden_end) sj__damage_node(c, i);
        i = (bits & SJ__D_CHILD) ? i + 1 : c->desc[i].end;
    }
}

#ifndef SJ_NO_BACKEND
static int sj__logical(const sj_ctx *c, int px)
{
    return (px * 256 + c->scale - 1) / c->scale;
}

static int sj__open_window(sj_ctx *c)
{
    sj_plat_window win;
    const sj_node_desc *d = &c->desc[0];
    int len;
    sj__layout(c);                                   /* measured size at the current scale */
    win.title = sj__node_text(c, 0, &len);
    win.min_w = sj__c16(sj__logical(c, c->nodes[0].mw));
    win.min_h = sj__c16(sj__logical(c, c->nodes[0].mh));
    win.w = SJ__MAX(d->w, win.min_w);
    win.h = SJ__MAX(d->h, win.min_h);
    win.resizable = !(d->flags & SJ_F_NORESIZE);
    if (!sj_plat_open(c, &win)) {
        sj__error(c, "could not open the window", NULL, 0);
        return 0;
    }
    c->open = 1;
    c->min_w = c->nodes[0].mw;
    c->min_h = c->nodes[0].mh;
    return 1;
}
#endif

int32_t sj_frame(sj_ctx *c)
{
    unsigned long arranged;
    int32_t t;
    if (!c) return -1;
    sj__flush_move(c);
    if (!c->n) return -1;
#ifndef SJ_NO_BACKEND
    if (c->mode == SJ__MODE_WINDOW) {
        if (!c->open && !sj__open_window(c)) { c->quit = 1; return -1; }
        if (c->open && (c->nodes[0].mw != c->min_w || c->nodes[0].mh != c->min_h)) {
            c->min_w = c->nodes[0].mw;
            c->min_h = c->nodes[0].mh;
            sj_plat_set_min_size(c, sj__c16(sj__logical(c, c->min_w)),
                                 sj__c16(sj__logical(c, c->min_h)));
        }
    }
#endif
    if (!c->fb.pixels) return -1;
    if (c->nodes[0].dirty & (SJ__D_CHILD | SJ__D_TOUCHED)) sj__sync_pass(c);
    arranged = c->stats.arranged;
    sj__layout(c);
    if (arranged != c->stats.arranged && c->active == SJ__NONE) {
        c->move_pending = 1;                 /* things moved under a still pointer */
        sj__flush_move(c);
    }
    if (c->moved) { c->moved = 0; sj__emit(c, SJ_LAYOUT, 0, 0, 0); }
    t = sj__edit_frame(c);
    if (c->nodes[0].dirty) sj__collect_pass(c);
    if (c->n_damage) {
        sj__render(c);
#ifndef SJ_NO_BACKEND
        if (c->mode == SJ__MODE_WINDOW) sj_plat_present(c, c->damage, c->n_damage);
#endif
        if (c->mode == SJ__MODE_OFFSCREEN && c->target.push) {
            int k;
            for (k = 0; k < c->n_damage; k++) {
                sj_rect r = c->damage[k];
                const unsigned char *px = (const unsigned char *)c->fb.pixels +
                    (r.y - c->fb.y0) * c->fb.stride + (r.x - c->fb.x0) * (int)sizeof(sj__pixel);
                c->target.push(c->target.user, r.x, r.y, r.w, r.h, px, c->fb.stride);
            }
        }
        c->n_damage = 0;
    }
    c->stats.frames++;
    return t;
}

int sj_wait(sj_ctx *c)
{
    int32_t t;
    if (!c) return 0;
    if (c->mode == SJ__MODE_NONE) {
#ifdef SJ_NO_BACKEND
        sj__error(c, "no backend: call sj_set_target first", NULL, 0);
        return 0;
#else
        c->mode = SJ__MODE_WINDOW;
#endif
    }
    /* the window closes once the app has seen SJ_CLOSE without cancelling it */
    if (c->quit || c->close_pending == 2 || (c->mode == SJ__MODE_WINDOW && !c->n)) {
        if (!c->n && !c->quit) sj__error(c, "nothing loaded", NULL, 0);
#ifndef SJ_NO_BACKEND
        if (c->open) { sj_plat_close(c); c->open = 0; }
#endif
        c->quit = 1;
        return 0;
    }
    t = sj_frame(c);
    if (c->quit) return 0;
    if (c->ev_head != c->ev_tail) return 1;
#ifndef SJ_NO_BACKEND
    if (c->mode == SJ__MODE_WINDOW) { sj_plat_wait(c, t); return 1; }
#endif
    if (c->target.wait) c->target.wait(c->target.user, t);
    return 1;
}
/* ---- src/layout.c ---- */
/* Layout: rows and columns with grow, padding, gap and align.
   Measure runs bottom-up as a reverse loop over the preorder array; it never
   depends on the space a node is given, so a resize only arranges. Arrange runs
   top-down as a forward loop and skips clean subtrees. */

typedef struct sj__item {
    int base, grow, lo, hi, size;
    uint8_t frozen;
} sj__item;

static int sj__is_container(unsigned kind)
{
    return (sj__traits(kind) & SJ__T_CONTAINER) != 0;
}

/* Containers that stack their children: row-wise or column-wise. */
static int sj__is_row(const sj_node_desc *d)
{
    return d->kind == SJ_K_ROW || (d->kind == SJ_K_RADIOGROUP && (d->flags & SJ_F_ROW));
}

/* A dialog's title line sits above its children. */
static int sj__title_h(sj_ctx *c, unsigned i)
{
#ifndef SJ_NO_DIALOG
    if (c->desc[i].kind == SJ_K_DIALOG) return sj__dialog_title_h(c, i);
#endif
    (void)c; (void)i;
    return 0;
}

/* Laid out by its parent: visible, and not a dialog (those float). */
static int sj__in_flow(const sj_ctx *c, unsigned i)
{
    return !(c->nodes[i].state & SJ__S_HIDDEN) && c->desc[i].kind != SJ_K_DIALOG;
}

/* min (k = 0) or max (k = 2) along an axis (0 = x, 1 = y), physical px */
static int sj__minmax(const sj_ctx *c, unsigned i, int k, int axis, int none)
{
    const sj_node_desc *d = &c->desc[i];
    int v;
    if (!(d->flags & SJ_F_MINMAX)) return none;
    v = (int)c->args[d->args + k + axis];
    return (k == 2 && v <= 0) ? none : sj__px(c, v);
}

static void sj__measure(sj_ctx *c, unsigned i)
{
    const sj_node_desc *d = &c->desc[i];
    sj__node *N = &c->nodes[i];
    int w = 0, h = 0;
#ifndef SJ_NO_SCROLL
    if (d->kind == SJ_K_SCROLL) sj__scroll_measure(c, i, &w, &h);
    else
#endif
#ifndef SJ_NO_TABS
    if (d->kind == SJ_K_TABS) sj__tabs_measure(c, i, &w, &h);
    else
#endif
    if (sj__is_container(d->kind)) {
        int row = sj__is_row(d), main = 0, cross = 0, k = 0;
        unsigned j;
        for (j = i + 1; j < d->end; j = c->desc[j].end) {
            const sj__node *C = &c->nodes[j];
            if (!sj__in_flow(c, j)) continue;
            main += row ? C->mw : C->mh;
            cross = SJ__MAX(cross, row ? C->mh : C->mw);
            k++;
        }
        if (k > 1) main += sj__px(c, d->gap) * (k - 1);
        w = (row ? main : cross) + sj__px(c, d->pad[1]) + sj__px(c, d->pad[3]);
        h = (row ? cross : main) + sj__px(c, d->pad[0]) + sj__px(c, d->pad[2]);
#ifndef SJ_NO_DIALOG
        if (d->kind == SJ_K_DIALOG) sj__dialog_measure(c, i, &w, &h);
#endif
    } else {
        sj__w_measure(c, i, &w, &h);
    }
    if (d->w >= 0) w = sj__px(c, d->w);
    if (d->h >= 0) h = sj__px(c, d->h);
    w = SJ__MAX(SJ__MIN(w, sj__minmax(c, i, 2, 0, 32767)), sj__minmax(c, i, 0, 0, 0));
    h = SJ__MAX(SJ__MIN(h, sj__minmax(c, i, 2, 1, 32767)), sj__minmax(c, i, 0, 1, 0));
    N->mw = sj__c16(w);
    N->mh = sj__c16(h);
    N->dirty = (uint8_t)((N->dirty & ~SJ__D_LAYOUT) | SJ__D_ARRANGE);
    c->stats.measured++;
}

/* Splits free (which may be negative) among the growing items by weight.
   Item k gets free*G_k/G - free*G_(k-1)/G with G_k the prefix sum of the
   weights, so the shares add up to exactly free. Items that hit their min or
   max are frozen and the rest is split again. */
static void sj__distribute(sj__item *it, int k, int free)
{
    int round, j, total = free;
    for (j = 0; j < k; j++) { it[j].size = it[j].base; it[j].frozen = it[j].grow == 0; }
    for (round = 0; round <= k; round++) {
        int32_t g = 0, cum = 0, acc = 0;
        int clamped = 0;
        for (j = 0; j < k; j++) if (!it[j].frozen) g += it[j].grow;
        if (g == 0 || free == 0) break;
        for (j = 0; j < k; j++) {
            int t;
            int32_t share;
            if (it[j].frozen) continue;
            cum += it[j].grow;
            share = (int32_t)((int64_t)free * cum / g) - acc;
            acc += share;
            t = it[j].base + (int)share;
            if (t < it[j].lo) { t = it[j].lo; it[j].frozen = 1; clamped = 1; }
            if (t > it[j].hi) { t = it[j].hi; it[j].frozen = 1; clamped = 1; }
            it[j].size = t;
        }
        if (!clamped) break;
        free = total;
        for (j = 0; j < k; j++) {
            if (it[j].frozen) free -= it[j].size - it[j].base;
            else it[j].size = it[j].base;
        }
    }
}

static void sj__place(sj_ctx *c, unsigned i, int x, int y, int w, int h)
{
    sj__node *N = &c->nodes[i];
    int leaf = !sj__is_container(c->desc[i].kind);
    if (N->x == x && N->y == y && N->w == w && N->h == h) return;
    c->moved = 1;
    if (leaf) sj__damage_node(c, i);
    N->x = sj__c16(x); N->y = sj__c16(y);
    N->w = sj__c16(SJ__MAX(w, 0)); N->h = sj__c16(SJ__MAX(h, 0));
    if (leaf) sj__damage_node(c, i);
    else N->dirty |= SJ__D_ARRANGE;
}

/* Places the children of a row, column or window. */
static void sj__arrange(sj_ctx *c, unsigned i)
{
    const sj_node_desc *d = &c->desc[i];
    const sj__node *N = &c->nodes[i];
    int row = sj__is_row(d);
    int top = sj__px(c, d->pad[0]) + sj__title_h(c, i);
    int x0 = N->x + sj__px(c, d->pad[3]), y0 = N->y + top;
    int iw = SJ__MAX(N->w - sj__px(c, d->pad[1]) - sj__px(c, d->pad[3]), 0);
    int ih = SJ__MAX(N->h - top - sj__px(c, d->pad[2]), 0);
    int main = row ? iw : ih, cross = row ? ih : iw;
    int gap = sj__px(c, d->gap), k = 0, j, used, rest, lead = 0, extra = 0, pos;
    unsigned ch, ca = (unsigned)(d->align >> 3) & 7u, ma = d->align & 7u;
    unsigned char *mark = c->hi;
    sj__item *it;

    for (ch = i + 1; ch < d->end; ch = c->desc[ch].end)
        if (sj__in_flow(c, ch)) k++;
    if (!k) return;
    it = (sj__item *)sj__alloc_scratch(c, (size_t)k * sizeof *it);
    if (!it) { sj__error(c, "out of memory arranging node %d", NULL, (long)i); return; }

    j = 0;
    for (ch = i + 1; ch < d->end; ch = c->desc[ch].end) {
        const sj_node_desc *cd = &c->desc[ch];
        if (!sj__in_flow(c, ch)) continue;
        it[j].base = row ? c->nodes[ch].mw : c->nodes[ch].mh;
        it[j].grow = cd->grow ? cd->grow : ((row ? cd->w : cd->h) == SJ_FILL);
        it[j].lo = sj__minmax(c, ch, 0, !row, 0);
        it[j].hi = sj__minmax(c, ch, 2, !row, 32767);
        j++;
    }
    used = gap * (k - 1);
    for (j = 0; j < k; j++) used += it[j].base;
    sj__distribute(it, k, main - used);
    used = gap * (k - 1);
    for (j = 0; j < k; j++) used += it[j].size;
    rest = main - used;
    if (ma == SJ_A_CENTER) lead = rest / 2;
    else if (ma == SJ_A_END) lead = rest;
    else if (ma == SJ_A_BETWEEN && k > 1) extra = SJ__MAX(rest, 0);
    pos = (row ? x0 : y0) + SJ__MAX(lead, 0);

    j = 0;
    for (ch = i + 1; ch < d->end; ch = c->desc[ch].end) {
        const sj_node_desc *cd = &c->desc[ch];
        unsigned a = (unsigned)(cd->flags >> 8) & 7u;
        int fixed = (row ? cd->h : cd->w) >= 0, cs, co = 0;
        if (!sj__in_flow(c, ch)) continue;
        if (!a) a = ca ? ca : SJ_A_STRETCH;
        if ((row ? cd->h : cd->w) == SJ_FILL) a = SJ_A_STRETCH;
        if (a == SJ_A_STRETCH && !fixed) {
            cs = SJ__MAX(SJ__MIN(cross, sj__minmax(c, ch, 2, row, 32767)), sj__minmax(c, ch, 0, row, 0));
        } else {
            cs = SJ__MIN(row ? c->nodes[ch].mh : c->nodes[ch].mw, cross);
            if (a == SJ_A_CENTER) co = (cross - cs) / 2;
            else if (a == SJ_A_END) co = cross - cs;
        }
        if (row) sj__place(c, ch, pos, y0 + co, it[j].size, cs);
        else     sj__place(c, ch, x0 + co, pos, cs, it[j].size);
        pos += it[j].size + gap;
        if (extra && j < k - 1)
            pos += extra * (j + 1) / (k - 1) - extra * j / (k - 1);
        j++;
    }
    c->hi = mark;
}

static void sj__layout(sj_ctx *c)
{
    unsigned i;
    if (!c->n) return;
    if (c->layout_pending) {
        for (i = c->n; i-- > 0;)
            if (c->nodes[i].dirty & SJ__D_LAYOUT) sj__measure(c, i);
        c->layout_pending = 0;
    }
    sj__place(c, 0, 0, 0, c->win_w, c->win_h);
    for (i = 0; i < c->n;) {
        sj__node *N = &c->nodes[i];
        if ((N->state & SJ__S_HIDDEN) || !(N->dirty & (SJ__D_ARRANGE | SJ__D_CHILD))) {
            i = c->desc[i].end;
            continue;
        }
        if (N->dirty & SJ__D_ARRANGE) {
            unsigned kind = c->desc[i].kind;
            N->dirty &= (uint8_t)~SJ__D_ARRANGE;
            if (sj__is_container(kind)) {
#ifndef SJ_NO_SCROLL
                if (kind == SJ_K_SCROLL) sj__scroll_arrange(c, i);
                else
#endif
#ifndef SJ_NO_TABS
                if (kind == SJ_K_TABS) sj__tabs_arrange(c, i);
                else
#endif
                sj__arrange(c, i);
#ifndef SJ_NO_DIALOG
                if (kind == SJ_K_WINDOW) sj__dialog_place(c);
#endif
                c->stats.arranged++;
            }
        }
        i++;
    }
}
/* ---- src/render.c ---- */
/* Draw list and software rasterizer. Pixels are 0x00RRGGBB in native order;
   colors are 0xAARRGGBB with straight alpha. */

#if SJ_CORNER_CACHE < 2
#error "SJ_CORNER_CACHE must be >= 2 (a rounded border needs two masks)"
#endif

/* ---- rasterizer -------------------------------------------------------- */

/* a in 0..256 */
static uint32_t sj__blend(uint32_t d, uint32_t s, unsigned a)
{
    unsigned na = 256 - a;
    uint32_t rb = (((s & 0x00FF00FFu) * a + (d & 0x00FF00FFu) * na) >> 8) & 0x00FF00FFu;
    uint32_t g  = (((s & 0x0000FF00u) * a + (d & 0x0000FF00u) * na) >> 8) & 0x0000FF00u;
    return rb | g;
}

static unsigned sj__a256(unsigned a) { return a + (a >> 7); }

static sj__pixel *sj__pixel_at(const sj_ctx *c, int x, int y)
{
    const sj_surface *s = &c->r.s;
    return (sj__pixel *)(void *)((unsigned char *)s->pixels + (y - s->y0) * s->stride) + (x - s->x0);
}

static void sj__span(sj__pixel *p, int n, uint32_t color, unsigned a)
{
    uint32_t rgb = color & 0x00FFFFFFu;
    if (a >= 256) { while (n-- > 0) *p++ = rgb; }
    else if (a) { while (n-- > 0) { *p = sj__blend(*p, rgb, a); p++; } }
}

static void sj__plot(sj__pixel *p, uint32_t color, unsigned a, unsigned cov)
{
    if (cov) *p = sj__blend(*p, color & 0x00FFFFFFu, (a * sj__a256(cov)) >> 8);
}

/* Quarter-circle coverage for radius r, r*r bytes; (0, 0) is the outer
   corner. 4x4 subsamples per pixel, all in integers. */
static const uint8_t *sj__corner(sj_ctx *c, int r)
{
    int k, best = 0, i, j;
    uint8_t *m;
    for (k = 0; k < SJ_CORNER_CACHE; k++) {
        if (c->corner_r[k] == r) { c->corner_age[k] = ++c->corner_clock; return c->corner + k * SJ_MAX_RADIUS * SJ_MAX_RADIUS; }
        if ((uint8_t)(c->corner_clock - c->corner_age[k]) > (uint8_t)(c->corner_clock - c->corner_age[best]))
            best = k;
    }
    m = c->corner + best * SJ_MAX_RADIUS * SJ_MAX_RADIUS;
    for (j = 0; j < r; j++) {
        for (i = 0; i < r; i++) {
            int n = 0, sx, sy;
            for (sy = 0; sy < 4; sy++) {
                for (sx = 0; sx < 4; sx++) {
                    int dx = 8 * r - (2 * (4 * i + sx) + 1), dy = 8 * r - (2 * (4 * j + sy) + 1);
                    n += dx * dx + dy * dy <= 64 * r * r;
                }
            }
            m[j * r + i] = (uint8_t)(n * 255 / 16);
        }
    }
    c->corner_r[best] = (uint8_t)r;
    c->corner_age[best] = ++c->corner_clock;
    return m;
}

/* Coverage of pixel (i, j) in a w x h rounded rect; m is the radius-r mask. */
static unsigned sj__rr_cov(const uint8_t *m, int r, int w, int h, int i, int j)
{
    int ci, cj;
    if (i < 0 || j < 0 || i >= w || j >= h) return 0;
    ci = i < r ? i : (w - 1 - i < r ? w - 1 - i : -1);
    cj = j < r ? j : (h - 1 - j < r ? h - 1 - j : -1);
    if (ci < 0 || cj < 0) return 255;
    return m[cj * r + ci];
}

static int sj__clip_cmd(const sj_ctx *c, const sj__cmd *k, sj_rect *out)
{
    sj_rect r;
    r.x = k->x; r.y = k->y; r.w = k->w; r.h = k->h;
    *out = sj__intersect(r, c->r.clip);
    return out->w > 0 && out->h > 0;
}

static int sj__radius(int r, int w, int h)
{
    r = SJ__MIN(r, SJ__MIN(w, h) / 2);
    return SJ__MAX(SJ__MIN(r, SJ_MAX_RADIUS), 0);
}

static void sj__raster_rect(sj_ctx *c, const sj__cmd *k)
{
    sj_rect r;
    int y;
    if (!sj__clip_cmd(c, k, &r)) return;
    for (y = r.y; y < r.y + r.h; y++)
        sj__span(sj__pixel_at(c, r.x, y), r.w, k->c, sj__a256(k->c >> 24));
}

/* Columns [i0, i1) of row y of the shape at k, clipped to the visible x0..x1. */
static void sj__fill_cols(sj_ctx *c, const sj__cmd *k, int y, int i0, int i1, int x0, int x1, unsigned a)
{
    i0 = SJ__MAX(i0 + k->x, x0);
    i1 = SJ__MIN(i1 + k->x, x1);
    if (i1 > i0) sj__span(sj__pixel_at(c, i0, y), i1 - i0, k->c, a);
}

/* Rounded fill (thick == 0) or a border of thickness thick inside the rect.
   Only the corner columns of the corner rows need coverage per pixel; the
   rest of every row is either all ink or none. */
static void sj__raster_round(sj_ctx *c, const sj__cmd *k, int thick)
{
    sj_rect r;
    int rad = sj__radius(k->a, k->w, k->h), ri = 0, t = thick, band, x, y, x0, x1, side;
    unsigned a = sj__a256(k->c >> 24);
    const uint8_t *mo = NULL, *mi = NULL;
    if (!sj__clip_cmd(c, k, &r)) return;
    if (rad) mo = sj__corner(c, rad);
    if (t) {
        t = SJ__MIN(t, SJ__MIN(k->w, k->h) / 2 + 1);
        ri = sj__radius(rad - t, k->w - 2 * t, k->h - 2 * t);
        if (ri) mi = sj__corner(c, ri);
    }
    band = SJ__MAX(rad, t);
    x0 = r.x;
    x1 = r.x + r.w;
    side = SJ__MIN(band, k->w);
    for (y = r.y; y < r.y + r.h; y++) {
        int j = y - k->y;
        if (j >= band && j < k->h - band) {      /* plain rows */
            if (!t) { sj__span(sj__pixel_at(c, x0, y), r.w, k->c, a); continue; }
            sj__fill_cols(c, k, y, 0, t, x0, x1, a);
            sj__fill_cols(c, k, y, SJ__MAX(t, k->w - t), k->w, x0, x1, a);
            continue;
        }
        if (!t || j < t || j >= k->h - t) sj__fill_cols(c, k, y, band, k->w - band, x0, x1, a);
        for (x = x0; x < x1; x++) {
            int i = x - k->x;
            unsigned cov;
            if (i >= side && i < k->w - band) { x = k->x + k->w - band - 1; continue; }   /* the middle */
            cov = rad ? sj__rr_cov(mo, rad, k->w, k->h, i, j) : 255;
            if (t && cov) {
                unsigned in = ri ? sj__rr_cov(mi, ri, k->w - 2 * t, k->h - 2 * t, i - t, j - t)
                                 : (i >= t && j >= t && i < k->w - t && j < k->h - t) * 255u;
                cov = cov > in ? cov - in : 0;
            }
            sj__plot(sj__pixel_at(c, x, y), k->c, a, cov);
        }
    }
}

/* A font engine's glyphs: 8-bit coverage. */
static void sj__raster_text_aa(sj_ctx *c, const sj__cmd *k, const sj__cmd_text *t, sj_rect clip)
{
    int px = k->b, pen = k->x, base = k->y + t->base, i = 0;
    unsigned a = sj__a256(k->c >> 24);
    while (i < t->len && pen < clip.x + clip.w) {
        int cp = sj__utf8_next(t->s, t->len, &i), x, y;
        sj_glyph g;
        if (c->font.glyph(c->font.user, px, cp, &g)) {
            int x0 = SJ__MAX(pen + g.x, clip.x), x1 = SJ__MIN(pen + g.x + g.w, clip.x + clip.w);
            int y0 = SJ__MAX(base + g.y, clip.y), y1 = SJ__MIN(base + g.y + g.h, clip.y + clip.h);
            for (y = y0; y < y1; y++) {
                const uint8_t *row = g.a + (y - base - g.y) * g.stride - (pen + g.x);
                sj__pixel *p = sj__pixel_at(c, x0, y);
                for (x = x0; x < x1; x++, p++) sj__plot(p, k->c, a, row[x]);
            }
        }
        pen += c->font.advance(c->font.user, px, cp);
    }
}

static void sj__raster_text(sj_ctx *c, const sj__cmd *k, const sj__cmd_text *t)
{
    sj_rect clip;
    int z = sj__zoom(c), pen = k->x, base = k->y + t->base, i = 0;
    unsigned a = sj__a256(k->c >> 24);
    if (!sj__clip_cmd(c, k, &clip)) return;
    if (c->font.glyph) { sj__raster_text_aa(c, k, t, clip); return; }
    while (i < t->len && pen < clip.x + clip.w) {
        const sj__glyph *g = sj__glyph_for(sj__utf8_next(t->s, t->len, &i));
        int gx = pen + g->xoff * z, gy = base + g->yoff * z, bw = (g->w + 7) / 8, row, col;
        for (row = 0; row < g->h; row++) {
            const uint8_t *bits = sj__font6x13_bits + g->off + row * bw;
            int y, y0 = gy + row * z;
            for (y = SJ__MAX(y0, clip.y); y < SJ__MIN(y0 + z, clip.y + clip.h); y++) {
                for (col = 0; col < g->w; col++) {
                    int x0 = gx + col * z, x1 = x0 + z;
                    if (!(bits[col >> 3] & (0x80 >> (col & 7)))) continue;
                    x0 = SJ__MAX(x0, clip.x);
                    x1 = SJ__MIN(x1, clip.x + clip.w);
                    if (x1 > x0) sj__span(sj__pixel_at(c, x0, y), x1 - x0, k->c, a);
                }
            }
        }
        pen += g->adv * z;
    }
}

/* 16 or 32 px 4-bit masks, nearest-scaled to the command's rect. */
static void sj__raster_icon(sj_ctx *c, const sj__cmd *k)
{
    sj_rect r;
    int size = SJ__MIN(k->w, k->h) >= 24 ? 32 : 16, x, y;
    const uint8_t *m = size == 32 ? sj__icon_check32 : sj__icon_check16;
    unsigned a = sj__a256(k->c >> 24);
    if (!sj__clip_cmd(c, k, &r)) return;
    for (y = r.y; y < r.y + r.h; y++) {
        int sy = (y - k->y) * size / k->h;
        sj__pixel *p = sj__pixel_at(c, r.x, y);
        for (x = r.x; x < r.x + r.w; x++, p++) {
            int sx = (x - k->x) * size / k->w;
            unsigned v = m[sy * (size / 2) + sx / 2];
            v = (sx & 1) ? v & 15u : v >> 4;
            sj__plot(p, k->c, a, v * 17u);
        }
    }
}

#ifndef SJ_NO_IMAGE
/* Nearest-neighbour scaled to the command's rect, straight alpha. */
static void sj__raster_image(sj_ctx *c, const sj__cmd *k, const sj_image *img)
{
    sj_rect r;
    int x, y;
    if (!sj__clip_cmd(c, k, &r) || img->w <= 0 || img->h <= 0) return;
    for (y = r.y; y < r.y + r.h; y++) {
        const uint32_t *row = img->pixels + (size_t)((int64_t)(y - k->y) * img->h / k->h) * (size_t)img->stride;
        sj__pixel *p = sj__pixel_at(c, r.x, y);
        for (x = r.x; x < r.x + r.w; x++, p++) {
            uint32_t s = row[(int64_t)(x - k->x) * img->w / k->w];
            unsigned a = s >> 24;
            if (a == 255) *p = s & 0x00FFFFFFu;
            else if (a) *p = sj__blend(*p, s, sj__a256(a));
        }
    }
}
#endif

static void sj__raster_clip(sj_ctx *c, const sj__cmd *k)
{
    sj__raster *R = &c->r;
    if (k->op == SJ__OP_CLIP_POP) {
        if (R->overflow) R->overflow--;
        else if (R->depth) R->clip = R->stack[--R->depth];
        return;
    }
    if (R->depth == SJ_MAX_CLIP) { R->overflow++; return; }
    {
        sj_rect r;
        r.x = k->x; r.y = k->y; r.w = k->w; r.h = k->h;
        R->stack[R->depth++] = R->clip;
        R->clip = sj__intersect(R->clip, r);
    }
}

/* ---- draw list ------------------------------------------------------------- */

static void sj__dl_flush(sj_ctx *c)
{
    int i = 0;
    while (i < c->dl_n) {
        const sj__cmd *k = &c->dl[i].cmd;
        switch (k->op) {
        case SJ__OP_RECT:   sj__raster_rect(c, k); break;
        case SJ__OP_RRECT:  sj__raster_round(c, k, 0); break;
        case SJ__OP_BORDER: sj__raster_round(c, k, k->b); break;
        case SJ__OP_TEXT:   sj__raster_text(c, k, &c->dl[i + 1].text); i++; break;
        case SJ__OP_ICON:   sj__raster_icon(c, k); break;
#ifndef SJ_NO_IMAGE
        case SJ__OP_IMAGE:  sj__raster_image(c, k, c->dl[i + 1].img); i++; break;
#endif
        default:            sj__raster_clip(c, k); break;
        }
        i++;
    }
    c->dl_n = 0;
}

/* NULL when the command misses the region being drawn. */
static sj__cmd *sj__dl_add(sj_ctx *c, int op, sj_rect r, int slots, int cull)
{
    sj__cmd *k;
    if (cull) {
        sj_rect x = sj__intersect(r, c->dl_cull);
        if (x.w <= 0 || x.h <= 0) return NULL;
    }
    if (c->dl_n + slots > SJ_DRAWLIST_SLOTS) sj__dl_flush(c);
    k = &c->dl[c->dl_n].cmd;
    c->dl_n += slots;
    memset(k, 0, sizeof *k);
    k->op = (uint8_t)op;
    k->x = r.x; k->y = r.y; k->w = r.w; k->h = r.h;
    return k;
}

static void sj__dl_rect(sj_ctx *c, sj_rect r, uint32_t color)
{
    sj__cmd *k;
    if (!(color >> 24) || !(k = sj__dl_add(c, SJ__OP_RECT, r, 1, 1))) return;
    k->c = color;
}

static void sj__dl_rrect(sj_ctx *c, sj_rect r, int radius, uint32_t color)
{
    sj__cmd *k;
    if (!(color >> 24) || !(k = sj__dl_add(c, radius > 0 ? SJ__OP_RRECT : SJ__OP_RECT, r, 1, 1))) return;
    k->a = (uint8_t)SJ__MIN(radius, 255);
    k->c = color;
}

static void sj__dl_border(sj_ctx *c, sj_rect r, int radius, int thick, uint32_t color)
{
    sj__cmd *k;
    if (!(color >> 24) || thick <= 0 || !(k = sj__dl_add(c, SJ__OP_BORDER, r, 1, 1))) return;
    k->a = (uint8_t)SJ__MIN(radius, 255);
    k->b = (uint16_t)thick;
    k->c = color;
}

/* box: the line box, starting at the pen position; base: ascent below box.y */
static void sj__dl_text(sj_ctx *c, sj_rect box, int px, int base, uint32_t color, const char *s, int len)
{
    sj__cmd *k;
    sj__cmd_text *t;
    if (!(color >> 24) || len <= 0 || !(k = sj__dl_add(c, SJ__OP_TEXT, box, 2, 1))) return;
    k->b = (uint16_t)px;
    k->c = color;
    t = &((sj__slot *)(void *)k)[1].text;
    t->s = s;
    t->len = (uint16_t)SJ__MIN(len, 0xFFFF);
    t->base = (int16_t)base;
}

static void sj__dl_icon(sj_ctx *c, sj_rect r, int icon, uint32_t color)
{
    sj__cmd *k;
    if (!(color >> 24) || r.w <= 0 || r.h <= 0 || !(k = sj__dl_add(c, SJ__OP_ICON, r, 1, 1))) return;
    k->a = (uint8_t)icon;
    k->c = color;
}

#ifndef SJ_NO_IMAGE
static void sj__dl_image(sj_ctx *c, sj_rect r, const sj_image *img)
{
    sj__cmd *k;
    if (!img || !img->pixels || r.w <= 0 || r.h <= 0 || !(k = sj__dl_add(c, SJ__OP_IMAGE, r, 2, 1))) return;
    ((sj__slot *)(void *)k)[1].img = img;
}
#endif

static void sj__dl_clip_push(sj_ctx *c, sj_rect r) { sj__dl_add(c, SJ__OP_CLIP_PUSH, r, 1, 0); }

static void sj__dl_clip_pop(sj_ctx *c)
{
    sj_rect r;
    memset(&r, 0, sizeof r);
    sj__dl_add(c, SJ__OP_CLIP_POP, r, 1, 0);
}

/* ---- render pass ------------------------------------------------------------ */

/* Redraws every visible node that touches a damage rect, in painter's order.
   Containers are always entered: an overflowing child may lie outside them. */
static void sj__render(sj_ctx *c)
{
    int k, out = sj__outset(c);
    sj_rect surf;
    c->r.s = c->fb;
    surf.x = c->fb.x0; surf.y = c->fb.y0; surf.w = c->fb.w; surf.h = c->fb.h;
    for (k = 0; k < c->n_damage; k++) {
        sj_rect R = sj__intersect(c->damage[k], surf);
        unsigned i = 0;
        if (R.w <= 0 || R.h <= 0) continue;
        c->dl_cull = R;
        c->r.clip = R;
        c->r.depth = 0;
        c->r.overflow = 0;
#ifndef SJ_NO_SCROLL
        int depth = 0;
        uint16_t open[SJ__SCROLL_NEST];           /* scroll areas being drawn, innermost last */
        sj_rect cull[SJ__SCROLL_NEST + 1];
        cull[0] = R;
#endif
        while (i < c->n) {
            sj_rect b;
#ifndef SJ_NO_SCROLL
            while (depth && i >= c->desc[open[depth - 1]].end) {
                sj__dl_clip_pop(c);
                c->dl_cull = cull[--depth];
                sj__scroll_bars(c, open[depth]);
            }
#endif
            if (c->nodes[i].state & SJ__S_HIDDEN) { i = c->desc[i].end; continue; }
#ifndef SJ_NO_DIALOG
            if (c->desc[i].kind == SJ_K_DIALOG) sj__dl_rect(c, R, c->theme->scrim);  /* dims all below */
#endif
            b = sj__intersect(sj__inflate(sj__node_rect(c, i), out), c->dl_cull);
            if (b.w > 0 && b.h > 0) {
                if (c->nodes[i].state & SJ__S_SELECT) sj__draw_select(c, i);
                sj__w_draw(c, i);
            }
#ifndef SJ_NO_SCROLL
            if (c->desc[i].kind == SJ_K_SCROLL) {
                sj_rect v = sj__intersect(sj__scroll_view(c, i), c->dl_cull);
                if (v.w <= 0 || v.h <= 0 || depth == SJ__SCROLL_NEST) {
                    if (b.w > 0 && b.h > 0) sj__scroll_bars(c, i);
                    i = c->desc[i].end;
                    continue;
                }
                sj__dl_clip_push(c, v);
                open[depth++] = (uint16_t)i;
                cull[depth] = c->dl_cull = v;
            }
#endif
            i++;
        }
#ifndef SJ_NO_SCROLL
        while (depth) {
            sj__dl_clip_pop(c);
            c->dl_cull = cull[--depth];
            sj__scroll_bars(c, open[depth]);
        }
#endif
#ifndef SJ_NO_LIST
        if (c->popup != SJ__NONE) sj__popup_draw(c);
#endif
        sj__dl_flush(c);
        c->stats.rects++;
        c->stats.pixels += (unsigned long)sj__area(R);
    }
}
/* ---- src/widgets.c ---- */
/* Widgets: one switch per entry point instead of a table of function pointers,
   so a disabled widget type compiles out and small cases inline. */

#define SJ__INK    0xFF1F2328u
#define SJ__ACCENT 0xFF3B6EA8u
#define SJ__WHITE  0xFFFFFFFFu

/* "washi": calm paper, indigo accent */
static const sj__theme sj__washi = {
    0xFFF7F6F3u, SJ__INK, 0xFF6B6F76u, 0xFF9A9DA3u, SJ__WHITE, 0x993B6EA8u, 0xFFA9AAADu, 0xFFEFEEEAu,
    0x4D000000u,
    2, 1, 16, 6, 16, 4,
    72, 20, 40, 20,
    160,
    {
        /*   bg           hover press fg       border       accent      accent_fg  size px py r bw */
        { 0x00000000u,  0, 0, SJ__INK, 0,           SJ__ACCENT, SJ__WHITE, 14, 0, 6, 0, 0, 0, 0, 0 },
        { 0xFFECEAE5u,  0, 0, SJ__INK, 0xFFD4D1CAu, SJ__ACCENT, SJ__WHITE, 14, 12, 6, 5, 1, 0, 0, 0 },
        { SJ__WHITE,    0, 0, SJ__INK, 0xFFBDB9B0u, SJ__ACCENT, SJ__WHITE, 14, 0, 6, 4, 1, 0, 0, 0 },
        { 0xFFD9D6CFu,  0, 0, SJ__INK, 0xFFBDB9B0u, SJ__ACCENT, SJ__WHITE, 14, 0, 6, 2, 1, 0, 0, 0 },
        { SJ__WHITE,    0, 0, SJ__INK, 0xFFBDB9B0u, SJ__ACCENT, SJ__WHITE, 14, 8, 6, 5, 1, 0, 0, 0 },
        { SJ__WHITE,    0, 0, SJ__INK, 0xFFBDB9B0u, SJ__ACCENT, SJ__WHITE, 14, 8, 0, 5, 1, 0, 0, 0 },
    },
    {
        { 0, { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 } },
        { SJ__SF_BG | SJ__SF_FG | SJ__SF_BORDER,
          { SJ__ACCENT, 0, 0, SJ__WHITE, SJ__ACCENT, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 } },
        { SJ__SF_BG | SJ__SF_FG | SJ__SF_BORDER,
          { 0xFFC2413Au, 0, 0, SJ__WHITE, 0xFFC2413Au, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 } },
        { SJ__SF_BG | SJ__SF_BORDER_W,
          { 0x00000000u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 } },
        { SJ__SF_FG,
          { 0, 0, 0, 0xFF6B6F76u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 } },
        { SJ__SF_FONT_SIZE,
          { 0, 0, 0, 0, 0, 0, 0, 20, 0, 0, 0, 0, 0, 0, 0 } },
    }
};

#define SJ__INK_D    0xFFE3E3E6u
#define SJ__ACCENT_D 0xFF4F7FC4u

/* "sumi": ink stone, the same indigo, lighter */
static const sj__theme sj__sumi = {
    0xFF1B1B1Fu, SJ__INK_D, 0xFF9A9AA3u, 0xFF6E6E77u, 0xFF26262Bu, 0x996F9BDBu, 0xFF5E5E66u, 0xFF2A2A2Fu,
    0x80000000u,
    2, 1, 16, 6, 16, 4,
    72, 24, 44, 20,
    160,
    {
        /*   bg           hover press fg         border       accent        accent_fg  size px py r bw */
        { 0x00000000u,  0, 0, SJ__INK_D, 0,           SJ__ACCENT_D, SJ__WHITE, 14, 0, 6, 0, 0, 0, 0, 0 },
        { 0xFF2C2C32u,  0, 0, SJ__INK_D, 0xFF3E3E47u, SJ__ACCENT_D, SJ__WHITE, 14, 12, 6, 5, 1, 0, 0, 0 },
        { 0xFF222227u,  0, 0, SJ__INK_D, 0xFF4C4C56u, SJ__ACCENT_D, SJ__WHITE, 14, 0, 6, 4, 1, 0, 0, 0 },
        { 0xFF3A3A42u,  0, 0, SJ__INK_D, 0xFF4C4C56u, SJ__ACCENT_D, SJ__WHITE, 14, 0, 6, 2, 1, 0, 0, 0 },
        { 0xFF202025u,  0, 0, SJ__INK_D, 0xFF3E3E47u, SJ__ACCENT_D, SJ__WHITE, 14, 8, 6, 5, 1, 0, 0, 0 },
        { 0xFF202025u,  0, 0, SJ__INK_D, 0xFF3E3E47u, SJ__ACCENT_D, SJ__WHITE, 14, 8, 0, 5, 1, 0, 0, 0 },
    },
    {
        { 0, { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 } },
        { SJ__SF_BG | SJ__SF_FG | SJ__SF_BORDER,
          { SJ__ACCENT_D, 0, 0, SJ__WHITE, SJ__ACCENT_D, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 } },
        { SJ__SF_BG | SJ__SF_FG | SJ__SF_BORDER,
          { 0xFFC2413Au, 0, 0, SJ__WHITE, 0xFFC2413Au, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 } },
        { SJ__SF_BG | SJ__SF_BORDER_W,
          { 0x00000000u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 } },
        { SJ__SF_FG,
          { 0, 0, 0, 0xFF9A9AA3u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 } },
        { SJ__SF_FONT_SIZE,
          { 0, 0, 0, 0, 0, 0, 0, 20, 0, 0, 0, 0, 0, 0, 0 } },
    }
};

static const sj__theme *sj__theme_default(void) { return &sj__washi; }
static const sj__theme *sj__theme_for(const sj_node_desc *window)
{
    return (window->flags & SJ_F_DARK) ? &sj__sumi : &sj__washi;
}

static unsigned sj__traits(unsigned kind)
{
    static const uint8_t t[SJ_K_COUNT] = {
        SJ__T_CONTAINER, SJ__T_CONTAINER, SJ__T_CONTAINER, 0,
        SJ__T_TEXT,
        SJ__T_FOCUS | SJ__T_HOVER | SJ__T_CAPTURE,
        SJ__T_FOCUS | SJ__T_HOVER | SJ__T_CAPTURE | SJ__T_INT,
        SJ__T_FOCUS | SJ__T_HOVER | SJ__T_CAPTURE | SJ__T_INT,
        SJ__T_FOCUS | SJ__T_CAPTURE | SJ__T_TEXT,
        SJ__T_CONTAINER | SJ__T_FOCUS | SJ__T_INT,                       /* radio group */
        SJ__T_HOVER | SJ__T_CAPTURE,                                      /* radio */
        0,                                                                /* separator */
        SJ__T_CONTAINER | SJ__T_CAPTURE,                                  /* scroll: its bars */
        SJ__T_FOCUS | SJ__T_HOVER | SJ__T_CAPTURE | SJ__T_INT,            /* list */
        SJ__T_FOCUS | SJ__T_HOVER | SJ__T_CAPTURE | SJ__T_INT,            /* dropdown */
        SJ__T_CONTAINER | SJ__T_FOCUS | SJ__T_HOVER | SJ__T_CAPTURE | SJ__T_INT, /* tabs */
        SJ__T_CONTAINER,                                                  /* tab */
        SJ__T_CAPTURE,                                                    /* image: clicks */
        SJ__T_CONTAINER,                                                  /* dialog */
    };
    return kind < SJ_K_COUNT ? t[kind] : 0;
}

/* ---- styles -------------------------------------------------------------- */

/* c + (t - c) * k / 256 per channel, truncating; same rule darkens in a light
   theme and lightens in a dark one */
static uint32_t sj__mix(uint32_t c, uint32_t t, int k)
{
    uint32_t out = 0xFF000000u;
    int sh;
    for (sh = 0; sh < 24; sh += 8) {
        int a = (int)((c >> sh) & 0xFFu), b = (int)((t >> sh) & 0xFFu);
        out |= (uint32_t)(a + (b - a) * k / 256) << sh;
    }
    return out;
}

static void sj__style_fields(sj__style *s, const sj__style *f, unsigned m)
{
    if (m & SJ__SF_BG) s->bg = f->bg;
    if (m & SJ__SF_FG) s->fg = f->fg;
    if (m & SJ__SF_BORDER) s->border = f->border;
    if (m & SJ__SF_FONT_SIZE) s->font_size = f->font_size;
    if (m & SJ__SF_BORDER_W) s->border_w = f->border_w;
    if (m & SJ__SF_HOVER) s->bg_hover = f->bg_hover;
    if (m & SJ__SF_PRESS) s->bg_press = f->bg_press;
    if (m & SJ__SF_ACCENT) s->accent = f->accent;
    if (m & SJ__SF_PAD) { s->pad_x = f->pad_x; s->pad_y = f->pad_y; }
    if (m & SJ__SF_RADIUS) s->radius = f->radius;
}

static void sj__style_apply(sj__style *s, const sj__variant *v) { sj__style_fields(s, &v->s, v->mask); }

/* Resolved once per (kind, variant) and kept in the context. */
static const sj__style *sj__style_get(sj_ctx *c, unsigned kind, unsigned variant)
{
    const sj__theme *th = c->theme;
    sj__style *s;
    uint32_t base;
    int k;
    for (k = 0; k < SJ_MAX_STYLES; k++) {
        s = &c->styles[k];
        if (!s->used) break;
        if (s->kind == kind && s->variant == variant) return s;
    }
    if (k == SJ_MAX_STYLES) k = SJ_MAX_STYLES - 1;
    s = &c->styles[k];
    *s = th->kind[kind];
    if (variant >= SJ_STYLE_COUNT) {               /* a .sj style on its built-in base */
        const sj_style_desc *u = &c->user_styles[variant - SJ_STYLE_COUNT];
        sj__style f;
        unsigned m = u->set;
        sj__style_apply(s, &th->variant[u->base < SJ_STYLE_COUNT ? u->base : 0]);
        memset(&f, 0, sizeof f);
        f.bg = u->bg; f.bg_hover = u->bg_hover; f.bg_press = u->bg_press; f.fg = u->fg;
        f.border = u->border; f.accent = u->accent; f.font_size = u->font_size;
        f.pad_x = u->pad_x; f.pad_y = u->pad_y; f.radius = u->radius; f.border_w = u->border_w;
        sj__style_fields(s, &f, m);
    } else {
        sj__style_apply(s, &th->variant[variant]);
    }
    base = (s->bg >> 24) ? s->bg : th->window_bg;
    if (!s->bg_hover) s->bg_hover = sj__mix(base, th->ink, th->hover_k);
    if (!s->bg_press) s->bg_press = sj__mix(base, th->ink, th->press_k);
    s->kind = (uint8_t)kind;
    s->variant = (uint8_t)variant;
    s->used = 1;
    return s;
}

static const sj__style *sj__style_of(sj_ctx *c, unsigned i)
{
    const sj_node_desc *d = &c->desc[i];
    unsigned kind, variant = d->style;
    switch (d->kind) {
    case SJ_K_BUTTON:    kind = SJ__SK_BUTTON; break;
    case SJ_K_CHECKBOX:  kind = SJ__SK_CHECK; break;
    case SJ_K_SLIDER:    kind = SJ__SK_SLIDER; break;
    case SJ_K_TEXTFIELD: kind = SJ__SK_TEXTFIELD; break;
    case SJ_K_RADIO:     kind = SJ__SK_CHECK; break;
    case SJ_K_LIST:      kind = SJ__SK_LIST; break;
    case SJ_K_DROPDOWN:  kind = SJ__SK_BUTTON; break;
    default:             kind = SJ__SK_LABEL; break;
    }
    if (!variant && (d->flags & SJ_F_DEFAULT)) variant = SJ_STYLE_PRIMARY;
    return sj__style_get(c, kind, variant);
}

/* ---- shared helpers --------------------------------------------------------- */

enum { SJ__VS_HOVER = 1, SJ__VS_PRESSED = 2, SJ__VS_RING = 4, SJ__VS_DISABLED = 8 };

static unsigned sj__vstate(const sj_ctx *c, unsigned i)
{
    unsigned v = 0;
    if (sj__disabled(c, i)) return SJ__VS_DISABLED;
    if (c->hot == i && (c->active == SJ__NONE || c->active == i)) v |= SJ__VS_HOVER;
    if (c->active == i && (c->hot == i || c->key_press)) v |= SJ__VS_PRESSED;
    if (c->focus == i && c->focus_visible) v |= SJ__VS_RING;
    return v;
}

static int sj__pxb(const sj_ctx *c, int v) { return v ? SJ__MAX(1, sj__px(c, v)) : 0; }

static void sj__emit_from(sj_ctx *c, unsigned i, int type, int value)
{
    if (c->desc[i].id) sj__emit(c, type, c->desc[i].id, value, c->mods & 15);
}

/* The style's font size in device px. */
static int sj__fpx(const sj_ctx *c, const sj__style *s) { return SJ__MAX(1, sj__px(c, s->font_size)); }

static void sj__draw_ring_in(sj_ctx *c, sj_rect r, int radius, uint32_t color)
{
    const sj__theme *th = c->theme;
    int g = sj__px(c, th->focus_gap), w = sj__pxb(c, th->focus_w);
    sj__dl_border(c, sj__inflate(r, g + w), radius + g + w, w, color);
}

static void sj__draw_ring(sj_ctx *c, sj_rect r, int radius) { sj__draw_ring_in(c, r, radius, c->theme->focus); }

/* Around the node, where the focus ring goes; drawn first so a focus ring shows on top. */
static void sj__draw_select(sj_ctx *c, unsigned i)
{
    const sj__style *s = sj__style_of(c, i);
    sj__draw_ring_in(c, sj__node_rect(c, i), sj__px(c, s->radius), s->accent);
}

/* One line of text at pen x, its line box vertically centred in r. */
static void sj__draw_line(sj_ctx *c, sj_rect r, int px, int x, uint32_t color, const char *s, int len)
{
    sj_rect box;
    int lh = sj__line_height(c, px), tw = sj__text_width(c, px, s, len);
    box.x = sj__c16(x);
    box.y = sj__c16(r.y + (r.h - lh) / 2);
    box.w = sj__c16(tw);
    box.h = sj__c16(lh);
    if (x < r.x || x + tw > r.x + r.w) {
        sj__dl_clip_push(c, r);
        sj__dl_text(c, box, px, sj__ascent(c, px), color, s, len);
        sj__dl_clip_pop(c);
    } else {
        sj__dl_text(c, box, px, sj__ascent(c, px), color, s, len);
    }
}

/* ---- slider ---------------------------------------------------------------- */

#ifndef SJ_NO_SLIDER

typedef struct sj__range { int min, max, step; } sj__range;

static sj__range sj__slider_range(const sj_ctx *c, unsigned i)
{
    const sj_node_desc *d = &c->desc[i];
    unsigned a = (d->flags & SJ_F_MINMAX) ? 4u : 0u;
    sj__range r;
    r.min = 0; r.max = 100; r.step = 1;
    if (d->nargs >= a + 3) {
        r.min = (int)c->args[d->args + a];
        r.max = (int)c->args[d->args + a + 1];
        r.step = (int)c->args[d->args + a + 2];
    }
    if (r.max <= r.min) r.max = r.min + 1;
    if (r.step < 1) r.step = 1;
    return r;
}

static int sj__clamp_value(int v, sj__range r) { return v < r.min ? r.min : v > r.max ? r.max : v; }

/* thumb size and travel, px */
static void sj__slider_geom(const sj_ctx *c, unsigned i, int *thumb, int *span)
{
    *thumb = SJ__MIN(sj__px(c, c->theme->thumb), c->nodes[i].h);
    *span = SJ__MAX(c->nodes[i].w - *thumb, 0);
}

static int sj__slider_pos(const sj_ctx *c, unsigned i, int v)
{
    sj__range r = sj__slider_range(c, i);
    int thumb, span;
    sj__slider_geom(c, i, &thumb, &span);
    v = sj__clamp_value(v, r);
    return c->nodes[i].x + (int)(((int64_t)v - r.min) * span / ((int64_t)r.max - r.min));
}

static void sj__slider_set(sj_ctx *c, unsigned i, int v)
{
    int *p = sj__value_ptr(c, i);
    if (*p == v) return;
    *p = v;
    sj__mark(c, i, SJ__D_PAINT);
    sj__emit_from(c, i, SJ_CHANGE, v);
}

/* The last step may be partial, so max is always reachable. */
static int sj__slider_value_at(const sj_ctx *c, unsigned i, int x)
{
    sj__range r = sj__slider_range(c, i);
    const sj__ext_value *e = SJ__EXT(c, i, const sj__ext_value);
    int thumb, span, p;
    int64_t steps, k, v;
    sj__slider_geom(c, i, &thumb, &span);
    if (span <= 0) return r.min;
    p = x - c->nodes[i].x - thumb / 2 - e->grab;
    p = p < 0 ? 0 : p > span ? span : p;
    if (p == span) return r.max;
    steps = ((int64_t)r.max - r.min) / r.step;
    k = ((int64_t)p * steps + span / 2) / span;
    v = r.min + k * r.step;
    return (int)(v > r.max ? r.max : v);
}

static int sj__slider_key(sj_ctx *c, unsigned i, int key)
{
    sj__range r = sj__slider_range(c, i);
    int64_t v = sj__clamp_value(*sj__value_ptr(c, i), r);
    int64_t page = ((int64_t)r.max - r.min) / 10 / r.step * r.step;
    int old;
    if (page < r.step) page = r.step;
    switch (key) {
    case SJ_KEY_LEFT: case SJ_KEY_DOWN: v -= r.step; break;
    case SJ_KEY_RIGHT: case SJ_KEY_UP:  v += r.step; break;
    case SJ_KEY_PAGE_DOWN: v -= page; break;
    case SJ_KEY_PAGE_UP:   v += page; break;
    case SJ_KEY_HOME: v = r.min; break;
    case SJ_KEY_END:  v = r.max; break;
    default: return 0;
    }
    if (v < r.min) v = r.min;
    if (v > r.max) v = r.max;
    old = *sj__value_ptr(c, i);
    sj__slider_set(c, i, (int)v);
    if (old != (int)v) sj__emit_from(c, i, SJ_SUBMIT, (int)v);
    return 1;
}
#endif
/* ---- src/choice.c ---- */
/* Widgets that pick one of several: radio group, list, dropdown (and its
   popup), tabs. Plus the scroll bar shared with the scroll area. */

/* ---- scroll bar --------------------------------------------------------------- */

#if !defined(SJ_NO_SCROLL) || !defined(SJ_NO_LIST)
/* Thumb along a track of len px showing view of content px, scrolled by off. */
static void sj__thumb(const sj_ctx *c, int len, int32_t view, int32_t content, int32_t off,
                      int *pos, int *size)
{
    int min = SJ__MIN(len, sj__px(c, SJ__BAR_MIN));
    if (view < 0) view = 0;                       /* a squeezed area: then content > view > ... */
    *size = content > view ? SJ__MAX(min, (int)((int64_t)len * view / content)) : len;
    *pos = content > view ? (int)((int64_t)(len - *size) * off / (content - view)) : 0;
}

static int32_t sj__thumb_off(int len, int size, int32_t view, int32_t content, int p)
{
    if (len <= size || content <= view) return 0;
    p = p < 0 ? 0 : p > len - size ? len - size : p;
    return (int32_t)((int64_t)p * (content - view) / (len - size));
}

static void sj__bar_draw(sj_ctx *c, sj_rect track, int vertical, int32_t view, int32_t content,
                         int32_t off)
{
    int pos, size, in = SJ__MAX(1, sj__px(c, 2));
    sj_rect t = track;
    if (content <= view) return;
    sj__thumb(c, vertical ? track.h : track.w, view, content, off, &pos, &size);
    if (vertical) { t.y = sj__c16(track.y + pos); t.h = sj__c16(size); }
    else          { t.x = sj__c16(track.x + pos); t.w = sj__c16(size); }
    t = sj__inflate(t, -in);
    sj__dl_rrect(c, t, SJ__MIN(t.w, t.h) / 2, (c->theme->muted & 0xFFFFFFu) | 0x99000000u);
}
#endif

/* ---- radio --------------------------------------------------------------------- */

#ifndef SJ_NO_RADIO
/* Its value arg, else its place among the group's radios. */
static int sj__radio_value(const sj_ctx *c, unsigned r)
{
    const sj_node_desc *d = &c->desc[r];
    unsigned a = (d->flags & SJ_F_MINMAX) ? 4u : 0u, j;
    int k = 0;
    if (d->nargs > a) return (int)c->args[d->args + a];
    for (j = d->parent + 1u; j < r; j = c->desc[j].end) k += c->desc[j].kind == SJ_K_RADIO;
    return k;
}

/* The radio that shows the group's focus: the checked one, else the first enabled. */
static unsigned sj__radio_focus_item(const sj_ctx *c, unsigned g)
{
    unsigned j, first = SJ__NONE;
    int v = *sj__value_ptr((sj_ctx *)c, g);
    for (j = g + 1; j < c->desc[g].end; j = c->desc[j].end) {
        if (c->desc[j].kind != SJ_K_RADIO || sj__disabled(c, j) || (c->nodes[j].state & SJ__S_HIDDEN))
            continue;
        if (sj__radio_value(c, j) == v) return j;
        if (first == SJ__NONE) first = j;
    }
    return first;
}

static void sj__radio_set(sj_ctx *c, unsigned g, int v)
{
    int *p = sj__value_ptr(c, g);
    unsigned j;
    if (*p == v) return;
    *p = v;
    for (j = g + 1; j < c->desc[g].end; j = c->desc[j].end) sj__mark(c, j, SJ__D_PAINT);
    sj__emit_from(c, g, SJ_CHANGE, v);
}

static int sj__radio_key(sj_ctx *c, unsigned g, int key)
{
    unsigned cur = sj__radio_focus_item(c, g), j, prev = SJ__NONE, next = SJ__NONE, first = SJ__NONE, last = SJ__NONE;
    int seen = 0;
    if (cur == SJ__NONE) return 0;
    for (j = g + 1; j < c->desc[g].end; j = c->desc[j].end) {
        if (c->desc[j].kind != SJ_K_RADIO || sj__disabled(c, j) || (c->nodes[j].state & SJ__S_HIDDEN))
            continue;
        if (first == SJ__NONE) first = j;
        last = j;
        if (j == cur) seen = 1;
        else if (!seen) prev = j;
        else if (next == SJ__NONE) next = j;
    }
    switch (key) {
    case SJ_KEY_UP: case SJ_KEY_LEFT:    j = prev != SJ__NONE ? prev : last; break;
    case SJ_KEY_DOWN: case SJ_KEY_RIGHT: j = next != SJ__NONE ? next : first; break;
    case SJ_KEY_SPACE:                   j = cur; break;
    default: return 0;
    }
    sj__radio_set(c, g, sj__radio_value(c, j));
    return 1;
}
#endif

/* ---- items of a list or dropdown --------------------------------------------- */

#ifndef SJ_NO_LIST
static unsigned sj__items_arg(const sj_ctx *c, unsigned i)
{
    const sj_node_desc *d = &c->desc[i];
    return ((d->flags & SJ_F_MINMAX) ? 4u : 0u) + (d->kind == SJ_K_LIST);
}

static int sj__item_count(const sj_ctx *c, unsigned i)
{
    const sj__ext_list *e = SJ__EXT(c, i, const sj__ext_list);
    unsigned a = sj__items_arg(c, i);
    if (e->items) return e->count;
    return c->desc[i].nargs > a ? (int)(c->desc[i].nargs - a) : 0;
}

static const char *sj__item_text(const sj_ctx *c, unsigned i, int k, int *len)
{
    const sj__ext_list *e = SJ__EXT(c, i, const sj__ext_list);
    const char *s;
    if (e->items) s = e->items[k] ? e->items[k] : "";
    else s = c->strings + c->args[c->desc[i].args + sj__items_arg(c, i) + (unsigned)k];
    *len = (int)strlen(s);
    return s;
}

static int sj__row_h(const sj_ctx *c, const sj__style *s)
{
    return sj__line_height(c, sj__fpx(c, s)) + 2 * sj__px(c, SJ__ROW_PAD);
}

/* Rows of a list or popup inside in, scrolled by top. mark is the row drawn
   in the accent (strong) or selection color; hover gets the hover color. */
static void sj__rows_draw(sj_ctx *c, unsigned i, const sj__style *s, sj_rect in, int32_t top,
                          int mark, int strong, int hover)
{
    int rh = sj__row_h(c, s), n = sj__item_count(c, i), fp = sj__fpx(c, s), k, len;
    int px = sj__px(c, s->pad_x);
    k = (int)(top / rh);
    sj__dl_clip_push(c, in);
    for (; k < n; k++) {
        sj_rect row = in;
        const char *t;
        int y = in.y + (int)((int64_t)k * rh - top);
        if (y >= in.y + in.h) break;
        row.y = sj__c16(y);
        row.h = sj__c16(rh);
        if (k == mark) sj__dl_rect(c, row, strong ? s->accent : sj__mix(s->bg, s->accent, 72));
        else if (k == hover) sj__dl_rect(c, row, s->bg_hover);
        t = sj__item_text(c, i, k, &len);
        sj__draw_line(c, row, fp, row.x + px, k == mark && strong ? s->accent_fg : s->fg, t, len);
    }
    sj__dl_clip_pop(c);
}

/* ---- list ------------------------------------------------------------------------- */

typedef struct sj__lgeo {
    sj_rect in, rows, bar;            /* rows: in without the bar */
    int rh, n;
    int32_t content;
} sj__lgeo;

static void sj__list_geo(sj_ctx *c, unsigned i, sj__lgeo *g)
{
    const sj__style *s = sj__style_of(c, i);
    g->in = sj__inflate(sj__node_rect(c, i), -sj__pxb(c, s->border_w));
    g->rh = sj__row_h(c, s);
    g->n = sj__item_count(c, i);
    g->content = (int32_t)g->n * g->rh;
    g->rows = g->bar = g->in;
    g->bar.w = 0;
    if (g->content > g->in.h) {
        g->bar.w = sj__c16(sj__px(c, SJ__BAR_W));
        g->rows.w = sj__c16(g->in.w - g->bar.w);
        g->bar.x = sj__c16(g->rows.x + g->rows.w);
    }
}

static void sj__list_scroll(sj_ctx *c, unsigned i, const sj__lgeo *g, int32_t top)
{
    sj__ext_list *e = SJ__EXT(c, i, sj__ext_list);
    int32_t max = SJ__MAX(0, g->content - g->in.h);
    top = top < 0 ? 0 : top > max ? max : top;
    if (top == e->top) return;
    e->top = top;
    sj__mark(c, i, SJ__D_PAINT);
}

static void sj__list_select(sj_ctx *c, unsigned i, int row)
{
    sj__lgeo g;
    sj__ext_list *e = SJ__EXT(c, i, sj__ext_list);
    int *v = sj__value_ptr(c, i);
    int32_t y;
    sj__list_geo(c, i, &g);
    if (row < 0 || row >= g.n) return;
    y = (int32_t)row * g.rh;
    if (y < e->top) sj__list_scroll(c, i, &g, y);
    else if (y + g.rh > e->top + g.in.h) sj__list_scroll(c, i, &g, y + g.rh - g.in.h);
    if (*v == row) return;
    *v = row;
    sj__mark(c, i, SJ__D_PAINT);
    sj__emit_from(c, i, SJ_CHANGE, row);
}

static int sj__list_row_at(sj_ctx *c, unsigned i, const sj__lgeo *g, int y)
{
    int32_t k = (y - g->in.y + SJ__EXT(c, i, sj__ext_list)->top) / g->rh;
    return k < 0 ? 0 : k >= g->n ? g->n - 1 : (int)k;
}

static void sj__list_press(sj_ctx *c, unsigned i)
{
    sj__ext_list *e = SJ__EXT(c, i, sj__ext_list);
    sj__lgeo g;
    sj__list_geo(c, i, &g);
    e->grab = -1;
    if (g.bar.w && c->mx >= g.bar.x) {
        int pos, size;
        sj__thumb(c, g.bar.h, g.in.h, g.content, e->top, &pos, &size);
        if (c->my >= g.bar.y + pos && c->my < g.bar.y + pos + size) e->grab = (int16_t)(c->my - g.bar.y - pos);
        else sj__list_scroll(c, i, &g, e->top + (c->my < g.bar.y + pos ? -g.in.h : g.in.h));
        return;
    }
    if (!g.n || c->my - g.in.y + e->top >= g.content) return;
    sj__list_select(c, i, sj__list_row_at(c, i, &g, c->my));
    if (c->clicks == 2) sj__emit_from(c, i, SJ_SUBMIT, *sj__value_ptr(c, i));
}

static void sj__list_drag(sj_ctx *c, unsigned i)
{
    sj__ext_list *e = SJ__EXT(c, i, sj__ext_list);
    sj__lgeo g;
    sj__list_geo(c, i, &g);
    if (e->grab >= 0) {
        int pos, size;
        sj__thumb(c, g.bar.h, g.in.h, g.content, e->top, &pos, &size);
        sj__list_scroll(c, i, &g, sj__thumb_off(g.bar.h, size, g.in.h, g.content, c->my - g.bar.y - e->grab));
    } else if (g.n && c->clicks == 1) {
        sj__list_select(c, i, sj__list_row_at(c, i, &g, c->my));
    }
}

static int sj__list_key(sj_ctx *c, unsigned i, int key)
{
    sj__lgeo g;
    int cur = *sj__value_ptr(c, i), page;
    sj__list_geo(c, i, &g);
    page = SJ__MAX(1, g.in.h / g.rh - 1);
    switch (key) {
    case SJ_KEY_UP:        cur = cur < 0 ? 0 : cur - 1; break;
    case SJ_KEY_DOWN:      cur = cur + 1; break;
    case SJ_KEY_PAGE_UP:   cur -= page; break;
    case SJ_KEY_PAGE_DOWN: cur = cur < 0 ? page : cur + page; break;
    case SJ_KEY_HOME:      cur = 0; break;
    case SJ_KEY_END:       cur = g.n - 1; break;
    case SJ_KEY_ENTER:
        if (cur >= 0 && cur < g.n) sj__emit_from(c, i, SJ_SUBMIT, cur);
        return 1;
    default: return 0;
    }
    if (g.n) sj__list_select(c, i, cur < 0 ? 0 : cur >= g.n ? g.n - 1 : cur);
    return 1;
}

static int sj__list_wheel(sj_ctx *c, unsigned i, int dy)
{
    sj__ext_list *e = SJ__EXT(c, i, sj__ext_list);
    int32_t old = e->top;
    sj__lgeo g;
    sj__list_geo(c, i, &g);
    sj__list_scroll(c, i, &g, e->top + (int32_t)dy * SJ__WHEEL_LINES * g.rh / 120);
    return e->top != old;
}

/* Hover follows the pointer row by row: only a row change repaints. */
static void sj__list_hover(sj_ctx *c, unsigned i)
{
    sj__ext_list *e = SJ__EXT(c, i, sj__ext_list);
    sj__lgeo g;
    int h = -1;
    sj__list_geo(c, i, &g);
    if (c->mouse_in && sj__in_rect(g.rows, c->mx, c->my) && c->my - g.in.y + e->top < g.content)
        h = sj__list_row_at(c, i, &g, c->my);
    if (h == e->hover) return;
    e->hover = (int16_t)h;
    sj__mark(c, i, SJ__D_PAINT);
}

static void sj__list_draw(sj_ctx *c, unsigned i, const sj__style *s, unsigned vs)
{
    const sj__ext_list *e = SJ__EXT(c, i, const sj__ext_list);
    sj_rect r = sj__node_rect(c, i);
    int rad = sj__px(c, s->radius);
    sj__lgeo g;
    sj__list_geo(c, i, &g);
    sj__dl_rrect(c, r, rad, (vs & SJ__VS_DISABLED) ? c->theme->disabled_bg : s->bg);
    sj__rows_draw(c, i, s, g.rows, e->top, *sj__value_ptr(c, i), c->focus == i,
                  c->hot == i ? e->hover : -1);
    if (g.bar.w) sj__bar_draw(c, g.bar, 1, g.in.h, g.content, e->top);
    if (!g.n && c->desc[i].text != SJ__NONE) {
        const char *t = c->strings + c->desc[i].text;
        sj_rect top = g.in;
        top.h = sj__c16(g.rh);
        sj__draw_line(c, top, sj__fpx(c, s), top.x + sj__px(c, s->pad_x), c->theme->placeholder,
                      t, (int)strlen(t));
    }
    sj__dl_border(c, r, rad, sj__pxb(c, s->border_w), c->focus == i ? s->accent : s->border);
    if (vs & SJ__VS_RING) sj__draw_ring(c, r, rad);
}

/* ---- dropdown and its popup ------------------------------------------------------- */

static const sj__style *sj__popup_style(sj_ctx *c) { return sj__style_get(c, SJ__SK_LIST, 0); }

static void sj__popup_damage(sj_ctx *c)
{
    sj__damage(c, sj__inflate(c->popup_r, sj__px(c, 3)));
}

static void sj__popup_close(sj_ctx *c)
{
    if (c->popup == SJ__NONE) return;
    sj__popup_damage(c);
    sj__mark(c, c->popup, SJ__D_PAINT);
    c->popup = SJ__NONE;
}

/* Scrolls the popup so row k shows. */
static void sj__popup_show_row(sj_ctx *c, int k)
{
    int rh = sj__row_h(c, sj__popup_style(c)), view = c->popup_r.h - 2 * sj__pxb(c, sj__popup_style(c)->border_w);
    if ((int32_t)k * rh < c->popup_top) c->popup_top = (int32_t)k * rh;
    if ((int32_t)(k + 1) * rh > c->popup_top + view) c->popup_top = (int32_t)(k + 1) * rh - view;
}

/* Below the dropdown, or above when only that fits; never outside the window. */
static void sj__popup_open(sj_ctx *c, unsigned i)
{
    const sj__style *s = sj__popup_style(c);
    sj_rect r = sj__node_rect(c, i), p;
    int n = sj__item_count(c, i), rh = sj__row_h(c, s), bw = sj__pxb(c, s->border_w), k, len;
    int w = r.w, h, gap = sj__px(c, 2), below, above, sel = *sj__value_ptr(c, i);
    if (n <= 0) return;
    for (k = 0; k < n && k < 64; k++) {
        const char *t = sj__item_text(c, i, k, &len);
        w = SJ__MAX(w, sj__text_width(c, sj__fpx(c, s), t, len) + 2 * sj__px(c, s->pad_x) + 2 * bw +
                       sj__px(c, SJ__BAR_W));
    }
    h = SJ__MIN(n, SJ__POPUP_ROWS) * rh + 2 * bw;
    below = c->win_h - (r.y + r.h + gap);
    above = r.y - gap;
    if (h > below && (h <= above || above > below)) h = SJ__MIN(h, above);
    else h = SJ__MIN(h, below);
    p.x = sj__c16(SJ__MAX(0, SJ__MIN(r.x, c->win_w - w)));
    p.y = sj__c16(h <= below ? r.y + r.h + gap : r.y - gap - h);
    p.w = sj__c16(SJ__MIN(w, c->win_w));
    p.h = sj__c16(h);
    c->popup = (uint16_t)i;
    c->popup_r = p;
    c->popup_top = 0;
    c->popup_hover = (int16_t)(sel >= 0 && sel < n ? sel : 0);
    sj__popup_show_row(c, c->popup_hover);
    sj__popup_damage(c);
    sj__mark(c, i, SJ__D_PAINT);
}

static int sj__popup_geo(sj_ctx *c, sj__lgeo *g)
{
    const sj__style *s = sj__popup_style(c);
    g->in = sj__inflate(c->popup_r, -sj__pxb(c, s->border_w));
    g->rh = sj__row_h(c, s);
    g->n = sj__item_count(c, c->popup);
    g->content = (int32_t)g->n * g->rh;
    g->rows = g->bar = g->in;
    g->bar.w = 0;
    if (g->content > g->in.h) {
        g->bar.w = sj__c16(sj__px(c, SJ__BAR_W));
        g->rows.w = sj__c16(g->in.w - g->bar.w);
        g->bar.x = sj__c16(g->rows.x + g->rows.w);
    }
    return g->n;
}

static void sj__popup_pick(sj_ctx *c, int k)
{
    unsigned i = c->popup;
    int *v = sj__value_ptr(c, i);
    sj__popup_close(c);
    if (k < 0 || k >= sj__item_count(c, i) || *v == k) return;
    *v = k;
    sj__emit_from(c, i, SJ_CHANGE, k);
}

static int sj__popup_row_at(sj_ctx *c, int x, int y)
{
    sj__lgeo g;
    if (!sj__popup_geo(c, &g) || !sj__in_rect(g.rows, x, y)) return -1;
    return (int)((y - g.in.y + c->popup_top) / g.rh);
}

static void sj__popup_move(sj_ctx *c)
{
    int k = sj__popup_row_at(c, c->mx, c->my);
    if (k < 0 || k >= sj__item_count(c, c->popup) || k == c->popup_hover) return;
    c->popup_hover = (int16_t)k;
    sj__popup_damage(c);
}

static void sj__popup_wheel(sj_ctx *c, int dy)
{
    sj__lgeo g;
    int32_t top;
    sj__popup_geo(c, &g);
    top = c->popup_top + (int32_t)dy * SJ__WHEEL_LINES * g.rh / 120;
    top = SJ__MAX(0, SJ__MIN(top, g.content - g.in.h));
    if (top == c->popup_top) return;
    c->popup_top = top;
    sj__popup_damage(c);
}

static void sj__popup_draw(sj_ctx *c)
{
    const sj__style *s = sj__popup_style(c);
    sj_rect r = c->popup_r, sh = r;
    int rad = sj__px(c, s->radius);
    sj__lgeo g;
    sj__popup_geo(c, &g);
    sh.y = sj__c16(sh.y + sj__px(c, 2));
    sj__dl_rrect(c, sj__inflate(sh, sj__px(c, 1)), rad + 1, 0x22000000u);
    sj__dl_rrect(c, r, rad, s->bg);
    sj__rows_draw(c, c->popup, s, g.rows, c->popup_top, c->popup_hover, 1, -1);
    if (g.bar.w) sj__bar_draw(c, g.bar, 1, g.in.h, g.content, c->popup_top);
    sj__dl_border(c, r, rad, sj__pxb(c, s->border_w), s->border);
}

static int sj__dropdown_key(sj_ctx *c, unsigned i, int key, int mods, int repeat)
{
    int n = sj__item_count(c, i), *v = sj__value_ptr(c, i);
    if (c->popup == i) {
        int k = c->popup_hover;
        switch (key) {
        case SJ_KEY_UP:        k--; break;
        case SJ_KEY_DOWN:      k++; break;
        case SJ_KEY_PAGE_UP:   k -= SJ__POPUP_ROWS; break;
        case SJ_KEY_PAGE_DOWN: k += SJ__POPUP_ROWS; break;
        case SJ_KEY_HOME:      k = 0; break;
        case SJ_KEY_END:       k = n - 1; break;
        case SJ_KEY_ENTER: case SJ_KEY_SPACE: sj__popup_pick(c, k); return 1;
        case SJ_KEY_ESCAPE:    sj__popup_close(c); return 1;
        case SJ_KEY_TAB:       sj__popup_close(c); return 0;
        default: return 1;
        }
        k = SJ__MAX(0, SJ__MIN(k, n - 1));
        if (k != c->popup_hover) {
            c->popup_hover = (int16_t)k;
            sj__popup_show_row(c, k);
            sj__popup_damage(c);
        }
        return 1;
    }
    if ((key == SJ_KEY_SPACE || key == SJ_KEY_ENTER || key == SJ_KEY_F4 ||
         (key == SJ_KEY_DOWN && (mods & SJ_MOD_ALT))) && !repeat) {
        sj__popup_open(c, i);
        return 1;
    }
    if ((key == SJ_KEY_UP || key == SJ_KEY_DOWN) && n) {
        int k = key == SJ_KEY_UP ? *v - 1 : *v + 1;
        k = SJ__MAX(0, SJ__MIN(k, n - 1));
        if (k != *v) {
            *v = k;
            sj__mark(c, i, SJ__D_PAINT);
            sj__emit_from(c, i, SJ_CHANGE, k);
        }
        return 1;
    }
    return 0;
}

/* Text width of the widest item (the first 64) plus the chevron. */
static int sj__dropdown_width(sj_ctx *c, unsigned i, const sj__style *s)
{
    int n = sj__item_count(c, i), k, len, w = 0, fp = sj__fpx(c, s);
    for (k = 0; k < n && k < 64; k++) {
        const char *t = sj__item_text(c, i, k, &len);
        w = SJ__MAX(w, sj__text_width(c, fp, t, len));
    }
    if (c->desc[i].text != SJ__NONE) {
        const char *t = c->strings + c->desc[i].text;
        w = SJ__MAX(w, sj__text_width(c, fp, t, (int)strlen(t)));
    }
    return w + sj__line_height(c, fp);
}

static void sj__dropdown_draw(sj_ctx *c, unsigned i, const sj__style *s, unsigned vs)
{
    sj_rect r = sj__node_rect(c, i), ch;
    int rad = sj__px(c, s->radius), fp = sj__fpx(c, s), v = *sj__value_ptr(c, i), len, k, size;
    uint32_t fg = (vs & SJ__VS_DISABLED) ? c->theme->disabled_fg : s->fg;
    const char *t;
    sj__dl_rrect(c, r, rad, (vs & SJ__VS_DISABLED) ? c->theme->disabled_bg
                          : (vs & SJ__VS_PRESSED) || c->popup == i ? s->bg_press
                          : (vs & SJ__VS_HOVER) ? s->bg_hover : s->bg);
    sj__dl_border(c, r, rad, sj__pxb(c, s->border_w), s->border);
    if (v >= 0 && v < sj__item_count(c, i)) t = sj__item_text(c, i, v, &len);
    else {
        t = c->desc[i].text != SJ__NONE ? c->strings + c->desc[i].text : "";
        len = (int)strlen(t);
        fg = c->theme->placeholder;
    }
    ch = r;
    ch.w = sj__c16(r.w - 2 * sj__px(c, s->pad_x) - sj__line_height(c, fp));
    ch.x = sj__c16(r.x + sj__px(c, s->pad_x));
    sj__draw_line(c, ch, fp, ch.x, fg, t, len);
    /* chevron: rows that shrink by 2 px, pointing down */
    size = SJ__MAX(2, sj__line_height(c, fp) / 4);
    for (k = 0; k < size; k++) {
        sj_rect row;
        row.x = sj__c16(r.x + r.w - sj__px(c, s->pad_x) - 2 * size + k);
        row.y = sj__c16(r.y + (r.h - size) / 2 + k);
        row.w = sj__c16(2 * (size - k));
        row.h = 1;
        sj__dl_rect(c, row, fg);
    }
    if (vs & SJ__VS_RING) sj__draw_ring(c, r, rad);
}
#endif

/* ---- tabs ------------------------------------------------------------------------- */

#ifndef SJ_NO_TABS
static int sj__tabs_strip_h(sj_ctx *c, unsigned i)
{
    const sj__style *s = sj__style_of(c, i);
    return sj__line_height(c, sj__fpx(c, s)) + 2 * sj__px(c, s->pad_y);
}

static int sj__tab_label_w(sj_ctx *c, unsigned i, unsigned t)
{
    const char *s = c->desc[t].text != SJ__NONE ? c->strings + c->desc[t].text : "";
    return sj__text_width(c, sj__fpx(c, sj__style_of(c, i)), s, (int)strlen(s)) + 2 * sj__px(c, SJ__TAB_PAD);
}

/* Sized for the largest page, so switching tabs never relayouts the parent. */
static void sj__tabs_measure(sj_ctx *c, unsigned i, int *w, int *h)
{
    unsigned j;
    int strip = 0, pw = 0, ph = 0;
    for (j = i + 1; j < c->desc[i].end; j = c->desc[j].end) {
        strip += sj__tab_label_w(c, i, j);
        pw = SJ__MAX(pw, c->nodes[j].mw);
        ph = SJ__MAX(ph, c->nodes[j].mh);
    }
    *w = SJ__MAX(strip, pw);
    *h = sj__tabs_strip_h(c, i) + ph;
}

static void sj__tabs_arrange(sj_ctx *c, unsigned i)
{
    const sj__node *N = &c->nodes[i];
    int sh = sj__tabs_strip_h(c, i);
    unsigned j;
    for (j = i + 1; j < c->desc[i].end; j = c->desc[j].end)
        if (!(c->nodes[j].state & SJ__S_HIDDEN)) sj__place(c, j, N->x, N->y + sh, N->w, N->h - sh);
}

static int sj__tab_count(const sj_ctx *c, unsigned i)
{
    unsigned j;
    int n = 0;
    for (j = i + 1; j < c->desc[i].end; j = c->desc[j].end) n++;
    return n;
}

/* Shows the selected page and hides the rest; focus in a hidden page moves to the strip. */
static void sj__tabs_show(sj_ctx *c, unsigned i)
{
    sj__ext_tabs *e = SJ__EXT(c, i, sj__ext_tabs);
    int n = sj__tab_count(c, i), k = 0, sel = *sj__value_ptr(c, i);
    unsigned j;
    sel = sel < 0 ? 0 : sel >= n ? n - 1 : sel;
    for (j = i + 1; j < c->desc[i].end; j = c->desc[j].end, k++) {
        sj__node *P = &c->nodes[j];
        if (k == sel) P->state &= (uint16_t)~SJ__S_HIDDEN;
        else if (!(P->state & SJ__S_HIDDEN)) {
            uint16_t f = c->focus;
            P->state |= SJ__S_HIDDEN;
            sj__drop_state_in(c, j);
            if (f != SJ__NONE && c->focus == SJ__NONE) sj__set_focus(c, (uint16_t)i, c->focus_visible);
        }
    }
    e->shown = (int16_t)sel;
    sj__mark(c, i, SJ__D_ARRANGE | SJ__D_PAINT);
}

static void sj__tabs_select(sj_ctx *c, unsigned i, int k)
{
    int *v = sj__value_ptr(c, i);
    if (k < 0 || k >= sj__tab_count(c, i) || *v == k) return;
    *v = k;
    sj__tabs_show(c, i);
    sj__emit_from(c, i, SJ_CHANGE, k);
}

static int sj__tab_at(sj_ctx *c, unsigned i, int x, int y)
{
    unsigned j;
    int k = 0, pos = c->nodes[i].x;
    if (y < c->nodes[i].y || y >= c->nodes[i].y + sj__tabs_strip_h(c, i)) return -1;
    for (j = i + 1; j < c->desc[i].end; j = c->desc[j].end, k++) {
        int w = sj__tab_label_w(c, i, j);
        if (x >= pos && x < pos + w) return k;
        pos += w;
    }
    return -1;
}

static void sj__tabs_hover(sj_ctx *c, unsigned i)
{
    sj__ext_tabs *e = SJ__EXT(c, i, sj__ext_tabs);
    int h = c->mouse_in ? sj__tab_at(c, i, c->mx, c->my) : -1;
    if (h == e->hover) return;
    e->hover = (int16_t)h;
    sj__mark(c, i, SJ__D_PAINT);
}

/* Left and Right move to the next enabled tab, wrapping. */
static int sj__tabs_key(sj_ctx *c, unsigned i, int key)
{
    int n = sj__tab_count(c, i), k = *sj__value_ptr(c, i), step, tries;
    unsigned j;
    if (key == SJ_KEY_HOME) { k = -1; step = 1; }
    else if (key == SJ_KEY_END) { k = n; step = -1; }
    else if (key == SJ_KEY_LEFT) step = -1;
    else if (key == SJ_KEY_RIGHT) step = 1;
    else return 0;
    for (tries = 0; tries < n; tries++) {
        int t = 0;
        k = (k + step + n) % n;
        for (j = i + 1; t < k; j = c->desc[j].end) t++;
        if (!sj__disabled(c, j)) break;
    }
    sj__tabs_select(c, i, k);
    return 1;
}

static void sj__tabs_draw(sj_ctx *c, unsigned i, const sj__style *s, unsigned vs)
{
    const sj__ext_tabs *e = SJ__EXT(c, i, const sj__ext_tabs);
    sj_rect r = sj__node_rect(c, i), line, lab;
    int sh = sj__tabs_strip_h(c, i), k = 0, pos = r.x, fp = sj__fpx(c, s), sel = e->shown;
    unsigned j;
    line = r;
    line.y = sj__c16(r.y + sh - 1);
    line.h = 1;
    sj__dl_rect(c, line, c->theme->kind[SJ__SK_TEXTFIELD].border);
    for (j = i + 1; j < c->desc[i].end; j = c->desc[j].end, k++) {
        const char *t = c->desc[j].text != SJ__NONE ? c->strings + c->desc[j].text : "";
        int w = sj__tab_label_w(c, i, j);
        lab.x = sj__c16(pos); lab.y = r.y; lab.w = sj__c16(w); lab.h = sj__c16(sh - 1);
        if (c->hot == i && e->hover == k && k != sel && !sj__disabled(c, j))
            sj__dl_rrect(c, lab, sj__px(c, 4), s->bg_hover);
        sj__draw_line(c, lab, fp, pos + sj__px(c, SJ__TAB_PAD),
                      sj__disabled(c, j) || (vs & SJ__VS_DISABLED) ? c->theme->disabled_fg
                      : k == sel ? s->fg : c->theme->muted, t, (int)strlen(t));
        if (k == sel) {
            sj_rect u = lab;
            u.h = sj__c16(SJ__MAX(2, sj__px(c, 2)));
            u.y = sj__c16(r.y + sh - u.h);
            sj__dl_rect(c, u, s->accent);
            if (vs & SJ__VS_RING) sj__draw_ring(c, lab, sj__px(c, 4));
        }
        pos += w;
    }
}
#endif
/* ---- src/scroll.c ---- */
/* The scroll area: one child, laid out at its own size along the scrolling
   axes and moved by the offsets. Bars show only while the content overflows. */

#ifndef SJ_NO_SCROLL
/* The visible part: the node without the strips kept for the bars. */
static sj_rect sj__scroll_view(const sj_ctx *c, unsigned i)
{
    sj_rect r = sj__node_rect(c, i);
    int bar = sj__px(c, SJ__BAR_W);
    if (c->desc[i].flags & SJ_F_SCROLL_Y) r.w = sj__c16(SJ__MAX(0, r.w - bar));
    if (c->desc[i].flags & SJ_F_SCROLL_X) r.h = sj__c16(SJ__MAX(0, r.h - bar));
    return r;
}

static void sj__scroll_content(const sj_ctx *c, unsigned i, int *cw, int *ch)
{
    unsigned j = i + 1;
    *cw = *ch = 0;
    if (j < c->desc[i].end && !(c->nodes[j].state & SJ__S_HIDDEN)) {
        *cw = c->nodes[j].w;
        *ch = c->nodes[j].h;
    }
}

static void sj__scroll_measure(sj_ctx *c, unsigned i, int *w, int *h)
{
    unsigned f = c->desc[i].flags, j = i + 1;
    int bar = sj__px(c, SJ__BAR_W), cw = 0, ch = 0;
    if (j < c->desc[i].end && !(c->nodes[j].state & SJ__S_HIDDEN)) { cw = c->nodes[j].mw; ch = c->nodes[j].mh; }
    *w = (f & SJ_F_SCROLL_X) ? sj__px(c, SJ__SCROLL_MIN) : cw + ((f & SJ_F_SCROLL_Y) ? bar : 0);
    *h = (f & SJ_F_SCROLL_Y) ? sj__px(c, SJ__SCROLL_MIN) : ch + ((f & SJ_F_SCROLL_X) ? bar : 0);
}

static void sj__scroll_arrange(sj_ctx *c, unsigned i)
{
    sj__ext_scroll *e = SJ__EXT(c, i, sj__ext_scroll);
    sj_rect v = sj__scroll_view(c, i);
    unsigned f = c->desc[i].flags, j = i + 1;
    int cw, ch;
    if (j >= c->desc[i].end || (c->nodes[j].state & SJ__S_HIDDEN)) return;
    cw = (f & SJ_F_SCROLL_X) ? SJ__MAX(c->nodes[j].mw, v.w) : v.w;
    ch = (f & SJ_F_SCROLL_Y) ? SJ__MAX(c->nodes[j].mh, v.h) : v.h;
    e->sx = sj__c16(SJ__MAX(0, SJ__MIN(e->sx, cw - v.w)));
    e->sy = sj__c16(SJ__MAX(0, SJ__MIN(e->sy, ch - v.h)));
    sj__place(c, j, v.x - e->sx, v.y - e->sy, cw, ch);
}

/* The bar track along an axis (0 x, 1 y); empty when that axis fits. */
static sj_rect sj__scroll_track(const sj_ctx *c, unsigned i, int axis)
{
    sj_rect v = sj__scroll_view(c, i), t;
    int cw, ch, bar = sj__px(c, SJ__BAR_W);
    sj__scroll_content(c, i, &cw, &ch);
    t = v;
    if (axis) {
        if (!(c->desc[i].flags & SJ_F_SCROLL_Y) || ch <= v.h) { t.w = t.h = 0; return t; }
        t.x = sj__c16(v.x + v.w);
        t.w = sj__c16(bar);
    } else {
        if (!(c->desc[i].flags & SJ_F_SCROLL_X) || cw <= v.w) { t.w = t.h = 0; return t; }
        t.y = sj__c16(v.y + v.h);
        t.h = sj__c16(bar);
    }
    return t;
}

/* 1 + axis of the bar under (x, y), or 0. */
static int sj__scroll_bar_at(const sj_ctx *c, unsigned i, int x, int y)
{
    if (sj__in_rect(sj__scroll_track(c, i, 1), x, y)) return 2;
    if (sj__in_rect(sj__scroll_track(c, i, 0), x, y)) return 1;
    return 0;
}

static void sj__scroll_by(sj_ctx *c, unsigned i, int dx, int dy)
{
    sj__ext_scroll *e = SJ__EXT(c, i, sj__ext_scroll);
    e->sx = sj__c16(e->sx + dx);
    e->sy = sj__c16(e->sy + dy);
    sj__mark(c, i, SJ__D_ARRANGE | SJ__D_PAINT);
}

/* Offsets a bar drag or press gives, for an axis. */
static void sj__scroll_bar_to(sj_ctx *c, unsigned i, int axis, int p, int page)
{
    sj__ext_scroll *e = SJ__EXT(c, i, sj__ext_scroll);
    sj_rect t = sj__scroll_track(c, i, axis), v = sj__scroll_view(c, i);
    int cw, ch, pos, size, len = axis ? t.h : t.w, view = axis ? v.h : v.w, off = axis ? e->sy : e->sx;
    int content;
    sj__scroll_content(c, i, &cw, &ch);
    content = axis ? ch : cw;
    sj__thumb(c, len, view, content, off, &pos, &size);
    p -= axis ? t.y : t.x;
    if (page) {
        if (p >= pos && p < pos + size) { e->grab = sj__c16(p - pos); e->drag = (uint8_t)(1 + axis); return; }
        off += p < pos ? -view : view;
    } else {
        off = (int)sj__thumb_off(len, size, view, content, p - e->grab);
    }
    if (axis) e->sy = sj__c16(off); else e->sx = sj__c16(off);
    sj__mark(c, i, SJ__D_ARRANGE | SJ__D_PAINT);
}

static void sj__scroll_press(sj_ctx *c, unsigned i)
{
    int bar = sj__scroll_bar_at(c, i, c->mx, c->my);
    SJ__EXT(c, i, sj__ext_scroll)->drag = 0;
    if (bar) sj__scroll_bar_to(c, i, bar - 1, bar == 2 ? c->my : c->mx, 1);
}

static void sj__scroll_drag(sj_ctx *c, unsigned i)
{
    int d = SJ__EXT(c, i, sj__ext_scroll)->drag;
    if (d) sj__scroll_bar_to(c, i, d - 1, d == 2 ? c->my : c->mx, 0);
}

static int sj__scroll_wheel(sj_ctx *c, unsigned i, int dx, int dy)
{
    const sj__ext_scroll *e = SJ__EXT(c, i, const sj__ext_scroll);
    sj_rect v = sj__scroll_view(c, i);
    int cw, ch, step = sj__line_height(c, sj__fpx(c, sj__style_get(c, SJ__SK_LABEL, 0))) * SJ__WHEEL_LINES;
    int nx, ny;
    unsigned f = c->desc[i].flags;
    sj__scroll_content(c, i, &cw, &ch);
    if (!(f & SJ_F_SCROLL_Y) && !dx) { dx = dy; dy = 0; }     /* a plain wheel on a horizontal area */
    nx = (f & SJ_F_SCROLL_X) ? SJ__MAX(0, SJ__MIN(e->sx + dx * step / 120, cw - v.w)) : e->sx;
    ny = (f & SJ_F_SCROLL_Y) ? SJ__MAX(0, SJ__MIN(e->sy + dy * step / 120, ch - v.h)) : e->sy;
    if (nx == e->sx && ny == e->sy) return 0;
    sj__scroll_by(c, i, nx - e->sx, ny - e->sy);
    return 1;
}

static void sj__scroll_bars(sj_ctx *c, unsigned i)
{
    const sj__ext_scroll *e = SJ__EXT(c, i, const sj__ext_scroll);
    sj_rect v = sj__scroll_view(c, i);
    int cw, ch;
    sj__scroll_content(c, i, &cw, &ch);
    sj__bar_draw(c, sj__scroll_track(c, i, 1), 1, v.h, ch, e->sy);
    sj__bar_draw(c, sj__scroll_track(c, i, 0), 0, v.w, cw, e->sx);
}

/* Keyboard focus moved to n: every scroll area around it moves just enough. */
static void sj__scroll_to(sj_ctx *c, unsigned n)
{
    sj_rect r = sj__inflate(sj__node_rect(c, n), sj__outset(c));
    unsigned p;
    for (p = c->desc[n].parent; p != SJ__NONE; p = c->desc[p].parent) {
        sj_rect v;
        int dx = 0, dy = 0;
        if (c->desc[p].kind != SJ_K_SCROLL) continue;
        v = sj__scroll_view(c, p);
        if (r.y + r.h > v.y + v.h) dy = r.y + r.h - (v.y + v.h);
        if (r.y - dy < v.y) dy = r.y - v.y;
        if (r.x + r.w > v.x + v.w) dx = r.x + r.w - (v.x + v.w);
        if (r.x - dx < v.x) dx = r.x - v.x;
        if (!dx && !dy) continue;
        sj__scroll_by(c, p, dx, dy);
        r.x = sj__c16(r.x - dx);
        r.y = sj__c16(r.y - dy);
    }
}
#endif
/* ---- src/dialog.c ---- */
/* Dialogs: children of the window, drawn last over a scrim, centered at their
   measured size. While one is open, input and Tab stay inside it. The app opens
   and closes them with sj_show; a dialog never closes itself. */

#ifndef SJ_NO_DIALOG

/* The title line and the gap under it, physical px. */
static int sj__dialog_title_h(sj_ctx *c, unsigned i)
{
    int len;
    sj__node_text(c, i, &len);
    if (!len) return 0;
    return sj__line_height(c, sj__fpx(c, sj__style_of(c, i))) + sj__px(c, c->desc[i].gap);
}

static void sj__dialog_measure(sj_ctx *c, unsigned i, int *w, int *h)
{
    const sj_node_desc *d = &c->desc[i];
    int len, tw;
    const char *t = sj__node_text(c, i, &len);
    tw = sj__text_width(c, sj__fpx(c, sj__style_of(c, i)), t, len) + sj__px(c, d->pad[1]) + sj__px(c, d->pad[3]);
    *w = SJ__MAX(*w, tw);
    *h += sj__dialog_title_h(c, i);
}

/* Centers the open dialogs in the window, clamped to it with a margin. */
static void sj__dialog_place(sj_ctx *c)
{
    int m = sj__px(c, SJ__DLG_MARGIN);
    unsigned j;
    for (j = 1; j < c->n; j = c->desc[j].end) {
        const sj__node *N = &c->nodes[j];
        int w, h, x, y;
        if (c->desc[j].kind != SJ_K_DIALOG || (N->state & SJ__S_HIDDEN)) continue;
        w = SJ__MAX(SJ__MIN(N->mw, c->win_w - 2 * m), 0);
        h = SJ__MAX(SJ__MIN(N->mh, c->win_h - 2 * m), 0);
        x = (c->win_w - w) / 2;
        y = (c->win_h - h) / 2;
        if (N->x != x || N->y != y || N->w != w || N->h != h) sj__damage(c, sj__node_rect(c, 0));
        sj__place(c, j, x, y, w, h);
    }
}

static void sj__dialog_draw(sj_ctx *c, unsigned i)
{
    const sj__theme *th = c->theme;
    const sj__style *s = sj__style_of(c, i);
    const sj_node_desc *d = &c->desc[i];
    sj_rect r = sj__node_rect(c, i), sh = r;
    int rad = sj__px(c, SJ__DLG_RADIUS), len, fp = sj__fpx(c, s);
    const char *t = sj__node_text(c, i, &len);
    uint32_t bg = d->style ? s->bg : th->surface;
    sh.y = sj__c16(sh.y + sj__px(c, 2));
    sj__dl_rrect(c, sj__inflate(sh, sj__px(c, 2)), rad + sj__px(c, 2), th->scrim);   /* a soft edge */
    sj__dl_rrect(c, r, rad, (bg >> 24) ? bg : th->surface);
    sj__dl_border(c, r, rad, sj__pxb(c, 1), d->style && s->border ? s->border : th->kind[SJ__SK_BUTTON].border);
    if (len) {
        sj_rect line = r;
        line.y = sj__c16(r.y + sj__px(c, d->pad[0]));
        line.h = sj__c16(sj__line_height(c, fp));
        sj__draw_line(c, line, fp, r.x + sj__px(c, d->pad[3]), th->ink, t, len);
    }
}

/* Opening moves the focus inside and remembers where it was; closing puts it back. */
static void sj__dialog_shown(sj_ctx *c, unsigned i, int on)
{
    sj__ext_dialog *e = SJ__EXT(c, i, sj__ext_dialog);
    uint16_t b;
    sj__damage(c, sj__node_rect(c, 0));
    c->move_pending = 1;                          /* hover changes under a still pointer */
    if (on) {
        e->prev = c->focus;
#ifndef SJ_NO_LIST
        sj__popup_close(c);
#endif
        if (c->active != SJ__NONE) { c->active = SJ__NONE; c->key_press = 0; }
        b = sj__tab_next(c, 1);
        sj__set_focus(c, b, c->focus_visible);
    } else if (c->focus == SJ__NONE && e->prev < c->n && !sj__hidden(c, e->prev)) {
        sj__set_focus(c, e->prev, c->focus_visible);
    }
}

#endif
/* ---- src/dispatch.c ---- */
/* Each widget kind's part in init, measure, draw and input. */

/* ---- entry points ------------------------------------------------------------ */

static void sj__w_init(sj_ctx *c, unsigned i)
{
    sj__ext_value *e;
    if (!c->nodes[i].ext) return;
    e = SJ__EXT(c, i, sj__ext_value);
    switch (c->desc[i].kind) {
    case SJ_K_CHECKBOX: e->own = (c->desc[i].flags & SJ_F_CHECKED) != 0; break;
#ifndef SJ_NO_SLIDER
    case SJ_K_SLIDER: {                             /* args: min max step [value] */
        const sj_node_desc *d = &c->desc[i];
        unsigned a = (d->flags & SJ_F_MINMAX) ? 4u : 0u;
        e->own = d->nargs >= a + 4 ? (int)c->args[d->args + a + 3] : sj__slider_range(c, i).min;
        break;
    }
#endif
#ifndef SJ_NO_RADIO
    case SJ_K_RADIOGROUP: {                         /* the checked radio, else the first */
        unsigned j, first = SJ__NONE;
        for (j = i + 1; j < c->desc[i].end; j = c->desc[j].end) {
            if (first == SJ__NONE) first = j;
            if (c->desc[j].flags & SJ_F_CHECKED) { first = j; break; }
        }
        e->own = first != SJ__NONE ? sj__radio_value(c, first) : 0;
        break;
    }
#endif
#ifndef SJ_NO_LIST
    case SJ_K_LIST: case SJ_K_DROPDOWN: {
        sj__ext_list *l = SJ__EXT(c, i, sj__ext_list);
        l->own = -1;
        l->hover = l->grab = -1;
        break;
    }
#endif
#ifndef SJ_NO_TABS
    case SJ_K_TABS:
        SJ__EXT(c, i, sj__ext_tabs)->hover = -1;
        sj__tabs_show(c, i);
        break;
#endif
    default: break;
    }
}

#ifndef SJ_NO_TEXTFIELD
/* A text field shows its bound buffer or sj_set_text; desc text is the placeholder. */
static const char *sj__field_text(const sj_ctx *c, unsigned i, int *len)
{
    if (c->nodes[i].bind || c->nodes[i].dyn) return sj__node_text(c, i, len);
    *len = 0;
    return "";
}
#endif

static void sj__w_measure(sj_ctx *c, unsigned i, int *w, int *h)
{
    const sj__style *s = sj__style_of(c, i);
    int fp = sj__fpx(c, s), len, lh = sj__line_height(c, fp), py = sj__px(c, s->pad_y), px = sj__px(c, s->pad_x);
    const char *t = sj__node_text(c, i, &len);
    int tw = sj__text_width(c, fp, t, len);
    switch (c->desc[i].kind) {
    case SJ_K_LABEL: {                       /* lines break at '\n' only */
        int k, lines = 1, start = 0;
        for (k = 0; k <= len; k++) {
            if (k < len && t[k] != '\n') continue;
            tw = SJ__MAX(tw, sj__text_width(c, fp, t + start, k - start));
            if (k < len) lines++;
            start = k + 1;
        }
        *w = tw + 2 * px;
        *h = lines * lh + 2 * py;
        break;
    }
    case SJ_K_BUTTON:
        *w = SJ__MAX(tw + 2 * px, sj__px(c, c->theme->button_min_w));
        *h = lh + 2 * py;
        break;
    case SJ_K_CHECKBOX: {
        int cs = sj__px(c, c->theme->check_size);
        *w = cs + (len ? sj__px(c, c->theme->check_gap) + tw : 0);
        *h = SJ__MAX(lh + 2 * py, cs);
        break;
    }
    case SJ_K_RADIO: {
        int cs = sj__px(c, c->theme->check_size);
        *w = cs + (len ? sj__px(c, c->theme->check_gap) + tw : 0);
        *h = SJ__MAX(lh + 2 * py, cs);
        break;
    }
    case SJ_K_SEPARATOR: {                   /* a line across the parent's main axis */
        int th = SJ__MAX(1, sj__px(c, 1)) + 2 * sj__px(c, 4);
        int across = c->desc[c->desc[i].parent].kind == SJ_K_ROW;
        *w = across ? th : 0;
        *h = across ? 0 : th;
        break;
    }
#ifndef SJ_NO_LIST
    case SJ_K_LIST: {                        /* args: rows, then the items */
        const sj_node_desc *d = &c->desc[i];
        unsigned a = (d->flags & SJ_F_MINMAX) ? 4u : 0u;
        int rows = d->nargs > a ? (int)c->args[d->args + a] : 5;
        *w = sj__px(c, SJ__LIST_W);
        *h = SJ__MAX(rows, 1) * sj__row_h(c, s) + 2 * sj__pxb(c, s->border_w);
        break;
    }
    case SJ_K_DROPDOWN:
        *w = SJ__MAX(sj__dropdown_width(c, i, s) + 2 * px, sj__px(c, c->theme->button_min_w));
        *h = lh + 2 * py;
        break;
#endif
#ifndef SJ_NO_IMAGE
    case SJ_K_IMAGE: {                       /* image pixels are logical px */
        const sj_image *img = SJ__EXT(c, i, const sj__ext_image)->img;
        *w = img ? sj__px(c, img->w) : 0;
        *h = img ? sj__px(c, img->h) : 0;
        break;
    }
#endif
    case SJ_K_SLIDER:
        *w = sj__px(c, c->theme->slider_w);
        *h = SJ__MAX(lh + 2 * py, sj__px(c, c->theme->thumb));
        break;
#ifndef SJ_NO_TEXTFIELD
    case SJ_K_TEXTFIELD:                     /* independent of the text, so typing never relayouts */
        *w = (sj__field_arg(c, i, 1) ? sj__field_arg(c, i, 1) : c->theme->field_chars) *
             sj__text_width(c, fp, "n", 1) + 2 * px;
        *h = lh + 2 * py;
        break;
#endif
    default:
        *w = *h = 0;
        break;
    }
}

static void sj__w_draw(sj_ctx *c, unsigned i)
{
    const sj__theme *th = c->theme;
    const sj__style *s;
    sj_rect r = sj__node_rect(c, i);
    unsigned vs;
    int len, fp;
    const char *t;
    if (c->desc[i].kind == SJ_K_WINDOW) {
        uint32_t bg = c->desc[i].style ? sj__style_of(c, i)->bg : 0;
        sj__dl_rect(c, r, (bg >> 24) ? bg : th->window_bg);
        return;
    }
#ifndef SJ_NO_DIALOG
    if (c->desc[i].kind == SJ_K_DIALOG) { sj__dialog_draw(c, i); return; }
#endif
    if ((sj__traits(c->desc[i].kind) & SJ__T_CONTAINER && c->desc[i].kind != SJ_K_TABS) ||
        c->desc[i].kind == SJ_K_SPACER) {
        if (c->desc[i].style) {                   /* a styled box: its background */
            s = sj__style_of(c, i);
            sj__dl_rrect(c, r, sj__px(c, s->radius), s->bg);
            sj__dl_border(c, r, sj__px(c, s->radius), sj__pxb(c, s->border_w), s->border);
        }
        return;
    }
    s = sj__style_of(c, i);
    fp = sj__fpx(c, s);
    vs = sj__vstate(c, i);
    t = sj__node_text(c, i, &len);
    switch (c->desc[i].kind) {
    case SJ_K_LABEL: {
        int lh = sj__line_height(c, fp), lines = 1, k, start = 0, y, px = sj__px(c, s->pad_x);
        unsigned al = c->desc[i].align & 7u;
        uint32_t fg = (vs & SJ__VS_DISABLED) ? th->disabled_fg : s->fg;
        sj__dl_rect(c, r, s->bg);
        for (k = 0; k < len; k++) lines += t[k] == '\n';
        y = r.y + (r.h - lines * lh) / 2;
        for (k = 0; k <= len; k++) {
            sj_rect line;
            int tw, x;
            if (k < len && t[k] != '\n') continue;
            tw = sj__text_width(c, fp, t + start, k - start);
            x = r.x + px;
            if (al == SJ_A_CENTER) x = r.x + (r.w - tw) / 2;
            else if (al == SJ_A_END) x = r.x + r.w - px - tw;
            line = r;
            line.y = sj__c16(y);
            line.h = sj__c16(lh);
            sj__draw_line(c, line, fp, x, fg, t + start, k - start);
            y += lh;
            start = k + 1;
        }
        break;
    }
    case SJ_K_BUTTON: {
        int rad = sj__px(c, s->radius);
        uint32_t bg = (vs & SJ__VS_DISABLED) ? th->disabled_bg : (vs & SJ__VS_PRESSED) ? s->bg_press
                    : (vs & SJ__VS_HOVER) ? s->bg_hover : s->bg;
        sj__dl_rrect(c, r, rad, bg);
        sj__dl_border(c, r, rad, sj__pxb(c, s->border_w), s->border);
        sj__draw_line(c, r, fp, r.x + (r.w - sj__text_width(c, fp, t, len)) / 2,
                      (vs & SJ__VS_DISABLED) ? th->disabled_fg : s->fg, t, len);
        if (vs & SJ__VS_RING) sj__draw_ring(c, r, rad);
        break;
    }
    case SJ_K_CHECKBOX: {
        int cs = SJ__MIN(sj__px(c, th->check_size), r.h), rad = sj__px(c, s->radius);
        sj_rect box = r;
        box.y = sj__c16(r.y + (r.h - cs) / 2);
        box.w = box.h = sj__c16(cs);
        if (*sj__value_ptr(c, i)) {
            sj__dl_rrect(c, box, rad, (vs & SJ__VS_DISABLED) ? th->disabled_fg : s->accent);
            sj__dl_icon(c, box, SJ__ICON_CHECK, s->accent_fg);
        } else {
            sj__dl_rrect(c, box, rad, (vs & SJ__VS_DISABLED) ? th->disabled_bg : (vs & SJ__VS_PRESSED) ? s->bg_press
                                    : (vs & SJ__VS_HOVER) ? s->bg_hover : s->bg);
            sj__dl_border(c, box, rad, sj__pxb(c, s->border_w), s->border);
        }
        sj__draw_line(c, r, fp, r.x + cs + sj__px(c, th->check_gap),
                      (vs & SJ__VS_DISABLED) ? th->disabled_fg : s->fg, t, len);
        if (vs & SJ__VS_RING) sj__draw_ring(c, box, rad);
        break;
    }
#ifndef SJ_NO_RADIO
    case SJ_K_RADIO: {
        unsigned g = c->desc[i].parent;
        int cs = SJ__MIN(sj__px(c, th->check_size), r.h), on = *sj__value_ptr(c, g) == sj__radio_value(c, i);
        sj_rect box = r;
        box.y = sj__c16(r.y + (r.h - cs) / 2);
        box.w = box.h = sj__c16(cs);
        if (on) {
            sj_rect dot = sj__inflate(box, -SJ__MAX(2, cs * 3 / 10));
            sj__dl_rrect(c, box, cs / 2, (vs & SJ__VS_DISABLED) ? th->disabled_fg : s->accent);
            sj__dl_rrect(c, dot, dot.w / 2, s->accent_fg);
        } else {
            sj__dl_rrect(c, box, cs / 2, (vs & SJ__VS_DISABLED) ? th->disabled_bg : (vs & SJ__VS_PRESSED) ? s->bg_press
                                       : (vs & SJ__VS_HOVER) ? s->bg_hover : s->bg);
            sj__dl_border(c, box, cs / 2, sj__pxb(c, s->border_w), s->border);
        }
        sj__draw_line(c, r, fp, r.x + cs + sj__px(c, th->check_gap),
                      (vs & SJ__VS_DISABLED) ? th->disabled_fg : s->fg, t, len);
        if (c->focus == g && c->focus_visible && sj__radio_focus_item(c, g) == i) sj__draw_ring(c, box, cs / 2);
        break;
    }
#endif
    case SJ_K_SEPARATOR: {
        sj_rect l = r;
        int t1 = SJ__MAX(1, sj__px(c, 1));
        if (r.w > r.h) { l.y = sj__c16(r.y + (r.h - t1) / 2); l.h = sj__c16(t1); }
        else           { l.x = sj__c16(r.x + (r.w - t1) / 2); l.w = sj__c16(t1); }
        sj__dl_rect(c, l, th->kind[SJ__SK_TEXTFIELD].border);
        break;
    }
#ifndef SJ_NO_LIST
    case SJ_K_LIST:     sj__list_draw(c, i, s, vs); break;
    case SJ_K_DROPDOWN: sj__dropdown_draw(c, i, s, vs); break;
#endif
#ifndef SJ_NO_TABS
    case SJ_K_TABS:     sj__tabs_draw(c, i, s, vs); break;
#endif
#ifndef SJ_NO_IMAGE
    case SJ_K_IMAGE: {                       /* fit inside, centred, aspect kept */
        const sj_image *img = SJ__EXT(c, i, const sj__ext_image)->img;
        sj_rect d = r;
        if (!img || img->w <= 0 || img->h <= 0) break;
        if ((int64_t)r.w * img->h > (int64_t)r.h * img->w) d.w = sj__c16((int)((int64_t)r.h * img->w / img->h));
        else d.h = sj__c16((int)((int64_t)r.w * img->h / img->w));
        d.x = sj__c16(r.x + (r.w - d.w) / 2);
        d.y = sj__c16(r.y + (r.h - d.h) / 2);
        sj__dl_image(c, d, img);
        break;
    }
#endif
#ifndef SJ_NO_SLIDER
    case SJ_K_SLIDER: {
        int thumb, span, th_h = sj__pxb(c, th->track_h), x = sj__slider_pos(c, i, *sj__value_ptr(c, i));
        sj_rect track, fill, knob;
        uint32_t accent = (vs & SJ__VS_DISABLED) ? th->disabled_fg : s->accent;
        sj__slider_geom(c, i, &thumb, &span);
        track.x = sj__c16(r.x + thumb / 2);
        track.y = sj__c16(r.y + (r.h - th_h) / 2);
        track.w = sj__c16(span);
        track.h = sj__c16(th_h);
        fill = track;
        fill.w = sj__c16(x - r.x);
        knob.x = sj__c16(x);
        knob.y = sj__c16(r.y + (r.h - thumb) / 2);
        knob.w = knob.h = sj__c16(thumb);
        sj__dl_rrect(c, track, th_h / 2, s->bg);
        sj__dl_rrect(c, fill, th_h / 2, accent);
        sj__dl_rrect(c, knob, thumb / 2, th->surface);
        sj__dl_border(c, knob, thumb / 2, sj__pxb(c, s->border_w),
                      (vs & (SJ__VS_HOVER | SJ__VS_PRESSED)) ? accent : s->border);
        if (vs & SJ__VS_RING) sj__draw_ring(c, knob, thumb / 2);
        break;
    }
#endif
#ifndef SJ_NO_TEXTFIELD
    case SJ_K_TEXTFIELD: {
        int rad = sj__px(c, s->radius), n;
        const char *v = sj__field_text(c, i, &n);
        sj_rect inner = sj__field_inner(c, i);
        uint32_t fg = (vs & SJ__VS_DISABLED) ? th->disabled_fg : s->fg;
        sj__dl_rrect(c, r, rad, (vs & SJ__VS_DISABLED) ? th->disabled_bg : s->bg);
        sj__dl_border(c, r, rad, sj__pxb(c, s->border_w), c->focus == i ? s->accent : s->border);
        if (c->ed.node == i) sj__edit_draw(c, i, inner, fg);
        else if (n) sj__field_draw_text(c, i, inner, fp, inner.x, fg, v, n);
        if (!n && c->desc[i].text != SJ__NONE)
            sj__draw_line(c, inner, fp, inner.x, th->placeholder, c->strings + c->desc[i].text,
                          (int)strlen(c->strings + c->desc[i].text));
        if (vs & SJ__VS_RING) sj__draw_ring(c, r, rad);
        break;
    }
#endif
    default:
        break;
    }
}

static void sj__w_sync(sj_ctx *c, unsigned i)
{
    switch (c->desc[i].kind) {
#ifndef SJ_NO_TEXTFIELD
    case SJ_K_TEXTFIELD: sj__edit_touched(c, i); break;
#endif
#ifndef SJ_NO_RADIO
    case SJ_K_RADIOGROUP: {
        unsigned j;
        for (j = i + 1; j < c->desc[i].end; j = c->desc[j].end) sj__mark(c, j, SJ__D_PAINT);
        break;
    }
#endif
#ifndef SJ_NO_LIST
    case SJ_K_LIST: {                                /* the item count may have changed */
        sj__lgeo g;
        sj__list_geo(c, i, &g);
        sj__list_scroll(c, i, &g, SJ__EXT(c, i, sj__ext_list)->top);
        break;
    }
    case SJ_K_DROPDOWN:
        if (c->popup == i) sj__popup_close(c);
        sj__mark_layout(c, i);
        return;
#endif
#ifndef SJ_NO_TABS
    case SJ_K_TABS: sj__tabs_show(c, i); break;
#endif
    case SJ_K_IMAGE: sj__mark_layout(c, i); return;
    default: break;
    }
    if (sj__traits(c->desc[i].kind) & SJ__T_TEXT) sj__mark_layout(c, i);
    else sj__mark(c, i, SJ__D_PAINT);
}

static int sj__w_wheel(sj_ctx *c, unsigned i, int dx, int dy)
{
    switch (c->desc[i].kind) {
#ifndef SJ_NO_SCROLL
    case SJ_K_SCROLL: return sj__scroll_wheel(c, i, dx, dy);
#endif
#ifndef SJ_NO_LIST
    case SJ_K_LIST:   return sj__list_wheel(c, i, dy);
#endif
    default: (void)dx; (void)dy; return 0;
    }
}

static void sj__w_hover(sj_ctx *c, unsigned i)
{
#ifndef SJ_NO_LIST
    if (c->desc[i].kind == SJ_K_LIST) sj__list_hover(c, i);
#endif
#ifndef SJ_NO_TABS
    if (c->desc[i].kind == SJ_K_TABS) sj__tabs_hover(c, i);
#endif
    (void)c; (void)i;
}

static void sj__w_press(sj_ctx *c, unsigned i)
{
    sj__ext_value *e;
    int x;
    switch (c->desc[i].kind) {
#ifndef SJ_NO_TEXTFIELD
    case SJ_K_TEXTFIELD: sj__edit_press(c, i, c->mods & SJ_MOD_SHIFT); return;
#endif
#ifndef SJ_NO_RADIO
    case SJ_K_RADIO: sj__set_focus(c, c->desc[i].parent, 0); return;
#endif
#ifndef SJ_NO_SCROLL
    case SJ_K_SCROLL: sj__scroll_press(c, i); return;
#endif
#ifndef SJ_NO_LIST
    case SJ_K_LIST: sj__list_press(c, i); return;
    case SJ_K_DROPDOWN: sj__popup_open(c, i); return;
#endif
#ifndef SJ_NO_TABS
    case SJ_K_TABS: {
        int k = sj__tab_at(c, i, c->mx, c->my);
        unsigned j = i + 1;
        int t;
        if (k < 0) return;
        for (t = 0; t < k; t++) j = c->desc[j].end;
        if (!sj__disabled(c, j)) sj__tabs_select(c, i, k);
        return;
    }
#endif
#ifndef SJ_NO_SLIDER
    case SJ_K_SLIDER: break;
#endif
    default: return;
    }
#ifndef SJ_NO_SLIDER
    e = SJ__EXT(c, i, sj__ext_value);
    e->press = *sj__value_ptr(c, i);
    x = sj__slider_pos(c, i, e->press);
    {
        int thumb, span;
        sj__slider_geom(c, i, &thumb, &span);
        if (c->mx >= x && c->mx < x + thumb) { e->grab = c->mx - (x + thumb / 2); return; }
    }
    e->grab = 0;                                  /* on the track: jump there */
    sj__slider_set(c, i, sj__slider_value_at(c, i, c->mx));
#else
    (void)e; (void)x;
#endif
}

static void sj__w_drag(sj_ctx *c, unsigned i)
{
    switch (c->desc[i].kind) {
#ifndef SJ_NO_SLIDER
    case SJ_K_SLIDER: sj__slider_set(c, i, sj__slider_value_at(c, i, c->mx)); break;
#endif
#ifndef SJ_NO_TEXTFIELD
    case SJ_K_TEXTFIELD: sj__edit_drag(c, i); break;
#endif
#ifndef SJ_NO_SCROLL
    case SJ_K_SCROLL: sj__scroll_drag(c, i); break;
#endif
#ifndef SJ_NO_LIST
    case SJ_K_LIST: sj__list_drag(c, i); break;
    case SJ_K_DROPDOWN: if (c->popup == i) sj__popup_move(c); break;
#endif
    default: break;
    }
}

static void sj__w_release(sj_ctx *c, unsigned i, int inside)
{
    switch (c->desc[i].kind) {
    case SJ_K_BUTTON:
    case SJ_K_IMAGE:
        if (inside) sj__emit_from(c, i, SJ_CLICK, c->clicks);
        break;
    case SJ_K_CHECKBOX:
        if (inside) {
            int *p = sj__value_ptr(c, i);
            *p = !*p;
            sj__emit_from(c, i, SJ_CHANGE, *p);
        }
        break;
#ifndef SJ_NO_SLIDER
    case SJ_K_SLIDER: {
        const sj__ext_value *e = SJ__EXT(c, i, const sj__ext_value);
        int v = *sj__value_ptr(c, i);
        if (v != e->press) sj__emit_from(c, i, SJ_SUBMIT, v);
        break;
    }
#endif
#ifndef SJ_NO_RADIO
    case SJ_K_RADIO:
        if (inside) sj__radio_set(c, c->desc[i].parent, sj__radio_value(c, i));
        break;
#endif
#ifndef SJ_NO_SCROLL
    case SJ_K_SCROLL: SJ__EXT(c, i, sj__ext_scroll)->drag = 0; break;
#endif
#ifndef SJ_NO_LIST
    case SJ_K_LIST: SJ__EXT(c, i, sj__ext_list)->grab = -1; break;
    case SJ_K_DROPDOWN:                           /* press, drag into the popup, release */
        if (c->popup == i && sj__in_rect(c->popup_r, c->mx, c->my))
            sj__popup_pick(c, sj__popup_row_at(c, c->mx, c->my));
        break;
#endif
    default:
        break;
    }
}

/* Space presses on key down and acts on key up, like a mouse click. */
static int sj__space_press(sj_ctx *c, unsigned i, int key, int repeat)
{
    if (key != SJ_KEY_SPACE) return 0;
    if (!repeat && !c->key_press) {
        c->active = (uint16_t)i;
        c->key_press = 1;
        sj__mark(c, i, SJ__D_PAINT);
    }
    return 1;
}

/* Returns 1 when the key was consumed. */
static int sj__w_key(sj_ctx *c, unsigned i, int key, int mods, int repeat)
{
    switch (c->desc[i].kind) {
    case SJ_K_BUTTON:
        if (key == SJ_KEY_ENTER) {
            if (!repeat) sj__emit_from(c, i, SJ_CLICK, 1);
            return 1;
        }
        return sj__space_press(c, i, key, repeat);
    case SJ_K_CHECKBOX:
        return sj__space_press(c, i, key, repeat);
#ifndef SJ_NO_SLIDER
    case SJ_K_SLIDER:
        return sj__slider_key(c, i, key);
#endif
#ifndef SJ_NO_RADIO
    case SJ_K_RADIOGROUP:
        return sj__radio_key(c, i, key);
#endif
#ifndef SJ_NO_LIST
    case SJ_K_LIST:
        return sj__list_key(c, i, key);
    case SJ_K_DROPDOWN:
        return sj__dropdown_key(c, i, key, mods, repeat);
#endif
#ifndef SJ_NO_TABS
    case SJ_K_TABS:
        return sj__tabs_key(c, i, key);
#endif
#ifndef SJ_NO_TEXTFIELD
    case SJ_K_TEXTFIELD: {
        unsigned root = sj__scope(c), j = root;
        int n;
        if (key != SJ_KEY_ENTER) return sj__edit_key(c, i, key, mods);
        while (j < c->desc[root].end) {          /* a default button takes the Enter */
            if (c->nodes[j].state & SJ__S_HIDDEN) { j = c->desc[j].end; continue; }
            if (c->desc[j].kind == SJ_K_BUTTON && (c->desc[j].flags & SJ_F_DEFAULT) && !sj__disabled(c, j))
                return 0;
            j++;
        }
        if (!repeat) {
            sj__field_text(c, i, &n);
            sj__emit_from(c, i, SJ_SUBMIT, n);
        }
        return 1;
    }
#endif
    default:
        (void)mods;
        return 0;
    }
}

static void sj__w_key_up(sj_ctx *c, unsigned i)
{
    sj__w_release(c, i, 1);
    if (c->desc[i].kind == SJ_K_BUTTON) c->clicks = 1;
}
/* ---- src/edit.c ---- */
/* Single-line text editing for the focused text field: caret, selection,
   undo, clipboard, caret blink. Offsets are bytes on code point boundaries. */

#ifndef SJ_NO_TEXTFIELD

enum { SJ__R_TYPE = 1, SJ__R_EDIT, SJ__R_RAW };   /* RAW: undo and redo, not recorded */

typedef struct sj__ebuf { char *s; int len, cap; sj__dyn *d; } sj__ebuf;

static char sj__no_text[1];

/* The field's text as a buffer of at most cap bytes. With reserve, an unbound
   field gets arena storage; without, a field with no text gets an empty one. */
static int sj__ebuf_get(sj_ctx *c, unsigned i, sj__ebuf *b, int reserve)
{
    const sj__node *N = &c->nodes[i];
    b->d = NULL;
    if (N->bind && c->binds[N->bind - 1].kind == SJ__B_TEXT) {
        const sj__binding *k = &c->binds[N->bind - 1];
        b->s = (char *)k->ptr;
        b->cap = k->size - 1 > 0xFFFE ? 0xFFFE : (int)(k->size - 1);
        b->len = 0;
        while (b->len < b->cap && b->s[b->len]) b->len++;
        b->s[b->len] = 0;
        return 1;
    }
    if (reserve && (!N->dyn || sj__dyn_at(c, N->dyn)->cap < SJ_TEXT_DEFAULT_CAP)) {
        char tmp[SJ_TEXT_DEFAULT_CAP];
        size_t n = 0;
        if (N->dyn) {
            n = sj__dyn_at(c, N->dyn)->len;
            memcpy(tmp, sj__dyn_at(c, N->dyn) + 1, n);
        }
        sj__store_text(c, i, tmp, n, SJ_TEXT_DEFAULT_CAP);
    }
    if (!N->dyn) {
        b->s = sj__no_text;
        b->len = b->cap = 0;
        return !reserve;
    }
    b->d = sj__dyn_at(c, N->dyn);
    b->s = (char *)(b->d + 1);
    b->len = b->d->len;
    b->cap = b->d->cap > 0xFFFE ? 0xFFFE : b->d->cap;
    return 1;
}

static int sj__u8_prev(const char *s, int i)
{
    int k = 0;
    if (i <= 0) return 0;
    while (--i > 0 && k++ < 3 && ((unsigned char)s[i] & 0xC0) == 0x80) {}
    return i;
}

static int sj__u8_next(const char *s, int len, int i)
{
    if (i < len) sj__utf8_next(s, len, &i);
    return i;
}

static int sj__u8_fix(const char *s, int len, int i)
{
    if (i > len) i = len;
    while (i > 0 && i < len && ((unsigned char)s[i] & 0xC0) == 0x80) i--;
    return i;
}

/* The field's text, with the caret and anchor clamped to it (the app may
   have changed the buffer). */
static void sj__edit_load(sj_ctx *c, sj__ebuf *b)
{
    sj__edit *e = &c->ed;
    sj__ebuf_get(c, e->node, b, 0);
    e->cursor = (uint16_t)sj__u8_fix(b->s, b->len, e->cursor);
    e->anchor = (uint16_t)sj__u8_fix(b->s, b->len, e->anchor);
}

/* 0 space, 1 ASCII punctuation, 2 word: letters, digits, '_', all non-ASCII */
static int sj__wclass(const char *s, int len, int i)
{
    int cp = sj__utf8_next(s, len, &i);
    if (cp == ' ' || cp == 0xA0 || cp == 0x3000) return 0;
    if (cp < 0x80 && !((cp | 32) >= 'a' && (cp | 32) <= 'z') && !(cp >= '0' && cp <= '9') && cp != '_')
        return 1;
    return 2;
}

static int sj__word_right(const char *s, int len, int i)
{
    int k;
    while (i < len && sj__wclass(s, len, i) == 0) i = sj__u8_next(s, len, i);
    if (i >= len) return len;
    k = sj__wclass(s, len, i);
    while (i < len && sj__wclass(s, len, i) == k) i = sj__u8_next(s, len, i);
    return i;
}

static int sj__word_left(const char *s, int len, int i)
{
    int k;
    while (i > 0 && sj__wclass(s, len, sj__u8_prev(s, i)) == 0) i = sj__u8_prev(s, i);
    if (i <= 0) return 0;
    k = sj__wclass(s, len, sj__u8_prev(s, i));
    while (i > 0 && sj__wclass(s, len, sj__u8_prev(s, i)) == k) i = sj__u8_prev(s, i);
    return i;
}

/* Valid UTF-8 without control characters, whole code points up to room
   bytes; returns the length. dst NULL only measures. */
static int sj__clean(const char *src, int n, char *dst, int room)
{
    int i = 0, o = 0;
    while (i < n) {
        int at = i, cp = sj__utf8_next(src, n, &i), w = i - at;
        if ((cp == 0xFFFD && w == 1) || cp < 0x20 || (cp >= 0x7F && cp < 0xA0)) continue;
        if (o + w > room) break;
        if (dst) memcpy(dst + o, src + at, (size_t)w);
        o += w;
    }
    return o;
}

/* Text field args: 0 maxlen in bytes, 1 width in chars; 0 when not given. */
static int sj__field_arg(const sj_ctx *c, unsigned i, unsigned k)
{
    const sj_node_desc *d = &c->desc[i];
    unsigned a = ((d->flags & SJ_F_MINMAX) ? 4u : 0u) + k;
    return d->nargs > a ? (int)c->args[d->args + a] : 0;
}

/* A password field shows a disc per code point, each as wide as an "n". */
static int sj__secret(const sj_ctx *c, unsigned i) { return (c->desc[i].flags & SJ_F_PASSWORD) != 0; }

/* Width of s[0..n) as field i shows it. */
static int sj__field_w(sj_ctx *c, unsigned i, int fp, const char *s, int n)
{
    int k = 0, cps = 0;
    if (!sj__secret(c, i)) return sj__text_width(c, fp, s, n);
    while (k < n) { sj__utf8_next(s, n, &k); cps++; }
    return cps * sj__text_width(c, fp, "n", 1);
}

static void sj__field_draw_text(sj_ctx *c, unsigned i, sj_rect in, int fp, int x, uint32_t fg,
                                const char *s, int n)
{
    int adv, d, k = 0;
    sj_rect dot;
    if (!sj__secret(c, i)) { sj__draw_line(c, in, fp, x, fg, s, n); return; }
    adv = sj__text_width(c, fp, "n", 1);
    d = SJ__MAX(3, adv * 3 / 5);
    dot.w = dot.h = sj__c16(d);
    dot.y = sj__c16(in.y + (in.h - d) / 2);
    for (; k < n; x += adv) {
        sj__utf8_next(s, n, &k);
        dot.x = sj__c16(x + (adv - d) / 2);
        if (dot.x >= in.x && dot.x + d <= in.x + in.w) sj__dl_rrect(c, dot, d / 2, fg);  /* whole discs only */
    }
}

static sj_rect sj__field_inner(sj_ctx *c, unsigned i)
{
    sj_rect r = sj__node_rect(c, i);
    int px = sj__px(c, sj__style_of(c, i)->pad_x);
    r.x = sj__c16(r.x + px);
    r.w = sj__c16(SJ__MAX(0, r.w - 2 * px));
    return r;
}

static sj_rect sj__edit_caret(sj_ctx *c, const sj__ebuf *b)
{
    sj_rect r = sj__node_rect(c, c->ed.node), k;
    int fp = sj__fpx(c, sj__style_of(c, c->ed.node)), lh = sj__line_height(c, fp);
    k.x = sj__c16(sj__field_inner(c, c->ed.node).x + sj__field_w(c, c->ed.node, fp, b->s, c->ed.cursor) - c->ed.scroll);
    k.y = sj__c16(r.y + (r.h - lh) / 2);
    k.w = sj__c16(sj__zoom(c));
    k.h = sj__c16(lh);
    return k;
}

/* Keeps the caret inside the field with a margin, and no empty space at the right. */
static void sj__edit_rescroll(sj_ctx *c, const sj__ebuf *b)
{
    sj__edit *e = &c->ed;
    int W = sj__field_inner(c, e->node).w, cw = sj__zoom(c), s = e->scroll;
    int fp = sj__fpx(c, sj__style_of(c, e->node));
    int pw = sj__text_width(c, fp, e->pre, e->pre_len);
    int cx = sj__field_w(c, e->node, fp, b->s, e->cursor) + sj__text_width(c, fp, e->pre, e->pre_caret);
    int tw = sj__field_w(c, e->node, fp, b->s, b->len) + pw;
    int m = SJ__MIN(W / 4, 2 * sj__text_width(c, fp, "n", 1));
    if (cx - s < 0) s = SJ__MAX(0, cx - m);
    if (cx - s > W - cw) s = cx - W + cw + m;
    s = SJ__MAX(0, SJ__MIN(s, tw - W + cw));
    if (s != e->scroll) {
        e->scroll = (int16_t)s;
        sj__mark(c, e->node, SJ__D_PAINT);
    }
}

static uint32_t sj__deadline(uint32_t t) { return t ? t : 1; }   /* 0 means no timer */

/* The caret shows and blinks again: after any input in the field. */
static void sj__edit_wake(sj_ctx *c)
{
    if (!c->ed.caret_on) sj__mark(c, c->ed.node, SJ__D_PAINT);
    c->ed.caret_on = 1;
#if SJ_BLINK_MS
    {
        uint32_t now = sj__now(c);
        c->ed.blink_next = sj__deadline(now + SJ_BLINK_MS);
        c->ed.blink_stop = now + SJ__BLINK_FOR_MS;
    }
#endif
}

static void sj__clip_set(sj_ctx *c, int which, const char *s, int n)
{
#ifndef SJ_NO_BACKEND
    if (c->mode == SJ__MODE_WINDOW) { if (c->open) sj_plat_clip_set(c, which, s, n); return; }
#endif
    if (c->target.clip_set) c->target.clip_set(c->target.user, which, s, n);
}

static void sj__clip_request(sj_ctx *c, int which)
{
    c->ed.paste_node = c->ed.node;
#ifndef SJ_NO_BACKEND
    if (c->mode == SJ__MODE_WINDOW) { if (c->open) sj_plat_clip_request(c, which); return; }
#endif
    if (c->target.clip_request) c->target.clip_request(c->target.user, which);
}

static void sj__ime(sj_ctx *c, int on, sj_rect r)
{
    c->ed.ime_on = (uint8_t)on;
    c->ed.ime_rect = r;
#ifndef SJ_NO_BACKEND
    if (c->mode == SJ__MODE_WINDOW && c->open) sj_plat_ime(c, on, r);
#endif
}

/* ---- undo ----------------------------------------------------------------- */

static void sj__undo_clear(sj__edit *e)
{
#if SJ_UNDO_BYTES
    e->nrec = e->cur = 0;
    e->used = 0;
#endif
    e->typing = 0;
}

#if SJ_UNDO_BYTES
/* Records replacing [pos, pos+del) of s with ins bytes, dropping the oldest
   records to make room. Returns where the inserted bytes go, NULL if the
   edit is bigger than the whole history. */
static char *sj__undo_push(sj__edit *e, int pos, const char *s, int del, int ins)
{
    int need = del + ins, k;
    sj__undo_rec *r;
    e->nrec = e->cur;                                  /* a new edit ends the redo */
    e->used = (uint16_t)(e->nrec ? e->rec[e->nrec - 1].off + e->rec[e->nrec - 1].del + e->rec[e->nrec - 1].ins : 0);
    if (need > SJ_UNDO_BYTES) { sj__undo_clear(e); return NULL; }
    while (e->nrec && (e->nrec == SJ__UNDO_RECS || e->used + need > SJ_UNDO_BYTES)) {
        int drop = e->rec[0].del + e->rec[0].ins;
        memmove(e->bytes, e->bytes + drop, (size_t)(e->used - drop));
        memmove(e->rec, e->rec + 1, (size_t)(e->nrec - 1) * sizeof *e->rec);
        e->nrec--;
        e->used = (uint16_t)(e->used - drop);
        for (k = 0; k < e->nrec; k++) e->rec[k].off = (uint16_t)(e->rec[k].off - drop);
    }
    r = &e->rec[e->nrec++];
    r->pos = (uint16_t)pos; r->del = (uint16_t)del; r->ins = (uint16_t)ins; r->off = e->used;
    memcpy(e->bytes + e->used, s + pos, (size_t)del);
    e->used = (uint16_t)(e->used + need);
    e->cur = e->nrec;
    return e->bytes + r->off + del;
}

/* Typing extends the last record, so undo takes back a word at a time. */
static char *sj__undo_extend(sj__edit *e, int pos, const char *src, int n)
{
    sj__undo_rec *l;
    char *p;
    if (!e->typing || !e->nrec || e->cur != e->nrec) return NULL;
    l = &e->rec[e->nrec - 1];
    if (pos != l->pos + l->ins ||
        e->used + n > SJ_UNDO_BYTES || (src[0] == ' ' && e->bytes[e->used - 1] != ' '))
        return NULL;
    p = e->bytes + e->used;
    l->ins = (uint16_t)(l->ins + n);
    e->used = (uint16_t)(e->used + n);
    return p;
}
#endif

/* ---- editing --------------------------------------------------------------- */

/* Replaces [a, b) with the cleaned src, cut to fit. 0 if nothing changed. */
static int sj__edit_replace(sj_ctx *c, int a, int b, const char *src, int n, int how)
{
    sj__edit *e = &c->ed;
    sj__ebuf B;
    char *rec = NULL;
    int m, cap, max = sj__field_arg(c, e->node, 0);
    if (!sj__ebuf_get(c, e->node, &B, 1)) return 0;
    b = SJ__MIN(b, B.len);
    a = SJ__MIN(a, b);
    cap = max ? SJ__MIN(B.cap, max) : B.cap;
    m = sj__clean(src, n, NULL, SJ__MAX(0, cap - (B.len - (b - a))));
    if (!m && a == b) return 0;
#if SJ_UNDO_BYTES
    if (how != SJ__R_RAW) {
        if (how != SJ__R_TYPE || a != b || !(rec = sj__undo_extend(e, a, src, m)))
            rec = sj__undo_push(e, a, B.s, b - a, m);
    }
#endif
    memmove(B.s + a + m, B.s + b, (size_t)(B.len - b));
    sj__clean(src, n, B.s + a, m);
    B.len += m - (b - a);
    if (B.d) B.d->len = (uint16_t)B.len;
    else B.s[B.len] = 0;
    if (rec) memcpy(rec, B.s + a, (size_t)m);
    e->typing = how == SJ__R_TYPE;
    e->cursor = e->anchor = (uint16_t)(a + m);
    sj__mark(c, e->node, SJ__D_PAINT);
    sj__emit_from(c, e->node, SJ_CHANGE, B.len);
    return 1;
}

static void sj__edit_move(sj_ctx *c, int to, int extend)
{
    sj__edit *e = &c->ed;
    e->cursor = (uint16_t)to;
    if (!extend) e->anchor = e->cursor;
    if (e->anchor != e->cursor) e->primary = 1;
    e->typing = 0;
    sj__mark(c, e->node, SJ__D_PAINT);
}

static void sj__edit_undo(sj_ctx *c, int redo)
{
#if SJ_UNDO_BYTES
    sj__edit *e = &c->ed;
    sj__undo_rec r;
    const char *d;
    if (redo ? e->cur >= e->nrec : !e->cur) return;
    r = e->rec[redo ? e->cur++ : --e->cur];
    d = e->bytes + r.off;
    if (redo) sj__edit_replace(c, r.pos, r.pos + r.del, d + r.del, r.ins, SJ__R_RAW);
    else sj__edit_replace(c, r.pos, r.pos + r.ins, d, r.del, SJ__R_RAW);
#else
    (void)c; (void)redo;
#endif
}

static void sj__edit_focus(sj_ctx *c, uint16_t from, uint16_t to, int keyboard)
{
    sj__edit *e = &c->ed;
    sj__ebuf b;
    if (from != SJ__NONE && from == e->node) {
        e->node = SJ__NONE;
        e->scroll = 0;
        e->pre_len = 0;
        sj__undo_clear(e);
        if (e->ime_on) sj__ime(c, 0, e->ime_rect);
    }
    if (to == SJ__NONE || c->desc[to].kind != SJ_K_TEXTFIELD) return;
    e->node = to;
    sj__ebuf_get(c, to, &b, 0);
    e->cursor = (uint16_t)b.len;
    e->anchor = keyboard ? 0 : e->cursor;          /* Tab selects all, a click places the caret */
    sj__undo_clear(e);
    sj__edit_wake(c);
}

static void sj__edit_touched(sj_ctx *c, unsigned i)
{
    if (c->ed.node == i) sj__undo_clear(&c->ed);
}

/* Returns 1 when the key was consumed. Plain printable keys are consumed:
   their text arrives through sj_push_text. */
static int sj__edit_key(sj_ctx *c, unsigned i, int key, int mods)
{
    sj__edit *e = &c->ed;
    sj__ebuf b;
    int shift = mods & SJ_MOD_SHIFT, word = mods & SJ_MOD_WORD, a, z;
    if (e->node != i) return 0;
    sj__edit_load(c, &b);
    a = SJ__MIN(e->anchor, e->cursor);
    z = SJ__MAX(e->anchor, e->cursor);
    if ((mods & SJ_MOD_SHORTCUT) && key >= SJ_KEY_A && key <= SJ_KEY_Z) {
        switch (key) {
        case SJ_KEY_A:
            e->anchor = 0;
            sj__edit_move(c, b.len, 1);
            break;
        case SJ_KEY_C:
        case SJ_KEY_X:
            if (a == z || sj__secret(c, i)) break;
            sj__clip_set(c, SJ_CLIP_CLIPBOARD, b.s + a, z - a);
            if (key == SJ_KEY_X) sj__edit_replace(c, a, z, "", 0, SJ__R_EDIT);
            break;
        case SJ_KEY_V: sj__clip_request(c, SJ_CLIP_CLIPBOARD); break;
        case SJ_KEY_Z: sj__edit_undo(c, shift); break;
        case SJ_KEY_Y: sj__edit_undo(c, 1); break;
        default: return 0;                         /* the app's shortcut */
        }
        sj__edit_wake(c);
        return 1;
    }
    switch (key) {
    case SJ_KEY_LEFT:
        sj__edit_move(c, word ? sj__word_left(b.s, b.len, e->cursor)
                         : a != z && !shift ? a : sj__u8_prev(b.s, e->cursor), shift);
        break;
    case SJ_KEY_RIGHT:
        sj__edit_move(c, word ? sj__word_right(b.s, b.len, e->cursor)
                         : a != z && !shift ? z : sj__u8_next(b.s, b.len, e->cursor), shift);
        break;
    case SJ_KEY_HOME: sj__edit_move(c, 0, shift); break;
    case SJ_KEY_END:  sj__edit_move(c, b.len, shift); break;
    case SJ_KEY_BACKSPACE:
        if (a == z) a = word ? sj__word_left(b.s, b.len, a) : sj__u8_prev(b.s, a);
        sj__edit_replace(c, a, z, "", 0, SJ__R_EDIT);
        break;
    case SJ_KEY_DELETE:
        if (a == z) z = word ? sj__word_right(b.s, b.len, z) : sj__u8_next(b.s, b.len, z);
        sj__edit_replace(c, a, z, "", 0, SJ__R_EDIT);
        break;
    default:
        return (key == SJ_KEY_SPACE || (key >= SJ_KEY_A && key <= SJ_KEY_9) ||
                (key >= SJ_KEY_MINUS && key <= SJ_KEY_SLASH)) &&
               !(mods & (SJ_MOD_CTRL | SJ_MOD_ALT | SJ_MOD_CMD));
    }
    sj__edit_wake(c);
    return 1;
}

static int sj__edit_hit(sj_ctx *c, const sj__ebuf *b, int x)
{
    int pos = 0, k = 0, fp = sj__fpx(c, sj__style_of(c, c->ed.node));
    x -= sj__field_inner(c, c->ed.node).x - c->ed.scroll;
    while (k < b->len) {
        int at = k, cp = sj__utf8_next(b->s, b->len, &k);
        int adv = sj__secret(c, c->ed.node) ? sj__text_width(c, fp, "n", 1) : sj__advance(c, fp, cp);
        if (x < pos + adv / 2) return at;
        pos += adv;
    }
    return b->len;
}

/* Click places the caret, double-click selects a word, triple-click all. */
static void sj__edit_press(sj_ctx *c, unsigned i, int extend)
{
    sj__edit *e = &c->ed;
    sj__ebuf b;
    int p, a, z, k;
    if (e->node != i) return;
    sj__edit_load(c, &b);
    p = sj__edit_hit(c, &b, c->mx);
    if (c->clicks >= 3 || (c->clicks == 2 && sj__secret(c, i))) {   /* no word edges in a password */
        e->anchor = 0;
        sj__edit_move(c, b.len, 1);
    } else if (c->clicks == 2 && b.len) {
        a = z = p < b.len ? p : sj__u8_prev(b.s, p);
        k = sj__wclass(b.s, b.len, a);
        while (a > 0 && sj__wclass(b.s, b.len, sj__u8_prev(b.s, a)) == k) a = sj__u8_prev(b.s, a);
        while (z < b.len && sj__wclass(b.s, b.len, z) == k) z = sj__u8_next(b.s, b.len, z);
        e->anchor = (uint16_t)a;
        sj__edit_move(c, z, 1);
    } else {
        sj__edit_move(c, p, extend);
    }
    sj__edit_wake(c);
}

static void sj__edit_drag(sj_ctx *c, unsigned i)
{
    sj__ebuf b;
    if (c->ed.node != i || c->clicks != 1) return;
    sj__edit_load(c, &b);
    sj__edit_move(c, sj__edit_hit(c, &b, c->mx), 1);
    sj__edit_wake(c);
}

/* Middle click: the X11 PRIMARY selection is pasted where it lands. */
static void sj__edit_middle(sj_ctx *c, unsigned i)
{
    sj__ebuf b;
    if (c->ed.node != i) return;
    sj__edit_load(c, &b);
    sj__edit_move(c, sj__edit_hit(c, &b, c->mx), 0);
    sj__edit_wake(c);
    sj__clip_request(c, SJ_CLIP_PRIMARY);
}

static void sj__edit_draw(sj_ctx *c, unsigned i, sj_rect in, uint32_t fg)
{
    sj__edit *e = &c->ed;
    const sj__style *s = sj__style_of(c, i);
    sj_rect r = sj__node_rect(c, i), k;
    sj__ebuf b;
    int x0 = in.x - e->scroll, fp = sj__fpx(c, s), a, z;
    sj__edit_load(c, &b);
    a = SJ__MIN(e->anchor, e->cursor);
    z = SJ__MAX(e->anchor, e->cursor);
    if (a != z) {
        k.x = sj__c16(x0 + sj__field_w(c, i, fp, b.s, a));
        k.w = sj__c16(x0 + sj__field_w(c, i, fp, b.s, z) - k.x);
        k.h = sj__c16(sj__line_height(c, fp));
        k.y = sj__c16(r.y + (r.h - k.h) / 2);
        sj__dl_rect(c, sj__intersect(k, in), sj__mix(s->bg, s->accent, 72));
    }
    if (e->pre_len) {                     /* before | composition, underlined | after */
        int cx = x0 + sj__field_w(c, i, fp, b.s, e->cursor), pw = sj__text_width(c, fp, e->pre, e->pre_len);
        sj_rect u;
        if (e->cursor) sj__field_draw_text(c, i, in, fp, x0, fg, b.s, e->cursor);
        sj__draw_line(c, in, fp, cx, fg, e->pre, e->pre_len);
        if (b.len > e->cursor) sj__field_draw_text(c, i, in, fp, cx + pw, fg, b.s + e->cursor, b.len - e->cursor);
        k = sj__edit_caret(c, &b);
        u.x = sj__c16(cx); u.w = sj__c16(pw); u.h = k.w;
        u.y = sj__c16(k.y + k.h - k.w);
        sj__dl_rect(c, sj__intersect(u, in), fg);
        k.x = sj__c16(k.x + sj__text_width(c, fp, e->pre, e->pre_caret));
        if (c->win_active) sj__dl_rect(c, k, fg);
        return;
    }
    if (b.len) sj__field_draw_text(c, i, in, fp, x0, fg, b.s, b.len);
    if (a == z && e->caret_on && c->win_active) sj__dl_rect(c, sj__edit_caret(c, &b), fg);
}

/* ---- per frame --------------------------------------------------------------- */

/* After layout, before painting: scroll, PRIMARY, blink, IME spot, cursor shape.
   Returns ms until the next blink, or -1. */
static int32_t sj__edit_frame(sj_ctx *c)
{
    sj__edit *e = &c->ed;
    sj__ebuf b;
    int32_t t = -1;
#ifndef SJ_NO_BACKEND
    if (c->mode == SJ__MODE_WINDOW && c->open) {
        uint16_t p = c->active != SJ__NONE && !c->key_press ? c->active : c->hot;
        int want = p != SJ__NONE && c->desc[p].kind == SJ_K_TEXTFIELD && !sj__disabled(c, p);
        if (want != c->cursor) {
            c->cursor = (uint8_t)want;
            sj_plat_set_cursor(c, want ? SJ_CURSOR_TEXT : SJ_CURSOR_ARROW);
        }
    }
#endif
    if (e->node == SJ__NONE) return -1;
    sj__edit_load(c, &b);
    sj__edit_rescroll(c, &b);
    if (e->primary && c->active != e->node) {
        e->primary = 0;
        if (e->anchor != e->cursor && !sj__secret(c, e->node))
            sj__clip_set(c, SJ_CLIP_PRIMARY, b.s + SJ__MIN(e->anchor, e->cursor),
                         SJ__MAX(e->anchor, e->cursor) - SJ__MIN(e->anchor, e->cursor));
    }
#if SJ_BLINK_MS
    if (e->blink_next && c->win_active) {
        uint32_t now = sj__now(c);
        t = (int32_t)(e->blink_next - now);
        if (t <= 0) {
            int stop = (int32_t)(now - e->blink_stop) >= 0;
            if (!stop || !e->caret_on) sj__damage(c, sj__edit_caret(c, &b));
            e->caret_on = (uint8_t)(stop || !e->caret_on);
            e->blink_next = stop ? 0 : sj__deadline(now + SJ_BLINK_MS);
            t = stop ? -1 : SJ_BLINK_MS;
        }
    }
#endif
    {
        sj_rect k = sj__edit_caret(c, &b);
        if (!e->ime_on || k.x != e->ime_rect.x || k.y != e->ime_rect.y || k.h != e->ime_rect.h)
            sj__ime(c, 1, k);
    }
    return t;
}

/* ---- from the backend ------------------------------------------------------------ */

static void sj__edit_insert(sj_ctx *c, const char *s, int len, int how)
{
    sj__ebuf b;
    sj__flush_move(c);
    if (!s || c->ed.node == SJ__NONE || c->ed.node != c->focus) return;
    if (len < 0) len = (int)strlen(s);
    sj__edit_load(c, &b);
    sj__edit_replace(c, SJ__MIN(c->ed.anchor, c->ed.cursor), SJ__MAX(c->ed.anchor, c->ed.cursor),
                     s, len, how);
    sj__edit_wake(c);
}

void sj_push_text(sj_ctx *c, const char *utf8, int len)
{
    if (c) sj__edit_insert(c, utf8, len, SJ__R_TYPE);
}

void sj_push_preedit(sj_ctx *c, const char *utf8, int len, int caret)
{
    sj__edit *e;
    if (!c) return;
    e = &c->ed;
    if (!utf8 || len <= 0 || e->node == SJ__NONE) len = 0;
    if (!len && !e->pre_len) return;
    e->pre = utf8;
    e->pre_len = (uint16_t)SJ__MIN(len, 0xFFFF);
    e->pre_caret = (uint16_t)(len ? sj__u8_fix(utf8, len, SJ__MAX(0, SJ__MIN(caret, len))) : 0);
    if (e->node != SJ__NONE) sj__mark(c, e->node, SJ__D_PAINT);
}

void sj_push_paste(sj_ctx *c, const char *utf8, int len)
{
    if (!c || c->ed.paste_node != c->ed.node) return;
    c->ed.paste_node = SJ__NONE;
    sj__edit_insert(c, utf8, len, SJ__R_EDIT);
}

#else  /* SJ_NO_TEXTFIELD: what the core calls, doing nothing */

static void sj__edit_focus(sj_ctx *c, uint16_t from, uint16_t to, int keyboard)
{
    (void)c; (void)from; (void)to; (void)keyboard;
}
static void sj__edit_middle(sj_ctx *c, unsigned i) { (void)c; (void)i; }
static void sj__edit_wake(sj_ctx *c) { (void)c; }
static int32_t sj__edit_frame(sj_ctx *c) { (void)c; return -1; }
void sj_push_text(sj_ctx *c, const char *utf8, int len) { (void)c; (void)utf8; (void)len; }
void sj_push_paste(sj_ctx *c, const char *utf8, int len) { (void)c; (void)utf8; (void)len; }
void sj_push_preedit(sj_ctx *c, const char *utf8, int len, int caret)
{
    (void)c; (void)utf8; (void)len; (void)caret;
}

#endif
/* ---- src/parse.c ---- */
/* Layouts are compiled to C by tools/sj2c and loaded with sj_load_static;
   a runtime parser is not part of shoji.h. */

int sj_load(sj_ctx *c, const char *path)
{
    if (!c) return 0;
    sj__error(c, "%s: compile it with sj2c and use sj_load_static", path, 0);
    return 0;
}
#endif
