/* SPDX-License-Identifier: GPL-3.0-only */
/* TROMBONE TRAINER: the M-VAVE FM-1 as a practice companion for the B flat tenor trombone.
 *
 * Built on Dinghy 0.6.1 (Felucca / SLOOP platform): updates, USB rescue, USB-MIDI, USB audio, screen, keys, flash.
 *
 *   ENV   slide table: the key's notes, the note played, its position, the staff, both names (German, English)
 *   SEQ   etudes: list and player      ARP   metronome      EDIT  quiz      GLO   settings      HOME  menu
 *   LFO   names in the table and under the notes: German / English (and the language of the texts)
 *   FX    drone on the tonic           OCT- OCT+  the keyboard's octave
 *   PLAY  start / stop                 REC   tap tempo; in an etude: loop      SEL  what the page says
 *   KNOB1 tempo   KNOB2 size of the notes   KNOB3 click   KNOB4 slide glide   PRESETS sound   MASTER volume
 *   SELECT, ALGORITHM   the key and the scale; in lists: move, category
 *
 * The chip's rules: integers only, no 64-bit division (Dinghy's docs/RULES.md). */
#include <stdint.h>
static void app_idle(void);
static void clock_rt(uint32_t st);
#define LCD_IDLE app_idle
#define MIDI_RT_HOOK(st) clock_rt(st)
#define LCD_MIRROR 1
#define APP_NAME "TROMBONE"
#define STORE_MAGIC 0x31425254u                 /* "TRB1" */
#define CV_MAX (240u * 240u)                    /* the canvas is the whole screen */
#include "platform.c"
#include "assets.h"
static void app_tick(uint32_t tick, uint32_t ofs);
#define CLOCK_TICK(tick, ofs) app_tick(tick, ofs)
#include "kit_clock.h"
static void midi_note(uint32_t on, uint32_t note);
static void midi_panic(void);
#define MIDI_NOTE(on, note, vel) ((void)(vel), midi_note(on, note))
#define MIDI_PANIC() midi_panic()
#include "kit_midi.h"
#include "theory.h"
#include "sound.h"
#include "draw.h"
#include "score.h"
#include "kit_mirror.h"

/* ---- MIDI in: one voice, the last note wins */
static uint8_t mi_held[8];
static uint32_t mi_n;
static void midi_note(uint32_t on, uint32_t note)
{
    uint32_t i, j;
    for (i = j = 0; i < mi_n; i++) if (mi_held[i] != note) mi_held[j++] = mi_held[i];
    mi_n = j;
    if (on && note) {
        if (mi_n == 8u) { for (i = 1; i < 8u; i++) mi_held[i - 1u] = mi_held[i]; mi_n = 7; }
        mi_held[mi_n++] = (uint8_t)note;
    }
    midi_note_in = mi_n ? mi_held[mi_n - 1u] : 0u;
}
static void midi_panic(void) { mi_n = 0; midi_note_in = 0; }

/* ---- what survives a power-off */
#define SET_VER 1u
static struct {
    uint8_t ver, lang, mode, clef, valve, sound, hall, led, gliss, size, bpm, meter, sub, click, drone, fifth, ch, sync, a4, tup, qtype, qlevel, etmode, pad;
    int8_t tonic, oct;
    uint16_t streak[3];
    uint8_t best[64];
} set;
static const uint8_t SET0[] = {SET_VER, 0, 0, 0, 0, 0, 35, 0, 1, 2, 80, 2, 0, 70, 40, 1, 0, 0, 42, 0, 0, 0, 0, 0};
static uint32_t dirty_set, t_set, redraw = 1;
#define T(d, e) (set.lang ? (e) : (d))

enum { P_TABLE, P_LIST, P_PLAY, P_METRO, P_QUIZ, P_SET, P_MENU, P_HELP };
static uint32_t page = P_TABLE;
static uint32_t et_sel, et_mode, et_bpm = 80, et_loop, et_best_new, demo;   /* mode: 0 listen, 1 play along, 2 wait for the key */
static uint32_t wait_i, wait_on, hits, wrong, judged, result_t, result_pc;
static int32_t wait_x;                          /* 1/16 px */

typedef struct { uint8_t beats, unit; const char *s; } meter_t;     /* unit: ticks of a beat */
static const meter_t METER[] = {{2, 24, "2/4"}, {3, 24, "3/4"}, {4, 24, "4/4"}, {5, 24, "5/4"}, {6, 24, "6/4"}, {7, 24, "7/4"}, {2, 36, "6/8"}, {3, 36, "9/8"}, {4, 36, "12/8"}, {1, 24, "1/4"}};
#define NMETER (sizeof METER / sizeof METER[0])
static const char *const SUB[4] = {"♩", "2", "3", "4"};
static const char *const SND_DE[4] = {"Posaune", "Weich", "Dämpfer", "Sinus"}, *const SND_EN[4] = {"Trombone", "Soft", "Mute", "Sine"};

static char msg[96];
static uint32_t msg_t;
static void say(const char *s) { put(msg, s); msg_t = fm1_ms | 1u; redraw = 1; }
static void say_u(const char *s, uint32_t v, const char *u) { char b[48]; put(put_u(put(b, s), v), u); say(b); }
static void changed(void) { dirty_set = 1; t_set = fm1_ms; redraw = 1; }

static void apply(void)                         /* the settings to the sound and the clock */
{
    const meter_t *m = &METER[set.meter];
    key_make(&K, set.tonic, set.mode);
    clef = set.clef; et_valve = set.valve;
    snd_kind = set.sound; snd_hall = set.hall; snd_gliss = set.gliss; snd_click = set.click; snd_drone = set.drone;
    snd_tune = (4000u + 10u * set.a4) * 4096u / 275u;       /* / 4400 * 65536; a4: Hz over 400 */
    midi_ch = set.ch;
    if (seq_on || page == P_PLAY) clk_tempo = et_bpm;
    else {
        mt_beat = m->unit; mt_bar = m->beats;
        mt_sub = m->unit == 36u ? (set.sub == 0u ? 36u : set.sub == 1u ? 18u : set.sub == 2u ? 12u : 6u) : 24u / (set.sub + 1u);
        clk_tempo = m->unit == 36u ? (uint32_t)clampi(set.bpm * 3 / 2, 40, 240) : set.bpm;
    }
    {
        const keyctx_t *k = page == P_PLAY ? &EK : &K;
        uint32_t t = 41u + (f_pc(k->tonic) + 7u) % 12u;     /* the tonic between F2 and E3 */
        drone_note[0] = t; drone_note[1] = set.fifth ? t + 7u : 0u;
    }
    key_base = (uint32_t)(53 + 12 * set.oct);
    key_mute = page == P_QUIZ && set.qtype == 0u;
}
static void set_check(void)
{
    int32_t s;
    if (set.mode >= NMODE) set.mode = 0;
    s = MODES[set.mode].sig;
    if (set.tonic + s < -7) set.tonic = (int8_t)(set.tonic + 12);
    if (set.tonic + s > 7) set.tonic = (int8_t)(set.tonic - 12);
    set.tonic = (int8_t)clampi(set.tonic, -7 - s, 7 - s);
    if (set.meter >= NMETER) set.meter = 2;
    set.oct = (int8_t)clampi(set.oct, -2, 1);
    set.sub &= 3u; set.sound &= 3u; set.gliss &= 3u;
    if (set.size >= sizeof MSPACE) set.size = 2;
    if (set.clef > 2u) set.clef = 0;
    if (set.qtype > 2u) set.qtype = 0;
    if (set.qlevel > 2u) set.qlevel = 0;
    if (set.bpm < 30u || set.bpm > 240u) set.bpm = 80;
}

/* ---- colours */
#define C_BG RGB(5, 8, 18)
#define C_PAN RGB(14, 21, 44)
#define C_CELL RGB(30, 48, 96)
#define C_ROOT RGB(120, 72, 8)
#define C_GOLD RGB(255, 193, 46)
#define C_TX RGB(236, 241, 255)
#define C_MID RGB(150, 165, 200)
#define C_LOW RGB(84, 98, 134)
#define C_STAFF RGB(120, 136, 176)
#define C_OK RGB(70, 220, 120)
#define C_BAD RGB(255, 84, 84)

/* ---- the slide at the foot of the screen; the position it is on its way to */
#define STRIP_Y 187
static int32_t sl_q8 = 256, sl_goal = 256;
static void strip_slide(void)
{
    noclip();
    sprite(&SBODY, 2 + SBODY_X, STRIP_Y + SBODY_Y);
    sprite(&SSLIDE, 2 + SSLIDE_X + (((sl_q8 - 256) * (SSTEP >> 4)) >> 12), STRIP_Y + SSLIDE_Y);
}
static void strip_note(const keyctx_t *k, uint32_t m, uint32_t pos, uint32_t row, uint32_t alts)
{
    char s[40], *p;
    int32_t x = 104;
    uint32_t r, n = 0;
    strip_slide();
    if (!m) return;
    if (!pos) { tx(x, STRIP_Y, &F13, T("nicht auf der", "not on the"), C_BAD); tx(x, STRIP_Y + 14, &F13, T("Tenorposaune", "tenor trombone"), C_BAD); return; }
    p = put_u(s, pos);
    put(p, PROWS[row].partial == 7u ? "↑" : PROWS[row].valve ? "V" : "");
    x = tx(x, STRIP_Y - 1, &F24, s, C_GOLD) + 3;
    tx(x, STRIP_Y, &F13, "Zug", C_TX);
    tx(x, STRIP_Y + 14, &F13, "pos.", C_MID);
    if (alts) {                                 /* where else it can be played */
        p = put(s, T("auch ", "also "));
        for (r = 0; r < 13u; r++) {
            uint32_t q = row_pos(r, m, set.valve);
            if (!q || r == row) continue;
            if (n++) p = put(p, " ");
            p = put_u(p, q);
            p = put(p, PROWS[r].partial == 7u ? "↑" : PROWS[r].valve ? "V" : "");
        }
        if (n) txr(237, STRIP_Y + 6, &F16, s, C_MID);
    } else {
        char en[8];
        p = name_de(s, k->f[m % 12u]);
        name_en(en, k->f[m % 12u]);
        if (!same(s, en)) put(put(p, "  "), en);      /* (D is D in both) */
        txr(237, STRIP_Y - 1, tw(&F24, s) < 88 ? &F24 : &F16, s, C_TX);
    }
}

static void head(const char *l, const char *r)  /* the top line; a message takes it over for a moment */
{
    noclip();
    if (msg_t) { box(0, 0, 240, 21, C_GOLD); txc(0, 1, 240, &F16, msg, C_BLACK); return; }
    box(0, 0, 240, 21, C_PAN);
    if (r) txr(236, 1, &F16, r, C_GOLD);
    if (l) tx(5, 1, &F16, l, C_TX);
}
static void hint(int32_t y, const char *s) { txc(0, y, 240, &F13, s, C_LOW); }
static char *put_bpm(char *p, uint32_t v) { return put_u(put(p, "♩ "), v); }

/* the note shown: the player's, else the etude's or the quiz's */
static uint32_t shown, shown_live;
static void draw_name_block(const keyctx_t *k, uint32_t m, int32_t x, int32_t y, uint32_t c)   /* 86 x 46: both names, below with the octave */
{
    char s[16];
    name_de(s, k->f[m % 12u]); txc(x, y, 43, &F24, s, c);
    name_en(s, k->f[m % 12u]); txc(x + 43, y, 43, &F24, s, c);
    name_de_oct(s, k, m); txc(x, y + 27, 43, &F16, s, C_MID);
    name_en_oct(s, k, m); txc(x + 43, y + 27, 43, &F16, s, C_MID);
    box(x + 43, y + 4, 1, 38, C_CELL);
}

/* ---- page: the slide table */
static void draw_table(void)
{
    char s[64], *p;
    uint32_t r, c, y, h = set.valve ? 11u : 13u, m = shown, best = 0, brow = 0;
    const int32_t X = 15, W = 20;
    p = key_de(s, &K); p = put(p, " · "); key_en(p, &K);
    head(0, 0);
    if (!msg_t) txc(0, tw(&F16, s) < 236 ? 1 : 3, 240, tw(&F16, s) < 236 ? &F16 : &F13, s, C_GOLD);
    if (clk_run && !msg_t) {
        uint32_t b = clk_ui_beat & 1u;
        disc(b ? 232 : 8, 10, 4, C_OK);
    }
    if (m) best = best_pos(m, set.valve, &brow);
    for (c = 0; c < 7u; c++) {
        put_u(s, c + 1u);
        txc(X + (int32_t)c * W, 21, W, &F16, s, best == c + 1u ? C_GOLD : C_MID);
    }
    for (r = 0, y = 40; r < 13u; r++) {
        const prow_t *w = &PROWS[r];
        if (w->valve && !set.valve) continue;
        if (w->valve) put(s, "V"); else put_u(s, w->partial);
        txc(0, (int32_t)y - 2 - (h < 13u), 16, &F13, s, best && r == brow ? C_GOLD : C_LOW);
        for (c = 0; c < (w->valve ? 6u : 7u); c++) {
            uint32_t n = w->m - c, pos = row_pos(r, n, 1), in = in_key(&K, n), col = in ? C_TX : C_LOW;
            int32_t cx = X + (int32_t)c * W, f = K.f[n % 12u];
            if (!pos) { txc(cx, (int32_t)y - 2 - (h < 13u), W, &F13, "–", C_LOW); continue; }
            if (n == m && r == brow && pos == best) { box(cx, (int32_t)y, W, (int32_t)h, shown_live ? C_GOLD : RGB(190, 136, 20)); col = C_BLACK; }
            else {
                if (in) box(cx, (int32_t)y, W - 1, (int32_t)h - 1, f == K.tonic ? C_ROOT : C_CELL);
                if (n == m) { frame(cx - 1, (int32_t)y - 1, W + 1, (int32_t)h + 1, C_GOLD); col = C_GOLD; }
            }
            if (set.lang || f_alt(f) > 1) name_en(s, f); else name_de(s, f);     /* (Gisis does not fit: G×) */
            txc(cx, (int32_t)y - 2 - (h < 13u), W - 1, &F13, s, col);
        }
        y += h;
    }
    box(157, 24, 83, 160, C_PAN);               /* the staff beside it */
    {
        int32_t y0 = 97, st = 0, alt = 0, x;
        if (m) {
            st = note_step(&K, m, &alt) - CLEF0[clef];
            if (y0 - st * 4 < 31) y0 = 31 + st * 4;
            if (y0 - st * 4 > 128) y0 = 128 + st * 4;
        }
        staff_lines(1, 159, 238, y0, C_STAFF);
        x = draw_clef(1, 160, y0, C_TX) + 3;
        draw_sig(1, x, y0, K.sig, C_TX, 32);
        if (m) {
            uint32_t col = shown_live ? C_GOLD : C_TX;
            int32_t ny = y0 - st * 4;
            clip(157, 24, 240, 136);
            ledgers(1, 227, y0, st, C_STAFF);
            mg(1, G_WHOLE, 227, ny, col, 0);
            if (alt != sig_alt(K.sig, (uint32_t)(st + CLEF0[clef]) % 7u)) {
                int32_t a = acc_of(alt);
                uint32_t g = a == 1 ? G_FLAT : a == 2 ? G_NAT : a == 3 ? G_SHARP : G_DSHARP;
                mg(1, g, 219 - MGLYPH[1][g].w, ny, col, 0);
            }
            noclip();
            draw_name_block(&K, m, 154, 136, col);
        } else { txc(154, 142, 86, &F13, T("Taste spielen", "play a key"), C_LOW); txc(154, 158, 86, &F13, T("play a key", "Taste spielen"), C_LOW); }
    }
    strip_note(&K, m, best, brow, 1);
    if (!m) {
        tx(104, STRIP_Y, &F13, T("SELECT Tonart", "SELECT key"), C_LOW);
        tx(104, STRIP_Y + 14, &F13, T("ALGORITHM Skala", "ALGORITHM scale"), C_LOW);
    }
}

/* ---- page: the etudes */
static uint32_t cat_first(uint32_t c) { uint32_t i; for (i = 0; i < NET; i++) if (ET[i].cat == c) return i; return 0; }
static void draw_list(void)
{
    char s[64], *p;
    uint32_t c = ET[et_sel].cat, i, a = cat_first(c), n = 0, top = a, y = 28;
    for (i = a; i < NET && ET[i].cat == c; i++) n++;
    p = put(s, "← "); p = put(p, CAT_DE[c]); p = put(p, " · "); p = put(p, CAT_EN[c]); put(p, " →");
    head(0, 0);
    if (!msg_t) txc(0, 1, 240, &F16, s, C_GOLD);
    if (n > 7u && et_sel - a > 3u) { top = et_sel - 3u; if (top + 7u > a + n) top = a + n - 7u; }
    for (i = top; i < a + n && i < top + 7u; i++, y += 26u) {
        const etude_t *e = &ET[i];
        uint32_t on = i == et_sel;
        if (on) rbox(3, (int32_t)y - 2, 234, 24, C_CELL);
        tx(10, (int32_t)y, &F16, T(e->de, e->en), on ? C_TX : C_MID);
        tx(180, (int32_t)y + 2, &F13, e->level == 1u ? "★" : e->level == 2u ? "★★" : "★★★", on ? C_GOLD : C_ROOT);
        if (set.best[i]) { put(put_u(s, set.best[i]), "%"); txr(234, (int32_t)y + 2, &F13, s, C_OK); }
    }
    box(0, 212, 240, 1, C_CELL);
    hint(215, T("SEL öffnen   PLAY starten", "SEL open   PLAY start"));
}

static const char *const ETM_DE[3] = {"Vorspielen", "Mitspielen", "Warten"}, *const ETM_EN[3] = {"Listen", "Play along", "Wait"};

static void draw_play(void)
{
    char s[64];
    const etude_t *q = &ET[et_cur];
    uint32_t cur = ~0u, i, run = seq_on && clk_run, m = 0;
    int32_t pos = 0, x = 0, scroll = 0, y0, mid, sp = MSPACE[sc_z], ylo, yhi;
    if (run) { pos = song_pos(); x = score_x(pos, &cur); if (pos < 0) cur = ~0u; }
    else if (wait_on) { x = wait_x >> 4; cur = wait_i; }
    else { cur = ~0u; x = wait_x >> 4; }
    scroll = score_scroll(x);
    if (!run && !wait_on && !result_t) scroll = score_start();
    if (run && pos < 0 && seq_cin) {            /* the count-in brings it to the cursor */
        int32_t a = score_start();
        scroll = a + (scroll - a) * ((int32_t)seq_cin + (pos >> 8)) / (int32_t)seq_cin;
    }
    put_bpm(s, et_bpm);
    head(T(q->de, q->en), s);
    box(0, 22, 240, 162, C_PAN);
    ylo = sc_lo - CLEF0[clef]; yhi = sc_hi - CLEF0[clef];
    if (ylo > -1) ylo = -1;
    if (yhi < 9) yhi = 9;
    mid = (ylo + yhi) * sp / 4;                 /* the middle of all of it, px above the bottom line */
    if ((yhi - ylo) * sp / 2 + 2 * sp > 126) {  /* too tall for the window: follow the note */
        static int32_t f_mid;
        int32_t st = cur != ~0u && ev[cur].m ? ev[cur].step - CLEF0[clef] : 4, want = (st + 4) * sp / 4;
        f_mid += clampi(want - f_mid, -3, 3);
        mid = f_mid;
    }
    y0 = 86 + mid;
    clip(0, 22, 240, 150);
    if ((run && pos >= -24 * 256) || wait_on) boxa(x - scroll - 11, 24, 22, 124, C_GOLD, 3);
    draw_score(scroll, y0, cur, C_STAFF, C_TX, C_GOLD, C_OK, C_BAD);
    clip(0, 150, 240, 184);
    box(0, 150, 240, 34, C_BG);
    for (i = 0; i < ev_n; i++) {                /* under it: the names, the positions */
        const ev_t *e = &ev[i];
        int32_t ex = (int32_t)e->x - scroll, w;
        uint32_t on = i == cur;
        if (!e->m || ex < -20 || ex > 260) continue;
        if (set.lang) name_en(s, EK.f[e->m % 12u]); else name_de(s, EK.f[e->m % 12u]);
        w = tw(&F13, s);
        if (on || (e->w > w && (!i || ev[i - 1u].w > w))) {
            if (on) box(ex - 12, 150, 24, 16, C_BG);
            tx(ex - w / 2, 150, &F13, s, on ? C_GOLD : C_MID);
        }
        put(put_u(s, e->pos), PROWS[e->row].partial == 7u && e->w > 16 ? "↑" : "");
        if (!e->pos) put(s, "–");
        tx(ex - 4, 165, &F16, s, on ? C_GOLD : C_TX);
    }
    noclip();
    box(0, 184, 240, 2, C_CELL);
    if (run && pos > 0) box(0, 184, (int32_t)((uint32_t)(pos >> 8) * 240u / ev_len), 2, C_GOLD);
    if (wait_on) box(0, 184, (int32_t)(wait_i * 240u / ev_n), 2, C_GOLD);
    if (cur != ~0u) m = ev[cur].m;
    if (run && pos < 0) {                       /* the count-in */
        uint32_t left = (uint32_t)(-pos + 24 * 256 - 1) / (24u * 256u), bar = mk_bar / 24u;
        strip_slide();
        put_u(s, bar - (left - 1u) % bar);
        x = tx(104, STRIP_Y - 1, &F24, s, C_OK) + 5;
        tx(x, STRIP_Y, &F13, "Einzähler", C_TX); tx(x, STRIP_Y + 14, &F13, "count-in", C_MID);
    }
    else if (run || wait_on) { if (m) strip_note(&EK, m, ev[cur].pos, ev[cur].row, 0); else strip_slide(); }
    else if (result_t) {
        strip_slide();
        put(put_u(s, result_pc), "%");
        x = tx(104, STRIP_Y - 1, &F24, s, result_pc >= 80u ? C_OK : C_GOLD) + 6;
        tx(x, STRIP_Y, &F13, result_pc >= 95u ? "Bravo!" : result_pc >= 80u ? T("Sehr gut", "Very good") : T("Weiter so", "Keep going"), C_TX);
        tx(x, STRIP_Y + 14, &F13, et_best_new ? T("Bestwert", "new best") : "", C_GOLD);
    } else {
        box(0, 186, 240, 54, C_BG);
        i = (uint32_t)tx(8, 187, &F16, T("Modus: ", "Mode: "), C_MID);
        i = (uint32_t)tx((int32_t)i, 187, &F16, T(ETM_DE[et_mode], ETM_EN[et_mode]), C_GOLD);
        if (et_loop) txr(234, 187, &F16, "Loop", C_OK);
        tx(8, 206, &F13, T("PLAY Start   SEL Modus   REC Loop", "PLAY start   SEL mode   REC loop"), C_LOW);
        tx(8, 222, &F13, q->make == mk_random ? T("SAVE neu würfeln   KNOB 2 Notengröße", "SAVE new notes   KNOB 2 note size")
                                              : T("ALGORITHM Tonart   KNOB 2 Notengröße", "ALGORITHM key   KNOB 2 note size"), C_LOW);
    }
}

/* ---- page: the metronome */
static void draw_metro(void)
{
    static const struct { uint8_t to; const char *s; } NAME[] = {{45, "Grave"}, {59, "Largo"}, {65, "Larghetto"}, {75, "Adagio"}, {107, "Andante"},
        {119, "Moderato"}, {167, "Allegro"}, {199, "Presto"}, {255, "Prestissimo"}};
    char s[48], *p;
    const meter_t *mt = &METER[set.meter];
    uint32_t i, bpm = clk_ext() ? (clock_bpm10() + 5u) / 10u : set.bpm, beat = 0, sub = 0;
    int32_t ph = 0, w;
    if (clk_run) {
        uint32_t t;
        fm1_irq_off();
        t = (clk_tick - clk_tick_in) * 256u + (clk_q ? clk_beat_cnt * 6144u / clk_q : 0u);
        fm1_irq_on();
        beat = t / (mt->unit * 256u);
        sub = t % (mt->unit * 256u) / (mt_sub * 256u);
        ph = (int32_t)(t % (mt->unit * 256u) / mt->unit);           /* 0..255 through the beat */
    }
    head(T("Metronom", "Metronome"), clk_ext() ? "MIDI SYNC" : mt->s);
    put_u(s, bpm);
    txc(0, 24, 240, &F44, s, C_TX);
    for (i = 0; NAME[i].to < bpm; i++) {}
    p = put(s, mt->unit == 36u ? "♩. = " : "♩ = "); p = put_u(p, bpm); p = put(p, "  ·  "); put(p, NAME[i].s);
    txc(0, 74, 240, &F16, s, C_GOLD);
    {                                           /* the pendulum: from side to side, a beat a swing */
        int32_t a = 0, px, side = beat & 1u ? -1 : 1;
        if (clk_run) a = ph < 128 ? 256 - ph * ph / 64 : (256 - ph) * (256 - ph) / 64 - 256;   /* like a cosine: it
                                                 * turns round where the click falls */
        px = 120 + side * a * 78 / 256;
        thick(120, 168, px, 104 + absi(a) * 14 / 256, 3, C_MID);
        disc(px, 104 + absi(a) * 14 / 256, 8, clk_run && ph < 40 ? C_GOLD : C_STAFF);
        disc(120, 168, 5, C_GOLD);
    }
    w = 200 / mt->beats; if (w > 34) w = 34;
    for (i = 0; i < mt->beats; i++) {           /* the beats of the bar */
        int32_t cx = 120 - w * (mt->beats - 1) / 2 + (int32_t)i * w;
        uint32_t on = clk_run && beat % mt->beats == i;
        disc(cx, 188, i == 0u ? 9 : 7, on ? (i ? C_OK : C_GOLD) : C_CELL);
    }
    if (set.sub) {
        uint32_t n = mt->unit / mt_sub;
        for (i = 0; i < n; i++) disc(120 - 6 * ((int32_t)n - 1) + (int32_t)i * 12, 204, 3, clk_run && sub == i ? C_TX : C_CELL);
    }
    hint(210, T("SELECT Tempo   ALGORITHM Takt", "SELECT tempo   ALGORITHM meter"));
    hint(224, T("KNOB 2 Unterteilung   REC Tap   PLAY", "KNOB 2 subdivision   REC tap   PLAY"));
}

/* ---- page: the quiz */
static uint32_t q_m, q_state, q_t, q_ok, q_n, q_run, q_ans, q_ear;     /* state 0: asked, 1 right, 2 wrong */
static const uint8_t WHITE7[7] = {0, 2, 4, 6, 7, 9, 11};
static void q_play(void) { if (set.qtype == 2u) { q_ear = 1; q_t = fm1_ms; } else { pv_frames = 30000; pv_note = q_m; } }
static void q_new(void)
{
    static const uint8_t LO[3] = {46, 41, 40}, HI[3] = {60, 65, 70};
    uint32_t last = q_m, i = 0;
    if (!q_n && !q_run) rnd_s ^= fm1_ms * 2654435761u | 1u;
    do q_m = LO[set.qlevel] + rnd(HI[set.qlevel] - LO[set.qlevel] + 1u);
    while (i++ < 200u && (q_m == last || (set.qlevel < 2u && !in_key(&K, q_m)) || !best_pos(q_m, set.valve, 0)
                          || (set.qtype && (q_m < key_base || q_m > key_base + 26u))));
    q_state = 0; q_ans = 0; q_ear = 0;
    if (set.qtype != 1u) q_play();
    redraw = 1;
}
static void q_answer(uint32_t ok, uint32_t ans)
{
    q_n++; q_ans = ans; q_state = ok ? 1u : 2u; q_t = fm1_ms;
    if (ok) { q_ok++; if (++q_run > set.streak[set.qtype]) { set.streak[set.qtype] = (uint16_t)q_run; changed(); } }
    else q_run = 0;
    if (set.qtype == 0u && !ok) q_play();
    redraw = 1;
}
static void draw_quiz(void)
{
    static const char *const QD[3] = {"Note → Zug", "Note → Taste", "Gehör → Taste"}, *const QE[3] = {"Note → position", "Note → key", "Ear → key"};
    static const char *const LD[3] = {"leicht", "mittel", "schwer"}, *const LE[3] = {"easy", "medium", "hard"};
    char s[48];
    uint32_t c = q_state == 1u ? C_OK : q_state == 2u ? C_BAD : C_TX, row = 0, best = best_pos(q_m, set.valve, &row);
    int32_t alt, st = note_step(&K, q_m, &alt) - CLEF0[clef], y0 = 110, x;
    head(T(QD[set.qtype], QE[set.qtype]), T(LD[set.qlevel], LE[set.qlevel]));
    box(0, 22, 150, 162, C_PAN);
    if (y0 - st * 6 < 34) y0 = 34 + st * 6;
    if (y0 - st * 6 > 172) y0 = 172 + st * 6;
    staff_lines(3, 4, 146, y0, C_STAFF);
    x = draw_clef(3, 8, y0, C_TX) + 4;
    draw_sig(3, x, y0, K.sig, C_TX, 56);
    if (set.qtype == 2u && !q_state) txc(104, y0 - 46, 40, &F44, "?", C_GOLD);
    else {
        clip(0, 22, 150, 184);
        ledgers(3, 128, y0, st, C_STAFF);
        mg(3, G_WHOLE, 128, y0 - st * 6, c, 0);
        if (alt != sig_alt(K.sig, (uint32_t)(st + CLEF0[clef]) % 7u)) {
            int32_t a = acc_of(alt);
            uint32_t g = a == 1 ? G_FLAT : a == 2 ? G_NAT : a == 3 ? G_SHARP : G_DSHARP;
            mg(3, g, 115 - MGLYPH[3][g].w, y0 - st * 6, c, 0);
        }
        noclip();
    }
    put_u(put(put_u(s, q_ok), " / "), q_n);
    txc(150, 26, 90, &F24, s, C_TX);
    put_u(put(s, T("Serie ", "Streak ")), q_run); txc(150, 56, 90, &F16, s, q_run ? C_GOLD : C_MID);
    put_u(put(s, T("Rekord ", "Best ")), set.streak[set.qtype]); txc(150, 76, 90, &F16, s, C_MID);
    if (q_state) {
        txc(150, 104, 90, &F24, q_state == 1u ? T("Richtig!", "Right!") : T("Leider", "Sorry"), c);
        draw_name_block(&K, q_m, 152, 136, C_TX);
        strip_note(&K, q_m, best, row, 1);
    } else {
        if (set.qtype == 0u) {
            draw_name_block(&K, q_m, 152, 108, C_TX);
            txc(0, 188, 240, &F16, T("Welcher Zug?", "Which position?"), C_GOLD);
            hint(207, T("die 7 linken weißen Tasten = Zug 1–7", "the 7 left white keys = positions 1–7"));
        } else {
            txc(0, 188, 240, &F16, set.qtype == 1u ? T("Spiele diese Note", "Play this note") : T("Grundton, dann: welcher Ton?", "The tonic, then: which note?"), C_GOLD);
            hint(207, set.qtype == 2u ? T("SEL noch einmal hören", "SEL hear it again") : T("SEL Hilfe: anhören", "SEL a hint: hear it"));
        }
        hint(222, T("SELECT Quiz   ALGORITHM Stufe", "SELECT quiz   ALGORITHM level"));
    }
}

/* ---- page: the settings */
enum { S_LANG, S_CLEF, S_VALVE, S_A4, S_SOUND, S_HALL, S_GLISS, S_LED, S_CLICK, S_DRONE, S_FIFTH, S_TUP, S_CH, S_SYNC, S_INFO, NSET };
static uint32_t set_i;
static void set_text(uint32_t i, char *n, char *v)
{
    static const char *const ND[NSET] = {"Sprache & Notennamen", "Notenschlüssel", "Quartventil (F)", "Stimmung a¹", "Klang", "Hall", "Zug-Glissando",
        "Tastenlicht", "Klick-Lautstärke", "Bordun-Lautstärke", "Bordun", "Loop: Tempo steigern", "MIDI-Kanal", "MIDI-Clock", "Version"};
    static const char *const NE[NSET] = {"Language & names", "Clef", "F attachment", "Tuning A4", "Sound", "Hall", "Slide glide",
        "Key lights", "Click volume", "Drone volume", "Drone", "Loop: raise tempo", "MIDI channel", "MIDI clock", "Version"};
    static const char *const CD[3] = {"Bass", "Tenor", "Alt"}, *const CE[3] = {"bass", "tenor", "alto"};
    static const char *const GD[4] = {"aus", "kurz", "mittel", "lang"}, *const GE[4] = {"off", "short", "medium", "long"};
    static const char *const LD[3] = {"Tonart", "Grundton", "aus"}, *const LE[3] = {"key", "tonic", "off"};
    put(n, T(ND[i], NE[i]));
    switch (i) {
    case S_LANG: put(v, T("Deutsch", "English")); break;
    case S_CLEF: put(v, T(CD[set.clef], CE[set.clef])); break;
    case S_VALVE: put(v, set.valve ? T("ja", "yes") : T("nein", "no")); break;
    case S_A4: put(put_u(v, 400u + set.a4), " Hz"); break;
    case S_SOUND: put(v, T(SND_DE[set.sound], SND_EN[set.sound])); break;
    case S_HALL: put(put_u(v, set.hall), "%"); break;
    case S_GLISS: put(v, T(GD[set.gliss], GE[set.gliss])); break;
    case S_LED: put(v, T(LD[set.led], LE[set.led])); break;
    case S_CLICK: put(put_u(v, set.click), "%"); break;
    case S_DRONE: put(put_u(v, set.drone), "%"); break;
    case S_FIFTH: put(v, set.fifth ? T("mit Quinte", "with fifth") : T("Grundton", "tonic")); break;
    case S_TUP: put(put_u(put(v, "+"), set.tup), " BPM"); break;
    case S_CH: if (set.ch) put_u(v, set.ch); else put(v, "OMNI"); break;
    case S_SYNC: put(v, set.sync ? T("intern", "internal") : "auto"); break;
    default: put(v, APP_VER); break;
    }
}
static uint8_t turn(uint32_t v, int32_t e, int32_t lo, int32_t hi) { return (uint8_t)clampi((int32_t)v + e, lo, hi); }
static void set_turn(uint32_t i, int32_t e)
{
    switch (i) {
    case S_LANG: set.lang = e > 0; break;
    case S_CLEF: set.clef = turn(set.clef, e, 0, 2); break;
    case S_VALVE: set.valve = e > 0; break;
    case S_A4: set.a4 = turn(set.a4, e, 30, 50); break;
    case S_SOUND: set.sound = turn(set.sound, e, 0, 3); break;
    case S_HALL: set.hall = turn(set.hall, 5 * e, 0, 100); break;
    case S_GLISS: set.gliss = turn(set.gliss, e, 0, 3); break;
    case S_LED: set.led = turn(set.led, e, 0, 2); break;
    case S_CLICK: set.click = turn(set.click, 5 * e, 0, 100); break;
    case S_DRONE: set.drone = turn(set.drone, 5 * e, 0, 100); break;
    case S_FIFTH: set.fifth = e > 0; break;
    case S_TUP: set.tup = turn(set.tup, e, 0, 10); break;
    case S_CH: set.ch = turn(set.ch, e, 0, 16); break;
    case S_SYNC: set.sync = e > 0; clock_set_sync(set.sync); break;
    default: break;
    }
    changed();
}
static void draw_set(void)
{
    char n[64], v[32];
    uint32_t i, top = set_i > 4u ? set_i - 4u : 0u, y = 26;
    if (top + 9u > NSET) top = NSET - 9u;
    head(T("Einstellungen", "Settings"), 0);
    for (i = top; i < top + 9u; i++, y += 21u) {
        uint32_t on = i == set_i;
        set_text(i, n, v);
        if (on) rbox(3, (int32_t)y - 1, 234, 21, C_CELL);
        tx(9, (int32_t)y, &F16, n, on ? C_TX : C_MID);
        txr(231, (int32_t)y, &F16, v, on ? C_GOLD : C_MID);
    }
    hint(221, T("SELECT wählen   ALGORITHM ändern", "SELECT choose   ALGORITHM change"));
}

/* ---- page: the menu, the help */
static uint32_t menu_i, help_i;
static void draw_menu(void)
{
    static const char *const MD[6] = {"Zugtabelle", "Etüden", "Metronom", "Quiz", "Einstellungen", "Hilfe"};
    static const char *const ME[6] = {"Slide table", "Etudes", "Metronome", "Quiz", "Settings", "Help"};
    static const char *const MB[6] = {"ENV", "SEQ", "ARP", "EDIT", "GLO", ""};
    uint32_t i, y = 28;
    head("Trombone Trainer", "v" APP_VER);
    for (i = 0; i < 6u; i++, y += 26u) {
        if (i == menu_i) rbox(3, (int32_t)y - 1, 234, 24, C_CELL);
        tx(12, (int32_t)y + 1, &F16, T(MD[i], ME[i]), i == menu_i ? C_TX : C_MID);
        txr(230, (int32_t)y + 3, &F13, MB[i], i == menu_i ? C_GOLD : C_LOW);
    }
    strip_slide();
    tx(108, STRIP_Y + 6, &F13, T("SEL = öffnen", "SEL = open"), C_LOW);
}
static void draw_help(void)
{
    static const char *const D[3][11] = {
        {"ENV|Zugtabelle", "SEQ|Etüden", "ARP|Metronom", "EDIT|Quiz", "GLO|Einstellungen", "HOME|Menü", "LFO|Deutsch / English", "FX|Bordun an / aus", "OCT– OCT+|Oktave der Tasten", "PLAY|Start / Stopp", "REC|Tap-Tempo, Loop"},
        {"SELECT|Tonart", "ALGORITHM|Tonleiter", "KNOB 1|Tempo", "KNOB 2|Notengröße", "KNOB 3|Klick-Lautstärke", "KNOB 4|Zug-Glissando", "PRESETS|Klang", "MASTER|Lautstärke", "SEL|Tonleiter anhören", "|(auf der Zugtabelle)", ""},
        {"2↑|Zug etwas höher:", "|7. Naturton ist tief", "2V|mit Quartventil", "Rahmen|auch hier spielbar", "OCT–|beim Einschalten:", "|Update-Modus", "|", "Warten|die Etüde wartet auf", "|die richtige Taste", "Mitspielen|du spielst Posaune,", "|der FM-1 den Takt"}};
    static const char *const E[3][11] = {
        {"ENV|slide table", "SEQ|etudes", "ARP|metronome", "EDIT|quiz", "GLO|settings", "HOME|menu", "LFO|Deutsch / English", "FX|drone on / off", "OCT– OCT+|the keys' octave", "PLAY|start / stop", "REC|tap tempo, loop"},
        {"SELECT|key", "ALGORITHM|scale", "KNOB 1|tempo", "KNOB 2|size of the notes", "KNOB 3|click volume", "KNOB 4|slide glide", "PRESETS|sound", "MASTER|volume", "SEL|hear the scale", "|(on the slide table)", ""},
        {"2↑|slide a little in:", "|7th partial, it is flat", "2V|with the F attachment", "Frame|can be played here too", "OCT–|while switching on:", "|update mode", "|", "Wait|the etude waits for", "|the right key", "Play along|you play the trombone,", "|the FM-1 keeps time"}};
    uint32_t i;
    char s[24], *p;
    p = put_u(s, help_i + 1u); put(p, " / 3 →");
    head(T("Hilfe", "Help"), s);
    for (i = 0; i < 11u; i++) {
        const char *q = T(D[help_i][i], E[help_i][i]);
        char a[24];
        p = a;
        while (*q && *q != '|') *p++ = *q++;
        *p = 0;
        if (*q) q++;
        txr(84, 26 + (int32_t)i * 19, &F16, a, C_GOLD);
        tx(94, 26 + (int32_t)i * 19, &F16, q, C_TX);
    }
}

/* ---- starting and stopping */
static void halt(void)                          /* everything that runs on the clock */
{
    uint32_t t = fm1_ms;
    seq_on = 0;
    demo = 0;
    if (clk_run || clk_req) {
        clock_stop();
        while (fm1_ms - t < 40u && (clk_run || clk_req)) platform_poll();
    }
    sv[1].gate = 0;
    et_note = 0; pv_frames = 0;
    wait_on = 0;
    seq_done = 0;
    redraw = 1;
}
static void reload(uint32_t n)                  /* an etude: its notes, and the octave of the keys they lie on */
{
    static uint32_t seeds;
    uint32_t i, lo = 127, hi = 0;
    halt();
    key_make(&K, set.tonic, set.mode);
    clef = set.clef; et_valve = set.valve;
    sc_z = set.size;
    etude_load(n, ET[n].make == mk_random ? ++seeds + fm1_ms : n + 1u);
    for (i = 0; i < ev_n; i++) if (ev[i].m) { if (ev[i].m < lo) lo = ev[i].m; if (ev[i].m > hi) hi = ev[i].m; }
    set.oct = lo < 41u && hi <= 55u ? -2 : hi > 67u && lo >= 53u ? 0 : -1;
    result_t = 0;
    wait_i = 0;
    wait_x = ev_n ? ev[0].x << 4 : 0;
}
static void open_etude(uint32_t n)
{
    et_bpm = ET[n].bpm;
    page = P_PLAY;
    reload(n);
    apply();
}
static void clear_hits(void) { uint32_t i; for (i = 0; i < ev_n; i++) ev[i].hit = 0; hits = wrong = judged = 0; }
static void wait_next(void)                     /* the next note to wait for, and the keys' octave for it */
{
    while (wait_i < ev_n && !ev[wait_i].m) wait_i++;
    if (wait_i < ev_n) {
        uint32_t m = ev[wait_i].m;
        while ((m < key_base) && set.oct > -2) { set.oct--; key_base -= 12u; say(T("Oktave tiefer", "Octave down")); }
        while ((m > key_base + 26u) && set.oct < 1) { set.oct++; key_base += 12u; say(T("Oktave höher", "Octave up")); }
    }
}
static void start_etude(void)
{
    halt();
    clear_hits();
    result_t = 0;
    kq_r = kq_w;
    if (page == P_PLAY && et_mode == 2u) { wait_on = 1; wait_i = 0; wait_next(); return; }
    mt_beat = 24; mt_bar = mk_bar / 24u; mt_sub = 24;
    clk_tempo = et_bpm;
    seq_cin = demo || page != P_PLAY ? 0u : mk_bar < 72u ? 2u * mk_bar : mk_bar;
    seq_base = seq_cin;
    seq_i = 0; seq_loops = 0; seq_done = 0;
    seq_loop = page == P_PLAY && et_loop;
    seq_snd = page != P_PLAY || et_mode == 0u;
    seq_on = 1;
    clock_start();
}
static void finish_etude(void)                  /* the end: how many were right */
{
    uint32_t i, n = 0;
    for (i = 0; i < ev_n; i++) n += ev[i].m != 0u;
    et_best_new = 0;
    if (!judged || !n) { result_t = 0; return; }
    result_pc = hits * 100u / (et_mode == 2u ? hits + wrong : n);
    result_t = fm1_ms | 1u;
    if (et_cur < sizeof set.best && result_pc > set.best[et_cur]) { set.best[et_cur] = (uint8_t)result_pc; et_best_new = 1; changed(); }
}
static void go(uint32_t p)                      /* to another page */
{
    if (p == page) return;
    if (page == P_PLAY || demo || p == P_QUIZ || p == P_PLAY) halt();
    if (page == P_QUIZ) { pv_frames = 1; q_ear = 0; }
    page = p;
    apply();
    if (p == P_QUIZ) { q_ok = q_n = q_run = 0; key_base = (uint32_t)(53 + 12 * (set.oct = -1)); q_new(); }
    redraw = 1;
}

/* ---- the lights */
static void lights(void)
{
    uint32_t k, live = user_on ? user_note : et_note, blink = fm1_ms >> 6 & 1u, guide = 0;
    const keyctx_t *x = page == P_PLAY ? &EK : &K;
    if (page == P_PLAY && wait_on && wait_i < ev_n) guide = ev[wait_i].m;
    if (page == P_PLAY && !wait_on && et_note) guide = et_note;
    for (k = 0; k < 27u; k++) {
        uint32_t m = key_base + k, on = 0, dim = 0, in = in_key(x, m), root = m % 12u == f_pc(x->tonic);
        if (page == P_QUIZ && set.qtype == 0u) {
            uint32_t i;
            for (i = 0; i < 7u; i++) if (WHITE7[i] == k) on = 1;
            if (q_state && q_ans == k + 1u) on = blink;
        } else {
            if (page == P_PLAY && (seq_on || wait_on)) { on = m == guide; dim = in && set.led < 2u; }
            else if (set.led == 0u) on = in;
            else if (set.led == 1u) { on = root; dim = in; }
            if (m == live && m != guide) on = on ? blink : 1u;
            if (page == P_QUIZ && q_state && m == q_m) on = blink;
        }
        fm1_led_key(KEY_LED(k), (int)on);
        fm1_led_key_glow(KEY_LED(k), (int)dim);
    }
    {
        static uint32_t beat_seen, beat_t;
        static const uint8_t B[8] = {BTN_ENV, BTN_SEQ, BTN_SEQ, BTN_ARP, BTN_EDIT, BTN_GLO, BTN_HOME, BTN_HOME};
        static const uint8_t ALLB[6] = {BTN_ENV, BTN_SEQ, BTN_ARP, BTN_EDIT, BTN_GLO, BTN_HOME};
        if (clk_ui_beat != beat_seen) { beat_seen = clk_ui_beat; beat_t = fm1_ms; }
        for (k = 0; k < 6u; k++) { fm1_led_key(ALLB[k], B[page] == ALLB[k]); fm1_led_key_glow(ALLB[k], 1); }
        fm1_led_key(BTN_PLAY, wait_on || (clk_run && fm1_ms - beat_t < 110u));
        fm1_led_key_glow(BTN_PLAY, 1);
        fm1_led_key(BTN_FX, drone_on != 0u);
        fm1_led_key(BTN_REC, page == P_PLAY && et_loop);
        fm1_led_key(BTN_OCT_DOWN, set.oct < -1);
        fm1_led_key(BTN_OCT_UP, set.oct > -1);
    }
}

/* ---- the logo: the slide runs out to 7th position and back while the FM-1 starts */
static void logo_frame(int32_t p)               /* p: position, 1/256 */
{
    uint32_t i;
    cv_begin(240, 240, C_BLACK);
    noclip();
    for (i = 0; i < 240u * 240u; i++) cv_px[i] = swap16(LOGO_PAL[LOGO_IDX[i]]);
    sprite(&LBODY, LBODY_X, LBODY_Y);
    p -= 256;
    sprite(&LSLIDE, LSLIDE_X + p * (LSTEP_X >> 2) / 16384, LSLIDE_Y + p * (LSTEP_Y >> 2) / 16384);
    cv_blit(0, 0);
}
static void logo(void)
{
    static const uint16_t KEYT[5][2] = {{0, 256}, {350, 256}, {1000, 1792}, {1600, 640}, {2600, 640}};
    uint32_t t0 = fm1_ms, t, i;
    while ((t = fm1_ms - t0) < 2600u) {
        int32_t u, a, b;
        uint32_t next = fm1_ms + 25u;
        for (i = 0; t >= KEYT[i + 1u][0]; i++) {}
        a = KEYT[i][1]; b = KEYT[i + 1u][1];
        u = (int32_t)((t - KEYT[i][0]) * 256u / (KEYT[i + 1u][0] - KEYT[i][0]));
        u = u * u / 256 * (768 - 2 * u) / 256;  /* eased */
        logo_frame(a + (b - a) * u / 256);
        while ((int32_t)(next - fm1_ms) > 0) platform_poll();
        if (fm1_in.buttons || fm1_in.notes) break;
    }
}

/* ---- MIDI while the screen's DMA runs */
static uint32_t idle_ok;
static void app_idle(void) { if (idle_ok) midi_poll(1); }

static void keys_out(void)                      /* the keys as MIDI notes over USB */
{
    static uint32_t sent;
    uint32_t n = user_on && uk_cur != 28u && !(page == P_QUIZ && set.qtype == 0u) ? user_note : 0u;
    if (n == sent) return;
    if (n) midi_send(0x90u | midi_out_ch(), n, 100);
    if (sent) midi_send(0x80u | midi_out_ch(), sent, 0);
    sent = n;
}

static void judge(void)                         /* the notes struck, against the etude or the quiz */
{
    static uint32_t loops_seen;
    uint32_t i;
    if (seq_on && page == P_PLAY && seq_loops != loops_seen) {
        if (seq_loops) {                        /* round again: a little faster if wanted */
            finish_etude(); result_t = 0;
            clear_hits();
            if (set.tup) { et_bpm = (uint32_t)clampi((int32_t)(et_bpm + set.tup), 30, 240); clk_tempo = et_bpm; }
        }
        loops_seen = seq_loops;
    }
    while (kq_r != kq_w) {
        uint32_t m = kq[kq_r & 15u].m;
        int32_t t = kq[kq_r & 15u].tick;
        kq_r++;
        redraw = 1;
        if (page == P_QUIZ && !q_state && !q_ear) {
            if (set.qtype == 0u) {
                uint32_t k = m - key_base, r, ok = 0;
                for (i = 0; i < 7u; i++) if (WHITE7[i] == k) break;
                if (i == 7u) continue;
                for (r = 0; r < 13u; r++) if (row_pos(r, q_m, set.valve) == i + 1u) ok = 1;
                q_answer(ok, k + 1u);
            } else q_answer(m == q_m, 0);
        } else if (page == P_PLAY && wait_on) {
            judged = 1;
            if (wait_i < ev_n && m == ev[wait_i].m) {
                ev[wait_i].hit = 1; hits++; wait_i++;
                wait_next();
                if (wait_i >= ev_n) { wait_on = 0; finish_etude(); if (et_loop) start_etude(); }
            } else wrong++;
        } else if (page == P_PLAY && seq_on) {
            judged = 1;
            for (i = 0; i < ev_n; i++) {
                int32_t d = t - (int32_t)ev[i].t;
                if (ev[i].m == m && ev[i].hit != 1u && d > -9 && d < clampi(ev[i].dur * 3 / 4, 7, 14)) { ev[i].hit = 1; hits++; break; }
            }
        }
    }
    if (page == P_PLAY && seq_on && judged) {
        int32_t t = song_pos() >> 8;
        for (i = 0; i < ev_n; i++) if (ev[i].m && !ev[i].hit && (int32_t)ev[i].t + 15 < t) ev[i].hit = 2;
    }
    if (seq_done) {
        seq_done = 0;
        if (demo) { demo = 0; apply(); }
        else if (page == P_PLAY) { finish_etude(); wait_x = ev[ev_n - 1u].x << 4; }
        redraw = 1;
    }
}

static void app_main(void)
{
    uint32_t t_frame = 0, i, shown_was = 0, run_was = 0;
    for (i = 0; i < sizeof SET0; i++) ((uint8_t *)&set)[i] = SET0[i];
    set.tonic = BB; set.oct = -1;
    {
        static uint8_t tmp[sizeof set];
        if (!settings_load(tmp, sizeof set) && tmp[0] == SET_VER)
            for (i = 0; i < sizeof set; i++) ((uint8_t *)&set)[i] = tmp[i];
    }
    set_check();
    et_mode = set.etmode < 3u ? set.etmode : 0u;
    clock_set_sync(set.sync);
    apply();
    logo();

    for (;;) {
        uint32_t b, rel;
        int32_t e;
        if (mirror_poll()) redraw = 1;
        platform_poll();
        clock_poll();
        midi_poll(0);
        keys_out();
        judge();

        b = fm1_input_edges(&rel);
        if (b) redraw = 1;
        if (b & 1u << BTN_HOME) { if (page == P_MENU) go(P_TABLE); else { menu_i = page == P_HELP ? 5u : page == P_PLAY ? 1u : page > P_PLAY ? page - 1u : page; go(P_MENU); } }
        if (b & 1u << BTN_ENV) go(P_TABLE);
        if (b & 1u << BTN_SEQ) go(P_LIST);
        if (b & 1u << BTN_ARP) go(P_METRO);
        if (b & 1u << BTN_EDIT) go(P_QUIZ);
        if (b & 1u << BTN_GLO) go(P_SET);
        if (b & 1u << BTN_LFO) { set.lang ^= 1u; say(T("Notennamen: Deutsch", "Note names: English")); changed(); }
        if (b & 1u << BTN_FX) { drone_on = !drone_on; say(drone_on ? T("Bordun an", "Drone on") : T("Bordun aus", "Drone off")); }
        if (b & (1u << BTN_OCT_DOWN | 1u << BTN_OCT_UP) && !(page == P_QUIZ && set.qtype)) {
            set.oct = (int8_t)clampi(set.oct + (b >> BTN_OCT_UP & 1u ? 1 : -1), -2, 1);
            apply(); changed();
            {
                char s[48], *p = put(s, T("Tasten ab ", "Keys from "));
                p = name_de_oct(p, &K, key_base); p = put(p, " · "); name_en_oct(p, &K, key_base);
                say(s);
            }
        }
        if (b & 1u << BTN_PLAY) {
            if (page == P_LIST) { open_etude(et_sel); start_etude(); }
            else if (page == P_PLAY) { if (seq_on || wait_on) { halt(); wait_x = ev_n ? ev[0].x << 4 : 0; result_t = 0; clear_hits(); } else start_etude(); }
            else if (clk_run || demo) { halt(); apply(); }
            else { apply(); clock_start(); }
        }
        if (b & 1u << BTN_REC) {
            if (page == P_PLAY) { et_loop ^= 1u; seq_loop = et_loop; say(et_loop ? T("Loop an", "Loop on") : T("Loop aus", "Loop off")); }
            else { clock_tap(); set.bpm = (uint8_t)clk_tempo; changed(); apply(); say_u(T("Tap-Tempo ", "Tap tempo "), set.bpm, ""); }
        }
        if (b & 1u << BTN_SAVE && page == P_PLAY && ET[et_cur].make == mk_random) { reload(et_cur); apply(); }
        else if (b & 1u << BTN_SAVE) { t_set = fm1_ms - 5000u; dirty_set = 1; say(T("Gespeichert", "Saved")); }
        if (b & 1u << BTN_SEL) switch (page) {
            case P_TABLE:                       /* the scale of this key, played and shown on the slide */
                if (demo) { halt(); apply(); break; }
                for (i = 0; ET[i].make != mk_scale; i++) {}
                { int8_t o = set.oct; reload(i); set.oct = o; }
                et_bpm = 100; demo = 1; start_etude(); demo = 1; seq_cin = seq_base = 0; seq_snd = 1; seq_loop = 0;
                break;
            case P_LIST: open_etude(et_sel); break;
            case P_PLAY: et_mode = (et_mode + 1u) % 3u; set.etmode = (uint8_t)et_mode; if (seq_on || wait_on) start_etude();
                say(T(ETM_DE[et_mode], ETM_EN[et_mode])); changed(); break;
            case P_METRO: if (clk_run) halt(); else clock_start(); break;
            case P_QUIZ: q_play(); break;
            case P_SET: set_turn(set_i, 1); apply(); break;
            case P_MENU: { static const uint8_t G[6] = {P_TABLE, P_LIST, P_METRO, P_QUIZ, P_SET, P_HELP}; go(G[menu_i]); break; }
            case P_HELP: help_i = (help_i + 1u) % 3u; break;
        }

        /* the knobs that do the same everywhere */
        if ((e = fm1_enc_take(ENC_KNOB1)) != 0) {
            if (page == P_PLAY) { et_bpm = (uint32_t)clampi((int32_t)et_bpm + e, 30, 240); clk_tempo = et_bpm; say_u("Tempo ", et_bpm, ""); }
            else { set.bpm = turn(set.bpm, e, 30, 240); changed(); if (!demo) apply(); say_u("Tempo ", set.bpm, ""); }
        }
        if ((e = fm1_enc_take(ENC_KNOB2)) != 0) {
            if (page == P_METRO) { set.sub = turn(set.sub, e, 0, 3); apply(); say(set.sub ? SUB[set.sub] : T("keine Unterteilung", "no subdivision")); }
            else {
                static const char *const ZD[5] = {"sehr klein", "klein", "mittel", "groß", "sehr groß"}, *const ZE[5] = {"very small", "small", "medium", "large", "very large"};
                char s[48];
                uint32_t frac = page == P_PLAY && !seq_on && !wait_on;
                set.size = turn(set.size, e, 0, sizeof MSPACE - 1);
                sc_z = set.size;
                lay_out();
                if (frac) wait_x = ev_n ? ev[0].x << 4 : 0;
                put(put(s, T("Notengröße: ", "Note size: ")), T(ZD[set.size], ZE[set.size]));
                say(s);
            }
            changed();
        }
        if ((e = fm1_enc_take(ENC_KNOB3)) != 0) { set_turn(S_CLICK, e); snd_click = set.click; say_u(T("Klick ", "Click "), set.click, "%"); }
        if ((e = fm1_enc_take(ENC_KNOB4)) != 0) { char v[32], n[64]; set_turn(S_GLISS, e); snd_gliss = set.gliss; set_text(S_GLISS, n, v); char s[96]; put(put(put(s, n), ": "), v); say(s); }
        if ((e = fm1_enc_take(ENC_PRESETS)) != 0) { set_turn(S_SOUND, e); snd_kind = set.sound; say(T(SND_DE[set.sound], SND_EN[set.sound])); }

        {                                       /* SELECT and ALGORITHM: the page's own */
            int32_t s = fm1_enc_take(ENC_SELECT), a = fm1_enc_take(ENC_ALGORITHM);
            if (s || a) redraw = 1;
            if ((s || a) && page == P_TABLE) {
                if (demo) halt();
                set.tonic = (int8_t)clampi(set.tonic + s, -7 - MODES[set.mode].sig, 7 - MODES[set.mode].sig);
                set.mode = turn(set.mode, a, 0, (int32_t)NMODE - 1);
                set_check(); changed(); apply();
            } else if (page == P_LIST) {
                if (a) { uint32_t c = (uint32_t)clampi((int32_t)ET[et_sel].cat + a, 0, (int32_t)NCAT - 1); if (c != ET[et_sel].cat) et_sel = cat_first(c); }
                et_sel = (uint32_t)clampi((int32_t)et_sel + s, 0, (int32_t)NET - 1);
            } else if (page == P_PLAY && (s || a)) {
                if (s) { et_sel = (uint32_t)clampi((int32_t)et_cur + s, 0, (int32_t)NET - 1); open_etude(et_sel); }
                else if (ET[et_cur].fixed) say(T("Diese Übung hat feste Züge", "Fixed positions here"));
                else {
                    char t[64], *p;
                    set.tonic = (int8_t)clampi(set.tonic + a, -7 - MODES[set.mode].sig, 7 - MODES[set.mode].sig);
                    changed(); reload(et_cur); apply();
                    p = key_de(t, &K); p = put(p, " · "); key_en(p, &K);
                    say(t);
                }
            } else if (page == P_METRO && (s || a)) {
                set.bpm = turn(set.bpm, s, 30, 240);
                set.meter = turn(set.meter, a, 0, (int32_t)NMETER - 1);
                changed(); apply();
            } else if (page == P_QUIZ && (s || a)) {
                set.qtype = turn(set.qtype, s, 0, 2);
                set.qlevel = turn(set.qlevel, a, 0, 2);
                changed(); apply();
                q_ok = q_n = q_run = 0;
                q_new();
            } else if (page == P_SET) {
                set_i = (uint32_t)clampi((int32_t)set_i + s, 0, NSET - 1);
                if (a) { set_turn(set_i, a); apply(); }
            } else if (page == P_MENU) menu_i = (uint32_t)clampi((int32_t)menu_i + s, 0, 5);
            else if (page == P_HELP) help_i = (uint32_t)clampi((int32_t)help_i + s + a, 0, 2);
        }

        if (page == P_QUIZ) {                   /* the quiz moves on by itself */
            if (q_ear == 1u) { q_ear = 2; pv_frames = 26000; pv_note = drone_note[0] + (drone_note[0] < 46u ? 12u : 0u); q_t = fm1_ms; }
            else if (q_ear == 2u && fm1_ms - q_t > 800u) { q_ear = 0; pv_frames = 40000; pv_note = q_m; }
            if (q_state && fm1_ms - q_t > (q_state == 1u ? 1100u : 2600u) && !user_on) q_new();
        }

        /* what is shown: a note that sounds; it stays, paler, when it ends */
        {
            uint32_t m = user_on ? user_note : page == P_QUIZ ? 0u : et_note, pos = 0, row;
            if (m) shown = m;
            shown_live = m != 0u;
            if ((shown | shown_live << 8) != shown_was) { shown_was = shown | shown_live << 8; redraw = 1; }
            if (page == P_QUIZ) pos = q_state ? best_pos(q_m, set.valve, &row) : 1u;
            else if (page == P_PLAY && (seq_on || wait_on)) {
                uint32_t c = wait_i;
                if (seq_on) score_x(clk_run ? song_pos() : -1, &c);
                if (c < ev_n) pos = ev[c].pos;
            } else if (page == P_MENU || page == P_HELP) { static const uint8_t W[8] = {1, 3, 2, 4, 6, 7, 5, 2}; pos = W[fm1_ms / 700u & 7u]; }
            else if (shown) pos = best_pos(shown, set.valve, &row);
            if (pos) sl_goal = (int32_t)pos * 256;
        }
        lights();
        if (msg_t && fm1_ms - msg_t > 1300u) { msg_t = 0; redraw = 1; }
        if (clk_run != run_was) { run_was = clk_run; redraw = 1; }

        if (fm1_ms - t_frame >= 25u) {          /* at most 40 pictures a second, and only when something moves */
            uint32_t anim = clk_run || sl_q8 != sl_goal || (wait_on && wait_i < ev_n && wait_x != ev[wait_i].x << 4), steps = (fm1_ms - t_frame) / 25u;
            t_frame = fm1_ms;
            if (steps > 4u) steps = 4;
            while (steps--) {
                int32_t d = sl_goal - sl_q8;
                sl_q8 = absi(d) < 12 ? sl_goal : sl_q8 + d * 2 / 5;
                if (wait_on && wait_i < ev_n) { d = (ev[wait_i].x << 4) - wait_x; wait_x = absi(d) < 16 ? ev[wait_i].x << 4 : wait_x + d / 4; }
            }
            if (redraw || anim) {
                redraw = 0;
                cv_begin(240, 240, C_BG);
                noclip();
                switch (page) {
                case P_TABLE: draw_table(); break;
                case P_LIST: draw_list(); break;
                case P_PLAY: draw_play(); break;
                case P_METRO: draw_metro(); break;
                case P_QUIZ: draw_quiz(); break;
                case P_SET: draw_set(); break;
                case P_MENU: draw_menu(); break;
                default: draw_help(); break;
                }
                idle_ok = 1;
                cv_blit(0, 0);
                lcd_sync();
                idle_ok = 0;
            }
        }

        if (dirty_set && snd_quiet() && !wait_on && fm1_ms - t_set > 2500u) {     /* (a flash erase stops the sound) */
            settings_save(&set, sizeof set);
            dirty_set = 0;
        }
    }
}
