/* SPDX-License-Identifier: MPL-2.0 */
/* Bubble Gardens: the mix and the output's effects, the second core's (split from engine.c in v2.3 so it can run from RAM:
 * engine.h's FX_RAM). Nothing here may call anything outside this file: every helper it uses is built into it */
#define inline inline __attribute__((always_inline))
#include "engine.h"
#include "plat.h"

#define TILT_T (-7.0f)                   /* the balance's aim: 1-4 kHz this many dB against 125-500 Hz (pink noise ~0, the rolls'
                                          * middle ~-4.5: measured over eighty rolls): darker than pink, the owner's ear */
#define TILT_MAX 9.0f                    /* (a harsh roll calmed by up to this) */
#ifndef MOOD_TL
#define MOOD_TL 12.0f                    /* (MOOD: how far it moves the aim, dB from end to end: darker, brighter) */
#define MOOD_TR 14.0f
#define MOOD_DL 9.0f                     /* (and the tilt itself, at once) */
#define MOOD_DR 14.0f
#endif
#define TILT_LIFT 3.0f                   /* (a dull one lifted by no more than this) */
#define LEV_RMS 0.085f                   /* the leveller's loudness: a little under Expectation Reality's 0.1, the drums on top */

extern int engine_raw;
#define SP_FN FX_RAM __attribute__((noinline))
#include "space.h"
#include "vmix.h"
#include "drone.h"
static Space spc PLAT_POOL;
void engine_fx_init(void) { space_init(&spc); vm = (__typeof__(vm)){ .ow = 0.0f }; memset(&dr, 0, sizeof dr); memset(dr_ring, 0, sizeof dr_ring); dr.dry = dr.g0 = dr.gt = dr.pg = dr.rg = 1.0f; for (int i = 0; i < ENGINE_SUB; i++) dr.gs[i] = 1.0f; dr.rnd = 0x7E57u; }
void engine_fx_begin(Engine *e, int nsub)
{
    space_prep(&spc, e->spk.rdec, e->spk.rtone, e->spk.etype, e->spk.rep, e->spk.trl, e->spk.ect, e->spk.held, e->spk.time_s, nsub);
    /* (HELD: engine.h. By the MATRIX, which may press them half the time: only once the leveller's had three seconds of this patch without, no
     * longer than two seconds on end, and following again as soon as they're let go) */
    const float dt = (float)(nsub * BLK) / SR; const int hand = e->pu != PU_NONE;
    if (e->lh.of != e->p->seed) { e->lh.of = e->p->seed; e->lh.got = 0.0f; }
    if (e->mx_now) e->lh.mx += dt; else { e->lh.mx = 0.0f; if (!hand && e->playing) e->lh.got += dt; }
    const int on = hand || (e->mx_now && e->lh.got > 3.0f && e->lh.mx < 2.0f);
    if (hand) e->lh.hand = 1;
    if (on && !e->lh.on) {
        if (e->lh.back <= 0.0f) { e->lh.ss = e->lev_ss; e->lh.pk = e->lev_pk; e->lh.g = e->lev_g; e->lh.db = e->tl_db; e->lh.elo = e->tl_elo; e->lh.ehi = e->tl_ehi; e->lh.seed = e->p->seed; }
        e->lh.back = 0.0f;
    } else if (!on && e->lh.on) { e->lh.back = e->lh.seed == e->p->seed ? (e->lh.hand ? 2.0f : 0.1f) : 0.0f; e->lh.hand = 0; }
    e->lh.on = (uint8_t)on;
    if (e->lh.back > 0.0f) {                     /* (for two seconds: the tail and all still sounding never counted) */
        e->lh.back -= dt;
        e->lev_ss = e->lh.ss; e->lev_pk = e->lh.pk; e->tl_elo = e->lh.elo; e->tl_ehi = e->lh.ehi; e->tl_db += (e->lh.db - e->tl_db) * 0.02f;
    }
}

/* ------------------------------------------------------------------ the mix and the output's effects: DRIVE (tape-
 * like, uneven: warmth to fuzz), LO-FI (fewer samples, fewer bits),
 * COMP (it squeezes the garden together: glue to pumping); then LOW CUT, the top's slope, the dip under Expectation
 * Reality's kick and the leveller. Their settings glide a control step at a time; DRIVE's unevenness leaves no DC
 * (LOW CUT takes it out after) */
/* DRIVE TYPE's four characters (their loudness matched as they play: dr_mk): 0 TAPE (soft and squashed, its top dulled
 * by DRIVE's tone filter), 1 TUBE (fat and lopsided: the positive half squashed harder, rich even harmonics, warm), 2 FOLD
 * (a wavefolder: folding back on itself more and more, metallic and glassy), 3 FUZZ (squared off, an octave-up rasp from
 * its rectified half) */
static inline float drive_curve(int c, float x, float g, float dv)
{
    switch (c) {
    case 0: return soft_clip(x * g * 1.3f);
    case 1: { float u = x * g * 1.2f;
              float y = u > 0.0f ? soft_clip(u * 1.8f) / 1.8f : soft_clip(u * 0.6f) / 0.6f;
              return soft_clip(y + 0.35f * dv * y * y); }
    case 2: { float u = x * (1.8f + dv * 11.0f); return sine_c(clampf(u, -16.0f, 16.0f) * 0.25f); }
    default: { float u = clampf(x * g * 6.0f, -1.0f, 1.0f), h = soft_clip(x * g * 8.0f);
               return 0.75f * h + 0.45f * dv * (fm_fabsf(u) - 0.5f); }
    }
}

/* one side of one of CHORUS's voices: a step read back, its distance gliding (the line longer than a step, always behind) */
static SP_FN void ch_read(float *restrict to, const float *restrict cb, int w, float d, float dd, float g)
{
    for (int j = 0; j < BLK; j++) {
        float rp = (float)w - d; if (rp < 0.0f) rp += (float)CH_N;
        int i = (int)rp; const float f = rp - (float)i, a = cb[i & (CH_N - 1)], b = cb[(i + 1) & (CH_N - 1)];
        to[j] += (a + (b - a) * f) * g; w = (w + 1) & (CH_N - 1); d += dd;
    }
}
/* LOW CUT's, one of its two high-passes on one side for a step (svf_hp's, its state in locals) */
static SP_FN void lc_run(Svf *restrict f, float *restrict b)
{
    float s1 = f->ic1, s2 = f->ic2; const float a1 = f->a1, a2 = f->a2, a3 = f->a3, k = f->k;
    for (int j = 0; j < BLK; j++) {
        const float x = b[j], v3 = x + 1e-18f - s2, v1 = a1 * s1 + a2 * v3, v2 = s2 + a2 * s1 + a3 * v3;
        s1 = 2.0f * v1 - s1; s2 = 2.0f * v2 - s2; b[j] = x - k * v1 - v2;
    }
    f->ic1 = s1; f->ic2 = s2;
}

void engine_block_mix(Engine *e, float *outL, float *outR)
{
    Patch *p = e->p;
    int n = e->nblk;
    uint32_t c0 = e->clock ? e->clock() : 0;
    float lc = LOWCUT_HZ[p->lowcut % NUM_LOWCUTS];
    if (fm_fabsf(lc - e->lc_hz) > 0.5f) { e->lc_hz += (lc - e->lc_hz) * 0.2f; for (int c = 0; c < 4; c++) svf_set(&e->lc[c], e->lc_hz, c & 1 ? 1.31f : 0.54f); }
    float L = (float)p->link * 0.01f;
    float clean_t = e->clean ? 0.0f : 1.0f;      /* (USB AUDIO's OUTPUT CLEAN: the output's effects out) */
    /* (DRIFT morphing the amounts a little, each its own pace) */
    float ch_amt = clamp01((float)p->drive * 0.01f * e->fx_dr[0] + e->fx_add[0]), lofi_t = clamp01((float)p->lofi * 0.01f * e->fx_dr[1] + e->fx_add[1]), cmp_t = clamp01((float)p->comp * 0.01f * e->fx_dr[2] + e->fx_add[2]);
    float lty_t = clamp01((float)p->lofitype * 0.01f + e->fx_add[4]), cty_t = (float)(p->cmptype % NUM_CMODES);
    const int chty = p->drvtype % NUM_CHORUS;
    for (int sb = 0; sb < n / BLK; sb++) {
        float dk = 1.0f / (float)BLK;
        float lofi0 = e->lofi_v, cmp0 = e->cmp_v;
        float ch_t = ch_amt * e->clean_g;
        e->lofi_v += (lofi_t * e->clean_g - e->lofi_v) * 0.05f; e->cmp_v += (cmp_t * e->clean_g - e->cmp_v) * 0.05f;
        e->lty_v += (lty_t - e->lty_v) * 0.05f; e->cty_v += (cty_t - e->cty_v) * 0.02f;   /* (COMP's mode glided, ~25 ms) */
        /* CHORUS's voices: where each reads this control step, by its type (JUNO I and II: one a side, the sides opposite;
         * ENSEMBLE: three a side a third apart, a slow sweep and a quick shimmer; WARBLE: one, slow and deep, drifting);
         * a change of type glides there (never a jump) */
        float chd[2][3];
        {
            static const float RATE[NUM_CHORUS] = { 0.5f, 0.83f, 0.6f, 0.27f, 0.33f }, BASE[NUM_CHORUS] = { 7.0f, 7.0f, 11.0f, 12.0f, 10.0f },
                               DEPTH[NUM_CHORUS] = { 1.8f, 2.6f, 2.2f, 4.5f, 2.6f };
            e->ch_ph += RATE[chty] * (float)BLK / SR; e->ch_ph -= fm_floorf(e->ch_ph);
            e->ch_ph2 += 6.0f * (float)BLK / SR; e->ch_ph2 -= fm_floorf(e->ch_ph2);
            if ((e->ch_rt -= (float)BLK / SR) <= 0.0f) {   /* (WARBLE's drift: its own dice, this core's) */
                e->ch_seed = e->ch_seed * 1664525u + 1013904223u; e->ch_rt = 0.6f;
                e->ch_rnd = (float)(int32_t)e->ch_seed * (1.0f / 2147483648.0f);
            }
            e->ch_drift += (e->ch_rnd - e->ch_drift) * 0.004f;
            const float drift = e->ch_drift;
            const float ms = SR * 0.001f;
            for (int v = 0; v < 3; v++) {
                float want = chty == 2 || v == 0 ? 1.0f : 0.0f;
                e->ch_vw[v] += (want - e->ch_vw[v]) * 0.03f;
                for (int c = 0; c < 2; c++) {
                    float ph = e->ch_ph + (chty == 2 ? (float)v / 3.0f + (c ? 0.17f : 0.0f) : chty == 4 ? (c ? 0.02f : 0.0f) : (c ? 0.5f : 0.0f)) + (chty == 3 && c ? 0.25f : 0.0f);
                    float tri = 4.0f * fm_fabsf(ph - fm_floorf(ph) - 0.5f) - 1.0f;   /* (a triangle, as a Juno's) */
                    float d = BASE[chty] + DEPTH[chty] * (chty >= 3 ? sine_c(ph) : tri);
                    if (chty == 2) d += 0.25f * sine_c(e->ch_ph2 + (float)v / 3.0f + (float)c * 0.4f);
                    if (chty == 3) d += 1.5f * drift;
                    if (chty == 4) d += 1.8f * drift + 0.06f * sine_c(e->ch_ph2);   /* (VHS: a slow wow, both sides together,
                                                  * wandering, and a little flutter: a gentle pitch drift, ~10 cents) */
                    float tgt = d * ms, cur = e->ch_d[c][v];
                    chd[c][v] = cur + clampf(tgt - cur, -6.0f, 6.0f);   /* (glided: at most 6 samples a control step) */
                }
            }
        }
        /* LO-FI TYPE: TAPE to the left, DIGITAL to the right, both in the middle; the tape's depth glided slowly (the
         * line's length follows it, so turning it is a little tape's pitch sag, never a jump) */
        /* (v1.7, the owner's: TYPE now TAPE (0), DIGITAL (33), DISTORTION (67), FOLD (100), each fading into the next, both
         * at full between two; an older patch's TYPE a third of what it was, so it sounds as it did) */
        const float u3 = e->lty_v * 3.0f;
        float tape_t = e->lofi_v * clamp01(2.0f - 2.0f * u3), digk = clamp01(fm_minf(2.0f * u3, 4.0f - 2.0f * u3));
        const float distk = clamp01(fm_minf(2.0f * u3 - 2.0f, 6.0f - 2.0f * u3)), foldk = clamp01(2.0f * u3 - 4.0f);
        float tp0 = e->tp_amt; e->tp_amt += (tape_t - e->tp_amt) * 0.03f; if (e->tp_amt < 1e-9f) e->tp_amt = 0.0f;
        /* its line's length this control step and the next (wow and flutter are slow beside 32 samples: ramped between) */
        float td0 = e->tp_d, td1 = 0.0f;
        if (e->tp_amt > 0.0005f) {
            e->tp_wow += 0.55f * (float)BLK / SR; e->tp_wow -= fm_floorf(e->tp_wow);
            e->tp_flut += 6.3f * (float)BLK / SR; e->tp_flut -= fm_floorf(e->tp_flut);
            td1 = e->tp_amt * (1.0f + 55.0f * (1.0f + sine_c(e->tp_wow) * (0.8f + 0.2f * sine_c(e->tp_wow * 3.0f + 0.3f))) + 7.0f * (1.0f + sine_c(e->tp_flut)));
        }
        e->tp_d = td1;
        float td_d = (td1 - td0) * dk;
        float t_a = 1.0f - 0.8f * e->tp_amt, t_sq = 1.0f + 2.0f * e->tp_amt, t_mk = (1.0f + t_sq) / t_sq;
        /* COMP's modes, glided between: GLUE (10 ms attack, ~350 ms release, 2:1: holding it together), SP-404 (0.5 ms, ~90
         * ms, 12:1, squashed hard into tape saturation, its top softened: loud and crunchy), FOLD (3 ms, ~150 ms, 4:1, into
         * a wavefolder); COMP's amount pushes each harder */
        float cm = e->cty_v, wsp = clamp01(1.0f - fm_fabsf(cm - 1.0f)), wfd = clamp01(cm - 1.0f), wgl = clamp01(1.0f - cm);
        float t_att = 0.010f * wgl + 0.0005f * wsp + 0.003f * wfd, t_rel = 0.35f * wgl + 0.09f * wsp + 0.15f * wfd;
        float c_att = 1.0f - fm_expf(-1.0f / (t_att * SR)), c_rel = 1.0f - fm_expf(-1.0f / (t_rel * SR));
        /* COMP's gain: worked out once a control step from its level (a peak follower), slid to a sample at a time; and its
         * make-up: the reduction averaged over ~1 s given back (up to 12 dB), so turning COMP up never dips the level */
        float thr = -6.0f - 24.0f * e->cmp_v - 4.0f * wsp, ratio = 2.0f * wgl + 12.0f * wsp + 4.0f * wfd;
        const float ws_sp = wsp * clamp01(e->cmp_v * 8.0f), ws_fd = wfd * clamp01(e->cmp_v * 8.0f);
        const float sdv = 0.25f + 0.6f * e->cmp_v, fdv = 0.15f + 0.75f * e->cmp_v;
        const float ct = wsp;                    /* (SP-404: a little less given back: its squash is loud already) */
        float lvl_db = 6.0206f * fm_log2f(e->cmp_env + 1e-6f), over = lvl_db - thr;
        float gdb = (over > 0.0f ? -over * (1.0f - 1.0f / ratio) : 0.0f) * clamp01(e->cmp_v * 20.0f);   /* (eased in from nothing) */
        (void)ct;
        float cg_t = fm_exp2f(gdb * 0.166096f), cg0 = e->cmp_g, cg_d = (cg_t - cg0) * dk;
        /* each stage a pass of its own over the control step's 32 samples (its state in locals: short loops, kept in
         * registers) */
        float bl[BLK], br[BLK];
        float dl[BLK], dr_[BLK], rs[BLK], es[BLK]; const float dry = dr.dry; const int frozen = dr.on;
        if (dry <= 0.0f && frozen) for (int j = 0; j < BLK; j++) dl[j] = dr_[j] = rs[j] = es[j] = 0.0f;   /* (all the drone's: the voices not worked out) */
        else voices_mix(e, e->dcur ^ 1, sb, dl, dr_, rs, es);
        drone_mix(&vsteps[e->dcur ^ 1][sb], sb, dl, dr_, rs, es);
        {   /* the DC blocker (~10 Hz): what the oscillators' drives and the tangles leave, out whatever LOW CUT says */
            /* (WHISPER, v3.0: a sample up, a sample down, 200 dB under: in the gaps this once died away through the denormals for a
             * quarter of a second, and everything after it with it, each four or five times as slow to work out) */
            float cg = e->clean_g, x0 = e->dc_x[0], x1 = e->dc_x[1], y0 = e->dc_y[0], y1 = e->dc_y[1], wh = 1e-10f;
            for (int j = 0; j < BLK; j++) {
                cg += (clean_t - cg) * 0.002f;
                float l = dl[j] + wh, r = dr_[j] + wh; wh = -wh;
                float yl = l - x0 + 0.9986f * y0, yr = r - x1 + 0.9986f * y1;
                x0 = l; x1 = r; y0 = yl; y1 = yr;
                bl[j] = yl; br[j] = yr;
            }
            e->clean_g = cg; e->dc_x[0] = x0; e->dc_x[1] = x1; e->dc_y[0] = y0; e->dc_y[1] = y1;
        }
        if (tp0 > 0.0005f || e->tp_amt > 0.0005f) {   /* LO-FI's TAPE: wow (slow) and flutter (quick) on a short line, the top
                                                  * dulled, a little squeeze; its line's length grows with it from nothing */
            int w = e->tp_w; float z0 = e->tp_lp[0], z1 = e->tp_lp[1];
            float *b0 = e->tp_buf[0], *b1 = e->tp_buf[1];
            const float tpd = (e->tp_amt - tp0) * dk;
            for (int j = 0; j < BLK; j++) {
                float l = bl[j], r = br[j];
                b0[w] = l; b1[w] = r;
                float rp = (float)w - (td0 + td_d * (float)j); if (rp < 0.0f) rp += (float)TAPE_N;
                int i0 = (int)rp; float fr = rp - (float)i0; i0 &= TAPE_N - 1; int i1 = (i0 + 1) & (TAPE_N - 1);
                float tl = b0[i0] + (b0[i1] - b0[i0]) * fr, tr = b1[i0] + (b1[i1] - b1[i0]) * fr;
                w = (w + 1) & (TAPE_N - 1);
                z0 += t_a * (tl - z0); z1 += t_a * (tr - z1);   /* (the top: from open down to ~2.5 kHz) */
                float k = clamp01((tp0 + tpd * (float)j) * 20.0f);   /* (eased in) */
                bl[j] = l + (soft_clip(z0 * t_sq) * t_mk - l) * k; br[j] = r + (soft_clip(z1 * t_sq) * t_mk - r) * k;
            }
            e->tp_w = w; e->tp_lp[0] = z0; e->tp_lp[1] = z1;
        }
        if ((lofi0 > 0.005f || e->lofi_v > 0.005f) && digk > 0.0f) {   /* LO-FI's DIGITAL: held for longer and longer between
                                                  * samples, fewer and fewer levels (eased in, never a jump) */
            float cnt = e->lf_cnt, h0 = e->lf_h[0], h1 = e->lf_h[1];
            const float lvd = (e->lofi_v - lofi0) * dk;
            for (int j = 0; j < BLK; j++) {
                float lv = (lofi0 + lvd * (float)j) * digk;
                if (lv <= 0.005f) continue;
                cnt += 1.0f - lv * 0.94f;
                if (cnt >= 1.0f) {
                    cnt -= fm_floorf(cnt);
                    float q = fm_exp2f(13.0f - lv * 9.5f);
                    h0 = (float)(int32_t)(bl[j] * q) / q; h1 = (float)(int32_t)(br[j] * q) / q;
                }
                float w = clamp01(lv * 4.0f);
                bl[j] += (h0 - bl[j]) * w; br[j] += (h1 - br[j]) * w;
            }
            e->lf_cnt = cnt; e->lf_h[0] = h0; e->lf_h[1] = h1;
        }
        {   /* LO-FI's DISTORTION (v1.7): driven into a soft, slightly lopsided clip (warm at first, then a fuzz), its top
             * softened more as it's pushed, the level held; and its FOLD: the wave folded back on itself (a Buchla's or a
             * Serge's: rounded at first, then glassy and ringing), its top a little softened. Each worked at twice the rate
             * (the half-sample between guessed), so the edges they make fold back less as aliases; eased in and out */
            float da0 = e->ds_a, da1 = e->lofi_v * distk, fa0 = e->fd_a, fa1 = e->lofi_v * foldk;
            e->ds_a = da1; e->fd_a = fa1;
            if (da0 > 0.0005f || da1 > 0.0005f || fa0 > 0.0005f || fa1 > 0.0005f) {
                /* (both driven by the wave's shape, not by how loud it is: the signal brought to about 1 by a follower of
                 * its peaks (this control step's highest, falling ~120 ms after), shaped, then put back to its own level;
                 * the follower's level glided across the step, so nothing steps) */
                float pk = 0.0f;
                for (int j = 0; j < BLK; j++) pk = fm_maxf(pk, fm_maxf(fm_fabsf(bl[j]), fm_fabsf(br[j])));
                float env0 = e->df_env, env1 = fm_maxf(pk, env0 * 0.9942f);
                e->df_env = env1;
                const int att = env1 > env0 * 2.0f;   /* (a note's attack: followed sample by sample, never met by the quiet before it, and cracked;
                                                  * v3.4: the step's peak from its first sample stepped what was still ringing, a tick under a soft
                                                  * attack; v3.1: a slower rise is glided like the rest) */
                float atp = env0;
                const float ne0 = env0 + 0.01f, ne1 = env1 + 0.01f, iv0 = 1.0f / ne0, iv1 = 1.0f / ne1;
                const float ned = (ne1 - ne0) * dk, ivd = (iv1 - iv0) * dk;
                /* DISTORTION: unity for the quiet parts, the peaks squashed, lopsided; its curve set for the step */
                const float am = 0.5f * (da0 + da1), g = 1.0f + 14.0f * am * am, o = 0.15f * am, so = soft_clip(o * g);
                const float nk = am > 0.0005f ? 0.6f / (soft_clip((0.6f + o) * g) - so) : 1.0f, tc = 0.85f - 0.55f * am;
                /* FOLD: a gentle round saturation first, then folding over and over */
                const float fm_ = 0.5f * (fa0 + fa1), fg = 0.8f + 3.6f * fm_, fnk = 1.0f / fm_maxf(1.0f, fm_sin_turns(fm_minf(fg, 1.0f) * 0.25f)), fc = 0.8f - 0.35f * fm_;
                const float dd = (da1 - da0) * dk, fdd = (fa1 - fa0) * dk;
                float zl = e->ds_z[0], zr = e->ds_z[1], fl = e->fd_z[0], fr2 = e->fd_z[1], xpl = e->fd_x[0], xpr = e->fd_x[1];
                for (int j = 0; j < BLK; j++) {
                    float l = bl[j], r = br[j], ne = ne0 + ned * (float)j, inv = iv0 + ivd * (float)j;
                    if (att) { atp = fm_maxf(atp, fm_maxf(fm_fabsf(l), fm_fabsf(r))); ne = atp + 0.01f; inv = 1.0f / ne; }
                    float a = da0 + dd * (float)j;
                    if (a > 0.0005f) {
                        float w = clamp01(a * 12.0f);
                        float yl = (soft_clip((l * inv + o) * g) - so) * nk * ne, yr = (soft_clip((r * inv + o) * g) - so) * nk * ne;
                        zl += tc * (yl - zl); zr += tc * (yr - zr);
                        l += (zl - l) * w; r += (zr - r) * w;
                    }
                    float fa = fa0 + fdd * (float)j;
                    if (fa > 0.0005f) {          /* (worked at twice the rate, the half-sample between guessed: fewer aliases) */
                        float w = clamp01(fa * 12.0f), lm = 0.5f * (l + xpl), rm = 0.5f * (r + xpr);
                        float yl = 0.5f * (fold(lm * inv * fg + 1e-12f) + fold(l * inv * fg + 1e-12f)) * fnk * ne;
                        float yr = 0.5f * (fold(rm * inv * fg + 1e-12f) + fold(r * inv * fg + 1e-12f)) * fnk * ne;
                        fl += fc * (yl - fl); fr2 += fc * (yr - fr2);
                        xpl = l; xpr = r;
                        l += (fl - l) * w; r += (fr2 - r) * w;
                    } else { xpl = l; xpr = r; }
                    bl[j] = l; br[j] = r;
                }
                /* (never left to fall into the tiny numbers a processor is slow with: a held DIGITAL's exact silence) */
                zl += 1e-15f; zl -= 1e-15f; zr += 1e-15f; zr -= 1e-15f; fl += 1e-15f; fl -= 1e-15f; fr2 += 1e-15f; fr2 -= 1e-15f;
                e->df_env += 1e-15f; e->df_env -= 1e-15f;
                e->ds_z[0] = zl; e->ds_z[1] = zr; e->fd_z[0] = fl; e->fd_z[1] = fr2; e->fd_x[0] = xpl; e->fd_x[1] = xpr;
            }
        }
        {   /* the FREQUENCY SHIFTER, a Bode's: every partial moved by the same few Hz, up or down (so out of their harmony:
             * metallic, or a slow barber-pole swirl near 0): the signal split in two 90 degrees apart (two chains of
             * allpasses, Olli Niemitalo's), each turned by a quadrature sine, and summed */
            static const float FA[4] = { 0.6923878f * 0.6923878f, 0.9360654322959f * 0.9360654322959f, 0.9882295226860f * 0.9882295226860f, 0.9987488452737f * 0.9987488452737f },
                               FB[4] = { 0.4021921162426f * 0.4021921162426f, 0.8561710882420f * 0.8561710882420f, 0.9722909545651f * 0.9722909545651f, 0.9952884791278f * 0.9952884791278f };
            float d = ((float)p->shift - 50.0f) * 0.02f, hz_t = 300.0f * d * fm_fabsf(d) + e->l_shift;   /* (fine near the middle) */
            float m0 = e->fs_mix; e->fs_mix += (clamp01((float)p->shmix * 0.01f + e->fx_add[3]) * e->clean_g - e->fs_mix) * 0.05f; const float md = (e->fs_mix - m0) * dk;
            float h0 = e->fs_hz; e->fs_hz += (hz_t - e->fs_hz) * 0.05f; const float hd = (e->fs_hz - h0) * dk;
            if (m0 > 0.0005f || e->fs_mix > 0.0005f) {
                float ph_end = e->fs_ph;
                for (int c = 0; c < 2; c++) {
                    float *b = c ? br : bl, ph = e->fs_ph;
                    float (*X)[2] = e->fs_x[c], (*Y)[2] = e->fs_y[c];
                    for (int j = 0; j < BLK; j++) {
                        float x = b[j], u = x, w = x;
                        for (int k = 0; k < 4; k++) {
                            float y = FA[k] * (u + Y[k][1]) - X[k][1]; X[k][1] = X[k][0]; X[k][0] = u; Y[k][1] = Y[k][0]; Y[k][0] = y; u = y;
                            float z = FB[k] * (w + Y[k + 4][1]) - X[k + 4][1]; X[k + 4][1] = X[k + 4][0]; X[k + 4][0] = w; Y[k + 4][1] = Y[k + 4][0]; Y[k + 4][0] = z; w = z;
                        }
                        float re = e->fs_dly[c]; e->fs_dly[c] = u;
                        ph += (h0 + hd * (float)(j + 1)) * (1.0f / SR); ph -= fm_floorf(ph);
                        float sh = re * sine_c(ph + 0.25f) + w * sine_c(ph), m = m0 + md * (float)(j + 1);
                        b[j] = x + (sh - x) * m;
                    }
                    ph_end = ph;
                }
                e->fs_ph = ph_end;
            }
        }
        {   /* CHORUS: the voice copied onto a short line and read back wobbling (one voice a side, or ENSEMBLE's three),
             * mixed in with the dry; the line always written, so turning it up starts it clean */
            float *cb0 = e->ch_buf[0], *cb1 = e->ch_buf[1];
            int w = e->ch_w;
            const float wt0 = e->ch_wet; e->ch_wet += (ch_t - e->ch_wet) * 0.05f;
            const float dg0 = e->ch_dg; e->ch_dg += ((chty == 4 ? 0.85f : 0.35f) - e->ch_dg) * 0.05f;   /* (VHS: mostly the
                                                  * wobbling copy, so the pitch moves, not a doubling; glided) */
            if (wt0 < 0.0005f && e->ch_wet < 0.0005f) {
                for (int j = 0; j < BLK; j++) { cb0[w] = bl[j]; cb1[w] = br[j]; w = (w + 1) & (CH_N - 1); }
            } else {
                float dd[2][3], d0[2][3];
                for (int c = 0; c < 2; c++) for (int v = 0; v < 3; v++) { d0[c][v] = e->ch_d[c][v]; dd[c][v] = (chd[c][v] - d0[c][v]) * dk; e->ch_d[c][v] = chd[c][v]; }
                const float wtd = (e->ch_wet - wt0) * dk, dgd = (e->ch_dg - dg0) * dk, vn = e->ch_vw[0] + e->ch_vw[1] + e->ch_vw[2];
                const float vk = vn > 0.01f ? 1.0f / vn : 1.0f;
                float wl[BLK], wr[BLK]; const int w0 = w;
                for (int j = 0; j < BLK; j++) { cb0[w] = bl[j]; cb1[w] = br[j]; w = (w + 1) & (CH_N - 1); wl[j] = wr[j] = 0.0f; }
                for (int v = 0; v < 3; v++) if (e->ch_vw[v] >= 0.001f) { ch_read(wl, cb0, w0, d0[0][v], dd[0][v], e->ch_vw[v] * vk); ch_read(wr, cb1, w0, d0[1][v], dd[1][v], e->ch_vw[v] * vk); }
                float m = wt0, dg = dg0;
                for (int j = 0; j < BLK; j++) {
                    const float dm = 1.0f - dg * m, wm = (0.75f + (dg - 0.35f) * 0.4f) * m;
                    bl[j] = bl[j] * dm + wl[j] * wm; br[j] = br[j] * dm + wr[j] * wm; m += wtd; dg += dgd;
                }
            }
            e->ch_w = w;
        }
        {   /* SPACE (v2.2): the REVERB and the ECHO from the sends, added here so COMP, LOW CUT, the dip under Expectation
             * Reality's kick and the leveller hold them with the rest */
            const float sg_ = e->space_g * e->clean_g;   /* (the guard's: faded out, then not worked out at all) */
            e->space_g = clampf(e->space_g + (e->eased_fx ? -0.02f : 0.02f), 0.0f, 1.0f);
            const float rg = dr.rg; dr.rg += ((dr.ghost ? dr.pg : 1.0f) - rg) * 0.5f; if (dr.rg > 0.9999f) dr.rg = 1.0f;   /* (a FREEZE pumped by itself: its reverb and echoes with it) */
            if (e->space_g > 0.0f || sg_ > 0.0f) space_run(&spc, rs, es, bl, br, e->spk.rtype, e->spk.etype, e->spk.time_s, sg_ * rg, e->space_g * e->clean_g * dr.rg);
        }
        {   /* COMP (its ears: quick to rise, slow to fall, as COMP TYPE says), LOW CUT, the top (a gentle slope from ~6 kHz,
             * the air above left to Expectation Reality's hats, aliasing tamed), Expectation Reality's kick (the garden
             * dipping under it, LINK: up to 7 dB, back within an eighth), the leveller's ears */
            const float tc = e->p->s[0].sflags & SX_AIR ? 0.82f : 0.55f;   /* (the top: ~6 kHz, or AIR's ~12) */
            float ce = e->cmp_env, t0 = e->top[0], t1 = e->top[1], dg_ = e->duck_g, du = e->duck, ss = e->lev_ss, pk = e->lev_pk;
            const int con = cmp0 > 0.005f || e->cmp_v > 0.005f;
            float *oL = outL + sb * BLK, *oR = outR + sb * BLK;
            float cmi = 0.0f, bm = 0.0f, wh = 1e-10f;
            for (int j = 0; j < BLK; j++) {
                float l = bl[j] + wh, r = br[j] + wh; wh = -wh;   /* (the WHISPER again: LO-FI's DIGITAL rounds it off to nothing) */
                cmi += l * l + r * r;
                float a = fm_maxf(fm_fabsf(l), fm_fabsf(r));
                ce += (a - ce) * (a > ce ? c_att : c_rel);
                if (con) { float g = cg0 + cg_d * (float)(j + 1); l *= g; r *= g; }
                bl[j] = l; br[j] = r;
            }
            e->cmp_env = ce; e->cmp_g = cg0 + cg_d * (float)BLK;
            /* COMP's shaper (SP-404: tape saturation, its top softened; FOLD: a wavefolder), pushed harder as COMP turns up,
             * its level matched as it plays (so a mode, or more COMP, changes the character, never the level) */
            if (ws_sp > 0.002f || ws_fd > 0.002f) {
                float lp0 = e->dr_lp[0], lp1 = e->dr_lp[1], si = 0.0f, so = 0.0f, dmk = e->dr_mk;
                const float gs = 1.0f + sdv * 5.0f + sdv * sdv * 12.0f, gf = 1.0f + fdv * 5.0f;
                const float tk = 1.0f - 0.6f * ws_sp * clamp01(sdv * 2.0f);
                for (int j = 0; j < BLK; j++) {
                    float l = bl[j], r = br[j], la = l, ra = r;
                    if (ws_sp > 0.002f) { la += (drive_curve(0, l, gs, sdv) - la) * ws_sp; ra += (drive_curve(0, r, gs, sdv) - ra) * ws_sp; }
                    if (ws_fd > 0.002f) { la += (drive_curve(2, l, gf, fdv) - la) * ws_fd; ra += (drive_curve(2, r, gf, fdv) - ra) * ws_fd; }
                    lp0 += tk * (la - lp0); lp1 += tk * (ra - lp1);
                    si += l * l + r * r; so += lp0 * lp0 + lp1 * lp1;
                    bl[j] = lp0 * dmk; br[j] = lp1 * dmk;
                }
                e->dr_lp[0] = lp0; e->dr_lp[1] = lp1;
                e->dr_in += (si - e->dr_in) * 0.0025f; e->dr_out += (so - e->dr_out) * 0.0025f;
                float t = e->dr_out > 1e-9f ? fm_sqrtf(e->dr_in / e->dr_out) : 1.0f;
                e->dr_mk += (clampf(t, 0.01f, 2.0f) - e->dr_mk) * 0.01f;
            } else { e->dr_lp[0] = bl[BLK - 1]; e->dr_lp[1] = br[BLK - 1]; e->dr_mk = 1.0f; e->dr_in = e->dr_out = 0.0f; }
            /* COMP's make-up: the whole stage's level out matched to its level in (over ~0.5 s), whatever the patch, the mode,
             * the amount: turning COMP up never dips the level (nor lifts it); the squash within it still heard */
            {
                float cmo = 0.0f, m0 = e->cm_mk;
                for (int j = 0; j < BLK; j++) cmo += bl[j] * bl[j] + br[j] * br[j];
                e->cm_in += (cmi - e->cm_in) * 0.0015f; e->cm_out += (cmo - e->cm_out) * 0.0015f;
                float t = con && e->cm_out > 1e-10f ? fm_sqrtf(e->cm_in / e->cm_out) : 1.0f;
                e->cm_mk += (clampf(t, 0.25f, 16.0f) - e->cm_mk) * 0.006f;
                /* (never more make-up than the squash it makes up for: the compressor's gain, followed down at once and
                 * back up over ~0.2 s, a little over. A patch squashed hard then let go (silence, COMP turned down, its
                 * mode changed, an LFO on it) once kept its x12 and the next note came out 20 dB too loud) */
                if (e->cmp_g < e->cm_gr) e->cm_gr = e->cmp_g; else e->cm_gr += (e->cmp_g - e->cm_gr) * 0.004f;
                const float cap = 1.6f / fm_maxf(e->cm_gr, 0.0625f);
                if (e->cm_mk > cap) e->cm_mk = cap;
                const float md = (e->cm_mk - m0) * dk;
                for (int j = 0; j < BLK; j++) { float g = m0 + md * (float)(j + 1); bl[j] *= g; br[j] *= g; }
            }
            /* THE BALANCE (as After Images'): the mix's lows (125-500 Hz) and highs (1-4 kHz) weighed over ~3 s, and the
             * whole tilted round 700 Hz toward a pink balance, up to 6 dB either way, slowly (~3 s): a dark roll lifted,
             * a harsh one calmed, each still itself */
            {
                float m0 = e->tl_m[0], m1 = e->tl_m[1], m2 = e->tl_m[2], m3 = e->tl_m[3], elo = e->tl_elo, ehi = e->tl_ehi;
                float s0 = e->tl_s[0], s1 = e->tl_s[1];
                {   const float md = (float)e->p->mood * 0.01f - 0.5f; e->tl_md += (md * (md < 0.0f ? MOOD_DL : MOOD_DR) - e->tl_md) * 0.012f; }   /* (MOOD's own, over ~60 ms) */
                const float gl = fm_exp2f(-(e->tl_db + e->tl_md) * (0.5f / 6.0206f)), gh = 1.0f / gl;   /* (half the tilt each side) */
                for (int j = 0; j < BLK; j++) {
                    float x = 0.5f * (bl[j] + br[j]);
                    m0 += 0.0177f * (x - m0); m1 += 0.0688f * (x - m1); m2 += 0.1328f * (x - m2); m3 += 0.4350f * (x - m3);
                    float lo = m1 - m0, hi = m3 - m2;
                    elo += (lo * lo - elo) * 0.0000076f; ehi += (hi * hi - ehi) * 0.0000076f;
                    s0 += 0.0950f * (bl[j] - s0); s1 += 0.0950f * (br[j] - s1);   /* (the split, ~700 Hz) */
                    bl[j] = s0 * gl + (bl[j] - s0) * gh; br[j] = s1 * gl + (br[j] - s1) * gh;
                }
                e->tl_m[0] = m0; e->tl_m[1] = m1; e->tl_m[2] = m2; e->tl_m[3] = m3; e->tl_elo = elo; e->tl_ehi = ehi;
                e->tl_s[0] = s0; e->tl_s[1] = s1;
                if (elo > 1e-9f && ehi > 1e-10f) {   /* (silence: left as it is) */
                    const int air = (e->p->s[0].sflags & SX_AIR) != 0;   /* (AIR: aimed brighter, as the owner's references sit) */
                    float meas = 4.3429f * fm_logf(ehi / elo); const float md = (float)e->p->mood * 0.01f - 0.5f;   /* (v2.9, the owner's: "the mood macro doesn't
                                                  * seem to do much now": the aim goes where MOOD points, or the balance undoes it) */
                    const float aim = (air ? -3.0f : TILT_T) + md * (md < 0.0f ? MOOD_TL : MOOD_TR);
                    float want = clampf(aim - meas, -TILT_MAX, md < 0.0f ? (air ? 6.0f : TILT_LIFT) * (1.0f + 2.0f * md) : air ? 6.0f : TILT_LIFT + 6.0f * md);
                    if (engine_raw) want = 0.0f;
                    e->tl_db += (want - e->tl_db) * 0.00025f;   /* (~3 s, a control step at a time) */
                }
            }
            lc_run(&e->lc[0], bl); lc_run(&e->lc[1], bl); lc_run(&e->lc[2], br); lc_run(&e->lc[3], br);
            for (int j = 0; j < BLK; j++) {
                t0 += tc * (bl[j] - t0); t1 += tc * (br[j] - t1);
                float dg = 1.0f - L * 0.55f * du;
                dg_ += (dg - dg_) * (dg < dg_ ? 0.02f : 0.0015f);
                du *= 0.99975f;
                float l = t0 * dg_, r = t1 * dg_;
                ss += (0.5f * (l * l + r * r) - ss) * 0.000008f;   /* (~3 s of loudness) */
                float m = fm_maxf(fm_fabsf(l), fm_fabsf(r)); pk = m > pk ? m : pk * 0.999997f;   /* (a peak remembered ~8 s: a sparse patch's gaps never let its next note come up too loud) */
                if (m > bm) bm = m;
                oL[j] = l; oR[j] = r;
            }
            e->top[0] = t0; e->top[1] = t1; e->duck_g = dg_; e->duck = du; e->lev_ss = ss; e->lev_pk = pk;
            /* the leveller's gain, glided across the block (never a step), and a block late: it sees each block before
             * it plays (0.7 ms, nothing to hear or to clock), so a loud one (a note after a quiet stretch it had turned
             * up, TEMPLE's ping after a long drone; a hard attack on a block's first sample) never passes -2 dB: the gain
             * is down to it by the time it starts, and comes back up slowly, as it does. The limiter after it has
             * nothing to do */
            {
                float g0 = e->lev_gc, g1 = e->lev_g, worst = fm_maxf(bm, e->la_pk);
                if (worst * g1 > 0.8f) { g1 = 0.8f / worst; if (g1 < e->lev_g) e->lev_g = g1; }
                const float gd = (g1 - g0) * (1.0f / (float)BLK);
                for (int j = 0; j < BLK; j++) {
                    float g = g0 + gd * (float)(j + 1), l = e->la[0][j], r = e->la[1][j];
                    e->la[0][j] = oL[j]; e->la[1][j] = oR[j];
                    oL[j] = l * g; oR[j] = r * g;
                }
                e->lev_gc = g1; e->la_pk = bm;
            }
        }
    }
    float rms = fm_sqrtf(e->lev_ss + 1e-9f), want = clampf(LEV_RMS / (rms + 1e-4f), 0.3f, 3.0f);
    /* (silence: left as it is. v3.4: but a few short quiet notes a bar, FIZZ at its sparsest, were taken for it and never turned up, 20 dB under the
     * rest: four seconds of that, with peaks in it, isn't silence) */
    if (rms >= 0.004f || e->lev_pk < 0.03f) e->lev_thin = 0.0f; else e->lev_thin = fm_minf(e->lev_thin + (float)n / SR, 10.0f);
    if (rms < 0.004f && e->lev_thin < 4.0f) want = e->lh.back > 0.0f ? e->lh.g : e->lev_g;
    want = fm_minf(want, 0.7f / (e->lev_pk + 1e-4f));   /* (a sparse patch's quiet stretches never pull its notes up past -3 dB) */
    if (engine_raw) want = e->lev_g = 1.0f;
    e->lev_g += (want - e->lev_g) * (want < e->lev_g ? 0.05f : e->lh.back > 0.0f ? 0.03f : 0.004f);   /* (down quicker than up: up over ~1.5 s) */
    if (e->clock) e->cost_fx = (float)(e->clock() - c0);
}
