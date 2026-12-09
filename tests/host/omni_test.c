/* SPDX-License-Identifier: GPL-3.0-only */
/* The instrument (dsp/omni.c) on its own: the strum plate's voicing against the OM-108 owner's
 * manual (p.49), the chord and bass registers, envelopes that end, the rhythm's timing, and an output
 * that stays finite and inside full scale with everything playing at once. */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include "omni.h"

static int bad, midi_n, str_on = -1, str_off = -1;   /* the strings' (channel 1) last note on and off */
static uint8_t str_offs[128];                           /* the strings' notes turned off */
static long t_now;                                      /* samples rendered so far, for the lane tests below */
static int n_chord, n_chord_off, n_bass, n_bass_off, n_hits, n_hat, n_snare;   /* chord / bass note-ons, offs, drum hits */
static long hat_t[128];                                 /* when the closed hat sounded */
static long str_t[64];                                  /* when each string note began, and which */
static int str_k[64], n_str;
void om_midi_out(uint32_t st, uint32_t d1, uint32_t d2)
{
    if (st == 0x90 && d2) {
        str_on = (int)d1;
        if (n_str < 64) {
            str_t[n_str] = t_now;
            str_k[n_str++] = (int)d1;
        }
    }
    else if (st == 0x80)
        str_offs[str_off = (int)d1 & 127] = 1;
    else if (st == 0x91 && d2)
        n_chord++;
    else if (st == 0x81)
        n_chord_off++;
    else if (st == 0x92 && d2)
        n_bass++;
    else if (st == 0x82)
        n_bass_off++;
    else if (st == 0x99) {
        n_hits++;
        if (d1 == 42 && n_hat < 128)
            hat_t[n_hat++] = t_now;
        if (d1 == 38)
            n_snare++;
    }
    midi_n++;
}

static void check(const char *what, int ok)
{
    printf("%-58s %s\n", what, ok ? "ok" : "FAIL");
    bad += !ok;
}

static int32_t buf[2 * 256];
static float peak;
static int finite_ok = 1;
static void run(int blocks)
{
    int b, i;
    for (b = 0; b < blocks; b++) {
        om_render(buf, 256, 4096);
        for (i = 0; i < 512; i++) {
            float x = (float)buf[i] / 8388608.0f;
            if (!(x == x))
                finite_ok = 0;
            if (fabsf(x) > peak)
                peak = fabsf(x);
        }
    }
}


/* ---- the rhythm's parts (Chord part, Bass part, Chord from, Bass from, Change, Swing, the drum levels) */
#define TEMPO 200
static void reset_counts(void) { n_chord = n_chord_off = n_bass = n_bass_off = n_hits = n_hat = n_str = n_snare = 0; }
static void render64(long samples)
{
    while (samples > 0) {
        const int k = samples < 64 ? (int)samples : 64;
        om_render(buf, (uint32_t)k, 4096);
        t_now += k;
        samples -= k;
    }
}
static long step_samples(void) { return (long)(44100.0f * 60.0f / ((float)TEMPO * 4.0f)); }
/* how many T / O commands a part holds when played against drums of length dlen (it is cut or repeated to fit) */
static int starts(const char *part, int plen, int dlen)
{
    int k, n = 0;
    for (k = 0; k < dlen; k++)
        n += part[k % plen] == 'T' || part[k % plen] == 'O';
    return n;
}
static int drum_hits(const om_rhythm_t *r)
{
    int k, b, n = 0;
    for (k = 0; k < r->len; k++)
        for (b = 0; b < 5; b++)
            n += r->drum[k] >> b & 1;
    return n;
}
/* a fresh start with the rhythm r, tempo TEMPO, nothing else changed */
static void fresh(int r)
{
    om_play(0);                       /* the last case may still be playing (and a rhythm change waits for the bar) */
    om_gate(0);
    om_panic();
    render64(256);
    om_init();
    om_set(P_TEMPO, TEMPO);
    om_set(P_RHYTHM, r);
    render64(64);
}
/* play `loops` loops of the drums' rhythm with a chord held (the rhythm first, then the chord, as a player would) */
static void play_loops(int r, int loops)
{
    reset_counts();
    om_chord(0, CH_MAJ);
    om_play(1);
    om_gate(1);
    render64((long)loops * om_rhythm(r)->len * step_samples() - step_samples() / 2);
}
static float render_rms(long samples)
{
    double e = 0.0;
    long k, n = 0;
    for (k = 0; k < samples; k += 64) {
        int i;
        om_render(buf, 64, 4096);
        for (i = 0; i < 64; i++) {
            const float x = (float)buf[2 * i] / 8388608.0f;
            e += (double)(x * x);
            n++;
        }
    }
    return (float)sqrt(e / (double)n);
}

int main(void)
{
    uint8_t h[OM_NSTR], c[OM_NCHORD], bass;
    /* the manual's C major, zones 1..13: C4 E4 G3 | C5 E5 G4 | C6 E6 G5 | C7 E7 G6 | C8. OMNI's 16 keys
     * add a group below (octave 0), so the manual's zones are OMNI's strings 3..15 */
    static const uint8_t C_OM[13] = {60, 64, 55, 72, 76, 67, 84, 88, 79, 96, 100, 91, 108};
    om_voicing(0, CH_MAJ, 0, 0, h, c, &bass);
    check("C major: strings 3..15 are the OM-108's 13 zones", !memcmp(h + 3, C_OM, 13));
    check("C major: strings 0..2 are the group below (C3 E3 G2)", h[0] == 48 && h[1] == 52 && h[2] == 43);
    check("C major: chord C4 E4 G3 (the F#3..F4 window), bass C2", c[0] == 60 && c[1] == 64 && c[2] == 55 && bass == 36);
    om_voicing(7, CH_MAJ, 0, 0, h, c, &bass);
    check("G major: zone 1 is G3 B3 D4 (manual), bass G2", c[0] == 55 && c[1] == 59 && c[2] == 62 && bass == 43);
    om_voicing(0, CH_7, 0, 0, h, c, &bass);
    check("C7 is a triad without its fifth: C E Bb", c[0] == 60 && c[1] == 64 && c[2] == 58);
    om_voicing(0, CH_MAJ, 2, 1, h, c, &bass);
    check("transpose +2, octave +1: D, a group up", h[0] == 62 && c[0] == 62 && bass == 38);
    {
        int i, ok = 1;
        for (i = 0; i < 12 && ok; i++) {
            int t;
            for (t = 0; t < CH_NTYPES; t++) {
                int k;
                om_voicing(i, t, 0, 0, h, c, &bass);
                for (k = 0; k < OM_NSTR; k++)
                    ok &= h[k] >= 42 && h[k] <= 113;
                for (k = 0; k < OM_NCHORD; k++)
                    ok &= c[k] >= 54 && c[k] <= 65;
                ok &= bass >= 36 && bass <= 47;
            }
        }
        check("every chord: strings F#2..F8, chord F#3..F4, bass C2..B2", ok);
    }

    om_init();
    om_chord(0, CH_MAJ);
    om_strum(0);
    run(2);
    check("a pluck sounds", om_str_level[0] > 0.5f);
    run(44100 / 256 * 8);
    check("a pluck ends (sustain 50: within 8 s)", om_str_level[0] == 0.0f);
    om_set(P_SUSTAIN, 0);
    om_strum(5);
    run(44100 / 256);
    check("sustain 0: gone within 1 s", om_str_level[5] == 0.0f);

    om_gate(1);
    run(10);
    check("a chord button held: the chord and its bass sound", om_chord_level > 0.9f && om_bass_level > 0.9f);
    om_gate(0);
    run(44100 / 256);
    check("let go: both end within 1 s", om_chord_level == 0.0f && om_bass_level == 0.0f);

    {   /* the rhythm: Rock 1 at 120 BPM is a 16th every 5512.5 samples; 32 steps in 4 s */
        int n = 0, last = -1, b;
        om_set(P_TEMPO, 120);
        om_set(P_RHYTHM, 0);
        om_play(1);
        for (b = 0; b < 4 * 44100 / 256; b++) {
            run(1);
            if (om_step != last) {
                n++;
                last = om_step;
            }
        }
        check("Rock 1 at 120: 32 steps (+-1) in 4 s", n >= 31 && n <= 33);
        om_play(0);
        run(2);
        check("stop", !om_playing);
    }
    {   /* everything at once, levels up: finite and inside full scale */
        int i, s;
        om_set(P_VOICE1, 100);
        om_set(P_VOICE2, 100);
        om_set(P_CHORD, 100);
        om_set(P_RHYVOL, 100);
        om_set(P_REVERB, 100);
        om_set(P_SPACE, 100);
        om_set(P_SUSTAIN, 100);
        om_gate(1);
        om_play(1);
        peak = 0.0f;
        for (i = 0; i < 8; i++)
            for (s = 0; s < OM_NSTR; s++) {
                om_strum(s);
                run(1);
            }
        run(44100 / 256 * 3);
        check("all at full: finite output", finite_ok);
        check("all at full: below full scale (the soft clip)", peak < 1.0f && peak > 0.3f);
        printf("  (peak %.2f)\n", (double)peak);
    }
    {   /* the plate: a tail that ends at the longest Space, and stays finite at full send */
        int b, i;
        double e0 = 0.0, e = 0.0;
        om_play(0);
        om_gate(0);
        run(1);                                        /* (om_init empties the queue) */
        om_init();
        om_set(P_REVERB, 100);
        om_set(P_SPACE, 100);
        om_set(P_SUSTAIN, 0);
        om_strum(8);
        for (b = 0; b < 44100 * 20 / 256; b++) {
            om_render(buf, 256, 4096);
            e = 0.0;
            for (i = 0; i < 512; i++)
                e += (double)buf[i] * (double)buf[i];
            if (b == 60)
                e0 = e;
        }
        check("plate at Space 100: the tail is 60 dB down within 20 s", e < e0 * 1e-6);
    }
    {   /* a chord change while a string rings, Strings at Ring (the default): it keeps its note; the next
         * pluck plays the new chord's */
        float e;
        om_init();
        om_set(P_SUSTAIN, 100);
        om_chord(0, CH_MAJ);
        om_voicing(0, CH_MAJ, 0, 0, h, c, &bass);
        om_strum(3);
        run(20);
        check("Ring, C: string 3 rings at C4", om_str_level[3] > 0.3f && str_on == h[3]);
        e = om_str_level[3];
        str_on = str_off = -1;
        om_chord(5, CH_MAJ);
        om_voicing(5, CH_MAJ, 0, 0, h, c, &bass);
        run(1);
        check("Ring, to F: string 3 keeps C4 (no note off, no note on)", str_off == -1 && str_on == -1);
        check("Ring, to F: the string goes on ringing", om_str_level[3] > 0.0f && om_str_level[3] <= e);
        check("Ring, to F: om_str_note is F's note, for the next pluck", om_str_note[3] == h[3] && h[3] != 60);
        memset(str_offs, 0, sizeof str_offs);
        om_strum(3);
        run(1);
        check("Ring, F: plucked again, it plays F's note (off C4)", str_offs[60] && str_on == h[3]);
    }
    {   /* a chord change while a string rings, Strings at Follow: it goes on at the new chord's note (the
         * OM-84's legato) */
        float e;
        om_init();
        om_strings(1);
        om_set(P_SUSTAIN, 100);
        om_chord(0, CH_MAJ);
        om_voicing(0, CH_MAJ, 0, 0, h, c, &bass);
        om_strum(3);
        run(20);
        check("Follow, C: string 3 rings at C4", om_str_level[3] > 0.3f && str_on == h[3]);
        e = om_str_level[3];
        om_chord(5, CH_MAJ);
        om_voicing(5, CH_MAJ, 0, 0, h, c, &bass);
        run(1);
        check("Follow, to F: string 3 now plays F's note (off C4, on F4)", str_off == 60 && str_on == h[3] && h[3] != 60);
        check("Follow, to F: the string goes on ringing, not plucked again", om_str_level[3] > 0.0f && om_str_level[3] <= e);
        check("Follow, to F: om_str_note follows", om_str_note[3] == h[3]);
        om_set(P_SUSTAIN, 0);
        run(44100 / 256);
        str_on = -1;
        om_chord(7, CH_MAJ);
        run(1);
        check("Follow: a string that has ended stays quiet on a chord change", str_on == -1 && om_str_level[3] == 0.0f);
    }
    check("MIDI out sent notes", midi_n > 100);
    om_set(P_MIDI, 0);
    run(1);
    midi_n = 0;
    om_strum(3);
    run(2);
    check("MIDI out off: nothing sent", midi_n == 0);
    /* the instruments: each tone of the keys and of the chord is a different sound, in tune, and about as loud as the
     * harp / the OM's chord it replaces. (A tone that only changed a quiet layer, as the first Harp tone did, fails the
     * difference test.) */
    {
        static float ref[44100], x[44100], caps[8][35280];
        int t, u, w, i, n = 35280, tolerant, ok_pitch = 1, ok_level = 1, ok_diff = 1, ok_alive = 1;
        const int string = 6;
        float f0, p0, rref, lref;
        om_init();
        om_set(P_SUSTAIN, 100);
        om_set(P_MIDI, 0);
        for (t = 0; t < 8; t++) {
            om_init();
            om_set(P_MIDI, 0);
            om_set(P_HTONE, t);
            run(1);
            om_strum(string);
            for (w = 0; w < n; w += 256) {
                om_render(buf, 256, 4096);
                for (i = 0; i < 256 && w + i < n; i++)
                    x[w + i] = (float)buf[2 * i] / 8388608.0f;
            }
            {
                float e = 0.0f, d = 0.0f;
                for (i = 0; i < n; i++) {
                    e += x[i] * x[i];
                    if (t)
                        d += (x[i] - ref[i]) * (x[i] - ref[i]);
                }
                if (t == 0) {
                    memcpy(ref, x, sizeof ref);
                    rref = sqrtf(e / (float)n);
                } else {
                    const float level = 20.0f * log10f(sqrtf(e / (float)n) / rref), diff = sqrtf(d / e);
                    ok_level &= level > -4.0f && level < 4.0f;
                    ok_diff &= diff > 0.6f;
                }
                ok_alive &= e > 1e-6f;
            }
            memcpy(caps[t], x, sizeof caps[t]);
            f0 = 440.0f * powf(2.0f, ((float)om_str_note[string] - 69.0f) / 12.0f);
            p0 = 44100.0f / f0;
            {   /* the pitch: the autocorrelation's best lag within 15% of the note's period */
                const int lo = (int)(p0 * 0.85f), hi = (int)(p0 * 1.15f) + 1, a0 = 4410, len = 2048;
                float best = -2.0f;
                int L, bestL = lo;
                for (L = lo; L <= hi; L++) {
                    float sxy = 0.0f, sxx = 0.0f, syy = 0.0f, v;
                    for (i = a0; i < a0 + len; i++) {
                        sxy += x[i] * x[i + L];
                        sxx += x[i] * x[i];
                        syy += x[i + L] * x[i + L];
                    }
                    v = sxy / sqrtf(sxx * syy + 1e-20f);
                    if (v > best) {
                        best = v;
                        bestL = L;
                    }
                }
                tolerant = fabsf((float)bestL - p0) / p0 < 0.03f;
                ok_pitch &= tolerant;
            }
        }
        check("keys tones: every tone is in tune with its note", ok_pitch);
        check("keys tones: every tone is within 4 dB of the harp's level", ok_level);
        check("keys tones: every tone is a different sound from the harp", ok_diff);
        for (t = 0; t < 8; t++)                                /* ... and from each other (the first Harp tone: 0.40) */
            for (u = t + 1; u < 8; u++) {
                float d = 0.0f, e = 0.0f;
                for (i = 0; i < n; i++) {
                    d += (caps[t][i] - caps[u][i]) * (caps[t][i] - caps[u][i]);
                    e += 0.5f * (caps[t][i] * caps[t][i] + caps[u][i] * caps[u][i]);
                }
                ok_diff &= sqrtf(d / e) > 0.6f;
            }
        check("keys tones: every two tones differ clearly from each other", ok_diff);
        ok_diff = 1;
        check("keys tones: every tone sounds", ok_alive);
        ok_level = ok_diff = ok_alive = 1;
        for (t = 0; t < 8; t++) {
            om_init();
            om_set(P_MIDI, 0);
            om_set(P_CTONE, t);
            run(1);
            om_chord(0, CH_MAJ);
            om_gate(1);
            for (w = 0; w < n; w += 256) {
                om_render(buf, 256, 4096);
                for (i = 0; i < 256 && w + i < n; i++)
                    x[w + i] = (float)buf[2 * i] / 8388608.0f;
            }
            {
                float e = 0.0f, d = 0.0f;
                for (i = 0; i < n; i++) {
                    e += x[i] * x[i];
                    if (t)
                        d += (x[i] - ref[i]) * (x[i] - ref[i]);
                }
                if (t == 0) {
                    memcpy(ref, x, sizeof ref);
                    lref = sqrtf(e / (float)n);
                } else {
                    const float level = 20.0f * log10f(sqrtf(e / (float)n) / lref), diff = sqrtf(d / e);
                    ok_level &= level > -4.0f && level < 4.0f;
                    ok_diff &= diff > 0.3f;
                }
                ok_alive &= e > 1e-6f;
            }
        }
        check("chord tones: every tone is within 4 dB of the OM's chord", ok_level);
        check("chord tones: every tone is a different sound from it", ok_diff);
        check("chord tones: every tone sounds", ok_alive);
    }

    /* the parts: chord and bass each Pattern, Hold or Off, each from its own rhythm; chord changes on the beat or bar */
    {
        enum { DRUMS = 11 /* Reggae */, BOSSA = 10, HOUSE = 16, BALLAD = 14, FUNK = 12 };
        const om_rhythm_t *rg = om_rhythm(DRUMS), *bo = om_rhythm(BOSSA), *ho = om_rhythm(HOUSE), *ba = om_rhythm(BALLAD);
        const int chord_own = 3 * 2 * starts(rg->chord, rg->len, rg->len), bass_own = 2 * starts(rg->bass, rg->len, rg->len),
                  hits_own = 2 * drum_hits(rg);
        uint8_t h0[OM_NSTR], h1[OM_NSTR], cc[OM_NCHORD], bs;
        float full;
        int i, ok;

        fresh(DRUMS);
        play_loops(DRUMS, 2);
        check("parts: Pattern plays the rhythm's own chord", n_chord == chord_own && chord_own > 0);
        check("parts: Pattern plays the rhythm's own bass", n_bass == bass_own && bass_own > 0);
        check("parts: the drums are the rhythm's own", n_hits == hits_own);

        fresh(DRUMS);
        om_set(P_CMODE, 1);
        render64(64);
        play_loops(DRUMS, 2);
        check("parts: chord Hold sounds the chord once and holds it", n_chord == 3 && n_chord_off == 0);
        check("parts: chord Hold leaves the bass and drums to the pattern", n_bass == bass_own && n_hits == hits_own);
        om_gate(0);
        render64(22050);                                                 /* (a chord fades over about 0.2 s) */
        check("parts: chord Hold lets go when the chord does", n_chord_off == 3);

        fresh(DRUMS);
        om_set(P_CMODE, 2);
        render64(64);
        play_loops(DRUMS, 2);
        check("parts: chord Off is silent, the bass and drums go on", n_chord == 0 && n_bass == bass_own && n_hits == hits_own);

        fresh(DRUMS);
        om_set(P_BMODE, 1);
        render64(64);
        play_loops(DRUMS, 2);
        check("parts: bass Hold sounds the bass once, the chord goes by pattern", n_bass == 1 && n_chord == chord_own);

        fresh(DRUMS);
        om_set(P_BMODE, 2);
        render64(64);
        play_loops(DRUMS, 2);
        check("parts: bass Off is silent, the chord goes by pattern", n_bass == 0 && n_chord == chord_own);

        fresh(DRUMS);
        om_set(P_CFROM, BOSSA + 1);
        render64(64);
        play_loops(DRUMS, 2);
        check("parts: Chord from Bossa plays Bossa's chord", n_chord == 3 * 2 * starts(bo->chord, bo->len, rg->len));
        check("parts: ... over Reggae's own bass and drums", n_bass == bass_own && n_hits == hits_own);

        fresh(DRUMS);
        om_set(P_BFROM, HOUSE + 1);
        render64(64);
        play_loops(DRUMS, 2);
        check("parts: Bass from House plays House's bass", n_bass == 2 * starts(ho->bass, ho->len, rg->len));
        check("parts: ... under Reggae's own chord and drums", n_chord == chord_own && n_hits == hits_own);

        fresh(DRUMS);
        om_set(P_CFROM, BALLAD + 1);       /* 24 steps against 32: repeated to fit, the drums' loop sets the bar */
        render64(64);
        play_loops(DRUMS, 2);
        check("parts: a shorter part is repeated to fit the drums' loop",
              n_chord == 3 * 2 * starts(ba->chord, ba->len, rg->len));

        fresh(DRUMS);
        om_set(P_ABC, 0);
        render64(64);
        play_loops(DRUMS, 2);
        check("parts: Auto bass off holds the chord and bass by hand (the OM's)", n_chord == 3 && n_bass == 1);

        /* a chord change while the rhythm plays: now, on the beat, on the bar */
        om_voicing(0, CH_MAJ, 0, 0, h0, cc, &bs);
        om_voicing(7, CH_MAJ, 0, 0, h1, cc, &bs);
        for (i = 0, ok = 0; i < OM_NSTR; i++)
            ok |= h0[i] != h1[i];
        check("change: the two chords differ (the test is meaningful)", ok);
        fresh(DRUMS);
        om_chord(0, CH_MAJ);
        om_play(1);
        om_gate(1);
        render64(step_samples() * 5 + step_samples() / 2);               /* step 5 */
        om_chord(7, CH_MAJ);
        render64(64);
        check("change: Now moves the strings to the new chord at once", om_str_note[3] == h1[3]);

        fresh(DRUMS);
        om_set(P_CHANGE, 1);
        render64(64);
        om_chord(0, CH_MAJ);
        om_play(1);
        om_gate(1);
        render64(step_samples() * 5 + step_samples() / 2);               /* step 5 */
        om_chord(7, CH_MAJ);
        render64(step_samples() * 2);                                    /* step 7: before the beat at step 8 */
        check("change: Beat waits for the next beat", om_str_note[3] == h0[3] && om_step < 8);
        render64(step_samples() * 2);                                    /* step 9 */
        check("change: ... and then changes", om_str_note[3] == h1[3]);

        fresh(DRUMS);
        om_set(P_CHANGE, 2);
        render64(64);
        om_chord(0, CH_MAJ);
        om_play(1);
        om_gate(1);
        render64(step_samples() * 10 + step_samples() / 2);              /* step 10 */
        om_chord(7, CH_MAJ);
        render64(step_samples() * 20);                                   /* step 30: before the bar at step 32 */
        check("change: Bar waits for the next bar", om_str_note[3] == h0[3] && om_step >= 28);
        render64(step_samples() * 3);                                    /* step 1 of the next bar */
        check("change: ... and then changes", om_str_note[3] == h1[3] && om_step < 4);

        fresh(DRUMS);
        om_set(P_CHANGE, 2);
        render64(64);
        om_chord(0, CH_MAJ);
        om_play(1);
        om_gate(1);
        render64(step_samples() * 10 + step_samples() / 2);
        om_chord(7, CH_MAJ);
        render64(step_samples());
        om_gate(0);
        render64(64);
        check("change: letting go of the chord takes a waiting change", om_str_note[3] == h1[3]);

        fresh(DRUMS);
        om_set(P_CHANGE, 2);
        render64(64);
        om_chord(0, CH_MAJ);
        om_chord(7, CH_MAJ);
        render64(64);
        check("change: with no rhythm playing a change is never made to wait", om_str_note[3] == h1[3]);

        /* swing: a hat on every step; with Swing 100 the steps alternate long and short, about 2 : 1 */
        for (i = 0; i < 2; i++) {
            long a = 0, b = 0, m = 0, n = 0;
            int k;
            fresh(FUNK);
            om_set(P_SWING, i ? 100 : 0);
            render64(64);
            reset_counts();
            om_play(1);
            om_gate(0);
            render64(step_samples() * 20);
            for (k = 0; k + 1 < n_hat && k < 16; k++) {
                if (k & 1)
                    b += hat_t[k + 1] - hat_t[k], n++;
                else
                    a += hat_t[k + 1] - hat_t[k], m++;
            }
            if (i == 0) {
                const float ratio = (float)a / (float)m / ((float)b / (float)n);
                check("swing: 0 keeps the steps even", ratio > 0.95f && ratio < 1.05f);
            } else {
                const float ratio = (float)a / (float)m / ((float)b / (float)n);
                check("swing: 100 makes a long step then a short one, about 2 : 1", ratio > 1.8f && ratio < 2.2f);
            }
        }

        /* the drums' levels: with the other three at 0 only that drum is heard, and at 0 it is silent too */
        fresh(HOUSE);
        om_play(1);
        full = render_rms(44100);
        check("mix: the drums sound", full > 0.001f);
        {
            static const int vol[4] = {P_DLK, P_DLS, P_DLH, P_DLP};
            static const int rhythm[4] = {FUNK, FUNK, FUNK, 23 /* Rumba: claves */};
            static const char *const nm[4] = {"Kick", "Snare", "Hat", "Perc"};
            char msg[80];
            int v, w;
            for (v = 0; v < 4; v++) {
                float alone, off;
                fresh(rhythm[v]);
                for (w = 0; w < 4; w++)
                    om_set(vol[w], w == v ? 100 : 0);
                render64(64);
                om_play(1);
                alone = render_rms(44100);
                fresh(rhythm[v]);
                for (w = 0; w < 4; w++)
                    om_set(vol[w], 0);
                render64(64);
                om_play(1);
                off = render_rms(44100);
                snprintf(msg, sizeof msg, "mix: %s vol alone is heard, and silent at 0", nm[v]);
                check(msg, alone > 1e-4f && off < 1e-6f);
            }
        }
    }

    /* quantise and scale lock */
    {
        long t0, d;
        int q, k, ok;
        uint8_t h0[OM_NSTR], cc[OM_NCHORD], bs;
        const long st = step_samples();
        /* a strum 5.3 steps in waits for the next 1/16 (step 6), 1/8 (step 6), 1/4 (step 8) */
        for (q = 1; q <= 3; q++) {
            const int want = q == 3 ? 8 : 6;
            fresh(12);
            om_set(P_QUANT, q);
            render64(64);
            reset_counts();
            t0 = t_now;
            om_play(1);
            render64(st * 5 + st * 3 / 10);
            om_strum(4);
            render64(st * 4);
            d = n_str ? str_t[0] - t0 : -1;
            check(q == 1 ? "quantize: 1/16 holds a strum until the next step"
                         : q == 2 ? "quantize: 1/8 holds a strum until the next eighth"
                                  : "quantize: 1/4 holds a strum until the next beat",
                  n_str == 1 && d > st * want - 130 && d < st * want + 130);
        }
        /* a gesture keeps its spacing: three strings 40 ms apart sound 40 ms apart */
        fresh(12);
        om_set(P_QUANT, 3);
        render64(64);
        reset_counts();
        om_play(1);
        render64(st * 5 + st * 3 / 10);
        om_strum(2);
        render64(1764);
        om_strum(3);
        render64(1764);
        om_strum(4);
        render64(st * 5);
        check("quantize: a gesture's strings keep their spacing",
              n_str == 3 && str_t[1] - str_t[0] > 1764 - 130 && str_t[1] - str_t[0] < 1764 + 130 &&
                  str_t[2] - str_t[1] > 1764 - 130 && str_t[2] - str_t[1] < 1764 + 130);
        /* off, or no rhythm: at once */
        fresh(12);
        om_set(P_QUANT, 0);
        render64(64);
        reset_counts();
        om_play(1);
        render64(st * 5 + st * 3 / 10);
        t0 = t_now;
        om_strum(4);
        render64(512);
        check("quantize: Off sounds a strum at once", n_str == 1 && str_t[0] - t0 < 130);
        fresh(12);
        om_set(P_QUANT, 3);
        render64(64);
        reset_counts();
        t0 = t_now;
        om_strum(4);
        render64(512);
        check("quantize: with no rhythm playing a strum sounds at once", n_str == 1 && str_t[0] - t0 < 130);
        fresh(12);
        om_set(P_QUANT, 3);
        render64(64);
        reset_counts();
        om_play(1);
        render64(st * 5 + st * 3 / 10);
        om_strum(4);
        om_play(0);
        render64(256);
        check("quantize: stopping the rhythm lets a waiting strum go", n_str == 1);

        /* scale lock: the plate plays the scale; fixed or following the chord; off gives the chord back */
        fresh(12);
        om_chord(0, CH_MAJ);
        render64(64);
        om_voicing(0, CH_MAJ, 0, 0, h0, cc, &bs);
        om_set(P_SCALE, 3);                                  /* major pentatonic on the chord's root, C */
        render64(64);
        for (k = 0, ok = 1; k < OM_NSTR; k++) {
            const int pc = om_str_note[k] % 12;
            ok &= pc == 0 || pc == 2 || pc == 4 || pc == 7 || pc == 9;
            if (k) ok &= om_str_note[k] > om_str_note[k - 1];
        }
        check("scale: Maj pent plays only its five notes, rising", ok);
        check("scale: a pentatonic repeats each octave", om_str_note[5] - om_str_note[0] == 12 && om_str_note[0] % 12 == 0);
        om_chord(7, CH_MAJ);
        render64(64);
        check("scale: with Key on Chord, a new chord moves the key", om_str_note[0] % 12 == 7);
        om_set(P_SKEY, 10);                                  /* fixed on A */
        om_set(P_SCALE, 4);                                  /* minor pentatonic: A C D E G */
        render64(64);
        for (k = 0, ok = 1; k < OM_NSTR; k++) {
            const int pc = om_str_note[k] % 12;
            ok &= pc == 9 || pc == 0 || pc == 2 || pc == 4 || pc == 7;
        }
        check("scale: a fixed Key A with Min pent plays A C D E G", ok && om_str_note[0] % 12 == 9);
        om_chord(2, CH_MIN);
        render64(64);
        check("scale: a fixed key ignores chord changes", om_str_note[0] % 12 == 9);
        om_set(P_SCALE, 1);
        render64(64);
        check("scale: Major has seven notes to the octave", om_str_note[7] - om_str_note[0] == 12);
        om_set(P_SCALE, 0);
        om_chord(0, CH_MAJ);
        render64(64);
        for (k = 0, ok = 1; k < OM_NSTR; k++)
            ok &= om_str_note[k] == h0[k];
        check("scale: Chord gives the chord's own notes back", ok);
    }

    /* the chord loop, and the user's drum patterns */
    {
        enum { POLKA = 13, BOSSA = 10 };
        const long st = step_samples();
        uint8_t hc[OM_NSTR], hg[OM_NSTR], cc[OM_NCHORD], bs, ev[OM_PROG_MAX][3];
        int len, n, k, ok;
        char nm[16];

        om_voicing(0, CH_MAJ, 0, 0, hc, cc, &bs);
        om_voicing(7, CH_MAJ, 0, 0, hg, cc, &bs);
        fresh(POLKA);
        om_set(P_PBARS, 1);                       /* one bar: 4 beats, 16 steps */
        om_set(P_PROG, 1);                        /* Rec: waits for the rhythm's first step */
        render64(64);
        check("loop: Rec waits for the rhythm", om_prog_state == 1);
        om_play(1);
        render64(st / 2);                         /* step 0: recording */
        check("loop: recording starts on the rhythm's first step", om_prog_state == 2);
        om_chord(0, CH_MAJ);                      /* C on beat 0 */
        om_gate(1);
        render64(st * 7 + st / 2);                /* step 7: the second half of beat 1 */
        om_chord(7, CH_MAJ);                      /* G: counts as beat 2 */
        render64(st * 4);
        om_gate(0);
        render64(st * 6);                         /* past the loop's end (step 16) */
        check("loop: a full loop plays itself back", om_prog_state == 4 && om_prog_auto == 1);
        n = om_prog_get(ev, &len);
        check("loop: it recorded two chords over four beats", n == 2 && len == 4);
        check("loop: ... C on beat 0 and G on beat 2 (the late press rounds to the next beat)",
              ev[0][0] == 0 && ev[0][1] == 0 && ev[1][0] == 2 && ev[1][1] == 7);
        /* now playing with no key held: find the loop's start, then check each beat's chord */
        fresh(POLKA);
        om_set(P_PBARS, 1);
        om_prog_load((const uint8_t(*)[3])ev, n, len);
        om_set(P_PROG, 2);
        render64(64);
        check("loop: Play waits for the rhythm", om_prog_state == 3);
        reset_counts();
        om_play(1);
        render64(st / 2);                         /* step 0 */
        check("loop: playing begins on the first step, with the first chord", om_prog_state == 4 && om_str_note[3] == hc[3]);
        render64(st * 5);                         /* step 5: beat 1 */
        ok = om_str_note[3] == hc[3];
        render64(st * 4);                         /* step 9: beat 2 */
        ok &= om_str_note[3] == hg[3];
        render64(st * 4);                         /* step 13: beat 3 */
        ok &= om_str_note[3] == hg[3];
        render64(st * 4);                         /* step 17 = 1: the loop came round: C again */
        ok &= om_str_note[3] == hc[3];
        check("loop: each beat has its chord, and the loop repeats", ok);
        check("loop: the chord sounds with no key held (the rhythm's chord part plays)", n_chord > 0);
        om_play(0);
        render64(st);
        check("loop: stopping the rhythm leaves the loop waiting", om_prog_state == 3);
        om_play(1);
        render64(st / 2);
        check("loop: ... and it starts again from the top", om_prog_state == 4 && om_prog_beat == 0);
        om_set(P_PROG, 0);
        render64(64);
        check("loop: Off stops it", om_prog_state == 0);
        /* nothing recorded: no loop */
        fresh(POLKA);
        om_set(P_PBARS, 1);
        om_set(P_PROG, 1);
        render64(64);
        om_play(1);
        render64(st * 20);
        check("loop: a loop recorded with no chord is not played", om_prog_state == 0 && om_prog_auto == 2);

        /* the user's patterns */
        om_user(0)->len = 16;
        memset(om_user(0)->drum, 0, 32);
        om_user(0)->drum[0] = 1;                  /* kick */
        om_user(0)->drum[4] = 16;                 /* snare */
        om_user(0)->drum[8] = 1 | 4;              /* kick and hat */
        fresh(0);
        om_set(P_RHYTHM, 26);
        render64(64);
        om_param_text(P_RHYTHM, 26, nm);
        check("user: the Rhythm knob reaches User 1 and User 2", om_param_info(P_RHYTHM)->hi == 27 && !strcmp(nm, "User 1"));
        play_loops(26, 2);
        check("user: it plays exactly the steps set (2 loops of 16 steps)", n_hits == 2 * 4);
        k = om_rhythm(26)->len;
        check("user: its length is its own", k == 16);
        fresh(0);
        om_set(P_RHYTHM, 26);
        om_set(P_CFROM, BOSSA + 1);               /* user drums, Bossa's chord part */
        render64(64);
        play_loops(26, 2);
        check("user: another rhythm can supply its chord part",
              n_chord == 3 * 2 * starts(om_rhythm(BOSSA)->chord, om_rhythm(BOSSA)->len, 16));
        fresh(0);
        om_drum(0);                               /* slot 0: the kick */
        check("user: a drum can be sounded to audition it", render_rms(8192) > 1e-4f);
    }

    /* the fill: every 2nd, 4th or 8th loop ends in a snare roll */
    {
        enum { POLKA = 13 };
        const om_rhythm_t *pk = om_rhythm(POLKA);
        int k, base = 0, extra = 0;
        for (k = 0; k < pk->len; k++)
            base += pk->drum[k] >> 4 & 1;
        for (k = pk->len - 4; k < pk->len; k++)
            extra += !(pk->drum[k] >> 4 & 1);            /* the roll adds a snare only where there is none */
        fresh(POLKA);
        play_loops(POLKA, 4);
        check("fill: Off leaves the snare alone", n_snare == 4 * base);
        fresh(POLKA);
        om_set(P_FILL, 1);
        render64(64);
        play_loops(POLKA, 4);
        check("fill: Every 2 rolls the last beat of loops 2 and 4", n_snare == 4 * base + 2 * extra);
        fresh(POLKA);
        om_set(P_FILL, 2);
        render64(64);
        play_loops(POLKA, 4);
        check("fill: Every 4 rolls the last beat of loop 4 only", n_snare == 4 * base + extra);
        fresh(POLKA);
        om_set(P_FILL, 3);
        render64(64);
        play_loops(POLKA, 4);
        check("fill: Every 8 has not come yet after 4 loops", n_snare == 4 * base);
        reset_counts();
        render64((long)4 * pk->len * step_samples());          /* on, loops 5 to 8 */
        check("fill: ... and has by the 8th loop", n_snare == 4 * base + extra);
    }
    printf("%s\n", bad ? "OMNI TEST FAILED" : "omni test passed");
    return bad != 0;
}
