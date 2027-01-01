/* SPDX-License-Identifier: MPL-2.0 */
/* Bubble Gardens: the sequencers' patterns (seq.h). After Images' eleven sequencers are here as they are there (its
 * seq.c: each a small system with rules), run for a pattern's length and caught on its steps; six more of Bubble
 * Gardens' own write their steps directly. */
#include "seq.h"

const char *const GEN_NAME[NUM_GENS] = {
    "EUCLID", "TURING", "MARKOV", "LORENZ", "BOUNCE", "ORBITS", "LIFE", "CHIMES", "PHASE", "DRUNK", "MELODY",
    "ACID", "ARP", "PROB", "RATCHET", "GLITCH", "MUTANT", "CHORDS", "FALL", "RIFF", "BASSLINE"
};
const char *const RATE_NAME[NUM_RATES] = { "1/4", "1/4T", "1/8", "3/16", "1/8T", "1/16", "1/16T", "1/32", "1/2", "1 BAR", "2 BARS",
                                            "4 BARS" };
const uint16_t RATE_TICKS[NUM_RATES] = { 96, 64, 48, 36, 32, 24, 16, 12, 192, 384, 768, 1536 };
const uint8_t RATE_ORD[NUM_RATES] = { R_4B, R_2B, R_1B, R_2, R_4, R_4T, R_8, R_8D, R_8T, R_16, R_16T, R_32 };

const Scale SCALES[NUM_SCALES] = {
    { "MINOR", 7, { 0, 2, 3, 5, 7, 8, 10 } },     { "DORIAN", 7, { 0, 2, 3, 5, 7, 9, 10 } },
    { "PHRYGIAN", 7, { 0, 1, 3, 5, 7, 8, 10 } },  { "MAJOR", 7, { 0, 2, 4, 5, 7, 9, 11 } },
    { "LYDIAN", 7, { 0, 2, 4, 6, 7, 9, 11 } },    { "MIN PENTA", 5, { 0, 3, 5, 7, 10, 0, 0 } },
    { "MAJ PENTA", 5, { 0, 2, 4, 7, 9, 0, 0 } },  { "WHOLE TONE", 6, { 0, 2, 4, 6, 8, 10, 0 } },
    /* Bubble Gardens' own four, after Expectation Reality's eight */
    { "HARM MINOR", 7, { 0, 2, 3, 5, 7, 8, 11 } }, { "HIRAJOSHI", 5, { 0, 2, 3, 7, 8, 0, 0 } },
    { "SUSPENDED", 5, { 0, 2, 5, 7, 10, 0, 0 } }, { "HEXATONIC", 6, { 0, 2, 3, 5, 7, 10, 0 } },
};

static int clampi(int x, int lo, int hi) { return x < lo ? lo : x > hi ? hi : x; }

/* ================================================================== After Images' systems (its seq.c) */
enum { S_EUCLID, S_TURING, S_MARKOV, S_LORENZ, S_BOUNCE, S_ORBITS, S_LIFE, S_CHIMES, S_PHASE, S_DRUNK, S_MELODY };
typedef struct { int deg; float vel, dur, mod; } SysNote;
#define SYS_OUT 8
typedef struct {
    uint8_t type; int range; float density;
    Rng rng; float t; uint32_t step;
    int n, k, rot, m, pos, mpos, len;
    int8_t mel[16]; uint8_t mdur[16];
    uint32_t reg; uint8_t mk[8][8];
    float x, y, z, dz, rho, g, h, v, e;
    int base, idx, cnt;
    float per[4], ph[4]; int8_t pdeg[4];
    uint16_t cells; uint8_t rule;
    float wind, wtarget, wleft, gust_t[6]; int8_t gust_d[6]; int ngust;
    float ph2, rate2, mod;
    SysNote out[SYS_OUT]; int nout;
} Sys;

static void emit(Sys *s, int deg, float vel, float dur)
{
    if (s->nout >= SYS_OUT) return;
    SysNote *o = &s->out[s->nout++];
    o->deg = clampi(deg, 0, s->range - 1); o->vel = clamp01(vel); o->dur = dur; o->mod = clamp01(s->mod);
}

static void mel_new(Sys *s, int m)
{
    s->m = m;
    int d = rng_int(&s->rng, s->range / 2 + 1);
    for (int i = 0; i < m; i++) { s->mel[i] = (int8_t)d; d = clampi(d + rng_int(&s->rng, 5) - 2, 0, s->range - 1); }
}

static void melody_new(Sys *s)            /* After Images' MELODY: a motif, its answer, a turn, the motif coming home */
{
    Rng *r = &s->rng;
    static const uint8_t DUR[8] = { 2, 2, 4, 4, 6, 8, 3, 2 };
    int8_t mo[5]; uint8_t md[5];
    int m = 4 + rng_int(r, 2), c = s->range / 2, d = c + rng_int(r, 3) - 1, n = 0;
    for (int i = 0; i < m; i++) {
        mo[i] = (int8_t)d; md[i] = DUR[rng_int(r, 8)];
        int step = rng_chance(r, 0.75f) ? (rng_chance(r, 0.5f) ? 1 : -1) * (1 + rng_chance(r, 0.25f)) : (rng_chance(r, 0.5f) ? 4 : -3);
        d = clampi(d + step, 1, s->range - 2);
    }
    md[m - 1] = (uint8_t)(md[m - 1] < 4 ? 6 : md[m - 1] + 2);
    int ans = rng_chance(r, 0.5f) ? 2 : -1;
    for (int i = 0; i < m; i++) { s->mel[n] = mo[i]; s->mdur[n++] = md[i]; }
    for (int i = 0; i < m; i++) { s->mel[n] = (int8_t)clampi(mo[i] + ans, 0, s->range - 1); s->mdur[n++] = md[i]; }
    for (int i = 0; i < 3 && n < 13; i++) { d = clampi(c + (rng_chance(r, 0.5f) ? 3 : -2) + rng_int(r, 3) - 1, 0, s->range - 1); s->mel[n] = (int8_t)d; s->mdur[n++] = DUR[rng_int(r, 8)]; }
    for (int i = 0; i < m - 1 && n < 15; i++) { s->mel[n] = mo[i]; s->mdur[n++] = md[i]; }
    s->mel[n] = (int8_t)(c - c % 7 > 0 ? c - c % 7 : c); s->mdur[n++] = 8;
    s->len = n; s->pos = 0; s->k = 0;
}

static void sys_init(Sys *s, int type, int range, float density, uint32_t seed)
{
    memset(s, 0, sizeof *s);
    s->type = (uint8_t)type; s->range = range < 2 ? 2 : range > 24 ? 24 : range; s->density = density;
    rng_seed(&s->rng, seed ^ (0x51u * (uint32_t)(type + 1)));
    Rng *r = &s->rng;
    switch (type) {
    case S_EUCLID: s->n = 5 + rng_int(r, 12); s->rot = rng_int(r, s->n); mel_new(s, 3 + rng_int(r, 5)); break;
    case S_TURING: s->reg = rng_u32(r); s->len = 8 + rng_int(r, 9); break;
    case S_MARKOV:
        for (int a = 0; a < 8; a++) for (int b = 0; b < 8; b++) {
            int iv = b - a < 0 ? a - b : b - a, w = iv == 0 ? 1 : iv == 1 ? 6 : iv == 2 ? 5 : iv == 3 ? 2 : iv == 4 ? 3 : 1;
            s->mk[a][b] = (uint8_t)(w + rng_int(r, 4) * (rng_chance(r, 0.3f) ? 1 : 0));
        }
        s->idx = rng_int(r, 8); break;
    case S_LORENZ: s->x = rng_range(r, -8, 8); s->y = rng_range(r, -8, 8); s->z = rng_range(r, 15, 30); s->rho = 28.0f; break;
    case S_BOUNCE: s->h = 1.0f; s->e = 0.72f; s->base = rng_int(r, s->range); s->k = rng_chance(r, 0.5f) ? 1 : -1; break;
    case S_ORBITS: {
        static const float P[8] = { 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 7.0f, 8.0f, 12.0f };
        for (int i = 0; i < 4; i++) { s->per[i] = P[rng_int(r, 8)] * (rng_chance(r, 0.3f) ? 1.5f : 1.0f) * 0.5f; s->ph[i] = rng_f(r); s->pdeg[i] = (int8_t)rng_int(r, s->range); }
        break;   /* (years halved from After Images': a pattern is a few bars, not a piece) */
    }
    case S_LIFE: { static const uint8_t RULES[8] = { 30, 90, 110, 45, 73, 150, 57, 105 }; s->rule = RULES[rng_int(r, 8)]; s->cells = (uint16_t)(rng_u32(r) | 1u); break; }
    case S_CHIMES: for (int i = 0; i < 5; i++) s->mel[i] = (int8_t)rng_int(r, s->range); s->wind = 0.5f; break;
    case S_PHASE: s->m = 5 + rng_int(r, 4); mel_new(s, s->m); s->cells = (uint16_t)(rng_u32(r) | 1u); s->rate2 = 1.0f + rng_range(r, 0.04f, 0.12f); break;
    case S_MELODY: melody_new(s); break;
    default: s->idx = s->range / 2; break;
    }
}

static void sys_step(Sys *s)              /* the step types: one call a sixteenth */
{
    Rng *r = &s->rng;
    switch (s->type) {
    case S_EUCLID: {
        int k = clampi((int)(s->density * (float)s->n * 1.1f + 0.5f), 1, s->n), i = (s->pos + s->rot) % s->n;
        if (((i + 1) * k) / s->n != (i * k) / s->n) { s->mod = (float)(s->mpos % s->m) / (float)(s->m > 1 ? s->m - 1 : 1); emit(s, s->mel[s->mpos % s->m], 0.55f + 0.45f * (i == 0), 0.3f); s->mpos++; }
        if (++s->pos >= s->n) s->pos = 0;
        break;
    }
    case S_TURING: {
        uint32_t mask = (1u << s->len) - 1u, bit = (s->reg >> (s->len - 1)) & 1u;
        s->reg = ((s->reg << 1) | bit) & mask;
        uint32_t v = s->reg & 0xFFu;
        s->mod = (float)(s->reg >> 4 & 0xFFu) / 255.0f;
        if ((float)((v * 151u) & 255u) / 255.0f < s->density * 1.2f) emit(s, (int)(v * (uint32_t)s->range / 256u), 0.5f + 0.5f * (float)(s->reg >> 8 & 3u) / 3.0f, 0.12f + 0.06f * (float)(v & 3u));
        break;
    }
    case S_MARKOV: {
        if (s->len-- > 0) return;
        int a = s->idx, sum = 0, w[8];
        for (int b = 0; b < 8; b++) { w[b] = s->mk[a][b]; sum += w[b]; }
        int x = rng_int(r, sum), b = 0;
        while (b < 7 && x >= w[b]) { x -= w[b]; b++; }
        s->idx = b;
        static const int DUR[6] = { 1, 2, 2, 3, 4, 6 };
        int d = DUR[rng_int(r, 6)];
        if (s->density < 0.5f) d += rng_int(r, 1 + (int)((0.5f - s->density) * 8.0f));
        else if (d > 1 && rng_chance(r, (s->density - 0.5f) * 1.6f)) d /= 2;
        s->len = d - 1; s->mod = (float)d / 6.0f;
        emit(s, b * (s->range - 1) / 7, 0.6f + 0.3f * rng_f(r), (float)d * 0.25f * 1.2f);
        break;
    }
    case S_LIFE: {
        int c = s->pos % 16;
        { int pop = 0; for (int i = 0; i < 16; i++) pop += s->cells >> i & 1; s->mod = (float)pop / 16.0f; }
        if ((s->cells >> c & 1u) && rng_chance(r, 0.3f + s->density)) emit(s, (c * 5) % s->range, 0.5f + 0.4f * (c % 4 == 0), 0.2f);
        if (++s->pos >= 16) {
            s->pos = 0;
            uint16_t old = s->cells, nw = 0;
            for (int i = 0; i < 16; i++) { int l = old >> ((i + 15) % 16) & 1, m = old >> i & 1, rr = old >> ((i + 1) % 16) & 1; if (s->rule >> (l << 2 | m << 1 | rr) & 1u) nw |= (uint16_t)(1u << i); }
            if (nw == 0 || nw == 0xFFFFu || nw == old) nw = (uint16_t)(rng_u32(r) | 1u);
            s->cells = nw;
        }
        break;
    }
    case S_PHASE: {
        int i = s->pos % s->m;
        s->mod = fm_fabsf(s->ph2 - 0.5f) * 2.0f;
        if ((s->cells >> i & 1u) && rng_chance(r, 0.3f + s->density)) emit(s, s->mel[i], 0.65f, 0.2f);
        s->pos++;
        break;
    }
    case S_MELODY: {
        if (s->k-- > 0) return;
        int i = s->pos % s->len, d = s->mdur[i];
        if (s->density < 0.4f) d *= 2;
        s->k = d - 1; s->mod = (float)i / (float)s->len;
        emit(s, s->mel[i], i == 0 ? 0.85f : 0.55f + 0.2f * (d >= 4), (float)d * 0.25f * 1.08f);
        if (++s->pos >= s->len) s->pos = 0;
        break;
    }
    default: {   /* DRUNK */
        if (!rng_chance(r, 0.15f + 0.7f * s->density)) return;
        int x = rng_int(r, 10), d = x < 3 ? 1 : x < 6 ? -1 : x < 8 ? 2 : -2;
        s->idx += d;
        if (s->idx < 0) s->idx = -s->idx;
        if (s->idx >= s->range) s->idx = 2 * (s->range - 1) - s->idx;
        s->idx = clampi(s->idx, 0, s->range - 1);
        s->mod = clamp01(s->mod + (float)d * 0.08f + rng_bi(r) * 0.05f);
        emit(s, s->idx, 0.5f + 0.4f * rng_f(r), 0.25f + 0.25f * (float)rng_int(r, 3));
        break;
    }
    }
}

static float whole(float v) { return v == v ? clampf(v, -1e6f, 1e6f) : 0.0f; }   /* (LORENZ's: below) */
static void sys_run(Sys *s, float b)       /* `b` beats a call: the continuous systems run, the step ones step on 16ths */
{
    Rng *r = &s->rng;
    s->nout = 0;
    switch (s->type) {
    case S_LORENZ: {
        float dt = b * (0.5f + 1.4f * s->density);   /* (twice After Images' pace: a pattern's few bars hold a few loops) */
        for (int k = 0; k < 2; k++) {
            float h = dt * 0.5f, dx = 10.0f * (s->y - s->x), dy = s->x * (s->rho - s->z) - s->y, dz = s->x * s->y - 2.6667f * s->z, px = s->x;
            s->x += dx * h; s->y += dy * h; s->z += dz * h;
            /* (v3.4: at a high DENSITY its steps are too long for it and it flies off, one or two notes at the edges of the range and then none: kept
             * to what a whole number holds, so the browser and the FM-1 write the same) */
            s->mod = clamp01((whole(s->y) + 25.0f) / 50.0f);
            if (s->dz > 0 && dz <= 0) emit(s, (int)((whole(s->x) + 20.0f) / 40.0f * (float)s->range), clamp01(whole(s->z) / 45.0f), 0.5f);
            if ((px < 0) != (s->x < 0) && rng_chance(r, 0.5f)) emit(s, s->x < 0 ? 0 : s->range / 2, 0.9f, 0.75f);
            s->dz = dz;
        }
        return;
    }
    case S_BOUNCE: {
        if (s->g > 0) { s->g -= b; if (s->g <= 0) { s->h = 1.0f; s->v = 0; s->cnt = 0; s->e = 0.6f + 0.25f * rng_f(r); s->base = rng_int(r, s->range); s->k = rng_chance(r, 0.5f) ? 1 : -1; } return; }
        s->v -= 3.0f * b; s->h += s->v * b;
        if (s->h <= 0) {
            s->h = 0; float sp = -s->v; s->v = sp * s->e; s->mod = clamp01(sp / 2.5f);
            emit(s, s->base + s->k * s->cnt, clamp01(sp / 2.5f), 0.15f);
            s->cnt++;
            if (s->v < 0.12f || s->cnt > 14) s->g = 0.5f + (1.0f - s->density) * 3.0f * rng_f(r);
        }
        return;
    }
    case S_ORBITS: {
        int np = 1 + (int)(s->density * 3.0f + 0.5f);
        for (int i = 0; i < 4 && i < np; i++) {
            s->ph[i] += b / s->per[i];
            if (s->ph[i] >= 1.0f) { s->ph[i] -= 1.0f; s->mod = s->ph[(i + 1) % 4]; emit(s, s->pdeg[i], 0.5f + 0.15f * (float)i, s->per[i] * 0.3f); }
        }
        return;
    }
    case S_CHIMES: {
        if ((s->wleft -= b) <= 0) { s->wtarget = rng_f(r); s->wleft = 2.0f + 6.0f * rng_f(r); }
        s->wind += (s->wtarget - s->wind) * clamp01(b * 0.4f);
        for (int i = 0; i < s->ngust; i++)
            if ((s->gust_t[i] -= b) <= 0) {
                s->mod = s->wind; emit(s, s->gust_d[i], 0.3f + 0.6f * s->wind * rng_f(r), 0.6f);
                s->gust_t[i] = s->gust_t[--s->ngust]; s->gust_d[i] = s->gust_d[s->ngust]; i--;
            }
        if (s->ngust == 0 && rng_chance(r, b * (0.2f + s->wind) * (0.3f + 1.6f * s->density))) {
            int n = 1 + rng_int(r, 2 + (int)(s->wind * 4.0f));
            for (int i = 0; i < n && i < 6; i++) { s->gust_t[i] = rng_f(r) * 0.8f; s->gust_d[i] = s->mel[rng_int(r, 5)]; }
            s->ngust = n > 6 ? 6 : n;
        }
        return;
    }
    default: break;
    }
    if (s->type == S_PHASE) {
        s->ph2 += b * 4.0f * s->rate2;
        if (s->ph2 >= 1.0f) {
            s->ph2 -= 1.0f;
            int i = s->idx++ % s->m;
            s->mod = 1.0f - fm_fabsf(s->ph2 - 0.5f) * 2.0f;
            if ((s->cells >> i & 1u) && rng_chance(r, 0.2f + s->density * 0.6f)) emit(s, s->mel[i], 0.55f, 0.2f);
        }
    }
    s->t += b * 4.0f;
    if (s->t < 1.0f) return;
    s->t -= 1.0f; s->step++;
    sys_step(s);
}

/* ================================================================== writing a pattern */
static void put(Pattern *pt, int i, int deg, float vel, float dur_steps, float mod, int range)
{
    Step *st = &pt->s[i];
    if (st->lvl) { if (st->rat < 4) st->rat++; return; }   /* (a second note in one step: the step rolled) */
    st->deg = (int8_t)clampi(deg, -14, range + 14);
    st->vel = (uint8_t)clampi((int)(vel * 127.0f + 0.5f), 12, 127);
    float g = dur_steps * 8.0f;
    st->gate = (uint8_t)(g >= 12.0f ? GATE_HOLD : clampi((int)(g + 0.5f), 1, 8));
    st->rat = 1; st->prob = 100;
    st->mod = (uint8_t)clampi((int)(mod * 255.0f), 0, 255);
    st->lvl = (uint8_t)clampi(120 + (int)(vel * 100.0f) + (i % 4 == 0 ? 30 : 0), 96, 255);
    st->flags = vel > 0.85f ? SF_ACCENT : 0;
}

static int count_notes(const Pattern *pt) { int n = 0; for (int i = 0; i < pt->len; i++) n += pt->s[i].lvl >= 96; return n; }

static void gen_acid(Pattern *pt, Rng *r, int range, int sn, float dens)
{
    static const int8_t TONES[6] = { 0, 0, 4, 6, 2, 0 };   /* root (twice as likely), fifth, seventh, third */
    for (int i = 0; i < pt->len; i++) {
        if (!rng_chance(r, 0.45f + 0.45f * dens) && i % 4) continue;
        int d = TONES[rng_int(r, 6)] % (sn ? sn : 7);
        if (sn == 5) d = d == 6 ? 4 : d == 4 ? 3 : d == 2 ? 1 : d;   /* (pentatonic: the same shapes, its own degrees) */
        if (rng_chance(r, 0.22f)) d += sn;                 /* an octave up */
        put(pt, i, clampi(d, 0, range + sn), rng_chance(r, 0.3f) ? 0.95f : 0.6f, rng_chance(r, 0.25f) ? 1.0f : 0.5f, rng_f(r), range);
        if (rng_chance(r, 0.25f)) { pt->s[i].flags |= SF_SLIDE; pt->s[i].gate = 8; }
    }
}

static void gen_arp(Pattern *pt, Rng *r, int range, int sn, float dens)
{
    int tones[16], nt = 0, mode = rng_int(r, 5), oct = 1 + rng_chance(r, 0.5f);
    for (int o = 0; o < oct; o++) for (int c = 0; c < 4 && nt < 16; c++) { int d = o * sn + c * 2; if (d < range + sn) tones[nt++] = d; }
    if (nt < 2) { tones[0] = 0; tones[1] = 2; nt = 2; }
    int k = clampi((int)((float)pt->len * (0.35f + 0.6f * dens) + 0.5f), 2, pt->len), rot = rng_int(r, pt->len), at = 0;
    for (int i = 0; i < pt->len; i++) {
        int j = (i + rot) % pt->len;
        if (((j + 1) * k) / pt->len == (j * k) / pt->len) continue;
        int idx;
        switch (mode) {
        case 0: idx = at % nt; break;                                           /* up */
        case 1: idx = nt - 1 - at % nt; break;                                  /* down */
        case 2: { int p = at % (2 * nt - 2); idx = p < nt ? p : 2 * nt - 2 - p; break; }   /* up and down */
        case 3: { int p = at % nt; idx = p & 1 ? nt - 1 - p / 2 : p / 2; break; }        /* inwards */
        default: idx = rng_int(r, nt); break;                                   /* scattered */
        }
        put(pt, i, tones[idx], at % nt == 0 ? 0.85f : 0.6f, 0.6f, (float)idx / (float)nt, range);
        at++;
    }
}

static void gen_prob(Pattern *pt, Rng *r, int range, int sn, float dens)
{
    (void)sn;
    for (int i = 0; i < pt->len; i++) {
        int d = rng_chance(r, 0.6f) ? 2 * rng_int(r, (range + 1) / 2) : rng_int(r, range);   /* (chord tones likelier) */
        put(pt, i, d, 0.45f + 0.4f * rng_f(r), 0.4f + 0.5f * rng_f(r), rng_f(r), range);
        pt->s[i].prob = (uint8_t)clampi((int)(100.0f * (i % 4 == 0 ? 0.6f + 0.4f * rng_f(r) : (0.15f + 0.6f * dens) * rng_f(r) + 0.1f)), 8, 100);
    }
}

static void gen_ratchet(Pattern *pt, Rng *r, int range, int sn, float dens)
{
    (void)sn;
    int n = clampi((int)((float)pt->len * (0.2f + 0.35f * dens)), 1, pt->len);
    for (int k = 0; k < n; k++) {
        int i = rng_int(r, pt->len), d = rng_int(r, range);
        put(pt, i, d, 0.6f + 0.35f * rng_f(r), 0.25f, rng_f(r), range);
        pt->s[i].rat = (uint8_t)(2 + rng_int(r, 3));
    }
}

static void gen_glitch(Pattern *pt, Rng *r, int range, int sn, float dens)
{
    int c = 2 + rng_int(r, 3); int8_t cd[4]; uint8_t con[4];
    for (int j = 0; j < c; j++) { cd[j] = (int8_t)rng_int(r, range); con[j] = (uint8_t)(rng_chance(r, 0.55f + 0.4f * dens) || j == 0); }
    int rev = 0;
    for (int i = 0; i < pt->len; i++) {
        int j = i % c; if (j == 0) rev = rng_chance(r, 0.15f);
        if (rev) j = c - 1 - j;
        float x = rng_f(r);
        if (x < 0.14f) continue;                                    /* a sudden gap */
        int d = cd[j];
        if (x > 0.85f) d += rng_chance(r, 0.5f) ? sn : -sn;        /* thrown an octave */
        if (!con[j] && x < 0.7f) continue;
        put(pt, i, d, 0.5f + 0.45f * rng_f(r), rng_chance(r, 0.5f) ? 0.15f : 0.5f, (float)j / (float)c, range);
        if (rng_chance(r, 0.06f)) pt->s[i].rat = 2;   /* a stutter (rare: the owner's) */
    }
}

static void gen_mutant(Pattern *pt, Rng *r, int range, int sn, float dens)
{
    (void)sn;
    int m = 3 + rng_int(r, 3), span = m + rng_int(r, 3) + (dens < 0.4f ? 2 : 0);   /* the fragment's notes, its length in steps */
    int8_t fd[5]; uint8_t fs[5]; int at = 0;
    for (int j = 0; j < m; j++) { fd[j] = (int8_t)rng_int(r, range); fs[j] = (uint8_t)at; at += 1 + (rng_chance(r, 0.4f) ? 1 : 0); }
    if (span < at) span = at;
    int shift = 0, rot = 0;
    for (int base = 0; base < pt->len; base += span) {
        for (int j = 0; j < m; j++) {
            int i = base + (fs[j] + rot) % span;
            if (i < pt->len) put(pt, i, clampi(fd[j] + shift, 0, range - 1), j == 0 ? 0.85f : 0.6f, 0.6f, (float)j / (float)m, range);
        }
        /* each time round, a little mutated: moved a step, one note bent, the rhythm displaced */
        if (rng_chance(r, 0.5f)) shift += rng_chance(r, 0.5f) ? 1 : -1;
        fd[rng_int(r, m)] = (int8_t)clampi(fd[rng_int(r, m)] + rng_int(r, 5) - 2, 0, range - 1);
        if (rng_chance(r, 0.25f)) rot++;
    }
}

/* CHORDS: a progression of two or four chords across the loop (a chord a bar at 1/4 steps on sixteen), each held to
 * the next; now and then a quieter comp on the bar's off-beat. Its degrees are the chords' roots: KEYS plays each
 * one's 7th chord in the scale */
static void gen_chords(Pattern *pt, Rng *r, int range, int sn, float dens)
{
    static const int8_t PROG[6][4] = { { 0, 5, 3, 4 }, { 0, 3, 5, 4 }, { 0, 3, 0, 4 }, { 3, 4, 0, 0 }, { 0, 5, 1, 4 }, { 0, 2, 5, 3 } };
    const int8_t *pg = PROG[rng_int(r, 6)];
    int nch = pt->len >= 12 ? 4 : 2, seg = pt->len / nch; if (seg < 1) seg = 1;
    for (int c = 0; c < nch; c++) {
        int i0 = c * seg; if (i0 >= pt->len) break;
        int d = pg[c] % (sn ? sn : 7); if (d >= range) d %= range;
        put(pt, i0, d, 0.72f + 0.12f * rng_f(r), (float)seg, rng_f(r), range);
        int off = i0 + seg / 2 + (seg >= 4 ? 1 : 0);   /* (the comp: on the bar's off-beat, quieter, short) */
        if (off < i0 + seg && off < pt->len && rng_chance(r, 0.25f + 0.5f * dens)) put(pt, off, d, 0.45f, 0.75f, rng_f(r), range);
    }
}

/* FALL: a few long notes, soft, drifting down the scale a step or two at a time, each held to the next (three to six steps
 * apart, closer as DENSITY turns up); at the bottom the next leaf falls from near the top */
static void gen_fall(Pattern *pt, Rng *r, int range, int sn, float dens, int scale)
{
    /* (only the home chord's notes: the root, its third, its fifth (a suspended scale's fourth where it has no third),
     * through the range: whatever two notes sound together, they agree) */
    const Scale *sc = &SCALES[scale % NUM_SCALES];
    int tones[16], nt = 0, has3 = 0;
    for (int d = 0; d < range && d < 16; d++) { int st = sc->st[d % sn]; has3 |= st == 3 || st == 4; }
    for (int d = 0; d < range && nt < 16; d++) {
        int st = sc->st[d % sn];
        if (st == 0 || st == 3 || st == 4 || st == 7 || (!has3 && st == 5)) tones[nt++] = d;
    }
    if (nt == 0) tones[nt++] = 0;
    int gap = 3 + (int)((1.0f - dens) * 3.0f), at = rng_int(r, 2), k = nt - 1 - rng_int(r, nt > 1 ? 2 : 1);
    while (at < pt->len) {
        int g = gap + rng_int(r, 3);
        put(pt, at, tones[k], 0.45f + 0.25f * rng_f(r), (float)g, rng_f(r), range);
        k -= 1 + (rng_chance(r, 0.25f) ? 1 : 0);
        if (k < 0) k = nt - 1 - rng_int(r, nt > 2 ? 3 : 1);
        at += g;
    }
}

/* RIFF and BASSLINE (v1.4, the owner's: FIZZ and BLOOM "a bit random" against a 4x4 kick; "a more defined riff"). One bar
 * written and repeated: its rhythm a template that sits with the kick, its notes a short motif (three to six) on the
 * chord's tones with steps between, laid over the rhythm's notes again and again (a motif of three over a rhythm of four
 * turns round itself, as riffs do); a 32-step pattern's second bar answers the first (its last beat moved). BASSLINE's
 * rhythms keep off the kick: every beat (BLOOM's techno) or 1 and 3 (FIZZ beside Expectation Reality's braindance) */
static const char *const RIFF_RH[8] = {
    "1001001000101000", "1010010100100101", "1000101000101010", "0110110101101101",
    "1001001010010010", "1011010010110100", "1111011011110110", "1101101101011010" };
static const char *const BASS_RH[8] = {          /* (nothing on 0, 4, 8, 12: the kick's) */
    "0010001000100010", "0111011101110111", "0011001100110011", "0101010101010101",
    "0010011000100110", "0011011000110110", "0110001001100010", "0010001101100011" };
static const char *const BASS13_RH[6] = {        /* (nothing on 0 and 8: braindance's kick on 1 and 3) */
    "0010101000101010", "0110110101101101", "0011101000111010", "0101110101011101", "0010110000101100", "0111101101111011" };

static void gen_riff(Pattern *pt, Rng *r, int range, int sn, float dens, int bass, int kick13)
{
    const char *rh = bass ? (kick13 ? BASS13_RH[rng_int(r, 6)] : BASS_RH[rng_int(r, 8)]) : RIFF_RH[rng_int(r, 8)];
    int m = 3 + rng_int(r, bass ? 3 : 4), mot[6];
    if (bass) {                                  /* the root most, the octave, the fifth, a seventh or third now and then */
        static const int8_t BT[8] = { 0, 0, 0, 0, 7, 4, 6, 2 };
        for (int k = 0; k < m; k++) { int t = BT[rng_int(r, 8)]; mot[k] = t == 7 ? sn : t % sn; }
        mot[0] = 0;
    } else {                                     /* a shape: from a chord tone, steps and leaps to chord tones, a repeat */
        int d = 2 * rng_int(r, 3);
        for (int k = 0; k < m; k++) {
            mot[k] = d;
            float c = rng_f(r);
            if (c < 0.45f) d += rng_chance(r, 0.5f) ? 1 : -1;
            else if (c < 0.8f) d = 2 * rng_int(r, 4) + (rng_chance(r, 0.25f) ? sn : 0);
            d = clampi(d, 0, range + sn - 1);
        }
    }
    const int len = pt->len, half = clampi((int)((1.0f - dens) * 6.0f), 0, 5);   /* (a low DENSITY thins the rhythm's weak notes) */
    const int answer = rng_int(r, 3);           /* the second bar's last beat: up a third, to the fifth, or down to the root */
    int k = 0;
    for (int i = 0; i < len; i++) {
        int j = i % 16, bar = i / 16;
        if (rh[j] == '0') continue;
        if (half && (j & 1) && rng_int(r, 8) < half) continue;
        int d = mot[k % m]; k++;
        if ((bar & 1) && j >= 12) d = answer == 0 ? d + 2 : answer == 1 ? 4 : 0;
        float vel = (bass ? (j % 4 == 2) : (j % 4 == 3 || j == 6 || j == 10)) ? 0.95f : 0.62f + 0.12f * rng_f(r);
        float dur = bass ? 0.5f : (rng_chance(r, 0.25f) ? 1.0f : 0.6f);
        put(pt, i, d, vel, dur, (float)(k % m) / (float)m, range);
        if (bass && kick13 && rng_chance(r, 0.15f)) { pt->s[i].flags |= SF_SLIDE; pt->s[i].gate = 8; }   /* (FIZZ's: a 303's slide now and then) */
    }
}

/* v3.3, warehouse techno (SX_ROLL). Everything in them plays with ACTIVITY at 0 (gen_riff's weak notes don't: its basslines were one note between
 * kicks, "oom-pah", in four rolls of five), and nothing's left to dice from note to note: the same few things turning against each other.
 * gen_drive: the bass rolling in sixteenths between the kicks, on one note, another now and then; its accents every third, fifth or sixth step
 * (or on the off-beat), against the four */
static const char *const DRIVE_RH[7] = {
    "0111011101110111", "0111011101110111", "0011011100110111", "0110011101100111", "0111001101110011", "0101011101010111", "0111011001110110" };
static void lit(Pattern *pt, int i, int lvl) { pt->s[i].lvl = (uint8_t)lvl; }
static void gen_drive(Pattern *pt, Rng *r, int range, int sn)
{
    static const uint8_t AC[6] = { 3, 3, 5, 6, 4, 4 }; static const int8_t OT[6] = { 7, 7, 4, 6, 2, 3 };
    const char *rh = DRIVE_RH[rng_int(r, 7)]; const int acc = AC[rng_int(r, 6)], at = acc == 4 ? 2 : rng_int(r, acc), x = OT[rng_int(r, 6)], other = x == 7 ? sn : x % sn;
    const int turn = 3 + rng_int(r, 5), one = rng_chance(r, 0.35f), last = rng_int(r, 3);   /* (which note's the other one, in how many; or none is) */
    int k = 0;
    for (int i = 0; i < pt->len; i++) {
        const int j = i % 16, a = i % acc == at;
        if (rh[j] == '0') { if (j & 3) { put(pt, i, 0, 0.5f, 0.4f, 0.3f, range); lit(pt, i, 60 + (j & 3) * 10); } continue; }   /* (the gaps' ghosts: ACTIVITY's) */
        int d = !one && k % turn == turn - 1 ? other : 0; k++;
        if (i >= 28 && last) d = last == 1 ? other : (i & 1) ? other : 0;   /* (the second bar's last beat answers) */
        put(pt, i, d, a ? 0.95f : 0.68f, a ? 0.6f : 0.42f, a ? 1.0f : (float)(i % acc) / (float)(acc * 2), range); lit(pt, i, a ? 240 : 212);
    }
}
/* gen_poly: a short figure of a length of its own, one to three notes, turning over the four (three, five, seven steps against sixteen) */
static void gen_poly(Pattern *pt, Rng *r, int range, int sn, float dens)
{
    const int len = pt->len, n = clampi((int)((float)len * (0.26f + 0.3f * dens) + 0.5f), 1, len < 4 ? 1 : len), rot = rng_int(r, len), m = 1 + (rng_int(r, 5) + 1) / 2;
    int mot[3] = { 0, 0, 0 }, k = 0; static const int8_t PT[6] = { 2, 4, 1, 6, 7, 3 };
    for (int i = 1; i < 3; i++) { const int x = PT[rng_int(r, 6)]; mot[i] = x == 7 ? sn : x % sn; }
    for (int i = 0; i < len; i++) {
        const int e = (i + rot) % len;
        if ((e + 1) * n / len == e * n / len) { if (rng_chance(r, 0.4f)) { put(pt, i, mot[rng_int(r, m)], 0.5f, 0.3f, 0.4f, range); lit(pt, i, 20 + rng_int(r, 70)); } continue; }
        put(pt, i, mot[k % m], k == 0 ? 0.95f : 0.76f, 0.5f, n > 1 ? (float)k / (float)(n - 1) : 0.5f, range); lit(pt, i, k == 0 ? 240 : 214); k++;
    }
}

void pattern_write(Pattern *pt, const PatSpec *ps, int scale_n, uint32_t seed)
{
    memset(pt, 0, sizeof *pt);
    pt->len = (uint8_t)clampi(ps->len, MINLEN, MAXLEN); pt->rate = (uint8_t)(ps->rate % NUM_RATES);
    int range = clampi(ps->range, 3, 15), sn = scale_n > 0 ? scale_n : 7;
    float dens = clamp01((float)ps->density * 0.01f);
    Rng r; rng_seed(&r, seed ^ 0x6B43A9B5u ^ (uint32_t)ps->gen * 0x9E3779B9u);
    if (ps->gen < G_ACID) {
        Sys s;                           /* (After Images' systems: run for the pattern's length, four sub-steps a step) */
        sys_init(&s, ps->gen, range, 0.15f + 0.85f * dens, rng_u32(&r));
        for (int w = 0; w < 4 * (ps->gen == S_BOUNCE ? 3 : 0); w++) sys_run(&s, 1.0f / 16.0f);   /* (the first ball let fall first) */
        for (int i = 0; i < pt->len; i++)
            for (int k = 0; k < 4; k++) {
                sys_run(&s, 1.0f / 16.0f);
                for (int j = 0; j < s.nout; j++) put(pt, i, s.out[j].deg, s.out[j].vel, s.out[j].dur * 4.0f, s.out[j].mod, range);
            }
    } else switch (ps->gen) {
        case G_ACID: gen_acid(pt, &r, range, sn, dens); break;
        case G_ARP: gen_arp(pt, &r, range, sn, dens); break;
        case G_PROB: gen_prob(pt, &r, range, sn, dens); break;
        case G_RATCHET: gen_ratchet(pt, &r, range, sn, dens); break;
        case G_GLITCH: gen_glitch(pt, &r, range, sn, dens); break;
        case G_CHORDS: gen_chords(pt, &r, range, sn, dens); break;
        case G_FALL: gen_fall(pt, &r, range, sn, dens, ps->scale); break;
        case G_RIFF: if (ps->kick == 2) gen_poly(pt, &r, range, sn, dens); else gen_riff(pt, &r, range, sn, dens, 0, ps->kick); break;
        case G_BASS: if (ps->kick == 2) gen_drive(pt, &r, range, sn); else gen_riff(pt, &r, range, sn, dens, 1, ps->kick); break;
        default: gen_mutant(pt, &r, range, sn, dens); break;
    }
    /* never silent: at least one note (two, a pattern of six or more), the first on the downbeat */
    if (count_notes(pt) == 0) put(pt, 0, 0, 0.8f, 0.5f, 0.5f, range);
    if (count_notes(pt) < 2 && pt->len >= 6) put(pt, pt->len / 2, rng_int(&r, range), 0.6f, 0.5f, 0.5f, range);
    /* the ghosts: quiet notes on the empty steps, near their neighbours, that ACTIVITY past halfway brings in */
    int last = 0;
    for (int i = 0; i < pt->len; i++) {
        Step *st = &pt->s[i];
        if (st->lvl) { last = st->deg; continue; }
        if (ps->gen == G_FALL || ps->gen == G_RIFF || ps->gen == G_BASS || !rng_chance(&r, 0.3f + 0.35f * dens)) continue;   /* (FALL: none, only
                                                  * its chord's notes; a riff: none, its hook clear) */
        st->deg = (int8_t)clampi(last + rng_int(&r, 5) - 2, 0, range - 1);
        st->vel = (uint8_t)(34 + rng_int(&r, 36)); st->gate = (uint8_t)(2 + rng_int(&r, 3)); st->rat = 1; st->prob = 100;
        st->mod = (uint8_t)rng_int(&r, 256); st->flags = 0;
        st->lvl = (uint8_t)(1 + rng_int(&r, 94));
    }
}

void pattern_mutate(Pattern *pt, const PatSpec *ps, int scale_n, uint32_t seed, uint32_t i)
{
    Rng r; rng_seed(&r, seed ^ (i + 1u) * 0x9E3779B9u ^ 0x2C1B3C6Du);
    int len = pt->len, range = clampi(ps->range, 3, 14), sn = scale_n > 0 ? scale_n : 7;
    if (len < 2) return;
    int on[MAXLEN], non = 0, off[MAXLEN], noff = 0;
    for (int k = 0; k < len; k++) { if (pt->s[k].lvl >= 96) on[non++] = k; else off[noff++] = k; }
    if (!non) return;
    Step *a = &pt->s[on[rng_int(&r, non)]];
    if (ps->gen == G_RIFF || ps->gen == G_BASS) {   /* (a riff: EVOLVE rarely touches it, and only a note's octave or its
                                                  * fading: the hook stays the hook) */
        if (!rng_chance(&r, 0.25f)) return;
        if (rng_chance(&r, 0.5f)) a->deg = (int8_t)clampi(a->deg + (a->deg >= sn ? -sn : sn), -sn, range + sn);
        else if (non > 3 && a != &pt->s[on[0]]) a->lvl = (uint8_t)(1 + rng_int(&r, 60));
        return;
    }
    switch (rng_int(&r, 10)) {
    case 0: case 1: case 2: case 3: a->deg = (int8_t)clampi(a->deg + (rng_chance(&r, 0.5f) ? 1 : -1) * (1 + rng_chance(&r, 0.3f)), -sn, range + sn); break;   /* moved */
    case 4: if (noff) { Step *b = &pt->s[off[rng_int(&r, noff)]]; *b = *a; b->deg = (int8_t)clampi(a->deg + rng_int(&r, 5) - 2, 0, range - 1); b->lvl = (uint8_t)(130 + rng_int(&r, 70)); } break;   /* a note grows */
    case 5: if (non > 2 && a != &pt->s[0]) a->lvl = (uint8_t)(1 + rng_int(&r, 60)); break;   /* one fades into a ghost */
    case 6: a->rat = 1; break;                   /* a roll smoothed out (never a new one: fast trills, the owner's) */
    case 7: a->deg = (int8_t)clampi(a->deg + (a->deg >= sn ? -sn : sn), -sn, range + sn); break;   /* an octave thrown */
    case 8: { Step *b = &pt->s[rng_int(&r, len)]; Step t = *a; *a = *b; *b = t; break; }    /* two steps swapped */
    default: if (a->flags & SF_SLIDE) { a->flags &= (uint8_t)~SF_SLIDE; a->gate = 3; } else if (rng_chance(&r, 0.5f)) { a->flags |= SF_SLIDE; a->gate = 8; } else a->gate = (uint8_t)(a->gate >= 6 ? 2 : GATE_HOLD); break;
    }
}
