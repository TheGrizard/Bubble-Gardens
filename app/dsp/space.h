/* SPDX-License-Identifier: MPL-2.0 */
/* Bubble Gardens: SPACE (v2.2, the owner's): a REVERB of five kinds and an ECHO of three, each oscillator sending to them
 * as much as its own SENDS (and its notes' velocities, and the wiring) say. Everything here runs at half the rate on the
 * effects' core, its lines 16-bit in the pool: 64 KB the reverb's, 64 KB the echo's. The hall is After Images' feedback
 * delay network (after The Outside Inside's). Included by engine.c only */
#ifndef BG_SPACE_H
#define BG_SPACE_H
#include "dsp.h"

#define RV_RET 1.8f                      /* (the returns, measured: every send at 50, the wet about 6 dB under the dry) */
#define EC_RET 1.5f
#define SP_HR (SR * 0.5f)
#define SP_N 32768                       /* 1.49 s at half the rate */
#define SPR_AP 24                        /* the springs' allpasses */
typedef struct {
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
    float inr, ine, o0[2], o1[2]; int odd;
} Space;

static int16_t sp_rv[SP_N] PLAT_POOL;
static int16_t sp_ec[SP_N] PLAT_POOL;

static inline int16_t sp16(float x) { x *= 16384.0f; if (x > 32767.0f) x = 32767.0f; if (x < -32767.0f) x = -32767.0f; return (int16_t)x; }
static inline float spf(int16_t v) { return (float)v * (1.0f / 16384.0f); }
static inline float sp_sat(float x) { float a = fm_fabsf(x); if (a <= 0.8f) return x; a = 0.8f + (a - 0.8f) / (1.0f + (a - 0.8f) * 1.2f); return x < 0 ? -a : a; }

/* the network's eight lines for a kind: how long, one after another from the line's start */
static void sp_lines(Space *s, float size)
{
    static const int B[8] = { 1031, 1327, 1523, 1801, 2063, 2357, 2731, 3119 };   /* (15952 at size 1: 47 to 141 ms) */
    int at = 0;
    for (int k = 0; k < 8; k++) { s->len[k] = (int)((float)B[k] * size) | 1; s->at[k] = at; at += s->len[k]; s->pos[k] = 0; s->damp[k] = 0; }
    s->hw = 0;
}
#define SP_HIST 6400                     /* REVERSE's and GRAINS' line, after a small network's */
#define SP_HN (SP_N - SP_HIST)

static float sp_size(int type) { return type == RV_ROOM ? 0.23f : type == RV_AMBIENT ? 1.0f : 0.38f; }

static void space_init(Space *s)
{
    memset(s, 0, sizeof *s);
    memset(sp_rv, 0, sizeof sp_rv); memset(sp_ec, 0, sizeof sp_ec);
    s->rnd = 0x51A7E5u; s->fade = s->efade = 1.0f; s->ta = s->tb = s->tg = 6000.0f; s->xf = 1.0f; s->tone_a = 0.6f; s->dec = 0.4f;
    for (int g = 0; g < 5; g++) { s->g[g].ph = (float)g * 0.2f; s->g[g].len = 3000.0f; s->g[g].step = 1.0f; s->g[g].d = 4000.0f; s->g[g].pan = 0.5f; }
    sp_lines(s, sp_size(0));
}

/* the network, a sample: in (mono, spread by four allpasses), out a side each; g each line's gain, da the damping */
static inline void sp_net(Space *s, float x, const float *g, float da, float sway, float *l, float *r)
{
    static const int AL[4] = { 71, 53, 189, 139 };
    for (int a = 0; a < 4; a++) {
        int p = s->appos[a]; float d = s->ap[a][p], y = d - 0.6f * x;
        s->ap[a][p] = x + 0.6f * y; x = y;
        s->appos[a] = p + 1 >= AL[a] ? 0 : p + 1;
    }
    float o[8], h[8];
    for (int k = 0; k < 8; k++) {
        const int16_t *b = sp_rv + s->at[k]; float v;
        if (sway > 0.0f && (k & 1)) {            /* (every other line read swaying: a big space never rings like a pipe) */
            float m = 9.0f + sway * sine_c(s->mph * (float)(k + 1) + 0.13f * (float)k); int i = s->pos[k] + (int)m; float f = m - (float)(int)m;
            if (i >= s->len[k]) i -= s->len[k];
            int j = i + 1 >= s->len[k] ? 0 : i + 1;
            v = spf(b[i]) + (spf(b[j]) - spf(b[i])) * f;
        } else v = spf(b[s->pos[k]]);
        s->damp[k] += da * (v + 1e-15f - s->damp[k]);
        o[k] = h[k] = s->damp[k] * g[k];
    }
    for (int n = 1; n < 8; n <<= 1) for (int j = 0; j < 8; j += n << 1) for (int k = j; k < j + n; k++) { float a = h[k], b = h[k + n]; h[k] = a + b; h[k + n] = a - b; }
    for (int k = 0; k < 8; k++) {
        sp_rv[s->at[k] + s->pos[k]] = sp16(sp_sat(h[k] * 0.35355339f + ((k & 2) ? -0.5f : 0.5f) * x));
        s->pos[k] = s->pos[k] + 1 >= s->len[k] ? 0 : s->pos[k] + 1;
    }
    *l = o[0] - o[2] + o[4] - o[6]; *r = o[1] - o[3] + o[5] - o[7];
}

static inline float sp_hist(const Space *s, float d)   /* (REVERSE's and GRAINS' line, d samples ago) */
{
    float p = (float)s->hw - d; while (p < 0.0f) p += (float)SP_HN;
    int i = (int)p; float f = p - (float)i; if (i >= SP_HN) i -= SP_HN;
    int j = i + 1 >= SP_HN ? 0 : i + 1;
    const int16_t *b = sp_rv + SP_HIST;
    return spf(b[i]) + (spf(b[j]) - spf(b[i])) * f;
}

static inline float sp_etap(const Space *s, float d)
{
    float p = (float)s->epos - d; while (p < 0.0f) p += (float)SP_N;
    int i = (int)p & (SP_N - 1), j = (i + 1) & (SP_N - 1); float f = p - (float)(int)p;
    return spf(sp_ec[i]) + (spf(sp_ec[j]) - spf(sp_ec[i])) * f;
}

/* a control step: the two sends in (mono), the returns added to l, r. dec, tone 0..1; beats_s the echo's time in seconds,
 * rep its REPEATS 0..1 */
static void space_run(Space *s, const float *rs, const float *es, float *l, float *r, int type, float dec, float tone, int etype, float time_s, float rep, float wet)
{
    float in = 0.0f; for (int j = 0; j < BLK; j++) in += fm_fabsf(rs[j]);
    float ein = 0.0f; for (int j = 0; j < BLK; j++) ein += fm_fabsf(es[j]);
    float rf = s->fade, ef = s->efade;       /* (the fades glided across the step, never stepped) */
    /* a change of kind: faded out (~12 ms), its line wiped a bit at a time, faded in */
    if (type != s->type && !s->clearing) { if (s->fade <= 0.0f || s->tail < 1e-5f) { rf = s->fade = 0.0f; s->type = type; s->clearing = SP_N; } else s->fade = fm_maxf(0.0f, s->fade - 0.06f); }
    int rv_on = 1;
    if (s->clearing) {
        int n = s->clearing < 2048 ? s->clearing : 2048;
        memset(sp_rv + SP_N - s->clearing, 0, (uint32_t)n * 2u);
        s->clearing -= n; rv_on = 0;
        if (!s->clearing) {
            memset(s->ap, 0, sizeof s->ap); memset(s->sx, 0, sizeof s->sx); memset(s->sy, 0, sizeof s->sy);
            s->slp[0] = s->slp[1] = s->shp[0] = s->shp[1] = 0.0f; s->spos[0] = s->spos[1] = 0;
            sp_lines(s, sp_size(s->type)); s->tail = 0.0f;
        }
    } else if (type == s->type && s->fade < 1.0f) s->fade = fm_minf(1.0f, s->fade + 0.06f);
    if (rv_on && in < 1e-5f && s->tail < 1e-5f) rv_on = 0;   /* (nothing sent, nothing ringing: a dry patch costs nothing) */
    if (etype != s->etype) { if (s->efade <= 0.0f || s->etail < 1e-5f) { ef = s->efade = 0.0f; s->etype = etype; s->xf = 1.0f; s->ta = s->tb = s->tg = time_s * SP_HR; s->tv = 0.0f; } else s->efade = fm_maxf(0.0f, s->efade - 0.06f); }
    else if (s->efade < 1.0f) s->efade = fm_minf(1.0f, s->efade + 0.06f);
    int ec_on = ein > 1e-5f || s->etail > 1e-5f;
    s->dec += (dec - s->dec) * 0.05f; s->tone_a += (tone - s->tone_a) * 0.05f; s->efb += (rep - s->efb) * 0.05f;
    const float rfd = (s->fade - rf) * (2.0f / BLK), efd = (s->efade - ef) * (2.0f / BLK);
    const int ty = s->type; const float d = s->dec;

    /* the reverb's settings for the step */
    float rt = ty == RV_ROOM ? 0.18f * fm_exp2f(d * 3.6f) : ty == RV_AMBIENT ? 2.0f * fm_exp2f(d * 3.7f) : ty == RV_REVERSE ? 0.5f + 1.2f * d : 1.0f * fm_exp2f(d * 3.5f);
    float g[8] = { 0 }, da = 1.0f - fm_expf(-TWO_PI_F * (900.0f * fm_exp2f(s->tone_a * 3.5f)) / SP_HR);
    if (rv_on && ty != RV_SPRING) for (int k = 0; k < 8; k++) g[k] = fm_exp2f(-9.9658f * (float)s->len[k] / (rt * SP_HR));
    const float hpk = 1.0f - fm_expf(-TWO_PI_F * (ty == RV_SPRING ? 260.0f : 170.0f) / SP_HR);
    const float win = SP_HR * (0.16f + 0.40f * d);   /* (REVERSE's window: DECAY 0.16 to 0.56 s) */
    /* SPRING: two, a tank's: each a line (37, 47 ms) whose signal passes a chain of allpasses smearing the highs later than
     * the lows (the drip), round and round, dulled each time */
    static const int SL[2] = { 823, 1049 };
    float sg[2]; for (int c = 0; c < 2; c++) sg[c] = -fm_exp2f(-9.9658f * (float)(SL[c] + 40) / (0.7f * fm_exp2f(d * 2.8f) * SP_HR));
    const float sda = 1.0f - fm_expf(-TWO_PI_F * (1500.0f * fm_exp2f(s->tone_a * 1.7f)) / SP_HR);
    if (s->mph >= 16.0f) s->mph -= 16.0f;

    /* the echo's */
    float t = clampf(time_s * SP_HR, 40.0f, etype == EC_PING ? (float)SP_N * 0.49f : (float)SP_N - 200.0f);
    if (etype != EC_TAPE && s->xf >= 1.0f && fm_fabsf(t - s->ta) > 0.004f * s->ta + 1.0f) { s->tb = s->ta; s->ta = (float)(int)t; s->xf = 0.0f; }   /* (a new time crossfaded to: the pitch never moves) */
    const float fb = s->efb * 0.95f, tk = 1.0f - fm_expf(-TWO_PI_F * (etype == EC_TAPE ? 2600.0f : 8000.0f) / SP_HR), ehk = 1.0f - fm_expf(-TWO_PI_F * (etype == EC_TAPE ? 160.0f : 90.0f) / SP_HR);
    s->wow += 0.43f * (float)BLK / SR; if (s->wow >= 1.0f) s->wow -= 1.0f;
    s->flut += 5.1f * (float)BLK / SR; if (s->flut >= 1.0f) s->flut -= 1.0f;
    float wa = s->ww[0], wb = s->ww[1];
    const float ww = 26.0f * sine_c(s->wow) + 2.0f * sine_c(s->flut), ww2 = 26.0f * sine_c(s->wow + 0.21f) + 2.0f * sine_c(s->flut + 0.3f);

    const float wad = (ww - wa) * (2.0f / BLK), wbd = (ww2 - wb) * (2.0f / BLK); s->ww[0] = ww; s->ww[1] = ww2;
    float pk = 0.0f, epk = 0.0f;
    for (int j = 0; j < BLK; j += 2) {
        float x = 0.5f * (rs[j] + rs[j + 1]), y = 0.5f * (es[j] + es[j + 1]), L = 0.0f, R = 0.0f;
        rf += rfd; ef += efd; s->mph += 0.11f / SP_HR;
        if (rv_on) {
            x *= rf;                             /* (into it too: a line just wiped never starts on a jump) */
            s->hp += hpk * (x + 1e-15f - s->hp); x -= s->hp;   /* (the lows left to the dry, and to the kick) */
            float a = 0.0f, b = 0.0f;
            switch (ty) {
            case RV_SPRING:
                for (int c = 0; c < 2; c++) {
                    int16_t *buf = sp_rv + c * 2048; int p = s->spos[c];
                    float v = spf(buf[p]);
                    s->slp[c] += sda * (v + 1e-15f - s->slp[c]);
                    v = x * 0.8f + s->slp[c] * sg[c]; const float ck = c ? 0.52f : 0.64f;   /* (no two springs alike) */
                    for (int k = 0; k < SPR_AP; k++) {   /* (each y = a x + x[-2] - a y[-2]) */
                        float *X = s->sx[c][k], *Y = s->sy[c][k], u = ck * (v - Y[1]) + X[1];
                        X[1] = X[0]; X[0] = v; Y[1] = Y[0]; Y[0] = u; v = u;
                    }
                    buf[p] = sp16(sp_sat(v)); s->spos[c] = p + 1 >= SL[c] ? 0 : p + 1;
                    if (c) b = v; else a = v;
                }
                { float m = a; a = 0.8f * (a + 0.12f * b); b = 0.8f * (b + 0.12f * m); }
                break;
            case RV_REVERSE: {                   /* the last moment read backwards, two heads crossing, swelling up to each
                                                  * note's place; then a small space round it */
                sp_rv[SP_HIST + s->hw] = sp16(sp_sat(x)); s->hw = s->hw + 1 >= SP_HN ? 0 : s->hw + 1;
                s->rph += 1.0f / win; if (s->rph >= 1.0f) s->rph -= 1.0f;
                float p2 = s->rph + 0.5f; if (p2 >= 1.0f) p2 -= 1.0f;
                float h1 = sp_hist(s, 2.0f * win * s->rph + 2.0f) * (0.5f - 0.5f * sine_c(s->rph + 0.25f)), h2 = sp_hist(s, 2.0f * win * p2 + 2.0f) * (0.5f - 0.5f * sine_c(p2 + 0.25f));
                float nl, nr; sp_net(s, (h1 + h2) * 0.7f, g, da, 0.0f, &nl, &nr);
                a = 1.1f * h1 + 0.6f * h2 + nl * 0.5f; b = 0.6f * h1 + 1.1f * h2 + nr * 0.5f;
                break;
            }
            case RV_GRAINS: {                    /* a cloud: five grains of the last second, some backwards, some an octave up
                                                  * or down, blurred into a long space */
                sp_rv[SP_HIST + s->hw] = sp16(sp_sat(x)); s->hw = s->hw + 1 >= SP_HN ? 0 : s->hw + 1;
                float cl = 0.0f, cr = 0.0f;
                for (int k = 0; k < 5; k++) {
                    s->g[k].ph += 1.0f / s->g[k].len;
                    if (s->g[k].ph >= 1.0f) {
                        uint32_t q = s->rnd; q ^= q << 13; q ^= q >> 17; q ^= q << 5; s->rnd = q;
                        float u1 = (float)(q & 1023u) / 1023.0f, u2 = (float)(q >> 10 & 1023u) / 1023.0f; int w = (int)(q >> 20 & 7u);
                        s->g[k].ph -= 1.0f; s->g[k].len = SP_HR * (0.07f + 0.20f * u1);
                        float rate = w == 0 ? 0.5f : w <= 2 ? 2.0f : w <= 4 ? -1.0f : 1.0f;
                        s->g[k].step = 1.0f - rate;   /* (how fast it falls behind) */
                        s->g[k].d = (rate > 1.0f ? s->g[k].len : 0.0f) + SP_HR * (0.02f + 0.45f * u2) + 4.0f;
                        s->g[k].pan = (float)(q >> 23 & 255u) / 255.0f;
                    }
                    s->g[k].d += s->g[k].step;
                    float v = sp_hist(s, s->g[k].d) * (0.5f - 0.5f * sine_c(s->g[k].ph + 0.25f));
                    cl += v * (1.0f - s->g[k].pan); cr += v * s->g[k].pan;
                }
                float nl, nr; sp_net(s, (cl + cr) * 0.55f, g, da, 6.0f, &nl, &nr);
                a = cl * 0.6f + nl * 0.5f; b = cr * 0.6f + nr * 0.5f;
                break;
            }
            case RV_AMBIENT: sp_net(s, x * 0.7f, g, da, 7.0f, &a, &b); a *= 0.9f; b *= 0.9f; break;
            default: sp_net(s, x, g, da, 0.0f, &a, &b); a *= 0.9f; b *= 0.9f; break;
            }
            pk = fm_maxf(pk, fm_maxf(fm_fabsf(a), fm_fabsf(b)));
            L += a * rf * RV_RET; R += b * rf * RV_RET;
        }
        if (ec_on) {
            float a, b, f;
            if (s->etype == EC_TAPE) {           /* one worn head: the time glided to (a turn of TIME bends the repeats), wow and
                                                  * flutter, each repeat darker, thinner and a little more squashed */
                s->tv += (clampf((t - s->tg) * 0.0006f, -0.5f, 0.5f) - s->tv) * 0.004f; s->tg += s->tv;   /* (a heavy reel: it speeds
                                                  * up and slows down, never jumps) */
                wa += wad; wb += wbd;
                a = sp_etap(s, s->tg + 30.0f + wa); b = sp_etap(s, s->tg + 30.0f + wb); f = 0.5f * (a + b) * fb;
            } else {
                float w = s->xf; if (w < 1.0f) { s->xf += 1.0f / (0.03f * SP_HR); if (s->xf > 1.0f) s->xf = 1.0f; }
                a = sp_etap(s, s->ta); if (w < 1.0f) { float o = sp_etap(s, s->tb); a = o + (a - o) * w; }
                if (s->etype == EC_PING) {       /* left, right, left: the second a line's length on, only it fed back */
                    b = sp_etap(s, 2.0f * s->ta); if (w < 1.0f) { float o = sp_etap(s, 2.0f * s->tb); b = o + (b - o) * w; }
                    b *= fm_maxf(fb, 0.5f); f = b * fb;
                    float m = a; a = a + 0.12f * b; b = b + 0.12f * m;
                } else { b = a; f = a * fb; }
            }
            float v = (y + f) * ef;              /* (what's written too: the kinds feed back differently) */
            s->ehp += ehk * (v + 1e-15f - s->ehp); v -= s->ehp;
            s->elp += tk * (v - s->elp); v = s->elp;
            if (s->etype == EC_TAPE) { s->elp2 += tk * (v - s->elp2); v = v + (s->elp2 - v) * 0.5f; v = soft_clip(v * 1.4f) * (1.0f / 1.1f); }
            sp_ec[s->epos] = sp16(sp_sat(v)); s->epos = (s->epos + 1) & (SP_N - 1);
            epk = fm_maxf(epk, fm_maxf(fm_fabsf(v), fm_maxf(fm_fabsf(a), fm_fabsf(b))));
            L += a * ef * EC_RET; R += b * ef * EC_RET;
        }
        /* back up to the full rate: the sample between guessed */
        float m0 = 0.5f * (s->o0[0] + L), m1 = 0.5f * (s->o0[1] + R);
        l[j] += m0 * wet; r[j] += m1 * wet; l[j + 1] += L * wet; r[j + 1] += R * wet;
        s->o0[0] = L; s->o0[1] = R;
    }
    /* (how much still rings: followed down slowly, longer than any line, so nothing's cut off between repeats) */
    if (rv_on) s->tail = fm_maxf(fm_maxf(pk, in * (1.0f / BLK)), s->tail * 0.9965f);   /* (what goes in too: REVERSE and GRAINS play it
                                                  * back only later) */
    if (ec_on) s->etail = fm_maxf(epk, s->etail * 0.9985f);
}
#endif
