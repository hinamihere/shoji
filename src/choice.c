/* Widgets that pick one of several: radio group, list, dropdown (and its
   popup), tabs. Plus the scroll bar shared with the scroll area. */

/* ---- scroll bar --------------------------------------------------------------- */

#if !defined(SJ_NO_SCROLL) || !defined(SJ_NO_LIST)
/* Thumb along a track of len px showing view of content px, scrolled by off. */
static void sj__thumb(const sj_ctx *c, int len, int32_t view, int32_t content, int32_t off,
                      int *pos, int *size)
{
    int min = SJ__MIN(len, sj__px(c, SJ__BAR_MIN));
    if (view < 0) view = 0;                       /* a squeezed area: then content > view > ... */
    *size = content > view ? SJ__MAX(min, (int)((int64_t)len * view / content)) : len;
    *pos = content > view ? (int)((int64_t)(len - *size) * off / (content - view)) : 0;
}

static int32_t sj__thumb_off(int len, int size, int32_t view, int32_t content, int p)
{
    if (len <= size || content <= view) return 0;
    p = p < 0 ? 0 : p > len - size ? len - size : p;
    return (int32_t)((int64_t)p * (content - view) / (len - size));
}

static void sj__bar_draw(sj_ctx *c, sj_rect track, int vertical, int32_t view, int32_t content,
                         int32_t off)
{
    int pos, size, in = SJ__MAX(1, sj__px(c, 2));
    sj_rect t = track;
    if (content <= view) return;
    sj__thumb(c, vertical ? track.h : track.w, view, content, off, &pos, &size);
    if (vertical) { t.y = sj__c16(track.y + pos); t.h = sj__c16(size); }
    else          { t.x = sj__c16(track.x + pos); t.w = sj__c16(size); }
    t = sj__inflate(t, -in);
    sj__dl_rrect(c, t, SJ__MIN(t.w, t.h) / 2, (c->theme->muted & 0xFFFFFFu) | 0x99000000u);
}
#endif

/* ---- radio --------------------------------------------------------------------- */

#ifndef SJ_NO_RADIO
/* Its value arg, else its place among the group's radios. */
static int sj__radio_value(const sj_ctx *c, unsigned r)
{
    const sj_node_desc *d = &c->desc[r];
    unsigned a = (d->flags & SJ_F_MINMAX) ? 4u : 0u, j;
    int k = 0;
    if (d->nargs > a) return (int)c->args[d->args + a];
    for (j = d->parent + 1u; j < r; j = c->desc[j].end) k += c->desc[j].kind == SJ_K_RADIO;
    return k;
}

/* The radio that shows the group's focus: the checked one, else the first enabled. */
static unsigned sj__radio_focus_item(const sj_ctx *c, unsigned g)
{
    unsigned j, first = SJ__NONE;
    int v = *sj__value_ptr((sj_ctx *)c, g);
    for (j = g + 1; j < c->desc[g].end; j = c->desc[j].end) {
        if (c->desc[j].kind != SJ_K_RADIO || sj__disabled(c, j) || (c->nodes[j].state & SJ__S_HIDDEN))
            continue;
        if (sj__radio_value(c, j) == v) return j;
        if (first == SJ__NONE) first = j;
    }
    return first;
}

static void sj__radio_set(sj_ctx *c, unsigned g, int v)
{
    int *p = sj__value_ptr(c, g);
    unsigned j;
    if (*p == v) return;
    *p = v;
    for (j = g + 1; j < c->desc[g].end; j = c->desc[j].end) sj__mark(c, j, SJ__D_PAINT);
    sj__emit_from(c, g, SJ_CHANGE, v);
}

static int sj__radio_key(sj_ctx *c, unsigned g, int key)
{
    unsigned cur = sj__radio_focus_item(c, g), j, prev = SJ__NONE, next = SJ__NONE, first = SJ__NONE, last = SJ__NONE;
    int seen = 0;
    if (cur == SJ__NONE) return 0;
    for (j = g + 1; j < c->desc[g].end; j = c->desc[j].end) {
        if (c->desc[j].kind != SJ_K_RADIO || sj__disabled(c, j) || (c->nodes[j].state & SJ__S_HIDDEN))
            continue;
        if (first == SJ__NONE) first = j;
        last = j;
        if (j == cur) seen = 1;
        else if (!seen) prev = j;
        else if (next == SJ__NONE) next = j;
    }
    switch (key) {
    case SJ_KEY_UP: case SJ_KEY_LEFT:    j = prev != SJ__NONE ? prev : last; break;
    case SJ_KEY_DOWN: case SJ_KEY_RIGHT: j = next != SJ__NONE ? next : first; break;
    case SJ_KEY_SPACE:                   j = cur; break;
    default: return 0;
    }
    sj__radio_set(c, g, sj__radio_value(c, j));
    return 1;
}
#endif

/* ---- items of a list or dropdown --------------------------------------------- */

#ifndef SJ_NO_LIST
static unsigned sj__items_arg(const sj_ctx *c, unsigned i)
{
    const sj_node_desc *d = &c->desc[i];
    return ((d->flags & SJ_F_MINMAX) ? 4u : 0u) + (d->kind == SJ_K_LIST);
}

static int sj__item_count(const sj_ctx *c, unsigned i)
{
    const sj__ext_list *e = SJ__EXT(c, i, const sj__ext_list);
    unsigned a = sj__items_arg(c, i);
    if (e->items) return e->count;
    return c->desc[i].nargs > a ? (int)(c->desc[i].nargs - a) : 0;
}

static const char *sj__item_text(const sj_ctx *c, unsigned i, int k, int *len)
{
    const sj__ext_list *e = SJ__EXT(c, i, const sj__ext_list);
    const char *s;
    if (e->items) s = e->items[k] ? e->items[k] : "";
    else s = c->strings + c->args[c->desc[i].args + sj__items_arg(c, i) + (unsigned)k];
    *len = (int)strlen(s);
    return s;
}

static int sj__row_h(const sj_ctx *c, const sj__style *s)
{
    return sj__line_height(c, sj__fpx(c, s)) + 2 * sj__px(c, SJ__ROW_PAD);
}

/* Rows of a list or popup inside in, scrolled by top. mark is the row drawn
   in the accent (strong) or selection color; hover gets the hover color. */
static void sj__rows_draw(sj_ctx *c, unsigned i, const sj__style *s, sj_rect in, int32_t top,
                          int mark, int strong, int hover)
{
    int rh = sj__row_h(c, s), n = sj__item_count(c, i), fp = sj__fpx(c, s), k, len;
    int px = sj__px(c, s->pad_x);
    k = (int)(top / rh);
    sj__dl_clip_push(c, in);
    for (; k < n; k++) {
        sj_rect row = in;
        const char *t;
        int y = in.y + (int)((int64_t)k * rh - top);
        if (y >= in.y + in.h) break;
        row.y = sj__c16(y);
        row.h = sj__c16(rh);
        if (k == mark) sj__dl_rect(c, row, strong ? s->accent : sj__mix(s->bg, s->accent, 72));
        else if (k == hover) sj__dl_rect(c, row, s->bg_hover);
        t = sj__item_text(c, i, k, &len);
        sj__draw_line(c, row, fp, row.x + px, k == mark && strong ? s->accent_fg : s->fg, t, len);
    }
    sj__dl_clip_pop(c);
}

/* ---- list ------------------------------------------------------------------------- */

typedef struct sj__lgeo {
    sj_rect in, rows, bar;            /* rows: in without the bar */
    int rh, n;
    int32_t content;
} sj__lgeo;

static void sj__list_geo(sj_ctx *c, unsigned i, sj__lgeo *g)
{
    const sj__style *s = sj__style_of(c, i);
    g->in = sj__inflate(sj__node_rect(c, i), -sj__pxb(c, s->border_w));
    g->rh = sj__row_h(c, s);
    g->n = sj__item_count(c, i);
    g->content = (int32_t)g->n * g->rh;
    g->rows = g->bar = g->in;
    g->bar.w = 0;
    if (g->content > g->in.h) {
        g->bar.w = sj__c16(sj__px(c, SJ__BAR_W));
        g->rows.w = sj__c16(g->in.w - g->bar.w);
        g->bar.x = sj__c16(g->rows.x + g->rows.w);
    }
}

static void sj__list_scroll(sj_ctx *c, unsigned i, const sj__lgeo *g, int32_t top)
{
    sj__ext_list *e = SJ__EXT(c, i, sj__ext_list);
    int32_t max = SJ__MAX(0, g->content - g->in.h);
    top = top < 0 ? 0 : top > max ? max : top;
    if (top == e->top) return;
    e->top = top;
    sj__mark(c, i, SJ__D_PAINT);
}

static void sj__list_select(sj_ctx *c, unsigned i, int row)
{
    sj__lgeo g;
    sj__ext_list *e = SJ__EXT(c, i, sj__ext_list);
    int *v = sj__value_ptr(c, i);
    int32_t y;
    sj__list_geo(c, i, &g);
    if (row < 0 || row >= g.n) return;
    y = (int32_t)row * g.rh;
    if (y < e->top) sj__list_scroll(c, i, &g, y);
    else if (y + g.rh > e->top + g.in.h) sj__list_scroll(c, i, &g, y + g.rh - g.in.h);
    if (*v == row) return;
    *v = row;
    sj__mark(c, i, SJ__D_PAINT);
    sj__emit_from(c, i, SJ_CHANGE, row);
}

static int sj__list_row_at(sj_ctx *c, unsigned i, const sj__lgeo *g, int y)
{
    int32_t k = (y - g->in.y + SJ__EXT(c, i, sj__ext_list)->top) / g->rh;
    return k < 0 ? 0 : k >= g->n ? g->n - 1 : (int)k;
}

static void sj__list_press(sj_ctx *c, unsigned i)
{
    sj__ext_list *e = SJ__EXT(c, i, sj__ext_list);
    sj__lgeo g;
    sj__list_geo(c, i, &g);
    e->grab = -1;
    if (g.bar.w && c->mx >= g.bar.x) {
        int pos, size;
        sj__thumb(c, g.bar.h, g.in.h, g.content, e->top, &pos, &size);
        if (c->my >= g.bar.y + pos && c->my < g.bar.y + pos + size) e->grab = (int16_t)(c->my - g.bar.y - pos);
        else sj__list_scroll(c, i, &g, e->top + (c->my < g.bar.y + pos ? -g.in.h : g.in.h));
        return;
    }
    if (!g.n || c->my - g.in.y + e->top >= g.content) return;
    sj__list_select(c, i, sj__list_row_at(c, i, &g, c->my));
    if (c->clicks == 2) sj__emit_from(c, i, SJ_SUBMIT, *sj__value_ptr(c, i));
}

static void sj__list_drag(sj_ctx *c, unsigned i)
{
    sj__ext_list *e = SJ__EXT(c, i, sj__ext_list);
    sj__lgeo g;
    sj__list_geo(c, i, &g);
    if (e->grab >= 0) {
        int pos, size;
        sj__thumb(c, g.bar.h, g.in.h, g.content, e->top, &pos, &size);
        sj__list_scroll(c, i, &g, sj__thumb_off(g.bar.h, size, g.in.h, g.content, c->my - g.bar.y - e->grab));
    } else if (g.n && c->clicks == 1) {
        sj__list_select(c, i, sj__list_row_at(c, i, &g, c->my));
    }
}

static int sj__list_key(sj_ctx *c, unsigned i, int key)
{
    sj__lgeo g;
    int cur = *sj__value_ptr(c, i), page;
    sj__list_geo(c, i, &g);
    page = SJ__MAX(1, g.in.h / g.rh - 1);
    switch (key) {
    case SJ_KEY_UP:        cur = cur < 0 ? 0 : cur - 1; break;
    case SJ_KEY_DOWN:      cur = cur + 1; break;
    case SJ_KEY_PAGE_UP:   cur -= page; break;
    case SJ_KEY_PAGE_DOWN: cur = cur < 0 ? page : cur + page; break;
    case SJ_KEY_HOME:      cur = 0; break;
    case SJ_KEY_END:       cur = g.n - 1; break;
    case SJ_KEY_ENTER:
        if (cur >= 0 && cur < g.n) sj__emit_from(c, i, SJ_SUBMIT, cur);
        return 1;
    default: return 0;
    }
    if (g.n) sj__list_select(c, i, cur < 0 ? 0 : cur >= g.n ? g.n - 1 : cur);
    return 1;
}

static int sj__list_wheel(sj_ctx *c, unsigned i, int dy)
{
    sj__ext_list *e = SJ__EXT(c, i, sj__ext_list);
    int32_t old = e->top;
    sj__lgeo g;
    sj__list_geo(c, i, &g);
    sj__list_scroll(c, i, &g, e->top + (int32_t)dy * SJ__WHEEL_LINES * g.rh / 120);
    return e->top != old;
}

/* Hover follows the pointer row by row: only a row change repaints. */
static void sj__list_hover(sj_ctx *c, unsigned i)
{
    sj__ext_list *e = SJ__EXT(c, i, sj__ext_list);
    sj__lgeo g;
    int h = -1;
    sj__list_geo(c, i, &g);
    if (c->mouse_in && sj__in_rect(g.rows, c->mx, c->my) && c->my - g.in.y + e->top < g.content)
        h = sj__list_row_at(c, i, &g, c->my);
    if (h == e->hover) return;
    e->hover = (int16_t)h;
    sj__mark(c, i, SJ__D_PAINT);
}

static void sj__list_draw(sj_ctx *c, unsigned i, const sj__style *s, unsigned vs)
{
    const sj__ext_list *e = SJ__EXT(c, i, const sj__ext_list);
    sj_rect r = sj__node_rect(c, i);
    int rad = sj__px(c, s->radius);
    sj__lgeo g;
    sj__list_geo(c, i, &g);
    sj__dl_rrect(c, r, rad, (vs & SJ__VS_DISABLED) ? c->theme->disabled_bg : s->bg);
    sj__rows_draw(c, i, s, g.rows, e->top, *sj__value_ptr(c, i), c->focus == i,
                  c->hot == i ? e->hover : -1);
    if (g.bar.w) sj__bar_draw(c, g.bar, 1, g.in.h, g.content, e->top);
    if (!g.n && c->desc[i].text != SJ__NONE) {
        const char *t = c->strings + c->desc[i].text;
        sj_rect top = g.in;
        top.h = sj__c16(g.rh);
        sj__draw_line(c, top, sj__fpx(c, s), top.x + sj__px(c, s->pad_x), c->theme->placeholder,
                      t, (int)strlen(t));
    }
    sj__dl_border(c, r, rad, sj__pxb(c, s->border_w), c->focus == i ? s->accent : s->border);
    if (vs & SJ__VS_RING) sj__draw_ring(c, r, rad);
}

/* ---- dropdown and its popup ------------------------------------------------------- */

static const sj__style *sj__popup_style(sj_ctx *c) { return sj__style_get(c, SJ__SK_LIST, 0); }

static void sj__popup_damage(sj_ctx *c)
{
    sj__damage(c, sj__inflate(c->popup_r, sj__px(c, 3)));
}

static void sj__popup_close(sj_ctx *c)
{
    if (c->popup == SJ__NONE) return;
    sj__popup_damage(c);
    sj__mark(c, c->popup, SJ__D_PAINT);
    c->popup = SJ__NONE;
}

/* Scrolls the popup so row k shows. */
static void sj__popup_show_row(sj_ctx *c, int k)
{
    int rh = sj__row_h(c, sj__popup_style(c)), view = c->popup_r.h - 2 * sj__pxb(c, sj__popup_style(c)->border_w);
    if ((int32_t)k * rh < c->popup_top) c->popup_top = (int32_t)k * rh;
    if ((int32_t)(k + 1) * rh > c->popup_top + view) c->popup_top = (int32_t)(k + 1) * rh - view;
}

/* Below the dropdown, or above when only that fits; never outside the window. */
static void sj__popup_open(sj_ctx *c, unsigned i)
{
    const sj__style *s = sj__popup_style(c);
    sj_rect r = sj__node_rect(c, i), p;
    int n = sj__item_count(c, i), rh = sj__row_h(c, s), bw = sj__pxb(c, s->border_w), k, len;
    int w = r.w, h, gap = sj__px(c, 2), below, above, sel = *sj__value_ptr(c, i);
    if (n <= 0) return;
    for (k = 0; k < n && k < 64; k++) {
        const char *t = sj__item_text(c, i, k, &len);
        w = SJ__MAX(w, sj__text_width(c, sj__fpx(c, s), t, len) + 2 * sj__px(c, s->pad_x) + 2 * bw +
                       sj__px(c, SJ__BAR_W));
    }
    h = SJ__MIN(n, SJ__POPUP_ROWS) * rh + 2 * bw;
    below = c->win_h - (r.y + r.h + gap);
    above = r.y - gap;
    if (h > below && (h <= above || above > below)) h = SJ__MIN(h, above);
    else h = SJ__MIN(h, below);
    p.x = sj__c16(SJ__MAX(0, SJ__MIN(r.x, c->win_w - w)));
    p.y = sj__c16(h <= below ? r.y + r.h + gap : r.y - gap - h);
    p.w = sj__c16(SJ__MIN(w, c->win_w));
    p.h = sj__c16(h);
    c->popup = (uint16_t)i;
    c->popup_r = p;
    c->popup_top = 0;
    c->popup_hover = (int16_t)(sel >= 0 && sel < n ? sel : 0);
    sj__popup_show_row(c, c->popup_hover);
    sj__popup_damage(c);
    sj__mark(c, i, SJ__D_PAINT);
}

static int sj__popup_geo(sj_ctx *c, sj__lgeo *g)
{
    const sj__style *s = sj__popup_style(c);
    g->in = sj__inflate(c->popup_r, -sj__pxb(c, s->border_w));
    g->rh = sj__row_h(c, s);
    g->n = sj__item_count(c, c->popup);
    g->content = (int32_t)g->n * g->rh;
    g->rows = g->bar = g->in;
    g->bar.w = 0;
    if (g->content > g->in.h) {
        g->bar.w = sj__c16(sj__px(c, SJ__BAR_W));
        g->rows.w = sj__c16(g->in.w - g->bar.w);
        g->bar.x = sj__c16(g->rows.x + g->rows.w);
    }
    return g->n;
}

static void sj__popup_pick(sj_ctx *c, int k)
{
    unsigned i = c->popup;
    int *v = sj__value_ptr(c, i);
    sj__popup_close(c);
    if (k < 0 || k >= sj__item_count(c, i) || *v == k) return;
    *v = k;
    sj__emit_from(c, i, SJ_CHANGE, k);
}

static int sj__popup_row_at(sj_ctx *c, int x, int y)
{
    sj__lgeo g;
    if (!sj__popup_geo(c, &g) || !sj__in_rect(g.rows, x, y)) return -1;
    return (int)((y - g.in.y + c->popup_top) / g.rh);
}

static void sj__popup_move(sj_ctx *c)
{
    int k = sj__popup_row_at(c, c->mx, c->my);
    if (k < 0 || k >= sj__item_count(c, c->popup) || k == c->popup_hover) return;
    c->popup_hover = (int16_t)k;
    sj__popup_damage(c);
}

static void sj__popup_wheel(sj_ctx *c, int dy)
{
    sj__lgeo g;
    int32_t top;
    sj__popup_geo(c, &g);
    top = c->popup_top + (int32_t)dy * SJ__WHEEL_LINES * g.rh / 120;
    top = SJ__MAX(0, SJ__MIN(top, g.content - g.in.h));
    if (top == c->popup_top) return;
    c->popup_top = top;
    sj__popup_damage(c);
}

static void sj__popup_draw(sj_ctx *c)
{
    const sj__style *s = sj__popup_style(c);
    sj_rect r = c->popup_r, sh = r;
    int rad = sj__px(c, s->radius);
    sj__lgeo g;
    sj__popup_geo(c, &g);
    sh.y = sj__c16(sh.y + sj__px(c, 2));
    sj__dl_rrect(c, sj__inflate(sh, sj__px(c, 1)), rad + 1, 0x22000000u);
    sj__dl_rrect(c, r, rad, s->bg);
    sj__rows_draw(c, c->popup, s, g.rows, c->popup_top, c->popup_hover, 1, -1);
    if (g.bar.w) sj__bar_draw(c, g.bar, 1, g.in.h, g.content, c->popup_top);
    sj__dl_border(c, r, rad, sj__pxb(c, s->border_w), s->border);
}

static int sj__dropdown_key(sj_ctx *c, unsigned i, int key, int mods, int repeat)
{
    int n = sj__item_count(c, i), *v = sj__value_ptr(c, i);
    if (c->popup == i) {
        int k = c->popup_hover;
        switch (key) {
        case SJ_KEY_UP:        k--; break;
        case SJ_KEY_DOWN:      k++; break;
        case SJ_KEY_PAGE_UP:   k -= SJ__POPUP_ROWS; break;
        case SJ_KEY_PAGE_DOWN: k += SJ__POPUP_ROWS; break;
        case SJ_KEY_HOME:      k = 0; break;
        case SJ_KEY_END:       k = n - 1; break;
        case SJ_KEY_ENTER: case SJ_KEY_SPACE: sj__popup_pick(c, k); return 1;
        case SJ_KEY_ESCAPE:    sj__popup_close(c); return 1;
        case SJ_KEY_TAB:       sj__popup_close(c); return 0;
        default: return 1;
        }
        k = SJ__MAX(0, SJ__MIN(k, n - 1));
        if (k != c->popup_hover) {
            c->popup_hover = (int16_t)k;
            sj__popup_show_row(c, k);
            sj__popup_damage(c);
        }
        return 1;
    }
    if ((key == SJ_KEY_SPACE || key == SJ_KEY_ENTER || key == SJ_KEY_F4 ||
         (key == SJ_KEY_DOWN && (mods & SJ_MOD_ALT))) && !repeat) {
        sj__popup_open(c, i);
        return 1;
    }
    if ((key == SJ_KEY_UP || key == SJ_KEY_DOWN) && n) {
        int k = key == SJ_KEY_UP ? *v - 1 : *v + 1;
        k = SJ__MAX(0, SJ__MIN(k, n - 1));
        if (k != *v) {
            *v = k;
            sj__mark(c, i, SJ__D_PAINT);
            sj__emit_from(c, i, SJ_CHANGE, k);
        }
        return 1;
    }
    return 0;
}

/* Text width of the widest item (the first 64) plus the chevron. */
static int sj__dropdown_width(sj_ctx *c, unsigned i, const sj__style *s)
{
    int n = sj__item_count(c, i), k, len, w = 0, fp = sj__fpx(c, s);
    for (k = 0; k < n && k < 64; k++) {
        const char *t = sj__item_text(c, i, k, &len);
        w = SJ__MAX(w, sj__text_width(c, fp, t, len));
    }
    if (c->desc[i].text != SJ__NONE) {
        const char *t = c->strings + c->desc[i].text;
        w = SJ__MAX(w, sj__text_width(c, fp, t, (int)strlen(t)));
    }
    return w + sj__line_height(c, fp);
}

static void sj__dropdown_draw(sj_ctx *c, unsigned i, const sj__style *s, unsigned vs)
{
    sj_rect r = sj__node_rect(c, i), ch;
    int rad = sj__px(c, s->radius), fp = sj__fpx(c, s), v = *sj__value_ptr(c, i), len, k, size;
    uint32_t fg = (vs & SJ__VS_DISABLED) ? c->theme->disabled_fg : s->fg;
    const char *t;
    sj__dl_rrect(c, r, rad, (vs & SJ__VS_DISABLED) ? c->theme->disabled_bg
                          : (vs & SJ__VS_PRESSED) || c->popup == i ? s->bg_press
                          : (vs & SJ__VS_HOVER) ? s->bg_hover : s->bg);
    sj__dl_border(c, r, rad, sj__pxb(c, s->border_w), s->border);
    if (v >= 0 && v < sj__item_count(c, i)) t = sj__item_text(c, i, v, &len);
    else {
        t = c->desc[i].text != SJ__NONE ? c->strings + c->desc[i].text : "";
        len = (int)strlen(t);
        fg = c->theme->placeholder;
    }
    ch = r;
    ch.w = sj__c16(r.w - 2 * sj__px(c, s->pad_x) - sj__line_height(c, fp));
    ch.x = sj__c16(r.x + sj__px(c, s->pad_x));
    sj__draw_line(c, ch, fp, ch.x, fg, t, len);
    /* chevron: rows that shrink by 2 px, pointing down */
    size = SJ__MAX(2, sj__line_height(c, fp) / 4);
    for (k = 0; k < size; k++) {
        sj_rect row;
        row.x = sj__c16(r.x + r.w - sj__px(c, s->pad_x) - 2 * size + k);
        row.y = sj__c16(r.y + (r.h - size) / 2 + k);
        row.w = sj__c16(2 * (size - k));
        row.h = 1;
        sj__dl_rect(c, row, fg);
    }
    if (vs & SJ__VS_RING) sj__draw_ring(c, r, rad);
}
#endif

/* ---- tabs ------------------------------------------------------------------------- */

#ifndef SJ_NO_TABS
static int sj__tabs_strip_h(sj_ctx *c, unsigned i)
{
    const sj__style *s = sj__style_of(c, i);
    return sj__line_height(c, sj__fpx(c, s)) + 2 * sj__px(c, s->pad_y);
}

static int sj__tab_label_w(sj_ctx *c, unsigned i, unsigned t)
{
    const char *s = c->desc[t].text != SJ__NONE ? c->strings + c->desc[t].text : "";
    return sj__text_width(c, sj__fpx(c, sj__style_of(c, i)), s, (int)strlen(s)) + 2 * sj__px(c, SJ__TAB_PAD);
}

/* Sized for the largest page, so switching tabs never relayouts the parent. */
static void sj__tabs_measure(sj_ctx *c, unsigned i, int *w, int *h)
{
    unsigned j;
    int strip = 0, pw = 0, ph = 0;
    for (j = i + 1; j < c->desc[i].end; j = c->desc[j].end) {
        strip += sj__tab_label_w(c, i, j);
        pw = SJ__MAX(pw, c->nodes[j].mw);
        ph = SJ__MAX(ph, c->nodes[j].mh);
    }
    *w = SJ__MAX(strip, pw);
    *h = sj__tabs_strip_h(c, i) + ph;
}

static void sj__tabs_arrange(sj_ctx *c, unsigned i)
{
    const sj__node *N = &c->nodes[i];
    int sh = sj__tabs_strip_h(c, i);
    unsigned j;
    for (j = i + 1; j < c->desc[i].end; j = c->desc[j].end)
        if (!(c->nodes[j].state & SJ__S_HIDDEN)) sj__place(c, j, N->x, N->y + sh, N->w, N->h - sh);
}

static int sj__tab_count(const sj_ctx *c, unsigned i)
{
    unsigned j;
    int n = 0;
    for (j = i + 1; j < c->desc[i].end; j = c->desc[j].end) n++;
    return n;
}

/* Shows the selected page and hides the rest; focus in a hidden page moves to the strip. */
static void sj__tabs_show(sj_ctx *c, unsigned i)
{
    sj__ext_tabs *e = SJ__EXT(c, i, sj__ext_tabs);
    int n = sj__tab_count(c, i), k = 0, sel = *sj__value_ptr(c, i);
    unsigned j;
    sel = sel < 0 ? 0 : sel >= n ? n - 1 : sel;
    for (j = i + 1; j < c->desc[i].end; j = c->desc[j].end, k++) {
        sj__node *P = &c->nodes[j];
        if (k == sel) P->state &= (uint16_t)~SJ__S_HIDDEN;
        else if (!(P->state & SJ__S_HIDDEN)) {
            uint16_t f = c->focus;
            P->state |= SJ__S_HIDDEN;
            sj__drop_state_in(c, j);
            if (f != SJ__NONE && c->focus == SJ__NONE) sj__set_focus(c, (uint16_t)i, c->focus_visible);
        }
    }
    e->shown = (int16_t)sel;
    sj__mark(c, i, SJ__D_ARRANGE | SJ__D_PAINT);
}

static void sj__tabs_select(sj_ctx *c, unsigned i, int k)
{
    int *v = sj__value_ptr(c, i);
    if (k < 0 || k >= sj__tab_count(c, i) || *v == k) return;
    *v = k;
    sj__tabs_show(c, i);
    sj__emit_from(c, i, SJ_CHANGE, k);
}

static int sj__tab_at(sj_ctx *c, unsigned i, int x, int y)
{
    unsigned j;
    int k = 0, pos = c->nodes[i].x;
    if (y < c->nodes[i].y || y >= c->nodes[i].y + sj__tabs_strip_h(c, i)) return -1;
    for (j = i + 1; j < c->desc[i].end; j = c->desc[j].end, k++) {
        int w = sj__tab_label_w(c, i, j);
        if (x >= pos && x < pos + w) return k;
        pos += w;
    }
    return -1;
}

static void sj__tabs_hover(sj_ctx *c, unsigned i)
{
    sj__ext_tabs *e = SJ__EXT(c, i, sj__ext_tabs);
    int h = c->mouse_in ? sj__tab_at(c, i, c->mx, c->my) : -1;
    if (h == e->hover) return;
    e->hover = (int16_t)h;
    sj__mark(c, i, SJ__D_PAINT);
}

/* Left and Right move to the next enabled tab, wrapping. */
static int sj__tabs_key(sj_ctx *c, unsigned i, int key)
{
    int n = sj__tab_count(c, i), k = *sj__value_ptr(c, i), step, tries;
    unsigned j;
    if (key == SJ_KEY_HOME) { k = -1; step = 1; }
    else if (key == SJ_KEY_END) { k = n; step = -1; }
    else if (key == SJ_KEY_LEFT) step = -1;
    else if (key == SJ_KEY_RIGHT) step = 1;
    else return 0;
    for (tries = 0; tries < n; tries++) {
        int t = 0;
        k = (k + step + n) % n;
        for (j = i + 1; t < k; j = c->desc[j].end) t++;
        if (!sj__disabled(c, j)) break;
    }
    sj__tabs_select(c, i, k);
    return 1;
}

static void sj__tabs_draw(sj_ctx *c, unsigned i, const sj__style *s, unsigned vs)
{
    const sj__ext_tabs *e = SJ__EXT(c, i, const sj__ext_tabs);
    sj_rect r = sj__node_rect(c, i), line, lab;
    int sh = sj__tabs_strip_h(c, i), k = 0, pos = r.x, fp = sj__fpx(c, s), sel = e->shown;
    unsigned j;
    line = r;
    line.y = sj__c16(r.y + sh - 1);
    line.h = 1;
    sj__dl_rect(c, line, c->theme->kind[SJ__SK_TEXTFIELD].border);
    for (j = i + 1; j < c->desc[i].end; j = c->desc[j].end, k++) {
        const char *t = c->desc[j].text != SJ__NONE ? c->strings + c->desc[j].text : "";
        int w = sj__tab_label_w(c, i, j);
        lab.x = sj__c16(pos); lab.y = r.y; lab.w = sj__c16(w); lab.h = sj__c16(sh - 1);
        if (c->hot == i && e->hover == k && k != sel && !sj__disabled(c, j))
            sj__dl_rrect(c, lab, sj__px(c, 4), s->bg_hover);
        sj__draw_line(c, lab, fp, pos + sj__px(c, SJ__TAB_PAD),
                      sj__disabled(c, j) || (vs & SJ__VS_DISABLED) ? c->theme->disabled_fg
                      : k == sel ? s->fg : c->theme->muted, t, (int)strlen(t));
        if (k == sel) {
            sj_rect u = lab;
            u.h = sj__c16(SJ__MAX(2, sj__px(c, 2)));
            u.y = sj__c16(r.y + sh - u.h);
            sj__dl_rect(c, u, s->accent);
            if (vs & SJ__VS_RING) sj__draw_ring(c, lab, sj__px(c, 4));
        }
        pos += w;
    }
}
#endif
