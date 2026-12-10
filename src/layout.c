/* Layout: rows and columns with grow, padding, gap and align.
   Measure runs bottom-up as a reverse loop over the preorder array; it never
   depends on the space a node is given, so a resize only arranges. Arrange runs
   top-down as a forward loop and skips clean subtrees. */

typedef struct sj__item {
    int base, grow, lo, hi, size;
    uint8_t frozen;
} sj__item;

static int sj__is_container(unsigned kind)
{
    return (sj__traits(kind) & SJ__T_CONTAINER) != 0;
}

/* Containers that stack their children: row-wise or column-wise. */
static int sj__is_row(const sj_node_desc *d)
{
    return d->kind == SJ_K_ROW || (d->kind == SJ_K_RADIOGROUP && (d->flags & SJ_F_ROW));
}

/* A dialog's title line sits above its children. */
static int sj__title_h(sj_ctx *c, unsigned i)
{
#ifndef SJ_NO_DIALOG
    if (c->desc[i].kind == SJ_K_DIALOG) return sj__dialog_title_h(c, i);
#endif
    (void)c; (void)i;
    return 0;
}

/* Laid out by its parent: visible, and not a dialog (those float). */
static int sj__in_flow(const sj_ctx *c, unsigned i)
{
    return !(c->nodes[i].state & SJ__S_HIDDEN) && c->desc[i].kind != SJ_K_DIALOG;
}

/* min (k = 0) or max (k = 2) along an axis (0 = x, 1 = y), physical px */
static int sj__minmax(const sj_ctx *c, unsigned i, int k, int axis, int none)
{
    const sj_node_desc *d = &c->desc[i];
    int v;
    if (!(d->flags & SJ_F_MINMAX)) return none;
    v = (int)c->args[d->args + k + axis];
    return (k == 2 && v <= 0) ? none : sj__px(c, v);
}

static void sj__measure(sj_ctx *c, unsigned i)
{
    const sj_node_desc *d = &c->desc[i];
    sj__node *N = &c->nodes[i];
    int w = 0, h = 0;
#ifndef SJ_NO_SCROLL
    if (d->kind == SJ_K_SCROLL) sj__scroll_measure(c, i, &w, &h);
    else
#endif
#ifndef SJ_NO_TABS
    if (d->kind == SJ_K_TABS) sj__tabs_measure(c, i, &w, &h);
    else
#endif
    if (sj__is_container(d->kind)) {
        int row = sj__is_row(d), main = 0, cross = 0, k = 0;
        unsigned j;
        for (j = i + 1; j < d->end; j = c->desc[j].end) {
            const sj__node *C = &c->nodes[j];
            if (!sj__in_flow(c, j)) continue;
            main += row ? C->mw : C->mh;
            cross = SJ__MAX(cross, row ? C->mh : C->mw);
            k++;
        }
        if (k > 1) main += sj__px(c, d->gap) * (k - 1);
        w = (row ? main : cross) + sj__px(c, d->pad[1]) + sj__px(c, d->pad[3]);
        h = (row ? cross : main) + sj__px(c, d->pad[0]) + sj__px(c, d->pad[2]);
#ifndef SJ_NO_DIALOG
        if (d->kind == SJ_K_DIALOG) sj__dialog_measure(c, i, &w, &h);
#endif
    } else {
        sj__w_measure(c, i, &w, &h);
    }
    if (d->w >= 0) w = sj__px(c, d->w);
    if (d->h >= 0) h = sj__px(c, d->h);
    w = SJ__MAX(SJ__MIN(w, sj__minmax(c, i, 2, 0, 32767)), sj__minmax(c, i, 0, 0, 0));
    h = SJ__MAX(SJ__MIN(h, sj__minmax(c, i, 2, 1, 32767)), sj__minmax(c, i, 0, 1, 0));
    N->mw = sj__c16(w);
    N->mh = sj__c16(h);
    N->dirty = (uint8_t)((N->dirty & ~SJ__D_LAYOUT) | SJ__D_ARRANGE);
    c->stats.measured++;
}

/* Splits free (which may be negative) among the growing items by weight.
   Item k gets free*G_k/G - free*G_(k-1)/G with G_k the prefix sum of the
   weights, so the shares add up to exactly free. Items that hit their min or
   max are frozen and the rest is split again. */
static void sj__distribute(sj__item *it, int k, int free)
{
    int round, j, total = free;
    for (j = 0; j < k; j++) { it[j].size = it[j].base; it[j].frozen = it[j].grow == 0; }
    for (round = 0; round <= k; round++) {
        int32_t g = 0, cum = 0, acc = 0;
        int clamped = 0;
        for (j = 0; j < k; j++) if (!it[j].frozen) g += it[j].grow;
        if (g == 0 || free == 0) break;
        for (j = 0; j < k; j++) {
            int t;
            int32_t share;
            if (it[j].frozen) continue;
            cum += it[j].grow;
            share = (int32_t)((int64_t)free * cum / g) - acc;
            acc += share;
            t = it[j].base + (int)share;
            if (t < it[j].lo) { t = it[j].lo; it[j].frozen = 1; clamped = 1; }
            if (t > it[j].hi) { t = it[j].hi; it[j].frozen = 1; clamped = 1; }
            it[j].size = t;
        }
        if (!clamped) break;
        free = total;
        for (j = 0; j < k; j++) {
            if (it[j].frozen) free -= it[j].size - it[j].base;
            else it[j].size = it[j].base;
        }
    }
}

static void sj__place(sj_ctx *c, unsigned i, int x, int y, int w, int h)
{
    sj__node *N = &c->nodes[i];
    int leaf = !sj__is_container(c->desc[i].kind);
    if (N->x == x && N->y == y && N->w == w && N->h == h) return;
    c->moved = 1;
    if (leaf) sj__damage_node(c, i);
    N->x = sj__c16(x); N->y = sj__c16(y);
    N->w = sj__c16(SJ__MAX(w, 0)); N->h = sj__c16(SJ__MAX(h, 0));
    if (leaf) sj__damage_node(c, i);
    else N->dirty |= SJ__D_ARRANGE;
}

/* Places the children of a row, column or window. */
static void sj__arrange(sj_ctx *c, unsigned i)
{
    const sj_node_desc *d = &c->desc[i];
    const sj__node *N = &c->nodes[i];
    int row = sj__is_row(d);
    int top = sj__px(c, d->pad[0]) + sj__title_h(c, i);
    int x0 = N->x + sj__px(c, d->pad[3]), y0 = N->y + top;
    int iw = SJ__MAX(N->w - sj__px(c, d->pad[1]) - sj__px(c, d->pad[3]), 0);
    int ih = SJ__MAX(N->h - top - sj__px(c, d->pad[2]), 0);
    int main = row ? iw : ih, cross = row ? ih : iw;
    int gap = sj__px(c, d->gap), k = 0, j, used, rest, lead = 0, extra = 0, pos;
    unsigned ch, ca = (unsigned)(d->align >> 3) & 7u, ma = d->align & 7u;
    unsigned char *mark = c->hi;
    sj__item *it;

    for (ch = i + 1; ch < d->end; ch = c->desc[ch].end)
        if (sj__in_flow(c, ch)) k++;
    if (!k) return;
    it = (sj__item *)sj__alloc_scratch(c, (size_t)k * sizeof *it);
    if (!it) { sj__error(c, "out of memory arranging node %d", NULL, (long)i); return; }

    j = 0;
    for (ch = i + 1; ch < d->end; ch = c->desc[ch].end) {
        const sj_node_desc *cd = &c->desc[ch];
        if (!sj__in_flow(c, ch)) continue;
        it[j].base = row ? c->nodes[ch].mw : c->nodes[ch].mh;
        it[j].grow = cd->grow ? cd->grow : ((row ? cd->w : cd->h) == SJ_FILL);
        it[j].lo = sj__minmax(c, ch, 0, !row, 0);
        it[j].hi = sj__minmax(c, ch, 2, !row, 32767);
        j++;
    }
    used = gap * (k - 1);
    for (j = 0; j < k; j++) used += it[j].base;
    sj__distribute(it, k, main - used);
    used = gap * (k - 1);
    for (j = 0; j < k; j++) used += it[j].size;
    rest = main - used;
    if (ma == SJ_A_CENTER) lead = rest / 2;
    else if (ma == SJ_A_END) lead = rest;
    else if (ma == SJ_A_BETWEEN && k > 1) extra = SJ__MAX(rest, 0);
    pos = (row ? x0 : y0) + SJ__MAX(lead, 0);

    j = 0;
    for (ch = i + 1; ch < d->end; ch = c->desc[ch].end) {
        const sj_node_desc *cd = &c->desc[ch];
        unsigned a = (unsigned)(cd->flags >> 8) & 7u;
        int fixed = (row ? cd->h : cd->w) >= 0, cs, co = 0;
        if (!sj__in_flow(c, ch)) continue;
        if (!a) a = ca ? ca : SJ_A_STRETCH;
        if ((row ? cd->h : cd->w) == SJ_FILL) a = SJ_A_STRETCH;
        if (a == SJ_A_STRETCH && !fixed) {
            cs = SJ__MAX(SJ__MIN(cross, sj__minmax(c, ch, 2, row, 32767)), sj__minmax(c, ch, 0, row, 0));
        } else {
            cs = SJ__MIN(row ? c->nodes[ch].mh : c->nodes[ch].mw, cross);
            if (a == SJ_A_CENTER) co = (cross - cs) / 2;
            else if (a == SJ_A_END) co = cross - cs;
        }
        if (row) sj__place(c, ch, pos, y0 + co, it[j].size, cs);
        else     sj__place(c, ch, x0 + co, pos, cs, it[j].size);
        pos += it[j].size + gap;
        if (extra && j < k - 1)
            pos += extra * (j + 1) / (k - 1) - extra * j / (k - 1);
        j++;
    }
    c->hi = mark;
}

static void sj__layout(sj_ctx *c)
{
    unsigned i;
    if (!c->n) return;
    if (c->layout_pending) {
        for (i = c->n; i-- > 0;)
            if (c->nodes[i].dirty & SJ__D_LAYOUT) sj__measure(c, i);
        c->layout_pending = 0;
    }
    sj__place(c, 0, 0, 0, c->win_w, c->win_h);
    for (i = 0; i < c->n;) {
        sj__node *N = &c->nodes[i];
        if ((N->state & SJ__S_HIDDEN) || !(N->dirty & (SJ__D_ARRANGE | SJ__D_CHILD))) {
            i = c->desc[i].end;
            continue;
        }
        if (N->dirty & SJ__D_ARRANGE) {
            unsigned kind = c->desc[i].kind;
            N->dirty &= (uint8_t)~SJ__D_ARRANGE;
            if (sj__is_container(kind)) {
#ifndef SJ_NO_SCROLL
                if (kind == SJ_K_SCROLL) sj__scroll_arrange(c, i);
                else
#endif
#ifndef SJ_NO_TABS
                if (kind == SJ_K_TABS) sj__tabs_arrange(c, i);
                else
#endif
                sj__arrange(c, i);
#ifndef SJ_NO_DIALOG
                if (kind == SJ_K_WINDOW) sj__dialog_place(c);
#endif
                c->stats.arranged++;
            }
        }
        i++;
    }
}
