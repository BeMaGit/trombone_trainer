/* SPDX-License-Identifier: GPL-3.0-only */
/* The sound, all of it in the audio ISR: a trombone from wavetables (brighter as it gets louder, with a slide that
 * glides), the drone, the click, a small hall; the keys, read here so that a redraw never delays a note; and the
 * player that runs an etude on the clock's ticks. */
#pragma once

/* ---- what the main loop sets */
static volatile uint32_t snd_kind;              /* 0 trombone, 1 soft, 2 mute, 3 sine */
static volatile uint32_t snd_hall = 40;         /* 0..100 */
static volatile uint32_t snd_tune = 65536;      /* A4 / 440, Q16 */
static volatile uint32_t snd_click = 70, snd_drone = 40, snd_gliss = 1;
static volatile uint32_t drone_on, drone_note[2];
static volatile uint32_t key_base = 41, key_mute;   /* the note of the lowest key; 1: the keys answer the quiz, no sound */
static volatile uint32_t midi_note_in;          /* the note held by MIDI, 0 = none */
static volatile uint32_t pv_note, pv_frames;    /* play this note this long (the quiz) */
/* the metronome: ticks a beat, beats a bar, ticks a subdivision */
static volatile uint32_t mt_beat = 24, mt_bar = 4, mt_sub = 24;

/* ---- what it tells */
static volatile uint32_t user_note, user_on;    /* the note the player sounds; 1 while it does */
static volatile uint32_t kq_w;                  /* notes struck (a ring): the note and the song tick then */
static uint32_t kq_r;
static volatile struct { uint8_t m; int32_t tick; } kq[16];
static volatile uint32_t et_note;               /* the etude's note sounding now (0 none) */

/* ---- the etude (score.h fills it while nothing plays) */
typedef struct {
    uint16_t t, dur;                            /* ticks, 24 a quarter */
    uint16_t x, w;                              /* where it stands (score.h) */
    uint8_t m, fl, pos, row;                    /* MIDI note (0: a rest), flags, position, table row */
    int8_t step, acc;                           /* staff step; the sign to draw: 0 none, 1 flat, 2 natural, 3 sharp, 4 double sharp */
    uint8_t hit, up, bm, beam_y;                /* 1 right, 2 missed; stem up; beam: 1 first, 2 inside, 3 last */
} ev_t;
#define MAXEV 420u
static ev_t ev[MAXEV];
static uint32_t ev_n, ev_len;                   /* events, length in ticks (whole bars) */
enum { F_SLUR = 1, F_STAC = 2, F_ACC = 4, F_GLISS = 8, F_TRIP = 16 };
static volatile uint32_t seq_on, seq_snd, seq_loop, seq_cin, seq_done, seq_loops;   /* cin: ticks of count-in */
static uint32_t seq_i, seq_base, seq_off;       /* the ISR's: next event, the loop's start, when the note ends */

/* ---- voices: 0 the player, 1 the etude, 2 3 the drone */
typedef struct {
    int32_t cur, tgt, rate;                     /* pitch in 1/4096 semitone; the glide a control block */
    int32_t env, amp, acc, vib;                 /* envelope Q15, the gain reached, the attack's edge, vibrato depth */
    uint32_t ph, vph, gate, age;
} sv_t;
static sv_t sv[4];

static int32_t sine(uint32_t ph) { return WAVE[WAVE_SINE * 1024u + (ph >> 22)] * 3; }   /* +-29500 */

static void sv_on(sv_t *v, uint32_t m, uint32_t legato, uint32_t glide)   /* glide: control blocks (0.73 ms) */
{
    v->tgt = (int32_t)(m << 12);
    if (legato && v->gate && v->env > 3000) {
        int32_t d = v->tgt - v->cur;
        glide = glide ? glide : 26u;            /* a slur: the slide's way takes ~19 ms */
        v->rate = absi(d) / (int32_t)glide + 1;
        if (glide <= 26u) v->env -= v->env >> 2;
    } else {
        v->cur = v->tgt - 900;                  /* the lips find the note from a little below */
        v->rate = 18;
        v->acc = 32767;
        v->age = 0;
        v->vib = 0;
    }
    v->gate = 1;
}

static uint32_t sv_inc(int32_t p)               /* 1/4096 semitone -> phase step */
{
    uint32_t n, up;
    p = clampi(p, 12 << 12, 126 << 12);
    n = (uint32_t)p >> 12;                      /* INC_TOP: MIDI 116..127 */
    up = (127u - n) / 12u;
    n = INC_TOP[n + 12u * up - 116u] >> up;
    n = (uint32_t)(((uint64_t)n * pitch_q16(p & 4095)) >> 16);
    return (uint32_t)(((uint64_t)n * snd_tune) >> 16);
}

#define CB 32u
static void sv_block(sv_t *v, int32_t *mix, int32_t *send, int32_t gain, uint32_t drone)
{
    uint32_t note, b0, i, ph = v->ph, inc, kind = drone ? 1u : snd_kind;
    int32_t target, da, amp, br, fr;
    const int16_t *a, *b;
    if (!v->gate && v->env < 40) { v->env = v->amp = 0; return; }
    if (v->cur < v->tgt) { v->cur += v->rate; if (v->cur > v->tgt) v->cur = v->tgt; }
    else if (v->cur > v->tgt) { v->cur -= v->rate; if (v->cur < v->tgt) v->cur = v->tgt; }
    v->age++;
    if (v->gate) {
        int32_t top = drone ? 30000 : v->age < 220u ? 32700 : 28500;
        if (v->env < top) { v->env += drone ? 60 : 1100; if (v->env > top) v->env = top; }
        else v->env -= (v->env - top) >> 5;
        if (v->age > 700u && v->vib < 420 && !drone) v->vib++;      /* after half a second a gentle vibrato */
    } else v->env -= drone ? (v->env >> 8) + 1 : (v->env >> 5) + 8;
    v->acc -= (v->acc >> 5) + 1;
    if (v->acc < 0) v->acc = 0;
    if (v->env < 0) v->env = 0;
    v->vph += 15900000u;                        /* 5.1 Hz */
    inc = sv_inc(v->cur + ((sine(v->vph) * v->vib) >> 15));
    note = (uint32_t)v->cur >> 12;
    b0 = note < 48u ? 0u : note < 62u ? 1u : note < 78u ? 2u : 3u;
    if (kind == 0u) br = 40 + ((v->env * 620) >> 15) + ((v->acc * 260) >> 15);
    else br = 10 + ((v->env * 260) >> 15);
    br = clampi(br, 0, 1023);                   /* 0..4 tables, Q8 */
    a = &WAVE[(b0 * 5u + ((uint32_t)br >> 8)) * 1024u];
    b = a + 1024;
    fr = br & 255;
    if (kind == 2u) { a = b = &WAVE[(WAVE_MUTE + b0) * 1024u]; }
    if (kind == 3u) { a = b = &WAVE[WAVE_SINE * 1024u]; }
    target = (int32_t)(((int64_t)v->env * v->env) >> 15);
    target = (target * gain) >> 15;
    amp = v->amp << 5;
    da = target - v->amp;                       /* (32 frames: << 5) */
    v->amp = target;
    for (i = 0; i < CB; i++) {
        uint32_t k = ph >> 22, k1 = (k + 1u) & 1023u;
        int32_t f = (int32_t)(ph >> 12 & 1023u), x, y, s;
        x = a[k] + (((a[k1] - a[k]) * f) >> 10);
        y = b[k] + (((b[k1] - b[k]) * f) >> 10);
        x += ((y - x) * fr) >> 8;
        amp += da;
        s = (x * (amp >> 5)) >> 15;
        mix[i] += s;
        send[i] += s;
        ph += inc;
    }
    v->ph = ph;
}

/* ---- the hall: four combs, two allpasses */
#define HL (1557u + 1617u + 1491u + 1422u + 225u + 556u)
static int16_t hall_buf[HL] __attribute__((section(".pool")));
static const uint16_t HN[6] = {1557, 1617, 1491, 1422, 225, 556};
static uint32_t hp[6];
static int32_t hlp[4];
static int32_t sat16(int32_t v) { return clampi(v, -32767, 32767); }
static void hall(const int32_t *in, int32_t *l, int32_t *r, uint32_t wet)
{
    uint32_t i, c;
    for (i = 0; i < CB; i++) {
        int16_t *b = hall_buf;
        int32_t x = in[i] >> 2, o[4], y, d;
        for (c = 0; c < 4u; c++) {
            d = b[hp[c]];
            hlp[c] += ((d - hlp[c]) * 19000) >> 15;
            b[hp[c]] = (int16_t)sat16(x + ((hlp[c] * 26800) >> 15));
            if (++hp[c] >= HN[c]) hp[c] = 0;
            b += HN[c];
            o[c] = d;
        }
        y = (o[0] + o[1] + o[2] + o[3]) >> 1;
        for (; c < 6u; c++) {
            d = b[hp[c]];
            x = sat16(y + (d >> 1));
            b[hp[c]] = (int16_t)x;
            y = d - (x >> 1);
            if (++hp[c] >= HN[c]) hp[c] = 0;
            b += HN[c];
        }
        x = (o[0] - o[1] + o[2] - o[3]) >> 2;
        l[i] += ((y + x) * (int32_t)wet) >> 7;
        r[i] += ((y - x) * (int32_t)wet) >> 7;
    }
}

/* ---- the click */
static uint32_t ck_wait, ck_ph, ck_inc;
static int32_t ck_amp;
static void click(uint32_t ofs, uint32_t kind)  /* 0 the bar, 1 a beat, 2 between */
{
    static const uint32_t INC[3] = {233740360u, 155826907u, 116870180u};   /* 2.4, 1.6, 1.2 kHz */
    static const int32_t AMP[3] = {30000, 22000, 9000};
    ck_wait = ofs;
    ck_ph = 0;
    ck_inc = INC[kind];
    ck_amp = (AMP[kind] * (int32_t)snd_click / 100) << 8;
}

/* ---- the clock's ticks: the click, and the etude */
static void app_tick(uint32_t tick, uint32_t ofs)
{
    uint32_t bar = mt_beat * mt_bar;
    if (tick % bar == 0u) click(ofs, 0);
    else if (tick % bar % mt_beat == 0u) click(ofs, 1);
    else if (tick % bar % mt_beat % mt_sub == 0u && !seq_on) click(ofs, 2);
    if (!seq_on) return;
    if (tick == 0u) { seq_i = 0; seq_base = seq_cin; seq_off = 0; }
    if (seq_off && tick >= seq_off) { sv[1].gate = 0; seq_off = 0; }
    if (tick < seq_base) return;
    if (tick - seq_base >= ev_len) {
        if (!seq_loop) { seq_done = 1; seq_on = 0; sv[1].gate = 0; et_note = 0; clk_req = 2; return; }
        seq_base += ev_len;
        seq_i = 0;
        seq_loops++;
    }
    if (seq_i < ev_n && tick - seq_base >= ev[seq_i].t) {
        const ev_t *e = &ev[seq_i], *q = seq_i ? e - 1 : 0;
        et_note = e->m;
        if (e->m && seq_snd) {
            uint32_t leg = q && q->m && (q->fl & (F_SLUR | F_GLISS)), g = 0;
            if (leg && q->fl & F_GLISS) g = 340u;                   /* a quarter of a second under way */
            sv_on(&sv[1], e->m, leg, g);
            if (e->fl & F_ACC) sv[1].acc = 65535;
            seq_off = tick + e->dur;
            if (e->fl & F_STAC) seq_off = tick + (e->dur + 1u) / 2u;
            else if (!(e->fl & (F_SLUR | F_GLISS))) seq_off -= e->dur >= 16u ? 2u : 1u;
            else seq_off++;                     /* (the next note takes over) */
        }
        seq_i++;
    }
}

/* the song's place now, in 1/256 ticks from its first note (negative: the count-in) */
static int32_t song_pos(void)
{
    int32_t t;
    fm1_irq_off();
    t = (int32_t)((clk_tick - clk_tick_in) * 256u);
    if (clk_q) t += (int32_t)(clk_beat_cnt * 6144u / clk_q);
    t -= (int32_t)((clk_req || !clk_tick ? seq_cin : seq_base) * 256u);
    fm1_irq_on();
    return t;
}

/* ---- the keys: one voice, the last key wins; keys held together are slurred (and glide on the slide when both notes
 * lie on the same partial) */
static uint32_t uk_prev, uk_cur;                /* keys held; the key that sounds + 1 (28: MIDI) */
static uint8_t uk_note[28];
static uint32_t same_partial(uint32_t a, uint32_t b)
{
    uint32_t r;
    for (r = 0; r < 13u; r++) if (row_pos(r, a, 1) && row_pos(r, b, 1)) return 1;
    return 0;
}
static void user_play(uint32_t m, uint32_t struck)
{
    static const uint16_t G[4] = {0, 80, 200, 480};
    uint32_t leg = sv[0].gate, g = snd_gliss & 3u;
    if (!key_mute)
        sv_on(&sv[0], m, leg, g && same_partial((uint32_t)sv[0].tgt >> 12, m) ? G[g] : 0u);
    user_note = m;
    user_on = 1;
    if (struck) {
        uint32_t w = kq_w;
        kq[w & 15u].m = (uint8_t)m;
        kq[w & 15u].tick = (int32_t)clk_tick - (int32_t)seq_base;
        kq_w = w + 1u;
    }
}
static void user_keys(void)
{
    static uint32_t min_prev;
    uint32_t keys = fm1_in.notes & 0x7FFFFFFu, down = keys & ~uk_prev, k, mi = midi_note_in;
    uk_prev = keys;
    for (k = 0; k < 27u; k++)
        if (down >> k & 1u) { uk_note[k] = (uint8_t)(key_base + k); uk_cur = k + 1u; user_play(uk_note[k], 1); }
    if (mi != min_prev) {
        min_prev = mi;
        if (mi) { uk_note[27] = (uint8_t)mi; uk_cur = 28; user_play(mi, 1); }
    }
    if (uk_cur && (uk_cur == 28u ? !mi : !(keys >> (uk_cur - 1u) & 1u))) {   /* let go: back to one still held */
        uk_cur = mi ? 28u : 0u;
        for (k = 0; k < 27u && !uk_cur; k++) if (keys >> k & 1u) uk_cur = k + 1u;
        if (uk_cur) user_play(uk_note[uk_cur - 1u], 0);
        else { sv[0].gate = 0; user_on = 0; }
    }
}

static void app_audio(int32_t *out, uint32_t n)
{
    static int32_t mix[CB], send[CB], l[CB], r[CB];
    static uint32_t dn[2];
    uint32_t f, i;
    clock_audio(n);
    user_keys();
    if (pv_note) { sv_on(&sv[1], pv_note, 0, 0); et_note = pv_note; pv_note = 0; }
    else if (pv_frames && !seq_on) {
        if (pv_frames > n) pv_frames -= n;
        else { pv_frames = 0; sv[1].gate = 0; et_note = 0; }
    }
    for (i = 0; i < 2u; i++) {
        uint32_t want = drone_on ? drone_note[i] : 0u;
        if (want != dn[i]) { dn[i] = want; if (want) sv_on(&sv[2u + i], want, 1, 60); else sv[2u + i].gate = 0; }
    }
    for (f = 0; f < n; f += CB) {
        for (i = 0; i < CB; i++) mix[i] = send[i] = 0;
        sv_block(&sv[0], mix, send, 20000, 0);
        sv_block(&sv[1], mix, send, 17500, 0);
        sv_block(&sv[2], mix, send, (int32_t)snd_drone * 110, 1);
        sv_block(&sv[3], mix, send, (int32_t)snd_drone * 75, 1);
        for (i = 0; i < CB; i++) l[i] = r[i] = mix[i];
        if (snd_hall) hall(send, l, r, snd_hall);
        for (i = 0; i < CB; i++) {
            int32_t c = 0;
            if (ck_wait) ck_wait--;
            else if (ck_amp > 255) {
                ck_ph += ck_inc;
                c = (sine(ck_ph) * (ck_amp >> 8)) >> 16;
                ck_amp -= (ck_amp >> 8) + 1;
            }
            out[2u * (f + i)] += l[i] + c;
            out[2u * (f + i) + 1u] += r[i] + c;
        }
    }
}
static int snd_quiet(void)
{
    uint32_t i;
    for (i = 0; i < 4u; i++) if (sv[i].gate || sv[i].env > 60) return 0;
    return !clk_run && !pv_frames;
}
