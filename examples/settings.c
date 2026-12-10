/* The settings form in a real window. settings.sj.h is made by
   sj2c from settings.sj (make does it). */
#define SHOJI_IMPLEMENTATION
#define SHOJI_X11_IMPLEMENTATION
#define SHOJI_COCOA_IMPLEMENTATION
#include "shoji.h"
#ifdef __APPLE__
#include "shoji_cocoa.h"
#else
#include "shoji_x11.h"
#endif
#include "settings.sj.h"
#include <stdio.h>

int main(void)
{
    static unsigned char mem[256 * 1024];
    sj_ctx *ui = sj_init(mem, sizeof mem);
    int volume = 50, notify = 1;
    char name[64] = "";
    sj_event ev;

    sj_load_static(ui, &settings_layout);
    sj_bind_int(ui, ID_VOLUME, &volume);
    sj_bind_int(ui, ID_NOTIFY, &notify);
    sj_bind_text(ui, ID_NAME, name, sizeof name);

    while (sj_wait(ui)) {
        while (sj_poll(ui, &ev)) {
            if (ev.type == SJ_CHANGE && ev.id == ID_NAME) printf("name \"%s\"\n", name);
            if (ev.type == SJ_CHANGE && ev.id == ID_VOLUME) printf("volume %d\n", volume);
            if (ev.type == SJ_CHANGE && ev.id == ID_NOTIFY) printf("notify %d\n", notify);
            if (ev.type == SJ_CLICK && ev.id == ID_SAVE)
                printf("save: name \"%s\", volume %d, notify %d\n", name, volume, notify);
            if (ev.type == SJ_CLICK && ev.id == ID_CANCEL) sj_quit(ui);
        }
        fflush(stdout);
    }
    if (sj_error(ui)) fprintf(stderr, "%s\n", sj_error(ui));
    return 0;
}
