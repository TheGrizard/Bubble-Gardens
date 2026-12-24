/* SPDX-License-Identifier: MPL-2.0 */
/* Bubble Gardens: the engine (engine.h). Click-free throughout, as After Images' and Expectation Reality's: every
 * control value slides a sample at a time across its control step, a note starts its envelope from wherever the last
 * one left it (never from a jump to zero), a muted source fades, the punch-ins cross over in a few milliseconds. */
#include "engine.h"
#include "plat.h"                       /* (PLAT_POOL: FREEZE's 128 KB in the pool, not the 96 KB of RAM) */

const char *const PU_NAME[NUM_PU] = { "", "HIGH-PASS", "UNTANGLE", "TANGLE", "FREEZE", "STUTTER", "RATCHET", "HALF TIME",
    "DOUBLE TIME", "OCTAVE DOWN", "OCTAVE UP", "SCATTER", "REVERSE", "BLIP", "SQUELCH", "SPACE", "LOW-PASS", "SLIDE" };

/* the pool: the engine and the screen's canvas must fit the FM-1's RAM, with room for fm1-base's own */
typedef char engine_fits_the_pool[sizeof(Engine) <= 200u * 1024u ? 1 : -1];

#define LOOK 12                          /* ticks dealt ahead */
int engine_raw;                          /* (tools/render's measuring: 1 no leveller) */
#define TILT_T (-7.0f)                   /* the balance's aim: 1-4 kHz this many dB against 125-500 Hz (pink noise ~0, the rolls'
                                          * middle ~-4.5: measured over eighty rolls): darker than pink, the owner's ear */
#define TILT_MAX 9.0f                    /* (a harsh roll calmed by up to this) */
#define TILT_LIFT 3.0f                   /* (a dull one lifted by no more than this) */
#define LEV_RMS 0.085f                   /* the leveller's loudness: a little under Expectation Reality's 0.1, the drums on top */

/* each type's level, so they sit together at the same LEVEL (measured in tools/render: `render types`) */
/* (VOICES EACH, v2.1: a voice whose oscillator has HOLD a drone, the rest as VCA says) */
static inline int vca_of(const Engine *e, int v) { return e->nv == NSRC && (e->p->s[v].sflags & SX_HOLD) ? V_DRONE : e->p->vca; }

static const float TGAIN[NUM_TYPES] = { 0.39f, 0.58f, 0.46f, 0.46f, 0.62f, 2.42f, 1.17f, 2.58f, 0.70f, 0.58f, 0.60f, 0.52f, 1.25f, 0.86f, 3.1f, 0.55f, 0.62f,
                                         1.29f, 1.93f, 0.66f, 0.82f, 0.55f, 0.59f,   /* (v1.2's six, measured: tools/render types) */
                                         5.0f, 3.5f, 1.4f, 1.47f, 8.0f, 2.4f, 0.76f, 1.47f, 3.7f,
                                         0.41f, 0.79f, 1.45f, 2.0f };   /* (v2.1's engines) */   /* (v2.1's noises, measured; the sparse
                                                  * ones, CRACKLE and RAIN, held under their loudness: their pops never jump out) */

static inline int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static inline float from16(int16_t v) { return (float)v * (1.0f / 16384.0f); }
static inline int16_t to16(float x) { x = clampf(x, -1.99f, 1.99f); return (int16_t)(x * 16384.0f); }
static inline uint32_t xs(uint32_t *s) { uint32_t x = *s; x ^= x << 13; x ^= x >> 17; x ^= x << 5; return *s = x; }
static inline float noise_bi(uint32_t *s) { return (float)(int32_t)xs(s) * (1.0f / 2147483648.0f); }

/* FREEZE's (v2.1): the garden's own sound of the last ~3 seconds (the oscillators that aren't FREEZE, through their
 * envelopes), at half the rate, 16-bit: 128 KB, in the pool on the device */
#define FZ_N 65536
#define FZ_RATE (SR * 0.5f)
static int16_t fz_buf[FZ_N] PLAT_POOL;
static int fz_w; static float fz_acc; static int fz_half;

#include "space.h"
static Space spc PLAT_POOL;

/* the garden's register: the key's root between C3 and B3 (131-247 Hz), the first pair's notes from there and the
 * second's a third to a fifth above: low mids, layered, under the 2 kHz where Expectation Reality's hats live and
 * above its kick (LOW CUT keeps the garden off the floor) */
static int root_note(const Patch *p) { return 48 + p->key % 12; }

/* CLIPS: the playing clip's own patterns: its seed's salt, its busier or sparser */
static uint32_t cl_salt; static int8_t cl_dens;
#define MUTED(e, s) ((e)->mute[s] | (e)->cmute[s])   /* (yours, HOME's; or the clip's) */
#define EPSEED(p) ((p)->pseed ^ cl_salt)
static uint32_t sig_of(const Patch *p, int q)
{
    const SeqP *s = &p->q[q];
    uint32_t h = EPSEED(p) * 2654435761u ^ (uint32_t)q * 0x85EBCA6Bu;
    h ^= (uint32_t)s->gen << 3 ^ (uint32_t)s->len << 8 ^ (uint32_t)s->rate << 14 ^ (uint32_t)s->range << 18 ^ (uint32_t)s->density << 23;
    h ^= (uint32_t)(uint8_t)cl_dens * 0x165667B1u;
    h ^= (uint32_t)s->muts * 0xC2B2AE35u ^ (uint32_t)SCALES[p->scale % NUM_SCALES].n * 0x27D4EB2Fu;
    return h | 1u;
}
static PatSpec spec_of(const Patch *p, int q)
{
    const SeqP *s = &p->q[q];
    PatSpec ps = { s->gen, s->len, (uint8_t)clampi((int)s->density + cl_dens, 0, 100), s->rate, (uint8_t)seq_range(s->range, SCALES[p->scale % NUM_SCALES].n), p->scale,
                   (uint8_t)(p->pers == PERS_FIZZ) };   /* (FIZZ beside Expectation Reality's braindance: its kick on 1 and 3) */
    return ps;
}
static uint32_t pat_seed(const Patch *p, int q) { return EPSEED(p) ^ (uint32_t)(q + 1) * 0x9E3779B9u; }
static void pattern_make(Engine *e, int q)
{
    const Patch *p = e->p; PatSpec ps = spec_of(p, q); int sn = SCALES[p->scale % NUM_SCALES].n;
    pattern_write(&e->Q[q].pat, &ps, sn, pat_seed(p, q));
    for (uint32_t i = 0; i < p->q[q].muts; i++) pattern_mutate(&e->Q[q].pat, &ps, sn, pat_seed(p, q), i);
    e->Q[q].sig = sig_of(p, q);
}

/* the WAVETABLE's waves: eight, each at five widths (64 harmonics down to 4: the higher the note, the fewer), made once,
 * additively, at start (no file, no alias) */
#define WT_N 256
static int16_t WT[8][5][WT_N];
static float wt_amp(int w, int n)
{
    float fn = (float)n;
    switch (w) {
    case 0: return n == 1 ? 1.0f : 0.0f;                                  /* sine */
    case 1: return n == 1 ? 1.0f : n == 2 ? 0.35f : n == 3 ? 0.15f : 0.0f; /* soft */
    case 2: return n & 1 ? ((n >> 1) & 1 ? -1.0f : 1.0f) / (fn * fn) : 0.0f; /* triangle */
    case 3: return 1.0f / fn;                                             /* saw */
    case 4: return n & 1 ? 1.0f / fn : 0.0f;                              /* square */
    case 5: return (n == 1 ? 0.5f : 0.0f) + fm_expf(-(fn - 5.0f) * (fn - 5.0f) * 0.3f);   /* a vowel's formant, low */
    case 6: return (n == 1 ? 0.4f : 0.0f) + fm_expf(-(fn - 11.0f) * (fn - 11.0f) * 0.15f) * 0.8f;   /* higher, glassy */
    default: return 1.0f / fm_sqrtf(fn);                                  /* buzz: bright, every harmonic */
    }
}
static void wt_make(void)
{
    static int made; if (made) return; made = 1;
    static const int H[5] = { 64, 32, 16, 8, 4 };
    static float buf[WT_N];
    for (int w = 0; w < 8; w++) for (int l = 0; l < 5; l++) {
        float pk = 1e-6f;
        for (int i = 0; i < WT_N; i++) {
            float ph = (float)i / (float)WT_N, z = 0.0f;
            for (int n = 1; n <= H[l]; n++) { float a = wt_amp(w, n); if (a != 0.0f) z += a * sine_c(ph * (float)n); }
            buf[i] = z; if (fm_fabsf(z) > pk) pk = fm_fabsf(z);
        }
        for (int i = 0; i < WT_N; i++) WT[w][l][i] = (int16_t)(buf[i] / pk * 32000.0f);
    }
}

void engine_init(Engine *e, Patch *p)
{
    wt_make();
    memset(e, 0, sizeof *e);
    e->p = p;
    rng_seed(&e->rng, p->seed ^ 0xB0BBu);
    for (int s = 0; s < NSRC; s++) {
        Src *S = &e->S[s];
        S->noise = 0x1234567u * (uint32_t)(s + 1) | 1u; S->ent_r = 0x9E3779B9u * (uint32_t)(s + 1); S->note = S->note_t = 60; S->glide_k = 1;
        S->kr[0] = 1.0f; S->kr[1] = 1.189f; S->kr[2] = 1.498f; S->kr[3] = 1.782f;
        S->mute_g = 1; S->ks_len = 100; S->ks_gl = 1; S->l_lvl = 1;
        S->dp.len = 2.5f + 1.3f * (float)s; S->dt.len = 4.0f + 2.1f * (float)s;
        S->dl.len = 7.0f + 2.3f * (float)s; S->dn.len = 5.0f + 1.9f * (float)s;   /* (each its own pace: they never move together) */
        S->ev_g = S->ev_t = 1.0f;
    }
    for (int q = 0; q < NSEQ; q++) pattern_make(e, q);
    e->bpm = (float)(p->tempo + 40); e->rate = e->bpm * ((float)TPB / 60.0f) / SR;
    e->gov = 1.0f; e->lev_g = e->lev_gc = 1.0f; e->duck_g = 1.0f; e->midi_ch = 0; e->cur_q = 255;
    for (int s = 0; s < NSRC; s++) {
        Src *S = &e->S[s]; S->ws_q = 255; S->wsg = 1.0f; S->vgs = 1.0f; S->agm = 1.0f;
        for (int i = 0; i < 16; i++) S->sc_y[i] = S->sc_yo[i] = sine_c((float)i / 16.0f);   /* (SCANNED at rest: a sine) */
        S->lz[0] = 1.0f; S->lz[1] = 1.0f; S->lz[2] = 20.0f;
        for (int g = 0; g < 4; g++) { S->gw[g] = 0.25f * (float)g; S->gra[g] = 1.0f; }
        for (int k = 0; k < 5; k++) S->grs[k] = 1.0f;
        for (int k = 0; k < 4; k++) S->md_r[k] = (float)(k + 1);
    }
    for (int i = 0; i < NCAB; i++) e->cw[i].len = 3.0f + 1.7f * (float)i;
    e->df.len = 5.0f; e->dres.len = 6.3f; e->ddec.len = 8.1f; e->dfdec.len = 4.7f; for (int k = 0; k < 3; k++) { e->dfx[k].len = 9.0f + 3.1f * (float)k; e->fx_dr[k] = 1.0f; }
    e->ev_sec = -1; e->lpq = 1.0f; e->nv = 1;
    for (int v = 0; v < NSRC; v++) { e->V[v].lpf = 0.3f; e->V[v].hpf = 0.003f; }
    for (int c = 0; c < 4; c++) svf_set(&e->lc[c], 120.0f, c & 1 ? 1.31f : 0.54f);   /* (LOW CUT: 24 dB an octave, two stages) */
    e->lc_hz = 120.0f; e->cmp_g = 1.0f; e->dr_mk = 1.0f; e->cm_mk = e->cm_gr = 1.0f; e->ch_dg = 0.35f;
    space_init(&spc);
    e->clip_seed = p->seed + 1u; e->clip_next = -1;   /* (CLIPS: started over at the first block) */
}

void engine_overload(Engine *e) { e->shed++; }
void engine_block_end(Engine *e) { e->dcur ^= 1; }

void engine_key(Engine *e, int on, int deg, int vel)
{
    uint32_t w = e->kq_w;
    if (w - e->kq_r >= 16u) return;
    e->kq[w & 15u] = (uint32_t)(on ? 1 : 0) | ((uint32_t)clampi(deg + 64, 0, 255) << 1) | (uint32_t)clampi(vel, 1, 127) << 16;
    e->kq_w = w + 1u;
}

static void midi_off_all(Engine *e)
{
    if (!e->midi) return;
    for (int c = 0; c < 4; c++) if (e->mo_left[c]) { e->midi(0x08u | (0x80u | (uint32_t)((e->midi_ch + c) & 15)) << 8 | (uint32_t)e->mo_note[c] << 16); e->mo_left[c] = 0; }
}

void engine_all_off(Engine *e)
{
    for (int v = 0; v < NSRC; v++) { Voice *V = &e->V[v]; if (V->stage && vca_of(e, v) != V_DRONE) V->stage = 3; V->off_on = 0; }   /* (a drone sounds
                                                  * on, stopped) */
    e->nq = 0;
    midi_off_all(e);
}

void engine_hear(Engine *e, int note, int vel)
{
    if (vel <= 0) return;
    e->er_notes++; e->er_act += 1.0f;
    if (note == 36 || note == 35) { e->er_kick_vel = (float)vel / 127.0f; e->er_kick++; }   /* (its kick, Expectation Reality's NOTES OUT) */
    else if (note == 38 || note == 40) e->er_snare++;                                      /* (its snare) */
}

float engine_seq_pos(const Engine *e, int q) { const SeqS *Q = &e->Q[q]; return Q->pat.len ? (float)((Q->pos % Q->pat.len + Q->pat.len) % Q->pat.len) / (float)Q->pat.len : 0.0f; }

/* ------------------------------------------------------------------ MIDI out: notes on four channels, as After Images
 * sends its layers, so Expectation Reality hears the garden as it hears After Images: the key's root each bar on the
 * first (its GROUND: FOLLOW takes the key from it, the kick leans into it), the first sequencer's notes on the second,
 * the second's on the third (its LIGHT: the perc answers it) */
static void midi_note(Engine *e, int c, int note, int vel, int blocks)
{
    if (!e->midi || !e->midi_on) return;
    uint32_t ch = (uint32_t)((e->midi_ch + c) & 15);
    if (e->mo_left[c]) e->midi(0x08u | (0x80u | ch) << 8 | (uint32_t)e->mo_note[c] << 16);
    note = clampi(note, 0, 127);
    e->midi(0x09u | (0x90u | ch) << 8 | (uint32_t)note << 16 | (uint32_t)clampi(vel, 1, 127) << 24);
    e->mo_note[c] = (uint8_t)note; e->mo_left[c] = blocks < 1 ? 1 : blocks;
}

/* ------------------------------------------------------------------ the sequencers */

static void push_ev(Engine *e, uint32_t tick, float sub, int src, int deg, int vel, int gate, int flags)
{
    if (e->nq >= EVQ) return;
    Ev *v = &e->q[e->nq++];
    v->tick = tick; v->sub = sub; v->src = (uint8_t)src; v->deg = (int8_t)clampi(deg, -40, 60); v->vel = (uint8_t)clampi(vel, 1, 127);
    v->gate = (uint16_t)clampi(gate, 1, 4000); v->flags = (uint8_t)flags; v->qv = 0; v->q = e->cur_q;
}

/* a step's note given to the sequencer's two oscillators (dealt at random), as its VOICING says (a hidden modulator
 * always follows every note, so its FM keeps to its partner's pitch) */
static void voice_note(Engine *e, int q, uint32_t t, float sub, int deg, int vel, int gate, int flags, int step_i, uint32_t tps)
{
    const Patch *p = e->p; const SeqP *sp = &p->q[q]; SeqS *Q = &e->Q[q];
    e->cur_q = (uint8_t)q;                       /* (its events marked as this sequencer's) */
    int a = sp->to[0] % NSRC, b = sp->to[1] % NSRC, bh = p->s[b].level == 0, ah = p->s[a].level == 0;
    int to_a = 1, to_b = 1, deg_b = deg; uint32_t tb = t;
    switch (sp->voicing) {
    case VO_HOCKET: to_a = !(Q->count & 1u); to_b = !to_a; break;
    case VO_HARMONY: deg_b = deg + sp->interval; break;
    case VO_DRONE: to_b = step_i == 0; deg_b = 0; if (to_b) gate = (int)(tps * (uint32_t)Q->pat.len); break;
    case VO_CANON: tb = t + (uint32_t)sp->interval * tps; break;
    case VO_SPLIT: to_a = deg < seq_range(sp->range, SCALES[p->scale % NUM_SCALES].n) / 2; to_b = !to_a; break;
    default: break;
    }
    if (bh) { to_b = 1; deg_b = deg; tb = t; }      /* (a hidden modulator: every note, with its carrier) */
    if (ah) { to_a = 1; }
    const int al = p->algo < NUM_ALGOS ? p->algo : 0;
    if (al) {                                    /* ALGORITHM: a note to a modulator goes to the carrier it feeds (which brings
                                                  * its modulators with it, start_note); one oscillator, one note at a time */
        a = algo_root(al, a); b = algo_root(al, b);
        if (a == b && tb == t) { if (!to_a) { to_a = 1; deg = deg_b; } to_b = 0; }
    }
    if (sp->voicing == VO_RANDOM) {             /* RANDOM: the note to one of the four, any that's heard, a new one each time */
        int cand[NSRC], nc = 0;
        for (int s = 0; s < NSRC; s++) if (p->s[s].level > 0 && !MUTED(e, s) && !algo_is_mod(al, s)) cand[nc++] = s;
        if (nc) { a = cand[rng_int(&e->rng, nc)]; to_a = 1; to_b = 0; }
    }
    if (sp->voicing == VO_CYCLE) {              /* CYCLE: each note to the next heard oscillator, A B C D in turn */
        int cand[NSRC], nc = 0;
        for (int s = 0; s < NSRC; s++) if (p->s[s].level > 0 && !MUTED(e, s) && !algo_is_mod(al, s)) cand[nc++] = s;
        if (nc) { a = cand[Q->cyc++ % nc]; to_a = 1; to_b = 0; }
    }
    int n0 = e->nq;
    if (sp->voicing == VO_WSEQ) {               /* WAVE SEQ: the note to every heard oscillator; a spotlight then steps through
                                                  * them within it (control_src) */
        int any = 0;
        for (int s = 0; s < NSRC; s++) if (p->s[s].level > 0 && !MUTED(e, s) && !algo_is_mod(al, s)) { push_ev(e, t, sub, s, deg, vel, gate, flags); any = 1; }
        if (any) to_a = to_b = 0;
    }
    if (to_a) push_ev(e, t, sub, a, deg, vel, gate, flags);
    if (to_b) push_ev(e, tb, sub, b, deg_b, vel, gate, flags);
    if (e->nq > n0) {                            /* (the first of them carries the melody, for SEQ 1 / SEQ 2: where the note
                                                  * sits in the sequencer's range, -1 bottom .. 1 top) */
        int rg = seq_range(sp->range, SCALES[p->scale % NUM_SCALES].n) - 1; if (rg < 1) rg = 1;
        Ev *v = &e->q[n0]; v->flags |= (uint8_t)(EF_Q1 << q);
        v->qv = (int8_t)clampi((int)((float)(deg - sp->root - Q->shift) * 200.0f / (float)rg) - 100, -100, 100);
    }
    e->cur_q = 255;
}

static float gate_ticks(int g, uint32_t tps)
{
    if (g >= GATE_HOLD) return (float)tps * 4.0f;   /* (held: till the next note retakes it, or four steps) */
    return (float)tps * (float)g / 8.0f;
}

/* a sequencer's step as it plays now, in ticks: its RATE, moved by an LFO's or a lane's RATE (the knob's next settings,
 * up to three either way, slower to the left), HALF or DOUBLE time (a black key, BREAKS) */
static uint32_t step_tps(const Engine *e, int q)
{
    const SeqS *Q = &e->Q[q];
    uint32_t tps = RATE_TICKS[Q->pat.rate % NUM_RATES];
    if (e->l_rate[q] > 0.5f || e->l_rate[q] < -0.5f) {
        int at = 0; while (at < NUM_RATES && RATE_ORD[at] != Q->pat.rate % NUM_RATES) at++;
        at = clampi(at + (int)fm_floorf(e->l_rate[q] + 0.5f), 0, NUM_RATES - 1);
        tps = RATE_TICKS[RATE_ORD[at]];
    }
    if (e->pu_eff == PU_HALF) tps *= 2u; else if (e->pu_eff == PU_DOUBLE) tps = tps / 2u < 6u ? 6u : tps / 2u;
    if (e->clip_rate < 0) tps *= 2u; else if (e->clip_rate > 0) tps = tps / 2u < 6u ? 6u : tps / 2u;   /* (a clip's HALF, its FILL) */
    return tps;
}

/* ARRANGE (v1.5): the cycle in eight parts: GROOVE (two: the bass alone, the filter down), BUILD (two: both, the filter
 * opening), FULL (two: open, a little busier), BREAK (one: the bass out), RISE (one: both, the filter and the busyness
 * climbing into the next cycle). The bass: the sequencer on a BASSLINE, else the one on the lower oscillators */
static int arr_part(const Patch *p, uint32_t t, float *frac)
{
    uint32_t cyc = (uint32_t)(4 * TPB) * (16u << (p->arr - 1)), at = t % cyc;
    uint32_t part = at * 8u / cyc;
    if (frac) *frac = (float)(at - part * (cyc / 8u)) / (float)(cyc / 8u);
    return (int)part;
}
static int bass_seq(const Patch *p)
{
    if (p->q[1].gen == G_BASS && p->q[0].gen != G_BASS) return 1;
    if (p->q[0].gen == G_BASS) return 0;
    int o0 = p->s[p->q[0].to[0] % NSRC].octave + p->s[p->q[0].to[1] % NSRC].octave, o1 = p->s[p->q[1].to[0] % NSRC].octave + p->s[p->q[1].to[1] % NSRC].octave;
    return o1 < o0;
}
/* whether a sequencer rests at a tick: ARRANGE's sections, or TAKE TURNS (each its own window, the first sequencer first;
 * not while a section has one of them out: the other plays on alone). A rest only skips the notes: the pattern runs on */
static int seq_rests(const Patch *p, int q, uint32_t t)
{
    int out[NSEQ] = { 0, 0 };
    if (p->arr && p->arr < NUM_ARR && !(p->ext[0] & EXT_CLIPS)) {
        int part = arr_part(p, t, 0), bq = bass_seq(p);
        if (part < 2) out[!bq] = 1;
        else if (part == 6) out[bq] = 1;
    }
    if (out[0] || out[1]) return out[q];
    if (p->cr && p->cr < NUM_CR) {
        uint32_t span = (uint32_t)(2 * TPB) << (p->cr - 1);
        return (int)((t / span) & 1u) != q;
    }
    return 0;
}


/* ------------------------------------------------------------------ CLIPS (v2.1, the owner's)
 * Sixteen parts of one track, the instrument the same: each the patterns written anew from the sequencers' own settings
 * (a seed of its own: MAIN the patch's own), busier or sparser, the B parts a fourth up, a FILL twice as fast for a bar,
 * HALF half as fast; and which oscillators play (GROOVE the low sequencer's and the bed, SOLO the other's, BREAK the
 * low one out, OUTRO one voice and the bed). Nothing stored: each clip made from the patch the same every time */
enum { CM_ALL, CM_GROOVE, CM_SOLO, CM_BREAK, CM_OUTRO };
static const struct { uint8_t salt; int8_t dens, act; uint8_t mask, fill; int8_t root, rate; } CLIP[NCLIP] = {
    { 0, -25, -10, CM_GROOVE, 0, 0, 0 },   /* INTRO */      { 0, 0, 0, CM_ALL, 0, 0, 0 },       /* MAIN */
    { 1, 0, 0, CM_ALL, 0, 0, 0 },          /* MAIN 2 */     { 2, 5, 5, CM_ALL, 0, 0, 0 },       /* MAIN 3 */
    { 0, 15, 15, CM_ALL, 0, 0, 0 },        /* BUILD */      { 1, 20, 20, CM_ALL, 0, 0, 0 },     /* PEAK */
    { 3, 0, 0, CM_ALL, 0, 3, 0 },          /* B */          { 4, 5, 5, CM_ALL, 0, 3, 0 },       /* B 2 */
    { 3, -20, -10, CM_BREAK, 0, 3, 0 },    /* BREAK */      { 5, 25, 25, CM_ALL, 1, 0, 1 },     /* FILL */
    { 0, 0, 0, CM_ALL, 0, 0, -1 },         /* HALF */       { 2, 0, 0, CM_SOLO, 0, 0, 0 },      /* SOLO */
    { 1, 0, 0, CM_GROOVE, 0, 0, 0 },       /* GROOVE */     { 6, -5, 0, CM_ALL, 0, 3, 0 },      /* B 3 */
    { 7, 25, 25, CM_ALL, 1, 3, 1 },        /* FILL 2 */     { 0, -30, -15, CM_OUTRO, 0, 0, 0 }, /* OUTRO */
};
const char *const CLIP_NAME[NCLIP] = { "INTRO", "MAIN", "MAIN 2", "MAIN 3", "BUILD", "PEAK", "B", "B 2", "BREAK", "FILL",
                                       "HALF", "SOLO", "GROOVE", "B 3", "FILL 2", "OUTRO" };
/* ARRANGE's way through them, round again from MAIN */
static const uint8_t CLIP_ORD[] = { 0, 1, 2, 4, 5, 8, 6, 7, 9, 5, 3, 12, 11, 10, 13, 14, 1, 15 };
#define NORD (int)(sizeof CLIP_ORD / sizeof CLIP_ORD[0])

static int clip_arr_on(const Engine *e) { const Patch *p = e->p; return (p->ext[0] & EXT_CLIPS) && ((p->arr && p->arr < NUM_ARR) || e->arr_latch); }
static uint32_t clip_len(const Patch *p, int k)   /* (ticks: ARRANGE's 16, 32, 64 bars: 4, 8, 16 a clip; OFF 4; a FILL a quarter) */
{
    uint32_t bars = p->arr && p->arr < NUM_ARR ? 2u << p->arr : 4u;
    if (CLIP[k].fill) bars = bars / 4u ? bars / 4u : 1u;
    return bars * (uint32_t)(4 * TPB);
}
static int clip_var_of(const Patch *p, int k) { return (p->ext[1 + (k & 15) / 2] >> ((k & 1) * 4)) & 15; }   /* (its re-rolls) */
static void clip_apply(Engine *e, int k)
{
    const Patch *p = e->p; k = (k % NCLIP + NCLIP) % NCLIP;
    e->clip = k; e->clip_var = (uint8_t)clip_var_of(p, k);
    {   uint32_t sl = (uint32_t)CLIP[k].salt + 16u * e->clip_var;   /* (re-rolled: a seed of its own again) */
        cl_salt = sl ? sl * 0x9E3779B1u : 0u; }
    cl_dens = CLIP[k].dens; e->clip_act = (float)CLIP[k].act * 0.01f; e->clip_root = CLIP[k].root; e->clip_rate = CLIP[k].rate;
    int bq = bass_seq(p), low = 0, lead = 0, bed = 0, heard = 0;
    for (int i = 0; i < 2; i++) { low |= 1 << (p->q[bq].to[i] % NSRC); lead |= 1 << (p->q[!bq].to[i] % NSRC); }
    for (int s = 0; s < NSRC; s++) { if (p->s[s].sflags & SX_HOLD) bed |= 1 << s; if (p->s[s].level) heard |= 1 << s; }
    int m = 15;
    switch (CLIP[k].mask) {
    case CM_GROOVE: m = low | bed; break;
    case CM_SOLO: m = lead | bed; break;
    case CM_BREAK: m = (15 & ~low) | bed; break;
    case CM_OUTRO: m = (1 << (p->q[!bq].to[0] % NSRC)) | bed; break;
    default: break;
    }
    if (!(m & heard & ~bed)) m = 15;             /* (never only the bed, or nothing) */
    for (int s = 0; s < NSRC; s++) e->cmute[s] = (uint8_t)!(m >> s & 1);
}
void engine_clip(Engine *e, int k) { if (k >= 0 && k < NCLIP) e->clip_next = k; }
void engine_clip_arrange(Engine *e, int k, int on) { engine_clip(e, k); e->arr_latch = (uint8_t)(on != 0); }
/* each block: a new patch starts its clips over; a clip's end: the one picked, else ARRANGE's next, else the same again */
static void clip_step(Engine *e)
{
    const Patch *p = e->p;
    if (p->seed != e->clip_seed || e->tick < e->clip_t0) {
        e->clip_seed = p->seed; e->clip_next = -1; e->clip_ord = 0;
        e->clip_t0 = e->tick / (uint32_t)(4 * TPB) * (uint32_t)(4 * TPB);
        clip_apply(e, clip_arr_on(e) ? CLIP_ORD[0] : 1);
        return;
    }
    if (clip_var_of(p, e->clip) != e->clip_var) clip_apply(e, e->clip);   /* (the playing one re-rolled: its new patterns at once) */
    if (e->tick - e->clip_t0 < clip_len(p, e->clip)) return;
    e->clip_t0 += clip_len(p, e->clip);
    int k = e->clip;
    if (e->clip_next >= 0) {
        k = e->clip_next; e->clip_next = -1;
        for (int i = 0; i < NORD; i++) if (CLIP_ORD[i] == k) { e->clip_ord = i; break; }   /* (ARRANGE carries on from it) */
    } else if (clip_arr_on(e)) { e->clip_ord = e->clip_ord + 1 >= NORD ? 1 : e->clip_ord + 1; k = CLIP_ORD[e->clip_ord]; }
    clip_apply(e, k);
}

static void deal_step(Engine *e, int q, uint32_t t, uint32_t tps_i)
{
    if (seq_rests(e->p, q, t)) return;
    Patch *p = e->p; SeqS *Q = &e->Q[q]; const SeqP *sp = &p->q[q];
    int len = Q->pat.len ? Q->pat.len : 16;
    float tps = (float)tps_i;                    /* (the step as it plays: its rolls and gates fit it) */
    int pu = e->pu_eff;
    int i = (Q->pos % len + len) % len;
    if (pu == PU_FREEZE) i = (e->frozen_pos[q] % len + len) % len;
    const Step *st = &Q->pat.s[i];
    float E = (float)p->evolve * 0.01f, C = (float)p->chaos * 0.01f, W = (float)p->chaos * 0.003f, L = (float)p->link * 0.01f;   /* (CHAOS
                                                  * loosens the time a little too) */
    Q->lane_t = (float)st->mod / 127.5f - 1.0f;
    /* the loop's end: EVOLVE's rewrites (kept: SAVE keeps how far it got), and past 60 the pair wandering a degree */
    if (i == 0 && Q->count > 0 && pu != PU_FREEZE) {
        if (E > 0.0f && rng_chance(&e->rng, E * 0.9f) && p->q[q].muts < 999u) {
            PatSpec ps = spec_of(p, q); int sn = SCALES[p->scale % NUM_SCALES].n;
            pattern_mutate(&Q->pat, &ps, sn, pat_seed(p, q), p->q[q].muts);
            p->q[q].muts++; Q->sig = sig_of(p, q); e->mutated++;
        }
        if (E > 0.6f && rng_chance(&e->rng, (E - 0.6f) * 0.6f)) Q->shift = (int8_t)clampi(Q->shift + (Q->shift > 1 ? -1 : Q->shift < -1 ? 1 : (rng_chance(&e->rng, 0.5f) ? 1 : -1)), -3, 3);
        else if (E <= 0.6f) Q->shift = 0;
    }
    Q->count++;
    /* does it play: ACTIVITY's threshold, its chance (EVOLVE past 25), the mutes */
    int plays = st->lvl && st->lvl >= Q->thr;
    if (plays && st->prob < 100 && E >= 0.25f && !rng_chance(&e->rng, (float)st->prob * 0.01f)) plays = 0;
    int stut = pu == PU_STUTTER || pu == PU_RATCHET;
    if (!plays && !stut) return;
    int deg = plays ? st->deg : Q->last_deg, vel = plays ? st->vel : 70, gate = st->gate ? st->gate : 4, rat = st->rat ? st->rat : 1, flags = st->flags & (SF_SLIDE | SF_ACCENT);
    /* CHAOS: rolls, skips, octave throws, a step played again, a note from anywhere in the scale */
    int sn = SCALES[p->scale % NUM_SCALES].n;
    if (C > 0.0f) {
        if (rng_chance(&e->rng, C * 0.14f)) return;
        if (rng_chance(&e->rng, C * 0.06f)) rat = 2;   /* (rolls rare and short: fast trills, the owner's, annoying) */
        if (rng_chance(&e->rng, C * 0.1f)) deg += rng_chance(&e->rng, 0.5f) ? sn : -sn;
        if (rng_chance(&e->rng, C * 0.1f)) deg = Q->last_deg;
        if (rng_chance(&e->rng, C * 0.07f)) deg = rng_int(&e->rng, seq_range(sp->range, sn));
    }
    if (pu == PU_SCATTER) deg = rng_int(&e->rng, seq_range(sp->range, sn) + sn) - sn / 2;
    if (pu == PU_OCTDN) deg -= sn; else if (pu == PU_OCTUP) deg += sn;   /* (the black keys' octaves) */
    if (pu == PU_SLIDE) flags |= SF_SLIDE;      /* (every note sliding into the next: a 303's) */
    if (pu == PU_STUTTER) rat = 2; else if (pu == PU_RATCHET) rat = 4;
    if (Q->poke) { Q->poke = 0; if (rng_chance(&e->rng, 0.25f * L * L)) rat = rat < 2 ? 2 : rat; }   /* (Expectation Reality's snare:
                                                  * now and then a note doubled, no longer a roll on most of them) */
    Q->last_deg = deg;
    int full = deg + sp->root + Q->shift + e->clip_root + prog_off(p, t);   /* (PROGRESSION: the chord playing at the step's time) */
    /* WARP: the time loosened, the velocity varied; SWING: the off-beat sixteenths (or eighths) late */
    float off = 0.0f;
    if ((tps_i == 24u || tps_i == 48u) && (t / tps_i) & 1u) off += clampf((float)p->swing * 0.01f + e->l_swing, 0.0f, 1.0f) * 0.33f * (float)tps_i;
    if (W > 0) { off += rng_bi(&e->rng) * W * 0.12f * tps; vel = clampi(vel + (int)(rng_bi(&e->rng) * W * 30.0f), 8, 127); }
    if (p->dyn) {                                /* DYNAMICS: the downbeats leaning in, the off-steps lighter (a groove), a slow
                                                  * swell and ebb over two bars (phrases), and each step its own touch (fixed
                                                  * for the step, so the line repeats as played) plus a breath of chance */
        float D = (float)p->dyn * 0.01f;
        uint32_t h = ((uint32_t)i * 2246822519u) ^ (EPSEED(p) * 3266489917u + (uint32_t)q * 668265263u); h ^= h >> 13; h *= 2654435761u; h ^= h >> 16;
        float fixed = (float)(h & 1023u) * (1.0f / 511.5f) - 1.0f;
        float metric = (i & 3) == 0 ? 1.0f : (i & 1) ? -0.7f : 0.1f;
        float swell = sine_c((float)(t % 768u) * (1.0f / 768.0f) + (float)q * 0.37f);
        float dv = D * (0.13f * metric + 0.16f * fixed + 0.12f * swell + 0.05f * rng_bi(&e->rng));
        vel = clampi(vel + (int)(dv * 127.0f), 10, 127);
    }
    if (off < 0) off = 0;
    uint32_t t0 = t + (uint32_t)off; float sub = off - fm_floorf(off);
    /* ACCENT and SLIDE (the sequencer's, beside its type's own: a 303's): which steps, fixed for the step, so the line
     * repeats as written; a sliding step held over into the next, which glides in */
    if (plays && (sp->accent | sp->slide || e->l_acc[q] > 0.0f)) {
        uint32_t h = ((uint32_t)i * 2654435761u) ^ (EPSEED(p) * 40503u + (uint32_t)q * 977u); h ^= h >> 15; h *= 2246822519u; h ^= h >> 13;
        if ((int)(h % 100u) < sp->accent + (int)(e->l_acc[q] * 100.0f)) flags |= SF_ACCENT;
        if ((int)((h >> 8) % 100u) < sp->slide) flags |= SF_SLIDE;
    }
    float gt = gate_ticks(gate, (uint32_t)tps);
    if (e->l_gate[q] != 0.0f) gt = fm_maxf(1.0f, gt * fm_exp2f(e->l_gate[q]));   /* (an LFO's or a lane's GATE) */
    if (flags & SF_SLIDE) gt = fm_maxf(gt, tps * 1.1f + 1.0f);   /* (held over the next step's start: it ties on) */
    /* (LEGATO, a Bass Station's single trigger, the owner's: a note ties on only where the last is still held, its gate
     * long enough to reach it, or a SLIDE step's; otherwise each note its own attack. The notes' gates are their own:
     * held on into every next step, a busy lead was one endless gliding tone) */
    if (rat > 1) {                              /* rolled: the step's notes evenly across it, each a little softer */
        float dt = tps / (float)rat;
        for (int k = 0; k < rat; k++) {
            float at = off + dt * (float)k; uint32_t tk = t + (uint32_t)at;
            voice_note(e, q, tk, at - fm_floorf(at), full, vel - 10 * k, (int)fm_maxf(1.0f, dt * 0.7f), 0, i, (uint32_t)tps);
        }
    } else voice_note(e, q, t0, sub, full, vel, (int)fm_maxf(1.0f, gt), flags, i, (uint32_t)tps);
    if (e->midi_on) {                           /* (the pair's notes out: on its channel, Expectation Reality's ears) */
        const Scale *sc = &SCALES[p->scale % NUM_SCALES];
        int note = root_note(p) + deg_note(sc, 0, full) + 12 * p->s[sp->to[0] % NSRC].octave;
        midi_note(e, 1 + q, note, vel, (int)(gt / (e->rate * (float)BLKN)) + 1);
    }
}

/* the patch waiting for the phrase's end, switched in at `at`: the sequencers from their first steps, the time unbroken.
 * REC's carry the macros and MOTION as they are then (they're yours) */
static void patch_switch(Engine *e, uint32_t at)
{
    Patch *p = e->p;
    if (e->pend_carry) {
        e->pend.mood = p->mood; e->pend.activity = p->activity; e->pend.evolve = p->evolve; e->pend.drift = p->drift;
        e->pend.link = p->link; e->pend.tangle = p->tangle; e->pend.flow = p->flow; e->pend.chaos = p->chaos;
    }
    *p = e->pend;
    for (int q = 0; q < NSEQ; q++) {
        pattern_make(e, q);
        uint32_t tps = RATE_TICKS[e->Q[q].pat.rate % NUM_RATES];
        e->Q[q].next_tick = (at + tps - 1u) / tps * tps; e->Q[q].pos = 0; e->Q[q].shift = 0;
    }
    e->pend_on = 0; e->swaps++;
}

/* ------------------------------------------------------------------ a block: control */
void engine_block_begin(Engine *e, int nsub)
{
    Patch *p = e->p;
    int n = nsub * BLK; if (n > BLKN) n = BLKN;
    e->nblk = n;
    float bpm = e->ext_bpm > 20.0f ? e->ext_bpm : (float)(p->tempo + 40);
    e->bpm = bpm;
    float r = bpm * ((float)TPB / 60.0f) / SR;
    if (e->beat_adj != 0.0f) {                  /* following a clock: our beat walked onto the leader's (Expectation Reality's way) */
        float take = clampf(e->beat_adj * 0.08f, -0.05f, 0.05f);
        e->beat_adj -= take; r += take * (float)TPB / (float)n;
        if (r < 0.0005f) r = 0.0005f;
    }
    e->rate = r;
    if (e->shed != e->shed_seen) { e->shed_seen = e->shed; e->gov = fm_maxf(0.3f, e->gov * 0.8f); }
    if (e->sync_req) {
        e->sync_req = 0; e->tick = 0; e->frac = 0; e->clk_tick = 0; e->last_bar = 0;
        for (int q = 0; q < NSEQ; q++) { e->Q[q].next_tick = 0; e->Q[q].pos = 0; e->Q[q].count = 0; }
        e->nq = 0;
    }
    if (e->pend_on && !e->playing) patch_switch(e, e->tick);   /* (stopped: at once) */
    /* the keys: every oscillator to the key's note (each at its own octave and ratio), the envelope opened and held
     * while a key is down */
    while (e->kq_r != e->kq_w) {
        uint32_t k = e->kq[e->kq_r & 15u]; e->kq_r++;
        int on = (int)(k & 1u), deg = (int)(k >> 1 & 0xFFu) - 64, vel = (int)(k >> 16 & 127u);
        if (on) { e->keys_down++; for (int s = 0; s < NSRC; s++) push_ev(e, e->tick, e->frac, s, deg, vel, 4000, 0); }
        else if (e->keys_down > 0 && --e->keys_down == 0)
            for (int v = 0; v < NSRC; v++) { Voice *V = &e->V[v]; V->off_tick = e->tick; V->off_on = 1; if (V->stage && V->stage < 3 && vca_of(e, v) != V_DRONE) V->stage = 3; }
    }
    clip_step(e);                                /* CLIPS: the one playing, its patterns below */
    /* a pattern's settings changed (a knob, REC, a saved patch): written anew; a new rate stepping on from the grid */
    for (int q = 0; q < NSEQ; q++) {
        SeqS *Q = &e->Q[q];
        if (sig_of(p, q) != Q->sig) {
            uint8_t old_rate = Q->pat.rate;
            pattern_make(e, q);
            if (Q->pat.rate != old_rate) { uint32_t tps = RATE_TICKS[Q->pat.rate % NUM_RATES]; Q->next_tick = (e->tick + LOOK + tps - 1u) / tps * tps; }
        }
        /* ACTIVITY: the threshold a step's level must reach (0: each pattern's strongest; 50: as written; 100: every
         * ghost); never past the pattern's strongest, so something always plays */
        float A = clamp01((float)p->activity * 0.01f + e->l_act[q]);   /* (and an LFO's or a lane's BUSY) */
        int thr = A < 0.5f ? (int)(205.0f - 109.0f * A * 2.0f) : (int)(96.0f - 95.0f * (A - 0.5f) * 2.0f), mx = 1;
        for (int i = 0; i < Q->pat.len; i++) if (Q->pat.s[i].lvl > mx) mx = Q->pat.s[i].lvl;
        Q->thr = (uint8_t)clampi(thr < mx ? thr : mx, 1, 255);
    }
    float dt = (float)n / SR;
    e->er_act *= fm_expf(-dt / 1.5f);
    for (int c = 0; c < 4; c++) if (e->mo_left[c] && --e->mo_left[c] == 0 && e->midi) e->midi(0x08u | (0x80u | (uint32_t)((e->midi_ch + c) & 15)) << 8 | (uint32_t)e->mo_note[c] << 16);
    /* Expectation Reality heard: its kick dips the garden (LINK), its snare rolls the next note */
    if (e->er_kick != e->er_kick_seen) { e->er_kick_seen = e->er_kick; e->duck = fm_maxf(e->duck, 0.5f + 0.5f * e->er_kick_vel); }
    if (e->er_snare != e->er_snare_seen) { e->er_snare_seen = e->er_snare; if (rng_chance(&e->rng, (float)p->link * 0.01f)) e->Q[rng_int(&e->rng, NSEQ)].poke = 1; }
    float span = r * (float)n, endf = e->frac + span;
    uint32_t end = e->tick + (uint32_t)endf;
    {   /* BREAKS: on a beat now and then (more as it turns up), a performance effect throws itself in for a beat, two or
         * four, as if a black key were pressed (the one you hold wins) */
        int bt = (int)(e->tick / TPB);
        if (bt != e->brk_beat) {
            e->brk_beat = bt;
            if (e->pu_auto) { if ((e->brk_left -= 1.0f) <= 0.0f) e->pu_auto = 0; }
            else if (e->playing && p->brk && rng_chance(&e->rng, (float)p->brk * 0.01f * 0.18f)) {
                static const uint8_t BK[8] = { PU_FREEZE, PU_STUTTER, PU_HALF, PU_DOUBLE, PU_SCATTER, PU_LPF, PU_HPF, PU_OCTUP };
                static const uint8_t BL[4] = { 1, 2, 2, 4 };
                e->pu_auto = BK[rng_int(&e->rng, 8)]; e->brk_left = (float)BL[rng_int(&e->rng, 4)];
            }
        }
        if (!p->brk || !e->playing) e->pu_auto = 0;
        e->pu_eff = e->pu ? e->pu : e->pu_auto;
    }
    if (e->pu_eff != PU_FREEZE) for (int q = 0; q < NSEQ; q++) e->frozen_pos[q] = e->Q[q].pos > 0 ? e->Q[q].pos - 1 : 0;   /* (FREEZE: the step
                                                  * playing as it was pressed, again and again) */
    if (e->playing) {
        /* the bars: the key's root out on the first channel, each bar (Expectation Reality's FOLLOW) */
        while (e->last_bar * BAR + BAR <= end) { e->last_bar++; midi_note(e, 0, 36 + p->key, 90, (int)((float)TPB / (e->rate * (float)BLKN))); }
        /* a patch waiting for the phrase's end, the end in reach: the old dealt up to it, then the new */
        if (e->pend_on && (int32_t)(e->pend_at - (uint32_t)LOOK - end) <= 0) {
            for (int q = 0; q < NSEQ; q++) {
                SeqS *Q = &e->Q[q]; uint32_t tps = step_tps(e, q); int guard = 0;
                while ((int32_t)(Q->next_tick - e->pend_at) < 0 && guard++ < 16) { deal_step(e, q, Q->next_tick, tps); Q->next_tick += tps; Q->pos++; }
            }
            patch_switch(e, e->pend_at);
        }
        for (int q = 0; q < NSEQ; q++) {
            SeqS *Q = &e->Q[q];
            uint32_t tps = step_tps(e, q);
            if (tps != Q->eff_tps) {             /* (a new speed, and back: the next step onto its grid, so the sequencer comes
                                                  * back in time with the bar, and Expectation Reality, not a fraction off) */
                Q->next_tick = (Q->next_tick + tps - 1u) / tps * tps; Q->eff_tps = tps;
            }
            int guard = 0;
            while ((int32_t)(Q->next_tick - (uint32_t)LOOK - end) <= 0 && guard++ < 16) {
                deal_step(e, q, Q->next_tick, tps);
                Q->next_tick += tps;
                Q->pos += e->pu_eff == PU_REVERSE ? -1 : 1;
                if (Q->pos < 0) Q->pos += Q->pat.len * 64;
            }
        }
        if (e->midi && e->midi_clock) {          /* MIDI clock out: 24 a beat */
            int guard = 0;
            while ((int32_t)(e->clk_tick - end) <= 0 && guard++ < 32) { e->midi(0x0Fu | 0xF8u << 8); e->clk_tick += 4u; }
        }
    }
    e->beat0 = (float)(e->tick % ((uint32_t)TPB * 4096u)) / (float)TPB + e->frac / (float)TPB;
}

/* ------------------------------------------------------------------ a note begins: its oscillator's pitch; the one
 * envelope opened (from wherever it is: no click); the struck types struck */
static float src_freq(const Patch *p, int s, float note)
{
    const SrcP *sp = &p->s[s];
    float f = mtof(note + 12.0f * (float)sp->octave) * RATIO_MUL[sp->ratio % NUM_RATIOS];
    if (sp->type == T_SUB) f *= 0.5f;
    /* (v1.6, the owner's: "octave down doesn't work very well": under 20 Hz a note no longer sticks at the floor (every
     * note of a bassline the same 16 Hz rumble), it folds back up an octave, still in tune: OCT- and the OCTAVE DOWN key
     * take the low parts as low as they can be heard and no lower) */
    if (f < 0.01f) f = 0.01f;
    while (f < 20.0f) f *= 2.0f;
    return f > 12000.0f ? 12000.0f : f;
}

#define LAD_OCT 1.0f   /* (the ladder's cutoff an octave over the old filter's at the same LOW PASS: four poles cut
                        * harder, so as bright as before where it counts) */
void (*engine_note_hook)(int s, uint32_t tick, int note, float vel, int tie, int flags);   /* (the renderer's note log; none on the
                                                  * device) */
static void start_note(Engine *e, const Ev *v)
{
    Patch *p = e->p; int s = v->src; Src *S = &e->S[s]; const SrcP *sp = &p->s[s];
    const Scale *sc = &SCALES[p->scale % NUM_SCALES];
    /* ALGORITHM: a modulator plays only its carrier's notes, following it (fol: v->q 254); never its own */
    const int al = p->algo < NUM_ALGOS ? p->algo : 0, fol = v->q == 254;
    if (al && !fol && algo_is_mod(al, s)) return;
    float vel = (float)v->vel / 127.0f;
    /* the black keys: a new random value held for this note */
    float rd = e->rnd_depth[s]; uint8_t rb = e->rnd_bits[s];
    S->rnd_shp = rb & 1u ? rng_bi(&e->rng) * 0.5f * rd : 0.0f;
    S->rnd_f = rb & 2u ? rng_bi(&e->rng) * 2.0f * rd : 0.0f;
    S->rnd_deg = rb & 4u ? (int)(rng_bi(&e->rng) * 5.0f * rd) : 0;
    int deg = v->deg + S->rnd_deg;
    S->vshp = (vel - 0.6f) * 0.45f * (float)p->dyn * 0.01f;   /* DYNAMICS: harder notes brighter, softer darker, in the timbre */
    e->rnd_lp = S->rnd_f;                        /* (a black key's cutoff: the voice's, till the next note) */
    S->deg = deg;
    S->ws_q = v->q; S->ws_t0 = v->tick;          /* (WAVE SEQ's: whose note it is, since when) */
    S->note_t = (float)(root_note(p) + deg_note(sc, 0, deg));
    for (int q = 0; q < NSEQ; q++) if (v->flags & (EF_Q1 << q)) { e->qv[q] = (float)v->qv * 0.01f; e->vv[q] = clampf((vel - 0.62f) * 2.6f, -1.0f, 1.0f); e->qtrig[q]++; }
    S->vn = vel;                                 /* (SPACE's: how hard, for its sends) */
    e->ntrig++;
    if (p->panning > 50) S->pan_rt = rng_bi(&e->rng) * 0.5f;   /* (PANNING's MOVE: a new place, up to all the way across) */
    /* LEGATO (a mono synth's, as Lemonade Sandwich's): a note while the last is still held ties to it: no new attack, no
     * new filter envelope, no new strike, the pitch gliding (~50 ms) to the new one; once let go, a new note again.
     * (The sequencer holds each note two steps in LEGATO: runs tie, a gap breathes.)
     * DRONE: never an attack (the voice always open), the filter envelope still each note's */
    /* (notes starting together, a step's two oscillators, are one note: never tied to each other) */
    Voice *V = &e->V[e->grp[s]];                 /* (its voice: the one, or its pair's) */
    int together = V->on_set && v->tick == V->on_tick;
    /* (only while the last is held: LEGATO's, or after a SLIDE step, a 303's: no new attack, the pitch gliding) */
    const int vca = vca_of(e, e->grp[s]);
    int tie = (vca == V_LEGATO || V->slide_next) && V->stage && V->stage < 3 && !together;
    int slide = tie;
    if (!together && !fol) V->slide_next = (uint8_t)((v->flags & SF_SLIDE) != 0);
    if ((!together || !V->on_tie) && !fol) { V->on_tick = v->tick; V->on_set = 1; V->on_tie = slide; }
    if (together && !V->on_tie) slide = 0;      /* (its partner opened the envelope: this one with it) */
    if (together && V->on_tie) slide = 1;
    float gl = (float)sp->glide * 0.01f;
    /* (v2.1, the owner's: "any glide or portamento very short": GLIDE 0 to ~30 ms (it was to ~0.4 s), a slide or a tie
     * ~10 ms (it was 15)) */
    if (tie) {                                   /* (LEGATO: the pitch glides to the new note, ~10 ms, or the oscillator's own
                                                  * GLIDE if that's slower) */
        float k = 1.0f - fm_expf(-(float)BLK / (0.010f * SR));
        if (gl > 0.0f) k = fm_minf(k, clampf(1.0f - fm_expf(-1.0f / (gl * gl * 0.03f * SR / (float)BLK + 1.0f)), 0.002f, 1.0f));
        S->glide_k = k;
    } else if (gl > 0.0f) S->glide_k = clampf(1.0f - fm_expf(-1.0f / (gl * gl * 0.03f * SR / (float)BLK + 1.0f)), 0.002f, 1.0f);
    else { S->glide_k = 1.0f; S->note = S->note_t; }
    float v1 = 1.0f - (1.0f - vel) * (0.65f + 0.3f * (float)p->dyn * 0.01f);   /* (DYNAMICS widening the soft end too) */
    int acc = (v->flags & SF_ACCENT) != 0;       /* ACCENT, a 303's: louder, the filter envelope opening further and quicker */
    if (acc) v1 = fm_minf(1.0f, v1 + 0.3f);
    if (!slide && !MUTED(e, s) && !fol) {        /* (a follower opens nothing: its carrier did) */
        V->acc = (uint8_t)acc;
        if (vca != V_DRONE) V->stage = 1;    /* its voice's envelope, from wherever it is */
        V->vel_t = vca == V_DRONE ? 0.85f : v1;   /* (a drone: one level; the velocity in the filter envelope) */
        if (V->env < 0.02f) V->vel = V->vel_t;    /* (from silence: at once, the attack's own) */
        V->fstage = 1; V->fkey = 0.6f + 0.4f * vel;   /* FILTER ENV, from wherever it is; harder notes open it further */
    }
    if (!MUTED(e, s)) {                           /* the struck types struck by every note (a tied one only retuned: a string
                                                  * plucked softly, its pitch being its line's length; KEYS re-voiced) */
        float f = src_freq(p, s, S->note_t);
        switch (sp->type) {
        case T_STRING: {                         /* plucked: the line filled with a burst, brighter as SHAPE turns up */
            float len = SR / f; while (len > (float)(KS_MAX - 2)) len *= 0.5f;
            S->ks_len = (int)len; S->ks_frac = len - (float)S->ks_len;
            float b = 0.15f + 0.8f * (float)sp->shape * 0.01f, z = 0;
            if (tie) v1 *= 0.4f;                 /* (tied: a soft pluck, just enough to carry the new pitch) */
            const int n = S->ks_len + 2, tw = n / 3 > 64 ? 64 : n / 3 + 1;   /* (~1.5 ms: a declick, the pluck still a pluck) */
            for (int k = 0; k < n; k++) {         /* (blended in at both ends of the line: the old string meets the new
                                                  * pluck smoothly wherever it's being read, never a step) */
                int at = S->ks_pos - 1 - k; if (at < 0) at += KS_MAX;
                z += b * (noise_bi(&S->noise) - z);
                float old = from16(S->ks[at]), w = fm_minf(1.0f, fm_minf((float)(k + 1), (float)(n - k)) / (float)tw);
                S->ks[at] = to16(old + (z * 1.6f * v1 + old * 0.3f - old) * w);
            }
            break;
        }
        case T_BOWED: {                          /* bowed: only the line's length, the bow already on it (the VCA its swell) */
            float len = SR / f; while (len > (float)(KS_MAX - 2)) len *= 0.5f;
            S->ks_len = (int)len; S->ks_frac = len - (float)S->ks_len;
            break;
        }
        case T_PING: if (!tie) S->exc = v1; break;
        case T_MODAL: {                          /* MODAL: its four resonances tuned to the note's scale (bell: the root, the
                                                  * octave, the fifth above that, the third two octaves up; glass, bar, bowl),
                                                  * struck */
            const int sn = sc->n ? sc->n : 7;
            const int MO[4][4] = { { 0, sn, sn + 4, 2 * sn + 2 }, { 0, sn + 4, 2 * sn, 2 * sn + 4 }, { 0, sn, sn + 2, 2 * sn }, { 0, 4, sn + 2, 2 * sn } };
            int base = deg_note(sc, 0, deg);
            for (int k = 0; k < 4; k++) S->md_r[k] = fm_exp2f((float)(deg_note(sc, 0, deg + MO[sp->var & 3][k]) - base) * (1.0f / 12.0f));
            if (!tie) S->exc = v1;
            break;
        }
        case T_SCANNED: if (!tie) {              /* SCANNED: struck somewhere on the ring, a bump as wide as its variant says */
            int c = (int)(xs(&S->noise) & 15u), w = 1 + (int)(sp->var & 3u);
            for (int i = 0; i < 16; i++) { int d = (i - c + 16) & 15; if (d > 8) d = 16 - d; if (d < w) S->sc_v[i] += 0.5f * v1 * (1.0f - (float)d / (float)w); }
        } break;
        case T_GRAINS: {                         /* GRAINS: the notes near the played one they're picked from: it, the octaves,
                                                  * the fifth, the third an octave up (wider on odd variants) */
            const int sn = sc->n ? sc->n : 7, wide = (int)(sp->var & 1u);
            const int GO[5] = { 0, sn, wide ? 2 * sn : -sn, 4, sn + 2 + (wide ? sn : 0) };
            int base = deg_note(sc, 0, deg);
            for (int k = 0; k < 5; k++) S->grs[k] = fm_exp2f((float)(deg_note(sc, 0, deg + GO[k]) - base) * (1.0f / 12.0f));
            break;
        }
        case T_BUBBLE: if (!tie) S->sw = 1.0f; break;
        case T_808: if (!tie) S->sw = 1.0f; break;
        case T_BONGO: case T_FREEZE: if (!tie) S->exc = 0.3f + 0.7f * v1; break;
        case T_SPECTRAL: {                       /* its partials on the note's scale: the octave, the fifth above it, two
                                                  * octaves, the third and the fifth above those */
            const int sn = sc->n ? sc->n : 7, SO[5] = { sn, sn + 4, 2 * sn, 2 * sn + 2, 2 * sn + 4 };
            int base = deg_note(sc, 0, deg);
            for (int k = 0; k < 3; k++) S->md_r[k + 1] = fm_exp2f((float)(deg_note(sc, 0, deg + SO[k]) - base) * (1.0f / 12.0f));
            for (int k = 0; k < 2; k++) S->gra[k] = fm_exp2f((float)(deg_note(sc, 0, deg + SO[3 + k]) - base) * (1.0f / 12.0f));
            if (!tie) S->exc = v1;
            break;
        }
        case T_KEYS: {                           /* the chord on this note, in the scale: root, third, fifth, seventh (or, its
                                                  * odd variants, rootless: third, fifth, seventh, ninth), struck (rising over
                                                  * ~3 ms from wherever it is: never a click) */
            int o0 = sp->var & 1u ? 2 : 0, base = deg_note(sc, 0, deg);
            for (int t = 0; t < 4; t++) S->kr[t] = fm_exp2f((float)(deg_note(sc, 0, deg + o0 + 2 * t) - base) * (1.0f / 12.0f));
            if (!tie) { S->kt = 0.45f + 0.55f * v1; S->kstrike = 1; }
            break;
        }
        default: break;
        }
    }
    if (fol) { S->own_on = 1; S->own_off = v->tick + v->gate; if (!tie) S->own_att = 1; e->events[s]++; return; }
    V->off_tick = v->tick + v->gate; V->off_on = 1;
    S->own_on = 1; S->own_off = V->off_tick; if (!tie) S->own_att = 1;
    UiNote u = { (uint8_t)s, (uint8_t)clampi((int)S->note_t, 0, 127), v->vel };
    e->uiq[e->uiq_head % UI_Q] = u; e->uiq_head++;
    e->events[s]++;
    if (engine_note_hook) engine_note_hook(s, v->tick, (int)S->note_t, v->vel, tie, v->flags);
    if (al && !algo_is_mod(al, s))               /* (its modulators to its note: in tune, as a DX's operators) */
        for (int m = 0; m < NSRC; m++) if (m != s && algo_is_mod(al, m) && algo_root(al, m) == s) {
            Ev f = *v; f.src = (uint8_t)m; f.q = 254; f.flags = (uint8_t)(f.flags & (SF_SLIDE | SF_ACCENT));
            start_note(e, &f);
        }
}

/* ------------------------------------------------------------------ the LFOs and lanes: the control rate */
static float lfo_value(Engine *e, int i, float beat, float dts)
{
    const LfoP *l = &e->p->l[i];
    float ph;
    int r = l->rate % NUM_LRATES;
    int lt = e->p->ltrig[i] % NUM_LTRIG, restart = 0;   /* RESTART: a new note (its sequencer's, or any) begins the cycle again */
    if (lt) { uint32_t n = lt == LT_ANY ? e->ntrig : e->qtrig[lt - 1]; if (n != e->lt_seen[i]) { e->lt_seen[i] = n; restart = 1; } }
    if (restart) { e->lt_beat[i] = beat; e->lph[i] = 0.0f; e->lrnd_t[i] = 1.0f; }
    if (LR_TIED(r)) { float cyc = (beat - (lt ? e->lt_beat[i] : 0.0f)) / LRATE_VAL[r]; ph = cyc - fm_floorf(cyc); }   /* (tied: in phase with the bars, and with
                                                  * Expectation Reality, following the same clock) */
    else { e->lph[i] += LRATE_VAL[r] * dts; e->lph[i] -= fm_floorf(e->lph[i]); ph = e->lph[i]; }
    int wrapped = ph < e->lrnd_t[i];
    e->lrnd_t[i] = ph;
    switch (l->shape) {
    case LS_SINE: return sine_c(ph);
    case LS_TRI: return ph < 0.5f ? 4.0f * ph - 1.0f : 3.0f - 4.0f * ph;
    case LS_RAMP: return 2.0f * ph - 1.0f;
    case LS_SAW: return 1.0f - 2.0f * ph;
    case LS_SQUARE: return ph < 0.5f ? 1.0f : -1.0f;
    case LS_RANDOM: if (wrapped) e->lrnd[i] = rng_bi(&e->rng); return e->lrnd[i];   /* sample and hold */
    case LS_SEQ1: case LS_SEQ2: return e->qv[l->shape - LS_SEQ1];   /* a sequencer's melody, stepping with its notes */
    case LS_VEL1: case LS_VEL2: return e->vv_s[l->shape - LS_VEL1];   /* (v2.2: a sequencer's last velocity, slid to over ~10 ms) */
    case LS_FUNC1: case LS_FUNC2: {              /* FUNC: a Maths-like function, each of its sequencer's notes starting a rise
                                                  * (a quarter of RATE's time) and a fall (the rest), from wherever it is; 0..1 */
        float T = LR_TIED(r) ? LRATE_VAL[r] * 60.0f / fm_maxf(e->bpm, 20.0f) : 1.0f / LRATE_VAL[r];
        int q = l->shape - LS_FUNC1;
        if (e->qtrig[q] != e->fn_seen[i]) { e->fn_seen[i] = e->qtrig[q]; e->fn_st[i] = 1; }
        if (e->fn_st[i] == 1) { e->fn_v[i] += dts / (0.25f * T); if (e->fn_v[i] >= 1.0f) { e->fn_v[i] = 1.0f; e->fn_st[i] = 2; } }
        else if (e->fn_st[i] == 2) { e->fn_v[i] *= fm_expf(-dts * 4.6f / (0.75f * T)); if (e->fn_v[i] < 0.001f) { e->fn_v[i] = 0; e->fn_st[i] = 0; } }
        return e->fn_v[i];
    }
    case LS_SLEW1: case LS_SLEW2: {              /* SLEW: its sequencer's melody, gliding from note to note at a steady speed
                                                  * (the whole range in RATE's time) */
        float T = LR_TIED(r) ? LRATE_VAL[r] * 60.0f / fm_maxf(e->bpm, 20.0f) : 1.0f / LRATE_VAL[r];
        float tg = e->qv[l->shape - LS_SLEW1], st = 2.0f * dts / fm_maxf(T, 0.005f);
        e->fn_v[i] += clampf(tg - e->fn_v[i], -st, st);
        return e->fn_v[i];
    }
    default: {                                   /* SMOOTH: a random value each cycle, slid to (wandering) */
        if (wrapped) { e->lval[i] = e->lrnd[i]; e->lrnd[i] = rng_bi(&e->rng); }
        float k = ph * ph * (3.0f - 2.0f * ph);
        return e->lval[i] + (e->lrnd[i] - e->lval[i]) * k;
    }
    }
}

/* one modulation (an LFO's or a lane's) added to its destination's sum for this control step */
static void mod_to(Engine *e, int to, float v, float d, int stepped, float hz)
{
    if (to < DST_LP) {
        Src *S = &e->S[to / NKINDS];
        switch (to % NKINDS) {
        case K_FM: case K_PM:                    /* (the pitch: no longer a destination, the owner's: out of tune; an old
                                                  * patch's LFO or lane there does nothing; the CHORUS's VHS for a wobble) */
            (void)stepped; (void)hz;
            break;
        case K_SHAPE: S->l_shp += v * d * 0.5f; break;
        case K_RING: S->l_amp *= 1.0f - fm_minf(1.0f, d) * (0.5f - 0.5f * v); break;
        default:                                 /* SYNC: each rising edge strikes it again */
            if (v > 0.0f && S->sync_lfo <= 0.0f) { S->exc = 0.8f * d; S->sw = 1.0f; S->ph = 0; }
            S->sync_lfo = v;
            break;
        }
    }
    else if (to == DST_LP) e->l_lp += v * d * 2.5f;
    else if (to == DST_HP) e->l_hp += v * d * 2.5f;
    else if (to == DST_RESO) e->l_reso += v * d * 0.4f;
    else if (to < DST_LEVEL) e->S[(to - DST_PAN) % NSRC].l_pan += v * d * 0.5f;
    else if (to == DST_DECAY) e->l_dec += v * d * 2.0f;      /* (DECAY, and so the release: up to two octaves of time either way) */
    else if (to == DST_FDECAY) e->l_fdec += v * d * 2.0f;    /* (the FILTER ENV's decay) */
    else if (to == DST_ATTACK) e->l_att += v * d * 3.0f;     /* (ATTACK: three octaves of time either way, 2 ms at the least) */
    else if (to == DST_FATTACK) e->l_fatt += v * d * 3.0f;
    else if (to == DST_SQUELCH) e->l_sq += v * d;          /* (the FILTER ENV's depth: none to twice and more) */
    else if (to == DST_CHORUS) e->fxa[0] += v * d * 0.6f;
    else if (to == DST_LOFI) e->fxa[1] += v * d * 0.5f;
    else if (to == DST_SHIFT) e->fxa[2] += v * d * 120.0f;   /* (Hz, the shifter's: heard with SHIFT MIX up) */
    else if (to == DST_WIDTH) e->l_width += v * d;
    else if (to == DST_TANGLE) e->l_tangle += v * d;
    else if (to >= DST_GATE1 && to < DST_BUSY1) e->l_gate[to - DST_GATE1] += v * d * 1.5f;   /* (octaves of a note's length) */
    else if (to >= DST_BUSY1 && to < DST_COMP) e->l_act[to - DST_BUSY1] += v * d * 0.5f;      /* (ACTIVITY, that sequencer's) */
    else if (to == DST_COMP) e->fxa[3] += v * d * 0.5f;
    else if (to == DST_SHMIX) e->fxa[4] += v * d * 0.6f;
    else if (to == DST_LTYPE) e->fxa[5] += v * d * 0.6f;
    else if (to == DST_SWING) e->l_swing += v * d * 0.5f;
    else if (to >= DST_RATE1 && to < DST_ACC1) e->l_rate[to - DST_RATE1] += v * d * 3.0f;   /* (steps of the RATE knob) */
    else if (to >= DST_ACC1 && to < DST_VECX) e->l_acc[to - DST_ACC1] += v * d * 0.6f;
    else if (to == DST_VECX) e->l_vx += v * d * 0.5f;   /* (VECTOR: the mix moved round the four, a whole sweep at full depth) */
    else if (to == DST_VECY) e->l_vy += v * d * 0.5f;
    else if (to >= DST_RVS && to < DST_ECS) e->S[to - DST_RVS].l_rvs += v * d * 0.7f;   /* (v2.2: SPACE's) */
    else if (to >= DST_ECS && to < DST_RDEC) e->S[to - DST_ECS].l_ecs += v * d * 0.7f;
    else if (to >= DST_RDEC && to < NCDST) e->fxa[6 + to - DST_RDEC] += v * d * (to == DST_ETIME ? 1.0f : 0.5f);
    else if (to >= DST_ENT && to < DST_ENT + NSRC) e->S[to - DST_ENT].l_ent += v * d * 0.5f;   /* (v1.7: ENTROPY, half its range
                                                  * either way at full depth) */
    else e->S[(to - DST_LEVEL) % NSRC].l_lvl *= 1.0f - fm_minf(1.0f, d) * (0.5f - 0.5f * v);
}

/* an ATTACK's length, in octaves over 1.2 ms: 0..70 as it always was (to ~0.15 s), then steeper, to ~4 s at 100 (slow
 * swells) */
static inline float att_oct(int a) { return a <= 70 ? (float)a * 0.1f : 7.0f + (float)(a - 70) * (4.7f / 30.0f); }

static int first_heard(const Patch *p) { for (int s = 0; s < NSRC; s++) if (p->s[s].level > 0) return s; return 0; }

static void control_mods(Engine *e, float beat, float dts)
{
    const Patch *p = e->p;
    for (int s = 0; s < NSRC; s++) { Src *S = &e->S[s]; S->l_semi = S->l_shp = S->l_pan = S->l_ent = S->l_rvs = S->l_ecs = 0; S->l_amp = S->l_lvl = 1; S->l_deg = 0; }
    e->l_lp = e->l_hp = e->l_reso = 0; e->l_dec = e->l_fdec = e->l_att = e->l_fatt = 0;
    e->fx_add[0] = e->fxa[0]; e->fx_add[1] = e->fxa[1]; e->l_shift = e->fxa[2];   /* (the last block's, whole, to the FX core) */
    e->fx_add[2] = e->fxa[3]; e->fx_add[3] = e->fxa[4]; e->fx_add[4] = e->fxa[5]; for (int k = 0; k < 4; k++) e->fx_add[5 + k] = e->fxa[6 + k];
    e->l_sq = e->l_width = e->l_tangle = 0; for (int k = 0; k < 10; k++) e->fxa[k] = 0;
    e->l_swing = e->l_vx = e->l_vy = 0; for (int q = 0; q < NSEQ; q++) e->l_rate[q] = e->l_acc[q] = 0;
    for (int q = 0; q < NSEQ; q++) e->l_gate[q] = e->l_act[q] = 0;
    {   /* ARRANGE: the filter and the busyness following the sections (glided ~70 ms: a section's edge never steps) */
        float f = 0.0f, b = 0.0f;
        if (p->arr && p->arr < NUM_ARR && !(p->ext[0] & EXT_CLIPS)) {
            float fr; int part = arr_part(p, e->tick, &fr);
            switch (part) {
            case 0: case 1: f = -0.7f; break;
            case 2: f = -0.7f + 0.35f * fr; break;
            case 3: f = -0.35f + 0.6f * fr; break;
            case 4: case 5: f = 0.25f; b = 0.12f; break;
            case 6: f = -0.45f; break;
            default: f = -0.9f + 1.15f * fr; b = 0.35f * fr; break;
            }
        }
        e->arr_f += (f - e->arr_f) * 0.01f; e->arr_b += (b - e->arr_b) * 0.01f;
        e->l_lp += e->arr_f; for (int q = 0; q < NSEQ; q++) e->l_act[q] += e->arr_b + e->clip_act;
    }
    /* DRIFT, the mixer (After Images'): the four fading in and out (each at its own pace, never all at once), wandering
     * round the stereo, their timbres and the filter morphing, the effects' amounts too; at 0 everything as set */
    float D = (float)p->drift * 0.01f, C = (float)p->chaos * 0.01f;
    /* (DRIFT's top half, the owner's: crazy territory: everything wandering quicker and much further: the timbres, the
     * filter sweeping octaves and singing, the notes stretching and snapping, the effects swelling, the cables tangling;
     * never the pitch) */
    const float Dh = clamp01((D - 0.5f) * 2.0f), ddt = dts * (1.0f + 4.0f * Dh);
    {
        int heard = 0; for (int s = 0; s < NSRC; s++) heard += p->s[s].level > 0;
        for (int s = 0; s < NSRC; s++) {
            Src *S = &e->S[s];
            float wl = drift_step(&S->dl, &e->rng, ddt), wn = drift_step(&S->dn, &e->rng, ddt), wt = drift_step(&S->dt, &e->rng, ddt);
            if (D > 0.0f) {
                /* (a fade: from as set down to nearly out, the more DRIFT the deeper; the first heard one never below
                 * half, so it never all fades away) */
                float out = clamp01(0.55f + 0.9f * wl) * D * (s == first_heard(p) && heard > 0 ? 0.5f : 0.95f);
                S->l_lvl *= 1.0f - out;
                S->l_pan += wn * (D * 0.4f + Dh * 0.4f);
                S->l_shp += wt * (D * 0.3f + Dh * 0.6f);
            }
            /* CHAOS: each pitch wandering on its own (a few cents, to most of a semitone at the top) */
            float w = drift_step(&S->dp, &e->rng, dts);
            if (C > 0.0f) S->l_semi += w * C * (0.06f + 0.55f * C * C);
            /* EVOLVE's sections: each level glided to its section's over ~2 s */
            S->ev_g += (S->ev_t - S->ev_g) * (dts * 0.6f);
            S->l_lvl *= S->ev_g;
        }
        float bf = drift_step(&e->df, &e->rng, ddt);
        if (D > 0.0f) e->l_lp += bf * (D * 0.8f + Dh * 2.2f);
        float br = drift_step(&e->dres, &e->rng, ddt), bd = drift_step(&e->ddec, &e->rng, ddt), bfd = drift_step(&e->dfdec, &e->rng, ddt);
        if (Dh > 0.0f) { e->l_reso += (0.5f + 0.5f * br) * Dh * 0.35f; e->l_dec += bd * Dh * 1.5f; e->l_fdec += bfd * Dh * 1.8f; }
        for (int k = 0; k < 3; k++) { float v = drift_step(&e->dfx[k], &e->rng, ddt); e->fx_dr[k] = clampf(1.0f + v * (D * 0.7f + Dh * 0.7f), 0.0f, 2.5f); }
    }
    /* EVOLVE: past the patterns' rewrites, the balance in sections: every two bars, now and then, an oscillator drops out,
     * comes back or moves to a new level (never all of them out); at 0 all back as set */
    {
        float E = (float)p->evolve * 0.01f;
        int sec = (int)(beat * 0.125f);
        if (sec != e->ev_sec) {
            e->ev_sec = sec;
            if (E <= 0.0f) for (int s = 0; s < NSRC; s++) e->S[s].ev_t = 1.0f;
            else if (rng_chance(&e->rng, 0.15f + 0.6f * E)) {
                int cand[NSRC], nc = 0, outn = 0, heard = 0;
                for (int s = 0; s < NSRC; s++) if (p->s[s].level > 0) { cand[nc++] = s; heard++; if (e->S[s].ev_t < 0.2f) outn++; }
                if (nc) {
                    Src *S = &e->S[cand[rng_int(&e->rng, nc)]];
                    if (S->ev_t < 0.2f) S->ev_t = 1.0f;                                   /* (out: back in) */
                    else if (outn < heard - 1 && rng_chance(&e->rng, 0.3f + 0.4f * E)) S->ev_t = 0.0f;   /* (out, never the last) */
                    else S->ev_t = 0.35f + 0.65f * rng_f(&e->rng);                         /* (a new level) */
                }
            }
        }
    }
    float F = (float)p->flow * 0.02f;           /* FLOW: the LFOs' depth, 0 .. twice as dealt */
    for (int i = 0; i < NLFO; i++) {
        const LfoP *l = &p->l[i];
        float v = lfo_value(e, i, beat, dts), d = (float)l->depth * 0.01f * F;
        if ((l->shape == LS_SEQ1 || l->shape == LS_SEQ2) && !(l->to < DST_LP && (l->to % NKINDS == K_FM || l->to % NKINDS == K_PM)))
            v = e->qv_s[l->shape - LS_SEQ1];     /* (a sequencer's melody into anything but a pitch: slid to over ~10 ms, as a
                                                  * lane's; into a pitch it steps, note for note) */
        int r = l->rate % NUM_LRATES; float hz = LR_TIED(r) ? e->bpm / 60.0f / LRATE_VAL[r] : LRATE_VAL[r];
        e->lfo_now[i] = v;
        if (d > 0.0f) mod_to(e, l->to, v, d, l->shape == LS_RANDOM || l->shape == LS_SQUARE || l->shape == LS_SEQ1 || l->shape == LS_SEQ2, hz);
    }
    for (int q = 0; q < NSEQ; q++) { e->qv_s[q] += (e->qv[q] - e->qv_s[q]) * 0.07f; e->vv_s[q] += (e->vv[q] - e->vv_s[q]) * 0.07f; }
    for (int i = 0; i < NCAB; i++) {             /* (v2.2) an oscillator's cable into an effect: its loudness, followed */
        const Cable *c = pcab_c(p, i);
        if (c->on && c->from < NSRC && c->amt && cab_ctl(c->to)) mod_to(e, c->to, clamp01(e->cfol[i] * 2.5f), (float)c->amt * 0.01f, 0, 0.0f);
    }
    for (int i = 0; i < NCAB; i++) {             /* a sequencer's cables (v1.1, the owner's: one melody to as many places as
                                                  * there are cables): its melody, slid to, into anything an LFO can reach */
        const Cable *c = pcab_c(p, i);
        if (c->on && c->from >= NSRC && c->from < NFROM && c->amt) mod_to(e, c->to, c->from >= SRC_VEL1 ? e->vv_s[c->from - SRC_VEL1] : e->qv_s[c->from - NSRC], (float)c->amt * 0.01f, 0, 0.0f);
    }
    for (int q = 0; q < NSEQ; q++) {             /* the lanes: each step's value, slid to over ~10 ms */
        SeqS *Q = &e->Q[q]; const SeqP *sp = &p->q[q];
        Q->lane += (Q->lane_t - Q->lane) * 0.07f;
        float d = (float)sp->lane_amt * 0.01f;
        if (d > 0.0f && !(sp->lane_to < DST_LP && sp->lane_to % NKINDS == K_SYNC)) mod_to(e, sp->lane_to, Q->lane, d, 1, 0.0f);
    }
}

/* each oscillator's control values for the next control step (BLK samples): the targets, and each sample's step there */
static void control_src(Engine *e, int s)
{
    const Patch *p = e->p; const SrcP *sp = &p->s[s]; Src *S = &e->S[s];
    const Scale *sc = &SCALES[p->scale % NUM_SCALES];
    S->note += (S->note_t - S->note) * S->glide_k;
    if (sp->type == T_STRING || sp->type == T_BOWED) S->ks_gl = fm_exp2f((S->note_t - S->note) * (1.0f / 12.0f));   /* (a string glides too: its line
                                                  * read longer or shorter, from where it was plucked to the new note) */
    float semi = S->note + S->l_semi;
    if (S->l_deg) semi += (float)(deg_note(sc, 0, S->deg + S->l_deg) - deg_note(sc, 0, S->deg));
    float f = src_freq(p, s, semi), inc = f / SR;
    if (sp->type == T_BUBBLE && S->sw > 0.0001f) {   /* the bubble's sweep: a quick bloop down, or up */
        float sh = (float)sp->shape * 0.01f, oct = sh < 0.5f ? (0.5f - sh) * 4.0f : -(sh - 0.5f) * 4.0f;
        inc *= fm_exp2f(oct * S->sw);
        S->sw *= fm_expf(-(float)BLK / (0.012f * SR));
    }
    float shp = clamp01((float)sp->shape * 0.01f + S->l_shp + S->rnd_shp + S->vshp);
    /* ENTROPY (v1.7, the owner's, in DRIVE's place): past 60 the pitch wandering, a new place each control step (about
     * 0.7 ms), up to ~3 % at the top, glided */
    /* (v1.7.1, the owner's: "the states don't fade smoothly": a turn of the knob or an LFO's step eased in over ~50 ms,
     * not a control step's 0.7 ms, so it sweeps rather than steps; a cable's push still at audio rate) */
    S->ent_s += (clamp01((float)sp->ent * 0.01f + S->l_ent) - S->ent_s) * 0.04f;
    S->ent_s += 1e-15f; S->ent_s -= 1e-15f;
    float ent = S->ent_s;
    {   float da = clamp01((ent - 0.6f) * 2.5f);
        if (da > 0.0f) {
            S->ent_r = S->ent_r * 1664525u + 1013904223u;
            float rnd = (float)(int32_t)S->ent_r * (1.0f / 2147483648.0f);
            S->ent_j += (rnd * da * da * 0.12f - S->ent_j) * 0.5f;   /* (v1.7.1: to ±12 %, the owner's: "nothing happening") */
        } else { S->ent_j *= 0.5f; if (fm_fabsf(S->ent_j) < 1e-9f) S->ent_j = 0.0f; }
        S->ent_dc += 1e-15f; S->ent_dc -= 1e-15f;
        inc *= 1.0f + S->ent_j;
        float ba = clamp01((ent - 0.3f) * 2.5f);     /* (the bend's curve, for this control step) */
        S->eb_g = 1.0f + 7.0f * ba; S->eb_o = 0.6f * ba;   /* (v1.7.1: pushed far harder, its peaks held to the wave's own) */
        float og = S->eb_o * S->eb_g; S->eb_so = soft_clip(og);
        /* (as loud as it was: a wave at 0.6 either way kept at 0.6 on average, so turning it up changes the sound, not
         * the level) */
        S->eb_nk = 1.2f / (fm_fabsf(soft_clip((0.6f + S->eb_o) * S->eb_g) - S->eb_so) + fm_fabsf(soft_clip((S->eb_o - 0.6f) * S->eb_g) - S->eb_so));
    }
    float lvl = (float)sp->level * 0.01f; lvl *= lvl;
    float g = lvl * TGAIN[sp->type % NUM_TYPES] * S->l_lvl * S->l_amp * S->mute_g;
    if (sp->type == T_SCANNED) {                 /* SCANNED: the masses moved a step (springs to their neighbours, pulled
                                                  * back to a sine, damped), what the cables pushed in added where the
                                                  * ring is being read; SHAPE soft and slow .. stiff and quick */
        static const float REST[16] = { 0.0f, 0.383f, 0.707f, 0.924f, 1.0f, 0.924f, 0.707f, 0.383f, 0.0f, -0.383f, -0.707f, -0.924f, -1.0f, -0.924f, -0.707f, -0.383f };
        float kk = 0.03f + 0.37f * shp, cr = 0.004f + 0.03f * shp, dm = 0.993f - 0.02f * shp, dc = 0.0f;
        int at = (int)(S->ph * 16.0f) & 15;
        S->sc_v[at] += clampf(S->sc_in * 0.02f, -0.3f, 0.3f); S->sc_in = 0.0f;
        for (int i = 0; i < 16; i++) S->sc_yo[i] = S->sc_y[i];
        for (int i = 0; i < 16; i++) {
            float lap = S->sc_yo[(i + 15) & 15] + S->sc_yo[(i + 1) & 15] - 2.0f * S->sc_yo[i];
            S->sc_v[i] = (S->sc_v[i] + kk * lap - cr * (S->sc_yo[i] - REST[i])) * dm;
        }
        for (int i = 0; i < 16; i++) { S->sc_y[i] = clampf(S->sc_y[i] + S->sc_v[i], -2.0f, 2.0f); dc += S->sc_y[i]; }
        S->sc_dc += (dc * (1.0f / 16.0f) - S->sc_dc) * 0.2f;
        S->sc_t = 0.0f;
    } else if (sp->type == T_CHAOS) {            /* CHAOS: the Lorenz attractor a few steps on (quicker as SHAPE turns up), its
                                                  * height the bend's breath */
        float dt = 0.0015f * (1.0f + 3.0f * shp), *L = S->lz;
        for (int k = 0; k < 2; k++) {
            float dx = 10.0f * (L[1] - L[0]), dy = L[0] * (28.0f - L[2]) - L[1], dz = L[0] * L[1] - 2.6667f * L[2];
            L[0] += dx * dt; L[1] += dy * dt; L[2] += dz * dt;
        }
        if (!(fm_fabsf(L[0]) < 100.0f) || !(fm_fabsf(L[2]) < 200.0f)) { L[0] = 1.0f; L[1] = 1.0f; L[2] = 20.0f; }   /* (never astray) */
        S->hold = clamp01((L[2] - 8.0f) * (1.0f / 36.0f));
    }
    {   /* ALGORITHM: a modulator isn't heard (its LEVEL is how hard it modulates); faded, never switched */
        float am_ = p->algo < NUM_ALGOS && algo_is_mod(p->algo, s) ? 0.0f : 1.0f;
        S->agm += (am_ - S->agm) * 0.15f;
        g *= S->agm;
    }
    {   /* VECTOR (a Prophet VS's): the mix moved round the four corners by an LFO, lane or cable on VECTOR X / Y (A and B
         * along the bottom, C and D along the top), the corner's oscillator up to twice, the far ones out; at rest as set */
        float vg = 1.0f;
        if (e->l_vx != 0.0f || e->l_vy != 0.0f) {
            float x = clamp01(0.5f + e->l_vx), y = clamp01(0.5f + e->l_vy);
            float w = (s & 1 ? x : 1.0f - x) * (s & 2 ? y : 1.0f - y);
            vg = fm_minf(2.0f, 4.0f * w);
        }
        S->vgs += (vg - S->vgs) * 0.15f;         /* (~5 ms: a stepped LFO on it never clicks) */
        g *= S->vgs;
    }
    {   /* WAVE SEQ: a note played by a WAVE SEQ sequencer lit one oscillator at a time, stepping A B C D (the ones it
         * plays, heard) every half step, at most a sixteenth, from the note's start; crossfaded over ~4 ms */
        float wt = 1.0f; int q = S->ws_q;
        if (q < NSEQ && p->q[q].voicing == VO_WSEQ) {
            int ord[NSRC], n = 0, me = 0;
            for (int o = 0; o < NSRC; o++) if (e->S[o].ws_q == q && p->s[o].level > 0 && !MUTED(e, o)) { if (o == s) me = n; ord[n++] = o; }
            uint32_t st = RATE_TICKS[e->Q[q].pat.rate % NUM_RATES] / 2u; if (st > 24u) st = 24u; if (st < 6u) st = 6u;
            if (n > 1) wt = (int)(((e->tk_now - S->ws_t0) / st) % (uint32_t)n) == me ? 1.0f : 0.0f;
            (void)ord;
        }
        S->wsg += (wt - S->wsg) * 0.2f;
        g *= S->wsg;
    }
    /* PANNING: 0 SPREAD (A hard left, B left of centre, C right of centre, D hard right), 50 AS SET (its own PAN), past 50
     * MOVE (each note thrown somewhere new, glided to: slowly at first, quickly at the top); WIDTH scaling it all */
    static const float SPREAD[NSRC] = { 0.0f, 0.333f, 0.667f, 1.0f };
    float pg = (float)p->panning * 0.02f, mv = clamp01(pg - 1.0f);
    float own = (float)sp->pan * 0.01f;
    if (pg < 1.0f) own = SPREAD[s] + (own - SPREAD[s]) * pg;
    S->pan_r += ((mv > 0.0f ? S->pan_rt * mv : 0.0f) - S->pan_r) * (0.0015f + 0.08f * mv * mv);
    float wd = fm_maxf(0.0f, (float)p->width * 0.02f + e->l_width * 2.0f);   /* (WIDTH, and an LFO's on it) */
    float pan = clamp01(0.5f + (clampf(own + S->pan_r, 0.0f, 1.0f) - 0.5f) * wd + S->l_pan * fm_minf(1.0f, wd));   /* (WIDTH under 50 narrowing an LFO's panning too) */
    float gl = g * sine_c(0.25f - 0.25f * pan), gr = g * sine_c(0.25f * pan);
    const float k = 1.0f / (float)BLK;
    S->inc_d = (inc - S->inc) * k; if (fm_fabsf(inc - S->inc) > S->inc * 0.5f) { S->inc = inc; S->inc_d = 0; }   /* (a jump: at once) */
    S->shp_d = (shp - S->shp) * k;
    S->ent_d = (ent - S->ent) * k;
    S->gl_d = (gl - S->gl) * k; S->gr_d = (gr - S->gr) * k;
}

/* the voice's: the envelope's rates (ATTACK, DECAY, MOOD stretching or tightening them), the filter's cutoffs
 * (LOW-PASS following the notes a little, MOOD and the LFOs moving it) and its resonance */
static void control_voice(Engine *e)
{
    const Patch *p = e->p;
    /* MOOD: 12 o'clock the patch as set; to the left darker, to the right brighter (the low-pass, SQUELCH), and either way
     * the notes longer either way, blurring together (softer attacks, longer DECAY, the filter envelope's too) */
    float m = (float)p->mood * 0.01f, mo = fm_fabsf(m - 0.5f) * 2.0f;
    float ta = fm_maxf(0.002f, 0.0012f * fm_exp2f(att_oct(p->attack) + mo * 1.2f + e->l_att));   /* (2 ms at
                                                  * least: never a click) */
    float td = 0.015f * fm_exp2f((float)p->decay * 0.01f * 8.0f + mo * 3.6f + e->l_dec);   /* (at either end ~12 times as long) */
    e->att_k = 1.0f - fm_expf(-1.0f / (ta * SR));
    e->dec_k = fm_expf(-6.9f / (td * SR));
    float lp = (float)p->lp * 0.01f, hp = (float)p->hp * 0.01f;
    float kt = (float)p->keytrk * 0.01f;        /* KEY: 0 none, 50 half an octave an octave (as before), 100 a full octave */
    float fta = fm_maxf(0.002f, 0.0012f * fm_exp2f(att_oct(p->fattack) + mo * 1.2f + e->l_fatt));
    float ftd = 0.015f * fm_exp2f((float)p->fdecay * 0.01f * 8.0f + mo * 3.6f + e->l_fdec);
    e->fatt_k = 1.0f - fm_expf(-1.0f / (fta * SR));
    e->fdec_k = fm_expf(-6.9f / (ftd * SR));
    e->pu_hp += ((e->pu_eff == PU_HPF ? 5.3f : 0.0f) - e->pu_hp) * 0.04f;   /* (the black key's HIGH-PASS: up ~5 octaves, the low
                                                  * end thinning away, back as it's let go) */
    float hc = 20.0f * fm_exp2f(hp * 7.0f + e->l_hp + e->pu_hp);
    e->pu_lp += ((e->pu_eff == PU_LPF ? -3.0f : 0.0f) - e->pu_lp) * 0.04f;   /* (the black key's LOW-PASS: closing ~3 octaves over
                                                  * ~25 ms, opening again as it's let go) */
    e->lp_open = p->lp >= 100 && e->l_lp + e->rnd_lp + e->pu_lp <= 0.0f && p->squelch == 0;
    e->hp_on = p->hp > 0 || e->l_hp > 0.05f || e->pu_hp > 0.05f;
    e->lpq = 1.4f - 1.32f * clamp01((float)p->reso * 0.01f + e->l_reso);
    {   float rz = clamp01((float)p->reso * 0.01f + e->l_reso);   /* (the ladder's RESO: up to the edge of singing; the
                                                  * level it loses in the low end as it rises half made up) */
        e->lk = 3.6f * rz * fm_sqrtf(rz) * (0.75f + 0.25f * rz); e->lcomp = 1.0f + 0.5f * e->lk;   /* (gentler low and middle: a
                                                  * resonance that sings only when asked, never a whistle over the top) */
    }
    const float k = 1.0f / (float)BLK;
    float ho = clampf(2.0f * PI_F * hc / SR, 0.0005f, 0.85f);
    for (int v = 0; v < e->nv; v++) {            /* each voice's cutoff following its own oscillators' notes */
        Voice *V = &e->V[v];
        float key = 0; int nk = 0;               /* (its heard oscillators' pitch, for the cutoff to follow) */
        for (int s = 0; s < NSRC; s++) if (p->s[s].level && e->grp[s] == v) { key += e->S[s].note; nk++; }
        if (!nk) for (int s = 0; s < NSRC; s++) if (p->s[s].level) { key += e->S[s].note; nk++; }
        key = nk ? key / (float)nk : 60.0f;
        float fc = 60.0f * fm_exp2f(lp * 8.0f + (key - 60.0f) * kt * (1.0f / 12.0f) + (m - 0.5f) * 2.5f + e->l_lp + e->rnd_lp + e->pu_lp);
        float fo = clampf(2.0f * PI_F * fc / SR, 0.002f, 0.85f);
        V->lpf_d = (fo - V->lpf) * k; V->hpf_d = (ho - V->hpf) * k;
        /* SQUELCH: the filter envelope's depth, deeper for harder notes and, with KEY, for higher ones */
        V->sq = (float)p->squelch * 0.01f * (0.6f + 0.8f * m) * 3.6f * (V->acc ? 1.5f : 1.0f) * V->fkey * fm_exp2f(clampf((key - 60.0f) * kt * (1.0f / 24.0f), -1.0f, 1.0f));
    }
}

/* ------------------------------------------------------------------ a block: the patch, a sample at a time */
static inline float blep_(float t, float dt) { return blep(t, dt); }
#define CK_EXCITE 10                     /* (a cable's EXCITE and FOLLOW inputs, beside the K_ kinds) */
#define CK_FOLLOW 11
#define CK_CTL 13                        /* (v2.2: into an effect: its loudness only followed here) */
#define CK_ENT 12                        /* (v1.7: ENTROPY, at audio rate) */

/* one oscillator's next sample. fmv: its FM inputs' sum; po: its PM (in cycles); shp: SHAPE now */
static inline float osc_tick(Src *S, const SrcP *sp, float inc, float fmv, float po, float shp, float env, float exc)
{
    float x;
    if (exc != 0.0f) switch (sp->type) {         /* EXCITE (a cable's): the types with a body played by it below; the rest
                                                  * pushed in the phase, gently */
        case T_STRING: case T_BOWED: case T_PING: case T_MODAL: case T_SCANNED: case T_NOISE: case T_VOICE: break;
        default: po += exc * 0.15f; break;
    }
    switch (sp->type) {
    case T_ANALOG: {                             /* a saw turning into a pulse, its width moving */
        float ic = inc * clampf(1.0f + fmv, 0.05f, 4.0f);
        S->ph += ic; if (S->ph >= 1.0f) S->ph -= 1.0f;
        float ph = S->ph + po; ph -= fm_floorf(ph);
        float saw = 2.0f * ph - 1.0f - blep_(ph, ic);
        float pw = shp < 0.5f ? 0.5f : 0.5f - (shp - 0.5f) * 0.9f, q2 = ph - pw; if (q2 < 0) q2 += 1.0f;
        float pul = (ph < pw ? 1.0f : -1.0f) + blep_(ph, ic) - blep_(q2, ic);
        x = saw + (pul - saw) * (shp < 0.5f ? shp * 2.0f : 1.0f);
        break;
    }
    case T_REESE: {                              /* two saws, one a little sharp, one a little flat: beating, slowly at
                                                  * SHAPE's left (~0.1 %), tearing at its right (~2.5 %) */
        float ic = inc * clampf(1.0f + fmv, 0.05f, 4.0f), d = 0.001f + shp * shp * 0.024f;
        float i1 = ic * (1.0f + d), i2 = ic * (1.0f - d);
        S->ph += i1; if (S->ph >= 1.0f) S->ph -= 1.0f;
        S->ph2 += i2; if (S->ph2 >= 1.0f) S->ph2 -= 1.0f;
        float a = S->ph + po; a -= fm_floorf(a);
        float b = S->ph2 + po; b -= fm_floorf(b);
        x = ((2.0f * a - 1.0f - blep_(a, i1)) + (2.0f * b - 1.0f - blep_(b, i2))) * 0.5f;
        break;
    }
    case T_SINE:
        S->ph += inc * clampf(1.0f + fmv, -2.0f, 4.0f); S->ph -= fm_floorf(S->ph);
        x = sine_c(S->ph + po + S->fb * shp * 0.45f); S->fb = x;
        break;
    case T_FOLD:
        S->ph += inc * clampf(1.0f + fmv, -2.0f, 4.0f); S->ph -= fm_floorf(S->ph);
        x = sine_c(sine_c(S->ph + po) * (1.0f + shp * 5.0f) * 0.25f);
        break;
    case T_FM: {                                 /* two operators: the index falling as the note does */
        static const float FR[8] = { 1.0f, 2.0f, 3.0f, 0.5f, 4.0f, 1.5f, 2.0f, 1.0f };   /* (its hidden ratio: whole numbers and a
                                                  * half, always in tune; the old 1.41 and 3.5 clanged, the owner's) */
        S->ph += inc * clampf(1.0f + fmv, -2.0f, 4.0f); S->ph -= fm_floorf(S->ph);
        S->ph2 += inc * FR[sp->var & 7]; S->ph2 -= fm_floorf(S->ph2);
        x = sine_c(S->ph + shp * shp * 0.9f * (0.3f + 0.7f * env) * sine_c(S->ph2) + po);
        break;
    }
    case T_SYNC: {
        float ic = inc * clampf(1.0f + fmv, 0.05f, 4.0f), ratio = 1.0f + shp * 6.0f;
        S->ph += ic;
        if (S->ph >= 1.0f) { S->ph -= 1.0f; S->ph2 = S->ph * ratio; }
        else { S->ph2 += ic * ratio; S->ph2 -= fm_floorf(S->ph2); }
        float rp = S->ph2 + po; rp -= fm_floorf(rp);
        x = 2.0f * rp - 1.0f - blep_(rp, ic * ratio);
        S->r1lp += 0.62f * (x - S->r1lp); x = S->r1lp;   /* (the resets' edges softened) */
        break;
    }
    case T_NOISE: {                              /* noise rung through a resonance at the note */
        float fo = clampf(2.0f * PI_F * inc * clampf(1.0f + fmv + po, 0.1f, 4.0f), 0.002f, 0.9f), qd = 1.6f - 1.58f * shp;
        float w = noise_bi(&S->noise) + exc;
        S->r1lp += fo * S->r1bp; float hp = w - S->r1lp - qd * S->r1bp; S->r1bp += fo * hp;
        x = S->r1bp * (0.25f + 0.9f * qd) * 1.6f;
        break;
    }
    case T_STRING: {
        float len = (float)S->ks_len * S->ks_gl * clampf(1.0f - (fmv + po) * 0.04f, 0.9f, 1.1f);
        int L = (int)len; float fr = len - (float)L + S->ks_frac;
        if (fr >= 1.0f) { fr -= 1.0f; L++; }
        if (L >= KS_MAX - 1) L = KS_MAX - 2;
        if (L < 2) L = 2;
        int r0 = S->ks_pos - L; if (r0 < 0) r0 += KS_MAX;
        int r1 = r0 - 1; if (r1 < 0) r1 += KS_MAX;
        float a = from16(S->ks[r0]), b = from16(S->ks[r1]), y = a + (b - a) * fr;
        S->ks_lp += (0.35f + 0.6f * shp) * (y - S->ks_lp);
        S->ks[S->ks_pos] = to16(S->ks_lp * (0.9935f + 0.0062f * shp) + exc * 0.25f);
        if (++S->ks_pos >= KS_MAX) S->ks_pos = 0;
        x = y * 1.4f;
        break;
    }
    case T_BOWED: {                              /* the string's line, never let die: a breath of noise fed in all the time,
                                                  * less as the string swings wider (a bow's stick and slip, roughly): pitched,
                                                  * breathy, sustaining; SHAPE the pressure and the brightness */
        float len = (float)S->ks_len * S->ks_gl * clampf(1.0f - (fmv + po) * 0.04f, 0.9f, 1.1f);
        int L = (int)len; float fr = len - (float)L + S->ks_frac;
        if (fr >= 1.0f) { fr -= 1.0f; L++; }
        if (L >= KS_MAX - 1) L = KS_MAX - 2;
        if (L < 2) L = 2;
        int r0 = S->ks_pos - L; if (r0 < 0) r0 += KS_MAX;
        int r1 = r0 - 1; if (r1 < 0) r1 += KS_MAX;
        float a = from16(S->ks[r0]), b = from16(S->ks[r1]), y = a + (b - a) * fr;
        S->bw += (0.06f + 0.3f * shp) * (noise_bi(&S->noise) - S->bw);
        float ex = S->bw * (0.06f + 0.16f * shp) * (1.0f - fm_minf(1.0f, y * y)) + exc * 0.2f;
        S->ks_lp += (0.3f + 0.5f * shp) * (y - S->ks_lp);
        S->ks[S->ks_pos] = to16(clampf(S->ks_lp * 0.996f + ex, -1.5f, 1.5f));
        if (++S->ks_pos >= KS_MAX) S->ks_pos = 0;
        x = y;
        break;
    }
    case T_CZ: {                                 /* phase distortion, a CZ's: the sine's phase bent */
        S->ph += inc * clampf(1.0f + fmv, 0.05f, 4.0f); if (S->ph >= 1.0f) S->ph -= 1.0f;
        float ph = S->ph + po; ph -= fm_floorf(ph);
        if (sp->var & 1u) {                      /* RESO: a sine at a higher, swept frequency, windowed each cycle (no
                                                  * step: the window back to nothing at the wrap), kept under the alias */
            float rr_ = fm_minf(1.0f + 11.0f * shp, 0.22f / fm_maxf(inc, 1e-6f)); if (rr_ < 1.0f) rr_ = 1.0f;
            float c = sine_c(ph * rr_ + 0.25f);
            x = (1.0f - (1.0f - ph) * (1.0f - c)) - 0.45f;
        } else {                                 /* SAW: the first half of the cycle squeezed, the sine leaning to a saw (its
                                                  * steep side never under three samples: no alias) */
            float k = fm_maxf(0.5f - 0.47f * shp, 3.0f * inc); if (k > 0.5f) k = 0.5f;
            float pp = ph < k ? ph * 0.5f / k : 0.5f + (ph - k) * 0.5f / (1.0f - k);
            x = sine_c(pp + 0.75f);
        }
        break;
    }
    case T_WAVE: {                               /* the wavetable: two neighbouring waves blended by SHAPE, the table with
                                                  * as many harmonics as the note's pitch allows (no alias) */
        S->ph += inc * clampf(1.0f + fmv, 0.05f, 4.0f); if (S->ph >= 1.0f) S->ph -= 1.0f;
        float ph = S->ph + po; ph -= fm_floorf(ph);
        float w = shp * 6.999f; int w0 = (int)w; float wf = w - (float)w0;
        int lv = inc < 0.45f / 64.0f ? 0 : inc < 0.45f / 32.0f ? 1 : inc < 0.45f / 16.0f ? 2 : inc < 0.45f / 8.0f ? 3 : 4;
        float fi = ph * (float)WT_N; int i0 = (int)fi; float t = fi - (float)i0; int i1 = (i0 + 1) & (WT_N - 1); i0 &= WT_N - 1;
        const int16_t *A = WT[w0][lv], *B = WT[w0 + 1][lv];
        float a = (float)A[i0] + ((float)A[i1] - (float)A[i0]) * t, b = (float)B[i0] + ((float)B[i1] - (float)B[i0]) * t;
        x = (a + (b - a) * wf) * (1.0f / 32767.0f);
        break;
    }
    case T_SCANNED: {                            /* SCANNED: the ring of masses read round as the wave (a block's movement
                                                  * glided across it), its edges softened higher up */
        S->ph += inc * clampf(1.0f + fmv, 0.05f, 4.0f); if (S->ph >= 1.0f) S->ph -= 1.0f;
        S->sc_in += exc;
        float ph = S->ph + po; ph -= fm_floorf(ph);
        float fi = ph * 16.0f; int i0 = (int)fi; float t = fi - (float)i0; i0 &= 15; int i1 = (i0 + 1) & 15;
        float u = S->sc_t; S->sc_t = fm_minf(1.0f, S->sc_t + 1.0f / (float)BLK);
        float a = S->sc_yo[i0] + (S->sc_y[i0] - S->sc_yo[i0]) * u, b = S->sc_yo[i1] + (S->sc_y[i1] - S->sc_yo[i1]) * u;
        float y = a + (b - a) * t - S->sc_dc;
        S->r1lp += clampf(1.0f - inc * 12.0f, 0.3f, 1.0f) * (y - S->r1lp);
        x = S->r1lp;
        break;
    }
    case T_MODAL: {                              /* MODAL: four resonances struck together (a soft push), tuned to the scale,
                                                  * the higher ones dying sooner; SHAPE how long they ring */
        float fb = 2.0f * PI_F * inc * clampf(1.0f + (fmv + po) * 0.3f, 0.3f, 3.0f), in = 0.0f;
        if (S->exc > 0.0f) { if (S->hold <= 0.0f) S->hold = S->exc; S->hcnt += 1.0f / 32.0f; in = S->hold * sine_c(S->hcnt * 0.5f); if (S->hcnt >= 1.0f) { S->exc = 0; S->hold = 0; S->hcnt = 0; } }
        static const float MA[4] = { 1.0f, 0.7f, 0.5f, 0.35f };
        const float iv = 1.0f - shp, qd0 = 0.0012f + 0.05f * iv * iv;
        float sum = 0.0f;
        for (int k = 0; k < 4; k++) {
            float fo = fb * S->md_r[k];
            if (fo > 0.9f) continue;             /* (above the top: silent, never aliased) */
            float qd = qd0 * (1.0f + 0.9f * (float)k);
            S->md_lp[k] += fo * S->md_bp[k]; float hp = (in * 0.028f / fo + exc * qd) * MA[k] - S->md_lp[k] - qd * S->md_bp[k]; S->md_bp[k] += fo * hp;
            if (!(fm_fabsf(S->md_bp[k]) < 8.0f)) { S->md_bp[k] = S->md_lp[k] = 0.0f; }
            sum += S->md_bp[k];
        }
        x = sum * 0.6f;
        break;
    }
    case T_CHAOS: {                              /* CHAOS: two sines bending each other's phase, harder as SHAPE turns up, the
                                                  * bend breathing with the attractor (hold, the control rate's); the pitch
                                                  * steady, the tone gurgling */
        static const float CR[8] = { 1.0f, 2.0f, 1.0f, 0.5f, 3.0f, 1.5f, 2.0f, 1.0f };
        S->ph += inc * clampf(1.0f + fmv, -2.0f, 4.0f); S->ph -= fm_floorf(S->ph);
        S->ph2 += inc * CR[sp->var & 7]; S->ph2 -= fm_floorf(S->ph2);
        float k = shp * (0.25f + 1.1f * S->hold);
        float x1 = sine_c(S->ph + po + k * S->fb);
        S->fb = sine_c(S->ph2 + k * x1);
        const float c = clampf(0.6f - inc * 4.0f, 0.2f, 0.6f);   /* (two poles at ~6 kHz: its chaos kept under the alias) */
        S->r1lp += c * (x1 - S->r1lp); S->r2lp += c * (S->r1lp - S->r2lp);
        x = S->r2lp;
        break;
    }
    case T_GRAINS: {                             /* GRAINS: four at a time, overlapping, each a short sine on a note of the
                                                  * scale near the played one, the next one's note picked as the last ends */
        float ic = inc * clampf(1.0f + fmv, 0.05f, 4.0f), sum = 0.0f;
        const float iv = 1.0f - shp, wi = (1.0f / SR) / (0.012f + 0.16f * iv * iv);   /* (each 12 ms .. 170 ms) */
        for (int g = 0; g < 4; g++) {
            S->gw[g] += wi;
            if (S->gw[g] >= 1.0f) { S->gw[g] -= 1.0f; S->gra[g] = S->grs[xs(&S->noise) % 5u]; }
            S->gp[g] += ic * S->gra[g]; S->gp[g] -= fm_floorf(S->gp[g]);
            sum += (0.5f - 0.5f * sine_c(S->gw[g] + 0.25f)) * sine_c(S->gp[g] + po);
        }
        x = sum * 0.5f;
        break;
    }
    case T_LOGIC: {                              /* LOGIC: two pulses, the second at a whole-number ratio (in tune), multiplied:
                                                  * an exclusive OR, a Buchla's or a CMOS circuit's; SHAPE their widths */
        static const float LR[8] = { 2.0f, 3.0f, 1.5f, 4.0f, 2.0f, 5.0f, 3.0f, 1.5f };
        float ic = inc * clampf(1.0f + fmv, 0.05f, 4.0f), i2 = ic * LR[sp->var & 7];
        S->ph += ic; if (S->ph >= 1.0f) S->ph -= 1.0f;
        S->ph2 += i2; if (S->ph2 >= 1.0f) S->ph2 -= 1.0f;
        float a = S->ph + po; a -= fm_floorf(a);
        float w1 = 0.5f - 0.42f * shp, w2 = 0.5f - 0.25f * shp;
        float q1 = a - w1; if (q1 < 0) q1 += 1.0f;
        float q2 = S->ph2 - w2; if (q2 < 0) q2 += 1.0f;
        float p1 = (a < w1 ? 1.0f : -1.0f) + blep_(a, ic) - blep_(q1, ic);
        float p2 = (S->ph2 < w2 ? 1.0f : -1.0f) + blep_(S->ph2, i2) - blep_(q2, i2);
        S->r1lp += 0.7f * (p1 * p2 - S->r1lp);
        x = S->r1lp * 0.8f;
        break;
    }
    /* v2.1's noises (the owner's: "different types of noise"), each a bed's or a texture's; SHAPE as each says */
    case T_CRACKLE: {                            /* an old record's crackle: pops, big and small, over a breath of hiss: SHAPE
                                                  * how many */
        float u = noise_bi(&S->noise) * 0.5f + 0.5f;
        if (u < (3.0f + shp * shp * 400.0f + (fmv + po) * 40.0f) * (1.0f / SR)) {
            float a = noise_bi(&S->noise), b = noise_bi(&S->noise) * 0.5f + 0.5f;
            S->hold = a * (0.25f + 0.75f * b * b * b); S->hcnt = 1.0f;
        }
        S->fb += (S->hold * S->hcnt - S->fb) * 0.6f;   /* (each pop rising over a sample or two: crisp, not a digital edge) */
        float pop = S->fb; S->hcnt *= 0.55f;
        S->r1lp += 0.25f * (pop - S->r1lp);      /* (the pop's thump taken out: a click, not a knock) */
        S->r2lp += 0.3f * (noise_bi(&S->noise) - S->r2lp);
        x = (pop - S->r1lp) * 2.2f + S->r2lp * 0.035f + exc * 0.3f;
        break;
    }
    case T_RAIN: {                               /* rain: drops, each a tiny ring at its own pitch, high up: SHAPE light .. heavy */
        float u = noise_bi(&S->noise) * 0.5f + 0.5f;
        if (u < (30.0f + shp * shp * 1500.0f) * (1.0f / SR)) {
            float v = noise_bi(&S->noise) * 0.5f + 0.5f;
            S->fb = clampf(2.0f * PI_F * 1500.0f * fm_exp2f(v * 2.3f) * clampf(1.0f + (fmv + po) * 0.3f, 0.3f, 3.0f) / SR, 0.05f, 0.9f);
            S->hold = (noise_bi(&S->noise) * 0.5f + 0.5f) * 0.9f + 0.1f;
        } else S->hold = 0.0f;
        S->r1lp += S->fb * S->r1bp; float hp = S->hold + exc * 0.2f - S->r1lp - 0.12f * S->r1bp; S->r1bp += S->fb * hp;
        S->r2lp += 0.08f * (noise_bi(&S->noise) - S->r2lp);
        x = S->r1bp * 0.9f + S->r2lp * 0.06f;
        break;
    }
    case T_HISS: {                               /* a tape's hiss, breathing with its flutter: SHAPE dark .. bright */
        float w = noise_bi(&S->noise);
        S->r1lp += (0.12f + 0.6f * shp) * (w - S->r1lp);
        S->ph += 0.65f / SR; if (S->ph >= 1.0f) S->ph -= 1.0f;
        S->sw += (noise_bi(&S->noise) * 0.5f - S->sw) * 0.0003f;   /* (and a slow wander in it) */
        x = (S->r1lp + w * 0.25f * shp) * (0.85f + 0.1f * sine_c(S->ph) + S->sw) + exc * 0.2f;
        break;
    }
    case T_WIND: {                               /* wind: noise through a resonance near the note, swept by gusts that come
                                                  * and go: SHAPE breathy .. whistling */
        if ((S->hcnt -= 1.0f) <= 0.0f) { S->hcnt = SR * (0.4f + 1.6f * (noise_bi(&S->noise) * 0.5f + 0.5f)); S->hold = noise_bi(&S->noise); }
        S->sw += (S->hold - S->sw) * 0.00004f;   /* (the gust, gliding) */
        float fo = clampf(2.0f * PI_F * inc * fm_exp2f(1.0f + S->sw * 1.2f) * clampf(1.0f + fmv + po, 0.1f, 4.0f), 0.002f, 0.9f), qd = 1.3f - 1.22f * shp;
        S->r1lp += fo * S->r1bp; float hp = noise_bi(&S->noise) + exc - S->r1lp - qd * S->r1bp; S->r1bp += fo * hp;
        x = S->r1bp * (0.25f + 0.9f * qd) * (0.7f + 0.5f * S->sw) * 1.5f;
        break;
    }
    case T_GLASS: {                              /* glassy and sparse: now and then a tick rings a few glass partials, in tune
                                                  * (the note's octaves and fifths): SHAPE sparse .. busier */
        static const float GR[4] = { 2.0f, 3.0f, 4.0f, 6.0f };
        float u = noise_bi(&S->noise) * 0.5f + 0.5f, in = exc * 0.05f;
        if (S->hcnt <= 0.0f && u < (0.6f + shp * shp * 14.0f) * (1.0f / SR)) {
            S->hold = 0.3f + 0.7f * (noise_bi(&S->noise) * 0.5f + 0.5f);
            S->sw = (float)(1 + (int)((noise_bi(&S->noise) * 0.5f + 0.5f) * 14.99f));   /* (which partials: any but none) */
            S->hcnt = 1.0f;
        }
        if (S->hcnt > 0.0f) {                    /* (the tick a soft push over ~1 ms, never a one-sample click) */
            in += S->hold * sine_c(S->hcnt * 0.5f) * (1.0f / 24.0f);
            S->hcnt -= 1.0f / 48.0f; if (S->hcnt <= 0.0f) S->hcnt = 0.0f;
        }
        int m = (int)S->sw; x = 0.0f;
        for (int k = 0; k < 4; k++) {
            float fo = 2.0f * PI_F * inc * GR[k] * clampf(1.0f + (fmv + po) * 0.2f, 0.5f, 2.0f);
            if (fo > 1.3f) continue;             /* (past ~9 kHz: left out) */
            float e = (m >> k & 1) ? in * 0.06f / fo : 0.0f;   /* (struck as PING is: the same push at any pitch) */
            S->md_lp[k] += fo * S->md_bp[k]; float hp = e - S->md_lp[k] - 0.0035f * S->md_bp[k]; S->md_bp[k] += fo * hp;
            if (!(fm_fabsf(S->md_bp[k]) < 8.0f)) S->md_bp[k] = S->md_lp[k] = 0.0f;
            x += S->md_bp[k] * (k ? 0.6f : 1.0f);
        }
        x *= 2.0f;
        break;
    }
    case T_RUMBLE: {                             /* rumble: brown noise, low and dark, under the note: SHAPE deeper .. rougher */
        S->r1lp = S->r1lp * 0.9985f + noise_bi(&S->noise) * 0.045f;
        float fo = clampf(2.0f * PI_F * inc * (0.5f + 2.5f * shp) * clampf(1.0f + fmv + po, 0.2f, 4.0f), 0.0005f, 0.5f);
        S->r2lp += fo * (S->r1lp - S->r2lp); S->r2bp += fo * (S->r2lp - S->r2bp);
        x = S->r2bp * 1.2f + exc * 0.2f;
        break;
    }
    case T_DIGINOISE: {                          /* digital noise: random steps held at the note's multiples, few bits: chirps
                                                  * and fizz: SHAPE slow and coarse .. quick and fine */
        S->ph += inc * (1.0f + shp * 23.0f) * clampf(1.0f + fmv + po, 0.1f, 4.0f);
        if (S->ph >= 1.0f) {
            S->ph -= fm_floorf(S->ph);
            float lv = 2.0f + shp * 14.0f;      /* (the steps: 2 .. 16 levels) */
            S->hold = fm_floorf((noise_bi(&S->noise) * 0.5f + 0.5f) * lv) / (lv - 1.0f) * 2.0f - 1.0f;
        }
        x = S->hold * 0.8f + exc * 0.2f;
        break;
    }
    case T_METAL: {                              /* metal: six squares out of tune with each other (an 808's cymbal), at the
                                                  * note's register, rung through a band: SHAPE dark .. bright */
        static const float MR[6] = { 1.0f, 1.4471f, 1.6170f, 1.9265f, 2.5028f, 2.6637f };
        float ic = inc * 4.0f * clampf(1.0f + fmv, 0.1f, 4.0f), *pp[6] = { &S->ph, &S->ph2, &S->gp[0], &S->gp[1], &S->gp[2], &S->gp[3] }, sum = 0.0f;
        for (int k = 0; k < 6; k++) { float *q = pp[k]; *q += ic * MR[k]; *q -= fm_floorf(*q); sum += *q < 0.5f ? 1.0f : -1.0f; }
        float fo = clampf(2.0f * PI_F * inc * 8.0f * (1.0f + 2.0f * shp), 0.05f, 0.9f);
        S->r1lp += fo * S->r1bp; float hp = sum * 0.16f + exc * 0.2f - S->r1lp - 0.9f * S->r1bp; S->r1bp += fo * hp;
        x = S->r1bp + hp * 0.25f;
        break;
    }
    case T_BREATH: {                             /* breath: noise through two formants, a whisper's vowel SHAPE's, fluttering */
        float v = clamp01(shp + (fmv + po) * 0.25f) * 4.0f; int vi = (int)v; if (vi > 3) vi = 3; float vf = v - (float)vi;
        static const float F1[5] = { 800, 400, 300, 450, 330 }, F2[5] = { 1150, 2000, 2300, 800, 1000 };   /* a e i o u */
        float k1 = 2.0f * PI_F * (F1[vi] + (F1[vi + 1] - F1[vi]) * vf) / SR, k2 = 2.0f * PI_F * (F2[vi] + (F2[vi + 1] - F2[vi]) * vf) / SR;
        float w = noise_bi(&S->noise) + exc * 0.5f;
        S->r1lp += k1 * S->r1bp; float h1 = w - S->r1lp - 0.25f * S->r1bp; S->r1bp += k1 * h1;
        S->r2lp += k2 * S->r2bp; float h2 = w - S->r2lp - 0.3f * S->r2bp; S->r2bp += k2 * h2;
        S->ph += 4.3f / SR; if (S->ph >= 1.0f) S->ph -= 1.0f;
        S->sw += (noise_bi(&S->noise) - S->sw) * 0.0008f;
        x = (S->r1bp + 0.7f * S->r2bp) * 0.35f * (0.85f + 0.15f * sine_c(S->ph) + S->sw * 0.3f);
        break;
    }
    /* v2.1's engines (the owner's) */
    case T_808: {                                /* an 808's bass: a sine dropping into its note from above at each note, then
                                                  * driven: SHAPE clean .. saturated */
        S->sw *= 0.9992f;                        /* (the drop: ~30 ms) */
        float ic = inc * (1.0f + 2.5f * S->sw * S->sw) * clampf(1.0f + fmv, 0.05f, 4.0f);
        S->ph += ic; S->ph -= fm_floorf(S->ph);
        float y = sine_c(S->ph + po), g = 1.0f + shp * 7.0f;
        x = fm_tanhf(y * g) / fm_tanhf(g);
        break;
    }
    case T_BONGO: {                              /* west-coast: a sine bent by its own modulator (at a ratio the variant picks)
                                                  * and folded, through its own low-pass gate struck by each note (a vactrol:
                                                  * quick open, slower close): bubbly, plonking: SHAPE the fold and the bend */
        static const float BR[4] = { 1.0f, 1.5f, 2.0f, 3.5f };
        if (S->exc > 0.0f) { S->hold = S->exc; S->exc = 0.0f; }
        S->fb += (S->hold - S->fb) * (S->hold > S->fb ? 0.006f : 0.0015f);   /* (the vactrol: ~4 ms open, a pluck, never a click) */
        S->hold *= 0.9996f;
        float ic = inc * clampf(1.0f + fmv, 0.05f, 4.0f);
        S->ph += ic; S->ph -= fm_floorf(S->ph); S->ph2 += ic * BR[sp->var & 3]; S->ph2 -= fm_floorf(S->ph2);
        float m = sine_c(S->ph2) * (0.1f + 0.9f * shp) * (0.4f + 0.6f * S->fb);
        float y = sine_c(S->ph + po + m * 0.6f);
        y = sine_c(y * (0.25f + 0.75f * shp) * (0.5f + 0.5f * S->fb));   /* (the folder: past a quarter turn, folding back) */
        float fo = clampf(2.0f * PI_F * (80.0f + 7000.0f * S->fb * S->fb) / SR, 0.005f, 0.9f);
        S->r1lp += fo * (y - S->r1lp);
        x = S->r1lp * (0.25f + 0.75f * S->fb);
        break;
    }
    case T_SPECTRAL: {                           /* a spectral resonator: six resonances on the note's scale (root, octave,
                                                  * fifth, two octaves, its third and fifth), breathed on by noise and struck
                                                  * by each note, each partial shimmering slowly: SHAPE dark and few .. bright,
                                                  * narrow, many */
        float rs[6] = { 1.0f, S->md_r[1], S->md_r[2], S->md_r[3], S->gra[0], S->gra[1] };
        float in = noise_bi(&S->noise) * (0.004f + 0.01f * shp) + exc * 0.05f;
        if (S->exc > 0.0f) { if (S->hold <= 0.0f) S->hold = S->exc; S->hcnt += 1.0f / 48.0f; in += S->hold * 0.05f * sine_c(S->hcnt * 0.5f); if (S->hcnt >= 1.0f) { S->exc = 0; S->hold = 0; S->hcnt = 0; } }
        float qd = 0.02f - 0.017f * shp, sum = 0.0f;
        S->rot += 0.11f / SR; if (S->rot >= 1.0f) S->rot -= 1.0f;
        float *amp[6] = { &S->gp[0], &S->gp[1], &S->gp[2], &S->gp[3], &S->grs[0], &S->grs[1] };
        if ((S->kstrike++ & 31) == 0)            /* (the shimmer's levels: every 32 samples, slow enough) */
            for (int k = 0; k < 6; k++) *amp[k] = (0.6f + 0.4f * sine_c(S->rot * (float)(k + 1) + 0.17f * (float)k)) / (1.0f + 0.3f * (float)k);
        float *lp[6] = { &S->md_lp[0], &S->md_lp[1], &S->md_lp[2], &S->md_lp[3], &S->r1lp, &S->r2lp }, *bp[6] = { &S->md_bp[0], &S->md_bp[1], &S->md_bp[2], &S->md_bp[3], &S->r1bp, &S->r2bp };
        for (int k = 0; k < 6; k++) {
            if (k >= 2 + (int)(shp * 4.99f)) break;   /* (SHAPE: how many) */
            float fo = 2.0f * PI_F * inc * rs[k] * clampf(1.0f + (fmv + po) * 0.2f, 0.5f, 2.0f);
            if (fo > 1.2f) break;
            *lp[k] += fo * *bp[k]; float hp = in - *lp[k] - qd * *bp[k]; *bp[k] += fo * hp;
            if (!(fm_fabsf(*bp[k]) < 8.0f)) *bp[k] = *lp[k] = 0.0f;
            sum += *bp[k] * *amp[k];
        }
        x = sum * (0.4f + 1.2f * qd * 20.0f) * 10.0f;
        break;
    }
    case T_FREEZE: {                             /* granular freeze: three grains read from the garden's own sound of the last
                                                  * few seconds (the other oscillators', never its own), around a moment held at
                                                  * each note, an octave up or down now and then: SHAPE the grains short and
                                                  * scattered .. long and smeared */
        if (S->exc > 0.0f) {                     /* (a note: a new moment, a little back in time) */
            S->exc = 0.0f;
            S->sw = (float)((fz_w - (int)(FZ_RATE * (0.15f + 1.1f * (noise_bi(&S->noise) * 0.5f + 0.5f))) + FZ_N) % FZ_N);
        }
        float len = FZ_RATE * (0.03f + 0.32f * shp), spread = FZ_RATE * (0.4f - 0.3f * shp);
        x = 0.0f;
        for (int g = 0; g < 3; g++) {
            S->gw[g] += 1.0f / len * 0.5f;       /* (each grain through its window; (half-rate buffer) */
            if (S->gw[g] >= 1.0f) {
                S->gw[g] -= 1.0f;
                S->gp[g] = S->sw + (noise_bi(&S->noise)) * spread;
                uint32_t r = xs(&S->noise) % 8u; S->gra[2 + (g & 1)] = r == 0 ? 2.0f : r == 1 ? 0.5f : 1.0f;
            }
            float rt = (g == 2) ? 1.0f : S->gra[2 + g];
            S->gp[g] += 0.5f * rt * clampf(1.0f + (fmv + po) * 0.1f, 0.5f, 2.0f);
            float pos = S->gp[g]; while (pos < 0.0f) pos += (float)FZ_N; while (pos >= (float)FZ_N) pos -= (float)FZ_N;
            int i0 = (int)pos; float fr = pos - (float)i0; int i1 = i0 + 1 >= FZ_N ? 0 : i0 + 1;
            float v = from16(fz_buf[i0]) + (from16(fz_buf[i1]) - from16(fz_buf[i0])) * fr;
            float w = 0.5f - 0.5f * sine_c(S->gw[g] + 0.25f);   /* (a Hann window: never an edge) */
            x += v * w;
        }
        x *= 0.9f + exc * 0.1f;
        break;
    }
    case T_TERRAIN: {                            /* TERRAIN: an orbit (two sines, the second at a whole-number ratio, slowly
                                                  * turning) round a folded surface, read as the wave: in tune, its colour
                                                  * always moving; SHAPE the folds */
        static const float TR[8] = { 1.0f, 2.0f, 3.0f, 1.0f, 2.0f, 4.0f, 1.0f, 3.0f };
        S->ph += inc * clampf(1.0f + fmv, 0.05f, 4.0f); S->ph -= fm_floorf(S->ph);
        S->rot += (0.08f + 0.1f * (float)(sp->var & 1u)) * (1.0f / SR); if (S->rot >= 1.0f) S->rot -= 1.0f;
        float ph = S->ph + po, X = sine_c(ph), Y = sine_c(ph * TR[sp->var & 7] + S->rot);
        float z = sine_c(0.25f * X + (0.2f + 1.3f * shp) * X * Y);
        S->r1lp += clampf(1.0f - inc * 10.0f, 0.25f, 1.0f) * (z - S->r1lp);
        x = S->r1lp;
        break;
    }
    case T_PING: {                               /* a resonance struck (a short soft push, never a one-sample click) */
        float fo = clampf(2.0f * PI_F * inc * clampf(1.0f + (fmv + po) * 0.6f, 0.2f, 3.0f), 0.002f, 0.9f), qd = 0.12f - 0.115f * shp;
        float in = 0;
        if (S->exc > 0.0f) { if (S->hold <= 0.0f) S->hold = S->exc; S->hcnt += 1.0f / 32.0f; in = S->hold * 0.5f / fo * 0.056f * sine_c(S->hcnt * 0.5f); if (S->hcnt >= 1.0f) { S->exc = 0; S->hold = 0; S->hcnt = 0; } }
        S->r1lp += fo * S->r1bp; float hp = in + exc * qd - S->r1lp - qd * S->r1bp; S->r1bp += fo * hp;
        if (!(fm_fabsf(S->r1bp) < 8.0f)) { S->r1bp = S->r1lp = 0.0f; }   /* (an EXCITE loop never runs away) */
        x = S->r1bp;
        break;
    }
    case T_SUB: {
        float ic = inc * clampf(1.0f + fmv, 0.05f, 4.0f);
        S->ph += ic; if (S->ph >= 1.0f) S->ph -= 1.0f;
        float rp = S->ph + po; rp -= fm_floorf(rp);
        float q2 = rp - 0.5f; if (q2 < 0) q2 += 1.0f;
        float sq = (rp < 0.5f ? 1.0f : -1.0f) + blep_(rp, ic) - blep_(q2, ic), si = sine_c(rp);
        x = sq * 0.6f + (si - sq * 0.6f) * shp;
        break;
    }
    case T_BUBBLE:
        S->ph += inc * clampf(1.0f + fmv, -2.0f, 4.0f); S->ph -= fm_floorf(S->ph);
        x = sine_c(S->ph + po);
        break;
    case T_VOICE: {                              /* a pulse through two formants, the vowel SHAPE's: a gurgle when it moves */
        float ic = inc * clampf(1.0f + (fmv + po) * 0.3f, 0.2f, 3.0f);
        S->ph += ic; if (S->ph >= 1.0f) S->ph -= 1.0f;
        float q2 = S->ph - 0.3f; if (q2 < 0) q2 += 1.0f;
        float pul = (S->ph < 0.3f ? 1.0f : -0.43f) + blep_(S->ph, ic) - 0.715f * blep_(q2, ic) + exc * 0.7f;
        float v = clamp01(shp + (fmv + po) * 0.25f) * 4.0f; int vi = (int)v; if (vi > 3) vi = 3; float vf = v - (float)vi;
        static const float F1[5] = { 800, 400, 300, 450, 330 }, F2[5] = { 1150, 2000, 2300, 800, 1000 };   /* a e i o u */
        float k1 = 2.0f * PI_F * (F1[vi] + (F1[vi + 1] - F1[vi]) * vf) / SR, k2 = 2.0f * PI_F * (F2[vi] + (F2[vi + 1] - F2[vi]) * vf) / SR;
        S->r1lp += k1 * S->r1bp; float h1 = pul - S->r1lp - 0.18f * S->r1bp; S->r1bp += k1 * h1;
        S->r2lp += k2 * S->r2bp; float h2 = pul - S->r2lp - 0.22f * S->r2bp; S->r2bp += k2 * h2;
        x = (S->r1bp + 0.6f * S->r2bp) * 0.5f;
        break;
    }
    case T_KEYS: {                               /* an electric piano's chord: four tones, each a sine pushed by itself (its
                                                  * bark, SHAPE's, brightest at the strike), struck and fading over seconds */
        static const float W[4] = { 1.0f, 0.85f, 0.75f, 0.65f };
        float ic = inc * clampf(1.0f + fmv, -2.0f, 4.0f);
        if (S->kstrike) { S->kenv += (S->kt - S->kenv) * 0.008f; if (fm_fabsf(S->kt - S->kenv) < 0.01f) S->kstrike = 0; }
        else S->kenv *= 0.99998f;                /* (~1.1 s to a third) */
        float idx = shp * shp * 0.55f * (0.25f + 0.75f * S->kenv), sum = 0.0f;
        for (int t = 0; t < 4; t++) {
            S->kp[t] += ic * S->kr[t]; S->kp[t] -= fm_floorf(S->kp[t]);
            sum += W[t] * sine_c(S->kp[t] + idx * sine_c(S->kp[t]) + po);
        }
        x = sum * 0.36f * (0.12f + 0.88f * S->kenv);
        break;
    }
    default: {                                   /* BITS: a square (a saw) at fewer samples and fewer bits */
        float ic = inc * clampf(1.0f + fmv, 0.05f, 4.0f);
        S->ph += ic; if (S->ph >= 1.0f) S->ph -= 1.0f;
        float rp = S->ph + po; rp -= fm_floorf(rp);
        float raw = sp->var & 1u ? 2.0f * rp - 1.0f : (rp < 0.5f ? 0.8f : -0.8f);
        S->hcnt += 1.0f - shp * 0.965f;
        if (S->hcnt >= 1.0f) { S->hcnt -= fm_floorf(S->hcnt); float qn = 2.0f + (1.0f - shp) * 30.0f; S->hold = (float)(int)(raw * qn) / qn; }
        S->r1lp += 0.62f * (S->hold - S->r1lp);
        x = S->r1lp;
        break;
    }
    }
    return x;
}

/* ENTROPY (v1.7, the owner's: "like pulse width or waveform shape modulation", "from the softer to the more extreme"):
 * 0..40 the cycle warped, squeezed towards its start (a pulse width for every type with a phase: twice a gentle curve,
 * so nothing jumps); 30..70 the wave bent lopsided (pushed off centre into a soft clip: hollow, then buzzing; its offset
 * followed out); 60..100 disordered (its level grained by noise, and its pitch wandering, above, in control_src) */
static inline float ent_warp(const Src *S, float en)
{
    /* (v1.7.1, the owner's: "almost nothing happening": a Casio CZ's phase distortion, the cycle's first half squeezed
     * down to 6 % of it at the top (a curve, ph / (ph + (1 - ph) q), smooth so it doesn't spit aliases)) */
    float q = 1.0f - 0.94f * clamp01(en * 2.5f), ph = S->ph + S->inc; ph -= fm_floorf(ph);
    float y = ph / (ph + (1.0f - ph) * q);
    return y - ph;
}
static inline float ent_after(Src *S, float x, float en)
{
    float ba = clamp01((en - 0.3f) * 2.5f);
    S->ent_w += ((ba > 0.0f ? 1.0f : 0.0f) - S->ent_w) * 0.0005f;
    if (ba > 0.0f) {
        float y = (soft_clip((x + S->eb_o) * S->eb_g) - S->eb_so) * S->eb_nk;
        x += (y - x) * ba;
    }
    if (S->ent_w > 0.0001f) { S->ent_dc += (x - S->ent_dc) * 0.0008f; x -= S->ent_dc * S->ent_w; }
    float da = clamp01((en - 0.6f) * 2.5f);
    if (da > 0.0f) {                             /* (v1.7.1: the level grained right down to nothing and back; the wave held
                                                  * a sample or a few at random (a rough, aliasing grit, still bright) and its
                                                  * steps coarsened, from 64 a side down to 3 at the top: it crackles and breaks) */
        S->ent_r = S->ent_r * 1664525u + 1013904223u;
        float rn = (float)(int32_t)S->ent_r * (1.0f / 2147483648.0f);
        x *= 1.0f + da * rn;
        if (--S->ent_hc <= 0) { S->ent_hv = x; S->ent_hc = 1 + (int)((float)(S->ent_r >> 30) * da); }
        float L = 64.0f - 61.0f * da;
        float hq = (float)(int32_t)(S->ent_hv * L + (S->ent_hv >= 0.0f ? 0.5f : -0.5f)) / L;
        x += (hq - x) * da;
    }
    return x;
}

void engine_block_patch(Engine *e)
{
    Patch *p = e->p;
    int n = e->nblk, nsub = n / BLK;
    uint32_t c0 = e->clock ? e->clock() : 0;
    float *oL = e->dry[e->dcur][0], *oR = e->dry[e->dcur][1];
    /* TANGLE: the cables' depth (0 none, 50 as dealt, 100 twice) */
    float T = (float)p->tangle * 0.01f, tg = (T < 0.5f ? T * 2.0f : 1.0f + (T - 0.5f) * 2.0f) * clampf(1.0f + e->l_tangle, 0.0f, 2.5f);
    /* the cables in use this block: from, to (an oscillator and its input, or a cutoff), the amount gliding across it */
    int cf[NCAB], ct[NCAB], ck[NCAB], ci[NCAB], nc = 0; float ca[NCAB], cd[NCAB];
    for (int i = 0; i < NCAB; i++) {
        const Cable *c = pcab_c(p, i);
        if (c->from >= NSRC) { e->cab_lvl[i] = c->on ? (float)c->amt * 0.01f : 0.0f; continue; }   /* (a sequencer's: above, at the
                                                  * control rate) */
        float want = c->on ? (float)c->amt * 0.01f * tg : 0.0f;
        float Dh = clamp01(((float)p->drift * 0.01f - 0.5f) * 2.0f);
        if (c->on && (T > 0.0f || Dh > 0.0f)) {   /* TANGLE: each cable's depth wandering too, tangling and untangling by
                                                  * itself (more as TANGLE turns up, and DRIFT past halfway) */
            float v = drift_step(&e->cw[i], &e->rng, (float)n / SR * (1.0f + 3.0f * Dh));
            want *= clampf(1.0f + v * (T * 0.8f + Dh * 0.9f), 0.0f, 2.5f);
        }
        if (c->on && ((c->to < DST_LP && c->from == c->to / NKINDS) || (c->to >= DST_EXC && c->to < DST_RVS && c->from == (c->to - DST_EXC) % NSRC))) want = fm_minf(want, 0.9f);   /* (into itself: feedback, held in) */
        float a0 = e->cab_lvl[i];
        e->cab_lvl[i] = want;
        if (want <= 0.0f && a0 <= 0.0f) continue;
        cf[nc] = c->from; ct[nc] = c->to < DST_LP ? c->to / NKINDS : c->to; ck[nc] = c->to < DST_LP ? c->to % NKINDS : -1;
        if (c->to >= DST_EXC && c->to < DST_FOL) { ct[nc] = c->to - DST_EXC; ck[nc] = CK_EXCITE; }
        else if (c->to >= DST_FOL && c->to < DST_ENT) { ct[nc] = c->to - DST_FOL; ck[nc] = CK_FOLLOW; }
        else if (c->to >= DST_ENT && c->to < DST_RVS) { ct[nc] = c->to - DST_ENT; ck[nc] = CK_ENT; }
        else if (cab_ctl(c->to)) { ct[nc] = 0; ck[nc] = CK_CTL; }
        ci[nc] = i; ca[nc] = a0; cd[nc] = (want - a0) / (float)n; nc++;
    }
    /* VOICES: ONE, every oscillator through the one voice; PAIRS, each sequencer's two through their own (an oscillator
     * neither plays, the first's; one both play, the first's) */
    e->nv = p->vmode == VM_EACH ? NSRC : p->vmode == VM_PAIRS ? 2 : 1;
    const int each = e->nv == NSRC;
    for (int s = 0; s < NSRC; s++) {
        int g = each ? s : 0;
        if (e->nv == 2 && p->q[0].to[0] != s && p->q[0].to[1] != s && (p->q[1].to[0] == s || p->q[1].to[1] == s)) g = 1;
        e->grp[s] = g;
    }
    float beat = e->beat0, dbeat = e->rate * (float)BLK / (float)TPB, dts = (float)BLK / SR;
    const int al = p->algo < NUM_ALGOS ? p->algo : 0;
    int ei = 0;
    for (int i = 1; i < e->nq; i++) { Ev v = e->q[i]; int j = i; while (j > 0 && ((int32_t)(e->q[j - 1].tick - v.tick) > 0 || (e->q[j - 1].tick == v.tick && e->q[j - 1].sub > v.sub))) { e->q[j] = e->q[j - 1]; j--; } e->q[j] = v; }
    for (int sb = 0; sb < nsub; sb++) {
        float tnow = e->frac + e->rate * (float)((sb + 1) * BLK);   /* (in ticks from the block's start) */
        while (ei < e->nq && (float)(int32_t)(e->q[ei].tick - e->tick) + e->q[ei].sub <= tnow) { start_note(e, &e->q[ei]); ei++; }
        uint32_t tk = e->tick + (uint32_t)tnow;
        for (int v = 0; v < NSRC; v++) { Voice *V = &e->V[v]; if (V->off_on && (int32_t)(tk - V->off_tick) >= 0) { V->off_on = 0; const int vc = vca_of(e, v); if ((vc == V_GATE || vc == V_LEGATO) && V->stage && V->stage < 3) V->stage = 3; } }
        for (int s = 0; s < NSRC; s++) { Src *S = &e->S[s]; float mt = MUTED(e, s) ? 0.0f : 1.0f; S->mute_g += (mt - S->mute_g) * 0.12f;
            if (S->own_on && (int32_t)(tk - S->own_off) >= 0) S->own_on = 0; }
        /* VOICES ONE: one envelope opened by either sequencer, but each oscillator lives only from its own notes (its own
         * attack and decay, on the envelope's times): never a bass held at its last note droning under the lead's */
        const int own_gate = e->nv == 1 && p->vca != V_DRONE, own_hold = p->vca == V_GATE || p->vca == V_LEGATO;
        const float own_k = fm_sqrtf(e->dec_k);  /* (its own fall twice the envelope's time: on its own note the two together
                                                  * barely shorter than the envelope alone) */
        e->tk_now = tk;
        control_mods(e, beat, dts);
        for (int s = 0; s < NSRC; s++) control_src(e, s);
        control_voice(e);
        /* ALGORITHM: each modulator's depth, its LEVEL (squared, up to ~10 radians), brightest at the note's start and
         * settling as its voice's FILTER ENV falls (a DX's modulator envelope, roughly), glided across the sub-block */
        float aix[NSRC] = { 0, 0, 0, 0 };
        if (al) {
            for (int m = 0; m < NSRC; m++) {
                if (algo_is_mod(al, m)) {
                    float lv = (float)p->s[m].level * 0.01f, fe = e->V[e->grp[algo_root(al, m)]].fenv;
                    float want = lv * lv * 3.2f * (0.35f + 0.65f * fe) * e->S[m].mute_g;
                    e->aix_s[m] += (want - e->aix_s[m]) * 0.3f; aix[m] = e->aix_s[m];
                } else e->aix_s[m] = 0.0f;
            }
        }
        /* SPACE's sends (v2.2): each oscillator's own, moved by the wiring and by how hard its note was, glided; a voice
         * holding several (VOICES ONE, PAIRS) sends as they do together, weighed by their levels */
        float vr[NSRC] = { 0, 0, 0, 0 }, ve[NSRC] = { 0, 0, 0, 0 }, vrd[NSRC], ved[NSRC];
        {   float r0[NSRC] = { 0, 0, 0, 0 }, e0[NSRC] = { 0, 0, 0, 0 }, r1[NSRC] = { 0, 0, 0, 0 }, e1[NSRC] = { 0, 0, 0, 0 }, wt[NSRC] = { 0, 0, 0, 0 };
            const float rv = (float)spc_get(p, SPC_RVEL) * (3.0f / 7.0f), ev = (float)spc_get(p, SPC_EVEL) * (3.0f / 7.0f);
            for (int s = 0; s < NSRC; s++) {
                Src *S = &e->S[s]; const float hv = S->vn > 0.0f ? S->vn - 0.62f : 0.0f, w = (float)p->s[s].level + 0.01f; const int g = e->grp[s];
                float a = clamp01(((float)p->s[s].rsend * 0.01f + S->l_rvs) * clampf(1.0f + rv * hv, 0.0f, 2.0f)), b = clamp01(((float)p->s[s].esend * 0.01f + S->l_ecs) * clampf(1.0f + ev * hv, 0.0f, 2.0f));
                r0[g] += S->rs * w; e0[g] += S->es * w; wt[g] += w;
                S->rs += (a * a * 1.4f - S->rs) * 0.12f; S->es += (b * b * 1.4f - S->es) * 0.12f;
                if (S->rs < 1e-6f) S->rs = 0.0f;
                if (S->es < 1e-6f) S->es = 0.0f;
                r1[g] += S->rs * w; e1[g] += S->es * w;
            }
            for (int v = 0; v < e->nv; v++) {
                float iw = wt[v] > 0.0f ? 1.0f / wt[v] : 0.0f;
                vr[v] = r0[v] * iw; ve[v] = e0[v] * iw; vrd[v] = (r1[v] * iw - vr[v]) / (float)BLK; ved[v] = (e1[v] * iw - ve[v]) / (float)BLK;
            }
        }
        float *oRs = e->snd[e->dcur][0] + sb * BLK, *oEs = e->snd[e->dcur][1] + sb * BLK;
        int heard[NSRC];                         /* (EACH: the oscillators heard, each through its own voice) */
        for (int s = 0; s < NSRC; s++) heard[s] = p->s[s].level && !(al && algo_is_mod(al, s));
        beat += dbeat;
        for (int j = 0; j < BLK; j++) {
            /* the envelopes, each voice's */
            for (int v = 0; v < e->nv; v++) {
                Voice *V = &e->V[v];
                const int vca = vca_of(e, v);
                if (V->stage == 1) { V->env += e->att_k * (1.15f - V->env); if (V->env >= 1.0f) { V->env = 1.0f; V->stage = 2; } }
                else if (V->stage == 2) { if (vca == V_ENV) V->env *= e->dec_k; else if (vca == V_DRONE) V->env += (1.0f - V->env) * 0.0005f; else V->env += (0.85f - V->env) * 0.0005f; }
                else if (V->stage == 3) { if (vca == V_DRONE) V->stage = 2; else V->env *= e->dec_k; }
                else if (vca == V_DRONE) { V->stage = 2; if (V->vel < 0.01f) V->vel_t = 0.85f; }   /* (a drone: always open, playing or
                                                  * stopped; faded in over ~50 ms the first time) */
                if (V->env < 1e-5f && V->stage >= 2 && vca != V_DRONE) { V->env = 0; V->stage = 0; }
                V->vel += (V->vel_t - V->vel) * 0.004f;  /* (~5 ms: a new note's level glided to, never stepped) */
                /* FILTER ENV: the low-pass's own, each note's (a tied LEGATO note's aside) */
                if (V->fstage == 1) { V->fenv += e->fatt_k * (1.15f - V->fenv); if (V->fenv >= 1.0f) { V->fenv = 1.0f; V->fstage = 2; } }
                else if (V->fstage == 2) { V->fenv *= V->acc ? e->fdec_k * e->fdec_k : e->fdec_k;   /* (accented: twice as quick) */ if (V->fenv < 1e-5f) { V->fenv = 0; V->fstage = 0; } }
            }
            /* the cables: each oscillator's inputs from the others' last sample (and the cutoffs') */
            float fmv[NSRC] = { 0, 0, 0, 0 }, pmv[NSRC] = { 0, 0, 0, 0 }, sh[NSRC] = { 0, 0, 0, 0 }, am[NSRC] = { 1, 1, 1, 1 }, ex[NSRC] = { 0, 0, 0, 0 }, en[NSRC] = { 0, 0, 0, 0 }, lpm = 0, hpm = 0;
            int sy[NSRC] = { 0, 0, 0, 0 };
            if (al) for (int c = 0; c < NSRC; c++) {   /* ALGORITHM: each carrier's phase pushed by its modulators (a DX's) */
                uint8_t mm = ALGO_MODS[al][c];
                for (int m = 0; mm; m++, mm >>= 1) if (mm & 1u) pmv[c] += e->S[m].last * aix[m];
            }
            for (int c = 0; c < nc; c++) {
                const Src *F = &e->S[cf[c]]; float x = F->last, a = ca[c]; ca[c] += cd[c];
                switch (ck[c]) {
                case K_FM: fmv[ct[c]] += a * x; break;
                case K_PM: pmv[ct[c]] += a * x; break;
                case K_SHAPE: sh[ct[c]] += a * 0.5f * x; break;
                case K_RING: { float aa = a > 1.0f ? 1.0f : a; am[ct[c]] *= 1.0f + aa * (x - 1.0f); break; }
                case K_SYNC: if (x > 0.0f && F->last2 <= 0.0f && a > 0.05f) sy[ct[c]] = 1; break;
                case CK_EXCITE: ex[ct[c]] += clampf(a * x, -1.5f, 1.5f); break;
                case CK_ENT: en[ct[c]] += a * 0.5f * x; break;
                case CK_CTL: {                   /* (as it's heard: through its voice's envelope) */
                    const Voice *V = &e->V[e->grp[cf[c]]]; float f = fm_fabsf(x) * V->env * V->vel, *fe = &e->cfol[ci[c]];
                    *fe += (f - *fe) * (f > *fe ? 0.02f : 0.0004f); break;
                }
                case CK_FOLLOW: {                /* (the source's loudness followed: quick up, ~60 ms down) */
                    float f = fm_fabsf(x), *fe = &e->cfol[ci[c]];
                    *fe += (f - *fe) * (f > *fe ? 0.02f : 0.0004f);
                    float aa = a > 1.0f ? 1.0f : a; am[ct[c]] *= 1.0f - aa + aa * clamp01(*fe * 2.5f); break;
                }
                default: if (ct[c] == DST_LP) lpm += a * 1.5f * x; else hpm += a * 1.5f * x; break;   /* (a cutoff, at audio rate) */
                }
            }
            /* the four oscillators, running all the time (their cables live whatever the envelope), mixed */
            float sL[NSRC] = { 0, 0, 0, 0 }, sR[NSRC] = { 0, 0, 0, 0 }, gls[NSRC], grs[NSRC];
            for (int s = 0; s < NSRC; s++) {
                Src *S = &e->S[s]; const SrcP *sp = &p->s[s]; const int gv = e->grp[s];
                if (sy[s]) { S->ph = 0; S->ph2 = 0; if (sp->type == T_PING) S->exc = 0.5f; else if (sp->type == T_BUBBLE) S->sw = 1.0f; }
                const float ev = clamp01(S->ent + en[s]);
                float x = osc_tick(S, sp, S->inc, fmv[s], pmv[s] * 0.5f + (ev > 0.001f ? ent_warp(S, ev) : 0.0f), clamp01(S->shp + sh[s]), e->V[gv].env, ex[s]);
                if (ev > 0.3f || S->ent_w > 0.0001f) x = ent_after(S, x, ev);
                x *= am[s];
                if (sy[s]) S->syd = S->last - x;   /* (a SYNC cable's reset: the jump eased over a few samples, not a raw edge) */
                if (S->syd != 0.0f) { x += S->syd; S->syd *= 0.55f; if (fm_fabsf(S->syd) < 1e-5f) S->syd = 0.0f; }
                {   float ax = fm_fabsf(x);      /* (a tangled loop kept in bounds: past 1, softly to at most 1.5) */
                    if (ax > 1.0f) { float o = ax - 1.0f; o = 1.0f + 0.5f * o / (0.5f + o); x = x < 0 ? -o : o; }
                }
                S->last2 = S->last; S->last = x;
                S->wb[j] = x;                    /* (kept for the screen's wave, below) */
                float xo = x;
                if (own_gate) {
                    if (S->own_att) { S->own += (1.02f - S->own) * 0.03f; if (S->own >= 1.0f) { S->own = 1.0f; S->own_att = 0; } }
                    else if (!(own_hold && S->own_on)) S->own *= own_k;
                    xo *= S->own;
                }
                if (sp->type != T_FREEZE) fz_acc += xo * (S->gl + S->gr) * 0.5f * e->V[gv].env * e->V[gv].vel;   /* (FREEZE's ears) */
                if (each) { sL[s] = xo; gls[s] = S->gl; grs[s] = S->gr; }   /* (EACH: through its own filter alone, panned after) */
                else { sL[gv] += xo * S->gl; sR[gv] += xo * S->gr; }
                float ax = fm_fabsf(x * (S->gl + S->gr)); if (ax > S->meter) S->meter = ax;
                S->inc += S->inc_d; S->shp += S->shp_d; S->ent += S->ent_d; S->gl += S->gl_d; S->gr += S->gr_d;
            }
            if (fz_half ^= 1) { fz_buf[fz_w] = to16(soft_clip(fz_acc * 0.5f) * 1.5f); fz_w = fz_w + 1 >= FZ_N ? 0 : fz_w + 1; fz_acc = 0.0f; }   /* (FREEZE's: two
                                                  * samples' worth into one, softly bounded) */
            /* the voice's filter: the low-pass (its cutoff moved by the cables, the envelope (SQUELCH) and the LFOs), the
             * high-pass; then the envelope */
            /* (both always running, faded in and out over ~7 ms as LOW PASS opens fully or HIGH PASS comes in: an LFO or
             * DRIFT crossing that line never switches them in with a jump) */
            e->lp_ow += ((e->lp_open ? 1.0f : 0.0f) - e->lp_ow) * 0.003f;
            e->hp_w += ((e->hp_on ? 1.0f : 0.0f) - e->hp_w) * 0.003f;
            float outL = 0, outR = 0, sR_ = 0, sE_ = 0;
            for (int v = 0; v < e->nv; v++) {    /* each voice through its own filter and envelope */
                Voice *V = &e->V[v];
                if (each && !heard[v]) continue;  /* (a hidden modulator: nothing of its own to filter) */
                float sumL = sL[v], sumR = sR[v];
                const int nch = each ? 1 : 2;     /* (EACH: one channel, the pan after the filter) */
                {   /* a four-pole ladder (24 dB an octave, a Moog's), solved without delay (Zavalishin's), its feedback
                     * the RESO, softly saturated as it comes in; the FILTER ENV sweeping it in octaves (SQUELCH up to
                     * ~5), as an analogue's does, so it opens with a snap and closes like a voice */
                    if ((j & 7) == 0) {                  /* (the cutoff's exponential, its tan and the two divisions worked out
                                                  * every 8 samples only, glided between: the device's divisions are dear) */
                        float fo = V->lpf * clampf(1.0f + lpm, 0.08f, 12.0f) * fm_exp2f(V->sq * V->fenv * clampf(1.0f + e->l_sq, 0.0f, 3.0f) + LAD_OCT);
                        float x = fm_minf(0.5f * fo, 1.2f), x2 = x * x, g = x * (15.0f - x2) / (15.0f - 6.0f * x2);   /* (tan, Pade) */
                        float Gt = g / (1.0f + g), G2t = Gt * Gt, it = 1.0f / (1.0f + e->lk * G2t * G2t);
                        V->lGd = (Gt - V->lG) * 0.125f; V->linvd = (it - V->linv) * 0.125f;
                    }
                    V->lG += V->lGd; V->linv += V->linvd;
                    float G = V->lG, iG = 1.0f - G, G2 = G * G, G4 = G2 * G2;
                    float o[2];
                    o[1] = 0.0f;
                    for (int c = 0; c < nch; c++) {
                        float *st = V->lad[c], in = c ? sumR : sumL;
                        float sig = iG * (G2 * G * st[0] + G2 * st[1] + G * st[2] + st[3]);
                        float y4 = (G4 * in + sig) * V->linv;
                        float u = 0.5f * (in - e->lk * y4);   /* (softly saturated: a cubic, no division) */
                        u = u > 1.5f ? 1.0f : u < -1.5f ? -1.0f : u - u * u * u * (4.0f / 27.0f);
                        float y = 2.0f * u;
                        for (int k = 0; k < 4; k++) { float vv = (y - st[k]) * G; y = vv + st[k]; st[k] = y + vv; }
                        if (!(fm_fabsf(st[3]) < 16.0f)) { st[0] = st[1] = st[2] = st[3] = 0.0f; y = 0.0f; }   /* (never runs away) */
                        o[c] = y * e->lcomp;
                    }
                    sumL = o[0] + (sumL - o[0]) * e->lp_ow; sumR = o[1] + (sumR - o[1]) * e->lp_ow;
                }
                {   float ho = clampf(V->hpf * (1.0f + hpm), 0.0005f, 0.85f);
                    V->hlp[0] += ho * V->hbp[0]; float h0 = sumL - V->hlp[0] - 1.2f * V->hbp[0]; V->hbp[0] += ho * h0;
                    float h1 = 0.0f;
                    if (!each) { V->hlp[1] += ho * V->hbp[1]; h1 = sumR - V->hlp[1] - 1.2f * V->hbp[1]; V->hbp[1] += ho * h1; }
                    sumL += (h0 - sumL) * e->hp_w; sumR += (h1 - sumR) * e->hp_w;
                }
                float g = V->env * V->vel;
                float mo;
                if (each) { float y = sumL * g; outL += y * gls[v]; outR += y * grs[v]; mo = y * (gls[v] + grs[v]) * 0.5f; }
                else { outL += sumL * g; outR += sumR * g; mo = (sumL + sumR) * g * 0.5f; }
                sR_ += mo * vr[v]; sE_ += mo * ve[v]; vr[v] += vrd[v]; ve[v] += ved[v];
                V->lpf += V->lpf_d; V->hpf += V->hpf_d;
            }
            int i = sb * BLK + j;
            oL[i] = outL; oR[i] = outR; oRs[j] = sR_; oEs[j] = sE_;
        }
        /* the screen's waves: each oscillator's samples laid on one cycle at its pitch's phase, from the block's first
         * sub-block only (each block catching a different stretch of the cycle, so it fills within a few blocks); the
         * phase carried on through the rest */
        for (int s = 0; s < NSRC; s++) {
            Src *S = &e->S[s];
            uint32_t step = (uint32_t)(S->inc * 4294967296.0f);   /* (the phase in 32-bit fixed point: wrapping by itself) */
            if (sb) { S->wp += step * (uint32_t)BLK; continue; }
            int8_t *w = e->wave[s];
            for (int j = 0; j < BLK; j++) { S->wp += step; w[S->wp >> 26] = (int8_t)(S->wb[j] * 80.0f); }   /* (64 bins: the top 6 bits) */
        }
    }
    int w = 0; for (int i = ei; i < e->nq; i++) e->q[w++] = e->q[i];
    e->nq = w;
    for (int s = 0; s < NSRC; s++) { Src *S = &e->S[s]; float ev = e->V[e->grp[s]].env; e->meter[s] = fm_minf(1.0f, S->meter * 1.5f * ev); S->meter *= 0.6f; e->env_s[s] = ev; }
    e->tick += (uint32_t)(e->frac + e->rate * (float)n); e->frac = e->frac + e->rate * (float)n; e->frac -= fm_floorf(e->frac);
    e->beat = (float)(e->tick % ((uint32_t)TPB * 4096u)) / (float)TPB + e->frac / (float)TPB;
    if (e->clock) e->cost_patch = (float)(e->clock() - c0);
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
        float tp0 = e->tp_amt; e->tp_amt += (tape_t - e->tp_amt) * 0.03f;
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
        const float *dl = &e->dry[e->dcur ^ 1][0][sb * BLK], *dr = &e->dry[e->dcur ^ 1][1][sb * BLK];
        {   /* the DC blocker (~10 Hz): what the oscillators' drives and the tangles leave, out whatever LOW CUT says */
            float cg = e->clean_g, x0 = e->dc_x[0], x1 = e->dc_x[1], y0 = e->dc_y[0], y1 = e->dc_y[1];
            for (int j = 0; j < BLK; j++) {
                cg += (clean_t - cg) * 0.002f;
                float l = dl[j], r = dr[j];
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
                if (env1 > env0) env0 = env1;    /* (rising: the step's own peak from its first sample (it's already here),
                                                  * never a note's attack met by the quiet before it, and cracked) */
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
                        float yl = 0.5f * (fold(lm * inv * fg) + fold(l * inv * fg)) * fnk * ne;
                        float yr = 0.5f * (fold(rm * inv * fg) + fold(r * inv * fg)) * fnk * ne;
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
                for (int j = 0; j < BLK; j++) {
                    float l = bl[j], r = br[j], wl = 0.0f, wr = 0.0f;
                    cb0[w] = l; cb1[w] = r;
                    for (int v = 0; v < 3; v++) {
                        if (e->ch_vw[v] < 0.001f) continue;
                        for (int c = 0; c < 2; c++) {
                            float rp = (float)w - (d0[c][v] + dd[c][v] * (float)j); if (rp < 0.0f) rp += (float)CH_N;
                            int i0 = (int)rp; float fr = rp - (float)i0; i0 &= CH_N - 1; int i1 = (i0 + 1) & (CH_N - 1);
                            const float *cb = c ? cb1 : cb0;
                            float y = (cb[i0] + (cb[i1] - cb[i0]) * fr) * e->ch_vw[v];
                            if (c) wr += y; else wl += y;
                        }
                    }
                    w = (w + 1) & (CH_N - 1);
                    float m = wt0 + wtd * (float)j, dg = dg0 + dgd * (float)j, wg = 0.75f + (dg - 0.35f) * 0.4f;
                    bl[j] = l * (1.0f - dg * m) + wl * vk * wg * m; br[j] = r * (1.0f - dg * m) + wr * vk * wg * m;
                }
            }
            e->ch_w = w;
        }
        {   /* SPACE (v2.2): the REVERB and the ECHO from the sends, added here so COMP, LOW CUT, the dip under Expectation
             * Reality's kick and the leveller hold them with the rest */
            float ts = ETIME_VAL[spc_get(p, SPC_ETIME)];
            ts = (ts < 0.0f ? -ts : ts * 60.0f / fm_maxf(e->bpm, 20.0f)) * fm_exp2f(clampf(e->fx_add[7], -1.0f, 1.0f));
            const int et = spc_get(p, SPC_ETYPE); const float mx = et == EC_PING ? 0.72f : 1.45f;
            while (ts > mx) ts *= 0.5f;          /* (a slow tempo's long ones: halved, still in time) */
            space_run(&spc, &e->snd[e->dcur ^ 1][0][sb * BLK], &e->snd[e->dcur ^ 1][1][sb * BLK], bl, br,
                      spc_get(p, SPC_RTYPE), clamp01((float)spc_get(p, SPC_RDEC) * (1.0f / 15.0f) + e->fx_add[5]), clamp01((float)spc_get(p, SPC_RTONE) * (1.0f / 15.0f) + e->fx_add[6]),
                      et, ts, clamp01((float)spc_get(p, SPC_EREP) * (1.0f / 15.0f) + e->fx_add[8]), e->clean_g);
        }
        {   /* COMP (its ears: quick to rise, slow to fall, as COMP TYPE says), LOW CUT, the top (a gentle slope from ~6 kHz,
             * the air above left to Expectation Reality's hats, aliasing tamed), Expectation Reality's kick (the garden
             * dipping under it, LINK: up to 7 dB, back within an eighth), the leveller's ears */
            const float tc = e->p->s[0].sflags & SX_AIR ? 0.82f : 0.55f;   /* (the top: ~6 kHz, or AIR's ~12) */
            float ce = e->cmp_env, t0 = e->top[0], t1 = e->top[1], dg_ = e->duck_g, du = e->duck, ss = e->lev_ss, pk = e->lev_pk;
            const int con = cmp0 > 0.005f || e->cmp_v > 0.005f;
            float *oL = outL + sb * BLK, *oR = outR + sb * BLK;
            float cmi = 0.0f, bm = 0.0f;
            for (int j = 0; j < BLK; j++) {
                float l = bl[j], r = br[j];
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
                const float gl = fm_exp2f(-e->tl_db * (0.5f / 6.0206f)), gh = 1.0f / gl;   /* (half the tilt each side) */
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
                    float meas = 4.3429f * fm_logf(ehi / elo), want = clampf((air ? -3.0f : TILT_T) - meas, -TILT_MAX, air ? 6.0f : TILT_LIFT);
                    if (engine_raw) want = 0.0f;
                    e->tl_db += (want - e->tl_db) * 0.00025f;   /* (~3 s, a control step at a time) */
                }
            }
            for (int j = 0; j < BLK; j++) bl[j] = svf_hp(&e->lc[1], svf_hp(&e->lc[0], bl[j]));
            for (int j = 0; j < BLK; j++) br[j] = svf_hp(&e->lc[3], svf_hp(&e->lc[2], br[j]));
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
    if (rms < 0.004f) want = e->lev_g;            /* (silence: left as it is) */
    want = fm_minf(want, 0.7f / (e->lev_pk + 1e-4f));   /* (a sparse patch's quiet stretches never pull its notes up past -3 dB) */
    if (engine_raw) want = e->lev_g = 1.0f;
    e->lev_g += (want - e->lev_g) * (want < e->lev_g ? 0.05f : 0.004f);   /* (down quicker than up: up over ~1.5 s) */
    if (e->clock) e->cost_fx = (float)(e->clock() - c0);
}
