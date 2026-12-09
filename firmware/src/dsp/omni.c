/* SPDX-License-Identifier: GPL-3.0-only */
/* The instrument (omni.h). One compilation unit, -O2. Waves, envelope shapes, voicing and rhythms
 * after Chordian (Jan125/pb.chordian, CC0 1.0); its rates were written for 96 kHz and are converted
 * here where they are per sample (the filters), not where they are per second (the envelopes). */
#include "omni.h"
#include "fastmath.h"
#include "om_data.h"
#include "om_drums.h"
#include "om_extra.h"

/* the rhythms: Chordian's (om_data.h) then FoMni's (om_extra.h), one list */
#define NRHY (OM_NRHYTHM + OM_NXRHYTHM + OM_NUSER)
typedef char om_nrhy_check[(NRHY == OM_NRHY_ALL) ? 1 : -1];
/* the user's: drums only (the chord and bass parts can come from another rhythm, on the Parts page) */
static const char USR_NONE[33] = "--------------------------------", USR_NOTE[33] = "RRRRRRRRRRRRRRRRRRRRRRRRRRRRRRRR";
static om_rhythm_t user_r[OM_NUSER] = {{"User 1", 32, 0, USR_NONE, USR_NONE, USR_NOTE, {0}},
                                       {"User 2", 32, 0, USR_NONE, USR_NONE, USR_NOTE, {0}}};
static inline const om_rhythm_t *RHY(int i)
{
    return i < OM_NRHYTHM ? &OM_RHYTHM[i] : i < OM_NRHYTHM + OM_NXRHYTHM ? &OM_RHYTHM_X[i - OM_NRHYTHM]
                                                                     : &user_r[i - OM_NRHYTHM - OM_NXRHYTHM];
}
om_rhythm_t *om_user(int slot) { return &user_r[slot & 1]; }

#ifdef OM_HOST
#define OM_POOL
#else
#define OM_POOL __attribute__((section(".pool")))
#endif
#define BARRIER() __asm__ volatile("" ::: "memory")
#define BLK_MAX 256

const char *const OM_TYPE_NAME[CH_NTYPES] = {"", "m", "7", "M7", "m7", "dim", "aug", "sus4", "add9"};
const char *const OM_NOTE_NAME[12] = {"C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"};
/* the three tones (semitones over the root); the third tone of a 7th is the 7th, as on the OM */
const int8_t OM_TYPE_TONES[CH_NTYPES][3] = {
    {0, 4, 7}, {0, 3, 7}, {0, 4, 10}, {0, 4, 11}, {0, 3, 10}, {0, 3, 6}, {0, 4, 8}, {0, 5, 7}, {0, 4, 2}};

static const om_param_t PARAMS[P_NPARAMS] = {
    {"Voice 1", 0, 100, 80}, {"Voice 2", 0, 100, 45}, {"Sustain", 0, 100, 50}, {"Chord", 0, 100, 60},
    {"Rhythm", 0, NRHY - 1, 0}, {"Tempo", 60, 240, 116}, {"Drums", 0, 100, 70}, {"Auto bass", 0, 1, 1},
    {"Reverb", 0, 100, 30}, {"Space", 0, 100, 55}, {"Tune", -50, 50, 0}, {"Chord rev", 0, 100, 25},
    {"Transpose", -6, 6, 0}, {"Octave", -1, 1, 0}, {"Width", 0, 100, 60}, {"MIDI out", 0, 1, 1},
    {"Cutoff", 0, 100, 100}, {"Reso", 0, 100, 0}, {"Attack", 0, 100, 0}, {"Release", 0, 100, 50},
    {"Vibrato", 0, 100, 0}, {"Harp tone", 0, OM_NHTONE - 1, 0}, {"Chord tone", 0, OM_NCTONE - 1, 0},
    {"Bass tone", 0, OM_NBTONE - 1, 0}, {"Key cutoff", 0, 100, 100}, {"Key reso", 0, 100, 0},
    {"Key attack", 0, 100, 0}, {"Key vib", 0, 100, 0},
    {"Kick", 0, OM_NDSOUND_BD - 1, 0}, {"Perc 1", 0, OM_NDSOUND_CL - 1, 0}, {"Hat", 0, OM_NDSOUND_HH - 1, 0},
    {"Perc 2", 0, OM_NDSOUND_RD - 1, 0}, {"Snare", 0, OM_NDSOUND_SD - 1, 0},
    {"Drum tune", -12, 12, 0}, {"Drum decay", 0, 100, 50},
    {"Chord part", 0, 2, 0}, {"Bass part", 0, 2, 0}, {"Chord from", 0, OM_NRHY_ALL, 0}, {"Bass from", 0, OM_NRHY_ALL, 0},
    {"Change", 0, 2, 0}, {"Swing", 0, 100, 0},
    {"Kick vol", 0, 100, 100}, {"Snare vol", 0, 100, 100}, {"Hat vol", 0, 100, 100}, {"Perc vol", 0, 100, 100},
    {"Scale", 0, 7, 0}, {"Key", 0, 12, 0}, {"Quantize", 0, 3, 0},
    {"Chord loop", 0, 2, 0}, {"Bars", 1, 8, 8}, {"Fill", 0, 3, 0},
};
static const char *const FILL_NAME[4] = {"Off", "Every 2", "Every 4", "Every 8"};
static int loopn;                                /* loops of the rhythm played since it started, for the fill */
static const char *const PROG_NAME[3] = {"Off", "Rec", "Play"};
static const char *const SCALE_NAME[8] = {"Chord", "Major", "Minor", "Maj pent", "Min pent", "Blues", "Dorian", "Mixo"};
static const char *const SKEY_NAME[13] = {"Chord", "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static const char *const QUANT_NAME[4] = {"Off", "1/16", "1/8", "1/4"};
/* the scales, as semitones above the tonic */
static const uint8_t SCALE_N[8] = {0, 7, 7, 5, 5, 6, 7, 7};
static const uint8_t SCALE_IV[8][7] = {{0}, {0, 2, 4, 5, 7, 9, 11}, {0, 2, 3, 5, 7, 8, 10}, {0, 2, 4, 7, 9},
                                       {0, 3, 5, 7, 10}, {0, 3, 5, 6, 7, 10}, {0, 2, 3, 5, 7, 9, 10}, {0, 2, 4, 5, 7, 9, 10}};
static const char *const LANE_NAME[3] = {"Pattern", "Hold", "Off"};
static const char *const CHANGE_NAME[3] = {"Now", "Beat", "Bar"};
enum { LM_PATTERN, LM_HOLD, LM_OFF };
/* the names of the drum sounds, per slot: the OM-84's own sample first */
static const char *const D_NAME[OM_NDRUM][5] = {
    {"OM-84", "808", "Punch", "Sub", 0},                       /* OM_BD: Kick */
    {"Claves", "Rim", "Cowbell", "Tom", "Block"},              /* OM_CLICK: Perc 1 */
    {"OM-84", "808", "Tight", "Shaker", 0},                    /* OM_HH: Hat */
    {"Ride", "Open", "Crash", "Tamb", 0},                      /* OM_RIDE: Perc 2 */
    {"OM-84", "808", "Snap", "Clap", "Brush"},                 /* OM_SD: Snare */
};
static const uint8_t D_PAR[OM_NDRUM] = {P_DBD, P_DCL, P_DHH, P_DRD, P_DSD};
/* the General MIDI note each sound is sent as (the OM-84's own are 36 75 42 51 38) */
static const uint8_t D_GM[OM_NDRUM][5] = {
    {36, 36, 36, 35, 0},
    {75, 37, 56, 45, 76},
    {42, 42, 42, 70, 0},
    {51, 46, 49, 54, 0},
    {38, 38, 40, 39, 38},
};
static const char *const HTONE_NAME[OM_NHTONE] = {"Harp", "E-Piano", "Organ", "Nylon", "Steel", "Clav", "Vibes", "Sine"};
static const char *const CTONE_NAME[OM_NCTONE] = {"Organ", "E-Piano", "Drawbar", "Nylon", "Steel", "Clav", "Vibes", "Pad"};
static const char *const BTONE_NAME[OM_NBTONE] = {"Bass", "Sine", "Tri", "Saw", "Square"};
static const int8_t BTONE_WB[OM_NBTONE] = {-1, WB_SINE, WB_TRI, WB_SAW, WB_SQUARE};

const om_rhythm_t *om_rhythm(int i) { return RHY((unsigned)i < NRHY ? i : 0); }

const om_param_t *om_param_info(int i) { return (i >= 0 && i < P_NPARAMS) ? &PARAMS[i] : &PARAMS[0]; }

static void itoa_s(int v, char *b)
{
    char t[8];
    int n = 0, neg = v < 0;
    if (neg)
        v = -v;
    do {
        t[n++] = (char)('0' + v % 10);
        v /= 10;
    } while (v && n < 6);
    if (neg)
        *b++ = '-';
    while (n)
        *b++ = t[--n];
    *b = 0;
}

void om_param_text(int i, int v, char *b)
{
    static const char *const ONOFF[2] = {"Off", "On"};
    const char *s = 0;
    if (i == P_RHYTHM)
        s = RHY(v < 0 ? 0 : v % NRHY)->name;
    else if (i == P_HTONE)
        s = HTONE_NAME[v < 0 ? 0 : v % OM_NHTONE];
    else if (i == P_CTONE)
        s = CTONE_NAME[v < 0 ? 0 : v % OM_NCTONE];
    else if (i == P_BTONE)
        s = BTONE_NAME[v < 0 ? 0 : v % OM_NBTONE];
    else if ((i == P_CUTOFF || i == P_KCUT) && v >= 100)
        s = "Open";
    else if (i == P_CMODE || i == P_BMODE)
        s = LANE_NAME[v < 0 ? 0 : v % 3];
    else if (i == P_CHANGE)
        s = CHANGE_NAME[v < 0 ? 0 : v % 3];
    else if (i == P_SCALE)
        s = SCALE_NAME[v < 0 ? 0 : v % 8];
    else if (i == P_SKEY)
        s = SKEY_NAME[v < 0 ? 0 : v % 13];
    else if (i == P_QUANT)
        s = QUANT_NAME[v < 0 ? 0 : v % 4];
    else if (i == P_PROG)
        s = PROG_NAME[v < 0 ? 0 : v % 3];
    else if (i == P_FILL)
        s = FILL_NAME[v < 0 ? 0 : v % 4];
    else if (i == P_CFROM || i == P_BFROM)
        s = v <= 0 ? "Same" : RHY((v - 1) % NRHY)->name;
    else if (i >= P_DBD && i <= P_DSD)
        s = D_NAME[i - P_DBD][v < 0 ? 0 : v % (i == P_DBD || i == P_DHH || i == P_DRD ? 4 : 5)];
    else if (i == P_ABC || i == P_MIDI)
        s = ONOFF[v ? 1 : 0];
    if (s) {
        int k = 0;
        while (s[k] && k < 9) {
            b[k] = s[k];
            k++;
        }
        b[k] = 0;
        return;
    }
    if ((i == P_TRANSPOSE || i == P_OCTAVE || i == P_TUNE) && v > 0) {
        *b++ = '+';
    }
    itoa_s(v, b);
}

/* ------------------------------------------------------------- voicing --- */
static int fold(int pc, int lo) { return lo + (((pc - lo) % 12) + 12) % 12; }

void om_voicing(int root, int type, int transpose, int octave, uint8_t harp[OM_NSTR], uint8_t chord[OM_NCHORD],
                uint8_t *bass)
{
    const int8_t *t = OM_TYPE_TONES[(unsigned)type < CH_NTYPES ? type : 0];
    int r = root + transpose, k, i;
    for (k = 0; k < 5; k++)                       /* windows F#2..F3, F#3..F4, ...: root, 2nd, 3rd tone */
        for (i = 0; i < 3; i++)
            harp[3 * k + i] = (uint8_t)fold(r + t[i], 42 + 12 * k + 12 * octave);
    harp[15] = (uint8_t)fold(r, 42 + 60 + 12 * octave);
    for (i = 0; i < 3; i++)
        chord[i] = (uint8_t)fold(r + t[i], 54);  /* F#3..F4, the OM's chord register */
    *bass = (uint8_t)fold(r, 36);                 /* C2..B2 */
}

/* ------------------------------------------------------------ commands --- */
enum { C_SET, C_CHORD, C_GATE, C_STRUM, C_PLAY, C_PANIC, C_CLOCK, C_STRINGS, C_DRUM };
#define QN 64u
static uint32_t q[QN];
static volatile uint32_t q_w, q_r;
static void post(uint32_t c, int a, int b)
{
    uint32_t w = q_w;
    if (w - q_r >= QN)
        return;                                   /* full: dropped (never, at the UI's rate) */
    q[w % QN] = c << 24 | ((uint32_t)a & 0xFFu) << 16 | ((uint32_t)b & 0xFFFFu);
    BARRIER();
    q_w = w + 1;
}
void om_set(int p, int v) { post(C_SET, p, v); }
void om_chord(int root, int type) { post(C_CHORD, root, type); }
void om_gate(int on) { post(C_GATE, on, 0); }
void om_strum(int s) { post(C_STRUM, s, 0); }
void om_drum(int slot) { post(C_DRUM, slot, 0); }
void om_play(int on) { post(C_PLAY, on, 0); }
void om_panic(void) { post(C_PANIC, 0, 0); }
void om_clock(int msg) { post(C_CLOCK, msg, 0); }
void om_strings(int on) { post(C_STRINGS, on, 0); }

/* -------------------------------------------------------------- state --- */
volatile float om_str_level[OM_NSTR];
volatile uint8_t om_str_note[OM_NSTR];        /* the note a pluck plays now */
volatile float om_chord_level, om_bass_level;
volatile uint8_t om_playing, om_step, om_steps = 32;
volatile uint8_t om_drum_hit;
volatile uint8_t om_ext;

static int16_t par[P_NPARAMS];
static float tunefac = 1.0f, v1, v2, cvol, rvol, rsend, csend, sus_rate;
static float pan_l[OM_NSTR], pan_r[OM_NSTR];
static int root, type;
static uint8_t harp_n[OM_NSTR], chord_n[OM_NCHORD], bass_n;
static uint8_t follow;                            /* om_strings(): strings still ringing follow a chord change */
static int gate;

/* FoMni's additions. At their defaults (open filter, no attack, no vibrato, the OM's own waves, Release 50)
 * the sound is the OM-84's, sample for sample. */
static const float *w_bas;                       /* the bass's wave (0: its own) */
static float g_bas = 1.0f;                        /* a new wave's gain: as loud as the OM's */
static uint8_t kt_type, ct_type;                  /* the keys' and the chord's instrument (IN_*; 0: the OM's own) */
static float att_rate = 0.05f, att_key = 0.05f, att_str = 0.05f;   /* how fast a chord's / the keys' / a string's level
                                                                    * rises (per sample): Attack, Key attack, the slower */
static float rel_c = (1.0f / OM_SR) / 0.18f, rel_b = (1.0f / OM_SR) / 0.333f;   /* chord and bass release */
static float vib_depth, vib_kdepth, vib_ph;       /* vibrato: depth (fraction of pitch; the keys' own on top), phase (turns) */
#define VIB_HZ 5.5f
static float vibf[BLK_MAX / 16 + 2];              /* the pitch factor every 16 samples of this block (chord, bass) */
static float vibk[BLK_MAX / 16 + 2];              /* the same for the keys' strings (their own vibrato added) */
/* a low-pass (TPT state-variable filter, stable up to the top of the range). Two: the master (harp + chord + bass)
 * and the keys' (the harp strings alone); each filters left, right and the reverb send. Off while its Cutoff is open. */
typedef struct {
    int on;
    float a1, a2, a3;
    float s[3][2];
} lpf_t;
static lpf_t flt_all, flt_key;
static void filter_set(lpf_t *f, int cutoff, int reso);

static float sin3[360];                       /* Chordian's shimmer shape: |sin|^0.6 */
static float shim_ph, shim_rate;
/* the shimmer's rate follows the chord's root (Chordian, Hz, C..B) */
static const float SHIM_HZ[12] = {3.761f, 2.910f, 4.275f, 4.565f, 5.050f, 6.333f, 2.843f, 3.125f, 3.162f, 3.419f,
                                  3.667f, 3.953f};

static float note_inc(int n)                   /* wave positions (100 per cycle) per sample */
{
    return 440.0f * tunefac * fm_exp2f((float)(n - 69) * (1.0f / 12.0f)) * (100.0f / OM_SR);
}

static inline float wave(const float *w, float pos)
{
    int i = (int)pos;
    float f = pos - (float)i, a = w[i], b = w[i + 1 < 100 ? i + 1 : 0];
    return a + (b - a) * f;
}
static inline float adv(float pos, float inc)
{
    pos += inc;
    while (pos >= 100.0f)
        pos -= 100.0f;
    return pos;
}

/* ---- instruments. The keys (harp strings) and the chord can be played as other instruments than the OM-84's. Each is
 * a small model whose tone changes as the note rings, the way the real one's does:
 *   E-Piano  two-operator FM (a Rhodes): a bark that fades, and a short bell-like tine on the attack
 *   Organ    drawbar harmonics, two slightly detuned, a decaying percussive harmonic and a key click
 *   Nylon, Steel, Clav   a plucked string: the spectrum is played from bright to dull as the note rings, with a pick
 *            click and (guitars) the body's thump; Steel is doubled and detuned, Clav a narrow pulse, quick to dull
 *   Vibes    FM with an inharmonic ratio, the bell's strike fading to a pure tone
 *   Sine, Pad   a pure tone; three detuned voices
 * They use the tables in om_extra.h and a few floats a voice: no delay lines. */
enum { IN_NONE, IN_EPIANO, IN_ORGAN, IN_NYLON, IN_STEEL, IN_CLAV, IN_VIBES, IN_SINE, IN_PAD, IN_N };
static const uint8_t HT_TYPE[8] = {IN_NONE, IN_EPIANO, IN_ORGAN, IN_NYLON, IN_STEEL, IN_CLAV, IN_VIBES, IN_SINE};
static const uint8_t CT_TYPE[8] = {IN_NONE, IN_EPIANO, IN_ORGAN, IN_NYLON, IN_STEEL, IN_CLAV, IN_VIBES, IN_PAD};
static const uint8_t TS_NYLON[4] = {WB_BR1, WB_BR2, WB_BR3, WB_BR4};
static const uint8_t TS_STEEL[4] = {WB_BR0, WB_BR1, WB_BR2, WB_BR3};
static const uint8_t TS_CLAV[4] = {WB_PLS0, WB_BR1, WB_BR3, WB_BR4};
/* levels, so an instrument is as loud as the harp (IGS) or the organ (IGC) it replaces */
static const float IGS[IN_N] = {0, 0.62f, 0.27f, 0.40f, 0.46f, 0.40f, 0.54f, 0.54f, 1.00f};
static const float IGC[IN_N] = {0, 0.62f, 0.45f, 0.46f, 0.55f, 0.70f, 0.55f, 1.00f, 0.49f};

typedef struct {
    float ph2, ph3, bph;           /* further phases (100 to a cycle): detuned copies, the body */
    float ix, iy, br, amp, ck, ba; /* FM index A and B, brightness (1 bright .. 0 dull), natural level, click, body */
    float ixd, iyd, brd, ampd, ampf, ckd, bad;   /* what each is multiplied by every sample; the level's floor */
    float bri;                     /* how bright this note starts: higher notes less */
} inst_t;
static uint32_t irng = 0x1F123BB5u;
#define K_FM 15.91549f                         /* an FM index in radians -> table positions (100 / 2 pi) */

static inline float expd(float tau) { return fm_expf(-1.0f / (tau * OM_SR)); }
/* v * d, but 0 once it is inaudible: a value left to decay would end up denormal, which is slow */
static inline float dk(float v, float d)
{
    v *= d;
    return v < 1e-5f ? 0.0f : v;
}
static inline float inoise(void)
{
    irng ^= irng << 13;
    irng ^= irng >> 17;
    irng ^= irng << 5;
    return (float)(int32_t)irng * (1.0f / 2147483648.0f);
}
static inline float wrap100(float p)
{
    float r = p - 100.0f * fm_floorf(p * 0.01f);
    return r >= 100.0f ? r - 100.0f : r;
}
static inline float sin100(float p) { return wave(OM_WB[WB_SINE], p) * 0.70711f; }   /* unit amplitude */

/* a note starts: its decays (a chord's last, then settle to a floor; a string's end with its envelope) */
static void inst_start(inst_t *s, int type, int note, int chord, int fresh)
{
    const float f = 440.0f * tunefac * fm_exp2f((float)(note - 69) * (1.0f / 12.0f));
    const float kf = fm_clampf(fm_powf(220.0f / f, 0.45f), 0.5f, 1.7f);       /* higher notes die faster */
    s->ix = s->iy = s->amp = s->ck = s->ba = 1.0f;
    s->bri = fm_clampf(((96.0f - (float)note) * (1.0f / 48.0f)), 0.35f, 1.0f);
    s->br = s->bri;
    if (fresh)
        s->ph2 = s->ph3 = s->bph = 0.0f;
    s->ixd = s->iyd = s->brd = s->bad = s->ckd = s->ampd = 1.0f;
    s->ampf = 0.0f;
    switch (type) {
    case IN_EPIANO:
        s->ixd = expd(0.40f * kf);
        s->iyd = expd(0.05f);
        if (chord) { s->ampd = expd(1.5f); s->ampf = 0.45f; }
        break;
    case IN_ORGAN:
        s->ckd = expd(0.004f);
        s->ixd = expd(0.30f);
        break;
    case IN_NYLON:
        s->brd = expd(0.34f * kf);
        s->ckd = expd(0.003f);
        s->bad = expd(0.06f);
        if (chord) { s->ampd = expd(1.0f); s->ampf = 0.10f; }
        break;
    case IN_STEEL:
        s->brd = expd(0.55f * kf);
        s->ckd = expd(0.0025f);
        s->bad = expd(0.05f);
        if (chord) { s->ampd = expd(1.2f); s->ampf = 0.12f; }
        break;
    case IN_CLAV:
        s->brd = expd(0.12f * kf);
        s->ckd = expd(0.002f);
        if (chord) { s->ampd = expd(0.45f); s->ampf = 0.06f; }
        break;
    case IN_VIBES:
        s->ixd = expd(0.35f * kf);
        if (chord) { s->ampd = expd(1.6f); s->ampf = 0.25f; }
        break;
    default:
        break;
    }
}

/* one sample of an instrument at wave position pos (inc: its step, for the detuned copies) */
static float inst_sample(int type, inst_t *s, float pos, float inc)
{
    float o = 0.0f;
    switch (type) {
    case IN_EPIANO: {
        const float ia = (0.12f + 1.7f * s->ix) * (0.45f + 0.55f * s->bri), ib = 1.3f * s->iy;
        o = sin100(wrap100(pos + ia * K_FM * sin100(pos)));
        if (ib > 0.004f)
            o += 0.3f * s->iy * sin100(wrap100(pos + ib * K_FM * sin100(wrap100(pos * 14.0f))));
        s->ix = dk(s->ix, s->ixd);
        s->iy = dk(s->iy, s->iyd);
        break;
    }
    case IN_ORGAN:
        s->ph2 = adv(s->ph2, inc * 1.0035f);
        o = 0.5f * (wave(OM_WB[WB_PIPE], pos) + wave(OM_WB[WB_PIPE], s->ph2));
        o += 0.3f * s->ix * sin100(wrap100(pos * 3.0f));       /* the percussive harmonic */
        if (s->ck > 0.0f) {
            o += 0.22f * s->ck * inoise();                     /* the key click */
            s->ck = dk(s->ck, s->ckd);
        }
        s->ix = dk(s->ix, s->ixd);
        break;
    case IN_NYLON: case IN_STEEL: case IN_CLAV: {
        const uint8_t *ts = type == IN_STEEL ? TS_STEEL : type == IN_CLAV ? TS_CLAV : TS_NYLON;
        float u = (1.0f - s->br) * 3.0f, fr;
        int i;
        if (u < 0.0f)
            u = 0.0f;
        i = (int)u;
        if (i > 2) {
            i = 2;
            fr = 1.0f;
        } else {
            fr = u - (float)i;
        }
        o = wave(OM_WB[ts[i]], pos) * (1.0f - fr) + wave(OM_WB[ts[i + 1]], pos) * fr;
        if (type == IN_STEEL) {                                /* a doubled, detuned string */
            s->ph2 = adv(s->ph2, inc * 1.0035f);
            o = 0.8f * o + 0.2f * wave(OM_WB[ts[i]], s->ph2);
        }
        s->br = dk(s->br, s->brd);
        if (s->ck > 0.0f) {                                    /* the pick's click */
            o += s->ck * inoise() * (type == IN_CLAV ? 0.5f : 0.35f);
            s->ck = dk(s->ck, s->ckd);
        }
        if (type != IN_CLAV && s->ba > 0.0f) {                 /* the guitar's body: a thump near 105 Hz */
            s->bph += 0.2381f;
            if (s->bph >= 100.0f)
                s->bph -= 100.0f;
            o += (type == IN_STEEL ? 0.2f : 0.28f) * s->ba * sin100(s->bph);
            s->ba = dk(s->ba, s->bad);
        }
        break;
    }
    case IN_VIBES:
        o = sin100(wrap100(pos + (0.10f + 1.5f * s->ix) * K_FM * sin100(wrap100(pos * 3.5f))));
        o += 0.1f * sin100(wrap100(pos * 4.0f));
        s->ix = dk(s->ix, s->ixd);
        break;
    case IN_SINE:
        o = sin100(pos) + 0.1f * sin100(wrap100(pos * 2.0f));
        break;
    case IN_PAD:
        s->ph2 = adv(s->ph2, inc * 1.004f);
        s->ph3 = adv(s->ph3, inc * 0.996f);
        o = (wave(OM_WB[WB_BR1], pos) + wave(OM_WB[WB_BR1], s->ph2) + wave(OM_WB[WB_BR1], s->ph3)) * 0.4f;
        break;
    default:
        break;
    }
    if (s->ampd < 1.0f && s->amp > s->ampf) {                  /* a held chord's natural decay */
        s->amp *= s->ampd;
        if (s->amp < s->ampf)
            s->amp = s->ampf;
    }
    return o * s->amp;
}

/* ---- harp strings */
typedef struct {
    float pos, inc, v, g, y1, y2, k, c, m, modamt;
    inst_t in;
    uint16_t shim_off;
    uint8_t on, note;
} str_t;
static str_t str[OM_NSTR];

static void midi(uint32_t st, uint32_t d1, uint32_t d2)
{
    if (par[P_MIDI])
        om_midi_out(st, d1, d2);
}

/* a string's note: its pitch and its filter (Chordian's per-note brightness, darker as the note decays) */
static void str_note(str_t *v, int n)
{
    float u = fm_exp2f((float)(n - 69) * (1.0f / 12.0f)) * tunefac,
          base = fm_maxf(((18.0f - u) / 18.0f) * 0.31f + 0.34f, 0.05f);
    v->note = (uint8_t)n;
    v->inc = note_inc(n);
    v->k = fm_powf(base, 2.85f);
}

static void strum(int s)
{
    str_t *v = &str[s];
    int n = harp_n[s], was_on = v->on;
    if (v->on && v->note != n)
        midi(0x80, v->note, 0);
    if (v->on)
        midi(0x80, n, 0);
    midi(0x90, (uint32_t)n, 100);
    if (!v->on) {
        v->y1 = v->y2 = 0.0f;
        v->g = 0.0f;
    }
    v->on = 1;
    str_note(v, n);
    v->v = 1.0f;
    if (kt_type)
        inst_start(&v->in, kt_type, n, 0, !was_on);
    {   /* the shimmer: less on the higher strings; each string its own phase (Chordian's offsets) */
        int i = s * 12 / 15;
        v->modamt = 1.0f - (float)i / 17.0f;
        v->shim_off = (uint16_t)(((i & 1) ? 27 * i : 14 * i) % 360);
    }
}

/* ---- chord and bass */
enum { E_OFF, E_DEC, E_SUS, E_REL, E_BDEC, E_CUT };
typedef struct {
    float pos, inc, v, g;
    inst_t in;
    uint8_t st, note;
} cv_t;
static cv_t chv[OM_NCHORD], bsv;
static uint8_t bass_kind;                      /* 0 root, 1 fifth, 2 third */

static int bass_note(void)
{
    const int8_t *t = OM_TYPE_TONES[type];
    return bass_n + (bass_kind == 1 ? 7 : bass_kind == 2 ? t[1] : 0);
}

static void chord_cmd(char c)
{
    int i;
    if (c == 'T' || c == 'O') {
        for (i = 0; i < OM_NCHORD; i++) {
            const int fresh = chv[i].st == E_OFF;
            if (chv[i].st != E_OFF)
                midi(0x81, chv[i].note, 0);
            chv[i].note = chord_n[i];
            chv[i].inc = note_inc(chord_n[i]);
            if (ct_type)
                inst_start(&chv[i].in, ct_type, chord_n[i], 1, fresh);
            chv[i].v = 1.0f;
            chv[i].st = c == 'T' ? E_DEC : E_REL;
            midi(0x91, chord_n[i], 90);
        }
    } else if (c == 'R' || c == 'N') {
        for (i = 0; i < OM_NCHORD; i++)
            if (chv[i].st != E_OFF)
                chv[i].st = c == 'R' ? E_REL : E_CUT;
    }
}

static void bass_cmd(char c, char which)
{
    if (c == 'T' || c == 'O') {
        bass_kind = which == '5' ? 1 : which == '3' ? 2 : 0;
        if (bsv.st != E_OFF)
            midi(0x82, bsv.note, 0);
        bsv.note = (uint8_t)bass_note();
        bsv.inc = note_inc(bsv.note);
        bsv.v = 1.0f;
        bsv.st = c == 'T' ? E_SUS : E_BDEC;
        midi(0x92, bsv.note, 100);
    } else if ((c == 'R' || c == 'N') && bsv.st != E_OFF) {
        bsv.st = c == 'R' ? E_REL : E_CUT;
    }
}

/* the chord changed: what sounds moves to it (the OM's chord and bass follow the buttons). The strings still
 * ringing keep their notes, or with Follow (om_strings) each goes on, legato, at the new chord's note for its
 * place on the plate */
static void retune(void)
{
    int i;
    om_voicing(root, type, par[P_TRANSPOSE], par[P_OCTAVE], harp_n, chord_n, &bass_n);
    if (par[P_SCALE]) {                          /* the plate plays the scale, upward from the tonic nearest the chord's lowest */
        const int n = SCALE_N[par[P_SCALE]], tonic = par[P_SKEY] ? par[P_SKEY] - 1 : root;
        const int pc = ((tonic + par[P_TRANSPOSE]) % 12 + 12) % 12;
        const int base = pc + 12 * ((harp_n[0] - pc + 6) / 12);
        for (i = 0; i < OM_NSTR; i++) {
            const int note = base + 12 * (i / n) + SCALE_IV[par[P_SCALE]][i % n];
            harp_n[i] = (uint8_t)(note > 127 ? 127 : note);
        }
    }
    for (i = 0; i < OM_NSTR; i++) {
        str_t *v = &str[i];
        om_str_note[i] = harp_n[i];
        if (follow && v->on && v->v > 0.0f && v->note != harp_n[i]) {   /* (a string in its last fade just ends) */
            int vel = (int)(v->v * 100.0f);
            midi(0x80, v->note, 0);
            str_note(v, harp_n[i]);
            midi(0x90, harp_n[i], (uint32_t)(vel < 1 ? 1 : vel));
        }
    }
    for (i = 0; i < OM_NCHORD; i++)
        if (chv[i].st != E_OFF && chv[i].note != chord_n[i]) {
            midi(0x81, chv[i].note, 0);
            chv[i].note = chord_n[i];
            chv[i].inc = note_inc(chord_n[i]);
            midi(0x91, chord_n[i], 90);
        }
    if (bsv.st != E_OFF && bsv.note != bass_note()) {
        midi(0x82, bsv.note, 0);
        bsv.note = (uint8_t)bass_note();
        bsv.inc = note_inc(bsv.note);
        midi(0x92, bsv.note, 100);
    }
    shim_rate = SHIM_HZ[((root + par[P_TRANSPOSE]) % 12 + 12) % 12] * 360.0f / OM_SR;
}

/* ---- the drums: each of the five OM-84 slots plays its sample or, chosen per slot, a sound synthesised here. A
 * synthesised sound is made of up to three parts: a tone (a sine swept from one pitch to another), noise (high-passed,
 * in one burst or several for a clap) and a metallic part (six or two square waves, as in an analogue hi-hat or
 * cowbell); each decays exponentially. Drum tune and Drum decay act on all of them. */
typedef struct {
    float f0, f1, tp, ta, tl;      /* tone: Hz at the start and at the end, the sweep's time (s), decay (s), level */
    float nl, tn, nc;              /* noise: level, decay (s), high-pass coefficient (0 none; bigger: higher) */
    float gap;                     /* seconds between bursts, for nb > 1 (a clap) */
    float ml, tm, mc;              /* metal: level, decay (s), high-pass coefficient */
    uint8_t nb, mm;                /* noise bursts; metal squares (0, 2 or 6) */
    float gain;                    /* to match the OM-84's levels */
    float lp;                      /* noise low-pass coefficient (0: none; two poles), so a snare's hiss is a band */
} sdrum_t;
/* clang-format off */
static const sdrum_t SD_BD[3] = {
    /* 808   */ {180, 48, .030f, .20f, 1.00f,  .12f, .004f, .35f, 0,   0, 0, 0,    1, 0, 0.79f, 0},
    /* Punch */ {230, 62, .012f, .09f, 1.00f,  .35f, .006f, .30f, 0,   0, 0, 0,    1, 0, 0.84f, 0},
    /* Sub   */ { 95, 40, .045f, .24f, 1.00f,  0,    0,     0,    0,   0, 0, 0,    1, 0, 0.79f, 0},
};
static const sdrum_t SD_CL[4] = {
    /* Rim     */ {1000, 520, .004f, .012f, .70f,  .60f, .008f, .55f, 0,   0,    0,    0,    1, 0, 0.88f, 0},
    /* Cowbell */ {0, 0, 0, 0, 0,                  0, 0, 0,           0,   1.0f, .13f, .12f, 1, 2, 0.48f, 0},
    /* Tom     */ {210, 105, .060f, .16f, 1.00f,   .08f, .010f, .30f, 0,   0,    0,    0,    1, 0, 0.42f, 0},
    /* Block   */ {1050, 900, .015f, .035f, .90f,  0, 0, 0,           0,   0,    0,    0,    1, 0, 0.63f, 0},
};
static const sdrum_t SD_HH[3] = {
    /* 808    */ {0, 0, 0, 0, 0,   0, 0, 0,                    0,     .75f, .05f, .60f, 1, 6, 2.07f, 0},
    /* Tight  */ {0, 0, 0, 0, 0,   .80f, .028f, .72f,         0,     0, 0, 0,          1, 0, 0.80f, 0},
    /* Shaker */ {0, 0, 0, 0, 0,   .70f, .055f, .50f,         .014f, 0, 0, 0,          2, 0, 0.48f, 0},
};
static const sdrum_t SD_RD[3] = {
    /* Open  */ {0, 0, 0, 0, 0,   .25f, .10f, .65f,           0,     .60f, .12f, .60f, 1, 6, 1.26f, 0},
    /* Crash */ {0, 0, 0, 0, 0,   .80f, .34f, .45f,           0,     .35f, .30f, .55f, 1, 6, 0.31f, 0},
    /* Tamb  */ {0, 0, 0, 0, 0,   .80f, .09f, .62f,           .007f, 0, 0, 0,          3, 0, 0.50f, 0},
};
static const sdrum_t SD_SD[4] = {
    /* 808   */ {330, 185, .012f, .075f, .55f,  .85f, .10f, .30f,  0,     0, 0, 0,     1, 0, 0.71f, 0.38f},
    /* Snap  */ {260, 190, .008f, .045f, .50f,  1.00f, .055f, .50f, 0,    0, 0, 0,     1, 0, 0.88f, 0.48f},
    /* Clap  */ {0, 0, 0, 0, 0,                  2.00f, .09f, .22f, .0105f, 0, 0, 0,    4, 0, 1.16f, 0.30f},
    /* Brush */ {0, 0, 0, 0, 0,                  3.00f, .10f, .40f,  0,     0, 0, 0,     1, 0, 1.70f, 0.25f},
};
/* clang-format on */
static const sdrum_t *const SD_TAB[OM_NDRUM] = {SD_BD, SD_CL, SD_HH, SD_RD, SD_SD};
static const float METAL_HZ[6] = {205.3f, 304.4f, 369.6f, 522.7f, 540.0f, 800.0f};   /* the 808's six; the cowbell's two */

typedef struct {
    const sdrum_t *d;
    float ph, p, at, an, am, nlp, nlq, nlq2, mlp, pdec, tdec, ndec, mdec, f0, f1;
    float mph[6], minc[6];
    uint32_t t, next, gapn;
    uint8_t nleft, fast;
} sv_t;
typedef struct {
    uint32_t pos;                  /* the sample's position (whole samples) */
    float fpos, env;               /* ... and as tuned / decayed (Drum tune, Drum decay) */
    uint8_t on, syn;               /* sounding; the voice is a synthesised one */
    sv_t sv;
} drum_t;
static drum_t drum[OM_NDRUM];
static float dtune = 1.0f, ddscale = 1.0f, sdec = 1.0f;   /* Drum tune (a ratio), Drum decay (a scale), and the samples' */
static uint32_t drng = 0x2545F491u;

static void drum_hit(int i)
{
    drum_t *d = &drum[i];
    int c = par[D_PAR[i]];
    d->on = 1;
    d->pos = 0;
    d->fpos = 0.0f;
    d->env = 1.0f;
    d->syn = c > 0;
    if (c > 0) {
        sv_t *v = &d->sv;
        const sdrum_t *s = &SD_TAB[i][c - 1];
        uint32_t k;
        const float sr = OM_SR, tl = s->tl, ds = ddscale;
        v->d = s;
        v->ph = 0.0f;
        v->p = 1.0f;
        v->at = tl > 0.0f ? 1.0f : 0.0f;
        v->an = 0.0f;
        v->am = s->ml > 0.0f ? 1.0f : 0.0f;
        v->nlp = v->nlq = v->nlq2 = v->mlp = 0.0f;
        v->pdec = s->tp > 0.0f ? fm_expf(-1.0f / (s->tp * sr)) : 0.0f;
        v->tdec = s->ta > 0.0f ? fm_expf(-1.0f / (s->ta * ds * sr)) : 0.0f;
        v->ndec = s->tn > 0.0f ? fm_expf(-1.0f / (s->tn * ds * sr)) : 0.0f;
        v->mdec = s->tm > 0.0f ? fm_expf(-1.0f / (s->tm * ds * sr)) : 0.0f;
        v->f0 = s->f0 * dtune;
        v->f1 = s->f1 * dtune;
        for (k = 0; k < 6u; k++) {                   /* (the cowbell uses the table's last two; the others are unused) */
            const uint32_t at = (s->mm == 2 ? 4u : 0u) + k;
            v->minc[k] = at < 6u ? METAL_HZ[at] * dtune / sr : 0.0f;
            v->mph[k] = (float)k * 0.1618f;
        }
        v->t = 0;
        v->next = 0;
        v->gapn = (uint32_t)(s->gap * sr);
        v->nleft = s->nl > 0.0f ? s->nb : 0;
        v->fast = 0;
    }
}

/* ---- rhythm */
static int rh, rh_next, step, pulse;            /* pulse: MIDI clock, 0..5 within a step */
static float swing_mul[2] = {1.0f, 1.0f};        /* how long an even and an odd step last, as a share of a step */
static int pend, pend_root, pend_type;           /* a chord change waiting for the beat or the bar */
static int qn;                                   /* quantised strums waiting (see strum_q) */
static float dgain[OM_NDRUM] = {1.0f, 1.0f, 1.0f, 1.0f, 1.0f};   /* each drum's level: Kick vol .. Perc vol */

static void lanes_resync(void);
static void prog_tick(void);
static void prog_mode(int v);
static int gate_phys, prog_gate;                 /* a chord key held; the chord loop playing (either sounds the chord) */
/* what a lane (0 the chord, 1 the bass) does now. Auto bass off: both are held by hand, as the OM does */
static int lane_mode(int lane) { return par[P_ABC] ? par[lane ? P_BMODE : P_CMODE] : LM_HOLD; }
/* the rhythm a lane takes its part from */
static const om_rhythm_t *lane_src(int lane)
{
    const int from = par[lane ? P_BFROM : P_CFROM];
    return from > 0 ? RHY((from - 1) % NRHY) : RHY(rh);
}
/* a chord change takes effect: the strings, the chord and the bass move to it */
static void chord_apply(int r, int t)
{
    root = r % 12;
    type = t < CH_NTYPES ? t : 0;
    retune();
}
static float pulse_left, step_len;
static uint32_t ext_age;                         /* render calls since the last clock tick */

static void tempo_set(void) { step_len = OM_SR * 60.0f / ((float)par[P_TEMPO] * 4.0f); }

static void do_step(void)
{
    const om_rhythm_t *r = RHY(rh);
    uint8_t d = r->drum[step];
    int i;
    if (par[P_FILL] && step >= r->len - 4 && (loopn + 1) % (2 << (par[P_FILL] - 1)) == 0)
        d |= 16u;                                /* the fill: the last beat of every 2nd, 4th or 8th loop, a snare roll */
    if ((step & 3) == 0)
        prog_tick();
    if (pend && (par[P_CHANGE] == 0 || (par[P_CHANGE] == 2 ? step == 0 : (step & 3) == 0))) {   /* a chord waited */
        pend = 0;
        chord_apply(pend_root, pend_type);
    }
    for (i = 0; i < OM_NDRUM; i++)
        if (d >> i & 1u) {
            uint8_t gm = D_GM[i][par[D_PAR[i]]];
            drum_hit(i);
            midi(0x99, gm, 100);
            midi(0x89, gm, 0);
        }
    om_drum_hit |= d;
    if (gate) {                                  /* the parts: each from its own rhythm, cut or repeated to fit */
        if (lane_mode(1) == LM_PATTERN) {
            const om_rhythm_t *b = lane_src(1);
            const int k = step % b->len;
            if (b->bass[k] != '-')
                bass_cmd(b->bass[k], b->note[k]);
        }
        if (lane_mode(0) == LM_PATTERN) {
            const om_rhythm_t *c = lane_src(0);
            const int k = step % c->len;
            if (c->chord[k] != '-')
                chord_cmd(c->chord[k]);
        }
    }
    om_step = (uint8_t)step;
    if (++step >= r->len) {
        step = 0;
        loopn++;
        if (rh_next != rh) {                     /* a new rhythm starts on the bar */
            rh = rh_next;
            om_steps = RHY(rh)->len;
        }
    }
}

/* ---- reverb: Dattorro's plate (J. Dattorro, "Effect Design, Part 1", JAES 1997): a predelay, four
 * input diffusers, then a figure-eight tank of two halves, each a modulated allpass, a delay, a damping
 * lowpass, an allpass and a delay, feeding the other half. Stereo out from seven taps a side. The
 * paper's lengths are for 29761 Hz; DS() scales them to 44.1 kHz. */
#define DS(n) (((n) * 14818 + 5000) / 10000)          /* 44100 / 29761 */
#define PRE_N 442                                    /* 10 ms */
#define EXC DS(16)                                   /* the tank allpasses' modulation, samples */
enum { L_PRE, L_IN1, L_IN2, L_IN3, L_IN4, L_APL, L_D1L, L_AP2L, L_D2L, L_APR, L_D1R, L_AP2R, L_D2R, L_N };
static const int DL_LEN[L_N] = {PRE_N, DS(142), DS(107), DS(379), DS(277), DS(672) + EXC + 2, DS(4453), DS(1800),
                                DS(3720), DS(908) + EXC + 2, DS(4217), DS(2656), DS(3163)};
#define DL_TOTAL (PRE_N + DS(142) + DS(107) + DS(379) + DS(277) + DS(672) + DS(4453) + DS(1800) + DS(3720) + DS(908) + \
                  DS(4217) + DS(2656) + DS(3163) + 2 * (EXC + 2))
static float pl_buf[DL_TOTAL] OM_POOL;
typedef struct {
    float *b;
    int n, i;
} dl_t;
static dl_t dl[L_N];
static float pl_bw, pl_damp_l, pl_damp_r, pl_decay = 0.5f, pl_dd2 = 0.5f, lfo_s, lfo_c = 1.0f;

static inline float tap(const dl_t *d, int k)          /* the value written k samples ago, 1..n */
{
    int j = d->i - k;
    return d->b[j < 0 ? j + d->n : j];
}
static inline void push(dl_t *d, float x)
{
    d->b[d->i] = x;
    if (++d->i >= d->n)
        d->i = 0;
}
static inline float allpass(dl_t *d, int len, float x, float g)
{
    float z = tap(d, len), v = x - g * z;
    push(d, fm_flush(v));
    return z + g * v;
}
static inline float allpass_mod(dl_t *d, float len, float x, float g)   /* a fractional, moving length */
{
    int k = (int)len;
    float f = len - (float)k, z = tap(d, k) + (tap(d, k + 1) - tap(d, k)) * f, v = x - g * z;
    push(d, fm_flush(v));
    return z + g * v;
}

static inline void reverb(float in, float *ol, float *or_)
{
    float x, a, b, fb_l = tap(&dl[L_D2R], DS(3163)), fb_r = tap(&dl[L_D2L], DS(3720));
    push(&dl[L_PRE], in);
    x = tap(&dl[L_PRE], PRE_N);
    pl_bw += 0.7f * (x - pl_bw);                     /* input bandwidth */
    x = allpass(&dl[L_IN1], DS(142), pl_bw, 0.75f);
    x = allpass(&dl[L_IN2], DS(107), x, 0.75f);
    x = allpass(&dl[L_IN3], DS(379), x, 0.625f);
    x = allpass(&dl[L_IN4], DS(277), x, 0.625f);
    {   /* the modulation: ~0.9 Hz, sine and cosine for the two halves */
        float s = lfo_s + 0.000128f * lfo_c, c = lfo_c - 0.000128f * s;
        lfo_s = s;
        lfo_c = c;
    }
    a = allpass_mod(&dl[L_APL], (float)DS(672) + (float)EXC * lfo_s, x + pl_decay * fb_l, -0.7f);
    push(&dl[L_D1L], a);
    b = tap(&dl[L_D1L], DS(4453));
    pl_damp_l += 0.62f * (b - pl_damp_l);
    b = allpass(&dl[L_AP2L], DS(1800), pl_damp_l * pl_decay, pl_dd2);
    push(&dl[L_D2L], b);
    a = allpass_mod(&dl[L_APR], (float)DS(908) + (float)EXC * lfo_c, x + pl_decay * fb_r, -0.7f);
    push(&dl[L_D1R], a);
    b = tap(&dl[L_D1R], DS(4217));
    pl_damp_r += 0.62f * (b - pl_damp_r);
    b = allpass(&dl[L_AP2R], DS(2656), pl_damp_r * pl_decay, pl_dd2);
    push(&dl[L_D2R], b);
    *ol = 0.6f * (tap(&dl[L_D1R], DS(266)) + tap(&dl[L_D1R], DS(2974)) - tap(&dl[L_AP2R], DS(1913)) +
                  tap(&dl[L_D2R], DS(1996)) - tap(&dl[L_D1L], DS(1990)) - tap(&dl[L_AP2L], DS(187)) -
                  tap(&dl[L_D2L], DS(1066)));
    *or_ = 0.6f * (tap(&dl[L_D1L], DS(353)) + tap(&dl[L_D1L], DS(3627)) - tap(&dl[L_AP2L], DS(1228)) +
                   tap(&dl[L_D2L], DS(2673)) - tap(&dl[L_D1R], DS(2111)) - tap(&dl[L_AP2R], DS(335)) -
                   tap(&dl[L_D2R], DS(121)));
}

static void plate_init(void)
{
    float *p = pl_buf;
    int k, i;
    for (k = 0; k < L_N; k++) {
        dl[k].b = p;
        dl[k].n = DL_LEN[k];
        dl[k].i = 0;
        p += DL_LEN[k];
    }
    for (i = 0; i < DL_TOTAL; i++)
        pl_buf[i] = 0.0f;
    pl_bw = pl_damp_l = pl_damp_r = 0.0f;
    lfo_s = 0.0f;
    lfo_c = 1.0f;
}

/* ---- parameters */
static void apply(int p, int v)
{
    const om_param_t *pi = &PARAMS[p];
    int i;
    if (v < pi->lo)
        v = pi->lo;
    if (v > pi->hi)
        v = pi->hi;
    par[p] = (int16_t)v;
    switch (p) {
    case P_VOICE1: v1 = (float)v * 0.01f; break;
    case P_VOICE2: v2 = (float)v * 0.01f; break;
    case P_SUSTAIN: sus_rate = (1.0f / OM_SR) / (0.366f + 2.734f * (float)v * 0.01f); break;
    case P_CHORD: cvol = (float)v * 0.01f; break;
    case P_RHYVOL: rvol = (float)v * 0.01f; break;
    case P_ABC: case P_CMODE: case P_BMODE: lanes_resync(); break;
    case P_SCALE: case P_SKEY: retune(); break;
    case P_PROG: prog_mode(v); break;
    case P_SWING:
        swing_mul[0] = 1.0f + (float)v * 0.0034f;                             /* up to 1.34 : 0.66, the triplet swing */
        swing_mul[1] = 1.0f - (float)v * 0.0034f;
        break;
    case P_DLK: dgain[OM_BD] = (float)v * 0.01f; break;
    case P_DLS: dgain[OM_SD] = (float)v * 0.01f; break;
    case P_DLH: dgain[OM_HH] = (float)v * 0.01f; break;
    case P_DLP: dgain[OM_CLICK] = dgain[OM_RIDE] = (float)v * 0.01f; break;
    case P_REVERB: rsend = (float)v * 0.01f * (float)v * 0.01f; break;
    case P_CREV: csend = (float)v * 0.01f * (float)v * 0.01f; break;
    case P_SPACE:                                 /* the plate's decay: a small room to a long hall */
        pl_decay = 0.35f + 0.55f * (float)v * 0.01f;
        pl_dd2 = fm_clampf(pl_decay + 0.15f, 0.25f, 0.5f);
        break;
    case P_TEMPO: tempo_set(); break;
    case P_RHYTHM:
        rh_next = v;
        if (!om_playing) {
            rh = v;
            om_steps = RHY(rh)->len;
        }
        break;
    case P_TUNE:
        tunefac = fm_exp2f((float)v * (1.0f / 1200.0f));
        retune();
        break;
    case P_TRANSPOSE: case P_OCTAVE: retune(); break;
    case P_WIDTH:
        for (i = 0; i < OM_NSTR; i++) {           /* low strings left, high right */
            float p0 = ((float)i / 15.0f * 2.0f - 1.0f) * (float)v * 0.01f, a = (p0 + 1.0f) * (FM_PI / 4.0f);
            pan_l[i] = fm_cosf(a);
            pan_r[i] = fm_sinf(a);
        }
        break;
    case P_CUTOFF: case P_RESO: filter_set(&flt_all, par[P_CUTOFF], par[P_RESO]); break;
    case P_KCUT: case P_KRESO: filter_set(&flt_key, par[P_KCUT], par[P_KRESO]); break;
    case P_ATTACK: case P_KATK: {
        /* 0: none (the OM's own 0.05); else a time constant from 3 ms (1) to about a second (100): the useful
         * range is the whole knob. The strings take the slower of Attack and Key attack, the chord Attack. */
        float a = par[P_ATTACK] ? (1.0f / OM_SR) / (0.003f * fm_exp2f((float)par[P_ATTACK] * 0.0816f)) : 0.05f,
              k = par[P_KATK] ? (1.0f / OM_SR) / (0.003f * fm_exp2f((float)par[P_KATK] * 0.0816f)) : 0.05f;
        att_rate = fm_minf(a, 0.05f);
        att_key = fm_minf(k, 0.05f);
        att_str = fm_minf(att_rate, att_key);
        break;
    }
    case P_RELEASE: {
        float t = 0.18f * fm_exp2f((float)(v - 50) * (1.0f / 16.0f));         /* the chord's release; 0.18 s at 50 */
        rel_c = (1.0f / OM_SR) / t;
        rel_b = (1.0f / OM_SR) / (0.333f * (t / 0.18f));
        break;
    }
    case P_VIB: case P_KVIB:
        vib_depth = (float)par[P_VIB] * 0.00035f;                             /* up to +-0.035: about 60 cents */
        vib_kdepth = (float)par[P_KVIB] * 0.00035f;                           /* the keys' own, added for them */
        if (vib_depth <= 0.0f && vib_kdepth <= 0.0f)
            for (i = 0; i < BLK_MAX / 16 + 2; i++)
                vibf[i] = vibk[i] = 1.0f;
        break;
    case P_HTONE: kt_type = HT_TYPE[v]; break;
    case P_CTONE: ct_type = CT_TYPE[v]; break;
    case P_BTONE:
        w_bas = BTONE_WB[v] < 0 ? 0 : OM_WB[BTONE_WB[v]];
        g_bas = OM_RMS_BASS;
        break;
    case P_DTUNE: dtune = v ? fm_exp2f((float)v * (1.0f / 12.0f)) : 1.0f; break;
    case P_DDECAY:
        ddscale = fm_exp2f((float)(v - 50) * (1.0f / 25.0f));                 /* 0.25 .. 4, 1 at 50 */
        sdec = v < 50 ? fm_expf(-1.0f / (0.15f * ddscale * OM_SR)) : 1.0f;    /* the samples can only be shortened */
        break;
    case P_MIDI:
        if (!v)
            om_midi_out(0xB0, 123, 0);            /* all notes off, as it goes quiet */
        break;
    default: break;
    }
}

static void quiet(void)
{
    int i;
    qn = 0;
    for (i = 0; i < OM_NSTR; i++)
        str[i].on = 0;
    for (i = 0; i < OM_NCHORD; i++)
        chv[i].st = E_OFF;
    bsv.st = E_OFF;
    for (i = 0; i < OM_NDRUM; i++)
        drum[i].on = 0;
    for (i = 0; i < 3; i++)
        om_midi_out(0xB0 | (uint32_t)i, 123, 0);
    for (i = 0; i < 3; i++)
        flt_all.s[i][0] = flt_all.s[i][1] = flt_key.s[i][0] = flt_key.s[i][1] = 0.0f;
}

void om_init(void)
{
    int i;
    for (i = 0; i < 360; i++) {
        float s = fm_sinf((float)(i + 125) * (FM_PI / 180.0f));
        sin3[i] = s == 0.0f ? 0.0f : (s > 0.0f ? 1.0f : -1.0f) * fm_powf(fm_fabsf(s), 0.6f);
    }
    plate_init();
    for (i = 0; i < BLK_MAX / 16 + 2; i++)
        vibf[i] = vibk[i] = 1.0f;
    q_r = q_w = 0;
    root = 0;
    type = CH_MAJ;
    follow = 0;
    for (i = 0; i < P_NPARAMS; i++)
        apply(i, PARAMS[i].def);
    retune();
}

/* the rhythm's clock: a step every 6 pulses. From its own tempo (pulse_left) or from MIDI clock in */
static void clock_pulse(void)
{
    if (pulse == 0)
        do_step();
    if (!om_ext)
        midi(0xF8, 0, 0);
    if (++pulse >= 6)
        pulse = 0;
}

/* ---- quantised strums. With Quantize on and the rhythm playing, a strum waits for the next 1/16, 1/8 or 1/4 note. A
 * gesture (strums less than 0.2 s apart) is delayed as a whole by what its first strum waited, so the strings keep
 * their spacing and a glissando is still a glissando. */
#define QP_MAX 16
static uint32_t clk, q_last, q_delay;               /* samples rendered; when the last strum came; its wait */
static struct {
    uint32_t due;
    uint8_t s;
} qpend[QP_MAX];
static uint32_t quant_delay(void)
{
    const int div = par[P_QUANT] == 1 ? 1 : par[P_QUANT] == 2 ? 2 : 4;
    const float plen = step_len * (1.0f / 6.0f);
    float t = pulse_left > 0.0f ? pulse_left : 0.0f;      /* until the next pulse ... */
    if (pulse)
        t += (float)(6 - pulse) * plen;                   /* ... and the next step starts when pulse comes round to 0 */
    t += (float)((div - step % div) % div) * step_len;    /* ... then on to the next 1/16, 1/8 or 1/4 */
    return (uint32_t)t;
}
static void strum_q(int s)
{
    if (par[P_QUANT] && om_playing && !om_ext && qn < QP_MAX) {
        if (clk - q_last > (uint32_t)(OM_SR * 0.2f))
            q_delay = quant_delay();
        q_last = clk;
        qpend[qn].due = clk + q_delay;
        qpend[qn].s = (uint8_t)s;
        qn++;
    } else {
        strum(s);
    }
}
/* the strums that are due; k (the next chunk) is cut short for one that is due inside it */
static void strums_due(uint32_t *k)
{
    int i, j = 0;
    for (i = 0; i < qn; i++) {
        const int32_t dt = (int32_t)(qpend[i].due - clk);
        if (dt <= 0) {
            strum(qpend[i].s);
        } else {
            qpend[j++] = qpend[i];
            if ((uint32_t)dt < *k)
                *k = (uint32_t)dt;
        }
    }
    qn = j;
}
static void strums_flush(void)
{
    int i;
    for (i = 0; i < qn; i++)
        strum(qpend[i].s);
    qn = 0;
}

/* a chord key goes down or up: each lane sounds by hand (held) or leaves it to the pattern, or is off */
static void lanes_gate(int on)
{
    const int cm = lane_mode(0), bm = lane_mode(1);
    if (cm == LM_HOLD || (cm == LM_PATTERN && !om_playing))
        chord_cmd(on ? 'T' : 'R');
    else if (!on)
        chord_cmd('R');
    if (bm == LM_HOLD || (bm == LM_PATTERN && !om_playing)) {
        bass_kind = 0;
        bass_cmd(on ? 'T' : 'R', 'R');
    } else if (!on) {
        bass_cmd('R', 'R');
    }
}
/* a lane's mode changed: what sounds now follows it */
static void lanes_resync(void)
{
    const int cm = lane_mode(0), bm = lane_mode(1);
    if (cm == LM_OFF || (cm == LM_PATTERN && om_playing))
        chord_cmd('R');
    else if (gate && chv[0].st == E_OFF)
        chord_cmd('T');
    if (bm == LM_OFF || (bm == LM_PATTERN && om_playing)) {
        bass_cmd('R', 'R');
    } else if (gate && bsv.st == E_OFF) {
        bass_kind = 0;
        bass_cmd('T', 'R');
    }
}
/* ---- the chord loop. Chord changes are caught on the beat (a change in the second half of a beat counts for the
 * next) over the bars set in Bars, from the rhythm's first step; then the loop plays them back, the chord sounding as
 * if a key were held. A chord in effect stays until the next. */
enum { PG_IDLE, PG_WAIT_REC, PG_REC, PG_WAIT_PLAY, PG_PLAY };
static struct {
    uint8_t beat, root, type;
} pev[OM_PROG_MAX];
static int pn, plen, pbeat;                      /* chords; the loop's beats; the beat now */
static uint8_t pstate;
volatile uint8_t om_prog_state, om_prog_n, om_prog_len, om_prog_beat, om_prog_auto;

static void prog_publish(void)
{
    om_prog_state = pstate;
    om_prog_n = (uint8_t)pn;
    om_prog_len = (uint8_t)plen;
    om_prog_beat = (uint8_t)pbeat;
}
static void gate_update(void)
{
    const int ng = gate_phys || prog_gate;
    if (ng != gate) {
        gate = ng;
        lanes_gate(ng);
    }
}
static int prog_beats(void) { return par[P_PBARS] * (RHY(rh)->len % 24 == 0 ? 3 : 4); }   /* 3 beats a bar in 3/4 */
static void prog_add(int beat, int r, int t)
{
    int i;
    for (i = 0; i < pn; i++)
        if (pev[i].beat == beat)
            break;
    if (i == pn) {
        if (pn >= OM_PROG_MAX)
            return;
        pn++;
    }
    pev[i].beat = (uint8_t)beat;
    pev[i].root = (uint8_t)r;
    pev[i].type = (uint8_t)t;
}
/* a chord is played while recording */
static void prog_rec(int r, int t)
{
    if (pstate == PG_REC) {
        int beat = pbeat + ((om_step & 3u) >= 2u);   /* (om_step: the step just played) */
        prog_add(beat >= plen ? 0 : beat, r, t);
        prog_publish();
    }
}
/* the chord in effect at a beat, or (exact: only a chord that changes on it) */
static void prog_play_beat(int exact)
{
    int i, best = -1;
    for (i = 0; i < pn; i++) {
        if (exact ? pev[i].beat == pbeat : pev[i].beat <= pbeat)
            if (best < 0 || pev[i].beat > pev[best].beat)
                best = i;
    }
    if (best < 0 && !exact && pn) {                 /* before the first: the last one carries over */
        for (i = 0; i < pn; i++)
            if (best < 0 || pev[i].beat > pev[best].beat)
                best = i;
    }
    if (best >= 0) {
        pend = 0;
        chord_apply(pev[best].root, pev[best].type);
    }
}
static void prog_play_on(void)
{
    pstate = PG_PLAY;
    pbeat = 0;
    prog_gate = 1;
    gate_update();
    prog_play_beat(0);
    prog_publish();
}
static void prog_tick(void)
{
    switch (pstate) {
    case PG_WAIT_REC:
        if (step == 0) {
            pn = 0;
            plen = prog_beats();
            pbeat = 0;
            pstate = PG_REC;
            if (gate_phys)
                prog_add(0, root, type);
        }
        break;
    case PG_REC:
        if (++pbeat >= plen) {                       /* the loop is full: on to playing it */
            if (pn) {
                prog_play_on();
                om_prog_auto = 1;
            } else {
                pstate = PG_IDLE;
                om_prog_auto = 2;
            }
        }
        break;
    case PG_WAIT_PLAY:
        if (step == 0)
            prog_play_on();
        break;
    case PG_PLAY:
        pbeat = (pbeat + 1) % plen;
        prog_play_beat(1);
        break;
    default:
        break;
    }
    prog_publish();
}
/* the rhythm stopped: a loop being recorded keeps what it has; a playing one waits for the next start */
static void prog_stop(void)
{
    if (pstate == PG_REC) {
        if (pn) {
            pstate = PG_WAIT_PLAY;
            om_prog_auto = 1;
        } else {
            pstate = PG_IDLE;
            om_prog_auto = 2;
        }
    } else if (pstate == PG_PLAY) {
        pstate = PG_WAIT_PLAY;
    }
    prog_gate = 0;
    gate_update();
    prog_publish();
}
static void prog_mode(int v)                         /* Chord loop was set */
{
    if (v == 0) {
        pstate = PG_IDLE;
        prog_gate = 0;
        gate_update();
    } else if (v == 1) {
        pstate = PG_WAIT_REC;
        prog_gate = 0;
        gate_update();
    } else if (pstate != PG_PLAY && pstate != PG_WAIT_PLAY) {
        pstate = pn ? PG_WAIT_PLAY : PG_IDLE;
    }
    prog_publish();
}
void om_prog_load(const uint8_t ev[][3], int n, int len)
{
    int i;
    pn = n < 0 ? 0 : n > OM_PROG_MAX ? OM_PROG_MAX : n;
    plen = len < 1 ? 0 : len > OM_PROG_MAX ? OM_PROG_MAX : len;
    for (i = 0; i < pn; i++) {
        pev[i].beat = ev[i][0];
        pev[i].root = (uint8_t)(ev[i][1] % 12);
        pev[i].type = ev[i][2];
    }
    prog_publish();
}
int om_prog_get(uint8_t ev[][3], int *len)
{
    int i;
    for (i = 0; i < pn; i++) {
        ev[i][0] = pev[i].beat;
        ev[i][1] = pev[i].root;
        ev[i][2] = pev[i].type;
    }
    *len = plen;
    return pn;
}

static void play_start(int from_top)
{
    if (from_top) {
        rh = rh_next;
        om_steps = RHY(rh)->len;
        step = 0;
        pulse = 0;
        loopn = 0;
    }
    pulse_left = 0.0f;
    om_playing = 1;
    if (!om_ext)
        midi(from_top ? 0xFA : 0xFB, 0, 0);
    if (gate)
        lanes_resync();                          /* a lane that goes by pattern lets go of what was held by hand */
}

static void play_stop(void)
{
    om_playing = 0;
    strums_flush();
    prog_stop();
    if (pend) {                                  /* a waiting chord is the chord now */
        pend = 0;
        chord_apply(pend_root, pend_type);
    }
    if (!om_ext)
        midi(0xFC, 0, 0);
    if (!gate) {
        chord_cmd('R');
        bass_cmd('R', 'R');
    }
}

static void drain(void)
{
    while (q_r != q_w) {
        uint32_t c = q[q_r % QN];
        int a = (int)(c >> 16 & 0xFFu), b = (int)(int16_t)(c & 0xFFFFu);
        BARRIER();
        q_r++;
        switch (c >> 24) {
        case C_SET:
            if (a < P_NPARAMS)
                apply(a, b);
            break;
        case C_CHORD:
            prog_rec(a % 12, b);
            if (par[P_CHANGE] && om_playing && gate) {     /* while a chord sounds in time: the next beat or bar */
                pend = 1;
                pend_root = a;
                pend_type = b;
            } else {
                pend = 0;
                chord_apply(a, b);
            }
            break;
        case C_GATE:
            gate_phys = a;
            if (!a && pend) {                              /* let go: a waiting chord is the chord now */
                pend = 0;
                chord_apply(pend_root, pend_type);
            }
            if (prog_gate) {                               /* the loop holds the chord: keys only change it */
                gate_update();
            } else {
                gate = a;
                lanes_gate(a);
            }
            break;
        case C_STRUM:
            if (a < OM_NSTR)
                strum_q(a);
            break;
        case C_DRUM:
            if (a >= 0 && a < OM_NDRUM)
                drum_hit(a);
            break;
        case C_PLAY:
            if (a && !om_playing)
                play_start(1);
            else if (!a && om_playing)
                play_stop();
            break;
        case C_STRINGS:
            follow = (uint8_t)(a != 0);
            break;
        case C_CLOCK:
            om_ext = 1;                             /* a clock message: someone else leads */
            ext_age = 0;
            if (a == OM_CLK_TICK) {
                if (om_playing)
                    clock_pulse();
            } else if (a == OM_CLK_START) {
                play_start(1);
            } else if (a == OM_CLK_CONTINUE) {
                if (!om_playing)
                    play_start(0);
            } else if (om_playing) {
                play_stop();
            }
            break;
        case C_PANIC:
            quiet();
            break;
        }
    }
}

/* ------------------------------------------------------------- render --- */
#define BLK BLK_MAX
static float mixl[BLK], mixr[BLK], send[BLK];

/* a string played as an instrument: it replaces both harp layers; Voice 1 and Voice 2 together set its level */
static void render_string_inst(str_t *v, int s, uint32_t n, float gi)
{
    float pos = v->pos, e = v->v, g = v->g, vf = 1.0f;
    const float inc = v->inc, gl = pan_l[s], gr = pan_r[s];
    const int organ = kt_type == IN_ORGAN;
    uint32_t j;
    for (j = 0; j < n; j++) {
        float ea, o;
        if (!(j & 15u))
            vf = vibk[j >> 4];
        ea = organ ? fm_minf(1.0f, e * 3.2f) : e;             /* an organ holds, then lets go */
        g += (ea > g ? att_str : 0.05f) * (ea - g);
        o = inst_sample(kt_type, &v->in, pos, inc * vf) * g * gi;
        mixl[j] += o * gl;
        mixr[j] += o * gr;
        send[j] += o * rsend;
        pos = adv(pos, inc * vf);
        e -= sus_rate * (0.34f + 8.5f * e * e * e);
        if (e <= 0.0f) {
            e = 0.0f;
            if (g < 1e-4f) {
                v->on = 0;
                midi(0x80, v->note, 0);
                break;
            }
        }
    }
    v->pos = pos;
    v->v = e;
    v->g = g;
    om_str_level[s] = v->on ? e : 0.0f;
}

static void render_strings(uint32_t n)
{
    const float g1 = v1 * (1.0f - 0.5f * v2) * 1.2f,
                g2 = v2 * (1.0f - 0.5f * v1) * 0.85f * 1.2f;
    int s;
    for (s = 0; s < OM_NSTR; s++) {
        str_t *v = &str[s];
        if (kt_type) {
            if (v->on)
                render_string_inst(v, s, n, (g1 + g2) * IGS[kt_type]);
            else
                om_str_level[s] = 0.0f;
            continue;
        }
        float pos = v->pos, y1 = v->y1, y2 = v->y2, e = v->v, g = v->g, c = v->c, m = v->m;
        const float inc = v->inc, gl = pan_l[s], gr = pan_r[s];
        float vf = 1.0f;
        uint32_t j;
        if (!v->on) {
            om_str_level[s] = 0.0f;
            continue;
        }
        for (j = 0; j < n; j++) {
            float x1, x2, o;
            if (!(j & 15u)) {                       /* every 16 samples: the filter and the shimmer */
                float c96 = (0.15f + 0.85f * e) * v->k;
                int ph = (int)shim_ph + v->shim_off;
                c = 1.0f - fm_exp2f(2.1768707f * fm_log2f(1.0f - c96));   /* 96 kHz coefficient at 44.1 */
                m = (0.61f + 0.61f * sin3[ph % 360]) * v->modamt;
                vf = vibk[j >> 4];
            }
            x1 = wave(OM_WAVE_HARP_BASE, pos) + wave(OM_WAVE_HARP_MOD, pos) * m;
            x2 = wave(OM_WAVE_HARP, pos);
            y1 += c * (x1 - y1);
            y2 += c * (x2 - y2);
            g += (e > g ? att_str : 0.05f) * (e - g);
            o = (y1 * g1 + y2 * g2) * g;
            mixl[j] += o * gl;
            mixr[j] += o * gr;
            send[j] += o * rsend;
            pos = adv(pos, inc * vf);
            e -= sus_rate * (0.34f + 8.5f * e * e * e);
            if (e <= 0.0f) {
                e = 0.0f;
                if (g < 1e-4f) {
                    v->on = 0;
                    midi(0x80, v->note, 0);
                    break;
                }
            }
        }
        v->pos = pos;
        v->y1 = fm_flush(y1);
        v->y2 = fm_flush(y2);
        v->v = e;
        v->g = g;
        v->c = c;
        v->m = m;
        om_str_level[s] = v->on ? e : 0.0f;
    }
    shim_ph += shim_rate * (float)n;
    while (shim_ph >= 360.0f)
        shim_ph -= 360.0f;
}

static float env_step(cv_t *v, int bass)
{
    switch (v->st) {
    case E_DEC:
        v->v -= (1.0f / OM_SR) / 0.333f;
        if (v->v <= 0.95f) {
            v->v = 0.95f;
            v->st = E_SUS;
        }
        break;
    case E_BDEC:
        v->v -= (1.0f / OM_SR) / 1.222f;
        if (v->v <= 0.95f) {
            v->v = 0.95f;
            v->st = E_REL;
        }
        break;
    case E_REL:
        v->v -= bass ? rel_b * (0.5f + v->v) : rel_c;
        break;
    case E_CUT:
        v->v -= (1.0f / OM_SR) / 0.004f;
        break;
    default:
        break;
    }
    if (v->v <= 0.0f) {
        v->v = 0.0f;
        if (v->g < 1e-4f) {
            v->st = E_OFF;
            midi(bass ? 0x82 : 0x81, v->note, 0);
        }
    }
    return v->v;
}

static void render_chord(uint32_t n)
{
    int i;
    uint32_t j;
    const float gc = 0.4f * cvol * 0.7071f, gb = cvol * 0.7071f;
    float lvl = 0.0f;
    for (i = 0; i < OM_NCHORD; i++) {
        cv_t *v = &chv[i];
        if (v->st == E_OFF)
            continue;
        for (j = 0; j < n && v->st != E_OFF; j++) {
            float e = env_step(v, 0), o;
            v->g += (e > v->g ? att_rate : 0.05f) * (e - v->g);
            if (ct_type)
                o = inst_sample(ct_type, &v->in, v->pos, v->inc * vibf[j >> 4]) * IGC[ct_type] * v->g * gc;
            else
                o = wave(OM_WAVE_CHORD, v->pos) * v->g * gc;
            mixl[j] += o;
            mixr[j] += o;
            send[j] += o * csend;
            v->pos = adv(v->pos, v->inc * vibf[j >> 4]);
        }
        lvl = fm_maxf(lvl, v->v);
    }
    om_chord_level = lvl;
    if (bsv.st != E_OFF) {
        cv_t *v = &bsv;
        for (j = 0; j < n && v->st != E_OFF; j++) {
            float e = env_step(v, 1), o;
            v->g += 0.05f * (e - v->g);
            if (w_bas)
                o = wave(w_bas, v->pos) * g_bas * v->g * gb;
            else
                o = (wave(OM_WAVE_BASS_BASE, v->pos) + wave(OM_WAVE_BASS_MOD, v->pos) * (1.0f - e * e)) * v->g * gb;
            mixl[j] += o;
            mixr[j] += o;
            send[j] += o * csend * 0.5f;               /* a little: a wet bass muddies */
            v->pos = adv(v->pos, v->inc * vibf[j >> 4]);
        }
    }
    om_bass_level = bsv.st != E_OFF ? bsv.v : 0.0f;
}

/* a synthesised drum, n samples into the mix; g: its level */
static void sv_run(drum_t *dr, uint32_t n, float g)
{
    sv_t *v = &dr->sv;
    const sdrum_t *s = v->d;
    uint32_t j, k, mm = s->mm;
    for (j = 0; j < n; j++) {
        float o = 0.0f;
        if (v->at > 1e-4f) {                                   /* tone */
            float f;
            v->p *= v->pdec;
            f = v->f1 + (v->f0 - v->f1) * v->p;
            v->ph += f * (1.0f / OM_SR);
            if (v->ph >= 1.0f)
                v->ph -= 1.0f;
            o += fm_sin_turns(v->ph) * v->at * s->tl;
            v->at *= v->tdec;
        }
        if (v->nleft && v->t == v->next) {                     /* a noise burst starts */
            v->an = 1.0f;
            v->nleft--;
            v->fast = v->nleft > 0;
            v->next += v->gapn;
        }
        if (v->an > 1e-4f) {                                   /* noise: shaped first, then filtered, so the filters
                                                                * smooth a burst's start */
            float r;
            drng ^= drng << 13;
            drng ^= drng >> 17;
            drng ^= drng << 5;
            r = (float)(int32_t)drng * (1.0f / 2147483648.0f) * v->an;
            if (s->lp > 0.0f) {                                /* two poles: 12 dB an octave */
                v->nlq += s->lp * (r - v->nlq);
                v->nlq2 += s->lp * (v->nlq - v->nlq2);
                r = v->nlq2;
            }
            if (s->nc > 0.0f) {
                v->nlp += s->nc * (r - v->nlp);
                r -= v->nlp;
            }
            o += r * s->nl;
            v->an *= v->fast ? 0.9925f : v->ndec;              /* (a burst before the last: 3 ms) */
        }
        if (v->am > 1e-4f) {                                   /* metal */
            float m = 0.0f;
            for (k = 0; k < mm; k++) {
                v->mph[k] += v->minc[k];
                if (v->mph[k] >= 1.0f)
                    v->mph[k] -= 1.0f;
                m += v->mph[k] < 0.5f ? 1.0f : -1.0f;
            }
            m *= 1.0f / (float)mm;
            if (s->mc > 0.0f) {
                v->mlp += s->mc * (m - v->mlp);
                m -= v->mlp;
            }
            o += m * v->am * s->ml;
            v->am *= v->mdec;
        }
        o *= g * s->gain;
        mixl[j] += o;
        mixr[j] += o;
        v->t++;
        if (!v->nleft && v->at <= 1e-4f && v->an <= 1e-4f && v->am <= 1e-4f) {
            dr->on = 0;
            break;
        }
    }
}

static void render_drums(uint32_t n)
{
    int i;
    uint32_t j;
    for (i = 0; i < OM_NDRUM; i++) {
        drum_t *d = &drum[i];
        const int16_t *w = OM_DRUM[i];
        const float g = rvol * (1.0f / 32768.0f) * 0.7071f * dgain[i];
        uint32_t len = OM_DRUM_LEN[i];
        if (!d->on)
            continue;
        if (d->syn) {
            sv_run(d, n, rvol * 0.7071f * dgain[i]);
        } else if (dtune == 1.0f && sdec == 1.0f) {            /* the OM-84's sample, as it is */
            for (j = 0; j < n; j++) {
                float o;
                if (d->pos >= len) {
                    d->on = 0;
                    break;
                }
                o = (float)w[d->pos++] * g;
                mixl[j] += o;
                mixr[j] += o;
            }
            d->fpos = (float)d->pos;
        } else {                                               /* tuned (read at another speed) and/or shortened */
            float pos = d->fpos, env = d->env;
            for (j = 0; j < n; j++) {
                uint32_t k = (uint32_t)pos;
                float a, b, o;
                if (k + 1u >= len) {
                    d->on = 0;
                    break;
                }
                a = (float)w[k];
                b = (float)w[k + 1u];
                o = (a + (b - a) * (pos - (float)k)) * g * env;
                mixl[j] += o;
                mixr[j] += o;
                pos += dtune;
                env *= sdec;
            }
            d->fpos = pos;
            d->env = env;
            d->pos = (uint32_t)pos;
        }
    }
}

/* the pitch factor for every 16 samples of the block (all 1 while both vibratos are 0) */
static void vib_prepare(uint32_t n)
{
    uint32_t m, cnt = (n >> 4) + 1u;
    if (vib_depth <= 0.0f && vib_kdepth <= 0.0f)
        return;
    for (m = 0; m < cnt; m++) {
        float s = fm_sin_turns(vib_ph + (float)(m * 16u) * (VIB_HZ / OM_SR));
        vibf[m] = 1.0f + vib_depth * s;
        vibk[m] = 1.0f + (vib_depth + vib_kdepth) * s;
    }
    vib_ph += (float)n * (VIB_HZ / OM_SR);
    vib_ph -= fm_floorf(vib_ph);
}

static inline float flt_run(const lpf_t *f, float x, float *st)
{
    float v3 = x - st[1], v1 = f->a1 * st[0] + f->a2 * v3, v2 = st[1] + f->a2 * st[0] + f->a3 * v3;
    st[0] = fm_flush(2.0f * v1 - st[0]);
    st[1] = fm_flush(2.0f * v2 - st[1]);
    return v2;
}
static void filter_block(lpf_t *f, uint32_t n)
{
    uint32_t j;
    for (j = 0; j < n; j++) {
        mixl[j] = flt_run(f, mixl[j], f->s[0]);
        mixr[j] = flt_run(f, mixr[j], f->s[1]);
        send[j] = flt_run(f, send[j], f->s[2]);
    }
}
static void filter_set(lpf_t *f, int cutoff, int reso)
{
    f->on = cutoff < 100;
    if (f->on) {
        float fc = 40.0f * fm_exp2f((float)cutoff * 0.0866f);          /* 40 Hz at 0, ~15 kHz at 99 */
        float g = fm_tanf(FM_PI * fc / OM_SR);
        float k = 2.0f - 1.85f * (float)reso * 0.01f;                    /* 2 (none) .. 0.15 (a strong peak) */
        f->a1 = 1.0f / (1.0f + g * (g + k));
        f->a2 = g * f->a1;
        f->a3 = g * f->a2;
    }
}

static void render_chunk(int32_t *out, uint32_t n, float gain)
{
    uint32_t j;
    for (j = 0; j < n; j++)
        mixl[j] = mixr[j] = send[j] = 0.0f;
    vib_prepare(n);
    render_strings(n);
    if (flt_key.on)                                /* the keys' own filter: the strings are all that is in the mix yet */
        filter_block(&flt_key, n);
    render_chord(n);
    if (flt_all.on)
        filter_block(&flt_all, n);
    render_drums(n);
    for (j = 0; j < n; j++) {
        float wl, wr, l, r;
        reverb(send[j] * 0.5f, &wl, &wr);
        l = (mixl[j] + wl) * 0.42f * gain;
        r = (mixr[j] + wr) * 0.42f * gain;
        out[2 * j] = (int32_t)(fm_tanhf(l) * 8300000.0f);
        out[2 * j + 1] = (int32_t)(fm_tanhf(r) * 8300000.0f);
    }
}

void om_render(int32_t *out, uint32_t n, uint32_t gain_q12)
{
    const float gain = (float)gain_q12 * (1.0f / 4096.0f) * 2.0f;
    drain();
    if (om_ext && ++ext_age > 100u)                /* ~0.6 s without a tick: back to its own tempo */
        om_ext = 0;
    while (n) {
        uint32_t k = n > BLK ? BLK : n;
        if (qn)
            strums_due(&k);
        if (om_playing && !om_ext) {
            if (pulse_left <= 0.0f) {
                clock_pulse();
                pulse_left += step_len * swing_mul[om_step & 1u] * (1.0f / 6.0f);   /* (om_step: the step just played) */
            }
            if ((float)k > pulse_left)
                k = (uint32_t)pulse_left + 1u;
            if (k > n)
                k = n;
            pulse_left -= (float)k;
        }
        render_chunk(out, k, gain);
        clk += k;
        out += 2 * k;
        n -= k;
    }
}
