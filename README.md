# FoMni for the M-VAVE FM-1

FoMni turns your M-VAVE FM-1 into a chord harp, inspired by the Suzuki Omnichord. The 16 white
keys are the strum plate: run a finger across them and they ring out the chord. The 11 black keys
are the chord buttons. Under the strings, an organ-like chord and a bass hold the harmony, and the
OM-84's ten rhythms, and sixteen more of FoMni's own, can play them in time (auto bass sync).

It's meant to be simple. There's one screen with four knobs a page, and no patterns to program.

[![FoMni running on the FM-1 (watch on YouTube)](https://img.youtube.com/vi/pahaM6nzucE/maxresdefault.jpg)](https://www.youtube.com/watch?v=pahaM6nzucE)

![FoMni's screen: a C chord strummed](docs/img/screen-strum.png) ![A minor held](docs/img/screen-chord.png) ![The rhythm page](docs/img/screen-rhythm.png)

- **Try it in your browser** (no FM-1 needed): <https://charlesvestal.github.io/fm1-fomni/emu/>
- **Install it** (Chrome or Edge, with the FM-1 plugged in): <https://charlesvestal.github.io/fm1-fomni/install/>
- **Download the firmware file**: [releases](https://github.com/charlesvestal/fm1-fomni/releases)

Install at your own risk, though it's hard to get stuck. The web installer can always put M-VAVE's
firmware back, and an FM-1 that keeps crashing starts in a safe mode.

## Playing

| | |
|---|---|
| White keys | The strum plate. Each key plucks one string of the chord. As on the Omnichord, each group of three keys is root, third and fifth, five groups up, folded into an F#–F window, with one more root on top. Strings that are still ringing keep their notes when you change chords. To have them move to the new chord's notes, as on the Omnichord, set Strings to Follow on the Setup page. |
| Black keys | The chord buttons, F C G, Dm Am, Em G7 E7, D7 Bb and A7 at first. Hold **ENV** for the minor, **LFO** for the 7th, or both for the m7, like the Omnichord's three rows. |
| PLAY | Starts and stops the rhythm. |
| REC | Turns on SYNC START, so the rhythm waits for your first chord. |
| ARP | Turns on CHORD HOLD, so the chord keeps playing after you let go. Press the same chord button again to stop it. |
| OCT− / OCT+ | Move the strum plate down or up an octave. |
| SELECT | Sets the tempo. |
| ALGORITHM | Picks the rhythm. |
| PRESETS | Transposes, from −6 to +6. |
| KNOB 1–4 | Set the four values on the screen. The pages below list them. |
| SAVE | Saves your chords and settings. Until you save, a dot at the top of the screen shows there are changes, and switching off goes back to what you saved last. |

### The pages

Each page puts four values on KNOB 1–4. Press EDIT to step through the pages, press SEQ again to step through the rhythm and drum pages (Rhythm, Kit, Perc),
or press FX again to step through the four sound pages.

- The Play page (**HOME**) has Voice 1, Voice 2, Sustain and Chord level.
- The Rhythm page (**SEQ**) has Rhythm, Tempo, Drums level and Auto bass. With Auto bass on, the bass and chord
  play in time with the rhythm.
- The Sound page (**FX**) has Reverb, how much of the strings go to the reverb; Space, the plate's size; Width; and
  Chord rev, how much of the chord and bass go to the reverb. The drums stay dry.
- The Synth page (**FX**, pressed twice) has Cutoff, a low-pass filter over the harp, chord and bass (100 is Open,
  and the filter is off); Reso, its resonance; Attack, how slowly the strings and chord swell in (it's subtle below
  the bass isn't affected); and Release, how long the chord and bass take to let go (50 is the OM-84's).
- The Voices page (**FX**, pressed three times) chooses the instrument of the keys, of the chord and of the bass.
  **Harp tone** is the sound of the strum plate: Harp (the OM-84's shimmering harp), E-Piano (an FM electric piano
  whose bark fades as it rings), Organ (drawbar harmonics with a key click), Nylon and Steel (plucked guitar strings
  that darken as they ring, Steel brighter and doubled), Clav (a quick, bright clavinet), Vibes (an FM bell) and Sine.
  An instrument replaces the whole harp sound, and Voice 1 and Voice 2 together set its level. **Chord tone** is the
  same idea for the chord: Organ (the OM-84's own), E-Piano, Drawbar, Nylon, Steel, Clav, Vibes and Pad; a guitar,
  clav or vibes chord dies away like a strum while a key is held, an e-piano settles, an organ holds. **Bass tone** is
  Bass (the OM-84's own), Sine, Tri, Saw or Square. KNOB 4 is Vibrato, a 5.5 Hz pitch wobble on all three. The Synth
  and Keys pages' filter, Attack and Release work on these instruments too. The instruments are small models (FM,
  drawbars, a spectrum that dulls over time), not recordings.
- The Kit page (**SEQ**, pressed twice) picks the drum sounds. Kit chooses a whole set at once (OM-84, 808, Rock,
  Club, Latin, Brush); Kick, Snare and Hat then change one sound each, and the Kit reads Custom. The Perc page
  (**SEQ** three times) has Perc 1 (the claves slot: Claves, Rim, Cowbell, Tom, Block), Perc 2 (the ride slot: Ride,
  Open hat, Crash, Tamb), and Drum tune (+-12 semitones) and Drum decay (50 is as designed; lower is shorter, higher
  longer) for all the drums. Every slot's first choice is the OM-84's own sample; the others are synthesised in the
  firmware. On the OM-84's samples tuning changes the speed (so the length too), and Drum decay can only shorten them.
  The rhythms are unchanged: they play whichever sounds are chosen, and a new sound is sent as its own General MIDI
  note (a clap as 39, a cowbell as 56, and so on).
- Three more rhythm pages follow Perc as you keep pressing **SEQ** (it wraps back to Rhythm).
  **Mix** sets each drum's level (Kick, Snare, Hat, and Perc for both percussion slots).
  **Parts** mixes and matches: Rhythm is the drums, Chord from and Bass from take the chord and bass parts from any
  other rhythm (Same follows the drums), and Auto bass turns the parts on or off as before. A part from a shorter
  rhythm repeats, and from a longer one is cut, to fit the drums' loop.
  **Lanes** unlatches the chord and bass from the pattern: Chord part and Bass part are Pattern (the rhythm's own),
  Hold (sounds as long as you hold the chord, like with Auto bass off) or Off. Change says when a new chord takes
  effect while the rhythm plays: Now, on the next beat, or on the next bar. Swing delays every second step, up to a
  triplet shuffle (2 : 1). With Auto bass off both parts are Hold, as on the OM-84.
- **HOME** pressed again steps through two more playing pages, and wraps back to Play.
  **Plate** is about the strum keys. Scale makes them play a scale instead of the chord's notes (Major, Minor, Maj pent,
  Min pent, Blues, Dorian, Mixo), rising from the key's note across the 16 keys. Key says which note that is: Chord
  follows the chord you play (so the chord buttons change the key), or fix it to C to B to solo over changing chords.
  **Tap OCT- and OCT+ together** to switch the scale off (back to the chord's notes) and on again, at the scale you had.
  Quantize holds a strum until the next 1/16, 1/8 or 1/4 note while the rhythm plays (not when it is stopped); the
  strings of one strum keep their spacing, so a glissando stays a glissando. It can only delay, never play early, so
  a strum just after the beat waits for the next one. Octave is the same as on the Chords page.
  **Loop** is a chord loop. Set Bars (1 to 8), then Chord loop to Rec: when the rhythm next starts its pattern over, it
  records the chords you play, each landing on the nearest beat (the second half of a beat counts for the next). When
  the bars are full it plays them back by itself, with no key held (the rhythm's chord and bass parts follow), and the
  knob moves to Play. Rec again to record over it; Off stops it. Stopping the rhythm leaves it waiting to start again
  from the top. Fill, on this page too, ends every 2nd, 4th or 8th loop of the rhythm with a snare roll.
- The step editor is the page after Lanes (**SEQ** pressed seven times). The rhythm list ends with two patterns of
  your own, User 1 and User 2, which hold drums only (play their chord and bass from another rhythm on the Parts page).
  On the editor, **Pattern** picks which (and plays it), **Drum** picks the row (Kick, Perc 1, Hat, Perc 2, Snare),
  **Steps** shows the first or second 16, and the 16 string keys turn that drum on or off at that step (turning one on
  plays the drum). **Copy from** starts the pattern as a copy of any rhythm's drums. **ENV** tapped here cycles its
  length (16, 24 or 32 steps) and **LFO** clears it. SAVE keeps them with the project, and the chord loop too.
- The Keys page (**FX**, pressed four times)
- The Keys page (**FX**, pressed four times) shapes the strum plate alone, leaving the chord and bass as they are:
  Key cutoff and Key reso (a low-pass for the strings), Key attack (how slowly they swell in) and Key vib (vibrato
  added to the strings). These add to the Synth and Voices pages' settings.
- On the Chords page (**SEL**), you can change the chord on any black key. Press the key, then turn Root (KNOB 1)
  and Type (KNOB 2). KNOB 3 and 4 set Transpose and Octave.
- The Setup page (**GLO**) has Tune, MIDI out, Lights and Strings. With Lights on, the keys light up and the unlit
  buttons glow dimly so you can find them. With Keys, only the keys light. Off turns the lights off. Strings sets
  what ringing strings do when you change chords. With Ring, they keep their notes. With Follow, they move to the
  new chord's notes and keep ringing, as on the Omnichord.

The extra rhythms are Bossa, Reggae, Funk, Polka, Ballad (6/8), Half-time, House, Hip-hop, Punk, Ska, Shuffle (12/8),
Breakbeat, Cha-cha, Rumba, Soul and Rock 3.

**ENV** and **LFO** have a second job. Held while you press a chord button they still make the minor and the 7th, as
above. Tapped on their own, ENV steps the keys' envelope through Pluck, Soft, Swell and Short (it sets Key attack and
Sustain; turn the knobs afterwards to taste), and LFO turns vibrato off, and back on at the depth it had (40 the first
time). At their default settings
(every Cutoff Open, every Reso, Attack and Vibrato 0, Release 50, the first tone of each, the OM-84's drum samples, Drum tune 0 and Drum decay 50) the sound is the OM-84's. Projects
saved by earlier versions still load.

**Voice 1** is the Omnichord's shimmering harp, and **Voice 2** is its plain one. Mix them, and
set how long the strings ring with **Sustain**.

### MIDI

MIDI comes in over USB and the TRS jack, and goes out over USB. The FM-1's jack is input only.

- Notes coming in on channel 1 pluck the nearest string.
- Play a chord on a keyboard on channel 2, and it becomes the chord, as if you'd pressed a black key.
- Notes on channel 3 work like the FM-1's own keys, from F3 to G5: a white key's note plucks its string, and a black
  key's note holds its chord button until the note ends. A foot controller can change the chords this way.
- When MIDI clock comes in, the rhythm follows it, along with start and stop. The screen shows EXT for the tempo.
- MIDI out is on by default, and you can turn it off on the Setup page. The strings go out on channel 1, the
  chord on 2, the bass on 3 and the drums on 10. When the rhythm runs on its own tempo, FoMni also sends clock,
  start and stop.

The drums on channel 10:

| Sound | Note |
|---|---|
| Bass drum | 36 |
| Snare | 38 |
| Closed hat | 42 |
| Ride | 51 |
| Claves | 75 |

### Screen reader

FoMni-1 tells [FM-1 Screen Reader](https://charlesvestal.github.io/fm1-reader/) what its screen shows, over
USB. You'll hear the page and its knobs, a knob's value as you turn it, the chord you play, play and stop, and
what each button did. Open the page in Chrome with the FM-1 plugged in. It speaks with its own voice, or hands
the text to your computer's screen reader.

## Building and testing

The toolchain is the same as X0X's (see [BUILDING.md](BUILDING.md)):

```
tests/run_tests.sh      # the instrument, the platform pieces, the app in a simulator
./build.sh              # build/omni.fwsc
python3 tools/fm1_install.py build/omni.fwsc     # install it over USB
```

`build/host/omni_host SCRIPT OUTDIR` runs the whole app on a computer from a script
(`tests/scenarios/*.omni`), with audio and screenshots coming out. `web/emu/build.sh` builds the
same code for the browser.

## Credits

FoMni's extra rhythms and waves are generated by `tools/gen_extra.py` into `firmware/src/dsp/om_extra.h`.

The OM-84's rhythms, waves, drum sounds and envelope shapes come from
[Chordian](https://github.com/Jan125/pb.chordian), Jan125's OM-84 emulator (CC0). The platform
(hardware layer, USB, update loader, storage, installer) is
[Felucca](https://github.com/hugelton/Felucca)'s by Leo Kuroshita (Hügelton Instruments), by way of
[X0X](https://github.com/charlesvestal/fm1-x0x). GPL-3.0-only; see [LICENSING.md](LICENSING.md).

Omnichord is a trademark of Suzuki. FoMni isn't affiliated with or endorsed by Suzuki, M-VAVE or
Hügelton Instruments.
