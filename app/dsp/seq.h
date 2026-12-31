/* SPDX-License-Identifier: MPL-2.0 */
/* Bubble Gardens: the sequencers' patterns. A pattern is a loop of steps on its own length (3 to 32) and rate; each
 * step carries a scale degree, a velocity, a gate, a ratchet, a chance and a value on the modulation lane, and a level
 * (how much it belongs: ACTIVITY's threshold decides which play). REC writes a pattern with one of seventeen
 * generators: After Images' eleven (Euclid, Turing, Markov, Lorenz, bouncing balls, orbits, Life, chimes, phase,
 * drunk, melody), run for the pattern's length and caught on its steps, and six of Bubble Gardens' own for wilder
 * material (acid, arpeggio, probability, ratchets, glitch, a mutating fragment). EVOLVE's rewrites are replayed from
 * the seed, so a saved pattern comes back exactly as it had become. */
#ifndef BG_SEQ_H
#define BG_SEQ_H

#include "music.h"

enum {
    G_EUCLID, G_TURING, G_MARKOV, G_LORENZ, G_BOUNCE, G_ORBITS, G_LIFE, G_CHIMES, G_PHASE, G_DRUNK, G_MELODY,
    G_ACID,     /* a 303's line: root, octave, fifth and seventh, slides and accents, octave jumps */
    G_ARP,      /* an arpeggio over the scale's chord: up, down, up and down, inwards or scattered */
    G_PROB,     /* a field of chances: every step a note, each with its own probability */
    G_RATCHET,  /* sparse notes, each rolled into a burst of two to four */
    G_GLITCH,   /* a cell of two to four steps stuttered and thrown: repeats, octave throws, sudden gaps */
    G_MUTANT,   /* a fragment of three to five notes, each time round a little mutated: moved, bent, displaced */
    G_CHORDS,   /* a slow progression, one chord a bar (or two), held and now and then comped: for KEYS */
    G_FALL,     /* a few long notes drifting down the scale like falling leaves, each held to the next: for drones */
    G_RIFF,     /* (v1.4) a hook: a bar written once and repeated (a 32-step pattern's second bar its answer), its rhythm
                 * from templates that sit with a kick, its notes a motif on the chord's tones */
    G_BASS,     /* (v1.4) BASSLINE: a riff kept off the kick (four on the floor; or 1 and 3, braindance's), in the gaps */
    NUM_GENS
};
extern const char *const GEN_NAME[NUM_GENS];

enum { R_4, R_4T, R_8, R_8D, R_8T, R_16, R_16T, R_32, R_2, R_1B, R_2B, R_4B, NUM_RATES };   /* (the slow ones, a step a half
                                                  * note to four bars, added after: saved patches keep theirs; RATE_ORD
                                                  * the knob's order, slow to fast) */
extern const uint8_t RATE_ORD[NUM_RATES];
extern const char *const RATE_NAME[NUM_RATES];
extern const uint16_t RATE_TICKS[NUM_RATES];                           /* ticks a step (96 a beat) */
#define TPB 96
#define MAXLEN 32
#define MINLEN 3

#define GATE_HOLD 9                      /* a step's gate past 8 (eighths of a step): held until the next note */
#define SF_SLIDE 1                       /* a step's flags: it glides into the next note (legato) */
#define SF_ACCENT 2

typedef struct {
    uint8_t lvl;                         /* 0: a rest; else how much it belongs (ACTIVITY: 255 always, 1 only at the top) */
    int8_t deg;                          /* the scale degree, from the pair's root */
    uint8_t vel;                         /* 1..127 */
    uint8_t gate;                        /* 1..8 eighths of the step, GATE_HOLD held to the next note */
    uint8_t rat;                         /* 1..4: the note rolled into this many */
    uint8_t prob;                        /* 1..100: its chance (EVOLVE past 25 rolls the dice) */
    uint8_t mod;                         /* the modulation lane's value, 0..255 */
    uint8_t flags;                       /* SF_* */
} Step;
typedef struct { Step s[MAXLEN]; uint8_t len, rate; } Pattern;

/* what a pattern is written from: the sequencer's settings (the patch's) and the seed */
typedef struct {
    uint8_t gen, len, density, rate;     /* SEQ: TYPE, LENGTH, DENSITY (0..100), RATE */
    uint8_t range;                       /* degrees its notes span (3..14) */
    uint8_t scale;                       /* the scale (FALL keeps to its chord's notes) */
    uint8_t kick;                        /* BASSLINE's kick: 0 four on the floor, 1 on 1 and 3 (braindance's); 2: BASSLINE rolling, RIFF a polyrhythm (SX_ROLL) */
} PatSpec;

void pattern_write(Pattern *pt, const PatSpec *ps, int scale_n, uint32_t seed);

/* RANGE as an octave spread (the owner's, v1.1: "octave spreads, simpler"): RANGE_OCT set, the low bits half-octaves
 * (1 half, 2 one, 4 two), the notes counted from ROOT up to and including the top note, in whatever scale. Without it
 * (patches from before), the number of the scale's notes as it was, so a saved melody plays as it did. */
#define RANGE_OCT 0x80u
static inline int seq_range(int r, int sn)
{
    if (!(r & RANGE_OCT)) return r;
    int h = r & 0x7f; if (h < 1) h = 1; else if (h > 4) h = 4;
    return h * sn / 2 + 1;
}
/* EVOLVE's i-th rewrite (the same every time for the same pattern and i) */
void pattern_mutate(Pattern *pt, const PatSpec *ps, int scale_n, uint32_t seed, uint32_t i);

#endif
