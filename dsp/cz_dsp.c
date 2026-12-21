/* SPDX-License-Identifier: MPL-2.0 */
/* CZ-PHASE DSP engine:
 *   - 8-voice polyphonic Casio CZ-101 / CZ-1 Phase Distortion synthesizer
 *   - All 8 classic CZ waveforms (SAW, SQR, PLS, DBL, SPL, RSW, RTR, RTP)
 *     plus alternating dual-cycle wave pairs (Wave 1 + Wave 2)
 *   - 5 Line/Mod modes: 1, 1+1', 1+2', RING (1 x 2), NOISE (phase noise mod)
 *   - Per-voice DCW (Timbre), DCA (Amplitude), and DCO (Pitch) envelopes
 *   - CZ-1 style velocity sensitivity (DCW & DCA) + per-key aftertouch/pressure
 *   - Vibrato LFO (Tri / Up / Down / Square) with delay fade-in
 *   - Stereo BBD Chorus, Ping-Pong Tape Delay, and Modulated Hall/Plate Reverb
 *   - Built-in 1984 Casio synth-pop audition demo (PLAY button)
 *
 * Compiled at -O2 (fm1.toml: o2 = ["dsp/cz_dsp.c"]).
 * Hot per-sample inner loop runs from SRAM (PLAT_RAM_CODE) with zero XIP calls.
 * Single-precision float only; no doubles, no libm, no 64-bit divisions. */

#include <stdint.h>
#include "plat.h"
#include "fastmath.h"
#include "cz_dsp.h"

#define CZ_SR       44117.6f
#define CZ_INV_SR   (1.0f / CZ_SR)

#define CHR_LEN     1024u
#define CHR_MASK    (CHR_LEN - 1u)
#define DLY_LEN     16384u              /* 371 ms per side (742 ms ping-pong), 64 KB int16 */
#define DLY_MASK    (DLY_LEN - 1u)

/* Compact Dattorro stereo reverb (~26 KB float) */
#define RV_AP1 131u
#define RV_AP2 97u
#define RV_AP3 311u
#define RV_AP4 229u
#define RV_LA1 521u
#define RV_LD1 1217u
#define RV_LA2 641u
#define RV_LD2 977u
#define RV_RA1 563u
#define RV_RD1 1151u
#define RV_RA2 683u
#define RV_RD2 919u

static float   chr_l[CHR_LEN] PLAT_POOL;
static float   chr_r[CHR_LEN] PLAT_POOL;
static int16_t dly_l[DLY_LEN] PLAT_POOL;
static int16_t dly_r[DLY_LEN] PLAT_POOL;

static float rv_ap1[RV_AP1] PLAT_POOL;
static float rv_ap2[RV_AP2] PLAT_POOL;
static float rv_ap3[RV_AP3] PLAT_POOL;
static float rv_ap4[RV_AP4] PLAT_POOL;
static float rv_la1[RV_LA1] PLAT_POOL;
static float rv_ld1[RV_LD1] PLAT_POOL;
static float rv_la2[RV_LA2] PLAT_POOL;
static float rv_ld2[RV_LD2] PLAT_POOL;
static float rv_ra1[RV_RA1] PLAT_POOL;
static float rv_rd1[RV_RD1] PLAT_POOL;
static float rv_ra2[RV_RA2] PLAT_POOL;
static float rv_rd2[RV_RD2] PLAT_POOL;

enum {
    ENV_IDLE = 0,
    ENV_ATK,
    ENV_DEC,
    ENV_SUS,
    ENV_REL
};

typedef struct {
    int32_t  note;
    uint32_t age;
    uint8_t  active;
    uint8_t  gate;
    uint8_t  held;
    uint8_t  vel;
    uint8_t  prs;
    uint8_t  dca_st;
    uint8_t  dcw_st;
    float    vel_f;
    float    pitch_cur;
    float    pitch_tgt;
    float    ph1;                       /* DCO 1 phase in [0, 2) for W1+W2 dual cycles */
    float    ph2;                       /* DCO 2 phase in [0, 2) */
    float    dca;                       /* Amplitude envelope 0..1 */
    float    dcw;                       /* Timbre envelope 0..1 */
    float    pit_env;                   /* Pitch envelope 1..0 decay */
    float    vib_env;                   /* Vibrato delay ramp 0..1 */
    float    nz_lp;                     /* Phase noise modulator filter state */
    /* Block-rate computed values */
    float    inc1;
    float    inc2;
    float    dcw_base_v;                /* base + velocity + keytrack + pressure */
    float    dcw_env_v;                 /* envelope depth scaled by velocity/keytrack */
    float    res_max_r;                 /* Nyquist-safe resonant carrier cap */
    float    dca_scale;
    float    pan_l, pan_r;
} cz_voice_t;

typedef struct {
    uint32_t chr_wr;
    float    chr_ph1, chr_ph2;
    float    chr_lp_l, chr_lp_r;
    uint32_t dly_wr;
    float    dly_lp_l, dly_lp_r;
    float    dly_time_sm;
    uint32_t p_ap1, p_ap2, p_ap3, p_ap4;
    uint32_t p_la1, p_ld1, p_la2, p_ld2;
    uint32_t p_ra1, p_rd1, p_ra2, p_rd2;
    float    rv_lp_l, rv_lp_r;
    float    rv_tank_l, rv_tank_r;
    float    rv_lfo;
    float    dc_xl, dc_yl, dc_xr, dc_yr;
} cz_fx_t;

typedef struct {
    uint32_t n;
    uint8_t  line_mode;
    uint8_t  w1a, w1b, w2a, w2b;
    uint8_t  chorus;
    float    dco2_mix;
    float    dca_atk, dca_dec, dca_sus, dca_rel;
    float    dcw_atk, dcw_dec, dcw_sus, dcw_rel;
    float    master_tgt;
    float    chr_inc1, chr_inc2, chr_depth, chr_wet;
    float    dly_tgt, dly_fb, dly_mix;
    float    rev_decay, rev_mix;
} cz_block_t;

static const float VOICE_PAN[CZ_VOICES] = { -0.82f, 0.82f, -0.56f, 0.56f, -0.32f, 0.32f, -0.12f, 0.12f };
static const float UNI4_DET[4]          = { -0.22f, 0.22f, -0.08f, 0.08f };

static cz_preset_t cur_p;
static cz_voice_t  voices[CZ_VOICES];
static cz_fx_t     fx;
static uint32_t    voice_clock = 1u;
static uint32_t    rng_state = 0x1984C201u;
static float       gain_now = 0.0f;
static float       vib_ph = 0.0f;

static float       ctrl_bend = 0.0f;
static float       ctrl_mod = 0.0f;
static float       ctrl_cprs = 0.0f;
static uint8_t     ctrl_sustain = 0u;
static uint8_t     cfg_bend_range = 2u;
static uint8_t     cfg_vel_curve = 1u;
static uint8_t     cfg_prs_dest = 1u;   /* 0=OFF, 1=DCW, 2=VIB, 3=BOTH */
static int32_t     mono_last_note = -1;

/* Built-in 1984 Casio CZ synth-pop demo (PLAY button) */
static volatile uint8_t demo_on = 0u;
static uint32_t demo_samples = 0u;
static uint32_t demo_step = 0u;
static int8_t   demo_held[4] = { -1, -1, -1, -1 };

static cz_meter_t meter;

/* ----------------------------------------------------- inline SRAM helpers --- */

static inline __attribute__((always_inline)) float cz_tanh(float x)
{
    float x2;
    if (x > 3.0f) return 1.0f;
    if (x < -3.0f) return -1.0f;
    x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

/* Fast smooth cosine on phase [0, 1) -> [-1, +1] (zero trig calls in SRAM) */
static inline __attribute__((always_inline)) float cz_cos01(float ph)
{
    float x = ph - (float)((int32_t)ph);
    float t, y;
    if (x < 0.0f) x += 1.0f;
    x += 0.25f;
    if (x >= 1.0f) x -= 1.0f;
    t = x * 2.0f - 1.0f;
    y = 4.0f * t * (1.0f - (t < 0.0f ? -t : t));
    return 0.225f * (y * (y < 0.0f ? -y : y) - y) + y;
}

static inline __attribute__((always_inline)) float cz_rand(uint32_t *st)
{
    uint32_t s = *st;
    s ^= s << 13; s ^= s >> 17; s ^= s << 5;
    *st = s;
    return (float)((int32_t)s) * (1.0f / 2147483648.0f);
}

/* Authentic Casio CZ Phase Distortion sample generator (all 8 classic waveforms!)
 * ph in [0, 1), w in CZ_W_*, d in [0, 1], max_r = Nyquist-safe resonant multiplier. */
static inline __attribute__((always_inline)) float cz_pd_sample(float ph, uint8_t w, float d, float max_r)
{
    float th, k, wv, win, r, mix;

    if (w == CZ_W_SAW) {
        k = 0.5f - 0.465f * d;
        th = (ph < k) ? (0.5f * ph / k) : (0.5f + 0.5f * (ph - k) / (1.0f - k));
        return -cz_cos01(th);
    }
    if (w == CZ_W_SQR) {
        k = 0.5f - 0.465f * d;
        if (ph < k)
            th = 0.5f * ph / k;
        else if (ph < 0.5f)
            th = 0.5f;
        else if (ph < 0.5f + k)
            th = 0.5f + 0.5f * (ph - 0.5f) / k;
        else
            th = 1.0f;
        return -cz_cos01(th);
    }
    if (w == CZ_W_PLS) {
        wv = 1.0f - 0.88f * d;
        th = (ph < wv) ? (ph / wv) : 1.0f;
        return -cz_cos01(th);
    }
    if (w == CZ_W_DBL) {
        /* Double-Sine: pure sine at d=0, iconic glassy CZ second-lobe pinch at d=1 */
        if (ph < 0.5f) {
            th = ph;
        } else {
            float u = (ph - 0.5f) * 2.0f;
            k = 0.5f - 0.45f * d;
            float wu = (u < k) ? (0.5f * u / k) : (0.5f + 0.5f * (u - k) / (1.0f - k));
            th = 0.5f + wu * (0.5f + 0.5f * d);
        }
        return -cz_cos01(th);
    }
    if (w == CZ_W_SPL) {
        /* Saw-Pulse: smooth half-sine + pinched pulse half */
        if (ph < 0.5f) {
            th = ph;
        } else {
            wv = 0.5f - 0.44f * d;
            float u = ph - 0.5f;
            th = (u < wv) ? (0.5f + 0.5f * u / wv) : 1.0f;
        }
        return -cz_cos01(th);
    }

    /* Resonant waveforms 5 (RES-SAW), 6 (RES-TRI), 7 (RES-TRP):
     * High-frequency harmonic carrier multiplied by classic Casio PD window! */
    r = 1.0f + d * (max_r - 1.0f);
    if (w == CZ_W_RSW)
        win = 1.0f - ph;
    else if (w == CZ_W_RTR)
        win = (ph < 0.5f) ? (2.0f * ph) : (2.0f * (1.0f - ph));
    else
        win = (ph < 0.5f) ? 1.0f : (2.0f * (1.0f - ph));

    mix = d * 3.0f;
    if (mix > 1.0f) mix = 1.0f;
    return -cz_cos01(ph) * (1.0f - mix) + ((1.0f - cz_cos01(r * ph)) * win - win) * mix;
}

static inline __attribute__((always_inline)) float cz_rv_ap(float *buf, uint32_t len, uint32_t *pos, float in, float g)
{
    uint32_t p = *pos;
    float d = buf[p];
    float v = in - g * d;
    float out = d + g * v;
    buf[p] = v;
    if (++p >= len) p = 0u;
    *pos = p;
    return out;
}

/* Public UI scope evaluator (uses identical math as the real audio engine!) */
float cz_eval_wave(float ph2, uint8_t w1, uint8_t w2, float dcw)
{
    uint8_t w = ph2 < 1.0f ? w1 : w2;
    float ph = ph2 < 1.0f ? ph2 : (ph2 - 1.0f);
    return cz_pd_sample(ph, w, fm_clampf(dcw, 0.0f, 1.0f), 11.0f);
}

/* -------------------------------------------------------- SRAM audio loop --- */
static PLAT_RAM_CODE void cz_dsp_loop(int32_t *lr, const cz_block_t *b)
{
    uint32_t i, v;
    uint32_t n = b->n;
    uint32_t rng = rng_state;
    float gnow = gain_now;
    float gtgt = b->master_tgt;
    uint8_t lmode = b->line_mode;
    uint8_t w1a = b->w1a, w1b = b->w1b, w2a = b->w2a, w2b = b->w2b;
    uint8_t cmode = b->chorus;
    float d2mix = b->dco2_mix;

    for (i = 0; i < n; i++) {
        float mix_l = 0.0f;
        float mix_r = 0.0f;

        /* ========== 1. 8-VOICE PHASE DISTORTION ENGINE ========== */
        for (v = 0; v < CZ_VOICES; v++) {
            cz_voice_t *vc = &voices[v];
            float dca, dcw, d_eff, s1, s2, out;
            float p1, p2;
            uint8_t cw1, cw2;

            if (!vc->active)
                continue;

            /* DCA Amplitude Envelope */
            dca = vc->dca;
            if (vc->dca_st == ENV_ATK) {
                dca += (1.16f - dca) * b->dca_atk;
                if (dca >= 1.0f) { dca = 1.0f; vc->dca_st = ENV_DEC; }
            } else if (vc->dca_st == ENV_DEC) {
                dca += (b->dca_sus - dca) * b->dca_dec;
                if (dca <= b->dca_sus + 0.0005f) { dca = b->dca_sus; vc->dca_st = ENV_SUS; }
            } else if (vc->dca_st == ENV_SUS) {
                dca += (b->dca_sus - dca) * 0.002f;
            } else if (vc->dca_st == ENV_REL) {
                dca -= dca * b->dca_rel;
                if (dca < 0.00025f) {
                    dca = 0.0f;
                    vc->dca_st = ENV_IDLE;
                    vc->active = 0u;
                    continue;
                }
            }
            vc->dca = dca;

            /* DCW Timbre Envelope */
            dcw = vc->dcw;
            if (vc->dcw_st == ENV_ATK) {
                dcw += (1.16f - dcw) * b->dcw_atk;
                if (dcw >= 1.0f) { dcw = 1.0f; vc->dcw_st = ENV_DEC; }
            } else if (vc->dcw_st == ENV_DEC) {
                dcw += (b->dcw_sus - dcw) * b->dcw_dec;
                if (dcw <= b->dcw_sus + 0.0005f) { dcw = b->dcw_sus; vc->dcw_st = ENV_SUS; }
            } else if (vc->dcw_st == ENV_SUS) {
                dcw += (b->dcw_sus - dcw) * 0.002f;
            } else if (vc->dcw_st == ENV_REL) {
                dcw -= dcw * b->dcw_rel;
                if (dcw < 0.0002f) dcw = 0.0f;
            }
            vc->dcw = dcw;

            d_eff = vc->dcw_base_v + dcw * vc->dcw_env_v;
            if (d_eff > 1.0f) d_eff = 1.0f;
            else if (d_eff < 0.0f) d_eff = 0.0f;

            /* DCO 1 phase advance in [0, 2) */
            p1 = vc->ph1 + vc->inc1;
            if (p1 >= 2.0f) p1 -= 2.0f;
            vc->ph1 = p1;

            /* Optional Phase Noise Modulation (Casio NOISE mode) */
            if (lmode == CZ_LINE_NOISE) {
                float nz = cz_rand(&rng);
                vc->nz_lp += (nz - vc->nz_lp) * 0.35f;
                p1 += vc->nz_lp * d2mix * 0.32f;
                if (p1 >= 2.0f) p1 -= 2.0f;
                else if (p1 < 0.0f) p1 += 2.0f;
            }

            cw1 = (p1 < 1.0f) ? w1a : w1b;
            s1 = cz_pd_sample((p1 < 1.0f) ? p1 : (p1 - 1.0f), cw1, d_eff, vc->res_max_r);

            if (lmode == CZ_LINE_1 || lmode == CZ_LINE_NOISE) {
                out = s1;
            } else {
                /* DCO 2 phase advance in [0, 2) */
                p2 = vc->ph2 + vc->inc2;
                if (p2 >= 2.0f) p2 -= 2.0f;
                vc->ph2 = p2;

                if (lmode == CZ_LINE_11) {
                    cw2 = (p2 < 1.0f) ? w1a : w1b;
                    s2 = cz_pd_sample((p2 < 1.0f) ? p2 : (p2 - 1.0f), cw2, d_eff, vc->res_max_r);
                    out = s1 * 0.56f + s2 * 0.56f * d2mix;
                } else if (lmode == CZ_LINE_12) {
                    cw2 = (p2 < 1.0f) ? w2a : w2b;
                    s2 = cz_pd_sample((p2 < 1.0f) ? p2 : (p2 - 1.0f), cw2, d_eff, vc->res_max_r);
                    out = s1 * 0.56f + s2 * 0.56f * d2mix;
                } else {
                    /* CZ_LINE_RING: Metallic Ring Modulation (DCO1 x DCO2) */
                    cw2 = (p2 < 1.0f) ? w2a : w2b;
                    s2 = cz_pd_sample((p2 < 1.0f) ? p2 : (p2 - 1.0f), cw2, d_eff, vc->res_max_r);
                    out = s1 * (1.0f - d2mix * 0.72f) + (s1 * s2) * d2mix * 1.15f;
                }
            }

            out *= dca * vc->dca_scale;
            mix_l += out * vc->pan_l;
            mix_r += out * vc->pan_r;
        }

        /* ========== 2. CZ-1 STEREO BBD CHORUS ========== */
        if (cmode != CZ_CHR_OFF) {
            uint32_t cwr = fx.chr_wr;
            float ph1 = fx.chr_ph1 + b->chr_inc1;
            float ph2 = fx.chr_ph2 + b->chr_inc2;
            float d1, d2, wl, wr_v;
            int32_t i1, i2;
            float f1, f2;
            uint32_t r1a, r1b, r2a, r2b;

            if (ph1 >= 1.0f) ph1 -= 1.0f;
            if (ph2 >= 1.0f) ph2 -= 1.0f;
            fx.chr_ph1 = ph1;
            fx.chr_ph2 = ph2;

            chr_l[cwr] = mix_l;
            chr_r[cwr] = mix_r;

            d1 = 220.0f + b->chr_depth * cz_cos01(ph1);
            d2 = 240.0f - b->chr_depth * cz_cos01(ph2);
            i1 = (int32_t)d1; f1 = d1 - (float)i1;
            r1a = (cwr - (uint32_t)i1) & CHR_MASK; r1b = (r1a - 1u) & CHR_MASK;
            wl = chr_l[r1a] + (chr_l[r1b] - chr_l[r1a]) * f1;

            i2 = (int32_t)d2; f2 = d2 - (float)i2;
            r2a = (cwr - (uint32_t)i2) & CHR_MASK; r2b = (r2a - 1u) & CHR_MASK;
            wr_v = chr_r[r2a] + (chr_r[r2b] - chr_r[r2a]) * f2;

            fx.chr_lp_l += (wl   - fx.chr_lp_l) * 0.62f;
            fx.chr_lp_r += (wr_v - fx.chr_lp_r) * 0.62f;
            fx.chr_wr = (cwr + 1u) & CHR_MASK;

            mix_l = mix_l * (1.0f - b->chr_wet * 0.42f) + fx.chr_lp_l * b->chr_wet;
            mix_r = mix_r * (1.0f - b->chr_wet * 0.42f) + fx.chr_lp_r * b->chr_wet;
        }

        /* ========== 3. STEREO PING-PONG DELAY ========== */
        fx.dly_time_sm += (b->dly_tgt - fx.dly_time_sm) * 0.0008f;
        if (b->dly_mix > 0.002f || b->dly_fb > 0.01f) {
            uint32_t dwr = fx.dly_wr;
            int32_t di = (int32_t)fx.dly_time_sm;
            int32_t dir = (di * 3) >> 2;
            uint32_t rl = (dwr - (uint32_t)di) & DLY_MASK;
            uint32_t rr = (dwr - (uint32_t)dir) & DLY_MASK;
            float dl = (float)dly_l[rl] * (1.0f / 32768.0f);
            float dr = (float)dly_r[rr] * (1.0f / 32768.0f);

            fx.dly_lp_l += (dl - fx.dly_lp_l) * 0.45f;
            fx.dly_lp_r += (dr - fx.dly_lp_r) * 0.45f;

            {
                float wl = cz_tanh((mix_l + fx.dly_lp_r * b->dly_fb) * 0.90f);
                float wr_v = cz_tanh((mix_r + fx.dly_lp_l * b->dly_fb) * 0.90f);
                int32_t il = (int32_t)(wl * 32000.0f);
                int32_t ir = (int32_t)(wr_v * 32000.0f);
                if (il > 32767) il = 32767; else if (il < -32768) il = -32768;
                if (ir > 32767) ir = 32767; else if (ir < -32768) ir = -32768;
                dly_l[dwr] = (int16_t)il;
                dly_r[dwr] = (int16_t)ir;
            }
            fx.dly_wr = (dwr + 1u) & DLY_MASK;

            mix_l += fx.dly_lp_l * b->dly_mix;
            mix_r += fx.dly_lp_r * b->dly_mix;
        }

        /* ========== 4. STEREO MODULATED PLATE/HALL REVERB ========== */
        if (b->rev_mix > 0.002f) {
            float mi = (mix_l + mix_r) * 0.36f;
            float diff, tl, tr, rl, rr, mod_s;

            diff = cz_rv_ap(rv_ap1, RV_AP1, &fx.p_ap1, mi,   0.70f);
            diff = cz_rv_ap(rv_ap2, RV_AP2, &fx.p_ap2, diff, 0.70f);
            diff = cz_rv_ap(rv_ap3, RV_AP3, &fx.p_ap3, diff, 0.60f);
            diff = cz_rv_ap(rv_ap4, RV_AP4, &fx.p_ap4, diff, 0.60f);

            fx.rv_lfo += 0.62f * CZ_INV_SR;
            if (fx.rv_lfo >= 1.0f) fx.rv_lfo -= 1.0f;
            mod_s = cz_cos01(fx.rv_lfo) * 7.0f;

            {
                float x = diff + fx.rv_tank_r * b->rev_decay;
                uint32_t p = fx.p_la1;
                uint32_t rp = p + RV_LA1 - (uint32_t)(12 + (int32_t)mod_s);
                if (rp >= RV_LA1) rp -= RV_LA1;
                float d = rv_la1[rp];
                float v1 = x + 0.62f * d;
                float y1 = d - 0.62f * v1;
                rv_la1[p] = v1;
                if (++p >= RV_LA1) p = 0u;
                fx.p_la1 = p;

                p = fx.p_ld1; d = rv_ld1[p]; rv_ld1[p] = y1;
                if (++p >= RV_LD1) p = 0u;
                fx.p_ld1 = p;

                fx.rv_lp_l += (d - fx.rv_lp_l) * 0.56f;
                y1 = cz_rv_ap(rv_la2, RV_LA2, &fx.p_la2, fx.rv_lp_l * b->rev_decay, 0.48f);

                p = fx.p_ld2; tl = rv_ld2[p]; rv_ld2[p] = y1;
                if (++p >= RV_LD2) p = 0u;
                fx.p_ld2 = p;
                fx.rv_tank_l = tl;
            }
            {
                float x = diff + fx.rv_tank_l * b->rev_decay;
                uint32_t p = fx.p_ra1;
                uint32_t rp = p + RV_RA1 - (uint32_t)(12 - (int32_t)mod_s);
                if (rp >= RV_RA1) rp -= RV_RA1;
                float d = rv_ra1[rp];
                float v1 = x + 0.62f * d;
                float y1 = d - 0.62f * v1;
                rv_ra1[p] = v1;
                if (++p >= RV_RA1) p = 0u;
                fx.p_ra1 = p;

                p = fx.p_rd1; d = rv_rd1[p]; rv_rd1[p] = y1;
                if (++p >= RV_RD1) p = 0u;
                fx.p_rd1 = p;

                fx.rv_lp_r += (d - fx.rv_lp_r) * 0.56f;
                y1 = cz_rv_ap(rv_ra2, RV_RA2, &fx.p_ra2, fx.rv_lp_r * b->rev_decay, 0.48f);

                p = fx.p_rd2; tr = rv_rd2[p]; rv_rd2[p] = y1;
                if (++p >= RV_RD2) p = 0u;
                fx.p_rd2 = p;
                fx.rv_tank_r = tr;
            }

            rl = fx.rv_lp_l * 0.55f + tr * 0.45f - fx.rv_lp_r * 0.20f;
            rr = fx.rv_lp_r * 0.55f + tl * 0.45f - fx.rv_lp_l * 0.20f;
            mix_l = mix_l * (1.0f - b->rev_mix * 0.32f) + rl * b->rev_mix * 1.10f;
            mix_r = mix_r * (1.0f - b->rev_mix * 0.32f) + rr * b->rev_mix * 1.10f;
        }

        /* 1-pole AC coupling DC blocker (~10 Hz) removes asymmetric PD DC bias */
        {
            float yl = mix_l - fx.dc_xl + 0.9985f * fx.dc_yl;
            float yr = mix_r - fx.dc_xr + 0.9985f * fx.dc_yr;
            fx.dc_xl = mix_l; fx.dc_yl = yl;
            fx.dc_xr = mix_r; fx.dc_yr = yr;
            mix_l = yl; mix_r = yr;
        }

        gnow += (gtgt - gnow) * 0.004f;
        mix_l = cz_tanh(mix_l * 0.85f) * gnow;
        mix_r = cz_tanh(mix_r * 0.85f) * gnow;

        lr[2u * i]      = (int32_t)mix_l;
        lr[2u * i + 1u] = (int32_t)mix_r;
    }

    rng_state = rng;
    gain_now = gnow;
}

/* ----------------------------------------------------- control-rate helpers --- */

static float cz_env_c(uint8_t val)
{
    float sec = (val == 0u) ? 0.0018f : (0.0022f * fm_exp2f((float)val * 0.112f));
    return 1.0f - fm_expf(-1.0f / (sec * CZ_SR));
}

static float cz_curve_vel(uint8_t vel)
{
    float v = (float)vel * (1.0f / 127.0f);
    if (cfg_vel_curve == 0u) return fm_sqrtf(v);
    if (cfg_vel_curve == 2u) return v * v;
    return v;
}

static uint32_t cz_find_voice(int32_t note)
{
    uint32_t i, best = 0u, oldest = 0xFFFFFFFFu;
    for (i = 0; i < CZ_VOICES; i++)
        if (voices[i].active && voices[i].note == note)
            return i;
    for (i = 0; i < CZ_VOICES; i++)
        if (!voices[i].active)
            return i;
    for (i = 0; i < CZ_VOICES; i++) {
        if (!voices[i].gate && voices[i].age < oldest) {
            oldest = voices[i].age;
            best = i;
        }
    }
    if (oldest != 0xFFFFFFFFu) return best;
    for (i = 0; i < CZ_VOICES; i++) {
        if (voices[i].age < oldest) {
            oldest = voices[i].age;
            best = i;
        }
    }
    return best;
}

static void cz_trigger_voice(uint32_t idx, int32_t note, uint8_t vel, int legato)
{
    cz_voice_t *vc = &voices[idx];
    vc->note = note;
    vc->age = voice_clock++;
    vc->gate = 1u;
    vc->held = 1u;
    vc->vel = vel ? vel : 1u;
    vc->vel_f = cz_curve_vel(vc->vel);
    vc->prs = 0u;
    vc->pitch_tgt = (float)note;
    if (!vc->active || !legato) {
        vc->pitch_cur = (float)note;
        vc->dca_st = ENV_ATK;
        vc->dcw_st = ENV_ATK;
        vc->pit_env = 1.0f;
        vc->vib_env = (cur_p.vib_delay == 0u) ? 1.0f : 0.0f;
        if (!vc->active) {
            vc->dca = 0.0f;
            vc->dcw = 0.0f;
            vc->ph1 = 0.0f;
            vc->ph2 = 0.0f;
        }
    }
    vc->active = 1u;
}

static void cz_demo_release(void)
{
    uint32_t i;
    for (i = 0; i < 4u; i++) {
        if (demo_held[i] >= 0) {
            cz_dsp_note_off(demo_held[i]);
            demo_held[i] = -1;
        }
    }
}

/* Classic 1984 Casio CZ fusion/synth-pop audition demo */
static void cz_demo_step(uint32_t n)
{
    static const int8_t CHORDS[8][4] = {
        { 55, 62, 65, 69 },     /* Gm9 */
        { 55, 62, 67, 70 },     /* Gm */
        { 53, 60, 64, 67 },     /* Fmaj7 */
        { 53, 60, 65, 69 },     /* F */
        { 51, 58, 62, 65 },     /* Ebmaj7 */
        { 51, 58, 63, 67 },     /* Eb */
        { 50, 57, 60, 66 },     /* D7 */
        { 50, 57, 62, 66 },     /* D */
    };
    static const uint8_t VELS[8] = { 104, 78, 96, 86, 108, 82, 114, 92 };
    const uint32_t step_len = (uint32_t)(CZ_SR * 0.48f);
    const uint32_t gate_len = (uint32_t)(CZ_SR * 0.36f);
    uint32_t i;

    if (!demo_on) return;

    if (demo_samples == 0u) {
        uint32_t s = demo_step & 7u;
        if (cur_p.voice_mode == CZ_VMODE_POLY8) {
            for (i = 0; i < 4u; i++) {
                demo_held[i] = CHORDS[s][i];
                cz_dsp_note_on(demo_held[i], VELS[s]);
            }
        } else {
            int8_t nt = CHORDS[s][(demo_step >> 1) & 3u];
            demo_held[0] = nt;
            cz_dsp_note_on(nt, VELS[s]);
        }
    }
    demo_samples += n;
    if (demo_samples >= gate_len && demo_held[0] >= 0)
        cz_demo_release();
    if (demo_samples >= step_len) {
        demo_samples = 0u;
        demo_step++;
    }
}

/* --------------------------------------------------------------- public API --- */

void cz_dsp_init(void)
{
    uint32_t i;
    for (i = 0; i < CZ_VOICES; i++) {
        voices[i].note = -1;
        voices[i].active = 0u;
        voices[i].gate = 0u;
        voices[i].held = 0u;
        voices[i].dca = 0.0f;
        voices[i].dcw = 0.0f;
        voices[i].dca_st = ENV_IDLE;
        voices[i].dcw_st = ENV_IDLE;
    }
    for (i = 0; i < CHR_LEN; i++) { chr_l[i] = 0.0f; chr_r[i] = 0.0f; }
    for (i = 0; i < DLY_LEN; i++) { dly_l[i] = 0; dly_r[i] = 0; }
    for (i = 0; i < RV_AP1; i++) rv_ap1[i] = 0.0f;
    for (i = 0; i < RV_AP2; i++) rv_ap2[i] = 0.0f;
    for (i = 0; i < RV_AP3; i++) rv_ap3[i] = 0.0f;
    for (i = 0; i < RV_AP4; i++) rv_ap4[i] = 0.0f;
    for (i = 0; i < RV_LA1; i++) rv_la1[i] = 0.0f;
    for (i = 0; i < RV_LD1; i++) rv_ld1[i] = 0.0f;
    for (i = 0; i < RV_LA2; i++) rv_la2[i] = 0.0f;
    for (i = 0; i < RV_LD2; i++) rv_ld2[i] = 0.0f;
    for (i = 0; i < RV_RA1; i++) rv_ra1[i] = 0.0f;
    for (i = 0; i < RV_RD1; i++) rv_rd1[i] = 0.0f;
    for (i = 0; i < RV_RA2; i++) rv_ra2[i] = 0.0f;
    for (i = 0; i < RV_RD2; i++) rv_rd2[i] = 0.0f;

    fx.chr_wr = 0u; fx.chr_ph1 = 0.0f; fx.chr_ph2 = 0.25f;
    fx.chr_lp_l = fx.chr_lp_r = 0.0f;
    fx.dly_wr = 0u; fx.dly_lp_l = fx.dly_lp_r = 0.0f; fx.dly_time_sm = 8000.0f;
    fx.p_ap1 = fx.p_ap2 = fx.p_ap3 = fx.p_ap4 = 0u;
    fx.p_la1 = fx.p_ld1 = fx.p_la2 = fx.p_ld2 = 0u;
    fx.p_ra1 = fx.p_rd1 = fx.p_ra2 = fx.p_rd2 = 0u;
    fx.rv_lp_l = fx.rv_lp_r = fx.rv_tank_l = fx.rv_tank_r = fx.rv_lfo = 0.0f;

    gain_now = 0.0f;
    ctrl_bend = ctrl_mod = ctrl_cprs = 0.0f;
    ctrl_sustain = 0u;
    demo_on = 0u;
}

void cz_dsp_set_preset(const cz_preset_t *p) { cur_p = *p; }

void cz_dsp_set_global(uint8_t bend_range, uint8_t vel_curve, uint8_t prs_dest)
{
    cfg_bend_range = bend_range > 12u ? 12u : bend_range;
    cfg_vel_curve = vel_curve > 2u ? 1u : vel_curve;
    cfg_prs_dest = prs_dest > 2u ? 0u : prs_dest;
}

void cz_dsp_note_on(int32_t note, uint8_t vel)
{
    uint32_t i;
    if (note < 0 || note > 127) return;
    if (vel == 0u) { cz_dsp_note_off(note); return; }

    if (cur_p.voice_mode == CZ_VMODE_UNI4) {
        int leg = (mono_last_note >= 0 && voices[0].gate);
        mono_last_note = note;
        for (i = 0; i < 4u; i++) cz_trigger_voice(i, note, vel, leg);
        for (i = 4u; i < CZ_VOICES; i++) { voices[i].gate = 0u; voices[i].held = 0u; if (voices[i].active) { voices[i].dca_st = ENV_REL; voices[i].dcw_st = ENV_REL; } }
    } else if (cur_p.voice_mode == CZ_VMODE_MONO) {
        int leg = (mono_last_note >= 0 && voices[0].gate);
        mono_last_note = note;
        for (i = 1u; i < CZ_VOICES; i++) { voices[i].gate = 0u; voices[i].held = 0u; if (voices[i].active) { voices[i].dca_st = ENV_REL; voices[i].dcw_st = ENV_REL; } }
        cz_trigger_voice(0u, note, vel, leg);
    } else {
        cz_trigger_voice(cz_find_voice(note), note, vel, 0);
    }
}

void cz_dsp_note_off(int32_t note)
{
    uint32_t i;
    if (cur_p.voice_mode != CZ_VMODE_POLY8) {
        if (note != mono_last_note) return;
        mono_last_note = -1;
        for (i = 0; i < CZ_VOICES; i++) {
            voices[i].held = 0u;
            if (!ctrl_sustain && voices[i].gate) {
                voices[i].gate = 0u;
                voices[i].dca_st = ENV_REL;
                voices[i].dcw_st = ENV_REL;
            }
        }
        return;
    }
    for (i = 0; i < CZ_VOICES; i++) {
        if (voices[i].active && voices[i].note == note && voices[i].held) {
            voices[i].held = 0u;
            if (!ctrl_sustain) {
                voices[i].gate = 0u;
                voices[i].dca_st = ENV_REL;
                voices[i].dcw_st = ENV_REL;
            }
        }
    }
}

void cz_dsp_poly_pressure(int32_t note, uint8_t prs)
{
    uint32_t i;
    for (i = 0; i < CZ_VOICES; i++)
        if (voices[i].active && voices[i].note == note)
            voices[i].prs = prs;
}

void cz_dsp_channel_pressure(uint8_t prs) { ctrl_cprs = (float)prs * (1.0f / 127.0f); }
void cz_dsp_pitch_bend(int32_t bend14)    { ctrl_bend = fm_clampf((float)bend14 * (1.0f / 8192.0f), -1.0f, 1.0f); }
void cz_dsp_mod_wheel(uint8_t val)        { ctrl_mod  = (float)(val & 0x7Fu) * (1.0f / 127.0f); }

void cz_dsp_sustain(uint8_t down)
{
    uint32_t i;
    ctrl_sustain = down ? 1u : 0u;
    if (!ctrl_sustain) {
        for (i = 0; i < CZ_VOICES; i++) {
            if (voices[i].active && voices[i].gate && !voices[i].held) {
                voices[i].gate = 0u;
                voices[i].dca_st = ENV_REL;
                voices[i].dcw_st = ENV_REL;
            }
        }
    }
}

void cz_dsp_all_notes_off(void)
{
    uint32_t i;
    ctrl_sustain = 0u;
    mono_last_note = -1;
    for (i = 0; i < CZ_VOICES; i++) {
        voices[i].gate = 0u;
        voices[i].held = 0u;
        if (voices[i].active) { voices[i].dca_st = ENV_REL; voices[i].dcw_st = ENV_REL; }
    }
}

void cz_dsp_panic(void)
{
    uint32_t i;
    demo_on = 0u;
    ctrl_sustain = 0u;
    mono_last_note = -1;
    for (i = 0; i < CZ_VOICES; i++) {
        voices[i].active = 0u;
        voices[i].gate = 0u;
        voices[i].held = 0u;
        voices[i].dca = 0.0f;
        voices[i].dcw = 0.0f;
        voices[i].dca_st = ENV_IDLE;
        voices[i].dcw_st = ENV_IDLE;
    }
    gain_now = 0.0f;
}

void cz_dsp_demo_toggle(int on)
{
    if (on && !demo_on) { demo_on = 1u; demo_samples = 0u; demo_step = 0u; }
    else if (!on && demo_on) { demo_on = 0u; cz_demo_release(); }
}

int  cz_dsp_demo_running(void)     { return (int)demo_on; }
void cz_dsp_get_meter(cz_meter_t *m) { *m = meter; }

void cz_dsp_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    cz_block_t blk;
    float dt_blk = (float)n * CZ_INV_SR;
    float vib_hz = 0.4f * fm_exp2f((float)cur_p.vib_rate * 0.055f);
    float vib_val;
    float bend_semi = ctrl_bend * (float)cfg_bend_range;
    float spread_amt = (float)cur_p.spread * 0.01f;
    float d2_off = (float)cur_p.dco2_semi + (float)cur_p.dco2_detune * 0.01f;
    float pit_decay = fm_expf(-dt_blk / (0.008f + (float)cur_p.pit_time * 0.016f));
    float vib_ramp = (cur_p.vib_delay == 0u) ? 1.0f : (dt_blk / (0.04f + (float)cur_p.vib_delay * 0.024f));
    float glide_c = (cur_p.voice_mode == CZ_VMODE_POLY8 || cur_p.glide == 0u)
                  ? 1.0f : (1.0f - fm_expf(-dt_blk / (0.006f + (float)cur_p.glide * 0.005f)));
    float live_dcw = (float)cur_p.dcw_base * 0.01f + (float)cur_p.dcw_env * 0.0065f;
    uint32_t v, active_cnt = 0u;
    float max_dca = 0.0f;

    if (demo_on)
        cz_demo_step(n);

    /* Vibrato LFO (Tri, Ramp Up, Ramp Down, Square — classic CZ-101!) */
    vib_ph += vib_hz * dt_blk;
    if (vib_ph >= 1.0f) vib_ph -= fm_floorf(vib_ph);
    if (cur_p.vib_wave == CZ_VIB_UP)       vib_val = 2.0f * vib_ph - 1.0f;
    else if (cur_p.vib_wave == CZ_VIB_DN)  vib_val = 1.0f - 2.0f * vib_ph;
    else if (cur_p.vib_wave == CZ_VIB_SQR) vib_val = vib_ph < 0.5f ? 1.0f : -1.0f;
    else                                   vib_val = fm_sin_turns(vib_ph);

    fx.chr_lp_l = fm_flush(fx.chr_lp_l); fx.chr_lp_r = fm_flush(fx.chr_lp_r);
    fx.dly_lp_l = fm_flush(fx.dly_lp_l); fx.dly_lp_r = fm_flush(fx.dly_lp_r);
    fx.rv_lp_l  = fm_flush(fx.rv_lp_l);  fx.rv_lp_r  = fm_flush(fx.rv_lp_r);
    fx.rv_tank_l = fm_flush(fx.rv_tank_l); fx.rv_tank_r = fm_flush(fx.rv_tank_r);
    fx.dc_yl = fm_flush(fx.dc_yl); fx.dc_yr = fm_flush(fx.dc_yr);

    for (v = 0; v < CZ_VOICES; v++) {
        cz_voice_t *vc = &voices[v];
        float prs_f, vib_amt, note_f, f1, f2, kbd_scale, vel_dcw, dca_v, pan;

        if (!vc->active) {
            meter.voice_lvl[v] = 0u;
            continue;
        }
        active_cnt++;

        vc->pitch_cur += (vc->pitch_tgt - vc->pitch_cur) * glide_c;
        vc->pit_env *= pit_decay;
        if (vc->pit_env < 0.0005f) vc->pit_env = 0.0f;
        vc->vib_env += vib_ramp;
        if (vc->vib_env > 1.0f) vc->vib_env = 1.0f;

        prs_f = fm_maxf((float)vc->prs * (1.0f / 127.0f), ctrl_cprs);
        vib_amt = ((float)cur_p.vib_depth * 0.012f) * vc->vib_env + ctrl_mod * 0.55f
                + ((cfg_prs_dest == 2u || cfg_prs_dest == 3u) ? prs_f * 0.40f : 0.0f);

        note_f = vc->pitch_cur + bend_semi + vib_val * vib_amt + vc->pit_env * (float)cur_p.pit_depth;
        if (cur_p.voice_mode == CZ_VMODE_UNI4 && v < 4u)
            note_f += UNI4_DET[v] * (0.4f + (float)cur_p.glide * 0.018f);

        f1 = 440.0f * fm_exp2f((note_f - 69.0f) * (1.0f / 12.0f));
        f2 = 440.0f * fm_exp2f((note_f + d2_off - 69.0f) * (1.0f / 12.0f));
        vc->inc1 = fm_clampf(f1 * CZ_INV_SR, 0.0001f, 0.45f);
        vc->inc2 = fm_clampf(f2 * CZ_INV_SR, 0.0001f, 0.45f);

        /* Nyquist-safe resonant carrier ceiling prevents upper-register aliasing */
        vc->res_max_r = fm_clampf(16500.0f / fm_maxf(f1, 60.0f), 1.5f, 14.0f);

        /* CZ-1 key follow + velocity + pressure -> DCW timbre */
        kbd_scale = 1.0f - fm_clampf((note_f - 60.0f) * 0.014f, 0.0f, 0.55f) * ((float)cur_p.dcw_kbd * 0.01f);
        vel_dcw = (1.0f - (float)cur_p.dcw_vel * 0.0085f) + ((float)cur_p.dcw_vel * 0.0085f) * vc->vel_f;
        vc->dcw_base_v = fm_clampf((float)cur_p.dcw_base * 0.01f * kbd_scale
                                   + ((cfg_prs_dest == 1u || cfg_prs_dest == 3u) ? prs_f * 0.45f : 0.0f), 0.0f, 1.0f);
        vc->dcw_env_v  = ((float)cur_p.dcw_env * 0.01f) * vel_dcw * kbd_scale;

        dca_v = (1.0f - (float)cur_p.dca_vel * 0.0085f) + ((float)cur_p.dca_vel * 0.0085f) * vc->vel_f;
        vc->dca_scale = dca_v * (cur_p.voice_mode == CZ_VMODE_UNI4 ? 0.34f : 0.42f);

        pan = VOICE_PAN[v] * spread_amt;
        vc->pan_l = 0.7071f * (1.0f - pan * 0.55f);
        vc->pan_r = 0.7071f * (1.0f + pan * 0.55f);

        {
            int32_t lv = (int32_t)(vc->dca * 255.0f);
            meter.voice_lvl[v] = (uint8_t)(lv > 255 ? 255 : lv);
            if (vc->dca > max_dca) {
                max_dca = vc->dca;
                live_dcw = fm_clampf(vc->dcw_base_v + vc->dcw * vc->dcw_env_v, 0.0f, 1.0f);
            }
        }
    }
    meter.active_count = (uint8_t)active_cnt;
    meter.live_dcw = fm_clampf(live_dcw, 0.0f, 1.0f);

    blk.n = n;
    blk.line_mode = cur_p.line_mode;
    blk.w1a = cur_p.dco1_w1; blk.w1b = cur_p.dco1_w2;
    blk.w2a = cur_p.dco2_w1; blk.w2b = cur_p.dco2_w2;
    blk.chorus = cur_p.chorus;
    blk.dco2_mix = (float)cur_p.dco2_mix * 0.01f;
    blk.dca_atk = cz_env_c(cur_p.dca_atk);
    blk.dca_dec = cz_env_c(cur_p.dca_dec);
    blk.dca_sus = (float)cur_p.dca_sus * 0.01f;
    blk.dca_rel = cz_env_c(cur_p.dca_rel);
    blk.dcw_atk = cz_env_c(cur_p.dcw_atk);
    blk.dcw_dec = cz_env_c(cur_p.dcw_dec);
    blk.dcw_sus = (float)cur_p.dcw_sus * 0.01f;
    blk.dcw_rel = cz_env_c(cur_p.dcw_rel);
    blk.master_tgt = (float)master_q12 * (1.0f / 4096.0f) * 8150000.0f;

    if (cur_p.chorus == CZ_CHR_I) {
        blk.chr_inc1 = 0.40f * CZ_INV_SR; blk.chr_inc2 = 0.45f * CZ_INV_SR;
        blk.chr_depth = 58.0f; blk.chr_wet = 0.44f;
    } else if (cur_p.chorus == CZ_CHR_II) {
        blk.chr_inc1 = 0.84f * CZ_INV_SR; blk.chr_inc2 = 0.92f * CZ_INV_SR;
        blk.chr_depth = 118.0f; blk.chr_wet = 0.56f;
    } else {
        blk.chr_inc1 = 0.55f * CZ_INV_SR; blk.chr_inc2 = 1.65f * CZ_INV_SR;
        blk.chr_depth = 105.0f; blk.chr_wet = 0.62f;
    }

    blk.dly_tgt = 1800.0f + (float)cur_p.dly_time * 140.0f;  /* 41 ms .. 360 ms per tap */
    blk.dly_fb  = (float)cur_p.dly_fb * 0.0085f;
    blk.dly_mix = (float)cur_p.dly_mix * 0.0070f;

    blk.rev_decay = 0.38f + (float)cur_p.rev_size * 0.0055f;
    blk.rev_mix   = (float)cur_p.rev_mix * 0.0082f;

    PLAT_FAR(cz_dsp_loop)(lr, &blk);
}
