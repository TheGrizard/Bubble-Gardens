/* SPDX-License-Identifier: MPL-2.0 */
/* Bubble Gardens: the patch. What the knobs set and SAVE keeps. One voice, as a small modular patched as a mono
 * synth: four oscillators (A, B, C, D), each dealt a type, running all the time and modulating each other through up
 * to six cables at audio rate (FM, PM, timbre, ring modulation, sync, the filter's cutoffs); their mix through one
 * low-pass and high-pass filter and one envelope, then the output's effects (drive, lo-fi, compression). Six LFOs and
 * the sequencers' lanes move it at the control rate. Two sequencers on lengths of their own (polymeters), each patched
 * to two of the oscillators at random, their notes all opening the one envelope. REC deals all of it; held, new
 * sequencers on the same instrument; SEL held, a new instrument playing the same sequences; HOME held, the cables and
 * LFOs rewired. */
#ifndef BG_PATCH_H
#define BG_PATCH_H

#include "seq.h"

#define NSRC 4
#define NCAB0 6                          /* the cables a patch held before v1.1 (in its old place) */
#define NCAB 10                          /* cables at most (the processor's budget: each a few operations a sample; v1.1: ten,
                                          * the last four at the patch's end; a sequencer's cable is the control rate's) */
#define NLFO 6                           /* control-rate LFOs (cheap: a few operations each, 1378 times a second) */
#define NSEQ 2
extern const char *const SRC_NAME[NSRC];

/* the sources' types (EDIT's TYPE) */
enum {
    T_ANALOG,   /* a saw turning into a pulse, its width moving (PWM): SHAPE saw .. square .. thin pulse */
    T_SINE,     /* a sine, fed back on itself: SHAPE pure .. edged */
    T_FOLD,     /* a sine through a wavefolder: SHAPE the folds */
    T_FM,       /* two operators, the modulator at its own ratio: SHAPE the index (falling with the note) */
    T_SYNC,     /* a saw hard-synced to its own pitch: SHAPE the slave's sweep */
    T_NOISE,    /* noise through a resonance at the note: SHAPE hiss .. whistle */
    T_STRING,   /* Karplus-Strong, plucked at each note: SHAPE dull and short .. bright and long */
    T_PING,     /* a resonant filter struck at each note (a bubble when its pitch moves): SHAPE its ring */
    T_SUB,      /* a square and a sine an octave down: SHAPE square .. sine */
    T_BUBBLE,   /* a sine whose pitch sweeps at each note: SHAPE falling .. rising (a bubble in water) */
    T_VOICE,    /* a pulse through two formants: SHAPE the vowel (gurgling when they move) */
    T_BITS,     /* a square crushed: fewer samples, fewer bits: SHAPE the rate down (chirps and aliases) */
    T_KEYS,     /* an electric piano's 7th chord in the scale from one note, struck and fading: SHAPE its bark */
    T_REESE,    /* two saws detuned against each other, beating (the Reese bass): SHAPE a slow throb .. a wide tear */
    T_BOWED,    /* a string bowed (or a pipe blown): the Karplus line kept sounding, fed a breath of noise: SHAPE the pressure */
    T_CZ,       /* Casio CZ phase distortion: a sine bent to a saw (var 0) or a resonant sweep (var 1): SHAPE how far */
    T_WAVE,     /* a wavetable, PPG-like: SHAPE sweeps eight waves (sine, soft, triangle, saw, square, two formants, buzz) */
    /* v1.2 (the owner's: new synthesis): */
    T_SCANNED,  /* scanned synthesis: a ring of sixteen masses on springs, read as the wave; each note strikes it and it
                 * wobbles back to a sine: SHAPE soft and slow .. stiff and quick */
    T_MODAL,    /* four resonances struck together, tuned to the scale (bell, glass, bar, bowl: var): SHAPE how long they ring */
    T_CHAOS,    /* two sines bending each other's phase, the bend breathing with a Lorenz attractor: SHAPE calm .. chaos */
    T_GRAINS,   /* four grains at a time, each a short sine on a note of the scale near the played one: SHAPE long .. short */
    T_LOGIC,    /* two pulses at in-tune ratios combined like a logic gate (XOR): SHAPE the pulses' widths */
    T_TERRAIN,  /* wave terrain: an orbit round a surface, turning slowly, read as the wave: SHAPE the surface's folds */
    /* v2.1 (the owner's: "different types of noise"), the beds' and textures': */
    T_CRACKLE,  /* an old record's crackle: SHAPE how many pops */
    T_RAIN,     /* drops, each a tiny ring high up: SHAPE light .. heavy */
    T_HISS,     /* a tape's hiss with its flutter: SHAPE dark .. bright */
    T_WIND,     /* noise through a resonance near the note, swept by gusts: SHAPE breathy .. whistling */
    T_GLASS,    /* glassy and sparse: a tick now and then rings glass partials in tune: SHAPE sparse .. busier */
    T_RUMBLE,   /* brown noise, low and dark: SHAPE deeper .. rougher */
    T_DIGINOISE,/* random steps at the note's multiples, few bits: SHAPE coarse .. fine */
    T_METAL,    /* six squares out of tune (an 808's cymbal) rung through a band: SHAPE dark .. bright */
    T_BREATH,   /* noise through a whisper's formants: SHAPE the vowel */
    /* v2.1's engines (the owner's): */
    T_808,      /* an 808's bass: a sine dropping into the note, driven: SHAPE clean .. saturated */
    T_BONGO,    /* west-coast: a sine bent and folded through its own low-pass gate, struck: SHAPE the fold and bend */
    T_SPECTRAL, /* six resonances on the scale, breathed on and struck, shimmering: SHAPE few and dark .. many and bright */
    T_FREEZE,   /* granular: three grains of the garden's own last seconds round a moment held at each note: SHAPE short
                 * and scattered .. long and smeared */
    NUM_TYPES
};
extern const char *const TYPE_NAME[NUM_TYPES];
extern const char *const TYPE_SHORT[NUM_TYPES];   /* (the patch view's: four letters) */

/* a cable's destination on an oscillator (its inputs): its frequency (FM), its phase (PM), its timbre, its level
 * multiplied (RING: ring modulation, AM at less than full), its phase reset (SYNC) */
enum { K_FM, K_PM, K_SHAPE, K_RING, K_SYNC, NKINDS };
extern const char *const KIND_NAME[NKINDS];
/* the destinations: each oscillator's inputs (oscillator * NKINDS + kind), then the voice's LOW-PASS and HIGH-PASS
 * cutoffs (a cable's last two); an LFO's or a lane's also the RESONANCE, each oscillator's PAN and LEVEL */
#define DST_LP (NSRC * NKINDS)
#define DST_HP (DST_LP + 1)
#define NDST (DST_HP + 1)                 /* a cable's 22 */
#define DST_RESO NDST
#define DST_PAN (DST_RESO + 1)
#define DST_LEVEL (DST_PAN + NSRC)
#define DST_DECAY (DST_LEVEL + NSRC)      /* (v0.11: the ENVELOPE's DECAY, its release too; the FILTER ENV's) */
#define DST_FDECAY (DST_DECAY + 1)
#define DST_ATTACK (DST_FDECAY + 1)       /* (v1.1: the ENVELOPE's ATTACK, the FILTER ENV's) */
#define DST_FATTACK (DST_ATTACK + 1)
#define DST_SQUELCH (DST_FATTACK + 1)     /* (v1.1, the owner's: more: the FILTER ENV's depth, the CHORUS's and LO-FI's
                                          * amounts, the frequency SHIFT, WIDTH, TANGLE, each sequencer's GATE length and
                                          * how BUSY it is) */
#define DST_CHORUS (DST_SQUELCH + 1)
#define DST_LOFI (DST_CHORUS + 1)
#define DST_SHIFT (DST_LOFI + 1)
#define DST_WIDTH (DST_SHIFT + 1)
#define DST_TANGLE (DST_WIDTH + 1)
#define DST_GATE1 (DST_TANGLE + 1)
#define DST_BUSY1 (DST_GATE1 + NSEQ)
#define DST_COMP (DST_BUSY1 + NSEQ)       /* (and COMP's amount, SHIFT MIX, LO-FI's character (tape .. digital), SWING, each
                                          * sequencer's RATE (up to three steps of the RATE knob either way) and ACCENTS) */
#define DST_SHMIX (DST_COMP + 1)
#define DST_LTYPE (DST_SHMIX + 1)
#define DST_SWING (DST_LTYPE + 1)
#define DST_RATE1 (DST_SWING + 1)
#define DST_ACC1 (DST_RATE1 + NSEQ)
#define DST_VECX (DST_ACC1 + NSEQ)        /* (v1.2: VECTOR X and Y, a Prophet VS's: the mix moved round the four corners, A B
                                          * below, C D above) */
#define DST_VECY (DST_VECX + 1)
#define NLDST (DST_VECY + 1)              /* an LFO's or a lane's 55 */
/* (v1.2) a cable's two more inputs on each oscillator, numbered after all the LFOs' (so no saved patch changes): EXCITE
 * (the source's sound playing the oscillator's body: a STRING or BOWED's line, a PING or MODAL's resonances, SCANNED's
 * masses, NOISE's resonance, VOICE's formants; elsewhere a gentle push of its phase) and FOLLOW (its level following the
 * source's loudness, a vocoder's or a sidechain's) */
#define DST_EXC NLDST
#define DST_FOL (DST_EXC + NSRC)
/* (v1.7) each oscillator's ENTROPY, numbered after EXCITE and FOLLOW (so no saved patch changes): a cable's, an LFO's or
 * a lane's; to an LFO or a lane its place comes after the 55 (ldst_pos, ldst_of) */
#define DST_ENT (DST_FOL + NSRC)
/* (v2.2) SPACE's, after them all again: each oscillator's sends to the REVERB and the ECHO, then the REVERB's DECAY and
 * TONE, the ECHO's TIME and FEEDBACK */
#define DST_RVS (DST_ENT + NSRC)
#define DST_ECS (DST_RVS + NSRC)
#define DST_RDEC (DST_ECS + NSRC)
#define DST_RTONE (DST_RDEC + 1)
#define DST_ETIME (DST_RTONE + 1)
#define DST_EREP (DST_ETIME + 1)
/* (v3.4, the owner's: "have the punch in fx as destinations for the mod matrix ... could then automate the freeze") the eleven black keys,
 * left to right, pressed by whatever's patched to them: engine.c keys_mod. As kept, each is a place older versions know (pers_pack) */
#define NKEYD 11
#define DST_KEY (DST_EREP + 1)
enum { KD_HP, KD_REV, KD_ECHO, KD_DN, KD_UP, KD_CAB, KD_LFO, KD_FRZ, KD_STUT, KD_SCAT, KD_LP };
extern const uint8_t KEY_PU[NKEYD];       /* (each one's effect: engine.h's PU_*) */
#define NCDST (DST_KEY + NKEYD)
#define NLPOS (NLDST + NCDST - DST_ENT)   /* an LFO's or a lane's places: the 55, the four ENTROPYs, SPACE's twelve, the black keys */
static inline int ldst_ok(int to) { return to < NLDST || (to >= DST_ENT && to < NCDST); }
static inline int ldst_pos(int to) { return to >= DST_ENT ? NLDST + (to - DST_ENT) : to; }
static inline int ldst_of(int pos) { return pos >= NLDST ? DST_ENT + (pos - NLDST) : pos; }
/* (v2.2) an oscillator's cable into the output's effects too: its loudness, followed, moving them */
#define NFXTO 7
extern const uint8_t FXTO[NFXTO];
static inline int fxto_of(int to) { for (int i = 0; i < NFXTO; i++) if (FXTO[i] == to) return i; return -1; }
static inline int cab_ctl(int to) { return to >= DST_RVS || fxto_of(to) >= 0; }   /* (one that follows its loudness) */
static inline int cab_to_ok(int from, int to) { return from < NSRC ? (to < NDST || (to >= DST_EXC && to < NCDST) || fxto_of(to) >= 0) : ldst_ok(to); }

enum { V_ENV, V_GATE, V_DRONE, V_LEGATO, NUM_VCA };
enum { VM_ONE, VM_PAIRS, VM_EACH, NUM_VMODES };   /* (EACH, v2.1: every oscillator its own envelope and filter) */
enum { CH_JUNO1, CH_JUNO2, CH_ENSEMBLE, CH_WARBLE, CH_VHS, NUM_CHORUS };   /* CHORUS's types (Patch.drvtype; its amount Patch.drive) */
enum { CM_GLUE, CM_SP404, CM_FOLD, NUM_CMODES };                     /* COMP's modes (Patch.cmptype) */
extern const char *const CHORUS_NAME[NUM_CHORUS], *const CMODE_NAME[NUM_CMODES];   /* LEGATO: as GATE, but a note while one sounds doesn't restart it */        /* ENV's VCA: a note's envelope, held as long as the note, always on */
extern const char *const VCA_NAME[NUM_VCA];
#define NUM_RATIOS 12
extern const char *const RATIO_NAME[NUM_RATIOS];
extern const float RATIO_MUL[NUM_RATIOS];

/* how a sequencer plays its two sources (SEQ again: VOICING) */
enum { VO_UNISON, VO_HOCKET, VO_HARMONY, VO_DRONE, VO_CANON, VO_SPLIT, VO_RANDOM, VO_CYCLE, VO_WSEQ, NUM_VOICINGS };   /* RANDOM: each
                                                  * note to one of the four oscillators, any, at random (not layered); CYCLE
                                                  * (v1.2): to each in turn, A, B, C, D; WAVE SEQ (v1.2): to all four, a
                                                  * spotlight stepping through them within the note (a Wavestation's) */
extern const char *const VOICING_NAME[NUM_VOICINGS];

/* the LFOs' shapes and rates */
enum { LS_SINE, LS_TRI, LS_RAMP, LS_SAW, LS_SQUARE, LS_RANDOM, LS_SMOOTH, LS_SEQ1, LS_SEQ2, LS_FUNC1, LS_FUNC2, LS_SLEW1, LS_SLEW2, LS_VEL1, LS_VEL2,
       NUM_LSHAPES };   /* (v2.2: VEL 1, VEL 2: how hard each sequencer's last note was) */   /* SEQ 1, SEQ 2: a sequencer's melody as a source, stepping with its notes; FUNC 1, 2: a function
                         * generator (Maths'), a rise and a fall from each of its notes, RATE their length; SLEW 1, 2: its
                         * melody slewed, gliding from note to note, RATE how slowly */
extern const char *const LSHAPE_NAME[NUM_LSHAPES];
#define NUM_LRATES 23                     /* the first ten tied to the tempo, the next ten free (up to an audio-ish 110 Hz), then
                                          * 8, 16 and 32 bars, tied (added in v0.7: saved patches keep theirs; LRATE_ORD the
                                          * knob's order) */
#define LR_FREE 10
#define LR_TIED(r) ((r) < LR_FREE || (r) >= 20)
extern const uint8_t LRATE_ORD[NUM_LRATES];
enum { LT_OFF, LT_SEQ1, LT_SEQ2, LT_ANY, NUM_LTRIG };   /* an LFO's RESTART: its cycle begun again at each note */
extern const char *const LTRIG_NAME[NUM_LTRIG];
extern const char *const LRATE_NAME[NUM_LRATES];
extern const float LRATE_VAL[NUM_LRATES];  /* beats a cycle (tied), or Hz (free) */

/* PERSONALITY: what REC deals, each made to sit with one of Expectation Reality's */
enum { PERS_FIZZ, PERS_BLOOM, PERS_TEMPLE, PERS_SWAMP, PERS_DIM, PERS_ENTITY, NUM_PERS };   /* (v0.1-0.3 had a fifth, FERAL (4): read as FIZZ;
                                                  * v2.9: DIMENSIONS and ENTITY, the web's; both 4 as they're kept, see pers_pack) */
#define PERS_WEB(p) ((p)->pers >= PERS_DIM)
extern int patch_cab_max;              /* the cables' greatest dealt AMOUNT (the rolls start gentle; turned up by hand) */
extern const char *const PERS_NAME[NUM_PERS];
#define NUM_PROGS 9                      /* PROGRESSION (v1.4): OFF and eight, four chords round (two-chord ones twice) */
extern const char *const PROG_NAME[NUM_PROGS];
extern const int8_t PROG_DEG[NUM_PROGS][4];   /* each chord's root, in the scale's steps from the key's (kept near it) */
#define NUM_ARR 5                        /* ARRANGE: OFF, 16, 32, 64 BARS; RANDOM (v2.9, the owner's) */
#define ARR_RANDOM 4
#define ARR_BARS(p) ((p)->arr >= ARR_RANDOM ? 2 : (p)->arr)   /* (where only a length will do: RANDOM as 32) */
#define NUM_CR 5                         /* TAKE TURNS: OFF, 1/2 BAR, 1 BAR, 2 BARS; RANDOM (v2.9, the owner's) */
#define CR_RANDOM 4
extern const char *const ARR_NAME[NUM_ARR];
extern const char *const CR_NAME[NUM_CR];
#define NUM_TEMPERS 3
extern int patch_temper, patch_temper_force;                           /* the last roll's TEMPERAMENT: 0 TAME, 1 ALIVE, 2 FERAL */
extern const char *const TEMPER_NAME[NUM_TEMPERS];
#define NUM_ALGOS 9
extern const char *const ALGO_NAME[NUM_ALGOS];
extern const uint8_t ALGO_MODS[NUM_ALGOS][NSRC];   /* each oscillator's modulators (bit m: m modulates it) */
int algo_is_mod(int algo, int s);                  /* s modulates another (so isn't heard: its LEVEL its depth) */
int algo_root(int algo, int s);                    /* the carrier at the end of s's chain (s itself, a carrier) */
extern const uint8_t PERS_TEMPO[NUM_PERS];
extern int patch_web_force;              /* (the tools': the web's kind, -1 as dealt) */
extern int patch_stac;                   /* (v3.3: FIZZ's notes short, no drone) */
extern int patch_4x4;                    /* (v3.2: rolls on 4X4) */
extern int patch_keys;                   /* (v3.4: KEYS IN REC: rolls with some of it patched to the black keys) */
extern int patch_new;                    /* (v2.1: the personalities remade, a bit each: 15 all) */

typedef struct {
    uint8_t type, shape, ent, var;       /* EDIT: TYPE, SHAPE, ENTROPY (v1.7, in DRIVE's byte: its cycle warped, its wave
                                          * bent, then disordered); var: the type's hidden variant (FM's ratio, BITS' wave) */
    int8_t octave; uint8_t ratio, glide, pan;   /* OCTAVE (HOME held: -3..2), RATIO, GLIDE, PAN */
    uint8_t level, sflags, rsend, esend;  /* (rsend, esend, v2.2: its sends to the REVERB and ECHO, spare before: 0) */
                                            /* LEVEL (HOME: 0 a hidden modulator, heard only through its cables); sflags
                                          * (v2.1, in a spare byte, 0 in every patch saved before): SX_HOLD */
} SrcP;
/* SPACE (v2.2) in the patch's last spare bits, each kept as its difference from a sensible start, so a patch from before
 * (all zero) opens on them, silent till something's sent: ext[9] the REVERB's DECAY and TONE, ext[10] the ECHO's TIME and
 * FEEDBACK, ext[11] how velocity moves each send (-7..7), ext[0] bits 1-3 the REVERB's TYPE, 4-5 the ECHO's */
enum { RV_ROOM, RV_SPRING, RV_AMBIENT, RV_REVERSE, RV_GRAINS, NUM_REVERBS };
enum { EC_CLEAN, EC_PING, EC_TAPE, NUM_ECHOS };
enum { SPC_RTYPE, SPC_RDEC, SPC_RTONE, SPC_RVEL, SPC_ETYPE, SPC_ETIME, SPC_EREP, SPC_EVEL, NUM_SPC };
#define NUM_ETIMES 16
extern const char *const REVERB_NAME[NUM_REVERBS], *const ECHO_NAME[NUM_ECHOS], *const ETIME_NAME[NUM_ETIMES];
extern const float ETIME_VAL[NUM_ETIMES];  /* beats, or (below 0) seconds */
#define EXT_CLIPS 1u                     /* (ext[0], v2.1's rolls: ARRANGE plays through the clips, not v1.5's sections) */
#define EXT_WEB 64u                      /* (ext[0], v2.9: no sequencers: the web plays (web.h); its settings in theirs: the first's TYPE the
                                          * web's kind, RATE its clock, DENSITY its CHANCE, RANGE and ROOT its notes', ACCENT its SWEEP,
                                          * SLIDE its LENGTHS, muts EVOLVE's; the second's ACCENT its BURSTS, SLIDE its FORGET) */
#define EXT_PERS 128u                    /* (ext[0], as kept only: PERSONALITY's BLOOM is DIMENSIONS, its FIZZ ENTITY: an older version, which
                                          * would throw every setting away at a number it doesn't know, reads those two) */
/* the web's kinds: DIMENSIONS' six (in key), ENTITY's four (no scale) */
enum { WEB_DIV, WEB_CROSS, WEB_KRELL, WEB_BURSTS, WEB_CHANCE, WEB_LOOP, WEB_SHORT, WEB_MELT, WEB_RIPPED, WEB_RIOT, NUM_WEBS };
extern const char *const WEB_NAME[NUM_WEBS];
#define SX_CR 64u                        /* (the same for TAKE TURNS: its 1 BAR is RANDOM) */
#define SX_ARR 128u                      /* (s[3].sflags, as kept only: ARRANGE's 32 BARS is RANDOM: older versions know no such ARRANGE) */
#define SX_HOLD 1u                       /* (VOICES EACH: its voice held open, a drone, the others still playing notes: FIZZ's bed) */
#define SX_KICK 4u                       /* (v3.2, s[1].sflags, for the patch: 4X4 (the owner's: "all the personalities should be able to work against a
                                          * simple 4x4 kick drum"): every loop starts again with the bar, the bass keeps off the beat, rolls only at a phrase's end,
                                          * a web's own clocks land on the sixteenths and its tangle comes round every bar or two. 0 in patches from before) */
#define SX_ROLL 8u                       /* (v3.3, s[1].sflags: BASSLINE and RIFF played as warehouse techno's (the owner's: BLOOM "hasn't got that warehouse techno
                                          * driving polyrhythm hypnotic feeling"): seq.c gen_drive, gen_poly. 0 in patches from before: they play as they did) */
#define SX_AIR 2u                        /* (the first oscillator's only, for the patch: the top left open to ~12 kHz, FIZZ's air) */


typedef struct { uint8_t from, to, amt, on; } Cable;   /* from: a source; to: a destination (NDST's); amt 0..100 */
typedef struct { uint8_t shape, rate, to, depth; } LfoP;   /* to: NLDST's; depth 0..100 */
typedef struct {
    uint8_t gen, len, density, rate;     /* SEQ: TYPE, LENGTH, DENSITY, RATE */
    uint8_t voicing, range, lane_to, lane_amt;   /* SEQ again: VOICING, RANGE (degrees), LANE TO (NLDST's), LANE AMOUNT */
    uint8_t interval, root; uint16_t muts;   /* HARMONY's interval / CANON's delay; its root (degrees up); EVOLVE's rewrites */
    uint8_t to[2], accent, slide;        /* the two oscillators it plays (dealt at random); ACCENT, SLIDE: how many steps
                                          * (0..100 %), beside its type's own (spare, so 0, before v0.7) */
} SeqP;

typedef struct {
    uint32_t seed;                       /* the instrument's seed (the name; the sources and cables were dealt from it) */
    uint32_t pseed;                      /* the patterns' seed */
    uint8_t mood, activity, evolve, drift;    /* GLO: MACROS, as After Images' and Expectation Reality's (DRIFT: the
                                          * patch destabilised: pitches wobbling, cables tangling and untangling) */
    uint8_t link, tangle, flow, chaos;   /* LFO five times: MOTION (TANGLE: how hard the cables bite) */
    uint8_t key, scale, swing, tempo;    /* GLO four times: SCALE (tempo: BPM - 40) */
    uint8_t pers, drive, lofi, comp;     /* PERSONALITY; FX: DRIVE, LO-FI (fewer samples and bits), COMP (how hard) */
    uint8_t lowcut, width, vca, attack;  /* LOW CUT (index), WIDTH; ENV: VCA_*, ATTACK */
    uint8_t decay, squelch, lp, reso;    /* ENV: DECAY, SQUELCH (the envelope into the cutoff); FILTER: LOW-PASS (100 open),
                                          * RESONANCE */
    uint8_t hp, fattack, fdecay, keytrk; /* FILTER: HIGH-PASS (0 open); FILTER ENV: its ATTACK, DECAY, and KEY (how far the
                                          * note's pitch opens the low-pass: 50 half an octave an octave, as before) (spare
                                          * bytes before settings version 2: brought forward in settings_load) */
    SrcP s[NSRC];
    Cable c[NCAB0];
    LfoP l[NLFO];
    SeqP q[NSEQ];
    /* settings version 2 on (v0.3): */
    uint8_t drvtype, lofitype, cmptype, panning;   /* FX twice: DRIVE TYPE (TAPE, TUBE, FOLD, FUZZ, swept), LO-FI TYPE
                                          * (TAPE .. DIGITAL), COMP TYPE (GLUE .. PUMP), PANNING (0 SPREAD, 50 AS SET, 100 MOVING) */
    uint8_t vmode;                       /* ENVELOPE's VOICES: 0 ONE (all four through one envelope and filter), 1 PAIRS (each
                                          * sequencer's two through their own, set alike: ringing out over each other) */
    uint8_t shift, shmix;                /* EFFECTS 3: the FREQUENCY SHIFTER, how far (50 none, 0 down, 100 up, ~+-300 Hz) and how
                                          * much of it (0 off: as before v0.7) */
    uint8_t ltrig[NLFO];                 /* each LFO's RESTART (LT_*; 0 before v0.7) */
    uint8_t dyn;                         /* DYNAMICS (PERSONALITY's K2): how much the notes' velocities move (a groove, phrases
                                          * swelling, every note a little different) and how much velocity colours the
                                          * timbre; 0 as before v0.7 */
    uint8_t brk;                         /* BREAKS (PERSONALITY's K3, v1.1): how often a performance effect throws itself in
                                          * for a beat or a few (0 never: as before) */
    uint8_t algo;                        /* ALGORITHM (PERSONALITY's K4, v1.2): 0 OFF, 1-8 the DX100's four-operator FM
                                          * layouts, A B C D its operators 1 2 3 4 (the reserve's last byte: 0 before) */
    Cable cx[NCAB - NCAB0];              /* (v1.1: cables 7 to 10; 0 before) */
    uint8_t prog;                        /* (v1.4) PROGRESSION: 0 OFF, else the chords the sequencers move through */
    uint8_t prog_bars;                   /* its chords' length: 0 one bar, 1 two, 2 four */
    uint8_t arr;                         /* (v1.5) ARRANGE: 0 OFF, sections over 16, 32 or 64 bars (groove, build, full,
                                          * break, rise), from tick 0 (Expectation Reality's bar) */
    uint8_t cr;                          /* (v1.5) TAKE TURNS: 0 OFF, the sequencers answering each other every half
                                          * bar, bar or two bars (call and response) */
    uint8_t ext[12];                     /* (room for what comes later: zero) ext[0]: EXT_CLIPS; ext[1..8] (v2.1): each
                                          * clip's re-rolls, four bits a clip (a white key held + REC), 0 as dealt */
} Patch;
#define PATCH_V5_SIZE (sizeof(Patch) - 16)   /* a patch as v1.1-1.3 saved it: all but the last 16 bytes */
#define PATCH_V4_SIZE (PATCH_V5_SIZE - 4 * (NCAB - NCAB0))   /* a patch as v0.3-1.0 saved it: all but the last cables */
#define PATCH_V1_SIZE (PATCH_V4_SIZE - 16)   /* a patch as v0.1-0.2 saved it: all of this but the last 16 bytes */
int prog_off(const Patch *p, uint32_t tick);  /* the chord playing at a tick: the steps the sequencers move by */

/* CLIP LOCKS (v2.8, the owner's): any of a patch's bytes given another value while one clip plays: which byte (off), its value, and
 * the clip (its low four bits; 0x10 only the byte's low half, 0x20 only its high half, for the settings kept two a byte in
 * ext; 0xFF an empty place). Kept beside the patch, never in it, so everything saved before is as it was */
#define NLOCK 48
typedef struct { uint8_t off, val, clip; } Lock;
#define NCHAIN 16
typedef struct { Lock l[NLOCK]; uint8_t chain[NCHAIN], nchain, pad[3]; } Locks;   /* (and a CHAIN, the owner's: clips picked to play in order, round and
                                          * round; none under two) */
void locks_clear(Locks *k);
void locks_over(Patch *p, const Locks *k, int clip);        /* that clip's laid over a patch (all left off if together they'd not be a sound patch) */
int lock_find(const Locks *k, int clip, int off, int half); /* its place, or -1 (half: 0 the byte, 1 its low half, 2 its high) */
int lock_put(Locks *k, int clip, int off, int half, int val);   /* 0: no room */
int locks_drop(Locks *k, int clip);                         /* a clip's let go (-1 every clip's): how many there were */
int locks_count(const Locks *k, int clip);                  /* (-1: every clip's) */
int lock_half(int off);                                     /* a byte that holds two settings, half and half */
int spc_at(int w, int *half);                               /* where a REVERB or ECHO setting is kept */

#define NUM_LOWCUTS 6
extern const char *const LOWCUT_NAME[NUM_LOWCUTS];
extern const float LOWCUT_HZ[NUM_LOWCUTS];

void patch_default(Patch *p);
void pers_pack(Patch *p);                /* (a patch as it's kept, and back) */
void pers_unpack(Patch *p);
void patch_bring(Patch *p);          /* a patch from settings version 1 (v0.1, v0.2) brought forward */
int patch_ok(const Patch *p);
/* REC and its parts. Each keeps the macros, MOTION and the tempo; all: a new key too */
void patch_roll(Patch *p, uint32_t seed, int all);          /* everything */
void patch_roll_patterns(Patch *p, uint32_t seed);          /* REC held: new patterns, the instrument kept */
void patch_roll_instrument(Patch *p, uint32_t seed);        /* SEL held + REC: a new instrument, the patterns kept */
void patch_roll_cables(Patch *p, uint32_t seed);            /* HOME held + REC: the cables rewired */
void patch_roll_fx(Patch *p, uint32_t seed);                /* FX held + REC: new effects, everything else kept */
enum { STYLE_BELLS, STYLE_HYPNOTIC };
void patch_style(Patch *p, uint32_t seed, int style);       /* (v1.5) FIZZ's BELLS, BLOOM's HYPNOTIC: whole recipes */
void patch_roll_env(Patch *p, uint32_t seed);               /* ENV held + REC: new envelopes and filter, the rest kept */
void patch_roll_lfos(Patch *p, uint32_t seed);              /* LFO held + REC: new LFOs, the rest kept */
void patch_roll_timbres(Patch *p, uint32_t seed);           /* EDIT held + REC: the oscillators kept, their sounds moved */
void patch_type_changed(Patch *p, int src);                 /* EDIT's TYPE turned: its variant dealt to suit */
void space_balance(const Patch *p, int echo, uint8_t *out);  /* a clean share of the REVERB or ECHO for each oscillator */
void patch_name(uint32_t seed, char *out);                  /* two words: VELVET SPORE */
int patch_ncables(const Patch *p);                          /* cables in use */
void dst_text(int dst, char *out);
static inline Cable *pcab(Patch *p, int i) { return i < NCAB0 ? &p->c[i] : &p->cx[i - NCAB0]; }
static inline const Cable *pcab_c(const Patch *p, int i) { return i < NCAB0 ? &p->c[i] : &p->cx[i - NCAB0]; }
#define SRC_VEL1 (NSRC + NSEQ)           /* (v2.2, the owner's) and from its notes' velocity, VEL 1 / VEL 2: harder up, softer down */
#define NFROM (NSRC + 2 * NSEQ)
extern const char *const FROM_NAME[NFROM];
#define SRC_SEQ1 NSRC                    /* a cable FROM a sequencer (its melody, as SEQ 1 / SEQ 2: v1.1), to any LFO's TO */                          /* "B PITCH", "C PAN" */

void patch_kick(Patch *p, int on);       /* (4X4 on, what pulls against the beat set straight; or off) */
int spc_get(const Patch *p, int what);            /* (a VEL -7..7, the others from 0) */
void spc_set(Patch *p, int what, int v);
#endif
