# User guide

Bubble Gardens turns the M-VAVE FM-1 into a wild, generative, modular-style synth. It is **one voice built like a
small modular**: four oscillators patched into each other with cables, one filter, one envelope, six LFOs and two
sequencers running on lengths of their own. Press **REC** and it re-patches itself: new oscillators, new cables, new
sequences, so every roll is a different instrument playing a different piece, from strange-but-gentle to tangled and
alien, always in key.

It is made to play with [Expectation Reality](https://TheGrizard.github.io/Expectation-Reality/): the drums take the
low end and the hits, the garden the bubbling, tangled tones in the middle. They follow one clock, the garden dips
under the kick and answers the snare, and the drums play in the garden's key.

## Contents

1. Quick reference
2. Installing
3. The first five minutes
4. How the voice is patched
5. The screen
6. HOME: levels and octaves
7. EDIT: the oscillators
8. SEQ: the sequencers
9. ENV: the envelope and the filter
10. FX: the effects
11. LFO: the matrix, the LFOs and MOTION
12. GLO: macros, personality, visuals, scale
13. ARP: MIDI, channels, USB audio, Bluetooth
14. REC: re-patching
15. The keys
16. Saving your patches
17. Playing with Expectation Reality
18. MIDI reference
19. Keeping it safe: loudness, feedback, the processor
20. When something's not right
21. Words used in this guide

---

## 1. Quick reference

| Control | What it does |
|---|---|
| K1 to K4 at home | the four oscillators' levels: A, B, C, D |
| HOME held + K1 to K4 | the four oscillators' octaves |
| HOME tapped at home | the FM-1's health: CPU, drops, cores, saving |
| HOME on any other page | back home |
| REC | a new patch: everything new, at the next two-bar line |
| SEQ held + REC (since v2.9), or REC held about a second | new sequencers on the same instrument |
| SEL held + REC | a new instrument playing the same sequences |
| HOME held + REC | the cables and LFOs rewired |
| FX held + REC | new effects, everything else kept |
| ENV held + REC | new envelopes and filter, everything else kept |
| LFO held + REC | new LFOs, everything else kept |
| EDIT held + REC | the same oscillators with their sounds moved (shapes, characters), everything else kept |
| HOME held + OCT- / OCT+ | back and forward through the patches REC replaced |
| HOME held + SAVE | **clear changes** (since v3.1): back to the last whole roll (REC tapped), or the patch as saved; again: your changes back |
| OCT- / OCT+ | the keys' octave |
| SAVE | keep the patch (16 places) |
| ALGORITHM knob | step through your saved patches |
| PLAY | stop and start |
| SEL, or the SELECT knob | choose the oscillator (on the MATRIX page: the slot) |
| PRESET knob | the chosen oscillator's type, from any page |
| white keys | the sixteen **CLIPS** (since v2.1): each next when the playing one ends |
| OCT+ held + a white key | ARRANGE latched on from that clip (a white key alone: let go) |
| a white key held + a knob | that setting **locked** to that clip, its own while it plays (since v2.8) |
| a white key held + SEL | that clip's locks let go |
| a white key held + others tapped | a **chain**: they play in that order, looping; tapped again, taken out (since v2.8) |
| a white key held + REC | that clip alone re-rolled |
| HOME held + white keys | play the voice in the scale |
| black keys | performance effects, held (HOME held: randomisers) |
| a black key + OCT+ / OCT- | that effect **latched**: for good / to the end of the bar (either pressed first; OCT+ alone lets go) |
| SEL held + the bottom four white keys | mute and unmute A, B, C, D (HOME held before v2.1) |

The pages, one button each, pressed again for the next:

| Button | Pages |
|---|---|
| EDIT | OSCILLATOR, TUNING, SENDS |
| SEQ | CLIPS, SEQUENCER 1, SEQ 1 PLAYS, SEQUENCER 2, SEQ 2 PLAYS, LANES, ACCENTS |
| ENV | ENVELOPE, FILTER, FILTER ENV |
| FX | REVERB, ECHO, EFFECTS, EFFECTS 2, EFFECTS 3, FREEZE |
| LFO | MATRIX, LFOS, MOTION |
| GLO | MACROS, PERSONALITY, VISUALS, SCALE, CHORDS and KEYS IN REC |
| ARP | MIDI, CHANNELS, USB AUDIO, BLUETOOTH |

## 2. Installing

You need a computer with **Chrome or Edge** and a USB cable for the FM-1.

1. Open the [installer](../install/) and plug the FM-1 in.
2. Follow the page: it finds the FM-1, checks it, and installs.
3. When it restarts, Bubble Gardens plays.

To go back to the original firmware, or to After Images or Expectation Reality, install that the same way. Each
firmware keeps its own settings, so switching back and forth loses nothing.

You can also try it without an FM-1 in the [browser emulator](../emu/).

## 3. The first five minutes

1. **Listen.** It starts playing a patch, at 100 BPM, simply: MOOD at 12 o'clock (the patch as set), ACTIVITY and
   EVOLVE at 0 (only the strongest notes, looping), a little DRIFT. Turn them up as you go (GLO). Turn **K1 to K4**: the four oscillators' levels.
2. **Hold HOME and turn K1 to K4**: each oscillator up or down an octave. A lower one growls into the others; a higher
   one sparkles and bites.
3. **Press REC.** At the next two-bar line a new instrument comes in, playing a new piece. Press it a few times: some
   rolls are gentle, a few cables; some are tangled and alien.
4. **Hold REC** for a second: the same instrument plays new sequences. **Hold SEL and press REC**: the same sequences
   on a new instrument. **Hold HOME and press REC**: the same instrument, rewired.
5. **Press GLO** and turn **K4 (DRIFT)** up: the four oscillators start fading in and out and wandering round the
   stereo, their sounds morphing. Turn **K3 (EVOLVE)** up too: the sequences rewrite themselves and the balance
   shifts every few bars.
6. **Press LFO** to see the patch: the oscillators, sequencers, LFOs and effects, and every cable between them.
7. **Press the white keys**: the sixteen clips, the parts of a track (section 15). Hold **HOME** and play them: the
   whole voice, in the scale, over the sequencers.
8. **SAVE** a patch you like. Stop with **PLAY** before switching off, and wait a few seconds: it keeps your settings.

## 4. How the voice is patched

Bubble Gardens is one voice, wired as a small modular synth. This is the whole patch:

```
   SEQUENCER 1 ──┐                     ┌── SEQUENCER 2         (each plays two of the oscillators,
                 │                     │                        on a length of its own)
      ┌──────────┴──┬──────────┬───────┴──┬──────────┐
      ▼             ▼          ▼          ▼          │
   ┌─────┐      ┌─────┐    ┌─────┐    ┌─────┐        │
   │  A  │◄────►│  B  │◄──►│  C  │◄──►│  D  │   ◄── up to 6 CABLES between them (FM, PM, SHAPE,
   └──┬──┘      └──┬──┘    └──┬──┘    └──┬──┘         RING, SYNC, the cutoffs)
      │ LEVEL, PAN │          │          │
      └────────────┴────┬─────┴──────────┘
                        ▼
              FILTER: LOW PASS, RESO, HIGH PASS   ◄── FILTER ENV (each note), 6 LFOs, 2 LANES, DRIFT
                        ▼
              ENVELOPE (opened by every note and every key)
                        ▼
              EFFECTS: CHORUS, LO-FI, COMP, PANNING
                        ▼
              LOW CUT, the dip under Expectation Reality's kick, the leveller, the limiter
                        ▼
                     OUTPUT
```

- **Four oscillators**, A, B, C and D, each one of thirty-six types (thirteen new in v2.1). They run all the time, so the cables between them
  are always alive, even when the envelope is closed: what you hear when a note opens it is whatever they're doing to
  each other at that moment.
- **Cables**: up to ten. Each carries one oscillator's sound into another's input at audio rate (or into its own:
  feedback), or into the filter's cutoff. Every roll chains them so they interact: one into the next one's pitch,
  often back again, and across into a third.
- **Their mix**, each at its LEVEL and PAN, goes through **one filter** (low-pass and high-pass) and **one envelope**.
  Every note from either sequencer, and every key you play, opens it. Or, with VOICES on **PAIRS** (ENVELOPE), each
  sequencer's two oscillators go through a filter and envelope of their own, set by the same knobs: each pair opened
  only by its own sequencer's notes, ringing out over the other's.
- **The effects** on the whole voice: drive, lo-fi, compression.
- **Six LFOs**, the sequencers' two **lanes** and **DRIFT** move the oscillators, the filter, the pans and the levels.

An oscillator turned to level 0 is a **hidden modulator**: you don't hear it, only what it does to the others through
its cables (HID on the home levels). The roll deals one now and then.

## 5. The screen

![Home: SIERPINSKI](img/home.png)

At home the whole screen is the visuals. Since v2.1 they start on **SIERPINSKI**, the triangle of triangles always
zooming in (VISUALS' STYLE, below, has the others). On STYLE **MATRIX** it's a **matrix of coloured lines**:

![STYLE MATRIX](img/home_matrix.png)

a grid of shapes, each drawn in lines and joined to its
neighbours, in the four oscillators' colours (A, B, C, D, as on the header's four lights).

- Each shape morphs between a **circle** and a **square**, and turns into a **diamond** and back.
- Each **swells with its oscillator's sound** until it overlaps its neighbours, filling the gaps.
- Each shape's **edge is its oscillator's wave**, as it sounds right now: a sine a soft ripple, a square a stepped,
  castle-like edge, FM and sync spiky, the tangled patches changing as their cables bite. Two cycles go round a big
  shape, one round a small one. Quiet, the ripples are gentle; loud notes push them deeper, so hits burst into stars.
- **Every note splits a cell** into four smaller shapes, the opposite of their parent (a circle's children square),
  and those again: a fractal, joined to its parent by lines. They merge back as the sound dies away.
- Every so often a shape **mutates** into another; VISUALS' SPEED sets how often.
- **REC** lays the grid out anew, in a new palette from Expectation Reality's deck of sixteen.

![After a REC: a new palette](img/home_after.png)

VISUALS (GLO three times) has **STYLE**: MATRIX, or PATCH, which draws the patch itself at home, as on the MATRIX
page: everything in it, wired up (section 11):

![STYLE PATCH](img/home_patch.png)

Since v2.1 two more:

- **VENN**: a fan of translucent circles round the middle, one for each oscillator in its colour, with an outline
  echo of each turning the other way. Each circle swells with its oscillator's sound and is pushed out by its notes,
  so they overlap, part and blend: where they cross, their colours add up, brighter.
- **SIERPINSKI**: the triangle of triangles, **always zooming in** toward one of its corners (whose triangle, at twice
  the size, is the whole again: an endless dive, a new corner each time), quicker as the music gets busier. Finer
  triangles appear as the music gets busier and louder, and fade as it calms; it sways a little, and each note lights a
  path down into it, filling a triangle in its oscillator's colour.

![STYLE VENN](img/home_venn.png) ![STYLE SIERPINSKI](img/home_sierpinski.png)

**ZOOM** (since v2.4): at home, **hold HOME and turn SELECT** to go closer into either, the whole screen showing it (or
VISUALS' K4). SIERPINSKI goes to 16 times, always looking at the very point it's falling into, so there's more of it
however close you are, and notes light the triangles you can see. VENN goes to 4 times, drifting round where the circles
cross; closer in, each circle holds a fan of its own, and each of those another. It's kept with the settings. (Since v2.5
both move more smoothly, up to forty pictures a second, their lines and edges soft.)

![VENN zoomed in](img/home_venn_zoom.png) ![SIERPINSKI zoomed in](img/home_sierpinski_zoom.png)

(Going back to a firmware before v2.1 shows MATRIX for these two, and keeps every setting and patch. Since v2.1 a new
FM-1, or one on MATRIX before, starts on SIERPINSKI.)

Since v2.1 every personality's sounds have a **bed** or texture held underneath; one roll in four deals none, two in
five a quieter one, and one roll in three keeps ENTROPY's grain nearly clean.

On the other pages the top of the screen keeps the visuals, small; above it the **header**: the patch's name (a star
when you've changed it since saving), its tempo (BPM IN when following a clock), four lights (the oscillators as they
sound), and in the top right corner a square that flashes on every beat (in A's colour on the bar). The bottom shows
the page's four settings, a bar under each; the one you turned last shows big.

Stopped, the screen says so:

![Stopped](img/stopped.png)

## 6. HOME: levels and octaves

![Levels](img/levels.png)

At home, **K1 to K4** are the four oscillators' **levels**, 0 to 100. Turning one shows the four together: each
oscillator's letter and type, its level, and a meter of how loud it is right now.

- A level of **0** makes it a **hidden modulator** (HID): silent, but still working on the others through its cables.
- A muted oscillator shows **MUTE** (SEL + its white key, section 15).

**Hold HOME** and K1 to K4 are the four **octaves**, -3 to +2, each turn one octave:

![Octaves](img/octaves.png)

Tap **HOME** at home for the FM-1's health: the processor's load, **2 CORES** (both working, as they should), any
**DROPS** (moments the sound couldn't keep up), and whether saving works. After the CPU, in brackets (since v2.3), each core's
own load, the oscillators' + the effects', and EASED if the guard has something faded out (section 19):

![Info](img/info.png)

## 7. EDIT: the oscillators

Choose the oscillator with **SEL** (A, B, C, D in turn) or the **SELECT** knob. Its letter and type show for a moment:

![Choosing an oscillator](img/select.png)

### OSCILLATOR (EDIT)

![OSCILLATOR](img/osc.png)

| Knob | Setting | Range |
|---|---|---|
| K1 | **TYPE** (also the PRESET knob, from any page) | thirty-six types, below |
| K2 | **SHAPE**: what it does depends on the type | 0 to 100 |
| K3 | **RATIO**: its pitch against the note | twelve ratios, below |
| K4 | **ENTROPY** (since v1.7, in DRIVE's place): its wave pulled out of shape, from gentle to wild, as below | 0 to 100 |

**ENTROPY** works the same on every type, three things blending one into the next as it turns up:

- **0 to 40, the cycle warped:** a Casio CZ's phase distortion: each cycle's first half squeezed into less and less of
  it, down to a sliver: a sine turns into a sharp saw, a saw into a thin, nasal pulse. (The types played by a body,
  STRING, PING, MODAL and the like, skip this part.)
- **30 to 70, the wave bent:** pushed hard and lopsided into a clip: hollow and reedy at first, then a buzzing fuzz.
  Its level is held, so turning it changes the sound, not the volume.
- **60 to 100, disorder:** its pitch wandering up to a semitone and more either way, its level grained right down to
  nothing and back, the wave coarsened into fewer and fewer steps: crackling, then broken at the top.

ENTROPY is a destination for LFOs, lanes and cables (**A ENTROPY** to **D ENTROPY**, after FOLLOW in the list), so it
can breathe slowly, jump each step, or be pushed at audio rate by another oscillator. A patch saved before v1.7 had a
DRIVE here: it comes in with ENTROPY at 0 (the old drive gone, the owner's choice).

**The thirty-six types:**

| Type | What it is | SHAPE turns it | Good for |
|---|---|---|---|
| **ANALOG** | a saw turning into a pulse, its width moving (PWM) | saw (0), square (50), thin pulse (100) | basses, acid, buzzing carriers |
| **SINE** | a sine, fed back on itself | pure (0) to edged (100) | clean FM carriers and modulators |
| **FOLD** | a sine through a wavefolder | the folds: smooth to glassy | rich carriers, metallic sweeps |
| **FM** | two operators of its own (a hidden ratio), the index falling as the note does | the index: soft to bright and clangy | bells, e-pianos, plucked FM |
| **SYNC** | a saw hard-synced to its own pitch | the synced saw's pitch: the sweep | tearing leads, sync sweeps |
| **NOISE** | noise rung through a resonance at the note | hiss (0) to a whistle (100) | wind, breath, pitched noise |
| **STRING** | a plucked string (Karplus-Strong), plucked at each note | dull and short to bright and long | plucks, harps, kalimbas |
| **PING** | a resonant filter struck at each note | how long it rings | bubbles, drops, blips |
| **SUB** | a square and a sine an octave down | square (0) to sine (100) | weight under the others |
| **BUBBLE** | a sine whose pitch blips at each note | down from above (0) to up from below (100) | bloops, chirps |
| **VOICE** | a pulse through two formants | the vowel: a, e, i, o, u | gurgling, talking, throat sounds |
| **BITS** | a square (or a saw) crushed: fewer samples, fewer bits | the sample rate down | chiptune, aliasing, glitch |
| **KEYS** | an electric piano playing a whole 7th chord in the scale from one note (root, third, fifth, seventh; or, on half its variants, a rootless voicing: third, fifth, seventh, ninth), struck and fading | its bark: mellow to bright | dusty lo-fi chords (SWAMP) |
| **REESE** | two saws, one a little sharp and one a little flat, beating against each other (the Reese bass) | the detune: a slow throb (0) to a wide tear (100); low, a lush slow-moving saw | Reese basses, string leads, dub-techno chords |
| **BOWED** | a string bowed or a pipe blown: the STRING's line kept sounding, fed a breath of noise all the time | the bow's pressure: soft and breathy (0) to bright and scratchy (100) | drones, slow lines, TEMPLE |
| **CZ** | Casio CZ phase distortion: a sine whose phase is bent. Two kinds (dealt): SAW, the sine leaning into a saw; RESO, a resonant zap, a higher sine swept inside each cycle | how far: a sine (0) to a full saw or a high resonant zap (100) | braindance leads, zappy basses |
| **WAVETABLE** | eight waves in a row, PPG-style: sine, soft, triangle, saw, square, a low vowel, a higher glassy formant, a bright buzz (each with only as many harmonics as the note allows: no alias) | sweeps through the eight, blending between neighbours | stabs, pads, glassy movement under an LFO |
| **SCANNED** | scanned synthesis: a ring of sixteen masses on springs, read round as the wave. Each note strikes it somewhere and it wobbles, ripples and settles back to a sine: the tone alive under every note (EXCITE and FM cables keep pushing it) | soft and slow (long, liquid wobbles) to stiff and quick (short, bright shivers) | organic leads, singing pads, sounds that breathe |
| **MODAL** | four resonances struck together, like a bell, a glass, a bar or a bowl (its variant), every one tuned to a note of the scale, so it rings in key; the higher ones die sooner | how long it rings: a dull knock to a long shimmer | bells, mallets, singing bowls above the drums |
| **CHAOS** | two sines bending each other's phase, the bend breathing with a Lorenz attractor (the LORENZ sequencer's maths, at the oscillator's speed): the pitch steady, the tone gurgling, never quite repeating | calm (a sine) to chaos (a gargle) | the swamp's gurgles, unstable leads |
| **GRAINS** | four tiny grains at a time, each a short sine on a note of the scale near the played one (it, the octaves, the fifth, the third): a fizzing cloud around the note | long, smooth grains to short, fizzy ones | clouds, swarms, sparkling pads (the heaviest type: REC deals one at most) |
| **LOGIC** | two pulses at whole-number ratios (in tune) combined like a logic gate, an exclusive OR, as a Buchla or a CMOS circuit does: gritty, chirpy, square | the pulses' widths: hollow to thin and nasal | glitchy leads, digital buzz |
| **TERRAIN** | wave terrain: an orbit round a folded surface, turning slowly, read as the wave: in tune, its colour always moving | how folded the surface is: round to metallic | evolving drones, shifting stabs |
| **CRACKLE** (v2.1) | an old record's crackle: pops big and small over a breath of hiss | how many pops | SWAMP's bed |
| **RAIN** (v2.1) | rain: drops, each a tiny ring at its own pitch, high up | light .. heavy | beds |
| **HISS** (v2.1) | a tape's hiss, breathing with its flutter | dark .. bright | beds |
| **WIND** (v2.1) | noise through a resonance near the note, swept by gusts that come and go (in key) | breathy .. whistling | TEMPLE's and BLOOM's beds |
| **GLASS** (v2.1) | glassy and sparse: now and then a soft tick rings a few glass partials on the note's octaves and fifths | sparse .. busier | textures |
| **RUMBLE** (v2.1) | brown noise, low and dark, under the note | deeper .. rougher | beds |
| **DIGITAL** (v2.1) | random steps held at the note's multiples, few bits: chirps and fizz | coarse and slow .. fine and quick | FIZZ's textures |
| **METAL** (v2.1) | six squares out of tune with each other (an 808's cymbal) at the note's register, rung through a band | dark .. bright | textures |
| **BREATH** (v2.1) | noise through a whisper's two formants, fluttering | the vowel | textures |
| **808** (v2.1) | an 808's bass: a sine dropping into its note from above at each note, then driven | clean .. saturated | basslines |
| **BONGO** (v2.1) | west-coast: a sine bent by its own modulator (the ratio its variant's) and folded, through its own low-pass gate struck by each note: bubbly, plonking | the fold and the bend | details, plucks |
| **SPECTRAL** (v2.1) | a spectral resonator: six resonances on the note's scale (root, octave, fifth, two octaves, its third and fifth), breathed on by noise and struck by each note, each partial shimmering | few and dark .. many, narrow and bright | drones, glints |
| **FREEZE** (v2.1) | granular freeze: three grains of the garden's own sound of the last couple of seconds (the other oscillators', never its own), round a moment held at each note, an octave up or down now and then: silent if nothing else sounds | grains short and scattered .. long and smeared | TEMPLE's drones, beds |

Cables can move any of them: an FM cable bends their pitch, PM pushes their phase, a SHAPE cable sweeps the SHAPE
above at audio rate (a VOICE's vowel gurgling, a FOLD's folds shimmering), and a SYNC cable restarts them (PING,
BUBBLE and the struck types struck again).

**The twelve ratios:** 1:1 (the note), 2:1 (an octave up), 3:1 (an octave and a fifth), 4:1 (two octaves), 1:2 (an
octave down), 3:2 (a fifth), 4:3 (a fourth), 5:4 (a major third), 7:4 (a seventh), and three inharmonic ones, 1.41,
2.76 and 3.53, for clangs and bells. The roll gives the oscillators you hear 1:1 mostly, now and then an octave or a
fifth (so they stay in key); the inharmonic ones go mostly to hidden modulators, where they colour without clashing.

### TUNING (EDIT again)

![TUNING](img/tune.png)

| Knob | Setting | Range |
|---|---|---|
| K1 | **OCTAVE** (also HOME held + its knob) | -3 to +2 |
| K2 | **GLIDE**: sliding from note to note | 0 (none) to 100 (about 30 ms since v2.1: always quick; about half a second before) |
| K3 | **PAN** | L50, C, R50 |
| K4 | **LEVEL** (as at home) | 0 to 100 |

GLIDE is rare in the rolls, and short. Some sequencer steps carry a **slide** of their own (ACID's especially): those
glide quickly into the next note without opening the envelope again, as on a 303.

### SENDS (EDIT three times; new in v2.7)

![SENDS](img/sends.png)

| Knob | Setting | Range |
|---|---|---|
| K1 | **REVERB**: how much of this oscillator goes to the reverb | 0 (dry) to 100 |
| K2 | **VELOCITY**: which notes go in more, by how hard each is played. **One setting for all four oscillators** | QUIET 7 (the soft notes wash out, the loud ones stay dry) → OFF (all alike) → LOUD 7 (the accents splash out, the rest stay dry) |
| K3 | **ECHO**: how much of this oscillator goes to the echo | 0 (dry) to 100 |
| K4 | **VELOCITY**, the echo's, for all four too | as the reverb's |

SELECT chooses the oscillator. This is where to give just the bass a little reverb, or keep one sound dry: REC sets the balance
between the four, and AMOUNT on the REVERB and ECHO pages turns them all up and down together. (With VOICES on ONE or
PAIRS the oscillators sharing a voice share a send too, somewhere between theirs, by their levels.)

## 8. SEQ: the sequencers

(DIMENSIONS and ENTITY have none: see THE WEB, at the end of this section.)

Two sequencers, each on a **length and rate of its own**, so they drift against each other (polymeters) and meet
again. The rolls keep it musical: one sequencer **anchors the bar** (8, 16 or 32 steps) and the other leans against
it, mostly **three against four** (12, 6 or 24 steps: a 12 against a 16 lands back on the one every three bars, so you
hear it come round), sometimes 10 or 14, and only now and then an odd 5, 7, 9 or 13 (a 13 against 16 takes 13 bars).
With **4X4** ON (the CLIPS page, since v3.2, as every roll is dealt), each starts again with the bar, so the leaning comes round the same every bar or
two. By hand, LENGTH goes anywhere from 3 to 32. Each is patched to **two of
the oscillators**, dealt at random; every note from either opens the envelope.

### CLIPS (SEQ; new in v2.5)

![CLIPS](img/clips.png)

The sixteen parts of the track (what each one is: section 15), and letting the sequencer play through them by itself.
Under the page's name it says which clip is playing **NOW** and which comes **NEXT**.

| Knob | Setting | Range |
|---|---|---|
| K1 | **CLIP**: picks the next clip, as pressing its white key does; it starts when the playing one ends | INTRO, MAIN, MAIN 2 ... OUTRO |
| K2 | **ARRANGE**: plays through the clips by itself (CHAIN: one of your own is playing, section 15) | OFF, 16 BARS, 32 BARS, 64 BARS (4, 8 or 16 bars a clip), RANDOM |
| K3 | **TAKE TURNS**: the two sequencers answering each other (call and response) | OFF, 1/2 BAR, 1 BAR, 2 BARS, RANDOM |
| K4 | **4X4**: the rhythm kept to what works with a kick on every beat (new in v3.2) | ON, OFF |

**4X4** (new in v3.2) is **ON** for everything REC deals, so any roll of any personality sits with a plain four-on-the-floor kick, and so
with busier drums too:

- every loop starts again with the bar: a LENGTH of 9 plays nine steps and then seven of them, not nine sliding on against the drums for ever
  (one or two bars round; BLOOM four, for its hypnotic pull);
- the beat is the kick's: the bass moves to the off-beat, and more often than not FIZZ's lead leaves the beat alone as well;
- straight: no triplets, no swing (SWAMP keeps a light one), and echoes in straight time;
- a rolled note comes only on the last beat of two bars, and a FILL is busier, never a run of thirty-seconds;
- notes given to oscillators at random, and the RANDOM LFOs in time with the tempo, come round the same every two bars;
- on **DIMENSIONS** and **ENTITY**, everything that strikes a note lands on the sixteenths (handfuls in thirty-seconds, and MELTDOWN's when it's
  wound right up into a note, are the exceptions), the low voice keeps off the beat, and the whole tangle comes round again every bar or two,
  moving on a little every eight bars (FORGET: how much).

**OFF** is the way it was before: loops of odd lengths sliding against each other and the bar, the webs on clocks of their own; good on its own,
wild with drums. Turning it changes the patch playing and what REC deals from then on: **it stays as you set it**. Turning it ON sets a patch's
triplets, swing and echo time straight, on their own knobs, where you can change them again by hand. Patches saved before v3.2 stay as they
were (OFF) until you turn it ON.

**ARRANGE** turns the patch into a track, playing through the sixteen clips: INTRO, MAIN, MAIN 2, BUILD, PEAK, BREAK, B,
B 2, a FILL, PEAK, MAIN 3, GROOVE, SOLO, HALF, B 3, FILL 2, round again from MAIN, OUTRO; a fill lasts a quarter of a
clip. Pick a clip (K1 or its white key) and ARRANGE carries on from there.

**RANDOM** (new in v2.9, at the end of the knob) jumps to any clip, for a length of its own each time: 2, 4, 8 or 16 bars. It keeps to
the music: it always comes back round to the four-bar line, never plays the same clip twice running, never two of the bare ones in a
row (INTRO, BREAK, SOLO, GROOVE, OUTRO), mostly takes a BUILD to the PEAK, and now and then gives the last bar or two of a
phrase to a FILL. The page says what's next and in how many bars. Pick a clip yourself and it comes in at the next four-bar line, then
RANDOM carries on.

**It stays as you set it** (since v2.5): through REC, a new personality and the history. It starts OFF; a saved patch
brings back the ARRANGE it was saved with.

You can also **latch** it from the keys, from any page: **OCT+ held + a white key** starts it from that clip (4 bars a clip
with the knob at OFF; the page says LATCHED), and a white key alone, or K2, lets it go.

**TAKE TURNS** is call and response: the first sequencer plays for a half bar, bar or two bars, then rests while the
second answers, and so on. **It stays as you set it** (since v3.1), through REC, a new
personality and the history, as ARRANGE does; REC no longer deals it. A saved patch brings back its own. While a clip leaves only one of them
to hear (INTRO, GROOVE, SOLO, BREAK), it plays on alone (since v2.6). **RANDOM** (new in v2.9) makes each four bars a different
conversation: quick half-bar answers, long turns, one talking over most of it, both together for a bar; never the same twice
running. On DIMENSIONS and ENTITY, the two higher
sounds take turns with the low one.

On a **patch saved before v2.1** there are no clips to play through: ARRANGE moves in its old sections instead, round and
round, over 16, 32 or 64 bars counted from the first beat (Expectation Reality's bar):

| Part of the cycle | Section | What happens |
|---|---|---|
| first quarter | **GROOVE** | the bass alone, the filter down |
| second quarter | **BUILD** | the other sequencer comes in, the filter opening |
| third quarter | **FULL** | everything, the filter open, a little busier |
| next eighth | **BREAK** | the bass drops out, the filter half closed |
| last eighth | **RISE** | everything back, the filter and the busyness climbing into the next cycle |

The bass is the sequencer on a BASSLINE (else the one on the lower oscillators). A section only stops a sequencer's
notes, never its pattern, so the riff comes back in exactly where it would have been; the filter moves are glided, so
a section's edge never clicks. The automatic leveller evens the loudness out over a few seconds.

### SEQUENCER 1 (SEQ twice) and SEQUENCER 2 (SEQ four times)

![SEQUENCER 1](img/seq1.png)

| Knob | Setting | Range |
|---|---|---|
| K1 | **TYPE**: how it writes its notes | twenty-one types, below |
| K2 | **LENGTH** | 3 to 32 steps |
| K3 | **RATE**: one step every | 4 BARS, 2 BARS, 1 BAR, 1/2, 1/4, 1/4T, 1/8, 3/16, 1/8T, 1/16, 1/16T, 1/32 |
| K4 | **DENSITY**: busier or sparser as it writes | 0 to 100 |

REC never deals the two the same length, nor one a multiple of the other, so they always drift.

**The twenty-one types.** After Images' eleven, each a small system with rules, run for the sequence's length and
caught on its steps:

| Type | What it is |
|---|---|
| **EUCLID** | a short melody on a Euclidean rhythm: the hits spread as evenly as they'll go |
| **TURING** | a Turing machine: a looping shift register whose bits become notes |
| **MARKOV** | each note chosen from the last, stepwise moves likeliest |
| **LORENZ** | the Lorenz attractor: notes where the butterfly turns |
| **BOUNCE** | bouncing balls: notes on each bounce, quicker and quieter as they settle |
| **ORBITS** | up to four planets, each a note when it comes round |
| **LIFE** | a ring of cells living and dying (a cellular automaton): notes where they live |
| **CHIMES** | wind chimes: gusts of notes, stronger and weaker winds |
| **PHASE** | a melody against itself, slightly faster: Steve Reich's phasing |
| **DRUNK** | a random walk: up and down by small steps |
| **MELODY** | a written tune: a motif, its answer, a turn, the motif coming home |

And eight of Bubble Gardens' own:

| Type | What it is |
|---|---|
| **ACID** | a 303's line: root, fifth and seventh, octave jumps, accents and slides |
| **ARP** | the scale's chord arpeggiated: up, down, up and down, inwards, or scattered |
| **PROB** | every step a note, each with its own chance of playing (when EVOLVE is past 25) |
| **RATCHET** | sparse notes, each rolled into a burst of two to four |
| **GLITCH** | a cell of two to four steps stuttered, reversed, thrown an octave, broken by gaps |
| **MUTANT** | a fragment of three to five notes, a little mutated each time round: moved, bent, displaced |
| **CHORDS** | a slow progression, two or four chords round the loop (a chord a bar on sixteen quarter-note steps), each held to the next, now and then a softer hit on the off-beat; with KEYS, a 7th chord on each; with HARMONY, two-note chords |
| **FALL** | a few long, soft notes drifting down the home chord's notes (root, third, fifth through the range) like falling leaves, each held to the next, three to six steps apart; from the bottom the next falls from near the top: never a clash |
| **RIFF** | a hook: one bar written and repeated (on 32 steps, the second bar answers the first, its last beat moved), its rhythm one of eight templates that sit with a kick (accents on the off-beats), its notes a short motif of three to six on the chord's notes with steps between, laid over the rhythm again and again. EVOLVE hardly touches it (an octave, a note fading): the hook stays the hook |
| **BASSLINE** | a riff kept out of the kick's way, in the gaps: off every beat for BLOOM (a four-on-the-floor kick), off beats 1 and 3 for FIZZ (Expectation Reality's braindance kick); the root most, the octave, the fifth, now and then a seventh or third; on FIZZ a 303's slide now and then |

Every step also carries a velocity (louder steps open the envelope wider), a gate length, a ratchet, a chance, a
slide and a value on the **lane** (below), all written by its type. Between the written notes are **ghosts**: quiet
notes near their neighbours, which ACTIVITY past 50 brings in.

### SEQ 1 PLAYS (SEQ three times) and SEQ 2 PLAYS (SEQ five times)

![SEQ 1 PLAYS](img/play1.png)

| Knob | Setting | Range |
|---|---|---|
| K1 | **PLAYS**: the two oscillators it plays | A + B, A + C, A + D, B + C, B + D, C + D |
| K2 | **VOICING**: how it plays them | six, below |
| K3 | **RANGE**: how wide the tune can roam, up from ROOT | 1/2 OCT, 1 OCT, 2 OCT |
| K4 | **ROOT**: the note the tune is built up from: its lowest note | the scale's notes by name (HIGH: an octave up) |

**RANGE and ROOT in plain words.** ROOT is the note each tune starts from, its lowest note, by name: any note of the
scale, from the key's root up (in C minor: C, D, D#, F, G, G#, A#, then HIGH C, HIGH D... an octave up). RANGE is how
far above it the tune may climb: **1/2 OCT** a tight riff (half an octave), **1 OCT** up to the same note an octave
higher, **2 OCT** a sweeping line. Whatever the scale, the notes always land between the two, and always in the scale.

ROOT is how the two sequencers sit against each other: on the same ROOT they share the bottom note; give the second
one a ROOT a third or a fifth up (D# or G in C minor) and it plays above the first, in harmony with it, rather than
over the same notes. REC often deals the second sequencer a few notes up for that.

Patches saved before v1.1 keep their RANGE exactly, so their melodies play as they did; the screen shows the nearest
spread with a **~** (~1 OCT) until you turn the knob.

**The six voicings:**

| Voicing | The two oscillators |
|---|---|
| **UNISON** | both play every note: one layered sound |
| **HOCKET** | turn about: one note each |
| **HARMONY** | the second a third or a fifth above (sometimes a fourth or a sixth) |
| **DRONE** | the second holds the sequence's root through each loop |
| **CANON** | the second plays the same notes one to three steps behind |
| **SPLIT** | low notes to the first, high notes to the second |
| **RANDOM** | each note to one of the four oscillators, any, at random (not layered): the melody hopping between sounds |
| **CYCLE** | each note to the next oscillator in turn, A, B, C, D (the ones heard): a steady pattern of sounds under the melody |
| **WAVE SEQ** | each note to all four, with a spotlight stepping through them while it sounds (every half step, at most a sixteenth): the sound changing within the note, as a Wavestation's wave sequences do |

A hidden modulator always plays every note, whatever the voicing, so its FM keeps to its partner's pitch.

Both sequencers can play the same oscillator (SEQ 1 on A + B, SEQ 2 on A + C): then A takes whichever note came last.

### LANES (SEQ six times)

![LANES](img/lanes.png)

Each sequencer has a **modulation lane**: a value on every step, sliding from one to the next, into one destination.

| Knob | Setting |
|---|---|
| K1 | **LANE 1 TO**: where sequencer 1's lane goes |
| K2 | **LANE 1**: how much (0 is off) |
| K3 | **LANE 2 TO** |
| K4 | **LANE 2** |

The destinations are the same as an LFO's (section 11): any oscillator's SHAPE, RING or SYNC, the LOW-PASS,
HIGH-PASS or RESONANCE, an oscillator's PAN or LEVEL. (Not the pitch: a slow pitch wobble only put things out of tune.
For a gentle wobble, the CHORUS's VHS.) The roll sends
each lane to one of its own sequencer's oscillators, mostly its SHAPE, or to the LOW-PASS: the timbre moving with the
melody.

### ACCENTS (SEQ seven times)

A 303's accents and slides, on any sequencer, beside the ones ACID writes itself.

| Knob | Setting |
|---|---|
| K1 | **ACCENT 1**: how many of sequencer 1's steps are accented (0 to 100%) |
| K2 | **SLIDE 1**: how many slide |
| K3 | **ACCENT 2** |
| K4 | **SLIDE 2** |

Which steps is fixed for each step, so the line repeats as written. An **accented** note plays louder and its FILTER
ENV opens further and closes twice as quick (a 303's bark). A **sliding** step is held over into the next one, which
ties on without a new attack and **glides** there (about 15 ms: a quick slide). FIZZ and BLOOM deal some of each.

### THE WEB and WEB 2 (SEQ twice, three times; new in v2.9)

![THE WEB](img/web.png)

The two new personalities, **DIMENSIONS** and **ENTITY**, have **no sequencers**. Their notes and their movement come from
a small modular patched together by REC: a clock and its divisions, four LFOs bending each other's speed, gates put
through logic, a coin toss, a shift register, a loop of eight random voltages that slowly forgets, sample and holds,
bursts, and envelopes that start each other as they die away. The same things that make the notes also move the filters
and the depth of every cable, so the FM and PM are always changing. While a patch like that plays, these two pages take the
place of the sequencers' (CLIPS and LANES stay).

| Knob | Setting |
|---|---|
| K1 | **PATCHED**: which way it's patched (below). Any of the ten works on any instrument |
| K2 | **CLOCK**: how fast its clock runs, 4 bars to 1/32, in time with everything else. The ones with clocks of their own speed up and slow down with it too |
| K3 | **CHANCE**: how many of the notes it asks for actually come (ACTIVITY, on MACROS, moves this as well) |
| K4 | **RANGE**: how far up and down its pitches go |

| PATCHED | What's happening |
|---|---|
| **DIVIDERS** | one clock divided by 2, 3, 4, 5, 7 and 8, the divisions fighting through logic; the pitches are the divisions added up, a staircase that never quite repeats |
| **CROSSTALK** | two clocks bending each other's speed through a shift register they both fill (as a Benjolin does): it settles into a pattern, then falls out of it |
| **KRELL** | no clock at all: each note, as it dies away, starts the next |
| **BURSTS** | the LFOs, as they cross each other, throwing handfuls of notes like bouncing balls |
| **CHANCE** | a coin tossed on every pulse: heads the first voice, tails the second, a slow LFO leaning on the coin; the pitches from the loop that forgets |
| **LOOP** | the shift register looping in time, stepping round the kick: the one made most for drums |
| **SHORT CIRCUIT** | no scale. Four oscillators always on, bending each other in loops, chopped by the register |
| **MELTDOWN** | no scale. One clock wound up from a crawl until its ticks turn into a note, then dropped |
| **RIPPED CABLES** | no scale. A hand in the patch bay: on random beats the cables, the pitches and the oscillators themselves are swapped mid-note |
| **RIOT** | no scale. The same violence in time with the drums, off the kick, with a fill every fourth bar |

**WEB 2**

| Knob | Setting |
|---|---|
| K1 | **SWEEP**: how far the web moves each voice's filter and SHAPE |
| K2 | **LENGTHS**: how different the notes' lengths are: 0 all alike, 100 from ticks to long tails |
| K3 | **BURSTS**: how often a note becomes a handful |
| K4 | **FORGET**: how quickly its loops change: 0 a loop locked as it is, 100 never the same twice |

TANGLE (LFO three times) sets how hard the cables bite, here as everywhere. EVOLVE unplugs a cable now and then and plugs it in
somewhere else. Each **clip** is another way of patching the same instrument, so the white keys, chains, locks and
ARRANGE all work. REC held deals a new web for the same sounds. On the MATRIX page and in the PATCH style the cables
brighten and fade as the web moves them; its clock and its gates are marked CLK and GATE.

## 9. ENV: the envelope and the filter

### ENVELOPE (ENV)

![ENVELOPE](img/env.png)

One envelope for the whole voice, opened by every note and every key (or, on PAIRS, one for each sequencer's pair).

| Knob | Setting | Range |
|---|---|---|
| K1 | **VCA**: what the envelope does | ENV, GATE, DRONE, LEGATO |
| K2 | **ATTACK** | 0 (2 ms, never a click) to 100 (about four seconds: a slow swell); up to 70 about a sixth of a second |
| K3 | **DECAY** (and the release) | 0 (15 ms) to 100 (about four seconds) |
| K4 | **VOICES** | ONE, PAIRS, EACH |

**VOICES.** **PAIRS** (SWAMP's and TEMPLE's rolls, and half of FIZZ's and BLOOM's): each sequencer's two oscillators through an envelope, a filter and a FILTER ENV
of their own, all set by these same knobs; each opened only by its own sequencer's notes, so the two ring out and
overlap (the chords keep sounding under the lead, the bass under the stabs). **ONE**: all four oscillators through the
one envelope and the one filter, as one tangled instrument (the other half of FIZZ's and BLOOM's rolls). Each oscillator
still only sounds after its own sequencer's notes, fading on the envelope's times, so a bass never hangs on under
every note of the lead. An oscillator neither sequencer plays goes with
the first's. **EACH** (since v2.1, FIZZ's rolls): every oscillator through an envelope, a filter and a FILTER ENV of
its own, opened only by its own notes and following its own pitch, so four sounds never blur into one. On EACH, a sound
the roll marks as the **bed** stays open all the time, a drone under the others' notes (FIZZ's had one until v3.3, never silent).

- **ENV**: each note an attack, then a decay to silence, however long the note.
- **GATE**: each note an attack, held while the note lasts (the step's gate, or while you hold a key), then released
  (DECAY). Rests are silent.
- **DRONE**: no attack and no release: the voice is always open, **playing or stopped**. The four oscillators and their
  cables sound all the time; notes and keys just move their pitch (and the FILTER ENV, below, shapes each one). The only
  fade is a short one when DRONE is first switched on. Stop with PLAY and it keeps sounding: play the keys over it.
- **LEGATO**: a mono synth's single trigger, as on a Bass Station: a note that comes while the last one is still held
  (its gate long enough to reach it, or a SLIDE step's) ties on: no new attack, no new filter envelope, nothing struck
  again, the pitch gliding there (about 10 ms since v2.1, or slower if that oscillator's GLIDE is). Otherwise each note starts
  fresh. On the keys: hold one, press another, and it glides there; let go of all of them and it releases. For
  303-style ties, turn up SLIDE on the ACCENTS page.

MOOD lengthens ATTACK and DECAY either side of 12 o'clock (at 12, as set). Each note opens the envelope from wherever
it is, never from silence with a jump, and a new note's loudness glides in rather than jumping, so nothing clicks.

### FILTER (ENV again)

![FILTER](img/filter.png)

One filter for the whole voice.

| Knob | Setting | Range |
|---|---|---|
| K1 | **LOW PASS**: the cutoff of a four-pole ladder (24 dB an octave, Moog-style, softly saturated) | 0 (about 120 Hz) to 100 (open) |
| K2 | **RESO**: its resonance | 0 to 100 (singing) |
| K3 | **HIGH PASS** | OPEN at 0, then up to about 2.5 kHz |
| K4 | **LOW CUT**: a steep cut under everything | OFF, 60, 90, 120, 160, 220 Hz |

- The low-pass **follows the notes** as much as FILTER ENV's **KEY** says (below): at 50, half an octave for each octave
  they move, so high notes stay bright.
- **MOOD** moves it (darker to the left), and so can the LFOs, the lanes, DRIFT, a black key and the cables: a cable
  into LOW-PASS sweeps it at audio rate, a growl and a squelch of its own.
- **LOW CUT** is steep (24 dB an octave) and starts at 90 Hz: it gives Expectation Reality's kick room to breathe
  and takes out any rumble or offset the tangles make. It is **one setting for everything**: REC, loading a saved
  patch or going back through the history never change it, whatever the personality. Set it once for the room and
  the kick you're playing with. (Updating to v0.9 sets it to 90 Hz once.)

### FILTER ENV (ENV three times)

![FILTER ENV](img/fenv.png)

The low-pass has an envelope of its own, wired straight to it: every note (and every key) starts it again, sweeping the
low-pass open and letting it close. With RESO up, that's the acid squelch; with the volume always open (DRONE), it's what
shapes each note.

| Knob | Setting | Range |
|---|---|---|
| K1 | **ATTACK**: how quickly it opens | 0 (2 ms: a snap) to 100 (about four seconds: a slow swell) |
| K2 | **DECAY**: how quickly it closes again | 0 (15 ms: a blip) to 100 (about four seconds) |
| K3 | **SQUELCH**: how far it opens | 0 (no sweep) to 100 |
| K4 | **KEY**: how far the note's pitch opens the filter | 0 (every note the same) to 100 (a full octave for each octave) |

- **KEY** moves the low-pass with the notes (at 50, half an octave for each octave, as Bubble Gardens always did; at 100
  it follows them exactly) and deepens the sweep for higher notes: high notes open brighter, low ones stay dark.
- **Harder notes** open it further too.
- MOOD lengthens ATTACK and DECAY either side of 12 o'clock, as the envelope's.
- On **LEGATO**, a tied note doesn't start it again: the sweep carries on through the phrase.

## 10. FX: the effects

The reverb and the echo first: how much of each on one page (since v2.7), then their settings; then the rest.

### REVERB (FX; new in v2.2)

![REVERB](img/reverb.png)

| Knob | Setting | Range |
|---|---|---|
| K1 | **AMOUNT**: how much of the whole patch goes in | OFF to 100 |
| K2 | **TYPE** | the five below |
| K3 | **DECAY**: how long it rings (REVERSE: how long a stretch it turns round, too) | short to long |
| K4 | **TONE** | dark to bright |

AMOUNT is a send: it's how much goes into the reverb, not how loud the reverb is, so what's already ringing carries on when you turn
it down. How long for is DECAY's.

AMOUNT is one knob for the whole patch, and it stays **clean**: the balance between the four oscillators is kept underneath, the
bass left dry (or nearly, in TEMPLE) and the beds held back, so turning it up never washes out the low end. REC deals the
balance with each roll; turn a dry patch up and it's worked out for you. To change one oscillator's share, or have the loud or
the quiet notes go in more, use **SENDS** (EDIT three times).

| Type | What it is |
|---|---|
| **ROOM** | a small room round the sound: a fifth of a second to a second or two |
| **SPRING** | two springs, as in an old amp: boingy and splashy, the highs dripping in after the lows |
| **AMBIENT** | huge and slow, gently moving: up to about ten seconds or more |
| **REVERSE** | the last moment played backwards, swelling up, in a small space |
| **GRAINS** | a cloud: grains of the last half second or so, some backwards, some an octave up or down, blurred into a long space |

### ECHO (FX twice; new in v2.2)

![ECHO](img/echo.png)

| Knob | Setting | Range |
|---|---|---|
| K1 | **AMOUNT**: how much of the whole patch goes in, so how loud the echoes are (clean, as the reverb's) | OFF to 100 |
| K2 | **TYPE** | CLEAN (one plain delay), PING PONG (left, right, left), TAPE (wow and flutter, each repeat darker and thinner; turn TIME and the repeats bend in pitch as the tape speeds up or slows down) |
| K3 | **TIME** | 15, 40 and 90 MS, then in time: 1/32, 1/16T, 1/16, 1/8T, 3/32, 1/8, 1/4T, 3/16, 1/4, 5/16, 1/2T, 3/8, 1/2 (T a triplet; one too long for a slow tempo is halved, still in time) |
| K4 | **FEEDBACK**: how many times it repeats before dying away | one to a great many; never running away |

(Until v2.9 FX had a REVERB + ECHO page in front of these two, with both amounts and the VELOCITYs. FEEDBACK was REPEATS, 3/16 was
1/8D.)

**Making them move.** Every send, the REVERB's DECAY and TONE and the ECHO's TIME and FEEDBACK are places in the wiring
(the MATRIX, below), for LFOs, lanes and cables. The one to try first: a cable FROM **VEL 1** (how hard sequencer 1's
notes are) TO **A ECHO**: the hard notes thrown out into the echo, the soft ones left dry.

REC deals the types, the settings and the sends to suit the personality (the bass left dry, or nearly, except in
TEMPLE; one roll in ten dry, never TEMPLE's); FX held + REC deals them again. Patches saved before v2.2 come in with
every send at 0, sounding as they did.

**Going back** to a firmware before v2.2 isn't safe for your patches: the older one doesn't know the new wiring, and can
start over with none of them.

### EFFECTS (FX three times)

![EFFECTS](img/fx.png)

| Knob | Setting | Range |
|---|---|---|
| K1 | **CHORUS**: how much, of the kind EFFECTS 2 says | dry to lush |
| K2 | **LO-FI**: tape, digital, distortion or fold, as EFFECTS 2 says | a touch to a lot |
| K3 | **COMP**: a compressor squeezing the voice together (its make-up automatic: turning it up never dips the level) | glue to pumping |
| K4 | **WIDTH**: how far apart the oscillators' pans spread (and, under halfway, how far an LFO pans them). Yours: a roll keeps it, except that BLOOM brings it down to 20 at most (near mono), FIZZ to 45 (since v2.1; 20 before) | mono to wide |

They work on the whole voice, after the envelope, in this order: LO-FI, CHORUS, the REVERB and ECHO (since v2.2, above),
then COMP. (Each oscillator has an ENTROPY of its own, on the
OSCILLATOR page, before the mix: its wave pulled out of shape inside the patch, where the cables pick it up.)

### EFFECTS 2 (FX four times)

![EFFECTS 2](img/fx2.png)

Each effect's character: the amounts stay on EFFECTS. Every change glides, never a click.

| Knob | Setting | Sweeps |
|---|---|---|
| K1 | **CHORUS**: the kind of chorus | JUNO I (one voice a side, slow, the sides opposite: a Juno's I) → JUNO II (quicker and deeper) → ENSEMBLE (three voices a side, a slow sweep and a quick shimmer: string-machine lush) → WARBLE (one slow, deep, drifting voice: seasick) → **VHS** (mostly the wobbling copy, both sides together: a gentle tape-like pitch drift, about 10 cents, slow and wandering, with a little flutter) |
| K2 | **LO-FI**: the kind of lo-fi, four in a row, each fading into the next (both at full between two) | **TAPE** (wow and flutter: the pitch wobbling slowly and quickly, the top softened, a little squeeze) → **DIGITAL** (fewer samples and fewer bits: crunch and aliasing) → **DISTORTION** (driven into a soft, slightly lopsided clip: warm at first, a fuzz further on, its top softened as it's pushed) → **FOLD** (the wave folded back on itself, a Buchla's or a Serge's: a round warmth at a little, glassy and ringing at a lot). The screen names it: TAPE, TAPE+DIG, DIGITAL, DIG+DIST, DISTORT, DST+FOLD, FOLD. The distortion and the fold work on the wave's shape, not on how loud it is, so they bite the same on a quiet patch as a loud one; LO-FI on EFFECTS 1 is how much. (Since v1.7: before, this went from TAPE to DIGITAL; a patch saved before comes in with its TYPE in the first third, sounding as it did) |
| K3 | **COMP**: the compressor's mode | GLUE (10 ms attack, ~350 ms release, 2:1: clean, holding it together) → SP-404 (fast and squashed hard into tape saturation, its top softened: loud, dusty, crunchy) → FOLD (into a wavefolder: metallic) |
| K4 | **PANNING**: where the oscillators sit | SPREAD → BLEND → AS SET → MOVE |

**PANNING:**

- **SPREAD** (all the way left): the four at fixed places, A hard left, B left of centre, C right of centre, D hard
  right.
- **AS SET** (the middle): each at its own PAN (TUNING).
- **MOVE** (right of the middle): a random panner. Each oscillator is thrown somewhere new on each of its notes and
  glides there: a gentle drift just past the middle, quick wide jumps at the top.
- In between, it blends. WIDTH (EFFECTS) still scales all of it.

COMP's level is matched as it plays: turning it up, or changing its mode, changes the character, never the volume.

Patches from before v0.6 come in with the chorus off (JUNO I), their lo-fi as it was, COMP on GLUE and PANNING as it
was. (DRIVE on EFFECTS became CHORUS in v0.6.)

### EFFECTS 3 (FX five times)

A **frequency shifter**, Bode-style: every partial moved by the same number of Hz, so they leave their harmony.

| Knob | Setting | Range |
|---|---|---|
| K1 | **SHIFT**: how far, down (left) or up (right) | -300 to +300 Hz, fine near 0 |
| K2 | **SHIFT MIX**: how much of it (0 off) | |

Just off the middle (a Hz or two) it's a slow swirl, a barber-pole phaser; further out, metallic and bell-like, then
clangorous. It comes before the CHORUS. Patches from before v0.7 come in with it off.

### FREEZE (FX six times; new in v3.1)

![FREEZE](img/freeze.png)

What the **FREEZE** black key does (section 15). One setting for everything, kept, whatever you roll or load.

| Knob | Setting | Range |
|---|---|---|
| K1 | **MODE** | **PLAIN**: the music stops, the frozen sound holds. **PUMP**: the music stops too, but its notes, silent, still duck the frozen sound, as a sidechain does: it pumps to the rhythm by itself (on the beat, where there are no notes). **UNDER**: the music plays on over it, and pumps it. **BOTH** (to begin with): held, or latched with OCT-, PLAIN; latched with OCT+, UNDER |
| K2 | **PUMP**: how far the notes duck it (PUMP and UNDER) | 0 (not at all) to 100 |
| K3 | **LEVEL**: how loud it is under the music (UNDER) | 0 to 100 |
| K4 | **LIFE**: how much it moves by itself | STILL, CALM, ALIVE, WILD |

On BOTH: hold FREEZE and everything stops; tap OCT+ and let go, and the music drops back in over the drone. FREEZE again, or OCT+, lets it go.

## 11. LFO: the matrix, the LFOs and MOTION

### MATRIX (LFO)

![MATRIX](img/matrix.png)

The matrix shows the whole patch (since v2.4; before, only the oscillators and their cables):

- in the middle the four oscillators round the filter (**F**), each circle ringed by its wave and swelling as it sounds;
  a hidden one is dim;
- along the top the six LFOs (**L1** to **L6**), dim when nothing's patched from them;
- at the sides the two sequencers (**S1**, **S2**), a line to each oscillator they play, brighter as it sounds;
- along the bottom the effects, in the order the sound goes through them: SHFT (the frequency shifter), CHOR, LOFI,
  REV, ECHO, CMP (COMP) and WID (WIDTH), with each oscillator's sends running down to REV and ECHO;
- and, when something's patched to them, **ENV** (the attacks and decays), **MIX** (TANGLE, SWING, VECTOR) and **KEYS** (the black keys, since v3.4: white
  while one's pressed).

Each cable, LFO and lane is a curve sagging from where it comes to where it goes, in its source's colour (the
oscillators' own, the sequencers amber, the LFOs blue), brighter as it moves; a cable into its own oscillator is a small
loop above it. The chosen slot is drawn white. STYLE PATCH (VISUALS) shows it over the whole screen at home.

The matrix has **eighteen slots**: ten cables, six LFOs and the two sequencers' **lanes**. Choose one with **K1 (SLOT)**
or the **SELECT** knob.

| Knob | A cable (slots 1 to 10) | An LFO (slots 11 to 16) | A lane (17, 18) |
|---|---|---|
| K1 **SLOT** | CABLE 1 to CABLE 10 | LFO 1 to LFO 6 | LANE 1, LANE 2 |
| K2 **FROM** | OFF, an oscillator (A, B, C, D), a sequencer's melody (SEQ 1, SEQ 2) or its velocity (VEL 1, VEL 2: since v2.2) | its shape (SEQ 1 or SEQ 2: a sequencer's melody) | SEQ 1 or SEQ 2 (its lane: a value on every step) |
| K3 **TO** | from an oscillator: another's input, its own, a cutoff, or (since v2.2) an effect; from a sequencer: any destination an LFO has | any destination | any destination |
| K4 **AMOUNT** (**HOW OFTEN**, into a black key) | how deep, 0 to 100 | its depth, 0 to 100 | how much, 0 to 100 (0: off) |

![A lane's slot](img/matrix_lane.png)

So a sequencer is a source four ways. Its **melody**: a cable FROM SEQ 1 or SEQ 2 (as many as you like, one cable for
each place: the filter, a decay, the chorus, all following the tune), or an LFO on the SEQ 1 or SEQ 2 shape; low notes
low, high notes high, sliding note to note. Its **lane** (LANE 1, 2): a separate row of values written on its steps,
nothing to do with the notes' pitches, sliding from one to the next (the same as on SEQ's LANES page). Its
**velocity** (since v2.2): a cable FROM VEL 1 or VEL 2, or an LFO on that shape: hard notes push up, soft ones down. And FUNC and
SLEW, the LFO shapes, from its notes.

**Every LFO destination**, for LFOs, lanes and a sequencer's cables: any oscillator's SHAPE, RING, SYNC, PAN or LEVEL;
the LOW-PASS, HIGH-PASS, RESONANCE; DECAY, F.DECAY, ATTACK, F.ATTACK; SQUELCH (the FILTER ENV's depth); CHORUS and
LO-FI (their amounts); SHIFT (the frequency shifter's Hz, heard with SHIFT MIX up); WIDTH; TANGLE (every cable's
depth); GATE 1, GATE 2 (each sequencer's note lengths, a quarter to four times); BUSY 1, BUSY 2 (each sequencer's
ACTIVITY: more notes or fewer); COMP, SHIFT MIX and LO-FI TYPE (tape to fold); SWING; RATE 1, RATE 2 (each
sequencer's speed, up to three steps of its RATE knob either way: half time, double time and between); ACCENT 1,
ACCENT 2 (how many of each sequencer's notes are accented); VECTOR X and VECTOR Y (below); and, after them, each oscillator's ENTROPY; and since v2.2 each oscillator's
REVERB and ECHO (its sends), REV DECAY, REV TONE, ECHO TIME and FEEDBACK; and last of all, since v3.4, the eleven **black keys** (KEY FREEZE and the
rest: next). None of them bends a pitch, so nothing goes out of tune.

**The black keys, pressed for you** (new in v3.4). The last eleven places in every TO list are the performance effects: **KEY H-PASS, KEY REVERB,
KEY ECHO, KEY OCT DN, KEY OCT UP, KEY CABLES, KEY LFOS, KEY FREEZE, KEY STUTTER, KEY SCATTER** and **KEY L-PASS**. From the start of the list turn K3
**left** and you're on them at once. Whatever's patched there presses that key and lets it go, by itself, and the key **lights up** while it's down.

![An LFO pressing FREEZE](img/matrix_key.png)

- **K4 becomes HOW OFTEN.** The key's down while the source is near its top: a low setting catches only its peaks, 100 its whole upper half, so about
  half the time.
- **Always in time**: a key goes down and comes up on the sixteenths, so it sits with a kick whatever's pressing it.
- **An LFO** gives a pattern in bars. SQUARE: down for half of each turn, whatever K4 says. RAMP: down at the end of each turn (RAMP, 2 BARS, HOW OFTEN 50
  is the last two beats of every two bars). SAW: at its start. RANDOM: by chance, one throw each turn of the LFO.
- **A lane** presses it on the steps where its row of values is high. **SEQ 1** or **SEQ 2**: on the high notes. **VEL 1** or **VEL 2**: on the hard notes (turn
  DYNAMICS up, or every note may be as hard as the last and nothing's pressed). **An oscillator's cable**: when that oscillator is at its loudest. All
  of these are judged against their own last few bars, and none holds a key longer than about a bar without moving.
- **Several at once** is fine, unlike under your fingers: FREEZE with STUTTER chopping it, REVERB over the lot.
- **Your own fingers win**: a key you hold or latch plays over the ones being pressed for you. Stopped, nothing's pressed.
- REVERB and ECHO pressed this way are thrown a little less hard than by hand, and ring on for less, so they don't pile up.
- FREEZE pressed this way is FREEZE **held**: the music stops while it's down, unless FREEZE's page (FX six times) has it play on.

Good first ones: an LFO on RAMP, 2 BARS, to KEY FREEZE at 50 (the end of every two bars hangs in the air); an LFO on RANDOM, 1/4, to KEY STUTTER at 60; a cable
FROM VEL 1 to KEY REVERB at 70 (the hard notes splash).

**In REC, or only by hand**: a new roll starts with none of these, unless **KEYS IN REC** is ON (GLO five times, K4; section 12): then REC patches some itself.
What you patch by hand plays either way. To stop one, turn HOW OFTEN to 0.

**For one clip only**: hold the clip's white key as you turn K3 or K4 here. HOW OFTEN at 0 for the track and turned up holding a FILL, and the FREEZE only
comes on the fill.

**VECTOR X and Y** (as a Prophet VS's joystick): the mix moved round the four oscillators as corners, A and B along the bottom, C and D along the top. An LFO on VECTOR X slides from the left pair to the right; one on Y from the bottom to the top; both together circle round all four. At a corner its oscillator comes up (to twice), the far ones fade out; with nothing on them, the mix is as set.

![An LFO's slot](img/matrix_lfo.png)

**A cable's inputs** (TO), on any of A, B, C, D:

| Input | What the cable does to it |
|---|---|
| **FM** | pushes its frequency up and down at audio rate: frequency modulation, the classic growl, clang and bell |
| **PM** | pushes its phase: phase modulation, cleaner and glassier than FM, its pitch steadier |
| **SHAPE** | sweeps its SHAPE at audio rate: buzzing PWM, shimmering folds, gurgling vowels |
| **RING** | multiplies its level: ring modulation at full, metallic and inharmonic; AM (tremolo, rough at audio rate) below |
| **SYNC** | restarts it each time the source's wave rises through zero: hard sync's tearing; the struck types struck again (each restart eased over a few samples, so it tears without clicking) |
| **EXCITE** | the source's sound plays the oscillator's body: a STRING or BOWED's string, a PING or MODAL's resonances, SCANNED's masses, NOISE's resonance, VOICE's formants (a BUBBLE plucking a string, noise bowing a bell). On the other types it gently pushes the phase |
| **FOLLOW** | the oscillator's level follows the source's loudness: it sounds when the source does, like a sidechain or a vocoder's band |
| **ENTROPY** | (v1.7) pushes its ENTROPY at audio rate: the cycle's warp and the bend thrown about by another wave, a growling, tearing pulse-width modulation |

or the voice's **LOW-PASS** or **HIGH-PASS** cutoff, at audio rate.

Since v2.2 an oscillator's cable reaches the effects too: any REVERB or ECHO send, REV DECAY, REV TONE, ECHO TIME,
FEEDBACK, CHORUS, LO-FI, LO-FI TYPE, COMP, SHIFT, SHIFT MIX and WIDTH. There its loudness does the moving, not its
wave: the louder the bass, the more lo-fi, say.

A cable into **its own** oscillator is feedback (an FM or PM into itself: a sine grows a saw's edge, then noise); its
depth is held back so it can't run away. **TANGLE** (MOTION, below) scales every cable together and makes
their depths wander, tangling and untangling by themselves.

**An LFO's destinations** (TO): any oscillator's **SHAPE**, **RING** or **SYNC**, the **LOW-PASS**, **HIGH-PASS** or
**RESONANCE**, any oscillator's **PAN** or **LEVEL**, the ENVELOPE's **DECAY** (and so its release) or **ATTACK**, the FILTER ENV's **F.DECAY** or **F.ATTACK** (the
decays up to two octaves of time, the attacks three, longer or shorter: notes that stretch and shrink, swell or snap
as it moves). You set an LFO's destination on the **MATRIX** page: pick its slot with K1, then TO with K3; these four
are at the end of the list, after the LEVELs. (Not the pitch, from v0.6: a wobbling pitch only put things out
of tune; an old patch's LFO there now does nothing. For a gentle drift, the CHORUS's VHS.) What each does:

| Destination | An LFO there |
|---|---|
| SHAPE | sweeps the timbre, half its range either way |
| RING | dips its level: tremolo |
| SYNC | each rising edge strikes it again: an LFO playing rhythms on PING, BUBBLE, STRING |
| LOW-PASS, HIGH-PASS | sweeps the cutoff, up to two and a half octaves either way |
| RESONANCE | moves the resonance |
| PAN | moves it across the stereo |
| LEVEL | fades it in and out |

### LFOS (LFO again)

![LFOS](img/lfos.png)

| Knob | Setting |
|---|---|
| K1 | **LFO**: which, 1 to 6 |
| K2 | **SHAPE** |
| K3 | **RATE** |
| K4 | **RESTART**: OFF, SEQ 1, SEQ 2 or ANY NOTE: the LFO's cycle begun again at each of those notes (key sync) |

**The fifteen shapes:** SINE, TRIANGLE, RAMP (rising), SAW (falling), SQUARE, **RANDOM** (sample and hold: a new
random value each cycle, held), **SMOOTH** (random wander: a new random value each cycle, slid to), **SEQ 1** and
**SEQ 2** (a sequencer as a source), **FUNC 1** and **FUNC 2** (a function generator) and **SLEW 1** and **SLEW 2**
(a sequencer's melody, slewed), and since v2.2 **VEL 1** and **VEL 2** (how hard a sequencer's last note was). The rolls favour RANDOM and SMOOTH.

**FUNC 1 and FUNC 2** are a function generator, like Make Noise's Maths: each note of that sequencer starts a rise
(a quarter of RATE's time) and a fall (the rest), from wherever it is. RATE sets how long: a 1/16 blip to a 32-bar
swell. Into the LOW-PASS it's a second filter envelope; into a LEVEL, a swell on every note.

**SLEW 1 and SLEW 2** follow that sequencer's melody like SEQ 1 and 2, but glide from note to note at a steady speed:
RATE how slowly (the whole range in that time). Into a SHAPE, the timbre portamentos with the tune.

**SEQ 1 and SEQ 2** follow that sequencer's melody: low notes low, high notes high, a new value with each of its notes
(its RATE shows ITS NOTES). It slides there over about 10 ms, so it never clicks: the timbre, the filter or the stereo
moving with the tune.

**The twenty-three rates:** tied to the tempo, **32 BARS, 16 BARS, 8 BARS, 4 BARS, 2 BARS, 1 BAR, 1/2, 1/4, 1/4T, 1/8,
1/8T, 1/16, 1/16T** (in phase with the bars, and with Expectation Reality when they share a clock; with RESTART on, in
phase with the notes instead); or free, **0.05, 0.1, 0.25, 0.6, 1.5, 4,
9, 20, 45 and 110 Hz**, the last few at audio rates, for chaos. (The rolls keep FIZZ's and BLOOM's LFOs at an eighth
note or 4 Hz and slower: faster, on a level or a timbre, it turns into a buzz.)

### MOTION (LFO three times)

![MOTION](img/motion.png)

| Knob | Setting | What it does |
|---|---|---|
| K1 | **LINK** | how much Expectation Reality steers it: the garden dipping under its kick (up to about 7 dB, back within an eighth), its snare rolling the next note into three |
| K2 | **TANGLE** | how hard every cable bites: 0 untangled (four clean oscillators), 50 as dealt, 100 twice as deep; and the more you turn it up, the more each cable's depth wanders on its own, tangling and untangling by itself |
| K3 | **FLOW** | how much the LFOs move things: 0 still, 50 as dealt, 100 twice |
| K4 | **CHAOS** | at random, on every step: skipped notes, rolls of two to four, octave throws, a note played again, a stray note from the scale; and the patch destabilised, like an old modular warming up: each oscillator's pitch wandering on its own (a few cents, up to most of a semitone at 100), the timing loosened |

TANGLE is the fastest way to hear what the cables do: turn it to 0 and back.

## 12. GLO: macros, personality, visuals, scale

### MACROS (GLO)

![MACROS](img/macros.png)

The same four as After Images and Expectation Reality:

| Knob | Macro | Left | Right |
|---|---|---|---|
| K1 | **MOOD** | dark and blurred: the filter lower, softer attacks, longer tails | bright and blurred: the filter higher, SQUELCH stronger, softer attacks, longer tails |
| K2 | **ACTIVITY** | only each sequence's strongest notes (0) | every ghost (100); 50 plays them as written |
| K3 | **EVOLVE** | the sequences loop exactly, the balance as set (0) | the sequences rewrite themselves, the balance shifts in sections (below) |
| K4 | **DRIFT** | everything as you set it (0) | the ambient mixer: the sound always drifting (below) |

**MOOD.** At **12 o'clock** the patch is exactly as set. Turned either way the notes lengthen (up to about twelve
times as long at either end: softer attacks, longer
DECAY, and the filter envelope's too), so they blur together; to the left the sound gets darker (the low-pass
lower, about two octaves at the end), to the right brighter (the low-pass higher, SQUELCH deeper). Since v2.9 the whole sound tilts
with it too, and the automatic balance (section 19) goes where MOOD points: before that it quietly put back most of what
you turned.

**EVOLVE.** Turned up, each sequence rewrites itself at its loop's end, now and then (more often as you turn it up),
a note at a time: moved a step or two, a note growing from a ghost or fading into one, a roll added or taken away,
an octave thrown, two steps swapped, a slide. **Past 25** the steps' own chances come in (PROB's especially). **Past
60** each sequencer wanders a degree or two up or down the scale, and back. SAVE keeps the rewrites: a saved patch
comes back exactly as it had become.

EVOLVE also moves **the balance in sections**, as After Images' does: every two bars, now and then (more often as you
turn it up), one of the heard oscillators drops out, comes back in, or moves to a new level, gliding there over a couple
of seconds. Never all of them out at once; at 0 they all come back as set. (Hidden modulators keep working throughout.)

**DRIFT.** The ambient mixer, as After Images' is. Turned up, the four oscillators slowly fade in and out (each at its
own pace, so they never move together, and never all away at once), wander round the stereo, and their timbres morph;
the filter breathes, and the effects' amounts (CHORUS, LO-FI, COMP) morph too. The sound never quite settles. Past
12 o'clock it heads into **crazy territory**: everything wanders up to five times quicker and much further, the timbres
morphing hard, the filter sweeping octaves and its resonance singing, the notes stretching long and snapping short
(both envelopes' decays), the effects swelling, the cables tangling; never the pitch, so it stays in key. At 0
everything stays as you set it. (What DRIFT did before v0.3 has moved: the cables tangling to TANGLE, the pitches
wobbling and the timing loosening to CHAOS.)

### PERSONALITY (GLO twice)

![PERSONALITY](img/pers.png)

What REC deals. Each is made to sit with one of Expectation Reality's, at its tempo:

| Personality | With | BPM | It deals |
|---|---|---|---|
| **FIZZ** | BRAINDANCE | 140 | **Since v3.3: short notes, no drone.** VCA **ENV**, DECAY 30 at most, VOICES dealt between **ONE**, **PAIRS** and **EACH**; what was the **bed** plays short notes with the bass instead of being held open. The rest as v2.1 to v3.2: **Since v2.1 (a draft, after the owner's references: Autechre and Richard Devine): bright, grainy, detailed, never silent.** VOICES **EACH**, the top left open, four sounds with their own jobs: a **lead** of metallic or digital tone (FM, CZ, BITS, LOGIC, SYNC, TERRAIN, a wavetable) whose notes hop onto the **detail**, small struck, grained or whistling sounds an octave up (MODAL, PING, GRAINS, NOISE, BITS, LOGIC); a **bass** line an octave down (FM, CZ, REESE, SYNC, a saw); and a quiet **bed** held open underneath, slowly churning (GRAINS, CHAOS, TERRAIN, SCANNED, NOISE, BOWED, a wavetable). ENTROPY on all four for grain, a digital crush two rolls in five; the lead cut up and mutating (GLITCH, MUTANT, PHASE, EUCLID, TURING, now and then RATCHET) on 9 to 16 steps, its timbre or grain moving each step; the bass sparse against it; wider, each note placed (PANNING). Before v2.1: Warp-style braindance, dark and rhythmic (since v1.5). The first sequencer a **lead** whose interest is its rhythm, on a few notes (half an octave, sometimes one), sparse and mostly in eighths (since v1.7: room between the notes): a fragment mutating (MUTANT), two phases drifting (PHASE, often on an odd length), a Euclid pattern in eighth-note triplets or dotted eighths, a chance pattern (PROB), now and then notes rolled into bursts, a cell cut up, a bouncing ball; six rolls in ten it hops between its sounds (RANDOM, CYCLE or WAVE SEQ),  and its timbre moves in a figure (a lane), now and then at random each step. Its sound an **SH-101** saw with a quick filter blip (not acid), a **Juno** now and then, a **CZ** bend or resonant zap, a **DX** growl, a crushed **BITS** lead or a **wavetable**, sometimes driven; the filter open (since v1.6: defined, not woolly), the notes short, no LO-FI, a light chorus, the lead louder than the bass; hopping, it hops to a sound with a character of its own (a DX growl, a CZ zap, a FOLD or a REESE). Since v1.7 the lead's ENTROPY up now and then (warped or bent, now and then grained), sometimes thrown each step by an LFO, and two rolls in five a LO-FI DISTORTION or FOLD, bright and close (never tape or the crush). The second a **bassline** off the kick's 1 and 3, sparse, two bars mostly (or a sparse line in eighths): a **DX "Lately"** FM bass, a **REESE** or an SH-101 square, a sub an octave under each. Dark scales only (Phrygian and harmonic minor most, minor, hirajoshi, the minor pentatonic rarely) |
| **BLOOM** | FLOORS | 130 | **Since v3.3: warehouse techno, driving, hypnotic, polyrhythmic.** A dark **bass** (FM, a saw, a sub, CZ, a REESE, an 808) rolling in sixteenths between the kicks, on one note with another now and then, its accents falling every third, fifth or sixth step or on the off-beat; a **tick** of hiss, metal or noise with it; a **stab** (FM mostly, a REESE, a saw, CZ, a wavetable, a BONGO) on a figure of its own, 3, 5, 7, 6 or 9 steps mostly, turning over against the four, its **partner** (a small metal or glassy sound, or itself a fifth up) in with it or answering it; the same thing round every four bars. All of it short (GATE, now and then ENV; VOICES EACH, or PAIRS); a dotted echo, the filter moving over eight and sixteen bars, driven a little half the time. It plays in full with ACTIVITY at 0 (before, that left a bass note between each pair of kicks and little else). One roll in four has a little air held open under it. **v2.1 to v3.2: peak-time hypnotic techno.** VOICES **EACH**, the top open: a rolling **bassline** (BASSLINE, in the gaps of a four-on-the-floor kick) on an FM growl, a REESE, a saw or a sub; **stabs** on a length against the bar (3, 5, 6, 7, 10 or 12 steps), a fifth apart or alone, on a REESE, KEYS, a wavetable or FM, a metal ping over them now and then; the filter snapping each stab and swept slowly over bars; a **bed** of dark air or hiss held underneath (HOLD); now and then driven (LO-FI DISTORTION). Before v2.1: techno, dark, round, not acid. The first sequencer a driving **bassline** off every beat (a SUB, a dark FM bass or a REESE, with a saw under it), a bar long mostly, sixteenths full; the second leaning against it (**polymetric**, three against four mostly), sparse, on half an octave: either **dub-techno stabs** (two oscillators a fifth apart, or one alone: FM, saws, folds or REESE mostly) or a hypnotic **plucked line** (PING or STRING). Dark scales, the filter low; little resonance or squelch; one to three cables, into the timbres and the filter; GATE; GLUE; a chorus always |
| **TEMPLE** | CLOUDS | 65 | **Since v2.1, a facelift toward Tim Hecker and Oneohtrix Point Never: modern ambient drone.** VOICES **EACH**: two **drones** held open (HOLD) a third or a fifth apart on a slow line (FALL, DRUNK or MELODY, a bar or two a note), bowed, wavetable, scanned, REESE, VOICE, GRAINS or CHAOS, swelling and saturating slowly (their levels and ENTROPY breathing); over them an **arpeggio** of glass or Juno-like pulses (ARP, TURING or MUTANT, eighths or sixteenths), or three rolls in ten only sparse glints; a **texture** of hiss or grains held under it all; an ensemble chorus, LO-FI DISTORTION (Hecker's saturation) or worn tape, SP-404 now and then, a shimmer (the frequency shifter) one roll in four. Before v2.1: slow, harmonious, ambient and meditative drones: always **DRONE**, VOICES **PAIRS**; sines, bowed tones, soft FM and vowels, barely folded folds (a string, a ping or KEYS now and then; one roll in ten a quiet breath of noise an octave down); both sequencers **FALL** on the home chord's notes, quarter-note steps on long loops; the filter mostly closed and soft, its envelope swelling each note in over half a second to a few seconds; no pitch movement, smooth slow LFOs only (nothing faster than 0.6 Hz); the cables only a gentle glassy PM; consonant scales; nothing driven, no breaks (since v1.5); since v1.7 one sound in three a gentle ENTROPY (its cycle warped, no more), now and then breathing on a sine over four or eight bars, and one roll in three a LO-FI FOLD barely turned: a round warmth, glassy at most |
| **SWAMP** | IMPLODE | 85 | **Since v2.1: lo-fi hip hop and Burial.** VOICES **EACH**. Two rolls in three: **7th chords** on KEYS (or a soft wavetable) a bar each, a **sub** on their roots, a **voice** singing a few notes, sliding (or a pluck, an e-piano, a bowed tone); one in three Burial's side: a ghostly pad drifting (FALL, two bars a note) and the voice in sixteenths, chopped and sliding. Always the **crackle and rain** of an old record held underneath (a NOISE hiss, HOLD, its ENTROPY breathing), worn tape, a VHS or WARBLE chorus's wobble, SP-404 mostly, swung (55-70). Before v2.1: lo-fi, two ways, VOICES **PAIRS**. Three rolls in four (since v1.5) **LO-FI CHORDS**: the first sequencer CHORDS, a 7th chord on **KEYS** a bar or two each, comped now and then, a soft pad or a bell an octave over them (no sub: light, not deep); the second a **simple melody** (MELODY mostly, MARKOV or DRUNK) in eighths or quarters over an octave, on a pluck mostly (PING), a voice, an e-piano, a sine or a warm saw, in the chords' octave (an octave up was twee); a chorus, a little tape, GLUE, nothing driven or crushed; minor mostly, Dorian, harmonic minor or Phrygian now and then, never major (since v1.7). The fourth roll **experimental and broken**: the first sequencer **slow** (FALL, DRUNK, MELODY or TURING, a step every bar to every two bars): long bowed tones, breathy vowels, wavetables, KEYS or strings; the second **fast and broken** (GLITCH, MUTANT, TURING or RATCHET in 1/16T, 1/32, 1/16 or 1/8T): pings and CZ resonance, or crushed BITS and BUBBLE; heavy tape and digital lo-fi, sometimes the frequency shifter swirling, **BREAKS** up; since v1.7 its experimental side two rolls in five past the digital crush into LO-FI DISTORTION or FOLD, and ENTROPY on its sounds |
| **DIMENSIONS** (v2.9) | any | 116 | **Modular bleeps and bloops, in key, with no sequencers.** VOICES **EACH**: a bleep, a second voice, a bloop two octaves under them and a hidden modulator, all in each other's FM and PM, played by the web: DIVIDERS, CROSSTALK, KRELL, BURSTS, CHANCE or LOOP (SEQ, THE WEB). Rooms, springs and echoes round the top two; the bloop dry |
| **ENTITY** (v2.9) | any | 140 | **The raw one: no scale, no sequencers.** The same modular pushed until it breaks: deep feedback FM, oscillators chopped, swapped and torn, through distortion and folding: SHORT CIRCUIT, MELTDOWN, RIPPED CABLES or RIOT |

Choosing a personality changes what the **next** REC deals; the patch playing stays. Stopped, it brings its tempo.

**Temperaments** (new in v1.2). Every REC (and SEL + REC) is also dealt a temperament, shown in the popup:

| Temperament | How often | What it deals |
|---|---|---|
| **TAME** | FIZZ 20%, BLOOM 35%, TEMPLE 65%, SWAMP 35% | the personality's patch as it always was: clean and gentle |
| **ALIVE** | about 40-45% | the cables twice as deep; one or two cross-modulation cables back (FM, PM, RING, SYNC, EXCITE, FOLLOW), only ever between oscillators playing the same notes on whole-number ratios, so in tune; now and then a new type (SCANNED, MODAL, TERRAIN...), a VECTOR morph, a hopping voicing (RANDOM, CYCLE, WAVE SEQ), a DX ALGORITHM; the chorus off a third of the time |
| **FERAL** | FIZZ 35%, BLOOM 20%, TEMPLE never, SWAMP 20% (never on its LO-FI CHORDS) | the cables three times as deep, two or three cross-modulation cables, one or two of the strange types (CHAOS, LOGIC, GRAINS...), an oscillator driven, an LFO gurgling quickly on a timbre, the compressor sometimes SP-404 or FOLD, the chorus mostly off, and now and then the second sequencer glitching (GLITCH, MUTANT, RATCHET or PROB) |

Since v1.5, FIZZ's lead is a rhythmic part on a few notes (no riff), its bass a thin BASSLINE off the kick's 1 and 3 most times; BLOOM's bass a driving BASSLINE off every beat most times, its stabs sparse and polymetric; REC deals no PROGRESSION. TEMPLE's temperament keeps it gentle (no grit, no breaks, only a glassy PM), and SWAMP's LO-FI CHORDS keep their sounds clean whatever the temperament. Each personality leans its own way: FIZZ towards DX ALGORITHMS, LOGIC, CHAOS and a lead hopping between sounds, BLOOM calmer, towards in-tune FM, TEMPLE towards VECTOR morphs, SCANNED, MODAL bowls and GRAINS clouds, SWAMP towards all of the strange ones. Turn TANGLE down (MOTION) to calm a FERAL patch, or up to push a TAME one.

**ALGORITHM** (**ALGO**, K4 on this page; new in v1.2; the knob shows its number, the line above names it in full): the four oscillators as a DX100's four FM operators, A B C D as its operators 1 2 3 4, wired in one of its eight layouts:

| ALGORITHM | The wiring (an arrow: modulates) | Heard |
|---|---|---|
| OFF | the cables only, as before | all four |
| 1 CHAIN | D > C > B > A | A |
| 2 BRANCH | C and D > B > A | A |
| 3 TWO INTO 1 | C > B > A, and D > A | A |
| 4 TWO STACKS | D > C > A, and B > A | A |
| 5 TWO PAIRS | B > A, D > C | A and C |
| 6 ONE TO THREE | D > A, B and C | A, B, C |
| 7 PAIR + TWO | D > C | A, B, C |
| 8 ALL FOUR | none (four sines added) | all four |

In an algorithm a modulator isn't heard: its **LEVEL** is how hard it modulates (its brightness), and its RATIO and OCTAVE set the colour, as a DX's operators' levels and frequencies do; it always plays its carrier's notes, so it stays in tune. The brightness falls with the FILTER ENV (its DECAY), as a DX's modulator envelope does. A sequencer's note to a modulator goes to the carrier it feeds. Use SINE oscillators for the classic DX sound (SINE's SHAPE is its feedback: D's, a DX's operator 4), or any other type for something stranger. The screen draws the algorithm's wiring as straight lines. It stays as you set it: REC never changes it (since v2.6).

**DYNAMICS** (K2 on this page) is how alive the notes' touch is: the downbeats leaning in and the off-steps lighter
(a groove), the level swelling and ebbing over two bars (phrases), each step its own touch (fixed, so a line repeats
as played) and a breath of chance. Velocity also colours the **timbre**: harder notes brighter and more complex
(more FM, more fold, a wider saw), softer ones darker, and the FILTER ENV opens further on harder notes. At 0 the
notes play as written. Every roll deals some: TEMPLE gentle (20-40), BLOOM 40-60, SWAMP 40-65, FIZZ 50-75. Patches
from before v0.7 come in at 0.

**BREAKS** (K3 on this page) lets the sequencers break by themselves: now and then, on a beat, a performance
effect kicks in on its own (FREEZE, STUTTER, HALF or DOUBLE TIME, SCATTER, the LOW-PASS or HIGH-PASS, OCTAVE UP) for
one to four beats, then lets go. 0 never; 100 often. A black key you hold or latch always wins over it.

**BREAKS and ALGO stay as you set them** (since v2.6), through REC, a new personality and the history, as ARRANGE does;
REC no longer deals them. A saved patch brings back the ones it was saved with. (Since v2.6, too, neither leaves you with
silence: BREAKS leave slow chords and drones, a bar a step or more, at their own speed, and a FREEZE landing on a rest
holds the last note instead; an ALGORITHM always has something to hear, whichever clip is playing and whatever EVOLVE has
faded out.)

Whatever the personality, every roll starts **gentle**, for you to push:

- **The octaves**: on TEMPLE -1, 0, 0 and +1 shared out between the four, so they layer without going shrill (the
  lowest to a hidden modulator when there is one). FIZZ, BLOOM and SWAMP set their own by role: the bass an octave
  down, its sub an octave under that, the lead or chords around the middle.
- **The cables at 10 or under** (out of 100): you hear them colour the sound rather than bury it in noise. Turn one up
  on the MATRIX page, or all of them with TANGLE (MOTION).
- **The sequencers sparse**: DENSITY 10 to 25, so ACTIVITY (GLO) has room to fill them up. DENSITY goes to 100 by hand.

(Patches saved as FERAL, the fifth personality before v0.4, come back as FIZZ.)

### VISUALS (GLO three times)

![VISUALS](img/visuals.png)

| Knob | Setting |
|---|---|
| K1 | **STYLE**: MATRIX (the lines, circles and squares), PATCH (the patch, as on the MATRIX page), VENN (overlapping circles, blending) or SIERPINSKI (the triangle of triangles, always zooming in, finer as the music gets busier) |
| K2 | **SPEED**: how fast the shapes mutate and the splits fall back |
| K3 | **BRIGHT** |
| K4 | **ZOOM** (since v2.4): how close in, on VENN (x1 to x4) and SIERPINSKI (x1 to x16); the others have none |

### SCALE (GLO four times)

![SCALE](img/scale.png)

| Knob | Setting | Range |
|---|---|---|
| K1 | **KEY** | C to B |
| K2 | **SCALE** | twelve, below |
| K3 | **SWING**: the off-beat sixteenths (or eighths) later | 0 to 100 (a third of a step) |
| K4 | **TEMPO** | 40 to 200 BPM (BPM IN when following a clock) |

**The scales:** MINOR, DORIAN, PHRYGIAN, MAJOR, LYDIAN, MIN PENTA, MAJ PENTA, WHOLE TONE (Expectation Reality's
eight, in its order), HARM MINOR, HIRAJOSHI, SUSPENDED, HEXATONIC. Everything that plays is locked to the scale:
the sequencers, the keys, the stepped LFOs, CHAOS's stray notes, the black keys' random notes.

**The register.** The key's root sits between C3 and B3; the second sequencer usually a third to a fifth above the
first, so the two layer rather than sit apart. OCTAVE moves each oscillator from there.

**The tempo** is 100 BPM at every power-on (as on Expectation Reality), and REC never changes it while it plays.
Stopped, REC and choosing a personality bring the personality's tempo.

### CHORDS, REC (GLO five times)

![CHORDS, REC](img/chords.png)

| Knob | Setting | Range |
|---|---|---|
| K1 | **CHORD PROG**: the progression, the chords the sequencers move through | OFF, I VI III VII, I IV VI V, I VII VI VII, I I VI VII, I III VII IV, I VI, I IV, I VII |
| K2 | **EACH CHORD**: how long each chord lasts | 1 BAR, 2 BARS, 4 BARS |
| K4 | **KEYS IN REC** (new in v3.4): whether REC patches some of a roll to the black keys | OFF, ON |

**KEYS IN REC**: ON, and every roll (REC, and SEL, HOME or LFO held + REC) comes with some of its LFOs or cables already pressing the black keys (section 11), each
personality its own: one at the end of every two, four or eight bars, and more often than not another by chance or on the hard notes. BLOOM mostly thins out
through the HIGH-PASS or freezes, FIZZ stutters and scatters, TEMPLE hangs on a FREEZE, SWAMP throws echoes. It uses one or two of the roll's LFOs for them,
and you can change any of it on the MATRIX page. **OFF** (as it starts): REC patches none, and it's yours to set by hand on the MATRIX page.

It's one setting, kept, whatever you roll or load, and changes nothing about the patch playing: only what REC deals next.

ARRANGE and TAKE TURNS were here until v2.5: they're on **CLIPS** now, SEQ's first page (section 8).

A progression moves both sequencers' notes through the scale with the chord: the whole riff, bassline and melody
shift up or down the scale together, so the hook stays the hook and the harmony moves under it. The numerals are
the scale's degrees: in A minor, I VI III VII is A minor, F, C, G. The chords change on the bar, counted from the
first beat (Expectation Reality's bar, when following its clock). The keys still play the scale as it is, and NOTES
OUT still sends the key's root each bar (so Expectation Reality's FOLLOW keeps the key). REC no longer deals progressions (since v1.5): set one here by hand if you want the harmony to move.

## 13. ARP: MIDI, channels, USB audio, Bluetooth

### MIDI (ARP)

![MIDI](img/midi.png)

| Knob | Setting | Choices |
|---|---|---|
| K1 | **CLOCK** | INT, IN, OUT, THRU |
| K2 | **NOTES OUT** | ON, OFF |
| K3 | **LISTEN** | ON, OFF |
| K4 | **CC IN** | ON, OFF |

- **CLOCK INT**: its own tempo. **IN**: following another clock, locked to its beats and bars, not just its tempo (right on them since v3.2:
  it was about 20 ms early; and started by hand with the other already running, it comes in where the other is, in time);
  Start and Stop obeyed (it waits for Start). **OUT**: leading: clock, Start and Stop out. **THRU**: following, and
  passing the clock on to USB and Bluetooth (never back where it came from).
- **NOTES OUT**: the key's root and the sequencers' notes out (section 17).
- **LISTEN**: Expectation Reality heard.
- **CC IN**: the controls below (section 18).

### CHANNELS (ARP twice)

![CHANNELS](img/channels.png)

| Knob | Setting | Default |
|---|---|---|
| K1 | **LISTEN CH**: the channel Expectation Reality's notes arrive on (its OUT CH) | 10 |
| K2 | **OUT CH**: the first of the three channels NOTES OUT uses | 1-3 |
| K3 | **CLK OFFSET** (new in v3.3), when following a clock: under 0, played that much early; over 0, late. -200 to +50 ms | 0 MS |

**CLK OFFSET** is for a rig where the garden's sound gets to the mix late, however well it follows. The usual one: the FM-1's **USB audio into an iPad
or a computer** that also makes the drums and sends the clock. The drums are heard at once; the FM-1's sound has to come back in first (86 ms late
in one recording made in AUM). Set CLK OFFSET to that, under 0 (-86 MS), and it plays that much ahead and lands on the beat. To find it: a short, clear
patch against a kick, and turn until the two sit together, or record both and measure the gap. Leave it at 0 for the FM-1's own output beside another
machine's (Expectation Reality's). It's kept with the settings, one for every patch.

**In AUM on an iPhone or iPad**, try AUM's own setting first, with CLK OFFSET left at 0. Tap the tempo, then the three dots by the metronome (Clock Options):

1. **MIDI Clock Send**: on, with **Bubble Gardens FM-1** ticked. Look here again after updating the FM-1 or unplugging it.
2. **Latency compensation mode**: **Input** if you hear the FM-1 through AUM (its USB sound mixed in there with the drums), **Output** if you hear the FM-1's
   own output beside AUM's. On Output, a USB sound mixed in AUM comes about 80 ms late.
3. **Pre-roll**: 1 bar. On Input the clock has to be sent early, and without a run-up its start can be missed.

On the FM-1, CLOCK (ARP) on IN. Top left says **BPM IN** once a clock is arriving; just **BPM**, and none is: check AUM's connection first.

### USB AUDIO (ARP three times)

![USB AUDIO](img/usb.png)

Plugged into a computer, the FM-1 is a stereo audio input: record the garden straight in.

| Knob | Setting |
|---|---|
| K1 | **OUTPUT**: MIX (all of it), or CLEAN (without the output's drive, lo-fi and compression) |
| K3 | **CONTROL**: MASTER (the volume knob sets the recording's level too), or FIXED (GAIN does) |
| K4 | **GAIN**: the recording's level, when FIXED |

### BLUETOOTH (ARP four times)

![BLUETOOTH](img/bt.png)

As After Images' and Expectation Reality's:

| Knob | Setting |
|---|---|
| K1 | **BT MIDI**: OFF (the default: the radio quiet), FIND ME (found by an iPad, a Mac or another FM-1), HOST (it connects to a device itself) |
| K2 | **DEVICE**: on HOST, the device to connect to (turn to choose) |
| K4 | **CONNECT**: on HOST, turn right to connect, left to let go |

One connection at a time; nothing to pair. Connected, it works like USB: clock, Start and Stop, notes and CCs both
ways. The line under the page's name says what it's doing (its name on FIND ME, WAITING, CONNECTED).

## 14. REC: re-patching

![REC](img/rec.png)

REC re-deals the patch. While it plays, the new one comes in at the **next two-bar line** (the popup says NEXT BAR);
stopped, at once. The popup shows its name, key and scale, and its **temperament** (TAME, ALIVE or FERAL: PERSONALITY, below; for DIMENSIONS and ENTITY, how it's patched instead); for the other rolls, how many cables it has.

| Press | What's new | What's kept |
|---|---|---|
| **REC** | everything: the oscillators, the envelope and filter, the cables, the LFOs, the sequencers, the effects, the swing, the key and scale (round the circle of fifths: below), the palette | the macros, MOTION, the tempo, ARRANGE, ALGO, BREAKS |
| **SEQ held + REC** (since v2.9), or **REC held** (about a second) | the sequencers: their types, lengths, rates, densities, which oscillators they play, their voicings, ranges, roots and lanes; the swing | the instrument, the key and scale, the effects |
| **SEL held + REC** | the instrument: the oscillators' types, shapes, ratios, octaves, drives, levels and pans, the envelope and filter, the cables and LFOs | the sequencers, the key and scale, the effects |
| **HOME held + REC** | the cables (how many, from where to where, how deep) and where the LFOs go and how deep | everything else, the LFOs' shapes and rates too |
| **FX held + REC** | the effects: the CHORUS and its kind, LO-FI and its kind, COMP and its mode, PANNING (dealt as the personality's rolls would) | everything else: the sounds, the sequences, the swing, WIDTH and LOW CUT |
| **ENV held + REC** | the envelopes and filter: VCA, ATTACK, DECAY, VOICES; LOW PASS, RESO, HIGH PASS; the FILTER ENV's ATTACK, DECAY, SQUELCH and KEY (dealt as the personality's rolls would) | everything else: the oscillators, the sequences, the cables, the LFOs, the effects, LOW CUT |
| **LFO held + REC** | the six LFOs: their shapes, rates, where they go and how deep (as the personality deals them: FIZZ and BLOOM's slow and clean, TEMPLE's and SWAMP's gentle, never a pitch) | everything else: the cables, the lanes, the sounds, the sequences, the effects |
| **EDIT held + REC** | the oscillators' sounds: each one's SHAPE moved a good way (either way), its hidden character anew (FM's partner, the wavetable's waves, KEYS' voicing, CZ's SAW or RESO, BITS' wave), its ENTROPY as the personality deals it (none on FIZZ and BLOOM) | the oscillators themselves: their types, octaves, ratios, levels and pans; and everything else |

Every roll chains the oscillators so they interact: one into the next one's pitch (FM or PM), often back again (a
loop), across into a third, the rest at random; how many depends on the personality, each dealt gently (at most 10:
turn them up by hand or with TANGLE). On FIZZ and BLOOM the cables only move the timbres (SHAPE) and the filter: one
oscillator bending another's pitch, level or sync between unrelated notes only made a grinding buzz. A noise oscillator never goes
into a pitch or a level (it would wash the notes away), only into a timbre or a cutoff.

**The key leads on.** Each REC moves the key round the circle of fifths from the last, as After Images' pieces do: up a
fifth 35% of the time, down a fifth 30% (mostly the same scale: one sharp or flat away), to the relative major or minor
15%, the same root in another mode 20%; the scales always the personality's. So a run of RECs plays like one record
moving through related keys. (Following a clock, REC keeps the key, so it stays with whatever it's following.)

**HOME held + OCT- / OCT+** goes back and forward through the last twelve patches REC replaced, at the next two-bar
line.

**HOME held + SAVE clears your changes** (new in v3.1), as an Elektron's reload does: everything you've turned since goes back at
once, in time, the sequencers running on, so you can wreck a sound and snap it back on the beat. A roll goes back to how REC dealt it, no
need to have saved it; a saved patch to how it was saved. **Rolls of a part count as changes** (since v3.2): new sequencers (REC held), a new
instrument, cables, effects, envelopes, LFOs or timbres, one or many of them, are all taken back to the whole roll (REC tapped) or the saved patch
they were rolled on, as are clip locks, re-rolled clips and what EVOLVE has rewritten. A part's roll still waiting for its bar is called off.
Gone back in the history to another roll, it's the oldest of that roll's still there. The tempo, LOW CUT, ARRANGE, TAKE TURNS and a chain stay as they are. **Press it again**, with nothing turned since,
and your changes are back: go to and fro between the two. (HOME first, then SAVE: SAVE by itself saves, and from then on that's what it goes back
to. Switched off, a roll you haven't saved goes back only to how it was when you switched on.)

## 15. The keys

**The white keys are the CLIPS** (since v2.1): sixteen parts of one track, the instrument the same in all of them. Press
one, let go, and it's next: it starts when the playing one ends (four bars, or ARRANGE's length, a fill a quarter of it), its key
lit till then, while the playing one's key flashes (since v3.0; with ARRANGE on, the clip it's going to next is lit). Each is the patterns written anew from the sequencers' own settings (a
seed of its own) and a choice of which oscillators play; nothing is stored, so a clip is always the same when you come
back to it, and your sequencer settings carry through all of them:

| Key | Clip | What |
|---|---|---|
| 1 | **INTRO** | the low sequencer's oscillators and the bed, sparser |
| 2 | **MAIN** | everything, the patterns as the patch has them |
| 3, 4 | **MAIN 2**, **MAIN 3** | everything, new patterns of the same kind (the third a little busier) |
| 5 | **BUILD** | MAIN's patterns, busier |
| 6 | **PEAK** | MAIN 2's, busiest |
| 7, 8, 14 | **B**, **B 2**, **B 3** | the B part: new patterns a fourth up |
| 9 | **BREAK** | the B part without the low sequencer's oscillators, sparser |
| 10, 15 | **FILL**, **FILL 2** | a bar of everything twice as fast and busy (the second on the B part) |
| 11 | **HALF** | MAIN at half speed |
| 12 | **SOLO** | the other sequencer's oscillators and the bed |
| 13 | **GROOVE** | the low sequencer's oscillators and the bed |
| 16 | **OUTRO** | one oscillator and the bed, sparse |

(The low sequencer: the one on a BASSLINE, else the one on the lower oscillators; the bed: an oscillator held open.)
A new patch starts over at MAIN (at INTRO with ARRANGE on).

### Clip locks (new in v2.8)

**Hold a clip's white key and turn a knob**, on any page: that setting is **that clip's own**. It comes in as the clip starts
and goes back as it ends; every other clip, and the patch itself, stay as they were.

![A clip's key held: its name in amber, its locked knobs with a padlock](img/clip_lock.png)

- **The clip playing** (its key lit): you hear the knob as you turn it.
- **Another clip**: you're setting it up for when it plays. Holding its key and turning a knob doesn't pick it; a plain tap
  still does.
- **While the key's held** the screen shows that clip's own values, its name in amber. A locked knob has an amber bar and a
  small padlock; so does it while its clip plays.
- **Turning a locked knob while its clip plays**, without holding the key, moves the clip's own value: what you hear is what
  you turn.
- **To let a clip's locks go**: hold its key and tap **SEL**.

Nearly everything can be locked: the filter and envelopes, levels, an oscillator's TYPE, the cables and LFOs, the sequencers'
settings, the effects, the reverb and echo, even the KEY and SCALE. Not the tempo, LOW CUT, ARRANGE, PERSONA or VOICES, nor
MIDI, Bluetooth, USB and the screen (it says NOT PER CLIP). There's room for **48** a patch, across its sixteen clips (some
knobs, the four sends' or a TYPE, take more than one).

The locks are kept with the patch by SAVE and come back with it, and with the history. **REC** deals a new patch with none;
re-rolling only a part (the sequencers, cables, effects, envelopes or LFOs) keeps them.

### Chains (new in v2.8)

**Hold one white key, tap others, let go**: those clips play in that order, round and round, each its usual length; up to sixteen.
**Tap one again to take it out** (since v2.9). If the clip that's playing is one of them, the chain carries straight on from it.

While a chain plays, **all its keys are lit and the one playing flashes** (since v2.9). To change it, hold any one of the lit keys
and tap others: a lit one comes out, an unlit one goes on the end.

A white key tapped alone lets the chain go and picks that clip; so does turning ARRANGE (which reads CHAIN meanwhile), or
OCT+ held + a white key. It stays through REC, as ARRANGE does, and is kept with the patch by SAVE. Each clip keeps its
locks in a chain.

**OCT+ held + a white key**: ARRANGE latched on from that clip, playing through the rest by itself (section 8, which also has it as a knob); a white
key alone lets it go. **A white key held + REC**: that clip alone re-rolled, new patterns of its kind (playing, at once),
kept with the patch when you save; sixteen re-rolls and it's back to the first. Only that clip: the patch, and every
other clip, as they were.

**HOME held, the white keys play the voice in the scale**: bottom to top, the scale's notes from the key's root up (sixteen
notes: two octaves and two notes in a seven-note scale, three in a pentatonic). Every oscillator plays the key's note
at its own octave and ratio, and the envelope opens, held while a key is down (on GATE and LEGATO; on ENV each key is a
note's attack and decay; on DRONE the voice is always open and the key just moves it, the FILTER ENV shaping each). Play harder, louder. The sequencers carry on: play over them, or stop with PLAY and play
alone.

**OCT- / OCT+** move the keys by octaves, -2 to +2 (a note that would go under 20 Hz, too low to hear, folds back up an octave, still in tune, so the bass parts stay notes rather than a rumble; the OCTAVE DOWN black key does the same):

![The keys' octave](img/keysoct.png)

**The black keys are performance effects.** Hold one and it's on while it's held; let go and everything's back as it was. Holding several, the last pressed wins. (BREAKS, on the PERSONALITY page, plays some of them by itself.)
Low to high:

| Key | Effect |
|---|---|
| 1 | **HIGH-PASS**: the low end thinning away (up about five octaves) |
| 2 | **REVERB, FULL**: all four sounds thrown into the reverb at 100, the bass too; let go and it **rings on for seconds**, however short the patch's own DECAY (since v3.0), while the notes carry on dry over it |
| 3 | **ECHO, FULL**: the same into the echo; let go and it goes on repeating for seconds, whatever FEEDBACK says |
| 4 | **OCTAVE DOWN**: the notes an octave lower |
| 5 | **OCTAVE UP**: an octave higher |
| 6 | **CABLES, FULL**: every cable of the patch at 100. (A patch whose cables only bend SHAPEs gets some PM between its loudest sounds as well) |
| 7 | **LFOS, FULL**: every LFO's amount at 100 |
| 8 | **FREEZE** (v3.0, new again in v3.1): everything stops and **the moment you pressed on becomes a drone**: its strongest partials, up to sixty-four, carried on by as many sines from where each wave had got to, the noise in it kept noisy. Then it comes to life: single partials bubble up out of it, peaks sweep through its harmonics, it breathes in time over a bar or two, and it drifts and spreads across the stereo, in a way of its own each time you press. The sequencers carry on silently, so letting go drops you back in time. **The other keys play the drone**: see below |
| 9 | **STUTTER**: each note doubled, the rests filled |
| 10 | **SCATTER**: notes from anywhere in the scale. **Held with STUTTER**, both at once |
| 11 | **LOW-PASS**: the filter closing about three octaves |

**On a FREEZE** (keep it held, or latch it) the other black keys work on the drone itself: **STUTTER** chops it up in time, **SCATTER** throws
it about the scale, the two together play it like a broken arpeggio; the **OCTAVES** move it down or up; **HIGH-PASS** and **LOW-PASS** thin it from one
end; **LFOS** sweeps it fast and deep; **CABLES** tangles and roughens it; **REVERB** and **ECHO** throw it in. (A key you're holding when you press
FREEZE shapes what's caught, and then does no more to it: OCTAVE DOWN, then FREEZE, for a low drone. STUTTER and SCATTER work either way round.) **With the music playing over it** (FREEZE's page, FX six times) STUTTER and SCATTER are the
notes' alone, the drone steady beneath; the rest work on both.

(This is the order since v3.1; SEQ MODS, FULL had been the eighth. HALF and DOUBLE TIME are thrown in only by BREAKS, whose FREEZE is
the old one, a step repeated.) How a patch takes CABLES and LFOS depends on what's wired up, so each roll answers them its own way.

**They can play themselves** (since v3.4): on the MATRIX page an LFO, a lane or a cable can press any of them, in time, the key lighting up as it does
(section 11).

**Letting go leaves nothing behind but the trail** (since v3.0): the level and the tone balance come straight back to where they
were when you pressed. (They used to follow what the key did, and could leave everything quieter for several seconds.)

**Latching**, as on Expectation Reality: hold **OCT+** as you press a black key and its effect stays on for good; hold **OCT-** and it
stays on to the end of the bar (at least a beat). Or the other way round (since v3.0): hold the black key and tap OCT+ or OCT-, then let
go. Press the key again to let it go, or press OCT+ on its own to let go of whatever is latched. The latched effect's key stays lit. One
effect plays at a time, but for STUTTER with SCATTER, and FREEZE, which holds on under the others: a key you hold plays over the latched one while you hold it,
and latching a new one replaces the old. (Used like this, OCT- and OCT+ don't move the keys' octave; on their own they do, when you let go
of them.)

**HOME + the black keys are randomisers.** While you hold HOME and one of them, each note of its oscillator takes a
new random value (sample and hold); press harder for wilder values. In the black keys' groups, low to high:

| Keys | Randomise |
|---|---|
| the first three | A's SHAPE, A's NOTE, the CUTOFF (on A's notes) |
| the next two | B's SHAPE, B's NOTE |
| the next three | C's SHAPE, C's NOTE, the CUTOFF (on C's notes) |
| the next two | D's SHAPE, D's NOTE |
| the last one | every oscillator's SHAPE, NOTE and the CUTOFF |

![A randomiser](img/random.png)

A random NOTE stays in the scale: a few of its notes up or down.

**Mutes.** Hold **SEL** (HOME before v2.1) and the bottom four white keys mute and unmute A, B, C and D. While SEL is held they light
for the oscillators playing. A muted oscillator fades out, and its notes no longer open the envelope; its cables carry
on.

## 16. Saving your patches

- **SAVE** keeps the patch playing, its sequences, its clips' locks and its chain, mutes aside. Up to **16**; when all 16 are full, SAVE writes over
  the last.
- **ALGORITHM** steps through them, showing the list; the one you land on comes in at the next two-bar line while it
  plays (at once when stopped).
- The header's name shows a **star** when you've changed the patch since saving it.
- **EVOLVE's rewrites are kept**: a saved patch comes back exactly as it had become.
- **Your settings and the patch playing are kept by themselves** once you stop (with PLAY, or the clock you follow
  stopping): once the tails have died away (or after 6 seconds) and the keys have been still for 8. Writing to the
  FM-1's memory interrupts the sound for a moment, so it never does it while playing, and fades the sound out first
  and back after (a note played during the fade calls it off). SAVE while playing fades out for a moment, saves, and
  comes back. On **DRONE**, which keeps sounding while stopped, it waits until nothing has been touched for 20
  seconds, then dips slowly: about a second down and a second back, a breath rather than a cut.
- **Updates keep everything**: your saved patches and settings survive every update. Patches saved before v0.3 come
  in sounding as they did: their FILTER ENV following the envelope's ATTACK and DECAY, KEY at 50, the effects TAPE
  drive, DIGITAL lo-fi, MEDIUM comp, PANNING AS SET, and MOOD at 12 o'clock (its meaning changed in v0.3). From v0.6
  EFFECTS' DRIVE is CHORUS: an older patch comes in with it off. From v1.7 each oscillator's DRIVE is ENTROPY: an older
  patch comes in with it at 0, and its LO-FI TYPE (once TAPE to DIGITAL) a third of what it was, sounding as it did.

## 17. Playing with Expectation Reality

Bubble Gardens is made to play with Expectation Reality, as one record.

**Room for each other.** Expectation Reality's energy sits below 250 Hz (its kick, its perc in C2 to B2) and above
2 kHz (its hats). The garden lives in between: its notes from C3 up, LOW CUT under it, the very top gently rolled
off, no reverb.

**Setting the two up:**

| | Bubble Gardens | Expectation Reality |
|---|---|---|
| ARP: MIDI | NOTES OUT **ON**, LISTEN **ON** | NOTES OUT **ON**, LISTEN **ON** |
| ARP: CHANNELS | LISTEN CH **10**, OUT CH **1-3** | OUT CH **10**, LISTEN CH **1-4** |
| FOLLOW | | **ON** |
| CLOCK | one leads (**OUT**), the other follows (**IN**) | |

Then connect them: over **Bluetooth** (one on FIND ME, the other on HOST, connected), through a computer or iPad over
USB, or with TRS MIDI cables.

**What each hears:**

- **The garden hears the drums** (LISTEN, on LISTEN CH): Expectation Reality's **kick** (notes 35 and 36) dips the
  garden, up to about 7 dB, back within an eighth (LINK sets how much); its **snare** (38 and 40) now and then rolls
  the next note into three.
- **The drums hear the garden** (NOTES OUT): on the first of its three OUT CH channels, the **key's root** (C2 to B2)
  at the top of every bar: Expectation Reality's FOLLOW plays its perc in that key, and its kick leans into it. On the
  second and third, **each sequencer's notes**: Expectation Reality's LINK answers them.
- **One clock**: tied LFOs and the two sequencers line up with Expectation Reality's bars.

The personalities pair up at the same tempos: **FIZZ** with BRAINDANCE (140), **BLOOM** with FLOORS (130), **TEMPLE**
with CLOUDS (65), **SWAMP** with IMPLODE (85). **DIMENSIONS** and **ENTITY** go with any of them: a REC while following its clock
keeps its tempo and key. Since v3.2 all of them leave a kick on every beat its room (4X4, on the CLIPS page).

## 18. MIDI reference

| Message | In | Out |
|---|---|---|
| Clock, Start, Stop | CLOCK IN or THRU (THRU passes them on) | CLOCK OUT |
| Notes on LISTEN CH (10) | Expectation Reality's: kick 35/36, snare 38/40 heard | |
| Notes on OUT CH (1) | | the key's root, C2 to B2, each bar, a beat long, velocity 90 |
| Notes on OUT CH + 1 (2) | | sequencer 1's notes |
| Notes on OUT CH + 2 (3) | | sequencer 2's notes |
| CC 20, 21, 22, 23 | MOOD, ACTIVITY, EVOLVE, DRIFT | |
| CC 24, 25, 26, 27 | CHORUS, LO-FI, COMP, LOW PASS | |
| CC 28, 29, 30, 31 | LINK, TANGLE, FLOW, CHAOS | |

The CCs work on any channel, with CC IN on. Notes in don't play the voice yet: use the keys.

## 19. Keeping it safe: loudness, feedback, the processor

Wild doesn't mean unusable. Bubble Gardens keeps itself in hand:

- **Loudness.** Every type is balanced to the same loudness, and a **leveller** keeps every patch at about the same
  level however tangled, a little under Expectation Reality's, so the drums sit on top. It never pulls a sparse
  patch's quiet stretches up so far that its notes come out loud.
- **The limiter.** At the very end a soft limiter holds the output under -1 dBFS: neither the speaker, the line out
  nor a recorder is ever driven past full scale.
- **Feedback.** A cable into its own oscillator is held back, any oscillator's output is softly held within bounds,
  and the filter pulls itself back if a loop makes it scream.
- **Clicks.** Every setting glides a sample at a time; every note opens the envelope from wherever it is (2 ms at
  least) and its loudness glides in; the struck types are struck softly; mutes fade; the filters fade in and out
  rather than switching when LOW PASS opens fully or HIGH PASS comes in (an LFO or DRIFT crossing that line).
- **Aliasing and rumble.** The harsh edges (SYNC's, BITS') are softened, the very top rolled off gently, a DC blocker
  takes out any offset the drive curves and tangles make (even with LOW CUT off), and LOW CUT the lows.
- **A balanced mix.** Every type is matched in loudness, and each roll's levels are dealt as measured against pink
  noise and each other over eighty rolls: no oscillator buries the others (the struck ones, dying away, dealt louder;
  under a drone the held ones quieter). And the balance: the mix's lows (125-500 Hz) and highs (1-4 kHz) are weighed
  over a few seconds and the whole tilted round 700 Hz toward a balance a little darker than pink, slowly: a harsh roll
  calmed by up to 9 dB, a dull one lifted by no more than 3, each still itself.
- **The reverb and echo.** What feeds back in them is held in, so they can't run away; changing a TYPE fades one out
  and the next in; and with nothing sent and nothing ringing they cost next to nothing.
- **The processor.** The four oscillators and their cables run on one of the FM-1's two cores; their filters, the mix
  and the effects on the other (the filters and the mix since v2.5, to share the work out more evenly; the sound is the
  same). Tap HOME at home to see the load, each core's part, and whether anything dropped.
- **The guard** (v2.3). If either core comes close to its limit, something is faded out before the sound can break up:
  the reverb and echo, or a held bed or the quietest oscillator, never the last one. HOME's page then says EASED; it
  fades back by itself after about twelve seconds with room to spare (sooner since v2.6, and never the last thing you can
  hear).

## 20. When something's not right

- **No sound**: is it stopped? Press PLAY. Are the levels up? A level at 0 is a hidden modulator (HID). Is something
  muted (HOME held shows which)? Is the envelope on ENV with a very short DECAY and ACTIVITY at 0?
- **It keeps sounding when stopped**: the VCA is on DRONE, always open. Turn the levels down, or choose another VCA.
- **Too quiet, or only one oscillator**: some rolls hide an oscillator as a modulator, or a sequence is sparse: turn
  ACTIVITY up, or press REC.
- **Too harsh**: turn TANGLE down (MOTION), MOOD left, or the LOW PASS down.
- **Too static**: turn DRIFT and EVOLVE up, or FLOW, TANGLE or CHAOS.
- **Following a clock and nothing plays**: with CLOCK IN it waits for the leader's Start.
- **Expectation Reality isn't following the key**: on it, LISTEN on, LISTEN CH 1-4, FOLLOW on; on Bubble Gardens,
  NOTES OUT on, OUT CH 1-3.
- **Crackles or drops**: v2.1 or v2.2? Install the newest: they overloaded the FM-1. Otherwise tap HOME at home. It shows
  the processor's load, any drops, and 2 CORES or 1 CORE. Power off
  and on for both cores. Tell me what it shows, and the patch.

## 21. Words used in this guide

- **Oscillator**: a sound source: a wave at a pitch.
- **Cable**: a connection carrying one oscillator's sound into another's input.
- **FM (frequency modulation)**: one sound pushing another's pitch up and down very fast: new tones appear, from
  warm to bell-like to metallic.
- **PM (phase modulation)**: like FM, pushing the wave's position rather than its speed: cleaner, the pitch steadier.
- **Ring modulation**: two sounds multiplied: metallic, inharmonic tones.
- **Hard sync**: one wave restarted by another: a tearing, vocal sweep.
- **Hidden modulator**: an oscillator you don't hear, used only to change the others.
- **LFO**: a slow wave (or a fast one) moving a setting.
- **Sample and hold (RANDOM)**: a random value picked and held until the next.
- **Polymeter**: patterns of different lengths playing together, drifting apart and meeting again.
- **Envelope**: how a note's level rises and falls.
- **Resonance**: the filter ringing at its cutoff.
- **Squelch**: the filter swept open by the envelope, with resonance: the acid sound.

Bubble Gardens is free and open source (MPL-2.0), by TheGrizard, built on fm1-base by Charles Vestal.
