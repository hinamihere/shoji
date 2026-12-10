/* Each widget kind's part in init, measure, draw and input. */

/* ---- entry points ------------------------------------------------------------ */

static void sj__w_init(sj_ctx *c, unsigned i)
{
    sj__ext_value *e;
    if (!c->nodes[i].ext) return;
    e = SJ__EXT(c, i, sj__ext_value);
    switch (c->desc[i].kind) {
    case SJ_K_CHECKBOX: e->own = (c->desc[i].flags & SJ_F_CHECKED) != 0; break;
#ifndef SJ_NO_SLIDER
    case SJ_K_SLIDER: {                             /* args: min max step [value] */
        const sj_node_desc *d = &c->desc[i];
        unsigned a = (d->flags & SJ_F_MINMAX) ? 4u : 0u;
        e->own = d->nargs >= a + 4 ? (int)c->args[d->args + a + 3] : sj__slider_range(c, i).min;
        break;
    }
#endif
#ifndef SJ_NO_RADIO
    case SJ_K_RADIOGROUP: {                         /* the checked radio, else the first */
        unsigned j, first = SJ__NONE;
        for (j = i + 1; j < c->desc[i].end; j = c->desc[j].end) {
            if (first == SJ__NONE) first = j;
            if (c->desc[j].flags & SJ_F_CHECKED) { first = j; break; }
        }
        e->own = first != SJ__NONE ? sj__radio_value(c, first) : 0;
        break;
    }
#endif
#ifndef SJ_NO_LIST
    case SJ_K_LIST: case SJ_K_DROPDOWN: {
        sj__ext_list *l = SJ__EXT(c, i, sj__ext_list);
        l->own = -1;
        l->hover = l->grab = -1;
        break;
    }
#endif
#ifndef SJ_NO_TABS
    case SJ_K_TABS:
        SJ__EXT(c, i, sj__ext_tabs)->hover = -1;
        sj__tabs_show(c, i);
        break;
#endif
    default: break;
    }
}

#ifndef SJ_NO_TEXTFIELD
/* A text field shows its bound buffer or sj_set_text; desc text is the placeholder. */
static const char *sj__field_text(const sj_ctx *c, unsigned i, int *len)
{
    if (c->nodes[i].bind || c->nodes[i].dyn) return sj__node_text(c, i, len);
    *len = 0;
    return "";
}
#endif

static void sj__w_measure(sj_ctx *c, unsigned i, int *w, int *h)
{
    const sj__style *s = sj__style_of(c, i);
    int fp = sj__fpx(c, s), len, lh = sj__line_height(c, fp), py = sj__px(c, s->pad_y), px = sj__px(c, s->pad_x);
    const char *t = sj__node_text(c, i, &len);
    int tw = sj__text_width(c, fp, t, len);
    switch (c->desc[i].kind) {
    case SJ_K_LABEL: {                       /* lines break at '\n' only */
        int k, lines = 1, start = 0;
        for (k = 0; k <= len; k++) {
            if (k < len && t[k] != '\n') continue;
            tw = SJ__MAX(tw, sj__text_width(c, fp, t + start, k - start));
            if (k < len) lines++;
            start = k + 1;
        }
        *w = tw + 2 * px;
        *h = lines * lh + 2 * py;
        break;
    }
    case SJ_K_BUTTON:
        *w = SJ__MAX(tw + 2 * px, sj__px(c, c->theme->button_min_w));
        *h = lh + 2 * py;
        break;
    case SJ_K_CHECKBOX: {
        int cs = sj__px(c, c->theme->check_size);
        *w = cs + (len ? sj__px(c, c->theme->check_gap) + tw : 0);
        *h = SJ__MAX(lh + 2 * py, cs);
        break;
    }
    case SJ_K_RADIO: {
        int cs = sj__px(c, c->theme->check_size);
        *w = cs + (len ? sj__px(c, c->theme->check_gap) + tw : 0);
        *h = SJ__MAX(lh + 2 * py, cs);
        break;
    }
    case SJ_K_SEPARATOR: {                   /* a line across the parent's main axis */
        int th = SJ__MAX(1, sj__px(c, 1)) + 2 * sj__px(c, 4);
        int across = c->desc[c->desc[i].parent].kind == SJ_K_ROW;
        *w = across ? th : 0;
        *h = across ? 0 : th;
        break;
    }
#ifndef SJ_NO_LIST
    case SJ_K_LIST: {                        /* args: rows, then the items */
        const sj_node_desc *d = &c->desc[i];
        unsigned a = (d->flags & SJ_F_MINMAX) ? 4u : 0u;
        int rows = d->nargs > a ? (int)c->args[d->args + a] : 5;
        *w = sj__px(c, SJ__LIST_W);
        *h = SJ__MAX(rows, 1) * sj__row_h(c, s) + 2 * sj__pxb(c, s->border_w);
        break;
    }
    case SJ_K_DROPDOWN:
        *w = SJ__MAX(sj__dropdown_width(c, i, s) + 2 * px, sj__px(c, c->theme->button_min_w));
        *h = lh + 2 * py;
        break;
#endif
#ifndef SJ_NO_IMAGE
    case SJ_K_IMAGE: {                       /* image pixels are logical px */
        const sj_image *img = SJ__EXT(c, i, const sj__ext_image)->img;
        *w = img ? sj__px(c, img->w) : 0;
        *h = img ? sj__px(c, img->h) : 0;
        break;
    }
#endif
    case SJ_K_SLIDER:
        *w = sj__px(c, c->theme->slider_w);
        *h = SJ__MAX(lh + 2 * py, sj__px(c, c->theme->thumb));
        break;
#ifndef SJ_NO_TEXTFIELD
    case SJ_K_TEXTFIELD:                     /* independent of the text, so typing never relayouts */
        *w = (sj__field_arg(c, i, 1) ? sj__field_arg(c, i, 1) : c->theme->field_chars) *
             sj__text_width(c, fp, "n", 1) + 2 * px;
        *h = lh + 2 * py;
        break;
#endif
    default:
        *w = *h = 0;
        break;
    }
}

static void sj__w_draw(sj_ctx *c, unsigned i)
{
    const sj__theme *th = c->theme;
    const sj__style *s;
    sj_rect r = sj__node_rect(c, i);
    unsigned vs;
    int len, fp;
    const char *t;
    if (c->desc[i].kind == SJ_K_WINDOW) {
        uint32_t bg = c->desc[i].style ? sj__style_of(c, i)->bg : 0;
        sj__dl_rect(c, r, (bg >> 24) ? bg : th->window_bg);
        return;
    }
#ifndef SJ_NO_DIALOG
    if (c->desc[i].kind == SJ_K_DIALOG) { sj__dialog_draw(c, i); return; }
#endif
    if ((sj__traits(c->desc[i].kind) & SJ__T_CONTAINER && c->desc[i].kind != SJ_K_TABS) ||
        c->desc[i].kind == SJ_K_SPACER) {
        if (c->desc[i].style) {                   /* a styled box: its background */
            s = sj__style_of(c, i);
            sj__dl_rrect(c, r, sj__px(c, s->radius), s->bg);
            sj__dl_border(c, r, sj__px(c, s->radius), sj__pxb(c, s->border_w), s->border);
        }
        return;
    }
    s = sj__style_of(c, i);
    fp = sj__fpx(c, s);
    vs = sj__vstate(c, i);
    t = sj__node_text(c, i, &len);
    switch (c->desc[i].kind) {
    case SJ_K_LABEL: {
        int lh = sj__line_height(c, fp), lines = 1, k, start = 0, y, px = sj__px(c, s->pad_x);
        unsigned al = c->desc[i].align & 7u;
        uint32_t fg = (vs & SJ__VS_DISABLED) ? th->disabled_fg : s->fg;
        sj__dl_rect(c, r, s->bg);
        for (k = 0; k < len; k++) lines += t[k] == '\n';
        y = r.y + (r.h - lines * lh) / 2;
        for (k = 0; k <= len; k++) {
            sj_rect line;
            int tw, x;
            if (k < len && t[k] != '\n') continue;
            tw = sj__text_width(c, fp, t + start, k - start);
            x = r.x + px;
            if (al == SJ_A_CENTER) x = r.x + (r.w - tw) / 2;
            else if (al == SJ_A_END) x = r.x + r.w - px - tw;
            line = r;
            line.y = sj__c16(y);
            line.h = sj__c16(lh);
            sj__draw_line(c, line, fp, x, fg, t + start, k - start);
            y += lh;
            start = k + 1;
        }
        break;
    }
    case SJ_K_BUTTON: {
        int rad = sj__px(c, s->radius);
        uint32_t bg = (vs & SJ__VS_DISABLED) ? th->disabled_bg : (vs & SJ__VS_PRESSED) ? s->bg_press
                    : (vs & SJ__VS_HOVER) ? s->bg_hover : s->bg;
        sj__dl_rrect(c, r, rad, bg);
        sj__dl_border(c, r, rad, sj__pxb(c, s->border_w), s->border);
        sj__draw_line(c, r, fp, r.x + (r.w - sj__text_width(c, fp, t, len)) / 2,
                      (vs & SJ__VS_DISABLED) ? th->disabled_fg : s->fg, t, len);
        if (vs & SJ__VS_RING) sj__draw_ring(c, r, rad);
        break;
    }
    case SJ_K_CHECKBOX: {
        int cs = SJ__MIN(sj__px(c, th->check_size), r.h), rad = sj__px(c, s->radius);
        sj_rect box = r;
        box.y = sj__c16(r.y + (r.h - cs) / 2);
        box.w = box.h = sj__c16(cs);
        if (*sj__value_ptr(c, i)) {
            sj__dl_rrect(c, box, rad, (vs & SJ__VS_DISABLED) ? th->disabled_fg : s->accent);
            sj__dl_icon(c, box, SJ__ICON_CHECK, s->accent_fg);
        } else {
            sj__dl_rrect(c, box, rad, (vs & SJ__VS_DISABLED) ? th->disabled_bg : (vs & SJ__VS_PRESSED) ? s->bg_press
                                    : (vs & SJ__VS_HOVER) ? s->bg_hover : s->bg);
            sj__dl_border(c, box, rad, sj__pxb(c, s->border_w), s->border);
        }
        sj__draw_line(c, r, fp, r.x + cs + sj__px(c, th->check_gap),
                      (vs & SJ__VS_DISABLED) ? th->disabled_fg : s->fg, t, len);
        if (vs & SJ__VS_RING) sj__draw_ring(c, box, rad);
        break;
    }
#ifndef SJ_NO_RADIO
    case SJ_K_RADIO: {
        unsigned g = c->desc[i].parent;
        int cs = SJ__MIN(sj__px(c, th->check_size), r.h), on = *sj__value_ptr(c, g) == sj__radio_value(c, i);
        sj_rect box = r;
        box.y = sj__c16(r.y + (r.h - cs) / 2);
        box.w = box.h = sj__c16(cs);
        if (on) {
            sj_rect dot = sj__inflate(box, -SJ__MAX(2, cs * 3 / 10));
            sj__dl_rrect(c, box, cs / 2, (vs & SJ__VS_DISABLED) ? th->disabled_fg : s->accent);
            sj__dl_rrect(c, dot, dot.w / 2, s->accent_fg);
        } else {
            sj__dl_rrect(c, box, cs / 2, (vs & SJ__VS_DISABLED) ? th->disabled_bg : (vs & SJ__VS_PRESSED) ? s->bg_press
                                       : (vs & SJ__VS_HOVER) ? s->bg_hover : s->bg);
            sj__dl_border(c, box, cs / 2, sj__pxb(c, s->border_w), s->border);
        }
        sj__draw_line(c, r, fp, r.x + cs + sj__px(c, th->check_gap),
                      (vs & SJ__VS_DISABLED) ? th->disabled_fg : s->fg, t, len);
        if (c->focus == g && c->focus_visible && sj__radio_focus_item(c, g) == i) sj__draw_ring(c, box, cs / 2);
        break;
    }
#endif
    case SJ_K_SEPARATOR: {
        sj_rect l = r;
        int t1 = SJ__MAX(1, sj__px(c, 1));
        if (r.w > r.h) { l.y = sj__c16(r.y + (r.h - t1) / 2); l.h = sj__c16(t1); }
        else           { l.x = sj__c16(r.x + (r.w - t1) / 2); l.w = sj__c16(t1); }
        sj__dl_rect(c, l, th->kind[SJ__SK_TEXTFIELD].border);
        break;
    }
#ifndef SJ_NO_LIST
    case SJ_K_LIST:     sj__list_draw(c, i, s, vs); break;
    case SJ_K_DROPDOWN: sj__dropdown_draw(c, i, s, vs); break;
#endif
#ifndef SJ_NO_TABS
    case SJ_K_TABS:     sj__tabs_draw(c, i, s, vs); break;
#endif
#ifndef SJ_NO_IMAGE
    case SJ_K_IMAGE: {                       /* fit inside, centred, aspect kept */
        const sj_image *img = SJ__EXT(c, i, const sj__ext_image)->img;
        sj_rect d = r;
        if (!img || img->w <= 0 || img->h <= 0) break;
        if ((int64_t)r.w * img->h > (int64_t)r.h * img->w) d.w = sj__c16((int)((int64_t)r.h * img->w / img->h));
        else d.h = sj__c16((int)((int64_t)r.w * img->h / img->w));
        d.x = sj__c16(r.x + (r.w - d.w) / 2);
        d.y = sj__c16(r.y + (r.h - d.h) / 2);
        sj__dl_image(c, d, img);
        break;
    }
#endif
#ifndef SJ_NO_SLIDER
    case SJ_K_SLIDER: {
        int thumb, span, th_h = sj__pxb(c, th->track_h), x = sj__slider_pos(c, i, *sj__value_ptr(c, i));
        sj_rect track, fill, knob;
        uint32_t accent = (vs & SJ__VS_DISABLED) ? th->disabled_fg : s->accent;
        sj__slider_geom(c, i, &thumb, &span);
        track.x = sj__c16(r.x + thumb / 2);
        track.y = sj__c16(r.y + (r.h - th_h) / 2);
        track.w = sj__c16(span);
        track.h = sj__c16(th_h);
        fill = track;
        fill.w = sj__c16(x - r.x);
        knob.x = sj__c16(x);
        knob.y = sj__c16(r.y + (r.h - thumb) / 2);
        knob.w = knob.h = sj__c16(thumb);
        sj__dl_rrect(c, track, th_h / 2, s->bg);
        sj__dl_rrect(c, fill, th_h / 2, accent);
        sj__dl_rrect(c, knob, thumb / 2, th->surface);
        sj__dl_border(c, knob, thumb / 2, sj__pxb(c, s->border_w),
                      (vs & (SJ__VS_HOVER | SJ__VS_PRESSED)) ? accent : s->border);
        if (vs & SJ__VS_RING) sj__draw_ring(c, knob, thumb / 2);
        break;
    }
#endif
#ifndef SJ_NO_TEXTFIELD
    case SJ_K_TEXTFIELD: {
        int rad = sj__px(c, s->radius), n;
        const char *v = sj__field_text(c, i, &n);
        sj_rect inner = sj__field_inner(c, i);
        uint32_t fg = (vs & SJ__VS_DISABLED) ? th->disabled_fg : s->fg;
        sj__dl_rrect(c, r, rad, (vs & SJ__VS_DISABLED) ? th->disabled_bg : s->bg);
        sj__dl_border(c, r, rad, sj__pxb(c, s->border_w), c->focus == i ? s->accent : s->border);
        if (c->ed.node == i) sj__edit_draw(c, i, inner, fg);
        else if (n) sj__field_draw_text(c, i, inner, fp, inner.x, fg, v, n);
        if (!n && c->desc[i].text != SJ__NONE)
            sj__draw_line(c, inner, fp, inner.x, th->placeholder, c->strings + c->desc[i].text,
                          (int)strlen(c->strings + c->desc[i].text));
        if (vs & SJ__VS_RING) sj__draw_ring(c, r, rad);
        break;
    }
#endif
    default:
        break;
    }
}

static void sj__w_sync(sj_ctx *c, unsigned i)
{
    switch (c->desc[i].kind) {
#ifndef SJ_NO_TEXTFIELD
    case SJ_K_TEXTFIELD: sj__edit_touched(c, i); break;
#endif
#ifndef SJ_NO_RADIO
    case SJ_K_RADIOGROUP: {
        unsigned j;
        for (j = i + 1; j < c->desc[i].end; j = c->desc[j].end) sj__mark(c, j, SJ__D_PAINT);
        break;
    }
#endif
#ifndef SJ_NO_LIST
    case SJ_K_LIST: {                                /* the item count may have changed */
        sj__lgeo g;
        sj__list_geo(c, i, &g);
        sj__list_scroll(c, i, &g, SJ__EXT(c, i, sj__ext_list)->top);
        break;
    }
    case SJ_K_DROPDOWN:
        if (c->popup == i) sj__popup_close(c);
        sj__mark_layout(c, i);
        return;
#endif
#ifndef SJ_NO_TABS
    case SJ_K_TABS: sj__tabs_show(c, i); break;
#endif
    case SJ_K_IMAGE: sj__mark_layout(c, i); return;
    default: break;
    }
    if (sj__traits(c->desc[i].kind) & SJ__T_TEXT) sj__mark_layout(c, i);
    else sj__mark(c, i, SJ__D_PAINT);
}

static int sj__w_wheel(sj_ctx *c, unsigned i, int dx, int dy)
{
    switch (c->desc[i].kind) {
#ifndef SJ_NO_SCROLL
    case SJ_K_SCROLL: return sj__scroll_wheel(c, i, dx, dy);
#endif
#ifndef SJ_NO_LIST
    case SJ_K_LIST:   return sj__list_wheel(c, i, dy);
#endif
    default: (void)dx; (void)dy; return 0;
    }
}

static void sj__w_hover(sj_ctx *c, unsigned i)
{
#ifndef SJ_NO_LIST
    if (c->desc[i].kind == SJ_K_LIST) sj__list_hover(c, i);
#endif
#ifndef SJ_NO_TABS
    if (c->desc[i].kind == SJ_K_TABS) sj__tabs_hover(c, i);
#endif
    (void)c; (void)i;
}

static void sj__w_press(sj_ctx *c, unsigned i)
{
    sj__ext_value *e;
    int x;
    switch (c->desc[i].kind) {
#ifndef SJ_NO_TEXTFIELD
    case SJ_K_TEXTFIELD: sj__edit_press(c, i, c->mods & SJ_MOD_SHIFT); return;
#endif
#ifndef SJ_NO_RADIO
    case SJ_K_RADIO: sj__set_focus(c, c->desc[i].parent, 0); return;
#endif
#ifndef SJ_NO_SCROLL
    case SJ_K_SCROLL: sj__scroll_press(c, i); return;
#endif
#ifndef SJ_NO_LIST
    case SJ_K_LIST: sj__list_press(c, i); return;
    case SJ_K_DROPDOWN: sj__popup_open(c, i); return;
#endif
#ifndef SJ_NO_TABS
    case SJ_K_TABS: {
        int k = sj__tab_at(c, i, c->mx, c->my);
        unsigned j = i + 1;
        int t;
        if (k < 0) return;
        for (t = 0; t < k; t++) j = c->desc[j].end;
        if (!sj__disabled(c, j)) sj__tabs_select(c, i, k);
        return;
    }
#endif
#ifndef SJ_NO_SLIDER
    case SJ_K_SLIDER: break;
#endif
    default: return;
    }
#ifndef SJ_NO_SLIDER
    e = SJ__EXT(c, i, sj__ext_value);
    e->press = *sj__value_ptr(c, i);
    x = sj__slider_pos(c, i, e->press);
    {
        int thumb, span;
        sj__slider_geom(c, i, &thumb, &span);
        if (c->mx >= x && c->mx < x + thumb) { e->grab = c->mx - (x + thumb / 2); return; }
    }
    e->grab = 0;                                  /* on the track: jump there */
    sj__slider_set(c, i, sj__slider_value_at(c, i, c->mx));
#else
    (void)e; (void)x;
#endif
}

static void sj__w_drag(sj_ctx *c, unsigned i)
{
    switch (c->desc[i].kind) {
#ifndef SJ_NO_SLIDER
    case SJ_K_SLIDER: sj__slider_set(c, i, sj__slider_value_at(c, i, c->mx)); break;
#endif
#ifndef SJ_NO_TEXTFIELD
    case SJ_K_TEXTFIELD: sj__edit_drag(c, i); break;
#endif
#ifndef SJ_NO_SCROLL
    case SJ_K_SCROLL: sj__scroll_drag(c, i); break;
#endif
#ifndef SJ_NO_LIST
    case SJ_K_LIST: sj__list_drag(c, i); break;
    case SJ_K_DROPDOWN: if (c->popup == i) sj__popup_move(c); break;
#endif
    default: break;
    }
}

static void sj__w_release(sj_ctx *c, unsigned i, int inside)
{
    switch (c->desc[i].kind) {
    case SJ_K_BUTTON:
    case SJ_K_IMAGE:
        if (inside) sj__emit_from(c, i, SJ_CLICK, c->clicks);
        break;
    case SJ_K_CHECKBOX:
        if (inside) {
            int *p = sj__value_ptr(c, i);
            *p = !*p;
            sj__emit_from(c, i, SJ_CHANGE, *p);
        }
        break;
#ifndef SJ_NO_SLIDER
    case SJ_K_SLIDER: {
        const sj__ext_value *e = SJ__EXT(c, i, const sj__ext_value);
        int v = *sj__value_ptr(c, i);
        if (v != e->press) sj__emit_from(c, i, SJ_SUBMIT, v);
        break;
    }
#endif
#ifndef SJ_NO_RADIO
    case SJ_K_RADIO:
        if (inside) sj__radio_set(c, c->desc[i].parent, sj__radio_value(c, i));
        break;
#endif
#ifndef SJ_NO_SCROLL
    case SJ_K_SCROLL: SJ__EXT(c, i, sj__ext_scroll)->drag = 0; break;
#endif
#ifndef SJ_NO_LIST
    case SJ_K_LIST: SJ__EXT(c, i, sj__ext_list)->grab = -1; break;
    case SJ_K_DROPDOWN:                           /* press, drag into the popup, release */
        if (c->popup == i && sj__in_rect(c->popup_r, c->mx, c->my))
            sj__popup_pick(c, sj__popup_row_at(c, c->mx, c->my));
        break;
#endif
    default:
        break;
    }
}

/* Space presses on key down and acts on key up, like a mouse click. */
static int sj__space_press(sj_ctx *c, unsigned i, int key, int repeat)
{
    if (key != SJ_KEY_SPACE) return 0;
    if (!repeat && !c->key_press) {
        c->active = (uint16_t)i;
        c->key_press = 1;
        sj__mark(c, i, SJ__D_PAINT);
    }
    return 1;
}

/* Returns 1 when the key was consumed. */
static int sj__w_key(sj_ctx *c, unsigned i, int key, int mods, int repeat)
{
    switch (c->desc[i].kind) {
    case SJ_K_BUTTON:
        if (key == SJ_KEY_ENTER) {
            if (!repeat) sj__emit_from(c, i, SJ_CLICK, 1);
            return 1;
        }
        return sj__space_press(c, i, key, repeat);
    case SJ_K_CHECKBOX:
        return sj__space_press(c, i, key, repeat);
#ifndef SJ_NO_SLIDER
    case SJ_K_SLIDER:
        return sj__slider_key(c, i, key);
#endif
#ifndef SJ_NO_RADIO
    case SJ_K_RADIOGROUP:
        return sj__radio_key(c, i, key);
#endif
#ifndef SJ_NO_LIST
    case SJ_K_LIST:
        return sj__list_key(c, i, key);
    case SJ_K_DROPDOWN:
        return sj__dropdown_key(c, i, key, mods, repeat);
#endif
#ifndef SJ_NO_TABS
    case SJ_K_TABS:
        return sj__tabs_key(c, i, key);
#endif
#ifndef SJ_NO_TEXTFIELD
    case SJ_K_TEXTFIELD: {
        unsigned root = sj__scope(c), j = root;
        int n;
        if (key != SJ_KEY_ENTER) return sj__edit_key(c, i, key, mods);
        while (j < c->desc[root].end) {          /* a default button takes the Enter */
            if (c->nodes[j].state & SJ__S_HIDDEN) { j = c->desc[j].end; continue; }
            if (c->desc[j].kind == SJ_K_BUTTON && (c->desc[j].flags & SJ_F_DEFAULT) && !sj__disabled(c, j))
                return 0;
            j++;
        }
        if (!repeat) {
            sj__field_text(c, i, &n);
            sj__emit_from(c, i, SJ_SUBMIT, n);
        }
        return 1;
    }
#endif
    default:
        (void)mods;
        return 0;
    }
}

static void sj__w_key_up(sj_ctx *c, unsigned i)
{
    sj__w_release(c, i, 1);
    if (c->desc[i].kind == SJ_K_BUTTON) c->clicks = 1;
}
