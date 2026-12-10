/* Context, memory, tree, binding, events, input dispatch and the loop. */

/* ---- small helpers -------------------------------------------------------- */

static int16_t sj__c16(int v)
{
    return (int16_t)(v < -32768 ? -32768 : v > 32767 ? 32767 : v);
}

/* logical px -> physical px */
static int sj__px(const sj_ctx *c, int v)
{
    return (v * (int)c->scale + 128) >> 8;
}

static unsigned char *sj__align(unsigned char *p)
{
    return p + ((SJ__ALIGN - (size_t)((uintptr_t)p % SJ__ALIGN)) % SJ__ALIGN);
}

static int sj__in_rect(sj_rect r, int x, int y)
{
    return x >= r.x && y >= r.y && x < r.x + r.w && y < r.y + r.h;
}

static sj_rect sj__node_rect(const sj_ctx *c, unsigned i)
{
    const sj__node *N = &c->nodes[i];
    sj_rect r;
    r.x = N->x; r.y = N->y; r.w = N->w; r.h = N->h;
    return r;
}

/* Keeps the last error as "message" with %s and %d replaced by s and v. */
static void sj__error(sj_ctx *c, const char *fmt, const char *s, long v)
{
    char *o = c->err, *e = c->err + SJ_ERRMSG_MAX - 1;
    char num[24];
    for (; *fmt && o < e; fmt++) {
        const char *src = NULL;
        if (fmt[0] == '%' && fmt[1] == 's') { src = s ? s : "(null)"; fmt++; }
        else if (fmt[0] == '%' && fmt[1] == 'd') {
            unsigned long u = v < 0 ? 0UL - (unsigned long)v : (unsigned long)v;
            char *p = num + sizeof num - 1;
            *p = 0;
            do { *--p = (char)('0' + u % 10); u /= 10; } while (u);
            if (v < 0) *--p = '-';
            src = p;
            fmt++;
        }
        if (src) { while (*src && o < e) *o++ = *src++; }
        else *o++ = *fmt;
    }
    *o = 0;
    c->has_err = 1;
    SJ_LOG("%s", c->err);
}

int sj_id_of(const char *name)
{
    uint32_t h = 2166136261u;
    if (!name) return 0;
    while (*name) h = (h ^ (unsigned char)*name++) * 16777619u;
    h &= 0x7FFFFFFFu;
    return h ? (int)h : 1;
}

/* ---- memory -------------------------------------------------------------------- */

static void sj__note_peak(sj_ctx *c)
{
    size_t used = (size_t)(c->lo - c->base) + (size_t)(c->end - c->hi);
    if (used > c->peak) c->peak = used;
}

static void *sj__alloc_layout(sj_ctx *c, size_t n)
{
    unsigned char *p = c->lo;
    n = (n + SJ__ALIGN - 1) & ~(size_t)(SJ__ALIGN - 1);
    if (n > (size_t)(c->hi - c->lo)) return NULL;
    c->lo += n;
    sj__note_peak(c);
    return p;
}

/* Scratch grows down from the top; the caller restores c->hi when done. */
static void *sj__alloc_scratch(sj_ctx *c, size_t n)
{
    n = (n + SJ__ALIGN - 1) & ~(size_t)(SJ__ALIGN - 1);
    if (n > (size_t)(c->hi - c->lo)) return NULL;
    c->hi -= n;
    sj__note_peak(c);
    return c->hi;
}

sj_ctx *sj_init(void *mem, size_t size)
{
    unsigned char *p, *end;
    sj_ctx *c;
    size_t need = sizeof(sj_ctx) + SJ_EVENT_QUEUE * sizeof(sj_event) +
                  SJ_MAX_BINDINGS * sizeof(sj__binding) +
                  SJ_DRAWLIST_SLOTS * sizeof(sj__slot) +
                  SJ_CORNER_CACHE * SJ_MAX_RADIUS * SJ_MAX_RADIUS + 6 * SJ__ALIGN;
    if (!mem || size < need) return NULL;
    end = (unsigned char *)mem + size;
    p = sj__align((unsigned char *)mem);
    c = (sj_ctx *)(void *)p;
    memset(c, 0, sizeof *c);
    c->base = (unsigned char *)mem;
    c->end = end;
    p = sj__align(p + sizeof *c);
    c->ev = (sj_event *)(void *)p;
    p = sj__align(p + SJ_EVENT_QUEUE * sizeof(sj_event));
    c->binds = (sj__binding *)(void *)p;
    memset(c->binds, 0, SJ_MAX_BINDINGS * sizeof(sj__binding));
    p = sj__align(p + SJ_MAX_BINDINGS * sizeof(sj__binding));
    c->dl = (sj__slot *)(void *)p;
    p = sj__align(p + SJ_DRAWLIST_SLOTS * sizeof(sj__slot));
    c->corner = p;
    p = sj__align(p + SJ_CORNER_CACHE * SJ_MAX_RADIUS * SJ_MAX_RADIUS);
    c->layout_base = c->lo = p;
    c->hi = end;
    sj__note_peak(c);
    c->hot = c->active = c->focus = SJ__NONE;
    c->ed.node = c->ed.paste_node = SJ__NONE;
    c->win_active = 1;
    c->scale = 256;
    c->theme = sj__theme_default();
    return c;
}

/* ---- tree ------------------------------------------------------------------------- */

static uint32_t sj__hash_slot(int id)
{
    uint32_t h = (uint32_t)id * 0x9E3779B1u;
    return h ^ (h >> 16);
}

/* id 0 is the window. */
static uint16_t sj__find(const sj_ctx *c, int id)
{
    uint32_t k;
    if (!c->n) return SJ__NONE;
    if (id == 0) return 0;
    for (k = sj__hash_slot(id) & c->idmap_mask;; k = (k + 1) & c->idmap_mask) {
        unsigned v = c->idmap[k];
        if (!v) return SJ__NONE;
        if (c->desc[v - 1].id == id) return (uint16_t)(v - 1);
    }
}

static void sj__mark(sj_ctx *c, unsigned i, unsigned bits)
{
    sj__node *N = c->nodes;
    unsigned p = c->desc[i].parent;
    N[i].dirty = (uint8_t)(N[i].dirty | bits);
    for (; p != SJ__NONE && !(N[p].dirty & SJ__D_CHILD); p = c->desc[p].parent)
        N[p].dirty = (uint8_t)(N[p].dirty | SJ__D_CHILD);
}

/* The node's measured size is stale, and so is every ancestor's. */
static void sj__mark_layout(sj_ctx *c, unsigned i)
{
    unsigned p;
    for (p = i; p != SJ__NONE && !(c->nodes[p].dirty & SJ__D_LAYOUT); p = c->desc[p].parent)
        c->nodes[p].dirty = (uint8_t)(c->nodes[p].dirty | SJ__D_LAYOUT);
    sj__mark(c, i, SJ__D_PAINT);
    c->layout_pending = 1;
}

static int sj__disabled(const sj_ctx *c, unsigned i)
{
    return (c->nodes[i].state & (SJ__S_DIS | SJ__S_DIS_INH)) != 0;
}

static int sj__hidden(const sj_ctx *c, unsigned i)
{
    for (; i != SJ__NONE; i = c->desc[i].parent)
        if (c->nodes[i].state & SJ__S_HIDDEN) return 1;
    return 0;
}

static int sj__inside(const sj_ctx *c, unsigned i, unsigned root)
{
    return i >= root && i < c->desc[root].end;
}

/* ---- damage ------------------------------------------------------------------------- */

#define SJ__SLACK 1024

static int32_t sj__area(sj_rect r) { return (int32_t)r.w * r.h; }

static sj_rect sj__union(sj_rect a, sj_rect b)
{
    int x0 = SJ__MIN(a.x, b.x), y0 = SJ__MIN(a.y, b.y);
    int x1 = SJ__MAX(a.x + a.w, b.x + b.w), y1 = SJ__MAX(a.y + a.h, b.y + b.h);
    sj_rect r;
    r.x = (int16_t)x0; r.y = (int16_t)y0;
    r.w = sj__c16(x1 - x0); r.h = sj__c16(y1 - y0);
    return r;
}

static sj_rect sj__intersect(sj_rect a, sj_rect b)
{
    int x0 = SJ__MAX(a.x, b.x), y0 = SJ__MAX(a.y, b.y);
    int x1 = SJ__MIN(a.x + a.w, b.x + b.w), y1 = SJ__MIN(a.y + a.h, b.y + b.h);
    sj_rect r;
    r.x = (int16_t)x0; r.y = (int16_t)y0;
    r.w = (int16_t)(x1 > x0 ? x1 - x0 : 0);
    r.h = (int16_t)(y1 > y0 ? y1 - y0 : 0);
    return r;
}

static sj_rect sj__inflate(sj_rect r, int d)
{
    r.x = sj__c16(r.x - d); r.y = sj__c16(r.y - d);
    r.w = sj__c16(r.w + 2 * d); r.h = sj__c16(r.h + 2 * d);
    return r;
}

/* Adds r to the damage list. The stored rects stay pairwise disjoint, so
   every pixel is rendered at most once per frame. */
static void sj__damage(sj_ctx *c, sj_rect r)
{
    sj_rect win;
    int32_t sum = 0;
    int k;
    win.x = 0; win.y = 0; win.w = c->win_w; win.h = c->win_h;
    r = sj__intersect(r, win);
    if (r.w <= 0 || r.h <= 0) return;
again:
    for (k = 0; k < c->n_damage; k++) {
        sj_rect d = c->damage[k], u = sj__union(d, r), x = sj__intersect(d, r);
        if (x.w == d.w && x.h == d.h && x.w == r.w && x.h == r.h) return;   /* same */
        if ((x.w > 0 && x.h > 0) || sj__area(u) <= sj__area(d) + sj__area(r) + SJ__SLACK) {
            if (x.w == r.w && x.h == r.h) return;                         /* d holds r */
            r = u;
            c->damage[k] = c->damage[--c->n_damage];
            goto again;
        }
    }
    if (c->n_damage == SJ_MAX_DIRTY) {
        int best = 0;
        int32_t cost = 0x7FFFFFFF;
        for (k = 0; k < c->n_damage; k++) {
            int32_t g = sj__area(sj__union(c->damage[k], r)) - sj__area(c->damage[k]);
            if (g < cost) { cost = g; best = k; }
        }
        r = sj__union(c->damage[best], r);
        c->damage[best] = c->damage[--c->n_damage];
        goto again;
    }
    c->damage[c->n_damage++] = r;
    for (k = 0; k < c->n_damage; k++) sum += sj__area(c->damage[k]);
    if (sum > sj__area(win) / 4 * 3) {          /* one big blit beats many small ones */
        c->damage[0] = win;
        c->n_damage = 1;
    }
}

/* Focus rings draw outside a widget's bounds; damage and culling include them. */
static int sj__outset(const sj_ctx *c)
{
    return sj__px(c, c->theme->focus_gap + c->theme->focus_w);
}

static void sj__damage_node(sj_ctx *c, unsigned i)
{
    sj__damage(c, sj__inflate(sj__node_rect(c, i), sj__outset(c)));
}

/* ---- events --------------------------------------------------------------------------- */

static void sj__emit(sj_ctx *c, int type, int id, int value, int mods)
{
    uint32_t used = c->ev_tail - c->ev_head;
    sj_event *e;
    if (used && (type == SJ_CHANGE || type == SJ_WAKE || type == SJ_LAYOUT)) {
        e = &c->ev[(c->ev_tail - 1) & (SJ_EVENT_QUEUE - 1)];
        if (e->type == type && e->id == id) { e->value = value; e->mods = mods; return; }
    }
    /* the last slot is kept for SJ_CLOSE */
    if (used >= SJ_EVENT_QUEUE - (type == SJ_CLOSE ? 0u : 1u)) {
        SJ_LOG("event queue full, event %d dropped", type);
        return;
    }
    e = &c->ev[c->ev_tail++ & (SJ_EVENT_QUEUE - 1)];
    e->type = type; e->id = id; e->value = value; e->mods = mods;
}

int sj_poll(sj_ctx *c, sj_event *ev)
{
    if (!c || c->ev_head == c->ev_tail) return 0;
    *ev = c->ev[c->ev_head++ & (SJ_EVENT_QUEUE - 1)];
    if (ev->type == SJ_CLOSE && !ev->id && c->close_pending) c->close_pending = 2;
    return 1;
}

/* ---- binding ----------------------------------------------------------------------------- */

/* every kind with SJ__T_INT keeps own first in its ext */
static int *sj__value_ptr(sj_ctx *c, unsigned i)
{
    const sj__node *N = &c->nodes[i];
    if (N->bind && c->binds[N->bind - 1].kind == SJ__B_INT) return (int *)c->binds[N->bind - 1].ptr;
    return &((sj__ext_value *)(void *)(c->ext + (size_t)N->ext * 8))->own;
}

static const char *sj__node_text(const sj_ctx *c, unsigned i, int *len)
{
    const sj__node *N = &c->nodes[i];
    const char *s = "";
    int n = 0;
    if (N->bind && c->binds[N->bind - 1].kind == SJ__B_TEXT) {
        const sj__binding *b = &c->binds[N->bind - 1];
        s = (const char *)b->ptr;
        while ((size_t)n + 1 < b->size && s[n]) n++;
    } else if (N->dyn) {
        const sj__dyn *d = (const sj__dyn *)(const void *)(c->dyn + ((size_t)N->dyn - 1) * 4);
        s = (const char *)(d + 1);
        n = d->len;
    } else if (c->desc[i].text != SJ__NONE) {
        s = c->strings + c->desc[i].text;
        n = (int)strlen(s);
    }
    *len = n;
    return s;
}

static int sj__bind_kind_ok(const sj_ctx *c, unsigned i, int kind)
{
    unsigned t = sj__traits(c->desc[i].kind);
    if (kind == SJ__B_ITEMS) return c->desc[i].kind == SJ_K_LIST || c->desc[i].kind == SJ_K_DROPDOWN;
    return kind == SJ__B_INT ? (t & SJ__T_INT) != 0 : (t & SJ__T_TEXT) != 0;
}

/* Items live in the widget's ext, not in node.bind: a list binds an int too. */
static void sj__attach_items(sj_ctx *c, unsigned i, const sj__binding *b)
{
#ifndef SJ_NO_LIST
    sj__ext_list *e = SJ__EXT(c, i, sj__ext_list);
    e->items = b ? (const char *const *)b->ptr : NULL;
    e->count = b ? (int32_t)b->size : 0;
    sj__mark(c, i, SJ__D_TOUCHED);
#else
    (void)c; (void)i; (void)b;
#endif
}

static void sj__bind(sj_ctx *c, int id, int kind, void *ptr, size_t size)
{
    sj__binding *b = NULL;
    uint16_t node;
    int k;
    if (!c) return;
    node = sj__find(c, id);
    if (node != SJ__NONE && !sj__bind_kind_ok(c, node, kind)) {
        SJ_LOG("cannot bind %s to widget %d", kind == SJ__B_INT ? "an int" : kind == SJ__B_TEXT ? "text"
               : "items", id);
        return;
    }
    for (k = 0; k < SJ_MAX_BINDINGS; k++)
        if (c->binds[k].kind != SJ__B_FREE && c->binds[k].id == id &&
            (c->binds[k].kind == SJ__B_ITEMS) == (kind == SJ__B_ITEMS)) { b = &c->binds[k]; break; }
    if (!b && ptr)
        for (k = 0; k < SJ_MAX_BINDINGS; k++)
            if (c->binds[k].kind == SJ__B_FREE) { b = &c->binds[k]; break; }
    if (!b || !ptr) {                             /* binding NULL unbinds */
        if (!b && ptr) SJ_LOG("all %d bindings are in use", SJ_MAX_BINDINGS);
        if (b) b->kind = SJ__B_FREE;
        if (node == SJ__NONE) return;
        if (kind == SJ__B_ITEMS) sj__attach_items(c, node, NULL);
        else { c->nodes[node].bind = 0; sj__mark(c, node, SJ__D_TOUCHED); }
        return;
    }
    b->ptr = ptr; b->size = size; b->id = id; b->kind = (uint8_t)kind; b->node = node;
    if (node != SJ__NONE && kind == SJ__B_ITEMS) {
        sj__attach_items(c, node, b);
    } else if (node != SJ__NONE) {
        c->nodes[node].bind = (uint8_t)(k + 1);
        sj__mark(c, node, SJ__D_TOUCHED);
    }
}

void sj_bind_int(sj_ctx *c, int id, int *value) { sj__bind(c, id, SJ__B_INT, value, 0); }

void sj_bind_items(sj_ctx *c, int id, const char *const *items, int count)
{
    union { const char *const *c; void *p; } u;   /* kept const: read, never written */
    u.c = items;
    if (count <= 0) count = 0;
    sj__bind(c, id, SJ__B_ITEMS, items || count ? u.p : NULL, (size_t)count);
}

void sj_bind_text(sj_ctx *c, int id, char *buf, size_t size)
{
    if (buf && size == 0) buf = NULL;
    sj__bind(c, id, SJ__B_TEXT, buf, size);
}

void sj_touch(sj_ctx *c, int id)
{
    uint16_t i;
    if (!c) return;
    i = sj__find(c, id);
    if (i != SJ__NONE) sj__mark(c, i, SJ__D_TOUCHED);
}

/* ---- loading -------------------------------------------------------------------------------- */

static size_t sj__ext_size(unsigned kind)
{
    size_t n = 0;
    switch (kind) {
    case SJ_K_CHECKBOX: case SJ_K_SLIDER: case SJ_K_RADIOGROUP: n = sizeof(sj__ext_value); break;
    case SJ_K_SCROLL:   n = sizeof(sj__ext_scroll); break;
    case SJ_K_LIST: case SJ_K_DROPDOWN: n = sizeof(sj__ext_list); break;
    case SJ_K_TABS:     n = sizeof(sj__ext_tabs); break;
    case SJ_K_IMAGE:    n = sizeof(sj__ext_image); break;
    case SJ_K_DIALOG:   n = sizeof(sj__ext_dialog); break;
    default: break;
    }
    return (n + 7) & ~(size_t)7;              /* ext slots are 8 bytes: some hold pointers */
}

/* Kinds this build leaves out. */
static int sj__kind_off(unsigned kind)
{
    switch (kind) {
#ifdef SJ_NO_TEXTFIELD
    case SJ_K_TEXTFIELD: return 1;
#endif
#ifdef SJ_NO_SLIDER
    case SJ_K_SLIDER: return 1;
#endif
#ifdef SJ_NO_RADIO
    case SJ_K_RADIOGROUP: case SJ_K_RADIO: return 1;
#endif
#ifdef SJ_NO_SCROLL
    case SJ_K_SCROLL: return 1;
#endif
#ifdef SJ_NO_LIST
    case SJ_K_LIST: case SJ_K_DROPDOWN: return 1;
#endif
#ifdef SJ_NO_TABS
    case SJ_K_TABS: case SJ_K_TAB: return 1;
#endif
#ifdef SJ_NO_DIALOG
    case SJ_K_DIALOG: return 1;
#endif
#ifdef SJ_NO_IMAGE
    case SJ_K_IMAGE: return 1;
#endif
    default: return 0;
    }
}

static int sj__check_layout(sj_ctx *c, const sj_layout_static *L)
{
    unsigned i, n;
    if (!L || !L->nodes || !L->n_nodes) { sj__error(c, "empty layout", NULL, 0); return 0; }
    if (L->version != SJ_FORMAT_VERSION) {
        sj__error(c, "layout format %d is not supported (sj2c is newer or older)", NULL, L->version);
        return 0;
    }
    n = L->n_nodes;
    if (n > SJ_MAX_WIDGETS) { sj__error(c, "too many nodes: %d", NULL, (long)n); return 0; }
    if (L->strings_size && L->strings[L->strings_size - 1] != 0) {
        sj__error(c, "string pool is not NUL-terminated", NULL, 0);
        return 0;
    }
    for (i = 0; i < n; i++) {
        const sj_node_desc *d = &L->nodes[i];
        unsigned p = d->parent;
        if (d->kind >= SJ_K_COUNT) { sj__error(c, "node %d: unknown kind", NULL, (long)i); return 0; }
        if (sj__kind_off(d->kind)) {
            sj__error(c, "node %d: this build leaves out its kind (an SJ_NO_ switch)", NULL, (long)i);
            return 0;
        }
        if (i && ((d->kind == SJ_K_RADIO) != (L->nodes[d->parent].kind == SJ_K_RADIOGROUP) ||
                  (d->kind == SJ_K_TAB) != (L->nodes[d->parent].kind == SJ_K_TABS) ||
                  (L->nodes[d->parent].kind == SJ_K_SCROLL && (i != d->parent + 1u ||
                                                                d->end != L->nodes[d->parent].end)))) {
            sj__error(c, "node %d: a radio needs a radio group, a tab needs tabs and a scroll one child",
                      NULL, (long)i);
            return 0;
        }
        if (i == 0) {
            if (d->kind != SJ_K_WINDOW || p != SJ__NONE || d->end != n) {
                sj__error(c, "node 0 must be the window and contain everything", NULL, 0);
                return 0;
            }
        } else if (p >= i || d->kind == SJ_K_WINDOW || !(sj__traits(L->nodes[p].kind) & SJ__T_CONTAINER) ||
                   d->end <= i || d->end > L->nodes[p].end || (d->kind == SJ_K_DIALOG && p != 0)) {
            sj__error(c, "node %d: bad parent or end", NULL, (long)i);
            return 0;
        }
        if (!(sj__traits(d->kind) & SJ__T_CONTAINER) && d->end != i + 1) {
            sj__error(c, "node %d: a leaf has children", NULL, (long)i);
            return 0;
        }
        if (d->text != SJ__NONE && d->text >= L->strings_size) {
            sj__error(c, "node %d: text offset out of range", NULL, (long)i);
            return 0;
        }
        if ((uint32_t)d->args + d->nargs > L->n_args ||
            ((d->flags & SJ_F_MINMAX) && d->nargs < 4)) {
            sj__error(c, "node %d: args out of range", NULL, (long)i);
            return 0;
        }
        if (d->style >= SJ_STYLE_COUNT + L->n_styles || d->id < 0 ||
            (d->style >= SJ_STYLE_COUNT && !L->styles)) {
            sj__error(c, "node %d: bad style or id", NULL, (long)i);
            return 0;
        }
    }
    return 1;
}

int sj_load_static(sj_ctx *c, const sj_layout_static *L)
{
    unsigned i, n, named = 0, cap = 8, k;
    size_t ext_bytes = 8;
    if (!c) return 0;
    if (!sj__check_layout(c, L)) return 0;
    n = L->n_nodes;
    for (i = 0; i < n; i++) {
        if (L->nodes[i].id) named++;
        ext_bytes += sj__ext_size(L->nodes[i].kind);
    }
    while (cap < named + named / 3 + 1) cap *= 2;

    /* the old tree goes away here */
    c->n = 0;
    c->lo = c->layout_base;
    sj__edit_focus(c, c->focus, SJ__NONE, 0);
    c->hot = c->active = c->focus = SJ__NONE;
    c->key_press = 0;
    c->nodes = (sj__node *)sj__alloc_layout(c, n * sizeof(sj__node));
    c->idmap = (uint16_t *)sj__alloc_layout(c, cap * sizeof(uint16_t));
    c->ext = (unsigned char *)sj__alloc_layout(c, ext_bytes);
    if (!c->nodes || !c->idmap || !c->ext) {
        c->lo = c->layout_base;
        sj__error(c, "out of memory loading %d nodes", NULL, (long)n);
        return 0;
    }
    c->dyn = c->lo;
    c->desc = L->nodes; c->args = L->args; c->n_args = L->n_args;
    c->strings = L->strings ? L->strings : ""; c->strings_size = L->strings_size;
    c->user_styles = L->styles; c->n_user_styles = L->n_styles;
    c->theme = sj__theme_for(&L->nodes[0]);
    memset(c->styles, 0, sizeof c->styles);       /* resolved styles may name the old ones */
    c->popup = SJ__NONE;
    c->idmap_mask = cap - 1;
    memset(c->idmap, 0, cap * sizeof(uint16_t));
    memset(c->ext, 0, ext_bytes);

    ext_bytes = 8;
    for (i = 0; i < n; i++) {
        const sj_node_desc *d = &L->nodes[i];
        sj__node *N = &c->nodes[i];
        memset(N, 0, sizeof *N);
        N->dirty = SJ__D_LAYOUT | SJ__D_CHILD;
        if (d->flags & SJ_F_HIDDEN) N->state |= SJ__S_HIDDEN;
        if (d->flags & SJ_F_DISABLED) N->state |= SJ__S_DIS;
        if (i && (c->nodes[d->parent].state & (SJ__S_DIS | SJ__S_DIS_INH))) N->state |= SJ__S_DIS_INH;
        if (sj__ext_size(d->kind)) {
            N->ext = (uint16_t)(ext_bytes / 8);
            ext_bytes += sj__ext_size(d->kind);
        }
        if (d->id) {
            uint32_t s;
            for (s = sj__hash_slot(d->id) & c->idmap_mask; c->idmap[s]; s = (s + 1) & c->idmap_mask) {
                if (c->desc[c->idmap[s] - 1].id == d->id) {
                    c->lo = c->layout_base;
                    sj__error(c, "node %d: duplicate id", NULL, (long)i);
                    return 0;
                }
            }
            c->idmap[s] = (uint16_t)(i + 1);
        }
    }
    c->n = (uint16_t)n;
    for (i = 0; i < n; i++) sj__w_init(c, i);
    c->nodes[0].dirty |= SJ__D_ARRANGE | SJ__D_PAINT;
    c->layout_pending = 1;

    for (k = 0; k < SJ_MAX_BINDINGS; k++) {
        sj__binding *b = &c->binds[k];
        if (b->kind == SJ__B_FREE) continue;
        b->node = sj__find(c, b->id);
        if (b->node != SJ__NONE && b->kind == SJ__B_ITEMS && sj__bind_kind_ok(c, b->node, b->kind)) {
            sj__attach_items(c, b->node, b);
        } else if (b->node != SJ__NONE && sj__bind_kind_ok(c, b->node, b->kind)) {
            c->nodes[b->node].bind = (uint8_t)(k + 1);
            c->nodes[b->node].dirty |= SJ__D_TOUCHED;
        } else {
            b->node = SJ__NONE;
        }
    }
    c->n_damage = 0;
    {
        sj_rect all;
        all.x = 0; all.y = 0; all.w = c->win_w; all.h = c->win_h;
        sj__damage(c, all);
    }
    c->stats.nodes = n;
    return 1;
}

/* ---- acting on widgets ------------------------------------------------------------------------- */

static sj__dyn *sj__dyn_at(sj_ctx *c, unsigned off)
{
    return (sj__dyn *)(void *)(c->dyn + ((size_t)off - 1) * 4);
}

/* Slides the live text records down over the dead ones. */
static void sj__dyn_compact(sj_ctx *c)
{
    unsigned char *p = c->dyn, *o = c->dyn;
    while (p < c->lo) {
        sj__dyn *d = (sj__dyn *)(void *)p;
        size_t size = sizeof *d + d->cap;
        unsigned off = (unsigned)((p - c->dyn) / 4) + 1;
        if (d->node < c->n && c->nodes[d->node].dyn == off) {
            if (o != p) memmove(o, p, size);
            c->nodes[((sj__dyn *)(void *)o)->node].dyn = (uint16_t)((o - c->dyn) / 4 + 1);
            o += size;
        }
        p += size;
    }
    c->lo = o;
}

/* Room for at least want bytes, so an unbound text field can be edited. */
static void sj__store_text(sj_ctx *c, unsigned i, const char *s, size_t len, size_t want)
{
    sj__node *N = &c->nodes[i];
    sj__dyn *d = N->dyn ? sj__dyn_at(c, N->dyn) : NULL;
    if (len > 0xFFF0u) len = 0xFFF0u;
    if (!d || d->cap < len || d->cap < want) {
        size_t cap = (SJ__MAX(len, want) + 7) & ~(size_t)7;
        if (cap < 16) cap = 16;
        d = (sj__dyn *)sj__alloc_layout(c, sizeof *d + cap);
        if (!d) {
            sj__dyn_compact(c);
            d = (sj__dyn *)sj__alloc_layout(c, sizeof *d + cap);
        }
        if (!d || (size_t)((unsigned char *)d - c->dyn) / 4 + 1 > 0xFFFFu) {
            sj__error(c, "out of memory for text of node %d", NULL, (long)i);
            return;
        }
        d->cap = (uint16_t)cap;
        d->node = (uint16_t)i;
        N->dyn = (uint16_t)(((unsigned char *)d - c->dyn) / 4 + 1);
    }
    memcpy(d + 1, s, len);
    d->len = (uint16_t)len;
}

void sj_set_text(sj_ctx *c, int id, const char *text)
{
    uint16_t i;
    size_t len;
    if (!c) return;
    i = sj__find(c, id);
    if (i == SJ__NONE) { SJ_LOG("sj_set_text: no widget %d", id); return; }
    if (!text) text = "";
    len = strlen(text);
    if (c->nodes[i].bind && c->binds[c->nodes[i].bind - 1].kind == SJ__B_TEXT) {
        sj__binding *b = &c->binds[c->nodes[i].bind - 1];
        char *buf = (char *)b->ptr;
        if (len > b->size - 1) {                  /* cut at a code point boundary */
            len = b->size - 1;
            while (len && ((unsigned char)text[len] & 0xC0) == 0x80) len--;
        }
        memmove(buf, text, len);
        buf[len] = 0;
    } else {
        sj__store_text(c, i, text, len, 0);
    }
    sj__mark_layout(c, i);
#ifndef SJ_NO_BACKEND
    if (i == 0 && c->mode == SJ__MODE_WINDOW && c->open) {
        int n;
        const char *t = sj__node_text(c, 0, &n);
        if (t[n] == 0) sj_plat_set_title(c, t);
    }
#endif
}

static void sj__drop_state_in(sj_ctx *c, unsigned root)
{
    if (c->focus != SJ__NONE && sj__inside(c, c->focus, root)) {
        sj__mark(c, c->focus, SJ__D_PAINT);
        sj__edit_focus(c, c->focus, SJ__NONE, 0);
        c->focus = SJ__NONE;
    }
    if (c->active != SJ__NONE && sj__inside(c, c->active, root)) {
        c->active = SJ__NONE;
        c->key_press = 0;
    }
    if (c->hot != SJ__NONE && sj__inside(c, c->hot, root)) c->hot = SJ__NONE;
#ifndef SJ_NO_LIST
    if (c->popup != SJ__NONE && sj__inside(c, c->popup, root)) sj__popup_close(c);
#endif
}

void sj_set_image(sj_ctx *c, int id, const sj_image *img)
{
    uint16_t i;
    if (!c) return;
    i = sj__find(c, id);
    if (i == SJ__NONE || c->desc[i].kind != SJ_K_IMAGE) { SJ_LOG("sj_set_image: no image %d", id); return; }
#ifndef SJ_NO_IMAGE
    SJ__EXT(c, i, sj__ext_image)->img = img;
    sj__mark(c, i, SJ__D_TOUCHED);
#else
    (void)img;
#endif
}

void sj_show(sj_ctx *c, int id, int on)
{
    uint16_t i;
    if (!c) return;
    i = sj__find(c, id);
    if (i == SJ__NONE || i == 0) { SJ_LOG("sj_show: no widget %d", id); return; }
    if (!on == !!(c->nodes[i].state & SJ__S_HIDDEN)) return;
    c->moved = 1;                             /* its sj_get_rect changes */
    if (on) {
        c->nodes[i].state &= (uint16_t)~SJ__S_HIDDEN;
        sj__mark(c, i, SJ__D_ARRANGE | SJ__D_PAINT);
    } else {
        if (!sj__hidden(c, i)) sj__damage_node(c, i);
        c->nodes[i].state |= SJ__S_HIDDEN;
        sj__drop_state_in(c, i);
    }
    sj__mark_layout(c, c->desc[i].parent);
#ifndef SJ_NO_DIALOG
    if (c->desc[i].kind == SJ_K_DIALOG) sj__dialog_shown(c, i, on);
#endif
}

void sj_enable(sj_ctx *c, int id, int on)
{
    uint16_t i;
    unsigned j;
    if (!c) return;
    i = sj__find(c, id);
    if (i == SJ__NONE) { SJ_LOG("sj_enable: no widget %d", id); return; }
    if (!on == !!(c->nodes[i].state & SJ__S_DIS)) return;
    if (on) c->nodes[i].state &= (uint16_t)~SJ__S_DIS;
    else c->nodes[i].state |= SJ__S_DIS;
    for (j = i + 1u; j < c->desc[i].end; j++) {        /* parents come first in preorder */
        sj__node *N = &c->nodes[j];
        if (sj__disabled(c, c->desc[j].parent)) N->state |= SJ__S_DIS_INH;
        else N->state &= (uint16_t)~SJ__S_DIS_INH;
    }
    if (!on) sj__drop_state_in(c, i);
    sj__mark(c, i, SJ__D_PAINT);
}

void sj_select(sj_ctx *c, int id, int on)
{
    uint16_t i;
    if (!c) return;
    i = sj__find(c, id);
    if (i == SJ__NONE || i == 0) { SJ_LOG("sj_select: no widget %d", id); return; }
    if (!on == !(c->nodes[i].state & SJ__S_SELECT)) return;
    c->nodes[i].state ^= SJ__S_SELECT;
    sj__mark(c, i, SJ__D_PAINT);
}

void sj_focus(sj_ctx *c, int id)
{
    uint16_t i;
    if (!c) return;
    if (id == 0) { sj__set_focus(c, SJ__NONE, c->focus_visible); return; }
    i = sj__find(c, id);
    if (i == SJ__NONE || !(sj__traits(c->desc[i].kind) & SJ__T_FOCUS) ||
        sj__disabled(c, i) || sj__hidden(c, i)) {
        SJ_LOG("sj_focus: widget %d cannot take the focus", id);
        return;
    }
    sj__set_focus(c, i, c->focus_visible);
}

void sj_quit(sj_ctx *c) { if (c) c->quit = 1; }
void sj_cancel_close(sj_ctx *c) { if (c) c->close_pending = 0; }
const char *sj_error(sj_ctx *c) { return c && c->has_err ? c->err : NULL; }

sj_rect sj_get_rect(sj_ctx *c, int id)
{
    sj_rect r;
    uint16_t i = c ? sj__find(c, id) : SJ__NONE;
    memset(&r, 0, sizeof r);
    if (i != SJ__NONE && !sj__hidden(c, i)) r = sj__node_rect(c, i);
    return r;
}

void sj_stats_get(sj_ctx *c, sj_stats *out)
{
    if (!out) return;
    memset(out, 0, sizeof *out);
    if (!c) return;
    *out = c->stats;
    out->mem_size = (size_t)(c->end - c->base);
    out->mem_used = (size_t)(c->lo - c->base) + (size_t)(c->end - c->hi);
    out->mem_peak = c->peak;
}

/* ---- input ------------------------------------------------------------------------------------- */

static uint32_t sj__now(sj_ctx *c)
{
#ifndef SJ_NO_BACKEND
    if (c->mode == SJ__MODE_WINDOW) return sj_plat_time_ms(c);
#endif
    return c->target.time_ms ? c->target.time_ms(c->target.user) : 0;
}

/* The top open dialog, else the window: input and Tab stay inside it. */
static unsigned sj__scope(const sj_ctx *c)
{
    unsigned top = 0;
#ifndef SJ_NO_DIALOG
    unsigned j;
    for (j = 1; j < c->n; j = c->desc[j].end)
        if (c->desc[j].kind == SJ_K_DIALOG && !(c->nodes[j].state & SJ__S_HIDDEN)) top = j;
#else
    (void)c;
#endif
    return top;
}

/* The deepest, last-drawn visible node under (x, y); none outside an open dialog. */
static uint16_t sj__hit(const sj_ctx *c, int x, int y)
{
    unsigned root = sj__scope(c), i = root;
    uint16_t best = SJ__NONE;
    while (i < c->desc[root].end) {
        if ((c->nodes[i].state & SJ__S_HIDDEN) || !sj__in_rect(sj__node_rect(c, i), x, y)) {
            i = c->desc[i].end;
            continue;
        }
        best = (uint16_t)i;
#ifndef SJ_NO_SCROLL
        if (c->desc[i].kind == SJ_K_SCROLL &&
            (sj__scroll_bar_at(c, i, x, y) || !sj__in_rect(sj__scroll_view(c, i), x, y))) {
            i = c->desc[i].end;
            continue;
        }
#endif
        i++;
    }
    return best;
}

static void sj__set_hot(sj_ctx *c, uint16_t n)
{
    if (n == c->hot) return;
    if (c->hot != SJ__NONE && (sj__traits(c->desc[c->hot].kind) & SJ__T_HOVER))
        sj__mark(c, c->hot, SJ__D_PAINT);
    if (n != SJ__NONE && (sj__traits(c->desc[n].kind) & SJ__T_HOVER))
        sj__mark(c, n, SJ__D_PAINT);
    c->hot = n;
}

static void sj__cancel_key_press(sj_ctx *c)
{
    if (!c->key_press) return;
    sj__mark(c, c->active, SJ__D_PAINT);
    c->active = SJ__NONE;
    c->key_press = 0;
}

static void sj__set_focus(sj_ctx *c, uint16_t n, int visible)
{
    if (n == c->focus) {
        if (!visible != !c->focus_visible && n != SJ__NONE) sj__mark(c, n, SJ__D_PAINT);
        c->focus_visible = (uint8_t)!!visible;
        return;
    }
    sj__cancel_key_press(c);
#ifndef SJ_NO_LIST
    sj__popup_close(c);
#endif
    if (c->focus != SJ__NONE) sj__mark(c, c->focus, SJ__D_PAINT);
    if (n != SJ__NONE) sj__mark(c, n, SJ__D_PAINT);
    sj__edit_focus(c, c->focus, n, visible);
    c->focus = n;
    c->focus_visible = (uint8_t)!!visible;
#ifndef SJ_NO_SCROLL
    if (visible && n != SJ__NONE) sj__scroll_to(c, n);
#endif
}

static void sj__flush_move(sj_ctx *c)
{
    uint16_t h;
    if (!c->move_pending) return;
    c->move_pending = 0;
    if (!c->n) return;
    h = c->mouse_in ? sj__hit(c, c->mx, c->my) : SJ__NONE;
#ifndef SJ_NO_LIST
    if (c->popup != SJ__NONE && c->mouse_in && sj__in_rect(c->popup_r, c->mx, c->my)) {
        h = SJ__NONE;                             /* the popup covers what is under it */
        if (c->active == SJ__NONE) sj__popup_move(c);
    }
#endif
    if (c->active != SJ__NONE && !c->key_press) {
        sj__w_drag(c, c->active);
        sj__set_hot(c, h == c->active ? h : SJ__NONE);
    } else {
        sj__set_hot(c, h);
    }
    if (c->hot != SJ__NONE) sj__w_hover(c, c->hot);
}

/* Next (dir > 0) or previous Tab stop in document order, wrapping. */
static uint16_t sj__tab_next(const sj_ctx *c, int dir)
{
    unsigned root = sj__scope(c), i = root;
    uint16_t first = SJ__NONE, last = SJ__NONE, before = SJ__NONE, after = SJ__NONE;
    while (i < c->desc[root].end) {
        if (c->nodes[i].state & SJ__S_HIDDEN) { i = c->desc[i].end; continue; }
        if ((sj__traits(c->desc[i].kind) & SJ__T_FOCUS) && !sj__disabled(c, i) &&
            !(c->desc[i].flags & SJ_F_NOTAB)) {
            if (first == SJ__NONE) first = (uint16_t)i;
            last = (uint16_t)i;
            if (i < c->focus) before = (uint16_t)i;
            else if (i > c->focus && after == SJ__NONE) after = (uint16_t)i;
        }
        i++;
    }
    if (dir > 0) return after != SJ__NONE ? after : first;
    return before != SJ__NONE ? before : last;
}

/* The enabled, visible button with the default or cancel flag. */
static uint16_t sj__flagged_button(const sj_ctx *c, unsigned flag)
{
    unsigned root = sj__scope(c), i = root;
    while (i < c->desc[root].end) {
        if (c->nodes[i].state & SJ__S_HIDDEN) { i = c->desc[i].end; continue; }
        if (c->desc[i].kind == SJ_K_BUTTON && (c->desc[i].flags & flag) && !sj__disabled(c, i))
            return (uint16_t)i;
        i++;
    }
    return SJ__NONE;
}

void sj_push_resize(sj_ctx *c, int16_t w, int16_t h, uint16_t scale256, const sj_surface *fb)
{
    sj_rect all;
    unsigned i;
    if (!c) return;
    sj__flush_move(c);
    c->win_w = w < 0 ? 0 : w;
    c->win_h = h < 0 ? 0 : h;
    if (fb) c->fb = *fb;
    if (scale256 && scale256 != c->scale) {
        c->scale = scale256;
        for (i = 0; i < c->n; i++) c->nodes[i].dirty |= SJ__D_LAYOUT | SJ__D_CHILD;
        c->layout_pending = 1;
    }
    if (c->n) sj__mark(c, 0, SJ__D_ARRANGE);
    c->n_damage = 0;
    all.x = 0; all.y = 0; all.w = c->win_w; all.h = c->win_h;
    sj__damage(c, all);
}

void sj_push_expose(sj_ctx *c, sj_rect r)
{
    if (c) sj__damage(c, r);
}

void sj_push_mouse_move(sj_ctx *c, int16_t x, int16_t y)
{
    if (!c) return;
    c->mx = x; c->my = y;
    c->mouse_in = 1;
    c->move_pending = 1;
}

void sj_push_mouse_leave(sj_ctx *c)
{
    if (!c) return;
    c->mouse_in = 0;
    c->move_pending = 1;
}

void sj_push_mouse_button(sj_ctx *c, int16_t x, int16_t y, int button, int down, int mods)
{
    uint16_t h;
    if (!c) return;
    c->mods = mods;
    sj_push_mouse_move(c, x, y);
    sj__flush_move(c);
    if (button == SJ_BUTTON_MIDDLE && down && c->n && c->active == SJ__NONE) {
        h = sj__hit(c, x, y);
        if (h != SJ__NONE && c->desc[h].kind == SJ_K_TEXTFIELD && !sj__disabled(c, h)) {
            sj__set_focus(c, h, 0);
            sj__edit_middle(c, h);
        }
    }
    if (button != SJ_BUTTON_LEFT || !c->n) return;
    h = c->hot != SJ__NONE ? c->hot : sj__hit(c, x, y);
    if (down) {
        uint32_t now = sj__now(c);
        int near = x - c->click_x <= 4 && c->click_x - x <= 4 && y - c->click_y <= 4 && c->click_y - y <= 4;
        int timed = c->mode == SJ__MODE_WINDOW || c->target.time_ms;
        c->clicks = (timed && near && c->clicks && (uint32_t)(now - c->click_time) < SJ_DCLICK_MS)
                    ? SJ__MIN(c->clicks + 1, 3) : 1;
        c->click_time = now; c->click_x = x; c->click_y = y;
        sj__cancel_key_press(c);
        if (c->active != SJ__NONE) return;           /* already captured */
#ifndef SJ_NO_LIST
        if (c->popup != SJ__NONE) {                  /* a press anywhere ends the popup */
            if (sj__in_rect(c->popup_r, x, y)) sj__popup_pick(c, sj__popup_row_at(c, x, y));
            else sj__popup_close(c);
            return;
        }
#endif
        h = sj__hit(c, x, y);
        if (h == SJ__NONE || sj__disabled(c, h)) return;
        if (sj__traits(c->desc[h].kind) & SJ__T_FOCUS) sj__set_focus(c, h, 0);
        else sj__set_focus(c, c->focus, 0);
        if (sj__traits(c->desc[h].kind) & SJ__T_CAPTURE) {
            c->active = h;
            sj__set_hot(c, h);
            sj__mark(c, h, SJ__D_PAINT);
            sj__w_press(c, h);
        }
    } else if (c->active != SJ__NONE && !c->key_press) {
        uint16_t a = c->active;
        c->active = SJ__NONE;
        sj__mark(c, a, SJ__D_PAINT);
        sj__w_release(c, a, sj__hit(c, x, y) == a);
        sj__set_hot(c, sj__hit(c, x, y));
    }
}

/* The innermost widget under the pointer that can still scroll takes it. */
void sj_push_wheel(sj_ctx *c, int dx, int dy)
{
    uint16_t h;
    if (!c || !c->n || (!dx && !dy)) return;
    sj__flush_move(c);
    if (!c->mouse_in || c->active != SJ__NONE) return;
#ifndef SJ_NO_LIST
    if (c->popup != SJ__NONE) {
        if (sj__in_rect(c->popup_r, c->mx, c->my)) sj__popup_wheel(c, dy);
        c->move_pending = 1;
        return;
    }
#endif
    for (h = sj__hit(c, c->mx, c->my); h != SJ__NONE; h = c->desc[h].parent)
        if (!sj__disabled(c, h) && sj__w_wheel(c, h, dx, dy)) break;
    c->move_pending = 1;
}

void sj_push_key(sj_ctx *c, int key, int mods, int state)
{
    uint16_t b;
    int app_mods = mods & (SJ_MOD_SHIFT | SJ_MOD_CTRL | SJ_MOD_ALT | SJ_MOD_CMD);
    if (!c) return;
    sj__flush_move(c);
    c->mods = mods;
    if (state == 0) {
        if (c->key_press && key == SJ_KEY_SPACE) {
            uint16_t a = c->active;
            c->active = SJ__NONE;
            c->key_press = 0;
            sj__mark(c, a, SJ__D_PAINT);
            sj__w_key_up(c, a);
        }
        return;
    }
    if (c->n && c->focus != SJ__NONE && !sj__disabled(c, c->focus) &&
        sj__w_key(c, c->focus, key, mods, state == 2))
        return;
    if (c->n) {
        if (key == SJ_KEY_ESCAPE && c->key_press) { sj__cancel_key_press(c); return; }
        if (key == SJ_KEY_TAB && !(app_mods & ~SJ_MOD_SHIFT)) {
            b = sj__tab_next(c, (app_mods & SJ_MOD_SHIFT) ? -1 : 1);
            if (b != SJ__NONE) sj__set_focus(c, b, 1);
            return;
        }
        if ((key == SJ_KEY_ENTER || key == SJ_KEY_ESCAPE) && state == 1 && !app_mods &&
            (b = sj__flagged_button(c, key == SJ_KEY_ENTER ? SJ_F_DEFAULT : SJ_F_CANCEL)) != SJ__NONE) {
            if (c->desc[b].id) sj__emit(c, SJ_CLICK, c->desc[b].id, 1, 0);
            return;
        }
        if (key == SJ_KEY_ESCAPE && state == 1 && !app_mods && (b = (uint16_t)sj__scope(c)) != 0) {
            sj__emit(c, SJ_CLOSE, c->desc[b].id, 0, 0);  /* a dialog without a cancel button */
            return;
        }
    }
    sj__emit(c, SJ_KEY, c->n && c->focus != SJ__NONE ? c->desc[c->focus].id : 0, key, app_mods);
}

void sj_push_focus(sj_ctx *c, int focused)
{
    if (!c) return;
    c->win_active = (uint8_t)!!focused;
    if (c->ed.node != SJ__NONE) {             /* the caret shows only in the active window */
        sj__mark(c, c->ed.node, SJ__D_PAINT);
        if (focused) sj__edit_wake(c);
    }
    if (focused) return;
#ifndef SJ_NO_LIST
    sj__popup_close(c);
#endif
    if (c->active != SJ__NONE) {             /* window lost the focus mid-press */
        uint16_t a = c->active;
        int keyed = c->key_press;
        c->active = SJ__NONE;
        c->key_press = 0;
        sj__mark(c, a, SJ__D_PAINT);
        if (!keyed) sj__w_release(c, a, 0);
    }
    c->mouse_in = 0;
    c->move_pending = 1;
}

void sj_push_close(sj_ctx *c)
{
    if (!c) return;
    sj__emit(c, SJ_CLOSE, 0, 0, 0);
    c->close_pending = 1;
}

void sj_push_wake(sj_ctx *c)
{
    if (c) sj__emit(c, SJ_WAKE, 0, 0, 0);
}

/* ---- the loop ------------------------------------------------------------------------------------ */

/* Every text size changes: the same full relayout as a new scale. */
void sj_set_font(sj_ctx *c, const sj_font *font)
{
    unsigned i;
    sj_rect all;
    if (!c) return;
    memset(&c->font, 0, sizeof c->font);
    if (font && font->metrics && font->advance && font->glyph) c->font = *font;
    for (i = 0; i < c->n; i++) c->nodes[i].dirty |= SJ__D_LAYOUT | SJ__D_CHILD | SJ__D_PAINT;
    c->layout_pending = 1;
    all.x = 0; all.y = 0; all.w = c->win_w; all.h = c->win_h;
    sj__damage(c, all);
}

void sj_set_target(sj_ctx *c, const sj_target *t)
{
    if (!c) return;
    memset(&c->target, 0, sizeof c->target);
    if (t) c->target = *t;
    c->mode = SJ__MODE_OFFSCREEN;
}

void sj_wake(sj_ctx *c)
{
    if (!c) return;
#ifndef SJ_NO_BACKEND
    if (c->mode != SJ__MODE_OFFSCREEN) { sj_plat_wake(c); return; }
#endif
    if (c->target.wake) c->target.wake(c->target.user);
}

/* Calls sync on every node the app touched. */
static void sj__sync_pass(sj_ctx *c)
{
    unsigned i = 0;
    while (i < c->n) {
        sj__node *N = &c->nodes[i];
        if (!N->dirty) { i = c->desc[i].end; continue; }
        if (N->dirty & SJ__D_TOUCHED) {
            N->dirty &= (uint8_t)~SJ__D_TOUCHED;
            sj__w_sync(c, i);
        }
        i = (N->dirty & SJ__D_CHILD) ? i + 1 : c->desc[i].end;
    }
}

/* Turns paint marks into damage and clears every dirty bit. */
static void sj__collect_pass(sj_ctx *c)
{
    unsigned i = 0, hidden_end = 0;
    while (i < c->n) {
        sj__node *N = &c->nodes[i];
        unsigned bits = N->dirty;
        if (!bits) { i = c->desc[i].end; continue; }
        N->dirty = 0;
        if ((N->state & SJ__S_HIDDEN) && hidden_end <= i) hidden_end = c->desc[i].end;
        if ((bits & SJ__D_PAINT) && i >= hidden_end) sj__damage_node(c, i);
        i = (bits & SJ__D_CHILD) ? i + 1 : c->desc[i].end;
    }
}

#ifndef SJ_NO_BACKEND
static int sj__logical(const sj_ctx *c, int px)
{
    return (px * 256 + c->scale - 1) / c->scale;
}

static int sj__open_window(sj_ctx *c)
{
    sj_plat_window win;
    const sj_node_desc *d = &c->desc[0];
    int len;
    sj__layout(c);                                   /* measured size at the current scale */
    win.title = sj__node_text(c, 0, &len);
    win.min_w = sj__c16(sj__logical(c, c->nodes[0].mw));
    win.min_h = sj__c16(sj__logical(c, c->nodes[0].mh));
    win.w = SJ__MAX(d->w, win.min_w);
    win.h = SJ__MAX(d->h, win.min_h);
    win.resizable = !(d->flags & SJ_F_NORESIZE);
    if (!sj_plat_open(c, &win)) {
        sj__error(c, "could not open the window", NULL, 0);
        return 0;
    }
    c->open = 1;
    c->min_w = c->nodes[0].mw;
    c->min_h = c->nodes[0].mh;
    return 1;
}
#endif

int32_t sj_frame(sj_ctx *c)
{
    unsigned long arranged;
    int32_t t;
    if (!c) return -1;
    sj__flush_move(c);
    if (!c->n) return -1;
#ifndef SJ_NO_BACKEND
    if (c->mode == SJ__MODE_WINDOW) {
        if (!c->open && !sj__open_window(c)) { c->quit = 1; return -1; }
        if (c->open && (c->nodes[0].mw != c->min_w || c->nodes[0].mh != c->min_h)) {
            c->min_w = c->nodes[0].mw;
            c->min_h = c->nodes[0].mh;
            sj_plat_set_min_size(c, sj__c16(sj__logical(c, c->min_w)),
                                 sj__c16(sj__logical(c, c->min_h)));
        }
    }
#endif
    if (!c->fb.pixels) return -1;
    if (c->nodes[0].dirty & (SJ__D_CHILD | SJ__D_TOUCHED)) sj__sync_pass(c);
    arranged = c->stats.arranged;
    sj__layout(c);
    if (arranged != c->stats.arranged && c->active == SJ__NONE) {
        c->move_pending = 1;                 /* things moved under a still pointer */
        sj__flush_move(c);
    }
    if (c->moved) { c->moved = 0; sj__emit(c, SJ_LAYOUT, 0, 0, 0); }
    t = sj__edit_frame(c);
    if (c->nodes[0].dirty) sj__collect_pass(c);
    if (c->n_damage) {
        sj__render(c);
#ifndef SJ_NO_BACKEND
        if (c->mode == SJ__MODE_WINDOW) sj_plat_present(c, c->damage, c->n_damage);
#endif
        if (c->mode == SJ__MODE_OFFSCREEN && c->target.push) {
            int k;
            for (k = 0; k < c->n_damage; k++) {
                sj_rect r = c->damage[k];
                const unsigned char *px = (const unsigned char *)c->fb.pixels +
                    (r.y - c->fb.y0) * c->fb.stride + (r.x - c->fb.x0) * (int)sizeof(sj__pixel);
                c->target.push(c->target.user, r.x, r.y, r.w, r.h, px, c->fb.stride);
            }
        }
        c->n_damage = 0;
    }
    c->stats.frames++;
    return t;
}

int sj_wait(sj_ctx *c)
{
    int32_t t;
    if (!c) return 0;
    if (c->mode == SJ__MODE_NONE) {
#ifdef SJ_NO_BACKEND
        sj__error(c, "no backend: call sj_set_target first", NULL, 0);
        return 0;
#else
        c->mode = SJ__MODE_WINDOW;
#endif
    }
    /* the window closes once the app has seen SJ_CLOSE without cancelling it */
    if (c->quit || c->close_pending == 2 || (c->mode == SJ__MODE_WINDOW && !c->n)) {
        if (!c->n && !c->quit) sj__error(c, "nothing loaded", NULL, 0);
#ifndef SJ_NO_BACKEND
        if (c->open) { sj_plat_close(c); c->open = 0; }
#endif
        c->quit = 1;
        return 0;
    }
    t = sj_frame(c);
    if (c->quit) return 0;
    if (c->ev_head != c->ev_tail) return 1;
#ifndef SJ_NO_BACKEND
    if (c->mode == SJ__MODE_WINDOW) { sj_plat_wait(c, t); return 1; }
#endif
    if (c->target.wait) c->target.wait(c->target.user, t);
    return 1;
}
