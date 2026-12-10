/* The scroll area: one child, laid out at its own size along the scrolling
   axes and moved by the offsets. Bars show only while the content overflows. */

#ifndef SJ_NO_SCROLL
/* The visible part: the node without the strips kept for the bars. */
static sj_rect sj__scroll_view(const sj_ctx *c, unsigned i)
{
    sj_rect r = sj__node_rect(c, i);
    int bar = sj__px(c, SJ__BAR_W);
    if (c->desc[i].flags & SJ_F_SCROLL_Y) r.w = sj__c16(SJ__MAX(0, r.w - bar));
    if (c->desc[i].flags & SJ_F_SCROLL_X) r.h = sj__c16(SJ__MAX(0, r.h - bar));
    return r;
}

static void sj__scroll_content(const sj_ctx *c, unsigned i, int *cw, int *ch)
{
    unsigned j = i + 1;
    *cw = *ch = 0;
    if (j < c->desc[i].end && !(c->nodes[j].state & SJ__S_HIDDEN)) {
        *cw = c->nodes[j].w;
        *ch = c->nodes[j].h;
    }
}

static void sj__scroll_measure(sj_ctx *c, unsigned i, int *w, int *h)
{
    unsigned f = c->desc[i].flags, j = i + 1;
    int bar = sj__px(c, SJ__BAR_W), cw = 0, ch = 0;
    if (j < c->desc[i].end && !(c->nodes[j].state & SJ__S_HIDDEN)) { cw = c->nodes[j].mw; ch = c->nodes[j].mh; }
    *w = (f & SJ_F_SCROLL_X) ? sj__px(c, SJ__SCROLL_MIN) : cw + ((f & SJ_F_SCROLL_Y) ? bar : 0);
    *h = (f & SJ_F_SCROLL_Y) ? sj__px(c, SJ__SCROLL_MIN) : ch + ((f & SJ_F_SCROLL_X) ? bar : 0);
}

static void sj__scroll_arrange(sj_ctx *c, unsigned i)
{
    sj__ext_scroll *e = SJ__EXT(c, i, sj__ext_scroll);
    sj_rect v = sj__scroll_view(c, i);
    unsigned f = c->desc[i].flags, j = i + 1;
    int cw, ch;
    if (j >= c->desc[i].end || (c->nodes[j].state & SJ__S_HIDDEN)) return;
    cw = (f & SJ_F_SCROLL_X) ? SJ__MAX(c->nodes[j].mw, v.w) : v.w;
    ch = (f & SJ_F_SCROLL_Y) ? SJ__MAX(c->nodes[j].mh, v.h) : v.h;
    e->sx = sj__c16(SJ__MAX(0, SJ__MIN(e->sx, cw - v.w)));
    e->sy = sj__c16(SJ__MAX(0, SJ__MIN(e->sy, ch - v.h)));
    sj__place(c, j, v.x - e->sx, v.y - e->sy, cw, ch);
}

/* The bar track along an axis (0 x, 1 y); empty when that axis fits. */
static sj_rect sj__scroll_track(const sj_ctx *c, unsigned i, int axis)
{
    sj_rect v = sj__scroll_view(c, i), t;
    int cw, ch, bar = sj__px(c, SJ__BAR_W);
    sj__scroll_content(c, i, &cw, &ch);
    t = v;
    if (axis) {
        if (!(c->desc[i].flags & SJ_F_SCROLL_Y) || ch <= v.h) { t.w = t.h = 0; return t; }
        t.x = sj__c16(v.x + v.w);
        t.w = sj__c16(bar);
    } else {
        if (!(c->desc[i].flags & SJ_F_SCROLL_X) || cw <= v.w) { t.w = t.h = 0; return t; }
        t.y = sj__c16(v.y + v.h);
        t.h = sj__c16(bar);
    }
    return t;
}

/* 1 + axis of the bar under (x, y), or 0. */
static int sj__scroll_bar_at(const sj_ctx *c, unsigned i, int x, int y)
{
    if (sj__in_rect(sj__scroll_track(c, i, 1), x, y)) return 2;
    if (sj__in_rect(sj__scroll_track(c, i, 0), x, y)) return 1;
    return 0;
}

static void sj__scroll_by(sj_ctx *c, unsigned i, int dx, int dy)
{
    sj__ext_scroll *e = SJ__EXT(c, i, sj__ext_scroll);
    e->sx = sj__c16(e->sx + dx);
    e->sy = sj__c16(e->sy + dy);
    sj__mark(c, i, SJ__D_ARRANGE | SJ__D_PAINT);
}

/* Offsets a bar drag or press gives, for an axis. */
static void sj__scroll_bar_to(sj_ctx *c, unsigned i, int axis, int p, int page)
{
    sj__ext_scroll *e = SJ__EXT(c, i, sj__ext_scroll);
    sj_rect t = sj__scroll_track(c, i, axis), v = sj__scroll_view(c, i);
    int cw, ch, pos, size, len = axis ? t.h : t.w, view = axis ? v.h : v.w, off = axis ? e->sy : e->sx;
    int content;
    sj__scroll_content(c, i, &cw, &ch);
    content = axis ? ch : cw;
    sj__thumb(c, len, view, content, off, &pos, &size);
    p -= axis ? t.y : t.x;
    if (page) {
        if (p >= pos && p < pos + size) { e->grab = sj__c16(p - pos); e->drag = (uint8_t)(1 + axis); return; }
        off += p < pos ? -view : view;
    } else {
        off = (int)sj__thumb_off(len, size, view, content, p - e->grab);
    }
    if (axis) e->sy = sj__c16(off); else e->sx = sj__c16(off);
    sj__mark(c, i, SJ__D_ARRANGE | SJ__D_PAINT);
}

static void sj__scroll_press(sj_ctx *c, unsigned i)
{
    int bar = sj__scroll_bar_at(c, i, c->mx, c->my);
    SJ__EXT(c, i, sj__ext_scroll)->drag = 0;
    if (bar) sj__scroll_bar_to(c, i, bar - 1, bar == 2 ? c->my : c->mx, 1);
}

static void sj__scroll_drag(sj_ctx *c, unsigned i)
{
    int d = SJ__EXT(c, i, sj__ext_scroll)->drag;
    if (d) sj__scroll_bar_to(c, i, d - 1, d == 2 ? c->my : c->mx, 0);
}

static int sj__scroll_wheel(sj_ctx *c, unsigned i, int dx, int dy)
{
    const sj__ext_scroll *e = SJ__EXT(c, i, const sj__ext_scroll);
    sj_rect v = sj__scroll_view(c, i);
    int cw, ch, step = sj__line_height(c, sj__fpx(c, sj__style_get(c, SJ__SK_LABEL, 0))) * SJ__WHEEL_LINES;
    int nx, ny;
    unsigned f = c->desc[i].flags;
    sj__scroll_content(c, i, &cw, &ch);
    if (!(f & SJ_F_SCROLL_Y) && !dx) { dx = dy; dy = 0; }     /* a plain wheel on a horizontal area */
    nx = (f & SJ_F_SCROLL_X) ? SJ__MAX(0, SJ__MIN(e->sx + dx * step / 120, cw - v.w)) : e->sx;
    ny = (f & SJ_F_SCROLL_Y) ? SJ__MAX(0, SJ__MIN(e->sy + dy * step / 120, ch - v.h)) : e->sy;
    if (nx == e->sx && ny == e->sy) return 0;
    sj__scroll_by(c, i, nx - e->sx, ny - e->sy);
    return 1;
}

static void sj__scroll_bars(sj_ctx *c, unsigned i)
{
    const sj__ext_scroll *e = SJ__EXT(c, i, const sj__ext_scroll);
    sj_rect v = sj__scroll_view(c, i);
    int cw, ch;
    sj__scroll_content(c, i, &cw, &ch);
    sj__bar_draw(c, sj__scroll_track(c, i, 1), 1, v.h, ch, e->sy);
    sj__bar_draw(c, sj__scroll_track(c, i, 0), 0, v.w, cw, e->sx);
}

/* Keyboard focus moved to n: every scroll area around it moves just enough. */
static void sj__scroll_to(sj_ctx *c, unsigned n)
{
    sj_rect r = sj__inflate(sj__node_rect(c, n), sj__outset(c));
    unsigned p;
    for (p = c->desc[n].parent; p != SJ__NONE; p = c->desc[p].parent) {
        sj_rect v;
        int dx = 0, dy = 0;
        if (c->desc[p].kind != SJ_K_SCROLL) continue;
        v = sj__scroll_view(c, p);
        if (r.y + r.h > v.y + v.h) dy = r.y + r.h - (v.y + v.h);
        if (r.y - dy < v.y) dy = r.y - v.y;
        if (r.x + r.w > v.x + v.w) dx = r.x + r.w - (v.x + v.w);
        if (r.x - dx < v.x) dx = r.x - v.x;
        if (!dx && !dy) continue;
        sj__scroll_by(c, p, dx, dy);
        r.x = sj__c16(r.x - dx);
        r.y = sj__c16(r.y - dy);
    }
}
#endif
