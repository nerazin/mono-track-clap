/* mono_track_units.h - what a knob's word does, in Hz, milliseconds, dB and so on:
 * the FX machines' SYN knobs, the AMP and FILT pages and LEVEL. Worked out from the
 * cores, with their rounding, and measured against them in tests/test_core.c.
 * C99 and libm. SPDX-License-Identifier: GPL-3.0-only */
#ifndef MONO_TRACK_UNITS_H
#define MONO_TRACK_UNITS_H

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <strings.h>
#include "mono_track.h"

typedef enum {
   MU_NONE, MU_INP, MU_SPD, MU_SPD16, MU_FAST, MU_SLOW, MU_THRS, MU_RAT, MU_GAIN, MU_DEC, MU_GATE, MU_HP, MU_LP, MU_LP_CH,
   MU_DEL_CH, MU_DEL_FL, MU_DEP_CH, MU_DEP_FL, MU_CNTR, MU_FB_CH, MU_FB_PH, MU_FB_FL, MU_WID, MU_WID_CH,
   MU_ATK, MU_HOLD, MU_ADEC, MU_DIST, MU_VOL, MU_PORT, MU_BASE, MU_BASE_KEY, MU_WDTH, MU_WDTH_KEY, MU_FDEC, MU_OFS
} MuKind;
/* MU_NOTE: a length in whole notes. MU_TIMES: to the note's frequency. */
typedef enum { MU_HZ, MU_MS, MU_DB, MU_PERCENT, MU_RATIO, MU_DEGREES, MU_NOTE, MU_TIMES, MU_OCT } MuUnit;

/* Knobs not listed have no unit of their own: MIX, EXT, WAVE, DAMP (each delay line has its corner), PHASER's DEP, PAN, HPQ, LPQ.
 * BASE and WDTH are MU_BASE_KEY and MU_WDTH_KEY while the filter's key tracking is on. Ids as the plug-in's parameters have them. */
enum { MU_ID_BASE = 16, MU_ID_LEVEL = 56 };
static MuKind mu_kind(int machine, int id) {
   static const uint8_t page[2][8] = {
      {MU_ATK, MU_HOLD, MU_ADEC, MU_ADEC, MU_DIST, MU_VOL, 0, MU_PORT},                       /* AMP */
      {MU_BASE, MU_WDTH, 0, 0, MU_ATK, MU_FDEC, MU_OFS, MU_OFS},                              /* FILT */
   };
   if (id >= 8 && id < 24) return (MuKind)page[id / 8 - 1][id % 8];
   if (id == MU_ID_LEVEL) return MU_VOL;
   static const uint8_t kind[MT_MACHINES - MT_THRU][8] = {
      {0, 0, 0, 0, 0, 0, 0, MU_INP},                                                          /* THRU */
      {MU_DEC, 0, MU_GATE, 0, MU_HP, MU_LP, 0, MU_INP},                                       /* REVERB */
      {MU_DEL_CH, MU_DEP_CH, MU_SPD16, 0, MU_FB_CH, MU_WID_CH, MU_LP_CH, MU_INP},             /* CHORUS */
      {MU_FAST, MU_SLOW, MU_THRS, 0, MU_RAT, MU_GAIN, MU_FAST, MU_INP},                       /* DYNAMIX */
      {0, 0, 0, 0, 0, 0, 0, MU_INP},                                                          /* RINGMOD */
      {MU_CNTR, 0, MU_SPD, 0, MU_FB_PH, MU_WID, 0, MU_INP},                                   /* PHASER */
      {MU_DEL_FL, MU_DEP_FL, MU_SPD, 0, MU_FB_FL, MU_WID, 0, MU_INP},                         /* FLANGER */
   };
   return MT_FX(machine) && id >= 0 && id < 8 ? (MuKind)kind[machine - MT_THRU][id] : MU_NONE;
}
/* The knob a value also depends on: DEP sweeps by a part of DEL, WDTH counts from BASE. -1: none. */
static int mu_beside(MuKind kind) {
   return kind == MU_DEP_CH || kind == MU_DEP_FL ? 0 : kind == MU_WDTH ? MU_ID_BASE : -1;
}
/* The step the DEC and REL of both envelopes are read at: what is past a whole one is the next one's. */
static int mu_step_up(int32_t w) { const int k = mf_hi(mf_rnd((mf_w(w) + mf_w(0x7fff)) >> 16)); return k < 0 ? 0 : k > 128 ? 128 : k; }
/* The step of a knob that is read in whole ones; 0 for the others. REVERB's DEC goes in steps of two. */
static int mu_step(MuKind kind, int32_t w) {
   switch (kind) {
   case MU_FAST: case MU_SLOW: case MU_DEC: case MU_HP: case MU_LP: case MU_LP_CH: case MU_ATK: case MU_PORT: return w >> 16;
   case MU_ADEC: case MU_FDEC: return mu_step_up(w);
   default: return 0;
   }
}
static MuUnit mu_unit(MuKind kind) {
   switch (kind) {
   case MU_SPD: case MU_SPD16: case MU_HP: case MU_LP: case MU_LP_CH: case MU_CNTR: return MU_HZ;
   case MU_FB_CH: case MU_FB_PH: case MU_FB_FL: return MU_PERCENT;
   case MU_INP: case MU_THRS: case MU_GAIN: return MU_DB;
   case MU_WID: case MU_WID_CH: return MU_DEGREES;
   case MU_RAT: return MU_RATIO;
   case MU_BASE: case MU_WDTH: return MU_HZ;
   case MU_BASE_KEY: case MU_WDTH_KEY: return MU_TIMES;
   case MU_DIST: case MU_VOL: return MU_DB;
   case MU_HOLD: case MU_PORT: return MU_NOTE;
   case MU_OFS: return MU_OCT;
   default: return MU_MS;
   }
}

/* A sine LFO's rate word: SPD^2 x scale, cut off twice. */
static double mu_rate_hz(int32_t w, int32_t scale) {
   const int32_t rate = mp_sat(mp_mpy(mp_sat(mp_mpy(w, w)), scale));
   return rate / 8388608.0 * 44100 / (2 * 3.14159265358979323846);
}
/* Where y += c (x - y) is 3 dB down; infinite if it nowhere is. */
static double mu_lowpass_hz(int32_t coef) {
   const double c = coef / 8388608.0, a = 1 - c, x = (1 + a * a - 2 * c * c) / (2 * a);
   return x < -1 ? INFINITY : acos(x) * 44100 / (2 * 3.14159265358979323846);
}
/* Where the first-order high-pass with the pole 1 - c is 3 dB below its top. */
static double mu_highpass_hz(int32_t coef) {
   const double a = 1 - coef / 8388608.0;
   return acos(2 * a / (1 + a * a)) * 44100 / (2 * 3.14159265358979323846);
}

/* The filter's positions, 128 an octave, without the envelope and the key: the high-pass at BASE, the low-pass WDTH above it.
 * The resonators go from 0 (3.64 Hz) to 0x63f (21 kHz). */
static mc_acc mu_base(int32_t w) {
   const mc_acc a = mc_rnd(mc_mpy(w, 0x800) - mc_w(0x80));
   return a >= mc_w(0x700) ? mc_w(0x700) : a;
}
static double mu_place_hz(int place) { return mc_omega(place < 0 ? 0 : place > 0x63f ? 0x63f : place) * 88200 / (2 * 3.14159265358979323846); }
/* With the key tracking a position is the note's pitch above: the machine's frequency x 2^(position / 128 - 1). */
static double mu_place_times(int place) { return exp2(place / 128.0 - 1); }
/* The blocks in which a level that is multiplied by d each block, and cut off to 24 bits, falls by 60 dB. While it loses many LSBs a
 * block the cut takes another half on average; below that it is summed up over the levels at which it loses 1, 2, 3... of them. */
static double mu_fall_blocks(int32_t d) {
   const double lose = 1 - d / 8388608.0, full = MF_ONE, low = 0.001 * MF_ONE;
   double blocks = 0, at = fmin(full, 200 / lose);
   if (full > at || at < low) blocks = log((full * lose + 0.5) / (fmax(at, low) * lose + 0.5)) / -log1p(-lose);
   for (int m = 1; m <= 200; ++m)
      if (m / lose > low && (m - 1) / lose < at) blocks += (fmin(at, m / lose) - fmax(low, (m - 1) / lose)) / m;
   return blocks;
}

/* What word w does, in the unit of mu_unit. beside: the word of the knob mu_beside names.
 * Infinite: GATE off, LP and WDTH open, a decay that holds, INP and VOL at 0. 0: an LFO stands still, no HOLD, PORT off. */
static double mu_value(MuKind kind, int32_t w, int32_t beside) {
   const double t = w / 8388608.0;
   const int k = w >> 16;
   switch (kind) {
   case MU_INP: return w ? 40 * log10(2 * t) : -INFINITY;                                      /* x 4 INP^2 */
   case MU_SPD: return mu_rate_hz(w, 0x9566);
   case MU_SPD16: return mu_rate_hz(w, 0x956);
   case MU_FAST: return 0.25 * pow(200, k / 128.0);                                            /* to within -20 dB */
   case MU_SLOW: return 2.5 * pow(60, k / 128.0);
   case MU_THRS: return -(25 - 24 * t) * 10 * log10(2);                                        /* in octaves of power */
   case MU_RAT: return 1 / (1 - 2 * t * 0x3fc000 / 8388608.0);
   case MU_GAIN: return 20 * log10(1 + 255 * t * t);
   case MU_DEC: return 400 * pow(10, (w >> 17) / 63.0);                                        /* to -60 dB */
   case MU_GATE: {                                                                             /* GATE^2 / 4 blocks */
      const mr_acc hold = mr_mpy(w, w) >> 11;
      return hold > mr_w(0xfa0) ? INFINITY : mr_sat(hold) * 16 / 44.1;
   }
   case MU_HP: return mu_highpass_hz(mr_coef[k & 127]);
   case MU_LP: return mu_lowpass_hz(mr_coef[k & 127]);
   case MU_LP_CH: return mu_lowpass_hz(md_coef[k & 127]);
   case MU_DEL_CH: return (16 + 992 * t) / 44.1;
   case MU_DEL_FL: return (-mfl_target(w) - 1) / 44.1;                                         /* in whole samples */
   case MU_DEP_CH: return t * 992 * (beside / 8388608.0) / 44.1;                               /* of DEL beyond its 16 samples */
   case MU_DEP_FL: return t * (-mfl_target(beside) - 2) / 44.1;
   case MU_CNTR: { const double g = 2 * t - 1; return acos(fmax(-1, fmin(1, -2 * g / (1 + g * g)))) * 22050 / 3.14159265358979323846; }   /* the middle notch */
   case MU_FB_CH: return -100 * (t + 0xfd71 / 8388608.0);
   case MU_FB_PH: return 100 * (2 * t - 1);
   case MU_FB_FL: return 99 * fmax(-1, fmin(1, (128 * t - 64) / 63));
   case MU_WID: return (w >> 12) * 180.0 / 2048;                                               /* both sides turn by half of it */
   case MU_WID_CH: return (w >> 12) * 90.0 / 2048;                                             /* only the right one */
   case MU_ATK: return ceil(8388608.0 / mf_attack[k & 127]) * 16 / 44.1;                       /* to full, from nothing */
   case MU_ADEC: { const int s = mu_step_up(w); return s < 127 ? mu_fall_blocks(-mf_decay[s]) * 16 / 44.1 : s > 127 ? 0 : INFINITY; }   /* to -60 dB */
   case MU_FDEC: { const int32_t fall = mt_fdecay[mu_step_up(w)]; return fall ? ceil((double)MF_ONE / fall) * 16 / 44.1 : INFINITY; }    /* to nothing */
   case MU_HOLD: return w < 0x10000 ? 0 : t;                                                   /* HOLD / 32 beats */
   case MU_PORT: return k ? 1073741824.0 * 16 / (mf_port[k & 127] * 24.0 * 44100 * 60) / 4 : 0;   /* any interval takes as long */
   case MU_VOL: return w ? 40 * log10(t) : -INFINITY;                                          /* its square */
   case MU_DIST: {   /* into the filter below the centre, into the clipper above */
      const int32_t twice = mc_sat(mc_w(w) * 2), over = w < 0x400000 ? 0 : mc_sat(mc_w(w) * 2 - mc_w(0x800000));
      const double post = mc_sat(mc_mpy(0x7deccd, mc_sat(mc_mpy(over, over))) + mc_w(0x021333));
      return 20 * log10(mc_drive[twice >> 15] / (double)mc_drive[255] * post / 0x021333);
   }
   case MU_OFS: return mt_depth(w) / 8388608.0 * 14;                                           /* 0x700 positions */
   case MU_BASE: return mu_place_hz(mc_hi(mu_base(w)));
   case MU_BASE_KEY: return mu_place_times(mc_hi(mu_base(w)));
   case MU_WDTH: case MU_WDTH_KEY: {
      const int place = mc_hi(mu_base(beside) + mc_mpy(w, 0x800)), lowest = kind == MU_WDTH ? 0 : 21;   /* note 0 */
      return place + lowest >= 0x63f ? INFINITY : kind == MU_WDTH ? mu_place_hz(place) : mu_place_times(place);
   }
   default: return 0;
   }
}

/* ---- as texts ---------------------------------------------------------------- */

#define MU_MINUS "\xe2\x88\x92"
#define MU_PLUSMINUS "\xc2\xb1"
#define MU_DEGREE "\xc2\xb0"
#define MU_CROSS "\xc3\x97"

/* Three digits of a number that is not negative. */
static void mu_digits(double x, const char *unit, char *out, size_t cap) {
   snprintf(out, cap, "%.*f%s", x < 0.005 || x >= 99.95 ? 0 : x < 9.995 ? 2 : 1, x, unit);
}
static void mu_text(MuKind kind, double x, char *out, size_t cap) {
   const bool rate = kind == MU_SPD || kind == MU_SPD16;
   const char *sign = x < 0 ? MU_MINUS : "+";
   char t[32];
   switch (mu_unit(kind)) {
   case MU_HZ:
      if (rate && !(x > 0)) snprintf(out, cap, "stopped");
      else if (isinf(x)) snprintf(out, cap, "open");
      else if (rate && x < 0.0995) mu_digits(1 / x, " s", out, cap);   /* slower, its period says more */
      else if (x >= 999.5) mu_digits(x / 1000, " kHz", out, cap);
      else mu_digits(x, " Hz", out, cap);
      break;
   case MU_MS:
      if (isinf(x)) { snprintf(out, cap, kind == MU_GATE ? "off" : "holds"); break; }
      if (x >= 999.5) mu_digits(x / 1000, " s", t, sizeof t);
      else if (kind == MU_SLOW) snprintf(t, sizeof t, "%.*f ms rise", x < 9.95, x);   /* only while the gain's target rises */
      else mu_digits(x, " ms", t, sizeof t);
      snprintf(out, cap, "%s%s", mu_beside(kind) >= 0 ? MU_PLUSMINUS : "", t);
      break;
   case MU_DB:
      if (isinf(x)) snprintf(out, cap, MU_MINUS "\xe2\x88\x9e dB");
      else snprintf(out, cap, "%s%.1f dB", fabs(x) < 0.05 ? "" : sign, fabs(x));
      break;
   case MU_PERCENT: snprintf(out, cap, "%s%.*f%%", fabs(x) < 0.05 ? "" : sign, fabs(x) < 99.95, fabs(x)); break;
   case MU_RATIO: mu_digits(x, ":1", out, cap); break;
   case MU_DEGREES: snprintf(out, cap, "%.0f" MU_DEGREE, x); break;
   case MU_TIMES:
      if (isinf(x)) { snprintf(out, cap, "open"); break; }
      mu_digits(x, "", t, sizeof t);
      snprintf(out, cap, MU_CROSS "%s", t);
      break;
   case MU_OCT:
      mu_digits(fabs(x), " oct", t, sizeof t);
      snprintf(out, cap, "%s%s", fabs(x) < 0.005 ? "" : sign, t);
      break;
   case MU_NOTE: snprintf(out, cap, "%s", ""); break;   /* it takes the host's bar and tempo to say it */
   }
}
/* A text with a unit, as typed: "8 Hz", "1.2k", "250 ms", "-20 dB", "35%", "2:1", "90 deg", "x2", "-12 st". Its value in the knob's unit. */
static bool mu_read(MuKind kind, const char *text, double *x) {
   char t[48];
   size_t n = 0;
   while (*text == ' ') ++text;
   if (!strncmp(text, MU_PLUSMINUS, 2)) text += 2;
   if (!strncmp(text, MU_MINUS, 3)) { t[n++] = '-'; text += 3; }
   bool times = false;
   if (mu_unit(kind) == MU_TIMES) {   /* "x2" as "2x" */
      const size_t cross = !strncmp(text, MU_CROSS, 2) ? 2 : *text == 'x' || *text == 'X';
      text += cross;
      times = cross > 0;
   }
   if (strlen(text) >= sizeof t - n) return false;
   strcpy(t + n, text);
   for (n = strlen(t); n && t[n - 1] == ' '; --n) t[n - 1] = 0;
   char *unit = NULL;
   *x = strtod(t, &unit);
   if (unit == t || !isfinite(*x)) return false;
   while (*unit == ' ') ++unit;
   const bool ms = !strcasecmp(unit, "ms"), s = !strcasecmp(unit, "s");
   switch (mu_unit(kind)) {
   case MU_HZ:
      if ((kind == MU_SPD || kind == MU_SPD16) && (ms || s) && *x > 0) { *x = (ms ? 1000 : 1) / *x; return true; }   /* its period */
      if (!strcasecmp(unit, "khz") || !strcasecmp(unit, "k")) { *x *= 1000; return true; }
      return !strcasecmp(unit, "hz");
   case MU_MS:
      if (s) *x *= 1000;
      return ms || s || (kind == MU_SLOW && !strcasecmp(unit, "ms rise"));
   case MU_DB: return !strcasecmp(unit, "db");
   case MU_PERCENT: return !strcmp(unit, "%");
   case MU_RATIO: return !strcmp(unit, ":1");
   case MU_DEGREES: return !strcmp(unit, MU_DEGREE) || !strcasecmp(unit, "deg");
   case MU_TIMES:
      if (times) return !*unit;
      if (!strcasecmp(unit, "st")) { *x = exp2(*x / 12); return true; }
      if (!strcasecmp(unit, "oct")) { *x = exp2(*x); return true; }
      return !strcasecmp(unit, "x") || !strcmp(unit, MU_CROSS);
   case MU_OCT:
      if (!strcasecmp(unit, "st")) { *x /= 12; return true; }
      return !strcasecmp(unit, "oct");
   case MU_NOTE: return false;
   }
   return false;
}
static int32_t mu_word(double v) { return (int32_t)lrint(fmax(0, fmin(127, v)) * 65536); }
/* The knob's value that does x, in tenths: the nearest, of equal ones the lowest or whole. False: further than the knob goes. */
static bool mu_find(MuKind kind, double x, int32_t beside, double *v) {
   const MuUnit unit = mu_unit(kind);
   double best = INFINITY, lo = INFINITY, hi = -INFINITY;
   int at = 0;
   for (int k = 0; k <= 1270; ++k) {
      const double y = mu_value(kind, mu_word(k / 10.0), beside), gap = fabs(y - x);
      if (isinf(y) || (unit == MU_NOTE && !(y > 0))) continue;
      lo = fmin(lo, y);
      hi = fmax(hi, y);
      if (gap < best * (1 - 1e-9)) { best = gap; at = k; }
   }
   const double slack = 0.02 * fabs(x) + (unit == MU_NOTE || unit == MU_TIMES ? 0 : 0.06);   /* what a text's rounding takes */
   if (x < lo - slack || x > hi + slack) return false;
   *v = at / 10.0;
   char near[32], whole[32];   /* a whole value beside it that reads the same is the one meant */
   mu_text(kind, mu_value(kind, mu_word(*v), beside), near, sizeof near);
   for (int k = (at + 5) / 10, n = 0; n < 2 && unit != MU_NOTE; ++n, k = at / 10 + (at % 10 < 5)) {   /* the nearer one first */
      mu_text(kind, mu_value(kind, mu_word(k), beside), whole, sizeof whole);
      if (!strcmp(near, whole)) { *v = k; break; }
   }
   return true;
}
/* As typed, with a unit or a word. False: no such text, or out of reach. Not MU_NOTE's. */
static bool mu_typed(MuKind kind, const char *text, int32_t beside, double *v) {
   double x = 0;
   for (int k = 0; k <= 127; k += 127) {   /* the ends that are words: "stopped", "off", "open", "holds" */
      char t[32];
      mu_text(kind, mu_value(kind, k << 16, beside), t, sizeof t);
      if (!strcasecmp(text, t)) { *v = k; return true; }
   }
   return mu_read(kind, text, &x) && mu_find(kind, x, beside, v);
}

#endif
