/* SPDX-License-Identifier: MPL-2.0 */
/* Bubble Gardens: numbers too small for the processor's quick path (denormals). A sound dying away for ever ends in them, and the FM-1 is
 * several times slower with each: v2.10's DIMENSIONS and ENTITY dropped out in their own silences. Every block with more than 400
 * of them in it is a slow one; a roll may have one in a hundred. `denorm [rolls a personality] [seconds]` (x86 Linux: elsewhere it passes) */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include "../dsp/engine.h"
#if defined(__x86_64__) && defined(__linux__)
#include <signal.h>
#include <ucontext.h>
#include <xmmintrin.h>
static Engine eng; static Patch pt; static float L[BLKN], R[BLKN];
static volatile int armed, hits;
#define MASKS 0x0900u                    /* (a denormal taken in, one made) */
static void fpe(int s, siginfo_t *i, void *u)
{
    ucontext_t *c = u; (void)s; (void)i; hits++;
    c->uc_mcontext.fpregs->mxcsr = (c->uc_mcontext.fpregs->mxcsr | MASKS) & ~0x3fu;   /* (that one let through, and the trap set again after it) */
    if (hits < 400) c->uc_mcontext.gregs[REG_EFL] |= 0x100; else armed = 0;
}
static void step(int s, siginfo_t *i, void *u)
{
    ucontext_t *c = u; (void)s; (void)i; c->uc_mcontext.gregs[REG_EFL] &= ~0x100L;
    if (armed) c->uc_mcontext.fpregs->mxcsr &= ~(MASKS | 0x3fu);
}
int main(int argc, char **argv)
{
    const int rolls = argc > 1 ? atoi(argv[1]) : 6; const float secs = argc > 2 ? (float)atof(argv[2]) : 12.0f; int bad = 0, n = 0;
    struct sigaction a = { 0 }; a.sa_sigaction = fpe; a.sa_flags = SA_SIGINFO; sigaction(SIGFPE, &a, 0); a.sa_sigaction = step; sigaction(SIGTRAP, &a, 0);
    dsp_init();
    for (int p = 0; p < NUM_PERS; p++) for (int r = 1; r <= rolls; r++) {
        const unsigned seed = (unsigned)r * 2654435761u; patch_default(&pt); pt.pers = (uint8_t)p; patch_roll(&pt, seed, 1); pt.arr = 1;
        engine_init(&eng, &pt); eng.playing = 1; eng.sync_req = 1; int slow = 0; const int blocks = (int)(secs * SR / (float)BLKN);
        for (int b = 0; b < blocks; b++) {
            hits = 0; armed = 1; _mm_setcsr(_mm_getcsr() & ~(MASKS | 0x3fu));
            engine_block_begin(&eng, ENGINE_SUB); engine_block_patch(&eng); engine_block_mix(&eng, L, R); engine_block_end(&eng);
            armed = 0; _mm_setcsr(0x1f80u); slow += hits >= 400;
        }
        n++; if (slow * 100 > blocks) { bad++; printf("SLOW: personality %d seed %u: %d of %d blocks full of tiny numbers\n", p, seed, slow, blocks); }
    }
    printf("denorm: %d rolls, %d slow\n", n, bad);
    return bad != 0;
}
#else
int main(void) { puts("denorm: not here"); return 0; }
#endif
