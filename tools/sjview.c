/* sjview - shows a .sj layout and reloads it when the file changes - MIT-0
 *
 *     sjview file.sj
 *
 * Prints the events the layout produces. F1-F9 open its dialogs; a button in
 * a dialog, or Escape, closes it. On an error in the file the last good
 * layout stays up.
 */
#define SHOJI_IMPLEMENTATION
#define SHOJI_X11_IMPLEMENTATION
#define SHOJI_COCOA_IMPLEMENTATION
#include "shoji.h"
#ifdef __APPLE__
#include "shoji_cocoa.h"
#else
#include "shoji_x11.h"
#endif
#define SJ2C_NO_MAIN
#include "sj2c.c"
#include <pthread.h>
#include <sys/stat.h>
#include <time.h>

#define POLL_MS 250
#define MAX_DIALOGS 9

/* One loaded layout: the core reads these arrays until the next one loads. */
typedef struct view {
    sj_layout_static L;
    sj_node_desc *nodes;
    int32_t *args;
    char *strings;
    sj_style_desc *styles;
    char (*names)[64];
} view;

static sj_ctx *ui;
static const char *file;
static volatile int changed;                  /* set by the watcher, cleared by the loop */
static view cur;

static void view_free(view *v)
{
    free(v->nodes); free(v->args); free(v->strings); free(v->styles); free(v->names);
    memset(v, 0, sizeof *v);
}

static int load(void)
{
    view v;
    long len;
    char *text = read_file(file, &len);
    int ok;
    memset(&v, 0, sizeof v);
    if (!text) { fprintf(stderr, "sjview: cannot read %s\n", file); return 0; }
    ok = sj2c_parse(file, text, len);
    free(text);
    if (!ok) return 0;
    v.nodes = (sj_node_desc *)malloc((size_t)n_nodes * sizeof *v.nodes);
    v.args = (int32_t *)malloc((size_t)(n_args + 1) * sizeof *v.args);
    v.strings = (char *)malloc((size_t)strings_len + 1);
    v.styles = (sj_style_desc *)malloc((size_t)(n_out + 1) * sizeof *v.styles);
    v.names = (char (*)[64])malloc((size_t)n_nodes * sizeof *v.names);
    if (!v.nodes || !v.args || !v.strings || !v.styles || !v.names) {
        view_free(&v);
        fputs("sjview: out of memory\n", stderr);
        return 0;
    }
    memcpy(v.nodes, nodes, (size_t)n_nodes * sizeof *v.nodes);
    memcpy(v.args, args, (size_t)n_args * sizeof *v.args);
    memcpy(v.strings, strings, (size_t)strings_len);
    v.strings[strings_len] = 0;
    memcpy(v.styles, out_styles, (size_t)n_out * sizeof *v.styles);
    memcpy(v.names, id_names, (size_t)n_nodes * sizeof *v.names);
    v.L.version = SJ_FORMAT_VERSION;
    v.L.n_nodes = (uint16_t)n_nodes;
    v.L.n_args = (uint16_t)n_args;
    v.L.nodes = v.nodes;
    v.L.args = v.args;
    v.L.strings = v.strings;
    v.L.strings_size = (uint32_t)strings_len + 1;
    v.L.styles = n_out ? v.styles : NULL;
    v.L.n_styles = (uint16_t)n_out;
    if (!sj_load_static(ui, &v.L)) {
        fprintf(stderr, "sjview: %s\n", sj_error(ui));
        view_free(&v);
        if (cur.nodes) sj_load_static(ui, &cur.L);
        return 0;
    }
    view_free(&cur);
    cur = v;
    if (cur.nodes[0].text != 0xFFFF) sj_set_text(ui, 0, cur.strings + cur.nodes[0].text);
    return 1;
}

static int index_of(int id)
{
    int i;
    for (i = 0; i < cur.L.n_nodes; i++) if (cur.nodes[i].id == id) return i;
    return -1;
}

static const char *name_of(int id)
{
    int i = index_of(id);
    return !id ? "window" : i < 0 ? "?" : cur.names[i];
}

/* The kth dialog, or -1. */
static int dialog_at(int k)
{
    int i;
    for (i = 1; i < cur.L.n_nodes; i = cur.nodes[i].end)
        if (cur.nodes[i].kind == SJ_K_DIALOG && !k--) return i;
    return -1;
}

/* The dialog around node i, or -1. */
static int dialog_of(int i)
{
    for (; i > 0; i = cur.nodes[i].parent)
        if (cur.nodes[i].kind == SJ_K_DIALOG) return i;
    return -1;
}

static void list_dialogs(void)
{
    int k, i;
    for (k = 0; k < MAX_DIALOGS && (i = dialog_at(k)) >= 0; k++)
        printf("sjview: F%d opens %s\n", k + 1, cur.names[i]);
}

static long stamp(void)                       /* changes when the file does */
{
    struct stat st;
    if (stat(file, &st)) return -1;
    return (long)st.st_mtime * 1000003L + (long)st.st_size;
}

static void *watch(void *arg)
{
    long last = stamp(), now;
    struct timespec t;
    (void)arg;
    t.tv_sec = 0;
    t.tv_nsec = POLL_MS * 1000000L;
    for (;;) {
        nanosleep(&t, NULL);
        if ((now = stamp()) == last || now < 0) continue;
        last = now;
        changed = 1;
        sj_wake(ui);
    }
    return NULL;
}

int main(int argc, char **argv)
{
    static unsigned char mem[1 << 20];
    pthread_t th;
    sj_event ev;
    if (argc != 2 || argv[1][0] == '-') {
        fputs("usage: sjview file.sj\n", stderr);
        return 2;
    }
    file = argv[1];
    ui = sj_init(mem, sizeof mem);
    if (!load()) return 1;
    list_dialogs();
    if (pthread_create(&th, NULL, watch, NULL)) fputs("sjview: no reload: cannot start a thread\n", stderr);
    while (sj_wait(ui)) {
        while (sj_poll(ui, &ev)) {
            int i = index_of(ev.id), d;
            switch (ev.type) {
            case SJ_WAKE:
                if (!changed) break;
                changed = 0;
                if (load()) { printf("sjview: reloaded %s\n", file); list_dialogs(); }
                break;
            case SJ_CLICK:
                printf("click %s\n", name_of(ev.id));
                if (i >= 0 && cur.nodes[i].kind == SJ_K_BUTTON && (d = dialog_of(i)) >= 0)
                    sj_show(ui, cur.nodes[d].id, 0);
                break;
            case SJ_CHANGE: printf("change %s %d\n", name_of(ev.id), ev.value); break;
            case SJ_SUBMIT: printf("submit %s %d\n", name_of(ev.id), ev.value); break;
            case SJ_KEY:
                if (ev.value >= SJ_KEY_F1 && ev.value < SJ_KEY_F1 + MAX_DIALOGS &&
                    (d = dialog_at(ev.value - SJ_KEY_F1)) >= 0)
                    sj_show(ui, cur.nodes[d].id, 1);
                else
                    printf("key %d mods %d on %s\n", ev.value, ev.mods, name_of(ev.id));
                break;
            case SJ_CLOSE:
                if (ev.id) sj_show(ui, ev.id, 0);   /* a dialog; the window closes itself */
                break;
            default:
                break;
            }
        }
        fflush(stdout);
    }
    if (sj_error(ui)) fprintf(stderr, "sjview: %s\n", sj_error(ui));
    return 0;
}
