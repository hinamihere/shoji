/* sj2c - compiles a .sj layout into a C header for sj_load_static - MIT-0
 *
 *     sj2c [-o out.h] [--prefix name] [--check] file.sj
 *
 * The header has an enum of the IDs (sorted by name) and the static layout
 * <prefix>_layout. Include it after shoji.h.
 * Exit: 0 ok, 1 error in the .sj file (file:line:col: error: ...), 2 usage or I/O.
 *
 * With SJ2C_NO_MAIN this file is a parser for other tools (sjview): set
 * sj2c_on_error, call sj2c_parse, read the arrays below.
 */
#include <setjmp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdarg.h>
#include "shoji.h"

#define MAX_NODES 4096
#define MAX_DEPTH 32
#define MAX_TEXT  1023                        /* decoded bytes of one string */

enum { T_EOF, T_IDENT, T_INT, T_STR, T_LBRACE, T_RBRACE, T_COLOR, T_COLON };

static const char *path, *src;
static long src_len, pos;
static int line = 1, col = 1;

typedef struct token {
    int  type, line, col;
    long ival;
    unsigned long color;                      /* T_COLOR: 0xAARRGGBB */
    char text[MAX_TEXT + 1];                  /* identifier or decoded string */
    int  len;
} token;
static token tok;

static sj_node_desc nodes[MAX_NODES];
static char id_names[MAX_NODES][64];          /* per node; "" = anonymous */
static int n_nodes;
static int32_t args[MAX_NODES * 8];
static int n_args;
static char strings[1 << 20];
static long strings_len;

#define MAX_STYLES (255 - SJ_STYLE_COUNT)
typedef struct ustyle { char name[64]; sj_style_desc d; int line, col, used; } ustyle;
static ustyle ustyles[MAX_STYLES];            /* as defined, base chains applied */
static int n_ustyles;
static int kind_style[SJ_K_COUNT];            /* 1 + ustyles index of `style <kind>`, or 0 */
static sj_style_desc out_styles[MAX_STYLES];  /* per node combination, emitted */
static int n_out;

/* IDs inside repeat { } are numbered per name: T0, T1, ... */
static struct { char name[56]; int next; } rep_ids[MAX_NODES];
static int n_rep_ids, rep_depth;

static jmp_buf *sj2c_on_error;                /* set: errors jump here instead of exiting */
static int sj2c_quiet;                        /* errors are not printed */

static void fail(int l, int c, const char *fmt, ...)
{
    va_list ap;
    if (!sj2c_quiet) {
        fprintf(stderr, "%s:%d:%d: error: ", path, l, c);
        va_start(ap, fmt);
        vfprintf(stderr, fmt, ap);
        va_end(ap);
        fputc('\n', stderr);
    }
    if (sj2c_on_error) longjmp(*sj2c_on_error, 1);
    exit(1);
}
#define FAIL(...) fail(tok.line, tok.col, __VA_ARGS__)

/* ---- lexer ---------------------------------------------------------------- */

static int peekc(void) { return pos < src_len ? (unsigned char)src[pos] : -1; }

static int getc_src(void)
{
    int ch = peekc();
    if (ch < 0) return ch;
    pos++;
    if (ch == '\n') { line++; col = 1; }
    else if ((ch & 0xC0) != 0x80) col++;      /* columns count code points */
    return ch;
}

static int utf8_valid(const unsigned char *s, long n)
{
    long i = 0;
    while (i < n) {
        unsigned b = s[i], cp, need, k;
        if (b < 0x80) { i++; continue; }
        if (b >= 0xC2 && b <= 0xDF) { need = 1; cp = b & 0x1F; }
        else if (b >= 0xE0 && b <= 0xEF) { need = 2; cp = b & 0x0F; }
        else if (b >= 0xF0 && b <= 0xF4) { need = 3; cp = b & 0x07; }
        else return 0;
        if (i + (long)need >= n) return 0;
        for (k = 1; k <= need; k++) {
            if ((s[i + k] & 0xC0) != 0x80) return 0;
            cp = cp << 6 | (s[i + k] & 0x3F);
        }
        if ((need == 2 && cp < 0x800) || (need == 3 && (cp < 0x10000 || cp > 0x10FFFF)) ||
            (cp >= 0xD800 && cp <= 0xDFFF))
            return 0;
        i += need + 1;
    }
    return 1;
}

static void put_utf8(unsigned long cp)
{
    char *o = tok.text + tok.len;
    int n = cp < 0x80 ? 1 : cp < 0x800 ? 2 : cp < 0x10000 ? 3 : 4;
    if (tok.len + n > MAX_TEXT) FAIL("string longer than %d bytes", MAX_TEXT);
    if (n == 1) o[0] = (char)cp;
    else if (n == 2) { o[0] = (char)(0xC0 | cp >> 6); o[1] = (char)(0x80 | (cp & 63)); }
    else if (n == 3) { o[0] = (char)(0xE0 | cp >> 12); o[1] = (char)(0x80 | (cp >> 6 & 63));
                       o[2] = (char)(0x80 | (cp & 63)); }
    else { o[0] = (char)(0xF0 | cp >> 18); o[1] = (char)(0x80 | (cp >> 12 & 63));
           o[2] = (char)(0x80 | (cp >> 6 & 63)); o[3] = (char)(0x80 | (cp & 63)); }
    tok.len += n;
}

static void lex_string(void)
{
    int ch;
    tok.type = T_STR;
    tok.len = 0;
    for (;;) {
        ch = getc_src();
        if (ch < 0 || ch == '\n') FAIL("unterminated string");
        if (ch == '"') break;
        if (ch < 0x20 || ch == 0x7F) FAIL("control character in a string; use \\n or \\t");
        if (ch == '\\') {
            ch = getc_src();
            if (ch == 'n') ch = '\n';
            else if (ch == 't') ch = '\t';
            else if (ch == 'u' && peekc() == '{') {
                unsigned long cp = 0;
                int digits = 0;
                getc_src();
                while ((ch = getc_src()) != '}') {
                    int v = ch >= '0' && ch <= '9' ? ch - '0' : (ch | 32) >= 'a' && (ch | 32) <= 'f'
                          ? (ch | 32) - 'a' + 10 : -1;
                    if (v < 0 || ++digits > 6) FAIL("bad \\u{...} escape");
                    cp = cp << 4 | (unsigned long)v;
                }
                if (!digits || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF))
                    FAIL("\\u{%lX} is not a Unicode scalar value", cp);
                put_utf8(cp);
                continue;
            } else if (ch != '"' && ch != '\\') FAIL("unknown escape \\%c", ch < 0 ? ' ' : ch);
        }
        if (tok.len >= MAX_TEXT) FAIL("string longer than %d bytes", MAX_TEXT);
        tok.text[tok.len++] = (char)ch;
    }
    tok.text[tok.len] = 0;
}

static void next(void)
{
    int ch;
    for (;;) {                                /* whitespace and // comments */
        ch = peekc();
        if (ch == ' ' || ch == '\t' || ch == '\r' || ch == '\n') { getc_src(); continue; }
        if (ch == '/' && pos + 1 < src_len && src[pos + 1] == '/') {
            while (peekc() >= 0 && peekc() != '\n') getc_src();
            continue;
        }
        break;
    }
    tok.line = line;
    tok.col = col;
    tok.len = 0;
    tok.text[0] = 0;
    ch = getc_src();
    if (ch < 0) { tok.type = T_EOF; return; }
    if (ch == '{') { tok.type = T_LBRACE; return; }
    if (ch == '}') { tok.type = T_RBRACE; return; }
    if (ch == '"') { lex_string(); return; }
    if (ch == ':') { tok.type = T_COLON; return; }
    if (ch == '#') {                          /* #rgb, #rrggbb, #rrggbbaa */
        unsigned long v = 0;
        int n = 0;
        while (n < 9 && ((peekc() >= '0' && peekc() <= '9') || ((peekc() | 32) >= 'a' && (peekc() | 32) <= 'f'))) {
            int h = getc_src();
            v = v << 4 | (unsigned long)(h <= '9' ? h - '0' : (h | 32) - 'a' + 10);
            n++;
        }
        if (n == 3) v = ((v >> 8 & 15) * 0x110000ul) | ((v >> 4 & 15) * 0x1100ul) | ((v & 15) * 0x11ul) | 0xFF000000ul;
        else if (n == 6) v |= 0xFF000000ul;
        else if (n == 8) v = (v >> 8) | (v & 0xFFul) << 24;
        else FAIL("a color is #rgb, #rrggbb or #rrggbbaa");
        tok.type = T_COLOR;
        tok.color = v;
        return;
    }
    if (ch == '-' || (ch >= '0' && ch <= '9')) {
        int neg = ch == '-';
        long v = neg ? 0 : ch - '0';
        if (neg && !(peekc() >= '0' && peekc() <= '9')) FAIL("'-' must start a number");
        while (peekc() >= '0' && peekc() <= '9') {
            v = v * 10 + (getc_src() - '0');
            if (v > 32768) FAIL("number out of range");
        }
        tok.type = T_INT;
        tok.ival = neg ? -v : v;
        if (tok.ival > 32767) FAIL("number out of range");
        return;
    }
    if (ch == '_' || ((ch | 32) >= 'a' && (ch | 32) <= 'z')) {
        tok.type = T_IDENT;
        tok.text[tok.len++] = (char)ch;
        while ((ch = peekc()) == '_' || (ch >= '0' && ch <= '9') || ((ch | 32) >= 'a' && (ch | 32) <= 'z')) {
            if (tok.len >= 63) FAIL("identifier longer than 63 characters");
            tok.text[tok.len++] = (char)getc_src();
        }
        tok.text[tok.len] = 0;
        return;
    }
    FAIL("unexpected character '%c'", ch);
}

/* ---- parser helpers -------------------------------------------------------------- */

static int is(const char *kw) { return tok.type == T_IDENT && !strcmp(tok.text, kw); }

static const char *describe(void)
{
    static char buf[96];
    switch (tok.type) {
    case T_EOF:    return "the end of the file";
    case T_INT:    snprintf(buf, sizeof buf, "number %ld", tok.ival); return buf;
    case T_STR:    snprintf(buf, sizeof buf, "string \"%.40s\"", tok.text); return buf;
    case T_LBRACE: return "'{'";
    case T_RBRACE: return "'}'";
    case T_COLON:  return "':'";
    case T_COLOR:  return "a color";
    default:       snprintf(buf, sizeof buf, "'%.60s'", tok.text); return buf;
    }
}

static void expect(int type, const char *what)
{
    if (tok.type != type) FAIL("expected %s, got %s", what, describe());
    next();
}

static long number(long lo, long hi, const char *what)
{
    long v = tok.ival;
    if (tok.type != T_INT) FAIL("expected %s (a number), got %s", what, describe());
    if (v < lo || v > hi) FAIL("%s must be %ld..%ld", what, lo, hi);
    next();
    return v;
}

static const char *const keywords[] = {
    "shoji", "palette", "style", "window", "modal", "row", "column", "stack", "scroll", "tabs",
    "tab", "label", "button", "checkbox", "radio", "slider", "textfield", "dropdown", "list",
    "image", "spacer", "separator", "item", "size", "width", "height", "min", "max", "grow",
    "self", "padding", "gap", "align", "hidden", "fill", "start", "center", "end", "between",
    "stretch", "checked", "group", "value", "step", "password", "placeholder", "maxlen",
    "chars", "rows", "default", "cancel", "noresize", "disabled", "notab", "x", "y", "both",
    "radios", "horizontal", "bg", "fg", "accent", "border", "radius", "fontsize", "inset", "hover",
    "pressed", "font", "focus", "dialog", "theme", "repeat", NULL
};

static int is_keyword(const char *s)
{
    int k;
    for (k = 0; keywords[k]; k++) if (!strcmp(s, keywords[k])) return 1;
    return 0;
}

static uint32_t id_hash(const char *s)        /* FNV-1a, 31 bits, never 0: as sj_id_of */
{
    uint32_t h = 2166136261u;
    while (*s) h = (h ^ (uint8_t)*s++) * 16777619u;
    h &= 0x7FFFFFFFu;
    return h ? h : 1;
}

static void take_id(int i)
{
    int k;
    uint32_t h;
    if (tok.type != T_IDENT || is_keyword(tok.text)) FAIL("expected an ID, got %s", describe());
    if (rep_depth) {
        if (strlen(tok.text) > 48) FAIL("an ID in a repeat is at most 48 characters");
        for (k = 0; k < n_rep_ids && strcmp(rep_ids[k].name, tok.text); k++) {}
        if (k == n_rep_ids) { strcpy(rep_ids[k].name, tok.text); rep_ids[k].next = 0; n_rep_ids++; }
        snprintf(tok.text + strlen(tok.text), 8, "%d", rep_ids[k].next++);
    }
    h = id_hash(tok.text);
    for (k = 0; k < n_nodes; k++) {
        if (!id_names[k][0]) continue;
        if (!strcmp(id_names[k], tok.text)) FAIL("%s is used twice", tok.text);
        if ((uint32_t)nodes[k].id == h) FAIL("%s and %s have the same hash; rename one", tok.text, id_names[k]);
    }
    strcpy(id_names[i], tok.text);
    nodes[i].id = (int32_t)h;
    next();
}

/* Strings are stored once each, in order of first use. */
static uint16_t take_string(void)
{
    long off = 0;
    if (tok.type != T_STR) FAIL("expected a string, got %s", describe());
    if (!utf8_valid((const unsigned char *)tok.text, tok.len)) FAIL("invalid UTF-8 in a string");
    while (off < strings_len) {
        long n = (long)strlen(strings + off);
        if (n == tok.len && !memcmp(strings + off, tok.text, (size_t)n)) break;
        off += n + 1;
    }
    if (off == strings_len) {
        if (strings_len + tok.len + 1 > 0xFFFE) FAIL("too much text in one file");
        memcpy(strings + strings_len, tok.text, (size_t)tok.len + 1);
        strings_len += tok.len + 1;
    }
    next();
    return (uint16_t)off;
}

static const char *const unsupported[] = {
    "palette", "stack", "group", NULL
};

static void not_yet(void)
{
    int k;
    for (k = 0; unsupported[k]; k++)
        if (is(unsupported[k])) FAIL("'%s' is not supported yet", tok.text);
    if (is("modal")) FAIL("a modal is written 'dialog ID \"Title\" { ... }' after the window");
}

/* ---- nodes ---------------------------------------------------------------------- */

typedef struct props {
    unsigned seen;                            /* one bit per property: each at most once */
    int minmax[4], has_minmax;
    int range[4], n_range;                    /* slider: min max step [value] */
    int value, has_value;                     /* radio */
    int rows;                                 /* list */
    int maxlen, chars;                        /* text field */
    int style;                                /* 0, 1 + built-in, or -(1 + user style) */
} props;

static const char *const builtin_styles[] = { "primary", "danger", "flat", "muted", "title" };

static int find_style(const char *name)       /* as props.style */
{
    int k;
    for (k = 0; k < n_ustyles; k++) if (!strcmp(ustyles[k].name, name)) return -(1 + k);
    for (k = 0; k < 5; k++) if (!strcmp(builtin_styles[k], name)) return 1 + SJ_STYLE_PRIMARY + k - 1;
    return 0;
}

static void once(props *p, unsigned bit, const char *name)
{
    if (p->seen & bit) FAIL("'%s' given twice", name);
    p->seen |= bit;
}

static int cross_value(void)
{
    int v = is("start") ? SJ_A_START : is("center") ? SJ_A_CENTER : is("end") ? SJ_A_END
          : is("stretch") ? SJ_A_STRETCH : 0;
    if (!v) FAIL("expected start, center, end or stretch, got %s", describe());
    next();
    return v;
}

static int16_t dim(const char *what)
{
    if (is("fill")) { next(); return SJ_FILL; }
    return (int16_t)number(0, 8000, what);
}

/* One property of node i if the current token is one; 0 otherwise. */
static int property(int i, props *p)
{
    sj_node_desc *d = &nodes[i];
    int kind = d->kind, box = kind == SJ_K_WINDOW || kind == SJ_K_ROW || kind == SJ_K_COLUMN ||
                                  kind == SJ_K_TAB || kind == SJ_K_RADIOGROUP ||
                                  kind == SJ_K_DIALOG;
    if (tok.type != T_IDENT) return 0;
    if (kind == SJ_K_SCROLL && (is("x") || is("y") || is("both"))) {
        once(p, 1u << 20, "x, y or both");
        d->flags |= is("x") ? SJ_F_SCROLL_X : is("y") ? SJ_F_SCROLL_Y : SJ_F_SCROLL_X | SJ_F_SCROLL_Y;
        next();
        return 1;
    }
    if (kind == SJ_K_RADIOGROUP && is("horizontal")) {
        once(p, 1u << 20, "horizontal");
        d->flags |= SJ_F_ROW;
        next();
        return 1;
    }
    if (kind == SJ_K_RADIO && is("value")) {
        once(p, 1u << 20, "value");
        next();
        p->value = (int)number(-32768, 32767, "a radio value");
        p->has_value = 1;
        return 1;
    }
    if (kind == SJ_K_LIST && is("rows")) {
        once(p, 1u << 20, "rows");
        next();
        p->rows = (int)number(1, 255, "rows");
        return 1;
    }
    if (kind == SJ_K_SLIDER && (is("min") || is("max") || is("step") || is("value"))) {
        int k = is("min") ? 0 : is("max") ? 1 : is("step") ? 2 : 3;
        once(p, 1u << (16 + k), tok.text);
        next();
        p->range[k] = (int)number(-32768, 32767, "a slider value");
        if (k == 3 && p->n_range < 4) p->n_range = 4;
        return 1;
    }
    if (is("size")) {
        once(p, 1u << 0, "size");
        next();
        d->w = dim("the width");
        d->h = dim("the height");
    } else if (is("width") || is("height")) {
        int w = is("width");
        once(p, w ? 1u << 0 : 1u << 1, tok.text);
        next();
        if (w) d->w = dim("the width"); else d->h = dim("the height");
    } else if (is("min") || is("max")) {
        int k = is("min") ? 0 : 2;
        once(p, 1u << (2 + k / 2), tok.text);
        next();
        p->minmax[k] = (int)number(0, 8000, "a width");
        p->minmax[k + 1] = (int)number(0, 8000, "a height");
        p->has_minmax = 1;
    } else if (is("grow")) {
        once(p, 1u << 4, "grow");
        next();
        d->grow = (uint8_t)number(0, 255, "grow");
    } else if (is("self")) {
        once(p, 1u << 5, "self");
        next();
        d->flags |= SJ_F_SELF(cross_value());
    } else if (is("hidden") || is("disabled") || is("notab")) {
        unsigned f = is("hidden") ? SJ_F_HIDDEN : is("disabled") ? SJ_F_DISABLED : SJ_F_NOTAB;
        once(p, 1u << (6 + (f == SJ_F_DISABLED) + 2 * (f == SJ_F_NOTAB)), tok.text);
        next();
        d->flags |= (uint16_t)f;
    } else if (is("style")) {
        once(p, 1u << 9, "style");
        next();
        if (tok.type != T_IDENT || !(p->style = find_style(tok.text)))
            FAIL("unknown style %s (define it above, or built in: primary, danger, flat, muted, title)",
                 describe());
        if (p->style < 0) ustyles[-p->style - 1].used = 1;
        next();
    } else if (box && is("padding")) {
        int v[4], n = 0;
        once(p, 1u << 10, "padding");
        next();
        while (n < 4 && tok.type == T_INT) v[n++] = (int)number(0, 255, "padding");
        if (n == 0 || n == 3) FAIL("padding takes 1, 2 or 4 numbers");
        if (n == 1) v[1] = v[2] = v[3] = v[0];
        if (n == 2) { v[2] = v[0]; v[3] = v[1]; }
        for (n = 0; n < 4; n++) d->pad[n] = (uint8_t)v[n];
    } else if (box && is("gap")) {
        once(p, 1u << 11, "gap");
        next();
        d->gap = (uint8_t)number(0, 255, "gap");
    } else if (box && is("align")) {
        int main_v, cross_v = 0;
        once(p, 1u << 12, "align");
        next();
        main_v = is("start") ? SJ_A_START : is("center") ? SJ_A_CENTER : is("end") ? SJ_A_END
               : is("between") ? SJ_A_BETWEEN : 0;
        if (!main_v) FAIL("expected start, center, end or between, got %s", describe());
        next();
        if (is("start") || is("center") || is("end") || is("stretch")) cross_v = cross_value();
        d->align = SJ_AL(main_v, cross_v);
    } else if (kind == SJ_K_WINDOW && is("theme")) {
        once(p, 1u << 20, "theme");
        next();
        if (is("dark")) d->flags |= SJ_F_DARK;
        else if (!is("light")) FAIL("expected light or dark, got %s", describe());
        next();
    } else if (kind == SJ_K_WINDOW && is("noresize")) {
        once(p, 1u << 13, "noresize");
        next();
        d->flags |= SJ_F_NORESIZE;
    } else if (kind == SJ_K_BUTTON && (is("default") || is("cancel"))) {
        once(p, is("default") ? 1u << 14 : 1u << 15, tok.text);
        d->flags |= is("default") ? SJ_F_DEFAULT : SJ_F_CANCEL;
        next();
    } else if ((kind == SJ_K_CHECKBOX || kind == SJ_K_RADIO) && is("checked")) {
        once(p, 1u << 14, "checked");
        next();
        d->flags |= SJ_F_CHECKED;
    } else if (kind == SJ_K_TEXTFIELD && (is("maxlen") || is("chars"))) {
        int m = is("maxlen");
        once(p, m ? 1u << 21 : 1u << 22, tok.text);
        next();
        if (m) p->maxlen = (int)number(1, 0xFFFE, "maxlen");
        else p->chars = (int)number(1, 32767, "chars");
    } else if (kind == SJ_K_TEXTFIELD && is("password")) {
        once(p, 1u << 23, "password");
        next();
        d->flags |= SJ_F_PASSWORD;
    } else if ((kind == SJ_K_TEXTFIELD || kind == SJ_K_LIST || kind == SJ_K_DROPDOWN) && is("placeholder")) {
        once(p, 1u << 14, "placeholder");
        next();
        d->text = take_string();
    } else {
        return 0;
    }
    return 1;
}

/* The node's style: built-in theme, then `style <kind>`, then its own `style`. */
static void resolve_style(int i, props *p)
{
    sj_node_desc *d = &nodes[i];
    sj_style_desc s;
    int ks = kind_style[d->kind], choice = p->style, k;
    if (!choice && d->kind == SJ_K_BUTTON && (d->flags & SJ_F_DEFAULT)) choice = find_style("primary");
    if (!ks && choice >= 0) { d->style = (uint8_t)choice; return; }
    memset(&s, 0, sizeof s);
    if (ks) { s = ustyles[ks - 1].d; ustyles[ks - 1].used = 1; }
    if (choice > 0) s.base = (uint8_t)choice;
    if (choice < 0) {
        const sj_style_desc *u = &ustyles[-choice - 1].d;
        unsigned m = u->set;
        if (u->base) s.base = u->base;
        if (m & SJ_S_BG) s.bg = u->bg;
        if (m & SJ_S_FG) s.fg = u->fg;
        if (m & SJ_S_ACCENT) s.accent = u->accent;
        if (m & SJ_S_BORDER) s.border = u->border;
        if (m & SJ_S_BORDER_W) s.border_w = u->border_w;
        if (m & SJ_S_HOVER) s.bg_hover = u->bg_hover;
        if (m & SJ_S_PRESS) s.bg_press = u->bg_press;
        if (m & SJ_S_FONT_SIZE) s.font_size = u->font_size;
        if (m & SJ_S_PAD) { s.pad_x = u->pad_x; s.pad_y = u->pad_y; }
        if (m & SJ_S_RADIUS) s.radius = u->radius;
        s.set = (uint16_t)(s.set | m);
    }
    for (k = 0; k < n_out; k++) if (!memcmp(&out_styles[k], &s, sizeof s)) break;
    if (k == n_out) {
        if (n_out == MAX_STYLES) FAIL("more than %d style combinations", MAX_STYLES);
        out_styles[n_out++] = s;
    }
    d->style = (uint8_t)(SJ_STYLE_COUNT + k);
}

static unsigned long color(void)
{
    unsigned long v = tok.color;
    if (tok.type != T_COLOR) FAIL("expected a color (#rgb, #rrggbb or #rrggbbaa), got %s", describe());
    next();
    return v;
}

/* style NAME [: BASE] { bg fg accent border radius fontsize inset hover{bg} pressed{bg} } */
static void style_def(void)
{
    static const char *const kinds[] = { "label", "button", "checkbox", "radio", "slider", "textfield",
                                         "list", "dropdown", "tabs", "window", NULL };
    static const int kind_ids[] = { SJ_K_LABEL, SJ_K_BUTTON, SJ_K_CHECKBOX, SJ_K_RADIO, SJ_K_SLIDER,
                                    SJ_K_TEXTFIELD, SJ_K_LIST, SJ_K_DROPDOWN, SJ_K_TABS, SJ_K_WINDOW };
    ustyle *u;
    int k, b;
    next();
    if (tok.type != T_IDENT) FAIL("expected a style name, got %s", describe());
    for (k = 0; k < n_ustyles; k++) if (!strcmp(ustyles[k].name, tok.text)) FAIL("style %s is defined twice", tok.text);
    if (n_ustyles == MAX_STYLES) FAIL("more than %d styles", MAX_STYLES);
    u = &ustyles[n_ustyles];
    memset(u, 0, sizeof *u);
    strcpy(u->name, tok.text);
    u->line = tok.line;
    u->col = tok.col;
    b = find_style(tok.text);                 /* `style primary` starts from the built-in */
    if (b > 0) u->d.base = (uint8_t)b;
    for (k = 0; kinds[k]; k++)
        if (!strcmp(kinds[k], tok.text)) kind_style[kind_ids[k]] = n_ustyles + 1;
    next();
    if (tok.type == T_COLON) {
        next();
        if (tok.type != T_IDENT || !(b = find_style(tok.text)))
            FAIL("unknown base style %s", describe());
        if (b > 0) u->d.base = (uint8_t)b;
        else { u->d = ustyles[-b - 1].d; ustyles[-b - 1].used = 1; }
        next();
    }
    expect(T_LBRACE, "'{'");
    {
        unsigned seen = 0;
        while (tok.type != T_RBRACE) {
            unsigned bit;
            if (tok.type == T_EOF) FAIL("missing '}'");
            if (tok.type != T_IDENT) FAIL("expected a style property, got %s", describe());
            bit = is("bg") ? SJ_S_BG : is("fg") ? SJ_S_FG : is("accent") ? SJ_S_ACCENT
                : is("border") ? SJ_S_BORDER : is("radius") ? SJ_S_RADIUS : is("fontsize") ? SJ_S_FONT_SIZE
                : is("inset") ? SJ_S_PAD : is("hover") ? SJ_S_HOVER : is("pressed") ? SJ_S_PRESS : 0;
            if (!bit) {
                if (is("font") || is("focus") || is("disabled")) FAIL("'%s' in a style is not supported yet", tok.text);
                FAIL("expected a style property (bg fg accent border radius fontsize inset hover pressed), got %s",
                     describe());
            }
            if (seen & bit) FAIL("'%s' given twice", tok.text);
            seen |= bit;
            u->d.set = (uint16_t)(u->d.set | bit);
            next();
            switch (bit) {
            case SJ_S_BG: u->d.bg = (uint32_t)color(); break;
            case SJ_S_FG: u->d.fg = (uint32_t)color(); break;
            case SJ_S_ACCENT: u->d.accent = (uint32_t)color(); break;
            case SJ_S_BORDER:
                u->d.border = (uint32_t)color();
                if (tok.type == T_INT) {
                    u->d.border_w = (uint8_t)number(0, 255, "the border width");
                    u->d.set |= SJ_S_BORDER_W;
                }
                break;
            case SJ_S_RADIUS: u->d.radius = (uint8_t)number(0, 255, "radius"); break;
            case SJ_S_FONT_SIZE: u->d.font_size = (uint8_t)number(1, 255, "fontsize"); break;
            case SJ_S_PAD:
                u->d.pad_y = (uint8_t)number(0, 255, "inset");
                u->d.pad_x = tok.type == T_INT ? (uint8_t)number(0, 255, "inset") : u->d.pad_y;
                break;
            default:                          /* hover / pressed { bg COLOR } */
                expect(T_LBRACE, "'{'");
                if (!is("bg")) FAIL("only bg can change on %s", bit == SJ_S_HOVER ? "hover" : "pressed");
                next();
                if (bit == SJ_S_HOVER) u->d.bg_hover = (uint32_t)color();
                else u->d.bg_press = (uint32_t)color();
                if (tok.type != T_RBRACE) FAIL("expected '}', got %s", describe());
                next();
                break;
            }
        }
        next();
    }
    if (!strcmp(u->name, "window") && (u->d.set & ~SJ_S_BG))
        fail(u->line, u->col, "only bg applies to the window (for dark colors: window { theme dark })");
    n_ustyles++;
}

/* After the properties: min/max and the kind's values go to the arg pool. */
static void finish_props(int i, props *p)
{
    sj_node_desc *d = &nodes[i];
    int k;
    d->args = (uint16_t)n_args;
    if (p->has_minmax) {
        d->flags |= SJ_F_MINMAX;
        for (k = 0; k < 4; k++) args[n_args++] = p->minmax[k];
    }
    if (d->kind == SJ_K_SLIDER) {
        if (p->range[0] >= p->range[1]) FAIL("the slider's min must be below its max");
        if (p->range[2] < 1) FAIL("the slider's step must be at least 1");
        if (p->n_range == 4 && (p->range[3] < p->range[0] || p->range[3] > p->range[1]))
            FAIL("the slider's value must be within min..max");
        for (k = 0; k < p->n_range; k++) args[n_args++] = p->range[k];
    }
    if (d->kind == SJ_K_RADIO && p->has_value) args[n_args++] = p->value;
    if (d->kind == SJ_K_LIST) args[n_args++] = p->rows ? p->rows : 5;
    if (d->kind == SJ_K_TEXTFIELD && (p->maxlen || p->chars)) {
        args[n_args++] = p->maxlen;
        if (p->chars) args[n_args++] = p->chars;
    }
    resolve_style(i, p);
    d->nargs = (uint8_t)(n_args - d->args);
    if (!d->nargs) d->args = 0;
}

static int new_node(int kind, int parent)
{
    sj_node_desc *d;
    if (n_nodes >= MAX_NODES) FAIL("more than %d widgets", MAX_NODES);
    d = &nodes[n_nodes];
    memset(d, 0, sizeof *d);
    d->kind = (uint8_t)kind;
    d->parent = (uint16_t)parent;
    d->text = 0xFFFF;
    d->w = d->h = SJ_AUTO;
    return n_nodes++;
}

static int is_property(const char *s)
{
    static const char *const names[] = { "size", "width", "height", "min", "max", "grow", "self",
        "hidden", "disabled", "notab", "style", "padding", "gap", "align", "noresize", "default",
        "cancel", "checked", "placeholder", "step", "value", "rows", "x", "y", "both", "horizontal",
        "maxlen", "chars", "password", "theme", NULL };
    int k;
    if (tok.type != T_IDENT) return 0;
    for (k = 0; names[k]; k++) if (!strcmp(s, names[k])) return 1;
    return 0;
}

static void children(int i, int depth);

static int radio_value(int r, int place)       /* as the core reads it */
{
    unsigned a = (nodes[r].flags & SJ_F_MINMAX) ? 4u : 0u;
    return nodes[r].nargs > a ? (int)args[nodes[r].args + a] : place;
}

/* Distinct values, at most one checked. */
static void check_radios(int g)
{
    int a, b, checked = 0, k = 0;
    for (a = g + 1; a < nodes[g].end; a = nodes[a].end, k++) {
        int va = radio_value(a, k), kb = 0;
        if (nodes[a].flags & SJ_F_CHECKED) checked++;
        for (b = g + 1; b < a; b = nodes[b].end, kb++) {
            int vb = radio_value(b, kb);
            if (va == vb) FAIL("two radios in %s have the value %d", id_names[g], va);
        }
    }
    if (checked > 1) FAIL("more than one radio in %s is checked", id_names[g]);
}

static void node(int parent, int depth)
{
    int i, kind;
    props p;
    memset(&p, 0, sizeof p);
    p.range[1] = 100;
    p.range[2] = 1;
    p.n_range = 3;
    not_yet();
    kind = is("column") ? SJ_K_COLUMN : is("row") ? SJ_K_ROW : is("label") ? SJ_K_LABEL
         : is("button") ? SJ_K_BUTTON : is("checkbox") ? SJ_K_CHECKBOX : is("slider") ? SJ_K_SLIDER
         : is("textfield") ? SJ_K_TEXTFIELD : is("spacer") ? SJ_K_SPACER
         : is("radios") ? SJ_K_RADIOGROUP : is("radio") ? SJ_K_RADIO : is("separator") ? SJ_K_SEPARATOR
         : is("scroll") ? SJ_K_SCROLL : is("list") ? SJ_K_LIST : is("dropdown") ? SJ_K_DROPDOWN
         : is("tabs") ? SJ_K_TABS : is("tab") ? SJ_K_TAB : is("image") ? SJ_K_IMAGE : -1;
    if (kind < 0) FAIL(is("item") ? "'item' belongs in a list or dropdown" : "expected a widget, got %s",
                       describe());
    if ((kind == SJ_K_RADIO) != (parent >= 0 && nodes[parent].kind == SJ_K_RADIOGROUP))
        FAIL(kind == SJ_K_RADIO ? "a radio belongs in radios { }" : "radios { } holds only radio");
    if ((kind == SJ_K_TAB) != (parent >= 0 && nodes[parent].kind == SJ_K_TABS))
        FAIL(kind == SJ_K_TAB ? "a tab belongs in tabs { }" : "tabs { } holds only tab");
    if (parent >= 0 && nodes[parent].kind == SJ_K_SCROLL && parent + 1 != n_nodes)
        FAIL("a scroll holds one widget; put a column in it for more");
    if (depth >= MAX_DEPTH) FAIL("nested more than %d deep", MAX_DEPTH);
    i = new_node(kind, parent);
    next();
    switch (kind) {
    case SJ_K_TAB:
        nodes[i].text = take_string();
        /* fall through */
    case SJ_K_COLUMN:
    case SJ_K_ROW:
    case SJ_K_SCROLL:
        if (tok.type == T_IDENT && !is_keyword(tok.text)) take_id(i);
        while (property(i, &p)) {}
        expect(T_LBRACE, "'{'");
        while (property(i, &p)) {}
        if (kind == SJ_K_SCROLL && !(nodes[i].flags & (SJ_F_SCROLL_X | SJ_F_SCROLL_Y)))
            nodes[i].flags |= SJ_F_SCROLL_Y;
        finish_props(i, &p);
        children(i, depth);
        if (kind == SJ_K_SCROLL && nodes[i].end == i + 1) FAIL("a scroll needs a widget inside");
        return;
    case SJ_K_RADIOGROUP:
    case SJ_K_TABS:
        take_id(i);
        while (property(i, &p)) {}
        expect(T_LBRACE, "'{'");
        while (property(i, &p)) {}
        finish_props(i, &p);
        children(i, depth);
        if (kind == SJ_K_RADIOGROUP) check_radios(i);
        if (nodes[i].end == i + 1) FAIL("%s needs at least one %s", kind == SJ_K_TABS ? "tabs" : "radios",
                                         kind == SJ_K_TABS ? "tab" : "radio");
        return;
    case SJ_K_LIST:
    case SJ_K_DROPDOWN: {
        int first;
        take_id(i);
        while (property(i, &p)) {}
        finish_props(i, &p);
        first = n_args;
        if (tok.type == T_LBRACE) {           /* { item "..." ... } */
            next();
            while (tok.type != T_RBRACE) {
                if (!is("item")) FAIL("expected item or '}', got %s", describe());
                next();
                if (n_args - nodes[i].args >= 250) FAIL("more than 250 items; bind them with sj_bind_items");
                args[n_args++] = take_string();
            }
            next();
        }
        if (n_args > first && !nodes[i].nargs) nodes[i].args = (uint16_t)first;
        nodes[i].nargs = (uint8_t)(n_args - nodes[i].args);
        nodes[i].end = (uint16_t)n_nodes;
        return;
    }
    case SJ_K_RADIO:
        if (tok.type == T_IDENT && !is_keyword(tok.text)) take_id(i);
        nodes[i].text = take_string();
        break;
    case SJ_K_IMAGE:
        take_id(i);
        break;
    case SJ_K_LABEL:
        if (tok.type == T_IDENT && !is_keyword(tok.text)) take_id(i);
        nodes[i].text = take_string();
        break;
    case SJ_K_BUTTON:
    case SJ_K_CHECKBOX:
        take_id(i);
        nodes[i].text = take_string();
        break;
    case SJ_K_SLIDER:
    case SJ_K_TEXTFIELD:
        take_id(i);
        break;
    case SJ_K_SPACER:
        nodes[i].grow = 1;
        break;
    }
    while (property(i, &p)) {}
    finish_props(i, &p);
    nodes[i].end = (uint16_t)n_nodes;
}

static void items(int i, int depth);

/* repeat N { ... }: the block N times, read again each time */
static void repeat(int i, int depth)
{
    static token at[MAX_DEPTH];
    long n, k, save_pos;
    int save_line, save_col, first;
    next();
    n = number(1, MAX_NODES, "the repeat count");
    if (rep_depth >= MAX_DEPTH) FAIL("repeats nested more than %d deep", MAX_DEPTH);
    expect(T_LBRACE, "'{'");
    if (tok.type == T_RBRACE) FAIL("a repeat needs widgets inside");
    at[rep_depth] = tok;
    save_pos = pos; save_line = line; save_col = col;
    first = n_nodes;
    rep_depth++;
    for (k = 0; k < n; k++) {
        tok = at[rep_depth - 1];
        pos = save_pos; line = save_line; col = save_col;
        items(i, depth);
        if (n_nodes == first) FAIL("a repeat needs widgets inside");
    }
    rep_depth--;
    next();
}

static void items(int i, int depth)
{
    while (tok.type != T_RBRACE) {
        if (tok.type == T_EOF) FAIL("missing '}'");
        if (is_property(tok.text)) FAIL("'%s' must come before the widgets in the block", tok.text);
        if (is("repeat")) repeat(i, depth);
        else node(i, depth + 1);
    }
}

static void children(int i, int depth)
{
    items(i, depth);
    next();
    nodes[i].end = (uint16_t)n_nodes;
}

static void parse(void)
{
    int windows = 0;
    n_nodes = n_args = n_ustyles = n_out = 0;
    strings_len = 0;
    pos = src_len >= 3 && !memcmp(src, "\xEF\xBB\xBF", 3) ? 3 : 0;
    line = col = 1;
    memset(kind_style, 0, sizeof kind_style);
    memset(id_names, 0, sizeof id_names);
    n_rep_ids = rep_depth = 0;
    if (!utf8_valid((const unsigned char *)src, src_len)) fail(1, 1, "the file is not valid UTF-8");
    next();
    if (is("shoji")) {
        next();
        if (number(0, 32767, "the format version") != 1) fail(1, 1, "unknown format version");
    }
    while (tok.type != T_EOF) {
        if (is("window")) {
            props p;
            int i;
            if (windows++) FAIL("only one window per file");
            memset(&p, 0, sizeof p);
            i = new_node(SJ_K_WINDOW, 0xFFFF);
            next();
            if (tok.type == T_STR) nodes[i].text = take_string();
            expect(T_LBRACE, "'{'");
            while (property(i, &p)) {}
            finish_props(i, &p);
            children(i, 0);
        } else if (is("dialog")) {
            props p;
            int i;
            if (!windows) FAIL("dialogs come after the window");
            memset(&p, 0, sizeof p);
            i = new_node(SJ_K_DIALOG, 0);       /* the window's last children, hidden */
            next();
            take_id(i);
            if (tok.type == T_STR) nodes[i].text = take_string();
            expect(T_LBRACE, "'{'");
            while (property(i, &p)) {}
            if (!(p.seen & (1u << 10))) memset(nodes[i].pad, 16, sizeof nodes[i].pad);
            if (!(p.seen & (1u << 11))) nodes[i].gap = 12;
            nodes[i].flags |= SJ_F_HIDDEN;
            finish_props(i, &p);
            children(i, 0);
            nodes[0].end = (uint16_t)n_nodes;
        } else if (is("style")) {
            if (windows) FAIL("styles must come before the window");
            style_def();
        } else {
            not_yet();
            FAIL("expected %s, got %s", windows ? "'dialog'" : "'window'", describe());
        }
    }
    if (!windows) fail(line, col, "no window in the file");
    if (!sj2c_quiet) {
        int k;
        for (k = 0; k < n_ustyles; k++)
            if (!ustyles[k].used)
                fprintf(stderr, "%s:%d:%d: warning: style %s is never used\n", path, ustyles[k].line,
                        ustyles[k].col, ustyles[k].name);
    }
}

/* ---- output ------------------------------------------------------------------------ */

#ifndef SJ2C_NO_MAIN

static void put_flags(FILE *f, unsigned fl)
{
    static const struct { unsigned bit; const char *name; } names[] = {
        { SJ_F_HIDDEN, "SJ_F_HIDDEN" }, { SJ_F_DISABLED, "SJ_F_DISABLED" },
        { SJ_F_MINMAX, "SJ_F_MINMAX" }, { SJ_F_CHECKED, "SJ_F_CHECKED" },
        { SJ_F_DEFAULT, "SJ_F_DEFAULT" }, { SJ_F_CANCEL, "SJ_F_CANCEL" },
        { SJ_F_NOTAB, "SJ_F_NOTAB" }, { SJ_F_NORESIZE, "SJ_F_NORESIZE" },
        { SJ_F_SCROLL_X, "SJ_F_SCROLL_X" }, { SJ_F_SCROLL_Y, "SJ_F_SCROLL_Y" }, { SJ_F_ROW, "SJ_F_ROW" },
        { SJ_F_PASSWORD, "SJ_F_PASSWORD" }, { SJ_F_DARK, "SJ_F_DARK" },
    };
    const char *sep = "";
    unsigned k;
    if (!fl) { fputs("0", f); return; }
    for (k = 0; k < sizeof names / sizeof names[0]; k++)
        if (fl & names[k].bit) { fprintf(f, "%s%s", sep, names[k].name); sep = "|"; }
    if (fl >> 8 & 7u) fprintf(f, "%sSJ_F_SELF(%u)", sep, fl >> 8 & 7u);
}

static const char *num(unsigned v)            /* 0xFFFF reads as "none" */
{
    static char buf[4][8];
    static int k;
    k = (k + 1) & 3;
    if (v == 0xFFFF) return "0xFFFF";
    snprintf(buf[k], sizeof buf[k], "%u", v);
    return buf[k];
}

static int by_name(const void *a, const void *b)
{
    return strcmp(id_names[*(const int *)a], id_names[*(const int *)b]);
}

static void emit(FILE *f, const char *prefix, const char *name)
{
    static const char *const kinds[] = { "SJ_K_WINDOW", "SJ_K_COLUMN", "SJ_K_ROW", "SJ_K_SPACER",
        "SJ_K_LABEL", "SJ_K_BUTTON", "SJ_K_CHECKBOX", "SJ_K_SLIDER", "SJ_K_TEXTFIELD", "SJ_K_RADIOGROUP",
        "SJ_K_RADIO", "SJ_K_SEPARATOR", "SJ_K_SCROLL", "SJ_K_LIST", "SJ_K_DROPDOWN", "SJ_K_TABS", "SJ_K_TAB",
        "SJ_K_IMAGE", "SJ_K_DIALOG" };
    static int order[MAX_NODES];
    char guard[128];
    int i, k, n_ids = 0;
    long off;
    for (k = 0; prefix[k] && k < 120; k++)
        guard[k] = (char)(prefix[k] >= 'a' && prefix[k] <= 'z' ? prefix[k] - 32 : prefix[k]);
    strcpy(guard + k, "_SJ_H");

    fprintf(f, "/* Generated by sj2c from %s. Do not edit. */\n#ifndef %s\n#define %s\n\n",
            name, guard, guard);
    for (i = 0; i < n_nodes; i++) if (id_names[i][0]) order[n_ids++] = i;
    qsort(order, (size_t)n_ids, sizeof order[0], by_name);
    if (n_ids) {
        fputs("enum {\n", f);
        for (k = 0; k < n_ids; k++)
            fprintf(f, "    %s = 0x%08x%s\n", id_names[order[k]], (unsigned)nodes[order[k]].id,
                    k + 1 < n_ids ? "," : "");
        fputs("};\n\n", f);
    }
    for (k = 0; k < n_rep_ids; k++) {         /* static const int t[] = T_IDS; */
        int j;
        fprintf(f, "#define %s_COUNT %d\n#define %s_IDS {", rep_ids[k].name, rep_ids[k].next, rep_ids[k].name);
        for (j = 0; j < rep_ids[k].next; j++) fprintf(f, "%s%s%d", j ? ", " : " ", rep_ids[k].name, j);
        fputs(" }\n", f);
        if (k + 1 == n_rep_ids) fputc('\n', f);
    }

    fprintf(f, "static const char %s_strings[] =", prefix);
    if (!strings_len) fputs(" \"\"", f);
    for (off = 0; off < strings_len; off += (long)strlen(strings + off) + 1) {
        const unsigned char *s = (const unsigned char *)strings + off;
        fputs("\n    \"", f);
        for (; *s; s++) {
            if (*s == '"' || *s == '\\') fprintf(f, "\\%c", *s);
            else if (*s < 0x20 || *s >= 0x7F) fprintf(f, "\\%03o", *s);
            else fputc(*s, f);
        }
        fputs(off + (long)strlen(strings + off) + 1 < strings_len ? "\\0\"" : "\"", f);
    }
    fputs(";\n\n", f);

    fprintf(f, "static const int32_t %s_args[] = {", prefix);
    for (k = 0; k < n_args; k++) fprintf(f, "%s%d", k ? ", " : " ", (int)args[k]);
    fputs(n_args ? " };\n\n" : " 0 };\n\n", f);

    fprintf(f, "static const sj_node_desc %s_nodes[] = {\n", prefix);
    for (i = 0; i < n_nodes; i++) {
        const sj_node_desc *d = &nodes[i];
        fprintf(f, "    /* %2d */ {%s, %d, %d, %d, ", i, kinds[d->kind], d->style, d->grow, d->align);
        put_flags(f, d->flags);
        fprintf(f, ", %d, %s, %s, %s, %d, %d, {%d, %d, %d, %d}, %d, %d, %d},\n",
                d->end, num(d->parent), num(d->text), id_names[i][0] ? id_names[i] : "0", d->w, d->h,
                d->pad[0], d->pad[1], d->pad[2], d->pad[3], d->gap, d->nargs, d->args);
    }
    fputs("};\n\n", f);
    if (n_out) {
        fprintf(f, "static const sj_style_desc %s_styles[] = {\n", prefix);
        for (k = 0; k < n_out; k++) {
            const sj_style_desc *s = &out_styles[k];
            fprintf(f, "    /* %d */ {%d, %d, %d, %d, %d, %d, 0x%x, 0x%08lx, 0x%08lx, 0x%08lx, 0x%08lx, 0x%08lx, 0x%08lx},\n",
                    SJ_STYLE_COUNT + k, s->base, s->font_size, s->pad_x, s->pad_y, s->radius, s->border_w,
                    (unsigned)s->set, (unsigned long)s->bg, (unsigned long)s->bg_hover, (unsigned long)s->bg_press,
                    (unsigned long)s->fg, (unsigned long)s->border, (unsigned long)s->accent);
        }
        fputs("};\n\n", f);
    }
    fprintf(f, "static const sj_layout_static %s_layout = {\n"
               "    SJ_FORMAT_VERSION, %d, %d, %s_nodes, %s_args, %s_strings, sizeof %s_strings,\n",
            prefix, n_nodes, n_args, prefix, prefix, prefix, prefix);
    if (n_out) fprintf(f, "    %s_styles, %d\n};\n\n#endif\n", prefix, n_out);
    else fputs("    NULL, 0\n};\n\n#endif\n", f);
}

#endif

/* Parses text of len bytes, named name in errors: 1 ok, 0 error (printed to stderr). */
static int sj2c_parse(const char *name, const char *text, long len)
{
    jmp_buf jb;
    path = name;
    src = text;
    src_len = len;
    sj2c_on_error = &jb;
    if (setjmp(jb)) { sj2c_on_error = NULL; return 0; }
    parse();
    sj2c_on_error = NULL;
    return 1;
}

static char *read_file(const char *p, long *len)
{
    FILE *f = fopen(p, "rb");
    char *buf;
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    *len = ftell(f);
    fseek(f, 0, SEEK_SET);
    buf = (char *)malloc((size_t)*len + 1);
    if (buf && fread(buf, 1, (size_t)*len, f) != (size_t)*len) { free(buf); buf = NULL; }
    fclose(f);
    return buf;
}

#ifndef SJ2C_NO_MAIN
static int usage(void)
{
    fputs("usage: sj2c [-o out.h] [--prefix name] [--check] file.sj\n", stderr);
    return 2;
}

int main(int argc, char **argv)
{
    const char *out = NULL, *base, *file = NULL;
    char *text;
    long len;
    char prefix[64], outbuf[1024];
    int k, check = 0, explicit_prefix = 0;
    FILE *f;
    for (k = 1; k < argc; k++) {
        if (!strcmp(argv[k], "-o") && k + 1 < argc) out = argv[++k];
        else if (!strcmp(argv[k], "--prefix") && k + 1 < argc) {
            snprintf(prefix, sizeof prefix, "%s", argv[++k]);
            explicit_prefix = 1;
        }
        else if (!strcmp(argv[k], "--check")) check = 1;
        else if (argv[k][0] == '-' || file) return usage();
        else file = argv[k];
    }
    if (!file) return usage();
    path = file;
    text = read_file(path, &len);
    if (!text) { fprintf(stderr, "sj2c: cannot read %s\n", path); return 2; }
    if (!sj2c_parse(path, text, len)) return 1;
    if (check) return 0;

    base = strrchr(path, '/') ? strrchr(path, '/') + 1 : path;
    if (!explicit_prefix) {                   /* "my-form.sj" -> my_form */
        for (k = 0; base[k] && base[k] != '.' && k < 63; k++) {
            char ch = base[k];
            prefix[k] = (ch >= '0' && ch <= '9') || ((ch | 32) >= 'a' && (ch | 32) <= 'z') ? ch : '_';
        }
        prefix[k] = 0;
        if (!k || (prefix[0] >= '0' && prefix[0] <= '9')) { fputs("sj2c: give --prefix\n", stderr); return 2; }
    }
    if (!out) { snprintf(outbuf, sizeof outbuf, "%s.h", path); out = outbuf; }
    f = strcmp(out, "-") ? fopen(out, "wb") : stdout;
    if (!f) { fprintf(stderr, "sj2c: cannot write %s\n", out); return 2; }
    emit(f, prefix, base);
    if (f != stdout && fclose(f)) { fprintf(stderr, "sj2c: cannot write %s\n", out); return 2; }
    return 0;
}
#endif
