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

## The design as built (v0.1, December 2026)

The owner's choices after the first renders (they asked for these, in order): less portamento, lower and darker, not
basic: cross-modulated mutant FM with different oscillators interacting and layered; HOME = the oscillators' levels,
HOME held = their octaves; GLO's first page the siblings' macros (MOOD, ACTIVITY, EVOLVE, DRIFT); no time-based
effects (no reverb or echo; until v2.2, when they asked for both): the effects are filters, lo-fi / distortion and compression; the LFO button is a mod
matrix with lots of sample-and-hold and random-wander LFOs and some chance of FM, PM and ring mod; the visuals a
matrix of coloured interconnected lines forming circles and squares, fractal, overlapping, mutating; REC loads a new
set of sequencers, polymetric, each patched to two oscillators at random; one envelope (and one filter, and the
effects) shared by all four oscillators: one voice.

- One voice: four oscillators (12 types, `patch.h`) run all the time and read each other's last sample through up to
  six cables (`NCAB`: the budget) into FM, PM, SHAPE, RING, SYNC or the LOW-PASS / HIGH-PASS cutoffs; their mix through
  one Chamberlin low-pass and high-pass and one envelope, then DRIVE, LO-FI, COMP, LOW CUT (24 dB, 120 Hz), a gentle
  top slope (~6 kHz), the dip under Expectation Reality's kick, the leveller (LEV_RMS 0.085, peak-capped).
- Six control-rate LFOs (`NLFO`), each to one destination; two sequencers' lanes. DRIFT: per-oscillator pitch and
  timbre wander, the filter breathing, each cable's depth wandering.
- Two sequencers (`seq.c`): After Images' eleven systems run for the pattern's length and caught on its steps, plus
  ACID, ARP, PROB, RATCHET, GLITCH, MUTANT; lengths never equal nor multiples (polymeters); each patched to two
  oscillators (`SeqP.to`). EVOLVE's rewrites are replayed from the seed (`muts`), so SAVE keeps them.
- Register: the key's root C3-B3 (`root_note`); the roll never deals the heard oscillators far down.
- REC: tapped everything (a new key unless following a clock); held new sequencers; SEL + REC a new instrument; HOME +
  REC the cables and LFOs rewired. Patches switch at the next two-bar line while playing.
- Screen: each shape's edge is its oscillator's wave (`eng.wave`: 64 bins, caught at the pitch's phase from each
  block's first sub-block; ~0.8 M instructions a second), two cycles round a big shape, one round a small.
- v0.3 (the owner's asks): a FILTER ENV wired to the low-pass (its own ATTACK, DECAY, SQUELCH, KEY: how far the
  pitch opens it, 50 = the old half-octave tracking), restarting each note; VCA LEGATO (a note while one sounds ties:
  no attack, no filter envelope); DRONE always open, playing or stopped (no attack or release); LFO shapes SEQ 1 / SEQ 2
  (a sequencer's melody, `Ev.qv`; stepped into pitch, slid ~10 ms elsewhere); EFFECTS 2: DRIVE TYPE (TAPE, TUBE, FOLD,
  FUZZ, crossfaded), LO-FI TYPE (TAPE wow/flutter .. DIGITAL), COMP TYPE (GLUE .. PUMP), PANNING (SPREAD, AS SET, MOVE).
  The note's velocity glides (`vel_t`); the filters always run, faded in and out (`lp_ow`, `hp_w`: an LFO crossing
  the off point used to switch them with a jump); a DC blocker before LOW CUT. Settings version 2: the Patch grew 16
  bytes at its end (`PATCH_V1_SIZE`), v0.1-0.2 settings brought forward (`patch_bring`), tested from a real v0.2 flash
  (`app/tests/migrate.txt`). The output effects run as separate short passes over each 32 samples (one big loop spilled
  its registers: twice the cost). Measured: the voice ~38 M a second, the effects ~13 M as before, ~21 M at their
  heaviest (FOLD-FUZZ crossfade, tape and digital, PUMP).
- v0.3 macros (the owner's): MOOD 12 o'clock = as set, either way longer (blurred: softer attack, longer DECAY and
  filter DECAY), left darker, right brighter; EVOLVE = the pattern rewrites plus the balance in two-bar sections
  (`ev_t`: an oscillator out, back or to a new level, never all out); DRIFT = After Images' ambient mixer (levels
  fading `dl`, pans `dn`, timbres `dt`, the filter, the effects' amounts `fx_dr`); the old DRIFT moved: cable depth
  wander to TANGLE, pitch wobble and loose timing to CHAOS. LEGATO: notes starting together (a step's two
  oscillators, a key's four) are one note (`on_tick`); the struck types are struck on every note, tied or slid too;
  a STRING's pluck blended in over ~1.5 ms.
- v0.4 (the owner's, after the device): four personalities, FIZZ, BLOOM, TEMPLE (was SPORES: always DRONE), SWAMP
  (FERAL gone; pers 4 read as FIZZ in settings_ok); each oscillator its own octave (-1..+2 shared, -1 to a hidden
  modulator); cables dealt at most 10 (`patch_cab_max`); DENSITY dealt 10-25; MOOD's tails x12 at either end; the
  leveller slower (peak held ~8 s, loudness over ~3 s, up over ~1.5 s) so sparse patches' notes don't hit the limiter.
- v0.5 (the owner's): SWAMP lo-fi hip hop (`swamp_seqs`, `swamp_instrument`: KEYS + SUB + saw lead, or two-note chords on
  HARMONY; gentle drive); TEMPLE slow harmonious drones (FALL on the home chord's notes, consonant scales, harmonic
  ratios, no ring/sync, no glides or pitch LFOs, slow filter swells, DRONE); oscillator type KEYS (a 7th chord in the
  scale, 8 sines a sample); sequencers CHORDS and FALL (`PatSpec.scale`); VOICES ONE / PAIRS (`Patch.vmode`,
  `Engine.V[2]`: each sequencer's pair its own envelope, FILTER ENV and filter; ONE byte-identical to before); ATTACK
  to ~4 s above 70 (`att_oct`); the pink-noise balance: levels dealt by measurement (/tmp/pk-style: 20 rolls a
  personality, each oscillator alone RAW=1 vs the whole, 95th-percentile 400 ms loudness), TGAIN re-matched (KEYS,
  STRING, BITS), the tilt (`TILT_T` -3, up to 9 dB round 700 Hz, ~3 s). A SWAMP patch is the heaviest: ~58 M a second
  on PAIRS (bench FIZZ ~40 M).
- v0.6 (the owner's ear on the device): DRIVE TYPE characters (TAPE squashed and dulled, TUBE lopsided, FOLD folding
  hard, FUZZ with an octave-up rasp; a tone filter `DTONE`), DRIVE level-matched as it plays (`dr_mk`, `DLV`) and biting
  from ~15; COMP TYPE characters (GLUE 2:1 slow, MEDIUM, PUMP 10:1 with the release an eighth at the tempo) and
  automatic make-up (`cmp_avg`: no dip); darker: the tilt aims -7 and lifts at most 3 dB (`TILT_LIFT`), the octaves
  -1, 0, 0, +1; the MATRIX's lanes (slots 13-14, `NSLOT`).
  Also: REC's key round the circle of fifths (`deal_key`, After Images' odds); SWAMP's second sequencer a bassline two
  rolls in three (`swamp_seq2`, SUB + dark saw at -1), no pitch LFOs in SWAMP; FIZZ/BLOOM DECAY dealt longer; dealt
  DRIVE x0.55 (the curve bites sooner).
  Then (the owner's): EFFECTS' DRIVE became a CHORUS (`ch_*` on the FX core, own LCG `ch_seed`; JUNO I/II, ENSEMBLE,
  WARBLE, VHS: mostly the wet copy, `ch_dg`), COMP modes GLUE / SP-404 (tape-saturated) / FOLD with stage make-up
  (`cm_mk`); settings v3 (`drvtype` now the chorus type, `cmptype` the mode). VOICES PAIRS dealt for all. LEGATO as
  Lemonade Sandwich's TIDE: sequencer notes held two steps, a note while the last is held ties (no attack, filter env
  or strike) and glides ~50 ms; else a new note. OCTAVE -3..2. REESE type (two detuned saws, TGAIN measured). The pitch
  no longer an LFO or lane destination (`mod_to` ignores K_FM/K_PM, the knob skips them). FIZZ braindance and BLOOM
  techno by role (`fizz_seqs`/`fizz_instrument`, `bloom_seqs`/`bloom_instrument`): FIZZ a long SH-101/Juno/DX/glitch
  lead over a DX "Lately"/Reese/101 bass; BLOOM a polymetric bassline under stabs or a plucked line; both clean (no
  osc DRIVE, `clean_cables`: SHAPE and filter only, LFOs <= 1/8 or 4 Hz, GLUE, tape lo-fi only, chorus always, LOW CUT
  20 Hz). Autosave: a clock's STOP sets `stopped_at` (it didn't: the save cut the tails), waits for the keys (After
  Images' `key_events`), and on a sounding DRONE waits 20 s and dips slowly (`save_slow`).
- v0.7 (the owner's): ACCENT and SLIDE per sequencer (`SeqP.accent/slide`, the old spares: 0 before; which steps
  hashed from the step and `pseed`, so fixed; a slide's gate held over, `V->slide_next` ties the next with a glide;
  an accent louder, `V->acc` the filter env x1.7 deeper and twice as quick; the ACCENTS page). Types BOWED (KS kept
  sounding, noise-fed), CZ (phase distortion, var 0 SAW / 1 RESO, kept under the alias), WAVETABLE (8 waves x 5
  mipmaps, int16, made once at init: `wt_make`); TGAIN measured. FREQUENCY SHIFTER on the FX core before the chorus
  (Niemitalo allpass Hilbert pair; `shift`/`shmix` from the reserve, EFFECTS 3). LFO shapes FUNC 1/2 (rise and fall
  per note, `qtrig`) and SLEW 1/2; RESTART per LFO (`ltrig`, reserve bytes; `ntrig`, `lt_beat`); LFO rates 8/16/32 bars
  appended (`LR_TIED`, `LRATE_ORD` the knob's order). Sequencer rates 1/2, 1, 2, 4 bars appended (`RATE_ORD`,
  `RATE_TICKS` now uint16). Voicing RANDOM (each note to one heard oscillator). Black keys: the engine's PU_ effects
  while held (`PK[]` in keys_input), randomisers on HOME + black. Cost (callgrind, FIZZ 31 all four the type):
  ANALOG 92, REESE 92, BOWED 102, CZ 92, WAVETABLE 94, KEYS 124 M/s; the shifter +17 M/s on the FX core.
- v0.8: FIZZ and BLOOM deal VOICES half ONE, half PAIRS (own dice). v0.9 (the owner's): LOW CUT one setting for
  every patch: never dealt, `patch_queue` keeps the current one through REC, loads and history; 90 Hz to start;
  settings v4 (v3's layout, LOW CUT set to 90 once; older versions too).
  Performance effects latch as Expectation Reality's (`ui.lat1`, `lat_until`): OCT- held + black key till the next
  two-bar line, OCT+ held for good; again or OCT+ alone lets go; OCT-/+ move the keys' octave on release, if unused.
- v0.10 (the owner's: the filter and its envelope rubbish, FIZZ weakest, trills, SWAMP muddy): the LOW PASS a 4-pole
  TPT ladder per voice and side (Pade tan, input softly saturated, feedback `lk` <= 3.85, `lcomp` make-up), cutoff
  +1 octave (`LAD_OCT`) to sit as bright as the old SVF; FILTER ENV in octaves (`fm_exp2f(sq*fenv)`, sq up to ~3.6
  oct). +17 M/s on the voice core (SWAMP 5: 101 -> 118). LEGATO/SLIDE glide 15 ms. FIZZ lead ARP or TURING, 1/16,
  DENSITY 65-85. Rolls rare: CHAOS C*0.06 doubled, ER's snare poke 0.25*L^2, MUTANT stutters 6%, mutation never adds
  one. SWAMP: bassline 30% (melodic lead back), GATE mostly, squelch <=25 and reso <=35, chorus mostly JUNO, COMP GLUE
  mostly. render: NOTELOG=1 logs every note (`engine_note_hook`, none on the device).
- The device has no C library beyond what fm1-base gives (memcpy, memcmp, memset...): no abs(), labs() and the like.
  The host build links them, so the simulator can't catch it: v1.0's firmware failed to link on `abs`.
- v1.1: DECAY, F.DECAY, ATTACK, F.ATTACK as LFO/lane destinations (`l_dec`... in octaves of time). The ladder's
  coefficients every 8 samples, glided (`lG`, `linv`), its saturation a cubic: no divisions per sample (v1.0.1 read 59%
  on the device). FX held + REC: `patch_roll_fx`. Black keys: HIGH-PASS (`pu_hp`), HALF, DOUBLE, ... LOW-PASS (no
  REVERSE); the latched key lit.
  More LFO destinations: SQUELCH, CHORUS, LO-FI, SHIFT, WIDTH, TANGLE, GATE 1/2, BUSY 1/2 (`NLDST` 45; FX core's via
  `fxa` -> `fx_add`, `l_shift`, a block late). Ten cables (`NCAB` 10: `c[NCAB0]` in place, `cx[4]` at the patch's end;
  `pcab()`); a cable FROM SEQ 1/2 (`SRC_SEQ1`) is control-rate (`mod_to` with `qv_s`) to any of `NLDST`. Settings v5
  (patches 16 bytes longer; v2-v4 brought forward by `PATCH_V4_SIZE`, fixture v10_flash.bin). Tests fail on `abs(`.
  SWAMP remade experimental (the owner's: "slow fast unpredictable broken"): `swamp_seqs` slow (FALL/DRUNK/MELODY/
  TURING, 1 BAR to 4 BARS), `swamp_seq2` fast (GLITCH/MUTANT/TURING/RATCHET, 1/32 to 1/8T, accent and slide); BOWED/
  VOICE/WAVE or KEYS/STRING against PING+CZ or BITS+BUBBLE; lofi 25-55 any type, the shifter 30%. BREAKS (`brk`,
  PERSONALITY K3): auto performance effects on beats (`pu_auto`, `pu_eff` = held/latched else auto), SWAMP 45-75.
  More destinations: COMP, SHIFT MIX, LO-FI TYPE, SWING, RATE 1/2 (`l_rate`, RATE_ORD steps), ACCENT 1/2 (`NLDST` 53).
  SWAMP ~112 M/s in callgrind against FIZZ's ~96 (the effects).
  RANGE as octave spreads (the owner's): `RANGE_OCT` 0x80 | half-octaves 1/2/4, `seq_range(r, sn)` = h*sn/2+1 notes
  (ROOT to the top note inclusive, any scale); patches from before keep their count of notes (shown "~1 OCT"). ROOT
  shown by note name (HIGH an octave up), its knob to 2*sn-1. The leveller glided per block (`lev_gc`) and a block
  it would push past 0.8 pulls it down within the block (TEMPLE's ping after a long drone hit the limiter 8 dB over).
  Bug sweep before v1.1 (`app/tools/fuzz.c`, `make -C app/tools fuzz`: rolls scrambled within every range, all ten
  cables, any LFO destination, black keys, keys, stop/start, patch switches; ASan+UBSan; 1600 x 8 s and 96 x 150 s
  clean). Found and fixed: COMP's make-up (`cm_mk`, up to x16) kept after its squash ended (silence, COMP or its mode
  changed, an LFO on COMP): the next note 20 dB over; now capped at 1.6 / the compressor's gain followed (`cm_gr`).
  A note's hard attack at a block's start got past the leveller: it looks one sub-block ahead (`la`, `la_pk`; 32
  samples' latency) so the engine's output never passes 0.8. RATE modulation, HALF/DOUBLE (keys, BREAKS) left a
  sequencer off its grid for good: `step_tps()`, `eff_tps` snaps the next step to the new grid; rolls, gates and
  SWING follow the step as played. patch_ok checks ROOT <= 14 and the interval <= 8. Worst case (KEYS x4, ten cables,
  all LFOs, every macro and effect up, PAIRS) ~150 M/s in callgrind against ~96-112 for usual rolls.
  Partial rolls (the owner's): ENV held + REC `patch_roll_env` (an instrument dealt aside, its VCA/ATTACK/DECAY/VOICES,
  filter and FILTER ENV taken), LFO held + REC `patch_roll_lfos` (`deal_lfos(.., 1)`), EDIT held + REC
  `patch_roll_timbres` (types, octaves, ratios, levels, pans kept; SHAPE moved 18-40 either way, `var` anew, DRIVE by
  the personality, none on FIZZ/BLOOM). Tests: `markall` and `same*` in rec.txt. render PART=env|lfo|edit|fx.
- v1.2 (the owner's, overnight: "build everything", "too nice and generic"): voicings CYCLE (`Q->cyc`) and WAVE SEQ
  (notes to every heard oscillator, a spotlight `wsg` stepping by `ws_q`/`ws_t0`, `Ev.q` from `e->cur_q`); VECTOR X/Y
  LFO destinations (`l_vx/l_vy`, bilinear corner gains `vgs`, NLDST 55); SYNC cable resets eased (`syd`). ALGORITHMS
  (`Patch.algo`, the reserve's last byte; `ALGO_MODS`, `algo_is_mod`, `algo_root`): modulators unheard (`agm`), their
  LEVEL the index (`aix_s`, x the root carrier's FILTER ENV), PM per sample into the carrier; notes to a modulator go to
  its root carrier (voice_note) and a carrier's start brings its modulators (start_note, `q` 254 = follower).
  Types SCANNED (16 masses at the control rate to a sine rest), MODAL (4 SVF modes on scale ratios, var material),
  CHAOS (cross-PM pair, Lorenz `lz` per block), GRAINS (4 Hann sine grains, `grs` scale ratios), LOGIC (two BLEP pulses
  multiplied), TERRAIN (orbit `rot` on sin(0.25X + kXY)); TGAIN measured; worst cases 126-156 M/s (GRAINS heaviest).
  Cable inputs EXCITE/FOLLOW numbered after NLDST (`DST_EXC`, `DST_FOL`, `NCDST`, `cab_to_ok`): no settings change;
  `osc_tick(.., exc)`, `cfol[]`. Temperaments (`temper()`, own dice seed^0x7E3F, `patch_temper`, popup's third line):
  TAME as v1.1, ALIVE/FERAL: cables x2/x3, `wild_cables` (pitch/ring/sync only `same_notes` on whole ratios; EXCITE
  into bodies; FOLLOW), new types by personality, `deal_algo` (sequencers to A+B / C+D), VECTOR LFOs, voicings, FERAL
  drive, chorus off, SP-404/FOLD, quick timbre LFO, BREAKS, the second sequencer glitching. render TEMPER=, CABn=,
  NOCAB=, PART=; census of 2000 rolls a personality all patch_ok.
  On the device (v1.2, the owner's reading on HOME, 7 December 2026): FERAL at most 65%, no dropouts.
- v1.4 (the owner's: FIZZ/BLOOM "a bit random", clashing with a 4x4 kick; ER's braindance kick on 1 and 3): sequencer
  types RIFF and BASSLINE (`gen_riff`: 16-step rhythm templates RIFF_RH / BASS_RH (off 0,4,8,12) / BASS13_RH (off 0,8,
  `PatSpec.kick` = FIZZ), a 3-6 note motif over the rhythm, a 32-step pattern's bar 2 answering; no ghosts; EVOLVE's
  mutations rare and only an octave or a fade). PROGRESSION (`Patch.prog`, `prog_bars`, `PROG_DEG`, `prog_off()` added
  to `full` in deal_step by the step's tick; CHORDS page after SCALE, so the ARP pages moved +1). Settings v6: Patch +16
  bytes at its end (`prog`, `prog_bars`, `ext[14]`), v5 brought forward by `PATCH_V5_SIZE` (fixture v13_flash.bin from a
  real v1.3 sim, migrate5.txt; `salgoN`/`sseedN` expects); 3624 of 3840 bytes. Dealing (own dice): FIZZ lead RIFF 75%,
  bass BASSLINE 80%; BLOOM bass BASSLINE 85%; `deal_prog` FIZZ 65%, BLOOM 60%, TEMPLE 25% (4 bars), SWAMP 20%; FERAL
  never glitches a riff's sequencer. Demos with a synthetic kick: /tmp/kick.py-style (4x4 BLOOM, 1 and 3 FIZZ).
  Then (the owner's): ARRANGE (`Patch.arr`, from `ext`: 16/32/64 bars, 8 parts GROOVE GROOVE BUILD BUILD FULL FULL
  BREAK RISE: `arr_part`, `seq_rests` skips a sequencer's notes in deal_step; `arr_f`/`arr_b` glided onto `l_lp`/`l_act`)
  and TAKE TURNS (`Patch.cr`: 1/2, 1, 2 bars, sequencer q plays in window parity q, not while a section has one out);
  `bass_seq` (BASSLINE, else the lower octaves); `deal_form`. No settings change (the ext bytes, zero before).
- v1.5 (the owner's): progressions no longer dealt ("corny"; `deal_prog` all 0, the knob stays). FIZZ and BLOOM were
  remade three times as whole recipes (`patch_style`: six trial styles, then BELLS/HYPNOTIC two clean voices, then a
  pulse over a texture) and each was worse to the owner ("too melodic", "two melodies", "basic", "boring", "even
  worse"); they chose to put back v1.4's FIZZ and BLOOM (rolls checked identical, 16 seeds). `patch_style` kept only for
  render STYLE=. Don't remake them again without a concrete target from the owner (a patch they like, or what TEMPLE
  and SWAMP have that FIZZ and BLOOM lack).
  Then, with concrete targets (tested on the new FM-1 with Expectation Reality): FIZZ and BLOOM "too light and jolly
  and melodic", "darker", "sparser"; TEMPLE "too rough, more ambient and meditative"; SWAMP "too deep and distorted:
  fresh lo-fi chords, simpler melodies" (the owner liked SWAMP 7: a PING melody, MELODY in quarters, a FOLD pad, long
  tails); FIZZ's hypnotic loops were "euro techno, boring", the riff and plain Euclid "generic", the RATCHET, GLITCH
  triplets and PHASE "more interesting"; BLOOM "perfect" (works with FLOORS). Done as dealing only (saved patches
  unchanged): FIZZ/BLOOM dark scale rows; FIZZ lead override (seed rng_u32 ^ 0xD4C1: RATCHET/GLITCH/MUTANT/PHASE/
  BOUNCE/PROB, Euclid only 1/16T or 3/16, RANGE half an octave mostly, hopping voicings 60%), bass G_BASS 70% density
  40-70 or a sparse MARKOV/EUCLID/TURING in eighths; fizz_instrument no acid, rarer Juno, BITS lead, DX growl, a
  stepped RANDOM LFO on the lead's SHAPE 60% (else its lane), lead drive 45%, a RANDOM LFO on RATE 1 50%. BLOOM override
  (^0xB10F): bassline a bar mostly, 80-96; stabs/line half an octave, 12-22, fifths or unison. `temple_calm` (after
  temper, and on HOME/LFO + REC): no drive, FOLD barely, lp ≤ ~48, reso ≤ 22, PM only ≤ 16, no LFO over 0.6 Hz or
  under 1/4, no breaks; TEMPLE never FERAL. SWAMP LO-FI CHORDS (dy == 2, 75%, `swamp_lofi_dice`; detected by KEYS on
  q[0].to[0] with G_CHORDS): CHORDS on KEYS + FOLD pad or hidden tine, a MELODY on PING mostly; temper's changes to the
  sources and sequencers undone, `swamp_fresh` (no drive, tape lo-fi 15-34, GLUE, brk < 12, no shifter, a chorus).
  render: SET activity= and evolve=.
- v1.6 (the owner's, on the device: FIZZ "too vague and woolly sounding, low character, even with MOOD turned up"):
  v1.5's FIZZ lp was 16-50 (SH-101 16-34): presence/mud (1.5-6 kHz vs 120-500 Hz, /tmp/clar.py-style) -30 dB mean vs
  v1.4's -22. `fizz_define` (after temper; what: 1 sound, 2 sequencers, 0 LFOs/lanes): lp ≥ 44 and ≤ 62, the filter
  envelope's peak held under ~5.5 octaves over 60 Hz (squelch capped from lp: wider cracks a saw's or zap's edge like a
  click, bend test x260), no lo-fi, chorus ≤ 22, decay ≤ 45, attack ≤ 4, fdecay ≤ 35, subs ≤ 34, slides ≤ 4, lead
  density ≥ 55, LFOs on LP ≤ 18, lanes on LP moved to SHAPE, the lead 76-84 over the bass 66-74, a hopping lead's partner
  a FM bell/CZ zap/BITS/PING. Random SHAPE LFO 30% (lane otherwise), drive 35%, RATE lurch 30%; FIZZ ARRANGE 25%.
  Result: presence -19 dB mean, attack flux 28 (v1.5 17, v1.4 23); the worst bend x64 (a PING or CZ zap onset).
  MOOD both ways lengthens notes (softer attacks): it brightens but blurs.
  Then (the owner's: "octave down doesn't seem to work very well"): `src_freq` clamped at 16 Hz, so under OCT- or the
  OCTAVE DOWN key a bass (oct -1) and its SUB went under it and every note stuck at the same 16 Hz rumble. Now a note
  under 20 Hz folds up by octaves (in tune). Unheld, renders byte-identical (20 rolls, all personalities). render PU=n
  holds a black key (9 OCTAVE DOWN).
- v1.7 (the owner's): FIZZ and SWAMP "too twee/jolly": FIZZ scales Phrygian/harmonic minor most, no Dorian; its DX
  lead var 3/5 (a half or 1.5: growl), BITS a crushed saw (never the chiptune square); a hopping lead's partner FM
  var 5, CZ, FOLD or REESE (no bell, no PING). SWAMP no MAJOR; LO-FI CHORDS' melody in the chords' octave (partner one
  under), PING struck softly, pad and tine in the chords' octave, FM e-piano var 0/3, lp 44-60.
  ENTROPY (SrcP.ent, DRIVE's byte; old drive dropped, the owner's): ent_warp (twice x + k x (1 - x) on the phase, via po,
  0..40), ent_after (bend 30..70: soft clip pushed off centre, the curve per control step in eb_*, its DC followed out
  by ent_dc weighted ent_w; disorder 60..100: level grained by an LCG, the pitch wandering ±3 % per control step in
  control_src). Destinations DST_ENT (after FOLLOW, so nothing renumbered): cables (CK_ENT, audio rate), LFOs and lanes
  through ldst_pos/ldst_of (NLPOS places), ldst_ok in patch_ok and cab_to_ok. LO-FI TYPE: TAPE 0, DIGITAL 33,
  DISTORTION 67, FOLD 100 (u3 = lty*3; tape 2-2u3, digital min(2u3, 4-2u3), distortion min(2u3-2, 6-2u3), fold 2u3-4);
  distortion and fold normalised by a per-block peak follower (rising: the block's own peak from its first sample, or
  an attack cracks), distortion 1x with a tone filter, fold 2x (the half-sample between). Denormals flushed per block.
  Settings 7: bring_v7 zeroes ent, lofitype /3 and LTYPE mod depths /3 (tests/migrate6.txt, v16_flash.bin). Dealing:
  deal_grit (FIZZ 40% distortion/fold 58-100, SWAMP 40% 45-100, TEMPLE 33% fold 88-100 at 8-22), FIZZ lead ENTROPY 45%
  and the random LFO half the time on it, TEMPLE ENTROPY ≤ 25 on a third of sounds and a slow sine on one (33%).
  Cost (callgrind, FIZZ at ACTIVITY 100): ENTROPY 100 on one oscillator +4 %, on all four +14 %, DISTORTION +10 %, FOLD
  +8 % of the whole render; v1.6's oscillator DRIVE cost nothing measurable. render: entsweep TYPE SECS out.wav, PU=.
  Then (the owner, on the demos): ENTROPY "almost nothing happening": warp now ph / (ph + (1 - ph) q), q to 0.06 (CZ);
  bend g to 8, offset 0.6, level held at 0.6; disorder pitch ±12 %, AM to nothing, a sample held 1-2 and quantised 64
  to 3 steps a side (a longer hold muffled it). SINE's >3 kHz share -39 dB at 0, -11 at 100. FIZZ "dreadful, so many
  notes so fast": lead R_8 70 %, density 25-45 (fizz_define caps 50), MUTANT/PHASE most, RATCHET/GLITCH/BOUNCE rare,
  triplets eighth-note, RATE lurch off; bass density 20-40. render entsweep STEPS=1: a held note at 0/25/50/75/100.
- The Firmware Hub (thefirmwarehub.com/submit/, the owner submits by its form; Sven reviews): fmhub.json at the root
  (what ≤ 300 characters, plain; kinds one of synth/groove/drums/chords/tracker/other; image square 240-1024 px, ≤ 300 KB;
  color not dark; sounds "none"; verify "hub-xxxxxxxx" from the hub's confirmation mail, new firmwares only), a GitHub
  release with the .fwsc (the update loader inside), both flash chips (0x856014, 0xB36014: fm1-base), an FM-1_ number
  no other firmware uses, an open licence with the source browsable at each tag, tested on a real FM-1 from V15 and
  from another firmware, and left again. v1.8 moved the identity from FM-1_80 (M-VAVE's Open firmware FM-1_80000nn,
  SQ-80 FM-1_8000nnnn, FoMni/FiMba FM-1_800nnnn; the hub's catch-all idents FM-1_\d{3,8} match any eight digits) to
  FM-1_282 (nine-digit releases: FM-1_282010800), checked against the hub's whole catalog.json (December 2026).
- Lengths musical (the owner's): `poly_len` (12/6/24 mostly, 10/14, rarely 5/7/9/13) against an anchor of 8/16/32;
  FIZZ's lead, BLOOM's bass, SWAMP's chords anchor; the generic dealing (TEMPLE) remade by its own dice.
- Keys: white keys play the voice in the scale (OCT- / OCT+ their octave); black keys randomisers (shape, note,
  cutoff) in Expectation Reality's groups; HOME + the bottom four white keys mute A-D.
- Expectation Reality: LISTEN CH 10 (its kick 36/35 ducks, its snare 38/40 rolls the next note); NOTES OUT on three
  channels from OUT CH: the key's root each bar (its FOLLOW), each sequencer's notes.
- Cores: the voice on the first, the output's effects on the second a block behind (`dry[2]`); a followed clock
  allows for that block and audio_ahead's (`LATE_BLOCKS`).
- Processor (callgrind on tools/render, worst rolls: every cable, DRIFT, CHAOS and ACTIVITY up): the voice ~38 M
  instructions a second, the effects ~14 M. Expectation Reality's calibration: device % ~ 4 + 2.3 x (M / 255 M), so
  about 38% and 17%. On the device (v0.3, the owner's reading on HOME's info, 4 December 2026): 33%, no clicks or
  dropouts reported.
- Measuring: `app/tools/render types` (each type's loudness: TGAIN, BS.1770), `render SEED SECS OUT` (PERS, the macros
  from the environment), KICKS= Expectation Reality's render hit log for renders of the two together.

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
- v1.8 (the owner's: "where text overlaps in the menus"): val_fit lays out every knob value in its room (56 px, 2 clear
  of each edge; 112 beside an empty knob; never into the knob on its left): FONT_M, then FONT_B, then FONT_XS, then a
  short name (TYPE_SHORT, an ALGO's number, RESO, WAVETBL, LP), then letters dropped. Knob names PERSONA, ALGO, CHORD
  PROG (68, 62, 72 px ran into their neighbours); LO-FI's DST+FOLD; the focus line falls back to bold, then the value
  alone; popups' lines to a smaller font past 208 px. The HINT table had no CHORDS line (MIDI to BLUETOOTH showed the
  page before's). tests/text.txt: expect overlaps 0 (app.c text_check: every page, every knob turned through its values,
  the hints, the header and the PATCHES list against 200,000 names). app/docs/shots.txt regenerated the manual's pictures.
- v2.1 (the owner's: "still not happy ... improve it"; references Autechre / Richard Devine for FIZZ, measured with
  /home/claude/refwork/feat.py): every personality remade in parts (patch.c new_part: 1 instrument, 2 sequencers,
  4 LFOs, 8 effects; is_new/patch_new, the renderer's NEW=0 the old), VOICES EACH (each oscillator its own envelope and
  ladder, mono, panned after), SrcP.sflags (the old spare0: SX_HOLD a bed held open, SX_AIR on s[0] the top ~12 kHz and
  the balance aimed brighter), bed_dice/ent_dice (a quarter of rolls no bed, two in five quieter). BLOOM peak-time
  hypnotic techno, TEMPLE Hecker/OPN drones, SWAMP lo-fi hip hop/Burial. Thirteen types (36): CRACKLE RAIN HISS WIND
  GLASS RUMBLE DIGITAL METAL BREATH, 808 BONGO SPECTRAL FREEZE (fz_buf 128 KB, PLAT_POOL). CLIPS (engine.c clip_*):
  sixteen on the white keys, nothing stored (a salt on pseed, a density offset, root, rate, a voice mask), ext[0]
  EXT_CLIPS, ext[1..8] each clip's re-rolls (white key held + REC); ARRANGE off from REC, latched by OCT+ + a white key;
  HOME + white keys play notes, SEL + the bottom four mute. VISUALS: STYLE VENN and SIERPINSKI (always zooming) in
  settings' spare byte vis (STYLE left 0 for older firmware), SIERPINSKI the default (once bit 0). GLIDE to ~30 ms, ties
  ~10 ms. Measured: typical new rolls ~158 M instructions/s in callgrind (old ~110-125), four heavy new types 183;
  VENN/SIERPINSKI ~11 M/s more drawing than MATRIX: to be checked on the device.
- v2.2 (the owner's: "adding in reverb and echo effects, with the sends modifiable by velocity and parameters modifiable
  from the wiring"): SPACE (dsp/space.h, on the effects' core, half rate, two 64 KB lines in PLAT_POOL): REVERB ROOM
  SPRING AMBIENT REVERSE GRAINS, ECHO CLEAN PING PONG TAPE; SrcP.rsend/esend (the old spare1/2), the settings in
  ext[9..11] and ext[0] bits 1-5, XORed with their defaults (spc_get/spc_set) so old patches open dry on sensible ones.
  Destinations DST_RVS.. after ENTROPY's; oscillator cables into effects (FXTO, CK_CTL) follow loudness; velocity as a
  cable's FROM (SRC_VEL1) and an LFO shape (LS_VEL1). Pages 27-30, last on FX. patch.c space_deal: the bass dry, one roll
  in ten dry. RV_RET/EC_RET measured. Callgrind: the voice as before (~115 M/s), the effects' core 38 M dry, 59-76 M wet
  (GRAINS + TAPE the most). tests/space.txt.
- v2.3 (the owner's reading of v2.2 on the device, 27 December 2026: 140 %, 2,500 drops in 30 s; v2.1's never read):
  callgrind's instruction count can't see the device's instruction cache (32 KB, both cores'): the sample-at-a-time loop
  was 35 KB of code (57 with the effects). Now dsp/voice.h: short loops of a control step, one job each (envelopes, each
  type's own kernel op_/oe_/om_ = alone, with ENTROPY, with cables, the ladder, the mix); oscillators in cable order, only
  those in a loop with each other a sample at a time (osc_loop); the effects in dsp/fx.c, run from RAM (FX_RAM,
  .c1_text: the linker refuses any call out of it; 31.2 of 32 KB used). Same sound (tools/render against v2.2: bands
  within 0.3 dB, loudness curves 0.96-1.00, the least where GRAINS' dice or a feedback loop differ). Callgrind: the voice
  46-99 M/s (was 95-127), the effects 28-66 (was 30-79). The guard (engine.c guard_step). HOME: CPU % (voice+effects).
  ALWAYS check the device's code, not just callgrind: a branch whose release.yml prints app/build/bubble-gardens.dis, and
  ask the owner for HOME's reading. Pool nearly full (the build wants 8 KB of it free): the voices' own small buffers are in RAM. READ the whole build log: a trial build ending in anything but the .rfm1 name is a real failure.
  On the device (v2.3, the owner's reading, 27 December 2026): CPU mid 70s, never over 80 %, no drops: about what the
  instruction count alone said, so the cache wasn't most of it; the two cores' own figures not read yet.
- v2.4 (the owner's): ZOOM on VENN and SIERPINSKI (settings' last spare byte `zoom` 0..32; VISUALS K4, or HOME held +
  SELECT at home; `vis_z` octaves, gliding). SIERPINSKI is a path of corners (`sp_path`, SP_UP above the whole one at x1)
  looked at where it leads, colours handed down by a rule (so a dive never recolours), notes' triangles as paths
  (`sp_lit`; the 364-node tree and 5 KB gone). `line_in` draws only a line's part in the band: the fractal's drawing 23 M/s
  at any ZOOM (43 before), VENN 24-40 (38 before), PATCH 23. STYLE PATCH and the MATRIX page draw every node and cable
  (`node_of`: add new destinations there). FX's pages in the owner's order through PAGE_ORD (the pages' numbers unchanged):
  REVERB SENDS, REVERB, ECHO SENDS, ECHO, EFFECTS, 2, 3; the VELOCITY knobs read LOUD / QUIET.
- v2.5 (the owner's; HOME read 70+24 on v2.4: the sounds' core 70 %, the effects' 24): each voice's filters, loudness and
  the mix moved to the effects' core (dsp/vmix.h, `voices_mix`): the first core leaves `Engine.raw` (the oscillators) and
  `vsteps` (each step's glide targets), the second turns them into sound a block behind, as the effects always were. SPACE's
  coefficients worked out once a block on the first core (`space_prep`). Same sound (A/B with v2.4: loudness curves 1.000
  but where FREEZE's dice differ). Callgrind, sounds / effects: FIZZ 22 79/50 -> 66/62, TEMPLE 22 99/64 -> 77/85 M/s. The
  view: strips of 30 rows in the canvas's two halves, each drawn while the last is sent, up to 40 pictures a second (25);
  `line_soft`, `ring_soft` (8 strengths), VENN in fractions of a pixel. PG_CLIPS (31, first on SEQ): CLIP, ARRANGE, TAKE
  TURNS (the last two from CHORDS); ARRANGE kept through REC, a personality and the history (`patch_queue`), as LOW CUT.
- v2.6 (the owner's: "algo and breaks knobs should be sticky"; "if I turn breaks up whilst playing it goes silent and I have
  to stop and start"): ALGO and BREAKS kept with ARRANGE (`patch_queue`). The silences, found in the simulator: an ALGORITHM's
  carriers left out by a clip, faded out by EVOLVE or hidden (`audible`, `levels_set`, `clip_apply` with `algo_root`), a long
  note cut short by the other sequencer's on the same carrier; BREAKS' HALF / DOUBLE throwing a sequencer of bar-long steps off
  its chord (left at its own speed now) and FREEZE on a rest (the last note); TAKE TURNS while the clip has one sequencer out.
  Never one that lasted till a restart from BREAKS alone: ask if it still happens. The guard lets back at 72 % (60 before:
  a patch at 65 % stayed EASED). `app/tools/fuzz` now fails on nothing left to hear, and runs in run_tests.sh. Without
  ALGO, BREAKS or those clips the sound is bit for bit v2.5's.
- v2.7 (the owner's: "have them global like the other effects"; "where you adjust the levels for me so it's clean"): REVERB +
  ECHO (page 28, FX's first): one amount each (K_SEND: the most any oscillator sends; `send_turn` moves all four with their
  balance kept, noted in RAM as the knob's first turned) and each one's VELOCITY; AMOUNT again as K4 of REVERB and ECHO; page
  30 is now EDIT's SENDS (the chosen oscillator's two). Nothing new in the patch. REC deals the balance as before; from all
  dry `space_balance` (patch.c) gives one: basses out, beds held back. At 90: the low end within 1.5 dB of dry.
- v2.8 (the owner's): CLIP LOCKS, a white key held + a knob: that setting its clip's own (the clip playing heard at once; another's
  set up for later; SEL with the key held lets them go). `Locks` (patch.h: 48 of a byte's place, value and clip, and the CHAIN) kept
  beside the patch, never in it: `OBJ_LOCKS`, a stored object of its own (0xDA000), each with a mark of its patch (`lk_tag`), so the
  settings are byte for byte v2.7's and either version loads the other's. The engine plays `Engine.live`, made each block from
  `base` (set.cur) with the playing clip's locks over it (`live_make`); a knob is turned in a copy (`ed_begin`, `turn`,
  `ed_end`: what changed becomes a lock, or goes back where it came from; `CUR` in the knobs' and drawing code). RESO, LOW PASS,
  SQUELCH, COMP, LO-FI glide a few a block, a TYPE or ALGO change waits out a ~10 ms fade: clicked before, measured. CHAINS: a white
  key held, others tapped, looping (`engine_chain`). A clip's key now picks on letting go. No clip locked: the sound is bit for bit
  v2.7's.
- v2.9 (the owner's: "not using sequencers and just clocks and lfos and gates routed together", "with full fm and pm"; he named
  them): personalities DIMENSIONS (in key) and ENTITY (raw, no scale). THE WEB (dsp/web.h, `Engine.W`, 956 B): modules (a clock,
  dividers, four LFOs, comparators, a register, a loop of eight, a coin, bursts, envelopes' ends) and rules: WVoice (what strikes a
  voice, its pitch, length, filter), WCable (what moves a cable's depth), made from the patterns' seed (`web_make`, ten kinds WEB_*,
  each from a mock-up in docs/mockups he liked), stepped each control step in engine_block_patch (~3 M/s). On by EXT_WEB (ext[0] bit
  6); its settings in the sequencers' bytes (see patch.h), so no new size: older versions load it (and play it with sequencers).
  PERSONALITY kept as BLOOM / FIZZ + EXT_PERS (`pers_pack`, `settings_put`): an older patch_ok refuses pers over 4 and would drop
  every setting. patch.c `web_deal`. FM allowed to 24 times the pitch only with a web (`fm_lo`...): the others bit for bit v2.7's.
  Checked against the mock-ups by numbers (notes a second, brightness, silences: /tmp feat.py), 200 rolls. render WEB=0..9.
  The owner said yes to them on 29 December 2026. Memory now all but full (device build): the pool 335,432 of the 335,872 it may use, RAM
  95,368 of 98,304, RAM code 29,756 of 32,768: anything new that needs memory has to free some first.
  Then (the owner's, the same evening): ARRANGE RANDOM (`ARR_RANDOM` 4, `rn_plan`: 2, 4, 8 or 16 bars trimmed to land on the transport's
  four-bar line, `rn_clip`'s odds, a FILL at a phrase's end four in ten); kept as 32 BARS + SX_ARR (s[3].sflags; `pers_pack`): an older
  patch_ok refuses arr over 3. CHAINS: a clip tapped again comes out (so no repeats), a lit key held changes the chain playing, all lit
  and the one playing flashing (`klit`; tests: keylitN, keyflashN). TAKE TURNS RANDOM (`turns_rnd`: nine four-bar conversations picked
  by the time and the seed; kept as 1 BAR + SX_CR; sticks through REC, the other settings the roll's). SEQ held + REC = REC held.
  FX's pages now REVERB (AMOUNT, TYPE, DECAY, TONE), ECHO (AMOUNT, TYPE, TIME, FEEDBACK); page 28 (REVERB + ECHO, "confusing") gone, its
  number kept (PG_FREE); both VELOCITYs, still one setting for all four, on EDIT's SENDS beside each send. MOTION is never rolled
  (he asked: kept static, like the macros).
  MOOD ("doesn't seem to do much now"): since v2.1 the automatic balance (fx.c, the tilt) aimed the same wherever MOOD was, and lifted
  or calmed most of it away within ~3 s (FIZZ's 1.5-8 kHz moved 1 dB end to end; 3 to 10 in v1.8). Its aim follows MOOD now
  (MOOD_TL/TR), the tilt itself leans with it at once (`tl_md`, ~60 ms), the low-pass moves two octaves either way (1.25). At 12
  o'clock bit for bit as before. `render mood` in run_tests.sh fails if it's ever hardly heard again.  He heard it and said yes (29 December 2026).
- v2.10 (the owner's order, 30 December 2026): the black keys HIGH-PASS, REVERB, ECHO, OCTAVE DOWN, OCTAVE UP, CABLES, LFOS, SEQ MODS, FREEZE,
  SCATTER (one press in five PU_SCATST: stutters too), LOW-PASS (`PK[]`). The "full" ones glide in and out over ~25 ms (`pu_x[]`, control_mods):
  the sends to 1, a cable's `want`, an LFO's or lane's depth to 1. No key dead, by measurement (/tmp pu.py: six rolls a personality, held against
  not): CABLES on a patch with SHAPE cables only lends PM among the loudest, never closing a new loop (`rc[]`; +5 M/s at most); SEQ MODS with no
  lane patched lends the low-pass and SHAPE; in a web LFOS drives the filters and SHAPEs from the web's own, SEQ MODS its SWEEP, SCATTER with no
  scale throws its voltages. Calm TEMPLE rolls answer CABLES least. Also fixed: STUTTER did nothing at 1/16 in a web. BREAKS' own list unchanged
  (HALF, DOUBLE, STUTTER still in it). Momentary for now; he may want a press that fades out, "like on Wavers": `pu_x`'s release is the place.
- v3.0 (built as v2.11, his name for it v3.0; the owner's, 30 December 2026: "Entity and dimension are hitting 89% and 182 drops recorded"; "if I turn reverb up it can't even build the
  reverb": the guard fading it out). Two causes no instruction count shows. (1) The instruction cache: control_mods, control_src, control_voice and
  web_step had all been built into engine_block_patch (31.7 KB on the device), so with the oscillators each control step overran the 32 KB. Now `SMALL`
  (noinline, minsize) on the control code (13 KB on the device), and the web worked out a block at a time before the voices (`web_ahead`, `W->st[]`,
  its notes through `e->q`; `web_plug` each step). `tools/icache.sh PERS:SEED` measures it (clang + valgrind): lines missed a step, DIMENSIONS and
  ENTITY 187-383 -> 104-177, the others 131-195 -> 84-94. RUN IT whenever the control step grows. (2) Denormals: levels, sends and filters dying away
  for ever; 26 rolls of 36 had more than one block in a hundred full of them, a block on the effects' core up to 5 times as slow. The WHISPER (+-1e-10,
  fx.c, 1e-9 in the ladder), snaps to 0 (jlvl, jcab, own, gl/gr, tp_amt), `rest2`. `tools/denorm` (in run_tests.sh) fails if they're back. The four with
  sequencers sound as v2.10's (differences -36 dB and under); a web's chaos goes its own way, the same in level and balance. NOT yet read on the
  device: ask for HOME's reading on DIMENSIONS and ENTITY.
  TRAILS ("the reverb has no trails"; "when I release the reverb punch in it instantly drops down"): `trl[]` holds DECAY / FEEDBACK to a long tail
  while REVERB / ECHO is held and 3.5 s after (space_prep: TRL seconds a type), what goes in turned down to match so the notes after aren't wetter.
  HELD (`lh`): the leveller and the balance kept as they were at the press and put back at the release, every key: they were up to 7 dB down for 3-5 s.
  FREEZE ("a full freeze whatever is playing into additive drone"): PU_DRONE, dsp/drone.h: a 4096-point transform of the voices' last 0.37 s (a piece a
  block, ~70 ms), forty sines at half the rate, the voices not worked out meanwhile. PU_FREEZE (the step repeated) is BREAKS' only. FZ_N 55296 (was
  65536) to make its room. Latching either order (`oct_tap`), OCT- to the bar's end (it was two bars), a latched FREEZE under other keys (`frz_lat`).
  The clip playing flashes, what's next is lit (`engine_clip_after`).
- v3.1 (the owner's, 30 December 2026). CLEAR CHANGES, HOME held + SAVE ("something like the elektron clear changes back to saved ... on these recs
  if unsaved"): `clean_p` / `clean_lk` kept as each patch arrives (`clean_keep` in after_switch and save_patch, `clean_boot`), `alt_p` the changes, for
  the way back; the engine puts it in at the next block (`back_on`), tempo, LOW CUT, ARRANGE, TAKE TURNS and the CHAIN left. HOME's press leaves the
  page, `home_from` goes back to it. VOICES changing (this, or its knob) clicked mid-note (up to 16 times the loudest edge): `dr.mute`, the voices out
  15 ms first (live_make). TAKE TURNS sticks through REC and REC no longer deals it (`deal_form`). Black keys: 8 FREEZE, 9 STUTTER, 10 SCATTER (plain; the
  two together PU_SCATST); PU_LANES off the keys (its code kept, render's PU=14). He asked for SCATTER always stuttering, then for the two apart.
  FREEZE again ("a slight pause before it kicks in and it sounds kind of similar everytime"): v3.0's took 139 ms to come in and made everything smooth
  static sines from the last 0.37 s. Now the newest 93 ms (silences never kept), three blocks, all in after 41 ms; 64 partials carried on from their own
  phases, noise kept noisy (`nz`), a sweep, drift and spread dealt each press; fx core 82-93 M/s while held. Side branches: never named like a tag (a
  branch "v2.11" stopped the release of that name). Then, on hearing it: "a bit flat with
  just freeze" (LIFE in drone_step: bubbles, breathing in time, a second sweep, some reverb always) and "would be cool to use scatter and stutter on the
  frozen sound" (`drone_keys`: every other key works on the drone; `frz_lat` is FREEZE held OR latched; in v3.0 only REVERB and ECHO had reached it).
  And ("in parallel to the music running over the top ... sort of side chains pump the frozen sound"; "an fx config setting to choose plain freeze or
  side chain freeze"): `frz_under`, 32 partials under the voices, ducked by their level now against lately (drone_mix's PUMP); FREEZE's page, PG_FRZ (28),
  FX's last; its four settings in spare bits of `once` and `vis` (0 the default, SET_VER still 7). STUTTER and SCATTER are the notes' alone under the
  music (his: "work on the notes not the audio right?"). The guard's first call with a drone on is `eased_dr` (sixteen partials). (Done in v3.4:) the
  black keys' effects as MATRIX destinations ("could then automate the freeze etc"): new numbers go after SPACE's (NCDST), and a patch using them must
  still load in older versions (as pers_pack does it).
  LO-FI's DISTORTION and FOLD ticked under anything smooth (their level follower jumped at each step's rise): only a real attack jumps now (fx.c, df_env).
  Then ("I wanted the side chaining to be when freeze is on its own as an option"): MODE PLAIN, PUMP (`frz_ghost`: all stops, each note's start, `VStep.hit`,
  still ducks the drone), UNDER (`frz_under`), BOTH (held plain, latched for good under). He said to build and try it on the FM-1 for the load.
- v3.2 (the owner's, 30 December 2026). CLEAR CHANGES goes back to the last WHOLE roll ("the full roll where I press rec to be the save point"): `point` in app.c
  (PT_NEW / PT_STAY / PT_KEPT): part rolls (PEND_PART) are changes; the history's entries know their roll (`hist_f`, `fam`). tests/clearparts.txt.
  4X4 ("sort out fizz I need it to always work with a 4x4 kick drum"; "Dimensions and braindance are too all over the place sound swung and the rhythms are
  just bonkers"; "all the personalities should be able to work against a simple 4x4 kick drum at the least"; "it sounds great on its own but as soon as I try
  and lock it to a beat it sounds weird as hell"): SX_KICK (s[1].sflags; 0 in every patch before: they play bit for bit as they did), on for every roll
  unless the knob (CLIPS' K4) is OFF (`ROLL_FREE`, vis's bit 6; `patch_4x4`). In the engine: `kick_cyc` (loops start again with the bar), the beat left to the
  kick, rolls on two bars' last beat, `kick_hash` in place of dice (VOICING RANDOM, tied RANDOM LFOs); in web.h `web_rest` each bar or two from the same dice,
  free clocks and envelopes striking on the sixteenth, the low voice off the beat; in patch.c `patch_kick` (triplet rates and echoes, swing: straightened).
  Measured, a bar's likeness to those after it (0 to 1; BLOOM, which he likes, was 0.57): FIZZ 0.31 -> 0.76, DIMENSIONS 0.18 -> 0.86, ENTITY 0.06 -> 0.71.
  ANY NEW PERSONALITY OR DEALING HAS TO PASS THIS: render FREE=1 compares, NOTELOG the notes' ticks. No reference audio of his is in Expectation Reality's repo,
  only what was measured from it (its CLAUDE.md).
  THE CLOCK: following (CLOCK IN), it had always been a twenty-fourth of a beat early (~20 ms): the leader's first clock after START is the beat itself, so
  the n-th is (n - 1) / 24; and clocks were only counted while playing, so PLAY pressed by hand beside a running leader locked on anywhere up to half a
  beat out (`clk_beat`, `sync_tick`; tests/sync.txt). EXPECTATION REALITY HAS THE SAME TWO FAULTS (its app.c, midi_in and play_toggle): tell him, fix there.
- v3.3 (the owner's, 31 December 2026, testing v3.2 in AUM on an iPad, FM-1 over USB, with Hammerhead). FIZZ: "vca env max decay 30 and voices single or pair",
  then "just take the drone out or add it to the env and we can keep each ... some variety": ENV, DECAY 16-30, VOICES any of the three, no SX_HOLD (`patch_stac`;
  render STAC=0 as v3.2). He likes it staccato, and doesn't like a drone behind it. BLOOM "hasn't got that warehouse techno driving polyrhythm hypnotic
  feeling": measured, its bass was one note between each pair of kicks on 33 rolls of 40, since gen_riff's weak notes only play with ACTIVITY up (default 0:
  only a pattern's strongest notes; CHECK ANY NEW GENERATOR AT ACTIVITY 0, /tmp grid.py-style, NOTELOG). Now `warehouse` (patch.c) with SX_ROLL (s[1].sflags):
  BASSLINE = gen_drive, RIFF = gen_poly, both full at ACTIVITY 0; CYCLE keeps to its own pair. Patches from before play as they did.
  THE TIMING ("can't tell if it's a tiny bit early or late"): his recording, measured: 86 ms LATE on AUM's own drums, steady to 2-3 ms, nearly all of it the
  sound's way back into the iPad: CLK OFFSET (CHANNELS K3, `clk_off`, in LkStore's spare byte). To measure one: the drums repeat each beat; onsets above
  1.5 kHz folded on the beat; 4X4 leaves beats 2, 3 and 4 empty, which tells late from early. Analog out not measured yet.
- v3.4 (the owner's: "have the punch in fx as destinations for the mod matrix ... could then automate the freeze etc"): the eleven black keys as an LFO's, a
  lane's or a cable's TO: DST_KEY.. after SPACE's (KEY_PU: their order, the keys' too). engine.c `keys_mod`: a bit a key, looked at a sixteenth at a time:
  `mx_fix` what's known ahead (tied LFOs worked out exactly, in ticks; lanes) as that sixteenth's notes are dealt, `mx_live` what follows the sound (VEL, SEQ,
  FUNC, a free LFO, an oscillator's loudness) again two ticks in, against its own last few bars, let go after a bar unchanged. `mx_dl`/`pu_deal` for the notes
  being dealt (LOOK ahead), `mx_now`/`pu_eff` for what sounds (web.h, drone.h, the filters, the sends). Several at once; a finger's wins. AMOUNT shows as
  HOW OFTEN. HELD (fx.c) by these only once the leveller's had 3 s without, 2 s at most: held from the first note it never levelled a roll. KEPT as places
  older versions know, a bit each in the oscillators' spare sflags (`pers_pack`, KEY_AS, KEY_BIT; 0 in RAM): v3.3 loads such a patch, saves it, and v3.4
  has them back (checked with v3.3's own build). A PATCH FIELD'S NEW NUMBERS MUST ALWAYS BE KEPT SO. REC deals none unless KEYS IN REC. render KEYLOG=1.
  Looking for clicks at the presses found an old one: LO-FI's DISTORTION and FOLD stepped under a soft attack (their follower took the step's peak from its
  first sample): followed sample by sample there now (fx.c, `att`); nothing else of any roll changes (level within 0.2 dB, top within 0.06 dB).
  Then ("Can we get a glo setting to enable or disable punch in effects mods", which came to "I just want a toggle for it to either be in the rec or not. If
  not I can manually set it?"): KEYS IN REC (CHORDS, REC K4; `ROLL_KEYS`, vis's bit 7, 0 off; `patch_keys`): `keys_deal`, a phrase's end and one by chance, after
  a whole roll's, an instrument's, the cables' or the LFOs'; render KEYREC=1. What's patched by hand plays either way. "can I plock them to a clip too?": yes, HOW
  OFTEN and TO are lockable as they are (a master OFF for them, a patch's own and lockable, was built and taken out: he wanted it simpler).
  REVERB and ECHO by the MATRIX at 0.65 of full, a shorter
  trail (MX_*): at full FIZZ came out 5 dB up, 9 in bursts. FREEZE measured on every personality: within a few dB of the bars before, but a voice with a still or
  very slow wave under it (BOWED) came in 8 dB up (its loudness counted what LOW CUT takes out): not counted now (drone.h).
  In AUM he had only left the MIDI cable unplugged ("My bad"); Input mode and Pre-roll are in the manual now (section 13).
  THE BUG SWEEP ("a full bug sweep and check for things like overlapping text on the menus", 1 January 2027, before v3.4 went out). Every page, knob and
  value, with a clip held and not, every MATRIX slot, and random button runs, on a copy of the host whose text and boxes report what they run over: values no
  longer lose letters (`val_two`, two lines; `val_fit`'s small font 57 px; text_check counts letters dropped), the MATRIX picture's letters boxed when small,
  its effects' boxes spaced, STOPPED between the oscillators, HOME's padlock off MUTE. With the sanitizers, random runs and `expect bad 0` (the patch, the saved
  ones, the waiting one, the keys, the locks all sound): a MATRIX cable turned while a roll waited wrote over another of its slots (`slot_turn`; tests/
  waitturn.txt); LORENZ flying off at a high DENSITY (`whole`). By ear-levels: a TYPE changed kept the last one's numbers (FREEZE to WIND: 15 dB too loud for
  six seconds; WIND to GLASS: a faint drone for a minute): `type_fresh`; the sparsest, quietest FIZZ rolls were taken for silence by the leveller and never
  turned up (`lev_thin`). One bad number in the settings threw every saved patch away: put right by itself (`settings_ok`; tests/spoil.txt). The autosave's
  dip, called off by a knob or SAVE, left a drone silent (tests/fadeoff.txt). FIZZ's loud moments are still 5-6 dB under the others' (its peaks already at
  -2 dB): asked, not changed.
