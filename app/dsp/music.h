/* SPDX-License-Identifier: MPL-2.0 */
/* Bubble Gardens: scales. Everything that plays is locked to the scale: a note is a scale degree (any whole number,
 * 0 the key's root, one octave every `n` degrees), never a semitone. The first eight are Expectation Reality's, in its
 * order (SCALE's numbers mean the same on both); four more after them. */
#ifndef BG_MUSIC_H
#define BG_MUSIC_H

#include "dsp.h"

typedef struct { const char *name; uint8_t n; int8_t st[7]; } Scale;
#define NUM_SCALES 12
extern const Scale SCALES[NUM_SCALES];

/* a degree in a scale and key -> a MIDI note (root: the key's note, any octave) */
static inline int deg_note(const Scale *s, int root, int deg)
{
    int n = s->n, o = deg >= 0 ? deg / n : -((-deg + n - 1) / n);
    return root + 12 * o + s->st[deg - o * n];
}

#endif
