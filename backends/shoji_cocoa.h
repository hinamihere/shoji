/* shoji_cocoa.h - macOS backend for shoji - MIT-0
 *
 * In one C file:
 *     #define SHOJI_IMPLEMENTATION
 *     #define SHOJI_COCOA_IMPLEMENTATION
 *     #include "shoji.h"
 *     #include "shoji_cocoa.h"
 *
 * Plain C through the Objective-C runtime: no Objective-C compiler needed.
 * Link with -framework Cocoa -framework CoreText.
 *
 * Text uses the system UI font through shoji_tt.h, and CoreText picks a
 * fallback font for characters it lacks. Fonts added with sj_tt_add before
 * the window opens replace it. SJ_NO_TRUETYPE keeps the built-in bitmap font
 * and drops CoreText.
 *
 * Text input goes through NSTextInputClient, so input methods compose inline.
 * Cmd is the shortcut key; Option moves by words.
 */
#ifndef SHOJI_COCOA_H
#define SHOJI_COCOA_H
#ifndef SJ_BACKEND_API
#define SJ_BACKEND_API
#endif
#include "shoji.h"
#endif

#if defined(SHOJI_COCOA_IMPLEMENTATION) && !defined(SHOJI_COCOA__IMPLEMENTED)
#define SHOJI_COCOA__IMPLEMENTED

#include <objc/runtime.h>
#include <objc/message.h>
#include <CoreGraphics/CoreGraphics.h>
#include <time.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef SJ_NO_TRUETYPE
#define SHOJI_TT_IMPLEMENTATION
#include "shoji_tt.h"
#include <CoreText/CoreText.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#endif

/* ---- messaging ---------------------------------------------------------------- */

/* objc_msgSend is cast to the exact type of each call. On x86_64 a method that
   returns a struct over 16 bytes (CGRect) needs objc_msgSend_stret. */
#if defined(__x86_64__)
#define SJ__STRET objc_msgSend_stret
#define SJ__BOOL_ENC "c"
#else
#define SJ__STRET objc_msgSend
#define SJ__BOOL_ENC "B"
#endif
#define SJ__RECT_ENC  "{CGRect={CGPoint=dd}{CGSize=dd}}"
#define SJ__RANGE_ENC "{_NSRange=QQ}"
#define SJ__MSG(T) ((T)objc_msgSend)

typedef struct sj__nsrange { unsigned long location, length; } sj__nsrange;
#define SJ__NOT_FOUND ((unsigned long)0x7FFFFFFFFFFFFFFFul)

static SEL sj__s(const char *name) { return sel_registerName(name); }
static id  sj__cls(const char *name) { return (id)objc_getClass(name); }
static id  sj__o(id o, const char *m) { return SJ__MSG(id (*)(id, SEL))(o, sj__s(m)); }
static void sj__v(id o, const char *m) { SJ__MSG(void (*)(id, SEL))(o, sj__s(m)); }
static void sj__vo(id o, const char *m, id a) { SJ__MSG(void (*)(id, SEL, id))(o, sj__s(m), a); }
static void sj__vb(id o, const char *m, BOOL b) { SJ__MSG(void (*)(id, SEL, BOOL))(o, sj__s(m), b); }
static void sj__vl(id o, const char *m, long v) { SJ__MSG(void (*)(id, SEL, long))(o, sj__s(m), v); }
static void sj__vsz(id o, const char *m, CGSize v) { SJ__MSG(void (*)(id, SEL, CGSize))(o, sj__s(m), v); }
static unsigned long sj__ul(id o, const char *m) { return SJ__MSG(unsigned long (*)(id, SEL))(o, sj__s(m)); }
static BOOL sj__b(id o, const char *m) { return SJ__MSG(BOOL (*)(id, SEL))(o, sj__s(m)); }
static double sj__d(id o, const char *m) { return SJ__MSG(double (*)(id, SEL))(o, sj__s(m)); }
static CGRect sj__r(id o, const char *m) { return ((CGRect (*)(id, SEL))SJ__STRET)(o, sj__s(m)); }

static id sj__str(const char *utf8, long len)          /* autoreleased NSString */
{
    id s = SJ__MSG(id (*)(id, SEL, const void *, unsigned long, unsigned long))(
        sj__o(sj__cls("NSString"), "alloc"), sj__s("initWithBytes:length:encoding:"),
        utf8, (unsigned long)len, 4ul /* NSUTF8StringEncoding */);
    return s ? sj__o(s, "autorelease") : s;
}

static const char *sj__utf8(id s) { return s ? SJ__MSG(const char *(*)(id, SEL))(s, sj__s("UTF8String")) : NULL; }

/* ---- state ---------------------------------------------------------------------- */

#define SJ__WAKE_SUBTYPE 0x534A               /* "SJ" */

static struct {
    sj_ctx   *ui;
    id        app, win, view;
    uint32_t *fb;
    size_t    cap;                    /* pixels */
    int       pw, ph;                 /* framebuffer, px */
    double    scale;
    int       mods, cursor;
    int       waiting;                /* inside sj_plat_wait: sj_frame may run */
    int       pending;                /* rects asked for, drawRect: not run yet */
    int       wake;                   /* atomic */
    int       text_on, cmd_flag;
    sj_rect   caret;                  /* px */
    char     *marked;                 /* composition, UTF-8 */
    int       marked_len, marked_cap;
    unsigned long marked_u16, marked_sel;
    char     *paste;                  /* clipboard text waiting for sj_plat_wait */
    int       paste_len, has_paste;
    double    acc_x, acc_y;           /* trackpad scroll not yet pushed, wheel units */
    CGColorSpaceRef cs;
} sj__k;

/* ---- framebuffer -------------------------------------------------------------------- */

/* Sizes the framebuffer for the view and tells the core; may render at once. */
static void sj__k_resize(int frame_now)
{
    CGRect b;
    double s;
    int pw, ph;
    sj_surface surf;
    if (!sj__k.ui || !sj__k.view) return;
    b = sj__r(sj__k.view, "bounds");
    s = sj__d(sj__k.win, "backingScaleFactor");
    if (s <= 0) s = 1;
    pw = (int)(b.size.width * s + 0.5);
    ph = (int)(b.size.height * s + 0.5);
    if (pw < 1) pw = 1;
    if (ph < 1) ph = 1;
    if (pw == sj__k.pw && ph == sj__k.ph && s == sj__k.scale) return;
    if ((size_t)pw * (size_t)ph > sj__k.cap) {
        size_t cap = (size_t)pw * (size_t)ph * 5 / 4;    /* room to grow while resizing */
        uint32_t *p = (uint32_t *)realloc(sj__k.fb, cap * 4);
        if (!p) return;
        sj__k.fb = p;
        sj__k.cap = cap;
    }
    sj__k.pw = pw;
    sj__k.ph = ph;
    sj__k.scale = s;
    surf.pixels = sj__k.fb;
    surf.stride = pw * 4;
    surf.x0 = surf.y0 = 0;
    surf.w = (int16_t)pw;
    surf.h = (int16_t)ph;
    sj_push_resize(sj__k.ui, (int16_t)pw, (int16_t)ph, (uint16_t)(s * 256 + 0.5), &surf);
    if (frame_now && sj__k.waiting) sj_frame(sj__k.ui);  /* live resize: AppKit holds the loop */
}

/* ---- view methods ---------------------------------------------------------------------- */

static BOOL sj__k_yes(id self, SEL cmd) { (void)self; (void)cmd; return YES; }
static BOOL sj__k_yes1(id self, SEL cmd, id a) { (void)self; (void)cmd; (void)a; return YES; }

/* Core Graphics copies the pixels through this. Handing it the memory itself
   lets it map the pages copy-on-write, and the next render then faults on
   every page it writes. */
static size_t sj__k_bytes(void *info, void *buf, off_t pos, size_t n)
{
    memcpy(buf, (const unsigned char *)info + pos, n);
    return n;
}

/* Blits the framebuffer under the dirty rect; the view is flipped, the image is not. */
static void sj__k_draw(id self, SEL cmd, CGRect dirty)
{
    id gc = sj__o(sj__cls("NSGraphicsContext"), "currentContext");
    CGContextRef ctx = gc ? SJ__MSG(CGContextRef (*)(id, SEL))(gc, sj__s("CGContext")) : NULL;
    double s = sj__k.scale;
    int x0, y0, x1, y1;
    CGDataProviderRef prov;
    CGImageRef img;
    (void)self; (void)cmd;
    sj__k.pending = 0;
    if (!ctx || !sj__k.fb) return;
    x0 = (int)(dirty.origin.x * s);
    y0 = (int)(dirty.origin.y * s);
    x1 = (int)((dirty.origin.x + dirty.size.width) * s + 0.999);
    y1 = (int)((dirty.origin.y + dirty.size.height) * s + 0.999);
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > sj__k.pw) x1 = sj__k.pw;
    if (y1 > sj__k.ph) y1 = sj__k.ph;
    if (x1 <= x0 || y1 <= y0) return;
    {
        static const CGDataProviderDirectCallbacks cb = { 0, NULL, NULL, sj__k_bytes, NULL };
        prov = CGDataProviderCreateDirect(sj__k.fb + (size_t)y0 * (size_t)sj__k.pw + (size_t)x0,
                                          (off_t)(((size_t)(y1 - y0 - 1) * (size_t)sj__k.pw + (size_t)(x1 - x0)) * 4), &cb);
    }
    img = CGImageCreate((size_t)(x1 - x0), (size_t)(y1 - y0), 8, 32, (size_t)sj__k.pw * 4, sj__k.cs,
                        kCGBitmapByteOrder32Little | (CGBitmapInfo)kCGImageAlphaNoneSkipFirst,
                        prov, NULL, false, kCGRenderingIntentDefault);
    if (img) {
        CGContextSaveGState(ctx);
        CGContextSetInterpolationQuality(ctx, kCGInterpolationNone);
        CGContextSetBlendMode(ctx, kCGBlendModeCopy);
        CGContextTranslateCTM(ctx, x0 / s, y1 / s);
        CGContextScaleCTM(ctx, 1, -1);
        CGContextDrawImage(ctx, CGRectMake(0, 0, (x1 - x0) / s, (y1 - y0) / s), img);
        CGContextRestoreGState(ctx);
        CGImageRelease(img);
    }
    CGDataProviderRelease(prov);
}

static void sj__k_set_frame_size(id self, SEL cmd, CGSize size)
{
    struct objc_super sup;
    sup.receiver = self;
    sup.super_class = (Class)objc_getClass("NSView");
    ((void (*)(struct objc_super *, SEL, CGSize))objc_msgSendSuper)(&sup, cmd, size);
    sj__k_resize(1);
}

static void sj__k_backing(id self, SEL cmd)
{
    (void)self; (void)cmd;
    if (sj__k.win && sj__k.cs) CGColorSpaceRelease(sj__k.cs);
    if (sj__k.win) sj__k.cs = CGColorSpaceRetain(SJ__MSG(CGColorSpaceRef (*)(id, SEL))(
        sj__o(sj__k.win, "colorSpace"), sj__s("CGColorSpace")));
    sj__k_resize(1);
}

static int sj__k_mods(unsigned long f)
{
    int m = 0;
    if (f & (1ul << 17)) m |= SJ_MOD_SHIFT;
    if (f & (1ul << 18)) m |= SJ_MOD_CTRL;
    if (f & (1ul << 19)) m |= SJ_MOD_ALT | SJ_MOD_WORD;
    if (f & (1ul << 20)) m |= SJ_MOD_CMD | SJ_MOD_SHORTCUT;
    return m;
}

/* Physical px of the event in the (flipped) view. */
static void sj__k_where(id e, int16_t *x, int16_t *y)
{
    CGPoint p = SJ__MSG(CGPoint (*)(id, SEL))(e, sj__s("locationInWindow"));
    p = SJ__MSG(CGPoint (*)(id, SEL, CGPoint, id))(sj__k.view, sj__s("convertPoint:fromView:"), p, nil);
    *x = (int16_t)(p.x * sj__k.scale);
    *y = (int16_t)(p.y * sj__k.scale);
}

static void sj__k_move(id self, SEL cmd, id e)
{
    int16_t x, y;
    (void)self; (void)cmd;
    sj__k_where(e, &x, &y);
    sj_push_mouse_move(sj__k.ui, x, y);
}

static void sj__k_button(id e, int button, int down)
{
    int16_t x, y;
    sj__k_where(e, &x, &y);
    sj__k.mods = sj__k_mods(sj__ul(e, "modifierFlags"));
    sj_push_mouse_button(sj__k.ui, x, y, button, down, sj__k.mods);
}

static void sj__k_ldown(id self, SEL cmd, id e) { (void)self; (void)cmd; sj__k_button(e, SJ_BUTTON_LEFT, 1); }
static void sj__k_lup(id self, SEL cmd, id e)   { (void)self; (void)cmd; sj__k_button(e, SJ_BUTTON_LEFT, 0); }
static void sj__k_rdown(id self, SEL cmd, id e) { (void)self; (void)cmd; sj__k_button(e, SJ_BUTTON_RIGHT, 1); }
static void sj__k_rup(id self, SEL cmd, id e)   { (void)self; (void)cmd; sj__k_button(e, SJ_BUTTON_RIGHT, 0); }
static void sj__k_odown(id self, SEL cmd, id e)
{
    (void)self; (void)cmd;
    if (SJ__MSG(long (*)(id, SEL))(e, sj__s("buttonNumber")) == 2) sj__k_button(e, SJ_BUTTON_MIDDLE, 1);
}
static void sj__k_oup(id self, SEL cmd, id e)
{
    (void)self; (void)cmd;
    if (SJ__MSG(long (*)(id, SEL))(e, sj__s("buttonNumber")) == 2) sj__k_button(e, SJ_BUTTON_MIDDLE, 0);
}
static void sj__k_exit(id self, SEL cmd, id e) { (void)self; (void)cmd; (void)e; sj_push_mouse_leave(sj__k.ui); }

/* A wheel notch is 120. A trackpad gives points: about 40 of them make a notch. */
static void sj__k_wheel(id self, SEL cmd, id e)
{
    double dx = SJ__MSG(double (*)(id, SEL))(e, sj__s("scrollingDeltaX"));
    double dy = SJ__MSG(double (*)(id, SEL))(e, sj__s("scrollingDeltaY"));
    int ix, iy;
    (void)self; (void)cmd;
    if (sj__b(e, "hasPreciseScrollingDeltas")) { dx *= 3; dy *= 3; }
    else { dx *= 120; dy *= 120; }
    sj__k.acc_x -= dx;                         /* content follows the fingers: up is negative */
    sj__k.acc_y -= dy;
    ix = (int)sj__k.acc_x;
    iy = (int)sj__k.acc_y;
    if (ix > -10 && ix < 10) ix = 0;           /* push in steps big enough to move */
    if (iy > -10 && iy < 10) iy = 0;
    if (!ix && !iy) return;
    sj__k.acc_x -= ix;
    sj__k.acc_y -= iy;
    sj__k_move(self, cmd, e);
    sj_push_wheel(sj__k.ui, ix, iy);
}

/* kVK_* codes, independent of the layout; letters and digits come from the characters. */
static int sj__k_key(id e, int *mods)
{
    static const struct { unsigned short code; uint8_t key; } map[] = {
        { 0x30, SJ_KEY_TAB }, { 0x24, SJ_KEY_ENTER }, { 0x4C, SJ_KEY_ENTER }, { 0x35, SJ_KEY_ESCAPE },
        { 0x33, SJ_KEY_BACKSPACE }, { 0x75, SJ_KEY_DELETE }, { 0x72, SJ_KEY_INSERT },
        { 0x7B, SJ_KEY_LEFT }, { 0x7C, SJ_KEY_RIGHT }, { 0x7E, SJ_KEY_UP }, { 0x7D, SJ_KEY_DOWN },
        { 0x73, SJ_KEY_HOME }, { 0x77, SJ_KEY_END }, { 0x74, SJ_KEY_PAGE_UP }, { 0x79, SJ_KEY_PAGE_DOWN },
        { 0x31, SJ_KEY_SPACE }, { 0x7A, SJ_KEY_F1 }, { 0x78, SJ_KEY_F2 }, { 0x63, SJ_KEY_F3 },
        { 0x76, SJ_KEY_F4 }, { 0x60, SJ_KEY_F5 }, { 0x61, SJ_KEY_F6 }, { 0x62, SJ_KEY_F7 },
        { 0x64, SJ_KEY_F8 }, { 0x65, SJ_KEY_F9 }, { 0x6D, SJ_KEY_F10 }, { 0x67, SJ_KEY_F11 },
        { 0x6F, SJ_KEY_F12 },
    };
    unsigned short code = SJ__MSG(unsigned short (*)(id, SEL))(e, sj__s("keyCode"));
    const char *ch;
    unsigned k;
    int key = 0;
    for (k = 0; k < sizeof map / sizeof map[0]; k++) if (map[k].code == code) { key = map[k].key; break; }
    if (!key && (ch = sj__utf8(sj__o(e, "charactersIgnoringModifiers"))) && ch[0] && !ch[1]) {
        int c = ch[0] | 32;
        static const char punct[] = "-_=+[{]}\\|;:'\"`~,<.>/?";   /* per key from SJ_KEY_MINUS: plain, shifted */
        const char *p = ch[0] ? strchr(punct, ch[0]) : NULL;
        if (c >= 'a' && c <= 'z') key = SJ_KEY_A + (c - 'a');
        else if (ch[0] >= '0' && ch[0] <= '9') key = SJ_KEY_0 + (ch[0] - '0');
        else if (p) key = SJ_KEY_MINUS + (int)(p - punct) / 2;
    }
    /* Cmd+arrows: line start and end, the macOS way */
    if ((*mods & SJ_MOD_CMD) && (key == SJ_KEY_LEFT || key == SJ_KEY_RIGHT || key == SJ_KEY_UP ||
                                 key == SJ_KEY_DOWN)) {
        if (key == SJ_KEY_UP || key == SJ_KEY_DOWN) *mods |= SJ_MOD_CTRL;
        key = key == SJ_KEY_LEFT || key == SJ_KEY_UP ? SJ_KEY_HOME : SJ_KEY_END;
        *mods &= ~(SJ_MOD_CMD | SJ_MOD_SHORTCUT);
    }
    return key;
}

/* Keys go to the input method first while a text field has the focus; what it
   does not turn into text or composition reaches the core as a key. */
static void sj__k_key_down(id self, SEL cmd, id e)
{
    int mods = sj__k_mods(sj__ul(e, "modifierFlags")), key = sj__k_key(e, &mods);
    int state = sj__b(e, "isARepeat") ? 2 : 1;
    (void)cmd;
    sj__k.mods = mods;
    if (sj__k.text_on && !(mods & SJ_MOD_CMD)) {
        int had = sj__k.marked_len > 0;
        BOOL handled;
        sj__k.cmd_flag = 0;
        handled = SJ__MSG(BOOL (*)(id, SEL, id))(sj__o(self, "inputContext"), sj__s("handleEvent:"), e);
        if (!had && (sj__k.cmd_flag || !handled) && key) sj_push_key(sj__k.ui, key, mods, state);
    } else if (key) {
        sj_push_key(sj__k.ui, key, mods, state);
    }
}

static void sj__k_key_up(id self, SEL cmd, id e)
{
    int mods = sj__k_mods(sj__ul(e, "modifierFlags")), key = sj__k_key(e, &mods);
    (void)self; (void)cmd;
    if (key) sj_push_key(sj__k.ui, key, mods, 0);
}

static void sj__k_flags(id self, SEL cmd, id e)
{
    (void)self; (void)cmd;
    sj__k.mods = sj__k_mods(sj__ul(e, "modifierFlags"));
}

static void sj__k_cursor_update(id self, SEL cmd, id e)
{
    (void)self; (void)cmd; (void)e;
    sj__v(sj__o(sj__cls("NSCursor"), sj__k.cursor == SJ_CURSOR_TEXT ? "IBeamCursor" : "arrowCursor"), "set");
}

static BOOL sj__k_should_close(id self, SEL cmd, id w)
{
    (void)self; (void)cmd; (void)w;
    sj_push_close(sj__k.ui);
    return NO;
}

static void sj__k_key_win(id self, SEL cmd, id n) { (void)self; (void)cmd; (void)n; sj_push_focus(sj__k.ui, 1); }
static void sj__k_resign_win(id self, SEL cmd, id n) { (void)self; (void)cmd; (void)n; sj_push_focus(sj__k.ui, 0); }

/* ---- NSTextInputClient ------------------------------------------------------------- */

static id sj__k_plain(id s)                   /* NSString from NSString or NSAttributedString */
{
    return SJ__MSG(BOOL (*)(id, SEL, id))(s, sj__s("isKindOfClass:"), sj__cls("NSAttributedString"))
         ? sj__o(s, "string") : s;
}

static void sj__k_end_marked(void)
{
    if (!sj__k.marked_len) return;
    sj__k.marked_len = 0;
    sj__k.marked_u16 = 0;
    sj_push_preedit(sj__k.ui, NULL, 0, 0);
}

static void sj__k_insert(id self, SEL cmd, id s, sj__nsrange repl)
{
    const char *u = sj__utf8(sj__k_plain(s));
    (void)self; (void)cmd; (void)repl;
    sj__k_end_marked();
    if (u && *u) sj_push_text(sj__k.ui, u, (int)strlen(u));
}

static void sj__k_set_marked(id self, SEL cmd, id s, sj__nsrange sel, sj__nsrange repl)
{
    id str = sj__k_plain(s);
    const char *u = sj__utf8(str), *head;
    int n = u ? (int)strlen(u) : 0;
    unsigned long len16 = sj__ul(str, "length");
    (void)self; (void)cmd; (void)repl;
    if (!n) { sj__k_end_marked(); return; }
    if (n + 1 > sj__k.marked_cap) {
        char *p = (char *)realloc(sj__k.marked, (size_t)n + 64);
        if (!p) return;
        sj__k.marked = p;
        sj__k.marked_cap = n + 64;
    }
    memcpy(sj__k.marked, u, (size_t)n + 1);
    sj__k.marked_len = n;
    sj__k.marked_u16 = len16;
    sj__k.marked_sel = sel.location > len16 ? len16 : sel.location;
    head = sj__utf8(SJ__MSG(id (*)(id, SEL, unsigned long))(str, sj__s("substringToIndex:"), sj__k.marked_sel));
    sj_push_preedit(sj__k.ui, sj__k.marked, n, head ? (int)strlen(head) : n);
}

static void sj__k_unmark(id self, SEL cmd)
{
    (void)self; (void)cmd;
    if (!sj__k.marked_len) return;
    sj_push_preedit(sj__k.ui, NULL, 0, 0);
    sj_push_text(sj__k.ui, sj__k.marked, sj__k.marked_len);
    sj__k.marked_len = 0;
    sj__k.marked_u16 = 0;
}

static BOOL sj__k_has_marked(id self, SEL cmd) { (void)self; (void)cmd; return sj__k.marked_len > 0; }

static sj__nsrange sj__k_marked_range(id self, SEL cmd)
{
    sj__nsrange r;
    (void)self; (void)cmd;
    r.location = sj__k.marked_len ? 0 : SJ__NOT_FOUND;
    r.length = sj__k.marked_len ? sj__k.marked_u16 : 0;
    return r;
}

static sj__nsrange sj__k_selected_range(id self, SEL cmd)
{
    sj__nsrange r;
    (void)self; (void)cmd;
    r.location = sj__k.marked_len ? sj__k.marked_sel : 0;
    r.length = 0;
    return r;
}

static id sj__k_valid_attrs(id self, SEL cmd) { (void)self; (void)cmd; return sj__o(sj__cls("NSArray"), "array"); }

static id sj__k_attr_sub(id self, SEL cmd, sj__nsrange r, sj__nsrange *actual)
{
    (void)self; (void)cmd; (void)r; (void)actual;
    return nil;
}

static unsigned long sj__k_char_index(id self, SEL cmd, CGPoint p)
{
    (void)self; (void)cmd; (void)p;
    return SJ__NOT_FOUND;
}

/* The caret in screen points: the candidate window opens below it. */
static CGRect sj__k_first_rect(id self, SEL cmd, sj__nsrange r, sj__nsrange *actual)
{
    CGRect k;
    (void)cmd; (void)r;
    if (actual) { actual->location = r.location; actual->length = 0; }
    k.origin.x = sj__k.caret.x / sj__k.scale;
    k.origin.y = sj__k.caret.y / sj__k.scale;
    k.size.width = sj__k.caret.w / sj__k.scale;
    k.size.height = sj__k.caret.h / sj__k.scale;
    k = ((CGRect (*)(id, SEL, CGRect, id))SJ__STRET)(self, sj__s("convertRect:toView:"), k, nil);
    return ((CGRect (*)(id, SEL, CGRect))SJ__STRET)(sj__k.win, sj__s("convertRectToScreen:"), k);
}

static void sj__k_do_command(id self, SEL cmd, SEL what) { (void)self; (void)cmd; (void)what; sj__k.cmd_flag = 1; }

/* ---- classes ------------------------------------------------------------------------- */

static Class sj__k_view_class(void)
{
    Class c = objc_getClass("SJView");
    Protocol *tic;
    if (c) return c;
    c = objc_allocateClassPair(objc_getClass("NSView"), "SJView", 0);
#define SJ__ADD(sel, fn, enc) class_addMethod(c, sj__s(sel), (IMP)(fn), enc)
    SJ__ADD("isFlipped", sj__k_yes, SJ__BOOL_ENC "@:");
    SJ__ADD("isOpaque", sj__k_yes, SJ__BOOL_ENC "@:");
    SJ__ADD("acceptsFirstResponder", sj__k_yes, SJ__BOOL_ENC "@:");
    SJ__ADD("acceptsFirstMouse:", sj__k_yes1, SJ__BOOL_ENC "@:@");
    SJ__ADD("drawRect:", sj__k_draw, "v@:" SJ__RECT_ENC);
    SJ__ADD("setFrameSize:", sj__k_set_frame_size, "v@:{CGSize=dd}");
    SJ__ADD("viewDidChangeBackingProperties", sj__k_backing, "v@:");
    SJ__ADD("mouseMoved:", sj__k_move, "v@:@");
    SJ__ADD("mouseDragged:", sj__k_move, "v@:@");
    SJ__ADD("rightMouseDragged:", sj__k_move, "v@:@");
    SJ__ADD("otherMouseDragged:", sj__k_move, "v@:@");
    SJ__ADD("mouseDown:", sj__k_ldown, "v@:@");
    SJ__ADD("mouseUp:", sj__k_lup, "v@:@");
    SJ__ADD("rightMouseDown:", sj__k_rdown, "v@:@");
    SJ__ADD("rightMouseUp:", sj__k_rup, "v@:@");
    SJ__ADD("otherMouseDown:", sj__k_odown, "v@:@");
    SJ__ADD("otherMouseUp:", sj__k_oup, "v@:@");
    SJ__ADD("mouseExited:", sj__k_exit, "v@:@");
    SJ__ADD("scrollWheel:", sj__k_wheel, "v@:@");
    SJ__ADD("keyDown:", sj__k_key_down, "v@:@");
    SJ__ADD("keyUp:", sj__k_key_up, "v@:@");
    SJ__ADD("flagsChanged:", sj__k_flags, "v@:@");
    SJ__ADD("cursorUpdate:", sj__k_cursor_update, "v@:@");
    SJ__ADD("windowShouldClose:", sj__k_should_close, SJ__BOOL_ENC "@:@");
    SJ__ADD("windowDidBecomeKey:", sj__k_key_win, "v@:@");
    SJ__ADD("windowDidResignKey:", sj__k_resign_win, "v@:@");
    SJ__ADD("insertText:replacementRange:", sj__k_insert, "v@:@" SJ__RANGE_ENC);
    SJ__ADD("setMarkedText:selectedRange:replacementRange:", sj__k_set_marked, "v@:@" SJ__RANGE_ENC SJ__RANGE_ENC);
    SJ__ADD("unmarkText", sj__k_unmark, "v@:");
    SJ__ADD("hasMarkedText", sj__k_has_marked, SJ__BOOL_ENC "@:");
    SJ__ADD("markedRange", sj__k_marked_range, SJ__RANGE_ENC "@:");
    SJ__ADD("selectedRange", sj__k_selected_range, SJ__RANGE_ENC "@:");
    SJ__ADD("validAttributesForMarkedText", sj__k_valid_attrs, "@@:");
    SJ__ADD("attributedSubstringForProposedRange:actualRange:", sj__k_attr_sub, "@@:" SJ__RANGE_ENC "^" SJ__RANGE_ENC);
    SJ__ADD("characterIndexForPoint:", sj__k_char_index, "Q@:{CGPoint=dd}");
    SJ__ADD("firstRectForCharacterRange:actualRange:", sj__k_first_rect, SJ__RECT_ENC "@:" SJ__RANGE_ENC "^" SJ__RANGE_ENC);
    SJ__ADD("doCommandBySelector:", sj__k_do_command, "v@::");
#undef SJ__ADD
    /* without the protocol the view gets no input context, and input methods stay silent */
    if ((tic = objc_getProtocol("NSTextInputClient"))) class_addProtocol(c, tic);
    objc_registerClassPair(c);
    return c;
}

/* ---- fonts --------------------------------------------------------------------------- */

#ifndef SJ_NO_TRUETYPE
static struct { char *file; void *p; long size; int added; } sj__k_files[SJ_TT_FONTS];

/* Maps the file once: the pages are shared with every other program using the font. */
static int sj__k_map(const char *file)
{
    struct stat st;
    void *p;
    int fd, k;
    for (k = 0; k < SJ_TT_FONTS && sj__k_files[k].file; k++)
        if (!strcmp(sj__k_files[k].file, file)) return k;
    if (k == SJ_TT_FONTS || (fd = open(file, O_RDONLY | O_CLOEXEC)) < 0) return -1;
    p = fstat(fd, &st) || st.st_size <= 0 ? MAP_FAILED
      : mmap(NULL, (size_t)st.st_size, PROT_READ, MAP_PRIVATE, fd, 0);
    close(fd);
    if (p == MAP_FAILED) return -1;
    sj__k_files[k].file = strdup(file);
    sj__k_files[k].p = p;
    sj__k_files[k].size = (long)st.st_size;
    return k;
}

/* The face in a collection whose PostScript name (name id 6) is ps, else the
   first that has cp. */
static int sj__k_face(const unsigned char *data, const char *ps, int cp)
{
    int n = stbtt_GetNumberOfFonts(data), i;
    for (i = 0; i < n; i++) {
        stbtt_fontinfo f;
        const char *name;
        int len, j, wide = 1;
        if (!stbtt_InitFont(&f, data, stbtt_GetFontOffsetForIndex(data, i))) continue;
        name = stbtt_GetFontNameString(&f, &len, 3, 1, 0x409, 6);            /* UTF-16BE */
        if (!name) { name = stbtt_GetFontNameString(&f, &len, 1, 0, 0, 6); wide = 0; }  /* Mac Roman */
        if (!name || len != (int)strlen(ps) << wide) continue;
        for (j = 0; j < (int)strlen(ps); j++)
            if ((wide && name[2 * j]) || name[(2 * j + 1) * wide + j * !wide] != ps[j]) break;
        if (j == (int)strlen(ps)) return i;
    }
    for (i = 0; i < n; i++) {
        stbtt_fontinfo f;
        if (stbtt_InitFont(&f, data, stbtt_GetFontOffsetForIndex(data, i)) && (!cp || stbtt_FindGlyphIndex(&f, cp)))
            return i;
    }
    return -1;
}

static int sj__k_font_add(CTFontRef font, int cp)
{
    CFURLRef url = (CFURLRef)CTFontCopyAttribute(font, kCTFontURLAttribute);
    CFStringRef psn = CTFontCopyPostScriptName(font);
    char file[1024], ps[256];
    int ok = 0, k, index;
    if (url && psn && CFURLGetFileSystemRepresentation(url, true, (UInt8 *)file, sizeof file) &&
        CFStringGetCString(psn, ps, sizeof ps, kCFStringEncodingUTF8) && (k = sj__k_map(file)) >= 0 &&
        (index = sj__k_face((const unsigned char *)sj__k_files[k].p, ps, cp)) >= 0 &&
        !(sj__k_files[k].added & (1 << (index & 31))))
        if ((ok = sj_tt_add(sj__k_files[k].p, sj__k_files[k].size, index)))
            sj__k_files[k].added |= 1 << (index & 31);
    if (url) CFRelease(url);
    if (psn) CFRelease(psn);
    return ok;
}

/* The system UI font; with cp, the font CoreText's own layout falls back to for it. */
static int sj__k_font_match(int cp)
{
    CTFontRef base = CTFontCreateUIFontForLanguage(kCTFontUIFontSystem, 13.0, NULL), f;
    CFStringRef str;
    UniChar u[2];
    CFIndex len = 1;
    int ok = 0;
    if (!base) return 0;
    if (!cp) { ok = sj__k_font_add(base, 0); CFRelease(base); return ok; }
    if (cp >= 0x10000) {
        u[0] = (UniChar)(0xD800 + ((cp - 0x10000) >> 10));
        u[1] = (UniChar)(0xDC00 + ((cp - 0x10000) & 0x3FF));
        len = 2;
    } else {
        u[0] = (UniChar)cp;
    }
    str = CFStringCreateWithCharacters(NULL, u, len);
    f = str ? CTFontCreateForString(base, str, CFRangeMake(0, len)) : NULL;
    if (f) { ok = sj__k_font_add(f, cp); CFRelease(f); }
    if (!ok && str) {
        /* some system fonts are in formats shoji_tt cannot read (PingFang):
           ask again as each preferred language, then each CJK one */
        static const char *const cjk[] = { "ja", "zh-Hans", "zh-Hant", "ko" };
        CFArrayRef langs = CFLocaleCopyPreferredLanguages();
        CFIndex k, n = langs ? CFArrayGetCount(langs) : 0;
        for (k = 0; k < n + 4 && !ok; k++) {
            CFStringRef lang = k < n ? (CFStringRef)CFRetain(CFArrayGetValueAtIndex(langs, k))
                             : CFStringCreateWithCString(NULL, cjk[k - n], kCFStringEncodingUTF8);
            f = lang ? CTFontCreateForStringWithLanguage(base, str, CFRangeMake(0, len), lang) : NULL;
            if (f) { ok = sj__k_font_add(f, cp); CFRelease(f); }
            if (lang) CFRelease(lang);
        }
        if (langs) CFRelease(langs);
    }
    if (str) CFRelease(str);
    CFRelease(base);
    return ok;
}
#endif

/* ---- platform functions ---------------------------------------------------------------- */

static void sj__k_menu(const char *title)
{
    id bar = sj__o(sj__o(sj__cls("NSMenu"), "new"), "autorelease");
    id item = sj__o(sj__o(sj__cls("NSMenuItem"), "new"), "autorelease");
    id menu = sj__o(sj__o(sj__cls("NSMenu"), "new"), "autorelease");
    char buf[300];
    id quit;
    snprintf(buf, sizeof buf, "Quit %s", title && *title ? title : "");
    /* performClose: reaches windowShouldClose:, so Cmd-Q and the close button are one path */
    quit = SJ__MSG(id (*)(id, SEL, id, SEL, id))(sj__o(sj__cls("NSMenuItem"), "alloc"),
        sj__s("initWithTitle:action:keyEquivalent:"), sj__str(buf, (long)strlen(buf)),
        sj__s("performClose:"), sj__str("q", 1));
    sj__vo(menu, "addItem:", sj__o(quit, "autorelease"));
    sj__vo(item, "setSubmenu:", menu);
    sj__vo(bar, "addItem:", item);
    sj__vo(sj__k.app, "setMainMenu:", bar);
}

SJ_API int sj_plat_open(sj_ctx *ui, const sj_plat_window *pw)
{
    id pool = sj__o(sj__cls("NSAutoreleasePool"), "new"), area;
    CGRect r;
    unsigned long style = 1 | 2 | 4 | (pw->resizable ? 8 : 0);  /* titled closable miniaturizable resizable */
    sj__k.ui = ui;
    sj__k.cursor = SJ_CURSOR_ARROW;
    sj__k.app = sj__o(sj__cls("NSApplication"), "sharedApplication");
    sj__vl(sj__k.app, "setActivationPolicy:", 0);                 /* regular: Dock icon, menu bar */
    sj__k_menu(pw->title);
    sj__v(sj__k.app, "finishLaunching");                           /* -run is never called */
    /* Cocoa from other threads (sj_wake) needs NSThread to know it is multithreaded */
    SJ__MSG(void (*)(id, SEL, SEL, id, id))(sj__cls("NSThread"), sj__s("detachNewThreadSelector:toTarget:withObject:"),
                                            sj__s("class"), sj__cls("NSObject"), nil);

    r = CGRectMake(0, 0, pw->w, pw->h);
    sj__k.win = SJ__MSG(id (*)(id, SEL, CGRect, unsigned long, unsigned long, BOOL))(
        sj__o(sj__cls("NSWindow"), "alloc"), sj__s("initWithContentRect:styleMask:backing:defer:"),
        r, style, 2ul /* buffered */, NO);
    if (!sj__k.win) { sj__v(pool, "drain"); return 0; }
    sj__vb(sj__k.win, "setReleasedWhenClosed:", NO);
    sj__vsz(sj__k.win, "setContentMinSize:", CGSizeMake(pw->min_w, pw->min_h));
    sj_plat_set_title(ui, pw->title);
    sj__k.view = SJ__MSG(id (*)(id, SEL, CGRect))(sj__o((id)sj__k_view_class(), "alloc"),
                                                  sj__s("initWithFrame:"), r);
    sj__vb(sj__k.view, "setWantsLayer:", YES);
    sj__vl(sj__k.view, "setLayerContentsRedrawPolicy:", 2);       /* redraw on setNeedsDisplay */
    area = SJ__MSG(id (*)(id, SEL, CGRect, unsigned long, id, id))(
        sj__o(sj__cls("NSTrackingArea"), "alloc"), sj__s("initWithRect:options:owner:userInfo:"),
        r, 0x01ul | 0x02ul | 0x04ul | 0x20ul | 0x200ul, sj__k.view, nil);
        /* entered-exited, moved, cursor update, active in key window, in visible rect */
    sj__vo(sj__k.view, "addTrackingArea:", area);
    sj__v(area, "release");
    sj__vo(sj__k.win, "setContentView:", sj__k.view);
    sj__vo(sj__k.win, "setDelegate:", sj__k.view);
    sj__vb(sj__k.win, "setAcceptsMouseMovedEvents:", YES);
    sj__v(sj__k.win, "center");
    sj__k.cs = CGColorSpaceRetain(SJ__MSG(CGColorSpaceRef (*)(id, SEL))(
        sj__o(sj__k.win, "colorSpace"), sj__s("CGColorSpace")));
    if (!sj__k.cs) sj__k.cs = CGColorSpaceCreateDeviceRGB();
#ifndef SJ_NO_TRUETYPE
    if (!sj_tt_count() && sj__k_font_match(0)) sj_tt_finder(sj__k_font_match);
    sj_tt_use(ui);
#endif
    sj__k_resize(0);
    SJ__MSG(void (*)(id, SEL, id))(sj__k.win, sj__s("makeKeyAndOrderFront:"), nil);
    sj__vo(sj__k.win, "makeFirstResponder:", sj__k.view);
    sj__vb(sj__k.app, "activateIgnoringOtherApps:", YES);
    sj__v(pool, "drain");
    return 1;
}

SJ_API void sj_plat_close(sj_ctx *ui)
{
    (void)ui;
    if (sj__k.win) {
        sj__vo(sj__k.win, "setDelegate:", nil);
        sj__v(sj__k.win, "close");
        sj__v(sj__k.view, "release");
        sj__v(sj__k.win, "release");
    }
    if (sj__k.cs) CGColorSpaceRelease(sj__k.cs);
    free(sj__k.fb);
    free(sj__k.marked);
    free(sj__k.paste);
    memset(&sj__k, 0, sizeof sj__k);
}

SJ_API void sj_plat_set_title(sj_ctx *ui, const char *utf8)
{
    (void)ui;
    if (sj__k.win && utf8) sj__vo(sj__k.win, "setTitle:", sj__str(utf8, (long)strlen(utf8)));
}

SJ_API void sj_plat_set_min_size(sj_ctx *ui, int16_t w, int16_t h)
{
    (void)ui;
    if (sj__k.win) sj__vsz(sj__k.win, "setContentMinSize:", CGSizeMake(w, h));
}

SJ_API uint32_t sj_plat_time_ms(sj_ctx *ui)
{
    struct timespec t;
    (void)ui;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint32_t)((uint64_t)t.tv_sec * 1000u + (uint64_t)t.tv_nsec / 1000000u);
}

/* Asks AppKit to draw the rects; drawRect: copies them from the framebuffer. */
SJ_API void sj_plat_present(sj_ctx *ui, const sj_rect *rects, int n)
{
    int k;
    double s = sj__k.scale;
    (void)ui;
    if (!sj__k.view) return;
    if (sj__k.pending) sj__v(sj__k.view, "displayIfNeeded");  /* two frames, no run loop pass between */
    for (k = 0; k < n; k++) {
        double x0 = (int)(rects[k].x / s), y0 = (int)(rects[k].y / s);      /* rounded outward */
        double x1 = (int)((rects[k].x + rects[k].w) / s + 0.999), y1 = (int)((rects[k].y + rects[k].h) / s + 0.999);
        SJ__MSG(void (*)(id, SEL, CGRect))(sj__k.view, sj__s("setNeedsDisplayInRect:"),
                                           CGRectMake(x0, y0, x1 - x0, y1 - y0));
    }
    if (n) sj__k.pending = 1;
}

SJ_API void sj_plat_set_cursor(sj_ctx *ui, int cursor)
{
    (void)ui;
    sj__k.cursor = cursor;
    sj__k_cursor_update(nil, NULL, nil);
}

/* Only the clipboard: macOS has no PRIMARY selection. */
SJ_API void sj_plat_clip_set(sj_ctx *ui, int which, const char *utf8, int len)
{
    id pb;
    (void)ui;
    if (which != SJ_CLIP_CLIPBOARD) return;
    pb = sj__o(sj__cls("NSPasteboard"), "generalPasteboard");
    sj__ul(pb, "clearContents");
    SJ__MSG(BOOL (*)(id, SEL, id, id))(pb, sj__s("setString:forType:"), sj__str(utf8, len),
                                       (id)CFSTR("public.utf8-plain-text"));
}

/* Read now, delivered at the start of the next wait: the core is mid-key here. */
SJ_API void sj_plat_clip_request(sj_ctx *ui, int which)
{
    id s;
    const char *u;
    int n;
    (void)ui;
    if (which != SJ_CLIP_CLIPBOARD) return;
    s = SJ__MSG(id (*)(id, SEL, id))(sj__o(sj__cls("NSPasteboard"), "generalPasteboard"),
                                     sj__s("stringForType:"), (id)CFSTR("public.utf8-plain-text"));
    if (!(u = sj__utf8(s))) return;
    n = (int)strlen(u);
    free(sj__k.paste);
    sj__k.paste = (char *)malloc((size_t)n + 1);
    if (!sj__k.paste) return;
    memcpy(sj__k.paste, u, (size_t)n + 1);
    sj__k.paste_len = n;
    sj__k.has_paste = 1;
}

SJ_API void sj_plat_ime(sj_ctx *ui, int on, sj_rect caret)
{
    id ic;
    (void)ui;
    if (!sj__k.view) return;
    ic = sj__o(sj__k.view, "inputContext");
    if (!on && sj__k.text_on) {
        if (ic) sj__v(ic, "discardMarkedText");
        sj__k.marked_len = 0;
        sj__k.marked_u16 = 0;
    }
    sj__k.text_on = on;
    sj__k.caret = caret;
    if (ic) sj__v(ic, "invalidateCharacterCoordinates");
}

SJ_API void sj_plat_wake(sj_ctx *ui)
{
    id pool, e;
    (void)ui;
    if (__atomic_exchange_n(&sj__k.wake, 1, __ATOMIC_ACQ_REL)) return;
    pool = sj__o(sj__cls("NSAutoreleasePool"), "new");
    e = SJ__MSG(id (*)(id, SEL, unsigned long, CGPoint, unsigned long, double, long, id, short, long, long))(
        sj__cls("NSEvent"),
        sj__s("otherEventWithType:location:modifierFlags:timestamp:windowNumber:context:subtype:data1:data2:"),
        15ul /* application defined */, CGPointMake(0, 0), 0ul, 0.0, 0l, nil, (short)SJ__WAKE_SUBTYPE, 0l, 0l);
    SJ__MSG(void (*)(id, SEL, id, BOOL))(sj__o(sj__cls("NSApplication"), "sharedApplication"),
                                         sj__s("postEvent:atStart:"), e, NO);
    sj__v(pool, "drain");
}

/* Sleeps in the run loop until an event, a wake or the timeout, then handles
   everything queued. AppKit draws the requested rects before it sleeps. */
SJ_API void sj_plat_wait(sj_ctx *ui, int32_t timeout_ms)
{
    id pool = sj__o(sj__cls("NSAutoreleasePool"), "new"), until, e;
    id mode = (id)kCFRunLoopDefaultMode;
    if (sj__k.has_paste) {
        sj__k.has_paste = 0;
        sj_push_paste(ui, sj__k.paste, sj__k.paste_len);
        sj__v(pool, "drain");
        return;
    }
    until = timeout_ms < 0 ? sj__o(sj__cls("NSDate"), "distantFuture")
          : SJ__MSG(id (*)(id, SEL, double))(sj__cls("NSDate"), sj__s("dateWithTimeIntervalSinceNow:"),
                                             timeout_ms / 1000.0);
    sj__k.waiting = 1;
    for (;;) {
        e = SJ__MSG(id (*)(id, SEL, unsigned long long, id, id, BOOL))(sj__k.app,
            sj__s("nextEventMatchingMask:untilDate:inMode:dequeue:"), ~0ull, until, mode, YES);
        if (!e) break;
        if (sj__ul(e, "type") == 15ul &&
            SJ__MSG(short (*)(id, SEL))(e, sj__s("subtype")) == SJ__WAKE_SUBTYPE) {
            __atomic_store_n(&sj__k.wake, 0, __ATOMIC_RELEASE);
            sj_push_wake(ui);
        } else {
            sj__vo(sj__k.app, "sendEvent:", e);
        }
        until = sj__o(sj__cls("NSDate"), "distantPast");           /* drain without blocking */
    }
    sj__k.waiting = 0;
    sj__v(sj__k.app, "updateWindows");
    sj__v(pool, "drain");
}

#endif
