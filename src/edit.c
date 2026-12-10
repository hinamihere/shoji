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
