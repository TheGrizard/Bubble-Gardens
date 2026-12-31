# Bubble Gardens

**A wild, generative, modular-style synth for the M-VAVE FM-1, made to play with
[Expectation Reality](https://github.com/TheGrizard/Expectation-Reality).** One voice built like a small modular: four
oscillators cross-modulating through cables, one filter, one envelope, six random LFOs and two polymetric sequencers.
Press REC and it re-patches itself: new oscillators, new wiring, new sequences. Every roll is a different instrument
playing a different piece, from strange-but-gentle to tangled and alien, always in key.

Free and open source (MPL-2.0). By [TheGrizard](https://github.com/TheGrizard), built on
[fm1-base](https://github.com/charlesvestal/fm1-base). The third of its FM-1 firmwares, after
[After Images](https://github.com/TheGrizard/After-Images) and Expectation Reality.

![Bubble Gardens on the FM-1's screen: a matrix of coloured lines, circles and squares](docs/screen.png)

**[Install it in your browser](https://TheGrizard.github.io/Bubble-Gardens/install/)** ·
**[User guide](https://TheGrizard.github.io/Bubble-Gardens/manual/)** ·
[Try it in the emulator](https://TheGrizard.github.io/Bubble-Gardens/emu/) ·
[Releases](https://github.com/TheGrizard/Bubble-Gardens/releases)

## What makes it different

- **A patch, not four voices.** Four oscillators (ANALOG with PWM, SINE, FOLD, FM, SYNC, NOISE, STRING, PING, SUB,
  BUBBLE, VOICE, BITS, KEYS, REESE, BOWED, CZ phase distortion, WAVETABLE, SCANNED synthesis, MODAL bells, CHAOS,
  GRAINS, LOGIC, wave TERRAIN; since v2.1 nine noises, CRACKLE, RAIN, HISS, WIND, GLASS, RUMBLE, DIGITAL, METAL and
  BREATH, and four engines, an 808, a west-coast BONGO, a SPECTRAL resonator and a granular FREEZE of its own sound) run all the time, feeding each other through up to ten audio-rate cables (or a sequencer's melody to anything): FM, PM, timbre,
  ring modulation, sync, EXCITE (one playing another's string or bell), FOLLOW, the filter's cutoffs, feedback loops; or wired as a
  DX100's four FM operators in one of its eight ALGORITHMS. VECTOR morphs round the four, Prophet VS-style. Their mix goes through one low-pass and high-pass
  filter and one envelope: one voice, mutant FM.
- **Riffs, chords and form.** RIFF and BASSLINE sequencers (the bass kept off the kick), chord PROGRESSIONS, ARRANGE
  (the track playing through its sixteen clips by itself) and TAKE TURNS (call and response between the two sequencers). Every roll works against a plain 4x4 kick (4X4, since v3.2: loops that start again
  with the bar, the bass off the beat, straight time), or, turned OFF, slides about as it likes.
- **REC re-patches it**, each roll TAME, ALIVE or FERAL. Tapped: everything new. Held: new sequencers on the same instrument. SEL held: a new
  instrument playing the same sequences. HOME held: the cables and LFOs rewired. FX, ENV, LFO or EDIT held: new effects,
  envelopes, LFOs, or the same oscillators with their sounds moved.
- **Polymetric sequencers.** Two, each patched to two oscillators at random, on lengths that never match: After
  Images' eleven types (Euclid, Turing, Markov, Lorenz, bouncing balls, orbits, Life, chimes, phase, drunk, melody)
  and six wilder ones (acid, arpeggio, probability, ratchet, glitch, mutant), each with a modulation lane.
- **A mod matrix.** The cables and six LFOs (mostly sample-and-hold and random wander, tied to the tempo or free up to
  110 Hz, into timbres, the filter, pans and levels, or following either sequencer's melody) on one page, the patch drawn as cables above it. Since v3.4 they can
  press the black keys too: an LFO that freezes the end of every two bars, hard notes that splash into the reverb, always on the sixteenths.
  KEYS IN REC has REC patch some of that itself.
- **One voice, or two.** VOICES PAIRS: each sequencer's two through their own envelope and filter, ringing out over
  each other; ONE: all four through one (ENV, GATE, LEGATO: a mono synth's, tied notes gliding, or DRONE: always open,
  even stopped). A filter envelope wired
  to the low-pass, opened further by higher and harder notes (KEY).
- **Personalities.** FIZZ (since v2.1, after Autechre and Richard Devine: bright, grainy and detailed, every sound its own
  filter, a metallic lead hopping onto small struck details, a bass line, and short notes in the gaps of the kick), BLOOM (warehouse
  techno: a bass rolling in sixteenths, stabs turning against it in threes, fives and sevens, the filter swept over bars), TEMPLE (modern ambient
  drone after Tim Hecker and Oneohtrix Point Never: saturated swelling drones under glassy arpeggios) and SWAMP (lo-fi hip
  hop and Burial: e-piano 7th chords, a sub, a sliding voice, record crackle, worn tape, swung), and two with no sequencers
  at all: DIMENSIONS (clocks, dividers, LFOs, gates, chance and sample and holds patched into each other and into the
  oscillators: modular bleeps and bloops, in key) and ENTITY (the same torn apart: no scale). Each balanced against pink
  noise, with a gentle automatic tilt.
- **The macros, as on its siblings.** MOOD (12 o'clock as set, darker or brighter either way, the notes blurring
  longer), ACTIVITY, EVOLVE (the sequences rewriting themselves, the balance shifting in sections) and DRIFT (After
  Images' ambient mixer: the oscillators fading in and out, wandering round the stereo, morphing). TANGLE sets how hard
  the cables bite and lets them tangle and untangle by themselves; CHAOS wobbles the pitches.
- **Made for Expectation Reality.** It lives in the middle the drums leave open, ducks under its kick and answers its
  snare, sends the key's root for its FOLLOW, shares its tempos and personalities (FIZZ, BLOOM, TEMPLE, SWAMP with
  BRAINDANCE, FLOORS, CLOUDS, IMPLODE), and locks to its clock over USB, TRS or Bluetooth.
- **Played and steered by hand.** The white keys are sixteen clips, the parts of one track (intro, main, build, peak,
  B part, break, fills, outro; ARRANGE, on SEQ's CLIPS page, plays through them by itself, in order or at RANDOM; hold one and turn a knob to lock a setting to that
  clip, or hold one and tap others to chain them), HOME held they play the voice in the scale; the
  black keys are performance effects
  while held (a high-pass, the reverb, the echo, the cables or the LFOs at full, octaves, a freeze that turns whatever is sounding into a
  drone (by itself, pumped by the silent music's rhythm, or held under the music as it plays on), stutter, scatter, a low-pass), with HOME
  random shapes, notes and cutoffs; ENTROPY on each oscillator (its cycle warped, its wave bent, then disordered,
  patchable from LFOs and cables); 303 accents and slides on any sequencer; a frequency shifter; a function generator
  and slew as mod sources; LFOs that restart on each note, from a sixteenth to 32 bars; a chorus (JUNO I and II, ENSEMBLE, WARBLE, VHS), lo-fi (tape wow and flutter, digital
  crunch, distortion and wavefolding, blending one into the next) and compression (GLUE, SP-404 tape saturation, FOLD) on the output; since v2.2 five reverbs (ROOM, SPRING, AMBIENT, REVERSE,
  GRAINS) and three echoes (CLEAN, PING PONG, TAPE), one knob each for how much (the bass kept dry underneath, each oscillator's own send there if you want it), moved by the notes' velocity and
  the wiring; panning from a fixed spread to a random panner.
- **A mutating matrix on the screen.** Coloured lines forming circles and squares, each edged with its oscillator's
  waveform as it sounds, overlapping, splitting into smaller ones with every note, morphing into other shapes. Or (since
  v2.1) a Venn fan of translucent circles overlapping and blending, or a Sierpinski triangle endlessly zooming in (both with a ZOOM of your own since v2.4), finer
  as the music gets busier.

## Building

    git clone --recursive https://github.com/TheGrizard/Bubble-Gardens
    ./build.sh --host            # the host simulator
    ./tests/run_tests.sh         # its checks (fail on any warning in the app's code)
    make -C app/tools            # the desktop renderer: app/tools/render SEED SECONDS OUT.wav (PERS=0..4)

The firmware itself is built on GitHub when a release is published (.github/workflows/release.yml), attested, and the
install site made from it (site.yml).
