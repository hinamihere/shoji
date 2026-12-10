#!/usr/bin/env python3
"""Converts a BDF bitmap font into the C tables of src/font.c.

Usage: tools/bdf2x.py 6x13.bdf > font-tables.c

Takes U+0020-007E, U+00A0-00FF and U+FFFD, crops each glyph to its ink box
and packs rows MSB-first, one byte per 8 pixels. The built-in font is
misc-fixed 6x13 from https://gitlab.freedesktop.org/xorg/font/misc-misc
(public domain).
"""
import sys
path = sys.argv[1]
want = list(range(0x20, 0x7F)) + list(range(0xA0, 0x100)) + [0xFFFD]
glyphs = {}
with open(path, encoding='latin-1') as f:
    lines = f.read().split('\n')
i = 0
while i < len(lines):
    l = lines[i]
    if l.startswith('STARTCHAR'):
        enc = None; bbx = None; dw = None; rows = []
        i += 1
        while not lines[i].startswith('ENDCHAR'):
            t = lines[i].split()
            if t[0] == 'ENCODING': enc = int(t[1])
            elif t[0] == 'DWIDTH': dw = int(t[1])
            elif t[0] == 'BBX': bbx = list(map(int, t[1:5]))
            elif t[0] == 'BITMAP':
                i += 1
                while not lines[i].startswith('ENDCHAR'):
                    rows.append(int(lines[i], 16)); i += 1
                break
            i += 1
        if enc in want: glyphs[enc] = (dw, bbx, rows)
    i += 1
assert all(c in glyphs for c in want), [hex(c) for c in want if c not in glyphs]
bits = []; table = []
for c in want:
    dw, (w, h, bx, by), rows = glyphs[c]
    nb = (w + 7) // 8
    px = [[(r >> (nb*8 - 1 - x)) & 1 for x in range(w)] for r in rows]
    ys = [y for y in range(h) if any(px[y])]
    xs = [x for x in range(w) if any(px[y][x] for y in range(h))]
    if not ys:
        table.append((0, 0, 0, 0, 0, dw)); continue
    y0, y1, x0, x1 = ys[0], ys[-1] + 1, xs[0], xs[-1] + 1
    cw, ch = x1 - x0, y1 - y0
    off = len(bits)
    for y in range(y0, y1):
        v = 0
        for x in range(x0, x1): v = (v << 1) | px[y][x]
        v <<= (8 - cw % 8) % 8
        for k in range((cw + 7) // 8 - 1, -1, -1): bits.append((v >> (8*k)) & 0xFF)
    top = (by + h) - y0              # rows above baseline at the crop top
    table.append((off, cw, ch, bx + x0, -top, dw))
out = []
out.append('/* misc-fixed 6x13 ("-Misc-Fixed-Medium-R-SemiCondensed--13-120-75-75-C-60-ISO10646-1"),')
out.append(' * public domain. U+0020-007E, U+00A0-00FF, U+FFFD, cropped to the ink box, 1 bit per pixel. */')
out.append('static const uint8_t sj__font6x13_bits[%d] = {' % len(bits))
for k in range(0, len(bits), 16):
    out.append('    ' + ','.join('0x%02x' % b for b in bits[k:k+16]) + ',')
out.append('};')
out.append('static const sj__glyph sj__font6x13_glyphs[%d] = {' % len(table))
for k, c in enumerate(want):
    off, w, h, xo, yo, adv = table[k]
    out.append('    {%4d, %d, %2d, %d, %3d, %d, 0}, /* U+%04X */' % (off, w, h, xo, yo, adv, c))
out.append('};')
print('\n'.join(out))
print('/* bits %d B, glyphs %d B */' % (len(bits), len(table) * 8), file=sys.stderr)
