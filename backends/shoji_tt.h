/* shoji_tt.h - TrueType text for shoji, on desktops - MIT-0
 *
 * A font engine for sj_set_font, built on stb_truetype.h (next to this file).
 * The desktop backends include it themselves and load the system font, so an
 * app only needs it to add fonts of its own:
 *
 *     sj_tt_add(ttf_bytes, size, 0);   // before the window opens; keep the bytes
 *
 * The first font is the main one. The others are fallbacks, tried in order for
 * characters the main font does not have; a finder (sj_tt_finder) may add more
 * on demand. Glyphs are cached in a 512x512 8-bit atlas. Uses float inside
 * stb_truetype only; link with -lm.
 */
#ifndef SHOJI_TT_H
#define SHOJI_TT_H
#ifndef SJ_BACKEND_API
#define SJ_BACKEND_API
#endif
#include "shoji.h"

SJ_API int  sj_tt_add(const void *ttf, long size, int index);  /* 0 if it is not a font */
SJ_API int  sj_tt_count(void);
SJ_API void sj_tt_finder(int (*find)(int cp));  /* may sj_tt_add a font that has cp */
SJ_API void sj_tt_use(sj_ctx *ui);              /* sj_set_font with these fonts */
#endif

#if defined(SHOJI_TT_IMPLEMENTATION) && !defined(SHOJI_TT__IMPLEMENTED)
#define SHOJI_TT__IMPLEMENTED

#if defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wconversion"
#pragma GCC diagnostic ignored "-Wsign-conversion"
#pragma GCC diagnostic ignored "-Wdouble-promotion"
#pragma GCC diagnostic ignored "-Wcast-align"
#pragma GCC diagnostic ignored "-Wshadow"
#pragma GCC diagnostic ignored "-Wunused-function"
#pragma GCC diagnostic ignored "-Wcast-qual"
#endif
#define STBTT_STATIC
#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"
#if defined(__GNUC__)
#pragma GCC diagnostic pop
#endif
#include <stdlib.h>

#ifndef SJ_TT_FONTS
#define SJ_TT_FONTS 8
#endif
#define SJ__TT_ATLAS   512             /* px square, 8-bit coverage */
#define SJ__TT_ENTRIES 2048            /* power of two; cleared when 3/4 full */
#define SJ__TT_SIZES   8               /* metrics of recent sizes */

/* One (code point, px): state 0 measured, 1 in the atlas, 2 no ink. */
typedef struct sj__tt_entry {
    uint32_t key;                      /* 0 = empty */
    int16_t  adv;
    uint16_t ax, ay;
    uint8_t  w, h, font, state;
    int16_t  x, y;
    int      glyph;
} sj__tt_entry;

static struct {
    stbtt_fontinfo font[SJ_TT_FONTS];
    int n;
    int (*find)(int cp);
    unsigned char *atlas;
    int shelf_x, shelf_y, shelf_h;
    sj__tt_entry *e;
    int used;
    struct { int px, ascent, line; } m[SJ__TT_SIZES];
    int m_next;
} sj__tt;

SJ_API int sj_tt_add(const void *ttf, long size, int index)
{
    const unsigned char *p = (const unsigned char *)ttf;
    int off;
    (void)size;
    if (!p || sj__tt.n >= SJ_TT_FONTS) return 0;
    off = stbtt_GetFontOffsetForIndex(p, index);
    if (off < 0 || !stbtt_InitFont(&sj__tt.font[sj__tt.n], p, off)) return 0;
    sj__tt.n++;
    return 1;
}

SJ_API int sj_tt_count(void) { return sj__tt.n; }
SJ_API void sj_tt_finder(int (*find)(int cp)) { sj__tt.find = find; }

static float sj__tt_scale(int f, int px)
{
    return stbtt_ScaleForMappingEmToPixels(&sj__tt.font[f], (float)px);
}

static void sj__tt_metrics(void *user, int px, int *ascent, int *line)
{
    int k, a, d, gap;
    float s;
    (void)user;
    for (k = 0; k < SJ__TT_SIZES; k++)
        if (sj__tt.m[k].px == px) { *ascent = sj__tt.m[k].ascent; *line = sj__tt.m[k].line; return; }
    stbtt_GetFontVMetrics(&sj__tt.font[0], &a, &d, &gap);
    s = sj__tt_scale(0, px);
    k = sj__tt.m_next++ % SJ__TT_SIZES;
    sj__tt.m[k].px = px;
    sj__tt.m[k].ascent = *ascent = (int)((float)a * s + 0.5f);
    sj__tt.m[k].line = *line = (int)((float)(a - d + gap) * s + 0.5f);
}

/* The first font with the glyph; the finder may add one. Font 0's missing-glyph
   box when none has it. */
static int sj__tt_resolve(int cp, int *glyph)
{
    int f, tried = 0;
    for (;;) {
        for (f = tried; f < sj__tt.n; f++)
            if ((*glyph = stbtt_FindGlyphIndex(&sj__tt.font[f], cp)) != 0) return f;
        tried = sj__tt.n;
        if (!sj__tt.find || cp < 0x80 || !sj__tt.find(cp) || sj__tt.n == tried) break;
    }
    *glyph = 0;
    return 0;
}

static sj__tt_entry *sj__tt_entry_for(int px, int cp)
{
    uint32_t key = ((uint32_t)cp | (uint32_t)(px & 127) << 21) + 1u, h;
    sj__tt_entry *e;
    int adv, lsb;
    if (!sj__tt.e) {
        sj__tt.e = (sj__tt_entry *)calloc(SJ__TT_ENTRIES, sizeof *sj__tt.e);
        if (!sj__tt.e) return NULL;
    }
    for (h = key * 2654435761u;; h++) {
        e = &sj__tt.e[h & (SJ__TT_ENTRIES - 1)];
        if (e->key == key) return e;
        if (!e->key) break;
    }
    if (sj__tt.used >= SJ__TT_ENTRIES * 3 / 4) {      /* full: start over */
        memset(sj__tt.e, 0, SJ__TT_ENTRIES * sizeof *sj__tt.e);
        sj__tt.used = 0;
        sj__tt.shelf_x = sj__tt.shelf_y = sj__tt.shelf_h = 0;
        return sj__tt_entry_for(px, cp);
    }
    sj__tt.used++;
    memset(e, 0, sizeof *e);
    e->key = key;
    e->font = (uint8_t)sj__tt_resolve(cp, &e->glyph);
    stbtt_GetGlyphHMetrics(&sj__tt.font[e->font], e->glyph, &adv, &lsb);
    e->adv = (int16_t)((float)adv * sj__tt_scale(e->font, px) + 0.5f);
    return e;
}

static int sj__tt_advance(void *user, int px, int cp)
{
    sj__tt_entry *e = sj__tt_entry_for(px, cp);
    (void)user;
    return e ? e->adv : 0;
}

/* Shelves fill left to right, top to bottom; a full atlas is cleared, so a
   glyph is valid only until the next call. */
static int sj__tt_place(int w, int h, int *x, int *y)
{
    int k;
    if (w > SJ__TT_ATLAS || h > SJ__TT_ATLAS) return 0;
    if (sj__tt.shelf_x + w > SJ__TT_ATLAS || h > sj__tt.shelf_h) {
        if (sj__tt.shelf_x + w <= SJ__TT_ATLAS && sj__tt.shelf_x == 0) {
            sj__tt.shelf_h = h;
        } else {
            sj__tt.shelf_y += sj__tt.shelf_h;
            sj__tt.shelf_x = 0;
            sj__tt.shelf_h = h;
        }
    }
    if (sj__tt.shelf_y + sj__tt.shelf_h > SJ__TT_ATLAS) {
        for (k = 0; k < SJ__TT_ENTRIES; k++) if (sj__tt.e[k].state == 1) sj__tt.e[k].state = 0;
        sj__tt.shelf_x = sj__tt.shelf_y = 0;
        sj__tt.shelf_h = h;
    }
    *x = sj__tt.shelf_x;
    *y = sj__tt.shelf_y;
    sj__tt.shelf_x += w + 1;                           /* 1 px gap: no bleeding */
    return 1;
}

static int sj__tt_glyph(void *user, int px, int cp, sj_glyph *g)
{
    sj__tt_entry *e = sj__tt_entry_for(px, cp);
    (void)user;
    if (!e || e->state == 2) return 0;
    if (e->state == 0) {
        const stbtt_fontinfo *f = &sj__tt.font[e->font];
        float s = sj__tt_scale(e->font, px);
        int x0, y0, x1, y1, ax, ay;
        stbtt_GetGlyphBitmapBox(f, e->glyph, s, s, &x0, &y0, &x1, &y1);
        if (!sj__tt.atlas) sj__tt.atlas = (unsigned char *)calloc(SJ__TT_ATLAS, SJ__TT_ATLAS);
        if (x1 <= x0 || y1 <= y0 || x1 - x0 > 255 || y1 - y0 > 255 || !sj__tt.atlas ||
            !sj__tt_place(x1 - x0, y1 - y0, &ax, &ay)) {
            e->state = 2;
            return 0;
        }
        stbtt_MakeGlyphBitmap(f, sj__tt.atlas + ay * SJ__TT_ATLAS + ax, x1 - x0, y1 - y0,
                              SJ__TT_ATLAS, s, s, e->glyph);
        e->ax = (uint16_t)ax; e->ay = (uint16_t)ay;
        e->w = (uint8_t)(x1 - x0); e->h = (uint8_t)(y1 - y0);
        e->x = (int16_t)x0; e->y = (int16_t)y0;
        e->state = 1;
    }
    g->a = sj__tt.atlas + e->ay * SJ__TT_ATLAS + e->ax;
    g->stride = SJ__TT_ATLAS;
    g->x = e->x; g->y = e->y; g->w = e->w; g->h = e->h;
    return 1;
}

SJ_API void sj_tt_use(sj_ctx *ui)
{
    sj_font f;
    if (!sj__tt.n) { sj_set_font(ui, NULL); return; }
    f.user = NULL;
    f.metrics = sj__tt_metrics;
    f.advance = sj__tt_advance;
    f.glyph = sj__tt_glyph;
    sj_set_font(ui, &f);
}

#endif
