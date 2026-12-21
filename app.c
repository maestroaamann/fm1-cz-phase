/* SPDX-License-Identifier: MPL-2.0 */
/* CZ-PHASE: 1984 Casio CZ-101 / CZ-1000 / CZ-1 Phase Distortion Polysynth for M-VAVE FM-1.
 *
 * Authentic Vintage Casio CZ Interface:
 *   - Matte charcoal Casio chassis + recessed backlit sage-green dot-matrix LCD strip
 *   - Real-time Phase Distortion waveform oscilloscope showing live DCW harmonic morphing
 *   - Color-coded Casio CZ-101 tactile tabs: HOME (Teal) / DCO (Coral) / DCW (Yellow) / DCA (Sky) / EFX (Pink)
 *   - 64 built-in Factory Presets (P00..P63 in ROM) + 64 saveable User Internal slots (U00..U63 in flash)
 *   - Full USB-MIDI, TRS MIDI IN, BLE-MIDI (own stack), USB Audio, velocity + poly aftertouch, and CC control */

#include "fastmath.h"
#include "cz_dsp.h"
#include "cz_presets.h"

/* ------------------------------------------- 1984 Casio CZ-101 / CZ-1 palette */
#define CZ_CHASSIS  RGB(20, 22, 26)      /* matte Casio charcoal faceplate */
#define CZ_BEZEL    RGB(42, 46, 54)      /* recessed LCD bezel frame */
#define CZ_CARD     RGB(30, 34, 40)      /* module box fill */
#define CZ_CARD_HI  RGB(46, 52, 62)      /* active/turned module box */
#define CZ_BORDER   RGB(66, 72, 82)      /* crisp faceplate hairline */

/* Iconic Casio CZ-101 / CZ-1 sage-green reflective LCD */
#define CZ_LCD_BG   RGB(142, 174, 118)   /* classic Casio sage green LCD background */
#define CZ_LCD_SH   RGB(116, 146, 94)    /* recessed LCD shadow & subtle grid */
#define CZ_LCD_HI   RGB(168, 198, 142)   /* LCD glass bottom-right bevel highlight */
#define CZ_LCD_FG   RGB(14, 28, 14)      /* crisp dark-olive dot-matrix ink */

/* Oscilloscope screen (phosphor-green monitor inset) */
#define CZ_SCP_BG   RGB(14, 28, 18)      /* dark phosphor green scope backing */
#define CZ_SCP_GRD  RGB(28, 52, 34)      /* subtle scope reticle */
#define CZ_SCP_WAV  RGB(148, 236, 134)   /* live PD waveform trace */
#define CZ_SCP_WAV2 RGB(74, 198, 188)    /* secondary DCO2 trace */

/* Signature Casio CZ-101 color-coded tactile accents */
#define CZ_TEAL     RGB(44, 198, 188)    /* Casio turquoise (HOME / PRESET / LINE) */
#define CZ_CORAL    RGB(238, 96, 68)     /* Casio coral-orange (DCO / SAVE / RING) */
#define CZ_YELLOW   RGB(240, 204, 68)    /* Casio mustard-yellow (DCW timbre) */
#define CZ_SKY      RGB(92, 178, 244)    /* Casio sky-blue (DCA amp) */
#define CZ_PINK     RGB(224, 112, 184)   /* Casio magenta-rose (EFX) */
#define CZ_SILVER   RGB(214, 222, 232)   /* crisp faceplate silkscreen white */
#define CZ_MUTED    RGB(132, 140, 152)   /* secondary legend grey */
#define CZ_DIM      RGB(76, 82, 94)      /* inactive label grey */

/* -------------------------------------------------------- flash persistence --- */
#define CZ_SET_MAGIC   0x435A3031u       /* "CZ01" */
#define CZ_USER_MAGIC  0x435A5531u       /* "CZU1" */
#define CZ_USER_HALF   32u               /* U00..U31 in OBJ_USER_A, U32..U63 in OBJ_USER_B */
#define CZ_TOTAL_SLOTS (CZ_NFACTORY + CZ_NUSER) /* 128 total (0..63=P00..P63, 64..127=U00..U63) */

typedef struct {
    uint32_t magic;
    int8_t   octave;                     /* -2 .. +2 */
    uint8_t  slot;                       /* 0..63 = P00..P63, 64..127 = U00..U63 */
    uint8_t  midi_ch;                    /* 0 = OMNI, 1..16 */
    uint8_t  vel_curve;                  /* 0=SOFT, 1=NORM, 2=HARD */
    uint8_t  bend_range;                 /* 1..12 */
    uint8_t  prs_dest;                   /* 0=OFF, 1=DCW, 2=VIB, 3=BOTH */
    uint8_t  ble_off;                    /* 0=ON, 1=OFF */
    uint8_t  rsv;
} cz_settings_t;

typedef struct {
    uint32_t magic;
    uint32_t version;
    uint32_t count;
    uint32_t rsv;
    cz_preset_t p[CZ_USER_HALF];
} cz_user_bank_t;

_Static_assert(sizeof(cz_user_bank_t) <= PLAT_STORE_MAX, "cz_user_bank_t fits in store object");

static cz_settings_t set;
static cz_user_bank_t user_a PLAT_POOL;
static cz_user_bank_t user_b PLAT_POOL;

static cz_preset_t edit_p;               /* active working patch */
static cz_preset_t saved_copy;           /* for A/B compare */
static uint8_t dirty;
static uint8_t comparing;
static uint8_t save_mode;                /* 1 while choosing destination U00..U63 & name */
static uint8_t save_slot;                /* 0..63 -> U00..U63 */
static uint8_t save_name_idx;            /* 0 = keep current name, 1..12 templates */

/* -------------------------------------------------------------- UI pages --- */
enum {
    PG_HOME = 0,
    PG_DCO1,                             /* EDIT 1/2: Line Mode, DCO1 W1, DCO1 W2, Detune */
    PG_DCO2,                             /* EDIT 2/2: DCO2 W1, DCO2 W2, Semi 2, Mix/Mod */
    PG_DCW1,                             /* SEL  1/2: Base, Env Depth, Attack, Decay */
    PG_DCW2,                             /* SEL  2/2: Sustain, Release, Vel->DCW, Key Flw */
    PG_DCA1,                             /* ENV  1/2: Attack, Decay, Sustain, Release */
    PG_DCA2,                             /* ENV  2/2: Vel->DCA, Pitch Depth, Pitch Time, Glide */
    PG_FX1,                              /* FX   1/2: Chorus, Rev Mix, Rev Size, Spread */
    PG_FX2,                              /* FX   2/2: Delay Mix, Delay Time, Delay FB, Voice Mode */
    PG_VIB,                              /* LFO     : Vibrato Wave, Rate, Depth, Delay */
    PG_GLO,                              /* GLO     : MIDI Ch, Vel Curve, Bend, Aftertouch Dest */
    PG_COUNT
};

static const char *const PG_NAME[PG_COUNT] = {
    "HOME", "DCO 1/2", "DCO 2/2", "DCW 1/2", "DCW 2/2",
    "DCA 1/2", "DCA 2/2", "EFX 1/2", "EFX 2/2", "VIBRATO", "GLOBAL"
};

static const char *const WAVE_STR[8]   = { "SAW", "SQR", "PLS", "DBL", "SPL", "RSW", "RTR", "RTP" };
static const char *const LINE_STR[5]   = { "1", "1+1'", "1+2'", "RING", "NOIS" };
static const char *const VIB_STR[4]    = { "TRI", "UP", "DOWN", "SQR" };
static const char *const VMODE_STR[3]  = { "POLY 8", "UNI 4", "MONO" };
static const char *const CHR_STR[4]    = { "OFF", "CHR I", "CHR II", "ENSEM" };
static const char *const VCURVE_STR[3] = { "SOFT", "NORM", "HARD" };
static const char *const PRS_STR[4]    = { "OFF", "DCW", "VIB", "BOTH" };

static const char *const USER_NAMES[13] = {
    "(KEEP)", "USER BRASS", "USER EP", "USER BASS", "USER BELL",
    "USER PAD", "USER LEAD", "USER STRNG", "USER FLUTE", "USER RING",
    "USER ORGAN", "USER PLUCK", "USER FX"
};

static struct {
    uint8_t  page;
    uint8_t  redraw;
    uint32_t keys, btn;
    uint8_t  vel[NKEYS], prs[NKEYS];
    int32_t  key_note[NKEYS];
    uint32_t rec_t;
    uint32_t turned_at[4];
    char     msg[2][24];
    uint32_t msg_until;
    uint32_t cpu_pct;
    uint32_t anim_tick;
} ui;

static volatile uint32_t midi_rx_cnt;
static volatile uint8_t  midi_pc_pending;
static volatile uint8_t  midi_pc_val;
static volatile uint8_t  midi_cc_dirty;

/* --------------------------------------------------------- string helpers --- */
static void s_cat(char *d, const char *s)
{
    while (*d) d++;
    while (*s) *d++ = *s++;
    *d = 0;
}

static void s_copy(char *d, const char *s, uint32_t max)
{
    uint32_t i;
    for (i = 0; i + 1u < max && s && s[i]; i++)
        d[i] = s[i];
    d[i] = 0;
}

static void s_int(int32_t v, char *b)
{
    char t[12];
    int n = 0;
    uint32_t u = (uint32_t)(v < 0 ? -v : v);
    do t[n++] = (char)('0' + u % 10u);
    while ((u /= 10u) && n < 11);
    if (v < 0) *b++ = '-';
    while (n) *b++ = t[--n];
    *b = 0;
}

static void s_signed(int32_t v, char *b)
{
    if (v > 0) { *b++ = '+'; s_int(v, b); }
    else s_int(v, b);
}

static void s_slot_tag(uint32_t slot, char *b)
{
    uint32_t n = slot & 63u;
    b[0] = (slot < CZ_NFACTORY) ? 'P' : 'U';
    b[1] = (char)('0' + (n / 10u) % 10u);
    b[2] = (char)('0' + n % 10u);
    b[3] = 0;
}

/* ------------------------------------------------------ preset persistence --- */
static cz_preset_t *user_ptr(uint32_t uidx)
{
    uidx &= 63u;
    if (uidx < CZ_USER_HALF)
        return &user_a.p[uidx];
    return &user_b.p[uidx - CZ_USER_HALF];
}

static const cz_preset_t *slot_ptr(uint32_t slot)
{
    if (slot < CZ_NFACTORY)
        return &CZ_FACTORY[slot];
    return user_ptr(slot - CZ_NFACTORY);
}

static void init_user_slot(cz_preset_t *dst, uint32_t uidx)
{
    /* Seed empty user slots with clean CZ Init patch (P63) */
    *dst = CZ_FACTORY[CZ_NFACTORY - 1u];
    dst->name[0] = 'U'; dst->name[1] = 'S'; dst->name[2] = 'E'; dst->name[3] = 'R';
    dst->name[4] = ' ';
    dst->name[5] = (char)('0' + (uidx / 10u) % 10u);
    dst->name[6] = (char)('0' + uidx % 10u);
    dst->name[7] = 0;
}

static void user_banks_default(void)
{
    uint32_t i;
    user_a.magic = CZ_USER_MAGIC; user_a.version = 1u; user_a.count = CZ_USER_HALF; user_a.rsv = 0u;
    user_b.magic = CZ_USER_MAGIC; user_b.version = 1u; user_b.count = CZ_USER_HALF; user_b.rsv = 0u;
    for (i = 0; i < CZ_NUSER; i++)
        init_user_slot(user_ptr(i), i);
}

static void settings_defaults(void)
{
    set.magic = CZ_SET_MAGIC;
    set.octave = 0;
    set.slot = 0u;
    set.midi_ch = 0u;
    set.vel_curve = 1u;
    set.bend_range = 2u;
    set.prs_dest = 1u;                   /* CZ-1 default: aftertouch -> DCW brightness */
    set.ble_off = 0u;
    set.rsv = 0u;
}

static void sanitize_preset(cz_preset_t *p)
{
    p->name[11] = 0;
    if (p->line_mode > 4u) p->line_mode = CZ_LINE_1;
    if (p->dco1_w1 > 7u)   p->dco1_w1 = CZ_W_SAW;
    if (p->dco1_w2 > 7u)   p->dco1_w2 = CZ_W_SAW;
    if (p->dco2_w1 > 7u)   p->dco2_w1 = CZ_W_SAW;
    if (p->dco2_w2 > 7u)   p->dco2_w2 = CZ_W_SAW;
    if (p->dco2_semi < -12) p->dco2_semi = -12;
    if (p->dco2_semi > 24)  p->dco2_semi = 24;
    if (p->dco2_detune < -50) p->dco2_detune = -50;
    if (p->dco2_detune > 50)  p->dco2_detune = 50;
    if (p->dco2_mix > 100u) p->dco2_mix = 50u;
    if (p->dcw_base > 100u) p->dcw_base = 20u;
    if (p->dcw_env > 100u)  p->dcw_env = 60u;
    if (p->dcw_atk > 100u)  p->dcw_atk = 0u;
    if (p->dcw_dec > 100u)  p->dcw_dec = 35u;
    if (p->dcw_sus > 100u)  p->dcw_sus = 50u;
    if (p->dcw_rel > 100u)  p->dcw_rel = 30u;
    if (p->dcw_vel > 100u)  p->dcw_vel = 50u;
    if (p->dcw_kbd > 100u)  p->dcw_kbd = 30u;
    if (p->dca_atk > 100u)  p->dca_atk = 0u;
    if (p->dca_dec > 100u)  p->dca_dec = 30u;
    if (p->dca_sus > 100u)  p->dca_sus = 80u;
    if (p->dca_rel > 100u)  p->dca_rel = 30u;
    if (p->dca_vel > 100u)  p->dca_vel = 50u;
    if (p->pit_depth < -24) p->pit_depth = -24;
    if (p->pit_depth > 24)  p->pit_depth = 24;
    if (p->pit_time > 100u) p->pit_time = 15u;
    if (p->vib_wave > 3u)   p->vib_wave = CZ_VIB_TRI;
    if (p->vib_rate > 100u) p->vib_rate = 44u;
    if (p->vib_depth > 100u) p->vib_depth = 0u;
    if (p->vib_delay > 100u) p->vib_delay = 40u;
    if (p->voice_mode > 2u) p->voice_mode = CZ_VMODE_POLY8;
    if (p->glide > 100u)    p->glide = 0u;
    if (p->chorus > 3u)     p->chorus = CZ_CHR_OFF;
    if (p->dly_mix > 100u)  p->dly_mix = 0u;
    if (p->dly_time > 100u) p->dly_time = 45u;
    if (p->dly_fb > 100u)   p->dly_fb = 30u;
    if (p->rev_mix > 100u)  p->rev_mix = 25u;
    if (p->rev_size > 100u) p->rev_size = 55u;
    if (p->spread > 100u)   p->spread = 45u;
}

static void load_slot(uint32_t slot)
{
    if (slot >= CZ_TOTAL_SLOTS) slot = 0u;
    set.slot = (uint8_t)slot;
    edit_p = *slot_ptr(slot);
    sanitize_preset(&edit_p);
    saved_copy = edit_p;
    dirty = 0u;
    comparing = 0u;
    save_mode = 0u;
    cz_dsp_set_preset(&edit_p);
    ui.redraw = 1u;
}

static void store_load_all(void)
{
    uint32_t i;
    if (plat_store_load(OBJ_SETTINGS, &set, sizeof set) != (int)sizeof set || set.magic != CZ_SET_MAGIC
        || set.octave < -2 || set.octave > 2 || set.slot >= CZ_TOTAL_SLOTS || set.midi_ch > 16u
        || set.vel_curve > 2u || set.bend_range < 1u || set.bend_range > 12u
        || set.prs_dest > 3u || set.ble_off > 1u) {
        settings_defaults();
    }
    user_banks_default();
    if (plat_store_load(OBJ_USER_A, &user_a, sizeof user_a) != (int)sizeof user_a
        || user_a.magic != CZ_USER_MAGIC || user_a.count != CZ_USER_HALF) {
        user_a.magic = CZ_USER_MAGIC; user_a.version = 1u; user_a.count = CZ_USER_HALF; user_a.rsv = 0u;
        for (i = 0; i < CZ_USER_HALF; i++)
            init_user_slot(&user_a.p[i], i);
    }
    if (plat_store_load(OBJ_USER_B, &user_b, sizeof user_b) != (int)sizeof user_b
        || user_b.magic != CZ_USER_MAGIC || user_b.count != CZ_USER_HALF) {
        user_b.magic = CZ_USER_MAGIC; user_b.version = 1u; user_b.count = CZ_USER_HALF; user_b.rsv = 0u;
        for (i = 0; i < CZ_USER_HALF; i++)
            init_user_slot(&user_b.p[i], CZ_USER_HALF + i);
    }
}

int cz_ble_off(void) { return set.ble_off; }

/* ------------------------------------------------------------- MIDI input --- */
static void midi_in_poll(void)
{
    uint32_t pkt;
    int port;
    while (plat_midi_in(&pkt, &port)) {
        uint32_t st = (pkt >> 8) & 0xFFu;
        uint32_t d1 = (pkt >> 16) & 0x7Fu;
        uint32_t d2 = (pkt >> 24) & 0x7Fu;
        uint32_t cmd = st & 0xF0u;
        uint32_t ch = (st & 0x0Fu) + 1u;
        (void)port;

        if (st >= 0xF8u) continue;
        if (set.midi_ch != 0u && ch != set.midi_ch) continue;
        midi_rx_cnt++;

        if (cmd == 0x90u && d2 > 0u) {
            cz_dsp_note_on((int32_t)d1, (uint8_t)d2);
        } else if (cmd == 0x80u || (cmd == 0x90u && d2 == 0u)) {
            cz_dsp_note_off((int32_t)d1);
        } else if (cmd == 0xA0u) {
            cz_dsp_poly_pressure((int32_t)d1, (uint8_t)d2);
        } else if (cmd == 0xD0u) {
            cz_dsp_channel_pressure((uint8_t)d1);
        } else if (cmd == 0xE0u) {
            cz_dsp_pitch_bend(((int32_t)d1 | ((int32_t)d2 << 7)) - 8192);
        } else if (cmd == 0xC0u) {
            if (d1 < CZ_TOTAL_SLOTS) {
                midi_pc_val = (uint8_t)d1;
                midi_pc_pending = 1u;
            }
        } else if (cmd == 0xB0u) {
            uint8_t pct = (uint8_t)((d2 * 100u + 63u) / 127u);
            if (d1 == 1u)       cz_dsp_mod_wheel((uint8_t)d2);
            else if (d1 == 64u) cz_dsp_sustain(d2 >= 64u ? 1u : 0u);
            else if (d1 == 120u || d1 == 123u) cz_dsp_all_notes_off();
            else if (d1 == 74u) { edit_p.dcw_env  = pct; midi_cc_dirty = 1u; }
            else if (d1 == 71u) { edit_p.dcw_base = pct; midi_cc_dirty = 1u; }
            else if (d1 == 73u) { edit_p.dcw_atk  = pct; midi_cc_dirty = 1u; }
            else if (d1 == 72u) { edit_p.dca_rel  = pct; midi_cc_dirty = 1u; }
            else if (d1 == 93u) { edit_p.chorus   = (uint8_t)(d2 >> 5); midi_cc_dirty = 1u; }
            else if (d1 == 94u) { edit_p.dly_mix  = pct; midi_cc_dirty = 1u; }
            else if (d1 == 91u) { edit_p.rev_mix  = pct; midi_cc_dirty = 1u; }
            if (midi_cc_dirty)
                cz_dsp_set_preset(&edit_p);
        }
    }
}

/* ------------------------------------------------------- platform audio --- */
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    midi_in_poll();
    cz_dsp_render(lr, n, master_q12);
}

void app_panic(void) { cz_dsp_panic(); }

void app_init(void)
{
    uint32_t i;
    for (i = 0; i < NKEYS; i++)
        ui.key_note[i] = -1;
    cz_dsp_init();
    store_load_all();
    cz_dsp_set_global(set.bend_range, set.vel_curve, set.prs_dest);
    load_slot(set.slot);
}

/* ----------------------------------------------------------- app_say / TTS --- */
void app_say(const char *a, const char *b)
{
    char t[48];
    s_copy(ui.msg[0], a, 24u);
    s_copy(ui.msg[1], b, 24u);
    ui.msg_until = plat_ms() + 1150u;
    ui.redraw = 1u;
    if (ann_on()) {
        t[0] = 0;
        s_cat(t, ui.msg[0]);
        if (ui.msg[1][0]) { s_cat(t, " "); s_cat(t, ui.msg[1]); }
        ann_say(t, 0, ANN_NOW);
    }
}

static void speak(void)
{
    if (ann_on() && ann_where()) {
        char t[96], tag[6];
        s_slot_tag(set.slot, tag);
        t[0] = 0;
        s_cat(t, "CZ-PHASE ");
        s_cat(t, tag);
        s_cat(t, " ");
        s_cat(t, edit_p.name);
        s_cat(t, ". ");
        s_cat(t, PG_NAME[ui.page]);
        ann_say(t, 0, ANN_NOW);
    }
    ann_tick(plat_ms());
}

/* --------------------------------------------------- parameter adjustment --- */
static void apply_edit(const char *lbl, const char *val)
{
    if (comparing) {
        comparing = 0u;
        saved_copy = *slot_ptr(set.slot);
    }
    dirty = 1u;
    cz_dsp_set_preset(&edit_p);
    app_say(lbl, val);
}

static int32_t adj_u8(uint8_t *p, int32_t d, int32_t lo, int32_t hi)
{
    int32_t v = clamp((int32_t)*p + d, lo, hi);
    *p = (uint8_t)v;
    return v;
}

static int32_t adj_i8(int8_t *p, int32_t d, int32_t lo, int32_t hi)
{
    int32_t v = clamp((int32_t)*p + d, lo, hi);
    *p = (int8_t)v;
    return v;
}

static void turn_knob(uint32_t k, int32_t d)
{
    char b[16];
    int32_t v;
    int32_t step = (d > 1 || d < -1) ? d * 2 : d;

    ui.turned_at[k] = plat_ms();

    /* On Save confirmation overlay, K1 selects user name template */
    if (save_mode) {
        if (k == 0u) {
            int32_t ni = (int32_t)save_name_idx + d;
            while (ni < 0) ni += 13;
            while (ni >= 13) ni -= 13;
            save_name_idx = (uint8_t)ni;
            ui.redraw = 1u;
        }
        return;
    }

    switch (ui.page) {
    case PG_HOME:
        if (k == 0u) {
            v = adj_u8(&edit_p.dcw_env, step * 2, 0, 100);
            s_int(v, b); apply_edit("DCW ENV", b);
        } else if (k == 1u) {
            v = adj_u8(&edit_p.dcw_base, step * 2, 0, 100);
            s_int(v, b); apply_edit("DCW BASE", b);
        } else if (k == 2u) {
            v = adj_u8(&edit_p.dca_rel, step * 2, 0, 100);
            s_int(v, b); apply_edit("DCA REL", b);
        } else {
            v = adj_u8(&edit_p.rev_mix, step * 2, 0, 100);
            s_int(v, b); apply_edit("REVERB", b);
        }
        break;

    case PG_DCO1:
        if (k == 0u) {
            v = adj_u8(&edit_p.line_mode, d, 0, 4);
            apply_edit("LINE", LINE_STR[v]);
        } else if (k == 1u) {
            v = adj_u8(&edit_p.dco1_w1, d, 0, 7);
            apply_edit("DCO1 W1", WAVE_STR[v]);
        } else if (k == 2u) {
            v = adj_u8(&edit_p.dco1_w2, d, 0, 7);
            apply_edit("DCO1 W2", WAVE_STR[v]);
        } else {
            v = adj_i8(&edit_p.dco2_detune, step, -50, 50);
            s_signed(v, b); s_cat(b, "c");
            apply_edit("DETUNE", b);
        }
        break;

    case PG_DCO2:
        if (k == 0u) {
            v = adj_u8(&edit_p.dco2_w1, d, 0, 7);
            apply_edit("DCO2 W1", WAVE_STR[v]);
        } else if (k == 1u) {
            v = adj_u8(&edit_p.dco2_w2, d, 0, 7);
            apply_edit("DCO2 W2", WAVE_STR[v]);
        } else if (k == 2u) {
            v = adj_i8(&edit_p.dco2_semi, d, -12, 24);
            s_signed(v, b); s_cat(b, " ST");
            apply_edit("DCO2 SEMI", b);
        } else {
            v = adj_u8(&edit_p.dco2_mix, step * 2, 0, 100);
            s_int(v, b); apply_edit("L2 / MOD", b);
        }
        break;

    case PG_DCW1:
        if (k == 0u) {
            v = adj_u8(&edit_p.dcw_base, step * 2, 0, 100);
            s_int(v, b); apply_edit("DCW BASE", b);
        } else if (k == 1u) {
            v = adj_u8(&edit_p.dcw_env, step * 2, 0, 100);
            s_int(v, b); apply_edit("DCW ENV", b);
        } else if (k == 2u) {
            v = adj_u8(&edit_p.dcw_atk, step * 2, 0, 100);
            s_int(v, b); apply_edit("DCW ATK", b);
        } else {
            v = adj_u8(&edit_p.dcw_dec, step * 2, 0, 100);
            s_int(v, b); apply_edit("DCW DEC", b);
        }
        break;

    case PG_DCW2:
        if (k == 0u) {
            v = adj_u8(&edit_p.dcw_sus, step * 2, 0, 100);
            s_int(v, b); apply_edit("DCW SUS", b);
        } else if (k == 1u) {
            v = adj_u8(&edit_p.dcw_rel, step * 2, 0, 100);
            s_int(v, b); apply_edit("DCW REL", b);
        } else if (k == 2u) {
            v = adj_u8(&edit_p.dcw_vel, step * 2, 0, 100);
            s_int(v, b); apply_edit("VEL->DCW", b);
        } else {
            v = adj_u8(&edit_p.dcw_kbd, step * 2, 0, 100);
            s_int(v, b); apply_edit("KEY FLW", b);
        }
        break;

    case PG_DCA1:
        if (k == 0u) {
            v = adj_u8(&edit_p.dca_atk, step * 2, 0, 100);
            s_int(v, b); apply_edit("DCA ATK", b);
        } else if (k == 1u) {
            v = adj_u8(&edit_p.dca_dec, step * 2, 0, 100);
            s_int(v, b); apply_edit("DCA DEC", b);
        } else if (k == 2u) {
            v = adj_u8(&edit_p.dca_sus, step * 2, 0, 100);
            s_int(v, b); apply_edit("DCA SUS", b);
        } else {
            v = adj_u8(&edit_p.dca_rel, step * 2, 0, 100);
            s_int(v, b); apply_edit("DCA REL", b);
        }
        break;

    case PG_DCA2:
        if (k == 0u) {
            v = adj_u8(&edit_p.dca_vel, step * 2, 0, 100);
            s_int(v, b); apply_edit("VEL->DCA", b);
        } else if (k == 1u) {
            v = adj_i8(&edit_p.pit_depth, d, -24, 24);
            s_signed(v, b); s_cat(b, " ST");
            apply_edit("PIT ENV", b);
        } else if (k == 2u) {
            v = adj_u8(&edit_p.pit_time, step * 2, 0, 100);
            s_int(v, b); apply_edit("PIT TIME", b);
        } else {
            v = adj_u8(&edit_p.glide, step * 2, 0, 100);
            s_int(v, b); apply_edit("GLIDE", b);
        }
        break;

    case PG_FX1:
        if (k == 0u) {
            v = adj_u8(&edit_p.chorus, d, 0, 3);
            apply_edit("CHORUS", CHR_STR[v]);
        } else if (k == 1u) {
            v = adj_u8(&edit_p.rev_mix, step * 2, 0, 100);
            s_int(v, b); apply_edit("REV MIX", b);
        } else if (k == 2u) {
            v = adj_u8(&edit_p.rev_size, step * 2, 0, 100);
            s_int(v, b); apply_edit("REV SIZE", b);
        } else {
            v = adj_u8(&edit_p.spread, step * 2, 0, 100);
            s_int(v, b); apply_edit("SPREAD", b);
        }
        break;

    case PG_FX2:
        if (k == 0u) {
            v = adj_u8(&edit_p.dly_mix, step * 2, 0, 100);
            s_int(v, b); apply_edit("DLY MIX", b);
        } else if (k == 1u) {
            v = adj_u8(&edit_p.dly_time, step * 2, 0, 100);
            s_int(40 + (v * 310) / 100, b); s_cat(b, "ms");
            apply_edit("DLY TIME", b);
        } else if (k == 2u) {
            v = adj_u8(&edit_p.dly_fb, step * 2, 0, 100);
            s_int(v, b); apply_edit("DLY FDBK", b);
        } else {
            v = adj_u8(&edit_p.voice_mode, d, 0, 2);
            cz_dsp_all_notes_off();
            apply_edit("VOICE", VMODE_STR[v]);
        }
        break;

    case PG_VIB:
        if (k == 0u) {
            v = adj_u8(&edit_p.vib_wave, d, 0, 3);
            apply_edit("VIB WAVE", VIB_STR[v]);
        } else if (k == 1u) {
            v = adj_u8(&edit_p.vib_rate, step * 2, 0, 100);
            s_int(v, b); apply_edit("VIB RATE", b);
        } else if (k == 2u) {
            v = adj_u8(&edit_p.vib_depth, step * 2, 0, 100);
            s_int(v, b); apply_edit("VIB DPTH", b);
        } else {
            v = adj_u8(&edit_p.vib_delay, step * 2, 0, 100);
            s_int(v, b); apply_edit("VIB DLY", b);
        }
        break;

    case PG_GLO:
        if (k == 0u) {
            v = adj_u8(&set.midi_ch, d, 0, 16);
            if (v == 0) app_say("MIDI CH", "OMNI");
            else { s_int(v, b); app_say("MIDI CH", b); }
        } else if (k == 1u) {
            v = adj_u8(&set.vel_curve, d, 0, 2);
            cz_dsp_set_global(set.bend_range, set.vel_curve, set.prs_dest);
            app_say("VEL CRV", VCURVE_STR[v]);
        } else if (k == 2u) {
            v = adj_u8(&set.bend_range, d, 1, 12);
            cz_dsp_set_global(set.bend_range, set.vel_curve, set.prs_dest);
            s_int(v, b); s_cat(b, " ST");
            app_say("BEND", b);
        } else {
            v = adj_u8(&set.prs_dest, d, 0, 3);
            cz_dsp_set_global(set.bend_range, set.vel_curve, set.prs_dest);
            app_say("PRESSURE", PRS_STR[v]);
        }
        break;

    default:
        break;
    }
}

static void save_confirm_write(void)
{
    int rc_p, rc_s;
    char tag[6];
    if (save_name_idx > 0u && save_name_idx < 13u)
        s_copy(edit_p.name, USER_NAMES[save_name_idx], 12u);

    *user_ptr(save_slot) = edit_p;
    set.slot = (uint8_t)(CZ_NFACTORY + save_slot);
    saved_copy = edit_p;
    comparing = 0u;
    save_mode = 0u;

    cz_dsp_all_notes_off();
    if (save_slot < CZ_USER_HALF)
        rc_p = plat_store_save(OBJ_USER_A, &user_a, sizeof user_a);
    else
        rc_p = plat_store_save(OBJ_USER_B, &user_b, sizeof user_b);
    rc_s = plat_store_save(OBJ_SETTINGS, &set, sizeof set);

    s_slot_tag(set.slot, tag);
    if (rc_p == 0 && rc_s == 0) {
        dirty = 0u;
        app_say("STORED", tag);
    } else {
        app_say("WRITE", "FAILED");
    }
}

/* ----------------------------------------------------------- input handler --- */
static void input(void)
{
    uint32_t keys, btn = plat_buttons(), k;
    int32_t e;

    if (midi_pc_pending) {
        uint8_t pc = midi_pc_val;
        midi_pc_pending = 0u;
        load_slot(pc);
        {
            char tag[6];
            s_slot_tag(pc, tag);
            app_say(tag, edit_p.name);
        }
    }
    if (midi_cc_dirty) {
        midi_cc_dirty = 0u;
        dirty = 1u;
        ui.redraw = 1u;
    }

    touch_poll();
    keys = touch_keys();
    for (k = 0; k < NKEYS; k++) {
        uint32_t bit = 1u << k;
        if ((keys & bit) && !(ui.keys & bit)) {
            uint32_t v = touch_vel(k);
            int32_t note = 53 + (int32_t)k + 12 * set.octave;
            ui.vel[k] = (uint8_t)v;
            ui.prs[k] = 0u;
            ui.key_note[k] = note;
            cz_dsp_note_on(note, (uint8_t)v);
            plat_midi_send(0x09u | (0x90u << 8) | ((uint32_t)note << 16) | (v << 24), TO_USB | TO_BLE);
        } else if (!(keys & bit) && (ui.keys & bit)) {
            int32_t note = ui.key_note[k];
            ui.prs[k] = 0u;
            ui.key_note[k] = -1;
            if (note >= 0) {
                cz_dsp_note_off(note);
                plat_midi_send(0x08u | (0x80u << 8) | ((uint32_t)note << 16), TO_USB | TO_BLE);
            }
        } else if ((keys & bit) && touch_pressure(k) != ui.prs[k]) {
            int32_t note = ui.key_note[k];
            ui.prs[k] = touch_pressure(k);
            if (note >= 0) {
                cz_dsp_poly_pressure(note, ui.prs[k]);
                plat_midi_send(0x0Au | (0xA0u << 8) | ((uint32_t)note << 16) | ((uint32_t)ui.prs[k] << 24),
                               TO_USB | TO_BLE);
            }
            ui.redraw = 1u;
        }
    }

    for (k = 0; k < NB; k++) {
        uint32_t bit = 1u << k;
        if (!(btn & bit) || (ui.btn & bit))
            continue;

        if (save_mode && k != B_SAVE) {
            save_mode = 0u;
            app_say("WRITE", "CANCEL");
            continue;
        }

        if (k == B_HOME) {
            ui.page = PG_HOME; ui.msg_until = 0u; ui.redraw = 1u;
        } else if (k == B_EDIT) {
            ui.page = (ui.page == PG_DCO1) ? PG_DCO2 : PG_DCO1;
            ui.msg_until = 0u; ui.redraw = 1u;
        } else if (k == B_SEL) {
            ui.page = (ui.page == PG_DCW1) ? PG_DCW2 : PG_DCW1;
            ui.msg_until = 0u; ui.redraw = 1u;
        } else if (k == B_ENV) {
            ui.page = (ui.page == PG_DCA1) ? PG_DCA2 : PG_DCA1;
            ui.msg_until = 0u; ui.redraw = 1u;
        } else if (k == B_FX) {
            ui.page = (ui.page == PG_FX1) ? PG_FX2 : PG_FX1;
            ui.msg_until = 0u; ui.redraw = 1u;
        } else if (k == B_LFO) {
            ui.page = PG_VIB; ui.msg_until = 0u; ui.redraw = 1u;
        } else if (k == B_GLO) {
            ui.page = PG_GLO; ui.msg_until = 0u; ui.redraw = 1u;
        } else if (k == B_OCTDN || k == B_OCTUP) {
            int32_t o = clamp(set.octave + (k == B_OCTUP ? 1 : -1), -2, 2);
            if (o != set.octave) {
                char b[6];
                set.octave = (int8_t)o;
                s_signed(o, b);
                app_say("OCTAVE", b);
            }
        } else if (k == B_PLAY) {
            int on = !cz_dsp_demo_running();
            cz_dsp_demo_toggle(on);
            app_say("CZ DEMO", on ? "PLAY" : "STOP");
        } else if (k == B_ARP) {
            /* Casio CZ COMPARE/RECALL */
            cz_preset_t tmp = edit_p;
            edit_p = saved_copy;
            saved_copy = tmp;
            comparing = (uint8_t)!comparing;
            cz_dsp_set_preset(&edit_p);
            app_say("COMPARE", comparing ? "ORIG" : "EDIT");
        } else if (k == B_SEQ) {
            /* Casio CZ PRESET (P00..P63) <-> INTERNAL USER (U00..U63) bank switch */
            uint32_t next = (set.slot < CZ_NFACTORY)
                          ? (CZ_NFACTORY + (set.slot & 63u))
                          : (set.slot & 63u);
            char tag[6];
            load_slot(next);
            s_slot_tag(next, tag);
            app_say(next < CZ_NFACTORY ? "PRESET" : "INTERNAL", tag);
        } else if (k == B_SAVE) {
            if (!save_mode) {
                save_mode = 1u;
                /* Always target User Internal bank U00..U63 so 64 Factory ROM patches stay safe! */
                save_slot = (set.slot >= CZ_NFACTORY) ? (uint8_t)(set.slot - CZ_NFACTORY) : 0u;
                save_name_idx = 0u;
                ui.msg_until = 0u;
                ui.redraw = 1u;
            } else {
                save_confirm_write();
            }
        } else if (k == B_REC && FM1B_BLE) {
            ui.rec_t = plat_ms();
        }
    }

    if (FM1B_BLE && ui.rec_t) {
        if ((btn >> B_REC) & 1u) {
            if (plat_ms() - ui.rec_t >= 1000u) {
                ui.rec_t = 0u;
                set.ble_off = (uint8_t)!set.ble_off;
                plat_ble_enable(!set.ble_off);
                plat_store_save(OBJ_SETTINGS, &set, sizeof set);
                app_say("BLUETOOTH", set.ble_off ? "OFF" : "ON");
            }
        } else {
            ui.rec_t = 0u;
            cz_dsp_all_notes_off();
            app_say("VOICES", "MUTED");
        }
    }

    if ((e = plat_enc(EN_PRESET)) != 0) {
        if (save_mode) {
            int32_t s = (int32_t)save_slot + e;
            while (s < 0) s += (int32_t)CZ_NUSER;
            while (s >= (int32_t)CZ_NUSER) s -= (int32_t)CZ_NUSER;
            save_slot = (uint8_t)s;
            ui.redraw = 1u;
        } else {
            int32_t idx = (int32_t)set.slot + e;
            while (idx < 0) idx += (int32_t)CZ_TOTAL_SLOTS;
            while (idx >= (int32_t)CZ_TOTAL_SLOTS) idx -= (int32_t)CZ_TOTAL_SLOTS;
            load_slot((uint32_t)idx);
            {
                char tag[6];
                s_slot_tag((uint32_t)idx, tag);
                app_say(tag, edit_p.name);
            }
        }
    }

    if ((e = plat_enc(EN_SELECT)) != 0) {
        if (!save_mode) {
            int32_t pg = (int32_t)ui.page + e;
            while (pg < 0) pg += PG_COUNT;
            while (pg >= PG_COUNT) pg -= PG_COUNT;
            ui.page = (uint8_t)pg;
            ui.msg_until = 0u;
            ui.redraw = 1u;
        }
    }

    if ((e = plat_enc(EN_ALGO)) != 0) {
        if (!save_mode) {
            int32_t v = adj_u8(&edit_p.line_mode, e, 0, 4);
            apply_edit("LINE", LINE_STR[v]);
        }
    }

    for (k = 0; k < 4u; k++) {
        if ((e = plat_enc((int)(EN_K1 + k))) != 0)
            turn_knob(k, e);
    }

    if (keys != ui.keys || btn != ui.btn)
        ui.redraw = 1u;
    ui.keys = keys;
    ui.btn = btn;

    /* Button LEDs mirror active CZ section */
    {
        uint32_t bleds = 0u;
        if (ui.page == PG_HOME) bleds |= 1u << B_HOME;
        else if (ui.page == PG_DCO1 || ui.page == PG_DCO2) bleds |= 1u << B_EDIT;
        else if (ui.page == PG_DCW1 || ui.page == PG_DCW2) bleds |= 1u << B_SEL;
        else if (ui.page == PG_DCA1 || ui.page == PG_DCA2) bleds |= 1u << B_ENV;
        else if (ui.page == PG_FX1  || ui.page == PG_FX2)  bleds |= 1u << B_FX;
        else if (ui.page == PG_VIB) bleds |= 1u << B_LFO;
        else if (ui.page == PG_GLO) bleds |= 1u << B_GLO;
        if (dirty || save_mode) bleds |= 1u << B_SAVE;
        if (comparing) bleds |= 1u << B_ARP;
        if (set.slot >= CZ_NFACTORY) bleds |= 1u << B_SEQ;
        if (cz_dsp_demo_running()) bleds |= 1u << B_PLAY;
        plat_play_red(0);
        plat_glow(1);
        plat_leds(bleds | btn, keys);
    }
}

void app_input_only(void) { input(); }

/* ----------------------------------------------------------- UI drawing --- */

/* Casio CZ modular parameter box (2x2 or 4x1 row) */
static void draw_card(int32_t x, int32_t y, int32_t w, int32_t h,
                      const char *ktag, const char *label, const char *val,
                      int32_t pct, int lit, uint16_t accent)
{
    uint16_t bg = lit ? CZ_CARD_HI : CZ_CARD;
    uint16_t br = lit ? accent : CZ_BORDER;
    int32_t bw = w - 10;
    int32_t fill = (clamp(pct, 0, 100) * bw) / 100;
    int compact = (w < 80);

    cv_rect(x, y, w, h, br);
    cv_rect(x + 1, y + 1, w - 2, h - 2, bg);
    cv_rect(x + 1, y + 1, w - 2, compact ? 13 : 14, lit ? accent : RGB(38, 42, 50));

    if (compact) {
        cv_text(x + 3, y + 2, &FONT_T, ktag, lit ? C_BLACK : accent);
        cv_text(x + 14, y + 2, &FONT_T, label, lit ? C_BLACK : CZ_SILVER);
        cv_text(x + (w - text_w(&FONT_B, val)) / 2, y + 19, &FONT_B, val, C_WHITE);
    } else {
        cv_text(x + 5, y + 2, &FONT_XS, ktag, lit ? C_BLACK : accent);
        cv_text(x + 25, y + 2, &FONT_XS, label, lit ? C_BLACK : CZ_SILVER);
        cv_text(x + (w - text_w(&FONT_B, val)) / 2, y + 18, &FONT_B, val, C_WHITE);
    }

    cv_rect(x + 5, y + h - 8, bw, 4, CZ_CHASSIS);
    if (fill > 0)
        cv_rect(x + 5, y + h - 8, fill, 4, accent);
}

/* Real-time Phase Distortion Waveform Oscilloscope (evaluates 2 alternating PD cycles!) */
static void draw_pd_scope(int32_t x, int32_t y, int32_t w, int32_t h,
                          uint8_t w1, uint8_t w2, float dcw, uint16_t wave_col,
                          const cz_meter_t *m, int show_badges)
{
    int32_t mid = y + h / 2;
    int32_t amp = h / 2 - (show_badges ? 10 : 4);
    int32_t px, py = mid;
    int32_t plot_x0 = x + 4;
    int32_t plot_w = w - 8;
    uint32_t i;

    if (amp < 6) amp = 6;

    /* Recessed bezel & dark phosphor scope screen */
    cv_rect(x, y, w, h, CZ_BORDER);
    cv_rect(x + 1, y + 1, w - 2, h - 2, CZ_SCP_BG);

    /* Reticle grid lines (center horizontal + cycle divider + quarter ticks) */
    cv_rect(plot_x0, mid, plot_w, 1, CZ_SCP_GRD);
    cv_rect(x + w / 2, y + 2, 1, h - 4, CZ_SCP_GRD);
    cv_rect(x + w / 4, y + 2, 1, h - 4, RGB(22, 40, 26));
    cv_rect(x + (w * 3) / 4, y + 2, 1, h - 4, RGB(22, 40, 26));

    /* Live Phase Distortion waveform trace (2 full cycles: ph2 in [0, 2)) */
    for (px = 0; px <= plot_w; px += 2) {
        float ph2 = (2.0f * (float)px) / (float)plot_w;
        float s = cz_eval_wave(ph2, w1, w2, dcw);
        int32_t ny = mid - (int32_t)(s * (float)amp);
        if (ny < y + 2) ny = y + 2;
        if (ny > y + h - 3) ny = y + h - 3;
        if (px > 0)
            cv_line(plot_x0 + px - 2, py, plot_x0 + px, ny, wave_col);
        py = ny;
    }

    if (show_badges) {
        char wb[20];
        wb[0] = 0;
        s_cat(wb, WAVE_STR[w1]);
        if (w2 != w1) { s_cat(wb, "+"); s_cat(wb, WAVE_STR[w2]); }
        cv_text(x + 5, y + 3, &FONT_T, wb, CZ_TEAL);

        if (edit_p.line_mode == CZ_LINE_RING)
            cv_text(x + 76, y + 3, &FONT_T, "RING", CZ_CORAL);
        else if (edit_p.line_mode == CZ_LINE_NOISE)
            cv_text(x + 76, y + 3, &FONT_T, "NOISE", CZ_YELLOW);

        /* 8 Casio voice indicator LEDs along top-right of scope */
        if (m) {
            for (i = 0; i < CZ_VOICES; i++) {
                int32_t lx = x + w - 52 + (int32_t)i * 6;
                uint16_t lc = (m->voice_lvl[i] > 16u) ? CZ_CORAL : RGB(36, 56, 40);
                cv_rect(lx, y + 4, 4, 4, lc);
            }
        }
    }
}

/* Compact 4-stage Envelope Curve Visualizer for DCW / DCA pages */
static void draw_env_viz(int32_t x, int32_t y, int32_t w, int32_t h,
                         uint8_t atk, uint8_t dec, uint8_t sus, uint8_t rel,
                         uint16_t col, const char *tag)
{
    int32_t base = y + h - 4;
    int32_t top  = y + 5;
    int32_t span = base - top;
    int32_t x0 = x + 6;
    int32_t aw = 8 + ((int32_t)atk * 44) / 100;
    int32_t dw = 10 + ((int32_t)dec * 50) / 100;
    int32_t sw = 42;
    int32_t rw = 10 + ((int32_t)rel * 50) / 100;
    int32_t x1 = x0 + aw;
    int32_t x2 = x1 + dw;
    int32_t x3 = x2 + sw;
    int32_t x4 = x3 + rw;
    int32_t sy = base - ((int32_t)sus * span) / 100;

    if (x4 > x + w - 6) x4 = x + w - 6;
    if (x3 > x4 - 8) x3 = x4 - 8;
    if (x2 > x3 - 8) x2 = x3 - 8;

    cv_rect(x, y, w, h, CZ_BORDER);
    cv_rect(x + 1, y + 1, w - 2, h - 2, CZ_SCP_BG);
    cv_rect(x + 4, base, w - 8, 1, CZ_SCP_GRD);

    cv_line(x0, base, x1, top, col);
    cv_line(x1, top,  x2, sy,  col);
    cv_line(x2, sy,   x3, sy,  col);
    cv_line(x3, sy,   x4, base, col);

    cv_rect(x1 - 1, top - 1, 3, 3, C_WHITE);
    cv_rect(x2 - 1, sy - 1,  3, 3, C_WHITE);
    cv_rect(x3 - 1, sy - 1,  3, 3, C_WHITE);

    cv_text(x + w - text_w(&FONT_T, tag) - 5, y + 3, &FONT_T, tag, col);
}

static void draw(void)
{
    cz_meter_t m;
    uint32_t i, now = plat_ms();
    char b0[16], b1[16], b2[16], b3[16];
    char tag[6];
    int lit[4];
    float scope_dcw;

    cz_dsp_get_meter(&m);
    for (i = 0; i < 4u; i++)
        lit[i] = (ui.turned_at[i] && now - ui.turned_at[i] < 450u) ? 1 : 0;

    /* Show live playing DCW when notes sound; otherwise preview preset's static+env peak */
    if (m.active_count > 0u) {
        scope_dcw = m.live_dcw;
    } else {
        scope_dcw = (float)(edit_p.dcw_base + (edit_p.dcw_env * 65u) / 100u) * 0.01f;
        if (scope_dcw > 1.0f) scope_dcw = 1.0f;
    }

    /* ===== TOP CASIO CZ FACEPLATE + ICONIC SAGE-GREEN LCD (240 x 62) ===== */
    cv_begin(240, 62, CZ_CHASSIS);

    /* Vintage 1984 Phase Distortion faceplate silkscreen */
    cv_text(6, 2, &FONT_XS, "PD-1984", CZ_SILVER);
    cv_text(58, 2, &FONT_XS, "CZ-PHASE", CZ_TEAL);
    if (cz_dsp_demo_running())
        cv_text(120, 2, &FONT_T, "DEMO", CZ_YELLOW);
    else if (comparing)
        cv_text(120, 2, &FONT_T, "CMP", CZ_CORAL);
    else if (FM1B_BLE)
        cv_text(120, 2, &FONT_T, "BLE", plat_ble_connected() ? CZ_SKY : CZ_DIM);

    /* Active page pill on top-right */
    {
        const char *pt = save_mode ? "WRITE MEM" : PG_NAME[ui.page];
        int32_t pw = text_w(&FONT_T, pt) + 8;
        uint16_t pc = save_mode ? CZ_CORAL
                    : (ui.page == PG_HOME) ? CZ_TEAL
                    : (ui.page == PG_DCO1 || ui.page == PG_DCO2) ? CZ_CORAL
                    : (ui.page == PG_DCW1 || ui.page == PG_DCW2) ? CZ_YELLOW
                    : (ui.page == PG_DCA1 || ui.page == PG_DCA2) ? CZ_SKY
                    : (ui.page == PG_FX1  || ui.page == PG_FX2)  ? CZ_PINK : CZ_SILVER;
        cv_rect(234 - pw, 1, pw, 13, pc);
        cv_text(234 - pw + 4, 2, &FONT_T, pt, C_BLACK);
    }

    /* Recessed Casio Sage-Green Dot-Matrix LCD Bezel (y=16..59) */
    cv_rect(5, 16, 230, 44, CZ_BEZEL);
    cv_rect(7, 18, 226, 40, CZ_LCD_SH);
    cv_rect(8, 19, 224, 38, CZ_LCD_BG);
    cv_rect(8, 56, 224, 1,  CZ_LCD_HI);

    /* Subtle LCD character-row divider */
    cv_rect(10, 39, 220, 1, CZ_LCD_SH);

    /* LCD Line 1: Parameter toast OR [P00] BRASS ENS 1 */
    s_slot_tag(set.slot, tag);
    if (now < ui.msg_until) {
        int32_t x = cv_text(12, 21, &FONT_B, ui.msg[0], CZ_LCD_FG);
        cv_text(x + 8, 21, &FONT_B, ui.msg[1], CZ_LCD_FG);
    } else {
        /* Bank/Slot tag inverted block on LCD */
        cv_rect(11, 21, 32, 16, CZ_LCD_FG);
        cv_text(14, 23, &FONT_XS, tag, CZ_LCD_BG);
        {
            int32_t x = cv_text(48, 21, &FONT_B, edit_p.name, CZ_LCD_FG);
            if (dirty)
                cv_text(x + 4, 21, &FONT_B, "*", CZ_LCD_FG);
        }
    }

    /* LCD Line 2: Casio-style 2-line status bar */
    if (save_mode) {
        cv_text(12, 42, &FONT_XS, "WRITE TO INTERNAL U00..U63", CZ_LCD_FG);
    } else {
        char l2[36];
        l2[0] = 0;
        s_cat(l2, "LN:");
        s_cat(l2, LINE_STR[edit_p.line_mode]);
        s_cat(l2, "  W:");
        s_cat(l2, WAVE_STR[edit_p.dco1_w1]);
        if (edit_p.dco1_w2 != edit_p.dco1_w1) {
            s_cat(l2, "+");
            s_cat(l2, WAVE_STR[edit_p.dco1_w2]);
        }
        cv_text(12, 42, &FONT_XS, l2, CZ_LCD_FG);

        /* Right-aligned Bank + FX micro badges on LCD Line 2 */
        cv_text(152, 42, &FONT_XS, (set.slot < CZ_NFACTORY) ? "PRE" : "INT", CZ_LCD_FG);
        cv_text(184, 42, &FONT_XS, edit_p.chorus ? "C" : "-", CZ_LCD_FG);
        cv_text(196, 42, &FONT_XS, edit_p.dly_mix ? "D" : "-", CZ_LCD_FG);
        cv_text(208, 42, &FONT_XS, edit_p.rev_mix ? "R" : "-", CZ_LCD_FG);
        s_int((int32_t)m.active_count, b0);
        cv_text(220, 42, &FONT_XS, b0, CZ_LCD_FG);
    }
    cv_blit(0, 0);

    /* ===== MAIN WORKSPACE (240 x 124, blitted at y=62) ===== */
    cv_begin(240, 124, CZ_CHASSIS);

    if (save_mode) {
        /* 2-step Casio WRITE TO INTERNAL USER BANK overlay */
        char utag[6];
        s_slot_tag(CZ_NFACTORY + save_slot, utag);
        cv_rect(8, 4, 224, 116, CZ_CORAL);
        cv_rect(9, 5, 222, 114, CZ_CARD);
        cv_text(18, 10, &FONT_B, "WRITE USER PATCH", CZ_CORAL);

        cv_text(18, 32, &FONT_XS, "SLOT (PRESET KNOB):", CZ_MUTED);
        cv_rect(18, 46, 52, 22, CZ_LCD_BG);
        cv_text(26, 49, &FONT_B, utag, CZ_LCD_FG);
        cv_text(78, 49, &FONT_B, user_ptr(save_slot)->name, CZ_SILVER);

        cv_text(18, 74, &FONT_XS, "NAME (K1):", CZ_MUTED);
        cv_text(92, 74, &FONT_XS, save_name_idx == 0u ? edit_p.name : USER_NAMES[save_name_idx], CZ_TEAL);

        cv_rect(18, 94, 204, 20, CZ_TEAL);
        cv_text(18 + (204 - text_w(&FONT_XS, "PRESS SAVE TO STORE")) / 2, 97, &FONT_XS, "PRESS SAVE TO STORE", C_BLACK);
    } else if (ui.page == PG_HOME) {
        /* Live Phase Distortion Oscilloscope */
        draw_pd_scope(6, 3, 228, 60, edit_p.dco1_w1, edit_p.dco1_w2, scope_dcw, CZ_SCP_WAV, &m, 1);

        /* 4 Instant Performance Knobs (DCW Env, Base, Release, Reverb) */
        s_int(edit_p.dcw_env,  b0);
        s_int(edit_p.dcw_base, b1);
        s_int(edit_p.dca_rel,  b2);
        s_int(edit_p.rev_mix,  b3);
        draw_card(6,   67, 54, 53, "1", "DCW", b0, edit_p.dcw_env,  lit[0], CZ_YELLOW);
        draw_card(64,  67, 54, 53, "2", "BAS", b1, edit_p.dcw_base, lit[1], CZ_TEAL);
        draw_card(122, 67, 54, 53, "3", "REL", b2, edit_p.dca_rel,  lit[2], CZ_SKY);
        draw_card(180, 67, 54, 53, "4", "REV", b3, edit_p.rev_mix,  lit[3], CZ_PINK);
    } else if (ui.page == PG_DCO1) {
        draw_pd_scope(6, 2, 228, 28, edit_p.dco1_w1, edit_p.dco1_w2, scope_dcw, CZ_SCP_WAV, 0, 0);
        s_signed(edit_p.dco2_detune, b3); s_cat(b3, "c");
        draw_card(6,   33, 112, 43, "K1", "LINE",    LINE_STR[edit_p.line_mode], (int32_t)edit_p.line_mode * 25, lit[0], CZ_TEAL);
        draw_card(122, 33, 112, 43, "K2", "DCO1 W1", WAVE_STR[edit_p.dco1_w1],   (int32_t)edit_p.dco1_w1 * 14,   lit[1], CZ_CORAL);
        draw_card(6,   79, 112, 43, "K3", "DCO1 W2", WAVE_STR[edit_p.dco1_w2],   (int32_t)edit_p.dco1_w2 * 14,   lit[2], CZ_CORAL);
        draw_card(122, 79, 112, 43, "K4", "DETUNE",  b3, (int32_t)edit_p.dco2_detune + 50, lit[3], CZ_YELLOW);
    } else if (ui.page == PG_DCO2) {
        draw_pd_scope(6, 2, 228, 28, edit_p.dco2_w1, edit_p.dco2_w2, scope_dcw, CZ_SCP_WAV2, 0, 0);
        s_signed(edit_p.dco2_semi, b2); s_cat(b2, " ST");
        s_int(edit_p.dco2_mix, b3);
        draw_card(6,   33, 112, 43, "K1", "DCO2 W1", WAVE_STR[edit_p.dco2_w1], (int32_t)edit_p.dco2_w1 * 14, lit[0], CZ_CORAL);
        draw_card(122, 33, 112, 43, "K2", "DCO2 W2", WAVE_STR[edit_p.dco2_w2], (int32_t)edit_p.dco2_w2 * 14, lit[1], CZ_CORAL);
        draw_card(6,   79, 112, 43, "K3", "SEMI 2",  b2, ((int32_t)edit_p.dco2_semi + 12) * 100 / 36, lit[2], CZ_TEAL);
        draw_card(122, 79, 112, 43, "K4", "L2 / MOD",b3, edit_p.dco2_mix, lit[3], CZ_YELLOW);
    } else if (ui.page == PG_DCW1) {
        draw_env_viz(6, 2, 228, 28, edit_p.dcw_atk, edit_p.dcw_dec, edit_p.dcw_sus, edit_p.dcw_rel, CZ_YELLOW, "DCW ENV");
        s_int(edit_p.dcw_base, b0);
        s_int(edit_p.dcw_env,  b1);
        s_int(edit_p.dcw_atk,  b2);
        s_int(edit_p.dcw_dec,  b3);
        draw_card(6,   33, 112, 43, "K1", "BASE",    b0, edit_p.dcw_base, lit[0], CZ_TEAL);
        draw_card(122, 33, 112, 43, "K2", "ENV DPTH",b1, edit_p.dcw_env,  lit[1], CZ_YELLOW);
        draw_card(6,   79, 112, 43, "K3", "ATTACK",  b2, edit_p.dcw_atk,  lit[2], CZ_YELLOW);
        draw_card(122, 79, 112, 43, "K4", "DECAY",   b3, edit_p.dcw_dec,  lit[3], CZ_YELLOW);
    } else if (ui.page == PG_DCW2) {
        draw_env_viz(6, 2, 228, 28, edit_p.dcw_atk, edit_p.dcw_dec, edit_p.dcw_sus, edit_p.dcw_rel, CZ_YELLOW, "DCW ENV");
        s_int(edit_p.dcw_sus, b0);
        s_int(edit_p.dcw_rel, b1);
        s_int(edit_p.dcw_vel, b2);
        s_int(edit_p.dcw_kbd, b3);
        draw_card(6,   33, 112, 43, "K1", "SUSTAIN", b0, edit_p.dcw_sus, lit[0], CZ_YELLOW);
        draw_card(122, 33, 112, 43, "K2", "RELEASE", b1, edit_p.dcw_rel, lit[1], CZ_YELLOW);
        draw_card(6,   79, 112, 43, "K3", "VEL->DCW",b2, edit_p.dcw_vel, lit[2], CZ_CORAL);
        draw_card(122, 79, 112, 43, "K4", "KEY FLW", b3, edit_p.dcw_kbd, lit[3], CZ_TEAL);
    } else if (ui.page == PG_DCA1) {
        draw_env_viz(6, 2, 228, 28, edit_p.dca_atk, edit_p.dca_dec, edit_p.dca_sus, edit_p.dca_rel, CZ_SKY, "DCA AMP");
        s_int(edit_p.dca_atk, b0);
        s_int(edit_p.dca_dec, b1);
        s_int(edit_p.dca_sus, b2);
        s_int(edit_p.dca_rel, b3);
        draw_card(6,   33, 112, 43, "K1", "ATTACK",  b0, edit_p.dca_atk, lit[0], CZ_SKY);
        draw_card(122, 33, 112, 43, "K2", "DECAY",   b1, edit_p.dca_dec, lit[1], CZ_SKY);
        draw_card(6,   79, 112, 43, "K3", "SUSTAIN", b2, edit_p.dca_sus, lit[2], CZ_SKY);
        draw_card(122, 79, 112, 43, "K4", "RELEASE", b3, edit_p.dca_rel, lit[3], CZ_SKY);
    } else if (ui.page == PG_DCA2) {
        s_int(edit_p.dca_vel, b0);
        s_signed(edit_p.pit_depth, b1); s_cat(b1, " ST");
        s_int(edit_p.pit_time, b2);
        s_int(edit_p.glide, b3);
        draw_card(6,   6, 112, 54, "K1", "VEL->DCA", b0, edit_p.dca_vel,  lit[0], CZ_SKY);
        draw_card(122, 6, 112, 54, "K2", "PIT ENV",  b1, ((int32_t)edit_p.pit_depth + 24) * 100 / 48, lit[1], CZ_CORAL);
        draw_card(6,  65, 112, 54, "K3", "PIT TIME", b2, edit_p.pit_time, lit[2], CZ_CORAL);
        draw_card(122,65, 112, 54, "K4", "GLIDE",    b3, edit_p.glide,    lit[3], CZ_TEAL);
    } else if (ui.page == PG_FX1) {
        s_int(edit_p.rev_mix,  b1);
        s_int(edit_p.rev_size, b2);
        s_int(edit_p.spread,   b3);
        draw_card(6,   6, 112, 54, "K1", "CHORUS",   CHR_STR[edit_p.chorus], (int32_t)edit_p.chorus * 33, lit[0], CZ_TEAL);
        draw_card(122, 6, 112, 54, "K2", "REV MIX",  b1, edit_p.rev_mix,  lit[1], CZ_PINK);
        draw_card(6,  65, 112, 54, "K3", "REV SIZE", b2, edit_p.rev_size, lit[2], CZ_PINK);
        draw_card(122,65, 112, 54, "K4", "SPREAD",   b3, edit_p.spread,   lit[3], CZ_SKY);
    } else if (ui.page == PG_FX2) {
        s_int(edit_p.dly_mix, b0);
        s_int(40 + ((int32_t)edit_p.dly_time * 310) / 100, b1); s_cat(b1, "ms");
        s_int(edit_p.dly_fb,  b2);
        draw_card(6,   6, 112, 54, "K1", "DLY MIX",  b0, edit_p.dly_mix,  lit[0], CZ_PINK);
        draw_card(122, 6, 112, 54, "K2", "DLY TIME", b1, edit_p.dly_time, lit[1], CZ_SKY);
        draw_card(6,  65, 112, 54, "K3", "DLY FDBK", b2, edit_p.dly_fb,   lit[2], CZ_PINK);
        draw_card(122,65, 112, 54, "K4", "VOICE",    VMODE_STR[edit_p.voice_mode], (int32_t)edit_p.voice_mode * 50, lit[3], CZ_TEAL);
    } else if (ui.page == PG_VIB) {
        s_int(edit_p.vib_rate,  b1);
        s_int(edit_p.vib_depth, b2);
        s_int(edit_p.vib_delay, b3);
        draw_card(6,   6, 112, 54, "K1", "VIB WAVE", VIB_STR[edit_p.vib_wave], (int32_t)edit_p.vib_wave * 33, lit[0], CZ_TEAL);
        draw_card(122, 6, 112, 54, "K2", "VIB RATE", b1, edit_p.vib_rate,  lit[1], CZ_YELLOW);
        draw_card(6,  65, 112, 54, "K3", "VIB DPTH", b2, edit_p.vib_depth, lit[2], CZ_CORAL);
        draw_card(122,65, 112, 54, "K4", "VIB DLY",  b3, edit_p.vib_delay, lit[3], CZ_SKY);
    } else {
        if (set.midi_ch == 0u) s_copy(b0, "OMNI", 8u); else s_int(set.midi_ch, b0);
        s_int(set.bend_range, b2); s_cat(b2, " ST");
        draw_card(6,   6, 112, 54, "K1", "MIDI CH",  b0, (int32_t)set.midi_ch * 6, lit[0], CZ_TEAL);
        draw_card(122, 6, 112, 54, "K2", "VEL CRV",  VCURVE_STR[set.vel_curve], (int32_t)set.vel_curve * 50, lit[1], CZ_YELLOW);
        draw_card(6,  65, 112, 54, "K3", "BEND RNG", b2, (int32_t)set.bend_range * 8, lit[2], CZ_SKY);
        draw_card(122,65, 112, 54, "K4", "PRESSURE", PRS_STR[set.prs_dest], (int32_t)set.prs_dest * 33, lit[3], CZ_CORAL);
    }
    cv_blit(0, 62);

    /* ===== BOTTOM CASIO TACTILE TAB BAR + KEYBOARD + TELEMETRY (240 x 54, y=186) ===== */
    cv_begin(240, 54, CZ_CHASSIS);
    cv_rect(0, 0, 240, 1, CZ_BORDER);

    /* Signature Casio CZ-101 Color-Coded Tactile Button Strip */
    {
        static const char *const TABS[5] = { "HOME", "EDIT:DCO", "SEL:DCW", "ENV:DCA", "FX:EFX" };
        static const uint16_t TCOL[5]    = { CZ_TEAL, CZ_CORAL, CZ_YELLOW, CZ_SKY, CZ_PINK };
        int active_tab = (ui.page == PG_HOME) ? 0
                       : (ui.page == PG_DCO1 || ui.page == PG_DCO2) ? 1
                       : (ui.page == PG_DCW1 || ui.page == PG_DCW2) ? 2
                       : (ui.page == PG_DCA1 || ui.page == PG_DCA2) ? 3
                       : (ui.page == PG_FX1  || ui.page == PG_FX2)  ? 4 : -1;
        for (i = 0; i < 5u; i++) {
            int32_t tx = 4 + (int32_t)i * 47;
            int on = ((int)i == active_tab);
            cv_rect(tx, 3, 44, 16, on ? TCOL[i] : CZ_CARD);
            cv_rect(tx, 3, 44, 2,  TCOL[i]); /* Casio color-top tactile key stripe */
            cv_text(tx + (44 - text_w(&FONT_T, TABS[i])) / 2, 6, &FONT_T, TABS[i], on ? C_BLACK : CZ_SILVER);
        }
    }

    /* Compact live 27-key keyboard strip */
    {
        static const uint8_t WK[16] = PLAT_WHITE_KEYS;
        static const uint8_t BK[11] = PLAT_BLACK_KEYS;
        static const uint8_t AT[11] = { 0, 1, 2, 4, 5, 7, 8, 9, 11, 12, 14 };
        for (i = 0; i < 16u; i++) {
            int on = (ui.keys >> WK[i]) & 1u;
            cv_rect(8 + (int32_t)i * 14, 27, 12, 9, on ? CZ_TEAL : CZ_CARD);
        }
        for (i = 0; i < 11u; i++) {
            int on = (ui.keys >> BK[i]) & 1u;
            cv_rect(8 + (int32_t)AT[i] * 14 + 8, 22, 10, 6, on ? CZ_CORAL : CZ_BORDER);
        }
    }

    /* Telemetry row: OCT, VOICE, CPU%, VOL% */
    cv_text(6, 40, &FONT_XS, "OCT", CZ_MUTED);
    s_signed(set.octave, b0);
    cv_text(30, 40, &FONT_XS, b0, CZ_TEAL);

    cv_text(58, 40, &FONT_XS, VMODE_STR[edit_p.voice_mode], CZ_YELLOW);

    cv_text(116, 40, &FONT_XS, "CPU", CZ_MUTED);
    s_int((int32_t)ui.cpu_pct, b1); s_cat(b1, "%");
    cv_text(140, 40, &FONT_XS, b1, ui.cpu_pct > 75u ? CZ_CORAL : CZ_TEAL);

    cv_text(178, 40, &FONT_XS, "VOL", CZ_MUTED);
    s_int((int32_t)(plat_master() * 100u / 4096u), b2); s_cat(b2, "%");
    cv_text(204, 40, &FONT_XS, b2, CZ_SILVER);
    cv_blit(0, 186);
}

void app_ui_init(void)
{
    touch_on(1);
    lcd_fill(0, 0, 240, 240, CZ_CHASSIS);
    ui.redraw = 1u;
}

void app_frame(void)
{
    static uint32_t last_pct, last_ble, last_midi, last_anim_t;
    uint32_t i, now = plat_ms(), pct = plat_master() * 100u / 4096u;
    uint32_t ble_st = (uint32_t)plat_ble_connected();

    input();
    speak();

    for (i = 0; i < 4u; i++) {
        if (ui.turned_at[i] && now - ui.turned_at[i] >= 450u) {
            ui.turned_at[i] = 0u;
            ui.redraw = 1u;
        }
    }

    if (now - last_anim_t >= 66u) {
        cz_meter_t m;
        last_anim_t = now;
        ui.anim_tick++;
        ui.cpu_pct = plat_cpu_pct();
        cz_dsp_get_meter(&m);
        if (m.active_count > 0u || cz_dsp_demo_running())
            ui.redraw = 1u;
    }

    if (midi_rx_cnt != last_midi || pct != last_pct || ble_st != last_ble
        || (ui.msg_until && now >= ui.msg_until)) {
        last_midi = midi_rx_cnt;
        last_pct = pct;
        last_ble = ble_st;
        if (now >= ui.msg_until)
            ui.msg_until = 0u;
        ui.redraw = 1u;
    }

    if (ui.redraw) {
        ui.redraw = 0u;
        draw();
    }
}

/* ----------------------------------------------------------- companion --- */
int app_file_busy(void) { return cz_dsp_demo_running(); }

void app_file_changed(uint32_t obj)
{
    if (obj == OBJ_SETTINGS || obj == OBJ_USER_A || obj == OBJ_USER_B) {
        store_load_all();
        cz_dsp_set_global(set.bend_range, set.vel_curve, set.prs_dest);
        load_slot(set.slot);
    }
}

#ifdef PLAT_HOST
int app_expect(const char *what, int *got)
{
    cz_meter_t m;
    cz_dsp_get_meter(&m);
    if (!strcmp(what, "slot"))         *got = (int)set.slot;
    else if (!strcmp(what, "page"))    *got = (int)ui.page;
    else if (!strcmp(what, "voices"))  *got = (int)m.active_count;
    else if (!strcmp(what, "line"))    *got = (int)edit_p.line_mode;
    else if (!strcmp(what, "w1"))      *got = (int)edit_p.dco1_w1;
    else if (!strcmp(what, "dcw"))     *got = (int)edit_p.dcw_env;
    else if (!strcmp(what, "dcwbase")) *got = (int)edit_p.dcw_base;
    else if (!strcmp(what, "reverb"))  *got = (int)edit_p.rev_mix;
    else if (!strcmp(what, "dirty"))   *got = (int)dirty;
    else if (!strcmp(what, "demo"))    *got = cz_dsp_demo_running();
    else if (!strcmp(what, "savemode"))*got = (int)save_mode;
    else return 0;
    return 1;
}
#endif
