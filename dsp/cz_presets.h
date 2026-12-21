/* SPDX-License-Identifier: MPL-2.0 */
/* CZ-PHASE 64 Factory Presets (P00 .. P63)
 * Inspired by the 1984-1986 Casio CZ-101, CZ-1000, CZ-5000, and CZ-1 ROM libraries.
 *
 * Categories:
 *   P00-P07 : Brass & Poly Leads
 *   P08-P17 : Electric Pianos, Keys & Organs
 *   P18-P25 : Classic CZ Basses
 *   P26-P37 : Bells, Mallets, Plucks & Ring Mod
 *   P38-P49 : Strings, Choirs & Lush Pads
 *   P50-P57 : Woodwinds, Bowed & Breath (Phase Noise)
 *   P58-P63 : Vintage 1984 FX, Percussion & Init */
#pragma once
#include "cz_dsp.h"

/* Compact readable initializer macro matching cz_preset_t field order */
#define CZP(nm, lm, w1a, w1b, w2a, w2b, s2, dt, mx, \
            db, de, da, dd, ds, dr, dv, dk, \
            aa, ad, as, ar, av, \
            pd, pt, \
            vw, vr, vd, vdl, \
            vm, gl, ch, dm, dtm, dfb, rm, rs, sp) \
    { nm, lm, w1a, w1b, w2a, w2b, s2, dt, mx, \
      db, de, da, dd, ds, dr, dv, dk, \
      aa, ad, as, ar, av, \
      pd, pt, \
      vw, vr, vd, vdl, \
      vm, gl, ch, dm, dtm, dfb, rm, rs, sp }

static const cz_preset_t CZ_FACTORY[CZ_NFACTORY] = {
    /* ================= P00 - P07: BRASS & POLY LEADS ================= */

    /* P00: Iconic CZ-101 Brass Ensemble 1 */
    CZP("BRASS ENS 1", CZ_LINE_11, CZ_W_SAW, CZ_W_SAW, CZ_W_SAW, CZ_W_SAW,   0,  9, 60,
        14, 78, 16, 44, 58, 34, 65, 30,
         8, 30, 82, 34, 55,
         1, 10,
        CZ_VIB_TRI, 42,  6, 50,
        CZ_VMODE_POLY8,  0, CZ_CHR_I,   10, 48, 25, 28, 52, 46),

    /* P01: Big Dual-Line Detuned Syn Brass */
    CZP("SYN BRASS 2", CZ_LINE_12, CZ_W_SAW, CZ_W_SPL, CZ_W_RSW, CZ_W_SAW,   0, -11, 58,
        18, 80, 12, 38, 62, 30, 75, 28,
         4, 26, 86, 30, 60,
         2,  8,
        CZ_VIB_TRI, 46,  4, 45,
        CZ_VMODE_POLY8,  0, CZ_CHR_II,   8, 42, 22, 24, 48, 56),

    /* P02: Warm French Horn */
    CZP("FRENCH HORN", CZ_LINE_12, CZ_W_RTR, CZ_W_SAW, CZ_W_SAW, CZ_W_RTR,   0,  5, 42,
        10, 56, 32, 48, 66, 42, 60, 45,
        24, 34, 84, 42, 65,
        -1, 14,
        CZ_VIB_TRI, 38, 10, 62,
        CZ_VMODE_POLY8,  0, CZ_CHR_OFF,  0, 40, 20, 40, 68, 34),

    /* P03: Expressive Solo Trumpet */
    CZP("SOLO TRUMPT", CZ_LINE_1,  CZ_W_SAW, CZ_W_PLS, CZ_W_SAW, CZ_W_SAW,   0,  0, 50,
        22, 68, 18, 36, 72, 24, 72, 35,
        12, 22, 88, 22, 70,
        -2, 12,
        CZ_VIB_TRI, 48, 16, 56,
        CZ_VMODE_MONO,  12, CZ_CHR_OFF, 14, 44, 24, 34, 58, 20),

    /* P04: 80s CZ Poly Lead */
    CZP("CZ POLY LED", CZ_LINE_12, CZ_W_SPL, CZ_W_SAW, CZ_W_PLS, CZ_W_SQR,  12,  7, 36,
        26, 66,  4, 42, 68, 28, 55, 25,
         2, 24, 88, 28, 45,
         0,  0,
        CZ_VIB_TRI, 50, 12, 40,
        CZ_VMODE_POLY8,  0, CZ_CHR_II,  26, 52, 42, 24, 50, 52),

    /* P05: Resonant Trapezoid Funk Sync Lead */
    CZP("FUNK SYNC",   CZ_LINE_11, CZ_W_RTP, CZ_W_RSW, CZ_W_RTP, CZ_W_RTP,   0, 10, 55,
        24, 76,  2, 34, 44, 22, 80, 22,
         0, 28, 82, 22, 50,
         3, 10,
        CZ_VIB_TRI, 52, 10, 35,
        CZ_VMODE_POLY8,  0, CZ_CHR_I,   20, 38, 34, 18, 42, 44),

    /* P06: Squelchy Mono Acid PD Lead */
    CZP("ACID PD 303", CZ_LINE_1,  CZ_W_RSW, CZ_W_RTP, CZ_W_RSW, CZ_W_RSW,   0,  0, 50,
        16, 84,  0, 28, 18, 20, 88, 18,
         0, 34, 64, 20, 45,
         0,  0,
        CZ_VIB_TRI, 44,  0, 40,
        CZ_VMODE_MONO,  28, CZ_CHR_OFF, 28, 46, 48, 20, 44, 18),

    /* P07: Massive 4-Voice Unison Stack Lead */
    CZP("UNISON LEAD", CZ_LINE_12, CZ_W_SAW, CZ_W_SQR, CZ_W_RSW, CZ_W_SAW,   0, 14, 65,
        30, 68,  4, 40, 74, 26, 60, 24,
         2, 20, 92, 26, 40,
         0,  0,
        CZ_VIB_TRI, 48, 14, 45,
        CZ_VMODE_UNI4,  16, CZ_CHR_II,  24, 50, 38, 26, 54, 74),

    /* ================= P08 - P17: E.PIANOS, KEYS & ORGANS ================= */

    /* P08: Signature Casio CZ Electric Piano */
    CZP("CZ E.PIANO",  CZ_LINE_12, CZ_W_DBL, CZ_W_DBL, CZ_W_SAW, CZ_W_DBL,  12,  4, 28,
        12, 74,  0, 48, 18, 32, 82, 40,
         0, 68, 16, 36, 78,
         0,  0,
        CZ_VIB_TRI, 38,  4, 40,
        CZ_VMODE_POLY8,  0, CZ_CHR_I,   14, 54, 30, 34, 60, 48),

    /* P09: Sparkling Glass Tine EP */
    CZP("GLASS TINES", CZ_LINE_12, CZ_W_DBL, CZ_W_RTR, CZ_W_RTR, CZ_W_DBL,  12, -5, 42,
        16, 82,  0, 40, 12, 34, 88, 42,
         0, 66, 18, 42, 80,
         0,  0,
        CZ_VIB_TRI, 36,  6, 35,
        CZ_VMODE_POLY8,  0, CZ_CHR_II,  22, 58, 38, 42, 68, 58),

    /* P10: Funky CZ Clavinet */
    CZP("CLAVINET",    CZ_LINE_12, CZ_W_PLS, CZ_W_SPL, CZ_W_SAW, CZ_W_PLS,   0,  2, 48,
        24, 74,  0, 26, 14, 16, 90, 28,
         0, 38,  8, 14, 82,
         0,  0,
        CZ_VIB_TRI, 40,  0, 40,
        CZ_VMODE_POLY8,  0, CZ_CHR_OFF,  8, 28, 18, 16, 36, 30),

    /* P11: Crisp Baroque Harpsichord */
    CZP("HARPSICHORD", CZ_LINE_12, CZ_W_SAW, CZ_W_PLS, CZ_W_PLS, CZ_W_SAW,  12,  3, 44,
        38, 56,  0, 34, 32, 18, 40, 30,
         0, 48, 10, 18, 35,
         0,  0,
        CZ_VIB_TRI, 40,  0, 40,
        CZ_VMODE_POLY8,  0, CZ_CHR_OFF,  0, 40, 20, 36, 66, 44),

    /* P12: Cathedral Pipe Organ */
    CZP("PIPE ORGAN",  CZ_LINE_12, CZ_W_SQR, CZ_W_DBL, CZ_W_DBL, CZ_W_SQR,  12,  4, 56,
        42, 22,  8, 30, 80, 24, 15, 35,
         6, 18, 96, 26, 15,
         0,  0,
        CZ_VIB_TRI, 30,  2, 60,
        CZ_VMODE_POLY8,  0, CZ_CHR_I,    0, 40, 20, 56, 84, 52),

    /* P13: Percussive Jazz Drawbar Organ */
    CZP("JAZZ ORGAN",  CZ_LINE_12, CZ_W_SQR, CZ_W_DBL, CZ_W_DBL, CZ_W_SQR,  19,  3, 34,
        26, 48,  0, 16, 42, 14, 25, 32,
         0, 20, 92, 16, 20,
         0,  0,
        CZ_VIB_TRI, 66, 12, 20,
        CZ_VMODE_POLY8,  0, CZ_CHR_II,   0, 35, 18, 26, 52, 46),

    /* P14: Vintage Combo Reed Organ */
    CZP("REED ORGAN",  CZ_LINE_11, CZ_W_PLS, CZ_W_SPL, CZ_W_PLS, CZ_W_PLS,   0,  6, 54,
        48, 18,  4, 24, 78, 16, 20, 34,
         4, 18, 94, 18, 20,
         0,  0,
        CZ_VIB_TRI, 56, 10, 25,
        CZ_VMODE_POLY8,  0, CZ_CHR_II,  12, 42, 24, 28, 52, 40),

    /* P15: French Musette Accordion */
    CZP("ACCORDION",   CZ_LINE_11, CZ_W_SAW, CZ_W_PLS, CZ_W_SAW, CZ_W_SAW,   0, 14, 62,
        36, 30, 14, 30, 76, 20, 45, 36,
        10, 20, 92, 22, 55,
         0,  0,
        CZ_VIB_TRI, 48,  8, 42,
        CZ_VMODE_POLY8,  0, CZ_CHR_I,    0, 36, 18, 26, 48, 36),

    /* P16: Music-Box Celesta */
    CZP("CELESTA",     CZ_LINE_12, CZ_W_DBL, CZ_W_DBL, CZ_W_RTR, CZ_W_DBL,  12,  2, 46,
        14, 62,  0, 32,  8, 30, 76, 45,
         0, 52,  6, 40, 78,
         0,  0,
        CZ_VIB_TRI, 40,  0, 40,
        CZ_VMODE_POLY8,  0, CZ_CHR_I,   24, 52, 42, 44, 72, 56),

    /* P17: Quirky Chime Toy Piano */
    CZP("TOY PIANO",   CZ_LINE_RING, CZ_W_DBL, CZ_W_SQR, CZ_W_DBL, CZ_W_DBL, 19,  8, 34,
        20, 70,  0, 26, 10, 24, 80, 38,
         0, 44,  4, 28, 76,
         1,  4,
        CZ_VIB_TRI, 40,  0, 40,
        CZ_VMODE_POLY8,  0, CZ_CHR_OFF, 16, 44, 30, 36, 62, 40),

    /* ================= P18 - P25: CLASSIC CZ BASSES ================= */

    /* P18: Legendary CZ Resonant Saw Bass */
    CZP("RESO BASS",   CZ_LINE_11, CZ_W_RSW, CZ_W_SAW, CZ_W_RSW, CZ_W_RSW,   0,  6, 46,
        14, 82,  0, 28, 22, 20, 80, 25,
         0, 42, 48, 20, 62,
         0,  0,
        CZ_VIB_TRI, 40,  0, 40,
        CZ_VMODE_MONO,   8, CZ_CHR_OFF,  0, 40, 20, 10, 32, 16),

    /* P19: Iconic CZ-101 Elastic Rubber Bass */
    CZP("RUBBER BASS", CZ_LINE_12, CZ_W_DBL, CZ_W_SQR, CZ_W_SQR, CZ_W_DBL, -12,  4, 48,
        16, 76,  0, 24, 18, 18, 84, 24,
         0, 38, 44, 18, 66,
         4,  8,
        CZ_VIB_TRI, 40,  0, 40,
        CZ_VMODE_POLY8,  0, CZ_CHR_OFF,  0, 36, 18, 10, 30, 14),

    /* P20: Funky Velocity Slap Bass */
    CZP("SLAP BASS",   CZ_LINE_12, CZ_W_PLS, CZ_W_SPL, CZ_W_DBL, CZ_W_PLS,   0, -4, 44,
        12, 88,  0, 20, 14, 16, 94, 22,
         0, 34, 26, 16, 84,
         3,  6,
        CZ_VIB_TRI, 40,  0, 40,
        CZ_VMODE_POLY8,  0, CZ_CHR_I,    0, 34, 16, 12, 34, 22),

    /* P21: Deep Sub Phase-Distortion Bass */
    CZP("SUB PD BASS", CZ_LINE_12, CZ_W_DBL, CZ_W_DBL, CZ_W_SQR, CZ_W_SQR, -12,  3, 62,
         6, 42,  0, 32, 24, 22, 55, 35,
         0, 46, 68, 24, 50,
         0,  0,
        CZ_VIB_TRI, 40,  0, 40,
        CZ_VMODE_MONO,  10, CZ_CHR_OFF,  0, 40, 20,  6, 28,  8),

    /* P22: Punchy 80s Synth Bass 1 */
    CZP("SYNTH BASS1", CZ_LINE_11, CZ_W_SAW, CZ_W_SAW, CZ_W_SAW, CZ_W_SAW,   0,  8, 52,
        16, 74,  0, 26, 26, 18, 72, 26,
         0, 40, 56, 18, 58,
         0,  0,
        CZ_VIB_TRI, 40,  0, 40,
        CZ_VMODE_POLY8,  0, CZ_CHR_I,    0, 38, 18, 12, 34, 20),

    /* P23: 1984 Italo-Disco Octave Bass */
    CZP("ITALO BASS",  CZ_LINE_12, CZ_W_SAW, CZ_W_RSW, CZ_W_SAW, CZ_W_PLS, -12,  6, 56,
        22, 74,  0, 22, 28, 16, 76, 24,
         0, 34, 42, 16, 54,
         0,  0,
        CZ_VIB_TRI, 40,  0, 40,
        CZ_VMODE_POLY8,  0, CZ_CHR_I,   14, 38, 26, 12, 36, 30),

    /* P24: Squelching Glide Acid Bass */
    CZP("ACID BASS",   CZ_LINE_1,  CZ_W_RTP, CZ_W_RSW, CZ_W_RTP, CZ_W_RTP,   0,  0, 50,
        18, 82,  0, 24, 16, 18, 86, 20,
         0, 36, 46, 18, 50,
         0,  0,
        CZ_VIB_TRI, 40,  0, 40,
        CZ_VMODE_MONO,  24, CZ_CHR_OFF, 18, 42, 38, 14, 38, 14),

    /* P25: Iconic 90s House Organ Fifths Bass */
    CZP("HOUSE ORGAN", CZ_LINE_12, CZ_W_DBL, CZ_W_SQR, CZ_W_SQR, CZ_W_DBL,   7,  3, 52,
        16, 62,  0, 20, 24, 16, 72, 32,
         0, 32, 36, 18, 68,
         0,  0,
        CZ_VIB_TRI, 40,  0, 40,
        CZ_VMODE_POLY8,  0, CZ_CHR_I,   10, 42, 22, 18, 42, 34),

    /* ================= P26 - P37: BELLS, MALLETS, PLUCKS & RING MOD ================= */

    /* P26: Legendary CZ-101 "Fairy Tale" */
    CZP("FAIRY TALE",  CZ_LINE_12, CZ_W_DBL, CZ_W_RTR, CZ_W_RTR, CZ_W_DBL,  12,  5, 52,
        18, 76,  0, 46, 22, 48, 74, 42,
         0, 64, 24, 54, 72,
         0,  0,
        CZ_VIB_TRI, 42,  6, 48,
        CZ_VMODE_POLY8,  0, CZ_CHR_II,  30, 56, 46, 48, 76, 66),

    /* P27: Iconic 80s "Fantasy" Bell + Warm Pad */
    CZP("FANTASY",     CZ_LINE_RING, CZ_W_DBL, CZ_W_SPL, CZ_W_RTR, CZ_W_DBL, 12,  6, 44,
        24, 68,  2, 42, 48, 54, 70, 38,
         4, 56, 52, 60, 62,
         0,  0,
        CZ_VIB_TRI, 38,  8, 52,
        CZ_VMODE_POLY8,  0, CZ_CHR_ENS, 28, 60, 44, 52, 80, 72),

    /* P28: Classic CZ Ring Mod Metal Bell */
    CZP("METAL BELL",  CZ_LINE_RING, CZ_W_DBL, CZ_W_RTR, CZ_W_SAW, CZ_W_DBL, 19, 14, 74,
        26, 72,  0, 48, 16, 56, 76, 36,
         0, 68,  6, 62, 74,
         0,  0,
        CZ_VIB_TRI, 40,  0, 40,
        CZ_VMODE_POLY8,  0, CZ_CHR_I,   22, 54, 38, 48, 78, 54),

    /* P29: Deep Inharmonic Tubular Bells */
    CZP("TUBULAR BEL", CZ_LINE_RING, CZ_W_SQR, CZ_W_DBL, CZ_W_RTR, CZ_W_SQR, 14, 18, 68,
        22, 74,  0, 54, 14, 62, 72, 34,
         0, 72,  4, 68, 74,
         0,  0,
        CZ_VIB_TRI, 34,  4, 40,
        CZ_VMODE_POLY8,  0, CZ_CHR_OFF, 18, 62, 36, 56, 84, 50),

    /* P30: Motor-Vibrato Jazz Vibraphone */
    CZP("VIBRAPHONE",  CZ_LINE_12, CZ_W_DBL, CZ_W_DBL, CZ_W_RTR, CZ_W_DBL,  12,  2, 26,
         8, 58,  0, 38, 10, 38, 80, 46,
         0, 66, 12, 48, 82,
         0,  0,
        CZ_VIB_TRI, 48, 14, 18,
        CZ_VMODE_POLY8,  0, CZ_CHR_I,   14, 50, 26, 38, 64, 46),

    /* P31: Woody Concert Marimba */
    CZP("MARIMBA",     CZ_LINE_12, CZ_W_SQR, CZ_W_DBL, CZ_W_RTR, CZ_W_SQR,  12,  0, 22,
        10, 64,  0, 18,  4, 18, 84, 40,
         0, 34,  0, 22, 84,
         2,  4,
        CZ_VIB_TRI, 40,  0, 40,
        CZ_VMODE_POLY8,  0, CZ_CHR_OFF, 14, 44, 24, 30, 54, 40),

    /* P32: Warm Wooden Log Drum */
    CZP("LOG DRUM",    CZ_LINE_1,  CZ_W_DBL, CZ_W_SQR, CZ_W_DBL, CZ_W_DBL,   0,  0, 50,
         6, 52,  0, 16,  0, 14, 82, 38,
         0, 30,  0, 18, 86,
         7,  8,
        CZ_VIB_TRI, 40,  0, 40,
        CZ_VMODE_POLY8,  0, CZ_CHR_OFF, 18, 40, 28, 32, 56, 36),

    /* P33: African Thumb-Piano Kalimba */
    CZP("KALIMBA",     CZ_LINE_RING, CZ_W_DBL, CZ_W_DBL, CZ_W_RTR, CZ_W_DBL, 19,  5, 28,
        12, 66,  0, 22,  6, 22, 82, 42,
         0, 42,  2, 28, 82,
         1,  4,
        CZ_VIB_TRI, 40,  0, 40,
        CZ_VMODE_POLY8,  0, CZ_CHR_I,   24, 48, 38, 38, 64, 52),

    /* P34: Plucked Japanese Koto */
    CZP("KOTO",        CZ_LINE_12, CZ_W_RSW, CZ_W_PLS, CZ_W_SAW, CZ_W_PLS,  12,  4, 34,
        16, 78,  0, 26,  8, 22, 86, 36,
         0, 46,  4, 26, 80,
         2,  8,
        CZ_VIB_TRI, 42,  4, 45,
        CZ_VMODE_POLY8,  0, CZ_CHR_OFF, 22, 54, 36, 40, 68, 48),

    /* P35: Stereo Concert Harp */
    CZP("CONCERT HRP", CZ_LINE_12, CZ_W_SAW, CZ_W_DBL, CZ_W_DBL, CZ_W_SAW,   0,  4, 48,
        12, 68,  0, 40, 14, 42, 80, 44,
         0, 62,  6, 52, 78,
         0,  0,
        CZ_VIB_TRI, 40,  0, 40,
        CZ_VMODE_POLY8,  0, CZ_CHR_I,   26, 56, 42, 46, 74, 68),

    /* P36: Plucked Acoustic Guitar */
    CZP("ACOUSTIC GT", CZ_LINE_12, CZ_W_SPL, CZ_W_DBL, CZ_W_SAW, CZ_W_DBL,   0,  3, 40,
        14, 70,  0, 32, 14, 24, 82, 38,
         0, 52,  6, 26, 80,
         0,  0,
        CZ_VIB_TRI, 40,  0, 40,
        CZ_VMODE_POLY8,  0, CZ_CHR_I,   12, 46, 24, 32, 58, 42),

    /* P37: Twangy Electric Sitar */
    CZP("ELEC SITAR",  CZ_LINE_12, CZ_W_RTP, CZ_W_PLS, CZ_W_RSW, CZ_W_PLS,   7, -8, 42,
        34, 62,  0, 42, 36, 30, 74, 30,
         0, 56, 18, 34, 72,
        -2, 14,
        CZ_VIB_TRI, 46,  8, 32,
        CZ_VMODE_POLY8,  0, CZ_CHR_I,   20, 52, 36, 36, 66, 50),

    /* ================= P38 - P49: STRINGS, CHOIRS & LUSH PADS ================= */

    /* P38: Iconic CZ-101 Synth Strings */
    CZP("SYN STRINGS", CZ_LINE_11, CZ_W_SAW, CZ_W_PLS, CZ_W_SAW, CZ_W_SAW,   0, 11, 62,
        24, 48, 36, 50, 72, 56, 45, 36,
        34, 34, 88, 58, 45,
         0,  0,
        CZ_VIB_TRI, 44,  8, 55,
        CZ_VMODE_POLY8,  0, CZ_CHR_ENS, 14, 58, 30, 48, 76, 66),

    /* P39: Sweeping Orchestral Slow Strings */
    CZP("SLOW STRING", CZ_LINE_12, CZ_W_SAW, CZ_W_SAW, CZ_W_SAW, CZ_W_PLS,  12, -9, 44,
        18, 52, 56, 54, 70, 68, 40, 40,
        52, 38, 86, 68, 40,
         0,  0,
        CZ_VIB_TRI, 40,  8, 64,
        CZ_VMODE_POLY8,  0, CZ_CHR_ENS, 16, 64, 32, 56, 84, 72),

    /* P40: Warm Breathing Velvet Pad */
    CZP("VELVET PAD",  CZ_LINE_12, CZ_W_RTR, CZ_W_DBL, CZ_W_DBL, CZ_W_RTR,   0,  8, 56,
        14, 44, 52, 58, 62, 66, 48, 46,
        46, 40, 86, 68, 48,
         0,  0,
        CZ_VIB_TRI, 34,  8, 60,
        CZ_VMODE_POLY8,  0, CZ_CHR_II,  20, 62, 38, 54, 82, 68),

    /* P41: Classic CZ Formant Vocal Choir */
    CZP("VOCAL CHOIR", CZ_LINE_12, CZ_W_RTR, CZ_W_RSW, CZ_W_RTR, CZ_W_DBL,   0, 10, 58,
        22, 46, 44, 52, 74, 62, 46, 44,
        42, 36, 88, 64, 44,
         0,  0,
        CZ_VIB_TRI, 42, 10, 56,
        CZ_VMODE_POLY8,  0, CZ_CHR_ENS, 18, 58, 34, 58, 86, 70),

    /* P42: Ethereal Shimmering Glass Pad */
    CZP("GLASS PAD",   CZ_LINE_12, CZ_W_DBL, CZ_W_RTR, CZ_W_RTR, CZ_W_DBL,  12,  7, 54,
        20, 56, 46, 60, 66, 70, 52, 44,
        40, 44, 82, 72, 52,
         0,  0,
        CZ_VIB_TRI, 36,  8, 52,
        CZ_VMODE_POLY8,  0, CZ_CHR_ENS, 32, 68, 52, 62, 88, 78),

    /* P43: Cosmic Fifths Space Pad */
    CZP("SPACE PAD",   CZ_LINE_12, CZ_W_RSW, CZ_W_RTR, CZ_W_RSW, CZ_W_DBL,   7, -8, 52,
        14, 64, 58, 66, 64, 72, 48, 40,
        48, 44, 84, 74, 46,
         0,  0,
        CZ_VIB_TRI, 32, 10, 58,
        CZ_VMODE_POLY8,  0, CZ_CHR_ENS, 34, 72, 54, 64, 90, 82),

    /* P44: Slow Filter-Like PD Sweep Pad */
    CZP("SWEEP PAD",   CZ_LINE_11, CZ_W_RSW, CZ_W_RTP, CZ_W_RSW, CZ_W_RSW,   0, 12, 60,
        10, 78, 64, 68, 54, 68, 50, 36,
        36, 42, 86, 68, 44,
         0,  0,
        CZ_VIB_TRI, 36,  8, 50,
        CZ_VMODE_POLY8,  0, CZ_CHR_II,  26, 64, 44, 54, 82, 74),

    /* P45: Evolving Vowel Formant Pad */
    CZP("FORMANT PAD", CZ_LINE_12, CZ_W_RTR, CZ_W_SPL, CZ_W_RTP, CZ_W_RTR,   0,  9, 54,
        18, 62, 50, 64, 68, 66, 52, 42,
        44, 42, 84, 68, 46,
         0,  0,
        CZ_VIB_TRI, 38,  9, 54,
        CZ_VMODE_POLY8,  0, CZ_CHR_ENS, 24, 60, 42, 56, 84, 70),

    /* P46: Frosted Ring-Mod Ice Cloud */
    CZP("ICE CLOUD",   CZ_LINE_RING, CZ_W_DBL, CZ_W_RTR, CZ_W_RTR, CZ_W_DBL, 12,  9, 46,
        18, 58, 56, 64, 60, 74, 46, 42,
        54, 46, 82, 76, 48,
         0,  0,
        CZ_VIB_TRI, 30, 10, 56,
        CZ_VMODE_POLY8,  0, CZ_CHR_ENS, 36, 74, 56, 68, 92, 84),

    /* P47: Rich Analog-Style Warm Fifths */
    CZP("WARM FIFTHS", CZ_LINE_12, CZ_W_SAW, CZ_W_SQR, CZ_W_SAW, CZ_W_DBL,   7,  6, 54,
        18, 52, 38, 52, 68, 58, 50, 38,
        32, 38, 86, 60, 48,
         0,  0,
        CZ_VIB_TRI, 38,  7, 54,
        CZ_VMODE_POLY8,  0, CZ_CHR_II,  22, 60, 40, 48, 76, 68),

    /* P48: Dreamy Ethereal Bell Pad */
    CZP("DREAM BELLS", CZ_LINE_12, CZ_W_DBL, CZ_W_RTR, CZ_W_DBL, CZ_W_RTR,  19,  6, 42,
        16, 62, 26, 58, 52, 68, 62, 44,
        24, 52, 66, 70, 56,
         0,  0,
        CZ_VIB_TRI, 36,  8, 50,
        CZ_VMODE_POLY8,  0, CZ_CHR_II,  32, 66, 52, 60, 86, 76),

    /* P49: Moody Detuned Dark Drone */
    CZP("DARK DRONE",  CZ_LINE_12, CZ_W_RSW, CZ_W_PLS, CZ_W_SAW, CZ_W_SQR, -12, 13, 62,
        16, 54, 60, 66, 62, 74, 40, 34,
        56, 44, 88, 76, 40,
         0,  0,
        CZ_VIB_TRI, 26,  6, 66,
        CZ_VMODE_POLY8,  0, CZ_CHR_ENS, 22, 70, 44, 62, 90, 74),

    /* ================= P50 - P57: WOODWINDS, BOWED & BREATH ================= */

    /* P50: Classic CZ Phase-Noise Breathy Flute */
    CZP("BREATH FLUT", CZ_LINE_NOISE, CZ_W_DBL, CZ_W_DBL, CZ_W_DBL, CZ_W_DBL, 0,  0, 16,
         8, 34, 24, 34, 62, 28, 65, 48,
        18, 24, 88, 30, 68,
         0,  0,
        CZ_VIB_TRI, 46, 14, 54,
        CZ_VMODE_POLY8,  0, CZ_CHR_I,   16, 50, 28, 42, 68, 36),

    /* P51: Airy Peruvian Pan Flute */
    CZP("PAN FLUTE",   CZ_LINE_NOISE, CZ_W_SQR, CZ_W_DBL, CZ_W_DBL, CZ_W_DBL, 0,  0, 26,
        10, 36, 20, 30, 54, 26, 70, 46,
        14, 26, 84, 32, 72,
        -1, 10,
        CZ_VIB_TRI, 44, 12, 48,
        CZ_VMODE_POLY8,  0, CZ_CHR_I,   28, 58, 42, 48, 74, 54),

    /* P52: Expressive Nasal Solo Oboe */
    CZP("OBOE",        CZ_LINE_12, CZ_W_PLS, CZ_W_RTR, CZ_W_PLS, CZ_W_SAW,   0,  3, 38,
        28, 44, 18, 34, 72, 24, 64, 40,
        14, 22, 88, 24, 68,
         0,  0,
        CZ_VIB_TRI, 48, 14, 52,
        CZ_VMODE_MONO,   8, CZ_CHR_OFF,  8, 44, 20, 36, 62, 24),

    /* P53: Warm Hollow Clarinet */
    CZP("CLARINET",    CZ_LINE_1,  CZ_W_SQR, CZ_W_SQR, CZ_W_SQR, CZ_W_SQR,   0,  0, 50,
        14, 42, 16, 30, 66, 24, 66, 44,
        12, 22, 88, 24, 68,
         0,  0,
        CZ_VIB_TRI, 44, 10, 56,
        CZ_VMODE_POLY8,  0, CZ_CHR_OFF,  8, 42, 18, 34, 58, 28),

    /* P54: Bowed Expressive Solo Cello */
    CZP("SOLO CELLO",  CZ_LINE_12, CZ_W_SAW, CZ_W_RSW, CZ_W_SAW, CZ_W_SAW,   0,  6, 44,
        18, 52, 34, 42, 72, 38, 64, 38,
        28, 28, 88, 40, 68,
         0,  0,
        CZ_VIB_TRI, 44, 14, 58,
        CZ_VMODE_POLY8,  0, CZ_CHR_I,    8, 48, 20, 42, 68, 34),

    /* P55: Singing Synth Violin */
    CZP("SYNTH VIOLN", CZ_LINE_12, CZ_W_SPL, CZ_W_SAW, CZ_W_SAW, CZ_W_PLS,   0,  7, 46,
        22, 54, 28, 38, 76, 34, 66, 36,
        24, 26, 90, 36, 68,
         0,  0,
        CZ_VIB_TRI, 50, 16, 52,
        CZ_VMODE_POLY8,  0, CZ_CHR_I,   12, 50, 24, 42, 68, 40),

    /* P56: Reedy Pop Harmonica */
    CZP("HARMONICA",   CZ_LINE_12, CZ_W_SPL, CZ_W_PLS, CZ_W_PLS, CZ_W_SPL,   0,  5, 48,
        26, 54, 12, 30, 74, 20, 76, 36,
        10, 22, 90, 20, 74,
        -1,  8,
        CZ_VIB_TRI, 52, 16, 38,
        CZ_VMODE_POLY8,  0, CZ_CHR_OFF, 12, 42, 22, 30, 54, 28),

    /* P57: Pure Breathy Whistle */
    CZP("WHISTLE",     CZ_LINE_NOISE, CZ_W_DBL, CZ_W_DBL, CZ_W_DBL, CZ_W_DBL, 0,  0, 10,
         2, 14, 20, 30, 40, 22, 50, 50,
        16, 20, 88, 26, 64,
        -2, 12,
        CZ_VIB_TRI, 50, 16, 44,
        CZ_VMODE_MONO,  18, CZ_CHR_OFF, 24, 54, 38, 44, 70, 26),

    /* ================= P58 - P63: VINTAGE 1984 FX, DRUMS & INIT ================= */

    /* P58: Sweeping Phase-Noise Ocean Wind */
    CZP("NOISE WIND",  CZ_LINE_NOISE, CZ_W_RSW, CZ_W_RTR, CZ_W_RSW, CZ_W_RSW, 0,  0, 84,
        24, 66, 68, 72, 62, 78, 35, 25,
        62, 54, 84, 80, 35,
         0,  0,
        CZ_VIB_TRI, 24, 14, 30,
        CZ_VMODE_POLY8,  0, CZ_CHR_ENS, 34, 74, 56, 68, 92, 86),

    /* P59: 1984 Arcade Laser Zap */
    CZP("LASER ZAP",   CZ_LINE_11, CZ_W_RTP, CZ_W_RSW, CZ_W_RTP, CZ_W_RTP,   0, 18, 60,
        24, 76,  0, 30, 18, 28, 60, 20,
         0, 38,  8, 26, 50,
        24, 28,
        CZ_VIB_DN,  74, 24, 10,
        CZ_VMODE_POLY8,  0, CZ_CHR_OFF, 34, 36, 58, 34, 62, 56),

    /* P60: Sci-Fi Ring Mod Computer FX */
    CZP("SCI-FI RING", CZ_LINE_RING, CZ_W_RSW, CZ_W_RTP, CZ_W_PLS, CZ_W_SQR, 17, 25, 84,
        36, 60,  8, 48, 64, 48, 45, 20,
         4, 42, 72, 52, 40,
        12, 34,
        CZ_VIB_SQR, 78, 52,  6,
        CZ_VMODE_POLY8,  0, CZ_CHR_II,  38, 46, 62, 48, 78, 76),

    /* P61: Cosmic Up-Ramp Space Arp FX */
    CZP("COSMIC RAMP", CZ_LINE_12, CZ_W_RSW, CZ_W_RTR, CZ_W_RTP, CZ_W_DBL,  12, 16, 58,
        26, 70,  6, 54, 52, 54, 50, 24,
         4, 48, 68, 58, 45,
         0,  0,
        CZ_VIB_UP,  70, 44,  8,
        CZ_VMODE_POLY8,  0, CZ_CHR_ENS, 40, 62, 64, 54, 82, 80),

    /* P62: 80s Electronic Simmons Synth Tom */
    CZP("SYNTH TOM",   CZ_LINE_NOISE, CZ_W_DBL, CZ_W_SQR, CZ_W_DBL, CZ_W_DBL, 0,  0, 22,
        10, 64,  0, 18,  0, 16, 76, 30,
         0, 36,  0, 20, 82,
        14, 18,
        CZ_VIB_TRI, 40,  0, 40,
        CZ_VMODE_POLY8,  0, CZ_CHR_OFF, 14, 38, 22, 30, 56, 32),

    /* P63: Clean Phase Distortion Init Patch */
    CZP("INIT CZ PD",  CZ_LINE_1,  CZ_W_SAW, CZ_W_SAW, CZ_W_SAW, CZ_W_SAW,   0,  0, 50,
        20, 60,  0, 36, 56, 26, 50, 30,
         0, 30, 84, 26, 50,
         0,  0,
        CZ_VIB_TRI, 44,  0, 40,
        CZ_VMODE_POLY8,  0, CZ_CHR_OFF,  0, 46, 28,  0, 50, 32)
};

#undef CZP
