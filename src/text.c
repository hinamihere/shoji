/* UTF-8 and text measurement. */

/* Decodes the code point at s[*i] and advances *i. Invalid or truncated
   sequences give U+FFFD and advance by one byte, so the loop always ends. */
static int sj__utf8_next(const char *s, int len, int *i)
{
    const unsigned char *p = (const unsigned char *)s + *i;
    int n = len - *i, cp, need, k;
    unsigned b = p[0];
    if (b < 0x80) { *i += 1; return (int)b; }
    if      (b >= 0xC2 && b <= 0xDF) { need = 1; cp = (int)(b & 0x1F); }
    else if (b >= 0xE0 && b <= 0xEF) { need = 2; cp = (int)(b & 0x0F); }
    else if (b >= 0xF0 && b <= 0xF4) { need = 3; cp = (int)(b & 0x07); }
    else { *i += 1; return 0xFFFD; }
    if (n <= need) { *i += 1; return 0xFFFD; }
    for (k = 1; k <= need; k++) {
        if ((p[k] & 0xC0) != 0x80) { *i += 1; return 0xFFFD; }
        cp = (cp << 6) | (int)(p[k] & 0x3F);
    }
    if ((need == 2 && cp < 0x800) || (need == 3 && (cp < 0x10000 || cp > 0x10FFFF)) ||
        (cp >= 0xD800 && cp <= 0xDFFF)) {
        *i += 1;
        return 0xFFFD;
    }
    *i += need + 1;
    return cp;
}

/* The bitmap font is drawn at an integer zoom: floor(scale), at least 1. */
static int sj__zoom(const sj_ctx *c)
{
    int z = c->scale >> 8;
    return z < 1 ? 1 : z;
}

/* px is the font size in device px; the bitmap font ignores it and follows the scale. */
static int sj__line_height(const sj_ctx *c, int px)
{
    int a, lh;
    if (!c->font.advance) return SJ__FONT_LINE * sj__zoom(c);
    c->font.metrics(c->font.user, px, &a, &lh);
    return lh;
}

static int sj__ascent(const sj_ctx *c, int px)
{
    int a, lh;
    if (!c->font.advance) return SJ__FONT_ASCENT * sj__zoom(c);
    c->font.metrics(c->font.user, px, &a, &lh);
    return a;
}

static int sj__advance(const sj_ctx *c, int px, int cp)
{
    if (c->font.advance) return c->font.advance(c->font.user, px, cp);
    return sj__glyph_for(cp)->adv * sj__zoom(c);
}

/* Width of one line in px; stops at '\n'. */
static int sj__text_width(const sj_ctx *c, int px, const char *s, int len)
{
    int i = 0, w = 0;
    while (i < len && s[i] != '\n') w += sj__advance(c, px, sj__utf8_next(s, len, &i));
    return w;
}
