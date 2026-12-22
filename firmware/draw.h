/* SPDX-License-Identifier: GPL-3.0-only */
/* Drawing on the canvas: blended pixels, text (UTF-8), music glyphs, sprites, a clip window. */
#pragma once
static int32_t clx0, cly0, clx1 = 240, cly1 = 240;
static void clip(int32_t x0, int32_t y0, int32_t x1, int32_t y1) { clx0 = x0; cly0 = y0; clx1 = x1; cly1 = y1; }
static void noclip(void) { clip(0, 0, 240, 240); }

static void pxa(int32_t x, int32_t y, uint32_t c, uint32_t a)   /* colour c over what is there, a 0..15 */
{
    uint32_t o, r, g, b, i;
    uint16_t *p;
    if (x < clx0 || x >= clx1 || y < cly0 || y >= cly1 || !a) return;
    p = &cv_px[y * 240 + x];
    if (a >= 15u) { *p = swap16(c); return; }
    o = swap16(*p); i = 15u - a;
    r = ((c >> 11) * a + (o >> 11) * i + 7u) / 15u;
    g = ((c >> 5 & 63u) * a + (o >> 5 & 63u) * i + 7u) / 15u;
    b = ((c & 31u) * a + (o & 31u) * i + 7u) / 15u;
    *p = swap16(r << 11 | g << 5 | b);
}
static void box(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t c)
{
    int32_t x1 = x + w, y1 = y + h;
    if (x < clx0) x = clx0;
    if (y < cly0) y = cly0;
    if (x1 > clx1) x1 = clx1;
    if (y1 > cly1) y1 = cly1;
    if (x1 > x && y1 > y) cv_rect(x, y, x1 - x, y1 - y, (uint16_t)c);
}
static void boxa(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t c, uint32_t a)
{
    int32_t i, j;
    for (j = y; j < y + h; j++) for (i = x; i < x + w; i++) pxa(i, j, c, a);
}
static void rbox(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t c)   /* round corners */
{
    box(x + 2, y, w - 4, 1, c); box(x + 1, y + 1, w - 2, 1, c);
    box(x, y + 2, w, h - 4, c);
    box(x + 1, y + h - 2, w - 2, 1, c); box(x + 2, y + h - 1, w - 4, 1, c);
}
static void frame(int32_t x, int32_t y, int32_t w, int32_t h, uint32_t c)
{
    box(x + 1, y, w - 2, 1, c); box(x + 1, y + h - 1, w - 2, 1, c);
    box(x, y + 1, 1, h - 2, c); box(x + w - 1, y + 1, 1, h - 2, c);
}
static void disc(int32_t cx, int32_t cy, int32_t r, uint32_t c)
{
    int32_t x, y, rr = r * r * 16;
    for (y = -r - 1; y <= r + 1; y++)
        for (x = -r - 1; x <= r + 1; x++) {
            int32_t d = rr + 8 * r - 16 * (x * x + y * y);          /* ~16 r (distance to the edge) */
            if (d > 0) pxa(cx + x, cy + y, c, (uint32_t)(d >= 16 * r ? 15 : 15 * d / (16 * r)));
        }
}
static void thick(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t w, uint32_t c)   /* a steep or flat line, w px */
{
    int32_t dx = x1 - x0, dy = y1 - y0, n = absi(dx) > absi(dy) ? absi(dx) : absi(dy), i;
    int32_t flat = absi(dx) > absi(dy);
    if (!n) return;
    for (i = 0; i <= n; i++) {                  /* the edge between two pixels is shared out */
        int32_t q = (flat ? y0 : x0) * 16 + (flat ? dy : dx) * i * 16 / n - 8 * (w - 1), k = q >> 4, f = q & 15, j;
        for (j = 0; j <= w; j++) {
            uint32_t a = (uint32_t)(j == 0 ? 15 - f : j == w ? f : 15);
            if (flat) pxa(x0 + (dx > 0 ? i : -i), k + j, c, a);
            else pxa(k + j, y0 + (dy > 0 ? i : -i), c, a);
        }
    }
}

/* ---- text */
static uint32_t utf8(const char **s)            /* the glyph's number in a font */
{
    const uint8_t *p = (const uint8_t *)*s;
    uint32_t c = *p++, i;
    if (c >= 0xE0u) { c = (c & 15u) << 12 | (p[0] & 63u) << 6 | (p[1] & 63u); p += 2; }
    else if (c >= 0xC0u) { c = (c & 31u) << 6 | (p[0] & 63u); p++; }
    *s = (const char *)p;
    if (c < 127u) return c < 32u ? 0u : c - 32u;
    for (i = 0; i < NXCHAR; i++) if (XCHAR[i] == c) return 95u + i;
    return '?' - 32u;
}
static int32_t tw(const tfont_t *f, const char *s) { int32_t w = 0; while (*s) w += f->adv[utf8(&s)]; return w; }
static int32_t tx(int32_t x, int32_t y, const tfont_t *f, const char *s, uint32_t c)
{
    while (*s) {
        uint32_t g = utf8(&s), w = f->bw[g], bpr = (w + 1u) / 2u, i, j;
        const uint8_t *d = f->data + f->off[g];
        if (x + (int32_t)w > clx0 && x < clx1)
            for (j = 0; j < f->h; j++)
                for (i = 0; i < w; i++) {
                    uint32_t v = d[j * bpr + i / 2u];
                    v = i & 1u ? v & 15u : v >> 4;
                    if (v) pxa(x - 1 + (int32_t)i, y + (int32_t)j, c, v);
                }
        x += f->adv[g];
    }
    return x;
}
static void txc(int32_t x, int32_t y, int32_t w, const tfont_t *f, const char *s, uint32_t c) { tx(x + (w - tw(f, s)) / 2, y, f, s, c); }
static void txr(int32_t x, int32_t y, const tfont_t *f, const char *s, uint32_t c) { tx(x - tw(f, s), y, f, s, c); }   /* ends at x */

/* ---- music glyphs: x the left edge (heads: the middle), y the note's place in the staff */
static void mg(uint32_t z, uint32_t g, int32_t x, int32_t y, uint32_t c, uint32_t flip)
{
    const mglyph_t *m = &MGLYPH[z][g];
    const uint8_t *d = MDATA + m->off;
    uint32_t bpr = (m->w + 1u) / 2u, i, j;
    x += m->ox;
    if (g == G_HEAD || g == G_HALF || g == G_WHOLE) x -= m->w / 2;
    if (x + m->w < clx0 || x > clx1) return;
    for (j = 0; j < m->h; j++) {
        int32_t yy = flip ? y - m->oy - (int32_t)j : y + m->oy + (int32_t)j;
        for (i = 0; i < m->w; i++) {
            uint32_t v = d[j * bpr + i / 2u];
            v = i & 1u ? v & 15u : v >> 4;
            if (v) pxa(x + (int32_t)i, yy, c, v);
        }
    }
}
static void sprite(const sprite_t *s, int32_t x, int32_t y)
{
    uint32_t bpr = (s->w + 1u) / 2u, i, j;
    for (j = 0; j < s->h; j++)
        for (i = 0; i < s->w; i++) {
            uint32_t v = s->a[j * bpr + i / 2u];
            v = i & 1u ? v & 15u : v >> 4;
            if (v) pxa(x + (int32_t)i, y + (int32_t)j, s->px[j * s->w + i], v);
        }
}
