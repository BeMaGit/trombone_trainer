/* SPDX-License-Identifier: GPL-3.0-only */
/* The etudes and the notation.
 *
 * An etude is a line of text. A token is a pitch, a length and marks:
 *   pitch   1..7 a degree of the chosen key (', in front: an octave up / down; # b in front: altered), or a written
 *           note (Bb2, F#3, C4 = middle C) for the etudes that belong to fixed slide positions; r a rest
 *   length  w h q e s (whole .. sixteenth), t an eighth of a triplet; . behind it: dotted
 *   marks   ~ slurred to the next, _ glissando to the next, ^ staccato, > accent, /n in position n
 * Bars are not written: tests/check.sh proves that every one is full. Some etudes are made by a function instead. */
#pragma once

typedef struct { const char *de, *en; uint8_t cat, level, bar, bpm, fixed; const char *s; void (*make)(uint32_t); uint32_t arg; } etude_t;   /* bar: quarters */

static keyctx_t K, EK;                          /* the player's key; the key the loaded etude is written in */
static uint32_t et_cur, et_valve;
static uint32_t rnd_s = 0x1234567u;
static uint32_t rnd(uint32_t n) { rnd_s ^= rnd_s << 13; rnd_s ^= rnd_s >> 17; rnd_s ^= rnd_s << 5; return (rnd_s >> 8) % n; }

static uint32_t mk_t;                           /* while an etude is made: the time so far */
static void add(uint32_t m, uint32_t dur, uint32_t fl, uint32_t pos)
{
    ev_t *e = &ev[ev_n];
    if (ev_n >= MAXEV) return;
    e->t = (uint16_t)mk_t; e->dur = (uint16_t)dur; e->m = (uint8_t)m; e->fl = (uint8_t)fl; e->pos = (uint8_t)pos;
    e->hit = 0;
    mk_t += dur;
    ev_n++;
}
static const uint8_t LET_PC[7] = {0, 2, 4, 5, 7, 9, 11};
static uint32_t deg_note(int32_t d)             /* a degree (0 = the tonic, 7 an octave up) in 7-note terms, tonic at 60 */
{
    static const uint8_t PAR[NMODE] = {0, 1, 2, 3, 4, 5, 0, 1, 1, 0};   /* the 7-note scale behind a pentatonic one */
    const kmode_t *m = &MODES[PAR[K.mode]];
    int32_t o = (d + 70) / 7 - 10, i = d - o * 7;
    return (uint32_t)(60 + 12 * o + (int32_t)f_pc(m->f[i]));
}

static void parse(const char *s)
{
    while (*s) {
        uint32_t m = 0, fl = 0, pos = 0, dur = 24;
        int32_t oct = 0, alt = 0;
        while (*s == ' ' || *s == '|') s++;
        if (!*s) break;
        for (;; s++) {
            if (*s == '\'') oct++;
            else if (*s == ',') oct--;
            else if (*s == '#') alt++;
            else if (*s == 'b') alt--;
            else break;
        }
        if (*s == 'r') s++;
        else if (*s >= '1' && *s <= '7') m = (uint32_t)((int32_t)deg_note(*s++ - '1' + 7 * oct) + alt);
        else {
            static const uint8_t L[7] = {5, 6, 0, 1, 2, 3, 4};      /* A..G -> C = 0 */
            int32_t pc = LET_PC[L[*s++ - 'A']];
            if (*s == 'b') pc--, s++;
            else if (*s == '#') pc++, s++;
            m = (uint32_t)(pc + 12 * (*s++ - '0' + 1));
        }
        switch (*s++) {
        case 'w': dur = 96; break;
        case 'h': dur = 48; break;
        case 'q': dur = 24; break;
        case 'e': dur = 12; break;
        case 's': dur = 6; break;
        case 't': dur = 8; fl = F_TRIP; break;
        }
        if (*s == '.') dur += dur / 2u, s++;
        for (; *s && *s != ' ' && *s != '|'; s++)
            switch (*s) {
            case '~': fl |= F_SLUR; break;
            case '_': fl |= F_GLISS; break;
            case '^': fl |= F_STAC; break;
            case '>': fl |= F_ACC; break;
            case '/': pos = (uint32_t)(*++s - '0'); break;
            }
        add(m, dur, fl, pos);
    }
}

/* ---- etudes made by a function */
static uint32_t mk_bar;                         /* ticks a bar */
static void finish(uint32_t m)                  /* fills the bar and ends on a long note */
{
    uint32_t left = (mk_bar - mk_t % mk_bar) % mk_bar;
    if (left % 24u) { add(0, left % 24u, left % 24u == 8u ? F_TRIP : 0, 0); left -= left % 24u; }
    if (left == 24u) { add(0, 24, 0, 0); left = 0; }
    add(m, left ? left : mk_bar, 0, 0);
}
static void mk_long(uint32_t a)                 /* long tones, a semitone (a position) lower each time */
{
    uint32_t p;
    (void)a;
    for (p = 0; p < 7u; p++) { add(53u - p, 72, 0, p + 1u); add(0, 24, 0, 0); }
    for (p = 0; p < 7u; p++) { add(46u - p, 72, 0, p + 1u); add(0, 24, 0, 0); }
}
static void mk_chrom_nb(uint32_t a)             /* F E F, F Es F, ... to 7th position and back */
{
    uint32_t p;
    for (p = 1; p < 7u; p++) { add(a, 24, F_SLUR, 1); add(a - p, 24, F_SLUR, p + 1u); add(a, 48, 0, 1); }
    add(a, 96, 0, 1);
}
/* lip slurs: a figure over the partials of one position, then the next position. a: which figure */
static void mk_slur(uint32_t a)
{
    static const uint8_t F0[] = {58, 48, 53, 48, 58, 96, 0};
    static const uint8_t F1[] = {58, 24, 62, 24, 58, 24, 53, 24, 58, 96, 0};
    static const uint8_t F2[] = {53, 12, 58, 12, 62, 12, 65, 12, 62, 12, 58, 12, 62, 12, 58, 12, 53, 96, 0};
    static const uint8_t F3[] = {46, 12, 53, 12, 58, 12, 62, 12, 65, 12, 62, 12, 58, 12, 53, 12, 46, 96, 0};
    static const uint8_t *const F[4] = {F0, F1, F2, F3};
    uint32_t p;
    for (p = 0; p < 7u; p++) {
        const uint8_t *f = F[a & 3u];
        for (; *f; f += 2) add(f[0] - p, f[1], f[2] ? F_SLUR : 0, p + 1u);
    }
}
static void mk_low(uint32_t a)
{
    uint32_t p;
    (void)a;
    for (p = 0; p < 7u; p++) { add(46, 48, F_SLUR, 1); add(46u - p, 48, 0, p + 1u); }
    for (p = 0; p < 4u; p++) { add(46u - p, 48, 0, p + 1u); add(34u - p, 48, 0, p + 1u); }
    add(46, 96, 0, 1);
}
static void mk_chrom(uint32_t a)                /* chromatic, an octave from a */
{
    uint32_t i;
    for (i = 0; i <= 12u; i++) add(a + i, 12, 0, 0);
    for (i = 12; i--;) add(a + i, 12, 0, 0);
    finish(a);
}
static void mk_scale(uint32_t a)                /* the chosen scale over a & 15 octaves, a >> 4: ticks a note */
{
    uint32_t n = a & 15u, d = a >> 4, i;
    for (i = 0; i <= 12u * n; i++) if (K.mask >> ((f_pc(K.tonic) + i) % 12u) & 1u) add(60 + i, d, 0, 0);
    for (i = 12u * n; i-- > 1u;) if (K.mask >> ((f_pc(K.tonic) + i) % 12u) & 1u) add(60 + i, d, 0, 0);
    finish(60);
}
static void mk_random(uint32_t a)               /* sight-reading: eight bars in the key, 0 easy .. 2 hard */
{
    static const uint8_t R0[4][5] = {{48, 48}, {24, 24, 48}, {48, 24, 24}, {24, 24, 24, 24}};
    static const uint8_t R1[6][8] = {{24, 24, 24, 24}, {24, 12, 12, 48}, {12, 12, 24, 24, 24}, {36, 12, 24, 24}, {48, 12, 12, 24}, {24, 24, 12, 12, 24}};
    static const uint8_t R2[6][9] = {{36, 12, 12, 12, 24}, {12, 24, 12, 24, 24}, {18, 6, 24, 18, 6, 24}, {12, 12, 12, 12, 24, 24}, {24, 6, 6, 6, 6, 24, 24}, {12, 24, 24, 24, 12}};
    int32_t d = 0, step, top = a ? 9 : 5;
    uint32_t b, i;
    for (b = 0; b < 7u; b++) {
        const uint8_t *r = a == 0u ? R0[rnd(4)] : a == 1u ? R1[rnd(6)] : R2[rnd(6)];
        uint32_t t = 0;
        for (i = 0; t < 96u; i++) {
            uint32_t rest = a && r[i] == 24u && t && rnd(9) == 0u;
            add(rest ? 0 : deg_note(d), r[i], 0, 0);
            t += r[i];
            step = (int32_t)rnd(a == 2u ? 9 : a ? 7 : 5) - (a == 2u ? 4 : a ? 3 : 2);
            if (!step) step = rnd(2) ? 1 : -1;
            if (d + step > top || d + step < (a ? -4 : -2)) step = -step;
            d += step;
        }
    }
    add(deg_note(d >= 4 ? 7 : 0), 96, 0, 0);
}

static const char *const CAT_DE[] = {"Einspielen", "Zuglagen", "Technik", "Stücke", "Blattspiel"};
static const char *const CAT_EN[] = {"Warm-up", "Positions", "Technique", "Pieces", "Reading"};
#define NCAT 5u
#define BB (-2)
static const etude_t ET[] = {
    /* warm-up: fixed notes, by the slide */
    {"Lange Töne", "Long tones", 0, 1, 4, 60, 1, 0, mk_long, 0},
    {"Nachbartöne ab F", "Neighbours from F", 0, 1, 4, 72, 1, 0, mk_chrom_nb, 53},
    {"Nachbartöne ab B", "Neighbours from B♭", 0, 1, 4, 72, 1, 0, mk_chrom_nb, 58},
    {"Naturtöne 1", "Lip slurs 1", 0, 1, 4, 72, 1, 0, mk_slur, 0},
    {"Naturtöne 2", "Lip slurs 2", 0, 2, 4, 80, 1, 0, mk_slur, 1},
    {"Naturtöne 3", "Lip slurs 3", 0, 2, 4, 76, 1, 0, mk_slur, 2},
    {"Naturtöne 4", "Lip slurs 4", 0, 3, 4, 80, 1, 0, mk_slur, 3},
    {"Tiefe Lage, Pedaltöne", "Low range, pedals", 0, 3, 4, 66, 1, 0, mk_low, 0},
    /* positions */
    {"1. bis 3. Zug", "1st to 3rd position", 1, 1, 4, 72, 1,
     "Bb3q A3q Ab3q A3q | Bb3q Ab3q Bb3h | F3q E3q Eb3q E3q | F3q Eb3q F3h | D4q Db4q C4q Db4q | D4q C4q Bb3h | F3q Ab3q C4q A3q | Bb3w", 0, 0},
    {"1. bis 4. Zug", "1st to 4th position", 1, 1, 4, 76, 1,
     "F3q D3q F3q D3q | Eb3q D3q Eb3q F3q | Bb3q G3q Bb3q G3q | Ab3q G3q A3q Bb3q | D4q B3q C4q B3q | Bb3q G3q F3h | D3q F3q G3q Bb3q | Bb3w", 0, 0},
    {"Weite Wege 1–6", "Wide shifts 1–6", 1, 2, 4, 80, 1,
     "F3q C3q F3q C3q | Eb3q Db3q D3q C3q | Bb2q C3q D3q F3q | Eb3q C3q F3h | Bb3q Gb3q Bb3q Gb3q | G3q C3q F3h | C3q Eb3q C3q F3q | Bb2w", 0, 0},
    {"6. und 7. Zug", "6th and 7th position", 1, 2, 4, 66, 1,
     "C3q B2q C3q B2q | F3q B2q F3q C3q | Bb2q B2q C3q B2q | F2q E2q F2q E2q | Bb2q F2q Bb2q E2q | F2q C3q F2h | B2q C3q Db3q C3q | Bb2w", 0, 0},
    {"Wechsellagen", "Alternate positions", 1, 3, 4, 69, 1,
     "Bb3q/1 Bb3q/5 Bb3q/1 Bb3q/5 | C4q/3 Bb3q/5 C4q/3 D4q/4 | F3q/1 F3q/6 F3q/1 F3q/6 | Eb3q/3 F3q/6 Eb3q/3 D3q/4 | D4q/1 D4q/4 C4q/3 D4q/4 | "
     "F4q/1 F4q/4 F4q/6 F4q/1 | A3q/2 A3q/6 Bb3q/5 C4q/3 | Bb3w/1", 0, 0},
    {"Glissando", "Glissando", 1, 2, 4, 72, 1,
     "Bb3h/1_ E3h/7 | E3h/7_ Bb3h/1 | F3h/1_ C3h/6 | C3h/6_ F3h/1 | D4h/1_ A3h/6 | A3h/6_ D4h/1 | Bb2h/1_ F2h/6 | F2h/6_ Bb2h/1 | Bb3h/1_ Gb3h/5 | Bb3w/1", 0, 0},
    {"Chromatisch B–b", "Chromatic B♭–B♭", 1, 2, 4, 80, 1, 0, mk_chrom, 46},
    {"Chromatisch F–f", "Chromatic F–F", 1, 3, 4, 84, 1, 0, mk_chrom, 53},
    /* technique: in the chosen key */
    {"Tonleiter, 1 Oktave", "Scale, 1 octave", 2, 1, 4, 80, 0, 0, mk_scale, 24u << 4 | 1u},
    {"Tonleiter in Achteln", "Scale in eighths", 2, 2, 4, 80, 0, 0, mk_scale, 12u << 4 | 1u},
    {"Tonleiter, 2 Oktaven", "Scale, 2 octaves", 2, 3, 4, 76, 0, 0, mk_scale, 12u << 4 | 2u},
    {"Terzen", "Thirds", 2, 2, 4, 72, 0,
     "1e 3e 2e 4e 3e 5e 4e 6e | 5e 7e 6e '1e 7e '2e '1q | '1e 6e 7e 5e 6e 4e 5e 3e | 4e 2e 3e 1e 2e ,7e 1q", 0, 0},
    {"Dreiklänge", "Arpeggios", 2, 2, 4, 80, 0,
     "1q 3q 5q '1q | 5q 3q 1h | 4q 6q '1q 6q | 5q 7q '2q 7q | '1q 5q 3q 5q | 1w", 0, 0},
    {"Legato", "Legato", 2, 1, 4, 72, 0,
     "1q~ 2q~ 3q~ 2q | 3q~ 4q~ 5q~ 4q | 5q~ 6q~ 7q~ 6q | '1h~ 5h | '1q~ 7q~ 6q~ 5q | 4q~ 3q~ 2q~ 3q | 1w", 0, 0},
    {"Staccato", "Staccato", 2, 1, 4, 92, 0,
     "1e^ 1e^ 2e^ 2e^ 3e^ 3e^ 4e^ 4e^ | 5e^ 5e^ 4e^ 4e^ 3q^ 1q^ | 5e^ 6e^ 7e^ '1e^ 7e^ 6e^ 5q^ | 4e^ 5e^ 3e^ 4e^ 2q^ 5q^ | 1q^ 3q^ 1h", 0, 0},
    {"Punktiert", "Dotted rhythm", 2, 2, 4, 84, 0,
     "1e. 2s 3e. 4s 5e. 6s 5q | 4e. 5s 3e. 4s 2q 5q | '1e. 7s 6e. 5s 4e. 3s 2q | 1q. 2e 1h", 0, 0},
    {"Synkopen", "Syncopation", 2, 2, 4, 96, 0,
     "1e 2q 3e 4e 5q 4e | 3e 5q 3e 2h | 4e 6q 4e 5e '1q 5e | 4e 3q 2e 1h", 0, 0},
    {"Triolenzunge", "Triple tonguing", 2, 3, 4, 88, 0,
     "1t 1t 1t 2t 2t 2t 3t 3t 3t 4q | 5t 5t 5t 4t 4t 4t 3t 3t 3t 2q | 1t 2t 3t 2t 3t 4t 3t 4t 5t 4t 5t 6t | 5t 4t 3t 4t 3t 2t 1h", 0, 0},
    {"Doppelzunge", "Double tonguing", 2, 3, 4, 80, 0,
     "1s 1s 1s 1s 2s 2s 2s 2s 3s 3s 3s 3s 4q | 5s 5s 5s 5s 4s 4s 4s 4s 3s 3s 3s 3s 2q | 1s 2s 3s 4s 5s 4s 3s 2s 1s 2s 3s 4s 5q | 1s 1s 1s 1s 1s 1s 1s 1s 1h", 0, 0},
    {"Quinten & Oktaven", "Fifths & octaves", 2, 2, 4, 76, 0,
     "1h 5h | 1h '1h | 2h 6h | 2h '2h | 3q 7q 6q 5q | '1h 1h | 5h ,5h | 1w", 0, 0},
    /* pieces */
    {"Choral", "Chorale", 3, 1, 4, 69, 0,
     "1h 2h | 3h 4h | 5h 6h | 5w | 6h 5h | 4h 3h | 2h 3h | 2w | 3h 4h | 5h '1h | 7h 6h | 5w | 4h 6h | 5h 3h | 2h 5h | 1w", 0, 0},
    {"Posaunenmarsch", "Trombone march", 3, 2, 2, 108, 0,
     "1q> ,5e^ ,5e^ | 1q 3q | 5q> 3e^ 3e^ | 5h | 6q> 5e^ 4e^ | 3q 1q | 2e 4e 3e 2e | 5h | 1q> ,5e^ ,5e^ | 1q 3q | 5q> 3e^ 3e^ | '1h | "
     "7e. 6s 5e 4e | 3q 5q | 4e^ 3e^ 2e^ ,7e^ | 1h", 0, 0},
    {"Walzer", "Waltz", 3, 2, 3, 126, 0,
     "1q~ 3q~ 5q | '1h 5q | 6q~ 5q~ 4q | 3h. | 2q~ 4q~ 6q | 5h 3q | 4q~ 3q~ 2q | 5h. | 1q~ 3q~ 5q | '1h 5q | 6q~ 7q~ '1q | 6h. | "
     "5q~ 3q~ 1q | 2h 4q | 3q~ 2q~ ,7q | 1h.", 0, 0},
    {"Blues-Riff", "Blues riff", 3, 2, 4, 104, 0,
     "1q> b3e 4e b5e 4e b3q | 1q. b7e 5q rq | 1q> b3e 4e b5e 4e b3q | 1h rh | 4q> 5e 6e b7e 6e 5q | 4h rh | 1q> b3e 4e b5e 4e b3q | 1q ,5q 1h", 0, 0},
    {"Ode an die Freude", "Ode to Joy", 3, 1, 4, 100, 0,
     "3q 3q 4q 5q | 5q 4q 3q 2q | 1q 1q 2q 3q | 3q. 2e 2h | 3q 3q 4q 5q | 5q 4q 3q 2q | 1q 1q 2q 3q | 2q. 1e 1h | "
     "2q 2q 3q 1q | 2q 3e 4e 3q 1q | 2q 3e 4e 3q 2q | 1q 2q ,5h | 3q 3q 4q 5q | 5q 4q 3q 2q | 1q 1q 2q 3q | 2q. 1e 1h", 0, 0},
    {"Stille Nacht", "Silent Night", 3, 1, 3, 84, 0,
     "5q. 6e 5q | 3h. | 5q. 6e 5q | 3h. | '2h '2q | 7h. | '1h '1q | 5h. | 6h 6q | '1q. 7e 6q | 5q. 6e 5q | 3h. | 6h 6q | '1q. 7e 6q | 5q. 6e 5q | 3h. | "
     "'2h '2q | '4q. '2e 7q | '1h. | '3h. | '1q 5q 3q | 5q. 4e 2q | 1h.", 0, 0},
    {"Jingle Bells", "Jingle Bells", 3, 1, 4, 120, 0,
     "3q 3q 3h | 3q 3q 3h | 3q 5q 1q. 2e | 3w | 4q 4q 4q. 4e | 4q 3q 3q 3e 3e | 3q 2q 2q 3q | 2h 5h | 3q 3q 3h | 3q 3q 3h | 3q 5q 1q. 2e | 3w | "
     "4q 4q 4q. 4e | 4q 3q 3q 3e 3e | 5q 5q 4q 2q | 1w", 0, 0},
    /* sight-reading: new every time (SAVE) */
    {"Zufall leicht", "Random, easy", 4, 1, 4, 66, 0, 0, mk_random, 0},
    {"Zufall mittel", "Random, medium", 4, 2, 4, 72, 0, 0, mk_random, 1},
    {"Zufall schwer", "Random, hard", 4, 3, 4, 76, 0, 0, mk_random, 2},
};
#define NET (sizeof ET / sizeof ET[0])

/* ---- the clef: the staff step of its bottom line, and where a signature goes (steps from there) */
static uint32_t clef;                           /* 0 bass, 1 tenor, 2 alto */
static const int8_t CLEF0[3] = {18, 22, 24}, CLEFREF[3] = {6, 6, 4};
static const int8_t SIG_FLAT[3][7] = {{2, 5, 1, 4, 0, 3, -1}, {5, 8, 4, 7, 3, 6, 2}, {3, 6, 2, 5, 1, 4, 0}};
static const int8_t SIG_SHARP[3][7] = {{6, 3, 7, 4, 1, 5, 2}, {2, 6, 3, 7, 4, 8, 5}, {7, 4, 8, 5, 2, 6, 3}};

static int32_t sig_alt(int32_t sig, uint32_t letter)    /* what the signature does to a letter */
{
    uint32_t i;
    for (i = 0; i < 7u; i++) if (f_letter((int32_t)i - 1) == letter) break;     /* F C G D A E B */
    return sig > 0 ? (int32_t)i < sig : 7 - (int32_t)i <= -sig ? -1 : 0;
}
static int32_t acc_of(int32_t alt) { return alt == 0 ? 2 : alt == -1 ? 1 : alt == 1 ? 3 : 4; }

static int32_t draw_clef(uint32_t z, int32_t x, int32_t y0, uint32_t c)   /* y0: the bottom line; returns the end x */
{
    uint32_t g = clef ? G_CCLEF : G_BASS;
    mg(z, g, x, y0 - CLEFREF[clef] * (int32_t)MSPACE[z] / 2, c, 0);
    return x + MGLYPH[z][g].w;
}
static int32_t draw_sig(uint32_t z, int32_t x, int32_t y0, int32_t sig, uint32_t c, int32_t room)   /* room: px at most (0: any) */
{
    int32_t i, n = absi(sig);
    uint32_t g = sig < 0 ? G_FLAT : G_SHARP;
    for (i = 0; i < n; i++) {
        mg(z, g, x, y0 - (sig < 0 ? SIG_FLAT : SIG_SHARP)[clef][i] * (int32_t)MSPACE[z] / 2, c, 0);
        x += room && n * MGLYPH[z][g].w > room ? room / n : MGLYPH[z][g].w + (z > 2u ? 1 : 0);
    }
    return x;
}
static void staff_lines(uint32_t z, int32_t x0, int32_t x1, int32_t y0, uint32_t c)
{
    int32_t i;
    for (i = 0; i < 5; i++) box(x0, y0 - i * MSPACE[z], x1 - x0, 1, c);
}
static void ledgers(uint32_t z, int32_t x, int32_t y0, int32_t st, uint32_t c)  /* st: steps above the bottom line */
{
    int32_t i, r = MSPACE[z] * 9 / 10 + 1;
    for (i = -2; i >= st; i -= 2) box(x - r, y0 - i * MSPACE[z] / 2, 2 * r + 1, 1, c);
    for (i = 10; i <= st; i += 2) box(x - r, y0 - i * MSPACE[z] / 2, 2 * r + 1, 1, c);
}

/* ---- the loaded etude */
static uint32_t sc_z = 2;                       /* glyph size: index into MSPACE */
static int32_t sc_total, sc_x0, sc_lo, sc_hi;   /* px; where the music begins; the lowest and highest step */
#define NOTE_GAP 62                             /* the most from one note to the next: three always fit the screen */

static void lay_out(void)
{
    uint32_t i, j, z = sc_z;
    int32_t s = MSPACE[z], x;
    x = 4 + MGLYPH[z][G_BASS].w + s / 2 + absi(EK.sig) * (MGLYPH[z][G_SHARP].w + 1) + s * 5 / 2;   /* clef, signature, time */
    sc_x0 = x;
    x += s;
    for (i = 0; i < ev_n; i++) {
        ev_t *e = &ev[i];
        int32_t w = e->dur <= 6u ? s * 21 / 10 : e->dur <= 8u ? s * 23 / 10 : e->dur <= 12u ? s * 26 / 10 : e->dur <= 24u ? s * 33 / 10 : e->dur <= 48u ? s * 43 / 10 : s * 52 / 10;
        if (!e->m && w > s * 5 / 2) w = s * 5 / 2;
        if (i + 1u < ev_n && ev[i + 1u].acc) w += s * 7 / 10;
        if ((e->t + e->dur) % mk_bar == 0u) w += s;
        e->w = (uint16_t)w;
    }
    for (i = 0; i < ev_n; i = j) {              /* note to note, rests between: not wider than NOTE_GAP */
        int32_t sum = ev[i].w;
        for (j = i + 1u; j < ev_n && !ev[j].m; j++) sum += ev[j].w;
        if (sum > NOTE_GAP) { uint32_t k; for (k = i; k < j; k++) ev[k].w = (uint16_t)(ev[k].w * NOTE_GAP / sum); }
    }
    for (i = 0; i < ev_n; i++) { ev[i].x = (uint16_t)x; x += ev[i].w; }
    sc_total = x + s;
}

static void etude_load(uint32_t n, uint32_t seed)
{
    const etude_t *q = &ET[n];
    int32_t alt[64], best = 0, bd = 9999, o, lo = 127, hi = 0;
    uint32_t i, j, bar = ~0u;
    et_cur = n;
    ev_n = 0;
    mk_t = 0;
    mk_bar = q->bar * 24u;
    rnd_s = seed * 2654435761u | 1u;
    if (q->fixed) key_make(&EK, BB, 0); else EK = K;
    if (q->s) parse(q->s); else q->make(q->arg);
    ev_len = (mk_t + mk_bar - 1u) / mk_bar * mk_bar;
    if (!q->fixed) {                            /* made with the tonic on 60: to where it lies best */
        for (i = 0; i < ev_n; i++) if (ev[i].m) { if (ev[i].m < lo) lo = ev[i].m; if (ev[i].m > hi) hi = ev[i].m; }
        for (o = -36; o <= 12; o++) {
            int32_t mid = (lo + hi) / 2 + o;
            if ((uint32_t)(60 + o) % 12u != f_pc(K.tonic) || lo + o < 40) continue;
            if (absi(mid - 54) < bd) bd = absi(mid - 54), best = o;
        }
        for (i = 0; i < ev_n; i++) if (ev[i].m) ev[i].m = (uint8_t)(ev[i].m + best);
    }
    sc_lo = 99; sc_hi = -99;
    for (i = 0; i < ev_n; i++) {
        ev_t *e = &ev[i];
        int32_t a, st;
        e->acc = 0; e->hit = 0; e->bm = 0; e->row = 0;
        if (e->t / mk_bar != bar) { bar = e->t / mk_bar; for (j = 0; j < 64u; j++) alt[j] = sig_alt(EK.sig, j % 7u); }
        if (!e->m) { e->pos = 0; continue; }
        st = note_step(&EK, e->m, &a);
        e->step = (int8_t)st;
        if (alt[st & 63] != a) { alt[st & 63] = a; e->acc = (int8_t)acc_of(a); }
        if (e->pos) e->row = (uint8_t)row_for(e->m, e->pos, 0);
        else { uint32_t r; e->pos = (uint8_t)best_pos(e->m, et_valve, &r); e->row = (uint8_t)r; }
        if (st < sc_lo) sc_lo = st;
        if (st > sc_hi) sc_hi = st;
        e->up = st - CLEF0[clef] < 4;
    }
    for (i = 0; i < ev_n; i = j) {              /* beams: notes under a quarter within a beat */
        int32_t sum = 0;
        for (j = i; j < ev_n && ev[j].m && ev[j].dur < 24u && ev[j].t / 24u == ev[i].t / 24u; j++) sum += ev[j].step - CLEF0[clef] - 4;
        if (j > i + 1u) {
            uint32_t k;
            for (k = i; k < j; k++) { ev[k].up = sum < 0; ev[k].bm = k == i ? 1 : k + 1u == j ? 3 : 2; }
        }
        if (j == i) j++;
    }
    lay_out();
}

/* the song's place (1/256 ticks) -> px in the score; *cur = the event there */
static int32_t score_x(int32_t pos, uint32_t *cur)
{
    uint32_t i;
    int32_t t = pos >> 8, d;
    if (pos < 0 || !ev_n) { *cur = 0; return ev_n ? ev[0].x : 0; }
    for (i = 0; i + 1u < ev_n && (int32_t)ev[i + 1u].t <= t; i++) {}
    *cur = i;
    d = pos - ((int32_t)ev[i].t << 8);
    if (d > (int32_t)ev[i].dur << 8) d = (int32_t)ev[i].dur << 8;
    return ev[i].x + d / (int32_t)ev[i].dur * ev[i].w / 256;
}
#define CURSOR_X 70
static int32_t score_scroll(int32_t x) { return clampi(x - CURSOR_X, 0, sc_total > 236 ? sc_total - 236 : 0); }

static int32_t score_start(void)                /* before the first note: from the clef, but three notes on the screen */
{
    uint32_t i, n = 0;
    for (i = 0; i < ev_n; i++) if (ev[i].m && ++n == 3u) return clampi((int32_t)ev[i].x - 222, 0, score_scroll(ev[0].x));
    return 0;
}

static void arc(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t h, uint32_t c)  /* a slur; h < 0: above */
{
    int32_t n = x1 - x0, i;
    if (n < 4) return;
    for (i = 0; i <= n; i++) {
        int32_t b = 4 * i * (n - i) * 16 / n * h / n, y = y0 * 16 + (y1 - y0) * i * 16 / n + b;
        pxa(x0 + i, y >> 4, c, (uint32_t)(15 - (y & 15))); pxa(x0 + i, (y >> 4) + 1, c, 15);
        pxa(x0 + i, (y >> 4) + 2, c, (uint32_t)(y & 15));
    }
}

/* the score from px `scroll`, bottom line at y0, in the clip window; cur: the event under the cursor (~0: none) */
static void draw_score(int32_t scroll, int32_t y0, uint32_t cur, uint32_t cline, uint32_t cnote, uint32_t cnow, uint32_t cgood, uint32_t cbad)
{
    uint32_t z = sc_z, i, j;
    int32_t s = MSPACE[z], x, stem = s * 13 / 4, thk = z > 2u ? 2 : 1, bt = s / 2;
    staff_lines(z, 0 - scroll < 0 ? 0 : -scroll, sc_total - scroll, y0, cline);
    if (scroll < sc_x0) {                       /* clef, signature, time */
        x = draw_clef(z, 4 - scroll, y0, cnote) + s / 2;
        x = draw_sig(z, x, y0, EK.sig, cnote, 0) + s / 3;
        mg(z, G_D0 + mk_bar / 24u, x, y0 - 2 * s, cnote, 0);
        mg(z, G_D4, x, y0, cnote, 0);
    }
    for (i = 0; i < ev_n; i++) {
        ev_t *e = &ev[i];
        uint32_t c = i == cur ? cnow : e->hit == 1u ? cgood : e->hit == 2u ? cbad : cnote, hw, g;
        int32_t st, y, sx, ye;
        x = (int32_t)e->x - scroll;
        if (x > 260) break;
        if ((e->t + e->dur) % mk_bar == 0u) {   /* the bar line after it */
            int32_t bx = x + e->w - s * 11 / 10 - (i + 1u < ev_n && ev[i + 1u].acc ? s * 7 / 10 : 0);
            if (i + 1u == ev_n) { box(sc_total - scroll - 7, y0 - 4 * s, 1, 4 * s + 1, cline); box(sc_total - scroll - 4, y0 - 4 * s, 4, 4 * s + 1, cline); }
            else box(bx, y0 - 4 * s, 1, 4 * s + 1, cline);
        }
        if (x < -90) continue;
        if (!e->m) {                            /* a rest */
            uint32_t d = e->dur;
            if (d >= 96u) box(x - s / 2, y0 - 3 * s, s + 2, s / 2, c);
            else if (d >= 48u) box(x - s / 2, y0 - 2 * s - s / 2, s + 2, s / 2, c);
            else { g = d >= 24u ? G_R4 : d >= 8u ? G_R8 : G_R16; mg(z, g, x - MGLYPH[z][g].w / 2, y0 - 2 * s, c, 0); }
            continue;
        }
        st = e->step - CLEF0[clef];
        y = y0 - st * s / 2;
        ledgers(z, x, y0, st, cline);
        g = e->dur >= 96u ? G_WHOLE : e->dur >= 48u ? G_HALF : G_HEAD;
        hw = MGLYPH[z][g].w;
        mg(z, g, x, y, c, 0);
        if (e->acc) {
            uint32_t a = e->acc == 1 ? G_FLAT : e->acc == 2 ? G_NAT : e->acc == 3 ? G_SHARP : G_DSHARP;
            mg(z, a, x - (int32_t)hw / 2 - MGLYPH[z][a].w - 1, y, c, 0);
        }
        if (e->dur == 72u || e->dur == 36u || e->dur == 18u || e->dur == 144u)
            disc(x + (int32_t)hw / 2 + s / 3 + 1, st & 1 ? y : y - s / 2, z > 2u ? 2 : 1, c);
        sx = e->up ? x + (int32_t)hw / 2 - thk : x - (int32_t)hw / 2;
        ye = e->up ? y - stem : y + stem;
        if (e->bm == 1u) {                      /* a beam: level, past the outermost head */
            ye = e->up ? 9999 : -9999;
            for (j = i; ; j++) {
                int32_t yy = y0 - (ev[j].step - CLEF0[clef]) * s / 2 + (e->up ? -stem : stem);
                if (e->up ? yy < ye : yy > ye) ye = yy;
                if (ev[j].bm == 3u) break;
            }
            for (j = i; ; j++) {
                ev[j].beam_y = (uint8_t)clampi(ye + 60, 0, 255);
                if (ev[j].bm == 3u) break;
            }
            {
                int32_t x1 = (int32_t)ev[j].x - scroll + (sx - x), xa, yy = e->up ? ye : ye - bt + 1;
                box(sx, yy, x1 - sx + thk, bt, cnote);
                for (; ; j--) {                 /* the second beam: between sixteenths, a stub beside a dotted eighth */
                    if (ev[j].dur <= 6u) {
                        xa = (int32_t)ev[j].x - scroll + (sx - x);
                        yy = e->up ? ye + bt * 3 / 2 + 1 : ye - bt * 5 / 2;
                        if (j > i && ev[j - 1u].dur <= 6u) box((int32_t)ev[j - 1u].x - scroll + (sx - x), yy, ev[j].x - ev[j - 1u].x + thk, bt, cnote);
                        else if (j > i) box(xa - s, yy, s + thk, bt, cnote);
                        else if (ev[j + 1u].dur > 6u) box(xa, yy, s, bt, cnote);
                    }
                    if (j == i) break;
                }
                if (e->fl & F_TRIP) txc((sx + x1) / 2 - 10, e->up ? ye - 15 : ye + 1, 20, &F13, "3", cnote);
            }
        }
        if (e->bm) ye = (int32_t)e->beam_y - 60;
        if (e->dur < 96u) {
            box(sx, e->up ? ye : y, thk, absi(ye - y) + 1, c);
            if (!e->bm && e->dur < 24u && e->dur != 16u) mg(z, e->dur <= 6u ? G_FLAG16 : G_FLAG8, sx, ye, c, !e->up);
        }
        if (e->fl & F_STAC) disc(x, e->up ? y + s : y - s, z > 2u ? 2 : 1, c);
        if (e->fl & F_ACC) {
            int32_t ay = (e->up ? y + s : y - s) + (e->up ? s / 2 : -s / 2);
            thick(x - s / 2, ay - s / 3, x + s / 2, ay, thk, c); thick(x - s / 2, ay + s / 3, x + s / 2, ay, thk, c);
        }
        if ((e->fl & (F_SLUR | F_GLISS)) && i + 1u < ev_n) {
            const ev_t *n = e + 1;
            int32_t x1 = (int32_t)n->x - scroll, y1 = y0 - (n->step - CLEF0[clef]) * s / 2;
            if (e->fl & F_GLISS) thick(x + s, y + (y1 - y) / 8, x1 - s - (n->acc ? s / 2 : 0), y1 - (y1 - y) / 8, thk, cnow);
            else if (!i || !(e[-1].fl & F_SLUR)) {      /* one arc over the whole group, on the side of the heads */
                int32_t ex = y, up = 0;
                for (j = i; j < ev_n; j++) up += ev[j].up ? 1 : -1, n = &ev[j], j = ev[j].fl & F_SLUR ? j : ev_n;
                for (j = i; &ev[j] <= n; j++) {
                    int32_t yy = y0 - (ev[j].step - CLEF0[clef]) * s / 2;
                    if (up >= 0 ? yy > ex : yy < ex) ex = yy;
                }
                x1 = (int32_t)n->x - scroll; y1 = y0 - (n->step - CLEF0[clef]) * s / 2;
                {
                    int32_t o = up >= 0 ? s : -s - 1, mid = (y + y1) / 2, h = (up >= 0 ? ex - mid : mid - ex) + s / 2 + 2;
                    arc(x, y + o, x1, y1 + o, up >= 0 ? h : -h, cline);
                }
            }
        }
    }
}
