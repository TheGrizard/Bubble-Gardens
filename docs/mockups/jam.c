/* SPDX-License-Identifier: MPL-2.0 */
/* Pond Life mockup: Bubble Gardens' oscillators, cables, filters and effects, no sequencer: clocks, dividers, LFOs, comparators, logic, sample &
 * holds, shift registers, bursts and self-triggering envelopes, patched into each other and into the oscillators' notes, FM and PM. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "dsp/engine.c"
extern int engine_raw;
static Engine e; static Patch p;
static double T; static float DT = (float)BLK / SR;       /* seconds; a control step */
static uint32_t ev_t; static float ev_s; static uint32_t rs = 12345;
static int log_on;
static float rf(void) { rs = rs * 1664525u + 1013904223u; return (float)(rs >> 8) / 16777216.0f; }
static float rb(void) { return rf() * 2 - 1; }
/* modules */
static float ramp(float *ph, float hz) { *ph += hz * DT; *ph -= floorf(*ph); return *ph; }
static float tri(float ph) { return ph < 0.5f ? 4 * ph - 1 : 3 - 4 * ph; }
static float sn(float ph) { return sinf(6.2831853f * ph); }
static int rise(int *was, int g) { int r = g && !*was; *was = g; return r; }
static float slew(float *v, float to, float s) { *v += (to - *v) * (1 - expf(-DT / s)); return *v; }
static float env(int s) { return e.V[s].env; }
static double beats(void) { return (double)e.tick / TPB; }
static double bt;                                         /* the beat at this step */
static float clk(double div) { double x = bt / div; return (float)(x - floor(x)); }         /* a clock's phase: div in beats */
static void trig(int s, int deg, float vel, float dec) { e.jdec[s] = dec; push_ev(&e, ev_t, ev_s, s, deg, (int)(vel * 127), 24, 0); if (log_on) fprintf(stderr, "N %.3f %d %d %.2f %.1f\n", T, s, deg, vel, dec); }
static void follow(int s, int deg) { push_ev(&e, ev_t, ev_s, s, deg, 90, 24, 0); }                  /* (a modulator's pitch) */
/* cables */
static int ncb; static void cable(int from, int to, int kind, int amt) { Cable *c = pcab(&p, ncb); c->on = 1; c->from = (uint8_t)from; c->to = (uint8_t)(kind >= 100 ? kind - 100 + to : to * NKINDS + kind); c->amt = (uint8_t)amt; e.jcab[ncb] = 0; ncb++; }
static void osc(int s, int type, int shape, int oct, int ratio, int level, int pan, int rsend, int esend) { SrcP *o = &p.s[s]; memset(o, 0, sizeof *o); o->type = (uint8_t)type; o->shape = (uint8_t)shape; o->octave = (int8_t)oct; o->ratio = (uint8_t)ratio; o->level = (uint8_t)level; o->pan = (uint8_t)pan; o->rsend = (uint8_t)rsend; o->esend = (uint8_t)esend; }
static void base(int bpm, int key, int scale)
{
    patch_default(&p); for (int i = 0; i < NCAB; i++) pcab(&p, i)->on = 0; for (int i = 0; i < NLFO; i++) p.l[i].depth = 0; for (int q = 0; q < NSEQ; q++) { p.q[q].lane_amt = 0; p.q[q].voicing = VO_UNISON; }
    p.tempo = (uint8_t)(bpm - 40); p.key = (uint8_t)key; p.scale = (uint8_t)scale; p.mood = 50; p.drift = 0; p.chaos = 0; p.evolve = 0; p.tangle = 50; p.flow = 50; p.algo = p.brk = p.arr = p.cr = 0; p.dyn = 40; p.swing = 0; p.prog = 0;
    p.vmode = VM_EACH; p.vca = V_ENV; p.attack = 0; p.decay = 45; p.fattack = 0; p.fdecay = 42; p.squelch = 60; p.lp = 42; p.reso = 25; p.hp = 0; p.keytrk = 60; p.drive = 0; p.lofi = 0; p.comp = 25; p.cmptype = CM_GLUE; p.width = 60; p.panning = 50; p.shift = 50; p.shmix = 0; p.lowcut = 1; p.link = 60;
    e.p = &p; ncb = 0;
}
static float ramp01(double a, double b) { return (float)(T <= a ? 0 : T >= b ? 1 : (T - a) / (b - a)); }   /* a knob turned by hand from a to b seconds */
static int S_(int i) { return i; }
#include "demos.h"

static void w32(FILE *f, uint32_t v) { fwrite(&v, 4, 1, f); }
int main(int c, char **v)
{
    int d = atoi(v[1]); double secs = atof(v[2]); log_on = getenv("LOG") != 0; if (getenv("SEED")) rs = (uint32_t)atoi(getenv("SEED")) * 7919u + 1u;
    static uint32_t kt[8192]; static uint8_t kp[8192]; int nk = 0, ka = 0;
    if (getenv("KICKS")) { FILE *k = fopen(getenv("KICKS"), "r"); unsigned t; int q; while (k && nk < 8192 && fscanf(k, "%u %d", &t, &q) == 2) if (q <= 1) { kt[nk] = t; kp[nk++] = (uint8_t)q; } }
    dsp_init(); base(120, 9, 5); engine_init(&e, &p); e.p = &p; for (int i = 0; i < NCAB; i++) e.jcab[i] = 1;
    DEMOS[d].init(); e.bpm = (float)(p.tempo + 40); e.playing = 1; e.sync_req = 1; if (getenv("RAW")) engine_raw = 1;
    FILE *f = fopen(v[3], "wb"); long n = (long)(secs * 44100 / BLKN); uint32_t by = (uint32_t)(n * BLKN * 4);
    fwrite("RIFF", 1, 4, f); w32(f, 36 + by); fwrite("WAVEfmt ", 1, 8, f); w32(f, 16); w32(f, 1 | 2 << 16); w32(f, 44100); w32(f, 176400); w32(f, 4 | 16 << 16); fwrite("data", 1, 4, f); w32(f, by);
    static float L[BLKN], R[BLKN]; float g = 1; double pk = 0;
    for (long b = 0; b < n; b++) {
        while (ka < nk && kt[ka] <= e.tick + 24u) { engine_hear(&e, kp[ka] ? 38 : 36, 110); ka++; }
        for (int q = 0; q < NSEQ; q++) { e.Q[q].next_tick = e.tick + 4000000u; e.Q[q].eff_tps = step_tps(&e, q); }
        engine_block_begin(&e, ENGINE_SUB);
        for (int q = 0; q < NSEQ; q++) e.Q[q].next_tick = e.tick + 4000000u;
        if (b == 0) e.nq = 0;
        for (int s = 0; s < NSRC; s++) e.cmute[s] = 0;
        for (int sb = 0; sb < ENGINE_SUB; sb++) { float x = e.frac + e.rate * (float)(sb * BLK); ev_t = e.tick + (uint32_t)x; ev_s = x - floorf(x); bt = ((double)ev_t + ev_s) / TPB; DEMOS[d].step(); T += DT; }
        engine_block_patch(&e); engine_block_mix(&e, L, R); engine_block_end(&e);
        for (int i = 0; i < BLKN; i++) { float a = fmaxf(fabsf(L[i]), fabsf(R[i])); if (!(a == a)) { fprintf(stderr, "NaN at %.2f\n", T); return 1; } if (a > pk) pk = a; if (a * g > 0.89f) g = 0.89f / a; else g += (1 - g) * 0.00028f;
            int16_t o[2] = { (int16_t)(clampf(L[i] * g, -1, 1) * 32000), (int16_t)(clampf(R[i] * g, -1, 1) * 32000) }; fwrite(o, 2, 2, f); }
    }
    fclose(f); fprintf(stderr, "%s: %.0f s, peak %.2f, %u notes\n", DEMOS[d].name, secs, pk, e.ntrig); return 0;
}
