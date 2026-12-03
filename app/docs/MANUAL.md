# User guide

Bubble Gardens turns the M-VAVE FM-1 into a wild, generative, modular-style synth. It is one voice built like a small
modular: four oscillators patched into each other with cables, one filter, one envelope, six LFOs and two
sequencers. Press REC and it re-patches itself: new oscillators, new cables, new sequences, so every roll is a
different instrument playing a different piece. It is made to play with
[Expectation Reality](https://TheGrizard.github.io/Expectation-Reality/): the drums take the low end and the hits,
the garden the bubbling, tangled tones around and above them.

## Contents

1. Quick reference
2. Installing
3. The first five minutes
4. The screen
5. How the voice is patched
6. The oscillators
7. The cables and the LFOs: the matrix
8. The sequencers
9. The filter and the envelope
10. Effects
11. The macros and MOTION
12. Personality, key and tempo
13. The keys
14. Saving your patches
15. Playing with Expectation Reality
16. MIDI, sync and recording
17. Bluetooth MIDI
18. When something's not right

---

## 1. Quick reference

| Control | What it does |
|---|---|
| K1 to K4 at home | the four oscillators' levels: A, B, C, D |
| HOME held + K1 to K4 | the four oscillators' octaves |
| HOME tapped at home | the FM-1's health: CPU, drops, saving |
| HOME elsewhere | back home |
| REC | a new patch: new oscillators, cables, LFOs, sequences and key, at the next two-bar line |
| REC held | new sequencers on the same instrument |
| SEL held + REC | a new instrument playing the same sequences |
| HOME held + REC | the cables and LFOs rewired |
| HOME held + OCT- / OCT+ | back and forward through the patches REC replaced |
| OCT- / OCT+ | the keys' octave |
| SAVE | keep the patch |
| ALGORITHM knob | step through saved patches |
| PLAY | stop and start |
| SEL, or SELECT knob | choose the oscillator (on the MATRIX page: the slot) |
| PRESET knob | the chosen oscillator's type |
| EDIT, again | OSCILLATOR, TUNING |
| SEQ, again, again, again, again | SEQUENCER 1, SEQ 1 PLAYS, SEQUENCER 2, SEQ 2 PLAYS, LANES |
| ENV, again | ENVELOPE, FILTER |
| FX | EFFECTS |
| LFO, again, again | MATRIX, LFOS, MOTION |
| GLO, twice, three, four times | MACROS, PERSONALITY, VISUALS, SCALE |
| ARP, twice, three, four times | MIDI, CHANNELS, USB AUDIO, BLUETOOTH |
| white keys | play the voice in the scale |
| black keys | randomisers (section 13) |
| HOME held + the bottom four white keys | mute and unmute A, B, C, D |

## 2. Installing

You need a computer with **Chrome or Edge** and a USB cable for the FM-1.

1. Open the [installer](../install/) and plug the FM-1 in.
2. Follow the page: it finds the FM-1, checks it, and installs.
3. When it restarts, Bubble Gardens plays.

To go back to the original firmware, or to After Images or Expectation Reality, install that the same way. Each
firmware keeps its own settings.

## 3. The first five minutes

1. **Listen.** It starts playing a patch. Turn **K1 to K4** for the four oscillators' levels.
2. **Hold HOME and turn K1 to K4**: each oscillator up or down an octave. Lower ones growl into the others; higher
   ones sparkle and bite.
3. **Press REC.** At the next two-bar line a new instrument comes in, playing a new piece. Press it a few times: some
   rolls are gentle, a cable or two; some are tangled and alien.
4. **Hold REC** for a second: the same instrument plays new sequences. **Hold SEL and press REC**: the same sequences
   on a new instrument.
5. **Press GLO** and turn **K4 (DRIFT)** up: the patch comes loose, pitches wobbling, the cables tangling and
   untangling by themselves.
6. **Press LFO** to see the patch: the four oscillators round the filter, the cables between them.
7. **Play the white keys**: the whole voice, in the scale.
8. **SAVE** a patch you like. Stop with **PLAY** before switching off, and wait a few seconds: it keeps your settings.

## 4. The screen

![Home: the matrix](img/home.png)

At home the whole screen is a **matrix of coloured lines**: a grid of shapes, each drawn in lines and joined to its
neighbours, in the four oscillators' colours (A, B, C, D). Each shape morphs between a circle and a square (and
turns into a diamond), swells with its oscillator's sound until it overlaps its neighbours, and mutates now and then
into another shape. Every note splits a cell into smaller shapes, and those again, a fractal, which merge back as the
sound dies away. REC lays the grid out anew in a new palette, from Expectation Reality's deck of sixteen.

VISUALS (GLO three times): **STYLE** MATRIX, or PATCH (the patch itself, as on the MATRIX page); **SPEED** (how fast
the shapes mutate); **BRIGHT**.

On the other pages the top shows the patch's name, its tempo and four lights (the oscillators, as they sound), and in
the top right corner a square that flashes on every beat. The bottom shows the page's four settings: the one you turn
last shows big.

## 5. How the voice is patched

Bubble Gardens is one voice, wired as a small modular synth:

- **Four oscillators**, A, B, C and D, each one of twelve types. They run all the time.
- **Cables**: up to six, each carrying one oscillator's sound into another's input at audio rate (or into its own:
  feedback), or into the filter. Every roll chains them so they interact: one into the next's pitch, often back
  again, across into a third.
- **Their mix** (each at its LEVEL and PAN) goes through **one filter**, low-pass and high-pass, and **one envelope**:
  every note from either sequencer, and every key you play, opens it.
- **The output's effects**: drive, lo-fi, compression.
- **Six LFOs** and the sequencers' **lanes** move the oscillators, the filter, the pans and the levels.

An oscillator turned to level 0 (HID on the home levels) is a **hidden modulator**: you don't hear it, only what it
does to the others through its cables. The roll deals one now and then.

## 6. The oscillators

![OSCILLATOR](img/osc.png)

Choose the oscillator with **SEL** or the SELECT knob, then:

**EDIT: OSCILLATOR**: TYPE · SHAPE · RATIO · DRIVE.

- **TYPE** (also the PRESET knob, from any page):

| Type | What it is | SHAPE turns it |
|---|---|---|
| ANALOG | a saw turning into a pulse, its width moving (PWM) | saw, square, thin pulse |
| SINE | a sine, fed back on itself | pure to edged |
| FOLD | a sine through a wavefolder | the folds |
| FM | two operators, the index falling with the note | the index |
| SYNC | a saw hard-synced to its own pitch | the slave's pitch |
| NOISE | noise rung through a resonance at the note | hiss to whistle |
| STRING | a plucked string (Karplus-Strong) | dull and short to bright and long |
| PING | a resonant filter struck at each note | how long it rings |
| SUB | a square and a sine an octave down | square to sine |
| BUBBLE | a sine whose pitch blips at each note | down to up |
| VOICE | a pulse through two formants | the vowel |
| BITS | a crushed square or saw | the sample rate down |

- **RATIO**: its pitch against the note: 1:1, octaves (2:1, 1:2), 3:1, 4:1, a fifth (3:2), a fourth, a third, a
  seventh, and three inharmonic ones (1.41, 2.76, 3.53) for clangs and bells, mostly on modulators.
- **DRIVE**: its own saturation, before the mix.

**EDIT again: TUNING**: OCTAVE (-2 to +2; also HOME held + its knob) · GLIDE · PAN · LEVEL.

## 7. The cables and the LFOs: the matrix

![MATRIX](img/matrix.png)

**LFO: MATRIX** shows the patch: the four oscillators round the filter (F), each cable a curve in its source's
colour, brighter as it bites. The knobs: **SLOT** (also the SELECT knob), **FROM**, **TO**, **AMOUNT**. The chosen
slot is drawn white.

- **Slots 1 to 6 are the cables.** FROM: OFF, or the oscillator it carries (A to D). TO: another oscillator's input,
  or its own:
  - **FM**: its frequency pushed (FM, the classic growl and clang);
  - **PM**: its phase pushed (cleaner, glassier FM);
  - **SHAPE**: its timbre swept at audio rate;
  - **RING**: its level multiplied (ring modulation; AM at lower amounts);
  - **SYNC**: its phase reset at each cycle of the source (the struck types struck again);
  - or the **LOW-PASS** or **HIGH-PASS** cutoff, at audio rate.
  AMOUNT: how deep. A cable into its own oscillator is feedback, held back from running away.
- **Slots 7 to 12 are the six LFOs.** FROM shows its shape; TO any oscillator's FM, PM, SHAPE, RING or SYNC, the
  LOW-PASS, HIGH-PASS or RESONANCE, an oscillator's PAN or LEVEL; AMOUNT its depth. An LFO into a pitch moves it in
  the scale's notes (RANDOM and SQUARE) or drifts it (the smooth shapes; growls at audio rates).

**LFO again: LFOS**: LFO (which, 1 to 6) · SHAPE · RATE.

- **SHAPE**: SINE, TRIANGLE, RAMP, SAW, SQUARE, RANDOM (sample and hold) or SMOOTH (random wander). The rolls favour
  RANDOM and SMOOTH.
- **RATE**: tied to the tempo (4 BARS down to 1/16T, in phase with the bars, and with Expectation Reality on the same
  clock) or free (0.05 Hz up to 110 Hz, into audio rates for chaos).

## 8. The sequencers

![SEQUENCER 1](img/seq1.png)

Two sequencers, each on a length and rate of its own, so they drift against each other (polymeters) and meet again.
Each is patched to two of the oscillators, dealt at random; every note from either opens the envelope.

**SEQ: SEQUENCER 1** (and SEQ three times, SEQUENCER 2): TYPE · LENGTH · RATE · DENSITY.

- **TYPE**: After Images' eleven: EUCLID, TURING, MARKOV, LORENZ, BOUNCE (bouncing balls), ORBITS, LIFE, CHIMES,
  PHASE, DRUNK (a random walk), MELODY; and six wilder ones: **ACID** (a 303's line: slides, accents, octave jumps),
  **ARP** (the scale's chord, up, down, inwards or scattered), **PROB** (every step a note with its own chance),
  **RATCHET** (notes rolled into bursts), **GLITCH** (a cell stuttered and thrown), **MUTANT** (a fragment mutating
  each time round).
- **LENGTH**: 3 to 32 steps. REC never deals the two the same length, nor one a multiple of the other.
- **RATE**: 1/4, 1/4T, 1/8, 3/16, 1/8T, 1/16, 1/16T, 1/32.
- **DENSITY**: busier or sparser as written.

**SEQ again: SEQ 1 PLAYS** (and SEQ four times): PLAYS · VOICING · RANGE · ROOT.

- **PLAYS**: the two oscillators it plays: A + B, A + C ... C + D.
- **VOICING**: how it plays them: UNISON (both every note), HOCKET (turn about), HARMONY (the second a third or a
  fifth above), DRONE (the second holding the root), CANON (the second a few steps behind), SPLIT (low notes to one,
  high to the other).
- **RANGE**: how many of the scale's notes it spans. **ROOT**: how far above the key's root it sits.

**SEQ five times: LANES**: each sequencer's modulation lane, a value on every step, into one destination: LANE 1 TO,
LANE 1 (how much), LANE 2 TO, LANE 2.

Each step also carries a ratchet, a chance and a slide, written by its type. ACTIVITY (the macros) brings in the
quieter steps; EVOLVE rewrites them.

## 9. The filter and the envelope

**ENV: ENVELOPE**: VCA · ATTACK · DECAY · SQUELCH. One envelope for the whole voice.

- **VCA**: ENV (each note an attack and a decay), GATE (held while the note lasts), DRONE (always open: the
  oscillators and their cables never stop).
- **SQUELCH**: the envelope opening the low-pass on each note: the acid squelch.

**ENV again: FILTER**: LOW PASS · RESO · HIGH PASS · LOW CUT.

- **LOW PASS**: the cutoff (it follows the notes a little; MOOD, the LFOs and the cables move it).
- **RESO**: its resonance.
- **HIGH PASS**: OPEN at 0, then rising.
- **LOW CUT**: a steep cut under everything (OFF, 60 to 220 Hz; 120 Hz as it starts), keeping the garden off
  Expectation Reality's kick.

## 10. Effects

**FX: EFFECTS**: DRIVE · LO-FI · COMP · WIDTH, on the whole voice:

- **DRIVE**: tape-like, uneven saturation: warmth to fuzz.
- **LO-FI**: fewer samples and fewer bits: grit to crunch.
- **COMP**: a compressor squeezing the voice together: glue to pumping.
- **WIDTH**: how far apart the oscillators' pans spread.

There is no reverb or echo: the garden stays dry and close, and sits in the same space as the drums. At the very
end a soft limiter holds the output under -1 dBFS, and a leveller keeps every patch at about the same loudness,
however tangled.

## 11. The macros and MOTION

![MACROS](img/macros.png)

**GLO: MACROS**: MOOD · ACTIVITY · EVOLVE · DRIFT, the same four as After Images and Expectation Reality:

- **MOOD**: dark, long and soft to the left; bright, short and squelchy to the right.
- **ACTIVITY**: how busy the sequencers are: their strongest notes at 0, as written at 50, every ghost at 100.
- **EVOLVE**: at 0 the sequences loop exactly. Turned up they rewrite themselves at each loop's end, a note at a
  time; past 25 their chances come in; past 60 the sequencers wander a degree or two. SAVE keeps the rewrites.
- **DRIFT**: the patch destabilised: each oscillator's pitch wandering (a few cents, to most of a semitone at the
  top), timbres swaying, the filter breathing, and every cable's depth wandering on its own, so the patch tangles and
  untangles by itself.

**LFO three times: MOTION**: LINK · TANGLE · FLOW · CHAOS:

- **LINK**: how much Expectation Reality steers it: the garden dipping under its kick, its snare rolling the next
  note (section 15).
- **TANGLE**: how hard every cable bites: 0 untangled (four clean oscillators), 50 as dealt, 100 twice as deep.
- **FLOW**: how much the LFOs move things: 0 none, 50 as dealt, 100 twice.
- **CHAOS**: rolls, skips, octave throws, repeated and stray notes, at random.

## 12. Personality, key and tempo

**GLO twice: PERSONALITY**: what REC deals, each made to sit with one of Expectation Reality's:

- **FIZZ** (with BRAINDANCE, 140 BPM): FM, sync, bits and pings, glitch, ratchet and Turing sequences, quick and
  tangled.
- **BLOOM** (with FLOORS, 130 BPM): analogue squelch and filter pings, acid, Euclid and arpeggio lines, the first
  sequencer holding the bar, the second on an odd length.
- **SPORES** (with CLOUDS, 65 BPM): sines, folds, strings, slow bouncing, chiming and orbiting sequences, drones,
  gentle cables.
- **SWAMP** (with IMPLODE, 85 BPM): voices, FM and warm pulses, gurgling, Markov, melody and mutant sequences, swung.
- **FERAL**: anything goes: any oscillator, any sequencer, every cable, audio-rate LFOs.

**GLO four times: SCALE**: KEY · SCALE · SWING · TEMPO. The scales are Expectation Reality's eight (in its order) and
four more. TEMPO is 100 BPM at every power-on, and REC never changes it while it plays. Stopped, REC and choosing a
personality bring the personality's tempo.

## 13. The keys

**The white keys play the voice in the scale**: bottom to top, the scale's notes from the key's root up. Every
oscillator plays the note at its own octave and ratio, and the envelope opens (held while a key is down). The
sequencers carry on: play over them. **OCT- / OCT+** move the keys by octaves.

**The black keys are randomisers.** While you hold one, each note of its oscillator takes a new random value
(sample and hold); press harder for wilder values. By the black keys' groups, low to high:

| Keys | Randomise |
|---|---|
| the first three | A's SHAPE, NOTE, the CUTOFF |
| the next two | B's SHAPE, NOTE |
| the next three | C's SHAPE, NOTE, the CUTOFF |
| the next two | D's SHAPE, NOTE |
| the last one | every oscillator's SHAPE, NOTE and the CUTOFF |

**Mutes.** Hold **HOME** and the bottom four white keys mute and unmute A, B, C and D (lit while playing).

## 14. Saving your patches

**SAVE** keeps the patch playing (up to 16); **ALGORITHM** steps through them, coming in at the next two-bar line
while it plays (at once when stopped). HOME held + OCT- / OCT+ goes back and forward through the patches REC
replaced. A patch you've changed since saving shows a star. Your settings and the patch playing are kept by
themselves once you stop with PLAY: after a few seconds of silence (writing to the FM-1's memory interrupts the sound,
so it never does it while playing). Updates keep everything you've saved.

## 15. Playing with Expectation Reality

Bubble Gardens is made to play with Expectation Reality, as one record:

- **Room for each other.** The garden lives in the middle (its notes from C3 up, a steep LOW CUT under it, the very
  top rolled off), where Expectation Reality leaves room between its kick and perc below 250 Hz and its hats above
  2 kHz.
- **It hears the drums** (ARP: MIDI, LISTEN on; CHANNELS, LISTEN CH 10, Expectation Reality's OUT CH): its kick dips
  the garden (up to 7 dB, back within an eighth: LINK), its snare rolls the next note.
- **The drums hear it** (ARP: MIDI, NOTES OUT on): the key's root on the first of its three OUT CH channels each bar,
  which Expectation Reality's FOLLOW takes its perc's key from; the two sequencers' notes on the next two, which its
  LINK answers. On Expectation Reality: LISTEN on, LISTEN CH 1-4, FOLLOW on.
- **One clock.** One leads (CLOCK OUT), the other follows (CLOCK IN), over Bluetooth (one on FIND ME, the other on
  HOST), USB through a computer or iPad, or both following a third clock. The personalities share Expectation
  Reality's tempos.

## 16. MIDI, sync and recording

**ARP: MIDI**: CLOCK · NOTES OUT · LISTEN · CC IN.

- **CLOCK**: INT, IN (following another clock, locked to its beats and bars; Start and Stop obeyed), OUT (leading),
  or THRU (following, and passing the clock on to USB and Bluetooth, never back where it came from).
- **NOTES OUT**: the root and the sequencers' notes, as above.
- **LISTEN**: Expectation Reality heard.
- **CC IN**: CC 20-23 the macros (MOOD, ACTIVITY, EVOLVE, DRIFT), 24-27 DRIVE, LO-FI, COMP and LOW PASS, 28-31
  MOTION (LINK, TANGLE, FLOW, CHAOS).

**ARP again: CHANNELS**: LISTEN CH (10) and OUT CH (the first of three: 1-3).

**ARP a third time: USB AUDIO**: OUTPUT (MIX, or CLEAN: without the output's effects), CONTROL (MASTER or FIXED),
GAIN. Plugged into a computer the FM-1 is a stereo audio input.

## 17. Bluetooth MIDI

ARP's fourth page, **BLUETOOTH**, as After Images' and Expectation Reality's: **BT MIDI** OFF (the default), FIND ME
(found by an iPad, a Mac or another FM-1 on HOST) or HOST (it connects to a device itself: choose it under DEVICE,
turn CONNECT right). One connection at a time. Connected, it works like USB: clock, start and stop and notes both
ways.

## 18. When something's not right

- **No sound**: is it stopped? Press PLAY. Are the levels up? A level at 0 is a hidden modulator (HID).
- **A patch is too quiet, or just one oscillator**: some rolls hide an oscillator as a modulator, or a sequencer is
  sparse: turn ACTIVITY up, or press REC.
- **Following a clock and nothing plays**: with CLOCK IN it waits for the leader's Start.
- **Crackles or drops**: tap HOME at home: it shows the processor's load, any drops, and 2 CORES or 1 CORE. Power off
  and on for both cores. Tell me what it shows, and the patch.

Bubble Gardens is free and open source (MPL-2.0), by TheGrizard, built on fm1-base by Charles Vestal.
