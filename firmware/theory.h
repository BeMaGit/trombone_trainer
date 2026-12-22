/* SPDX-License-Identifier: GPL-3.0-only */
/* Keys, note names (German and English) and the slide positions of a B flat tenor trombone.
 *
 * A spelled pitch is a place on the line of fifths: ... Bb = -2, F = -1, C = 0, G = 1, ... F# = 6 ... Its letter and
 * its accidental follow from it, so Es / D sharp never get mixed up. */
#pragma once

static int32_t clampi(int32_t v, int32_t lo, int32_t hi) { return v < lo ? lo : v > hi ? hi : v; }
static int32_t absi(int32_t v) { return v < 0 ? -v : v; }
static char *put(char *p, const char *a) { while (*a) *p++ = *a++; *p = 0; return p; }
static int same(const char *a, const char *b) { while (*a && *a == *b) a++, b++; return *a == *b; }
static char *put_u(char *p, uint32_t v)
{
    char b[10];
    uint32_t n = 0;
    do { b[n++] = (char)('0' + v % 10u); v /= 10u; } while (v);
    while (n) *p++ = b[--n];
    *p = 0;
    return p;
}

/* ---- keys */
typedef struct { const char *de, *en; int8_t sig, minor; uint8_t n; int8_t f[7]; } kmode_t;   /* sig: the signature from the tonic */
static const kmode_t MODES[] = {
    {"Dur", "major", 0, 0, 7, {0, 2, 4, -1, 1, 3, 5}},
    {"Moll", "minor", -3, 1, 7, {0, 2, -3, -1, 1, -4, -2}},
    {"Moll harm.", "harm. minor", -3, 1, 7, {0, 2, -3, -1, 1, -4, 5}},
    {"Moll mel.", "mel. minor", -3, 1, 7, {0, 2, -3, -1, 1, 3, 5}},
    {"Dorisch", "Dorian", -2, 0, 7, {0, 2, -3, -1, 1, 3, -2}},
    {"Mixolydisch", "Mixolydian", -1, 0, 7, {0, 2, 4, -1, 1, 3, -2}},
    {"Dur-Penta", "major penta", 0, 0, 5, {0, 2, 4, 1, 3}},
    {"Moll-Penta", "minor penta", -3, 1, 5, {0, -3, -1, 1, -2}},
    {"Blues", "blues", -3, 0, 6, {0, -3, -1, -6, 1, -2}},
    {"Chromatisch", "chromatic", 0, 0, 0, {0}},
};
#define NMODE (sizeof MODES / sizeof MODES[0])

typedef struct {
    int8_t tonic, sig, f[12];                   /* f[pc]: how each of the 12 pitches is spelled here */
    uint16_t mask;                              /* bit pc: belongs to the key */
    uint8_t mode;
} keyctx_t;

static uint32_t f_pc(int32_t f) { return (uint32_t)(7 * (f + 48)) % 12u; }
static int32_t f_alt(int32_t f) { return (f + 1 + 28) / 7 - 4; }          /* -1 flat, 1 sharp ... */
static uint32_t f_letter(int32_t f) { static const uint8_t L[7] = {3, 0, 4, 1, 5, 2, 6}; return L[(uint32_t)(f + 1 + 28) % 7u]; }   /* C = 0 */

static void key_make(keyctx_t *k, int32_t tonic, uint32_t mode)
{
    const kmode_t *m = &MODES[mode];
    int32_t i, lo;
    k->tonic = (int8_t)tonic;
    k->mode = (uint8_t)mode;
    k->sig = (int8_t)(tonic + m->sig);
    lo = k->sig - (m->sig <= -2 ? 3 : 4);       /* the 12 usual spellings around the signature */
    for (i = lo; i < lo + 12; i++) {
        int32_t f = f_alt(i) > 1 ? i - 12 : f_alt(i) < -1 ? i + 12 : i;
        k->f[f_pc(f)] = (int8_t)f;
    }
    k->mask = m->n ? 0 : 0xFFFu;
    for (i = 0; i < m->n; i++) {                /* the scale's own notes as written in it (Fisis in gis-Moll) */
        int32_t f = tonic + m->f[i];
        if (f_alt(f) < -1) f += 12;
        k->f[f_pc(f)] = (int8_t)f;
        k->mask |= (uint16_t)(1u << f_pc(f));
    }
}
static int in_key(const keyctx_t *k, uint32_t m) { return k->mask >> (m % 12u) & 1u; }

/* the staff step of a MIDI note: octave * 7 + letter (C4 = 28), and its accidental */
static int32_t note_step(const keyctx_t *k, uint32_t m, int32_t *alt)
{
    int32_t f = k->f[m % 12u], a = f_alt(f);
    if (alt) *alt = a;
    return (((int32_t)m - a) / 12 - 1) * 7 + (int32_t)f_letter(f);
}
static int32_t note_oct(const keyctx_t *k, uint32_t m) { return ((int32_t)m - f_alt(k->f[m % 12u])) / 12 - 1; }

/* ---- names */
static char *name_en(char *p, int32_t f)
{
    static const char *const A[5] = {"♭♭", "♭", "", "♯", "×"};
    *p++ = "CDEFGAB"[f_letter(f)];
    return put(p, A[clampi(f_alt(f), -2, 2) + 2]);
}
static char *name_de(char *p, int32_t f)
{
    static const char *const A[5] = {"eses", "es", "", "is", "isis"};
    uint32_t l = f_letter(f);
    int32_t a = clampi(f_alt(f), -2, 2);
    if (l == 6u && a == -1) return put(p, "B");
    *p++ = "CDEFGAH"[l];
    if ((l == 2u || l == 5u) && a < 0) return put(p, a == -1 ? "s" : l == 2u ? "ses" : "sas");   /* Es, As */
    return put(p, A[a + 2]);
}
/* C2 = C, C3 = c, C4 = c¹, C1 = C, (Helmholtz) */
static char *name_de_oct(char *p, const keyctx_t *k, uint32_t m)
{
    static const char *const S[7] = {",,", ",", "", "", "¹", "²", "³"};
    int32_t o = note_oct(k, m);
    char *q = name_de(p, k->f[m % 12u]);
    if (o >= 3) *p = (char)(*p + 32);
    return put(q, S[clampi(o, 0, 6)]);
}
static char *name_en_oct(char *p, const keyctx_t *k, uint32_t m)
{
    p = name_en(p, k->f[m % 12u]);
    return put_u(p, (uint32_t)clampi(note_oct(k, m), 0, 9));
}
static char *key_de(char *p, const keyctx_t *k)
{
    char *q = name_de(p, k->tonic);
    if (MODES[k->mode].minor) *p = (char)(*p + 32);
    q = put(q, k->mode < 4u ? "-" : " ");
    return put(q, MODES[k->mode].de);
}
static char *key_en(char *p, const keyctx_t *k) { p = name_en(p, k->tonic); p = put(p, " "); return put(p, MODES[k->mode].en); }

/* ---- the slide: a row of the table is a partial; its note in 1st position, then a semitone lower each position.
 * With the F attachment (Quartventil) two more: the tubing in F, six positions long. */
typedef struct { uint8_t m, partial, valve; } prow_t;
static const prow_t PROWS[13] = {{77, 12, 0}, {74, 10, 0}, {72, 9, 0}, {70, 8, 0}, {68, 7, 0}, {65, 6, 0}, {62, 5, 0}, {58, 4, 0},
                                 {53, 3, 0}, {48, 3, 1}, {46, 2, 0}, {41, 2, 1}, {34, 1, 0}};
/* can m be played on row r? its position 1..7, else 0. The 7th partial is 31 cents flat: the slide goes in a little,
 * so there is none in 1st position */
static uint32_t row_pos(uint32_t r, uint32_t m, uint32_t valve)
{
    const prow_t *w = &PROWS[r];
    uint32_t d = w->m - m;
    if (m > w->m || d > (w->valve ? 5u : 6u) || (w->valve && !valve) || (w->partial == 7u && !d)) return 0;
    return d + 1u;
}
/* the usual position; *row = its row. 0: not on this instrument */
static uint32_t best_pos(uint32_t m, uint32_t valve, uint32_t *row)
{
    uint32_t r, p, best = 0, br = 0, vp = 0, vr = 0;
    for (r = 0; r < 13u; r++) {
        if (!(p = row_pos(r, m, valve))) continue;
        if (PROWS[r].valve) { if (!vp || p < vp) vp = p, vr = r; }
        else if (!best || p < best) best = p, br = r;
    }
    if (vp && (!best || best >= 6u)) best = vp, br = vr;   /* 6th and 7th are what the valve is for */
    if (row) *row = br;
    return best;
}
/* the row for a given position (an etude asks for an alternate one) */
static uint32_t row_for(uint32_t m, uint32_t pos, uint32_t valve)
{
    uint32_t r;
    for (r = 0; r < 13u; r++)
        if (row_pos(r, m, valve) == pos) return r;
    return 0;
}
