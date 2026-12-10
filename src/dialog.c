/* Dialogs: children of the window, drawn last over a scrim, centered at their
   measured size. While one is open, input and Tab stay inside it. The app opens
   and closes them with sj_show; a dialog never closes itself. */

#ifndef SJ_NO_DIALOG

/* The title line and the gap under it, physical px. */
static int sj__dialog_title_h(sj_ctx *c, unsigned i)
{
    int len;
    sj__node_text(c, i, &len);
    if (!len) return 0;
    return sj__line_height(c, sj__fpx(c, sj__style_of(c, i))) + sj__px(c, c->desc[i].gap);
}

static void sj__dialog_measure(sj_ctx *c, unsigned i, int *w, int *h)
{
    const sj_node_desc *d = &c->desc[i];
    int len, tw;
    const char *t = sj__node_text(c, i, &len);
    tw = sj__text_width(c, sj__fpx(c, sj__style_of(c, i)), t, len) + sj__px(c, d->pad[1]) + sj__px(c, d->pad[3]);
    *w = SJ__MAX(*w, tw);
    *h += sj__dialog_title_h(c, i);
}

/* Centers the open dialogs in the window, clamped to it with a margin. */
static void sj__dialog_place(sj_ctx *c)
{
    int m = sj__px(c, SJ__DLG_MARGIN);
    unsigned j;
    for (j = 1; j < c->n; j = c->desc[j].end) {
        const sj__node *N = &c->nodes[j];
        int w, h, x, y;
        if (c->desc[j].kind != SJ_K_DIALOG || (N->state & SJ__S_HIDDEN)) continue;
        w = SJ__MAX(SJ__MIN(N->mw, c->win_w - 2 * m), 0);
        h = SJ__MAX(SJ__MIN(N->mh, c->win_h - 2 * m), 0);
        x = (c->win_w - w) / 2;
        y = (c->win_h - h) / 2;
        if (N->x != x || N->y != y || N->w != w || N->h != h) sj__damage(c, sj__node_rect(c, 0));
        sj__place(c, j, x, y, w, h);
    }
}

static void sj__dialog_draw(sj_ctx *c, unsigned i)
{
    const sj__theme *th = c->theme;
    const sj__style *s = sj__style_of(c, i);
    const sj_node_desc *d = &c->desc[i];
    sj_rect r = sj__node_rect(c, i), sh = r;
    int rad = sj__px(c, SJ__DLG_RADIUS), len, fp = sj__fpx(c, s);
    const char *t = sj__node_text(c, i, &len);
    uint32_t bg = d->style ? s->bg : th->surface;
    sh.y = sj__c16(sh.y + sj__px(c, 2));
    sj__dl_rrect(c, sj__inflate(sh, sj__px(c, 2)), rad + sj__px(c, 2), th->scrim);   /* a soft edge */
    sj__dl_rrect(c, r, rad, (bg >> 24) ? bg : th->surface);
    sj__dl_border(c, r, rad, sj__pxb(c, 1), d->style && s->border ? s->border : th->kind[SJ__SK_BUTTON].border);
    if (len) {
        sj_rect line = r;
        line.y = sj__c16(r.y + sj__px(c, d->pad[0]));
        line.h = sj__c16(sj__line_height(c, fp));
        sj__draw_line(c, line, fp, r.x + sj__px(c, d->pad[3]), th->ink, t, len);
    }
}

/* Opening moves the focus inside and remembers where it was; closing puts it back. */
static void sj__dialog_shown(sj_ctx *c, unsigned i, int on)
{
    sj__ext_dialog *e = SJ__EXT(c, i, sj__ext_dialog);
    uint16_t b;
    sj__damage(c, sj__node_rect(c, 0));
    c->move_pending = 1;                          /* hover changes under a still pointer */
    if (on) {
        e->prev = c->focus;
#ifndef SJ_NO_LIST
        sj__popup_close(c);
#endif
        if (c->active != SJ__NONE) { c->active = SJ__NONE; c->key_press = 0; }
        b = sj__tab_next(c, 1);
        sj__set_focus(c, b, c->focus_visible);
    } else if (c->focus == SJ__NONE && e->prev < c->n && !sj__hidden(c, e->prev)) {
        sj__set_focus(c, e->prev, c->focus_visible);
    }
}

#endif
