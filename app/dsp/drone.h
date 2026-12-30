/* SPDX-License-Identifier: MPL-2.0 */
/* Bubble Gardens: THE FREEZE (v2.11, the owner's: "a full freeze whatever is playing into additive drone"): the FREEZE black key.
 * What the voices sounded like in the last third of a second (dr_ring: after their filters, before the effects) is taken apart into its
 * forty strongest partials (a 4096-point transform, a piece of it a block, ~70 ms in all, on the first core, in the ring's own memory),
 * and those are held by forty sines, each swelling and moving slowly by itself, the voices faded out under them; let go, the voices
 * fade back in where they'd have got to. Included by engine.c (the analysis) and, before DR_CTL is set, by fx.c (the sines) */
#ifdef DR_CTL
#ifndef BG_DRONE_CTL_H
#define BG_DRONE_CTL_H
#define DR_M (DR_FFT / 2)
static void dr_flip(int16_t *a, int n) { for (int i = 0, j = n - 1; i < j; i++, j--) { const int16_t t = a[i]; a[i] = a[j]; a[j] = t; } }
static float dr_rnd(void) { dr.rnd = dr.rnd * 1664525u + 1013904223u; return (float)(dr.rnd >> 8) * (1.0f / 16777216.0f); }

/* a block's piece of the analysis; dr.st: 0 nothing to do, 1.. its steps, DR_READY the partials found */
static NOINL_SMALL void drone_work(void)
{
    union { int16_t *i; float *f; } u = { dr_ring };
    switch (dr.st) {
    case 0: case DR_READY: return;
    case 1: {                                    /* the ring turned so it starts at its oldest */
        const int w = dr.w; dr_flip(u.i, w); dr_flip(u.i + w, DR_N - w); dr_flip(u.i, DR_N); break;
    }
    case 2: {                                    /* the loudest 186 ms of the last 370, the newest when they're much alike */
        float en[8], tot = 0.0f, best = -1.0f; int b = 4;
        for (int k = 0; k < 8; k++) { float s = 0.0f; for (int i = k * 1024; i < (k + 1) * 1024; i += 2) { const float v = (float)u.i[i] * (1.0f / 16384.0f); s += v * v; } en[k] = s; tot += s; }
        for (int k = 0; k <= 4; k++) { const float s = (en[k] * 0.5f + en[k + 1] + en[k + 2] + en[k + 3] * 0.5f) * (0.4f + 0.15f * (float)k); if (s >= best) { best = s; b = k; } }
        dr.rms = fm_sqrtf(fm_maxf(tot * (2.0f / (float)DR_N), 0.5f * (en[b] + en[b + 1] + en[b + 2] + en[b + 3]) * (2.0f / (float)DR_FFT)));
        if (dr.rms < 0.002f) { dr.st = 0; dr.w = 0; dr.want = 1; dr.idle = 20; return; }   /* (nothing sounding: once something does) */
        for (int i = 0; b && i < DR_FFT; i++) u.i[i] = u.i[i + b * 1024];
        for (int i = DR_FFT - 1; i >= 0; i--) { const float x = (float)u.i[i]; u.f[i] = x * (1.0f / 16384.0f) * (0.5f - 0.5f * g_sine[((i >> 1) + SINE_SIZE / 4) & (SINE_SIZE - 1)]); }   /* (Hann's window; from the end:
                                                  * each float takes the room of two of what's still to come) */
        break;
    }
    case 3:                                      /* into the order the transform starts from */
        for (int i = 0, j = 0; i < DR_M; i++) {
            if (i < j) { float a = u.f[2 * i], c = u.f[2 * i + 1]; u.f[2 * i] = u.f[2 * j]; u.f[2 * i + 1] = u.f[2 * j + 1]; u.f[2 * j] = a; u.f[2 * j + 1] = c; }
            int m = DR_M >> 1; while (m >= 1 && (j & m)) { j ^= m; m >>= 1; }
            j |= m;
        }
        break;
    case 4: case 5: case 6: case 7: case 8: case 9:   /* its eleven stages, two a block */
        for (int s = (dr.st - 4) * 2, e2 = s + 2; s < e2 && s < DR_LOG; s++) {
            const int half = 1 << s, tw = SINE_SIZE / (2 * half);
            for (int i = 0; i < half; i++) {
                const float wr = g_sine[(i * tw + SINE_SIZE / 4) & (SINE_SIZE - 1)], wi = -g_sine[i * tw];
                for (int k = i; k < DR_M; k += 2 * half) {
                    float *a = &u.f[2 * k], *b = a + 2 * half; const float r = b[0] * wr - b[1] * wi, q = b[0] * wi + b[1] * wr;
                    b[0] = a[0] - r; b[1] = a[1] - q; a[0] += r; a[1] += q;
                }
            }
        }
        break;
    case 10:                                     /* how loud each of its 2,048 pitches is (5.4 Hz apart), left at u.f[2 k] */
        u.f[0] = 0.0f;
        for (int k = 1; k <= DR_M / 2; k++) {
            float *a = &u.f[2 * k], *b = &u.f[2 * (DR_M - k)]; const float ph = (float)k * (1.0f / (float)DR_FFT), c = sine_c(ph + 0.25f), s = sine_c(ph);
            const float er = 0.5f * (a[0] + b[0]), ei = 0.5f * (a[1] - b[1]), or_ = 0.5f * (a[1] + b[1]), oi = -0.5f * (a[0] - b[0]);
            const float tr = or_ * c + oi * s, ti = oi * c - or_ * s, x0 = er + tr, y0 = ei + ti, x1 = er - tr, y1 = ei - ti;
            a[0] = x0 * x0 + y0 * y0 + 1e-20f; b[0] = x1 * x1 + y1 * y1 + 1e-20f;
        }
        break;
    case 11: {                                   /* the forty strongest peaks between 37 Hz and 9 kHz, the high ones counted a little more */
        float w[DR_P], mx = 0.0f; int n = 0, lo = 0;
        for (int k = 7; k < 1680; k++) if (u.f[2 * k] > mx) mx = u.f[2 * k];
        for (int k = 7; k < 1680; k++) {
            const float p = u.f[2 * k]; if (p < mx * 1e-6f || p <= u.f[2 * k - 2] || p < u.f[2 * k + 2]) continue;
            const float v = p * (float)(k + 12);
            if (n < DR_P) { w[n] = v; dr.k[n++] = (int16_t)k; if (n == DR_P) { lo = 0; for (int i = 1; i < n; i++) if (w[i] < w[lo]) lo = i; } }
            else if (v > w[lo]) { w[lo] = v; dr.k[lo] = (int16_t)k; for (int i = 0; i < n; i++) if (w[i] < w[lo]) lo = i; }
        }
        dr.nn = n; break;
    }
    default: {                                   /* each one's exact pitch and level, from the peak and its two neighbours */
        float sum = 0.0f;
        for (int i = 0; i < dr.nn; i++) {
            const int k = dr.k[i]; const float a = fm_log2f(u.f[2 * k - 2]), b = fm_log2f(u.f[2 * k]), c = fm_log2f(u.f[2 * k + 2]), q = a - 2.0f * b + c;
            const float d = q < -1e-6f ? clampf(0.5f * (a - c) / q, -0.5f, 0.5f) : 0.0f;
            const float am = fm_exp2f(0.5f * (b - 0.25f * (a - c) * d)), inc = ((float)k + d) * (1.0f / (float)DR_FFT);
            dr.f[i] = inc; dr.a[i] = am; sum += am * am;
        }
        const float g = sum > 0.0f ? fm_minf(dr.rms, 0.5f) * fm_sqrtf(2.0f / sum) : 0.0f;   /* (as loud as what it holds was) */
        for (int i = 0; i < dr.nn; i++) dr.a[i] *= g;
        for (int i = 0; i < DR_N; i++) u.i[i] = 0;
        dr.w = 0; dr.st = DR_READY; return;
    }
    }
    dr.st++;
}
/* each block, before the second core starts: the key, the partials found put into the sines, each one's swell */
static NOINL_SMALL void drone_step(int on, int nsub)
{
    if (on && !dr.key) { dr.want = 1; dr.idle = 0; }   /* (pressed) */
    dr.key = (uint8_t)on;
    if (!on) { dr.on = 0; dr.want = 0; if (dr.st) { dr.st = 0; dr.w = 0; for (int i = 0; i < DR_N; i++) dr_ring[i] = 0; } }   /* (let go before it was ready) */
    if (dr.idle) dr.idle--;
    if (dr.want && !dr.idle && dr.st == 0 && dr.wet <= 0.0f) { dr.want = 0; dr.st = 1; }   /* (the ring's stopped from here: st) */
    dr.quick = dr.want;                          /* (pressed again as the last one dies away: that first, quickly) */
    if (dr.st == DR_READY) {
        dr.st = 0; dr.n = dr.nn;
        for (int i = 0; i < dr.n; i++) {
            const float p = dr_rnd(); dr.c[i] = sine_c(p + 0.25f); dr.s[i] = sine_c(p); dr.kc[i] = sine_c(dr.f[i] + 0.25f); dr.ks[i] = sine_c(dr.f[i]);
            dr.ph[i] = dr_rnd(); dr.hz[i] = 0.05f + 0.3f * dr_rnd(); dr.al[i] = dr.ar[i] = 0.7f * dr.a[i];
        }
        dr.on = dr.n > 0;
    }
    if (!dr.on && dr.wet <= 0.0f) return;
    const float dt = (float)(nsub * BLK) / SR, k = 1.0f / (float)(nsub * (BLK / 2));
    for (int i = 0; i < dr.n; i++) {             /* (each swells and fades and crosses the stereo at its own slow pace: the low ones less) */
        dr.ph[i] += dr.hz[i] * dt; if (dr.ph[i] >= 8.0f) dr.ph[i] -= 8.0f;
        const float wd = fm_minf(1.0f, dr.f[i] * 90.0f), g = dr.a[i] * (1.0f + 0.6f * sine_c(dr.ph[i])), pan = 0.5f + 0.42f * wd * sine_c(dr.ph[i] * 0.625f + (float)i * 0.382f);
        dr.dl[i] = (g * sine_c(0.25f - 0.25f * pan) - dr.al[i]) * k; dr.dr[i] = (g * sine_c(0.25f * pan) - dr.ar[i]) * k;
    }
}
#endif
#else
#ifndef BG_DRONE_H
#define BG_DRONE_H
Drone dr PLAT_POOL;
int16_t dr_ring[DR_N] PLAT_POOL;
/* the sines, a control step at half the rate: added to l, r */
static SP_FN void drone_run(float *restrict l, float *restrict r)
{
    for (int i = 0; i < dr.n; i++) {
        float c = dr.c[i], s = dr.s[i], al = dr.al[i], ar = dr.ar[i]; const float kc = dr.kc[i], ks = dr.ks[i], dl = dr.dl[i], dr_ = dr.dr[i];
        for (int j = 0; j < BLK / 2; j++) { const float t = c * kc - s * ks; s = c * ks + s * kc; c = t; al += dl; ar += dr_; l[j] += s * al; r[j] += s * ar; }
        const float g = 1.5f - 0.5f * (c * c + s * s);   /* (held at length 1) */
        dr.c[i] = c * g; dr.s[i] = s * g; dr.al[i] = al; dr.ar[i] = ar;
    }
}
/* the voices' step (their mix, their sends) crossed with the drone's */
static SP_FN void drone_mix(const VStep *S, float *restrict L, float *restrict R, float *restrict rs, float *restrict es)
{
    const float w0 = dr.wet, d0 = dr.dry;
    if (dr.on) { dr.wet = fm_minf(1.0f, w0 + 0.010f); dr.dry = fm_maxf(0.0f, d0 - 0.012f); }   /* (in over ~70 ms, crossed) */
    else { dr.wet = fm_maxf(0.0f, w0 - (dr.quick ? 0.02f : 0.0029f)); dr.dry = fm_minf(1.0f, d0 + 0.02f); }   /* (the voices back in ~35, the drone dying away in ~250) */
    if (!dr.st && dr.dry > 0.0f) {               /* (what it'll catch next time: the voices, two samples in one) */
        int w = dr.w; for (int j = 0; j < BLK; j += 2) { dr_ring[w] = to16(0.25f * (L[j] + L[j + 1] + R[j] + R[j + 1])); w = (w + 1) & (DR_N - 1); } dr.w = w;
    }
    if (w0 <= 0.0f && dr.wet <= 0.0f && d0 >= 1.0f) return;
    float a[BLK / 2], b[BLK / 2], sr = 0.0f, se = 0.0f;
    for (int v = 0; v < S->nv; v++) { sr = fm_maxf(sr, S->rs[v]); se = fm_maxf(se, S->es[v]); }   /* (sent on as the patch's most sent voice is) */
    for (int j = 0; j < BLK / 2; j++) a[j] = b[j] = 0.0f;
    drone_run(a, b);
    const float k = 1.0f / (float)BLK; float g = sine_c(0.25f * d0), w = sine_c(0.25f * w0), q = dr.sr, z = dr.se, p0 = dr.o[0], p1 = dr.o[1];
    const float gd = (sine_c(0.25f * dr.dry) - g) * k, wd = (sine_c(0.25f * dr.wet) - w) * k, qd = (sr - q) * k, zd = (se - z) * k;
    for (int j = 0; j < BLK / 2; j++) {          /* (back up to the full rate, the sample between guessed) */
        const float u = a[j], v = b[j], x[2] = { 0.5f * (p0 + u), u }, y[2] = { 0.5f * (p1 + v), v }; p0 = u; p1 = v;
        for (int h = 0; h < 2; h++) {
            const int i = 2 * j + h; g += gd; w += wd; q += qd; z += zd;
            const float xl = x[h] * w, xr = y[h] * w, m = 0.5f * (xl + xr);
            L[i] = L[i] * g + xl; R[i] = R[i] * g + xr; rs[i] = rs[i] * g + m * q; es[i] = es[i] * g + m * z;
        }
    }
    dr.o[0] = p0; dr.o[1] = p1; dr.sr = sr; dr.se = se;
}
#endif
#endif
