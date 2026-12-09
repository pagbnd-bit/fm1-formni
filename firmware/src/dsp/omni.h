/* SPDX-License-Identifier: GPL-3.0-only */
/* The instrument: an OM-84 style chord harp. Three sections, as on the Omnichord:
 *
 *   HARP    16 strings, one per white key. Each plays a tone of the current chord: the tones
 *           folded into an F#..F window, root / third / fifth, five windows up, a root on top
 *           (the OM-84 / OM-108 strumplate, extended down one octave to fill 16 keys).
 *           Two voices, as the OM-84's: VOICE 1 shimmers (its tremolo), VOICE 2 is plain.
 *   CHORD   the chord itself (3 notes, F#3..F4) and its bass (C2..B2), held while a chord pad
 *           is down, or played in time by the rhythm (AUTO BASS SYNC).
 *   RHYTHM  ten OM-84 rhythms: bass drum, claves, hi-hat, cymbal, snare.
 *
 * The waves, envelopes and rhythm patterns follow Chordian (Jan125/pb.chordian, CC0), an OM-84
 * emulator; dsp/om_data.h and dsp/om_drums.h are generated from it (tools/import_chordian.py).
 *
 * Threads: om_render() runs in the audio interrupt. Everything else posts commands (om_cmd), which
 * the render drains at the start of a block; the state below marked (UI) is written by the render
 * and only read elsewhere. Float only, no libm: fastmath.h. */
#pragma once
#include <stdint.h>

#define OM_SR 44100.0f
#define OM_NSTR 16                     /* harp strings: the white keys */
#define OM_NCHORD 3                    /* the OM's chords are triads */

/* chord types: the OM-108's nine (all triads: a 7th drops its fifth, as on the Omnichord) */
enum { CH_MAJ, CH_MIN, CH_7, CH_MAJ7, CH_M7, CH_DIM, CH_AUG, CH_SUS4, CH_ADD9, CH_NTYPES };
extern const char *const OM_TYPE_NAME[CH_NTYPES];      /* "", "m", "7", "M7", "m7", "dim", "aug", "sus4", "add9" */
extern const char *const OM_NOTE_NAME[12];             /* "C", "C#"... */
extern const int8_t OM_TYPE_TONES[CH_NTYPES][3];

/* parameters: value ranges in om_param_info() */
enum {
    P_VOICE1, P_VOICE2, P_SUSTAIN, P_CHORD,          /* harp voice levels, harp sustain, chord + bass level */
    P_RHYTHM, P_TEMPO, P_RHYVOL, P_ABC,               /* rhythm, BPM, rhythm level, auto bass sync */
    P_REVERB, P_SPACE, P_TUNE, P_CREV,                /* the strings' reverb send, reverb size, tune (cents),
                                                       * the chord and bass's reverb send (the drums are dry) */
    P_TRANSPOSE, P_OCTAVE, P_WIDTH, P_MIDI,           /* semitones, harp octave, stereo width, MIDI out */
    /* FoMni's own (appended: the older parameters keep their numbers) */
    P_CUTOFF, P_RESO, P_ATTACK, P_RELEASE,            /* low-pass over harp + chord + bass (100 = open, off), its
                                                       * resonance, how fast strings and chord swell in, how long
                                                       * the chord and bass take to let go (50 = the OM's) */
    P_VIB, P_HTONE, P_CTONE, P_BTONE,                 /* vibrato depth (harp, chord, bass), the plain harp's wave,
                                                       * the chord's wave, the bass's wave (0 = the OM's own) */
    P_KCUT, P_KRESO, P_KATK, P_KVIB,                  /* the keys (the harp strings) alone: their own low-pass
                                                       * (100 = open, off), its resonance, attack and vibrato,
                                                       * on top of the shared ones above */
    /* the drums: which sound each of the five OM-84 slots plays (0 = its OM-84 sample, else a synthesised one),
     * then all of them together: tuning in semitones, and decay (50 = as designed) */
    P_DBD, P_DCL, P_DHH, P_DRD, P_DSD,
    P_DTUNE, P_DDECAY,
    /* the rhythm's parts: what the chord and the bass do (0 Pattern: the rhythm's own part, 1 Hold: sustained while a
     * chord is held, 2 Off) and which rhythm they take their part from (0: the drums' own, else rhythm n-1), when a
     * chord change lands while the rhythm plays (0 now, 1 on the beat, 2 on the bar), the swing, and each drum's
     * level. With Auto bass off both parts are Hold, as before. */
    P_CMODE, P_BMODE, P_CFROM, P_BFROM, P_CHANGE, P_SWING,
    P_DLK, P_DLS, P_DLH, P_DLP,
    /* the strum plate: a scale to play instead of the chord's notes (0 Chord, then 7 scales) in a key (0: the chord's
     * root, else C..B), and whether a strum waits for the next 1/16, 1/8 or 1/4 note while the rhythm plays */
    P_SCALE, P_SKEY, P_QUANT,
    /* the chord loop: 0 Off, 1 Rec (records the chords you play over the next loop, then plays them back), 2 Play; and
     * how many bars it is (1..8) */
    P_PROG, P_PBARS,
    /* every 2nd, 4th or 8th loop of the rhythm ends in a snare roll (0 Off) */
    P_FILL,
    P_NPARAMS
};
typedef struct {
    const char *name;
    int16_t lo, hi, def;
} om_param_t;
const om_param_t *om_param_info(int i);
void om_param_text(int i, int v, char *buf);   /* the value as the screen shows it (10 bytes) */

/* the rhythms (dsp/om_data.h): per step, bass and chord commands (T trigger, R release, O one-shot,
 * N cut, '-' none), the bass note (R root, 5 fifth, 3 third) and the drums (bit: BD CL HH CY SD) */
typedef struct {
    const char *name;
    uint8_t len, alt;
    const char *bass, *chord, *note;
    uint8_t drum[32];
} om_rhythm_t;
const om_rhythm_t *om_rhythm(int i);
om_rhythm_t *om_user(int slot);                /* a user rhythm (drums only: 16, 24 or 32 steps), to edit in place */
void om_drum(int slot);                        /* sound a drum (the step editor's audition) */
void om_prog_load(const uint8_t ev[][3], int n, int len);   /* the chord loop's chords: beat, root, type; its beats */
int om_prog_get(uint8_t ev[][3], int *len);    /* ... and back: how many chords */
#define OM_PROG_MAX 32
/* the chord loop: its state (0 idle, 1 waiting to record, 2 recording, 3 waiting to play, 4 playing), its chords, its
 * length and position in beats, and a request to the UI to set Chord loop to Play (1) / Off (2) when it ends itself */
extern volatile uint8_t om_prog_state, om_prog_n, om_prog_len, om_prog_beat, om_prog_auto;
#define OM_NRHY_ALL 28                         /* Chordian's ten (om_data.h), FoMni's sixteen (om_extra.h), two user's */
#define OM_NUSER 2
#define OM_NHTONE 8                            /* wave choices: Harp Sine Tri Saw Square Pipe Glass Reed */
#define OM_NCTONE 8                            /*  Organ Sine Tri Saw Square Flute Reed Brass */
#define OM_NDSOUND_BD 4                        /* drum sound choices per slot, the OM-84's own first */
#define OM_NDSOUND_CL 5
#define OM_NDSOUND_HH 4
#define OM_NDSOUND_RD 4
#define OM_NDSOUND_SD 5
#define OM_NBTONE 5                            /*  Bass Sine Tri Saw Square */

/* commands (main loop -> render) */
void om_init(void);
void om_set(int param, int value);
void om_chord(int root, int type);             /* the chord the harp, chord and bass play from now on */
void om_gate(int on);                          /* a chord pad held (1) / released (0): the chord section */
void om_strum(int string);                     /* pluck string 0..15 */
void om_play(int on);                          /* the rhythm: start (from its first step) / stop */
void om_panic(void);                           /* everything quiet, now */
void om_strings(int follow);                   /* on a chord change, strings still ringing keep their notes (0,
                                                * Ring) or go on at the new chord's (1, Follow: the OM-84's legato) */
/* MIDI clock in (the main loop passes it on): OM_CLK_TICK (F8), START, CONTINUE, STOP. While ticks keep
 * coming (the last within ~0.6 s) they drive the rhythm, 6 a step, and its own tempo stands aside;
 * otherwise the rhythm sends clock (24 a quarter note) and start / stop, with MIDI out on. */
enum { OM_CLK_TICK, OM_CLK_START, OM_CLK_CONTINUE, OM_CLK_STOP };
void om_clock(int msg);

/* the render (audio ISR): n stereo frames, 24-bit in int32; gain Q12 (the MASTER pot) */
void om_render(int32_t *out_lr, uint32_t n, uint32_t gain_q12);

/* MIDI out, from the render: the app sends it (USB); status, data 1, data 2 */
void om_midi_out(uint32_t st, uint32_t d1, uint32_t d2);

/* state for the screen (UI) */
extern volatile float om_str_level[OM_NSTR];   /* each string's envelope, 0..1 */
extern volatile uint8_t om_str_note[OM_NSTR];  /* the note each string plucks, for the chord now (MIDI) */
extern volatile float om_chord_level, om_bass_level;
extern volatile uint8_t om_playing, om_step, om_steps;
extern volatile uint8_t om_drum_hit;           /* bits: drums hit since the UI last cleared it */
extern volatile uint8_t om_ext;                /* 1: following an external MIDI clock */
/* the notes a chord gives: harp strings (16, with transpose and octave), chord (3) and bass root */
void om_voicing(int root, int type, int transpose, int octave, uint8_t harp[OM_NSTR], uint8_t chord[OM_NCHORD],
                uint8_t *bass);
