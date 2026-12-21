/* SPDX-License-Identifier: MPL-2.0 */
/* CZ-PHASE DSP interface:
 *   - 8-voice Phase Distortion polysynth (1984 Casio CZ-101 / CZ-1000 / CZ-1)
 *   - All 8 classic CZ waveforms + dual alternating wave pairs (Wave A + Wave B)
 *   - 5 Line/Mod modes: 1, 1+1', 1+2', RING (1 x 2), NOISE (phase noise mod)
 *   - Per-voice DCW (Timbre), DCA (Amp), and DCO (Pitch) envelopes + velocity + aftertouch
 *   - Vibrato LFO (Tri / Up / Down / Square + Delay)
 *   - Stereo Chorus, Ping-Pong Delay, and Modulated Reverb
 *   - 64 Factory Presets (P00..P63) + 64 User Internal Presets (U00..U63) */
#pragma once
#include <stdint.h>

#define CZ_VOICES     8u
#define CZ_NFACTORY   64u       /* P00 .. P63 built-in factory presets */
#define CZ_NUSER      64u       /* U00 .. U63 saveable user internal slots */

/* Classic 8 Casio CZ Phase Distortion waveforms */
enum {
    CZ_W_SAW = 0,               /* 1: Sawtooth */
    CZ_W_SQR,                   /* 2: Square */
    CZ_W_PLS,                   /* 3: Pulse */
    CZ_W_DBL,                   /* 4: Double-Sine (classic CZ EP & rubber bass) */
    CZ_W_SPL,                   /* 5: Saw-Pulse hybrid */
    CZ_W_RSW,                   /* 6: Resonant Saw (filter-like formant) */
    CZ_W_RTR,                   /* 7: Resonant Triangle (vocal/bell formant) */
    CZ_W_RTP                    /* 8: Resonant Trapezoid (sync/acid formant) */
};

/* CZ Line Select / Modulation modes */
enum {
    CZ_LINE_1 = 0,              /* Single Line 1 */
    CZ_LINE_11,                 /* 1 + 1' (detuned dual copy of DCO 1) */
    CZ_LINE_12,                 /* 1 + 2' (full dual independent oscillators) */
    CZ_LINE_RING,               /* Ring Mod (DCO 1 x DCO 2) */
    CZ_LINE_NOISE               /* Phase Noise Mod (breathy/percussive/wind) */
};

/* Vibrato LFO waveforms (matches Casio CZ-101 panel!) */
enum {
    CZ_VIB_TRI = 0,
    CZ_VIB_UP,
    CZ_VIB_DN,
    CZ_VIB_SQR
};

/* Voice allocation modes */
enum {
    CZ_VMODE_POLY8 = 0,         /* 8-voice polyphonic (CZ-1 / CZ-1000) */
    CZ_VMODE_UNI4,              /* 4-voice thick stacked unison */
    CZ_VMODE_MONO               /* legato mono with glide */
};

/* Chorus modes */
enum {
    CZ_CHR_OFF = 0,
    CZ_CHR_I,
    CZ_CHR_II,
    CZ_CHR_ENS
};

/* Preset record: 44 bytes exact (32 presets = 1408 B -> fits easily in store object) */
typedef struct {
    char    name[12];           /* 11 ASCII chars + NUL */
    /* Line & Oscillators (DCO 1 & DCO 2) */
    uint8_t line_mode;          /* CZ_LINE_* (0..4) */
    uint8_t dco1_w1;            /* CZ_W_* (0..7) first cycle waveform */
    uint8_t dco1_w2;            /* CZ_W_* (0..7) second cycle waveform (== w1 for single) */
    uint8_t dco2_w1;            /* CZ_W_* (0..7) */
    uint8_t dco2_w2;            /* CZ_W_* (0..7) */
    int8_t  dco2_semi;          /* -12 .. +24 semitones */
    int8_t  dco2_detune;        /* -50 .. +50 cents */
    uint8_t dco2_mix;           /* 0..100 (balance of Line 2 / Ring / Noise depth) */
    /* DCW (Phase Distortion Timbre Envelope) */
    uint8_t dcw_base;           /* 0..100 static base distortion */
    uint8_t dcw_env;            /* 0..100 DCW envelope modulation depth */
    uint8_t dcw_atk;            /* 0..100 */
    uint8_t dcw_dec;            /* 0..100 */
    uint8_t dcw_sus;            /* 0..100 */
    uint8_t dcw_rel;            /* 0..100 */
    uint8_t dcw_vel;            /* 0..100 CZ-1 velocity -> DCW brightness */
    uint8_t dcw_kbd;            /* 0..100 key follow (tames highs on upper octaves) */
    /* DCA (Amplitude Envelope) */
    uint8_t dca_atk;            /* 0..100 */
    uint8_t dca_dec;            /* 0..100 */
    uint8_t dca_sus;            /* 0..100 */
    uint8_t dca_rel;            /* 0..100 */
    uint8_t dca_vel;            /* 0..100 velocity -> DCA level */
    /* DCO Pitch Envelope (classic CZ brass blips, percussive thumps, laser drops) */
    int8_t  pit_depth;          /* -24 .. +24 semitones */
    uint8_t pit_time;           /* 0..100 decay time */
    /* Vibrato LFO */
    uint8_t vib_wave;           /* CZ_VIB_* (0..3) */
    uint8_t vib_rate;           /* 0..100 */
    uint8_t vib_depth;          /* 0..100 */
    uint8_t vib_delay;          /* 0..100 fade-in delay */
    /* Voice & Stereo FX */
    uint8_t voice_mode;         /* CZ_VMODE_* (0..2) */
    uint8_t glide;              /* 0..100 */
    uint8_t chorus;             /* CZ_CHR_* (0..3) */
    uint8_t dly_mix;            /* 0..100 */
    uint8_t dly_time;           /* 0..100 */
    uint8_t dly_fb;             /* 0..100 */
    uint8_t rev_mix;            /* 0..100 */
    uint8_t rev_size;           /* 0..100 */
    uint8_t spread;             /* 0..100 stereo pan spread */
} cz_preset_t;

_Static_assert(sizeof(cz_preset_t) == 48u, "cz_preset_t size check");

/* Telemetry for Casio LCD & live scope */
typedef struct {
    uint8_t active_count;       /* 0..8 sounding voices */
    uint8_t voice_lvl[CZ_VOICES];
    float   live_dcw;           /* current active DCW 0..1 for real-time waveform scope */
} cz_meter_t;

/* Evaluate one Phase Distortion sample for UI live oscilloscope (ph in [0, 2) for dual cycle) */
float cz_eval_wave(float ph2, uint8_t w1, uint8_t w2, float dcw);

/* DSP Engine API (dsp/cz_dsp.c, compiled at -O2) */
void cz_dsp_init(void);
void cz_dsp_set_preset(const cz_preset_t *p);
void cz_dsp_set_global(uint8_t bend_range, uint8_t vel_curve, uint8_t prs_dest);
void cz_dsp_note_on(int32_t note, uint8_t vel);
void cz_dsp_note_off(int32_t note);
void cz_dsp_poly_pressure(int32_t note, uint8_t prs);
void cz_dsp_channel_pressure(uint8_t prs);
void cz_dsp_pitch_bend(int32_t bend14);
void cz_dsp_mod_wheel(uint8_t val);
void cz_dsp_sustain(uint8_t down);
void cz_dsp_all_notes_off(void);
void cz_dsp_panic(void);
void cz_dsp_demo_toggle(int on);
int  cz_dsp_demo_running(void);
void cz_dsp_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void cz_dsp_get_meter(cz_meter_t *m);
