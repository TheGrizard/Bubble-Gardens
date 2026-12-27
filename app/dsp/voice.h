/* SPDX-License-Identifier: MPL-2.0 */
/* Bubble Gardens: the voices, a control step at a time (v2.3). Everything here runs in short loops of a control step
 * (32 samples), one job each: the FM-1's instruction cache is 32 KB for both cores, and the one big loop a sample at a
 * time this was (35 KB of code gone round 44,100 times a second) fell out of it over and over: 140 % on the device where
 * the simulator said a third of that (27 December 2026). A cable reads its source's last sample, so an oscillator worked
 * out a whole step ahead of the ones it feeds sounds exactly the same; only the ones in a loop with each other go a
 * sample at a time, together. Included by engine.c only */
#ifndef BG_VOICE_H
#define BG_VOICE_H
#define NOINL __attribute__((noinline))
#define ALWAYS inline __attribute__((always_inline))
typedef struct { const float *fm, *pm, *sh, *ex, *en, *env; const uint8_t *sy; int n; } OscIn;
static float bx[NSRC][BLK + 2] PLAT_POOL;        /* each oscillator's step: [0], [1] the two samples before it */
static float b_fm[NSRC][BLK] PLAT_POOL, b_pm[NSRC][BLK] PLAT_POOL, b_sh[NSRC][BLK] PLAT_POOL, b_ex[NSRC][BLK] PLAT_POOL, b_en[NSRC][BLK] PLAT_POOL, b_am[NSRC][BLK] PLAT_POOL;
static uint8_t b_sy[NSRC][BLK] PLAT_POOL;
static float b_env[NSRC][BLK] PLAT_POOL, b_evl[NSRC][BLK] PLAT_POOL;   /* each voice's envelope; and times its velocity */
static float b_sum[2][BLK] PLAT_POOL, b_mo[BLK] PLAT_POOL, b_cut[2][BLK] PLAT_POOL, b_fz[BLK] PLAT_POOL, b_zero[BLK] PLAT_POOL;

/* an oscillator's step, three ways: 0 alone (no cable into it, no ENTROPY), 1 with ENTROPY, 2 with everything */
static ALWAYS void osc_run(const int ty, const int how, Src *restrict S, const SrcP *restrict sp, const OscIn *restrict in, float *restrict out)
{
    const int n = in->n; const float *restrict env = in->env;
    const float incd = S->inc_d, shpd = S->shp_d, entd = S->ent_d;
    float inc = S->inc, shp = S->shp, ent = S->ent;
    if (how == 2) {
        const float *restrict fm = in->fm, *restrict pm = in->pm, *restrict sh = in->sh, *restrict ex = in->ex, *restrict en = in->en; const uint8_t *restrict sy = in->sy;
        for (int j = 0; j < n; j++) {
            if (sy[j]) { S->ph = 0; S->ph2 = 0; if (ty == T_PING) S->exc = 0.5f; else if (ty == T_BUBBLE) S->sw = 1.0f; }
            const float ev = clamp01(ent + en[j]);
            out[j] = osc_tick(ty, S, sp, inc, fm[j], pm[j] * 0.5f + (ev > 0.001f ? ent_warp(S, inc, ev) : 0.0f), clamp01(shp + sh[j]), env[j], ex[j]);
            inc += incd; shp += shpd; ent += entd;
        }
    } else if (how == 1) {
        for (int j = 0; j < n; j++) {
            const float ev = clamp01(ent);
            out[j] = osc_tick(ty, S, sp, inc, 0.0f, ev > 0.001f ? ent_warp(S, inc, ev) : 0.0f, clamp01(shp), env[j], 0.0f);
            inc += incd; shp += shpd; ent += entd;
        }
    } else {
        for (int j = 0; j < n; j++) {
            out[j] = osc_tick(ty, S, sp, inc, 0.0f, 0.0f, clamp01(shp), env[j], 0.0f);
            inc += incd; shp += shpd;
        }
        ent += entd * (float)n;
    }
    S->inc = inc; S->shp = shp; S->ent = ent;
}
typedef void (*OscFn)(Src *restrict, const SrcP *restrict, const OscIn *restrict, float *restrict);
#define EVERY_TYPE(X) \
    X(T_ANALOG) X(T_SINE) X(T_FOLD) X(T_FM) X(T_SYNC) X(T_NOISE) X(T_STRING) X(T_PING) X(T_SUB) X(T_BUBBLE) X(T_VOICE) \
    X(T_BITS) X(T_KEYS) X(T_REESE) X(T_BOWED) X(T_CZ) X(T_WAVE) X(T_SCANNED) X(T_MODAL) X(T_CHAOS) X(T_GRAINS) X(T_LOGIC) \
    X(T_TERRAIN) X(T_CRACKLE) X(T_RAIN) X(T_HISS) X(T_WIND) X(T_GLASS) X(T_RUMBLE) X(T_DIGINOISE) X(T_METAL) X(T_BREATH) \
    X(T_808) X(T_BONGO) X(T_SPECTRAL) X(T_FREEZE)
#define OB_(T) \
    static NOINL void op_##T(Src *restrict S, const SrcP *restrict sp, const OscIn *restrict in, float *restrict out) { osc_run(T, 0, S, sp, in, out); } \
    static NOINL void oe_##T(Src *restrict S, const SrcP *restrict sp, const OscIn *restrict in, float *restrict out) { osc_run(T, 1, S, sp, in, out); } \
    static NOINL void om_##T(Src *restrict S, const SrcP *restrict sp, const OscIn *restrict in, float *restrict out) { osc_run(T, 2, S, sp, in, out); }
EVERY_TYPE(OB_)
#define OT_(T) [T] = { op_##T, oe_##T, om_##T },
static const OscFn OSC_FN[NUM_TYPES][3] = { EVERY_TYPE(OT_) };

/* what comes after an oscillator: ENTROPY's bend and disorder, a RING or FOLLOW cable, a SYNC cable's reset eased (the
 * jump taken up over a few samples, not a raw edge), a tangled loop kept in bounds (past 1, softly to at most 1.5) */
static ALWAYS float osc_after(Src *restrict S, float x, float ev, float am, int sy, float last)
{
    if (ev > 0.3f || S->ent_w > 0.0001f) x = ent_after(S, x, ev);
    x *= am;
    if (sy) S->syd = last - x;
    if (S->syd != 0.0f) { x += S->syd; S->syd *= 0.55f; if (fm_fabsf(S->syd) < 1e-5f) S->syd = 0.0f; }
    float ax = fm_fabsf(x);
    if (ax > 1.0f) { float o = ax - 1.0f; o = 1.0f + 0.5f * o / (0.5f + o); x = x < 0 ? -o : o; }
    return x;
}
static NOINL void after_all(Src *restrict S, float *restrict x, const float *restrict en, const float *restrict am, const uint8_t *restrict sy, float ent0)
{
    const float entd = S->ent_d; float last = x[-1];
    for (int j = 0; j < BLK; j++) { last = x[j] = osc_after(S, x[j], clamp01(ent0 + en[j]), am ? am[j] : 1.0f, sy ? sy[j] : 0, last); ent0 += entd; }
}
static NOINL void after_bound(float *restrict x)
{
    for (int j = 0; j < BLK; j++) {
        float v = x[j], ax = fm_fabsf(v);
        if (ax > 1.0f) { float o = ax - 1.0f; o = 1.0f + 0.5f * o / (0.5f + o); x[j] = v < 0 ? -o : o; }
    }
}

/* a cable's step: from x[0] on, its source's last sample at each (x[-1] the one before) */
typedef struct { int8_t from, to, kind; uint8_t idx; float a, d; } CabS;
#define CK_CUT 100
static NOINL void cab_add(float *restrict to, const float *restrict x, float a, float d) { for (int j = 0; j < BLK; j++) { to[j] += a * x[j]; a += d; } }
static NOINL void cab_ring(float *restrict to, const float *restrict x, float a, float d) { for (int j = 0; j < BLK; j++) { float aa = a > 1.0f ? 1.0f : a; to[j] *= 1.0f + aa * (x[j] - 1.0f); a += d; } }
static NOINL void cab_sync(uint8_t *restrict to, const float *restrict x, float a, float d) { for (int j = 0; j < BLK; j++) { if (x[j] > 0.0f && x[j - 1] <= 0.0f && a > 0.05f) to[j] = 1; a += d; } }
static NOINL void cab_excite(float *restrict to, const float *restrict x, float a, float d) { for (int j = 0; j < BLK; j++) { to[j] += clampf(a * x[j], -1.5f, 1.5f); a += d; } }
static NOINL float cab_follow(float *restrict to, const float *restrict x, float a, float d, float f)
{
    for (int j = 0; j < BLK; j++) {              /* (the source's loudness followed: quick up, ~60 ms down) */
        float v = fm_fabsf(x[j]), aa = a > 1.0f ? 1.0f : a;
        f += (v - f) * (v > f ? 0.02f : 0.0004f);
        to[j] *= 1.0f - aa + aa * clamp01(f * 2.5f); a += d;
    }
    return f;
}
static NOINL float cab_loud(const float *restrict x, const float *restrict evl, float f)
{
    for (int j = 0; j < BLK; j++) { float v = fm_fabsf(x[j]) * evl[j]; f += (v - f) * (v > f ? 0.02f : 0.0004f); }   /* (as it's
                                                  * heard: through its voice's envelope) */
    return f;
}
/* one cable for a whole step */
static void cab_step(Engine *e, const CabS *c)
{
    const float *x = &bx[c->from][1]; const int t = c->to;
    switch (c->kind) {
    case K_FM: cab_add(b_fm[t], x, c->a, c->d); break;
    case K_PM: cab_add(b_pm[t], x, c->a, c->d); break;
    case K_SHAPE: cab_add(b_sh[t], x, c->a * 0.5f, c->d * 0.5f); break;
    case CK_ENT: cab_add(b_en[t], x, c->a * 0.5f, c->d * 0.5f); break;
    case K_RING: cab_ring(b_am[t], x, c->a, c->d); break;
    case K_SYNC: cab_sync(b_sy[t], x, c->a, c->d); break;
    case CK_EXCITE: cab_excite(b_ex[t], x, c->a, c->d); break;
    case CK_FOLLOW: e->cfol[c->idx] = cab_follow(b_am[t], x, c->a, c->d, e->cfol[c->idx]); break;
    case CK_CTL: e->cfol[c->idx] = cab_loud(x, b_evl[e->grp[c->from]], e->cfol[c->idx]); break;
    default: cab_add(b_cut[t], x, c->a * 1.5f, c->d * 1.5f); break;   /* (a cutoff, at audio rate) */
    }
}
/* one cable for one sample (in a loop) */
static ALWAYS void cab_one(Engine *e, CabS *c, int j)
{
    const float *px = &bx[c->from][1 + j]; const float x = px[0], a = c->a; const int t = c->to;
    c->a = a + c->d;
    switch (c->kind) {
    case K_FM: b_fm[t][j] += a * x; break;
    case K_PM: b_pm[t][j] += a * x; break;
    case K_SHAPE: b_sh[t][j] += a * 0.5f * x; break;
    case CK_ENT: b_en[t][j] += a * 0.5f * x; break;
    case K_RING: { float aa = a > 1.0f ? 1.0f : a; b_am[t][j] *= 1.0f + aa * (x - 1.0f); break; }
    case K_SYNC: if (x > 0.0f && px[-1] <= 0.0f && a > 0.05f) b_sy[t][j] = 1; break;
    case CK_EXCITE: b_ex[t][j] += clampf(a * x, -1.5f, 1.5f); break;
    default: {                                   /* CK_FOLLOW */
        float v = fm_fabsf(x), f = e->cfol[c->idx], aa = a > 1.0f ? 1.0f : a;
        f += (v - f) * (v > f ? 0.02f : 0.0004f); e->cfol[c->idx] = f;
        b_am[t][j] *= 1.0f - aa + aa * clamp01(f * 2.5f); break;
    }
    }
}

/* the cables and oscillators worked out in this order: each after every one that feeds it, the ones in a loop together */
enum { H_FM = 1, H_PM = 2, H_SH = 4, H_EX = 8, H_EN = 16, H_AM = 32, H_SY = 64 };
typedef struct { CabS c[NCAB + NSRC * NSRC]; int nc; uint8_t feed[NSRC], has[NSRC], g[NSRC]; int ng; } Order;   /* (feed: who's into
                                                  * each; has: the inputs it uses; g: the groups, a bit an oscillator) */
static NOINL void order_set(Order *O)
{
    for (int s = 0; s < NSRC; s++) O->feed[s] = O->has[s] = 0;
    for (int i = 0; i < O->nc; i++) {
        const CabS *C = &O->c[i]; if (C->kind == CK_CTL || C->kind == CK_CUT) continue;
        O->feed[C->to] |= (uint8_t)(1u << C->from);
        O->has[C->to] |= C->kind == K_FM ? H_FM : C->kind == K_PM ? H_PM : C->kind == K_SHAPE ? H_SH : C->kind == CK_EXCITE ? H_EX : C->kind == CK_ENT ? H_EN : C->kind == K_SYNC ? H_SY : H_AM;
    }
    uint8_t R[NSRC]; for (int s = 0; s < NSRC; s++) R[s] = O->feed[s];   /* (everything upstream of each) */
    for (int k = 0; k < NSRC; k++) for (int s = 0; s < NSRC; s++) if (R[s] >> k & 1u) R[s] |= R[k];
    unsigned left = 15; O->ng = 0;
    while (left) for (int s = 0; s < NSRC; s++) {
        if (!(left >> s & 1u)) continue;
        unsigned g = 1u << s;
        for (int t = 0; t < NSRC; t++) if (t != s && (R[s] >> t & 1u) && (R[t] >> s & 1u)) g |= 1u << t;
        if (R[s] & left & ~g) continue;          /* (one it needs still to come) */
        O->g[O->ng++] = (uint8_t)g; left &= ~g;
    }
}
static NOINL void inputs_clear(const Order *O)
{
    for (int s = 0; s < NSRC; s++) {
        const int h = O->has[s];
        if (h & H_FM) memset(b_fm[s], 0, sizeof b_fm[s]);
        if (h & H_PM) memset(b_pm[s], 0, sizeof b_pm[s]);
        if (h & H_SH) memset(b_sh[s], 0, sizeof b_sh[s]);
        if (h & H_EX) memset(b_ex[s], 0, sizeof b_ex[s]);
        if (h & H_EN) memset(b_en[s], 0, sizeof b_en[s]);
        if (h & H_SY) memset(b_sy[s], 0, sizeof b_sy[s]);
        if (h & H_AM) for (int j = 0; j < BLK; j++) b_am[s][j] = 1.0f;
    }
    memset(b_cut, 0, sizeof b_cut);
}
#define TYPE_OK(t) ((t) < NUM_TYPES ? (t) : T_BITS)
static NOINL void osc_alone(Src *S, const SrcP *sp, const OscIn *in, int s, int h)   /* (the whole step at once) */
{
    float *x = &bx[s][2]; const float e0 = S->ent, em = fm_maxf(e0, e0 + S->ent_d * (float)BLK);
    OSC_FN[TYPE_OK(sp->type)][h & (H_FM | H_PM | H_SH | H_EX | H_EN | H_SY) ? 2 : em > 0.001f ? 1 : 0](S, sp, in, x);
    if ((h & (H_EN | H_AM | H_SY)) || em > 0.3f || S->ent_w > 0.0001f || S->syd != 0.0f) after_all(S, x, in->en, h & H_AM ? b_am[s] : 0, h & H_SY ? b_sy[s] : 0, e0);
    else after_bound(x);
}
static NOINL void osc_loop(Engine *e, const Order *O, unsigned G, const int *m, int nm, OscIn *in)   /* (together, a sample at a time) */
{
    CabS lc[NCAB + NSRC * NSRC]; int nl = 0; OscFn fn[NSRC]; float ent[NSRC];
    for (int i = 0; i < O->nc; i++) { const CabS *c = &O->c[i]; if (c->kind != CK_CUT && c->kind != CK_CTL && (G >> c->to & 1u) && (G >> c->from & 1u)) lc[nl++] = *c; }
    for (int k = 0; k < nm; k++) { fn[k] = OSC_FN[TYPE_OK(e->p->s[m[k]].type)][2]; in[k].n = 1; ent[k] = e->S[m[k]].ent; }
    for (int j = 0; j < BLK; j++) {
        for (int i = 0; i < nl; i++) cab_one(e, &lc[i], j);
        for (int k = 0; k < nm; k++) {
            const int s = m[k], h = O->has[s]; Src *S = &e->S[s]; float *x = &bx[s][2 + j]; OscIn *q = &in[k];
            fn[k](S, &e->p->s[s], q, x);
            *x = osc_after(S, *x, clamp01(ent[k] + q->en[0]), h & H_AM ? b_am[s][j] : 1.0f, q->sy[0], x[-1]);
            ent[k] += S->ent_d; q->env++;
            if (h & H_FM) q->fm++;
            if (h & H_PM) q->pm++;
            if (h & H_SH) q->sh++;
            if (h & H_EX) q->ex++;
            if (h & H_EN) q->en++;
            if (h & H_SY) q->sy++;
        }
    }
}
/* the types with nothing ringing or fading inside them, so resting one while it's silent changes nothing of its next note */
#define TB(t) (1ull << (t))
static const unsigned long long RESTS = TB(T_ANALOG) | TB(T_SINE) | TB(T_FOLD) | TB(T_FM) | TB(T_SYNC) | TB(T_SUB) | TB(T_BITS) | TB(T_REESE) | TB(T_CZ) | TB(T_WAVE) | TB(T_GRAINS) | TB(T_LOGIC)
    | TB(T_TERRAIN) | TB(T_HISS) | TB(T_RUMBLE) | TB(T_DIGINOISE) | TB(T_METAL) | TB(T_BREATH) | TB(T_NOISE);
/* the four oscillators for a step, running all the time (their cables live whatever the envelope) */
static void oscs_step(Engine *e, Order *O, int nglide, const int *live)
{
    inputs_clear(O);
    unsigned used = 0;                           /* (the ones something's patched from) */
    for (int i = 0; i < O->nc; i++) used |= 1u << O->c[i].from;
    for (int s = 0; s < NSRC; s++) { bx[s][0] = e->S[s].last2; bx[s][1] = e->S[s].last; }
    for (int g = 0; g < O->ng; g++) {
        const unsigned G = O->g[g]; int m[NSRC], nm = 0; OscIn in[NSRC];
        if (!(G & (G - 1u)) && !(G & used)) {    /* (silent, its voice at rest or muted, and nothing patched from it: only its
                                                  * phase and its glides moved on) */
            int s = 0; while (!(G >> s & 1u)) s++;
            Src *S = &e->S[s];
            if ((RESTS >> TYPE_OK(e->p->s[s].type) & 1u) && (!live[e->grp[s]] || fm_fabsf(S->gl) + fm_fabsf(S->gr) + (fm_fabsf(S->gl_d) + fm_fabsf(S->gr_d)) * (float)BLK < 2e-6f)) {
                S->ph += S->inc * (float)BLK; S->ph -= fm_floorf(S->ph);
                S->inc += S->inc_d * (float)BLK; S->shp += S->shp_d * (float)BLK; S->ent += S->ent_d * (float)BLK; S->syd = 0.0f;
                memset(bx[s], 0, sizeof bx[s]);
                continue;
            }
        }
        for (int i = 0; i < O->nc; i++) { const CabS *c = &O->c[i]; if (c->kind != CK_CUT && c->kind != CK_CTL && (G >> c->to & 1u) && !(G >> c->from & 1u)) cab_step(e, c); }
        for (int s = 0; s < NSRC; s++) if (G >> s & 1u) {
            const int h = O->has[s]; OscIn *q = &in[nm]; m[nm++] = s;
            q->fm = h & H_FM ? b_fm[s] : b_zero; q->pm = h & H_PM ? b_pm[s] : b_zero; q->sh = h & H_SH ? b_sh[s] : b_zero; q->ex = h & H_EX ? b_ex[s] : b_zero;
            q->en = h & H_EN ? b_en[s] : b_zero; q->sy = h & H_SY ? b_sy[s] : (const uint8_t *)b_zero; q->env = b_env[e->grp[s]]; q->n = BLK;
        }
        if (nm == 1 && !(O->feed[m[0]] >> m[0] & 1u)) osc_alone(&e->S[m[0]], &e->p->s[m[0]], &in[0], m[0], O->has[m[0]]);
        else osc_loop(e, O, G, m, nm, in);
    }
    for (int i = 0; i < O->nc; i++) { CabS *c = &O->c[i]; if (c->kind == CK_CUT || c->kind == CK_CTL) cab_step(e, c); if (i < nglide) c->a += c->d * (float)BLK; }
    for (int s = 0; s < NSRC; s++) {
        Src *S = &e->S[s]; const float *x = &bx[s][2]; const float g2 = S->gl + S->gr; float mx = 0.0f;
        S->last2 = x[BLK - 2]; S->last = x[BLK - 1];
        for (int j = 0; j < BLK; j += 4) { float a = fm_fabsf(x[j]); if (a > mx) mx = a; }   /* (the screen's) */
        if (mx * g2 > S->meter) S->meter = mx * g2;
    }
}

/* a voice's envelopes over a step (its FILTER ENV's at each eighth sample, for the filter); 1: something's sounding */
static NOINL int voice_env(const Engine *e, Voice *V, int vca, float *restrict env, float *restrict evl, float *restrict fe8)
{
    float en = V->env, vel = V->vel, vt = V->vel_t, fe = V->fenv, top; int st = V->stage, fs = V->fstage;
    const float ak = e->att_k, dk = e->dec_k, fak = e->fatt_k, fdk = V->acc ? e->fdec_k * e->fdec_k : e->fdec_k;   /* (accented: twice as quick) */
    for (int j = 0; j < BLK;) {                  /* (each stage in a loop of its own until it ends) */
        if (st == 0) {
            if (vca != V_DRONE) { en = 0.0f; for (; j < BLK; j++) env[j] = 0.0f; break; }
            st = 2; if (vel < 0.01f) vt = 0.85f; /* (a drone: always open, playing or stopped; faded in over ~50 ms the first time) */
        } else if (st == 1) { for (; j < BLK; ) { en += ak * (1.15f - en); env[j] = en; if (en >= 1.0f) { env[j++] = en = 1.0f; st = 2; break; } j++; } }
        else if (vca == V_DRONE || (st == 2 && vca != V_ENV)) { const float to = vca == V_DRONE ? 1.0f : 0.85f; st = 2; for (; j < BLK; j++) { en += (to - en) * 0.0005f; env[j] = en; } }
        else { for (; j < BLK; ) { en *= dk; if (en < 1e-5f) { env[j++] = en = 0.0f; st = 0; break; } env[j++] = en; } }
    }
    for (int j = 0; j < BLK; j++) {
        vel += (vt - vel) * 0.004f;              /* (~5 ms: a new note's level glided to, never stepped) */
        evl[j] = env[j] * vel;
    }
    top = fm_maxf(fm_maxf(env[0], env[BLK - 1]), fm_maxf(env[BLK / 2], env[BLK / 4]));
    if (fs == 0) for (int q = 0; q < BLK / 8; q++) fe8[q] = fe;
    else for (int j = 0; j < BLK; j++) {         /* FILTER ENV: the low-pass's own, each note's (a tied LEGATO note's aside) */
        if (fs == 1) { fe += fak * (1.15f - fe); if (fe >= 1.0f) { fe = 1.0f; fs = 2; } }
        else if (fs == 2) { fe *= fdk; if (fe < 1e-5f) { fe = 0; fs = 0; } }
        if ((j & 7) == 0) fe8[j >> 3] = fe;
    }
    V->env = en; V->vel = vel; V->vel_t = vt; V->fenv = fe; V->stage = st; V->fstage = fs;
    return top > 0.0f;
}

/* the LOW PASS on one channel for a step: a four-pole ladder (24 dB an octave, a Moog's), solved without delay
 * (Zavalishin's), its feedback the RESO, softly saturated as it comes in; the FILTER ENV sweeping it in octaves (SQUELCH
 * up to ~5), as an analogue's does, so it opens with a snap and closes like a voice. gt: G and 1 / (1 + k G^4) at each
 * eighth sample, glided between */
static NOINL void ladder(float *restrict st, float *restrict b, const float *restrict gt, float lk, float lcomp)
{
    float s0 = st[0], s1 = st[1], s2 = st[2], s3 = st[3];
    for (int q = 0; q < BLK / 8; q++, b += 8, gt += 2) {
        float G = gt[0], iv = gt[1]; const float Gd = (gt[2] - G) * 0.125f, ivd = (gt[3] - iv) * 0.125f;
        for (int j = 0; j < 8; j++) {
            G += Gd; iv += ivd;
            const float in = b[j], G2 = G * G;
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
/* the HIGH PASS on one channel, faded in and out by w (gliding by wd) */
static NOINL void highpass(float *restrict lp_, float *restrict bp_, float *restrict b, const float *restrict cut, float ho0, float hod, float w, float wd)
{
    float lp = *lp_, bp = *bp_;
    for (int j = 0; j < BLK; j++) {
        float ho = clampf(ho0 * (1.0f + cut[j]), 0.0005f, 0.85f), x = b[j];
        lp += ho * bp; float h = x - lp - 1.2f * bp; bp += ho * h;
        b[j] = x + (h - x) * w; ho0 += hod; w += wd;
    }
    *lp_ = lp; *bp_ = bp;
}
/* one voice's filter, on its channels: the low-pass faded out as LOW PASS opens fully, the high-pass in as HIGH PASS
 * comes in, over ~7 ms (an LFO or DRIFT crossing that line never switches them in with a jump) */
static NOINL void voice_filter(Engine *e, Voice *V, float *bl, float *br, const float *fe8, float ow0, float ow1, float hw0, float hw1)
{
    float gt[2 * (BLK / 8 + 1)]; const float so = V->sq * clampf(1.0f + e->l_sq, 0.0f, 3.0f);
    gt[0] = V->lG; gt[1] = V->linv;
    for (int q = 0; q < BLK / 8; q++) {          /* (the cutoff's exponential, its tan and the two divisions worked out every
                                                  * 8 samples only: the device's divisions are dear) */
        float fo = (V->lpf + V->lpf_d * (float)(q * 8)) * clampf(1.0f + b_cut[0][q * 8], 0.08f, 12.0f) * fm_exp2f(so * fe8[q] + LAD_OCT);
        float x = fm_minf(0.5f * fo, 1.2f), x2 = x * x, g = x * (15.0f - x2) / (15.0f - 6.0f * x2);   /* (tan, Pade) */
        float Gt = g / (1.0f + g), G2t = Gt * Gt;
        gt[2 * q + 2] = Gt; gt[2 * q + 3] = 1.0f / (1.0f + e->lk * G2t * G2t);
    }
    V->lG = gt[2 * (BLK / 8)]; V->linv = gt[2 * (BLK / 8) + 1];
    for (int c = 0; c < (br ? 2 : 1); c++) {
        float *b = c ? br : bl;
        if (ow0 > 0.0f || ow1 > 0.0f) {
            float d[BLK], w = ow0; const float wd = (ow1 - ow0) * (1.0f / (float)BLK);
            for (int j = 0; j < BLK; j++) d[j] = b[j];
            ladder(V->lad[c], b, gt, e->lk, e->lcomp);
            for (int j = 0; j < BLK; j++) { w += wd; b[j] += (d[j] - b[j]) * w; }
        } else ladder(V->lad[c], b, gt, e->lk, e->lcomp);
        if (hw0 > 0.0f || hw1 > 0.0f) highpass(&V->hlp[c], &V->hbp[c], b, b_cut[1], V->hpf, V->hpf_d, hw0, (hw1 - hw0) * (1.0f / (float)BLK));
        else V->hlp[c] = V->hbp[c] = 0.0f;
    }
}
static inline float ow_step(float w, int on)     /* (the fades of the two filters over a step: 0.3 % nearer a sample) */
{
    w += ((on ? 1.0f : 0.0f) - w) * 0.09168f;    /* (1 - 0.997^32) */
    return !on && w < 1e-5f ? 0.0f : w;
}

/* out through the envelope, panned (EACH: l, r by gl, gr), or already in stereo; mo: its mono, for the sends */
static NOINL void mix_pan(float *restrict l, float *restrict r, float *restrict mo, const float *restrict b, const float *restrict evl, float gl, float gld, float gr, float grd)
{
    for (int j = 0; j < BLK; j++) { float y = b[j] * evl[j], a = y * gl, c = y * gr; l[j] += a; r[j] += c; mo[j] = (a + c) * 0.5f; gl += gld; gr += grd; }
}
static NOINL void mix_two(float *restrict l, float *restrict r, float *restrict mo, const float *restrict bl, const float *restrict br, const float *restrict evl)
{
    for (int j = 0; j < BLK; j++) { float a = bl[j] * evl[j], b = br[j] * evl[j]; l[j] += a; r[j] += b; mo[j] = (a + b) * 0.5f; }
}
static NOINL void fz_hear(float *restrict to, const float *restrict x, const float *restrict evl, float g, float d) { for (int j = 0; j < BLK; j++) { to[j] += x[j] * evl[j] * g; g += d; } }
static NOINL void own_life(Src *restrict S, float *restrict to, const float *restrict x, int hold, float k)   /* (VOICES ONE) */
{
    float o = S->own; int at = S->own_att;
    for (int j = 0; j < BLK; j++) {
        if (at) { o += (1.02f - o) * 0.03f; if (o >= 1.0f) { o = 1.0f; at = 0; } } else if (!hold) o *= k;
        to[j] = x[j] * o;
    }
    S->own = o; S->own_att = at;
}
#endif
