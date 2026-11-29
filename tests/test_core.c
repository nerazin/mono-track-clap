/* Regression test for mono_track.h that needs no firmware.
 *
 * The expected hashes come from Monomachine OS 1.32B itself. For each machine
 * the stimulus in stimulus.h (notes, bends, tempo, moves of every knob on
 * every page and every LFO parameter, and for the FX machines noise into the
 * input) went through the firmware's whole track in an emulator, and the 32 output words of each block were hashed. The
 * main-CPU hashes come from running the main OS's own LFO, apply and slew code
 * in a 68020 emulator (lab golden_host.py), the second with KIT ASSIGN's VEL and
 * KEY rows. */
#include <stdio.h>
#include <stdlib.h>
#include "../source/mono_track.h"
#include "stimulus.h"

static const uint32_t expect_track[MT_MACHINES] = {0xa26f567au, 0x8180bae7u, 0xb5c3f419u, 0xcafa0803u, 0x4ce5591du, 0xb9032731u, 0x6fc356dau, 0x99005988u,
   0x7ffe5b3bu, 0xb27d9859u, 0xd5df00b7u, 0x269ef810u, 0x3013359au, 0xe2667fceu, 0x88c4c553u};
#define EXPECT_TABLE 0x00e321fau
#define EXPECT_HOST 0xe67ee683u
#define EXPECT_HOST_ASSIGN 0xa3b94baau

/* assign: KIT ASSIGN's VEL and KEY rows edited and their controllers moved too */
static uint32_t host_hash(int assign) {
   static MtHost h;
   memset(&h, 0, sizeof h);
   static const int d[8] = {0, 64, 0, 0, 0, 64, 0, 0};
   for (int l = 0; l < 3; ++l) for (int k = 0; k < 8; ++k) h.raw[l][k] = d[k];
   h.level = 100 << 16;
   mt_host_reset(&h);
   h.word[W_TICK] = 2880;
   mt_host_rebuild(&h, NULL);
   for (int l = 0; l < 3; ++l) mt_lfo_evaluate(&h, l, 0, 0);
   st_seed = 77;
   int row[4][3] = {{2, 5, 0}, {1, 0, 0}, {0, 0, 0}, {0, 0, 0}}, ctl[2] = {0, 0};   /* VEL 1, KEY 1, VEL 2, KEY 2; VEL, KEY */
   uint32_t x = 2166136261u;
   for (int f = 0; f < 6000; ++f) {
      if (st_rnd(6) == 0) { const int l = (int)st_rnd(3), k = (int)st_rnd(8); h.raw[l][k] = (int32_t)st_rnd(128); }
      if (st_rnd(4) == 0) { const int k = (int)st_rnd(32); h.knob[k] = (int32_t)st_rnd(128) << 16; }
      if (st_rnd(90) == 0) h.word[W_TICK] = 720 + (int32_t)st_rnd(6481);
      if (st_rnd(25) == 0) h.lfo_trig = 1;
      if (assign) {
         if (st_rnd(20) == 0) { const int i = (int)st_rnd(4); row[i][0] = (int)st_rnd(9); row[i][1] = (int)st_rnd(8); row[i][2] = (int)st_rnd(128) - 64; }
         if (st_rnd(12) == 0) { ctl[1] = (int)st_rnd(128); ctl[0] = (int)st_rnd(128); }
         for (int i = 0; i < 4; ++i) h.assign[i] = (MtAssign){row[i][0], row[i][1], mt_assign_value(ctl[i & 1], row[i][0], row[i][1], row[i][2])};
      }
      mt_host_frame(&h, NULL);
      for (int w = 0; w < 24; ++w) x = st_fnv(x, h.block[w]);
      x = st_fnv(x, h.block[W_PMOD]);
      x = st_fnv(x, h.block[W_LEVEL]);
      for (int w = 0; w < 8; ++w) x = st_fnv(x, h.block[W_SYN + w]);
      for (int l = 0; l < 3; ++l) { x = st_fnv(x, h.lfo[l].pos); x = st_fnv(x, h.lfo[l].acc); }
   }
   return x;
}

int main(void) {
   mt_tables();
   int bad = 0;
   uint32_t t = 2166136261u;
   for (int k = 0; k < 127; ++k) t = st_fnv(t, mt_fdecay[k]);
   if (t != EXPECT_TABLE) { printf("FAIL filter decay table: 0x%08x\n", t); bad = 1; }
   const uint32_t hh = host_hash(0), ha = host_hash(1);
   if (hh != EXPECT_HOST) { printf("FAIL main CPU (LFOs, slew): 0x%08x\n", hh); bad = 1; }
   if (ha != EXPECT_HOST_ASSIGN) { printf("FAIL main CPU with KIT ASSIGN: 0x%08x\n", ha); bad = 1; }
   static MtHost h;
   static MonoTrack track;
   for (int m = 0; m < MT_MACHINES; ++m) {
      st_seed = 1000u + (uint32_t)m;
      st_kit(&h, m);
      mt_reset(&track, m, h.word[W_PITCH]);
      st_in_seed = 99;
      uint32_t x = 2166136261u;
      for (long b = 0; b < 12000; ++b) {
         if (b % 3 == 0) st_frame(&h, b / 3);
         if (MT_FX(m)) st_input(b, track.in, track.ext);
         int32_t out[2][MT_FRAMES];
         mt_block(&track, h.block, out);
         for (int i = 0; i < MT_FRAMES; ++i) { x = st_fnv(x, out[0][i]); x = st_fnv(x, out[1][i]); }
         h.block[W_NOTE] = h.block[W_FTRIG] = 0;
      }
      if (x != expect_track[m]) { printf("FAIL machine %d: 0x%08x\n", m, x); bad = 1; }
   }
   /* SCALE SETUP (checked against the firmware in lab/track/scalecheck.py): with length and speed unchanged,
    * clocking keeps the playhead where mt_seq_at places it after a jump, and each step runs on its first clock */
   for (int len = 2; len <= MT_STEPS; ++len)
      for (int sp = 0; sp < 4; ++sp) {
         MtSeq q, r;
         mt_seq_at(&q, -500, len, sp);
         for (int64_t c = -500; c < 2500 && !bad; ++c) {
            const int n = mt_clocks[sp], into = (int)(((c % n) + n) % n), run = mt_seq_clock(&q, len, sp);
            const int64_t steps = (c - into) / n;
            mt_seq_at(&r, c + 1, len, sp);
            if (memcmp(&q, &r, sizeof q) || run != (into ? -1 : (int)(((steps % len) + len) % len))) {
               printf("FAIL playhead: length %d speed %d clock %lld\n", len, sp, (long long)c);
               bad = 1;
            }
         }
      }
   /* what SPD's note values rest on: a cycle lasts 512 / (SPD x MULT) beats. Over 300 steps of 384 samples the
    * phase is within one unit of the step's own rounding, which the remainder carries. */
   for (int tick = 720; tick <= 7200 && !bad; tick += 1296)
      for (int mult = 0; mult < 7; ++mult)
         for (int spd = 0; spd < 128 && !bad; ++spd) {
            memset(&h, 0, sizeof h);
            h.shadow[0][L_SPD] = spd << 16;
            h.shadow[0][L_MULT] = ((mult * 128 + 6) / 7) << 16;
            int64_t phase = 0;
            for (int n = 0; n < 300; ++n) { mt_lfo_step(&h, 24, tick); phase += h.lfo[0].inc; }
            const double beats = 300 * 384 / 44100.0 * tick / 24 / 60, cycles = beats * (spd << mult) / 512;
            if (fabs(phase / 8388608.0 - cycles) > (64 << mult) / 8388608.0) {
               printf("FAIL cycle: SPD %d MULT %d tick %d: %.9g, not %.9g\n", spd, 1 << mult, tick, phase / 8388608.0, cycles);
               bad = 1;
            }
         }
   /* what DTIM's rest on: the echo of a step comes (DTIM + 1) / 256 of a whole note after it, DTIM rounded, give or
    * take the 2 to 4 samples of the delay's own filters and a thousandth where the line is slowed down */
   static MonoDelay dl;
   for (int bpm = 60; bpm <= 300 && !bad; bpm += bpm < 120 ? 60 : 180)
      for (int k = 0; k < 255 && !bad; ++k) {   /* halves too: 63.5 is 64's */
         const int32_t ctl[MD_CONTROLS] = {k << 15, 0, 0, 127 << 16, 127 << 16}, full = 0x400000;
         const double want = ((k + 1) / 2 + 1) / 256.0 * 240 / bpm * 44100;
         md_reset(&dl);
         md_settle(&dl, ctl[MD_TIME], (uint32_t)(24 * bpm));
         int64_t n = 0;
         int came = 0;
         for (; !came && n < 1.1 * want + 400; n += !came) {
            static int32_t in[2][MD_FRAMES], out[2][MD_FRAMES];
            const int j = (int)(n % MD_FRAMES);
            if (!j) {
               for (int i = 0; i < MD_FRAMES; ++i) in[0][i] = in[1][i] = n ? full : 0;   /* it steps at sample 16 */
               md_block(&dl, ctl, (uint32_t)(24 * bpm), (const int32_t (*)[MD_FRAMES])in, out);
            }
            came = abs(out[0][j]) > full * 0.45;
         }
         const double off = n - MD_FRAMES - want;
         if (!came || off < -0.0012 * want - 1 || off > 0.0012 * want + 5) {
            printf("FAIL echo: DTIM %.1f at %d BPM after %.0f samples, not %.0f\n", k / 2.0, bpm, off + want, want);
            bad = 1;
         }
      }
   puts(bad ? "FAILED" : "PASS: tables, main CPU and all fifteen tracks match the firmware's hashes; the playhead keeps its place; the LFO cycles last 512 / (SPD x MULT) beats; the echoes come (DTIM + 1) / 256 notes later");
   return bad;
}
