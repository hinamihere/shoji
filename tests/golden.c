/* Golden images as FNV-1a hashes in tests/golden.txt.
   golden            compare
   golden -u         rewrite golden.txt
   golden -w DIR     also write every image to DIR as PPM
   A mismatch writes the actual image to build/images/. */
#include "test.h"
#include <stdlib.h>

static t_ui T;
static const char *out_dir;
static int update;
static char lines[64][128];
static int n_lines;

static uint64_t t_hash(const t_ui *t)
{
    uint64_t h = 14695981039346656037ull;
    int k;
    for (k = 0; k < t->w * t->h; k++) {
        uint32_t p = t->px[k] & 0xFFFFFFu;
        int b;
        for (b = 0; b < 24; b += 8) h = (h ^ ((p >> b) & 0xFFu)) * 1099511628211ull;
    }
    return h;
}

static void t_ppm(const t_ui *t, const char *dir, const char *name)
{
    char path[256];
    FILE *f;
    int k;
    snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
    f = fopen(path, "wb");
    if (!f) { fprintf(stderr, "cannot write %s\n", path); return; }
    fprintf(f, "P6\n%d %d\n255\n", t->w, t->h);
    for (k = 0; k < t->w * t->h; k++) {
        uint32_t p = t->px[k];
        fputc((int)(p >> 16 & 0xFF), f); fputc((int)(p >> 8 & 0xFF), f); fputc((int)(p & 0xFF), f);
    }
    fclose(f);
}

static void snapshot(const char *name, int scale)
{
    char line[128];
    int k;
    snprintf(line, sizeof line, "%-24s %dx%d@%d %016llx", name, T.w, T.h, scale / 256,
             (unsigned long long)t_hash(&T));
    if (out_dir) t_ppm(&T, out_dir, name);
    if (update) { if (n_lines < 64) strcpy(lines[n_lines++], line); return; }
    t_checks++;
    for (k = 0; k < n_lines; k++) {
        if (strncmp(lines[k], line, 25) != 0) continue;
        if (strcmp(lines[k], line) != 0) {
            t_fails++;
            fprintf(stderr, "golden %s differs: got\n  %s\nexpected\n  %s\n", name, line, lines[k]);
            t_ppm(&T, "build/images", name);
        }
        return;
    }
    t_fails++;
    fprintf(stderr, "golden %s missing; run golden -u\n", name);
}

/* The frame drawn from damage alone must equal a full redraw of the same state. */
static void same_as_full(const char *what)
{
    static uint32_t inc[800 * 600];
    sj_frame(T.ui);
    memcpy(inc, T.px, sizeof inc);
    sj_push_resize(T.ui, (int16_t)T.w, (int16_t)T.h, T.ui->scale, &T.ui->fb);
    sj_frame(T.ui);
    t_checks++;
    if (memcmp(inc, T.px, (size_t)(T.w * T.h) * 4) != 0) {
        t_fails++;
        fprintf(stderr, "partial redraw differs from a full redraw after: %s\n", what);
    }
}

static void hover(int id)
{
    sj_rect r = sj_get_rect(T.ui, id);
    sj_push_mouse_move(T.ui, (int16_t)(r.x + r.w / 2), (int16_t)(r.y + r.h / 2));
}

static void cases(void)
{
    int volume = 30;
    t_open(&T, &settings_layout, 400, 300, 256);
    sj_bind_int(T.ui, ID_VOLUME, &volume);
    sj_frame(T.ui);
    snapshot("settings", 256);

    hover(ID_SAVE);
    same_as_full("hover");
    snapshot("save_hover", 256);

    sj_push_mouse_button(T.ui, (int16_t)(sj_get_rect(T.ui, ID_SAVE).x + 4), (int16_t)(sj_get_rect(T.ui, ID_SAVE).y + 4),
                         SJ_BUTTON_LEFT, 1, 0);
    same_as_full("press");
    snapshot("save_pressed", 256);
    sj_push_mouse_button(T.ui, 1, 1, SJ_BUTTON_LEFT, 0, 0);
    same_as_full("release outside");

    t_key(T.ui, SJ_KEY_TAB, 0);
    same_as_full("tab");
    t_key(T.ui, SJ_KEY_TAB, 0);
    same_as_full("tab to slider");
    snapshot("slider_focused", 256);
    t_key(T.ui, SJ_KEY_PAGE_UP, 0);
    same_as_full("slider key");

    t_click(T.ui, ID_NOTIFY);
    same_as_full("uncheck");
    snapshot("unchecked", 256);

    sj_enable(T.ui, ID_SAVE, 0);
    same_as_full("disable");
    sj_set_text(T.ui, ID_CANCEL, "Discard changes");
    same_as_full("set text");
    snapshot("disabled_long_text", 256);
    sj_show(T.ui, ID_NOTIFY, 0);
    same_as_full("hide");
    sj_show(T.ui, ID_NOTIFY, 1);
    same_as_full("show");
    {
        sj_surface s = T.ui->fb;
        s.w = 320; s.h = 260; s.stride = 320 * 4;
        T.w = 320; T.h = 260;
        sj_push_resize(T.ui, 320, 260, 256, &s);
    }
    same_as_full("resize");
    snapshot("resized", 256);

    t_open(&T, &settings_layout, 800, 600, 512);
    t_key(T.ui, SJ_KEY_TAB, SJ_MOD_SHIFT);
    same_as_full("2x tab");
    snapshot("settings_2x_focus", 512);
    (void)volume;
}

int main(int argc, char **argv)
{
    FILE *f;
    int k;
    for (k = 1; k < argc; k++) {
        if (!strcmp(argv[k], "-u")) update = 1;
        else if (!strcmp(argv[k], "-w") && k + 1 < argc) out_dir = argv[++k];
    }
    if (!update && (f = fopen("tests/golden.txt", "r")) != NULL) {
        while (n_lines < 64 && fgets(lines[n_lines], sizeof lines[0], f)) {
            lines[n_lines][strcspn(lines[n_lines], "\n")] = 0;
            if (lines[n_lines][0] && lines[n_lines][0] != '#') n_lines++;
        }
        fclose(f);
    }
    cases();
    if (update) {
        f = fopen("tests/golden.txt", "w");
        if (!f) { perror("tests/golden.txt"); return 1; }
        fprintf(f, "# case                   size     FNV-1a 64 of the RGB bytes\n");
        for (k = 0; k < n_lines; k++) fprintf(f, "%s\n", lines[k]);
        fclose(f);
        printf("golden: wrote %d cases\n", n_lines);
    }
    printf("golden: %d checks, %d failed\n", t_checks, t_fails);
    return t_fails != 0;
}
