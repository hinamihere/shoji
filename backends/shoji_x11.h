/* shoji_x11.h - X11 backend for shoji - MIT-0
 *
 * In one C file:
 *     #define SHOJI_IMPLEMENTATION
 *     #define SHOJI_X11_IMPLEMENTATION
 *     #include "shoji.h"
 *     #include "shoji_x11.h"
 *
 * Link with -lX11 -lXext -lfontconfig -lm. Under a strict -std=c99, also
 * -D_POSIX_C_SOURCE=200809L.
 *
 * Text uses the system's sans-serif font (fontconfig) through shoji_tt.h, and
 * fontconfig finds a fallback font for characters it lacks. Fonts added with
 * sj_tt_add before the window opens replace it. SJ_NO_TRUETYPE keeps the
 * built-in bitmap font and drops -lfontconfig -lm.
 *
 * Text input goes through XIM (over-the-spot when the input method offers
 * it). If LC_CTYPE is still "C", opening the window sets it from the
 * environment, which XIM needs for UTF-8.
 *
 * SJ_SCALE=1.5 overrides the scale; otherwise it comes from Xft.dpi.
 * SJ_X11_NO_SHM=1 presents with XPutImage instead of MIT-SHM.
 */
#ifndef SHOJI_X11_H
#define SHOJI_X11_H
#ifndef SJ_BACKEND_API
#define SJ_BACKEND_API
#endif
#include "shoji.h"
#endif

#if defined(SHOJI_X11_IMPLEMENTATION) && !defined(SHOJI_X11__IMPLEMENTED)
#define SHOJI_X11__IMPLEMENTED

#if defined(__STRICT_ANSI__) && !defined(_POSIX_C_SOURCE) && !defined(_XOPEN_SOURCE) && \
    !defined(_DEFAULT_SOURCE) && !defined(_GNU_SOURCE) && !defined(_BSD_SOURCE)
#error "shoji_x11.h needs POSIX: compile with -D_POSIX_C_SOURCE=200809L or -std=gnu99"
#endif

#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/XKBlib.h>
#include <X11/keysym.h>
#include <X11/Xatom.h>
#include <X11/cursorfont.h>
#include <X11/extensions/XShm.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <poll.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <time.h>
#include <stdlib.h>
#include <string.h>
#include <locale.h>
#ifndef SJ_NO_TRUETYPE
#define SHOJI_TT_IMPLEMENTATION
#include "shoji_tt.h"
#include <fontconfig/fontconfig.h>
#include <sys/mman.h>
#include <sys/stat.h>
#endif

static struct {
    Display *dpy;
    Window   win;
    GC       gc;
    Visual  *vis;
    int      depth;
    Atom     wm_protocols, wm_delete, net_wm_name, utf8, clipboard, targets, sel_prop;
    XIM      im;
    XIC      ic;
    int      spot;                   /* the input method takes a caret position */
    int      ime_on;                 /* a text field has the focus */
    Cursor   ibeam;
    Time     last_time;              /* of the last input event: selections need one */
    char    *clip[2];                /* what we offer, per SJ_CLIP_* */
    int      clip_n[2], owned[2];
    int      self_paste;             /* 1 + SJ_CLIP_*: a paste we answer ourselves */
    XImage  *img;
    XShmSegmentInfo shm;
    int      use_shm;
    int      w, h, cap_w, cap_h;     /* physical px */
    uint16_t scale;
    int      resizable;
    unsigned char held[32];          /* keycodes down, to tell repeats from presses */
    int      wake_r, wake_w;
    int      pipe_ok;                /* the wake pipe exists; sj_wake may come earlier */
    int      wake_pending;
} sj__x;

static int sj__x_shm_failed;

static int sj__x_on_shm_error(Display *d, XErrorEvent *e)
{
    (void)d; (void)e;
    sj__x_shm_failed = 1;
    return 0;
}

/* SJ_SCALE ("2", "1.5") or Xft.dpi; result in 1/256 steps, a multiple of 64. */
static uint16_t sj__x_scale(Display *d)
{
    const char *s = getenv("SJ_SCALE");
    long v = 0;
    if (s && *s) {
        long ip = 0, fp = 0, div = 1;
        while (*s >= '0' && *s <= '9') ip = ip * 10 + (*s++ - '0');
        if (*s == '.') {
            s++;
            while (*s >= '0' && *s <= '9' && div < 1000) { fp = fp * 10 + (*s++ - '0'); div *= 10; }
        }
        v = ip * 256 + fp * 256 / div;
    } else {
        const char *rm = XResourceManagerString(d);
        const char *p = rm ? strstr(rm, "Xft.dpi:") : NULL;
        if (p) {
            long dpi = 0;
            p += 8;
            while (*p == ' ' || *p == '\t') p++;
            while (*p >= '0' && *p <= '9') dpi = dpi * 10 + (*p++ - '0');
            if (dpi) v = (dpi * 256 + 48) / 96;
        }
    }
    v = (v + 32) & ~63L;
    if (v < 256) v = 256;
    if (v > 1024) v = 1024;
    return (uint16_t)v;
}

static void sj__x_fb_free(void)
{
    if (!sj__x.img) return;
    if (sj__x.use_shm) {
        XShmDetach(sj__x.dpy, &sj__x.shm);
        sj__x.img->data = NULL;          /* XDestroyImage must not free the segment */
        XDestroyImage(sj__x.img);
        shmdt(sj__x.shm.shmaddr);
    } else {
        XDestroyImage(sj__x.img);        /* frees the malloc'd pixels too */
    }
    sj__x.img = NULL;
}

static int sj__x_shm_create(int cw, int ch)
{
    XErrorHandler old;
    XImage *img = XShmCreateImage(sj__x.dpy, sj__x.vis, (unsigned)sj__x.depth, ZPixmap, NULL,
                                  &sj__x.shm, (unsigned)cw, (unsigned)ch);
    void *addr;
    if (!img) return 0;
    sj__x.shm.shmid = shmget(IPC_PRIVATE, (size_t)img->bytes_per_line * (size_t)ch,
                             IPC_CREAT | 0600);
    if (sj__x.shm.shmid < 0) { XDestroyImage(img); return 0; }
    addr = shmat(sj__x.shm.shmid, NULL, 0);
    if (addr == (void *)-1) {
        shmctl(sj__x.shm.shmid, IPC_RMID, NULL);
        XDestroyImage(img);
        return 0;
    }
    sj__x.shm.shmaddr = img->data = (char *)addr;
    sj__x.shm.readOnly = False;

    /* A remote display or a refused segment shows up as an X error here. */
    sj__x_shm_failed = 0;
    old = XSetErrorHandler(sj__x_on_shm_error);
    XShmAttach(sj__x.dpy, &sj__x.shm);
    XSync(sj__x.dpy, False);
    XSetErrorHandler(old);
    shmctl(sj__x.shm.shmid, IPC_RMID, NULL);   /* freed by the kernel once both sides detach */
    if (sj__x_shm_failed) {
        shmdt(addr);
        img->data = NULL;
        XDestroyImage(img);
        return 0;
    }
    sj__x.img = img;
    return 1;
}

/* Capacity is rounded up to 256 px so a live resize does not reallocate on every step. */
static int sj__x_fb_alloc(int w, int h)
{
    int cw, ch;
    if (sj__x.img && w <= sj__x.cap_w && h <= sj__x.cap_h &&
        (long)w * h * 4 >= (long)sj__x.cap_w * sj__x.cap_h)
        return 1;
    cw = (w + 255) & ~255;
    ch = (h + 255) & ~255;
    if (cw < 256) cw = 256;
    if (ch < 256) ch = 256;
    sj__x_fb_free();
    sj__x.use_shm = !getenv("SJ_X11_NO_SHM") && XShmQueryExtension(sj__x.dpy) &&
                    sj__x_shm_create(cw, ch);
    if (!sj__x.use_shm) {
        char *data = (char *)malloc((size_t)cw * 4 * (size_t)ch);
        if (!data) return 0;
        sj__x.img = XCreateImage(sj__x.dpy, sj__x.vis, (unsigned)sj__x.depth, ZPixmap, 0, data,
                                 (unsigned)cw, (unsigned)ch, 32, cw * 4);
        if (!sj__x.img) { free(data); return 0; }
    }
    sj__x.cap_w = cw;
    sj__x.cap_h = ch;
    return 1;
}

static void sj__x_push_resize(sj_ctx *ui)
{
    sj_surface s;
    s.pixels = sj__x.img->data;
    s.stride = sj__x.img->bytes_per_line;
    s.x0 = 0;
    s.y0 = 0;
    s.w = (int16_t)sj__x.w;
    s.h = (int16_t)sj__x.h;
    sj_push_resize(ui, (int16_t)sj__x.w, (int16_t)sj__x.h, sj__x.scale, &s);
}

static int sj__x_phys(int logical)
{
    return (int)(((long)logical * sj__x.scale + 255) / 256);
}

static void sj__x_size_hints(int min_w, int min_h)
{
    XSizeHints *hints = XAllocSizeHints();
    if (!hints) return;
    hints->flags = PMinSize;
    hints->min_width = min_w;
    hints->min_height = min_h;
    if (!sj__x.resizable) {
        hints->flags |= PMaxSize;
        hints->min_width = hints->max_width = sj__x.w;
        hints->min_height = hints->max_height = sj__x.h;
    }
    XSetWMNormalHints(sj__x.dpy, sj__x.win, hints);
    XFree(hints);
}

SJ_API void sj_plat_set_title(sj_ctx *ui, const char *utf8)
{
    (void)ui;
    if (!sj__x.dpy || !utf8) return;
    XStoreName(sj__x.dpy, sj__x.win, utf8);
    XChangeProperty(sj__x.dpy, sj__x.win, sj__x.net_wm_name, sj__x.utf8, 8, PropModeReplace,
                    (const unsigned char *)utf8, (int)strlen(utf8));
}

SJ_API void sj_plat_set_min_size(sj_ctx *ui, int16_t w, int16_t h)
{
    (void)ui;
    if (sj__x.dpy) sj__x_size_hints(sj__x_phys(w), sj__x_phys(h));
}

/* Over-the-spot if the input method can place its window at the caret, else
   root style (its own window). No input method: text comes from keysyms. */
static void sj__x_im_open(long mask)
{
    XIMStyles *styles = NULL;
    XIMStyle style = 0;
    unsigned short k;
    long filter = 0;
    const char *lc = setlocale(LC_CTYPE, NULL);
    if (!lc || !strcmp(lc, "C") || !strcmp(lc, "POSIX")) setlocale(LC_CTYPE, "");
    if (!XSupportsLocale()) return;
    XSetLocaleModifiers("");
    sj__x.im = XOpenIM(sj__x.dpy, NULL, NULL, NULL);
    if (!sj__x.im) return;
    if (!XGetIMValues(sj__x.im, XNQueryInputStyle, &styles, NULL) && styles) {
        for (k = 0; k < styles->count_styles; k++) {
            XIMStyle st = styles->supported_styles[k];
            if (st == (XIMPreeditPosition | XIMStatusNothing)) style = st;
            else if (st == (XIMPreeditNothing | XIMStatusNothing) && !style) style = st;
        }
        XFree(styles);
    }
    if (style & XIMPreeditPosition) {
        XPoint spot;
        XVaNestedList pre;
        spot.x = 0; spot.y = 0;
        pre = XVaCreateNestedList(0, XNSpotLocation, &spot, NULL);
        sj__x.ic = XCreateIC(sj__x.im, XNInputStyle, style, XNClientWindow, sj__x.win,
                             XNFocusWindow, sj__x.win, XNPreeditAttributes, pre, NULL);
        XFree(pre);
        sj__x.spot = sj__x.ic != NULL;
    }
    if (!sj__x.ic)
        sj__x.ic = XCreateIC(sj__x.im, XNInputStyle, XIMPreeditNothing | XIMStatusNothing,
                             XNClientWindow, sj__x.win, XNFocusWindow, sj__x.win, NULL);
    if (!sj__x.ic) {
        XCloseIM(sj__x.im);
        sj__x.im = NULL;
        return;
    }
    XUnsetICFocus(sj__x.ic);                 /* until a text field has the focus */
    if (!XGetICValues(sj__x.ic, XNFilterEvents, &filter, NULL) && (filter & ~mask))
        XSelectInput(sj__x.dpy, sj__x.win, mask | filter);
}

#ifndef SJ_NO_TRUETYPE
static struct { char *file; int index; } sj__x_fonts[SJ_TT_FONTS];

/* Maps the file: the pages are shared with every other program using the font. */
static int sj__x_font_load(const char *file, int index)
{
    struct stat st;
    void *p;
    int fd, k;
    for (k = 0; k < SJ_TT_FONTS && sj__x_fonts[k].file; k++)
        if (!strcmp(sj__x_fonts[k].file, file) && sj__x_fonts[k].index == index) return 0;
    if (k == SJ_TT_FONTS || (fd = open(file, O_RDONLY | O_CLOEXEC)) < 0) return 0;
    p = fstat(fd, &st) || st.st_size <= 0 ? MAP_FAILED
      : mmap(NULL, (size_t)st.st_size, PROT_READ, MAP_PRIVATE, fd, 0);
    close(fd);
    if (p == MAP_FAILED) return 0;
    posix_madvise(p, (size_t)st.st_size, POSIX_MADV_RANDOM);   /* no read-ahead: a few glyphs */
    if (!sj_tt_add(p, (long)st.st_size, index)) { munmap(p, (size_t)st.st_size); return 0; }
    sj__x_fonts[k].file = strdup(file);
    sj__x_fonts[k].index = index;
    return 1;
}

/* The best sans-serif font for the locale; with cp, one that has it. */
static int sj__x_font_match(int cp)
{
    FcPattern *p = FcNameParse((const FcChar8 *)"sans-serif"), *m;
    FcCharSet *cs = NULL, *has;
    FcChar8 *file;
    FcResult r;
    int index = 0, ok = 0;
    if (!p) return 0;
    if (cp) {
        cs = FcCharSetCreate();
        FcCharSetAddChar(cs, (FcChar32)cp);
        FcPatternAddCharSet(p, FC_CHARSET, cs);
    }
    FcConfigSubstitute(NULL, p, FcMatchPattern);
    FcDefaultSubstitute(p);
    m = FcFontMatch(NULL, p, &r);
    if (m && FcPatternGetString(m, FC_FILE, 0, &file) == FcResultMatch &&
        (!cp || (FcPatternGetCharSet(m, FC_CHARSET, 0, &has) == FcResultMatch &&
                 FcCharSetHasChar(has, (FcChar32)cp)))) {
        FcPatternGetInteger(m, FC_INDEX, 0, &index);
        ok = sj__x_font_load((const char *)file, index);
    }
    if (m) FcPatternDestroy(m);
    if (cs) FcCharSetDestroy(cs);
    FcPatternDestroy(p);
    return ok;
}
#endif

static void sj__x_set_nonblock(int fd)
{
    fcntl(fd, F_SETFL, fcntl(fd, F_GETFL) | O_NONBLOCK);
    fcntl(fd, F_SETFD, FD_CLOEXEC);
}

SJ_API int sj_plat_open(sj_ctx *ui, const sj_plat_window *pw)
{
    char n_protocols[] = "WM_PROTOCOLS", n_delete[] = "WM_DELETE_WINDOW",
         n_name[] = "_NET_WM_NAME", n_utf8[] = "UTF8_STRING", n_clip[] = "CLIPBOARD",
         n_targets[] = "TARGETS", n_prop[] = "SHOJI_SELECTION";
    char *names[7];
    Atom atoms[7];
    char res_name[] = "shoji", res_class[] = "Shoji";
    XClassHint cls;
    XSetWindowAttributes a;
    XGCValues gv;
    Display *d;
    int scr, fds[2];

    d = XOpenDisplay(NULL);
    if (!d) return 0;
    scr = DefaultScreen(d);
    sj__x.dpy = d;
    sj__x.vis = DefaultVisual(d, scr);
    sj__x.depth = DefaultDepth(d, scr);
    if (sj__x.vis->class != TrueColor || (sj__x.depth != 24 && sj__x.depth != 32) ||
        sj__x.vis->red_mask != 0xFF0000 || sj__x.vis->green_mask != 0xFF00 ||
        sj__x.vis->blue_mask != 0xFF) {
        XCloseDisplay(d);
        sj__x.dpy = NULL;
        return 0;
    }
    XkbSetDetectableAutoRepeat(d, True, NULL);

    sj__x.scale = sj__x_scale(d);
    sj__x.w = sj__x_phys(pw->w);
    sj__x.h = sj__x_phys(pw->h);
    sj__x.resizable = pw->resizable;

    /* No background and NorthWest gravity: the server never clears or shifts the
       window on resize, so nothing flickers before the next present. */
    a.background_pixmap = None;
    a.bit_gravity = NorthWestGravity;
    a.event_mask = ExposureMask | KeyPressMask | KeyReleaseMask | ButtonPressMask |
                   ButtonReleaseMask | PointerMotionMask | LeaveWindowMask |
                   StructureNotifyMask | FocusChangeMask;
    sj__x.win = XCreateWindow(d, RootWindow(d, scr), 0, 0, (unsigned)sj__x.w, (unsigned)sj__x.h,
                              0, sj__x.depth, InputOutput, sj__x.vis,
                              CWBackPixmap | CWBitGravity | CWEventMask, &a);

    names[0] = n_protocols; names[1] = n_delete; names[2] = n_name; names[3] = n_utf8;
    names[4] = n_clip; names[5] = n_targets; names[6] = n_prop;
    XInternAtoms(d, names, 7, False, atoms);
    sj__x.wm_protocols = atoms[0];
    sj__x.wm_delete = atoms[1];
    sj__x.net_wm_name = atoms[2];
    sj__x.utf8 = atoms[3];
    sj__x.clipboard = atoms[4];
    sj__x.targets = atoms[5];
    sj__x.sel_prop = atoms[6];
    sj__x_im_open(a.event_mask);
    XSetWMProtocols(d, sj__x.win, &sj__x.wm_delete, 1);
    cls.res_name = res_name;
    cls.res_class = res_class;
    XSetClassHint(d, sj__x.win, &cls);
    sj_plat_set_title(ui, pw->title);
    sj__x_size_hints(sj__x_phys(pw->min_w), sj__x_phys(pw->min_h));

    gv.graphics_exposures = False;
    sj__x.gc = XCreateGC(d, sj__x.win, GCGraphicsExposures, &gv);

    if (!sj__x_fb_alloc(sj__x.w, sj__x.h)) {
        XDestroyWindow(d, sj__x.win);
        XCloseDisplay(d);
        sj__x.dpy = NULL;
        return 0;
    }

    if (!sj__x.pipe_ok && pipe(fds) == 0) {
        sj__x.wake_r = fds[0];
        sj__x.wake_w = fds[1];
        sj__x_set_nonblock(fds[0]);
        sj__x_set_nonblock(fds[1]);
        __atomic_store_n(&sj__x.pipe_ok, 1, __ATOMIC_SEQ_CST);
        /* a wake that came before the pipe existed */
        if (__atomic_load_n(&sj__x.wake_pending, __ATOMIC_SEQ_CST)) {
            char b = 1;
            if (write(sj__x.wake_w, &b, 1) < 0) { /* already readable */ }
        }
    }

#ifndef SJ_NO_TRUETYPE
    if (!sj_tt_count() && sj__x_font_match(0)) sj_tt_finder(sj__x_font_match);
    sj_tt_use(ui);
#endif
    XMapWindow(d, sj__x.win);
    sj__x_push_resize(ui);
    return 1;
}

SJ_API void sj_plat_close(sj_ctx *ui)
{
    (void)ui;
    if (!sj__x.dpy) return;
    sj__x_fb_free();
    if (sj__x.ic) XDestroyIC(sj__x.ic);
    if (sj__x.im) XCloseIM(sj__x.im);
    if (sj__x.ibeam) XFreeCursor(sj__x.dpy, sj__x.ibeam);
    sj__x.ic = NULL;
    sj__x.im = NULL;
    sj__x.ibeam = 0;
    free(sj__x.clip[0]);
    free(sj__x.clip[1]);
    sj__x.clip[0] = sj__x.clip[1] = NULL;
    sj__x.owned[0] = sj__x.owned[1] = sj__x.self_paste = 0;
    XFreeGC(sj__x.dpy, sj__x.gc);
    XDestroyWindow(sj__x.dpy, sj__x.win);
    XCloseDisplay(sj__x.dpy);
    sj__x.dpy = NULL;
    /* the wake pipe stays open: other threads may still call sj_wake */
}

SJ_API void sj_plat_present(sj_ctx *ui, const sj_rect *r, int n)
{
    int i;
    (void)ui;
    if (!sj__x.dpy || !sj__x.img) return;
    for (i = 0; i < n; i++) {
        int x = r[i].x, y = r[i].y, w = r[i].w, h = r[i].h;
        if (x < 0) { w += x; x = 0; }
        if (y < 0) { h += y; y = 0; }
        if (x + w > sj__x.w) w = sj__x.w - x;
        if (y + h > sj__x.h) h = sj__x.h - y;
        if (w <= 0 || h <= 0) continue;
        if (sj__x.use_shm)
            XShmPutImage(sj__x.dpy, sj__x.win, sj__x.gc, sj__x.img, x, y, x, y,
                         (unsigned)w, (unsigned)h, False);
        else
            XPutImage(sj__x.dpy, sj__x.win, sj__x.gc, sj__x.img, x, y, x, y,
                      (unsigned)w, (unsigned)h);
    }
    /* With SHM the server reads our memory later: wait until it has, so the next
       render cannot tear. XPutImage already copied the pixels into the request. */
    if (sj__x.use_shm) XSync(sj__x.dpy, False);
    else XFlush(sj__x.dpy);
}

SJ_API void sj_plat_wake(sj_ctx *ui)
{
    char b = 1;
    (void)ui;
    if (__atomic_exchange_n(&sj__x.wake_pending, 1, __ATOMIC_SEQ_CST)) return;
    if (!__atomic_load_n(&sj__x.pipe_ok, __ATOMIC_SEQ_CST)) return;   /* sj_plat_open sends it */
    if (write(sj__x.wake_w, &b, 1) < 0) { /* full pipe: already readable */ }
}

SJ_API uint32_t sj_plat_time_ms(sj_ctx *ui)
{
    struct timespec ts;
    (void)ui;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint32_t)((unsigned long)ts.tv_sec * 1000u + (unsigned long)ts.tv_nsec / 1000000u);
}

SJ_API void sj_plat_set_cursor(sj_ctx *ui, int cursor)
{
    (void)ui;
    if (!sj__x.dpy) return;
    if (cursor == SJ_CURSOR_TEXT) {
        if (!sj__x.ibeam) sj__x.ibeam = XCreateFontCursor(sj__x.dpy, XC_xterm);
        XDefineCursor(sj__x.dpy, sj__x.win, sj__x.ibeam);
    } else {
        XUndefineCursor(sj__x.dpy, sj__x.win);
    }
}

static Atom sj__x_sel(int which) { return which == SJ_CLIP_PRIMARY ? XA_PRIMARY : sj__x.clipboard; }

SJ_API void sj_plat_clip_set(sj_ctx *ui, int which, const char *utf8, int len)
{
    char *p;
    (void)ui;
    if (!sj__x.dpy || (unsigned)which > 1u || len < 0) return;
    p = (char *)realloc(sj__x.clip[which], (size_t)len + 1);
    if (!p) return;
    memcpy(p, utf8, (size_t)len);
    sj__x.clip[which] = p;
    sj__x.clip_n[which] = len;
    XSetSelectionOwner(sj__x.dpy, sj__x_sel(which), sj__x.win, sj__x.last_time);
    sj__x.owned[which] = XGetSelectionOwner(sj__x.dpy, sj__x_sel(which)) == sj__x.win;
}

SJ_API void sj_plat_clip_request(sj_ctx *ui, int which)
{
    (void)ui;
    if (!sj__x.dpy || (unsigned)which > 1u) return;
    if (sj__x.owned[which]) { sj__x.self_paste = which + 1; return; }   /* answered in sj_plat_wait */
    XConvertSelection(sj__x.dpy, sj__x_sel(which), sj__x.utf8, sj__x.sel_prop, sj__x.win,
                      sj__x.last_time);
}

SJ_API void sj_plat_ime(sj_ctx *ui, int on, sj_rect caret)
{
    (void)ui;
    if (!sj__x.ic) return;
    sj__x.ime_on = on;
    if (!on) {
        char *s = Xutf8ResetIC(sj__x.ic);    /* drops an unfinished composition */
        if (s) XFree(s);
        XUnsetICFocus(sj__x.ic);
        return;
    }
    if (sj__x.spot) {
        XPoint spot;
        XVaNestedList pre;
        spot.x = caret.x;
        spot.y = (short)(caret.y + caret.h);
        pre = XVaCreateNestedList(0, XNSpotLocation, &spot, NULL);
        XSetICValues(sj__x.ic, XNPreeditAttributes, pre, NULL);
        XFree(pre);
    }
    XSetICFocus(sj__x.ic);
}

static void sj__x_sel_request(const XSelectionRequestEvent *rq)
{
    XSelectionEvent re;
    int which = rq->selection == sj__x.clipboard ? 0 : rq->selection == XA_PRIMARY ? 1 : -1;
    Atom prop = rq->property != None ? rq->property : rq->target;   /* None: an old client */
    memset(&re, 0, sizeof re);
    re.type = SelectionNotify;
    re.requestor = rq->requestor;
    re.selection = rq->selection;
    re.target = rq->target;
    re.time = rq->time;
    re.property = None;
    if (which >= 0 && sj__x.owned[which]) {
        if (rq->target == sj__x.targets) {
            Atom list[2];
            list[0] = sj__x.targets;
            list[1] = sj__x.utf8;
            XChangeProperty(sj__x.dpy, rq->requestor, prop, XA_ATOM, 32, PropModeReplace,
                            (unsigned char *)list, 2);
            re.property = prop;
        } else if (rq->target == sj__x.utf8) {
            XChangeProperty(sj__x.dpy, rq->requestor, prop, sj__x.utf8, 8, PropModeReplace,
                            (unsigned char *)sj__x.clip[which], sj__x.clip_n[which]);
            re.property = prop;
        }
    }
    XSendEvent(sj__x.dpy, rq->requestor, False, 0, (XEvent *)&re);
}

/* The answer to XConvertSelection. Without UTF8_STRING the owner gets asked for
   STRING; INCR (huge) transfers are not supported. */
static void sj__x_sel_notify(sj_ctx *ui, const XSelectionEvent *se)
{
    Atom type;
    int format;
    unsigned long n, after;
    unsigned char *data = NULL;
    if (se->property == None) {
        if (se->target == sj__x.utf8)
            XConvertSelection(sj__x.dpy, se->selection, XA_STRING, sj__x.sel_prop, sj__x.win,
                              se->time);
        return;
    }
    if (XGetWindowProperty(sj__x.dpy, sj__x.win, se->property, 0, 0x7FFFFFF, True,
                           AnyPropertyType, &type, &format, &n, &after, &data) != Success)
        return;
    if ((type == sj__x.utf8 || type == XA_STRING) && format == 8 && n < 0x10000)
        sj_push_paste(ui, (const char *)data, (int)n);
    if (data) XFree(data);
}

/* Text of a key when there is no input method: Latin-1 and Unicode keysyms. */
static int sj__x_keysym_utf8(KeySym ks, char *out)
{
    unsigned long cp = (ks >= 0x20 && ks <= 0x7E) || (ks >= 0xA0 && ks <= 0xFF) ? ks
                     : (ks & 0xFF000000ul) == 0x01000000ul ? ks & 0xFFFFFFul : 0;
    if (!cp) return 0;
    if (cp < 0x80) { out[0] = (char)cp; return 1; }
    if (cp < 0x800) { out[0] = (char)(0xC0 | cp >> 6); out[1] = (char)(0x80 | (cp & 63)); return 2; }
    if (cp < 0x10000) {
        out[0] = (char)(0xE0 | cp >> 12); out[1] = (char)(0x80 | (cp >> 6 & 63));
        out[2] = (char)(0x80 | (cp & 63));
        return 3;
    }
    out[0] = (char)(0xF0 | cp >> 18); out[1] = (char)(0x80 | (cp >> 12 & 63));
    out[2] = (char)(0x80 | (cp >> 6 & 63)); out[3] = (char)(0x80 | (cp & 63));
    return 4;
}

static int sj__x_mods(unsigned state)
{
    int m = 0;
    if (state & ShiftMask)   m |= SJ_MOD_SHIFT;
    if (state & ControlMask) m |= SJ_MOD_CTRL | SJ_MOD_SHORTCUT | SJ_MOD_WORD;
    if (state & Mod1Mask)    m |= SJ_MOD_ALT;
    if (state & Mod4Mask)    m |= SJ_MOD_CMD;
    return m;
}

static int sj__x_key(KeySym ks, int *mods)
{
    if (ks >= XK_a && ks <= XK_z) return SJ_KEY_A + (int)(ks - XK_a);
    if (ks >= XK_A && ks <= XK_Z) return SJ_KEY_A + (int)(ks - XK_A);
    if (ks >= XK_0 && ks <= XK_9) return SJ_KEY_0 + (int)(ks - XK_0);
    if (ks >= XK_F1 && ks <= XK_F12) return SJ_KEY_F1 + (int)(ks - XK_F1);
    switch (ks) {
    case XK_ISO_Left_Tab: *mods |= SJ_MOD_SHIFT; return SJ_KEY_TAB;
    case XK_Tab:          return SJ_KEY_TAB;
    case XK_Return: case XK_KP_Enter:    return SJ_KEY_ENTER;
    case XK_Escape:                      return SJ_KEY_ESCAPE;
    case XK_BackSpace:                   return SJ_KEY_BACKSPACE;
    case XK_Delete: case XK_KP_Delete:   return SJ_KEY_DELETE;
    case XK_Insert: case XK_KP_Insert:   return SJ_KEY_INSERT;
    case XK_Left: case XK_KP_Left:       return SJ_KEY_LEFT;
    case XK_Right: case XK_KP_Right:     return SJ_KEY_RIGHT;
    case XK_Up: case XK_KP_Up:           return SJ_KEY_UP;
    case XK_Down: case XK_KP_Down:       return SJ_KEY_DOWN;
    case XK_Home: case XK_KP_Home:       return SJ_KEY_HOME;
    case XK_End: case XK_KP_End:         return SJ_KEY_END;
    case XK_Prior: case XK_KP_Prior:     return SJ_KEY_PAGE_UP;
    case XK_Next: case XK_KP_Next:       return SJ_KEY_PAGE_DOWN;
    case XK_space:                       return SJ_KEY_SPACE;
    case XK_minus: case XK_underscore:   return SJ_KEY_MINUS;
    case XK_equal: case XK_plus:         return SJ_KEY_EQUAL;
    case XK_bracketleft: case XK_braceleft:   return SJ_KEY_LEFT_BRACKET;
    case XK_bracketright: case XK_braceright: return SJ_KEY_RIGHT_BRACKET;
    case XK_backslash: case XK_bar:      return SJ_KEY_BACKSLASH;
    case XK_semicolon: case XK_colon:    return SJ_KEY_SEMICOLON;
    case XK_apostrophe: case XK_quotedbl: return SJ_KEY_APOSTROPHE;
    case XK_grave: case XK_asciitilde:   return SJ_KEY_GRAVE;
    case XK_comma: case XK_less:         return SJ_KEY_COMMA;
    case XK_period: case XK_greater:     return SJ_KEY_PERIOD;
    case XK_slash: case XK_question:     return SJ_KEY_SLASH;
    }
    return SJ_KEY_NONE;
}

/* Events of one drain, merged: only the last motion and size count, exposes
   become one rect. Motion is flushed before anything whose order matters. */
typedef struct sj__x_batch {
    int moved, mx, my;
    int resized, rw, rh;
    int exposed, ex0, ey0, ex1, ey1;
} sj__x_batch;

static void sj__x_flush_motion(sj_ctx *ui, sj__x_batch *b)
{
    if (!b->moved) return;
    sj_push_mouse_move(ui, (int16_t)b->mx, (int16_t)b->my);
    b->moved = 0;
}

static void sj__x_handle(sj_ctx *ui, XEvent *ev, sj__x_batch *b)
{
    if (XFilterEvent(ev, None)) return;      /* the input method took it */
    switch (ev->type) {
    case MotionNotify:
        b->moved = 1;
        b->mx = ev->xmotion.x;
        b->my = ev->xmotion.y;
        break;
    case ButtonPress:
    case ButtonRelease: {
        unsigned bt = ev->xbutton.button;
        int button = bt == Button1 ? SJ_BUTTON_LEFT : bt == Button2 ? SJ_BUTTON_MIDDLE :
                     bt == Button3 ? SJ_BUTTON_RIGHT : 0;
        sj__x.last_time = ev->xbutton.time;
        if (bt >= 4 && bt <= 7) {            /* wheel: one notch per press, 4 up 5 down 6 left 7 right */
            if (ev->type != ButtonPress) break;
            sj__x_flush_motion(ui, b);
            sj_push_mouse_move(ui, (int16_t)ev->xbutton.x, (int16_t)ev->xbutton.y);
            if (bt <= 5 && (ev->xbutton.state & ShiftMask)) bt += 2;   /* Shift+wheel goes sideways */
            sj_push_wheel(ui, bt == 6 ? -120 : bt == 7 ? 120 : 0, bt == 4 ? -120 : bt == 5 ? 120 : 0);
            break;
        }
        if (!button) break;
        sj__x_flush_motion(ui, b);
        sj_push_mouse_button(ui, (int16_t)ev->xbutton.x, (int16_t)ev->xbutton.y, button,
                             ev->type == ButtonPress, sj__x_mods(ev->xbutton.state));
        break;
    }
    case KeyPress:
    case KeyRelease: {
        KeySym ks = NoSymbol;
        char small[64], *text = small;
        unsigned kc = ev->xkey.keycode & 255u;    /* 0: text committed by the input method */
        unsigned char bit = (unsigned char)(1u << (kc & 7u));
        int mods = sj__x_mods(ev->xkey.state), key, state, n = 0;
        sj__x.last_time = ev->xkey.time;
        if (ev->type == KeyPress && sj__x.ic) {
            Status st;
            n = Xutf8LookupString(sj__x.ic, &ev->xkey, small, (int)sizeof small, &ks, &st);
            if (st == XBufferOverflow && (text = (char *)malloc((size_t)n)) != NULL)
                n = Xutf8LookupString(sj__x.ic, &ev->xkey, text, n, &ks, &st);
            if (!text || (st != XLookupChars && st != XLookupBoth)) n = 0;
            if (st != XLookupKeySym && st != XLookupBoth) ks = NoSymbol;
        } else {
            XLookupString(&ev->xkey, small, (int)sizeof small, &ks, NULL);
            if (ev->type == KeyPress) n = sj__x_keysym_utf8(ks, small);
        }
        key = sj__x_key(ks, &mods);
        state = 0;
        if (ev->type == KeyPress) {
            state = kc && (sj__x.held[kc >> 3] & bit) ? 2 : 1;
            sj__x.held[kc >> 3] |= bit;
        } else {
            sj__x.held[kc >> 3] &= (unsigned char)~bit;
        }
        sj__x_flush_motion(ui, b);
        if (key != SJ_KEY_NONE) sj_push_key(ui, key, mods, state);
        /* Ctrl, Alt and Super chords are commands, not text */
        if (n > 0 && !(ev->xkey.state & (ControlMask | Mod1Mask | Mod4Mask)))
            sj_push_text(ui, text, n);
        if (text != small) free(text);
        break;
    }
    case LeaveNotify:
        if (ev->xcrossing.mode != NotifyNormal) break;
        b->moved = 0;
        sj_push_mouse_leave(ui);
        break;
    case FocusIn:
    case FocusOut:
        if (ev->xfocus.mode == NotifyGrab || ev->xfocus.mode == NotifyUngrab) break;
        if (ev->type == FocusOut) memset(sj__x.held, 0, sizeof sj__x.held);
        if (sj__x.ic && ev->type == FocusOut) XUnsetICFocus(sj__x.ic);
        if (sj__x.ic && ev->type == FocusIn && sj__x.ime_on) XSetICFocus(sj__x.ic);
        sj__x_flush_motion(ui, b);
        sj_push_focus(ui, ev->type == FocusIn);
        break;
    case Expose: {
        int x0 = ev->xexpose.x, y0 = ev->xexpose.y;
        int x1 = x0 + ev->xexpose.width, y1 = y0 + ev->xexpose.height;
        if (!b->exposed) { b->ex0 = x0; b->ey0 = y0; b->ex1 = x1; b->ey1 = y1; b->exposed = 1; }
        if (x0 < b->ex0) b->ex0 = x0;
        if (y0 < b->ey0) b->ey0 = y0;
        if (x1 > b->ex1) b->ex1 = x1;
        if (y1 > b->ey1) b->ey1 = y1;
        break;
    }
    case ConfigureNotify:
        b->resized = 1;
        b->rw = ev->xconfigure.width;
        b->rh = ev->xconfigure.height;
        break;
    case ClientMessage:
        if (ev->xclient.message_type == sj__x.wm_protocols &&
            (Atom)ev->xclient.data.l[0] == sj__x.wm_delete) {
            sj__x_flush_motion(ui, b);
            sj_push_close(ui);
        }
        break;
    case SelectionRequest:
        sj__x_sel_request(&ev->xselectionrequest);
        break;
    case SelectionNotify:
        sj__x_flush_motion(ui, b);
        sj__x_sel_notify(ui, &ev->xselection);
        break;
    case SelectionClear:
        if (ev->xselectionclear.selection == sj__x.clipboard) sj__x.owned[0] = 0;
        if (ev->xselectionclear.selection == XA_PRIMARY) sj__x.owned[1] = 0;
        break;
    case MappingNotify:
        XRefreshKeyboardMapping(&ev->xmapping);
        break;
    }
}

static void sj__x_flush_batch(sj_ctx *ui, sj__x_batch *b)
{
    sj__x_flush_motion(ui, b);
    if (b->resized && (b->rw != sj__x.w || b->rh != sj__x.h) && b->rw > 0 && b->rh > 0 &&
        sj__x_fb_alloc(b->rw, b->rh)) {
        sj__x.w = b->rw;
        sj__x.h = b->rh;
        sj__x_push_resize(ui);               /* damages the whole window */
        b->exposed = 0;
    }
    if (b->exposed) {
        sj_rect r;
        r.x = (int16_t)b->ex0;
        r.y = (int16_t)b->ey0;
        r.w = (int16_t)(b->ex1 - b->ex0);
        r.h = (int16_t)(b->ey1 - b->ey0);
        sj_push_expose(ui, r);
    }
}

SJ_API void sj_plat_wait(sj_ctx *ui, int32_t timeout_ms)
{
    uint32_t start = sj_plat_time_ms(ui);
    if (!sj__x.dpy) return;
    if (sj__x.self_paste) {
        int w = sj__x.self_paste - 1;
        sj__x.self_paste = 0;
        if (sj__x.owned[w]) { sj_push_paste(ui, sj__x.clip[w], sj__x.clip_n[w]); return; }
    }
    for (;;) {
        struct pollfd fds[2];
        sj__x_batch b;
        int got = 0, wait_ms, r;
        memset(&b, 0, sizeof b);
        /* never poll while Xlib already holds events: XSync and replies queue them */
        while (XPending(sj__x.dpy)) {
            XEvent ev;
            XNextEvent(sj__x.dpy, &ev);
            got = 1;
            sj__x_handle(ui, &ev, &b);
        }
        sj__x_flush_batch(ui, &b);
        if (got) return;

        fds[0].fd = ConnectionNumber(sj__x.dpy);
        fds[0].events = POLLIN;
        fds[1].fd = sj__x.pipe_ok ? sj__x.wake_r : -1;
        fds[1].events = POLLIN;
        if (timeout_ms < 0) {
            wait_ms = -1;
        } else {
            uint32_t spent = sj_plat_time_ms(ui) - start;
            wait_ms = spent >= (uint32_t)timeout_ms ? 0 : (int)((uint32_t)timeout_ms - spent);
        }
        r = poll(fds, 2, wait_ms);
        if (r == 0) return;
        if (r < 0) {
            if (errno == EINTR) continue;
            return;
        }
        if (fds[1].revents & POLLIN) {
            char drain[64];
            __atomic_store_n(&sj__x.wake_pending, 0, __ATOMIC_SEQ_CST);
            while (read(sj__x.wake_r, drain, sizeof drain) > 0) {}
            sj_push_wake(ui);
            return;
        }
        /* the X connection is readable: XPending reads it on the next turn */
    }
}

#endif /* SHOJI_X11_IMPLEMENTATION */
