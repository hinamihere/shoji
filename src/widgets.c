/* Widgets: one switch per entry point instead of a table of function pointers,
   so a disabled widget type compiles out and small cases inline. */

#define SJ__INK    0xFF1F2328u
#define SJ__ACCENT 0xFF3B6EA8u
#define SJ__WHITE  0xFFFFFFFFu

/* "washi": calm paper, indigo accent */
static const sj__theme sj__washi = {
    0xFFF7F6F3u, SJ__INK, 0xFF6B6F76u, 0xFF9A9DA3u, SJ__WHITE, 0x993B6EA8u, 0xFFA9AAADu, 0xFFEFEEEAu,
    0x4D000000u,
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
        { SJ__WHITE,    0, 0, SJ__INK, 0xFFBDB9B0u, SJ__ACCENT, SJ__WHITE, 14, 8, 0, 5, 1, 0, 0, 0 },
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

#define SJ__INK_D    0xFFE3E3E6u
#define SJ__ACCENT_D 0xFF4F7FC4u

/* "sumi": ink stone, the same indigo, lighter */
static const sj__theme sj__sumi = {
    0xFF1B1B1Fu, SJ__INK_D, 0xFF9A9AA3u, 0xFF6E6E77u, 0xFF26262Bu, 0x996F9BDBu, 0xFF5E5E66u, 0xFF2A2A2Fu,
    0x80000000u,
    2, 1, 16, 6, 16, 4,
    72, 24, 44, 20,
    160,
    {
        /*   bg           hover press fg         border       accent        accent_fg  size px py r bw */
        { 0x00000000u,  0, 0, SJ__INK_D, 0,           SJ__ACCENT_D, SJ__WHITE, 14, 0, 6, 0, 0, 0, 0, 0 },
        { 0xFF2C2C32u,  0, 0, SJ__INK_D, 0xFF3E3E47u, SJ__ACCENT_D, SJ__WHITE, 14, 12, 6, 5, 1, 0, 0, 0 },
        { 0xFF222227u,  0, 0, SJ__INK_D, 0xFF4C4C56u, SJ__ACCENT_D, SJ__WHITE, 14, 0, 6, 4, 1, 0, 0, 0 },
        { 0xFF3A3A42u,  0, 0, SJ__INK_D, 0xFF4C4C56u, SJ__ACCENT_D, SJ__WHITE, 14, 0, 6, 2, 1, 0, 0, 0 },
        { 0xFF202025u,  0, 0, SJ__INK_D, 0xFF3E3E47u, SJ__ACCENT_D, SJ__WHITE, 14, 8, 6, 5, 1, 0, 0, 0 },
        { 0xFF202025u,  0, 0, SJ__INK_D, 0xFF3E3E47u, SJ__ACCENT_D, SJ__WHITE, 14, 8, 0, 5, 1, 0, 0, 0 },
    },
    {
        { 0, { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 } },
        { SJ__SF_BG | SJ__SF_FG | SJ__SF_BORDER,
          { SJ__ACCENT_D, 0, 0, SJ__WHITE, SJ__ACCENT_D, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 } },
        { SJ__SF_BG | SJ__SF_FG | SJ__SF_BORDER,
          { 0xFFC2413Au, 0, 0, SJ__WHITE, 0xFFC2413Au, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 } },
        { SJ__SF_BG | SJ__SF_BORDER_W,
          { 0x00000000u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 } },
        { SJ__SF_FG,
          { 0, 0, 0, 0xFF9A9AA3u, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 } },
        { SJ__SF_FONT_SIZE,
          { 0, 0, 0, 0, 0, 0, 0, 20, 0, 0, 0, 0, 0, 0, 0 } },
    }
};

static const sj__theme *sj__theme_default(void) { return &sj__washi; }
static const sj__theme *sj__theme_for(const sj_node_desc *window)
{
    return (window->flags & SJ_F_DARK) ? &sj__sumi : &sj__washi;
}

static unsigned sj__traits(unsigned kind)
{
    static const uint8_t t[SJ_K_COUNT] = {
        SJ__T_CONTAINER, SJ__T_CONTAINER, SJ__T_CONTAINER, 0,
        SJ__T_TEXT,
        SJ__T_FOCUS | SJ__T_HOVER | SJ__T_CAPTURE,
        SJ__T_FOCUS | SJ__T_HOVER | SJ__T_CAPTURE | SJ__T_INT,
        SJ__T_FOCUS | SJ__T_HOVER | SJ__T_CAPTURE | SJ__T_INT,
        SJ__T_FOCUS | SJ__T_CAPTURE | SJ__T_TEXT,
        SJ__T_CONTAINER | SJ__T_FOCUS | SJ__T_INT,                       /* radio group */
        SJ__T_HOVER | SJ__T_CAPTURE,                                      /* radio */
        0,                                                                /* separator */
        SJ__T_CONTAINER | SJ__T_CAPTURE,                                  /* scroll: its bars */
        SJ__T_FOCUS | SJ__T_HOVER | SJ__T_CAPTURE | SJ__T_INT,            /* list */
        SJ__T_FOCUS | SJ__T_HOVER | SJ__T_CAPTURE | SJ__T_INT,            /* dropdown */
        SJ__T_CONTAINER | SJ__T_FOCUS | SJ__T_HOVER | SJ__T_CAPTURE | SJ__T_INT, /* tabs */
        SJ__T_CONTAINER,                                                  /* tab */
        SJ__T_CAPTURE,                                                    /* image: clicks */
        SJ__T_CONTAINER,                                                  /* dialog */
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

static void sj__style_fields(sj__style *s, const sj__style *f, unsigned m)
{
    if (m & SJ__SF_BG) s->bg = f->bg;
    if (m & SJ__SF_FG) s->fg = f->fg;
    if (m & SJ__SF_BORDER) s->border = f->border;
    if (m & SJ__SF_FONT_SIZE) s->font_size = f->font_size;
    if (m & SJ__SF_BORDER_W) s->border_w = f->border_w;
    if (m & SJ__SF_HOVER) s->bg_hover = f->bg_hover;
    if (m & SJ__SF_PRESS) s->bg_press = f->bg_press;
    if (m & SJ__SF_ACCENT) s->accent = f->accent;
    if (m & SJ__SF_PAD) { s->pad_x = f->pad_x; s->pad_y = f->pad_y; }
    if (m & SJ__SF_RADIUS) s->radius = f->radius;
}

static void sj__style_apply(sj__style *s, const sj__variant *v) { sj__style_fields(s, &v->s, v->mask); }

/* Resolved once per (kind, variant) and kept in the context. */
static const sj__style *sj__style_get(sj_ctx *c, unsigned kind, unsigned variant)
{
    const sj__theme *th = c->theme;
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
    if (variant >= SJ_STYLE_COUNT) {               /* a .sj style on its built-in base */
        const sj_style_desc *u = &c->user_styles[variant - SJ_STYLE_COUNT];
        sj__style f;
        unsigned m = u->set;
        sj__style_apply(s, &th->variant[u->base < SJ_STYLE_COUNT ? u->base : 0]);
        memset(&f, 0, sizeof f);
        f.bg = u->bg; f.bg_hover = u->bg_hover; f.bg_press = u->bg_press; f.fg = u->fg;
        f.border = u->border; f.accent = u->accent; f.font_size = u->font_size;
        f.pad_x = u->pad_x; f.pad_y = u->pad_y; f.radius = u->radius; f.border_w = u->border_w;
        sj__style_fields(s, &f, m);
    } else {
        sj__style_apply(s, &th->variant[variant]);
    }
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
    case SJ_K_RADIO:     kind = SJ__SK_CHECK; break;
    case SJ_K_LIST:      kind = SJ__SK_LIST; break;
    case SJ_K_DROPDOWN:  kind = SJ__SK_BUTTON; break;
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

static void sj__draw_ring_in(sj_ctx *c, sj_rect r, int radius, uint32_t color)
{
    const sj__theme *th = c->theme;
    int g = sj__px(c, th->focus_gap), w = sj__pxb(c, th->focus_w);
    sj__dl_border(c, sj__inflate(r, g + w), radius + g + w, w, color);
}

static void sj__draw_ring(sj_ctx *c, sj_rect r, int radius) { sj__draw_ring_in(c, r, radius, c->theme->focus); }

/* Around the node, where the focus ring goes; drawn first so a focus ring shows on top. */
static void sj__draw_select(sj_ctx *c, unsigned i)
{
    const sj__style *s = sj__style_of(c, i);
    sj__draw_ring_in(c, sj__node_rect(c, i), sj__px(c, s->radius), s->accent);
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

#ifndef SJ_NO_SLIDER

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
    const sj__ext_value *e = SJ__EXT(c, i, const sj__ext_value);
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
#endif
