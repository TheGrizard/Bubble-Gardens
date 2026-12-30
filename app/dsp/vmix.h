/* SPDX-License-Identifier: MPL-2.0 */
/* Bubble Gardens: each voice through its own filter and envelope, panned and mixed (v2.5: the second core's, on the last
 * block's oscillators; before, the first's, which had 70 % to do on the device against the second's 24). The first core
 * leaves the oscillators' own samples (Engine.raw) and a step's settings (VStep: values at the step's end, or every
 * eighth sample, glided between here). Included by fx.c only */
#ifndef BG_VMIX_H
#define BG_VMIX_H
VStep vsteps[2][ENGINE_SUB];
float vcuth[2][BLKN];
int16_t fz_buf[FZ_N] PLAT_POOL;
volatile int fz_w;
/* where every glide got to: the last step's end */
static struct { float ev[NSRC], own[NSRC], gl[NSRC], gr[NSRC], rs[NSRC], es[NSRC], ho[NSRC], ow, hw; } vm;
static float vm_zero[BLK];

/* the LOW PASS on one channel for a step: a four-pole ladder (24 dB an octave, a Moog's), solved without delay
 * (Zavalishin's), its feedback the RESO, softly saturated as it comes in; the FILTER ENV sweeping it in octaves (SQUELCH
 * up to ~5), as an analogue's does, so it opens with a snap and closes like a voice. gt: G and 1 / (1 + k G^4) at each
 * eighth sample, glided between */
static SP_FN void ladder(float *restrict st, float *restrict b, const float *restrict gt, float lk, float lcomp)
{
    float s0 = st[0], s1 = st[1], s2 = st[2], s3 = st[3], wh = 1e-9f;
    for (int q = 0; q < BLK / 8; q++, b += 8, gt += 2) {
        float G = gt[0], iv = gt[1]; const float Gd = (gt[2] - G) * 0.125f, ivd = (gt[3] - iv) * 0.125f;
        for (int j = 0; j < 8; j++) {
            G += Gd; iv += ivd;
            const float in = b[j] + wh, G2 = G * G; wh = -wh;   /* (fx.c's WHISPER: a gap's nothing never into the denormals) */
            float y4 = (G2 * G2 * in + (1.0f - G) * (G * (G * (G * s0 + s1) + s2) + s3)) * iv;
            float u = 0.5f * (in - lk * y4);     /* (softly saturated: a cubic, no division) */
            u = u > 1.5f ? 1.0f : u < -1.5f ? -1.0f : u - u * u * u * (4.0f / 27.0f);
            float y = 2.0f * u, v;
            v = (y - s0) * G; y = v + s0; s0 = y + v;
            v = (y - s1) * G; y = v + s1; s1 = y + v;
            v = (y - s2) * G; y = v + s2; s2 = y + v;
            v = (y - s3) * G; y = v + s3; s3 = y + v;
            b[j] = y * lcomp;
        }
        if (!(fm_fabsf(s3) < 16.0f && fm_fabsf(s0) < 16.0f)) { s0 = s1 = s2 = s3 = 0.0f; for (int j = 0; j < 8; j++) b[j] = 0.0f; }   /* (never runs away) */
    }
    st[0] = s0; st[1] = s1; st[2] = s2; st[3] = s3;
}
/* the HIGH PASS on one channel, faded in and out by w (gliding by wd); cut: a cable into its cutoff, at audio rate */
static SP_FN void highpass(float *restrict lp_, float *restrict bp_, float *restrict b, const float *restrict cut, float ho0, float hod, float w, float wd)
{
    float lp = *lp_, bp = *bp_;
    for (int j = 0; j < BLK; j++) {
        float ho = clampf(ho0 * (1.0f + cut[j]), 0.0005f, 0.85f), x = b[j];
        lp += ho * bp; float h = x - lp - 1.2f * bp; bp += ho * h;
        b[j] = x + (h - x) * w; ho0 += hod; w += wd;
    }
    if (fm_fabsf(lp) < 1e-12f && fm_fabsf(bp) < 1e-12f) lp = bp = 0.0f;
    *lp_ = lp; *bp_ = bp;
}
/* a step times a level given at each eighth sample (from p), glided between: an envelope */
static SP_FN void times(float *to, const float *x, float p, const float *restrict at)
{
    for (int q = 0; q < BLK / 8; q++, to += 8, x += 8) {
        const float d = (at[q] - p) * 0.125f;
        for (int j = 0; j < 8; j++) { p += d; to[j] = x[j] * p; }
        p = at[q];
    }
}
static SP_FN void add_to(float *restrict to, const float *restrict x, float a, float b)   /* (times a glide from a to b) */
{
    const float d = (b - a) * (1.0f / (float)BLK);
    for (int j = 0; j < BLK; j++) { to[j] += x[j] * a; a += d; }
}

/* one voice's filter, on one of its channels: the low-pass faded out as LOW PASS opens fully, the high-pass in as HIGH
 * PASS comes in, over ~7 ms (an LFO or DRIFT crossing that line never switches them in with a jump) */
static SP_FN void voice_filter(Voice *V, const VStep *S, int v, int c, float *restrict b, const float *gt, const float *cut)
{
    const float ow = vm.ow, hw = vm.hw, k = 1.0f / (float)BLK;
    if (ow > 0.0f || S->ow > 0.0f) {
        float d[BLK], w = ow; const float wd = (S->ow - ow) * k;
        for (int j = 0; j < BLK; j++) d[j] = b[j];
        ladder(V->lad[c], b, gt, S->lk, S->lcomp);
        for (int j = 0; j < BLK; j++) { w += wd; b[j] += (d[j] - b[j]) * w; }
    } else ladder(V->lad[c], b, gt, S->lk, S->lcomp);
    if (hw > 0.0f || S->hw > 0.0f) highpass(&V->hlp[c], &V->hbp[c], b, cut, vm.ho[v], (S->ho[v] - vm.ho[v]) * k, hw, (S->hw - hw) * k);
    else V->hlp[c] = V->hbp[c] = 0.0f;
}

/* a control step of all the voices: L, R their mix, rs, es what goes to the REVERB and the ECHO */
static SP_FN void voices_mix(Engine *e, int blk, int sb, float *restrict L, float *restrict R, float *restrict rs, float *restrict es)
{
    const VStep *S = &vsteps[blk][sb]; const float *cut = S->cut ? &vcuth[blk][sb * BLK] : vm_zero;
    const int each = S->nv == NSRC;
    float fz[BLK], sm[2][BLK], x2[BLK];
    for (int j = 0; j < BLK; j++) L[j] = R[j] = rs[j] = es[j] = fz[j] = 0.0f;
    for (int v = 0; v < S->nv; v++) {
        Voice *V = &e->V[v]; int any = 0;
        float gt[2 * (BLK / 8 + 1)]; gt[0] = V->lG; gt[1] = V->linv;
        for (int q = 0; q < 2 * (BLK / 8); q++) gt[q + 2] = S->gt[v][q];
        V->lG = gt[2 * (BLK / 8)]; V->linv = gt[2 * (BLK / 8) + 1];
        for (int s = 0; s < NSRC && (S->live >> v & 1); s++) {   /* (its oscillators, each at its level; EACH: its one, panned after the filter) */
            if (S->grp[s] != v) continue;
            const float *x = &e->raw[blk][s][sb * BLK + 2];
            if (S->own_on) { times(x2, x, vm.own[s], S->own[s]); x = x2; }
            if (S->fz >> s & 1) add_to(fz, x, (vm.gl[s] + vm.gr[s]) * 0.5f * S->ev[v][0], (S->gl[s] + S->gr[s]) * 0.5f * S->ev[v][BLK / 8 - 1]);
            if (each) { if (S->heard >> s & 1) { for (int j = 0; j < BLK; j++) sm[0][j] = x[j]; any = 1; } }
            else {
                if (!any) { for (int j = 0; j < BLK; j++) sm[0][j] = sm[1][j] = 0.0f; any = 1; }
                add_to(sm[0], x, vm.gl[s], S->gl[s]); add_to(sm[1], x, vm.gr[s], S->gr[s]);
            }
        }
        if (any) {
            float rl = vm.rs[v], el = vm.es[v];
            for (int c = 0; c < (each ? 1 : 2); c++) { voice_filter(V, S, v, c, sm[c], gt, cut); times(sm[c], sm[c], vm.ev[v], S->ev[v]); }
            if (each) {
                add_to(L, sm[0], vm.gl[v], S->gl[v]); add_to(R, sm[0], vm.gr[v], S->gr[v]);
                const float g0 = 0.5f * (vm.gl[v] + vm.gr[v]), g1 = 0.5f * (S->gl[v] + S->gr[v]);
                if (rl > 0.0f || S->rs[v] > 0.0f) add_to(rs, sm[0], rl * g0, S->rs[v] * g1);
                if (el > 0.0f || S->es[v] > 0.0f) add_to(es, sm[0], el * g0, S->es[v] * g1);
            } else for (int c = 0; c < 2; c++) {
                add_to(c ? R : L, sm[c], 1.0f, 1.0f);
                if (rl > 0.0f || S->rs[v] > 0.0f) add_to(rs, sm[c], rl * 0.5f, S->rs[v] * 0.5f);
                if (el > 0.0f || S->es[v] > 0.0f) add_to(es, sm[c], el * 0.5f, S->es[v] * 0.5f);
            }
        } else for (int c = 0; c < 2; c++) { V->hlp[c] = V->hbp[c] = 0.0f; for (int k = 0; k < 4; k++) V->lad[c][k] = 0.0f; }   /* (silent: its filter
                                                  * at rest, nothing worked out till its next note) */
    }
    for (int k = 0; k < NSRC; k++) {
        vm.ev[k] = k < S->nv ? S->ev[k][BLK / 8 - 1] : 0.0f; vm.own[k] = S->own[k][BLK / 8 - 1];
        vm.gl[k] = S->gl[k]; vm.gr[k] = S->gr[k]; vm.rs[k] = S->rs[k]; vm.es[k] = S->es[k]; vm.ho[k] = S->ho[k];
    }
    vm.ow = S->ow; vm.hw = S->hw;
    /* FREEZE's ears: what's sounding, before the filter; two samples' worth into one, softly bounded */
    int w = fz_w;
    for (int j = 0; j < BLK; j += 2) { fz_buf[w] = to16(soft_clip((fz[j] + fz[j + 1]) * 0.5f) * 1.5f); w = w + 1 >= FZ_N ? 0 : w + 1; }
    fz_w = w;
}
#endif
