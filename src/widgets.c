/* Widgets: one switch per entry point instead of a table of function pointers,
   so a disabled widget type compiles out and small cases inline. */

#define SJ__INK    0xFF1F2328u
#define SJ__ACCENT 0xFF3B6EA8u
#define SJ__WHITE  0xFFFFFFFFu

/* "washi": calm paper, indigo accent */
static const sj__theme sj__washi = {
    0xFFF7F6F3u, SJ__INK, 0xFF6B6F76u, 0xFF9A9DA3u, SJ__WHITE, 0x993B6EA8u, 0xFFA9AAADu, 0xFFEFEEEAu,
    2, 1, 16, 6, 16, 4,
    72, 20, 40, 20,
    160,
    {
        /*   bg           hover press fg       border       accent      accent_fg  size px py r bw */
        { 0x00000000u,  0, 0, SJ__INK, 0,           SJ__ACCENT, SJ__WHITE, 14, 0, 6, 0, 0, 0, 0, 0 },
        { 0xFFECEAE5u,  0, 0, SJ__INK, 0xFFD4D1CAu, SJ__ACCENT, SJ__WHITE, 14, 12, 6, 5, 1, 0, 0, 0 },
        { SJ__WHITE,    0, 0, SJ__INK, 0xFFBDB9B0u, SJ__ACCENT, SJ__WHITE, 14, 0, 6, 4, 1, 0, 0, 0 },
        { 0xFFD9D6CFu,  0, 0, SJ__INK, 0xFFBDB9B0u, SJ__ACCENT, SJ__WHITE, 14, 0, 6, 2, 1, 0, 0, 0 },
        { SJ__WHITE,    0, 0, SJ__INK, 0xFFBDB9B0u, SJ__ACCENT, SJ__WHITE, 14, 8, 6, 5, 1, 0, 0, 0 },
    },
    {
        { 0, { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 } },
        { SJ__SF_BG | SJ__SF_FG | SJ__SF_BORDER,
          { SJ__ACCENT, 0, 0, SJ__WHITE, SJ__ACCENT, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 } },
        { SJ__SF_BG | SJ__SF_FG | SJ__SF_BORDER,
          { 0xFFC2413Au, 0, 0, SJ__WHITE, 0xFFC2413Au, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 } },
        { SJ__SF_BG | SJ__SF_BORDER_W,
          { 0x00000000u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 } },
        { SJ__SF_FG,
          { 0, 0, 0, 0xFF6B6F76u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 } },
        { SJ__SF_FONT_SIZE,
          { 0, 0, 0, 0, 0, 0, 0, 20, 0, 0, 0, 0, 0, 0, 0 } },
    }
};

static const sj__theme *sj__theme_default(void) { return &sj__washi; }

static unsigned sj__traits(unsigned kind)
{
    static const uint8_t t[SJ_K_COUNT] = {
        SJ__T_CONTAINER, SJ__T_CONTAINER, SJ__T_CONTAINER, 0,
        SJ__T_TEXT,
        SJ__T_FOCUS | SJ__T_HOVER | SJ__T_CAPTURE,
        SJ__T_FOCUS | SJ__T_HOVER | SJ__T_CAPTURE | SJ__T_INT,
        SJ__T_FOCUS | SJ__T_HOVER | SJ__T_CAPTURE | SJ__T_INT,
        SJ__T_FOCUS | SJ__T_CAPTURE | SJ__T_TEXT,
    };
    return kind < SJ_K_COUNT ? t[kind] : 0;
}

/* ---- styles -------------------------------------------------------------- */

/* c + (t - c) * k / 256 per channel, truncating; same rule darkens in a light
   theme and lightens in a dark one */
static uint32_t sj__mix(uint32_t c, uint32_t t, int k)
{
    uint32_t out = 0xFF000000u;
    int sh;
    for (sh = 0; sh < 24; sh += 8) {
        int a = (int)((c >> sh) & 0xFFu), b = (int)((t >> sh) & 0xFFu);
        out |= (uint32_t)(a + (b - a) * k / 256) << sh;
    }
    return out;
}

/* Resolved once per (kind, variant) and kept in the context. */
static const sj__style *sj__style_get(sj_ctx *c, unsigned kind, unsigned variant)
{
    const sj__theme *th = c->theme;
    const sj__variant *v = &th->variant[variant];
    sj__style *s;
    uint32_t base;
    int k;
    for (k = 0; k < SJ_MAX_STYLES; k++) {
        s = &c->styles[k];
        if (!s->used) break;
        if (s->kind == kind && s->variant == variant) return s;
    }
    if (k == SJ_MAX_STYLES) k = SJ_MAX_STYLES - 1;
    s = &c->styles[k];
    *s = th->kind[kind];
    if (v->mask & SJ__SF_BG) s->bg = v->s.bg;
    if (v->mask & SJ__SF_FG) s->fg = v->s.fg;
    if (v->mask & SJ__SF_BORDER) s->border = v->s.border;
    if (v->mask & SJ__SF_FONT_SIZE) s->font_size = v->s.font_size;
    if (v->mask & SJ__SF_BORDER_W) s->border_w = v->s.border_w;
    base = (s->bg >> 24) ? s->bg : th->window_bg;
    if (!s->bg_hover) s->bg_hover = sj__mix(base, th->ink, th->hover_k);
    if (!s->bg_press) s->bg_press = sj__mix(base, th->ink, th->press_k);
    s->kind = (uint8_t)kind;
    s->variant = (uint8_t)variant;
    s->used = 1;
    return s;
}

static const sj__style *sj__style_of(sj_ctx *c, unsigned i)
{
    const sj_node_desc *d = &c->desc[i];
    unsigned kind, variant = d->style;
    switch (d->kind) {
    case SJ_K_BUTTON:    kind = SJ__SK_BUTTON; break;
    case SJ_K_CHECKBOX:  kind = SJ__SK_CHECK; break;
    case SJ_K_SLIDER:    kind = SJ__SK_SLIDER; break;
    case SJ_K_TEXTFIELD: kind = SJ__SK_TEXTFIELD; break;
    default:             kind = SJ__SK_LABEL; break;
    }
    if (!variant && (d->flags & SJ_F_DEFAULT)) variant = SJ_STYLE_PRIMARY;
    return sj__style_get(c, kind, variant);
}

/* ---- shared helpers --------------------------------------------------------- */

enum { SJ__VS_HOVER = 1, SJ__VS_PRESSED = 2, SJ__VS_RING = 4, SJ__VS_DISABLED = 8 };

static unsigned sj__vstate(const sj_ctx *c, unsigned i)
{
    unsigned v = 0;
    if (sj__disabled(c, i)) return SJ__VS_DISABLED;
    if (c->hot == i && (c->active == SJ__NONE || c->active == i)) v |= SJ__VS_HOVER;
    if (c->active == i && (c->hot == i || c->key_press)) v |= SJ__VS_PRESSED;
    if (c->focus == i && c->focus_visible) v |= SJ__VS_RING;
    return v;
}

static int sj__pxb(const sj_ctx *c, int v) { return v ? SJ__MAX(1, sj__px(c, v)) : 0; }

static void sj__emit_from(sj_ctx *c, unsigned i, int type, int value)
{
    if (c->desc[i].id) sj__emit(c, type, c->desc[i].id, value, c->mods & 15);
}

/* The style's font size in device px. */
static int sj__fpx(const sj_ctx *c, const sj__style *s) { return SJ__MAX(1, sj__px(c, s->font_size)); }

static void sj__draw_ring(sj_ctx *c, sj_rect r, int radius)
{
    const sj__theme *th = c->theme;
    int g = sj__px(c, th->focus_gap), w = sj__pxb(c, th->focus_w);
    sj__dl_border(c, sj__inflate(r, g + w), radius + g + w, w, th->focus);
}

/* One line of text at pen x, its line box vertically centred in r. */
static void sj__draw_line(sj_ctx *c, sj_rect r, int px, int x, uint32_t color, const char *s, int len)
{
    sj_rect box;
    int lh = sj__line_height(c, px), tw = sj__text_width(c, px, s, len);
    box.x = sj__c16(x);
    box.y = sj__c16(r.y + (r.h - lh) / 2);
    box.w = sj__c16(tw);
    box.h = sj__c16(lh);
    if (x < r.x || x + tw > r.x + r.w) {
        sj__dl_clip_push(c, r);
        sj__dl_text(c, box, px, sj__ascent(c, px), color, s, len);
        sj__dl_clip_pop(c);
    } else {
        sj__dl_text(c, box, px, sj__ascent(c, px), color, s, len);
    }
}

/* ---- slider ---------------------------------------------------------------- */

typedef struct sj__range { int min, max, step; } sj__range;

static sj__range sj__slider_range(const sj_ctx *c, unsigned i)
{
    const sj_node_desc *d = &c->desc[i];
    unsigned a = (d->flags & SJ_F_MINMAX) ? 4u : 0u;
    sj__range r;
    r.min = 0; r.max = 100; r.step = 1;
    if (d->nargs >= a + 3) {
        r.min = (int)c->args[d->args + a];
        r.max = (int)c->args[d->args + a + 1];
        r.step = (int)c->args[d->args + a + 2];
    }
    if (r.max <= r.min) r.max = r.min + 1;
    if (r.step < 1) r.step = 1;
    return r;
}

static int sj__clamp_value(int v, sj__range r) { return v < r.min ? r.min : v > r.max ? r.max : v; }

/* thumb size and travel, px */
static void sj__slider_geom(const sj_ctx *c, unsigned i, int *thumb, int *span)
{
    *thumb = SJ__MIN(sj__px(c, c->theme->thumb), c->nodes[i].h);
    *span = SJ__MAX(c->nodes[i].w - *thumb, 0);
}

static int sj__slider_pos(const sj_ctx *c, unsigned i, int v)
{
    sj__range r = sj__slider_range(c, i);
    int thumb, span;
    sj__slider_geom(c, i, &thumb, &span);
    v = sj__clamp_value(v, r);
    return c->nodes[i].x + (int)(((int64_t)v - r.min) * span / ((int64_t)r.max - r.min));
}

static void sj__slider_set(sj_ctx *c, unsigned i, int v)
{
    int *p = sj__value_ptr(c, i);
    if (*p == v) return;
    *p = v;
    sj__mark(c, i, SJ__D_PAINT);
    sj__emit_from(c, i, SJ_CHANGE, v);
}

/* The last step may be partial, so max is always reachable. */
static int sj__slider_value_at(const sj_ctx *c, unsigned i, int x)
{
    sj__range r = sj__slider_range(c, i);
    const sj__ext_value *e = (const sj__ext_value *)(const void *)(c->ext + (size_t)c->nodes[i].ext * 4);
    int thumb, span, p;
    int64_t steps, k, v;
    sj__slider_geom(c, i, &thumb, &span);
    if (span <= 0) return r.min;
    p = x - c->nodes[i].x - thumb / 2 - e->grab;
    p = p < 0 ? 0 : p > span ? span : p;
    if (p == span) return r.max;
    steps = ((int64_t)r.max - r.min) / r.step;
    k = ((int64_t)p * steps + span / 2) / span;
    v = r.min + k * r.step;
    return (int)(v > r.max ? r.max : v);
}

static int sj__slider_key(sj_ctx *c, unsigned i, int key)
{
    sj__range r = sj__slider_range(c, i);
    int64_t v = sj__clamp_value(*sj__value_ptr(c, i), r);
    int64_t page = ((int64_t)r.max - r.min) / 10 / r.step * r.step;
    int old;
    if (page < r.step) page = r.step;
    switch (key) {
    case SJ_KEY_LEFT: case SJ_KEY_DOWN: v -= r.step; break;
    case SJ_KEY_RIGHT: case SJ_KEY_UP:  v += r.step; break;
    case SJ_KEY_PAGE_DOWN: v -= page; break;
    case SJ_KEY_PAGE_UP:   v += page; break;
    case SJ_KEY_HOME: v = r.min; break;
    case SJ_KEY_END:  v = r.max; break;
    default: return 0;
    }
    if (v < r.min) v = r.min;
    if (v > r.max) v = r.max;
    old = *sj__value_ptr(c, i);
    sj__slider_set(c, i, (int)v);
    if (old != (int)v) sj__emit_from(c, i, SJ_SUBMIT, (int)v);
    return 1;
}

/* ---- entry points ------------------------------------------------------------ */

static void sj__w_init(sj_ctx *c, unsigned i)
{
    sj__ext_value *e;
    if (!c->nodes[i].ext) return;
    e = (sj__ext_value *)(void *)(c->ext + (size_t)c->nodes[i].ext * 4);
    if (c->desc[i].kind == SJ_K_CHECKBOX) e->own = (c->desc[i].flags & SJ_F_CHECKED) != 0;
    else if (c->desc[i].kind == SJ_K_SLIDER) {     /* args: min max step [value] */
        const sj_node_desc *d = &c->desc[i];
        unsigned a = (d->flags & SJ_F_MINMAX) ? 4u : 0u;
        e->own = d->nargs >= a + 4 ? (int)c->args[d->args + a + 3] : sj__slider_range(c, i).min;
    }
}

/* A text field shows its bound buffer or sj_set_text; desc text is the placeholder. */
static const char *sj__field_text(const sj_ctx *c, unsigned i, int *len)
{
    if (c->nodes[i].bind || c->nodes[i].dyn) return sj__node_text(c, i, len);
    *len = 0;
    return "";
}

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
    case SJ_K_SLIDER:
        *w = sj__px(c, c->theme->slider_w);
        *h = SJ__MAX(lh + 2 * py, sj__px(c, c->theme->thumb));
        break;
    case SJ_K_TEXTFIELD:                     /* independent of the text, so typing never relayouts */
        *w = c->theme->field_chars * sj__text_width(c, fp, "n", 1) + 2 * px;
        *h = lh + 2 * py;
        break;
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
    if (c->desc[i].kind == SJ_K_WINDOW) { sj__dl_rect(c, r, th->window_bg); return; }
    if (sj__traits(c->desc[i].kind) & SJ__T_CONTAINER || c->desc[i].kind == SJ_K_SPACER) return;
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
    case SJ_K_TEXTFIELD: {
        int rad = sj__px(c, s->radius), n;
        const char *v = sj__field_text(c, i, &n);
        sj_rect inner = sj__field_inner(c, i);
        uint32_t fg = (vs & SJ__VS_DISABLED) ? th->disabled_fg : s->fg;
        sj__dl_rrect(c, r, rad, (vs & SJ__VS_DISABLED) ? th->disabled_bg : s->bg);
        sj__dl_border(c, r, rad, sj__pxb(c, s->border_w), c->focus == i ? s->accent : s->border);
        if (c->ed.node == i) sj__edit_draw(c, i, inner, fg);
        else if (n) sj__draw_line(c, inner, fp, inner.x, fg, v, n);
        if (!n && c->desc[i].text != SJ__NONE)
            sj__draw_line(c, inner, fp, inner.x, th->placeholder, c->strings + c->desc[i].text,
                          (int)strlen(c->strings + c->desc[i].text));
        if (vs & SJ__VS_RING) sj__draw_ring(c, r, rad);
        break;
    }
    default:
        break;
    }
}

static void sj__w_sync(sj_ctx *c, unsigned i)
{
    if (c->desc[i].kind == SJ_K_TEXTFIELD) sj__edit_touched(c, i);
    if (sj__traits(c->desc[i].kind) & SJ__T_TEXT) sj__mark_layout(c, i);
    else sj__mark(c, i, SJ__D_PAINT);
}

static void sj__w_press(sj_ctx *c, unsigned i)
{
    sj__ext_value *e;
    int x;
    if (c->desc[i].kind == SJ_K_TEXTFIELD) sj__edit_press(c, i, c->mods & SJ_MOD_SHIFT);
    if (c->desc[i].kind != SJ_K_SLIDER) return;
    e = (sj__ext_value *)(void *)(c->ext + (size_t)c->nodes[i].ext * 4);
    e->press = *sj__value_ptr(c, i);
    x = sj__slider_pos(c, i, e->press);
    {
        int thumb, span;
        sj__slider_geom(c, i, &thumb, &span);
        if (c->mx >= x && c->mx < x + thumb) { e->grab = c->mx - (x + thumb / 2); return; }
    }
    e->grab = 0;                                  /* on the track: jump there */
    sj__slider_set(c, i, sj__slider_value_at(c, i, c->mx));
}

static void sj__w_drag(sj_ctx *c, unsigned i)
{
    if (c->desc[i].kind == SJ_K_SLIDER) sj__slider_set(c, i, sj__slider_value_at(c, i, c->mx));
    else if (c->desc[i].kind == SJ_K_TEXTFIELD) sj__edit_drag(c, i);
}

static void sj__w_release(sj_ctx *c, unsigned i, int inside)
{
    switch (c->desc[i].kind) {
    case SJ_K_BUTTON:
        if (inside) sj__emit_from(c, i, SJ_CLICK, c->clicks);
        break;
    case SJ_K_CHECKBOX:
        if (inside) {
            int *p = sj__value_ptr(c, i);
            *p = !*p;
            sj__emit_from(c, i, SJ_CHANGE, *p);
        }
        break;
    case SJ_K_SLIDER: {
        const sj__ext_value *e = (const sj__ext_value *)(const void *)(c->ext + (size_t)c->nodes[i].ext * 4);
        int v = *sj__value_ptr(c, i);
        if (v != e->press) sj__emit_from(c, i, SJ_SUBMIT, v);
        break;
    }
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
    case SJ_K_SLIDER:
        return sj__slider_key(c, i, key);
    case SJ_K_TEXTFIELD: {
        unsigned j = 0;
        int n;
        if (key != SJ_KEY_ENTER) return sj__edit_key(c, i, key, mods);
        while (j < c->n) {                       /* a default button takes the Enter */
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
    default:
        return 0;
    }
}

static void sj__w_key_up(sj_ctx *c, unsigned i)
{
    sj__w_release(c, i, 1);
    if (c->desc[i].kind == SJ_K_BUTTON) c->clicks = 1;
}
