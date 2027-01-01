/* SPDX-License-Identifier: MPL-2.0 */
/* Bubble Gardens: the engine (engine.h). Click-free throughout, as After Images' and Expectation Reality's: every
 * control value slides a sample at a time across its control step, a note starts its envelope from wherever the last
 * one left it (never from a jump to zero), a muted source fades, the punch-ins cross over in a few milliseconds. */
#include "engine.h"
#include "plat.h"                       /* (PLAT_POOL: FREEZE's 108 KB in the pool, not the 96 KB of RAM) */

const char *const PU_NAME[NUM_PU] = { "", "HIGH-PASS", "REVERB, FULL", "CABLES, FULL", "FREEZE", "STUTTER", "RATCHET", "HALF TIME",
    "DOUBLE TIME", "OCTAVE DOWN", "OCTAVE UP", "SCATTER", "REVERSE", "LFOS, FULL", "SEQ MODS, FULL", "ECHO, FULL", "LOW-PASS", "SLIDE",
    "SCATTER + STUTTER", "FREEZE" };
const uint8_t KEY_PU[NKEYD] = { PU_HPF, PU_REVERB, PU_ECHO, PU_OCTDN, PU_OCTUP, PU_CABLES, PU_LFOS, PU_DRONE, PU_STUTTER, PU_SCATTER, PU_LPF };   /* (v3.1, the owner's order) */

/* the pool: the engine and the screen's canvas must fit the FM-1's RAM, with room for fm1-base's own */
typedef char engine_fits_the_pool[sizeof(Engine) <= 200u * 1024u ? 1 : -1];

#define LOOK 12                          /* ticks dealt ahead */
int engine_raw;                          /* (tools/render's measuring: 1 no leveller) */


/* each type's level, so they sit together at the same LEVEL (measured in tools/render: `render types`) */
/* (VOICES EACH, v2.1: a voice whose oscillator has HOLD a drone, the rest as VCA says) */
static inline int vca_of(const Engine *e, int v) { return e->nv == NSRC && ((e->p->s[v].sflags & SX_HOLD) || (e->W.sig && (e->p->q[0].gen == WEB_SHORT || e->p->q[0].gen == WEB_RIPPED))) ? V_DRONE : e->p->vca; }

static const float TGAIN[NUM_TYPES] = { 0.39f, 0.58f, 0.46f, 0.46f, 0.62f, 2.42f, 1.17f, 2.58f, 0.70f, 0.58f, 0.60f, 0.52f, 1.25f, 0.86f, 3.1f, 0.55f, 0.62f,
                                         1.29f, 1.93f, 0.66f, 0.82f, 0.55f, 0.59f,   /* (v1.2's six, measured: tools/render types) */
                                         5.0f, 3.5f, 1.4f, 1.47f, 8.0f, 2.4f, 0.76f, 1.47f, 3.7f,
                                         0.41f, 0.79f, 1.45f, 2.0f };   /* (v2.1's engines) */   /* (v2.1's noises, measured; the sparse
                                                  * ones, CRACKLE and RAIN, held under their loudness: their pops never jump out) */

static inline int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static inline float from16(int16_t v) { return (float)v * (1.0f / 16384.0f); }
static inline uint32_t xs(uint32_t *s) { uint32_t x = *s; x ^= x << 13; x ^= x >> 17; x ^= x << 5; return *s = x; }
static inline float noise_bi(uint32_t *s) { return (float)(int32_t)xs(s) * (1.0f / 2147483648.0f); }

/* FREEZE's (v2.1): the garden's own sound of the last ~3 seconds (the oscillators that aren't FREEZE, through their
 * envelopes), at half the rate, 16-bit: 128 KB, in the pool on the device */
/* SMALL (v3.0): the control step's code kept small and by itself. The first core's code all goes through the FM-1's 32 KB
 * instruction cache each 0.7 ms; what doesn't fit is fetched again from the flash every time, at a cost no instruction count
 * shows (DIMENSIONS and ENTITY: 89 % and drops on the device, 73 M instructions here). See tools/icache.sh */
#ifdef __clang__
#define SMALL __attribute__((noinline, minsize))
#else
#define SMALL __attribute__((noinline))
#endif
#define FZ_RATE (SR * 0.5f)
#define NOINL_SMALL SMALL
/* the effect the notes hear: the key held under your finger, else the MATRIX's, else BREAKS's; its octaves beside it */
#ifndef MX_SND
#define MX_SND 0.65f
#define MX_TRL 0.5f
#define MX_TRH 1.0f
#endif
static int mx_pu(int pu, uint32_t m, int au)
{
    const uint32_t s = m >> KD_STUT & 3u;
    return pu ? pu : s == 3u ? PU_SCATST : s == 1u ? PU_STUTTER : s == 2u ? PU_SCATTER : au;
}
static int mx_oct(int pu, uint32_t m) { return (pu == PU_OCTUP || (m >> KD_UP & 1u)) - (pu == PU_OCTDN || (m >> KD_DN & 1u)); }
#define DR_CTL
#include "drone.h"

/* the garden's register: the key's root between C3 and B3 (131-247 Hz), the first pair's notes from there and the
 * second's a third to a fifth above: low mids, layered, under the 2 kHz where Expectation Reality's hats live and
 * above its kick (LOW CUT keeps the garden off the floor) */
static int root_note(const Patch *p) { return 48 + p->key % 12; }

/* CLIPS: the playing clip's own patterns: its seed's salt, its busier or sparser */
static uint32_t cl_salt; static int8_t cl_dens;
#define MUTED(e, s) ((e)->mute[s] | (e)->cmute[s] | ((e)->eased >> (s) & 1u))   /* (yours, HOME's; the clip's; or the guard's) */
/* (v2.6) an oscillator's LEVEL as it plays: with an ALGORITHM on whose carriers are all hidden, those heard at 60, so
 * turning ALGO can't silence a patch (e->lvl, worked out each block) */
static void levels_set(Engine *e)
{
    const Patch *p = e->p; const int al = p->algo < NUM_ALGOS ? p->algo : 0; int any = !al;
    for (int s = 0; s < NSRC; s++) { e->lvl[s] = p->s[s].level; if (al && p->s[s].level && !algo_is_mod(al, s)) any = 1; }
    if (!any) for (int s = 0; s < NSRC; s++) if (!algo_is_mod(al, s)) e->lvl[s] = 60;
}
/* whether it can be heard now: a LEVEL, no ALGORITHM's modulator, not muted, not faded out by EVOLVE */
static int audible(const Engine *e, int s)
{
    const int al = e->p->algo < NUM_ALGOS ? e->p->algo : 0;
    return e->lvl[s] && !algo_is_mod(al, s) && !MUTED(e, s) && e->S[s].ev_t >= 0.2f;
}
int engine_audible(const Engine *e) { int n = 0; for (int s = 0; s < NSRC; s++) n += audible(e, s); return n; }   /* (the tests': 0, nothing
                                                  * can be heard whatever's played) */
#define EPSEED(p) ((p)->pseed ^ cl_salt)
static inline int kick_on(const Patch *p) { return (p->s[1].sflags & SX_KICK) != 0; }   /* (4X4) */
static uint32_t sig_of(const Patch *p, int q)
{
    const SeqP *s = &p->q[q];
    uint32_t h = EPSEED(p) * 2654435761u ^ (uint32_t)q * 0x85EBCA6Bu;
    h ^= (uint32_t)s->gen << 3 ^ (uint32_t)s->len << 8 ^ (uint32_t)s->rate << 14 ^ (uint32_t)s->range << 18 ^ (uint32_t)s->density << 23;
    h ^= (uint32_t)(uint8_t)cl_dens * 0x165667B1u; if (kick_on(p)) h ^= 0x4B1C4B1Cu; if (p->s[1].sflags & SX_ROLL) h ^= 0x2D91A6F3u;
    h ^= (uint32_t)s->muts * 0xC2B2AE35u ^ (uint32_t)SCALES[p->scale % NUM_SCALES].n * 0x27D4EB2Fu;
    return h | 1u;
}
static PatSpec spec_of(const Patch *p, int q)
{
    const SeqP *s = &p->q[q];
    PatSpec ps = { s->gen, s->len, (uint8_t)clampi((int)s->density + cl_dens, 0, 100), s->rate, (uint8_t)seq_range(s->range, SCALES[p->scale % NUM_SCALES].n), p->scale,
                   (uint8_t)(p->s[1].sflags & SX_ROLL ? 2 : p->pers == PERS_FIZZ && !kick_on(p)) };   /* (FIZZ beside Expectation Reality's braindance: its kick on 1 and 3) */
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
    e->frz_pump = 0.9f; e->frz_lvl = 1.05f; e->frz_life = 1.0f;
    e->base = p; e->live = *p; e->p = &e->live;
    rng_seed(&e->rng, p->seed ^ 0xB0BBu);
    for (int s = 0; s < NSRC; s++) {
        Src *S = &e->S[s];
        S->noise = 0x1234567u * (uint32_t)(s + 1) | 1u; S->ent_r = 0x9E3779B9u * (uint32_t)(s + 1); S->note = S->note_t = 60; S->glide_k = 1;
        S->kr[0] = 1.0f; S->kr[1] = 1.189f; S->kr[2] = 1.498f; S->kr[3] = 1.782f;
        S->ty_on = p->s[s].type; S->mute_g = 1; S->ty_g = 1; S->ks_len = 100; S->ks_gl = 1; S->l_lvl = 1;
        S->dp.len = 2.5f + 1.3f * (float)s; S->dt.len = 4.0f + 2.1f * (float)s;
        S->dl.len = 7.0f + 2.3f * (float)s; S->dn.len = 5.0f + 1.9f * (float)s;   /* (each its own pace: they never move together) */
        S->ev_g = S->ev_t = 1.0f; S->dcap = s ? 0.95f : 0.5f;
    }
    levels_set(e);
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
    engine_fx_init(); e->space_g = 1.0f; e->cores = 1;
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

/* 4X4: how long before a sequencer starts its loop again, in ticks (0: as it always ran): a loop that fits the bars as it is; any other
 * length cut off at the end of a bar or two (BLOOM four, hypnotic: a length against the bar), so nine steps are nine and seven */
static SMALL uint32_t kick_cyc(const Patch *p, int q, int len, uint32_t tps)
{
    if (!kick_on(p) || tps > (uint32_t)TPB || (uint32_t)(4 * TPB) % tps) return 0;
    uint32_t b = (uint32_t)(4 * TPB), span = (uint32_t)len * tps; while (b < span) b *= 2u;
    if (b % span) { const uint32_t least = p->pers == PERS_BLOOM ? 4u : 1u + (EPSEED(p) >> (5 + q) & 1u); if (b < least * (uint32_t)(4 * TPB)) b = least * (uint32_t)(4 * TPB); }
    return b;
}
static SMALL uint32_t kick_hash(const Patch *p, uint32_t a, uint32_t b) { uint32_t h = (a + 1u) * 2654435761u ^ (EPSEED(p) + b * 977u); h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; return h * 3266489917u >> 8; }

/* a step's note given to the sequencer's two oscillators (dealt at random), as its VOICING says (a hidden modulator
 * always follows every note, so its FM keeps to its partner's pitch) */
static void voice_note(Engine *e, int q, uint32_t t, float sub, int deg, int vel, int gate, int flags, int step_i, uint32_t tps)
{
    const Patch *p = e->p; const SeqP *sp = &p->q[q]; SeqS *Q = &e->Q[q];
    e->cur_q = (uint8_t)q;                       /* (its events marked as this sequencer's) */
    int a = sp->to[0] % NSRC, b = sp->to[1] % NSRC, bh = e->lvl[b] == 0, ah = e->lvl[a] == 0;
    int to_a = 1, to_b = 1, deg_b = deg; uint32_t tb = t; const uint32_t kc = kick_cyc(p, q, Q->pat.len, tps);   /* (4X4: which one plays, the same each time round) */
    switch (sp->voicing) {
    case VO_HOCKET: to_a = !((kc ? t % kc / tps : Q->count) & 1u); to_b = !to_a; break;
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
        for (int s = 0; s < NSRC; s++) if (e->lvl[s] > 0 && !MUTED(e, s) && !algo_is_mod(al, s)) cand[nc++] = s;
        if (nc) { 
            int k = 0;
            if (!kc) k = rng_int(&e->rng, nc);
            else { const int at = Q->cyc++ % nc; const uint32_t h = kick_hash(p, (uint32_t)(Q->cyc - 1) / (uint32_t)nc, 7u + (uint32_t)q); k = (int)((h + (uint32_t)(h & 256u ? at : nc - at)) % (uint32_t)nc); }   /* (4X4: a
                                                  * shuffled hand at a time, the same every two bars: all of them heard) */
            a = cand[k]; to_a = 1; to_b = 0; }
    }
    if (sp->voicing == VO_CYCLE) {              /* CYCLE: each note to the next heard oscillator, A B C D in turn */
        int cand[NSRC], nc = 0;
        const int own = p->s[1].sflags & SX_ROLL;   /* (SX_ROLL: between its own two, the bass left alone) */
        for (int s = 0; s < NSRC; s++) if (e->lvl[s] > 0 && !MUTED(e, s) && !algo_is_mod(al, s) && (!own || s == p->q[q].to[0] || s == p->q[q].to[1])) cand[nc++] = s;
        if (nc) { a = cand[Q->cyc++ % nc]; to_a = 1; to_b = 0; }
    }
    int n0 = e->nq;
    if (sp->voicing == VO_WSEQ) {               /* WAVE SEQ: the note to every heard oscillator; a spotlight then steps through
                                                  * them within it (control_src) */
        int any = 0;
        for (int s = 0; s < NSRC; s++) if (e->lvl[s] > 0 && !MUTED(e, s) && !algo_is_mod(al, s)) { push_ev(e, t, sub, s, deg, vel, gate, flags); any = 1; }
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
    if (e->pu_eff != e->pu && tps >= (uint32_t)BAR) { }   /* (v2.6: BREAKS leave a sequencer of chords or drones, a bar a step or more, at its own
                                                  * speed: thrown off it for a beat, it missed its chord and was silent for bars) */
    else if (e->pu_eff == PU_HALF) tps *= 2u; else if (e->pu_eff == PU_DOUBLE) tps = tps / 2u < 6u ? 6u : tps / 2u;
    if (e->clip_rate < 0) tps *= 2u; else if (e->clip_rate > 0 && !(kick_on(e->p) && tps <= 24u)) tps = tps / 2u < 6u ? 6u : tps / 2u;   /* (a clip's HALF, its FILL; 4X4: a
                                                  * fill of sixteenths only busier, never a run of thirty-seconds) */
    return tps;
}

/* ARRANGE (v1.5): the cycle in eight parts: GROOVE (two: the bass alone, the filter down), BUILD (two: both, the filter
 * opening), FULL (two: open, a little busier), BREAK (one: the bass out), RISE (one: both, the filter and the busyness
 * climbing into the next cycle). The bass: the sequencer on a BASSLINE, else the one on the lower oscillators */
static int arr_part(const Patch *p, uint32_t t, float *frac)
{
    uint32_t cyc = (uint32_t)(4 * TPB) * (16u << (ARR_BARS(p) - 1)), at = t % cyc;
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
/* TAKE TURNS RANDOM (v2.9, the owner's): each four bars a conversation of its own, in half bars: who plays (1 the first sequencer, 2 the
 * second, 3 both), either way round; the same four bars never twice running. Worked out from the time, so nothing drifts */
static int turns_rnd(const Engine *e, uint32_t t)
{
    static const uint8_t TALK[9][8] = {
        { 1, 1, 2, 2, 1, 1, 2, 2 }, { 1, 1, 1, 1, 2, 2, 2, 2 }, { 1, 2, 1, 2, 1, 1, 2, 2 }, { 1, 1, 1, 1, 2, 2, 3, 3 }, { 3, 3, 3, 3, 1, 1, 2, 2 },
        { 1, 1, 1, 2, 1, 1, 1, 2 }, { 1, 1, 1, 1, 1, 1, 2, 2 }, { 1, 2, 2, 2, 1, 2, 3, 3 }, { 3, 3, 1, 2, 3, 3, 1, 2 } };
    const uint32_t ph = t / (uint32_t)(16 * TPB); uint32_t h[2];
    for (int i = 0; i < 2; i++) { uint32_t x = (ph - (uint32_t)i + 1u) * 2654435761u ^ e->p->seed; x ^= x >> 15; x *= 2246822519u; x ^= x >> 13; x *= 3266489917u; h[i] = x ^ x >> 16; }
    int k = (int)(h[0] % 9u); if (k == (int)(h[1] % 9u)) k = (k + 1 + (int)(h[0] >> 8 & 3u)) % 9;
    const int w = TALK[k][t / (uint32_t)(2 * TPB) & 7u]; return h[0] >> 12 & 1u ? (w & 1) << 1 | w >> 1 : w;
}
static int seq_rests(const Engine *e, int q, uint32_t t)
{
    const Patch *p = e->p;
    int out[NSEQ] = { 0, 0 };
    if (p->arr && p->arr < NUM_ARR && !(p->ext[0] & EXT_CLIPS)) {
        int part = arr_part(p, t, 0), bq = bass_seq(p);
        if (part < 2) out[!bq] = 1;
        else if (part == 6) out[bq] = 1;
    }
    if (out[0] || out[1]) return out[q];
    if (p->cr && p->cr < NUM_CR && !e->clip_alone) {   /* (v2.6: nor while the clip leaves only one of them heard: it had half its
                                                  * bars silent) */
        if (p->cr == CR_RANDOM) return !(turns_rnd(e, t) >> q & 1);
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

/* the patch as it plays: the settings, the playing clip's locks over them */
/* (jump: a new patch's, all at once. Else what would click if it leapt, a clip's lock coming or going: some settings move as a
 * knob spun quickly does, a few at most a block (all the way in about 70 ms, COMP 200); an oscillator's TYPE, or the ALGO, waits
 * a block while what it changes is faded out, and then back in: a dip of ~10 ms) */
/* (v3.4) an oscillator's new TYPE starts from rest: the types share these numbers, each its own use of them. Left from the one before, a FREEZE's
 * place in its sound was a WIND's gust, some thousands of times too strong (five seconds of noise at the limiter), a WIND's wait for its next
 * gust a GLASS's ticking (a faint drone at 459 Hz for a minute), a held sample a PING's first strike */
static void type_fresh(Engine *e)
{
    for (int s = 0; s < NSRC; s++) {
        Src *S = &e->S[s]; const uint8_t t = e->live.s[s].type; if (t == S->ty_on) continue;
        S->ty_on = t; S->fb = S->sw = S->hold = S->hcnt = S->exc = 0.0f; S->r1lp = S->r1bp = S->r2lp = S->r2bp = 0.0f;
        for (int k = 0; k < 4; k++) S->md_lp[k] = S->md_bp[k] = 0.0f;
    }
}
static SMALL void live_make(Engine *e, int jump)
{
#define SL_(f, n) { (uint8_t)__builtin_offsetof(Patch, f), n }
    static const uint8_t SLOW[][2] = { SL_(reso, 8), SL_(lp, 8), SL_(squelch, 8), SL_(comp, 3), SL_(lofi, 8), SL_(lofitype, 8) };
    enum { NSLOW = sizeof SLOW / sizeof SLOW[0] };
    uint8_t was[NSLOW], ty[NSRC], *b = (uint8_t *)&e->live; const uint8_t al = e->live.algo, vm0 = e->live.vmode;
    for (int i = 0; i < NSLOW; i++) was[i] = b[SLOW[i][0]];
    for (int s = 0; s < NSRC; s++) ty[s] = e->live.s[s].type;
    e->live = *e->base; if (e->locks) locks_over(&e->live, e->locks, e->clip & 15);
    if (e->W.sig) for (int s = 0; s < NSRC; s++) if (e->W.ty[s]) e->live.s[s].type = (uint8_t)(e->W.ty[s] - 1);   /* (RIPPED's, swapped by itself) */
    if (jump) { for (int s = 0; s < NSRC; s++) e->S[s].ty_w = 0; type_fresh(e); return; }
    if (e->live.vmode != vm0) { if (dr.dry > 0.0f) { dr.mute = 1; e->live.vmode = vm0; } else dr.mute = 0; }   /* (VOICES: the envelopes change hands, a click
                                                  * mid-note, v3.1: the voices out first, ~15 ms, and back in, the effects' tails ringing on) */
    else dr.mute = 0;
    for (int i = 0; i < NSLOW; i++) { const int o = SLOW[i][0], m = SLOW[i][1], d = (int)b[o] - (int)was[i]; if (d > m) b[o] = (uint8_t)(was[i] + m); else if (d < -m) b[o] = (uint8_t)(was[i] - m); }
    int all = 0; for (int s = 0; s < NSRC; s++) all |= e->S[s].ty_g > 0.05f;
    const int hold = e->live.algo != al && all; if (hold) e->live.algo = al;
    for (int s = 0; s < NSRC; s++) {
        const int h = e->live.s[s].type != ty[s] && e->S[s].ty_g > 0.05f; if (h) e->live.s[s].type = ty[s];
        e->S[s].ty_w = (uint8_t)(h || hold);
    }
    type_fresh(e);
}
static int clip_arr_on(const Engine *e) { const Patch *p = e->p; return (p->ext[0] & EXT_CLIPS) && ((p->arr && p->arr < NUM_ARR) || e->arr_latch); }
static int clip_rnd(const Engine *e);
static uint32_t clip_len(const Engine *e, int k)   /* (ticks: ARRANGE's 16, 32, 64 bars: 4, 8, 16 a clip; OFF 4; a FILL a quarter; RANDOM its own) */
{
    const Patch *p = e->p;
    if (clip_rnd(e)) return (uint32_t)(e->rn_len ? e->rn_len : 4) * (uint32_t)(4 * TPB);
    uint32_t bars = p->arr && p->arr < ARR_RANDOM ? 2u << p->arr : 4u;
    if (CLIP[k].fill) bars = bars / 4u ? bars / 4u : 1u;
    return bars * (uint32_t)(4 * TPB);
}
static int clip_var_of(const Patch *p, int k) { return (p->ext[1 + (k & 15) / 2] >> ((k & 1) * 4)) & 15; }   /* (its re-rolls) */
static void clip_apply(Engine *e, int k)
{
    const Patch *p = e->p; k = (k % NCLIP + NCLIP) % NCLIP;
    e->clip = k; live_make(e, 0);                /* (v2.8: its locks in from here) */
    const int al = p->algo < NUM_ALGOS ? p->algo : 0;
    levels_set(e); e->clip_algo = p->algo;
    e->clip = k; e->clip_var = (uint8_t)clip_var_of(p, k);
    {   uint32_t sl = (uint32_t)CLIP[k].salt + 16u * e->clip_var;   /* (re-rolled: a seed of its own again) */
        cl_salt = sl ? sl * 0x9E3779B1u : 0u; }
    cl_dens = CLIP[k].dens; e->clip_act = (float)CLIP[k].act * 0.01f; e->clip_root = CLIP[k].root; e->clip_rate = CLIP[k].rate;
    int bq = bass_seq(p), low = 0, lead = 0, bed = 0, heard = 0;
    for (int i = 0; i < 2; i++) { low |= 1 << algo_root(al, p->q[bq].to[i] % NSRC); lead |= 1 << algo_root(al, p->q[!bq].to[i] % NSRC); }   /* (v2.6:
                                                  * an ALGORITHM's note goes to its carrier: that's what plays) */
    for (int s = 0; s < NSRC; s++) { if (algo_is_mod(al, s)) continue; if (p->s[s].sflags & SX_HOLD) bed |= 1 << s; if (e->lvl[s]) heard |= 1 << s; }
    int m = 15;
    switch (CLIP[k].mask) {
    case CM_GROOVE: m = low | bed; break;
    case CM_SOLO: m = lead | bed; break;
    case CM_BREAK: m = (15 & ~low) | bed; break;
    case CM_OUTRO: m = (1 << algo_root(al, p->q[!bq].to[0] % NSRC)) | bed; break;
    default: break;
    }
    if (!(m & heard & ~bed)) m = 15;             /* (never only the bed, or nothing) */
    for (int s = 0; s < NSRC; s++) e->cmute[s] = (uint8_t)!(m >> algo_root(al, s) & 1);   /* (its modulators with it) */
    int qh = 0;                                  /* (the sequencers with something heard in it) */
    for (int q = 0; q < NSEQ; q++) {
        const int vo = p->q[q].voicing;
        if (vo == VO_RANDOM || vo == VO_CYCLE || vo == VO_WSEQ) qh |= 1 << q;   /* (these play whichever's heard) */
        for (int i = 0; i < 2; i++) if ((m & heard) >> algo_root(al, p->q[q].to[i] % NSRC) & 1) qh |= 1 << q;
    }
    e->clip_alone = (uint8_t)(qh == 1 || qh == 2);
}
void engine_clip(Engine *e, int k) { if (k >= 0 && k < NCLIP) e->clip_next = k; }
void engine_clip_arrange(Engine *e, int k, int on) { engine_clip(e, k); e->arr_latch = (uint8_t)(on != 0); }
/* CHAIN (v2.8, the owner's): the clips picked play in order, round and round; begun on the clip playing, it carries on from it */
int engine_chained(const Engine *e) { return e->locks && e->locks->nchain >= 2 && e->locks->nchain <= NCHAIN; }
static int chain_next(const Engine *e) { const int i = e->chain_at + 1; return i >= 0 && i < e->locks->nchain ? i : 0; }
void engine_chain(Engine *e, const uint8_t *k, int n)
{
    if (!e->locks) return;
    e->locks->nchain = 0; __asm__ volatile("" ::: "memory");
    if (n < 2) return;
    if (n > NCHAIN) n = NCHAIN;
    for (int i = 0; i < n; i++) e->locks->chain[i] = k[i] & 15;
    int at = e->chain_at; if (at < 0 || at >= n || (k[at] & 15) != e->clip) { at = -1; for (int i = n; i--; ) if ((k[i] & 15) == e->clip) at = i; }   /* (the clip playing, if it's one of them: on from it) */
    e->chain_at = at; e->clip_next = -1; e->arr_latch = 0;
    __asm__ volatile("" ::: "memory"); e->locks->nchain = (uint8_t)n;
}
int engine_clip_after(const Engine *e)       /* (the clip after this one: the one picked, else ARRANGE's next, else the same again) */
{
    if (e->clip_next >= 0) return e->clip_next;
    if (engine_chained(e)) return e->locks->chain[chain_next(e)] & 15;
    if (clip_rnd(e)) return e->rn_on ? e->rn_next : e->clip;
    return clip_arr_on(e) ? CLIP_ORD[e->clip_ord + 1 >= NORD ? 1 : e->clip_ord + 1] : e->clip;
}
int engine_clip_left(const Engine *e)
{
    if (!clip_rnd(e) || !e->rn_on) return 0;
    const int l = (int)e->rn_len - (int)((e->tick - e->clip_t0) / (uint32_t)(4 * TPB)); return l > 0 ? l : 0;
}
/* ARRANGE RANDOM (v2.9, the owner's: "jump to random clips and also randomise the number of bars it plays so it's musical"): any
 * clip, for 2, 4, 8 or 16 bars, always landing back on the transport's four-bar line; never the same one, nor the one before it;
 * never two bare ones running; a BUILD mostly goes to the PEAK, a BREAK often; four times in ten the last bar or two of a
 * phrase given to a FILL */
static int clip_rnd(const Engine *e) { return e->p->arr == ARR_RANDOM && (e->p->ext[0] & EXT_CLIPS) && !engine_chained(e); }
static int rn_dice(Engine *e, int n) { e->rn_r = e->rn_r * 1664525u + 1013904223u; return (int)((e->rn_r >> 16) % (uint32_t)n); }
static int rn_clip(Engine *e, int cur)
{
    static const uint8_t W[NCLIP] = { 2, 10, 10, 10, 8, 10, 9, 9, 7, 0, 6, 6, 7, 8, 0, 2 };   /* (INTRO ... OUTRO, as CLIP_NAME) */
    const unsigned bare = 1u << 0 | 1u << 8 | 1u << 11 | 1u << 12 | 1u << 15;
    if (cur == 4 && rn_dice(e, 10) < 6) return 5;
    if (cur == 8 && rn_dice(e, 10) < 4) return 5;
    int w[NCLIP], sum = 0;
    for (int k = 0; k < NCLIP; k++) { w[k] = k == cur || k == e->rn_prev || (bare >> cur & bare >> k & 1u) ? 0 : W[k]; sum += w[k]; }
    int d = rn_dice(e, sum); for (int k = 0; k < NCLIP; k++) if ((d -= w[k]) < 0) return k;
    return 1;
}
/* the clip just begun at clip_t0: how long it lasts, and what's after it */
static void rn_plan(Engine *e)
{
    const int cur = e->clip, pos = (int)(e->clip_t0 / (uint32_t)(4 * TPB) & 3u); int l;
    e->rn_r ^= e->clip_seed + e->ntrig; e->rn_on = 1; e->rn_cut = 0;
    if (CLIP[cur].fill) { l = e->rn_fill ? e->rn_fill : 1; e->rn_fill = 0; e->rn_next = (int8_t)rn_clip(e, e->rn_prev >= 0 ? e->rn_prev : cur); }
    else {
        const int d = rn_dice(e, 100); l = d < 12 ? 2 : d < 54 ? 4 : d < 86 ? 8 : 16;
        if (l == 16 && (cur == 0 || cur == 4 || cur == 8 || cur == 11 || cur == 12 || cur == 15)) l = 8;   /* (a bare one, or a BUILD, never so long) */
        l = l > pos ? l - pos : 4 - pos;         /* (back on the four-bar line) */
        const int f = l > 4 && rn_dice(e, 2) ? 2 : 1;
        if (((pos + l) & 3) == 0 && l - f >= 2 && rn_dice(e, 10) < 4) { l -= f; e->rn_fill = (uint8_t)f; e->rn_next = rn_dice(e, 2) ? 9 : 14; }
        else { e->rn_fill = 0; e->rn_next = (int8_t)rn_clip(e, cur); }
        e->rn_prev = (int8_t)cur;
    }
    while (e->tick - e->clip_t0 >= (uint32_t)l * (uint32_t)(4 * TPB)) l += 4;   /* (turned on part way through one) */
    e->rn_len = (uint8_t)l;
}
/* each block: a new patch starts its clips over; a clip's end: the one picked, else ARRANGE's next, else the same again */
static void clip_step(Engine *e)
{
    const Patch *p = e->p;
    if (p->seed != e->clip_seed || e->tick < e->clip_t0) {
        e->clip_seed = p->seed; e->clip_next = -1; e->clip_ord = 0;
        e->clip_t0 = e->tick / (uint32_t)(4 * TPB) * (uint32_t)(4 * TPB);
        e->chain_at = 0;
        clip_apply(e, engine_chained(e) ? e->locks->chain[0] & 15 : clip_arr_on(e) && !clip_rnd(e) ? CLIP_ORD[0] : 1);
        e->rn_prev = -1; e->rn_on = 0; e->rn_fill = 0;
        return;
    }
    if (!clip_rnd(e)) e->rn_on = 0;
    else if (!e->rn_on) { e->rn_fill = 0; rn_plan(e); }
    else if (e->clip_next >= 0 && !e->rn_cut) {   /* (one picked by hand: it needn't wait sixteen bars: at the next four-bar line) */
        const uint32_t bar = e->tick / (uint32_t)(4 * TPB), l = (bar / 4u + 1u) * 4u - e->clip_t0 / (uint32_t)(4 * TPB); e->rn_cut = 1; if (l < e->rn_len) e->rn_len = (uint8_t)l;
    }
    if (p->algo != e->clip_algo) clip_apply(e, e->clip);   /* (ALGO turned: which ones play worked out again) */
    if (clip_var_of(p, e->clip) != e->clip_var) clip_apply(e, e->clip);   /* (the playing one re-rolled: its new patterns at once) */
    if (e->tick - e->clip_t0 < clip_len(e, e->clip)) return;
    e->clip_t0 += clip_len(e, e->clip);
    int k = e->clip;
    if (e->clip_next >= 0) {
        k = e->clip_next; e->clip_next = -1; e->rn_fill = 0;
        for (int i = 0; i < NORD; i++) if (CLIP_ORD[i] == k) { e->clip_ord = i; break; }   /* (ARRANGE carries on from it) */
    } else if (engine_chained(e)) { e->chain_at = chain_next(e); k = e->locks->chain[e->chain_at] & 15; }
    else if (clip_rnd(e)) k = e->rn_next;
    else if (clip_arr_on(e)) { e->clip_ord = e->clip_ord + 1 >= NORD ? 1 : e->clip_ord + 1; k = CLIP_ORD[e->clip_ord]; }
    clip_apply(e, k);
    if (clip_rnd(e)) rn_plan(e);
}

static uint16_t keys_mod(Engine *e, uint32_t t, int live);
static void deal_step(Engine *e, int q, uint32_t t, uint32_t tps_i)
{
    Patch *p = e->p; SeqS *Q = &e->Q[q]; Q->last_t = t;
    const uint32_t kc = kick_cyc(p, q, Q->pat.len ? Q->pat.len : 16, tps_i), ka = kc ? t % kc / tps_i : 0u; const int kk = kick_on(p);
    if (kc && !ka && e->pu_deal != PU_REVERSE) { Q->pos = 0; if (t % (uint32_t)(8 * TPB) == 0) Q->cyc = 0; }   /* (4X4: the loop from its first step, with the bar; who plays it over
                                                  * two) */
    if (seq_rests(e, q, t)) return;
    const SeqP *sp = &p->q[q];
    int len = Q->pat.len ? Q->pat.len : 16;
    float tps = (float)tps_i;                    /* (the step as it plays: its rolls and gates fit it) */
    int pu = e->pu_deal;
    int i = (Q->pos % len + len) % len;
    if (pu == PU_FREEZE) i = (e->frozen_pos[q] % len + len) % len;
    const Step *st = &Q->pat.s[i];
    float E = (float)p->evolve * 0.01f, C = (float)p->chaos * 0.01f, W = kk ? 0.0f : (float)p->chaos * 0.003f, L = (float)p->link * 0.01f;   /* (CHAOS
                                                  * loosens the time a little too) */
    Q->lane_t = (float)st->mod / 127.5f - 1.0f;
    /* the loop's end: EVOLVE's rewrites (kept: SAVE keeps how far it got), and past 60 the pair wandering a degree */
    if ((kc ? !ka : i == 0) && Q->count > 0 && pu != PU_FREEZE) {
        if (E > 0.0f && rng_chance(&e->rng, E * (kk ? 0.4f : 0.9f)) && p->q[q].muts < 999u) {
            PatSpec ps = spec_of(p, q); int sn = SCALES[p->scale % NUM_SCALES].n;
            pattern_mutate(&Q->pat, &ps, sn, pat_seed(p, q), p->q[q].muts);
            p->q[q].muts = ++e->base->q[q].muts; Q->sig = sig_of(p, q); e->mutated++;
        }
        if (E > 0.6f && rng_chance(&e->rng, (E - 0.6f) * 0.6f)) Q->shift = (int8_t)clampi(Q->shift + (Q->shift > 1 ? -1 : Q->shift < -1 ? 1 : (rng_chance(&e->rng, 0.5f) ? 1 : -1)), -3, 3);
        else if (E <= 0.6f) Q->shift = 0;
    }
    Q->count++;
    /* does it play: ACTIVITY's threshold, its chance (EVOLVE past 25), the mutes */
    int plays = st->lvl && st->lvl >= Q->thr;
    if (plays && st->prob < 100 && E >= 0.25f && !rng_chance(&e->rng, (float)st->prob * 0.01f)) plays = 0;
    int stut = pu == PU_STUTTER || pu == PU_RATCHET || pu == PU_SCATST;
    /* 4X4: on the beat it's the kick's: the bass moves to the off-beat after it (or leaves it out, if there's a note there already), FIZZ's lead
     * more often than not a sixteenth or two on. Never the written basslines and riffs, chords, or anything slow */
    uint32_t late = 0;
    if (kc && plays && !stut && pu != PU_FREEZE && t % (uint32_t)TPB == 0 && tps_i <= 48u && st->gate < GATE_HOLD && sp->gen != G_BASS && sp->gen != G_RIFF && sp->gen != G_CHORDS && sp->gen != G_FALL) {
        const uint32_t h = kick_hash(p, ka, 31u + (uint32_t)q); const int bass = q == bass_seq(p) && p->s[sp->to[0] % NSRC].octave < 0;
        if ((int)(h % 100u) < (bass ? 100 : p->pers != PERS_FIZZ ? 0 : t % (uint32_t)(4 * TPB) ? 65 : 35)) {
            const int n = tps_i == 48u ? 1 : tps_i == 24u ? (bass ? 2 : 1 + (int)(h >> 9 & 1u)) : 4; const Step *nx = &Q->pat.s[(i + n) % len];
            if (nx->lvl && nx->lvl >= Q->thr) plays = 0; else late = (uint32_t)n * tps_i;
        }
    }
    if (!plays && !stut) return;
    if (plays && pu != PU_FREEZE) Q->last_i = i;
    int deg = plays ? st->deg : Q->last_deg, vel = plays ? st->vel : 70, gate = st->gate ? st->gate : 4, rat = st->rat ? st->rat : 1, flags = st->flags & (pu == PU_FREEZE ? SF_ACCENT : SF_SLIDE | SF_ACCENT);   /* (FREEZE: struck
                                                  * each time, never sliding on from itself till it's died away) */
    /* CHAOS: rolls, skips, octave throws, a step played again, a note from anywhere in the scale */
    int sn = SCALES[p->scale % NUM_SCALES].n;
    if (C > 0.0f) {
        if (rng_chance(&e->rng, C * 0.14f)) return;
        if (rng_chance(&e->rng, C * 0.06f)) rat = 2;   /* (rolls rare and short: fast trills, the owner's, annoying) */
        if (rng_chance(&e->rng, C * 0.1f)) deg += rng_chance(&e->rng, 0.5f) ? sn : -sn;
        if (rng_chance(&e->rng, C * 0.1f)) deg = Q->last_deg;
        if (rng_chance(&e->rng, C * 0.07f)) deg = rng_int(&e->rng, seq_range(sp->range, sn));
    }
    if (kk && rat > 1 && t % (uint32_t)(8 * TPB) < (uint32_t)(7 * TPB)) rat = 1;   /* (4X4: rolls on the last beat of two bars) */
    if (pu == PU_SCATTER || pu == PU_SCATST) deg = rng_int(&e->rng, seq_range(sp->range, sn) + sn) - sn / 2;
    deg += sn * mx_oct(pu, e->mx_dl);           /* (the black keys' octaves) */
    if (pu == PU_SLIDE) flags |= SF_SLIDE;      /* (every note sliding into the next: a 303's) */
    if (pu == PU_STUTTER || pu == PU_SCATST) rat = 2; else if (pu == PU_RATCHET) rat = 4;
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
        float metric = (i & 3) == 0 ? 1.0f : (i & 1) ? -0.7f : 0.1f; if (kc && p->pers == PERS_FIZZ) metric = late || (ka & 3u) == 2u ? 0.9f : (ka & 3u) == 0 ? -0.3f : -0.2f;   /* (4X4: leaning on the off-beat) */
        float swell = sine_c((float)(t % 768u) * (1.0f / 768.0f) + (float)q * 0.37f);
        float dv = D * (0.13f * metric + 0.16f * fixed + 0.12f * swell + 0.05f * rng_bi(&e->rng));
        vel = clampi(vel + (int)(dv * 127.0f), 10, 127);
    }
    if (off < 0) off = 0;
    off += (float)late;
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
static void web_block(Engine *e);
static void patch_switch(Engine *e, uint32_t at)
{
    Patch *p = e->base;                          /* (the settings themselves, no clip's locks) */
    if (e->pend_carry) {
        e->pend.mood = p->mood; e->pend.activity = p->activity; e->pend.evolve = p->evolve; e->pend.drift = p->drift;
        e->pend.link = p->link; e->pend.tangle = p->tangle; e->pend.flow = p->flow; e->pend.chaos = p->chaos;
    }
    *p = e->pend;
    if (e->locks) {
        int same = e->locks->nchain == e->pend_lk.nchain; for (int i = 0; i < NCHAIN && i < e->locks->nchain; i++) same &= e->locks->chain[i] == e->pend_lk.chain[i];
        *e->locks = e->pend_lk; if (!same) e->chain_at = -1;   /* (another CHAIN, a saved patch's: from its first) */
    }
    live_make(e, 1); levels_set(e);
    for (int q = 0; q < NSEQ; q++) {
        pattern_make(e, q);
        uint32_t tps = RATE_TICKS[e->Q[q].pat.rate % NUM_RATES];
        e->Q[q].next_tick = (at + tps - 1u) / tps * tps; e->Q[q].pos = 0; e->Q[q].shift = 0;
    }
    e->W.sig = 0; e->W.start = at;               /* (a web: from its modules at rest) */
    e->clip_algo = 0xFFu;                        /* (v3.2: new sequencers can play other oscillators: the clip's worked out again) */
    e->pend_on = 0; e->swaps++;
}

/* ------------------------------------------------------------------ a block: control */
/* the guard, a block at a time: dt its length in seconds */
static void guard_step(Engine *e, float dt)
{
    const float k = fm_minf(1.0f, dt * 8.0f), b = 1.0f / (dt * 24000000.0f);   /* (averaged over ~1/8 s) */
    float a = e->cost_patch * b, c = e->cost_fx * b;
    e->load[0] += (a - e->load[0]) * k; e->load[1] += (c - e->load[1]) * k;
    const float now = e->cores > 1 ? fm_maxf(e->load[0], e->load[1]) : e->load[0] + e->load[1];
    e->g_wait = fm_maxf(0.0f, e->g_wait - dt);
    if (now > 0.92f && e->g_wait <= 0.0f) {
        const int fx = e->cores > 1 ? e->load[1] > e->load[0] : !e->eased_fx;
        e->g_wait = 0.4f; e->g_hold = 12.0f;     /* (time for that to tell before anything more) */
        if (dr.wet > 0.0f && !e->eased_dr && fx) e->eased_dr = 1;
        else if (fx) e->eased_fx = 1;
        else {
            int best = -1, on = 0; float lv = 1e9f;
            for (int s = 0; s < NSRC; s++) {
                if (!e->lvl[s] || MUTED(e, s)) continue;
                float w = (float)e->p->s[s].level - (e->p->s[s].sflags & SX_HOLD ? 200.0f : 0.0f);
                on += audible(e, s); if (w < lv) { lv = w; best = s; }
            }
            if (best >= 0 && on - audible(e, best) > 0) e->eased |= (uint8_t)(1u << best); else e->eased_fx = 1;   /* (never the last one heard) */
        }
    } else if (now < 0.72f && (e->eased || e->eased_fx || e->eased_dr)) {
        if ((e->g_hold -= dt) <= 0.0f) { e->eased = e->eased_fx = e->eased_dr = 0; e->g_wait = 0.4f; }
    }
}
SMALL void engine_block_begin(Engine *e, int nsub)
{
    if (e->back_on) {                            /* (CLEAR CHANGES: from here on as if every knob had been turned back at once) */
        Patch *b = e->base; const uint8_t tempo = b->tempo, lowcut = b->lowcut, arr = b->arr, cr = b->cr;
        if (b->pseed != e->back_p->pseed || b->q[0].gen != e->back_p->q[0].gen) e->W.sig = 0;   /* (another web: from rest, as a roll's) */
        *b = *e->back_p; b->tempo = tempo; b->lowcut = lowcut; b->arr = arr; b->cr = cr;
        if (e->locks) for (int i = 0; i < NLOCK; i++) e->locks->l[i] = e->back_l->l[i];
        e->clip_seed = b->seed; e->clip_algo = 0xFFu; e->back_on = 0;   /* (the clip playing plays on, which oscillators are in it worked out again) */
    }
    live_make(e, 0);
    if (e->guard && e->bpm > 0.0f) guard_step(e, (float)(nsub * BLK) / SR);
    {   const Patch *q = e->p; float ts = ETIME_VAL[spc_get(q, SPC_ETIME)];
        ts = (ts < 0.0f ? -ts : ts * 60.0f / fm_maxf(e->bpm, 20.0f)) * fm_exp2f(clampf(e->fx_add[7], -1.0f, 1.0f));
        e->spk.rtype = spc_get(q, SPC_RTYPE); e->spk.etype = spc_get(q, SPC_ETYPE);
        const float mx = e->spk.etype == EC_PING ? 0.72f : 1.45f;
        while (ts > mx) ts *= 0.5f;              /* (a slow tempo's long ones: halved, still in time) */
        e->spk.time_s = ts; e->spk.rdec = clamp01((float)spc_get(q, SPC_RDEC) * (1.0f / 15.0f) + e->fx_add[5]);
        e->spk.rtone = clamp01((float)spc_get(q, SPC_RTONE) * (1.0f / 15.0f) + e->fx_add[6]); e->spk.rep = clamp01((float)spc_get(q, SPC_EREP) * (1.0f / 15.0f) + e->fx_add[8]);
        for (int i = 0; i < 2; i++) {            /* (TRAILS) */
            const float t = (float)(nsub * BLK) / SR;
            if (e->pu == (i ? PU_ECHO : PU_REVERB)) { e->trl_on[i] = 1; e->trl[i] = fm_minf(1.0f, e->trl[i] + t * 4.0f); }
            else if (e->trl_on[i]) { e->trl_on[i] = 0; e->trl[i] = 1.0f; e->trl_h[i] = 3.5f; }
            else if (e->mx_now >> (KD_REV + i) & 1u) { e->trl[i] = fm_maxf(e->trl[i], fm_minf(MX_TRL, e->trl[i] + t * 4.0f)); e->trl_h[i] = fm_maxf(e->trl_h[i], MX_TRH); }   /* (the MATRIX's, again
                                                  * and again: a shorter trail, or they'd pile up) */
            else if (e->trl_h[i] > 0.0f) e->trl_h[i] -= t;
            else e->trl[i] = fm_maxf(0.0f, e->trl[i] - t * 0.4f);
        }
        e->spk.trl = e->trl[0]; e->spk.ect = e->trl[1]; e->spk.held = e->trl_on[0] | e->trl_on[1] << 1;
        engine_fx_begin(e, nsub);
    }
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
        const uint32_t at = e->sync_tick;        /* (v3.2: 0, the top; or where the leader's got to) */
        e->sync_req = 0; e->sync_tick = 0; e->mx_t = 0xFFFFFFFFu; e->tick = at; e->frac = 0; e->clk_tick = (at + 3u) & ~3u; e->last_bar = at / (uint32_t)BAR; if (at) e->clip_seed = p->seed + 1u;
        for (int q = 0; q < NSEQ; q++) {
            SeqS *Q = &e->Q[q]; const uint32_t tps = step_tps(e, q), st = at < tps && at < (uint32_t)TPB / 2u ? 0u : (at + tps - 1u) / tps, kc = kick_cyc(p, q, Q->pat.len, tps);
            Q->next_tick = st * tps; Q->pos = (int)(kc ? st * tps % kc / tps : st); Q->count = st; Q->eff_tps = tps;
        }
        e->nq = 0; e->W.sig = 0; e->W.start = 0;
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
    levels_set(e);
    clip_step(e);                                /* CLIPS: the one playing, its patterns below */
    web_block(e);
    const int web = e->W.sig != 0;
    {   /* (v2.6) DRIFT's first heard, the one never fading below half: one that can be heard, no ALGORITHM's modulator, not one the
         * clip leaves out; and EVOLVE's faded ones back in, quickly, if a clip or ALGO changing left nothing else to hear */
        int f = -1; for (int s = NSRC - 1; s >= 0; s--) if (audible(e, s)) f = s;
        if (f < 0) for (int s = 0; s < NSRC; s++) if (e->S[s].ev_t < 0.2f && !MUTED(e, s)) { e->S[s].ev_t = 1.0f; e->S[s].ev_q = 1; }
        e->first = f < 0 ? 0 : f;
    }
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
        /* the MATRIX's: the sixteenth whose notes are about to be dealt */
        if (!e->playing) { e->mx_dl = e->mx_now = e->mx_live = 0; e->mx_t = 0xFFFFFFFFu; }
        else {
            const uint32_t t = (end + (uint32_t)LOOK) / (uint32_t)(TPB / 4) * (uint32_t)(TPB / 4);
            if (t != e->mx_t) { e->mx_t = t; e->mx_fix = keys_mod(e, t, 0); e->mx_dl = e->mx_fix | keys_mod(e, t, 1); e->mx_st = 0; }
            if (!e->mx_st && (int32_t)(end - t) >= 0) { e->mx_now = e->mx_fix | e->mx_live; e->mx_st = 1; }
            if (e->mx_st == 1 && (int32_t)(end - t) >= 2) { e->mx_live = keys_mod(e, t, 2); e->mx_now = e->mx_fix | e->mx_live; e->mx_st = 2; }
        }
        e->pu_deal = mx_pu(e->pu, e->mx_dl, e->pu_auto); e->pu_eff = mx_pu(e->pu, e->mx_now, e->pu_auto);
        drone_step(e, e->pu == PU_DRONE || e->frz_lat || (e->mx_now >> KD_FRZ & 1u), nsub);
    }
    if (e->pu_eff != PU_FREEZE) {                /* (FREEZE: the step playing as it was pressed, again and again; v2.6: where
                                                  * neither sequencer's is a note, the last note each played, never a silence) */
        int any = 0;
        for (int q = 0; q < NSEQ; q++) {
            const SeqS *Q = &e->Q[q]; const int len = Q->pat.len ? Q->pat.len : 16, i = Q->pos > 0 ? (Q->pos - 1) % len : 0;
            e->frozen_pos[q] = i; any |= Q->pat.s[i].lvl && Q->pat.s[i].lvl >= Q->thr;
        }
        if (!any) for (int q = 0; q < NSEQ; q++) e->frozen_pos[q] = e->Q[q].last_i;
    }
    if (e->playing) {
        /* the bars: the key's root out on the first channel, each bar (Expectation Reality's FOLLOW) */
        while (e->last_bar * BAR + BAR <= end) { e->last_bar++; midi_note(e, 0, 36 + p->key, 90, (int)((float)TPB / (e->rate * (float)BLKN))); }
        /* a patch waiting for the phrase's end, the end in reach: the old dealt up to it, then the new */
        if (e->pend_on && (int32_t)(e->pend_at - (uint32_t)LOOK - end) <= 0) {
            if (!web) for (int q = 0; q < NSEQ; q++) {
                SeqS *Q = &e->Q[q]; uint32_t tps = step_tps(e, q); int guard = 0;
                while ((int32_t)(Q->next_tick - e->pend_at) < 0 && guard++ < 16) { deal_step(e, q, Q->next_tick, tps); Q->next_tick += tps; Q->pos++; }
            }
            patch_switch(e, e->pend_at); web_block(e);
        }
        if (e->W.sig) for (int q = 0; q < NSEQ; q++) { e->Q[q].next_tick = e->tick; e->Q[q].count = 0; }   /* (no sequencers: the web, a step at a time in
                                                  * engine_block_patch) */
        else for (int q = 0; q < NSEQ; q++) {
            SeqS *Q = &e->Q[q];
            uint32_t tps = step_tps(e, q);
            if (tps != Q->eff_tps) {             /* (a new speed, and back: the next step onto its grid, so the sequencer comes
                                                  * back in time with the bar, and Expectation Reality, not a fraction off) */
                uint32_t nt = Q->next_tick;      /* (v2.6: HALF, DOUBLE or a clip's speed come and gone: the first step of the new
                                                  * speed after the last played, never waiting out a slow one's: a bar's steps at
                                                  * HALF could leave a sequencer silent for bars) */
                if (e->pu_eff != e->pu_was || e->clip_rate != e->rate_was) { nt = Q->count ? Q->last_t + 1u : nt; if ((int32_t)(nt - e->tick) < 0) nt = e->tick; }
                Q->next_tick = (nt + tps - 1u) / tps * tps; Q->eff_tps = tps;
            }
            int guard = 0;
            while ((int32_t)(Q->next_tick - (uint32_t)LOOK - end) <= 0 && guard++ < 16) {
                deal_step(e, q, Q->next_tick, tps);
                Q->next_tick += tps;
                Q->pos += e->pu_eff == PU_REVERSE ? -1 : 1;
                if (Q->pos < 0) Q->pos += Q->pat.len * 64;
            }
        }
        e->pu_was = e->pu_eff; e->rate_was = e->clip_rate;
        if (e->midi && e->midi_clock) {          /* MIDI clock out: 24 a beat */
            int guard = 0;
            while ((int32_t)(e->clk_tick - end) <= 0 && guard++ < 32) { e->midi(0x0Fu | 0xF8u << 8); e->clk_tick += 4u; }
        }
    }
    e->beat0 = (float)(e->tick % ((uint32_t)TPB * 4096u)) / (float)TPB + e->frac / (float)TPB;
}

/* ------------------------------------------------------------------ a note begins: its oscillator's pitch; the one
 * envelope opened (from wherever it is: no click); the struck types struck */
static SMALL float src_freq(const Patch *p, int s, float note)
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
static SMALL void start_note(Engine *e, const Ev *v)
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
    {   uint32_t off = v->tick + v->gate;        /* (v2.6: an ALGORITHM's carrier with both sequencers on it, a long note and a short one: held till the
                                                  * longer ends, not cut off by the short one's gate with bars of nothing after) */
        if (al && V->off_on && (int32_t)(V->off_tick - off) > 0) off = V->off_tick;
        V->off_tick = off; V->off_on = 1; }
    S->own_on = 1; S->own_off = V->off_tick; if (!tie) S->own_att = 1;
    UiNote u = { (uint8_t)s, (uint8_t)clampi((int)S->note_t, 0, 127), v->vel };
    e->uiq[e->uiq_head % UI_Q] = u; e->uiq_head++;
    e->events[s]++;
    if (!(p->s[s].sflags & SX_HOLD) && audible(e, s)) e->hit = fm_maxf(e->hit, 0.45f + 0.55f * (float)v->vel * (1.0f / 127.0f));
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
    case LS_RANDOM:                              /* sample and hold (4X4: tied to the tempo, the same ones every two bars) */
        if (wrapped) {
            if (kick_on(e->p) && LR_TIED(r) && !lt && LRATE_VAL[r] <= 4.0f) { const uint32_t n = (uint32_t)(beat / LRATE_VAL[r] + 0.25f), m = (uint32_t)(8.0f / LRATE_VAL[r] + 0.5f); e->lrnd[i] = (float)(kick_hash(e->p, n % (m ? m : 1u), 60u + (uint32_t)i) & 0xFFFFu) * (1.0f / 32767.5f) - 1.0f; }
            else e->lrnd[i] = rng_bi(&e->rng);
        }
        return e->lrnd[i];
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
static SMALL void mod_to(Engine *e, int to, float v, float d, int stepped, float hz)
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
    else if (to >= DST_KEY) { }                  /* (the black keys: keys_mod, a sixteenth at a time) */
    else if (to >= DST_RDEC) e->fxa[6 + to - DST_RDEC] += v * d * (to == DST_ETIME ? 1.0f : 0.5f);
    else if (to >= DST_ENT && to < DST_ENT + NSRC) e->S[to - DST_ENT].l_ent += v * d * 0.5f;   /* (v1.7: ENTROPY, half its range
                                                  * either way at full depth) */
    else e->S[(to - DST_LEVEL) % NSRC].l_lvl *= 1.0f - fm_minf(1.0f, d) * (0.5f - 0.5f * v);
}

/* an ATTACK's length, in octaves over 1.2 ms: 0..70 as it always was (to ~0.15 s), then steeper, to ~4 s at 100 (slow
 * swells) */
static inline float att_oct(int a) { return a <= 70 ? (float)a * 0.1f : 7.0f + (float)(a - 70) * (4.7f / 30.0f); }

/* (what a sequencer already moves: a lane, one of its cables, an LFO with a sequencer's shape) */
static int lfo_seq(int sh) { return sh == LS_SEQ1 || sh == LS_SEQ2 || sh == LS_FUNC1 || sh == LS_FUNC2 || sh == LS_SLEW1 || sh == LS_SLEW2 || sh == LS_VEL1 || sh == LS_VEL2; }
static int lanes_any(const Patch *p) { return p->q[0].lane_amt || p->q[1].lane_amt; }

/* the black keys pressed from the MATRIX (v3.4, the owner's: "have the punch in fx as destinations for the mod matrix ... could then automate
 * the freeze etc"): which of them are down for the sixteenth at t. One goes down while what's patched to it is near its top, its AMOUNT how
 * near: at 100 its whole upper half, so half the time or so, at 20 only its peaks. On the sixteenths, so what comes of it is in time; an
 * LFO tied to the tempo as it will be at t (the notes are dealt half a sixteenth ahead), its RANDOM the same ones every two bars on 4X4 */
static int key_known(const Patch *p, int i) { return LR_TIED(p->l[i].rate % NUM_LRATES) && p->l[i].shape <= LS_RANDOM && !(p->ltrig[i] % NUM_LTRIG); }
static float key_lfo(const Engine *e, int i, uint32_t t)
{
    const LfoP *l = &e->p->l[i]; const int r = l->rate % NUM_LRATES;
    if (!key_known(e->p, i)) return e->lfo_now[i];
    const uint32_t M = (uint32_t)TPB * 4096u, P0 = (uint32_t)(LRATE_VAL[r] * (float)TPB + 0.5f), P = P0 == (uint32_t)(TPB / 4) && l->shape != LS_RANDOM ? 2u * P0 : P0, at = t % M; const float ph = ((float)(at % P) + 0.5f) / (float)P;   /* (every tied
                                                  * rate's a whole number of ticks; just past t: a sine's upper half is down from the bar itself to its middle; at 1/16 every
                                                  * other sixteenth, or it'd never come up) */
    switch (l->shape) {
    case LS_SINE: return sine_c(ph);
    case LS_TRI: return ph < 0.5f ? 4.0f * ph - 1.0f : 3.0f - 4.0f * ph;
    case LS_RAMP: return 2.0f * ph - 1.0f;
    case LS_SAW: return 1.0f - 2.0f * ph;
    case LS_SQUARE: return ph < 0.5f ? 1.0f : -1.0f;
    default: {
        uint32_t k = at / P; const uint32_t m = (uint32_t)(8.0f / LRATE_VAL[r] + 0.5f); if (kick_on(e->p) && LRATE_VAL[r] <= 4.0f && m) k %= m;
        return (float)(kick_hash(e->p, k, 60u + (uint32_t)i) & 0xFFFFu) * (1.0f / 32767.5f) - 1.0f;
    }
    }
}
static NOINL_SMALL uint16_t keys_mod(Engine *e, uint32_t t, int live)   /* (live: those that follow what's sounding, and only those (2: how far they go
                                                  * noted too); else the others) */
{
    const Patch *p = e->p; const float F = (float)p->flow * 0.02f, xc = e->pu_x[PX_CABLES], xf = e->pu_x[PX_LFOS], xq = e->pu_x[PX_LANES]; uint32_t m = 0;
    for (int i = 0; i < NLFO + NSEQ + NCAB; i++) {
        int to; float v, a, x;                   /* (where to, its value now -1..1, its AMOUNT, how far a black key has that at full) */
        if ((live > 0) != (i < NLFO ? !key_known(p, i) : i >= NLFO + NSEQ)) continue;
        if (i < NLFO) { const LfoP *l = &p->l[i]; to = l->to; if (to < DST_KEY || !l->depth) continue; v = key_lfo(e, i, t); a = (float)l->depth * F; x = lfo_seq(l->shape) ? fm_maxf(xf, xq) : xf; }
        else if (i < NLFO + NSEQ) {
            const int q = i - NLFO; const SeqS *Q = &e->Q[q]; to = p->q[q].lane_to; if (to < DST_KEY || !p->q[q].lane_amt || e->W.sig || seq_rests(e, q, t)) continue;
            const int len = Q->pat.len ? Q->pat.len : 16; const uint32_t kc = kick_cyc(p, q, len, Q->eff_tps ? Q->eff_tps : 24u);
            v = Q->next_tick == t ? (float)Q->pat.s[kc && t % kc == 0 ? 0 : (Q->pos % len + len) % len].mod / 127.5f - 1.0f : Q->lane_t;   /* (the step about to be dealt) */
            a = (float)p->q[q].lane_amt; x = xq;
        } else {
            const int k = i - NLFO - NSEQ; const Cable *c = pcab_c(p, k); to = c->to; if (to < DST_KEY || !c->on || !c->amt) continue;
            v = c->from < NSRC ? 2.0f * clamp01(e->cfol[k] * 2.5f) - 1.0f : c->from >= SRC_VEL1 ? e->vv[c->from - SRC_VEL1] : e->qv[c->from - NSRC];
            a = (float)c->amt; x = c->from < NSRC ? xc : fm_maxf(xc, xq);
        }
        a = fm_minf(a * 0.01f, 1.0f); a += (1.0f - a) * x;
        if (live) {                              /* (against its own last few bars: the hardest of these notes, the loudest this oscillator gets; one that hasn't changed for a bar
                                                  * lets go, and starts again from there) */
            float lo = e->mx_lo[i], hi = e->mx_hi[i]; const float mid = 0.5f * (lo + hi);
            lo = fm_minf(v, lo + (mid - lo) * 0.01f); hi = fm_maxf(v, hi + (mid - hi) * 0.01f);
            if (live > 1) {
                if (fm_fabsf(v - e->mx_v[i]) > 0.02f) { e->mx_n[i] = 0; e->mx_v[i] = v; } else if (e->mx_n[i] < 16u) e->mx_n[i]++;
                if (e->mx_n[i] >= 16u) lo = hi = v;
                e->mx_lo[i] = lo; e->mx_hi[i] = hi;
            } else if (e->mx_n[i] >= 16u) lo = hi = v;
            v = hi - lo > 0.04f ? 2.0f * (v - lo) / (hi - lo) - 1.0f : -1.0f;
        }
        if (v > 1.0f - a) m |= 1u << (to - DST_KEY);
    }
    return (uint16_t)m;
}
static SMALL void control_mods(Engine *e, float beat, float dts)
{
    const Patch *p = e->p;
    {   /* the black keys' sends, cables and modulation, up to full in ~25 ms while held, and back (v2.10) */
        static const uint8_t PX[NPX] = { PU_REVERB, PU_ECHO, PU_CABLES, PU_LFOS, PU_LANES }, KX[NPX] = { KD_REV, KD_ECHO, KD_CAB, KD_LFO, 15 };
        for (int k = 0; k < NPX; k++) { const int on = e->pu_eff == PX[k] || (e->mx_now >> KX[k] & 1u); float x = e->pu_x[k]; if (!on && x == 0.0f) continue; x += ((e->pu_eff == PX[k] ? 1.0f : on ? (k <= PX_ECHO ? MX_SND : 1.0f) : 0.0f) - x) * 0.03f; e->pu_x[k] = !on && x < 1e-4f ? 0.0f : x; }
    }
    const float xc = e->pu_x[PX_CABLES], xf = e->pu_x[PX_LFOS], xq = e->pu_x[PX_LANES];
    for (int s = 0; s < NSRC; s++) { Src *S = &e->S[s]; S->l_semi = S->l_shp = S->l_pan = S->l_ent = S->l_rvs = S->l_ecs = 0; S->l_amp = S->l_lvl = 1; S->l_deg = 0; }
    if (e->W.sig) for (int s = 0; s < NSRC; s++) { Src *S = &e->S[s]; S->l_semi = e->W.jsemi[s]; S->l_shp = e->W.jshp[s]; S->l_pan = e->W.jpan[s]; S->l_ecs = e->W.jes[s]; S->l_lvl = e->W.jlvl[s]; }   /* (the web's) */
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
        for (int s = 0; s < NSRC; s++) {
            Src *S = &e->S[s];
            float wl = drift_step(&S->dl, &e->rng, ddt), wn = drift_step(&S->dn, &e->rng, ddt), wt = drift_step(&S->dt, &e->rng, ddt);
            S->dcap += ((s == e->first ? 0.5f : 0.95f) - S->dcap) * 0.02f;
            if (D > 0.0f) {
                /* (a fade: from as set down to nearly out, the more DRIFT the deeper; the first heard one never below
                 * half, so it never all fades away) */
                float out = clamp01(0.55f + 0.9f * wl) * D * S->dcap;
                S->l_lvl *= 1.0f - out;
                S->l_pan += wn * (D * 0.4f + Dh * 0.4f);
                S->l_shp += wt * (D * 0.3f + Dh * 0.6f);
            }
            /* CHAOS: each pitch wandering on its own (a few cents, to most of a semitone at the top) */
            float w = drift_step(&S->dp, &e->rng, dts);
            if (C > 0.0f) S->l_semi += w * C * (0.06f + 0.55f * C * C);
            /* EVOLVE's sections: each level glided to its section's over ~2 s */
            S->ev_g += (S->ev_t - S->ev_g) * (dts * (S->ev_q ? 6.0f : 0.6f)); if (S->ev_g > 0.95f) S->ev_q = 0;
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
                int cand[NSRC], nc = 0, heard = 0;
                for (int s = 0; s < NSRC; s++) if (e->lvl[s] > 0 && !algo_is_mod(p->algo, s)) { cand[nc++] = s; heard += audible(e, s); }   /* (v2.6: only what's heard) */
                if (nc) {
                    const int s = cand[rng_int(&e->rng, nc)]; Src *S = &e->S[s];
                    if (S->ev_t < 0.2f) S->ev_t = 1.0f;                                   /* (out: back in) */
                    else if (heard - audible(e, s) > 0 && rng_chance(&e->rng, 0.3f + 0.4f * E)) S->ev_t = 0.0f;   /* (out, never the last) */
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
        if (l->depth) { const float full = fm_maxf(F, 1.0f), x = lfo_seq(l->shape) ? fm_maxf(xf, xq) : xf; d += (fm_maxf(full, d) - d) * x; }
        int r = l->rate % NUM_LRATES; float hz = LR_TIED(r) ? e->bpm / 60.0f / LRATE_VAL[r] : LRATE_VAL[r];
        e->lfo_now[i] = v;
        if (d > 0.0f) mod_to(e, l->to, v, d, l->shape == LS_RANDOM || l->shape == LS_SQUARE || l->shape == LS_SEQ1 || l->shape == LS_SEQ2, hz);
    }
    for (int q = 0; q < NSEQ; q++) { e->qv_s[q] += (e->qv[q] - e->qv_s[q]) * 0.07f; e->vv_s[q] += (e->vv[q] - e->vv_s[q]) * 0.07f; }
    for (int i = 0; i < NCAB; i++) {             /* (v2.2) an oscillator's cable into an effect: its loudness, followed */
        const Cable *c = pcab_c(p, i);
        if (c->on && c->from < NSRC && c->amt && cab_ctl(c->to)) { const float a = (float)c->amt * 0.01f; mod_to(e, c->to, clamp01(e->cfol[i] * 2.5f), a + (1.0f - a) * xc, 0, 0.0f); }
    }
    for (int i = 0; i < NCAB; i++) {             /* a sequencer's cables (v1.1, the owner's: one melody to as many places as
                                                  * there are cables): its melody, slid to, into anything an LFO can reach */
        const Cable *c = pcab_c(p, i);
        if (c->on && c->from >= NSRC && c->from < NFROM && c->amt) mod_to(e, c->to, c->from >= SRC_VEL1 ? e->vv_s[c->from - SRC_VEL1] : e->qv_s[c->from - NSRC], (float)c->amt * 0.01f + (1.0f - (float)c->amt * 0.01f) * fm_maxf(xc, xq), 0, 0.0f);
    }
    for (int q = 0; q < NSEQ; q++) {             /* the lanes: each step's value, slid to over ~10 ms */
        SeqS *Q = &e->Q[q]; const SeqP *sp = &p->q[q];
        Q->lane += (Q->lane_t - Q->lane) * 0.07f;
        float d = (float)sp->lane_amt * 0.01f;
        if (xq > 0.0f && !e->W.sig) {            /* (SEQ MODS, FULL: the lanes at 100; a patch whose lanes go nowhere: the first into the
                                                  * low-pass, the second into its own two's SHAPE, so the key always does something) */
            if (d > 0.0f) d += (1.0f - d) * xq;
            else if (!lanes_any(p)) { if (q == 0) mod_to(e, DST_LP, Q->lane, xq, 1, 0.0f); else for (int k = 0; k < 2; k++) mod_to(e, sp->to[k] * NKINDS + K_SHAPE, Q->lane, xq, 1, 0.0f); }
        }
        if (d > 0.0f && !(sp->lane_to < DST_LP && sp->lane_to % NKINDS == K_SYNC)) mod_to(e, sp->lane_to, Q->lane, d, 1, 0.0f);
    }
}

/* each oscillator's control values for the next control step (BLK samples): the targets, and each sample's step there */
static SMALL void control_src(Engine *e, int s)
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
    float lvl = (float)e->lvl[s] * 0.01f; lvl *= lvl;
    float g = lvl * TGAIN[sp->type % NUM_TYPES] * S->l_lvl * S->l_amp * S->mute_g;
    S->ty_g += ((S->ty_w ? 0.0f : 1.0f) - S->ty_g) * (S->ty_w ? 0.4f : 0.25f); if (S->ty_g > 0.999f) S->ty_g = 1.0f;
    g *= S->ty_g;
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
            for (int o = 0; o < NSRC; o++) if (e->S[o].ws_q == q && e->lvl[o] > 0 && !MUTED(e, o) && !algo_is_mod(p->algo, o)) { if (o == s) me = n; ord[n++] = o; }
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
#ifndef MOOD_FL
#define MOOD_FL 4.0f
#define MOOD_FR 4.0f
#endif
static SMALL void control_voice(Engine *e)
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
    e->pu_hp += ((e->pu_eff == PU_HPF || (e->mx_now >> KD_HP & 1u) ? 5.3f : 0.0f) - e->pu_hp) * 0.04f;   /* (the black key's HIGH-PASS: up ~5 octaves, the low
                                                  * end thinning away, back as it's let go) */
    float hc = 20.0f * fm_exp2f(hp * 7.0f + e->l_hp + e->pu_hp);
    e->pu_lp += ((e->pu_eff == PU_LPF || (e->mx_now >> KD_LP & 1u) ? -3.0f : 0.0f) - e->pu_lp) * 0.04f;   /* (the black key's LOW-PASS: closing ~3 octaves over
                                                  * ~25 ms, opening again as it's let go) */
    e->lp_open = p->lp >= 100 && e->l_lp + e->rnd_lp + e->pu_lp <= 0.0f && p->squelch == 0;
    e->hp_on = p->hp > 0 || e->l_hp > 0.05f || e->pu_hp > 0.05f;
    e->lpq = 1.4f - 1.32f * clamp01((float)p->reso * 0.01f + e->l_reso);
    {   float rz = clamp01((float)p->reso * 0.01f + e->l_reso);   /* (the ladder's RESO: up to the edge of singing; the
                                                  * level it loses in the low end as it rises half made up) */
        e->lk = 3.6f * rz * fm_sqrtf(rz) * (0.75f + 0.25f * rz); e->lcomp = 1.0f + 0.5f * e->lk;   /* (gentler low and middle: a
                                                  * resonance that sings only when asked, never a whistle over the top) */
    }
    const float mdo = (m - 0.5f) * (m < 0.5f ? MOOD_FL : MOOD_FR);   /* (MOOD on the low-pass, in octaves: v2.9, further than before (2.5)) */
    const float k = 1.0f / (float)BLK;
    float ho = clampf(2.0f * PI_F * hc / SR, 0.0005f, 0.85f);
    for (int v = 0; v < e->nv; v++) {            /* each voice's cutoff following its own oscillators' notes */
        Voice *V = &e->V[v];
        float key = 0; int nk = 0;               /* (its heard oscillators' pitch, for the cutoff to follow) */
        for (int s = 0; s < NSRC; s++) if (e->lvl[s] && e->grp[s] == v) { key += e->S[s].note; nk++; }
        if (!nk) for (int s = 0; s < NSRC; s++) if (e->lvl[s]) { key += e->S[s].note; nk++; }
        key = nk ? key / (float)nk : 60.0f;
        float fc = 60.0f * fm_exp2f(lp * 8.0f + (key - 60.0f) * kt * (1.0f / 12.0f) + mdo + e->l_lp + e->rnd_lp + e->pu_lp + (e->W.sig ? e->W.jlp[v] : 0.0f));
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

/* how far FM may take a pitch: through nothing and back, four times it; in the web far further (v2.9) */
static float fm_lo = -2.0f, fm_hi = 4.0f, fm_lb = 0.05f, fm_hb = 4.0f, fm_cap = 1e9f;
/* one oscillator's next sample. fmv: its FM inputs' sum; po: its PM (in cycles); shp: SHAPE now */
static inline __attribute__((always_inline)) float osc_tick(const int ty, Src *restrict S, const SrcP *restrict sp, float inc, float fmv, float po, float shp, float env, float exc)   /* (ty: its type, known as each one's
                                                  * loop is built) */
{
    float x;
    if (exc != 0.0f) switch (ty) {         /* EXCITE (a cable's): the types with a body played by it below; the rest
                                                  * pushed in the phase, gently */
        case T_STRING: case T_BOWED: case T_PING: case T_MODAL: case T_SCANNED: case T_NOISE: case T_VOICE: break;
        default: po += exc * 0.15f; break;
    }
    switch (ty) {
    case T_ANALOG: {                             /* a saw turning into a pulse, its width moving */
        float ic = fm_minf(inc * clampf(1.0f + fmv, fm_lb, fm_hb), fm_cap);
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
        float ic = fm_minf(inc * clampf(1.0f + fmv, fm_lb, fm_hb), fm_cap), d = 0.001f + shp * shp * 0.024f;
        float i1 = ic * (1.0f + d), i2 = ic * (1.0f - d);
        S->ph += i1; if (S->ph >= 1.0f) S->ph -= 1.0f;
        S->ph2 += i2; if (S->ph2 >= 1.0f) S->ph2 -= 1.0f;
        float a = S->ph + po; a -= fm_floorf(a);
        float b = S->ph2 + po; b -= fm_floorf(b);
        x = ((2.0f * a - 1.0f - blep_(a, i1)) + (2.0f * b - 1.0f - blep_(b, i2))) * 0.5f;
        break;
    }
    case T_SINE:
        S->ph += inc * clampf(1.0f + fmv, fm_lo, fm_hi); S->ph -= fm_floorf(S->ph);
        x = sine_c(S->ph + po + S->fb * shp * 0.45f); S->fb = x;
        break;
    case T_FOLD:
        S->ph += inc * clampf(1.0f + fmv, fm_lo, fm_hi); S->ph -= fm_floorf(S->ph);
        x = sine_c(sine_c(S->ph + po) * (1.0f + shp * 5.0f) * 0.25f);
        break;
    case T_FM: {                                 /* two operators: the index falling as the note does */
        static const float FR[8] = { 1.0f, 2.0f, 3.0f, 0.5f, 4.0f, 1.5f, 2.0f, 1.0f };   /* (its hidden ratio: whole numbers and a
                                                  * half, always in tune; the old 1.41 and 3.5 clanged, the owner's) */
        S->ph += inc * clampf(1.0f + fmv, fm_lo, fm_hi); S->ph -= fm_floorf(S->ph);
        S->ph2 += inc * FR[sp->var & 7]; S->ph2 -= fm_floorf(S->ph2);
        x = sine_c(S->ph + shp * shp * 0.9f * (0.3f + 0.7f * env) * sine_c(S->ph2) + po);
        break;
    }
    case T_SYNC: {
        float ic = fm_minf(inc * clampf(1.0f + fmv, fm_lb, fm_hb), fm_cap), ratio = 1.0f + shp * 6.0f;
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
        S->ph += fm_minf(inc * clampf(1.0f + fmv, fm_lb, fm_hb), fm_cap); if (S->ph >= 1.0f) S->ph -= 1.0f;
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
        S->ph += fm_minf(inc * clampf(1.0f + fmv, fm_lb, fm_hb), fm_cap); if (S->ph >= 1.0f) S->ph -= 1.0f;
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
        S->ph += fm_minf(inc * clampf(1.0f + fmv, fm_lb, fm_hb), fm_cap); if (S->ph >= 1.0f) S->ph -= 1.0f;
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
            S->md_lp[k] += fo * S->md_bp[k]; float hp = ((in != 0.0f ? in * 0.028f / fo : 0.0f) + exc * qd) * MA[k] - S->md_lp[k] - qd * S->md_bp[k]; S->md_bp[k] += fo * hp;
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
        S->ph += inc * clampf(1.0f + fmv, fm_lo, fm_hi); S->ph -= fm_floorf(S->ph);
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
        float ic = fm_minf(inc * clampf(1.0f + fmv, fm_lb, fm_hb), fm_cap), sum = 0.0f;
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
        float ic = fm_minf(inc * clampf(1.0f + fmv, fm_lb, fm_hb), fm_cap), i2 = ic * LR[sp->var & 7];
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
        float pop = S->fb; S->hcnt = S->hcnt * 0.55f + 1e-12f;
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
            float e = in != 0.0f && (m >> k & 1) ? in * 0.06f / fo : 0.0f;   /* (struck as PING is: the same push at any pitch) */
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
        float ic = inc * 4.0f * clampf(1.0f + fmv, 0.1f, 4.0f), sum = 0.0f;
#define SQ_(q, k) { float v = (q) + ic * MR[k]; v -= fm_floorf(v); (q) = v; sum += v < 0.5f ? 1.0f : -1.0f; }
        SQ_(S->ph, 0) SQ_(S->ph2, 1) SQ_(S->gp[0], 2) SQ_(S->gp[1], 3) SQ_(S->gp[2], 4) SQ_(S->gp[3], 5)
#undef SQ_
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
        S->sw = S->sw * 0.9992f + 1e-12f;        /* (the drop: ~30 ms) */
        float ic = fm_minf(inc * (1.0f + 2.5f * S->sw * S->sw) * clampf(1.0f + fmv, fm_lb, fm_hb), fm_cap);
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
        S->hold = S->hold * 0.9996f + 1e-12f;
        float ic = fm_minf(inc * clampf(1.0f + fmv, fm_lb, fm_hb), fm_cap);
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
        float in = noise_bi(&S->noise) * (0.004f + 0.01f * shp) + exc * 0.05f;
        if (S->exc > 0.0f) { if (S->hold <= 0.0f) S->hold = S->exc; S->hcnt += 1.0f / 48.0f; in += S->hold * 0.05f * sine_c(S->hcnt * 0.5f); if (S->hcnt >= 1.0f) { S->exc = 0; S->hold = 0; S->hcnt = 0; } }
        float qd = 0.02f - 0.017f * shp, sum = 0.0f;
        S->rot += 0.11f / SR; if (S->rot >= 1.0f) S->rot -= 1.0f;
        if ((S->kstrike++ & 31) == 0) {          /* (the shimmer's levels: every 32 samples, slow enough) */
            float *amp[6] = { &S->gp[0], &S->gp[1], &S->gp[2], &S->gp[3], &S->grs[0], &S->grs[1] };
            for (int k = 0; k < 6; k++) *amp[k] = (0.6f + 0.4f * sine_c(S->rot * (float)(k + 1) + 0.17f * (float)k)) / (1.0f + 0.3f * (float)k);
        }
        const float f0 = 2.0f * PI_F * inc * clampf(1.0f + (fmv + po) * 0.2f, 0.5f, 2.0f); int np = 2 + (int)(shp * 4.99f);   /* (SHAPE: how many) */
#define PT_(k, r, lp, bp, am) if (k < np) { const float fo = f0 * (r); if (fo > 1.2f) np = 0; else { \
            float l = (lp) + fo * (bp), b = (bp) + fo * (in - l - qd * (bp)); if (!(fm_fabsf(b) < 8.0f)) b = l = 0.0f; \
            (lp) = l; (bp) = b; sum += b * (am); } }
        PT_(0, 1.0f, S->md_lp[0], S->md_bp[0], S->gp[0]) PT_(1, S->md_r[1], S->md_lp[1], S->md_bp[1], S->gp[1]) PT_(2, S->md_r[2], S->md_lp[2], S->md_bp[2], S->gp[2])
        PT_(3, S->md_r[3], S->md_lp[3], S->md_bp[3], S->gp[3]) PT_(4, S->gra[0], S->r1lp, S->r1bp, S->grs[0]) PT_(5, S->gra[1], S->r2lp, S->r2bp, S->grs[1])
#undef PT_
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
        S->ph += fm_minf(inc * clampf(1.0f + fmv, fm_lb, fm_hb), fm_cap); S->ph -= fm_floorf(S->ph);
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
        float ic = fm_minf(inc * clampf(1.0f + fmv, fm_lb, fm_hb), fm_cap);
        S->ph += ic; if (S->ph >= 1.0f) S->ph -= 1.0f;
        float rp = S->ph + po; rp -= fm_floorf(rp);
        float q2 = rp - 0.5f; if (q2 < 0) q2 += 1.0f;
        float sq = (rp < 0.5f ? 1.0f : -1.0f) + blep_(rp, ic) - blep_(q2, ic), si = sine_c(rp);
        x = sq * 0.6f + (si - sq * 0.6f) * shp;
        break;
    }
    case T_BUBBLE:
        S->ph += inc * clampf(1.0f + fmv, fm_lo, fm_hi); S->ph -= fm_floorf(S->ph);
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
        float ic = inc * clampf(1.0f + fmv, fm_lo, fm_hi);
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
        float ic = fm_minf(inc * clampf(1.0f + fmv, fm_lb, fm_hb), fm_cap);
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
static inline __attribute__((always_inline)) float ent_warp(const Src *restrict S, float inc, float en)
{
    /* (v1.7.1, the owner's: "almost nothing happening": a Casio CZ's phase distortion, the cycle's first half squeezed
     * down to 6 % of it at the top (a curve, ph / (ph + (1 - ph) q), smooth so it doesn't spit aliases)) */
    float q = 1.0f - 0.94f * clamp01(en * 2.5f), ph = S->ph + inc; ph -= fm_floorf(ph);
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

#include "voice.h"
#include "web.h"

SMALL void engine_block_patch(Engine *e)
{
    Patch *p = e->p;
    int n = e->nblk, nsub = n / BLK;
    uint32_t c0 = e->clock ? e->clock() : 0;
    if (e->W.sig) web_ahead(e, nsub);
    /* TANGLE: the cables' depth (0 none, 50 as dealt, 100 twice) */
    float T = (float)p->tangle * 0.01f, tg = (T < 0.5f ? T * 2.0f : 1.0f + (T - 0.5f) * 2.0f) * clampf(1.0f + e->l_tangle, 0.0f, 2.5f);
    /* the cables in use this block: from, to (an oscillator and its input, or a cutoff), the amount gliding across it */
    static Order O PLAT_POOL; int nc = 0;
    for (int i = 0; i < NCAB; i++) {
        const Cable *c = pcab_c(p, i);
        if (c->from >= NSRC) { e->cab_lvl[i] = c->on ? (float)c->amt * 0.01f : 0.0f; continue; }   /* (a sequencer's: above, at the
                                                  * control rate) */
        float want = c->on ? (float)c->amt * 0.01f * tg : 0.0f;
        if (e->W.sig) want *= e->W.jcab[i];
        float Dh = clamp01(((float)p->drift * 0.01f - 0.5f) * 2.0f);
        if (c->on && (T > 0.0f || Dh > 0.0f)) {   /* TANGLE: each cable's depth wandering too, tangling and untangling by
                                                  * itself (more as TANGLE turns up, and DRIFT past halfway) */
            float v = drift_step(&e->cw[i], &e->rng, (float)n / SR * (1.0f + 3.0f * Dh));
            want *= clampf(1.0f + v * (T * 0.8f + Dh * 0.9f), 0.0f, 2.5f);
        }
        if (c->on && e->pu_x[PX_CABLES] > 0.0f) want += (fm_maxf(want, fm_maxf(tg, 1.0f) * (e->W.sig ? fm_maxf(e->W.jcab[i], 1.0f) : 1.0f)) - want) * e->pu_x[PX_CABLES];   /* (the
                                                  * black key's CABLES, FULL) */
        if (c->on && ((c->to < DST_LP && c->from == c->to / NKINDS) || (c->to >= DST_EXC && c->to < DST_RVS && c->from == (c->to - DST_EXC) % NSRC))) want = fm_minf(want, 0.9f);   /* (into itself: feedback, held in) */
        float a0 = e->cab_lvl[i];
        e->cab_lvl[i] = want;
        if (want <= 0.0f && a0 <= 0.0f) continue;
        CabS *C = &O.c[nc++]; int to = c->to, kd = CK_CUT;
        if (to < DST_LP) { kd = to % NKINDS; to /= NKINDS; }
        else if (to >= DST_EXC && to < DST_FOL) { to -= DST_EXC; kd = CK_EXCITE; }
        else if (to >= DST_FOL && to < DST_ENT) { to -= DST_FOL; kd = CK_FOLLOW; }
        else if (to >= DST_ENT && to < DST_RVS) { to -= DST_ENT; kd = CK_ENT; }
        else if (cab_ctl(to)) { to = 0; kd = CK_CTL; }
        else to = to == DST_LP ? 0 : 1;
        C->from = (int8_t)c->from; C->to = (int8_t)to; C->kind = (int8_t)kd; C->idx = (uint8_t)i; C->a = a0; C->d = (want - a0) / (float)n;
    }
    {   /* CABLES, FULL on a patch whose cables only bend SHAPEs (most of TEMPLE's and SWAMP's: next to nothing heard): the loudest
         * into each other's PM as well while it's held; never round a new loop (worked out a sample at a time: dear) */
        const float x1 = e->pu_x[PX_CABLES], x0 = e->pu_xc; e->pu_xc = x1;
        if (x0 > 0.0f || x1 > 0.0f) {
            unsigned rc[NSRC] = { 0, 0, 0, 0 }; int np = 0, od[NSRC];   /* (rc: whom each reaches, a bit each) */
            for (int i = 0; i < nc; i++) { const int k = O.c[i].kind; np += k == K_FM || k == K_PM; if (k != CK_CUT && k != CK_CTL) rc[O.c[i].from] |= 1u << O.c[i].to; }
            for (int k = 0; k < NSRC; k++) for (int s = 0; s < NSRC; s++) for (int t = 0; t < NSRC; t++) if (rc[s] >> t & 1u) rc[s] |= rc[t];
            for (int s = 0; s < NSRC; s++) { int k = s; while (k > 0 && e->lvl[od[k - 1]] < e->lvl[s]) { od[k] = od[k - 1]; k--; } od[k] = s; }
            for (int a = 0; a < 3 && np < 2; a++) for (int b = 0; b < NSRC; b++) {
                const int to = od[a], fr = od[b]; if (fr == to || !e->lvl[to]) continue;
                if ((rc[to] >> fr & 1u) && !(rc[fr] >> to & 1u)) continue;   /* (it would close a loop) */
                for (int s = 0; s < NSRC; s++) if (s == fr || rc[s] >> fr & 1u) rc[s] |= 1u << to | rc[to];
                const float am = 0.7f * clampf(TGAIN[p->s[fr].type % NUM_TYPES] / TGAIN[T_SINE], 1.0f, 10.0f);   /* (a quiet type pushed as hard) */
                CabS *V = &O.c[nc++]; V->from = (int8_t)fr; V->to = (int8_t)to; V->kind = K_PM; V->idx = 0; V->a = am * x0; V->d = am * (x1 - x0) / (float)n;
                break;
            }
        }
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
    fm_lo = e->W.sig ? -24.0f : -2.0f; fm_hi = e->W.sig ? 24.0f : 4.0f; fm_lb = e->W.sig ? 0.02f : 0.05f; fm_hb = e->W.sig ? 12.0f : 4.0f; fm_cap = e->W.sig ? 0.9f : 1e9f;
    float beat = e->beat0, dbeat = e->rate * (float)BLK / (float)TPB, dts = (float)BLK / SR;
    const int al = p->algo < NUM_ALGOS ? p->algo : 0;
    /* (ALGORITHM's: each carrier's phase pushed by its modulators, a DX's, as PM cables whose depth is worked out each step) */
    const int nc0 = nc;
    if (al) for (int c = 0; c < NSRC; c++) for (int m = 0; m < NSRC; m++) if (ALGO_MODS[al][c] >> m & 1u) { CabS *C = &O.c[nc++]; C->from = (int8_t)m; C->to = (int8_t)c; C->kind = K_PM; C->idx = 0; C->a = C->d = 0.0f; }
    O.nc = nc; order_set(&O);
    int ei = 0;
    for (int i = 1; i < e->nq; i++) { Ev v = e->q[i]; int j = i; while (j > 0 && ((int32_t)(e->q[j - 1].tick - v.tick) > 0 || (e->q[j - 1].tick == v.tick && e->q[j - 1].sub > v.sub))) { e->q[j] = e->q[j - 1]; j--; } e->q[j] = v; }
    for (int sb = 0; sb < nsub; sb++) {
        float tnow = e->frac + e->rate * (float)((sb + 1) * BLK);   /* (in ticks from the block's start) */
        while (ei < e->nq && (float)(int32_t)(e->q[ei].tick - e->tick) + e->q[ei].sub <= tnow) { start_note(e, &e->q[ei]); ei++; }
        uint32_t tk = e->tick + (uint32_t)tnow;
        for (int v = 0; v < NSRC; v++) { Voice *V = &e->V[v]; if (V->off_on && (int32_t)(tk - V->off_tick) >= 0) { V->off_on = 0; const int vc = vca_of(e, v); if ((vc == V_GATE || vc == V_LEGATO) && V->stage && V->stage < 3) V->stage = 3; } }
        for (int s = 0; s < NSRC; s++) { Src *S = &e->S[s]; float mt = MUTED(e, s) ? 0.0f : 1.0f; S->mute_g += (mt - S->mute_g) * 0.12f; if (mt == 0.0f && S->mute_g < 1e-5f) S->mute_g = 0.0f;
            if (S->own_on && (int32_t)(tk - S->own_off) >= 0) S->own_on = 0; }
        /* VOICES ONE: one envelope opened by either sequencer, but each oscillator lives only from its own notes (its own
         * attack and decay, on the envelope's times): never a bass held at its last note droning under the lead's */
        const int own_gate = e->nv == 1 && p->vca != V_DRONE, own_hold = p->vca == V_GATE || p->vca == V_LEGATO;
        const float own_k = fm_sqrtf(e->dec_k);  /* (its own fall twice the envelope's time: on its own note the two together
                                                  * barely shorter than the envelope alone) */
        e->tk_now = tk;
        if (e->W.sig) web_plug(e, sb);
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
        for (int i = nc0; i < nc; i++) O.c[i].a = aix[O.c[i].from];
        /* SPACE's sends (v2.2): each oscillator's own, moved by the wiring and by how hard its note was, glided; a voice
         * holding several (VOICES ONE, PAIRS) sends as they do together, weighed by their levels */
        VStep *vs = &vsteps[e->dcur][sb];
        {   float r1[NSRC] = { 0, 0, 0, 0 }, e1[NSRC] = { 0, 0, 0, 0 }, wt[NSRC] = { 0, 0, 0, 0 };
            const float rv = (float)spc_get(p, SPC_RVEL) * (3.0f / 7.0f), ev = (float)spc_get(p, SPC_EVEL) * (3.0f / 7.0f);
            for (int s = 0; s < NSRC; s++) {
                Src *S = &e->S[s]; const float hv = S->vn > 0.0f ? S->vn - 0.62f : 0.0f, w = (float)e->lvl[s] + 0.01f; const int g = e->grp[s];
                float a = clamp01(((float)p->s[s].rsend * 0.01f + S->l_rvs) * clampf(1.0f + rv * hv, 0.0f, 2.0f)), b = clamp01(((float)p->s[s].esend * 0.01f + S->l_ecs) * clampf(1.0f + ev * hv, 0.0f, 2.0f));
                a += (1.0f - a) * e->pu_x[PX_REVERB]; b += (1.0f - b) * e->pu_x[PX_ECHO];   /* (the black keys': every send full) */
                wt[g] += w;
                S->rs += (a * a * 1.4f - S->rs) * 0.12f; S->es += (b * b * 1.4f - S->es) * 0.12f;
                if (S->rs < 1e-6f) S->rs = 0.0f;
                if (S->es < 1e-6f) S->es = 0.0f;
                r1[g] += S->rs * w; e1[g] += S->es * w;
            }
            for (int v = 0; v < NSRC; v++) { float iw = wt[v] > 0.0f ? 1.0f / wt[v] : 0.0f; vs->rs[v] = r1[v] * iw; vs->es[v] = e1[v] * iw; }
        }
        beat += dbeat;
        float fe8[NSRC][BLK / 8]; int live[NSRC];
        if (e->hit > 0.0f) e->hit_t = tk;        /* (what pumps a FREEZE by itself: the notes, and the beat where none has been for most of one) */
        if (tk / (uint32_t)TPB != e->hit_b) { e->hit_b = tk / (uint32_t)TPB; if (e->playing && tk - e->hit_t > (uint32_t)(TPB * 5 / 8)) e->hit = 0.85f; }
        vs->hit = e->hit; e->hit = 0.0f;
        vs->nv = (uint8_t)e->nv; vs->live = vs->heard = vs->fz = vs->cut = 0; vs->own_on = (uint8_t)own_gate;
        for (int v = 0; v < e->nv; v++) {
            live[v] = voice_env(e, &e->V[v], vca_of(e, v), b_env[v], b_evl[v], fe8[v]); if (live[v]) vs->live |= (uint8_t)(1u << v);
            for (int q = 0; q < BLK / 8; q++) vs->ev[v][q] = b_evl[v][q * 8 + 7];
        }
        oscs_step(e, &O, nc0, live, sb);
        /* the rest of the voice is the second core's, a block behind (vmix.h): all it needs of this step */
        e->lp_ow = ow_step(e->lp_ow, e->lp_open); e->hp_w = ow_step(e->hp_w, e->hp_on);
        vs->ow = e->lp_ow; vs->hw = e->hp_w; vs->lk = e->lk; vs->lcomp = e->lcomp;
        for (int v = 0; v < e->nv; v++) { Voice *V = &e->V[v]; voice_cut(e, V, fe8[v], vs->gt[v]); V->lpf += V->lpf_d * (float)BLK; V->hpf += V->hpf_d * (float)BLK; vs->ho[v] = V->hpf; }
        for (int s = 0; s < NSRC; s++) {
            Src *S = &e->S[s];
            S->gl += S->gl_d * (float)BLK; S->gr += S->gr_d * (float)BLK; if (fm_fabsf(S->gl) < 1e-8f) S->gl = 0.0f; if (fm_fabsf(S->gr) < 1e-8f) S->gr = 0.0f; vs->gl[s] = S->gl; vs->gr[s] = S->gr; vs->grp[s] = (uint8_t)e->grp[s];
            if (own_gate) own_life(S, vs->own[s], own_hold && S->own_on, own_k); else for (int q = 0; q < BLK / 8; q++) vs->own[s][q] = S->own;
            if (e->lvl[s] && !(al && algo_is_mod(al, s))) vs->heard |= (uint8_t)(1u << s);   /* (EACH: the ones heard, each through its own voice) */
            if (p->s[s].type != T_FREEZE) vs->fz |= (uint8_t)(1u << s);
        }
        for (int i = 0; i < nc; i++) if (O.c[i].kind == CK_CUT && O.c[i].to == 1) vs->cut = 1;
        if (vs->cut) memcpy(&vcuth[e->dcur][sb * BLK], b_cut[1], sizeof b_cut[1]);
        /* the screen's waves: each oscillator's samples laid on one cycle at its pitch's phase, from the block's first
         * sub-block only (each block catching a different stretch of the cycle, so it fills within a few blocks); the
         * phase carried on through the rest */
        for (int s = 0; s < NSRC; s++) {
            Src *S = &e->S[s];
            uint32_t step = (uint32_t)(S->inc * 4294967296.0f);   /* (the phase in 32-bit fixed point: wrapping by itself) */
            if (sb) { S->wp += step * (uint32_t)BLK; continue; }
            int8_t *w = e->wave[s];
            for (int j = 0; j < BLK; j++) { S->wp += step; w[S->wp >> 26] = (int8_t)(bx[s][2 + j] * 80.0f); }   /* (64 bins: the top 6 bits) */
        }
    }
    int w = 0; for (int i = ei; i < e->nq; i++) e->q[w++] = e->q[i];
    e->nq = w;
    for (int s = 0; s < NSRC; s++) { Src *S = &e->S[s]; float ev = e->V[e->grp[s]].env; e->meter[s] = fm_minf(1.0f, S->meter * 1.5f * ev); S->meter = S->meter > 1e-9f ? S->meter * 0.6f : 0.0f; e->env_s[s] = ev; }
    e->tick += (uint32_t)(e->frac + e->rate * (float)n); e->frac = e->frac + e->rate * (float)n; e->frac -= fm_floorf(e->frac);
    e->beat = (float)(e->tick % ((uint32_t)TPB * 4096u)) / (float)TPB + e->frac / (float)TPB;
    drone_work();
    if (e->clock) e->cost_patch = (float)(e->clock() - c0);
}
