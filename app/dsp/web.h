/* SPDX-License-Identifier: MPL-2.0 */
/* Bubble Gardens: THE WEB (v2.9, the owner's: "not using sequencers and just clocks and lfos and gates routed together and to
 * the oscillators"): DIMENSIONS' and ENTITY's notes and movement. A small modular's worth of modules, patched together by REC:
 * a clock (yours, or two that bend each other's speed), its divisions, four LFOs bending each other's, comparators, a shift register
 * (a Benjolin's or a Turing Machine's), a loop of eight sampled voltages that forgets, a coin, sample and holds, bursts,
 * envelopes that start each other as they die; and what they're plugged into: each oscillator's trigger (two gates through
 * logic, and a chance), pitch, length, filter, SHAPE and place, and the depth of every cable, so the FM and PM move with it.
 * Ten kinds (TYPE, kept in the first sequencer's), each a way of patching them; the rest from the patterns' seed, so a clip is
 * another patching of it and SAVE brings it back. Part of engine.c */
#ifndef BG_WEB_H
#define BG_WEB_H

#define WR(z, a, b) ((a) + (int)rng_int((z), (b) - (a) + 1))
#define WB(g) (1u << (g))
static int web_on(const Engine *e) { return (e->p->ext[0] & EXT_WEB) != 0; }
static int web_kind(const Patch *p) { return p->q[0].gen % NUM_WEBS; }
static int web_raw(const Patch *p) { return web_kind(p) >= WEB_SHORT; }         /* (no scale: every pitch free) */
static int web_hold(const Patch *p) { return web_kind(p) == WEB_SHORT || web_kind(p) == WEB_RIPPED; }   /* (always sounding, gated) */

/* ---- patching it */
static void wr_mods(WVoice *v, Rng *z, int s, int k)
{
    static const uint8_t LC[6] = { CV_L1, CV_L2, CV_MEM, CV_DA, CV_L0, CV_DB };
    v->lcv = LC[rng_int(z, 6)]; v->llo = (int8_t)WR(z, -6, 2); v->lsp = (int8_t)WR(z, 8, 20);
    v->hcv = (uint8_t)(rng_chance(z, 0.5f) ? CV_R0 + s : LC[rng_int(z, 6)]); v->hsp = (int8_t)(WR(z, 10, 34) * (rng_chance(z, 0.3f) ? -1 : 1));
    v->ncv = LC[rng_int(z, 6)]; v->nsp = (int8_t)(WR(z, 25, 50) * (s & 1 ? -1 : 1));
    static const uint8_t TG[6] = { WG_D7, WG_D5, WG_D8, WG_L2, WG_B2, WG_B6 };
    v->ta = TG[rng_int(z, 6)]; v->tb = TG[rng_int(z, 6)];
    if (s == 2) { v->lsp = (int8_t)(v->lsp / 2); v->llo = -5; v->nsp = (int8_t)(v->nsp / 4); v->ta = v->tb = 0; }   /* (the low one: steady) */
    if (k >= WEB_SHORT) { v->llo = (int8_t)WR(z, -26, -10); v->lsp = (int8_t)WR(z, 28, 46); v->nsp = (int8_t)(v->nsp * 3 / 2); }
}
/* a cable's: what moves its depth, and which envelope it dies with */
static void wr_cable(WCable *w, const Patch *p, Rng *z, int i, int k)
{
    static const uint8_t DC[8] = { CV_L0, CV_L1, CV_DA, CV_DB, CV_MEM, CV_L2, CV_CQ, CV_CQ };
    const Cable *c = pcab_c(p, i); const int raw = k >= WEB_SHORT;
    int to = c->to < DST_LP ? c->to / NKINDS : -1, kd = c->to < DST_LP ? c->to % NKINDS : 9;
    const int f = c->from < NSRC ? c->from : 0;
    memset(w, 0, sizeof *w);
    w->cv = raw ? CV_CQ : DC[rng_int(z, 8)];
    w->env = (uint8_t)(1 + (to >= 0 && p->s[to].level ? to : p->s[f].level ? f : 0));
    if (rng_chance(z, 0.2f)) w->env = 0;
    switch (kd) {
    case K_FM: case K_PM: w->lo = (uint8_t)WR(z, 3, 10); w->sp = (uint8_t)WR(z, 35, 58); break;
    case K_RING: w->lo = 0; w->sp = 48; w->gate = (uint8_t)(WG_L0 + rng_int(z, 4)); break;
    case K_SYNC: w->lo = 50; w->sp = 0; w->gate = (uint8_t)(rng_chance(z, 0.5f) ? WG_B3 : WG_L10); w->env = 0; break;
    case K_SHAPE: w->lo = 5; w->sp = 40; break;
    default: w->lo = 5; w->sp = (uint8_t)WR(z, 15, 30); w->env = 0; break;
    }
    if (!raw && (kd == K_FM || kd == K_PM) && rng_chance(z, 0.3f)) w->gate = (uint8_t)(rng_chance(z, 0.5f) ? WG_SLOW : WG_L0 + rng_int(z, 4));
    if (raw) {
        w->env = web_hold(p) ? 0 : (uint8_t)(rng_chance(z, 0.6f) ? w->env : 0);
        if (kd == K_FM) { const int big = !(i & 1) || rng_chance(z, 0.25f); w->sp = (uint8_t)(big ? WR(z, 120, 180) : WR(z, 18, 45)); w->lo = 0; w->storm = (uint8_t)!big; }
        if (kd == K_PM) w->sp = (uint8_t)WR(z, 30, 55);
        if (kd == K_RING) w->gate = 0;
    }
}
static void web_make(Web *W, const Patch *p, uint32_t seed)
{
    const int k = web_kind(p); Rng z; rng_seed(&z, seed ^ 0x3EB0u);
    memset(W->v, 0, sizeof W->v); memset(W->l, 0, sizeof W->l);
    /* the LFOs: slow, slower, quicker and quick, each bending the next one's speed */
    static const float LH[4][2] = { { 0.045f, 0.09f }, { 0.10f, 0.24f }, { 0.25f, 0.60f }, { 1.2f, 5.5f } };
    for (int i = 0; i < 4; i++) { W->l[i].hz = LH[i][0] + (LH[i][1] - LH[i][0]) * rng_f(&z); W->l[i].xm = (uint8_t)((i + 1 + rng_int(&z, 3)) & 3); W->l[i].xd = 0.3f + 0.5f * rng_f(&z); W->l[i].sine = (uint8_t)rng_chance(&z, 0.4f); }
    W->slow_hz = 0.012f + 0.02f * rng_f(&z); W->loop = (uint8_t)(rng_chance(&z, 0.5f) ? 8 : WR(&z, 5, 7));
    static const uint8_t PERM[6][5] = { { 2, 3, 1, 4, 2 }, { 4, 1, 3, 2, 2 }, { 1, 4, 2, 3, 2 }, { 3, 2, 4, 1, 2 }, { 1, 2, 3, 5, 1 }, { 5, 1, 2, 3, 1 } };
    for (int i = 0; i < 5; i++) W->st_w[i] = PERM[rng_int(&z, 6)][i];
    for (int i = 0; i < 4; i++) { static const uint8_t TP[8][3] = { { 0, 3, 5 }, { 1, 4, 7 }, { 2, 3, 6 }, { 0, 4, 6 }, { 1, 2, 5 }, { 3, 5, 7 }, { 0, 2, 7 }, { 1, 5, 6 } }; const int t = rng_int(&z, 8); if (i < 2) for (int b = 0; b < 3; b++) W->tap[i][b] = TP[t][b]; }
    WVoice *A = &W->v[0], *B = &W->v[1], *C = &W->v[2], *D = &W->v[3];
    for (int s = 0; s < NSRC; s++) { wr_mods(&W->v[s], &z, s, k); W->v[s].odds = 100; W->v[s].vcv = (uint8_t)(rng_chance(&z, 0.5f) ? CV_MEM : CV_DB); W->v[s].slide = 1; }
    for (int i = 0; i < NCAB; i++) wr_cable(&W->c[i], p, &z, i, k);
    static const uint8_t PA[7][2] = { { WG_D3, WG_D4 }, { WG_D3, WG_D5 }, { WG_D4, WG_D5 }, { WG_D3, WG_D8 }, { WG_D5, WG_D7 }, { WG_D2, WG_D3 }, { WG_D7, WG_D4 } };
    static const uint8_t PB[6][2] = { { WG_D5, WG_D4 }, { WG_D7, WG_D3 }, { WG_D3, WG_D2 }, { WG_D8, WG_D5 }, { WG_D5, WG_D8 }, { WG_D7, WG_D2 } };
    const uint8_t *pa = PA[rng_int(&z, 7)], *pb = PB[rng_int(&z, 6)];
    A->fol = 1;                                   /* (the hidden one's pitch: A's) */
    switch (k) {
    case WEB_DIV:                                 /* one clock's divisions fighting through logic; the pitch their sum, a staircase */
        A->tk = WT_CK; A->a = pa[0]; A->b = pa[1]; A->op = WO_XOR; A->pcv = CV_ST; A->span = (int8_t)WR(&z, 7, 12); A->dcv = CV_L2; A->dlo = -10; A->dsp = (int8_t)WR(&z, 14, 24);
        B->tk = WT_CK; B->a = pb[0]; B->b = pb[1]; B->op = WO_NOT; B->pcv = CV_ST; B->span = (int8_t)-WR(&z, 5, 8); B->off = (int8_t)WR(&z, 6, 11); B->dcv = CV_DA; B->dlo = -7; B->dsp = 5;
        C->tk = WT_CK; C->a = WG_D7; C->b = (uint8_t)(rng_chance(&z, 0.5f) ? WG_D8 : WG_D5); C->op = WO_XOR; C->edge = 1; C->pcv = CV_MEM; C->span = 3; C->dlo = 9; C->blip = (int8_t)WR(&z, 10, 19); C->blipt = 28;
        break;
    case WEB_CROSS:                               /* two clocks bending each other through a shift register that they fill */
        W->ohz[0] = 2.2f + 1.6f * rng_f(&z); W->ohz[1] = 0.6f + 0.6f * rng_f(&z);
        A->tk = WT_O1; A->a = WG_B0; A->b = (uint8_t)WR(&z, WG_B3, WG_B5); A->op = WO_OR; A->pcv = CV_DA; A->span = (int8_t)WR(&z, 6, 9); A->off = -1; A->dcv = CV_DB; A->dlo = -16; A->dsp = 32; A->vcv = CV_DB;
        B->tk = WT_O2; B->pcv = CV_DB; B->span = 6; B->off = -2; B->dcv = CV_DA; B->dlo = 0; B->dsp = 20; B->blip = 12; B->blipt = 50; B->vcv = CV_DA;
        C->tk = WT_O1; C->a = WG_B0; C->b = (uint8_t)WR(&z, WG_B2, WG_B6); C->op = WO_AND; C->pcv = CV_DB; C->span = 9; C->off = 3; C->dlo = -2; C->vcv = CV_DA;
        break;
    case WEB_KRELL:                               /* no clock at all: each envelope, as it dies away, starts the next */
        A->tk = WT_CHAIN; A->pcv = CV_L0; A->span = (int8_t)WR(&z, 7, 11); A->off = -1; A->jit = 2; A->dcv = CV_L1; A->dlo = -20; A->dsp = 34; A->blip = 5; A->blipt = 18;
        B->tk = WT_CHAIN; B->odds = 75; B->near_ = 1; B->dcv = CV_R1; B->dlo = -16; B->dsp = 28;
        C->tk = WT_CHAIN; C->a = WG_L2; C->pcv = CV_L2; C->span = 3; C->dlo = 9; C->dsp = 9; C->dcv = CV_R2; C->blip = 9; C->blipt = 60;
        break;
    case WEB_BURSTS:                              /* comparators on the LFOs throwing handfuls of notes, bouncing balls */
        W->l[0].hz = 0.3f + 0.3f * rng_f(&z); W->l[1].hz = 0.18f + 0.2f * rng_f(&z); W->l[2].hz = 0.05f + 0.05f * rng_f(&z);
        A->tk = WT_C0; A->pcv = CV_L1; A->span = 8; A->off = (int8_t)WR(&z, -1, 2); A->bn = (uint8_t)WR(&z, 6, 12); A->bgap = (uint8_t)WR(&z, 28, 48); A->bk = (uint8_t)WR(&z, 76, 86); A->dlo = 1; A->dsp = 4; A->dcv = CV_L2;
        B->tk = WT_C1; B->pcv = CV_L0; B->span = -10; B->off = 11; B->bn = (uint8_t)WR(&z, 5, 13); B->bgap = (uint8_t)WR(&z, 11, 24); B->bk = (uint8_t)(rng_chance(&z, 0.5f) ? 112 : 90); B->dlo = -10; B->dsp = 4; B->blip = 8; B->blipt = 12; B->fol = 1; A->fol = 0;
        C->tk = WT_CK; C->a = WG_L0; C->b = WG_L1; C->op = WO_NOT; C->odds = 45; C->pcv = CV_L1; C->span = 5; C->off = -1; C->dlo = 9; C->blip = 14; C->blipt = 35;
        break;
    case WEB_CHANCE:                              /* a coin tossed on each pulse, an LFO leaning on it; pitches from a loop that forgets */
        A->tk = WT_CK; A->a = WG_COIN; A->odds = 85; A->pcv = CV_MEM; A->span = (int8_t)WR(&z, 7, 10); A->off = -1; A->dcv = CV_M5; A->dlo = -14; A->dsp = 26; A->vcv = CV_M3;
        B->tk = WT_CK; B->b = WG_COIN; B->op = WO_NOT; B->odds = 85; B->pcv = (uint8_t)(rng_chance(&z, 0.5f) ? CV_L3 : CV_OSC); B->span = 9; B->off = -1; B->dcv = CV_R1; B->dlo = -10; B->dsp = 24; B->fol = 1;
        C->tk = WT_DOT; C->odds = 62; C->pcv = CV_M3; C->span = 4; C->off = -1; C->dcv = CV_R2; C->dlo = 4; C->dsp = 12; C->blip = (int8_t)(rng_chance(&z, 0.6f) ? 14 : -6); C->blipt = 30;
        W->ratch = 50;
        break;
    case WEB_LOOP:                                /* a register looping on the clock, round the kick: made to play with drums */
        A->tk = WT_CK; A->a = WG_P3; A->b = WG_B0; A->op = WO_XOR; A->c = WG_NK; A->pcv = CV_DB; A->span = 6; A->off = -1; A->dcv = CV_B2; A->dlo = -4; A->dsp = 8; A->vcv = CV_DA; A->fol = 0; C->fol = 1;
        B->tk = WT_CK; B->a = WG_P5; B->b = WG_P7; B->op = WO_XOR; B->pcv = CV_DA; B->span = 8; B->dcv = CV_L1; B->dlo = -8; B->dsp = 8;
        C->tk = WT_CK; C->a = WG_P3; C->b = WG_B1; C->op = WO_XOR; C->c = WG_NK; C->pcv = CV_DB; C->span = 5; C->off = -1; C->dcv = CV_B2; C->dlo = -4; C->dsp = 9;
        A->a = WG_P7; A->b = WG_L2; A->op = WO_OR; A->odds = 60; A->pcv = CV_DA; A->span = 8; A->off = 2; A->dlo = -12; A->dsp = 12;
        W->regdiv = 3;
        break;
    case WEB_SHORT:                               /* four oscillators always on, bending each other in loops, chopped by the register */
        W->ohz[0] = 1.1f; W->ohz[1] = 0.7f;
        A->gate = WG_B0; B->gate = WG_B3; C->gate = WG_B5; D->gate = WG_B6;
        A->pcv = CV_DA; A->off = -22; A->span = 64; B->pcv = CV_DB; B->off = -26; B->span = 66; C->pcv = CV_R2; C->off = -20; C->span = 34; D->pcv = CV_R3; D->off = -30; D->span = 76;
        A->slide = (uint8_t)(rng_chance(&z, 0.5f) ? 90 : 2); B->slide = (uint8_t)(rng_chance(&z, 0.5f) ? 90 : 2); D->slide = (uint8_t)(rng_chance(&z, 0.5f) ? 60 : 2); C->slide = 2;
        break;
    case WEB_MELT:                                /* a clock wound up from a crawl until its ticks are a note, and dropped */
        W->ohz[0] = 6;
        A->tk = WT_O1; A->odds = 90; A->pcv = CV_ST; A->off = -10; A->span = (int8_t)WR(&z, 34, 60); A->dlo = -10; A->esw = (int8_t)(rng_chance(&z, 0.5f) ? 30 : -20);
        B->tk = WT_O1; B->a = WG_P3; B->pcv = CV_MEM; B->off = -16; B->span = 54; B->dlo = -10; B->dsp = 8; B->dcv = CV_MEM; B->esw = (int8_t)WR(&z, 0, 26);
        C->tk = WT_O1; C->a = WG_P4; C->pcv = CV_R2; C->off = -4; C->span = 8; C->dlo = 3; C->dsp = 10; C->dcv = CV_R2; C->blip = 34; C->blipt = 30;
        D->tk = WT_O1; D->a = WG_P7; D->pcv = CV_M3; D->off = -20; D->span = 64; D->dlo = -10;
        break;
    case WEB_RIPPED:                              /* a hand in the patch bay: on random gates everything's swapped, mid-note */
        A->gate = WG_R0; B->gate = WG_R1; C->gate = WG_R2; D->gate = WG_R3;
        for (int s = 0; s < NSRC; s++) W->v[s].pcv = (uint8_t)(CV_R0 + s);
        A->off = -20; A->span = 52; B->off = -28; B->span = 60; C->off = -18; C->span = 22; D->off = -20; D->span = 48;
        break;
    default:                                      /* RIOT: the same violence on the drums' clock */
        A->tk = WT_CK; A->a = WG_P3; A->b = WG_P5; A->op = WO_OR; A->c = WG_NK; A->pcv = CV_R0; A->off = 0; A->span = 7; A->dcv = CV_CQ; A->dlo = -6; A->dsp = 18; A->blip = 14; A->blipt = 25;
        B->tk = WT_CK; B->a = WG_P5; B->b = WG_P7; B->op = WO_XOR; B->pcv = CV_R1; B->off = -8; B->span = 46; B->dcv = CV_MEM; B->dlo = -12; B->dsp = 20; B->esw = (int8_t)(rng_chance(&z, 0.5f) ? 30 : 0);
        C->tk = WT_CK; C->a = WG_P7; C->b = WG_B4; C->op = WO_OR; C->odds = 55; C->pcv = CV_R2; C->off = -8; C->span = 50; C->dcv = CV_R2; C->dlo = -17; C->dsp = 12; C->esw = (int8_t)(rng_chance(&z, 0.5f) ? -26 : 0);
        D->pcv = CV_MEM; D->off = -12; D->span = 36; W->regdiv = 2;
        break;
    }
    W->muts = 0;
}
/* EVOLVE: a cable pulled out and plugged in somewhere else, one at a time (the same ones every time from the same seed) */
static void web_mutate(Web *W, const Patch *p, uint32_t seed, uint32_t i)
{
    Rng z; rng_seed(&z, seed ^ (i + 1u) * 0x9E3779B1u); const int k = web_kind(p), s = rng_int(&z, 3); WVoice *v = &W->v[s];
    switch (rng_int(&z, 7)) {
    case 0: case 1: { int c = rng_int(&z, NCAB); wr_cable(&W->c[c], p, &z, c, k); break; }
    case 2: wr_mods(v, &z, s, k); break;
    case 3: if (v->tk == WT_CK && v->b && v->a) { static const uint8_t G2[6] = { WG_D2, WG_D3, WG_D4, WG_D5, WG_D7, WG_D8 }, G3[4] = { WG_P3, WG_P5, WG_P7, WG_B4 }; v->b = v->a >= WG_P3 && v->a <= WG_P7 ? G3[rng_int(&z, 4)] : G2[rng_int(&z, 6)]; if (v->b == v->a) v->b = WG_B2; } break;
    case 4: { int n = rng_int(&z, 4); W->l[n].hz = clampf(W->l[n].hz * fm_exp2f(rng_bi(&z)), 0.03f, 8.0f); W->l[n].xm = (uint8_t)((n + 1 + rng_int(&z, 3)) & 3); break; }
    case 5: if (k < WEB_SHORT) v->off = (int8_t)clampi(v->off + WR(&z, -2, 2), -5, 12); break;
    default: v->dlo = (int8_t)clampi(v->dlo + WR(&z, -6, 6), -20, 16); break;
    }
}

/* ---- running it */
static float wrnd(Web *W) { W->r = W->r * 1664525u + 1013904223u; return (float)(W->r >> 8) * (1.0f / 16777216.0f); }
static float wtri(float ph) { return ph < 0.5f ? 4.0f * ph - 1.0f : 3.0f - 4.0f * ph; }
static void wslew(float *v, float to, float k) { const float x = *v + (to - *v) * k; *v = fm_fabsf(x) < 1e-9f ? 0.0f : x; }
static float wdac(const Web *W, int i) { const unsigned r = W->reg; return (float)((r >> W->tap[i][0] & 1u) + 2u * (r >> W->tap[i][1] & 1u) + 4u * (r >> W->tap[i][2] & 1u)) * (1.0f / 7.0f); }
static void web_shift(Web *W, int bit) { W->reg = (W->reg << 1 | (unsigned)(bit & 1)) & 0xFFu; }

/* a voice struck: its pitch and length read off what's plugged in just now */
static SMALL void web_note(Engine *e, int s, uint32_t tk, int deg, float vel, float dec)
{
    Web *W = &e->W; const Patch *p = e->p; const WVoice *v = &W->v[s]; const int q = s == 2, raw = web_raw(p);
    if (seq_rests(e, q, tk)) return;
    const int sn = SCALES[p->scale % NUM_SCALES].n, pu = e->pu_eff;
    W->ldeg[s] = (int8_t)clampi(deg, -40, 60); W->lvel[s] = vel; W->ldec[s] = dec; W->last = (uint8_t)s; W->quiet = 0.0f;
    if (pu == PU_SCATTER || pu == PU_SCATST) deg = (int)(wrnd(W) * (float)(2 * sn)) - sn / 2;
    if (pu == PU_OCTDN) deg -= sn; else if (pu == PU_OCTUP) deg += sn;
    deg += p->q[0].root + e->clip_root + prog_off(p, tk);
    if (raw) deg = e->clip_root + (pu == PU_OCTDN ? -sn : pu == PU_OCTUP ? sn : 0);
    const float D = (float)p->dyn * 0.01f; vel = 0.66f + (vel - 0.66f) * (0.5f + D);
    W->jdec[s] = dec; W->r_[s] = wrnd(W); if (v->blip) W->bl[s] = 1.0f;
    Ev n; memset(&n, 0, sizeof n); n.tick = tk; n.src = (uint8_t)s; n.deg = (int8_t)clampi(deg, -40, 60); n.vel = (uint8_t)clampi((int)(vel * 127.0f), 8, 127);
    n.gate = (uint16_t)clampi((int)(24.0f * fm_exp2f(dec)), 6, 384); n.q = (uint8_t)q; n.flags = (uint8_t)((EF_Q1 << q) | (pu == PU_SLIDE ? SF_SLIDE : 0));
    n.qv = (int8_t)clampi((int)(W->cv[v->pcv] * 200.0f) - 100, -100, 100);
    n.sub = W->at_fr;                            /* (v3.0: into the block's queue, played as its own step comes: web_ahead) */
    if (e->nq < EVQ) e->q[e->nq++] = n;
    if (v->fol && !p->s[3].level && e->nq < EVQ) { n.src = 3; n.flags = 0; e->q[e->nq++] = n; }
    if (MUTED(e, s) || !e->lvl[s] || algo_is_mod(p->algo, s)) W->fake[s] = 0.12f + 0.2f * wrnd(W);   /* (KRELL's: one not heard still dies away, and starts the next) */
    if (e->midi_on && !raw) midi_note(e, 1 + q, root_note(p) + deg_note(&SCALES[p->scale % NUM_SCALES], 0, deg) + 12 * p->s[s].octave, (int)(vel * 127.0f), (int)((float)n.gate / (e->rate * (float)BLKN)) + 1);
}
static SMALL void web_fire(Engine *e, int s, uint32_t tk)
{
    Web *W = &e->W; const Patch *p = e->p; const WVoice *v = &W->v[s];
    const float len = (float)p->q[0].slide * 0.02f, rg = web_raw(p) ? 1.0f : W->range;
    float dec = 0.1f * ((float)v->dlo + (float)v->dsp * 0.5f + (float)v->dsp * (W->cv[v->dcv] - 0.5f) * len) - 1.6f * W->hot;
    int deg = v->off + (int)fm_floorf(rg * (float)v->span * W->cv[v->pcv] * 0.999f);
    if (v->near_) deg = W->ldeg[0] + (wrnd(W) < 0.5f ? 2 : wrnd(W) < 0.5f ? 4 : -1);
    if (v->jit) deg += (int)fm_floorf((float)(2 * v->jit + 1) * wrnd(W)) - v->jit;
    const float vel = (s == 2 ? 0.78f : 0.5f) + (s == 2 ? 0.2f : 0.45f) * W->cv[v->vcv];
    if (v->bn && (float)p->q[1].accent > 100.0f * wrnd(W) * 0.8f) {   /* a handful, each a little sooner (or later) and softer than the last */
        WBurst *b = &W->b[s]; b->left = (int8_t)(1 + (v->bn + (int)((float)v->bn * wrnd(W))) / 2); b->wait = 0.0f; b->gap = (float)v->bgap * 0.004f * (0.8f + 0.5f * wrnd(W)); b->k = (float)v->bk * 0.01f;
        b->deg = (int8_t)deg; b->st = (int8_t)(W->cv[CV_L2] > 0.5f ? 1 : -1); if (v->bgap < 26 && W->cv[CV_L0] < 0.5f) b->st = (int8_t)(b->st * 2); b->vel = fm_minf(1.0f, vel + 0.2f); b->dec = dec; return;
    }
    web_note(e, s, tk, deg, vel, dec);
}

/* every module at rest. 4X4: again at the start of each time round, from the same dice, so what it does it does again; each eight bars
 * the first two LFOs begin somewhere a little further on (`ph`), and FORGET has written over a voltage or two: the loop moves in
 * phrases (the very slow LFO turns on through all of it) */
static SMALL void web_rest(Web *W, const Patch *p, int again, uint32_t ph)
{
    W->r = p->pseed | 1u; W->reg = 0x9Du ^ (p->pseed & 0xFFu); if (!W->reg) W->reg = 0x9D; W->wild = 0.5f; W->wild2 = 0.5f; W->fx = 3.0f; W->to = 8.0f; W->hold = again ? 0.0f : 1.0f;
    for (int i = 0; i < 8; i++) W->mem[i] = wrnd(W);
    for (int i = 0; i < NCAB; i++) W->rq[i] = 0.5f * wrnd(W);
    for (int i = 0; i < 4; i++) { W->lph[i] = wrnd(W); W->r_[i] = wrnd(W); }
    if (ph) { W->lph[0] += 0.13f * (float)(ph & 63u); W->lph[0] -= fm_floorf(W->lph[0]); W->lph[1] += 0.21f * (float)(ph & 63u); W->lph[1] -= fm_floorf(W->lph[1]); }
    for (uint32_t i = 0; i < W->forgot; i++) { uint32_t h = (i + 1u) * 2654435761u ^ p->pseed; h ^= h >> 13; h *= 2246822519u; h ^= h >> 16; if (h & 8u) W->mem[h & 7u] = (float)(h >> 12 & 1023u) * (1.0f / 1024.0f); else W->r_[h & 3u] = (float)(h >> 12 & 1023u) * (1.0f / 1024.0f); }
    if (again) { W->ck = 0xFFFFFFFFu; W->at = 0; W->oph[0] = W->oph[1] = 0.2f; W->left = 0; W->late = 0; W->was &= ~31u; W->low = 0; W->wait[0] = web_kind(p) == WEB_KRELL ? 0.05f : 0.0f; for (int i = 0; i < 3; i++) W->b[i].left = 0; }
}

/* a control step: the modules, then what they're plugged into. tk: the tick, fr past it; dt the step in seconds */
static SMALL void web_step(Engine *e, uint32_t tk, float fr)
{
    Web *W = &e->W; const Patch *p = e->p; const int k = web_kind(p), raw = web_raw(p), hold = web_hold(p); const float dt = BLK_S;
    const int run = e->playing && (int32_t)(tk - W->start) >= 0, frz = e->pu_eff == PU_FREEZE;
    /* the clock: yours (CLOCK's), an LFO's or a black key's on it */
    uint32_t tps = step_tps(e, 0); if (tps < 6u) tps = 6u;
    if (e->pu_eff == PU_RATCHET) tps /= 4u;
    if (e->pu_eff == PU_STUTTER || e->pu_eff == PU_SCATST) { tps /= 2u; if (tps > 24u) tps = 24u; }
    if (tps < 6u) tps = 6u;
    const int scat = raw && (e->pu_eff == PU_SCATTER || e->pu_eff == PU_SCATST);   /* (no scale: SCATTER throws the voltages themselves) */
    const float fs = clampf(24.0f / (float)tps, 0.25f, 4.0f), k2 = 0.17f, k8 = 0.05f;   /* (slid ~4 ms, ~14 ms) */
    float *cv = W->cv; uint32_t tr = 0, g = 1u;
    const int kk = kick_on(p);
    if (run && kk && !frz) {                     /* (4X4: round again, every bar or two; now and then a little of it forgotten) */
        const uint32_t s4 = tk / ((uint32_t)W->bars * (uint32_t)(4 * TPB));
        if (s4 != W->sec4) {
            const uint32_t ph = tk / (uint32_t)(32 * TPB); const int first = W->sec4 == 0xFFFFFFFFu; W->sec4 = s4;
            if (!first && tk % (uint32_t)(32 * TPB) < (uint32_t)TPB) for (uint32_t i = 0; i < 3u; i++) if ((float)(kick_hash(p, ph, 91u + i) % 100u) < (float)p->q[1].slide + (float)p->chaos * 0.2f && W->forgot < 250) W->forgot++;
            web_rest(W, p, 1, ph);
        }
    }
    if (run) {
        W->quiet += dt;
        float lv[4]; for (int i = 0; i < 4; i++) lv[i] = W->l[i].sine ? sine_c(W->lph[i]) : wtri(W->lph[i]);
        for (int i = 0; i < 4; i++) {
            W->lph[i] += W->l[i].hz * (i < 3 ? fm_sqrtf(fs) : fs) * (1.0f + W->l[i].xd * lv[W->l[i].xm]) * dt; W->lph[i] -= fm_floorf(W->lph[i]);
            cv[CV_L0 + i] = 0.5f + 0.5f * lv[i];
        }
        W->sph += W->slow_hz * dt; W->sph -= fm_floorf(W->sph); cv[CV_SLOW] = 0.5f + 0.5f * sine_c(W->sph);
        const int c0 = lv[0] > (k == WEB_BURSTS ? 0.1f + 0.4f * lv[2] : 0.0f), c1 = lv[1] > lv[0], c2 = lv[2] > 0.0f;
        tr |= c0 && !(W->was & 1u) ? WB(WT_C0) : 0; tr |= c1 && !(W->was & 2u) ? WB(WT_C1) : 0; tr |= c2 && !(W->was & 4u) ? WB(WT_C2) : 0;
        W->was = (W->was & ~7u) | (uint32_t)(c0 | c1 << 1 | c2 << 2);
        g |= (c0 ? WB(WG_L0) : 0) | (lv[1] > 0 ? WB(WG_L1) : 0) | (c2 ? WB(WG_L2) : 0) | (c1 ? WB(WG_L10) : 0) | (cv[CV_SLOW] > 0.42f ? WB(WG_SLOW) : 0);
        /* the bar's: a fill in its fourth's second half (RIOT), the kick's own step */
        const uint32_t bar = tk / (uint32_t)(4 * TPB); const int fill = k == WEB_RIOT && (bar & 3u) == 3u && tk % (uint32_t)(4 * TPB) >= (uint32_t)(2 * TPB);
        int half = fill || (k == WEB_DIV && lv[1] > 0.72f && (float)p->activity > 25.0f) || (k == WEB_RIOT && lv[1] > 0.85f);
        if (k == WEB_RIOT && fill && W->r_[0] > 0.75f) half = 2;
        if (kk && half && !fill && tk % (uint32_t)(4 * TPB) < (uint32_t)(3 * TPB)) half = 0;   /* (4X4: doubled on a bar's last beat only) */
        const uint32_t t2 = tps >> half < 6u ? 6u : tps >> half; const uint32_t n = tk / t2; const float f = ((float)(tk % t2) + fr) / (float)t2;
        const float sw = (n & 1u) && !half && (t2 == 24u || t2 == 48u) ? clampf((float)p->swing * 0.01f + e->l_swing, 0.0f, 1.0f) * 0.33f : 0.0f;
        if ((n != W->n || t2 != W->t2) && f >= sw) {
            const int first = W->n == 0xFFFFFFFFu; W->n = n; W->t2 = (uint16_t)t2; if (!frz && (!first || kk)) W->ck++;
            tr |= WB(WT_CK); if (W->ck % 3u == 0) tr |= WB(WT_DOT);
            if (tk % (uint32_t)TPB >= 24u || half) W->nk = 1; else W->nk = 0;
        }
        {   const uint32_t h = (tk * 2u + (fr >= 0.5f)) / t2; if (h != W->h) { W->h = h; if (h & 1u) tr |= WB(WT_HALF); } }
        /* the two clocks of their own, pulling at each other's speed */
        cv[CV_DA] = wdac(W, 0); cv[CV_DB] = wdac(W, 1);
        if (W->ohz[0] > 0.0f) {
            const float o1 = wtri(W->oph[0]), o2 = wtri(W->oph[1]); float h1, h2;
            if (k == WEB_MELT) {                  /* (one, wound up and dropped: heading somewhere, then somewhere else) */
                if ((W->hold -= dt) < 0.0f) { const float r = wrnd(W); W->to = r < 0.3f ? 1.5f + 3.0f * wrnd(W) : r < 0.7f ? 7.0f + 14.0f * wrnd(W) : 45.0f + 150.0f * wrnd(W); W->hold = W->to > 30.0f ? 0.5f + 1.4f * wrnd(W) : 0.8f + 2.2f * wrnd(W); if (wrnd(W) < 0.35f) W->fx = W->to; if (kk) { const float bt = 60.0f / fm_maxf(e->bpm, 20.0f), at = ((float)(tk % (uint32_t)TPB) + fr) * (1.0f / (float)TPB); W->hold = bt * ((W->to > 30.0f ? 1.0f : 1.0f + (float)(int)(2.99f * wrnd(W))) - (at < 0.5f ? at : at - 1.0f)); } }   /* (4X4: from a beat to a beat) */
                W->fx *= fm_exp2f(clampf((W->to - W->fx) / (W->to + W->fx) * 2.8f, -4.0f, 4.0f) * dt * 3.0f); W->fx = clampf(W->fx, 0.5f, 220.0f); h1 = W->fx * fm_sqrtf(fs); h2 = 0.0f;
                W->hot = clamp01((h1 - 8.0f) * (1.0f / 60.0f));
            } else {
                const float pl = k == WEB_SHORT ? 2.7f : 1.5f, sp = k == WEB_SHORT ? -1.0f + 5.5f * W->wild2 : 0.9f * lv[0];
                h1 = W->ohz[0] * fm_exp2f(sp + pl * (cv[CV_DA] - 0.5f) + 1.4f * o2) * fs; h2 = W->ohz[1] * fm_exp2f(sp * 0.8f + pl * (cv[CV_DB] - 0.5f) + 1.1f * o1) * fs;
                if (k == WEB_SHORT && tr & WB(WT_C2)) { W->wild = wrnd(W); W->wild2 = wrnd(W); }
            }
            W->oph[0] += h1 * dt; W->oph[0] -= fm_floorf(W->oph[0]); W->oph[1] += h2 * dt; W->oph[1] -= fm_floorf(W->oph[1]);
            const int u1 = W->oph[0] >= 0.25f && W->oph[0] < 0.75f, u2 = W->oph[1] >= 0.25f && W->oph[1] < 0.75f;
            const int free_ = !kk || (k == WEB_MELT && W->to > 30.0f) || (k == WEB_MELT && W->fx > 10.0f && tr & WB(WT_HALF));   /* (4X4: they strike on the next sixteenth; MELT's quicker ones on a thirty-second, and wound up into a note, on their own) */
            if (u1 && !(W->was & 8u)) W->late |= WB(WT_O1);
            if (W->late & WB(WT_O1) && (free_ || tr & WB(WT_CK))) { W->late &= ~WB(WT_O1); tr |= WB(WT_O1); if (k == WEB_MELT && !frz) W->ck++; if (k != WEB_MELT && !frz) web_shift(W, (o2 > o1) ^ (int)(W->reg >> 7 & 1u) ^ (raw && e->S[1].last > 0.6f)); }
            if (u2 && !(W->was & 16u)) W->late |= WB(WT_O2);
            if (W->late & WB(WT_O2) && (free_ || tr & WB(WT_CK))) { W->late &= ~WB(WT_O2); tr |= WB(WT_O2); }
            W->was = (W->was & ~24u) | (uint32_t)(u1 << 3 | u2 << 4);
        }
        if (kk) { const uint32_t m = WB(WT_C0) | WB(WT_C1) | WB(WT_C2); W->late |= tr & m; tr &= ~m; if (tr & WB(WT_CK)) { tr |= W->late & m; W->late &= ~m; } }
        const uint32_t step = WB(W->ohz[0] > 0.0f ? WT_O1 : WT_CK); const float fg = (float)p->q[1].slide * 0.01f + (float)p->chaos * 0.002f;
        if (scat && tr & (WB(WT_CK) | WB(WT_O1))) { for (int s = 0; s < NSRC; s++) W->r_[s] = wrnd(W); W->mem[W->at] = wrnd(W); for (int i = 0; i < NCAB; i++) { const float r = wrnd(W); W->rq[i] = r * r; } }
        if (tr & step) {                          /* the loops: a value written over as FORGET says, a bit of the register flipped */
            if (W->ohz[0] <= 0.0f && W->ck % (uint32_t)(W->regdiv ? W->regdiv : 2) == 0 && !frz) web_shift(W, (int)(W->reg >> 7 & 1u) ^ (wrnd(W) < fg * fg));
            if (!frz) W->at = (uint8_t)((W->at + 1) % W->loop);
            if (wrnd(W) < fg * (0.3f + 1.2f * cv[CV_L1])) W->mem[W->at] = wrnd(W);
            W->coin = wrnd(W) < 0.5f + 0.38f * lv[0]; cv[CV_OSC] = clamp01(0.5f + 0.75f * e->S[2].last);
            for (int i = 0; i < NCAB; i++) if (wrnd(W) < (raw ? 0.45f : 0.3f)) { const float r = wrnd(W); W->rq[i] = raw ? r * r : r; }
            if (raw && k == WEB_SHORT) { if (W->reg & 16u) W->r_[2] = wrnd(W); if ((W->reg & 5u) == 5u) W->r_[3] = wrnd(W); }
            if (k == WEB_RIOT) { if (wrnd(W) < 0.4f) W->r_[1] = wrnd(W); if (wrnd(W) < 0.3f) W->r_[2] = wrnd(W); }
            if (k == WEB_RIPPED && --W->left <= 0) {   /* RIPPED: everything pulled and plugged in again */
                const float r = wrnd(W); W->left = (int8_t)(r < 0.35f ? 1 : r < 0.74f ? 2 : r < 0.92f ? 4 : 8); W->mode = (uint8_t)(wrnd(W) * 6.0f); W->gap = wrnd(W) < 0.17f;
                for (int i = 0; i < NCAB; i++) W->rq[i] = wrnd(W) < 0.45f ? wrnd(W) : 0.0f;
                for (int s = 0; s < NSRC; s++) { if (wrnd(W) < 0.6f) W->r_[s] = wrnd(W); W->lg[s] = wrnd(W) < 0.45f; }
                if (!(W->lg[0] | W->lg[1] | W->lg[2] | W->lg[3])) W->lg[(int)(wrnd(W) * 3.99f)] = 1;
                static const uint8_t TY[12] = { T_SYNC, T_BITS, T_LOGIC, T_FM, T_SINE, T_FOLD, T_DIGINOISE, T_METAL, T_CHAOS, T_VOICE, T_CZ, T_REESE };
                if (wrnd(W) < 0.7f) W->ty[(int)(wrnd(W) * 3.99f)] = (uint8_t)(1 + TY[(int)(wrnd(W) * 11.99f)]);
                e->S[(int)(wrnd(W) * 3.99f)].exc = 0.8f;
            }
        }
        const uint32_t c = W->ck; const int d2 = c & 1u, d3 = c / 3u & 1u, d4 = c >> 1 & 1u, d5 = c / 5u & 1u, d7 = c / 7u & 1u, d8 = c >> 3 & 1u;
        g |= (d2 ? WB(WG_D2) : 0) | (d3 ? WB(WG_D3) : 0) | (d4 ? WB(WG_D4) : 0) | (d5 ? WB(WG_D5) : 0) | (d7 ? WB(WG_D7) : 0) | (d8 ? WB(WG_D8) : 0);
        g |= (c % 3u == 0 ? WB(WG_P3) : 0) | (c % (W->hot > 0.6f ? 13u : 4u) == 0 ? WB(WG_P4) : 0) | (c % 5u == 0 ? WB(WG_P5) : 0) | (c % 7u == 0 ? WB(WG_P7) : 0);
        g |= (W->reg & 0x7Fu) << WG_B0 | (W->coin ? WB(WG_COIN) : 0) | (W->nk ? WB(WG_NK) : 0);
        cv[CV_ST] = k == WEB_MELT ? (float)(c * 5u & 15u) * (1.0f / 15.0f) : (float)(d3 * W->st_w[0] + d4 * W->st_w[1] + d5 * W->st_w[2] + d7 * W->st_w[3] + (lv[0] > 0 ? W->st_w[4] : 0)) * (1.0f / 13.0f);
        cv[CV_MEM] = W->mem[W->at]; cv[CV_M3] = W->mem[(W->at + 3) % W->loop]; cv[CV_M5] = W->mem[(W->at + 5) % W->loop]; cv[CV_B2] = (float)(W->reg >> 2 & 1u);
        for (int s = 0; s < NSRC; s++) cv[CV_R0 + s] = W->r_[s];
        /* the triggers */
        const float act = clamp01((float)p->activity * 0.01f + e->l_act[0]), busy = (0.42f + 1.16f * act) * (0.35f + 0.013f * (float)clampi(p->q[0].density + cl_dens, 0, 100));
        for (int s = 0; s < NSRC; s++) {
            const WVoice *v = &W->v[s]; const float en = e->V[e->grp[s]].env;
            int die = en < 0.06f; if (W->fake[s] > 0.0f) die = (W->fake[s] -= dt) <= 0.0f;
            if (die && !(W->was & 256u << s)) tr |= WB(WT_E0 + s);
            W->was = (W->was & ~(256u << s)) | (die ? 256u << s : 0);
            if (!v->tk || !(tr & WB(v->tk))) continue;
            const int a = v->a ? (int)(g >> v->a & 1u) : 1, b = v->b ? (int)(g >> v->b & 1u) : 1;
            int on = v->op == WO_XOR ? a ^ b : v->op == WO_NOT ? a && !b : v->op == WO_OR ? a | b : a & b;
            if (v->c) on &= (int)(g >> v->c & 1u);
            if (v->edge) { const int w = W->was >> (12 + s) & 1u; W->was = (W->was & ~(4096u << s)) | (on ? 4096u << s : 0); on = on && !w; }
            if (frz) on = s == W->last;
            if (!on) continue;
            float pr = busy; if (v->odds < 100) pr *= (float)v->odds * 0.01f;
            if (e->Q[0].poke && s == 0) { e->Q[0].poke = 0; pr = 1.0f; }
            if (pr < 1.0f && !frz) {              /* (what's left out: the same ones round a bar and a half for a gate that always comes) */
                if (v->odds >= 100 && v->tk == WT_CK) { uint32_t x = (c % (kk ? 32u : 24u) + 1u) * 2654435761u ^ (EPSEED(p) + (uint32_t)s * 977u); x ^= x >> 15; x *= 2246822519u; x ^= x >> 13; if ((float)(x & 1023u) * (1.0f / 1024.0f) >= pr) continue; }
                else if (wrnd(W) >= pr) continue;
            }
            if (kk && !frz && tk % (uint32_t)TPB < 12u) {   /* (4X4: the beat's the kick's: the low one waits for the off-beat, the others now and then stand back) */
                if (s == 2) { W->low = 1; continue; }
                if (kick_hash(p, tk % (uint32_t)(4 * TPB) / (uint32_t)TPB, 17u + (uint32_t)s) % 100u < 40u) continue;
            }
            if (frz) web_note(e, s, tk, W->ldeg[s], W->lvel[s], W->ldec[s]); else web_fire(e, s, tk);
        }
        if (W->low && tr & WB(WT_CK) && tk % (uint32_t)TPB >= (uint32_t)(TPB / 2)) { W->low = 0; web_fire(e, 2, tk); }
        if (W->ratch && tr & WB(WT_HALF) && lv[1] > 0.45f && wrnd(W) * 100.0f < (float)p->q[1].accent * busy) web_note(e, W->last & 1, tk, W->ldeg[W->last & 1] + 5, 0.4f, -2.0f);
        if (k == WEB_KRELL) {                     /* the chain: A's end starts B (or A again), B's end A, now and then C under them */
            if (tr & WB(WT_E0)) { if (wrnd(W) * 100.0f < (float)W->v[1].odds) W->wait[1] = 0.001f; else W->wait[0] = 0.02f; }
            if (tr & WB(WT_E1)) { W->wait[0] = 0.03f + (busy < 1.0f ? (1.0f - busy) * 1.5f * wrnd(W) : 0.0f) + (lv[1] > 0.55f ? 0.5f * wrnd(W) : 0.0f); if (g >> WG_L2 & 1u && e->V[e->grp[2]].env < 0.1f) W->wait[2] = 0.001f; }
            for (int s = 0; s < 3; s++) if (W->wait[s] > 0.0f && (W->wait[s] -= dt) <= 0.0f) { if (kk && !(tr & WB(WT_CK))) { W->wait[s] = 1e-6f; continue; } W->wait[s] = 0.0f; if (kk && s == 2 && tk % (uint32_t)TPB < 12u) W->low = 1; else web_fire(e, s, tk); }   /* (4X4: on the next sixteenth) */
        }
        for (int s = 0; s < 3; s++) {
            WBurst *b = &W->b[s]; if (b->left <= 0 || (kk ? !(tr & WB(WT_CK)) && !(tr & WB(WT_HALF) && W->v[s].bgap < 26) : (b->wait -= dt) > 0.0f)) continue;   /* (4X4: in sixteenths, or thirty-seconds) */
            web_note(e, s, tk, b->deg, b->vel, b->dec); b->deg = (int8_t)(b->deg + b->st); if (b->deg > 14 || b->deg < -5) b->st = (int8_t)-b->st;
            b->vel = fm_maxf(0.25f, b->vel * 0.93f); b->wait += b->gap; b->gap = clampf(b->gap * b->k, 0.018f, 0.4f); b->left--;
        }
        if ((!kk || tr & WB(WT_CK)) && !hold && W->quiet > (k == WEB_KRELL ? 1.2f : 2.2f) && e->V[e->grp[W->last]].env < 0.05f) { W->reg ^= 0x29u; int s = 0; while (s < 3 && (!audible(e, s) || (!W->v[s].tk && !hold))) s++; if (s < 3) web_fire(e, s, tk); W->quiet = 0.0f; }   /* (never stuck silent) */
        if (k == WEB_SHORT) { if (W->reg & (1u | 8u | 32u | 64u)) W->quiet = 0.0f; else if (W->quiet > 0.35f) { W->reg ^= 0x29u; W->wild = wrnd(W); W->wild2 = wrnd(W); W->quiet = 0.0f; } }
        /* EVOLVE: every two bars, now and then, a cable plugged in somewhere else (kept: SAVE keeps how far it got) */
        const uint32_t sec = tk / (uint32_t)(8 * TPB);
        if (sec != W->sec) { W->sec = sec; if (p->evolve && wrnd(W) < (float)p->evolve * 0.009f && p->q[0].muts < 999u) { e->p->q[0].muts = ++e->base->q[0].muts; e->mutated++; } }
    }
    /* what they're plugged into */
    for (int i = 0; i < NWV; i++) wslew(&W->cs[i], cv[i], k2);
    float swp = (float)p->q[0].accent * 0.02f; swp += (2.4f - swp) * e->pu_x[PX_LANES];   /* (no sequencers: the black key's SEQ MODS, its own sweep) */
    float E[NSRC]; for (int s = 0; s < NSRC; s++) E[s] = e->V[e->grp[s]].env;
    for (int s = 0; s < NSRC; s++) {
        const WVoice *v = &W->v[s]; const float ck = v->blipt ? 1.0f - dt / (0.001f * (float)v->blipt) : 0.0f;
        W->bl[s] *= fm_maxf(ck, 0.0f); if (W->bl[s] < 1e-4f) W->bl[s] = 0.0f;
        float semi = (float)v->blip * W->bl[s];
        if (raw) {
            float to = (float)v->off + (float)v->span * W->range * (scat ? W->r_[s] : cv[v->pcv]);
            if (k == WEB_RIPPED) { const float sw = wtri(W->lph[3]) * (W->mode == 1 || W->mode == 4 ? 26.0f : 0.0f); to += s == 1 ? -0.6f * sw : s == 2 ? 0.0f : sw; }
            if (!run) to = 0.0f;                 /* (the keys: in tune) */
            W->pg[s] += (to - W->pg[s]) * (v->slide > 2 ? 1.0f / (1.0f + (float)v->slide * 1.378f) : 0.5f);
            semi += W->pg[s];                    /* (and its envelope's own sweep: web_plug) */
        }
        W->jsemi[s] = semi;
        const float xl = e->pu_x[PX_LFOS], lq = xl > 0.0f ? 2.0f * cv[s == 1 ? CV_L2 : s == 2 ? CV_L1 : CV_L3] - 1.0f : 0.0f;   /* (the black key's LFOS: the web's own, all of
                                                  * their way into the filters and the SHAPEs) */
        wslew(&W->jlp[s], swp * 0.1f * ((float)v->llo + (float)v->lsp * W->cs[v->lcv]) + (raw ? 1.6f * W->hot : 0.0f) + xl * 1.8f * lq, k8 * 3.0f);
        wslew(&W->jshp[s], swp * 0.01f * (float)v->hsp * (W->cs[v->hcv] - (v->hsp > 0 ? 0.2f : 0.8f)) - xl * 0.5f * lq, k8 * 3.0f);
        W->jpan[s] = 0.01f * (float)v->nsp * (W->cs[v->ncv] - 0.5f);
        W->jes[s] = v->ta && g >> v->ta & g >> v->tb & 1u ? (raw ? 0.5f : 0.35f) : 0.0f;
        float lv = 1.0f;
        if (hold) {
            lv = run ? (kk && s == 2 && !W->nk ? 0.0f : v->gate >= WG_R0 ? (float)W->lg[s] : (float)(g >> v->gate & 1u)) : e->keys_down ? 1.0f : 0.0f;
            if (run && k == WEB_RIPPED) { const float chp = W->lph[3] * (float)(4 << (W->mode & 1)); if (W->gap || (W->mode >= 2 && s != 2 && chp - fm_floorf(chp) > 0.5f)) lv = 0.0f; }
            if (run && k == WEB_SHORT && W->wild > 0.85f && s != 2) { const float chp = (float)(tk % 96u) * (0.12f + 0.05f * (float)s); if (chp - fm_floorf(chp) > 0.5f) lv = 0.0f; }
        }
        W->jlvl[s] += (lv - W->jlvl[s]) * 0.45f; if (W->jlvl[s] < 1e-6f) W->jlvl[s] = 0.0f;   /* (~1.2 ms: never a click; shut is
                                                  * shut: v3.0, left to creep on it took all it's multiplied by into the denormals) */
    }
    const float storm = k == WEB_SHORT && W->wild2 > 0.8f ? 5.0f : k == WEB_RIPPED && W->mode == 0 ? 5.0f : 1.0f;   /* (now and then the loops let go) */
    for (int i = 0; i < NCAB; i++) {
        const WCable *w = &W->c[i]; const float x = w->cv == CV_CQ ? W->rq[i] : W->cs[w->cv];
        float a = 0.02f * ((float)w->lo + (float)w->sp * x);
        if (w->env) a *= 0.22f + 0.78f * E[w->env - 1];
        if (w->gate && run) a *= (float)(g >> w->gate & 1u);
        if (w->storm) a *= storm;
        W->jcab[i] += (a - W->jcab[i]) * k2; if (fm_fabsf(W->jcab[i]) < 1e-6f) W->jcab[i] = 0.0f;
    }
}
/* v3.0: a block's eight steps of the modules together, before the voices' (they were each step's, in among 30 KB of other code:
 * more than the instruction cache holds, so every step fetched it all from the flash again): what comes out kept a step at a time
 * (W->st), the notes put in the block's queue at their own steps. What they hear of the voices (an envelope's end, a wave sampled)
 * is the last block's, at most 5.8 ms ago */
static SMALL void web_ahead(Engine *e, int nsub)
{
    Web *W = &e->W;
    for (int sb = 0; sb < nsub; sb++) {
        const float tnow = e->frac + e->rate * (float)((sb + 1) * BLK), fr = tnow - fm_floorf(tnow);
        W->at_fr = fr > 0.002f ? fr - 0.002f : 0.0f;   /* (a hair early: its own step, whatever the rounding) */
        web_step(e, e->tick + (uint32_t)tnow, fr);
        WStep *t = &W->st[sb]; t->hot = W->hot;
        for (int s = 0; s < NSRC; s++) { t->semi[s] = W->jsemi[s]; t->lp[s] = W->jlp[s]; t->shp[s] = W->jshp[s]; t->pan[s] = W->jpan[s]; t->es[s] = W->jes[s]; t->lvl[s] = W->jlvl[s]; }
    }
}
/* a step's, plugged in: and the envelopes into the pitches, as they are now */
static SMALL void web_plug(Engine *e, int sb)
{
    Web *W = &e->W; const WStep *t = &W->st[sb]; const int raw = web_raw(e->p);
    for (int s = 0; s < NSRC; s++) {
        float semi = t->semi[s]; if (raw && W->v[s].esw) { const float en = e->V[e->grp[s]].env; semi += (float)W->v[s].esw * en * en * (1.0f - t->hot); }
        W->jsemi[s] = semi; W->jlp[s] = t->lp[s]; W->jshp[s] = t->shp[s]; W->jpan[s] = t->pan[s]; W->jes[s] = t->es[s]; W->jlvl[s] = t->lvl[s];
    }
}
/* each block: patched again if its settings changed (a clip, REC, EVOLVE) */
static void web_block(Engine *e)
{
    Web *W = &e->W; const Patch *p = e->p;
    if (!web_on(e)) { W->sig = 0; return; }
    uint32_t h = EPSEED(p) * 2654435761u ^ (uint32_t)p->q[0].gen << 3; for (int i = 0; i < NCAB; i++) { const Cable *c = pcab_c(p, i); h = (h ^ (uint32_t)c->from ^ (uint32_t)c->to << 8) * 16777619u; }
    h |= 1u;
    if (!W->sig) {                                /* (begun: every module from rest) */
        const uint32_t st = W->start; memset(W, 0, sizeof *W); W->start = st; W->n = 0xFFFFFFFFu; web_rest(W, p, 0, 0);
        W->bars = (uint8_t)(1u << (p->pseed >> 9 & 1u)); W->sec4 = 0xFFFFFFFFu;
        W->wait[0] = 0.05f; W->lg[0] = 1;
        if (web_hold(p)) for (int s = 0; s < NSRC; s++) { e->S[s].note = e->S[s].note_t = (float)root_note(p); e->S[s].glide_k = 1.0f; }
    }
    if (h != W->sig) { W->sig = h; const uint32_t was = W->start; web_make(W, p, EPSEED(p)); W->start = was; W->ty[0] = W->ty[1] = W->ty[2] = W->ty[3] = 0; }
    while (W->muts < p->q[0].muts) web_mutate(W, p, EPSEED(p), W->muts++);
    if (W->muts > p->q[0].muts) W->sig = 1u;     /* (gone back: patched again next block) */
    const int rg = p->q[0].range; W->range = rg == (RANGE_OCT | 1) ? 0.6f : rg == (RANGE_OCT | 4) ? 1.6f : 1.0f;
}
#endif
