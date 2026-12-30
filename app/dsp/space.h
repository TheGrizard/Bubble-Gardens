/* SPDX-License-Identifier: MPL-2.0 */
/* Bubble Gardens: SPACE (v2.2, the owner's): a REVERB of five kinds and an ECHO of three, each oscillator sending to them
 * as much as its own SENDS (and its notes' velocities, and the wiring) say. Everything here runs at half the rate on the
 * effects' core, its lines 16-bit in the pool: 64 KB the reverb's, 64 KB the echo's. The hall is After Images' feedback
 * delay network (after The Outside Inside's). Included by engine.c only */
#ifndef BG_SPACE_H
#define BG_SPACE_H
#include "dsp.h"
#ifndef SP_FN
#define SP_FN __attribute__((noinline))
#endif
#define ALW inline __attribute__((always_inline))

#define RV_RET 1.8f                      /* (the returns, measured: every send at 50, the wet about 6 dB under the dry) */
#define EC_RET 1.5f
#define SP_HR (SR * 0.5f)
#define SP_N 32768                       /* 1.49 s at half the rate */
#define SPR_AP 24                        /* the springs' allpasses */
enum { C_G, C_DA = 8, C_HPK, C_WIN, C_SG, C_SDA = C_SG + 2, C_IN, C_FB, C_TK, C_EHK, C_EIN, NCOEF };   /* what space_prep works out (the REVERB's before C_FB) */
typedef struct {
    float c[NCOEF], cd[NCOEF]; int ready;   /* (as they are now, and a step's change) */
    /* the reverb */
    int type, clearing;                  /* its kind now; clearing: samples of its line still to wipe after a change */
    float fade;                          /* (faded out, wiped, faded in: a change of kind never clicks) */
    int len[8], at[8], pos[8]; float damp[8];
    float ap[4][192]; int appos[4];
    float hp, tone_a, dec, mph, tail;    /* the send's low cut; TONE, DECAY as they are now; the hall's slow sway; how much rings */
    int hw;                              /* REVERSE's and GRAINS' line: where it writes */
    float rph;                           /* REVERSE's heads */
    struct { float ph, d, step, len, pan; } g[5]; uint32_t rnd;   /* GRAINS */
    float sx[2][SPR_AP][2], sy[2][SPR_AP][2]; int spos[2]; float slp[2], shp[2];   /* SPRING */
    /* the echo */
    int etype; float efade;
    int epos; float ta, tb, xf, tg, tv;      /* CLEAN, PING PONG: the time now, the one before, the crossfade; TAPE's, gliding */
    float wow, flut, ww[2], elp, elp2, ehp, efb, etail;
    /* both: half the rate in, back up out */
    float o0[2];
} Space;

static int16_t sp_rv[SP_N] PLAT_POOL;
static int16_t sp_ec[SP_N] PLAT_POOL;

static inline int16_t sp16(float x) { x *= 16384.0f; if (x > 32767.0f) x = 32767.0f; if (x < -32767.0f) x = -32767.0f; return (int16_t)x; }
static inline float spf(int16_t v) { return (float)v * (1.0f / 16384.0f); }
static inline float sp_sat(float x) { float a = fm_fabsf(x); if (a <= 0.8f) return x; a = 0.8f + (a - 0.8f) / (1.0f + (a - 0.8f) * 1.2f); return x < 0 ? -a : a; }

static const int SP_B[8] = { 1031, 1327, 1523, 1801, 2063, 2357, 2731, 3119 };   /* (15952 at size 1: 47 to 141 ms) */
/* the network's eight lines for a kind: how long, one after another from the line's start */
static ALW void sp_lines(Space *s, float size)
{
    int at = 0;
    for (int k = 0; k < 8; k++) { s->len[k] = (int)((float)SP_B[k] * size) | 1; s->at[k] = at; at += s->len[k]; s->pos[k] = 0; s->damp[k] = 0; }
    s->hw = 0;
}
static SP_FN void sp_wipe(void *p, int n)   /* (n 16-bit words, whole pairs; never turned into a call to memset, which isn't in RAM) */
{
    uint32_t *q = p; n /= 2;
    while (n-- > 0) { *q++ = 0; __asm__ volatile("" ::: "memory"); }
}
#define SP_HIST 6400                     /* REVERSE's and GRAINS' line, after a small network's */
#define SP_HN (SP_N - SP_HIST)

static ALW float sp_size(int type) { return type == RV_ROOM ? 0.23f : type == RV_AMBIENT ? 1.0f : 0.38f; }

static void space_init(Space *s)
{
    memset(s, 0, sizeof *s);
    memset(sp_rv, 0, sizeof sp_rv); memset(sp_ec, 0, sizeof sp_ec);
    s->rnd = 0x51A7E5u; s->fade = s->efade = 1.0f; s->ta = s->tb = s->tg = 6000.0f; s->xf = 1.0f; s->tone_a = 0.6f; s->dec = 0.4f;
    for (int g = 0; g < 5; g++) { s->g[g].ph = (float)g * 0.2f; s->g[g].len = 3000.0f; s->g[g].step = 1.0f; s->g[g].d = 4000.0f; s->g[g].pan = 0.5f; }
    sp_lines(s, sp_size(0));
}

/* the network, a control step of it (HB samples): in (mono, spread by four allpasses), out a side each; g each line's gain,
 * da the damping. Each allpass and each line a short pass of its own: every line is longer than a step */
#define HB (BLK / 2)
static SP_FN void sp_net(Space *restrict s, const float *restrict in, const float *restrict g, float da, float sway, float *restrict l, float *restrict r)
{
    static const uint8_t AL[4] = { 71, 53, 189, 139 };
    float x[HB], h[8][HB];
    for (int j = 0; j < HB; j++) x[j] = in[j] + 1e-12f;   /* (its allpasses never dying into the denormals) */
    for (int a = 0; a < 4; a++) {
        float *restrict ap = s->ap[a]; int p = s->appos[a]; const int L = AL[a];
        for (int j = 0; j < HB; j++) { float d = ap[p], y = d - 0.6f * x[j]; ap[p] = x[j] + 0.6f * y; x[j] = y; if (++p >= L) p = 0; }
        s->appos[a] = p;
    }
    for (int k = 0; k < 8; k++) {
        const int16_t *restrict b = sp_rv + s->at[k]; const int L = s->len[k]; int p = s->pos[k]; float z = s->damp[k]; const float gk = g[k]; float *restrict o = h[k];
        if (sway > 0.0f && (k & 1)) {            /* (every other line read swaying: a big space never rings like a pipe) */
            float m0 = 9.0f + sway * sine_c(s->mph * (float)(k + 1) + 0.13f * (float)k), m1 = 9.0f + sway * sine_c((s->mph + 0.11f * (float)HB / SP_HR) * (float)(k + 1) + 0.13f * (float)k);
            const float md = (m1 - m0) * (1.0f / (float)HB);
            for (int j = 0; j < HB; j++) {
                int i = (int)m0; float f = m0 - (float)i; i += p; if (i >= L) i -= L;
                int n = i + 1 >= L ? 0 : i + 1; float v = spf(b[i]);
                v += (spf(b[n]) - v) * f; z += da * (v + 1e-15f - z); o[j] = z * gk; m0 += md; if (++p >= L) p = 0;
            }
        } else for (int j = 0; j < HB; j++) { z += da * (spf(b[p]) + 1e-15f - z); o[j] = z * gk; if (++p >= L) p = 0; }
        s->damp[k] = z;
    }
    for (int j = 0; j < HB; j++) {
        float a = h[0][j], b = h[1][j], c = h[2][j], d = h[3][j], e = h[4][j], f = h[5][j], q = h[6][j], t = h[7][j], u;
        l[j] = a - c + e - q; r[j] = b - d + f - t;
        u = a - b; a += b; b = u; u = c - d; c += d; d = u; u = e - f; e += f; f = u; u = q - t; q += t; t = u;
        u = a - c; a += c; c = u; u = b - d; b += d; d = u; u = e - q; e += q; q = u; u = f - t; f += t; t = u;
        h[0][j] = a + e; h[4][j] = a - e; h[1][j] = b + f; h[5][j] = b - f; h[2][j] = c + q; h[6][j] = c - q; h[3][j] = d + t; h[7][j] = d - t;
    }
    for (int k = 0; k < 8; k++) {
        int16_t *restrict b = sp_rv + s->at[k]; const int L = s->len[k]; int p = s->pos[k]; const float ig = (k & 2) ? -0.5f : 0.5f; const float *restrict o = h[k];
        for (int j = 0; j < HB; j++) { b[p] = sp16(sp_sat(o[j] * 0.35355339f + ig * x[j])); if (++p >= L) p = 0; }
        s->pos[k] = p;
    }
}

/* SPRING: two, a tank's: each a line (37, 47 ms) whose signal passes a chain of allpasses smearing the highs later than the
 * lows (the drip), round and round, dulled each time; each allpass a pass of its own */
static const int16_t SP_SL[2] = { 823, 1049 };
static SP_FN void sp_spring(Space *restrict s, const float *restrict x, const float *restrict sg, float sda, float *restrict l, float *restrict r)
{
    for (int c = 0; c < 2; c++) {
        int16_t *restrict buf = sp_rv + c * 2048; const int L = SP_SL[c], p0 = s->spos[c]; int p = p0; float z = s->slp[c], *restrict v = c ? r : l;
        const float ck = c ? 0.52f : 0.64f, gk = sg[c];   /* (no two springs alike) */
        for (int j = 0; j < HB; j++) { z += sda * (spf(buf[p]) + 1e-15f - z); v[j] = x[j] * 0.8f + z * gk; if (++p >= L) p = 0; }
        s->slp[c] = z;
        for (int k = 0; k < SPR_AP; k++) {       /* (each y = a x + x[-2] - a y[-2]) */
            float x0 = s->sx[c][k][0], x1 = s->sx[c][k][1], y0 = s->sy[c][k][0], y1 = s->sy[c][k][1];
            for (int j = 0; j < HB; j += 2) {
                float a = v[j], b = v[j + 1], q = ck * (a - y1) + x1, w = ck * (b - y0) + x0;
                x1 = a; x0 = b; y1 = q; y0 = w; v[j] = q; v[j + 1] = w;
            }
            s->sx[c][k][0] = x0; s->sx[c][k][1] = x1; s->sy[c][k][0] = y0; s->sy[c][k][1] = y1;
        }
        p = p0;
        for (int j = 0; j < HB; j++) { buf[p] = sp16(sp_sat(v[j])); if (++p >= L) p = 0; }
        s->spos[c] = p;
    }
    for (int j = 0; j < HB; j++) { float a = l[j], b = r[j]; l[j] = 0.8f * (a + 0.12f * b); r[j] = 0.8f * (b + 0.12f * a); }
}

static inline float sp_hist(int hw, float d)   /* (REVERSE's and GRAINS' line, d samples ago) */
{
    float p = (float)hw - d; while (p < 0.0f) p += (float)SP_HN;
    int i = (int)p; float f = p - (float)i; if (i >= SP_HN) i -= SP_HN;
    int j = i + 1 >= SP_HN ? 0 : i + 1;
    const int16_t *b = sp_rv + SP_HIST;
    return spf(b[i]) + (spf(b[j]) - spf(b[i])) * f;
}

static inline float sp_etap(int w, float d)
{
    float p = (float)w - d; while (p < 0.0f) p += (float)SP_N;
    int i = (int)p & (SP_N - 1), j = (i + 1) & (SP_N - 1); float f = p - (float)(int)p;
    return spf(sp_ec[i]) + (spf(sp_ec[j]) - spf(sp_ec[i])) * f;
}

/* REVERSE: the last moment read backwards, two heads crossing, swelling up to each note's place; then a small space round it */
static SP_FN void sp_reverse(Space *restrict s, const float *restrict x, float win, const float *restrict g, float da, float *restrict l, float *restrict r)
{
    float in[HB], h1[HB], h2[HB]; int hw = s->hw; float ph = s->rph; const float iw = 1.0f / win;
    for (int j = 0; j < HB; j++) {
        sp_rv[SP_HIST + hw] = sp16(sp_sat(x[j])); hw = hw + 1 >= SP_HN ? 0 : hw + 1;
        ph += iw; if (ph >= 1.0f) ph -= 1.0f;
        float p2 = ph + 0.5f; if (p2 >= 1.0f) p2 -= 1.0f;
        const float w = 0.5f * sine_c(ph + 0.25f);   /* (the second's the other way up) */
        h1[j] = sp_hist(hw, 2.0f * win * ph + 2.0f) * (0.5f - w); h2[j] = sp_hist(hw, 2.0f * win * p2 + 2.0f) * (0.5f + w);
        in[j] = (h1[j] + h2[j]) * 0.7f;
    }
    s->hw = hw; s->rph = ph;
    sp_net(s, in, g, da, 0.0f, l, r);
    for (int j = 0; j < HB; j++) { l[j] = 1.1f * h1[j] + 0.6f * h2[j] + l[j] * 0.5f; r[j] = 0.6f * h1[j] + 1.1f * h2[j] + r[j] * 0.5f; }
}
/* GRAINS: a cloud: five grains of the last second, some backwards, some an octave up or down, blurred into a long space */
static SP_FN void sp_grains(Space *restrict s, const float *restrict x, const float *restrict g, float da, float *restrict l, float *restrict r)
{
    float in[HB], cl[HB], cr[HB]; const int hw0 = s->hw; int hw = hw0;
    for (int j = 0; j < HB; j++) { sp_rv[SP_HIST + hw] = sp16(sp_sat(x[j])); hw = hw + 1 >= SP_HN ? 0 : hw + 1; cl[j] = cr[j] = 0.0f; }
    s->hw = hw;
    for (int k = 0; k < 5; k++) {
        float ph = s->g[k].ph, d = s->g[k].d, st = s->g[k].step, pan = s->g[k].pan, il = 1.0f / s->g[k].len; int w = hw0;
        for (int j = 0; j < HB; j++) {
            w = w + 1 >= SP_HN ? 0 : w + 1;
            ph += il;
            if (ph >= 1.0f) {
                uint32_t q = s->rnd; q ^= q << 13; q ^= q >> 17; q ^= q << 5; s->rnd = q;
                float u1 = (float)(q & 1023u) / 1023.0f, u2 = (float)(q >> 10 & 1023u) / 1023.0f; int ch = (int)(q >> 20 & 7u);
                ph -= 1.0f; s->g[k].len = SP_HR * (0.07f + 0.20f * u1); il = 1.0f / s->g[k].len;
                float rate = ch == 0 ? 0.5f : ch <= 2 ? 2.0f : ch <= 4 ? -1.0f : 1.0f;
                st = 1.0f - rate;                /* (how fast it falls behind) */
                d = (rate > 1.0f ? s->g[k].len : 0.0f) + SP_HR * (0.02f + 0.45f * u2) + 4.0f;
                pan = (float)(q >> 23 & 255u) / 255.0f;
            }
            d += st;
            float v = sp_hist(w, d) * (0.5f - 0.5f * sine_c(ph + 0.25f));
            cl[j] += v * (1.0f - pan); cr[j] += v * pan;
        }
        s->g[k].ph = ph; s->g[k].d = d; s->g[k].step = st; s->g[k].pan = pan;
    }
    for (int j = 0; j < HB; j++) in[j] = (cl[j] + cr[j]) * 0.55f;
    sp_net(s, in, g, da, 6.0f, l, r);
    for (int j = 0; j < HB; j++) { l[j] = cl[j] * 0.6f + l[j] * 0.5f; r[j] = cr[j] * 0.6f + r[j] * 0.5f; }
}
/* the ECHO, a step of each kind: y in, a and b out a side each; what goes back in worked out with them */
typedef struct { float t, fb, tk, ehk, wa, wad, wb, wbd, ef, efd; } EchoK;
static ALW void sp_echo(const int et, Space *restrict s, const float *restrict y, const EchoK *restrict K, float *restrict oa, float *restrict ob)
{
    int w = s->epos; float hp = s->ehp, z = s->elp, z2 = s->elp2, tg = s->tg, tv = s->tv, xf = s->xf, wa = K->wa, wb = K->wb, ef = K->ef;
    const float fb = K->fb, ta = s->ta, tb = s->tb, tk = K->tk, ehk = K->ehk, t = K->t;
    for (int j = 0; j < HB; j++) {
        float a, b, f; ef += K->efd;
        if (et == EC_TAPE) {                     /* one worn head: the time glided to (a turn of TIME bends the repeats), wow and
                                                  * flutter, each repeat darker, thinner and a little more squashed */
            tv += (clampf((t - tg) * 0.0006f, -0.5f, 0.5f) - tv) * 0.004f; tg += tv;   /* (a heavy reel: it speeds up and slows
                                                  * down, never jumps) */
            wa += K->wad; wb += K->wbd;
            a = sp_etap(w, tg + 30.0f + wa); b = sp_etap(w, tg + 30.0f + wb); f = 0.5f * (a + b) * fb;
        } else {
            const float xw = xf; if (xw < 1.0f) { xf += 1.0f / (0.03f * SP_HR); if (xf > 1.0f) xf = 1.0f; }
            a = sp_etap(w, ta); if (xw < 1.0f) { float o = sp_etap(w, tb); a = o + (a - o) * xw; }
            if (et == EC_PING) {                 /* left, right, left: the second a line's length on, only it fed back */
                b = sp_etap(w, 2.0f * ta); if (xw < 1.0f) { float o = sp_etap(w, 2.0f * tb); b = o + (b - o) * xw; }
                b *= fm_maxf(fb, 0.5f); f = b * fb;
                float m = a; a = a + 0.12f * b; b = b + 0.12f * m;
            } else { b = a; f = a * fb; }
        }
        float v = (y[j] + f) * ef;               /* (what's written too: the kinds feed back differently) */
        hp += ehk * (v + 1e-15f - hp); v -= hp;
        z += tk * (v - z); v = z;
        if (et == EC_TAPE) { z2 += tk * (v - z2); v = v + (z2 - v) * 0.5f; v = soft_clip(v * 1.4f) * (1.0f / 1.1f); }
        sp_ec[w] = sp16(sp_sat(v)); w = (w + 1) & (SP_N - 1);
        oa[j] = a; ob[j] = b;
    }
    s->epos = w; s->ehp = hp; s->elp = z; s->elp2 = z2; s->tg = tg; s->tv = tv; s->xf = xf;
}
static SP_FN void sp_echo_clean(Space *restrict s, const float *restrict y, const EchoK *restrict K, float *restrict a, float *restrict b) { sp_echo(EC_CLEAN, s, y, K, a, b); }
static SP_FN void sp_echo_ping(Space *restrict s, const float *restrict y, const EchoK *restrict K, float *restrict a, float *restrict b) { sp_echo(EC_PING, s, y, K, a, b); }
static SP_FN void sp_echo_tape(Space *restrict s, const float *restrict y, const EchoK *restrict K, float *restrict a, float *restrict b) { sp_echo(EC_TAPE, s, y, K, a, b); }

/* a control step: the two sends in (mono), the returns added to l, r. dec, tone 0..1; beats_s the echo's time in seconds,
 * rep its REPEATS 0..1 */
/* the REVERB's and the ECHO's sums, once a block on the first core while the second's idle (v2.5: exponentials, a lot of code
 * for its RAM), glided to over the block's nsub steps */
/* trl, ect: the TRAILS (0..1): how far each is held to a long tail, whatever its DECAY or FEEDBACK. A longer tail builds up louder, so
 * what goes in is turned down to match: only the ring's length changes, never how wet the notes after it are (held: a bit for each key
 * still down, half as much: it fills up, a throw's) */
static void space_prep(Space *s, float dec, float tone, int etype, float rep, float trl, float ect, int held, float time_s, int nsub)
{
    s->dec += (dec - s->dec) * 0.337f; s->tone_a += (tone - s->tone_a) * 0.337f; s->efb += (rep - s->efb) * 0.337f;   /* (~18 ms) */
    const int ty = s->type; const float d = s->dec, ik = 1.0f / (float)nsub; float c[NCOEF];
    static const float TRL[5] = { 3.0f, 3.5f, 7.0f, 3.5f, 5.0f };   /* (ROOM, SPRING, AMBIENT, REVERSE, GRAINS: seconds) */
    const float rt0 = ty == RV_ROOM ? 0.18f * fm_exp2f(d * 3.6f) : ty == RV_AMBIENT ? 2.0f * fm_exp2f(d * 3.7f) : ty == RV_REVERSE ? 0.5f + 1.2f * d : 1.0f * fm_exp2f(d * 3.5f);
    const float rs0 = ty == RV_SPRING ? 0.7f * fm_exp2f(d * 2.8f) : rt0, rt = rs0 + fm_maxf(0.0f, TRL[ty % 5] - rs0) * trl;
    c[C_IN] = trl > 0.0f && rt > rs0 ? fm_sqrtf(rs0 / rt) : 1.0f; if (held & 1) c[C_IN] = fm_sqrtf(c[C_IN]);
    for (int k = 0; k < 8; k++) c[C_G + k] = fm_exp2f(-9.9658f * (s->clearing ? (float)SP_B[k] * sp_size(ty) : (float)s->len[k]) / (rt * SP_HR));
    c[C_DA] = 1.0f - fm_expf(-TWO_PI_F * (900.0f * fm_exp2f(s->tone_a * 3.5f)) / SP_HR);
    c[C_HPK] = 1.0f - fm_expf(-TWO_PI_F * (ty == RV_SPRING ? 260.0f : 170.0f) / SP_HR);
    c[C_WIN] = SP_HR * (0.16f + 0.40f * d);      /* (REVERSE's window: DECAY 0.16 to 0.56 s) */
    for (int k = 0; k < 2; k++) c[C_SG + k] = -fm_exp2f(-9.9658f * (float)(SP_SL[k] + 40) / ((ty == RV_SPRING ? rt : 1.0f) * SP_HR));
    c[C_SDA] = 1.0f - fm_expf(-TWO_PI_F * (1500.0f * fm_exp2f(s->tone_a * 1.7f)) / SP_HR);
    {   const float f0 = s->efb * 0.95f, ft = clampf(fm_exp2f(-9.9658f * time_s * (etype == EC_PING ? 2.0f : 1.0f) * (1.0f / 5.0f)), 0.6f, 0.85f), f = f0 + fm_maxf(0.0f, ft - f0) * ect;   /* (~5 s, too) */
        c[C_FB] = f; c[C_EIN] = ect > 0.0f && f > f0 ? fm_sqrtf((1.0f - f * f) / (1.0f - f0 * f0)) : 1.0f; if (held & 2) c[C_EIN] = fm_sqrtf(c[C_EIN]); }
    c[C_TK] = 1.0f - fm_expf(-TWO_PI_F * (etype == EC_TAPE ? 2600.0f : 8000.0f) / SP_HR);
    c[C_EHK] = 1.0f - fm_expf(-TWO_PI_F * (etype == EC_TAPE ? 160.0f : 90.0f) / SP_HR);
    /* (while a kind's line is being wiped, or before anything's rung: there at once, nothing heard) */
    const int rnow = s->clearing || !s->ready, enow = s->efade <= 0.0f || !s->ready;
    for (int k = 0; k < NCOEF; k++) { if (k < C_FB ? rnow : enow) s->c[k] = c[k]; s->cd[k] = (c[k] - s->c[k]) * ik; }
    s->ready = 1;
}

static SP_FN void space_run(Space *s, const float *rs, const float *es, float *l, float *r, int type, int etype, float time_s, float wet, float wet1)
{
    float in = 0.0f; for (int j = 0; j < BLK; j++) in += fm_fabsf(rs[j]);
    float ein = 0.0f; for (int j = 0; j < BLK; j++) ein += fm_fabsf(es[j]);
    float rf = s->fade, ef = s->efade;       /* (the fades glided across the step, never stepped) */
    /* a change of kind: faded out (~12 ms), its line wiped a bit at a time, faded in */
    if (type != s->type && !s->clearing) { if (s->fade <= 0.0f || s->tail < 1e-5f) { rf = s->fade = 0.0f; s->type = type; s->clearing = SP_N; } else s->fade = fm_maxf(0.0f, s->fade - 0.06f); }
    int rv_on = 1;
    if (s->clearing) {
        int n = s->clearing < 2048 ? s->clearing : 2048;
        sp_wipe(sp_rv + SP_N - s->clearing, n);
        s->clearing -= n; rv_on = 0;
        if (!s->clearing) {
            sp_wipe(s->ap, (int)sizeof s->ap / 2); sp_wipe(s->sx, (int)sizeof s->sx / 2); sp_wipe(s->sy, (int)sizeof s->sy / 2);
            s->slp[0] = s->slp[1] = s->shp[0] = s->shp[1] = 0.0f; s->spos[0] = s->spos[1] = 0;
            sp_lines(s, sp_size(s->type)); s->tail = 0.0f;
        }
    } else if (type == s->type && s->fade < 1.0f) s->fade = fm_minf(1.0f, s->fade + 0.06f);
    if (rv_on && in < 1e-5f && s->tail < 1e-5f) rv_on = 0;   /* (nothing sent, nothing ringing: a dry patch costs nothing) */
    if (etype != s->etype) { if (s->efade <= 0.0f || s->etail < 1e-5f) { ef = s->efade = 0.0f; s->etype = etype; s->xf = 1.0f; s->ta = s->tb = s->tg = time_s * SP_HR; s->tv = 0.0f; } else s->efade = fm_maxf(0.0f, s->efade - 0.06f); }
    else if (s->efade < 1.0f) s->efade = fm_minf(1.0f, s->efade + 0.06f);
    int ec_on = ein > 1e-5f || s->etail > 1e-5f;
    for (int k = 0; k < NCOEF; k++) s->c[k] += s->cd[k];
    const float rfd = (s->fade - rf) * (2.0f / BLK), efd = (s->efade - ef) * (2.0f / BLK);
    const int ty = s->type;
    const float *g = &s->c[C_G], da = s->c[C_DA], hpk = s->c[C_HPK], win = s->c[C_WIN], *sg = &s->c[C_SG], sda = s->c[C_SDA], fb = s->c[C_FB], tk = s->c[C_TK], ehk = s->c[C_EHK];
    if (s->mph >= 16.0f) s->mph -= 16.0f;

    /* the echo's */
    float t = clampf(time_s * SP_HR, 40.0f, etype == EC_PING ? (float)SP_N * 0.49f : (float)SP_N - 200.0f);
    if (etype != EC_TAPE && s->xf >= 1.0f && fm_fabsf(t - s->ta) > 0.004f * s->ta + 1.0f) { s->tb = s->ta; s->ta = (float)(int)t; s->xf = 0.0f; }   /* (a new time crossfaded to: the pitch never moves) */
    s->wow += 0.43f * (float)BLK / SR; if (s->wow >= 1.0f) s->wow -= 1.0f;
    s->flut += 5.1f * (float)BLK / SR; if (s->flut >= 1.0f) s->flut -= 1.0f;
    float wa = s->ww[0], wb = s->ww[1];
    const float ww = 26.0f * sine_c(s->wow) + 2.0f * sine_c(s->flut), ww2 = 26.0f * sine_c(s->wow + 0.21f) + 2.0f * sine_c(s->flut + 0.3f);

    const float wad = (ww - wa) * (2.0f / BLK), wbd = (ww2 - wb) * (2.0f / BLK); s->ww[0] = ww; s->ww[1] = ww2;
    float pk = 0.0f, epk = 0.0f, a[HB], b[HB], oL[HB], oR[HB];
    for (int j = 0; j < HB; j++) oL[j] = oR[j] = 0.0f;
    if (rv_on) {
        float x[HB], hp = s->hp, f = rf; const float ig = 0.5f * s->c[C_IN];
        for (int j = 0; j < HB; j++) {
            f += rfd; float v = ig * (rs[2 * j] + rs[2 * j + 1]) * f;   /* (faded into it too: a line just wiped never starts on a jump) */
            hp += hpk * (v + 1e-15f - hp); x[j] = v - hp;   /* (the lows left to the dry, and to the kick) */
        }
        s->hp = hp;
        float k = RV_RET;
        switch (ty) {
        case RV_SPRING: sp_spring(s, x, sg, sda, a, b); break;
        case RV_REVERSE: sp_reverse(s, x, win, g, da, a, b); break;
        case RV_GRAINS: sp_grains(s, x, g, da, a, b); break;
        case RV_AMBIENT: for (int j = 0; j < HB; j++) x[j] *= 0.7f; sp_net(s, x, g, da, 7.0f, a, b); k *= 0.9f; break;
        default: sp_net(s, x, g, da, 0.0f, a, b); k *= 0.9f; break;
        }
        for (int j = 0; j < HB; j++) {
            float u = fm_fabsf(a[j]), v = fm_fabsf(b[j]); if (v > u) u = v;
            if (u > pk) pk = u;
            rf += rfd; oL[j] = a[j] * rf * k; oR[j] = b[j] * rf * k;
        }
    }
    s->mph += 0.11f * (float)HB / SP_HR;
    if (ec_on) {
        float y[HB]; EchoK K; const float ig = 0.5f * s->c[C_EIN]; for (int j = 0; j < HB; j++) y[j] = ig * (es[2 * j] + es[2 * j + 1]);
        K.t = t; K.fb = fb; K.tk = tk; K.ehk = ehk; K.wa = wa; K.wad = wad; K.wb = wb; K.wbd = wbd; K.ef = ef; K.efd = efd;
        if (s->etype == EC_TAPE) sp_echo_tape(s, y, &K, a, b); else if (s->etype == EC_PING) sp_echo_ping(s, y, &K, a, b); else sp_echo_clean(s, y, &K, a, b);
        for (int j = 0; j < HB; j++) {
            float u = fm_fabsf(a[j]), v = fm_fabsf(b[j]); if (v > u) u = v;
            if (u > epk) epk = u;
            ef += efd; oL[j] += a[j] * ef * EC_RET; oR[j] += b[j] * ef * EC_RET;
        }
    }
    {   /* back up to the full rate: the sample between guessed */
        float p0 = s->o0[0], p1 = s->o0[1]; const float wd = (wet1 - wet) * (1.0f / (float)HB);
        if (rv_on || ec_on || p0 != 0.0f || p1 != 0.0f) for (int j = 0; j < HB; j++) {
            float u = oL[j], v = oR[j];
            l[2 * j] += 0.5f * (p0 + u) * wet; r[2 * j] += 0.5f * (p1 + v) * wet; l[2 * j + 1] += u * wet; r[2 * j + 1] += v * wet;
            p0 = u; p1 = v; wet += wd;
        }
        s->o0[0] = p0; s->o0[1] = p1;
    }
    /* (how much still rings: followed down slowly, longer than any line, so nothing's cut off between repeats) */
    if (rv_on) s->tail = fm_maxf(fm_maxf(pk, in * (1.0f / BLK)), s->tail * 0.9965f);   /* (what goes in too: REVERSE and GRAINS play it
                                                  * back only later) */
    if (ec_on) s->etail = fm_maxf(epk, s->etail * 0.9985f);
}
#endif
