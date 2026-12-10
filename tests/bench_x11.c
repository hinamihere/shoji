/* Input to pixels on screen, through a real X server: a second connection
 * sends events with XTest; the time runs until the frame they cause has been
 * presented and the server has copied it. Use a nested or virtual server:
 *
 *     Xvfb :87 &  DISPLAY=:87 bench_x11          SJ_X11_NO_SHM=1 for XPutImage
 */
#define _POSIX_C_SOURCE 200809L
#define SHOJI_IMPLEMENTATION
#define SHOJI_X11_IMPLEMENTATION
#include "shoji.h"
#include "shoji_x11.h"
#include "settings.sj.h"
#include <X11/extensions/XTest.h>
#include <X11/keysym.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define REPS 200

static sj_ctx *ui;
static Display *dpy;                          /* the sender's own connection */
static char name[4096];

static double now_us(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (double)t.tv_sec * 1e6 + (double)t.tv_nsec / 1e3;
}

static void drain(void) { sj_event ev; while (sj_poll(ui, &ev)) {} }

/* Handles events and draws until a frame changes pixels; 0 after 1 s without. */
static int until_drawn(void)
{
    sj_stats a, b;
    double end = now_us() + 1e6;
    sj_stats_get(ui, &a);
    while (now_us() < end) {
        sj_plat_wait(ui, 20);
        sj_frame(ui);
        drain();
        sj_stats_get(ui, &b);
        if (b.pixels != a.pixels) { XSync(sj__x.dpy, False); return 1; }   /* the server has drawn */
    }
    return 0;
}

static void settle(void)
{
    double end = now_us() + 300e3;
    while (now_us() < end) { sj_plat_wait(ui, 20); sj_frame(ui); drain(); }
}

static void root_center(int id, int *x, int *y)
{
    sj_rect r = sj_get_rect(ui, id);
    Window child;
    XTranslateCoordinates(dpy, sj__x.win, DefaultRootWindow(dpy), r.x + r.w / 2, r.y + r.h / 2,
                          x, y, &child);
}

static int cmp(const void *a, const void *b)
{
    double x = *(const double *)a, y = *(const double *)b;
    return x < y ? -1 : x > y;
}

static void measure(const char *what, void (*send)(int k))
{
    static double v[REPS];
    int k, n = 0;
    int reps = getenv("BENCH_REPS") ? atoi(getenv("BENCH_REPS")) : REPS;
    for (k = 0; k < reps && k < REPS; k++) {
        double t0 = now_us();
        send(k);
        XFlush(dpy);
        if (until_drawn()) v[n++] = now_us() - t0;
    }
    if (!n) { printf("  %-28s nothing was drawn\n", what); return; }
    qsort(v, (size_t)n, sizeof v[0], cmp);
    printf("  %-28s %9.1f %9.1f %9.1f %d/%d\n", what, v[n / 2], v[n * 9 / 10], v[n - 1], n, k);
    fflush(stdout);
}

static int ax, ay, bx, by;
static void send_hover(int k) { XTestFakeMotionEvent(dpy, -1, k & 1 ? bx : ax, k & 1 ? by : ay, 0); }

static void send_key(int k)
{
    KeyCode a = XKeysymToKeycode(dpy, k % 40 == 39 ? XK_BackSpace : XK_a);
    XTestFakeKeyEvent(dpy, a, True, 0);
    XTestFakeKeyEvent(dpy, a, False, 0);
}

static void send_expose(int k) { (void)k; XClearArea(dpy, sj__x.win, 0, 0, 0, 0, True); }

static void send_resize(int k) { XResizeWindow(dpy, sj__x.win, k & 1 ? 400u : 440u, k & 1 ? 300u : 330u); }

int main(void)
{
    static unsigned char mem[256 * 1024];
    int ev, er, maj, min;
    ui = sj_init(mem, sizeof mem);
    if (!(dpy = XOpenDisplay(NULL)) || !XTestQueryExtension(dpy, &ev, &er, &maj, &min)) {
        fprintf(stderr, "bench_x11: needs an X server with XTest\n");
        return 2;
    }
    sj_load_static(ui, &settings_layout);
    sj_bind_text(ui, ID_NAME, name, sizeof name);
    sj_wait(ui);                              /* opens the window */
    settle();
    printf("X11, %s, %dx%d px\n", sj__x.use_shm ? "MIT-SHM" : "XPutImage", sj__x.w, sj__x.h);
    printf("  %-28s %9s %9s %9s\n", "", "median us", "90% us", "max us");
    fflush(stdout);

    root_center(ID_SAVE, &ax, &ay);
    root_center(ID_CANCEL, &bx, &by);
    XTestFakeMotionEvent(dpy, -1, bx, by, 0);
    XFlush(dpy);
    settle();
    measure("hover between two buttons", send_hover);

    root_center(ID_NAME, &ax, &ay);
    XTestFakeMotionEvent(dpy, -1, ax, ay, 0);
    XSetInputFocus(dpy, sj__x.win, RevertToParent, CurrentTime);
    sj_focus(ui, ID_NAME);
    settle();
    measure("type a key", send_key);
    measure("redraw the whole window", send_expose);
    measure("resize the window", send_resize);
    XResizeWindow(dpy, sj__x.win, 1600, 1000);
    XFlush(dpy);
    settle();
    root_center(ID_NAME, &ax, &ay);
    XTestFakeMotionEvent(dpy, -1, ax, ay, 0);
    settle();
    printf("  at %dx%d px:\n", sj__x.w, sj__x.h);
    measure("type a key", send_key);
    measure("redraw the whole window", send_expose);
    XCloseDisplay(dpy);
    return 0;
}
