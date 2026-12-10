/* The settings form in a real window.
   The layout below is what sj2c will generate from settings.sj; it is written
   out by hand until the .sj parser exists. */
#define SHOJI_IMPLEMENTATION
#define SHOJI_X11_IMPLEMENTATION
#include "shoji.h"
#include "shoji_x11.h"
#include <stdio.h>

enum {
    ID_NAME   = 0x35ddfb6e,
    ID_VOLUME = 0x7be19667,
    ID_NOTIFY = 0x74939884,
    ID_CANCEL = 0x17bbfe63,
    ID_SAVE   = 0x5fd13190
};

static const char strings[] =
    "Settings\0" "Name\0" "Your name\0" "Volume\0" "Show notifications\0" "Cancel\0" "Save";

static const int32_t args[] = { 0, 100, 5 };

static const sj_node_desc nodes[] = {
    {SJ_K_WINDOW,    0, 0, 0, 0,             11, 0xFFFF, 0,      0,         400, 300, {0, 0, 0, 0},     0, 0, 0},
    {SJ_K_COLUMN,    0, 1, 0, 0,             11, 0,      0xFFFF, 0,         -1,  -1,  {12, 12, 12, 12}, 8, 0, 0},
    {SJ_K_LABEL,     0, 0, 0, 0,              3, 1,      9,      0,         -1,  -1,  {0, 0, 0, 0},     0, 0, 0},
    {SJ_K_TEXTFIELD, 0, 0, 0, 0,              4, 1,      14,     ID_NAME,   -1,  -1,  {0, 0, 0, 0},     0, 0, 0},
    {SJ_K_LABEL,     0, 0, 0, 0,              5, 1,      24,     0,         -1,  -1,  {0, 0, 0, 0},     0, 0, 0},
    {SJ_K_SLIDER,    0, 0, 0, 0,              6, 1,      0xFFFF, ID_VOLUME, -1,  -1,  {0, 0, 0, 0},     0, 3, 0},
    {SJ_K_CHECKBOX,  0, 0, 0, SJ_F_CHECKED,   7, 1,      31,     ID_NOTIFY, -1,  -1,  {0, 0, 0, 0},     0, 0, 0},
    {SJ_K_SPACER,    0, 1, 0, 0,              8, 1,      0xFFFF, 0,         -1,  -1,  {0, 0, 0, 0},     0, 0, 0},
    {SJ_K_ROW,       0, 0, SJ_AL(SJ_A_END, 0), 0, 11, 1, 0xFFFF, 0,         -1,  -1,  {0, 0, 0, 0},     8, 0, 0},
    {SJ_K_BUTTON,    0, 0, 0, SJ_F_CANCEL,   10, 8,      50,     ID_CANCEL, -1,  -1,  {0, 0, 0, 0},     0, 0, 0},
    {SJ_K_BUTTON,    0, 0, 0, SJ_F_DEFAULT,  11, 8,      57,     ID_SAVE,   -1,  -1,  {0, 0, 0, 0},     0, 0, 0},
};

static const sj_layout_static settings = {
    SJ_FORMAT_VERSION, 11, 3, nodes, args, strings, sizeof strings
};

int main(void)
{
    static unsigned char mem[256 * 1024];
    sj_ctx *ui = sj_init(mem, sizeof mem);
    int volume = 50, notify = 1;
    char name[64] = "";
    sj_event ev;

    sj_load_static(ui, &settings);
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
