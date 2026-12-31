/* SPDX-License-Identifier: MPL-2.0 */
/* Bubble Gardens: THE FREEZE (v3.0, the owner's: "a full freeze whatever is playing into additive drone"; again in v3.1: "a slight pause before
 * it kicks in and it sounds kind of similar everytime"): the FREEZE black key. The moment it's pressed on, the newest tenth of a second of
 * what the voices were doing (dr_ring: after their filters, before the effects; silences left out, so there's always something), is taken
 * apart into its sixty-four strongest partials (a 2048-point transform, in three blocks, 17 ms, on the first core, in the ring's own memory).
 * As many sines carry on from it, each from where its wave had got to, what was noise kept noisy; and over a second or two they come to
 * life, a peak sweeping through them, a movement of its own each time. Included by engine.c (the analysis: DR_CTL) and fx.c (the sines) */
#ifdef DR_CTL
#ifndef BG_DRONE_CTL_H
#define BG_DRONE_CTL_H
#define DR_M (DR_FFT / 2)
#define DR_CH 512                                /* (the ring in pieces, to find its moment) */
#define DR_NC (DR_N / DR_CH)
static void dr_flip(int16_t *a, int n) { for (int i = 0, j = n - 1; i < j; i++, j--) { const int16_t t = a[i]; a[i] = a[j]; a[j] = t; } }
static float dr_rnd(void) { dr.rnd = dr.rnd * 1664525u + 1013904223u; return (float)(dr.rnd >> 8) * (1.0f / 16777216.0f); }
static float dr_pw(const float *f, int k) { return f[2 * k] * f[2 * k] + f[2 * k + 1] * f[2 * k + 1]; }

/* a block's piece of the analysis; dr.st: 0 nothing to do, 1 to 3 its pieces, DR_READY the partials found */
static NOINL_SMALL void drone_work(void)
{
    union { int16_t *i; float *f; } u = { dr_ring };
    if (dr.st == 0 || dr.st == DR_READY) return;
    if (dr.st == 1) {                            /* the moment: the ring turned so it starts at its oldest; the newest 93 ms, or an earlier 93 much louder */
        const int w = dr.w; dr.rnd ^= (uint32_t)w * 2654435761u; dr_flip(u.i, w); dr_flip(u.i + w, DR_N - w); dr_flip(u.i, DR_N);
        float en[DR_NC], tot = 0.0f, best = -1.0f, near = 1.0f; int b = 0;
        for (int k = 0; k < DR_NC; k++) { float s = 0.0f; for (int i = k * DR_CH; i < (k + 1) * DR_CH; i += 2) { const float v = (float)u.i[i] * (1.0f / 16384.0f); s += v * v; } en[k] = s; tot += s; }
        for (int k = DR_NC - 4; k >= 0; k--, near *= 0.7f) { const float s = (0.35f * (en[k] + en[k + 3]) + en[k + 1] + en[k + 2]) * near; if (s > best) { best = s; b = k; } }
        const float own = (en[b] + en[b + 1] + en[b + 2] + en[b + 3]) * (2.0f / (float)DR_FFT);
        dr.rms = fm_sqrtf(0.6f * own + 0.4f * tot * (2.0f / (float)DR_N));
        if (dr.rms < 0.002f) { dr.st = 0; dr.w = 0; dr.want = 1; dr.idle = 8; return; }   /* (nothing has sounded yet: once something does) */
        dr.age = (float)(DR_N - b * DR_CH - DR_FFT / 2);
        for (int i = 0; i < DR_FFT; i++) u.i[i] = u.i[i + b * DR_CH];
        for (int i = DR_FFT - 1; i >= 0; i--) { const float x = (float)u.i[i]; u.f[i] = x * (1.0f / 16384.0f) * (0.5f - 0.5f * g_sine[(i * (SINE_SIZE / DR_FFT) + SINE_SIZE / 4) & (SINE_SIZE - 1)]); }   /* (Hann's
                                                  * window; from the end: each float takes the room of two of what's still to come) */
        for (int i = 0, j = 0; i < DR_M; i++) {  /* (into the order the transform starts from) */
            if (i < j) { const float a = u.f[2 * i], c = u.f[2 * i + 1]; u.f[2 * i] = u.f[2 * j]; u.f[2 * i + 1] = u.f[2 * j + 1]; u.f[2 * j] = a; u.f[2 * j + 1] = c; }
            int m = DR_M >> 1; while (m >= 1 && (j & m)) { j ^= m; m >>= 1; }
            j |= m;
        }
    } else if (dr.st == 2) {                     /* the transform */
        for (int s = 0; s < DR_LOG; s++) {
            const int half = 1 << s, tw = SINE_SIZE / (2 * half);
            for (int i = 0; i < half; i++) {
                const float wr = g_sine[(i * tw + SINE_SIZE / 4) & (SINE_SIZE - 1)], wi = -g_sine[i * tw];
                for (int k = i; k < DR_M; k += 2 * half) {
                    float *a = &u.f[2 * k], *b = a + 2 * half; const float r = b[0] * wr - b[1] * wi, q = b[0] * wi + b[1] * wr;
                    b[0] = a[0] - r; b[1] = a[1] - q; a[0] += r; a[1] += q;
                }
            }
        }
    } else {
        for (int k = 1; k <= DR_M / 2; k++) {    /* (a real sound's: its thousand pitches, 10.8 Hz apart) */
            float *a = &u.f[2 * k], *b = &u.f[2 * (DR_M - k)]; const float ph = (float)k * (1.0f / (float)DR_FFT), c = sine_c(ph + 0.25f), s = sine_c(ph);
            const float er = 0.5f * (a[0] + b[0]), ei = 0.5f * (a[1] - b[1]), or_ = 0.5f * (a[1] + b[1]), oi = -0.5f * (a[0] - b[0]);
            const float tr = or_ * c + oi * s, ti = oi * c - or_ * s;
            b[0] = er - tr; b[1] = ti - ei; a[0] = er + tr; a[1] = ei + ti;
        }
        {   /* (as loud as what could be heard of it, v3.4: a still or a very slow wave under it, which LOW CUT takes out of the voices, counted as
             * loudness once, and a FREEZE came in 8 dB over the music) */
            const float d0 = u.f[0] + u.f[1]; float low = 0.5f * d0 * d0 + dr_pw(u.f, 1) + dr_pw(u.f, 2), all = low + 1e-12f;
            for (int k = 3; k < DR_M; k++) all += dr_pw(u.f, k);
            dr.rms *= fm_sqrtf(fm_maxf(1.0f - low / all, 0.0f));
        }
        float w[DR_P], mx = 1e-12f, sum = 0.0f; int n = 0, lo = 0;
        for (int k = 3; k < 860; k++) { const float p = dr_pw(u.f, k); if (p > mx) mx = p; }
        float p0 = dr_pw(u.f, 2), p1 = dr_pw(u.f, 3);
        for (int k = 3; k < 860; k++) {          /* (its strongest peaks from 32 Hz to 9 kHz, the high ones counted a little more) */
            const float p2 = dr_pw(u.f, k + 1);
            if (p1 > mx * 1e-6f && p1 > p0 && p1 >= p2) {
                const float v = p1 * (float)(k + 6);
                if (n < DR_P) { w[n] = v; dr.k[n++] = (int16_t)k; if (n == DR_P) { lo = 0; for (int i = 1; i < n; i++) if (w[i] < w[lo]) lo = i; } }
                else if (v > w[lo]) { w[lo] = v; dr.k[lo] = (int16_t)k; for (int i = 0; i < n; i++) if (w[i] < w[lo]) lo = i; }
            }
            p0 = p1; p1 = p2;
        }
        for (int i = 1; i < n; i++) {            /* (the strongest first: under the music only those play) */
            const float v = w[i]; const int16_t k = dr.k[i]; int j = i; while (j > 0 && w[j - 1] < v) { w[j] = w[j - 1]; dr.k[j] = dr.k[j - 1]; j--; }
            w[j] = v; dr.k[j] = k;
        }
        const float T = dr.age + (float)(3 * BLKN / 2);   /* (from the moment's middle till they sound) */
        for (int i = 0; i < n; i++) {            /* each one's exact pitch and level, where its wave will have got to, and how much of it was noise */
            const int k = dr.k[i]; const float pk = dr_pw(u.f, k) + 1e-20f, a = fm_log2f(dr_pw(u.f, k - 1) + 1e-20f), b = fm_log2f(pk), c = fm_log2f(dr_pw(u.f, k + 1) + 1e-20f), q = a - 2.0f * b + c;
            const float d = q < -1e-6f ? clampf(0.5f * (a - c) / q, -0.5f, 0.5f) : 0.0f, inc = ((float)k + d) * (1.0f / (float)DR_FFT);
            dr.f[i] = inc; dr.a[i] = fm_exp2f(0.5f * (b - 0.25f * (a - c) * d)); sum += dr.a[i] * dr.a[i];
            const float g = (k & 1 ? -1.0f : 1.0f) / fm_sqrtf(pk), re = u.f[2 * k] * g, im = u.f[2 * k + 1] * g; float t = inc * T; t -= fm_floorf(t);
            const float ct = sine_c(t + 0.25f), st = sine_c(t); dr.s[i] = re * ct - im * st; dr.c[i] = -(re * st + im * ct);
            const float v = 0.5f * (fm_minf(dr_pw(u.f, k - 2), k > 3 ? dr_pw(u.f, k - 3) : 1e9f) + fm_minf(dr_pw(u.f, k + 2), dr_pw(u.f, k + 3)));
            dr.nz[i] = clampf((fm_sqrtf(v / pk) - 0.1f) * 3.5f, 0.0f, 1.0f);   /* (a tone's peak stands alone, a noise's among others) */
        }
        const float g = sum > 0.0f ? fm_minf(dr.rms, 0.5f) * fm_sqrtf(2.0f / sum) : 0.0f;   /* (as loud as what it holds was) */
        dr.am = 0.0f; for (int i = 0; i < n; i++) { dr.a[i] *= g; dr.am += dr.a[i]; } if (n) dr.am *= 2.2f / (float)n;   /* (their average: what a bubble rises to) */
        for (int i = 0; i < DR_N; i++) u.i[i] = 0;
        dr.w = 0; dr.nn = n; dr.st = DR_READY; return;
    }
    dr.st++;
}
/* the other black keys on a held drone (v3.1, the owner's: "would be cool to use scatter and stutter on the frozen sound"). STUTTER chops it:
 * sixteenths, now and then thirty-seconds for half a beat; SCATTER throws all of it about the scale, a sixteenth at a time (or a chop at a
 * time, the two together); the octaves move it, the HIGH- and LOW-PASS thin its partials from one end, LFOS sweeps it fast and deep, CABLES
 * tangles its partials' pitches and roughens them; REVERB and ECHO throw it in as they do the voices. In time with what's playing */
static NOINL_SMALL void drone_keys(Engine *e, int nsub)
{
    const int pu = e->pu_eff, st = !dr.under && (pu == PU_STUTTER || pu == PU_SCATST), sc = !dr.under && (pu == PU_SCATTER || pu == PU_SCATST);   /* (under the
                                                  * music they're the notes' alone, the drone steady beneath: the owner's) */
    const float adv = e->rate * (float)(nsub * BLK);
    dr.clk += adv; if (dr.clk >= 1.0e6f) dr.clk = 0.0f;   /* (stopped, a clock of its own) */
    const uint32_t t0 = e->playing ? e->tick : (uint32_t)dr.clk; const float f0 = e->playing ? e->frac : dr.clk - (float)t0;
    for (int sb = 0; sb < nsub; sb++) {          /* (a block late, as the voices the second core mixes are) */
        const float at = f0 + e->rate * (float)(sb * BLK) - adv + 48.0f, fl = fm_floorf(at); const uint32_t t = t0 + (uint32_t)fl;
        uint32_t h = (t / 48u) * 2654435761u ^ e->p->seed; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13;
        const uint32_t n = st && h % 100u < 35u ? 12u : 24u; const float ph = ((float)(t % n) + at - fl) / (float)n;
        const float to = st ? (ph < 0.5f ? 1.0f : 0.0f) : sc ? 1.0f - 0.6f * ph : 1.0f;
        dr.gt += (to - dr.gt) * (to > dr.gt ? 0.3f : 0.1f); if (!st && !sc && dr.gt > 0.999f) dr.gt = 1.0f; else if (dr.gt < 1e-5f) dr.gt = 0.0f;
        dr.gs[sb] = dr.gt;
        const uint32_t slot = t / n * 2u + (n == 12u);
        if (sc && slot != dr.slot) {             /* (mostly by fourths, fifths and octaves, what's a chord staying one; else any note of the scale) */
            static const int8_t HOP[8] = { 0, 7, 12, -5, -12, 5, 19, -7 }; const Scale *s = &SCALES[e->p->scale % NUM_SCALES];
            int m = HOP[(int)(dr_rnd() * 7.99f)], in = 0; for (int i = 0; i < s->n; i++) in |= ((m + 24) % 12) == s->st[i];
            if (!in || dr_rnd() < 0.4f) m = deg_note(s, 0, (int)(dr_rnd() * (float)(2 * s->n)) - s->n / 2);
            dr.hop = (float)m;
        }
        dr.slot = slot;
    }
    if (!sc) dr.hop += (0.0f - dr.hop) * 0.25f;
    dr.oct += (12.0f * (float)mx_oct(pu, e->mx_now) - dr.oct) * 0.2f;
    dr.sf += ((st ? 0.06f : 0.3f) - dr.sf) * 0.1f;   /* (chopped, it's nearer dry: gaps, not a wash) */
    dr.hp += ((pu == PU_HPF || (e->mx_now >> KD_HP & 1u) ? 1.0f : 0.0f) - dr.hp) * 0.03f; dr.lp += ((pu == PU_LPF || (e->mx_now >> KD_LP & 1u) ? 1.0f : 0.0f) - dr.lp) * 0.03f;
}
/* each block, before the second core starts: the key, the partials found put into the sines, how each one moves */
static NOINL_SMALL void drone_step(Engine *e, int on, int nsub)
{
    if (on && !dr.key) { dr.want = 1; dr.idle = 0; }   /* (pressed) */
    dr.key = (uint8_t)on;
    if (!on) { dr.on = 0; dr.want = 0; if (dr.st) { dr.st = 0; dr.w = 0; for (int i = 0; i < DR_N; i++) dr_ring[i] = 0; } }   /* (let go before it was ready) */
    if (dr.idle) dr.idle--;
    if (dr.want && !dr.idle && dr.st == 0 && dr.wet <= 0.0f) { dr.want = 0; dr.st = 1; }   /* (the ring's stopped from here: st) */
    dr.quick = dr.want;                          /* (pressed again as the last one dies away: that first, quickly) */
    if (dr.st == DR_READY) {
        dr.st = 0; dr.n = dr.nn; dr.few = 0; dr.grow = 0.0f; dr.lv = 1.0f; dr.gt = 1.0f; dr.hop = dr.oct = dr.hp = dr.lp = 0.0f; dr.slot = 0xFFFFFFFFu;
        for (int i = 0; i < dr.n; i++) {
            dr.kc[i] = sine_c(dr.f[i] + 0.25f); dr.ks[i] = sine_c(dr.f[i]); dr.lx[i] = fm_log2f(dr.f[i]) + 12.0f;
            dr.bb[i] = dr.bt[i] = 0.0f; dr.ph[i] = dr_rnd(); dr.hz[i] = 0.05f + 0.3f * dr_rnd(); dr.al[i] = dr.ar[i] = 0.7071f * dr.a[i];
        }
        /* (its own movement: how fast a peak sweeps through its partials and which way, how many of them it takes in, how deep; how far each
         * wanders off its pitch: a few cents, the low ones hardly) */
        dr.sp = (dr_rnd() < 0.5f ? -1.0f : 1.0f) * (0.05f + 0.2f * dr_rnd() * dr_rnd()); dr.sc = dr_rnd(); dr.dn = 0.3f + 0.9f * dr_rnd(); dr.dp = 0.4f + 0.35f * dr_rnd(); dr.dc = 0.0012f + 0.0045f * dr_rnd(); dr.br = 0.0f; dr.bs = 1.0f / (float)((dr_rnd() < 0.5f ? 1 : 2) * 4 * TPB);
        dr.on = dr.n > 0;
    }
    if (!dr.on && dr.wet <= 0.0f) return;
    dr.ghost = (uint8_t)(dr.on && e->frz_ghost && !e->frz_under);
    dr.under = (uint8_t)(dr.on && e->frz_under);  /* UNDER the music (latched for good, v3.1, the owner's: "in parallel to the music running over the top
                                                  * ... and sort of side chains pump the frozen sound"): the voices back over it, half its partials (the
                                                  * second core has the voices to do as well), and each note ducks it: drone_mix */
    dr.lvl = e->frz_lvl; dr.dep = e->frz_pump;
    dr.rel = clampf(e->rate * (float)BLK * (dr.ghost ? 1.0f / 30.0f : 1.0f / 14.0f), 0.002f, 0.03f);   /* (back up over about a sixteenth; by itself, an eighth) */
    const int lim = e->eased_dr ? DR_U / 2 : dr.under ? DR_U : DR_P;   /* (fewer of them: faded out over a block, then gone; the guard's first call, too) */
    if (dr.few && dr.n > dr.few) dr.n = dr.few;
    dr.few = (uint8_t)(dr.n > lim ? lim : 0);
    drone_keys(e, nsub);
    const float dt = (float)(nsub * BLK) / SR, k = 1.0f / (float)(nsub * (BLK / 2)), xc = e->pu_x[PX_CABLES], xf = e->pu_x[PX_LFOS];
    const float tr = fm_exp2f((dr.hop + dr.oct) * (1.0f / 12.0f)), hc = 0.5f + 5.3f * dr.hp, lc = 11.2f - 4.6f * dr.lp;   /* (the filters' corners, in lx's octaves) */
    /* LIFE (the owner's: "it is a bit flat with just freeze"): bubbles, a partial at a time plucked up out of it, a shade sharp, and sinking back,
     * more of them some beats than others; it breathes, louder and brighter and back over a bar or two, in time; a second peak sweeps against the first */
    dr.br += e->rate * (float)(nsub * BLK) * dr.bs; dr.br -= fm_floorf(dr.br);
    const float lf = dr.grow * e->frz_life;      /* (FREEZE's page: LIFE) */
    const float br = lf * sine_c(dr.br), sink = 1.0f - dt * 3.2f;
    for (int i = 0; i < dr.n; i++) dr.bb[i] = dr.bb[i] > 0.003f ? dr.bb[i] * sink : 0.0f;
    if (dr.n && dr_rnd() < dt * lf * (9.0f + 7.0f * sine_c(dr.br * 4.0f + 0.3f))) { const int i = (int)(dr_rnd() * (float)dr.n * 0.999f); dr.bt[i] = 0.5f + 0.5f * dr_rnd(); }
    for (int i = 0; i < dr.n; i++) if (dr.bt[i] > 0.0f) { dr.bb[i] += (dr.bt[i] - dr.bb[i]) * 0.5f; if (dr.bb[i] > dr.bt[i] * 0.9f) dr.bt[i] = 0.0f; }
    dr.grow = fm_minf(1.0f, dr.grow + dt * 1.2f); dr.sc += dr.sp * dt * (1.0f + 7.0f * xf); dr.sc -= fm_floorf(dr.sc);
    const float sg = lf * dr.dp * 1.2f * (1.0f - xf) + 1.3f * xf, sw = lf * 0.5f * (1.0f + xf), wide = 0.47f * dr.grow, dc = dr.dc * lf * (1.0f - xc) + 0.05f * xc, low = 0.25f - 0.2f * xf;   /* (none swept right away: a drone of three partials would go with it) */
    const float lv = dr.lv; float p0 = 1e-12f, p1 = 1e-12f;
    for (int i = 0; i < dr.n; i++) {
        dr.ph[i] += dr.hz[i] * dt * (1.0f + 12.0f * xc + 5.0f * xf); if (dr.ph[i] >= 8.0f) dr.ph[i] -= 8.0f;
        float g = dr.a[i] * fm_maxf(low, 1.0f + sg * sine_c(dr.lx[i] * dr.dn + dr.sc) + sw * sine_c(dr.ph[i]) + 0.4f * lf * sine_c(dr.lx[i] * 0.45f - dr.sc * 3.0f)); g *= fm_maxf(0.1f, 1.0f + br * 0.2f * (dr.lx[i] - 5.5f)); g += dr.bb[i] * (1.5f * dr.a[i] + dr.am); p0 += dr.a[i] * dr.a[i]; p1 += g * g; g *= lv;
        const float nz = fm_maxf(dr.nz[i], 0.6f * xc * fm_minf(1.0f, dr.f[i] * 40.0f)); if (nz > 0.0f) g *= 1.0f - nz + nz * 3.2f * (dr_rnd() - 0.5f);   /* (noise: its level thrown about each block, a band of it again) */
        const float hi = fm_minf(1.0f, dr.f[i] * 90.0f), fr = tr * dr.f[i] * (1.0f + 0.05f * dr.bb[i] * dr.bb[i]) * (1.0f + dc * hi * sine_c(dr.ph[i] * 1.25f + (float)i * 0.618f));
        dr.kc[i] = sine_c(fr + 0.25f); dr.ks[i] = sine_c(fr); g *= clampf((0.46f - fr) * 20.0f, 0.0f, 1.0f);   /* (never past what half the rate can hold) */
        if (dr.hp > 0.01f || dr.lp > 0.01f) { const float o = fm_log2f(fr) + 12.0f; g /= (1.0f + fm_exp2f(clampf((hc - o) * 3.0f, -20.0f, 20.0f))) * (1.0f + fm_exp2f(clampf((o - lc) * 3.0f, -20.0f, 20.0f))); }
        const float pan = 0.5f + wide * hi * sine_c(dr.ph[i] * 0.625f + (float)i * 0.382f);   /* (across the stereo, the low ones less) */
        if (dr.few && i >= dr.few) g = 0.0f;       /* (faded out over this block, gone from the next) */
        dr.dl[i] = (g * sine_c(0.25f - 0.25f * pan) - dr.al[i]) * k; dr.dr[i] = (g * sine_c(0.25f * pan) - dr.ar[i]) * k;
    }
    dr.lv += (clampf(fm_sqrtf(p0 / p1) * (1.0f + 0.2f * br), 0.4f, 4.0f) - lv) * 0.1f;   /* (as loud, whichever of them is up: its colour moves, not its level) */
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
static SP_FN void drone_mix(const VStep *S, int sb, float *restrict L, float *restrict R, float *restrict rs, float *restrict es)
{
    const float w0 = dr.wet, d0 = dr.dry;
    if (dr.on) { dr.wet = fm_minf(1.0f, w0 + 0.03f); dr.dry = dr.under ? fm_minf(1.0f, d0 + 0.03f) : fm_maxf(0.0f, d0 - 0.03f); }   /* (in over ~25 ms, crossed) */
    else { dr.wet = fm_maxf(0.0f, w0 - (dr.quick ? 0.03f : 0.0029f)); dr.dry = dr.mute ? fm_maxf(0.0f, d0 - 0.05f) : fm_minf(1.0f, d0 + 0.02f); }   /* (the voices back in ~35, the
                                                  * drone dying away in ~250) */
    float m = 0.0f;
    if (dr.dry > 0.0f) {               /* (what it'll catch next time: the voices, two samples in one; in a silence, it waits) */
        int w = dr.w; const int on = !dr.st;
        for (int j = 0; j < BLK; j += 2) { const float x = 0.25f * (L[j] + L[j + 1] + R[j] + R[j + 1]); if (on) dr_ring[w] = to16(x); w = (w + 1) & (DR_N - 1); m = fm_maxf(m, fm_fabsf(x)); }
        dr.hush = m > 0.004f ? 0 : dr.hush + 1; if (on && dr.hush < 40) dr.w = w;
    }
    /* the PUMP: the voices' level now against their level lately: a note's start shuts the drone down (PUMP: how far), and it swells back up */
    m *= dr.under ? d0 : 0.0f; dr.sl += (m - dr.sl) * 0.003f; if (dr.ghost) m = S->hit;   /* (MODE PUMP: the notes themselves, though none is heard) */
    dr.fa = m > dr.fa ? dr.fa + (m - dr.fa) * (dr.ghost ? 1.0f : 0.6f) : dr.fa - dr.fa * dr.rel;
    const float pq = clampf(dr.ghost ? dr.fa * 1.1f : (dr.fa / (dr.sl + 0.012f) - 1.15f) * 0.9f, 0.0f, 1.0f), pt = dr.under ? dr.lvl * (1.0f - dr.dep * pq) : dr.ghost ? 1.0f - dr.dep * pq : 1.0f, pg = dr.pg + (pt - dr.pg) * (pt < dr.pg ? 0.35f : 0.05f);
    if (w0 <= 0.0f && dr.wet <= 0.0f && d0 >= 1.0f && dr.dry >= 1.0f) return;
    float a[BLK / 2], b[BLK / 2], sr = 0.0f, se = 0.0f;
    for (int v = 0; v < S->nv; v++) { sr = fm_maxf(sr, S->rs[v]); se = fm_maxf(se, S->es[v]); }   /* (sent on as the patch's most sent voice is, and some reverb always) */
    sr = fm_maxf(sr, dr.sf);
    for (int j = 0; j < BLK / 2; j++) a[j] = b[j] = 0.0f;
    if (w0 > 0.0f || dr.wet > 0.0f) drone_run(a, b);
    const float k = 1.0f / (float)BLK; float g = sine_c(0.25f * d0), w = sine_c(0.25f * w0) * dr.g0 * dr.pg, q = dr.sr, z = dr.se, p0 = dr.o[0], p1 = dr.o[1];
    const float gd = (sine_c(0.25f * dr.dry) - g) * k, wd = (sine_c(0.25f * dr.wet) * dr.gs[sb] * pg - w) * k, qd = (sr - q) * k, zd = (se - z) * k;
    for (int j = 0; j < BLK / 2; j++) {          /* (back up to the full rate, the sample between guessed) */
        const float u = a[j], v = b[j], x[2] = { 0.5f * (p0 + u), u }, y[2] = { 0.5f * (p1 + v), v }; p0 = u; p1 = v;
        for (int h = 0; h < 2; h++) {
            const int i = 2 * j + h; g += gd; w += wd; q += qd; z += zd;
            const float xl = x[h] * w, xr = y[h] * w, mo = 0.5f * (xl + xr);
            L[i] = L[i] * g + xl; R[i] = R[i] * g + xr; rs[i] = rs[i] * g + mo * q; es[i] = es[i] * g + mo * z;
        }
    }
    dr.g0 = dr.gs[sb]; dr.pg = pg; dr.o[0] = p0; dr.o[1] = p1; dr.sr = sr; dr.se = se;
}
#endif
#endif
