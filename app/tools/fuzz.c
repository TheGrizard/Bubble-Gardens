// SPDX-License-Identifier: MPL-2.0
/* fuzz: rolls of every personality, then every setting scrambled within its range (all ten cables, a sequencer's too,
 * every LFO to any destination, the macros at their extremes, BREAKS), played with black keys mashed, keys pressed,
 * the clock stopped and started and patches switched at the bar; every block checked for NaN, runaway and silence
 * that never ends. Built with the sanitizers: make -C app/tools fuzz; ./fuzz [ROUNDS] [SECONDS] */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "../dsp/engine.h"
#include "../dsp/patch.h"
#include "../dsp/seq.h"
#include "../dsp/dsp.h"

static Engine eng;
static Patch pt, nx;
static uint32_t rs = 12345u;
static uint32_t rnd(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs; }
static int ri(int n) { return (int)(rnd() % (uint32_t)n); }

static void scramble(Patch *p, int how)
{
    /* how 0: the roll as dealt; 1: knobs anywhere; 2: everything at an extreme */
    if (how == 0) return;
#define K(x) p->x = (uint8_t)(how == 2 ? (ri(2) ? 100 : 0) : ri(101))
    K(mood); K(activity); K(evolve); K(drift); K(link); K(tangle); K(flow); K(chaos); K(swing); K(drive); K(lofi);
    K(comp); K(width); K(attack); K(decay); K(squelch); K(lp); K(reso); K(hp); K(fattack); K(fdecay); K(keytrk);
    K(lofitype); K(panning); K(shift); K(shmix); K(dyn); K(brk);
#undef K
    p->tempo = (uint8_t)ri(161); p->key = (uint8_t)ri(12); p->scale = (uint8_t)ri(NUM_SCALES); p->lowcut = (uint8_t)ri(NUM_LOWCUTS);
    p->vca = (uint8_t)ri(NUM_VCA); p->prog = (uint8_t)ri(NUM_PROGS); p->prog_bars = (uint8_t)ri(3); p->arr = (uint8_t)ri(NUM_ARR); p->cr = (uint8_t)ri(NUM_CR); p->algo = (uint8_t)(ri(3) ? 0 : ri(NUM_ALGOS)); p->vmode = (uint8_t)ri(NUM_VMODES); p->drvtype = (uint8_t)ri(NUM_CHORUS); p->cmptype = (uint8_t)ri(NUM_CMODES);
    for (int i = 9; i < 12; i++) p->ext[i] = (uint8_t)ri(256);
    p->ext[0] = (uint8_t)ri(128);
    for (int s = 0; s < NSRC; s++) {
        SrcP *q = &p->s[s];
        q->type = (uint8_t)ri(NUM_TYPES); q->shape = (uint8_t)ri(101); q->ent = (uint8_t)ri(101); q->var = (uint8_t)ri(256);
        q->octave = (int8_t)(ri(6) - 3); q->ratio = (uint8_t)ri(NUM_RATIOS); q->glide = (uint8_t)ri(101); q->pan = (uint8_t)ri(101);
        q->level = (uint8_t)(ri(4) ? ri(101) : 0); q->rsend = (uint8_t)(ri(3) ? ri(101) : 0); q->esend = (uint8_t)(ri(3) ? ri(101) : 0);
    }
    for (int i = 0; i < NCAB; i++) {
        Cable *c = pcab(p, i);
        c->on = (uint8_t)ri(2); c->from = (uint8_t)ri(NFROM); c->to = (uint8_t)(c->from < NSRC ? ri(NDST) : ldst_of(ri(NLPOS)));
        if (c->from < NSRC && ri(3) == 0) c->to = (uint8_t)(ri(3) ? DST_EXC + ri(NCDST - DST_EXC) : FXTO[ri(NFXTO)]);   /* (EXCITE, FOLLOW, ENTROPY, SPACE's; the effects) */
        c->amt = (uint8_t)(how == 2 ? 100 : ri(101));
    }
    for (int i = 0; i < NLFO; i++) {
        p->l[i].shape = (uint8_t)ri(NUM_LSHAPES); p->l[i].rate = (uint8_t)ri(NUM_LRATES); p->l[i].to = (uint8_t)ldst_of(ri(NLPOS));
        p->l[i].depth = (uint8_t)(how == 2 ? 100 : ri(101)); p->ltrig[i] = (uint8_t)ri(NUM_LTRIG);
    }
    for (int i = 0; i < NSEQ; i++) {
        SeqP *q = &p->q[i];
        q->gen = (uint8_t)ri(NUM_GENS); q->len = (uint8_t)(MINLEN + ri(MAXLEN - MINLEN + 1)); q->density = (uint8_t)ri(101);
        q->rate = (uint8_t)ri(NUM_RATES); q->voicing = (uint8_t)ri(NUM_VOICINGS);
        static const uint8_t RG[6] = { 3, 14, 0x81, 0x82, 0x84, 9 };
        q->range = RG[ri(6)]; q->lane_to = (uint8_t)ldst_of(ri(NLPOS)); q->lane_amt = (uint8_t)ri(101);
        q->interval = (uint8_t)ri(9); q->root = (uint8_t)ri(15); q->to[0] = (uint8_t)ri(NSRC); q->to[1] = (uint8_t)ri(NSRC);
        q->accent = (uint8_t)ri(101); q->slide = (uint8_t)ri(101);
    }
}

int main(int argc, char **argv)
{
    int rounds = argc > 1 ? atoi(argv[1]) : 200;
    double secs = argc > 2 ? atof(argv[2]) : 6.0;
    if (argc > 3) rs = (uint32_t)atoi(argv[3]) | 1u;
    dsp_init();
    static float L[BLKN], R[BLKN];
    int bad = 0, only = getenv("ONLY") ? atoi(getenv("ONLY")) : -1;
    double worst_pk = 0; int worst_r = -1;
    for (int r = 0; r < rounds; r++) {
        int how = r % 3, pers = ri(NUM_PERS);
        patch_default(&pt); pt.pers = (uint8_t)pers;
        patch_roll(&pt, rnd(), 1);
        scramble(&pt, how);
        if (!patch_ok(&pt)) { fprintf(stderr, "round %d: the scrambled patch fails patch_ok (the fuzzer's ranges, or the check)\n", r); bad++; continue; }
        /* (v2.8) clips' locks, their values from another scrambled patch: any byte, any clip */
        static Locks lk; static Patch other; locks_clear(&lk);
        if (r & 1) {
            patch_default(&other); other.pers = (uint8_t)ri(NUM_PERS); patch_roll(&other, rnd(), 1); scramble(&other, r % 3);
            for (int i = 0, n = ri(NLOCK + 8); i < n; i++) { int o = 8 + ri((int)sizeof(Patch) - 8), h = lock_half(o) ? 1 + ri(2) : 0; if (!lock_put(&lk, ri(16), o, h, ((uint8_t *)&other)[o])) break; }
        }
        engine_init(&eng, &pt); eng.playing = 1; eng.sync_req = 1; eng.midi = 0; eng.locks = &lk;
        long blocks = (long)(secs * 44100.0 / BLKN); double pk = 0; long quiet = 0, none = 0; int nan = 0;
        for (long b = 0; b < blocks; b++) {
            if (ri(40) == 0) eng.pu = ri(3) ? 0 : ri(NUM_PU);              /* (black keys mashed) */
            if (ri(200) == 0) pt.s[1].sflags ^= ri(2) ? SX_KICK : SX_ROLL;                 /* (4X4 on and off) */
            if (ri(300) == 0) { eng.sync_tick = rnd() % 24576u; eng.sync_req = 1; }   /* (a start by hand, the leader somewhere in its song) */
            if (ri(60) == 0) { eng.frz_lat = (uint8_t)(ri(3) == 0); eng.frz_under = (uint8_t)(ri(2)); eng.frz_ghost = (uint8_t)(ri(2)); eng.frz_life = (float)ri(4) * 0.5f; }          /* (FREEZE held under them) */
            if (ri(60) == 0) engine_key(&eng, ri(2), ri(30) - 10, 1 + ri(127));   /* (keys) */
            if (ri(400) == 0) { eng.playing = !eng.playing; if (!eng.playing) engine_all_off(&eng); }
            if (ri(150) == 0) { engine_hear(&eng, ri(2) ? 36 : 38, 1 + ri(127)); }
            if (ri(300) == 0 && !eng.pend_on) {                           /* (a new patch at the bar) */
                nx = pt; patch_roll(&nx, rnd(), 1); scramble(&nx, ri(3));
                if (patch_ok(&nx)) { eng.pend = nx; eng.pend_carry = ri(2); eng.pend_at = (eng.tick / 768u + 1u) * 768u; eng.pend_on = 1; }
            }
            if (ri(200) == 0) { pcab(&pt, ri(NCAB))->amt = (uint8_t)ri(101); pt.q[ri(2)].rate = (uint8_t)ri(NUM_RATES); }   /* (knobs turned mid-play) */
            engine_block_begin(&eng, ENGINE_SUB);
            engine_block_patch(&eng);
            engine_block_mix(&eng, L, R);
            engine_block_end(&eng);
            float bm = 0;
            for (int i = 0; i < BLKN; i++) {
                if (!(L[i] == L[i]) || !(R[i] == R[i]) || fabsf(L[i]) > 1e6f || fabsf(R[i]) > 1e6f) nan = 1;
                float a = fabsf(L[i]) > fabsf(R[i]) ? fabsf(L[i]) : fabsf(R[i]); if (a > bm) bm = a;
            }
            if (only == r && bm > 0.95f) fprintf(stderr, "  t %.3f peak %.2f lev %.3f gc %.3f cm_mk %.2f cmp_g %.2f comp %d mode %d dr_mk %.2f pu %d keys %d play %d vca %d reso %d lp %d tangle %d\n", (double)b * BLKN / 44100.0, (double)bm, (double)eng.lev_g, (double)eng.lev_gc, (double)eng.cm_mk, (double)eng.cmp_g, eng.p->comp, eng.p->cmptype, (double)eng.dr_mk, eng.pu_eff, eng.keys_down, eng.playing, eng.p->vca, eng.p->reso, eng.p->lp, eng.p->tangle);
            if ((double)bm > pk) pk = (double)bm;
            quiet = bm < 1e-5f ? quiet + 1 : 0;
            {   int lv = 0; for (int s = 0; s < NSRC; s++) lv |= eng.live.s[s].level; none = lv && !engine_audible(&eng) ? none + 1 : 0; }   /* (v2.6: an ALGORITHM, a
                                                  * clip and EVOLVE between them once left nothing to hear) */
            if (none == 172) { fprintf(stderr, "round %d (pers %d, how %d): nothing left to hear for a second (algo %d, clip %d)\n", r, pers, how, pt.algo, eng.clip); bad++; }
            if (nan) break;
            for (int s = 0; s < NSRC; s++) if (!(eng.S[s].l_shp == eng.S[s].l_shp)) nan = 2;
        }
        if (nan) { fprintf(stderr, "round %d (pers %d, how %d): %s\n", r, pers, how, nan == 1 ? "NaN or runaway in the output" : "NaN in the control"); bad++; }
        if (pk > worst_pk) { worst_pk = pk; worst_r = r; }
        if (pk > 1.6) fprintf(stderr, "round %d (pers %d, how %d): peak %.2f before the limiter\n", r, pers, how, pk);
    }
    fprintf(stderr, "fuzz: %d rounds of %.0f s, %d bad; the loudest %.2f (round %d)\n", rounds, secs, bad, worst_pk, worst_r);
    return bad ? 1 : 0;
}
