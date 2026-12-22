/* SPDX-License-Identifier: GPL-3.0-only */
/* Proves on this computer, for every etude in every key, scale, clef and note size: the bars are full, every note is
 * on the trombone and its slide position plays it, names agree with pitches, and three notes are always on the screen. */
#define main host_main
#include "../build/dinghy/firmware/src/dinghy.c"
#undef main
static int bad;
#define FAIL(...) do { if (bad++ < 30) printf("FAIL " __VA_ARGS__); } while (0)
int main(void)
{
    uint32_t n, i, z, mode, combos = 0, minvis = 99, maxn = 0, widest = 0;
    int32_t t;
    static const int8_t LP[7] = {0, 2, 4, 5, 7, 9, 11};
    for (i = 0; i < sizeof SET0; i++) ((uint8_t *)&set)[i] = SET0[i];
    /* the positions a teacher would give */
    { static const uint8_t W[][2] = {{40,7},{41,6},{42,5},{43,4},{44,3},{45,2},{46,1},{47,7},{48,6},{49,5},{50,4},{51,3},{52,2},{53,1},{54,5},{55,4},{56,3},{57,2},{58,1},
        {59,4},{60,3},{61,2},{62,1},{63,3},{64,2},{65,1},{66,3},{67,2},{68,3},{69,2},{70,1},{72,1},{74,1},{77,1},{34,1},{28,7}};
      for (i = 0; i < sizeof W / 2; i++) if (best_pos(W[i][0], 0, 0) != W[i][1]) FAIL("position of %u: %u\n", W[i][0], best_pos(W[i][0], 0, 0));
      if (best_pos(39, 0, 0) || best_pos(39, 1, 0) != 3 || best_pos(48, 1, 0) != 1 || best_pos(47, 1, 0) != 2 || best_pos(41, 1, 0) != 1) FAIL("valve\n"); }
    for (mode = 0; mode < NMODE; mode++)
        for (t = -7 - MODES[mode].sig; t <= 7 - MODES[mode].sig; t++) {
            uint32_t pc, cnt = 0;
            key_make(&K, t, mode);
            for (pc = 0; pc < 12u; pc++) {
                int32_t f = K.f[pc], a; char b[16];
                cnt += K.mask >> pc & 1u;
                if (f_pc(f) != pc || f_alt(f) < -2 || f_alt(f) > 2) FAIL("spelling mode %u tonic %d pc %u f %d\n", mode, t, pc, f);
                for (i = 24 + pc; i < 90u; i += 12) {
                    int32_t st = note_step(&K, i, &a);
                    if (st / 7 * 12 + 12 + LP[st % 7] + a != (int32_t)i) FAIL("step of %u\n", i);
                    name_de_oct(b, &K, i); name_en_oct(b, &K, i);
                }
            }
            if (cnt != (MODES[mode].n ? MODES[mode].n : 12u)) FAIL("scale size mode %u tonic %d: %u\n", mode, t, cnt);
            for (n = 0; n < NET; n++) {
                if (ET[n].fixed && (mode || t)) continue;
                etude_load(n, (uint32_t)(t + 9) * 31u + mode);
                combos++;
                if (ev_n > maxn) maxn = ev_n;
                if (ev_n >= MAXEV) FAIL("%s: too many notes\n", ET[n].en);
                if (mk_t % mk_bar) FAIL("%s: last bar not full (%u)\n", ET[n].en, mk_t % mk_bar);
                for (i = 0; i < ev_n; i++) {
                    if (ev[i].t / mk_bar != (ev[i].t + ev[i].dur - 1u) / mk_bar) FAIL("%s: note %u over a bar line (tick %u)\n", ET[n].en, i, ev[i].t);
                    if (!ev[i].m) continue;
                    if (ev[i].m < 28u || ev[i].m > 77u) FAIL("%s mode %u tonic %d: note %u out of range\n", ET[n].en, mode, t, ev[i].m);
                    if (ev[i].pos < 1u || ev[i].pos > 7u || row_pos(ev[i].row, ev[i].m, 0) != ev[i].pos) FAIL("%s: note %u (%u) not in position %u\n", ET[n].en, i, ev[i].m, ev[i].pos);
                }
                for (z = 0; z < sizeof MSPACE; z++) {
                    int32_t p;
                    sc_z = z; lay_out();
                    if ((uint32_t)sc_total > widest) widest = (uint32_t)sc_total;
                    if (sc_total > 65535) FAIL("%s: too wide\n", ET[n].en);
                    { uint32_t vis = 0; for (i = 0; i < ev_n; i++) if (ev[i].m && (int32_t)ev[i].x - score_start() <= 231) vis++; if (vis < 3u) FAIL("%s size %u: %u notes before the start\n", ET[n].en, z, vis); }
                    for (p = 0; p < (int32_t)ev_len * 256; p += 512) {
                        uint32_t cur, vis = 0;
                        int32_t s = score_scroll(score_x(p, &cur));
                        for (i = 0; i < ev_n; i++) if (ev[i].m && (int32_t)ev[i].x - s >= 9 && (int32_t)ev[i].x - s <= 231) vis++;
                        if (vis < minvis) minvis = vis;
                        if (vis < 3u) { FAIL("%s size %u: %u notes at tick %d\n", ET[n].en, z, vis, p >> 8); break; }
                    }
                }
            }
        }
    printf("%u etudes, %u etude/key pairs, at least %u notes on the screen, at most %u events, %u px: %s\n", (unsigned)NET, combos, minvis, maxn, widest, bad ? "FAILED" : "ok");
    return bad != 0;
}
