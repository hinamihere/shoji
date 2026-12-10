/* Draw list and software rasterizer. Pixels are 0x00RRGGBB in native order;
   colors are 0xAARRGGBB with straight alpha. */

#if SJ_CORNER_CACHE < 2
#error "SJ_CORNER_CACHE must be >= 2 (a rounded border needs two masks)"
#endif

/* ---- rasterizer -------------------------------------------------------- */

/* a in 0..256 */
static uint32_t sj__blend(uint32_t d, uint32_t s, unsigned a)
{
    unsigned na = 256 - a;
    uint32_t rb = (((s & 0x00FF00FFu) * a + (d & 0x00FF00FFu) * na) >> 8) & 0x00FF00FFu;
    uint32_t g  = (((s & 0x0000FF00u) * a + (d & 0x0000FF00u) * na) >> 8) & 0x0000FF00u;
    return rb | g;
}

static unsigned sj__a256(unsigned a) { return a + (a >> 7); }

static sj__pixel *sj__pixel_at(const sj_ctx *c, int x, int y)
{
    const sj_surface *s = &c->r.s;
    return (sj__pixel *)(void *)((unsigned char *)s->pixels + (y - s->y0) * s->stride) + (x - s->x0);
}

static void sj__span(sj__pixel *p, int n, uint32_t color, unsigned a)
{
    uint32_t rgb = color & 0x00FFFFFFu;
    if (a >= 256) { while (n-- > 0) *p++ = rgb; }
    else if (a) { while (n-- > 0) { *p = sj__blend(*p, rgb, a); p++; } }
}

static void sj__plot(sj__pixel *p, uint32_t color, unsigned a, unsigned cov)
{
    if (cov) *p = sj__blend(*p, color & 0x00FFFFFFu, (a * sj__a256(cov)) >> 8);
}

/* Quarter-circle coverage for radius r, r*r bytes; (0, 0) is the outer
   corner. 4x4 subsamples per pixel, all in integers. */
static const uint8_t *sj__corner(sj_ctx *c, int r)
{
    int k, best = 0, i, j;
    uint8_t *m;
    for (k = 0; k < SJ_CORNER_CACHE; k++) {
        if (c->corner_r[k] == r) { c->corner_age[k] = ++c->corner_clock; return c->corner + k * SJ_MAX_RADIUS * SJ_MAX_RADIUS; }
        if ((uint8_t)(c->corner_clock - c->corner_age[k]) > (uint8_t)(c->corner_clock - c->corner_age[best]))
            best = k;
    }
    m = c->corner + best * SJ_MAX_RADIUS * SJ_MAX_RADIUS;
    for (j = 0; j < r; j++) {
        for (i = 0; i < r; i++) {
            int n = 0, sx, sy;
            for (sy = 0; sy < 4; sy++) {
                for (sx = 0; sx < 4; sx++) {
                    int dx = 8 * r - (2 * (4 * i + sx) + 1), dy = 8 * r - (2 * (4 * j + sy) + 1);
                    n += dx * dx + dy * dy <= 64 * r * r;
                }
            }
            m[j * r + i] = (uint8_t)(n * 255 / 16);
        }
    }
    c->corner_r[best] = (uint8_t)r;
    c->corner_age[best] = ++c->corner_clock;
    return m;
}

/* Coverage of pixel (i, j) in a w x h rounded rect; m is the radius-r mask. */
static unsigned sj__rr_cov(const uint8_t *m, int r, int w, int h, int i, int j)
{
    int ci, cj;
    if (i < 0 || j < 0 || i >= w || j >= h) return 0;
    ci = i < r ? i : (w - 1 - i < r ? w - 1 - i : -1);
    cj = j < r ? j : (h - 1 - j < r ? h - 1 - j : -1);
    if (ci < 0 || cj < 0) return 255;
    return m[cj * r + ci];
}

static int sj__clip_cmd(const sj_ctx *c, const sj__cmd *k, sj_rect *out)
{
    sj_rect r;
    r.x = k->x; r.y = k->y; r.w = k->w; r.h = k->h;
    *out = sj__intersect(r, c->r.clip);
    return out->w > 0 && out->h > 0;
}

static int sj__radius(int r, int w, int h)
{
    r = SJ__MIN(r, SJ__MIN(w, h) / 2);
    return SJ__MAX(SJ__MIN(r, SJ_MAX_RADIUS), 0);
}

static void sj__raster_rect(sj_ctx *c, const sj__cmd *k)
{
    sj_rect r;
    int y;
    if (!sj__clip_cmd(c, k, &r)) return;
    for (y = r.y; y < r.y + r.h; y++)
        sj__span(sj__pixel_at(c, r.x, y), r.w, k->c, sj__a256(k->c >> 24));
}

/* Columns [i0, i1) of row y of the shape at k, clipped to the visible x0..x1. */
static void sj__fill_cols(sj_ctx *c, const sj__cmd *k, int y, int i0, int i1, int x0, int x1, unsigned a)
{
    i0 = SJ__MAX(i0 + k->x, x0);
    i1 = SJ__MIN(i1 + k->x, x1);
    if (i1 > i0) sj__span(sj__pixel_at(c, i0, y), i1 - i0, k->c, a);
}

/* Rounded fill (thick == 0) or a border of thickness thick inside the rect.
   Only the corner columns of the corner rows need coverage per pixel; the
   rest of every row is either all ink or none. */
static void sj__raster_round(sj_ctx *c, const sj__cmd *k, int thick)
{
    sj_rect r;
    int rad = sj__radius(k->a, k->w, k->h), ri = 0, t = thick, band, x, y, x0, x1, side;
    unsigned a = sj__a256(k->c >> 24);
    const uint8_t *mo = NULL, *mi = NULL;
    if (!sj__clip_cmd(c, k, &r)) return;
    if (rad) mo = sj__corner(c, rad);
    if (t) {
        t = SJ__MIN(t, SJ__MIN(k->w, k->h) / 2 + 1);
        ri = sj__radius(rad - t, k->w - 2 * t, k->h - 2 * t);
        if (ri) mi = sj__corner(c, ri);
    }
    band = SJ__MAX(rad, t);
    x0 = r.x;
    x1 = r.x + r.w;
    side = SJ__MIN(band, k->w);
    for (y = r.y; y < r.y + r.h; y++) {
        int j = y - k->y;
        if (j >= band && j < k->h - band) {      /* plain rows */
            if (!t) { sj__span(sj__pixel_at(c, x0, y), r.w, k->c, a); continue; }
            sj__fill_cols(c, k, y, 0, t, x0, x1, a);
            sj__fill_cols(c, k, y, SJ__MAX(t, k->w - t), k->w, x0, x1, a);
            continue;
        }
        if (!t || j < t || j >= k->h - t) sj__fill_cols(c, k, y, band, k->w - band, x0, x1, a);
        for (x = x0; x < x1; x++) {
            int i = x - k->x;
            unsigned cov;
            if (i >= side && i < k->w - band) { x = k->x + k->w - band - 1; continue; }   /* the middle */
            cov = rad ? sj__rr_cov(mo, rad, k->w, k->h, i, j) : 255;
            if (t && cov) {
                unsigned in = ri ? sj__rr_cov(mi, ri, k->w - 2 * t, k->h - 2 * t, i - t, j - t)
                                 : (i >= t && j >= t && i < k->w - t && j < k->h - t) * 255u;
                cov = cov > in ? cov - in : 0;
            }
            sj__plot(sj__pixel_at(c, x, y), k->c, a, cov);
        }
    }
}

/* A font engine's glyphs: 8-bit coverage. */
static void sj__raster_text_aa(sj_ctx *c, const sj__cmd *k, const sj__cmd_text *t, sj_rect clip)
{
    int px = k->b, pen = k->x, base = k->y + t->base, i = 0;
    unsigned a = sj__a256(k->c >> 24);
    while (i < t->len && pen < clip.x + clip.w) {
        int cp = sj__utf8_next(t->s, t->len, &i), x, y;
        sj_glyph g;
        if (c->font.glyph(c->font.user, px, cp, &g)) {
            int x0 = SJ__MAX(pen + g.x, clip.x), x1 = SJ__MIN(pen + g.x + g.w, clip.x + clip.w);
            int y0 = SJ__MAX(base + g.y, clip.y), y1 = SJ__MIN(base + g.y + g.h, clip.y + clip.h);
            for (y = y0; y < y1; y++) {
                const uint8_t *row = g.a + (y - base - g.y) * g.stride - (pen + g.x);
                sj__pixel *p = sj__pixel_at(c, x0, y);
                for (x = x0; x < x1; x++, p++) sj__plot(p, k->c, a, row[x]);
            }
        }
        pen += c->font.advance(c->font.user, px, cp);
    }
}

static void sj__raster_text(sj_ctx *c, const sj__cmd *k, const sj__cmd_text *t)
{
    sj_rect clip;
    int z = sj__zoom(c), pen = k->x, base = k->y + t->base, i = 0;
    unsigned a = sj__a256(k->c >> 24);
    if (!sj__clip_cmd(c, k, &clip)) return;
    if (c->font.glyph) { sj__raster_text_aa(c, k, t, clip); return; }
    while (i < t->len && pen < clip.x + clip.w) {
        const sj__glyph *g = sj__glyph_for(sj__utf8_next(t->s, t->len, &i));
        int gx = pen + g->xoff * z, gy = base + g->yoff * z, bw = (g->w + 7) / 8, row, col;
        for (row = 0; row < g->h; row++) {
            const uint8_t *bits = sj__font6x13_bits + g->off + row * bw;
            int y, y0 = gy + row * z;
            for (y = SJ__MAX(y0, clip.y); y < SJ__MIN(y0 + z, clip.y + clip.h); y++) {
                for (col = 0; col < g->w; col++) {
                    int x0 = gx + col * z, x1 = x0 + z;
                    if (!(bits[col >> 3] & (0x80 >> (col & 7)))) continue;
                    x0 = SJ__MAX(x0, clip.x);
                    x1 = SJ__MIN(x1, clip.x + clip.w);
                    if (x1 > x0) sj__span(sj__pixel_at(c, x0, y), x1 - x0, k->c, a);
                }
            }
        }
        pen += g->adv * z;
    }
}

/* 16 or 32 px 4-bit masks, nearest-scaled to the command's rect. */
static void sj__raster_icon(sj_ctx *c, const sj__cmd *k)
{
    sj_rect r;
    int size = SJ__MIN(k->w, k->h) >= 24 ? 32 : 16, x, y;
    const uint8_t *m = size == 32 ? sj__icon_check32 : sj__icon_check16;
    unsigned a = sj__a256(k->c >> 24);
    if (!sj__clip_cmd(c, k, &r)) return;
    for (y = r.y; y < r.y + r.h; y++) {
        int sy = (y - k->y) * size / k->h;
        sj__pixel *p = sj__pixel_at(c, r.x, y);
        for (x = r.x; x < r.x + r.w; x++, p++) {
            int sx = (x - k->x) * size / k->w;
            unsigned v = m[sy * (size / 2) + sx / 2];
            v = (sx & 1) ? v & 15u : v >> 4;
            sj__plot(p, k->c, a, v * 17u);
        }
    }
}

#ifndef SJ_NO_IMAGE
/* Nearest-neighbour scaled to the command's rect, straight alpha. */
static void sj__raster_image(sj_ctx *c, const sj__cmd *k, const sj_image *img)
{
    sj_rect r;
    int x, y;
    if (!sj__clip_cmd(c, k, &r) || img->w <= 0 || img->h <= 0) return;
    for (y = r.y; y < r.y + r.h; y++) {
        const uint32_t *row = img->pixels + (size_t)((int64_t)(y - k->y) * img->h / k->h) * (size_t)img->stride;
        sj__pixel *p = sj__pixel_at(c, r.x, y);
        for (x = r.x; x < r.x + r.w; x++, p++) {
            uint32_t s = row[(int64_t)(x - k->x) * img->w / k->w];
            unsigned a = s >> 24;
            if (a == 255) *p = s & 0x00FFFFFFu;
            else if (a) *p = sj__blend(*p, s, sj__a256(a));
        }
    }
}
#endif

static void sj__raster_clip(sj_ctx *c, const sj__cmd *k)
{
    sj__raster *R = &c->r;
    if (k->op == SJ__OP_CLIP_POP) {
        if (R->overflow) R->overflow--;
        else if (R->depth) R->clip = R->stack[--R->depth];
        return;
    }
    if (R->depth == SJ_MAX_CLIP) { R->overflow++; return; }
    {
        sj_rect r;
        r.x = k->x; r.y = k->y; r.w = k->w; r.h = k->h;
        R->stack[R->depth++] = R->clip;
        R->clip = sj__intersect(R->clip, r);
    }
}

/* ---- draw list ------------------------------------------------------------- */

static void sj__dl_flush(sj_ctx *c)
{
    int i = 0;
    while (i < c->dl_n) {
        const sj__cmd *k = &c->dl[i].cmd;
        switch (k->op) {
        case SJ__OP_RECT:   sj__raster_rect(c, k); break;
        case SJ__OP_RRECT:  sj__raster_round(c, k, 0); break;
        case SJ__OP_BORDER: sj__raster_round(c, k, k->b); break;
        case SJ__OP_TEXT:   sj__raster_text(c, k, &c->dl[i + 1].text); i++; break;
        case SJ__OP_ICON:   sj__raster_icon(c, k); break;
#ifndef SJ_NO_IMAGE
        case SJ__OP_IMAGE:  sj__raster_image(c, k, c->dl[i + 1].img); i++; break;
#endif
        default:            sj__raster_clip(c, k); break;
        }
        i++;
    }
    c->dl_n = 0;
}

/* NULL when the command misses the region being drawn. */
static sj__cmd *sj__dl_add(sj_ctx *c, int op, sj_rect r, int slots, int cull)
{
    sj__cmd *k;
    if (cull) {
        sj_rect x = sj__intersect(r, c->dl_cull);
        if (x.w <= 0 || x.h <= 0) return NULL;
    }
    if (c->dl_n + slots > SJ_DRAWLIST_SLOTS) sj__dl_flush(c);
    k = &c->dl[c->dl_n].cmd;
    c->dl_n += slots;
    memset(k, 0, sizeof *k);
    k->op = (uint8_t)op;
    k->x = r.x; k->y = r.y; k->w = r.w; k->h = r.h;
    return k;
}

static void sj__dl_rect(sj_ctx *c, sj_rect r, uint32_t color)
{
    sj__cmd *k;
    if (!(color >> 24) || !(k = sj__dl_add(c, SJ__OP_RECT, r, 1, 1))) return;
    k->c = color;
}

static void sj__dl_rrect(sj_ctx *c, sj_rect r, int radius, uint32_t color)
{
    sj__cmd *k;
    if (!(color >> 24) || !(k = sj__dl_add(c, radius > 0 ? SJ__OP_RRECT : SJ__OP_RECT, r, 1, 1))) return;
    k->a = (uint8_t)SJ__MIN(radius, 255);
    k->c = color;
}

static void sj__dl_border(sj_ctx *c, sj_rect r, int radius, int thick, uint32_t color)
{
    sj__cmd *k;
    if (!(color >> 24) || thick <= 0 || !(k = sj__dl_add(c, SJ__OP_BORDER, r, 1, 1))) return;
    k->a = (uint8_t)SJ__MIN(radius, 255);
    k->b = (uint16_t)thick;
    k->c = color;
}

/* box: the line box, starting at the pen position; base: ascent below box.y */
static void sj__dl_text(sj_ctx *c, sj_rect box, int px, int base, uint32_t color, const char *s, int len)
{
    sj__cmd *k;
    sj__cmd_text *t;
    if (!(color >> 24) || len <= 0 || !(k = sj__dl_add(c, SJ__OP_TEXT, box, 2, 1))) return;
    k->b = (uint16_t)px;
    k->c = color;
    t = &((sj__slot *)(void *)k)[1].text;
    t->s = s;
    t->len = (uint16_t)SJ__MIN(len, 0xFFFF);
    t->base = (int16_t)base;
}

static void sj__dl_icon(sj_ctx *c, sj_rect r, int icon, uint32_t color)
{
    sj__cmd *k;
    if (!(color >> 24) || r.w <= 0 || r.h <= 0 || !(k = sj__dl_add(c, SJ__OP_ICON, r, 1, 1))) return;
    k->a = (uint8_t)icon;
    k->c = color;
}

#ifndef SJ_NO_IMAGE
static void sj__dl_image(sj_ctx *c, sj_rect r, const sj_image *img)
{
    sj__cmd *k;
    if (!img || !img->pixels || r.w <= 0 || r.h <= 0 || !(k = sj__dl_add(c, SJ__OP_IMAGE, r, 2, 1))) return;
    ((sj__slot *)(void *)k)[1].img = img;
}
#endif

static void sj__dl_clip_push(sj_ctx *c, sj_rect r) { sj__dl_add(c, SJ__OP_CLIP_PUSH, r, 1, 0); }

static void sj__dl_clip_pop(sj_ctx *c)
{
    sj_rect r;
    memset(&r, 0, sizeof r);
    sj__dl_add(c, SJ__OP_CLIP_POP, r, 1, 0);
}

/* ---- render pass ------------------------------------------------------------ */

/* Redraws every visible node that touches a damage rect, in painter's order.
   Containers are always entered: an overflowing child may lie outside them. */
static void sj__render(sj_ctx *c)
{
    int k, out = sj__outset(c);
    sj_rect surf;
    c->r.s = c->fb;
    surf.x = c->fb.x0; surf.y = c->fb.y0; surf.w = c->fb.w; surf.h = c->fb.h;
    for (k = 0; k < c->n_damage; k++) {
        sj_rect R = sj__intersect(c->damage[k], surf);
        unsigned i = 0;
        if (R.w <= 0 || R.h <= 0) continue;
        c->dl_cull = R;
        c->r.clip = R;
        c->r.depth = 0;
        c->r.overflow = 0;
#ifndef SJ_NO_SCROLL
        int depth = 0;
        uint16_t open[SJ__SCROLL_NEST];           /* scroll areas being drawn, innermost last */
        sj_rect cull[SJ__SCROLL_NEST + 1];
        cull[0] = R;
#endif
        while (i < c->n) {
            sj_rect b;
#ifndef SJ_NO_SCROLL
            while (depth && i >= c->desc[open[depth - 1]].end) {
                sj__dl_clip_pop(c);
                c->dl_cull = cull[--depth];
                sj__scroll_bars(c, open[depth]);
            }
#endif
            if (c->nodes[i].state & SJ__S_HIDDEN) { i = c->desc[i].end; continue; }
#ifndef SJ_NO_DIALOG
            if (c->desc[i].kind == SJ_K_DIALOG) sj__dl_rect(c, R, c->theme->scrim);  /* dims all below */
#endif
            b = sj__intersect(sj__inflate(sj__node_rect(c, i), out), c->dl_cull);
            if (b.w > 0 && b.h > 0) {
                if (c->nodes[i].state & SJ__S_SELECT) sj__draw_select(c, i);
                sj__w_draw(c, i);
            }
#ifndef SJ_NO_SCROLL
            if (c->desc[i].kind == SJ_K_SCROLL) {
                sj_rect v = sj__intersect(sj__scroll_view(c, i), c->dl_cull);
                if (v.w <= 0 || v.h <= 0 || depth == SJ__SCROLL_NEST) {
                    if (b.w > 0 && b.h > 0) sj__scroll_bars(c, i);
                    i = c->desc[i].end;
                    continue;
                }
                sj__dl_clip_push(c, v);
                open[depth++] = (uint16_t)i;
                cull[depth] = c->dl_cull = v;
            }
#endif
            i++;
        }
#ifndef SJ_NO_SCROLL
        while (depth) {
            sj__dl_clip_pop(c);
            c->dl_cull = cull[--depth];
            sj__scroll_bars(c, open[depth]);
        }
#endif
#ifndef SJ_NO_LIST
        if (c->popup != SJ__NONE) sj__popup_draw(c);
#endif
        sj__dl_flush(c);
        c->stats.rects++;
        c->stats.pixels += (unsigned long)sj__area(R);
    }
}
