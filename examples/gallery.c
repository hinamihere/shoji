/* Every phase-2 widget in a real window; gallery.sj.h is made by sj2c. */
#define SHOJI_IMPLEMENTATION
#define SHOJI_X11_IMPLEMENTATION
#define SHOJI_COCOA_IMPLEMENTATION
#include "shoji.h"
#ifdef __APPLE__
#include "shoji_cocoa.h"
#else
#include "shoji_x11.h"
#endif
#include "gallery.sj.h"
#include <stdio.h>

static const char *const files[] = {
    "notes.txt", "photo.jpg", "report.pdf", "song.ogg", "budget.ods", "draft.md", "logo.png",
    "backup.tar", "todo.txt", "slides.odp", "map.svg", "readme"
};

int main(void)
{
    static unsigned char mem[256 * 1024];
    static uint32_t px[48 * 48];               /* a gradient made here */
    sj_image pic;
    sj_ctx *ui = sj_init(mem, sizeof mem);
    int size = 5, file = -1, color = -1, x, y;
    sj_event ev;

    for (y = 0; y < 48; y++)
        for (x = 0; x < 48; x++)
            px[y * 48 + x] = 0xFF000000u | (uint32_t)(x * 5) << 16 | (uint32_t)(y * 5) << 8 | 160u;
    pic.w = pic.h = pic.stride = 48;
    pic.pixels = px;

    sj_load_static(ui, &gallery_layout);
    sj_bind_int(ui, SIZE, &size);
    sj_bind_int(ui, FILES, &file);
    sj_bind_int(ui, COLOR, &color);
    sj_bind_items(ui, FILES, files, (int)(sizeof files / sizeof files[0]));
    sj_set_image(ui, PICTURE, &pic);

    while (sj_wait(ui)) {
        while (sj_poll(ui, &ev)) {
            if (ev.type == SJ_CHANGE) printf("change %08x %d\n", (unsigned)ev.id, ev.value);
            if (ev.type == SJ_SUBMIT && ev.id == FILES) printf("open %s\n", files[file]);
            if (ev.type == SJ_CLICK && ev.id == QUIT) sj_show(ui, CONFIRM, 1);
            if (ev.type == SJ_CLICK && ev.id == STAY) sj_show(ui, CONFIRM, 0);
            if (ev.type == SJ_CLICK && ev.id == LEAVE) sj_quit(ui);
        }
        fflush(stdout);
    }
    if (sj_error(ui)) fprintf(stderr, "%s\n", sj_error(ui));
    return 0;
}
