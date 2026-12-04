/* SPDX-License-Identifier: MPL-2.0 */
/* Bubble Gardens: the engine (engine.h). Click-free throughout, as After Images' and Expectation Reality's: every
 * control value slides a sample at a time across its control step, a note starts its envelope from wherever the last
 * one left it (never from a jump to zero), a muted source fades, the punch-ins cross over in a few milliseconds. */
#include "engine.h"

const char *const PU_NAME[NUM_PU] = { "", "HIGH-PASS", "UNTANGLE", "TANGLE", "FREEZE", "STUTTER", "RATCHET", "HALF TIME",
    "DOUBLE TIME", "OCTAVE DOWN", "OCTAVE UP", "SCATTER", "REVERSE", "BLIP", "SQUELCH", "SPACE", "LOW-PASS" };

/* the pool: the engine and the screen's canvas must fit the FM-1's RAM, with room for fm1-base's own */
typedef char engine_fits_the_pool[sizeof(Engine) <= 200u * 1024u ? 1 : -1];

#define LOOK 12                          /* ticks dealt ahead */
int engine_raw;                          /* (tools/render's measuring: 1 no leveller) */
#define LEV_RMS 0.085f                   /* the leveller's loudness: a little under Expectation Reality's 0.1, the drums on top */

/* each type's level, so they sit together at the same LEVEL (measured in tools/render: `render types`) */
static const float TGAIN[NUM_TYPES] = { 0.39f, 0.58f, 0.46f, 0.46f, 0.62f, 2.42f, 0.92f, 2.58f, 0.70f, 0.58f, 0.60f, 0.75f };

static inline int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static inline float from16(int16_t v) { return (float)v * (1.0f / 16384.0f); }
static inline int16_t to16(float x) { x = clampf(x, -1.99f, 1.99f); return (int16_t)(x * 16384.0f); }
static inline uint32_t xs(uint32_t *s) { uint32_t x = *s; x ^= x << 13; x ^= x >> 17; x ^= x << 5; return *s = x; }
static inline float noise_bi(uint32_t *s) { return (float)(int32_t)xs(s) * (1.0f / 2147483648.0f); }

/* the garden's register: the key's root between C3 and B3 (131-247 Hz), the first pair's notes from there and the
 * second's a third to a fifth above: low mids, layered, under the 2 kHz where Expectation Reality's hats live and
 * above its kick (LOW CUT keeps the garden off the floor) */
static int root_note(const Patch *p) { return 48 + p->key % 12; }

static uint32_t sig_of(const Patch *p, int q)
{
    const SeqP *s = &p->q[q];
    uint32_t h = p->pseed * 2654435761u ^ (uint32_t)q * 0x85EBCA6Bu;
    h ^= (uint32_t)s->gen << 3 ^ (uint32_t)s->len << 8 ^ (uint32_t)s->rate << 14 ^ (uint32_t)s->range << 18 ^ (uint32_t)s->density << 23;
    h ^= (uint32_t)s->muts * 0xC2B2AE35u ^ (uint32_t)SCALES[p->scale % NUM_SCALES].n * 0x27D4EB2Fu;
    return h | 1u;
}
static PatSpec spec_of(const Patch *p, int q)
{
    const SeqP *s = &p->q[q];
    PatSpec ps = { s->gen, s->len, s->density, s->rate, s->range };
    return ps;
}
static uint32_t pat_seed(const Patch *p, int q) { return p->pseed ^ (uint32_t)(q + 1) * 0x9E3779B9u; }
static void pattern_make(Engine *e, int q)
{
    const Patch *p = e->p; PatSpec ps = spec_of(p, q); int sn = SCALES[p->scale % NUM_SCALES].n;
    pattern_write(&e->Q[q].pat, &ps, sn, pat_seed(p, q));
    for (uint32_t i = 0; i < p->q[q].muts; i++) pattern_mutate(&e->Q[q].pat, &ps, sn, pat_seed(p, q), i);
    e->Q[q].sig = sig_of(p, q);
}

void engine_init(Engine *e, Patch *p)
{
    memset(e, 0, sizeof *e);
    e->p = p;
    rng_seed(&e->rng, p->seed ^ 0xB0BBu);
    for (int s = 0; s < NSRC; s++) {
        Src *S = &e->S[s];
        S->noise = 0x1234567u * (uint32_t)(s + 1) | 1u; S->note = S->note_t = 60; S->glide_k = 1;
        S->mute_g = 1; S->ks_len = 100; S->l_lvl = 1;
        S->dp.len = 2.5f + 1.3f * (float)s; S->dt.len = 4.0f + 2.1f * (float)s;
    }
    for (int q = 0; q < NSEQ; q++) pattern_make(e, q);
    e->bpm = (float)(p->tempo + 40); e->rate = e->bpm * ((float)TPB / 60.0f) / SR;
    e->gov = 1.0f; e->lev_g = 1.0f; e->duck_g = 1.0f; e->midi_ch = 0;
    for (int i = 0; i < NCAB; i++) e->cw[i].len = 3.0f + 1.7f * (float)i;
    e->df.len = 5.0f; e->lpf = 0.3f; e->hpf = 0.003f; e->lpq = 1.0f;
    for (int c = 0; c < 4; c++) svf_set(&e->lc[c], 120.0f, c & 1 ? 1.31f : 0.54f);   /* (LOW CUT: 24 dB an octave, two stages) */
    e->lc_hz = 120.0f; e->cmp_g = 1.0f;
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
    if (e->stage) e->stage = 3;
    e->off_on = 0;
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
    v->gate = (uint16_t)clampi(gate, 1, 4000); v->flags = (uint8_t)flags;
}

/* a step's note given to the sequencer's two oscillators (dealt at random), as its VOICING says (a hidden modulator
 * always follows every note, so its FM keeps to its partner's pitch) */
static void voice_note(Engine *e, int q, uint32_t t, float sub, int deg, int vel, int gate, int flags, int step_i, uint32_t tps)
{
    const Patch *p = e->p; const SeqP *sp = &p->q[q]; SeqS *Q = &e->Q[q];
    int a = sp->to[0] % NSRC, b = sp->to[1] % NSRC, bh = p->s[b].level == 0, ah = p->s[a].level == 0;
    int to_a = 1, to_b = 1, deg_b = deg; uint32_t tb = t;
    switch (sp->voicing) {
    case VO_HOCKET: to_a = !(Q->count & 1u); to_b = !to_a; break;
    case VO_HARMONY: deg_b = deg + sp->interval; break;
    case VO_DRONE: to_b = step_i == 0; deg_b = 0; if (to_b) gate = (int)(tps * (uint32_t)Q->pat.len); break;
    case VO_CANON: tb = t + (uint32_t)sp->interval * tps; break;
    case VO_SPLIT: to_a = deg < sp->range / 2; to_b = !to_a; break;
    default: break;
    }
    if (bh) { to_b = 1; deg_b = deg; tb = t; }      /* (a hidden modulator: every note, with its carrier) */
    if (ah) { to_a = 1; }
    if (to_a) push_ev(e, t, sub, a, deg, vel, gate, flags);
    if (to_b) push_ev(e, tb, sub, b, deg_b, vel, gate, flags);
}

static float gate_ticks(int g, uint32_t tps)
{
    if (g >= GATE_HOLD) return (float)tps * 4.0f;   /* (held: till the next note retakes it, or four steps) */
    return (float)tps * (float)g / 8.0f;
}

static void deal_step(Engine *e, int q, uint32_t t)
{
    Patch *p = e->p; SeqS *Q = &e->Q[q]; const SeqP *sp = &p->q[q];
    int len = Q->pat.len ? Q->pat.len : 16;
    float tps = (float)RATE_TICKS[Q->pat.rate % NUM_RATES];
    int pu = e->pu;
    if (pu == PU_HALF) tps *= 2.0f; else if (pu == PU_DOUBLE) tps *= 0.5f;
    int i = (Q->pos % len + len) % len;
    if (pu == PU_FREEZE) i = (e->frozen_pos[q] % len + len) % len;
    const Step *st = &Q->pat.s[i];
    float E = (float)p->evolve * 0.01f, C = (float)p->chaos * 0.01f, W = (float)p->drift * 0.003f, L = (float)p->link * 0.01f;   /* (DRIFT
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
    int deg = plays ? st->deg : Q->last_deg, vel = plays ? st->vel : 70, gate = st->gate ? st->gate : 4, rat = st->rat ? st->rat : 1, flags = st->flags & SF_SLIDE;
    /* CHAOS: rolls, skips, octave throws, a step played again, a note from anywhere in the scale */
    int sn = SCALES[p->scale % NUM_SCALES].n;
    if (C > 0.0f) {
        if (rng_chance(&e->rng, C * 0.14f)) return;
        if (rng_chance(&e->rng, C * 0.2f)) rat = 2 + rng_int(&e->rng, 3);
        if (rng_chance(&e->rng, C * 0.1f)) deg += rng_chance(&e->rng, 0.5f) ? sn : -sn;
        if (rng_chance(&e->rng, C * 0.1f)) deg = Q->last_deg;
        if (rng_chance(&e->rng, C * 0.07f)) deg = rng_int(&e->rng, sp->range);
    }
    if (pu == PU_SCATTER) deg = rng_int(&e->rng, sp->range + sn) - sn / 2;
    if (pu == PU_STUTTER) rat = 2; else if (pu == PU_RATCHET) rat = 4;
    if (Q->poke) { Q->poke = 0; if (rng_chance(&e->rng, 0.3f + 0.7f * L)) rat = rat < 3 ? 3 : rat; }   /* (Expectation Reality's snare) */
    Q->last_deg = deg;
    int full = deg + sp->root + Q->shift;
    /* WARP: the time loosened, the velocity varied; SWING: the off-beat sixteenths (or eighths) late */
    float off = 0.0f;
    uint32_t base_tps = RATE_TICKS[Q->pat.rate % NUM_RATES];
    if ((base_tps == 24u || base_tps == 48u) && (t / base_tps) & 1u) off += (float)p->swing * 0.01f * 0.33f * (float)base_tps;
    if (W > 0) { off += rng_bi(&e->rng) * W * 0.12f * tps; vel = clampi(vel + (int)(rng_bi(&e->rng) * W * 30.0f), 8, 127); }
    if (off < 0) off = 0;
    uint32_t t0 = t + (uint32_t)off; float sub = off - fm_floorf(off);
    float gt = gate_ticks(gate, (uint32_t)tps);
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
        else if (e->keys_down > 0 && --e->keys_down == 0) { e->off_tick = e->tick; e->off_on = 1; if (e->stage && e->stage < 3 && p->vca != V_DRONE) e->stage = 3; }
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
        float A = (float)p->activity * 0.01f;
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
    if (e->pu != PU_FREEZE) for (int q = 0; q < NSEQ; q++) e->frozen_pos[q] = e->Q[q].pos > 0 ? e->Q[q].pos - 1 : 0;   /* (FREEZE: the step
                                                  * playing as it was pressed, again and again) */
    if (e->playing) {
        /* the bars: the key's root out on the first channel, each bar (Expectation Reality's FOLLOW) */
        while (e->last_bar * BAR + BAR <= end) { e->last_bar++; midi_note(e, 0, 36 + p->key, 90, (int)((float)TPB / (e->rate * (float)BLKN))); }
        /* a patch waiting for the phrase's end, the end in reach: the old dealt up to it, then the new */
        if (e->pend_on && (int32_t)(e->pend_at - (uint32_t)LOOK - end) <= 0) {
            for (int q = 0; q < NSEQ; q++) {
                SeqS *Q = &e->Q[q]; uint32_t tps = RATE_TICKS[Q->pat.rate % NUM_RATES]; int guard = 0;
                while ((int32_t)(Q->next_tick - e->pend_at) < 0 && guard++ < 16) { deal_step(e, q, Q->next_tick); Q->next_tick += tps; Q->pos++; }
            }
            patch_switch(e, e->pend_at);
        }
        for (int q = 0; q < NSEQ; q++) {
            SeqS *Q = &e->Q[q];
            uint32_t tps = RATE_TICKS[Q->pat.rate % NUM_RATES];
            if (e->pu == PU_HALF) tps *= 2u; else if (e->pu == PU_DOUBLE) tps = tps / 2u < 6u ? 6u : tps / 2u;
            int guard = 0;
            while ((int32_t)(Q->next_tick - (uint32_t)LOOK - end) <= 0 && guard++ < 16) {
                deal_step(e, q, Q->next_tick);
                Q->next_tick += tps;
                Q->pos += e->pu == PU_REVERSE ? -1 : 1;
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
    return clampf(f, 16.0f, 12000.0f);
}

static void start_note(Engine *e, const Ev *v)
{
    Patch *p = e->p; int s = v->src; Src *S = &e->S[s]; const SrcP *sp = &p->s[s];
    const Scale *sc = &SCALES[p->scale % NUM_SCALES];
    float vel = (float)v->vel / 127.0f;
    /* the black keys: a new random value held for this note */
    float rd = e->rnd_depth[s]; uint8_t rb = e->rnd_bits[s];
    S->rnd_shp = rb & 1u ? rng_bi(&e->rng) * 0.5f * rd : 0.0f;
    S->rnd_f = rb & 2u ? rng_bi(&e->rng) * 2.0f * rd : 0.0f;
    S->rnd_deg = rb & 4u ? (int)(rng_bi(&e->rng) * 5.0f * rd) : 0;
    int deg = v->deg + S->rnd_deg;
    e->rnd_lp = S->rnd_f;                        /* (a black key's cutoff: the voice's, till the next note) */
    S->deg = deg;
    S->note_t = (float)(root_note(p) + deg_note(sc, 0, deg));
    int slide = (v->flags & SF_SLIDE) && e->stage && e->stage < 3;
    float gl = (float)sp->glide * 0.01f;
    if (slide) S->glide_k = 0.25f;               /* (a slide: a few milliseconds) */
    else if (gl > 0.0f) S->glide_k = clampf(1.0f - fm_expf(-1.0f / (gl * gl * 0.4f * SR / (float)BLK + 1.0f)), 0.002f, 1.0f);
    else { S->glide_k = 1.0f; S->note = S->note_t; }
    if (!slide && !e->mute[s]) {
        float v1 = 0.35f + 0.65f * vel;
        e->stage = 1; e->vel = v1;                /* the one envelope, from wherever it is */
        float f = src_freq(p, s, S->note_t);
        switch (sp->type) {
        case T_STRING: {                         /* plucked: the line filled with a burst, brighter as SHAPE turns up */
            float len = SR / f; while (len > (float)(KS_MAX - 2)) len *= 0.5f;
            S->ks_len = (int)len; S->ks_frac = len - (float)S->ks_len;
            float b = 0.15f + 0.8f * (float)sp->shape * 0.01f, z = 0;
            for (int k = 0; k <= S->ks_len + 1; k++) {
                int at = S->ks_pos - 1 - k; if (at < 0) at += KS_MAX;
                z += b * (noise_bi(&S->noise) - z); S->ks[at] = to16(z * 1.6f * v1 + from16(S->ks[at]) * 0.3f);
            }
            break;
        }
        case T_PING: S->exc = v1; break;
        case T_BUBBLE: S->sw = 1.0f; break;
        default: break;
        }
    }
    e->off_tick = v->tick + v->gate; e->off_on = 1;
    UiNote u = { (uint8_t)s, (uint8_t)clampi((int)S->note_t, 0, 127), v->vel };
    e->uiq[e->uiq_head % UI_Q] = u; e->uiq_head++;
    e->events[s]++;
}

/* ------------------------------------------------------------------ the LFOs and lanes: the control rate */
static float lfo_value(Engine *e, int i, float beat, float dts)
{
    const LfoP *l = &e->p->l[i];
    float ph;
    int r = l->rate % NUM_LRATES;
    if (r < LR_FREE) { float cyc = beat / LRATE_VAL[r]; ph = cyc - fm_floorf(cyc); }   /* (tied: in phase with the bars, and with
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
        case K_FM: case K_PM:                    /* (into a pitch: stepped shapes notes of the scale, smooth ones a drift or,
                                                  * fast, a growl) */
            if (stepped) S->l_deg += (int)fm_floorf(v * d * 7.0f + 0.5f);
            else S->l_semi += v * d * (hz >= 15.0f ? 3.0f : 0.2f);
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
    else e->S[(to - DST_LEVEL) % NSRC].l_lvl *= 1.0f - fm_minf(1.0f, d) * (0.5f - 0.5f * v);
}

static void control_mods(Engine *e, float beat, float dts)
{
    const Patch *p = e->p;
    for (int s = 0; s < NSRC; s++) { Src *S = &e->S[s]; S->l_semi = S->l_shp = S->l_pan = 0; S->l_amp = S->l_lvl = 1; S->l_deg = 0; }
    e->l_lp = e->l_hp = e->l_reso = 0;
    /* DRIFT: the patch destabilised. Each oscillator's pitch wandering on its own (a few cents, to most of a semitone at
     * the top) and its timbre swaying, the filter breathing; the cables' depths wander in engine_block_patch */
    float D = (float)p->drift * 0.01f;
    if (D > 0.0f) {
        for (int s = 0; s < NSRC; s++) {
            Src *S = &e->S[s];
            float w = drift_step(&S->dp, &e->rng, dts), w2 = drift_step(&S->dt, &e->rng, dts);
            S->l_semi += w * D * (0.06f + 0.55f * D * D);
            S->l_shp += w2 * D * 0.25f;
        }
        e->l_lp += drift_step(&e->df, &e->rng, dts) * D * 0.8f;
    }
    float F = (float)p->flow * 0.02f;           /* FLOW: the LFOs' depth, 0 .. twice as dealt */
    for (int i = 0; i < NLFO; i++) {
        const LfoP *l = &p->l[i];
        float v = lfo_value(e, i, beat, dts), d = (float)l->depth * 0.01f * F;
        int r = l->rate % NUM_LRATES; float hz = r < LR_FREE ? e->bpm / 60.0f / LRATE_VAL[r] : LRATE_VAL[r];
        e->lfo_now[i] = v;
        if (d > 0.0f) mod_to(e, l->to, v, d, l->shape == LS_RANDOM || l->shape == LS_SQUARE, hz);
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
    float semi = S->note + S->l_semi;
    if (S->l_deg) semi += (float)(deg_note(sc, 0, S->deg + S->l_deg) - deg_note(sc, 0, S->deg));
    float f = src_freq(p, s, semi), inc = f / SR;
    if (sp->type == T_BUBBLE && S->sw > 0.0001f) {   /* the bubble's sweep: a quick bloop down, or up */
        float sh = (float)sp->shape * 0.01f, oct = sh < 0.5f ? (0.5f - sh) * 4.0f : -(sh - 0.5f) * 4.0f;
        inc *= fm_exp2f(oct * S->sw);
        S->sw *= fm_expf(-(float)BLK / (0.012f * SR));
    }
    float shp = clamp01((float)sp->shape * 0.01f + S->l_shp + S->rnd_shp);
    {   float d = (float)sp->drive * 0.01f; S->drv = 1.0f + d * d * 9.0f; S->drv_n = (1.0f + S->drv) / S->drv * (0.55f + 0.45f / (1.0f + d * 3.0f)); }
    float lvl = (float)sp->level * 0.01f; lvl *= lvl;
    float g = lvl * TGAIN[sp->type % NUM_TYPES] * S->l_lvl * S->l_amp * S->mute_g;
    float pan = clamp01(0.5f + ((float)sp->pan * 0.01f - 0.5f) * (float)p->width * 0.02f + S->l_pan);
    float gl = g * sine_c(0.25f - 0.25f * pan), gr = g * sine_c(0.25f * pan);
    const float k = 1.0f / (float)BLK;
    S->inc_d = (inc - S->inc) * k; if (fm_fabsf(inc - S->inc) > S->inc * 0.5f) { S->inc = inc; S->inc_d = 0; }   /* (a jump: at once) */
    S->shp_d = (shp - S->shp) * k;
    S->gl_d = (gl - S->gl) * k; S->gr_d = (gr - S->gr) * k;
}

/* the voice's: the envelope's rates (ATTACK, DECAY, MOOD stretching or tightening them), the filter's cutoffs
 * (LOW-PASS following the notes a little, MOOD and the LFOs moving it) and its resonance */
static void control_voice(Engine *e)
{
    const Patch *p = e->p;
    float m = (float)p->mood * 0.01f;
    float ta = fm_maxf(0.002f, 0.0012f * fm_exp2f((float)p->attack * 0.01f * 10.0f + (0.5f - m) * 1.5f));   /* (2 ms at least:
                                                  * never a click) */
    float td = 0.015f * fm_exp2f((float)p->decay * 0.01f * 8.0f + (0.5f - m) * 2.6f);
    e->att_k = 1.0f - fm_expf(-1.0f / (ta * SR));
    e->dec_k = fm_expf(-6.9f / (td * SR));
    float key = 0; int nk = 0;                   /* (the heard oscillators' pitch, for the cutoff to follow) */
    for (int s = 0; s < NSRC; s++) if (p->s[s].level) { key += e->S[s].note; nk++; }
    key = nk ? key / (float)nk : 60.0f;
    float lp = (float)p->lp * 0.01f, hp = (float)p->hp * 0.01f;
    float fc = 60.0f * fm_exp2f(lp * 8.0f + (key - 60.0f) * (1.0f / 24.0f) + (m - 0.5f) * 2.5f + e->l_lp + e->rnd_lp);
    float hc = 20.0f * fm_exp2f(hp * 7.0f + e->l_hp);
    e->lp_open = p->lp >= 100 && e->l_lp + e->rnd_lp <= 0.0f && p->squelch == 0;
    e->hp_on = p->hp > 0 || e->l_hp > 0.05f;
    float fo = clampf(2.0f * PI_F * fc / SR, 0.002f, 0.85f), ho = clampf(2.0f * PI_F * hc / SR, 0.0005f, 0.85f);
    const float k = 1.0f / (float)BLK;
    e->lpf_d = (fo - e->lpf) * k; e->hpf_d = (ho - e->hpf) * k;
    e->lpq = 1.4f - 1.32f * clamp01((float)p->reso * 0.01f + e->l_reso);
    e->sq = (float)p->squelch * 0.01f * (0.6f + 0.8f * m) * 5.0f;
}

/* ------------------------------------------------------------------ a block: the patch, a sample at a time */
static inline float blep_(float t, float dt) { return blep(t, dt); }

/* one oscillator's next sample. fmv: its FM inputs' sum; po: its PM (in cycles); shp: SHAPE now */
static inline float osc_tick(Src *S, const SrcP *sp, float inc, float fmv, float po, float shp, float env)
{
    float x;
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
    case T_SINE:
        S->ph += inc * clampf(1.0f + fmv, -2.0f, 4.0f); S->ph -= fm_floorf(S->ph);
        x = sine_c(S->ph + po + S->fb * shp * 0.45f); S->fb = x;
        break;
    case T_FOLD:
        S->ph += inc * clampf(1.0f + fmv, -2.0f, 4.0f); S->ph -= fm_floorf(S->ph);
        x = sine_c(sine_c(S->ph + po) * (1.0f + shp * 5.0f) * 0.25f);
        break;
    case T_FM: {                                 /* two operators: the index falling as the note does */
        static const float FR[8] = { 1.0f, 2.0f, 3.0f, 0.5f, 1.41421f, 3.5f, 2.0f, 1.0f };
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
        float w = noise_bi(&S->noise);
        S->r1lp += fo * S->r1bp; float hp = w - S->r1lp - qd * S->r1bp; S->r1bp += fo * hp;
        x = S->r1bp * (0.25f + 0.9f * qd) * 1.6f;
        break;
    }
    case T_STRING: {
        float len = (float)S->ks_len * clampf(1.0f - (fmv + po) * 0.04f, 0.9f, 1.1f);
        int L = (int)len; float fr = len - (float)L + S->ks_frac;
        if (fr >= 1.0f) { fr -= 1.0f; L++; }
        if (L >= KS_MAX - 1) L = KS_MAX - 2;
        if (L < 2) L = 2;
        int r0 = S->ks_pos - L; if (r0 < 0) r0 += KS_MAX;
        int r1 = r0 - 1; if (r1 < 0) r1 += KS_MAX;
        float a = from16(S->ks[r0]), b = from16(S->ks[r1]), y = a + (b - a) * fr;
        S->ks_lp += (0.35f + 0.6f * shp) * (y - S->ks_lp);
        S->ks[S->ks_pos] = to16(S->ks_lp * (0.9935f + 0.0062f * shp));
        if (++S->ks_pos >= KS_MAX) S->ks_pos = 0;
        x = y * 1.4f;
        break;
    }
    case T_PING: {                               /* a resonance struck (a short soft push, never a one-sample click) */
        float fo = clampf(2.0f * PI_F * inc * clampf(1.0f + (fmv + po) * 0.6f, 0.2f, 3.0f), 0.002f, 0.9f), qd = 0.12f - 0.115f * shp;
        float in = 0;
        if (S->exc > 0.0f) { if (S->hold <= 0.0f) S->hold = S->exc; S->hcnt += 1.0f / 32.0f; in = S->hold * 0.5f / fo * 0.056f * sine_c(S->hcnt * 0.5f); if (S->hcnt >= 1.0f) { S->exc = 0; S->hold = 0; S->hcnt = 0; } }
        S->r1lp += fo * S->r1bp; float hp = in - S->r1lp - qd * S->r1bp; S->r1bp += fo * hp;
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
        float pul = (S->ph < 0.3f ? 1.0f : -0.43f) + blep_(S->ph, ic) - 0.715f * blep_(q2, ic);
        float v = clamp01(shp + (fmv + po) * 0.25f) * 4.0f; int vi = (int)v; if (vi > 3) vi = 3; float vf = v - (float)vi;
        static const float F1[5] = { 800, 400, 300, 450, 330 }, F2[5] = { 1150, 2000, 2300, 800, 1000 };   /* a e i o u */
        float k1 = 2.0f * PI_F * (F1[vi] + (F1[vi + 1] - F1[vi]) * vf) / SR, k2 = 2.0f * PI_F * (F2[vi] + (F2[vi + 1] - F2[vi]) * vf) / SR;
        S->r1lp += k1 * S->r1bp; float h1 = pul - S->r1lp - 0.18f * S->r1bp; S->r1bp += k1 * h1;
        S->r2lp += k2 * S->r2bp; float h2 = pul - S->r2lp - 0.22f * S->r2bp; S->r2bp += k2 * h2;
        x = (S->r1bp + 0.6f * S->r2bp) * 0.5f;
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
    if (S->drv > 1.01f) x = soft_clip(x * S->drv) * S->drv_n;   /* its own DRIVE */
    return x;
}

void engine_block_patch(Engine *e)
{
    Patch *p = e->p;
    int n = e->nblk, nsub = n / BLK;
    uint32_t c0 = e->clock ? e->clock() : 0;
    float *oL = e->dry[e->dcur][0], *oR = e->dry[e->dcur][1];
    /* TANGLE: the cables' depth (0 none, 50 as dealt, 100 twice) */
    float T = (float)p->tangle * 0.01f, tg = T < 0.5f ? T * 2.0f : 1.0f + (T - 0.5f) * 2.0f;
    /* the cables in use this block: from, to (an oscillator and its input, or a cutoff), the amount gliding across it */
    int cf[NCAB], ct[NCAB], ck[NCAB], nc = 0; float ca[NCAB], cd[NCAB];
    for (int i = 0; i < NCAB; i++) {
        const Cable *c = &p->c[i];
        float want = c->on ? (float)c->amt * 0.01f * tg : 0.0f;
        if (c->on && p->drift) {                 /* DRIFT: each cable's depth wandering, tangling and untangling by itself */
            float D = (float)p->drift * 0.01f, v = drift_step(&e->cw[i], &e->rng, (float)n / SR);
            want *= clampf(1.0f + v * D * 1.2f, 0.0f, 2.0f);
        }
        if (c->on && c->to < DST_LP && c->from == c->to / NKINDS) want = fm_minf(want, 0.9f);   /* (into itself: feedback, held in) */
        float a0 = e->cab_lvl[i];
        e->cab_lvl[i] = want;
        if (want <= 0.0f && a0 <= 0.0f) continue;
        cf[nc] = c->from; ct[nc] = c->to < DST_LP ? c->to / NKINDS : c->to; ck[nc] = c->to < DST_LP ? c->to % NKINDS : -1;
        ca[nc] = a0; cd[nc] = (want - a0) / (float)n; nc++;
    }
    float beat = e->beat0, dbeat = e->rate * (float)BLK / (float)TPB, dts = (float)BLK / SR;
    int ei = 0;
    for (int i = 1; i < e->nq; i++) { Ev v = e->q[i]; int j = i; while (j > 0 && ((int32_t)(e->q[j - 1].tick - v.tick) > 0 || (e->q[j - 1].tick == v.tick && e->q[j - 1].sub > v.sub))) { e->q[j] = e->q[j - 1]; j--; } e->q[j] = v; }
    for (int sb = 0; sb < nsub; sb++) {
        float tnow = e->frac + e->rate * (float)((sb + 1) * BLK);   /* (in ticks from the block's start) */
        while (ei < e->nq && (float)(int32_t)(e->q[ei].tick - e->tick) + e->q[ei].sub <= tnow) { start_note(e, &e->q[ei]); ei++; }
        uint32_t tk = e->tick + (uint32_t)tnow;
        if (e->off_on && (int32_t)(tk - e->off_tick) >= 0) { e->off_on = 0; if (p->vca == V_GATE && e->stage && e->stage < 3) e->stage = 3; }
        if (!e->playing && p->vca == V_DRONE && e->stage && e->stage < 3) e->stage = 3;
        for (int s = 0; s < NSRC; s++) { Src *S = &e->S[s]; float mt = e->mute[s] ? 0.0f : 1.0f; S->mute_g += (mt - S->mute_g) * 0.12f; }
        control_mods(e, beat, dts);
        for (int s = 0; s < NSRC; s++) control_src(e, s);
        control_voice(e);
        beat += dbeat;
        for (int j = 0; j < BLK; j++) {
            /* the envelope, the voice's one */
            if (e->stage == 1) { e->env += e->att_k * (1.15f - e->env); if (e->env >= 1.0f) { e->env = 1.0f; e->stage = 2; } }
            else if (e->stage == 2) { if (p->vca == V_ENV) e->env *= e->dec_k; else if (p->vca == V_GATE) e->env += (0.85f - e->env) * 0.0005f; else e->env += (1.0f - e->env) * 0.0005f; }
            else if (e->stage == 3) e->env *= e->dec_k;
            else if (p->vca == V_DRONE && e->playing) e->stage = 2;   /* (a drone: open while it plays) */
            if (e->env < 1e-5f && e->stage >= 2 && p->vca != V_DRONE) { e->env = 0; e->stage = 0; }
            float env = e->env;
            /* the cables: each oscillator's inputs from the others' last sample (and the cutoffs') */
            float fmv[NSRC] = { 0, 0, 0, 0 }, pmv[NSRC] = { 0, 0, 0, 0 }, sh[NSRC] = { 0, 0, 0, 0 }, am[NSRC] = { 1, 1, 1, 1 }, lpm = 0, hpm = 0;
            int sy[NSRC] = { 0, 0, 0, 0 };
            for (int c = 0; c < nc; c++) {
                const Src *F = &e->S[cf[c]]; float x = F->last, a = ca[c]; ca[c] += cd[c];
                switch (ck[c]) {
                case K_FM: fmv[ct[c]] += a * x; break;
                case K_PM: pmv[ct[c]] += a * x; break;
                case K_SHAPE: sh[ct[c]] += a * 0.5f * x; break;
                case K_RING: { float aa = a > 1.0f ? 1.0f : a; am[ct[c]] *= 1.0f + aa * (x - 1.0f); break; }
                case K_SYNC: if (x > 0.0f && F->last2 <= 0.0f && a > 0.05f) sy[ct[c]] = 1; break;
                default: if (ct[c] == DST_LP) lpm += a * 1.5f * x; else hpm += a * 1.5f * x; break;   /* (a cutoff, at audio rate) */
                }
            }
            /* the four oscillators, running all the time (their cables live whatever the envelope), mixed */
            float sumL = 0, sumR = 0;
            for (int s = 0; s < NSRC; s++) {
                Src *S = &e->S[s]; const SrcP *sp = &p->s[s];
                if (sy[s]) { S->ph = 0; S->ph2 = 0; if (sp->type == T_PING) S->exc = 0.5f; else if (sp->type == T_BUBBLE) S->sw = 1.0f; }
                float x = osc_tick(S, sp, S->inc, fmv[s], pmv[s] * 0.5f, clamp01(S->shp + sh[s]), env) * am[s];
                {   float ax = fm_fabsf(x);      /* (a tangled loop kept in bounds: past 1, softly to at most 1.5) */
                    if (ax > 1.0f) { float o = ax - 1.0f; o = 1.0f + 0.5f * o / (0.5f + o); x = x < 0 ? -o : o; }
                }
                S->last2 = S->last; S->last = x;
                S->wb[j] = x;                    /* (kept for the screen's wave, below) */
                sumL += x * S->gl; sumR += x * S->gr;
                float ax = fm_fabsf(x * (S->gl + S->gr)); if (ax > S->meter) S->meter = ax;
                S->inc += S->inc_d; S->shp += S->shp_d; S->gl += S->gl_d; S->gr += S->gr_d;
            }
            /* the voice's filter: the low-pass (its cutoff moved by the cables, the envelope (SQUELCH) and the LFOs), the
             * high-pass; then the envelope */
            if (!e->lp_open) {
                float fo = e->lpf * clampf(1.0f + lpm + e->sq * env, 0.08f, 12.0f); if (fo > 0.85f) fo = 0.85f;
                e->llp[0] += fo * e->lbp[0]; float h0 = sumL - e->llp[0] - e->lpq * e->lbp[0]; e->lbp[0] += fo * h0; sumL = e->llp[0];
                e->llp[1] += fo * e->lbp[1]; float h1 = sumR - e->llp[1] - e->lpq * e->lbp[1]; e->lbp[1] += fo * h1; sumR = e->llp[1];
                for (int c = 0; c < 2; c++) if (e->llp[c] > 4.0f || e->llp[c] < -4.0f) { e->llp[c] *= 0.5f; e->lbp[c] *= 0.5f; }
            }
            if (e->hp_on) {
                float ho = clampf(e->hpf * (1.0f + hpm), 0.0005f, 0.85f);
                e->hlp[0] += ho * e->hbp[0]; float h0 = sumL - e->hlp[0] - 1.2f * e->hbp[0]; e->hbp[0] += ho * h0; sumL = h0;
                e->hlp[1] += ho * e->hbp[1]; float h1 = sumR - e->hlp[1] - 1.2f * e->hbp[1]; e->hbp[1] += ho * h1; sumR = h1;
            }
            float g = env * e->vel;
            int i = sb * BLK + j;
            oL[i] = sumL * g; oR[i] = sumR * g;
            e->lpf += e->lpf_d; e->hpf += e->hpf_d;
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
    for (int s = 0; s < NSRC; s++) { Src *S = &e->S[s]; e->meter[s] = fm_minf(1.0f, S->meter * 1.5f * e->env); S->meter *= 0.6f; e->env_s[s] = e->env; }
    e->tick += (uint32_t)(e->frac + e->rate * (float)n); e->frac = e->frac + e->rate * (float)n; e->frac -= fm_floorf(e->frac);
    e->beat = (float)(e->tick % ((uint32_t)TPB * 4096u)) / (float)TPB + e->frac / (float)TPB;
    if (e->clock) e->cost_patch = (float)(e->clock() - c0);
}

/* ------------------------------------------------------------------ the mix and the output's effects: DRIVE (tape-
 * like, uneven: warmth to fuzz), LO-FI (fewer samples, fewer bits),
 * COMP (it squeezes the garden together: glue to pumping); then LOW CUT, the top's slope, the dip under Expectation
 * Reality's kick and the leveller. Their settings glide a control step at a time; DRIVE's unevenness leaves no DC
 * (LOW CUT takes it out after) */
void engine_block_mix(Engine *e, float *outL, float *outR)
{
    Patch *p = e->p;
    int n = e->nblk;
    uint32_t c0 = e->clock ? e->clock() : 0;
    float lc = LOWCUT_HZ[p->lowcut % NUM_LOWCUTS];
    if (fm_fabsf(lc - e->lc_hz) > 0.5f) { e->lc_hz += (lc - e->lc_hz) * 0.2f; for (int c = 0; c < 4; c++) svf_set(&e->lc[c], e->lc_hz, c & 1 ? 1.31f : 0.54f); }
    float L = (float)p->link * 0.01f;
    float clean_t = e->clean ? 0.0f : 1.0f;      /* (USB AUDIO's OUTPUT CLEAN: the output's effects out) */
    float drv_t = (float)p->drive * 0.01f, lofi_t = (float)p->lofi * 0.01f, cmp_t = (float)p->comp * 0.01f;
    for (int sb = 0; sb < n / BLK; sb++) {
        float dk = 1.0f / (float)BLK;
        float drv0 = e->drv_v, lofi0 = e->lofi_v, cmp0 = e->cmp_v;
        e->drv_v += (drv_t * e->clean_g - e->drv_v) * 0.05f; e->lofi_v += (lofi_t * e->clean_g - e->lofi_v) * 0.05f; e->cmp_v += (cmp_t * e->clean_g - e->cmp_v) * 0.05f;
        /* COMP's gain: worked out once a control step from its level (a peak follower), slid to a sample at a time */
        float thr = -8.0f - 22.0f * e->cmp_v, ratio = 1.0f + 7.0f * e->cmp_v;
        float lvl_db = 6.0206f * fm_log2f(e->cmp_env + 1e-6f), over = lvl_db - thr;
        float gdb = over > 0.0f ? -over * (1.0f - 1.0f / ratio) : 0.0f;
        float cg_t = fm_exp2f(gdb * 0.166096f), cg0 = e->cmp_g, cg_d = (cg_t - cg0) * dk;
        for (int j = 0; j < BLK; j++) {
            int i = sb * BLK + j;
            float f = (float)j * dk;
            e->clean_g += (clean_t - e->clean_g) * 0.002f;
            float l = e->dry[e->dcur ^ 1][0][i], r = e->dry[e->dcur ^ 1][1][i];
            float dv = drv0 + (e->drv_v - drv0) * f;
            if (dv > 0.005f) {                   /* DRIVE: pushed into an uneven curve, its level held */
                float g = 1.0f + dv * dv * 10.0f, bias = 0.18f * dv, nb = soft_clip(bias), nn = (1.0f + g) / g;
                l = (soft_clip(l * g + bias) - nb) * nn; r = (soft_clip(r * g + bias) - nb) * nn;
            }
            float lv = lofi0 + (e->lofi_v - lofi0) * f;
            if (lv > 0.005f) {                   /* LO-FI: held for longer and longer between samples, fewer and fewer levels */
                e->lf_cnt += 1.0f - lv * 0.94f;
                if (e->lf_cnt >= 1.0f) {
                    e->lf_cnt -= fm_floorf(e->lf_cnt);
                    float q = fm_exp2f(13.0f - lv * 9.5f);
                    e->lf_h[0] = (float)(int32_t)(l * q) / q; e->lf_h[1] = (float)(int32_t)(r * q) / q;
                }
                float w = clamp01(lv * 4.0f);   /* (eased in, never a jump) */
                l += (e->lf_h[0] - l) * w; r += (e->lf_h[1] - r) * w;
            }
            float cv = cmp0 + (e->cmp_v - cmp0) * f;
            {   float a = fm_maxf(fm_fabsf(l), fm_fabsf(r));   /* COMP's ears: quick to rise (3 ms), slow to fall (150 ms) */
                e->cmp_env += (a - e->cmp_env) * (a > e->cmp_env ? 0.0075f : 0.00015f);
                e->cmp_g = cg0 + cg_d * (float)(j + 1);
                if (cv > 0.005f) { l *= e->cmp_g; r *= e->cmp_g; }
            }
            l = svf_hp(&e->lc[1], svf_hp(&e->lc[0], l)); r = svf_hp(&e->lc[3], svf_hp(&e->lc[2], r));
            /* the top: a gentle slope from ~6 kHz, the air above left to Expectation Reality's hats, aliasing tamed */
            e->top[0] += 0.55f * (l - e->top[0]); e->top[1] += 0.55f * (r - e->top[1]); l = e->top[0]; r = e->top[1];
            /* Expectation Reality's kick: the garden dips under it (LINK: up to 7 dB), back within an eighth */
            float dg = 1.0f - L * 0.55f * e->duck;
            e->duck_g += (dg - e->duck_g) * (dg < e->duck_g ? 0.02f : 0.0015f);
            e->duck *= 0.99975f;
            l *= e->duck_g; r *= e->duck_g;
            /* the leveller: the garden held at about the same loudness whatever the patch (tangled ones swing wildly) */
            e->lev_ss += (0.5f * (l * l + r * r) - e->lev_ss) * 0.00002f;
            {   float pk = fm_maxf(fm_fabsf(l), fm_fabsf(r)); e->lev_pk = pk > e->lev_pk ? pk : e->lev_pk * 0.99998f; }
            outL[i] = l * e->lev_g; outR[i] = r * e->lev_g;
        }
    }
    float rms = fm_sqrtf(e->lev_ss + 1e-9f), want = clampf(LEV_RMS / (rms + 1e-4f), 0.3f, 3.0f);
    if (rms < 0.004f) want = e->lev_g;            /* (silence: left as it is) */
    want = fm_minf(want, 0.7f / (e->lev_pk + 1e-4f));   /* (a sparse patch's quiet stretches never pull its notes up past -3 dB) */
    if (engine_raw) want = e->lev_g = 1.0f;
    e->lev_g += (want - e->lev_g) * (want < e->lev_g ? 0.05f : 0.01f);   /* (down quicker than up) */
    if (e->clock) e->cost_fx = (float)(e->clock() - c0);
}
