# Bubble Gardens

A wild, experimental, generative modular-style synth for the M-VAVE FM-1, built on
[fm1-base](https://github.com/charlesvestal/fm1-base) (a git submodule in `base/`, as After Images and Expectation
Reality have it). The third of TheGrizard's FM-1 firmwares: [After Images](https://github.com/TheGrizard/After-Images)
is calm generative ambient, [Expectation Reality](https://github.com/TheGrizard/Expectation-Reality) harsh generative
percussion. Bubble Gardens is far wilder than After Images and is made above all to play with Expectation Reality.

## Direction from the owner (December 2026)

- Character: unpredictable, alive and strange (bubbling FM, squelching and gurgling, chirps and glitches, mutating
  melodic fragments, sounds that tangle and untangle) but still musical and in key. It shares Expectation Reality's
  energy and world and complements it: Expectation Reality takes the drums, noise and transients; Bubble Gardens
  takes the pitched, tonal, bubbling space around and above them, leaving room in the low end and the hits. The two
  together should sound like one record, not a fight.
- One instrument built like a small modular synth: four sound sources (A, B, C, D) whose outputs can be patched into
  each other, plus LFOs. REC re-patches it: new source types, new wiring, new sequencer patterns. Ways to re-roll
  only part of it (patterns only, the instrument only). A fixed maximum of audio-rate connections, set from the
  processor budget, with the roll choosing how many to use. The screen shows the patch as cables.
- Two sequencers, the first driving A and B, the second C and D (pitch, gates, accents, a modulation lane), using
  After Images' sequencer types and scales plus wilder ones; they can run at different lengths and rates.
- Hand-tweaking after a roll: a source's type, a connection's amount or destination, an LFO, a sequencer's settings.
  Macros (HOME held, K1-K4) for broad moves: how wild it gets, how hard the modulation bites, how busy the
  sequencers are. Effects from After Images and Expectation Reality. The keys play the instrument in the scale.
  Personalities and saving as After Images has them.
- Safety: tame aliasing, block DC, keep feedback loops from running away, level-match rolls, a soft limiter on the
  output; budget the processor from the start and measure it.
- Sync: lock to Expectation Reality and After Images: MIDI clock IN / OUT / THRU over USB and TRS, Bluetooth MIDI
  (OFF / FIND ME / HOST, After Images' BLUETOOTH page), notes in and out on channels, audio_ahead; react to
  Expectation Reality's notes so the bubbles answer the drums.
- Reuse After Images' and Expectation Reality's approaches rather than reinventing them: the page and knob layout,
  engines, sequencers, scales and effects, the host simulator scripts and test runner (tests fail on any compiler
  warning), the offline renderer for audio demos, versioned settings with migration, the release workflow (build and
  attest firmware on a tag, then the install site, pre-releases to a separate test page), the installer site with
  manual and browser emulator, fmhub.json, the visuals, and the click-free audio work (per-sample gain glides, a
  short declick on note starts, nothing stepping once per block).

## Working rules

- Build and test in the host simulator before every push. The device build only runs on GitHub when the owner
  publishes a release.
- To release, give the owner the link https://github.com/TheGrizard/Bubble-Gardens/releases/new?tag=vX.Y with the
  next version number and remind them to leave pre-release unticked. After they say "published", check the firmware
  build and the install site runs with `gh` and tell them they passed.
- Never post, comment on or close GitHub issues without asking first.
- Performance must be 100% perfect: no clicks, crackles, dropouts or CPU spikes. Measure in the simulator rather than
  guess, and say honestly if something is only proposed and not yet in the code.
- Saved patches and settings must survive every update.
- When a change affects how it sounds, render audio examples the owner can listen to before committing to it.
- Keep the manual, README and site up to date with every feature.
- Explain things in plain words; the owner is a musician, not a programmer.
