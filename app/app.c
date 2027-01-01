/* SPDX-License-Identifier: MPL-2.0 */
/* Bubble Gardens: a wild generative modular-style synth for the M-VAVE FM-1, made to play with Expectation Reality.
 * One voice built like a small modular: four oscillators modulating each other through cables, one filter, one
 * envelope, the output's effects; six LFOs; two polymetric sequencers each patched to two of the oscillators; REC
 * re-patches it. Part of fm1-base's unity build (device/unity.c, host/plat_host.c): gfx.c and announce.c are in scope.
 * Expectation Reality's app (After Images' before it), its pages, its saving and its clock, made over for the patch.
 *
 * Controls
 *   K1-K4              at HOME the oscillators' levels; HOME held + K1-K4 their octaves; on the other pages, their
 *                      four settings
 *   HOME EDIT SEQ ENV FX LFO GLO ARP   the pages: HOME, OSCILLATOR, SEQUENCER 1, ENVELOPE, EFFECTS, MATRIX, MACROS,
 *                      MIDI; pressed again EDIT: TUNING; SEQ: SEQ 1 PLAYS, SEQUENCER 2, SEQ 2 PLAYS, LANES; ENV: FILTER;
 *                      LFO: LFOS, MOTION; GLO: PERSONALITY, VISUALS, SCALE; ARP: CHANNELS, USB AUDIO, BLUETOOTH
 *   HOME tapped at HOME   the processor's load, and whether saving works
 *   SELECT, SEL        the oscillator the OSCILLATOR and TUNING pages show (on MATRIX, the slot); HOME held + SELECT
 *                      at home: the visuals' ZOOM
 *   PRESET             the chosen oscillator's type;   ALGORITHM   your saved patches
 *   REC                a new patch; held: new sequencers on the same instrument; SEL held + REC: a new instrument
 *                      playing the same sequences; HOME held + REC: the cables and LFOs rewired
 *   SAVE               keep the patch; PLAY start / stop; HOME held + OCT- / OCT+  back and forward through the patches
 *                      REC replaced; OCT- / OCT+ the keys' octave
 *   white keys         (v2.1) the sixteen CLIPS, each next when the playing one ends; HOME held: the voice played in
 *                      the scale; SEL held: the bottom four mute A, B, C, D
 *   black keys         performance effects while held (high-pass, half, double, freeze, stutter, ratchet, scatter, slide,
 *                      octave down, up, low-pass); HOME held: the randomisers (A's shape, note, cutoff; B's ...) */
#include "fastmath.h"
#include "dsp/engine.h"
#include "btdev.h"

static Engine eng PLAT_POOL;

/* ------------------------------------------------------------------ settings */
#define SET_MAGIC 0x42474731u            /* "BGG1" */
#define SET_VER 7                        /* the settings' version: each update that adds to them moves this on, and
                                          * settings_load brings an older one's forward (nothing saved is ever lost) */
#define NSAVED 16
typedef struct {
    uint32_t magic;
    uint8_t ver, slot, nsaved, playing;  /* slot: the saved patch playing (255: none) */
    uint8_t sync, midi_on, listen, cc_in; /* CLOCK INT / IN / OUT; NOTES OUT; LISTEN (Expectation Reality heard); CC IN */
    uint8_t listen_ch, out_ch, palette, style;   /* LISTEN CH (Expectation Reality's OUT CH: 10); OUT CH (the first of
                                          * three); the screen's palette and STYLE */
    uint8_t usb_full, usb_lvl, bright, bt_on;   /* USB AUDIO's CONTROL (bit 0: FIXED) and OUTPUT (bit 1: CLEAN), GAIN;
                                          * VISUALS' BRIGHT; BT MIDI (bits 0-1: OFF, FIND ME, HOST; bit 2 CLOCK THRU) */
    uint8_t speed, vis, once, zoom;      /* VISUALS' SPEED; once: what an update did once (bit 0: v2.1's SIERPINSKI);
                                          * zoom (v2.4, in the last spare byte: 0 as before): VENN's and
                                          * SIERPINSKI's, 0 .. ZOOM_MAX;
                                          * vis (v2.1, in a spare byte): 1 VENN, 2 SIERPINSKI, with STYLE
                                          * left on MATRIX (so an older firmware, going back, shows its MATRIX and keeps the settings) */
    Patch cur;
    Patch saved[NSAVED];
} settings_t;
_Static_assert(sizeof(settings_t) <= PLAT_STORE_MAX, "the settings must fit one stored object");

static settings_t set;
/* (v2.8) the patch a knob turns and the screen shows: the settings' own, or a copy with a clip's locks over it (ed_begin) */
static Patch *cur_ = &set.cur;
#define CUR (*cur_)
static Locks lk;                         /* the clips' locks, the patch playing's */
#ifdef PLAT_HOST
static uint32_t mx_seen;                 /* (the black keys the MATRIX has pressed, till asked: expect mxseen) */
static uint32_t klit_now, klit_flash;    /* (the keys lit, the white ones flashing: for the tests) */
#endif
static uint8_t ch_k[NCHAIN]; static int ch_n; static uint32_t wk_t;   /* (a CHAIN being picked) */
static int wk_clip = -1, wk_key, wk_used;    /* the white key held: its clip; used for a lock (so letting go doesn't pick it) */
#define PENDING (eng.pend_on && wk_clip < 0)   /* (a knob turned in the waiting patch too, but never a lock) */
static uint8_t save_over;
static uint32_t xr_seen, xr_saves, save_end;
#define NPAL 16
#define ZOOM_MAX 32                     /* (SIERPINSKI's 8 steps an octave, to x16; VENN's 16, to x4) */
static uint8_t set_dirty;
static int store_ok = 1;
static uint32_t autosave_at;
static uint32_t stopped_at;                 /* (when it stopped: STOP, or the clock's leader's) */
#define AUTOSAVE_MS 8000u
enum { SYNC_INT, SYNC_IN, SYNC_OUT, NSYNC };
static const char *const SYNC_NAME[NSYNC + 1] = { "INT", "IN", "OUT", "THRU" };
#define CLK_IN (set.sync == SYNC_IN)
#define CLK_OUT (set.sync == SYNC_OUT)
#define CLK_THRU (set.sync == SYNC_IN && (set.bt_on >> 2 & 1u))
#define BT_MODE (set.bt_on & 3u)
#define VIS (set.vis & 7)                /* (its low bits; FREEZE's LEVEL above them) */
/* FREEZE's page (v3.1, the owner's: "an fx config setting to choose plain freeze or side chain freeze"): one setting for every patch, in bits
 * older versions left at 0 and never look at (once's 1 to 7, vis's 3 to 5), so each reads 0 as its default */
enum { FRZ_MODE, FRZ_PUMP, FRZ_LEVEL, FRZ_LIFE }; enum { FM_PLAIN, FM_PUMP, FM_UNDER, FM_BOTH };
static const struct { uint8_t sh, mask, n, def; } FRZ[4] = { { 1, 3, 4, FM_BOTH }, { 3, 7, 8, 6 }, { 3, 7, 8, 5 }, { 6, 3, 4, 2 } };
static const uint8_t FRZ_PCT[8] = { 0, 15, 30, 45, 60, 75, 90, 100 };
static int frz_get(int w) { const int v = (w == FRZ_LEVEL ? set.vis : set.once) >> FRZ[w].sh & FRZ[w].mask; return (v + FRZ[w].def) % FRZ[w].n; }
static void frz_put(int w, int v)
{
    const int c = (v - FRZ[w].def + FRZ[w].n) % FRZ[w].n; uint8_t *b = w == FRZ_LEVEL ? &set.vis : &set.once;
    *b = (uint8_t)((*b & ~(FRZ[w].mask << FRZ[w].sh)) | c << FRZ[w].sh);
}

/* 4X4 (v3.2) for what REC deals: vis's bit 6, 0 (on) the default; the knob on CLIPS turns it with the patch's own, and it sticks */
#define ROLL_FREE 64u
#define ROLL_KEYS 128u                   /* (KEYS IN REC, v3.4: its bit 7, 0 (off) the default) */
static void settings_defaults(void)
{
    memset(&set, 0, sizeof set);
    set.magic = SET_MAGIC; set.ver = SET_VER; set.slot = 255;
    set.midi_on = 1; set.listen = 1; set.cc_in = 1; set.sync = SYNC_INT;
    set.listen_ch = 9; set.out_ch = 0; set.palette = 9; set.style = 0; set.vis = 2; set.once = 1;   /* (v2.1: SIERPINSKI the main one, the owner's) */
    set.usb_full = 0; set.usb_lvl = 80; set.bright = 80; set.speed = 50;
    patch_default(&set.cur);
}

static int settings_ok(void)
{
    if (set.magic != SET_MAGIC || set.ver < 1 || set.ver > SET_VER || set.nsaved > NSAVED) return 0;
    /* (v3.4: anything in them not right put right by itself: one number out of place, a patch a later version wrote, threw every saved patch away) */
    if (set.slot != 255 && set.slot >= set.nsaved) set.slot = 255;
    if (set.sync >= NSYNC) set.sync = SYNC_INT;
    if (set.midi_on > 1) set.midi_on = 1;
    if (set.listen > 1) set.listen = 1;
    if (set.cc_in > 1) set.cc_in = 1;
    if (set.listen_ch > 15) set.listen_ch = 9;
    if (set.out_ch > 13) set.out_ch = 0;
    if (set.palette >= NPAL) set.palette = 9;
    if (set.style > 1) set.style = 0;
    if (set.usb_full > 3) set.usb_full = 0;
    if (set.usb_lvl > 100) set.usb_lvl = 80;
    if (set.bright > 100) set.bright = 80;
    if (set.speed > 100) set.speed = 50;
    if (!patch_ok(&set.cur)) patch_default(&set.cur);
    for (int i = 0; i < set.nsaved; i++) if (!patch_ok(&set.saved[i])) { static Patch d; const uint32_t sd = set.saved[i].seed; patch_default(&d); d.seed = sd; set.saved[i] = d; }   /* (that one alone: a first
                                                  * patch under its name) */
    /* (v0.1-0.3's fifth personality, FERAL, gone from v0.4: a patch of it read as FIZZ; as kept, 4 is only ever that) */
    if (set.cur.pers >= PERS_DIM) set.cur.pers = PERS_FIZZ;
    for (int i = 0; i < NSAVED; i++) if (set.saved[i].pers >= PERS_DIM) set.saved[i].pers = PERS_FIZZ;
    return 1;
}

/* (v1.7) a patch from before: each oscillator's DRIVE gone (its byte ENTROPY's now: none, the owner's), LO-FI's TYPE a
 * third of what it was (TAPE .. DIGITAL now the first third of TAPE .. DIGITAL .. DISTORTION .. FOLD: it sounds as it
 * did), and so a third of every LFO's, lane's and sequencer's cable's depth on it */
static uint8_t third(uint8_t v) { return (uint8_t)((v + 1) / 3); }
static void bring_v7(Patch *p)
{
    for (int s = 0; s < NSRC; s++) p->s[s].ent = 0;
    p->lofitype = third(p->lofitype);
    for (int i = 0; i < NLFO; i++) if (p->l[i].to == DST_LTYPE) p->l[i].depth = third(p->l[i].depth);
    for (int q = 0; q < NSEQ; q++) if (p->q[q].lane_to == DST_LTYPE) p->q[q].lane_amt = third(p->q[q].lane_amt);
    for (int i = 0; i < NCAB; i++) { Cable *c = pcab(p, i); if (c->from >= NSRC && c->to == DST_LTYPE) c->amt = third(c->amt); }
}
static void bring_all_v7(void) { bring_v7(&set.cur); for (int i = 0; i < NSAVED; i++) bring_v7(&set.saved[i]); }

static uint8_t store_buf[sizeof(settings_t)] __attribute__((aligned(4)));   /* (what's kept, read in: the settings at power-on, the locks) */
/* (v2.9: DIMENSIONS and ENTITY kept as older versions can read them: pers_pack) */
static void pers_all(settings_t *t, void (*f)(Patch *)) { f(&t->cur); for (int i = 0; i < NSAVED; i++) f(&t->saved[i]); }
static int settings_put(void)
{
    memcpy(store_buf, &set, sizeof set); pers_all((settings_t *)(void *)store_buf, pers_pack);
    return plat_store_save(OBJ_SETTINGS, store_buf, sizeof set) == 0;
}
/* the settings kept: this version's own, or (in later versions) an older one brought forward, case by case, never
 * dropping one; or nothing usable (another firmware's, a first start): the defaults */
static void settings_load(void)
{
    uint8_t *const raw = store_buf;
    int n = plat_store_load(OBJ_SETTINGS, raw, sizeof store_buf);
    uint32_t magic = n >= 4 ? *(const uint32_t *)raw : 0;
    int ver = n >= 5 ? raw[4] : 0;
    const int v4n = (int)(__builtin_offsetof(settings_t, cur) + (1 + NSAVED) * PATCH_V4_SIZE);
    const int v5n = (int)(__builtin_offsetof(settings_t, cur) + (1 + NSAVED) * PATCH_V5_SIZE);
    if (magic == SET_MAGIC && ver == SET_VER && n == (int)sizeof set) memcpy(&set, raw, sizeof set);
    else if (magic == SET_MAGIC && ver == 6 && n == (int)sizeof set) {
        /* v1.4-1.6's: the same size; DRIVE gone, LO-FI's TYPE a third (bring_v7); every patch kept */
        memcpy(&set, raw, sizeof set);
        bring_all_v7();
        set.ver = SET_VER;
        store_ok = settings_put();
    }
    else if (magic == SET_MAGIC && ver == 5 && n == v5n) {
        /* v1.1-1.3's: each patch 16 bytes shorter (v1.4's PROGRESSION at its end: off); every patch kept */
        memset(&set, 0, sizeof set);
        memcpy(&set, raw, __builtin_offsetof(settings_t, cur));
        for (int i = 0; i <= NSAVED; i++)
            memcpy(i ? (void *)&set.saved[i - 1] : (void *)&set.cur, raw + __builtin_offsetof(settings_t, cur) + (uint32_t)i * (uint32_t)PATCH_V5_SIZE, PATCH_V5_SIZE);
        bring_all_v7();
        set.ver = SET_VER;
        store_ok = settings_put();
    }
    else if (magic == SET_MAGIC && ver >= 2 && ver <= 4 && n == v4n) {
        /* v0.3-1.0's: each patch 16 bytes shorter (v1.1's four more cables at its end: none); every patch kept */
        memset(&set, 0, sizeof set);
        memcpy(&set, raw, __builtin_offsetof(settings_t, cur));
        for (int i = 0; i <= NSAVED; i++)
            memcpy(i ? (void *)&set.saved[i - 1] : (void *)&set.cur, raw + __builtin_offsetof(settings_t, cur) + (uint32_t)i * (uint32_t)PATCH_V4_SIZE, PATCH_V4_SIZE);
        if (ver <= 3) set.cur.lowcut = 2;        /* (v0.6-0.9's: LOW CUT one setting for every patch now: 90 Hz once) */
        if (ver == 2) {                          /* (v0.3-0.5's: DRIVE gone, its two bytes CHORUS's now: off, JUNO I; COMP TYPE
                                                  * a mode now: GLUE) */
            set.cur.drive = 0; set.cur.drvtype = CH_JUNO1; set.cur.cmptype = CM_GLUE;
            for (int i = 0; i < NSAVED; i++) { set.saved[i].drive = 0; set.saved[i].drvtype = CH_JUNO1; set.saved[i].cmptype = CM_GLUE; }
        }
        bring_all_v7();
        set.ver = SET_VER;
        store_ok = settings_put();
    }
    else if (magic == SET_MAGIC && ver == 1 && n == (int)(__builtin_offsetof(settings_t, cur) + (1 + NSAVED) * PATCH_V1_SIZE)) {
        /* v0.1-0.2's: each patch 32 bytes shorter (the effects' characters, then v1.1's cables new at its end), the FILTER ENV new in three
         * spare bytes (zero): brought forward, every saved patch kept, each sounding as it did */
        static Patch old;
        memset(&set, 0, sizeof set);
        memcpy(&set, raw, __builtin_offsetof(settings_t, cur));
        for (int i = 0; i <= NSAVED; i++) {
            memset(&old, 0, sizeof old);
            memcpy(&old, raw + __builtin_offsetof(settings_t, cur) + (uint32_t)i * (uint32_t)PATCH_V1_SIZE, PATCH_V1_SIZE);
            patch_bring(&old);
            if (i == 0) { old.activity = 0; old.evolve = 0; old.drift = 10; old.lowcut = 2; set.cur = old; }   /* (the patch playing: v0.3's
                                                  * start, sparse, steady, a little drift; the saved ones keep theirs) */
            else set.saved[i - 1] = old;
        }
        bring_all_v7();
        set.ver = SET_VER;
        store_ok = settings_put();
    }
    else n = -1;
    if (set.bt_on > 7u || (set.bt_on & 3u) > 2u) set.bt_on = 0;
    if (n >= 0 && set.zoom > ZOOM_MAX) set.zoom = 0;
    if (n < 0 || !settings_ok()) {
        settings_defaults(); store_ok = settings_put();
    } else pers_all(&set, pers_unpack);
    if (!(set.once & 1u)) {                      /* (v2.1, once: SIERPINSKI the main view now, the owner's, for anyone on the old
                                                  * MATRIX; PATCH or a choice kept) */
        if (!set.style && !VIS) set.vis |= 2;
        set.once |= 1u;
        store_ok = settings_put();
    }
    {   /* power-on: an oscillator turned right down was a mute of the moment (unless it was dealt hidden) */
        for (int s = 0; s < NSRC; s++) if (set.cur.s[s].level > 0 && set.cur.s[s].level < 10) set.cur.s[s].level = 60;
    }
    set.playing = 1;
}

/* ------------------------------------------------------------------ the clips' locks, kept: the playing patch's and each saved
 * one's, each with a mark of the patch it belongs to (an older version put back for a while may have saved others in
 * those places: theirs are left alone, never laid over them) */
#define LK_MAGIC 0x4B4C4742u
typedef struct { uint32_t tag; Locks k; } LkSlot;
typedef struct { uint32_t magic; uint8_t ver, n, slots, coff; LkSlot s[1 + NSAVED]; } LkStore;   /* (coff, v3.3: CLK OFFSET, in the byte that was spare and 0) */
static int clk_off;                      /* CLK OFFSET, ms: under 0 early (kept with the locks, 0 to 50 or 256 less: the settings have no byte left) */
#define COFF_MIN (-200)
#define COFF_MAX 50
_Static_assert(sizeof(LkStore) <= sizeof(settings_t) && sizeof(LkStore) <= PLAT_STORE_MAX, "the locks fit the buffer and a stored object");
static uint32_t lk_tag(const Patch *p) { return (p->seed ^ (p->pseed << 7 | p->pseed >> 25) ^ (uint32_t)p->pers << 13) | 1u; }
static LkStore *lk_read(void)
{
    LkStore *S = (LkStore *)(void *)store_buf;
    int n = plat_store_load(OBJ_LOCKS, S, sizeof *S);
    if (n != (int)sizeof *S || S->magic != LK_MAGIC || S->ver != 1 || S->n != NLOCK || S->slots != 1 + NSAVED) {   /* (none, or another firmware's) */
        S->magic = LK_MAGIC; S->ver = 1; S->n = NLOCK; S->slots = 1 + NSAVED; S->coff = 0;
        for (int i = 0; i < 1 + NSAVED; i++) { S->s[i].tag = 0; for (int j = 0; j < NLOCK; j++) S->s[i].k.l[j].off = S->s[i].k.l[j].val = 0; locks_clear(&S->s[i].k); }
    }
    return S;
}
static void lk_load(int i, const Patch *p, Locks *out)   /* i: 0 the playing patch's, 1 on a saved one's */
{
    const LkStore *S = lk_read(); if (!i) { clk_off = S->coff <= COFF_MAX ? S->coff : (int)S->coff - 256; if (clk_off < COFF_MIN) clk_off = 0; }
    if (S->s[i].tag == lk_tag(p)) *out = S->s[i].k; else locks_clear(out);
    if (out->nchain > NCHAIN) out->nchain = 0;
}
static int lk_same(const LkSlot *a, uint32_t tag, const Locks *k)
{
    int n = 0; for (int j = 0; j < NLOCK; j++) { if (a->k.l[j].clip != k->l[j].clip) return 0; if (k->l[j].clip != 0xFFu) { n++; if (a->k.l[j].off != k->l[j].off || a->k.l[j].val != k->l[j].val) return 0; } }
    if (a->k.nchain != k->nchain) return 0;
    for (int j = 0; j < k->nchain && j < NCHAIN; j++) if (a->k.chain[j] != k->chain[j]) return 0;
    return (!n && !k->nchain) || a->tag == tag;
}
static int lk_save(int slot)                     /* the playing patch's, and into a saved place (-1 none); written only if they've changed */
{
    LkStore *S = lk_read(); int moved = S->coff != (uint8_t)clk_off; S->coff = (uint8_t)clk_off;
    for (int i = 0; i < 2; i++) {
        const int at = i ? 1 + slot : 0; const uint32_t tag = lk_tag(i && slot >= 0 ? &set.saved[slot] : &set.cur);
        if (at < 0 || (i && slot < 0) || lk_same(&S->s[at], tag, &lk)) continue;
        S->s[at].tag = tag; S->s[at].k = lk; moved = 1;
    }
    return !moved || plat_store_save(OBJ_LOCKS, S, sizeof *S) == 0;
}

/* ------------------------------------------------------------------ history: the patches REC replaced */
#define NHIST 12
static Patch hist[NHIST];
static Locks hist_lk[NHIST] PLAT_POOL;           /* (their clips' locks) */
static int hist_n, hist_at; static uint8_t hist_f[NHIST], fam;   /* (fam: which full roll or saved patch the one playing comes from: part rolls keep it) */
static void hist_push(void)
{
    if (hist_at < hist_n) hist_n = hist_at;
    if (hist_n == NHIST) { for (int i = 1; i < NHIST; i++) hist[i - 1] = hist[i], hist_lk[i - 1] = hist_lk[i], hist_f[i - 1] = hist_f[i]; hist_n--; }
    hist_f[hist_n] = fam; hist_lk[hist_n] = lk; hist[hist_n++] = set.cur;
    hist_at = hist_n;
}

/* ------------------------------------------------------------------ sound */
#define OUT_GAIN 1.0f
#define LIM_CEIL 0.891f                  /* the output's ceiling: -1 dBFS */
static float lim_g = 1.0f;
static volatile int muted;
static float gain_now;
static volatile float out_lvl;
static volatile int save_hold;
static volatile int save_slow;            /* (a drone sounding while stopped: the autosave's dip slow, a breath, not a cut) */
static volatile uint32_t key_events;      /* (notes played, keys or MIDI in: the autosave waits till they've been still a while) */
static int two_cores;

static inline float soft(float x)
{
    float a = fm_fabsf(x);
    if (a < 0.944f) return x;
    float y = 0.944f + 0.056f * fm_tanhf((a - 0.944f) / 0.056f);
    return x < 0 ? -y : y;
}

/* the sound comes out later than it's made: a block for the effects (a block behind the voice, on the second core),
 * and another with fm1.toml's audio_ahead. A followed clock allows for both, so the garden lands on the leader's beat */
#if defined(FM1B_AUDIO_AHEAD) && FM1B_AUDIO_AHEAD
#define LATE_BLOCKS 2.0f
#else
#define LATE_BLOCKS 1.0f
#endif
#define LATE_BEATS(bpm) (LATE_BLOCKS * (float)BLKN / SR * (bpm) / 60.0f)
#if defined(FM1B_BLE) && FM1B_BLE
#define MIDI_TO (TO_USB | TO_BLE)
#else
#define MIDI_TO TO_USB
#endif
static void midi_send(uint32_t pkt) { plat_midi_send(pkt, MIDI_TO); }
static void cc_set(uint8_t *v, uint32_t x) { *v = (uint8_t)(x * 100u / 127u); }

/* MIDI in: the clock followed (locked to the leader's beat and bar, start and stop obeyed), Expectation Reality's
 * notes heard (LISTEN CH: its kick dips the garden, its snare rolls the next note), CCs: 20-23 the macros, 24-27 the
 * effects and the low-pass, 28-31 MOTION. Expectation Reality's own, made over */
static volatile float ext_bpm; static volatile uint32_t ext_at, ext_last;
static uint32_t clk_n; static uint8_t clk_go;   /* (the leader's clocks since its START, counted whether we play or not; its START or CONTINUE just come) */
/* where the leader is, in beats: its first clock after START is the beat itself, so the n-th is (n - 1) / 24 (v3.2: it was n / 24, and everything a
 * twenty-fourth of a beat early on whatever led, ~20 ms) and the time since */
static float clk_beat(void) { const uint32_t ms = plat_ms() - ext_last; return ((float)((clk_n ? clk_n - 1u : 0u) % (96u * 64u))) * (1.0f / 24.0f) + (float)(ms > 60u ? 60u : ms) * eng.bpm * (1.0f / 60000.0f); }
/* CLK OFFSET (v3.3, the owner's recording of it in AUM on an iPad, the FM-1's sound coming back over USB 86 ms after AUM's own drums): how far ahead of
 * the leader we play, in beats, over what we allow for ourselves */
static float off_beats(void) { return (float)-clk_off * eng.bpm * (1.0f / 60000.0f); }
static int shown_bpm(void) { return eng.ext_bpm > 20.0f ? (int)(eng.ext_bpm + 0.5f) : 40 + set.cur.tempo; }

static void midi_in(void)
{
    uint32_t pkt; int port;
    while (plat_midi_in(&pkt, &port)) {
        uint32_t st = (pkt >> 8) & 0xFFu, d1 = (pkt >> 16) & 0x7Fu, d2 = pkt >> 24 & 0x7Fu, ch = st & 15u, ty = st & 0xF0u;
        if (CLK_THRU && (st == 0xF8u || st == 0xFAu || st == 0xFBu || st == 0xFCu || st == 0xF2u)) {
            uint32_t to = MIDI_TO & ~plat_midi_in_from();
            if (to) plat_midi_send(pkt & ~0xF0u, to);
        }
        if (st == 0xF8u) {
            static uint32_t count, bt[9]; static int bn, odd;
            uint32_t now = plat_ms(), age = 0;
            if (port == PORT_BLE) {               /* (Bluetooth: when it was sent, not when the radio brought it) */
                age = (plat_ticks24() - plat_midi_in_t24()) / (PLAT_TICKS_PER_US * 1000u);
                if (age > 60u) age = 0;
                now -= age;
            }
            if ((int32_t)(now - ext_last) > 500) { count = 0; bn = 0; if (!clk_go) clk_n = 0; }   /* (clocks after a silence, no START: they begin on a beat) */
            clk_go = 0;
            ext_last = now;
            if (count++ % 24u == 0) {
                if (bn == 9) { for (int i = 0; i < 8; i++) bt[i] = bt[i + 1]; bn = 8; }
                bt[bn++] = now;
                if (CLK_IN && bn >= 2) {
                    uint32_t one = bt[bn - 1] - bt[bn - 2], all = bt[bn - 1] - bt[0];
                    float b1 = one ? 60000.0f / (float)one : 0.0f, b = 60000.0f * (float)(bn - 1) / (float)(all ? all : 1u);
                    if (ext_bpm > 0 && b1 > 0 && fm_fabsf(b1 - ext_bpm) > 0.04f * ext_bpm && bn > 2) {
                        if (++odd >= 2) { bt[0] = bt[bn - 2]; bt[1] = bt[bn - 1]; bn = 2; b = b1; odd = 0; }
                    } else odd = 0;
                    if (b >= 20.0f && b <= 300.0f) ext_bpm = b;
                }
            }
            if (++clk_n % 24u == 1u && CLK_IN && set.playing) {
                float err = (float)(clk_n / 24u) + (float)age * eng.bpm * (1.0f / 60000.0f) - eng.beat;
                err += LATE_BEATS(eng.bpm) + off_beats();
                err -= 4.0f * fm_floorf(err * 0.25f + 0.5f);
                eng.beat_adj = err;
            }
            if (CLK_IN) ext_at = now;
        } else if ((st == 0xFAu || st == 0xFBu) && CLK_IN) {
            eng.playing = set.playing = 1; clk_go = 1;
            if (st == 0xFAu) { eng.sync_tick = clk_off < 0 ? (uint32_t)(off_beats() * (float)TPB) : 0u; eng.sync_req = 1; clk_n = 0; }
            else clk_n = (uint32_t)(eng.beat + 0.5f) * 24u;
        }
        else if (st == 0xFCu && CLK_IN) { eng.playing = set.playing = 0; engine_all_off(&eng); stopped_at = plat_ms(); }   /* (the
                                                  * leader's STOP a stop too: the autosave waits for its tails, as for STOP's) */
        else if (ty == 0x90u || ty == 0x80u) {
            if (set.listen && ch == set.listen_ch) { engine_hear(&eng, (int)d1, ty == 0x90u ? (int)d2 : 0); key_events++; }
        } else if (ty == 0xB0u && set.cc_in) {
            uint8_t *g[12] = { &set.cur.mood, &set.cur.activity, &set.cur.evolve, &set.cur.drift, &set.cur.drive, &set.cur.lofi,
                               &set.cur.comp, &set.cur.lp, &set.cur.link, &set.cur.tangle, &set.cur.flow, &set.cur.chaos };
            if (d1 >= 20u && d1 < 32u) cc_set(g[d1 - 20u], d2);
        }
    }
    if (ext_bpm > 0 && plat_ms() - ext_at > 1000u) ext_bpm = 0;
    eng.ext_bpm = CLK_IN ? ext_bpm : 0.0f;
}

static float *mixL, *mixR;
static void mix_job(uint32_t mask) { (void)mask; PLAT_FAR(engine_block_mix)(&eng, mixL, mixR); }   /* (it runs from RAM: engine.h's FX_RAM) */
static volatile uint32_t c2_late;

static volatile int vol_ready, audio_in;
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    static float L[BLKN], R[BLKN];
    float mq = (float)master_q12 < 6.0f ? 0.0f : ((float)master_q12 - 6.0f) / (4096.0f - 6.0f);
    float g = muted || save_hold ? 0.0f : mq * OUT_GAIN;
    static uint32_t since_boot, since_ok;   /* (power-on: silent until the volume knob has really been read, then faded in) */
    if (since_ok < (uint32_t)(0.3f * SR)) {
        if (since_boot < (uint32_t)(0.8f * SR)) since_boot += n; else if (vol_ready) since_ok += n;
        g *= clamp01((float)since_ok / (0.3f * SR));
    } else audio_in = 1;
    if (set.usb_full & 1) { float u = (float)set.usb_lvl * 0.01f; g *= u * u; }
    int nsub = (int)(n / BLK);
    if (nsub > ENGINE_SUB) nsub = ENGINE_SUB;
    midi_in();
    eng.midi_on = set.midi_on; eng.midi_ch = set.out_ch; eng.midi_clock = CLK_OUT;
    {   static int was_out = -1; int out = CLK_OUT;
        if (was_out >= 0 && out != was_out && set.playing) { if (out) eng.sync_req = 1; plat_midi_send(0x0Fu | (out ? 0xFAu : 0xFCu) << 8, MIDI_TO); }
        was_out = out;
    }
    eng.cores = two_cores && plat_cpu2_on() ? 2 : 1;
    engine_block_begin(&eng, nsub);
    /* the voice on this core; the effects on the last block's voice on the second, at the same time */
    mixL = L; mixR = R;
    int sent = two_cores && plat_cpu2_on() && plat_cpu2_run(mix_job, 1u);
    engine_block_patch(&eng);
    if (sent && plat_cpu2_wait() != 0) { c2_late++; mix_job(1u); }
    if (!sent) mix_job(1u);
    engine_block_end(&eng);
    uint32_t frames = n < (uint32_t)(nsub * BLK) ? n : (uint32_t)(nsub * BLK);
    for (uint32_t i = 0; i < frames; i++) {
        gain_now += (g - gain_now) * (save_slow ? 0.00012f : 0.002f);   /* (~60 ms; a drone's dip ~1 s) */
        out_lvl += (fm_fabsf(L[i]) + fm_fabsf(R[i]) - out_lvl) * 0.0005f;
        /* the limiter: both sides together held under -1 dBFS (a soft one: a peak turned down at once, let back up
         * over ~80 ms), so neither the speaker, the line out nor a recorder is ever driven past full scale */
        float l = L[i] * gain_now, r = R[i] * gain_now, pk = fm_maxf(fm_fabsf(l), fm_fabsf(r));
        if (pk * lim_g > LIM_CEIL) lim_g = LIM_CEIL / pk; else lim_g += (1.0f - lim_g) * 0.00028f;
        lr[2 * i] = (int32_t)(soft(l * lim_g) * 8388000.0f);
        lr[2 * i + 1] = (int32_t)(soft(r * lim_g) * 8388000.0f);
    }
}

void app_panic(void) { muted = 1; gain_now = 0; }

void app_init(void)
{
    dsp_init();
    settings_load();
    set.cur.tempo = 100 - 40;                    /* (100 BPM at every power-on, as Expectation Reality's) */
    save_end = plat_ms() | 1u;
    lk_load(0, &set.cur, &lk);
    engine_init(&eng, &set.cur); eng.locks = &lk;
    eng.clock = plat_ticks24;
#ifndef PLAT_HOST
    eng.guard = 1;                               /* (the simulator's clock is the computer's: nothing to guard) */
#endif
    eng.midi = midi_send;
    eng.playing = set.playing;
    two_cores = plat_cpu2_set(1) == 0;
}

/* ------------------------------------------------------------------ text */
static void text_cat(char *d, const char *s) { while (*d) d++; while (*s) *d++ = *s++; *d = 0; }
static int strlen_(const char *s) { int n = 0; while (s[n]) n++; return n; }
static void int_text(int32_t v, char *b)
{
    char t[12]; int n = 0; uint32_t u = (uint32_t)(v < 0 ? -v : v);
    do t[n++] = (char)('0' + u % 10u); while ((u /= 10u) && n < 11);
    if (v < 0) *b++ = '-';
    while (n) *b++ = t[--n];
    *b = 0;
}
static const char *const NOTE_NAME[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };

/* ------------------------------------------------------------------ the pages */
enum { PG_HOME, PG_OSC, PG_TUNE, PG_SEQ1, PG_PLAY1, PG_SEQ2, PG_PLAY2, PG_LANES, PG_ACCENT, PG_ENV, PG_FILTER, PG_FENV, PG_FX, PG_FX2, PG_FX3, PG_MATRIX,
       PG_LFOS, PG_MOTION, PG_MACROS, PG_PERS, PG_VISUALS, PG_SCALE, PG_CHORDS, PG_MIDI, PG_CHAN, PG_USB, PG_BT,
       PG_RV, PG_FRZ, PG_EC, PG_ECS, PG_CLIPS, PG_WEB, PG_WEB2, NPAGES };   /* (v2.2: the REVERB's and the ECHO's, FX's first two; v2.7: PG_ECS each
                                                  * oscillator's own sends, EDIT's last; v3.1: PG_FRZ, FREEZE's, FX's last, in the number of v2.7's REVERB + ECHO) */
static const char *const PAGE_NAME[NPAGES] = { "HOME", "OSCILLATOR", "TUNING", "SEQUENCER 1", "SEQ 1 PLAYS", "SEQUENCER 2",
    "SEQ 2 PLAYS", "LANES", "ACCENTS", "ENVELOPE", "FILTER", "FILTER ENV", "EFFECTS", "EFFECTS 2", "EFFECTS 3", "MATRIX", "LFOS", "MOTION", "MACROS", "PERSONALITY", "VISUALS",
    "SCALE", "CHORDS, REC", "MIDI", "CHANNELS", "USB AUDIO", "BLUETOOTH", "REVERB", "FREEZE", "ECHO", "SENDS", "CLIPS", "THE WEB", "WEB 2" };   /* (v2.9: THE WEB in the sequencers' place, where a patch has one) */
static const uint8_t PAGE_BTN[NPAGES] = { B_HOME, B_EDIT, B_EDIT, B_SEQ, B_SEQ, B_SEQ, B_SEQ, B_SEQ, B_SEQ, B_ENV, B_ENV, B_ENV, B_FX, B_FX, B_FX, B_LFO,
    B_LFO, B_LFO, B_GLO, B_GLO, B_GLO, B_GLO, B_GLO, B_ARP, B_ARP, B_ARP, B_ARP, B_FX, B_FX, B_FX, B_EDIT, B_SEQ, B_SEQ, B_SEQ };
/* the order a button's pages come in (v2.4, the owner's: FX's begin with the REVERB's and the ECHO's, how much first; v2.5: SEQ's with CLIPS):
 * the pages' own numbers stay as they were */
static const uint8_t PAGE_ORD[NPAGES] = { PG_HOME, PG_RV, PG_EC, PG_CLIPS, PG_WEB, PG_WEB2, PG_OSC, PG_OSC + 1, PG_ECS, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, PG_FRZ, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26 };
_Static_assert(PG_OSC == 1 && PG_FX == 12 && PG_BT == 26, "PAGE_ORD goes by the pages' numbers");
/* (v2.9: a patch with a web shows its pages in the sequencers' place; the tests look at them all) */
static int pages_all;
static int page_on(int pg)
{
    const int web = (CUR.ext[0] & EXT_WEB) != 0;
    return pages_all || (pg == PG_WEB || pg == PG_WEB2 ? web : pg == PG_ACCENT || (pg >= PG_SEQ1 && pg <= PG_PLAY2) ? !web : 1);
}
/* button b's pages: how many, and pg's place among them */
static int page_dots(int pg, int *at)
{
    int n = 0; *at = 0;
    for (int i = 1; i < NPAGES; i++) if (PAGE_BTN[PAGE_ORD[i]] == PAGE_BTN[pg] && page_on(PAGE_ORD[i])) { if (PAGE_ORD[i] == pg) *at = n; n++; }
    return n;
}
enum { K_NONE, K_PCT, K_TYPE, K_RATIO, K_OCT, K_PAN, K_GEN, K_LEN, K_RATE, K_VOICING, K_RANGE, K_LDST, K_OSCS, K_VCA,
       K_LOWCUT, K_SLOT, K_FROM, K_TO, K_AMT, K_LFO, K_LSHAPE, K_LRATE, K_PERS, K_ALGO, K_PROG, K_PBARS, K_ARR, K_CR, K_STYLE, K_KEY, K_SCALE, K_TEMPO, K_ONOFF,
       K_CLOCK, K_LCH, K_CH, K_ROUTE, K_REC, K_ULVL, K_HP, K_DTYPE, K_LTYPE, K_CTYPE, K_PANNING, K_VMODE, K_SHIFT, K_LTRIG, K_SPC, K_ZOOM, K_CLIP, K_SEND, K_WEB, K_FRZ, K_KICK, K_COFF, K_KREC,
       K_BT, K_BTDEV, K_BTLINK };   /* (Bluetooth's last: from K_BT on, knob_turn treats a knob as Bluetooth's) */
/* where: 0 the patch, 1 the chosen oscillator, 2 the settings, 3 sequencer 1, 4 sequencer 2, 5 the matrix's slot,
 * 6 the chosen LFO */
typedef struct { const char *name; uint8_t kind, where; uint16_t off; } Knob;
#define PO(f) (uint16_t)__builtin_offsetof(Patch, f)
#define SO_(f) (uint16_t)__builtin_offsetof(SrcP, f)
#define QO(f) (uint16_t)__builtin_offsetof(SeqP, f)
#define LO(f) (uint16_t)__builtin_offsetof(LfoP, f)
#define SO(f) (uint16_t)__builtin_offsetof(settings_t, f)
static const Knob PAGES[NPAGES][4] = {
    { { "A", K_PCT, 1, SO_(level) }, { "B", K_PCT, 1, SO_(level) }, { "C", K_PCT, 1, SO_(level) }, { "D", K_PCT, 1, SO_(level) } },
    { { "TYPE", K_TYPE, 1, SO_(type) }, { "SHAPE", K_PCT, 1, SO_(shape) }, { "RATIO", K_RATIO, 1, SO_(ratio) }, { "ENTROPY", K_PCT, 1, SO_(ent) } },
    { { "OCTAVE", K_OCT, 1, SO_(octave) }, { "GLIDE", K_PCT, 1, SO_(glide) }, { "PAN", K_PAN, 1, SO_(pan) }, { "LEVEL", K_PCT, 1, SO_(level) } },
    { { "TYPE", K_GEN, 3, QO(gen) }, { "LENGTH", K_LEN, 3, QO(len) }, { "RATE", K_RATE, 3, QO(rate) }, { "DENSITY", K_PCT, 3, QO(density) } },
    { { "PLAYS", K_OSCS, 3, QO(to) }, { "VOICING", K_VOICING, 3, QO(voicing) }, { "RANGE", K_RANGE, 3, QO(range) }, { "ROOT", K_RANGE, 3, QO(root) } },
    { { "TYPE", K_GEN, 4, QO(gen) }, { "LENGTH", K_LEN, 4, QO(len) }, { "RATE", K_RATE, 4, QO(rate) }, { "DENSITY", K_PCT, 4, QO(density) } },
    { { "PLAYS", K_OSCS, 4, QO(to) }, { "VOICING", K_VOICING, 4, QO(voicing) }, { "RANGE", K_RANGE, 4, QO(range) }, { "ROOT", K_RANGE, 4, QO(root) } },
    { { "LANE 1 TO", K_LDST, 3, QO(lane_to) }, { "LANE 1", K_PCT, 3, QO(lane_amt) }, { "LANE 2 TO", K_LDST, 4, QO(lane_to) }, { "LANE 2", K_PCT, 4, QO(lane_amt) } },
    { { "ACCENT 1", K_PCT, 3, QO(accent) }, { "SLIDE 1", K_PCT, 3, QO(slide) }, { "ACCENT 2", K_PCT, 4, QO(accent) }, { "SLIDE 2", K_PCT, 4, QO(slide) } },
    { { "VCA", K_VCA, 0, PO(vca) }, { "ATTACK", K_PCT, 0, PO(attack) }, { "DECAY", K_PCT, 0, PO(decay) }, { "VOICES", K_VMODE, 0, PO(vmode) } },
    { { "LOW PASS", K_PCT, 0, PO(lp) }, { "RESO", K_PCT, 0, PO(reso) }, { "HIGH PASS", K_HP, 0, PO(hp) }, { "LOW CUT", K_LOWCUT, 0, PO(lowcut) } },
    { { "ATTACK", K_PCT, 0, PO(fattack) }, { "DECAY", K_PCT, 0, PO(fdecay) }, { "SQUELCH", K_PCT, 0, PO(squelch) }, { "KEY", K_PCT, 0, PO(keytrk) } },
    { { "CHORUS", K_PCT, 0, PO(drive) }, { "LO-FI", K_PCT, 0, PO(lofi) }, { "COMP", K_PCT, 0, PO(comp) }, { "WIDTH", K_PCT, 0, PO(width) } },
    { { "CHORUS", K_DTYPE, 0, PO(drvtype) }, { "LO-FI", K_LTYPE, 0, PO(lofitype) }, { "COMP", K_CTYPE, 0, PO(cmptype) }, { "PANNING", K_PANNING, 0, PO(panning) } },
    { { "SHIFT", K_SHIFT, 0, PO(shift) }, { "SHIFT MIX", K_PCT, 0, PO(shmix) }, { "", K_NONE, 0, 0 }, { "", K_NONE, 0, 0 } },
    { { "SLOT", K_SLOT, 5, 0 }, { "FROM", K_FROM, 5, 0 }, { "TO", K_TO, 5, 0 }, { "AMOUNT", K_AMT, 5, 0 } },
    { { "LFO", K_LFO, 6, 0 }, { "SHAPE", K_LSHAPE, 6, LO(shape) }, { "RATE", K_LRATE, 6, LO(rate) }, { "RESTART", K_LTRIG, 7, 0 } },
    { { "LINK", K_PCT, 0, PO(link) }, { "TANGLE", K_PCT, 0, PO(tangle) }, { "FLOW", K_PCT, 0, PO(flow) }, { "CHAOS", K_PCT, 0, PO(chaos) } },
    { { "MOOD", K_PCT, 0, PO(mood) }, { "ACTIVITY", K_PCT, 0, PO(activity) }, { "EVOLVE", K_PCT, 0, PO(evolve) }, { "DRIFT", K_PCT, 0, PO(drift) } },
    { { "PERSONA", K_PERS, 0, PO(pers) }, { "DYNAMICS", K_PCT, 0, PO(dyn) }, { "BREAKS", K_PCT, 0, PO(brk) }, { "ALGO", K_ALGO, 0, PO(algo) } },   /* (v1.8: shorter
                                                  * names, the long ones ran into their neighbours) */
    { { "STYLE", K_STYLE, 2, SO(style) }, { "SPEED", K_PCT, 2, SO(speed) }, { "BRIGHT", K_PCT, 2, SO(bright) }, { "ZOOM", K_ZOOM, 2, SO(zoom) } },
    { { "KEY", K_KEY, 0, PO(key) }, { "SCALE", K_SCALE, 0, PO(scale) }, { "SWING", K_PCT, 0, PO(swing) }, { "TEMPO", K_TEMPO, 0, PO(tempo) } },
    { { "CHORD PROG", K_PROG, 0, PO(prog) }, { "EACH CHORD", K_PBARS, 0, PO(prog_bars) }, { "", K_NONE, 0, 0 }, { "KEYS IN REC", K_KREC, 5, 0 } },   /* (v3.4, the owner's: "a toggle for it to either be in the rec or not") */
    { { "CLOCK", K_CLOCK, 2, SO(sync) }, { "NOTES OUT", K_ONOFF, 2, SO(midi_on) }, { "LISTEN", K_ONOFF, 2, SO(listen) }, { "CC IN", K_ONOFF, 2, SO(cc_in) } },
    { { "LISTEN CH", K_LCH, 2, SO(listen_ch) }, { "OUT CH", K_CH, 2, SO(out_ch) }, { "CLK OFFSET", K_COFF, 5, 0 }, { "", K_NONE, 2, 0 } },
    { { "OUTPUT", K_ROUTE, 2, SO(usb_full) }, { "", K_NONE, 2, 0 }, { "CONTROL", K_REC, 2, SO(usb_full) }, { "GAIN", K_ULVL, 2, SO(usb_lvl) } },
    { { "BT MIDI", K_BT, 2, SO(bt_on) }, { "DEVICE", K_BTDEV, 2, 0 }, { "", K_NONE, 2, 0 }, { "CONNECT", K_BTLINK, 2, 0 } },
    /* (K_SPC: off the setting, SPC_*, kept in the patch's spare bits; K_SEND: how much of all four, off 0 the REVERB, 1 the ECHO) */
    { { "AMOUNT", K_SEND, 5, 0 }, { "TYPE", K_SPC, 5, SPC_RTYPE }, { "DECAY", K_SPC, 5, SPC_RDEC }, { "TONE", K_SPC, 5, SPC_RTONE } },
    { { "MODE", K_FRZ, 5, FRZ_MODE }, { "PUMP", K_FRZ, 5, FRZ_PUMP }, { "LEVEL", K_FRZ, 5, FRZ_LEVEL }, { "LIFE", K_FRZ, 5, FRZ_LIFE } },   /* (28) */
    { { "AMOUNT", K_SEND, 5, 1 }, { "TYPE", K_SPC, 5, SPC_ETYPE }, { "TIME", K_SPC, 5, SPC_ETIME }, { "FEEDBACK", K_SPC, 5, SPC_EREP } },
    { { "REVERB", K_PCT, 1, SO_(rsend) }, { "VELOCITY", K_SPC, 5, SPC_RVEL }, { "ECHO", K_PCT, 1, SO_(esend) }, { "VELOCITY", K_SPC, 5, SPC_EVEL } },
    { { "CLIP", K_CLIP, 5, 0 }, { "ARRANGE", K_ARR, 0, PO(arr) }, { "TAKE TURNS", K_CR, 0, PO(cr) }, { "4X4", K_KICK, 5, 0 } },   /* (v2.5, the owner's: from CHORDS) */
    { { "PATCHED", K_WEB, 3, QO(gen) }, { "CLOCK", K_RATE, 3, QO(rate) }, { "CHANCE", K_PCT, 3, QO(density) }, { "RANGE", K_RANGE, 3, QO(range) } },   /* (v2.9) */
    { { "SWEEP", K_PCT, 3, QO(accent) }, { "LENGTHS", K_PCT, 3, QO(slide) }, { "BURSTS", K_PCT, 4, QO(accent) }, { "FORGET", K_PCT, 4, QO(slide) } },
};
static const uint8_t SPC_HI[NUM_SPC] = { NUM_REVERBS - 1, 15, 15, 7, NUM_ECHOS - 1, 15, 15, 7 };
static int spc_vel(int w) { return w == SPC_RVEL || w == SPC_EVEL; }
static int page_has_osc(int pg) { return pg == PG_OSC || pg == PG_TUNE || pg == PG_ECS; }
/* how much goes to the REVERB (k 0) or the ECHO (1): the most any oscillator sends. Turning it moves all four together, the balance
 * between them kept (REC's, or set by hand on EDIT's SENDS; from all dry, space_balance's: the bass left out). The balance is
 * noted as the knob's first turned, so down to nothing and back up again is the same */
static uint8_t *send_of(Patch *p, int k, int s) { return k ? &p->s[s].esend : &p->s[s].rsend; }
static int send_amount(const Patch *p, int k) { int m = 0; for (int s = 0; s < NSRC; s++) { int v = k ? p->s[s].esend : p->s[s].rsend; if (v > m) m = v; } return m; }
static void send_put(Patch *p, int k, const uint8_t *bal, int to)
{
    int top = 1; for (int s = 0; s < NSRC; s++) if (bal[s] > top) top = bal[s];
    for (int s = 0; s < NSRC; s++) *send_of(p, k, s) = (uint8_t)((bal[s] * to + top / 2) / top);
}
static void send_turn(int k, int d)
{
    static struct { uint32_t seed; uint8_t bal[NSRC], was[NSRC], on; } M[2];
    Patch *p = &CUR; int same = M[k].on && M[k].seed == p->seed;
    for (int s = 0; s < NSRC; s++) same &= *send_of(p, k, s) == M[k].was[s];
    if (!same) {
        M[k].on = 1; M[k].seed = p->seed;
        if (send_amount(p, k)) for (int s = 0; s < NSRC; s++) M[k].bal[s] = *send_of(p, k, s);
        else space_balance(p, k, M[k].bal);
    }
    const int to = clamp(send_amount(p, k) + d * 2, 0, 100);
    send_put(p, k, M[k].bal, to);
    for (int s = 0; s < NSRC; s++) M[k].was[s] = *send_of(p, k, s);
    if (PENDING) {                           /* (a patch waiting for its bar: its own balance, as much) */
        uint8_t b[NSRC]; if (send_amount(&eng.pend, k)) for (int s = 0; s < NSRC; s++) b[s] = *send_of(&eng.pend, k, s); else space_balance(&eng.pend, k, b);
        send_put(&eng.pend, k, b, to);
    }
}

#define C_TXT RGB(232, 232, 232)
#define C_SUB RGB(150, 150, 160)
#define C_RULE RGB(40, 40, 48)
#define C_WELL RGB(30, 30, 36)
#define C_RED RGB(255, 90, 78)
#define C_LOCK RGB(255, 176, 0)          /* (a clip's locks: amber) */
/* each oscillator its colour: Expectation Reality's palettes (After Images' nine, ACID, ULTRAVIOLET, the neon five), A
 * B C D in its KICK SNARE PERC HATS order, REC dealing them from a shuffled deck */
static const uint16_t LPAL[NPAL][NSRC] = {
    { RGB(255, 72, 64), RGB(70, 140, 255), RGB(70, 230, 110), RGB(240, 240, 240) },
    { RGB(225, 45, 75), RGB(150, 85, 255), RGB(255, 150, 50), RGB(255, 235, 165) },
    { RGB(45, 95, 235), RGB(255, 110, 90), RGB(60, 230, 210), RGB(255, 225, 240) },
    { RGB(150, 70, 255), RGB(255, 60, 170), RGB(60, 215, 255), RGB(205, 255, 90) },
    { RGB(225, 45, 30), RGB(40, 190, 180), RGB(255, 180, 45), RGB(255, 240, 205) },
    { RGB(95, 180, 50), RGB(185, 70, 175), RGB(245, 205, 60), RGB(215, 255, 235) },
    { RGB(90, 135, 215), RGB(215, 100, 55), RGB(150, 205, 115), RGB(245, 245, 245) },
    { RGB(30, 175, 95), RGB(235, 60, 125), RGB(95, 180, 255), RGB(250, 250, 165) },
    { RGB(215, 120, 20), RGB(100, 85, 230), RGB(205, 230, 60), RGB(255, 222, 205) },
    { RGB(215, 255, 0), RGB(255, 0, 168), RGB(0, 229, 255), RGB(255, 255, 255) },      /* acid */
    { RGB(138, 43, 255), RGB(255, 0, 247), RGB(0, 240, 255), RGB(244, 232, 255) },     /* ultraviolet */
    { RGB(255, 32, 64), RGB(0, 255, 159), RGB(61, 92, 255), RGB(255, 242, 0) },
    { RGB(57, 255, 20), RGB(255, 0, 230), RGB(0, 200, 255), RGB(255, 230, 0) },
    { RGB(255, 46, 151), RGB(0, 245, 212), RGB(255, 159, 28), RGB(181, 255, 58) },
    { RGB(255, 94, 0), RGB(0, 225, 255), RGB(200, 0, 255), RGB(228, 255, 26) },
    { RGB(255, 0, 85), RGB(0, 255, 102), RGB(123, 97, 255), RGB(255, 222, 0) },
};
static uint16_t OSC_C[NSRC] = { RGB(215, 255, 0), RGB(255, 0, 168), RGB(0, 229, 255), RGB(255, 255, 255) };
static void palette_apply(void) { for (int s = 0; s < NSRC; s++) OSC_C[s] = LPAL[set.palette % NPAL][s]; }

static struct {
    uint32_t btn, keys;
    int page, sel, slot, lfo;            /* the chosen oscillator, matrix slot (0-5 cables, 6-11 the LFOs, 12-13 the lanes), LFO */
    int last_knob; uint32_t knob_at;
    char pop_t[28], pop_s[28], pop_3[64]; uint16_t pop_c; uint32_t pop_until;
    uint32_t list_until;
    uint32_t rec_t; int rec_used, sel_used, home_used;
    int oct_used[2], oct_held[2];          /* (OCT- / OCT+: held as a black key is pressed, a latch: the octave not moved) */
    uint8_t home_from, home_back;          /* (the page HOME was pressed on; back to it as it's let go) */
    uint8_t oct_tap;                       /* (OCT- 1, OCT+ 2 pressed just now: with a black key held already, it latches it) */
    int8_t lat1; uint32_t lat_until;       /* the latched performance effect (its key + 1; 0 none), till the tick (0 for good) */
    uint32_t panel_until; int panel_kind;
    int zooming; uint32_t zoom_until;       /* (HOME held + SELECT: zooming; its size shown till then) */
    uint32_t last_view, last_head;
    float t;
    uint32_t uiq_tail;
    uint32_t splash_t0; int splash_on, touched;
    int oct;                             /* the keys' octave (OCT- / OCT+): -2 .. 2 */
    int8_t key_deg[32];                  /* each key's degree as it went down (its note-off lets that one go) */
    uint32_t mute_keys, note_keys;      /* (white keys down as mutes, SEL's; as notes, HOME's)*/
    uint8_t pend_kind, pend_slot; uint32_t swaps_seen;
} ui;

static void settings_apply(void);
static int slot_key(void);                /* (the MATRIX's slot goes to a black key) */
static const Knob *knob_of(int pg, int k)
{
    static const Knob OFTEN = { "HOW OFTEN", K_AMT, 5, 0 };   /* (v3.4: its AMOUNT is how much of the time it's pressed) */
    const Knob *kn = &PAGES[pg][k]; return kn->kind == K_AMT && slot_key() ? &OFTEN : kn;
}
static uint8_t *knob_ptr(int pg, int k)
{
    const Knob *kn = knob_of(pg, k);
    switch (kn->where) {
    case 1: return (uint8_t *)&CUR.s[pg == PG_HOME ? k : ui.sel] + kn->off;
    case 2: return (uint8_t *)&set + kn->off;
    case 3: return (uint8_t *)&CUR.q[0] + kn->off;
    case 4: return (uint8_t *)&CUR.q[1] + kn->off;
    case 6: return (uint8_t *)&CUR.l[ui.lfo] + kn->off;
    case 7: return &CUR.ltrig[ui.lfo];
    case 5: return 0;
    case 8: return (uint8_t *)&CUR.s[k] + kn->off;
    default: return (uint8_t *)&CUR + kn->off;
    }
}

enum { BT_OFF, BT_FINDME, BT_HOST };
#define BT_ON (BT_MODE != BT_OFF)
int app_ble_load(struct plat_ble_rec *r) { (void)r; return 0; }
int app_ble_save(const struct plat_ble_rec *r) { (void)r; return 1; }
int app_bt_at_boot(void) { return FM1B_BLE && BT_ON; }

static const char *bt_hint(void)                 /* the line under the page's name (After Images' and Expectation Reality's) */
{
    static char s[40];
    static const char hex[] = "0123456789ABCDEF";
    const uint8_t *u = plat_chip_uid();
    uint32_t h = 0, i = 1;
    while (u && i < 16u && u[i] == u[0]) i++;
    s[0] = 0;
    if (!FM1B_BLE) { text_cat(s, "NO BLUETOOTH IN THIS BUILD"); return s; }
    if (!BT_ON) { text_cat(s, "OFF: THE RADIO QUIET"); return s; }
    int st = plat_ble_state();
    if (st != BLE_READY) { text_cat(s, st == BLE_FAILED ? "BLUETOOTH FAILED TO START" : "STARTING"); return s; }
    if (BT_MODE == BT_HOST) {
        btdev_title(s);
        for (char *c = s; *c; c++) if (*c >= 'a' && *c <= 'z') *c = (char)(*c - 32);
        return s;
    }
    text_cat(s, "FM-1 ");
    if (u && i < 16u) {
        char nm[5];
        h = 2166136261u;
        for (i = 0; i < 16u; i++) h = (h ^ u[i]) * 16777619u;
        h ^= h >> 16;
        for (i = 0; i < 4u; i++) nm[i] = hex[h >> (12u - 4u * i) & 15u];
        nm[4] = 0; text_cat(s, nm);
    }
    text_cat(s, plat_ble_connected() ? ": CONNECTED" : plat_ble_linked() ? ": LINKED" : ": WAITING");
    return s;
}

static void bt_dev_text(char *s)
{
    char nm[21];
    if (BT_MODE != BT_HOST) { text_cat(s, "-"); return; }
    if (btdev_busy()) { text_cat(s, btdev_name()); return; }
    if (btdev_found(btdev_pick(), nm, 0)) { text_cat(s, nm); return; }
    text_cat(s, plat_ble_state() == BLE_READY ? "SEARCHING" : "-");
}

/* the matrix's slots: the six cables, then the six LFOs */
/* the matrix's slots: six cables, six LFOs, and the two sequencers' lanes (each sequencer as a source: a value a step) */
#define NSLOT (NCAB + NLFO + NSEQ)
static int slot_is_lane(void) { return ui.slot >= NCAB + NLFO; }
static SeqP *slot_lane(void) { return &CUR.q[(ui.slot - NCAB - NLFO) % NSEQ]; }
static int slot_is_lfo(void) { return ui.slot >= NCAB && !slot_is_lane(); }
static Cable *slot_cab(void) { return pcab(&CUR, ui.slot % NCAB); }
/* (an oscillator's cable's TO in the knob's order: its inputs and the cutoffs, then EXCITE A-D, FOLLOW A-D and ENTROPY
 * A-D; a sequencer's as an LFO's: the 55, then ENTROPY A-D) */
#define CPOS_FX (NDST + NCDST - DST_EXC)  /* (then, v2.2, the output's effects) */
static int cab_pos(const Cable *c) { return c->from < NSRC ? (fxto_of(c->to) >= 0 ? CPOS_FX + fxto_of(c->to) : c->to >= DST_EXC ? NDST + (c->to - DST_EXC) : c->to) : ldst_pos(c->to); }
static int cab_unpos(const Cable *c, int v) { return c->from < NSRC ? (v < NDST ? v : v >= CPOS_FX ? FXTO[v - CPOS_FX] : DST_EXC + (v - NDST)) : ldst_of(v); }
static int cab_dom(const Cable *c) { return c->from < NSRC ? CPOS_FX + NFXTO : NLPOS; }
static int no_pitch(int dst) { return !(dst < DST_LP && dst % NKINDS <= K_PM); }   /* (an LFO's, a lane's: the pitch not one) */
static int ldst_step(int to, int d)              /* (an LFO's or a lane's TO turned: the pitch stepped over) */
{
    int v = ldst_pos(to);
    for (int g = 0, n = d < 0 ? -d : d; g < n; g++) do v = (v + (d > 0 ? 1 : -1) + NLPOS) % NLPOS; while (!no_pitch(ldst_of(v)));
    return ldst_of(v);
}
static LfoP *slot_lfo(void) { return &CUR.l[(ui.slot - NCAB) % NLFO]; }
static int slot_key(void) { const Cable *c = pcab(&CUR, ui.slot % NCAB); return slot_is_lane() ? slot_lane()->lane_to >= DST_KEY : slot_is_lfo() ? slot_lfo()->to >= DST_KEY : c->on && c->to >= DST_KEY; }
static const uint8_t OSCS[6][2] = { { 0, 1 }, { 0, 2 }, { 0, 3 }, { 1, 2 }, { 1, 3 }, { 2, 3 } };
static const uint8_t RANGE_H[3] = { 1, 2, 4 };   /* RANGE's three spreads, in half-octaves */
static int range_pos(int v, int sn)              /* (the nearest spread, for a patch from before) */
{
    int n = seq_range(v, sn), best = 0, bd = 99;
    for (int i = 0; i < 3; i++) { int d = n - seq_range(RANGE_OCT | RANGE_H[i], sn); if (d < 0) d = -d; if (d < bd) { bd = d; best = i; } }
    return best;
}
static int ord_pos(const uint8_t *ord, int n, int v) { for (int i = 0; i < n; i++) if (ord[i] == v) return i; return 0; }   /* (a
                                                  * knob's place for a value kept in another order) */
static int oscs_pos(const uint8_t *to)
{
    int a = to[0] < to[1] ? to[0] : to[1], b = to[0] < to[1] ? to[1] : to[0];
    for (int i = 0; i < 6; i++) if (OSCS[i][0] == a && OSCS[i][1] == b) return i;
    return 0;
}

/* STYLE: MATRIX, PATCH, VENN, SIERPINSKI (the last two in their own byte: see settings_t.vis) */
static int clip_shown(void) { return (eng.clip_next >= 0 ? eng.clip_next : eng.clip) & 15; }   /* (the one picked, else the one playing) */
static int zoomable(void) { return !set.style && (VIS == 1 || VIS == 2); }
/* the zoom's size in octaves: x1 to x16 on SIERPINSKI, to x4 on VENN */
static float zoom_oct(void) { return !zoomable() ? 0.0f : (float)set.zoom * (VIS == 2 ? 0.125f : 0.0625f); }
static void zoom_text(char *s)               /* "x2.8"; "-" on a style that has none */
{
    if (!zoomable()) { text_cat(s, "-"); return; }
    int t = (int)(fm_exp2f(zoom_oct()) * 10.0f + 0.5f); char n[8];
    text_cat(s, "x"); int_text(t / 10, n); text_cat(s, n);
    if (t < 100) { text_cat(s, "."); int_text(t % 10, n); text_cat(s, n); }
}
static int style_val(void) { return VIS == 1 || VIS == 2 ? 1 + VIS : set.style ? 1 : 0; }

static void knob_text(int pg, int k, char *s)
{
    const Knob *kn = knob_of(pg, k); uint8_t *pp = knob_ptr(pg, k); uint8_t v = pp ? *pp : 0;
    s[0] = 0;
    switch (kn->kind) {
    case K_NONE: break;
    case K_ZOOM: zoom_text(s); break;
    case K_REC: text_cat(s, v & 1 ? "FIXED" : "MASTER"); break;
    case K_ROUTE: text_cat(s, v >> 1 & 1 ? "CLEAN" : "MIX"); break;
    case K_STYLE: { static const char *const SN[4] = { "MATRIX", "PATCH", "VENN", "SIERPINSKI" }; text_cat(s, SN[style_val() & 3]); break; }
    case K_TYPE: text_cat(s, TYPE_NAME[v % NUM_TYPES]); break;
    case K_RATIO: text_cat(s, RATIO_NAME[v % NUM_RATIOS]); break;
    case K_OCT: { int o = (int8_t)v; if (o > 0) text_cat(s, "+"); int_text(o, s + strlen_(s)); break; }
    case K_PAN: if (v >= 49 && v <= 51) text_cat(s, "C"); else { text_cat(s, v < 50 ? "L" : "R"); int_text(v < 50 ? 50 - v : v - 50, s + 1); } break;
    case K_GEN: text_cat(s, GEN_NAME[v % NUM_GENS]); break;
    case K_WEB: text_cat(s, WEB_NAME[v % NUM_WEBS]); break;
    case K_LEN: int_text(v, s); break;
    case K_RANGE: {                              /* (in words, the owner's: RANGE an octave spread, ROOT the note the tune
                                                  * is built up from, by its name) */
        const Scale *sc = &SCALES[CUR.scale % NUM_SCALES]; int sn = sc->n ? sc->n : 7;
        if (kn->off == QO(root)) {
            if (v >= 2 * sn) text_cat(s, "TOP ");          /* (two octaves up: patches from before) */
            else if (v >= sn) text_cat(s, "HIGH ");        /* (an octave up) */
            text_cat(s, NOTE_NAME[(CUR.key + sc->st[v % sn]) % 12]);
        } else {
            static const char *const RN[3] = { "1/2 OCT", "1 OCT", "2 OCT" };
            int ps = range_pos(v, sn);
            if (!(v & RANGE_OCT) && seq_range(RANGE_OCT | RANGE_H[ps], sn) != v) text_cat(s, "~");   /* (a patch from before: about) */
            text_cat(s, RN[ps]);
        }
        break;
    }
    case K_RATE: text_cat(s, RATE_NAME[v % NUM_RATES]); break;
    case K_VOICING: text_cat(s, VOICING_NAME[v % NUM_VOICINGS]); break;
    case K_LDST: dst_text(ldst_ok(v) ? v : DST_LP, s); break;
    case K_OSCS: { int i = oscs_pos(pp); text_cat(s, SRC_NAME[OSCS[i][0]]); text_cat(s, " + "); text_cat(s, SRC_NAME[OSCS[i][1]]); break; }
    case K_VCA: text_cat(s, VCA_NAME[v % NUM_VCA]); break;
    case K_LOWCUT: text_cat(s, LOWCUT_NAME[v % NUM_LOWCUTS]); break;
    case K_HP: if (!v) text_cat(s, "OPEN"); else int_text(v, s); break;
    case K_SLOT: if (slot_is_lane()) { text_cat(s, "LANE "); int_text(ui.slot - NCAB - NLFO + 1, s + 5); } else if (slot_is_lfo()) { text_cat(s, "LFO "); int_text(ui.slot - NCAB + 1, s + 4); } else { text_cat(s, "CABLE "); int_text(ui.slot + 1, s + 6); } break;
    case K_FROM:
        if (slot_is_lane()) { text_cat(s, "SEQ "); int_text(ui.slot - NCAB - NLFO + 1, s + 4); }
        else if (slot_is_lfo()) { text_cat(s, LSHAPE_NAME[slot_lfo()->shape % NUM_LSHAPES]); }
        else if (!slot_cab()->on) text_cat(s, "OFF");
        else text_cat(s, FROM_NAME[slot_cab()->from % NFROM]);
        break;
    case K_TO: if (slot_is_lane()) dst_text(slot_lane()->lane_to, s); else if (slot_is_lfo()) dst_text(slot_lfo()->to, s); else if (slot_cab()->on) dst_text(slot_cab()->to, s); else text_cat(s, "-"); break;
    case K_AMT: int_text(slot_is_lane() ? slot_lane()->lane_amt : slot_is_lfo() ? slot_lfo()->depth : slot_cab()->amt, s); break;
    case K_LFO: int_text(ui.lfo + 1, s); break;
    case K_LSHAPE: text_cat(s, LSHAPE_NAME[v % NUM_LSHAPES]); break;
    case K_LTRIG: text_cat(s, LTRIG_NAME[v % NUM_LTRIG]); break;
    case K_SHIFT: {                              /* (the Hz: fine near the middle) */
        float d = ((float)v - 50.0f) * 0.02f; int hz = (int)(300.0f * d * fm_fabsf(d) + (d >= 0 ? 0.5f : -0.5f));
        if (!hz) text_cat(s, "0 HZ"); else { if (hz > 0) text_cat(s, "+"); char n[8]; int_text(hz, n); text_cat(s, n); text_cat(s, " HZ"); }
        break;
    }
    case K_LRATE: text_cat(s, (CUR.l[ui.lfo].shape == LS_SEQ1 || CUR.l[ui.lfo].shape == LS_SEQ2) ? "ITS NOTES" : LRATE_NAME[v % NUM_LRATES]); break;
    case K_PERS: text_cat(s, PERS_NAME[v % NUM_PERS]); break;
    case K_ALGO: text_cat(s, ALGO_NAME[v % NUM_ALGOS]); break;
    case K_PROG: text_cat(s, PROG_NAME[v % NUM_PROGS]); break;
    case K_ARR: text_cat(s, engine_chained(&eng) ? "CHAIN" : !v && eng.arr_latch ? "LATCHED" : ARR_NAME[v % NUM_ARR]); break;   /* (LATCHED: from the keys, OCT+ + a white key) */
    case K_CLIP: text_cat(s, CLIP_NAME[clip_shown()]); break;
    case K_KICK: text_cat(s, CUR.s[1].sflags & SX_KICK ? "ON" : "OFF"); break;
    case K_KREC: text_cat(s, patch_keys ? "ON" : "OFF"); break;
    case K_COFF: { char m[12]; if (clk_off > 0) text_cat(s, "+"); int_text(clk_off, m); text_cat(s, m); text_cat(s, " MS"); break; }
    case K_FRZ: {
        static const char *const FM[4] = { "PLAIN", "PUMP", "UNDER", "BOTH" }, *const FL[4] = { "STILL", "CALM", "ALIVE", "WILD" }; const int f = frz_get(kn->off);
        if (kn->off == FRZ_MODE) text_cat(s, FM[f]); else if (kn->off == FRZ_LIFE) text_cat(s, FL[f]); else int_text(FRZ_PCT[f], s);
        break; }
    case K_SEND: { int a = send_amount(&CUR, kn->off); if (a) int_text(a, s); else text_cat(s, "OFF"); break; }
    case K_CR: text_cat(s, CR_NAME[v % NUM_CR]); break;
    case K_PBARS: text_cat(s, v == 0 ? "1 BAR" : v == 1 ? "2 BARS" : "4 BARS"); break;
    case K_ULVL: int_text(v, s); break;
    case K_CLOCK: text_cat(s, SYNC_NAME[CLK_THRU ? NSYNC : v % NSYNC]); break;
    case K_KEY: text_cat(s, NOTE_NAME[v % 12]); break;
    case K_SCALE: text_cat(s, SCALES[v % NUM_SCALES].name); break;
    case K_TEMPO: if (eng.ext_bpm > 20.0f) { int_text(shown_bpm(), s); text_cat(s, " IN"); } else int_text(40 + v, s); break;
    case K_ONOFF: text_cat(s, v ? "ON" : "OFF"); break;
    case K_BT: text_cat(s, BT_MODE == BT_HOST ? "HOST" : BT_MODE == BT_FINDME ? "FIND ME" : "OFF"); break;
    case K_BTDEV: bt_dev_text(s); break;
    case K_BTLINK: text_cat(s, BT_MODE != BT_HOST ? "-" : btdev_ready() ? "ON" : btdev_busy() ? "WAIT" : "OFF"); break;
    case K_DTYPE: text_cat(s, CHORUS_NAME[v % NUM_CHORUS]); break;
    case K_VMODE: text_cat(s, v == VM_EACH ? "EACH" : v == VM_PAIRS ? "PAIRS" : "ONE"); break;
    case K_LTYPE: {                              /* (v1.7: TAPE, DIGITAL, DISTORTION, FOLD; two together between) */
        static const char *const LT[7] = { "TAPE", "TAPE+DIG", "DIGITAL", "DIG+DIST", "DISTORT", "DST+FOLD", "FOLD" };
        int q = (v * 12 + 50) / 100;             /* (twelfths of the knob: a name at each of the four, both a third either
                                                  * side of the middle between) */
        static const uint8_t QI[13] = { 0, 1, 1, 1, 2, 3, 3, 3, 4, 5, 5, 5, 6 };
        text_cat(s, LT[QI[q > 12 ? 12 : q]]); break;
    }
    case K_CTYPE: text_cat(s, CMODE_NAME[v % NUM_CMODES]); break;
    case K_PANNING:
        if (v < 8) text_cat(s, "SPREAD"); else if (v < 44) text_cat(s, "BLEND"); else if (v <= 56) text_cat(s, "AS SET");
        else { text_cat(s, "MOVE "); char t[4]; int_text((v - 50) * 2, t); text_cat(s, t); }
        break;
    case K_SPC: {
        int w = kn->off, x = spc_get(&CUR, w);
        if (w == SPC_RTYPE) text_cat(s, REVERB_NAME[x]); else if (w == SPC_ETYPE) text_cat(s, ECHO_NAME[x]); else if (w == SPC_ETIME) text_cat(s, ETIME_NAME[x]);
        else if (spc_vel(w)) { if (!x) text_cat(s, "OFF"); else { char n[4]; text_cat(s, x > 0 ? "LOUD " : "QUIET "); int_text(x > 0 ? x : -x, n); text_cat(s, n); } }
        else int_text((x * 100 + 7) / 15, s);
        break;
    }
    case K_LCH: int_text(v + 1, s); break;
    case K_CH: { int_text(v + 1, s); text_cat(s, "-"); char t[4]; int_text(v + 3, t); text_cat(s, t); break; }
    default: int_text(v, s); break;
    }
}

static float knob_frac(int pg, int k)
{
    const Knob *kn = knob_of(pg, k); uint8_t *pp = knob_ptr(pg, k); uint8_t v = pp ? *pp : 0;
    switch (kn->kind) {
    case K_NONE: return 0.0f;
    case K_CLIP: return (float)clip_shown() / 15.0f;
    case K_KICK: return CUR.s[1].sflags & SX_KICK ? 1.0f : 0.0f;
    case K_KREC: return patch_keys ? 1.0f : 0.0f;
    case K_COFF: return (float)(clk_off - COFF_MIN) / (float)(COFF_MAX - COFF_MIN);
    case K_FRZ: return (float)frz_get(kn->off) / (float)(FRZ[kn->off].n - 1);
    case K_SEND: return (float)send_amount(&CUR, kn->off) * 0.01f;
    case K_ZOOM: return zoomable() ? (float)set.zoom / (float)ZOOM_MAX : 0.0f;
    case K_REC: return (float)(v & 1);
    case K_ROUTE: return (float)(v >> 1 & 1);
    case K_STYLE: return (float)style_val() / 3.0f;
    case K_TYPE: return (float)v / (NUM_TYPES - 1);
    case K_RATIO: return (float)v / (NUM_RATIOS - 1);
    case K_OCT: return ((float)(int8_t)v + 3.0f) / 5.0f;
    case K_GEN: return (float)v / (NUM_GENS - 1);
    case K_WEB: return (float)v / (NUM_WEBS - 1);
    case K_LEN: return (float)(v - MINLEN) / (float)(MAXLEN - MINLEN);
    case K_RANGE: return kn->off == QO(root) ? (float)v / 14.0f : (float)range_pos(v, SCALES[CUR.scale % NUM_SCALES].n) / 2.0f;
    case K_RATE: return (float)ord_pos(RATE_ORD, NUM_RATES, v) / (NUM_RATES - 1);
    case K_VOICING: return (float)v / (NUM_VOICINGS - 1);
    case K_LDST: return (float)ldst_pos(v) / (NLPOS - 1);
    case K_OSCS: return (float)oscs_pos(pp) / 5.0f;
    case K_VCA: return (float)v / (NUM_VCA - 1);
    case K_VMODE: return (float)v;
    case K_DTYPE: return (float)v / (NUM_CHORUS - 1);
    case K_CTYPE: return (float)v / (NUM_CMODES - 1);
    case K_LOWCUT: return (float)v / (NUM_LOWCUTS - 1);
    case K_SLOT: return (float)ui.slot / (NSLOT - 1);
    case K_FROM: return slot_is_lane() ? 1.0f : slot_is_lfo() ? (float)slot_lfo()->shape / (NUM_LSHAPES - 1) : slot_cab()->on ? (float)(slot_cab()->from + 1) / NFROM : 0.0f;
    case K_TO: return slot_is_lane() ? (float)ldst_pos(slot_lane()->lane_to) / (NLPOS - 1) : slot_is_lfo() ? (float)ldst_pos(slot_lfo()->to) / (NLPOS - 1) : (float)cab_pos(slot_cab()) / (cab_dom(slot_cab()) - 1);
    case K_AMT: return (float)(slot_is_lane() ? slot_lane()->lane_amt : slot_is_lfo() ? slot_lfo()->depth : slot_cab()->amt) / 100.0f;
    case K_LFO: return (float)ui.lfo / (NLFO - 1);
    case K_LSHAPE: return (float)v / (NUM_LSHAPES - 1);
    case K_LTRIG: return (float)v / (NUM_LTRIG - 1);
    case K_LRATE: return (float)ord_pos(LRATE_ORD, NUM_LRATES, v) / (NUM_LRATES - 1);
    case K_PERS: return (float)v / (NUM_PERS - 1);
    case K_ALGO: return (float)v / (NUM_ALGOS - 1);
    case K_PROG: return (float)v / (NUM_PROGS - 1);
    case K_ARR: return (float)v / (NUM_ARR - 1);
    case K_CR: return (float)v / (NUM_CR - 1);
    case K_PBARS: return (float)v / 2.0f;
    case K_CLOCK: return (float)(CLK_THRU ? NSYNC : v) / NSYNC;
    case K_KEY: return (float)v / 11.0f;
    case K_SCALE: return (float)v / (NUM_SCALES - 1);
    case K_TEMPO: return (float)v / 160.0f;
    case K_ONOFF: return v ? 1.0f : 0.0f;
    case K_BT: return (float)BT_MODE * 0.5f;
    case K_BTDEV: { int n = btdev_count(); return n > 1 ? (float)btdev_pick() / (float)(n - 1) : (float)(n > 0); }
    case K_BTLINK: return btdev_ready() ? 1.0f : btdev_busy() ? 0.5f : 0.0f;
    case K_SPC: { int w = kn->off, x = spc_get(&CUR, w); return spc_vel(w) ? (float)(x + 7) / 14.0f : (float)x / (float)SPC_HI[w]; }
    case K_LCH: return (float)v / 15.0f;
    case K_CH: return (float)v / 13.0f;
    default: return (float)v / 100.0f;
    }
}

/* ------------------------------------------------------------------ messages */
static void say_text(const char *a, const char *b)
{
    if (!ann_on()) return;
    char t[72] = "";
    text_cat(t, a); text_cat(t, " "); text_cat(t, b);
    ann_say(t, 0, ANN_NOW);
}
void app_say(const char *a, const char *b)
{
    int i;
    for (i = 0; i < 27 && a && a[i]; i++) ui.pop_t[i] = a[i];
    ui.pop_t[i] = 0;
    for (i = 0; i < 27 && b && b[i]; i++) ui.pop_s[i] = b[i];
    ui.pop_s[i] = 0;
    ui.pop_3[0] = 0; ui.pop_c = C_TXT;
    ui.pop_until = plat_ms() + 1500u;
    ui.list_until = 0;
    say_text(ui.pop_t, ui.pop_s);
}
static void pop(const char *a, const char *b, uint16_t c) { app_say(a, b); ui.pop_c = c; }

/* ------------------------------------------------------------------ actions */
static void changed(void) { set_dirty = 1; autosave_at = plat_ms() + AUTOSAVE_MS; }
static void patch_label(char *t)
{
    patch_name(set.cur.seed, t);
    if (set.slot != 255) { Patch a = set.saved[set.slot]; a.tempo = set.cur.tempo; if (memcmp(&set.cur, &a, sizeof(Patch))) text_cat(t, "*"); }
}

static uint8_t deck[NPAL]; static int deck_n;
static void palette_next(void)
{
    if (deck_n == 0) {
        for (int i = 0; i < NPAL; i++) deck[i] = (uint8_t)i;
        for (int i = NPAL - 1; i > 0; i--) { int j = (int)((plat_ticks24() ^ (uint32_t)i * 2654435761u) % (uint32_t)(i + 1)); uint8_t t = deck[i]; deck[i] = deck[j]; deck[j] = t; }
        deck_n = NPAL;
        if (deck[deck_n - 1] == set.palette) { uint8_t t = deck[0]; deck[0] = deck[deck_n - 1]; deck[deck_n - 1] = t; }
    }
    set.palette = deck[--deck_n];
    palette_apply();
}

static void vis_deal(void);
enum { PEND_REC = 1, PEND_SLOT, PEND_HIST, PEND_PART };   /* (PART: REC's, but a part of the patch only) */

/* the switch: the next two-bar line (at least a sixteenth away), counted from the start */
static uint32_t next_switch(void)
{
    uint32_t lb = (uint32_t)BAR * 2u, t = eng.tick, end = (t / lb + 1u) * lb;
    if (end - t < (uint32_t)(TPB / 4)) end += lb;
    return end;
}

/* CLEAR CHANGES (v3.1, the owner's: "something like the elektron clear changes back to saved ... on these recs if unsaved"): every patch
 * kept as it arrives (rolled, loaded, saved, gone back to), its clips' locks too. HOME held + SAVE puts it back at once; again, with
 * nothing turned since, the changes are back. What EVOLVE has rewritten goes back too, but is no change of yours.
 * v3.2 (the owner's: "I want the full roll where I press rec to be the save point"): a roll of a part (new sequencers, instrument, cables,
 * effects, envelopes, LFOs, timbres) is a change like a knob's: only a whole REC, a load, a SAVE, or the history gone back to another roll's
 * moves the save point. `point`: what the patch waiting does to it as it arrives: PT_STAY; PT_NEW, it's the new one; PT_KEPT, `wait_p` is (a
 * part rolled on a whole one still waiting; in the history, the oldest of that roll's) */
static Patch clean_p PLAT_POOL, alt_p PLAT_POOL, wait_p PLAT_POOL; static Locks clean_lk PLAT_POOL, alt_lk PLAT_POOL, wait_lk PLAT_POOL;
enum { PT_NEW, PT_STAY, PT_KEPT };
static uint8_t alt_ok, clean_slot = 255, alt_slot = 255, point, wait_kind, wait_slot, wait_fam, fam_n;   /* (.._slot: the saved patch each is, 255 none) */
static void clean_keep(void) { clean_p = set.cur; clean_lk = lk; alt_ok = 0; clean_slot = set.slot; }
static void macros_as(Patch *p, const Patch *f)  /* (the macros and MOTION, yours, as a REC carries them over: patch_switch) */
{
    p->mood = f->mood; p->activity = f->activity; p->evolve = f->evolve; p->drift = f->drift; p->link = f->link; p->tangle = f->tangle; p->flow = f->flow; p->chaos = f->chaos;
}
static void clean_boot(void)                     /* (switched on: a saved patch's own; an unsaved one as it is now) */
{
    clean_keep();
    if (set.slot < NSAVED) { clean_p = set.saved[set.slot]; lk_load(1 + set.slot, &clean_p, &clean_lk); }
}
static int clean_same(int evolved)               /* (evolved: EVOLVE's rewrites counted as well) */
{
    Patch x = clean_p; x.tempo = set.cur.tempo; x.lowcut = set.cur.lowcut; x.arr = set.cur.arr; x.cr = set.cur.cr;
    if (!evolved) for (int q = 0; q < NSEQ; q++) x.q[q].muts = set.cur.q[q].muts;
    return !memcmp(&x, &set.cur, sizeof x) && !memcmp(clean_lk.l, lk.l, sizeof lk.l);
}
static int swap_seen(void);
static void clear_changes(void)
{
    if (eng.back_on) return;
    int part = eng.pend_on && point != PT_NEW;   /* (a part's roll still waiting for its bar: never mind it) */
    if (part) { eng.pend_on = 0; __asm__ volatile("" ::: "memory"); }
    if (swap_seen()) part = 0;                   /* (it had just arrived) */
    if (part && point == PT_KEPT) {              /* (on a whole roll waiting too: that one alone, then) */
        eng.pend = wait_p; eng.pend_lk = wait_lk; eng.pend_carry = wait_kind == PEND_REC; eng.pend_at = next_switch();
        ui.pend_kind = wait_kind; ui.pend_slot = wait_slot; point = PT_NEW;
        __asm__ volatile("" ::: "memory"); eng.pend_on = 1;
        pop("CHANGES CLEARED", "NEXT BAR", C_TXT); return;
    }
    if (part) { alt_p = eng.pend; macros_as(&alt_p, &set.cur); alt_lk = eng.pend_lk; alt_slot = 255; alt_ok = 1; }
    const int same = clean_same(0);
    if (part && same) { if (set.slot != 255) set_dirty = 0; pop("CHANGES CLEARED", clean_slot != 255 ? "AS SAVED" : "AS ROLLED", C_TXT); return; }
    if (same && !alt_ok && clean_same(1)) { pop("NO CHANGES", "TO CLEAR", C_SUB); return; }
    const int again = same && alt_ok;
    if (!same && !part) { alt_p = set.cur; alt_lk = lk; alt_slot = set.slot; alt_ok = 1; }
    eng.back_p = again ? &alt_p : &clean_p; eng.back_l = again ? &alt_lk : &clean_lk;
    __asm__ volatile("" ::: "memory"); eng.back_on = 1;
    set.slot = again ? alt_slot : clean_slot;    /* (a saved patch part-rolled is no longer it; back, it is) */
    changed(); if (!again && set.slot != 255) set_dirty = 0;
    if (again) { char nm[32]; patch_name(alt_p.seed, nm); pop("CHANGES BACK", nm, C_TXT); }
    else pop("CHANGES CLEARED", set.slot != 255 ? "AS SAVED" : "AS ROLLED", C_TXT);
}
static void after_switch(int kind, int slot)     /* (the patch waiting has arrived) */
{
    if (kind == PEND_REC || kind == PEND_PART) { palette_next(); set.slot = 255; vis_deal(); }
    else if (kind == PEND_SLOT) set.slot = (uint8_t)slot;
    else set.slot = 255;
    if (point == PT_NEW) clean_keep();
    else if (point == PT_KEPT) { clean_p = wait_p; if (wait_kind == PEND_REC) macros_as(&clean_p, &set.cur); clean_lk = wait_lk; clean_slot = wait_slot; }
    if (point != PT_STAY) fam = wait_fam;
    alt_ok = 0;
    changed();
    if (kind == PEND_SLOT) set_dirty = 0;
}

static int swap_seen(void)
{
    if (eng.swaps == ui.swaps_seen) return 0;
    ui.swaps_seen = eng.swaps; after_switch(ui.pend_kind, ui.pend_slot); return 1;
}

/* REC, a saved patch, history: while it plays, waiting for the two-bar line (the time going on unbroken, the tempo as
 * it is); stopped, at once */
static void patch_queue(const Patch *np_in, const Locks *nl, int kind, int slot, int of)   /* (nl: its clips' locks; of: a history's roll) */
{
    static Patch keep; keep = *np_in; keep.lowcut = eng.pend_on ? eng.pend.lowcut : set.cur.lowcut;   /* (LOW CUT one setting for all: never changed by a
                                                  * REC, a load or the history, the owner's: the kick's room kept) */
    {   const Patch *was = eng.pend_on ? &eng.pend : &set.cur;   /* (v2.5, the owner's: ARRANGE sticks through a REC, a personality, the
                                                  * history; a saved patch brings the one it was saved with. Before v2.1 REC dealt it: not kept from those) */
        if (kind != PEND_SLOT && (keep.ext[0] & EXT_CLIPS)) keep.arr = was->ext[0] & EXT_CLIPS ? was->arr : 0;
        if (kind != PEND_SLOT) keep.cr = was->cr;   /* (v3.1, the owner's: TAKE TURNS sticks too, whatever it's at; v2.9, its RANDOM only) */
        if (kind != PEND_SLOT) { keep.algo = was->algo; keep.brk = was->brk; } }   /* (v2.6, the owner's: ALGO and BREAKS stick too, as the knobs show) */
    static Locks nk; nk = *nl;                   /* (a CHAIN sticks as ARRANGE does; a saved patch brings its own) */
    if (kind != PEND_SLOT) { const Locks *was = eng.pend_on ? &eng.pend_lk : &lk; for (int i = 0; i < NCHAIN; i++) nk.chain[i] = was->chain[i]; nk.nchain = was->nchain; }
    const Patch *np = &keep;
    int waiting = eng.pend_on; eng.pend_on = 0; __asm__ volatile("" ::: "memory");
    if (swap_seen()) waiting = 0;                /* (it had just arrived) */
    if (kind == PEND_HIST && of == fam) point = PT_STAY;   /* (another go at the roll playing) */
    else if (kind == PEND_PART || (kind == PEND_HIST && waiting && point != PT_STAY && of == wait_fam)) {   /* (a part of it re-rolled; of the one waiting) */
        if (!waiting) point = PT_STAY;
        else if (point == PT_NEW) { wait_p = eng.pend; wait_lk = eng.pend_lk; wait_kind = ui.pend_kind; wait_slot = ui.pend_kind == PEND_SLOT ? ui.pend_slot : 255; point = PT_KEPT; }
    } else {
        point = PT_NEW; wait_fam = kind == PEND_HIST ? (uint8_t)of : ++fam_n;
        if (kind == PEND_HIST) for (int i = 0; i < hist_n; i++) if (hist_f[i] == of) {   /* (the oldest of that roll still there) */
            if (i != hist_at) { wait_p = hist[i]; wait_p.algo = np->algo; wait_p.brk = np->brk; wait_lk = hist_lk[i]; wait_kind = PEND_HIST; wait_slot = 255; point = PT_KEPT; }
            break;
        }
    }
    if (set.playing) {
        eng.pend = *np; eng.pend_lk = nk; eng.pend_carry = kind == PEND_REC || kind == PEND_PART; eng.pend_at = next_switch();
        ui.pend_kind = (uint8_t)kind; ui.pend_slot = (uint8_t)slot;
        __asm__ volatile("" ::: "memory"); eng.pend_on = 1;
    } else { set.cur = *np; lk = nk; after_switch(kind, slot); }
}
static const Patch *patch_next(void) { return eng.pend_on ? &eng.pend : &set.cur; }

enum { ROLL_ALL, ROLL_SEQS, ROLL_INSTRUMENT, ROLL_CABLES, ROLL_FX, ROLL_ENV, ROLL_LFOS, ROLL_TIMBRES };
static void roll(int kind)
{
    swap_seen();
    const Patch *base = patch_next();
    if (!eng.pend_on) hist_push();
    uint32_t seed = (base->seed * 1664525u + 1013904223u) ^ plat_ms() * 2654435761u ^ plat_ticks24();
    Patch np = *base;
    int tempo = set.cur.tempo;
    switch (kind) {
    case ROLL_SEQS: patch_roll_patterns(&np, seed); break;
    case ROLL_INSTRUMENT: patch_roll_instrument(&np, seed); break;
    case ROLL_CABLES: patch_roll_cables(&np, seed); break;
    case ROLL_FX: patch_roll_fx(&np, seed); break;
    case ROLL_ENV: patch_roll_env(&np, seed); break;
    case ROLL_LFOS: patch_roll_lfos(&np, seed); break;
    case ROLL_TIMBRES: patch_roll_timbres(&np, seed); break;
    default: patch_roll(&np, seed, !CLK_IN); break;   /* (a new key too, unless following a clock) */
    }
    if (!set.playing && !CLK_IN && kind == ROLL_ALL) tempo = PERS_TEMPO[np.pers % NUM_PERS] - 40;   /* (stopped: the personality's) */
    np.tempo = (uint8_t)tempo;
    static Locks nl; nl = eng.pend_on ? eng.pend_lk : lk;   /* (v2.8: a new patch or instrument starts with no clip locked; the rest keep them) */
    if (kind == ROLL_ALL || kind == ROLL_INSTRUMENT) locks_clear(&nl);
    patch_queue(&np, &nl, kind == ROLL_ALL ? PEND_REC : PEND_PART, 255, 0);
    static const char *const WHAT[8] = { "NEW PATCH", "NEW SEQUENCERS", "NEW INSTRUMENT", "REWIRED", "NEW EFFECTS", "NEW ENVELOPES",
                                          "NEW LFOS", "NEW TIMBRES" };
    char nm[32]; patch_name(np.seed, nm);
    const int web = (np.ext[0] & EXT_WEB) != 0;   /* (v2.9) */
    char t[32] = ""; text_cat(t, web && kind == ROLL_SEQS ? "NEW WEB" : WHAT[kind]); if (set.playing) text_cat(t, ", NEXT BAR");
    pop(t, nm, OSC_C[(seed >> 3) % NSRC]);
    if (!web || np.q[0].gen < WEB_SHORT) { text_cat(ui.pop_3, NOTE_NAME[np.key % 12]); text_cat(ui.pop_3, " "); text_cat(ui.pop_3, SCALES[np.scale % NUM_SCALES].name); }
    else text_cat(ui.pop_3, "NO SCALE");
    if (kind == ROLL_ALL || kind == ROLL_INSTRUMENT) { text_cat(ui.pop_3, "  "); text_cat(ui.pop_3, web ? WEB_NAME[np.q[0].gen % NUM_WEBS] : TEMPER_NAME[patch_temper % NUM_TEMPERS]); }   /* (its TEMPERAMENT) */
    else { char c[4]; text_cat(ui.pop_3, "  "); int_text(patch_ncables(&np), c); text_cat(ui.pop_3, c); text_cat(ui.pop_3, " CABLES"); }
}

static void hist_step(int d)
{
    char nm[32];
    Patch np;
    swap_seen();
    if (d < 0) {
        if (hist_at == 0) { pop("HISTORY", "THE FIRST", C_SUB); return; }
        if (hist_at == hist_n) { hist_push(); hist_at = hist_n - 1; }
        np = hist[--hist_at];
    } else {
        if (hist_at + 1 >= hist_n) { pop("HISTORY", "THE LATEST", C_SUB); return; }
        np = hist[++hist_at];
    }
    if (set.playing) np.tempo = set.cur.tempo;
    patch_queue(&np, &hist_lk[hist_at], PEND_HIST, 255, hist_f[hist_at]);
    patch_name(np.seed, nm);
    pop(d < 0 ? (set.playing ? "BACK TO, NEXT BAR" : "BACK TO") : (set.playing ? "FORWARD, NEXT BAR" : "FORWARD TO"), nm, C_TXT);
}

/* SAVE while it plays: the flash's erase stops the sound for tens of ms, so it fades out, saves and comes back */
static int save_pending; static uint32_t save_t;
static int store_save(int slot) { int ok = settings_put(); ok &= lk_save(slot); save_end = plat_ms() | 1u; return ok; }
static uint32_t drops(void) { return plat_xruns() - xr_saves; }
static void store_now(int slot)
{
    store_ok = store_save(slot);
    char s[24] = "SLOT ", n[4]; int_text(slot + 1, n); text_cat(s, n);
    if (store_ok && save_over) { save_over = 0; text_cat(s, ": OVER IT"); pop("ALL 16 FULL", s, C_RED); }
    else if (store_ok) pop("SAVED", s, C_TXT);
    else pop("NOT SAVED", "UNTIL POWER OFF", C_RED);
}
static void save_patch(void)
{
    swap_seen();
    save_over = set.slot == 255 && set.nsaved >= NSAVED;
    int slot = set.slot != 255 ? set.slot : set.nsaved < NSAVED ? set.nsaved++ : NSAVED - 1;
    set.saved[slot] = set.cur; set.slot = (uint8_t)slot; clean_keep();
    set_dirty = 0; autosave_at = 0;
    if (set.playing) { save_pending = slot + 1; save_hold = 1; save_t = plat_ms(); return; }
    store_now(slot);
}
static void load_step(int d)
{
    if (!set.nsaved) { pop("NO PATCHES", "SAVE ONE FIRST", C_SUB); return; }
    swap_seen();
    int cur = eng.pend_on && ui.pend_kind == PEND_SLOT ? ui.pend_slot : set.slot;
    int at = cur == 255 ? (d > 0 ? 0 : set.nsaved - 1) : (cur + d % set.nsaved + set.nsaved) % set.nsaved;
    if (set.slot == 255 && !eng.pend_on) hist_push();
    Patch np = set.saved[at];
    if (set.playing) np.tempo = set.cur.tempo;
    static Locks sl; lk_load(1 + at, &set.saved[at], &sl);
    patch_queue(&np, &sl, PEND_SLOT, at, 0);
    ui.list_until = plat_ms() + 2000u; ui.pop_until = 0;
    char nm[32]; patch_name(np.seed, nm); say_text("PATCH", nm);
}

static void play_toggle(void)
{
    set.playing = (uint8_t)!set.playing;
    if (!set.playing) stopped_at = plat_ms();
    if (set.playing) {                           /* (v3.2: started by hand with the leader already running: where it is, not from the top on whatever beat you pressed) */
        eng.sync_tick = CLK_IN && ext_bpm > 0 ? (uint32_t)(fm_maxf(clk_beat() + LATE_BEATS(eng.bpm) + off_beats(), 0.0f) * (float)TPB + 0.5f) : 0u;
        __asm__ volatile("" ::: "memory"); eng.sync_req = 1;
    }
    eng.playing = set.playing;
    if (CLK_OUT) midi_send(0x0Fu | (set.playing ? 0xFAu : 0xFCu) << 8);
    if (!set.playing) engine_all_off(&eng);
    pop(set.playing ? "PLAY" : "STOP", "", C_TXT);
}

static void info(void)
{
    char s[40] = "CPU ", n[8];
    int_text((int32_t)plat_cpu_pct(), n); text_cat(s, n); text_cat(s, "% (");   /* (then each core's part: the sounds, the effects) */
    int_text((int32_t)(eng.load[0] * 100.0f + 0.5f), n); text_cat(s, n); text_cat(s, "+"); int_text((int32_t)(eng.load[1] * 100.0f + 0.5f), n); text_cat(s, n); text_cat(s, eng.eased || eng.eased_fx || eng.eased_dr ? ") EASED" : ")");
    pop("BUBBLE GARDENS", s, store_ok ? C_TXT : C_RED);
    text_cat(ui.pop_3, two_cores && plat_cpu2_on() ? "2 CORES" : "1 CORE");
    if (!(two_cores && plat_cpu2_on())) {
        static const char *const WHY[6] = { "", " MISREAD", " LATE", " BARRED", " FAULT", " NO START" };
        int w = plat_cpu2_gave_up(); if (w > 0 && w < 6) text_cat(ui.pop_3, WHY[w]);
    }
    {   char m[12]; text_cat(ui.pop_3, "  "); int_text((int32_t)drops(), m); text_cat(ui.pop_3, m); text_cat(ui.pop_3, " DROPS"); }
    if (c2_late) { char m[12]; text_cat(ui.pop_3, "  "); int_text((int32_t)c2_late, m); text_cat(ui.pop_3, m); text_cat(ui.pop_3, " LATE"); }
    if (!store_ok || (two_cores && plat_cpu2_on())) text_cat(ui.pop_3, store_ok ? "  SAVING OK" : "  NO SAVING");
    ui.pop_until = plat_ms() + 3500u;
}

static void select_osc(int s)
{
    if (ui.page == PG_MATRIX) {                  /* (on the matrix, SELECT chooses the slot) */
        ui.slot = ((s - ui.sel + ui.slot) % NSLOT + NSLOT) % NSLOT;
        ui.last_knob = 0; ui.knob_at = plat_ms(); ui.pop_until = 0;
        return;
    }
    ui.sel = (s % NSRC + NSRC) % NSRC;
    pop("OSCILLATOR", SRC_NAME[ui.sel], OSC_C[ui.sel]);
    text_cat(ui.pop_3, TYPE_NAME[CUR.s[ui.sel].type % NUM_TYPES]);
    if (!CUR.s[ui.sel].level) text_cat(ui.pop_3, ", HIDDEN");
}

/* the matrix's knobs: a cable's FROM (OFF, A..D), TO (any oscillator's input or a cutoff), AMOUNT; an LFO's shape
 * (FROM), TO (any destination), DEPTH */
static void slot_turn(int kind, int d)
{
    if (kind == K_SLOT) { ui.slot = ((ui.slot + d) % NSLOT + NSLOT) % NSLOT; return; }
    if (slot_is_lane()) {                        /* (a lane: its source fixed, its sequencer; where it goes and how much) */
        SeqP *q = slot_lane();
        if (kind == K_TO) q->lane_to = (uint8_t)ldst_step(q->lane_to, d);   /* (the pitch stepped over) */
        else if (kind == K_AMT) q->lane_amt = (uint8_t)clamp(q->lane_amt + 2 * d, 0, 100);
        if (PENDING) eng.pend.q[(ui.slot - NCAB - NLFO) % NSEQ].lane_to = q->lane_to, eng.pend.q[(ui.slot - NCAB - NLFO) % NSEQ].lane_amt = q->lane_amt;
        return;
    }
    if (slot_is_lfo()) {
        LfoP *l = slot_lfo();
        if (kind == K_FROM) l->shape = (uint8_t)clamp(l->shape + d, 0, NUM_LSHAPES - 1);
        else if (kind == K_TO) l->to = (uint8_t)ldst_step(l->to, d);
        else l->depth = (uint8_t)clamp(l->depth + 2 * d, 0, 100);
    } else {
        Cable *c = slot_cab();
        if (kind == K_FROM) {
            int v = c->on ? c->from + 1 : 0; v = clamp(v + d, 0, NFROM);   /* (off, A..D, then SEQ 1, SEQ 2: a sequencer's
                                                  * melody to anything an LFO reaches, as many places as there are cables) */
            c->on = (uint8_t)(v > 0); if (v) c->from = (uint8_t)(v - 1);
            if (c->on && !c->amt) c->amt = 40;
            if (c->on && !cab_to_ok(c->from, c->to)) c->to = DST_LP;
            if (c->on && c->from >= NSRC && c->to < DST_LP && c->to % NKINDS <= K_PM) c->to = DST_LP;
        } else if (kind == K_TO) {
            if (c->on) {
                int dom = cab_dom(c), v = cab_pos(c);
                for (int g = 0, nn = d < 0 ? -d : d; g < nn; g++) do v = (v + (d > 0 ? 1 : -1) + dom) % dom; while (c->from >= NSRC && !no_pitch(cab_unpos(c, v)));
                c->to = (uint8_t)cab_unpos(c, v);
            }
        }
        else c->amt = (uint8_t)clamp(c->amt + 2 * d, 0, 100);
    }
    if (PENDING) {                               /* (a roll waiting for its bar: this slot into it as well; v3.4: and only this one, a cable's took one of the
                                                  * roll's other cables or LFOs with it) */
        if (slot_is_lfo()) eng.pend.l[ui.slot - NCAB] = *slot_lfo(); else *pcab(&eng.pend, ui.slot % NCAB) = *slot_cab();
    }
}

static void knob_turn(int k, int d)
{
    const Knob *kn = knob_of(ui.page, k); uint8_t *p = knob_ptr(ui.page, k); uint8_t was = p ? *p : 0;
    if (kn->kind == K_NONE || (kn->kind == K_ZOOM && !zoomable())) return;
    if (kn->kind == K_CLIP) {                    /* (v2.5: the next clip picked, as its white key does; ARRANGE carries on from it) */
        engine_clip(&eng, ((clip_shown() + (d > 0 ? 1 : -1)) % 16 + 16) % 16);
        ui.last_knob = k; ui.knob_at = plat_ms(); ui.pop_until = 0;
        if (ann_on()) say_text("CLIP", CLIP_NAME[clip_shown()]);
        return;
    }
    if (kn->kind == K_KICK) {                    /* (v3.2: this patch's, and what REC deals from here) */
        patch_4x4 = d > 0; set.vis = (uint8_t)((set.vis & ~ROLL_FREE) | (d > 0 ? 0u : ROLL_FREE));
        patch_kick(&CUR, d > 0); if (PENDING) patch_kick(&eng.pend, d > 0);
        changed(); ui.last_knob = k; ui.knob_at = plat_ms(); ui.pop_until = 0;
        if (ann_on()) say_text(kn->name, d > 0 ? "ON" : "OFF");
        return;
    }
    if (kn->kind == K_KREC) {                    /* (v3.4: what REC deals from here, whatever's playing) */
        patch_keys = d > 0; set.vis = (uint8_t)((set.vis & ~ROLL_KEYS) | (d > 0 ? ROLL_KEYS : 0u));
        autosave_at = plat_ms() + AUTOSAVE_MS; ui.last_knob = k; ui.knob_at = plat_ms(); ui.pop_until = 0;
        if (ann_on()) say_text(kn->name, d > 0 ? "ON" : "OFF");
        return;
    }
    if (kn->kind == K_COFF) {
        clk_off += d; clk_off = clk_off < COFF_MIN ? COFF_MIN : clk_off > COFF_MAX ? COFF_MAX : clk_off; autosave_at = plat_ms() + AUTOSAVE_MS; ui.last_knob = k; ui.knob_at = plat_ms(); ui.pop_until = 0;
        if (ann_on()) { char s[24]; knob_text(ui.page, k, s); say_text(kn->name, s); }
        return;
    }
    if (kn->kind == K_FRZ) {
        frz_put(kn->off, clamp(frz_get(kn->off) + (d > 0 ? 1 : -1), 0, FRZ[kn->off].n - 1));
        autosave_at = plat_ms() + AUTOSAVE_MS; ui.last_knob = k; ui.knob_at = plat_ms(); ui.pop_until = 0;
        if (ann_on()) { char s[24]; knob_text(ui.page, k, s); say_text(kn->name, s); }
        return;
    }
    if (kn->kind == K_ARR && lk.nchain) { engine_chain(&eng, 0, 0); changed(); ui.last_knob = k; ui.knob_at = plat_ms(); if (d < 0 || CUR.arr) return; }   /* (a CHAIN let go) */
    if (kn->kind == K_ARR && eng.arr_latch) { eng.arr_latch = 0; if (d < 0 && !CUR.arr) { ui.last_knob = k; ui.knob_at = plat_ms(); return; } }   /* (its latch let go) */
    if (kn->kind == K_SEND) {
        send_turn(kn->off, d);
        changed(); ui.last_knob = k; ui.knob_at = plat_ms(); ui.pop_until = 0;
        if (ann_on()) { char s[24]; knob_text(ui.page, k, s); say_text(kn->name, s); }
        return;
    }
    if (kn->kind == K_SPC) {                     /* (v2.2: the REVERB's and the ECHO's, in the patch's spare bits) */
        int w = kn->off, x = clamp(spc_get(&CUR, w) + d, spc_vel(w) ? -7 : 0, SPC_HI[w]);
        spc_set(&CUR, w, x); if (PENDING) spc_set(&eng.pend, w, x);
        changed(); ui.last_knob = k; ui.knob_at = plat_ms(); ui.pop_until = 0;
        if (ann_on()) { char s[24]; knob_text(ui.page, k, s); say_text(kn->name, s); }
        return;
    }
    if (kn->where == 5 || kn->kind == K_LFO) {   /* (the matrix's slot; which LFO) */
        if (kn->kind == K_LFO) ui.lfo = clamp(ui.lfo + d, 0, NLFO - 1); else slot_turn(kn->kind, d);
        if (kn->kind != K_SLOT && kn->kind != K_LFO) changed();
        ui.last_knob = k; ui.knob_at = plat_ms(); ui.pop_until = 0;
        if (ann_on()) { char s[24]; knob_text(ui.page, k, s); say_text(kn->name, s); }
        return;
    }
    if (kn->kind >= K_BT) {                      /* Bluetooth: BT MIDI (kept), DEVICE, CONNECT (After Images') */
        if (kn->kind == K_BT) {
            int m = (int)BT_MODE + (d > 0) - (d < 0);
            m = m < BT_OFF ? BT_OFF : m > BT_HOST ? BT_HOST : m;
            if (m != (int)BT_MODE) { set.bt_on = (uint8_t)((set.bt_on & ~3u) | (unsigned)m); autosave_at = plat_ms() + AUTOSAVE_MS; settings_apply(); }
        }
        if (kn->kind == K_BTDEV && BT_MODE == BT_HOST && !btdev_busy()) btdev_choose(btdev_pick() + d);
        if (kn->kind == K_BTLINK && BT_MODE == BT_HOST && (d > 0) != (btdev_busy() != 0)) {
            int ev = btdev_save();
            if (ev == BTDEV_NO_DEVICE) app_say("BT MIDI", "NO DEVICE FOUND");
        }
        ui.last_knob = k; ui.knob_at = plat_ms(); ui.pop_until = 0;
        if (ann_on()) { char s[24]; knob_text(ui.page, k, s); say_text(kn->name, s); }
        return;
    }
    int v = kn->kind == K_OCT ? (int8_t)*p : kn->kind == K_REC ? *p & 1 : kn->kind == K_ROUTE ? *p >> 1 & 1 : kn->kind == K_CLOCK && CLK_THRU ? NSYNC
          : kn->kind == K_OSCS ? oscs_pos(p) : kn->kind == K_RATE ? ord_pos(RATE_ORD, NUM_RATES, *p)
          : kn->kind == K_LRATE ? ord_pos(LRATE_ORD, NUM_LRATES, *p)
          : kn->kind == K_RANGE && kn->off == QO(range) ? range_pos(*p, SCALES[CUR.scale % NUM_SCALES].n) : kn->kind == K_STYLE ? style_val() : *p, lo = 0, hi = 100, step = 2, wrap = 0;
    switch (kn->kind) {
    case K_REC: case K_ROUTE: hi = 1; step = 1; break;
    case K_STYLE: hi = 3; step = 1; break;
    case K_ZOOM: hi = ZOOM_MAX; step = 1; break;
    case K_ULVL: step = 5; break;
    case K_TYPE: hi = NUM_TYPES - 1; step = 1; wrap = 1; break;
    case K_RATIO: hi = NUM_RATIOS - 1; step = 1; break;
    case K_OCT: lo = -3; hi = 2; step = 1; break;   /* (down to -3: the owner's, deeper) */
    case K_PAN: step = 1; break;
    case K_GEN: hi = NUM_GENS - 1; step = 1; wrap = 1; break;
    case K_WEB: hi = NUM_WEBS - 1; step = 1; wrap = 1; break;
    case K_LEN: lo = MINLEN; hi = MAXLEN; step = 1; break;
    case K_RATE: hi = NUM_RATES - 1; step = 1; break;
    case K_VOICING: hi = NUM_VOICINGS - 1; step = 1; break;
    case K_RANGE: if (kn->off == QO(root)) { int sn = SCALES[CUR.scale % NUM_SCALES].n; hi = 2 * sn - 1 < 14 ? 2 * sn - 1 : 14; }
                  else hi = 2;
                  step = 1; break;
    case K_LDST: hi = NLDST - 1; step = 1; wrap = 1; break;
    case K_OSCS: hi = 5; step = 1; wrap = 1; break;
    case K_VCA: hi = NUM_VCA - 1; step = 1; break;
    case K_VMODE: hi = NUM_VMODES - 1; step = 1; break;
    case K_DTYPE: hi = NUM_CHORUS - 1; step = 1; break;
    case K_CTYPE: hi = NUM_CMODES - 1; step = 1; break;
    case K_LOWCUT: hi = NUM_LOWCUTS - 1; step = 1; break;
    case K_LSHAPE: hi = NUM_LSHAPES - 1; step = 1; break;
    case K_LTRIG: hi = NUM_LTRIG - 1; step = 1; break;
    case K_SHIFT: step = 1; break;
    case K_LRATE: hi = NUM_LRATES - 1; step = 1; break;
    case K_PERS: hi = NUM_PERS - 1; step = 1; break;
    case K_ALGO: hi = NUM_ALGOS - 1; step = 1; break;
    case K_PROG: hi = NUM_PROGS - 1; step = 1; break;
    case K_ARR: hi = NUM_ARR - 1; step = 1; break;
    case K_CR: hi = NUM_CR - 1; step = 1; break;
    case K_PBARS: hi = 2; step = 1; break;
    case K_CLOCK: hi = NSYNC; step = 1; break;
    case K_KEY: hi = 11; step = 1; wrap = 1; break;
    case K_SCALE: hi = NUM_SCALES - 1; step = 1; wrap = 1; break;
    case K_TEMPO: hi = 160; step = 1; break;
    case K_ONOFF: hi = 1; step = 1; break;
    case K_LCH: hi = 15; step = 1; break;
    case K_CH: hi = 13; step = 1; break;
    default: break;
    }
    v += d * step;
    if (wrap) v = ((v - lo) % (hi - lo + 1) + (hi - lo + 1)) % (hi - lo + 1) + lo;
    else v = v < lo ? lo : v > hi ? hi : v;
    if (kn->kind == K_LDST) v = ldst_step(*p, d);   /* (the 55 and the four ENTROPYs; the pitch stepped over) */
    if (kn->kind == K_OCT) *(int8_t *)p = (int8_t)v;
    else if (kn->kind == K_REC) *p = (uint8_t)((*p & 2u) | (unsigned)v);
    else if (kn->kind == K_ROUTE) *p = (uint8_t)((*p & 1u) | (unsigned)v << 1);
    else if (kn->kind == K_OSCS) { p[0] = OSCS[v][0]; p[1] = OSCS[v][1]; }
    else if (kn->kind == K_RATE) *p = RATE_ORD[v];
    else if (kn->kind == K_LRATE) *p = LRATE_ORD[v];
    else if (kn->kind == K_RANGE && kn->off == QO(range)) *p = (uint8_t)(RANGE_OCT | RANGE_H[v]);
    else if (kn->kind == K_STYLE) { set.style = (uint8_t)(v == 1); set.vis = (uint8_t)((set.vis & ~7) | (v >= 2 ? v - 1 : 0)); }
    else if (kn->kind == K_CLOCK) { set.sync = (uint8_t)(v == NSYNC ? SYNC_IN : v); set.bt_on = (uint8_t)((set.bt_on & 3u) | (v == NSYNC ? 4u : 0u)); }
    else *p = (uint8_t)v;
    if (kn->kind == K_TYPE) patch_type_changed(&CUR, ui.sel);
    if (kn->kind == K_PERS && v != was && !set.playing && !CLK_IN) CUR.tempo = (uint8_t)(PERS_TEMPO[v % NUM_PERS] - 40);
    if (PENDING && kn->where != 2) {         /* (a patch waiting for its bar: the knob turned in it too) */
        uint8_t *q = (uint8_t *)&eng.pend + ((uint8_t *)p - (uint8_t *)&CUR);
        if ((uint8_t *)p >= (uint8_t *)&CUR && (uint8_t *)p < (uint8_t *)(&CUR + 1)) { *q = *p; if (kn->kind == K_OSCS) q[1] = p[1]; if (kn->kind == K_TYPE) patch_type_changed(&eng.pend, ui.sel); }
    }
    if (kn->where == 2) { autosave_at = plat_ms() + AUTOSAVE_MS; settings_apply(); }
    else changed();
    if (kn->kind == K_ONOFF && kn->off == SO(midi_on) && kn->where == 2 && !v) engine_all_off(&eng);
    ui.last_knob = k; ui.knob_at = plat_ms(); ui.pop_until = 0;
    if (ann_on()) { char s[24]; knob_text(ui.page, k, s); say_text(kn->name, s); }
}

static void settings_apply(void)
{
    patch_4x4 = !(set.vis & ROLL_FREE); patch_keys = (set.vis & ROLL_KEYS) != 0;
    {   static int bt_was = -1;
        if ((int)BT_MODE != bt_was) {
            if (bt_was == BT_HOST && btdev_busy()) btdev_save();
            if (FM1B_BLE && bt_was >= 0 && (BT_MODE != 0) != (bt_was != 0)) plat_ble_enable(BT_MODE != 0);
            bt_was = (int)BT_MODE;
        }
    }
    plat_usb_audio_full(set.usb_full & 1);
    eng.clean = set.usb_full >> 1 & 1;           /* OUTPUT CLEAN: the voice without the output's effects */
    palette_apply();
}

/* HOME: K1-K4 the oscillators' levels; HOME held, their octaves */
static void home_turn(int s, int d, int octave)
{
    SrcP *q = &CUR.s[s];
    if (octave) q->octave = (int8_t)clamp(q->octave + (d > 0 ? 1 : -1), -3, 2);
    else q->level = (uint8_t)clamp(q->level + 2 * d, 0, 100);
    if (PENDING) { if (octave) eng.pend.s[s].octave = q->octave; else eng.pend.s[s].level = q->level; }
    changed();
    ui.panel_kind = octave ? 1 : 0; ui.panel_until = plat_ms() + 2000u; ui.last_knob = s; ui.knob_at = plat_ms(); ui.pop_until = 0;
    if (ann_on()) { char n[8]; if (octave) int_text(q->octave, n); else int_text(q->level, n); say_text(SRC_NAME[s], n); }
}

static void page_to(int pg)
{
    ui.page = pg; ui.knob_at = 0; ui.pop_until = 0;
    if (ann_on()) say_text(PAGE_NAME[pg], page_has_osc(pg) ? SRC_NAME[ui.sel] : "");
}

/* ------------------------------------------------------------------ CLIP LOCKS (v2.8, the owner's): a white key held and a knob turned:
 * that setting its clip's own. The knob is turned in a copy of the patch with the clip's locks over it, and what it
 * changed is the clip's (held), or put back where it was from: a lock of the clip playing, or the patch */
static Patch ed_p, ed_was;
static int ed_clip(void) { return wk_clip >= 0 ? wk_clip : eng.clip & 15; }
static void ed_begin(void) { ed_p = set.cur; locks_over(&ed_p, &lk, ed_clip()); cur_ = &ed_p; }
static void ed_end(void)
{
    const uint8_t *n = (const uint8_t *)&ed_p, *w = (const uint8_t *)&ed_was; uint8_t *b = (uint8_t *)&set.cur; const int c = ed_clip(); int full = 0;
    cur_ = &set.cur;
    for (int o = 8; o < (int)sizeof(Patch); o++) {
        if (n[o] == w[o]) continue;
        const int two = lock_half(o);
        for (int h = two; h <= two * 2; h++) {
            const uint8_t m = h == 0 ? 0xFFu : h == 1 ? 0x0Fu : 0xF0u;
            if (!((n[o] ^ w[o]) & m)) continue;
            if (wk_clip >= 0 || lock_find(&lk, c, o, h) >= 0) full |= !lock_put(&lk, c, o, h, n[o]);
            else b[o] = (uint8_t)((b[o] & ~m) | (n[o] & m));
        }
    }
    if (full) { pop("NO ROOM", "48 LOCKS A PATCH", C_RED); ui.pop_until = plat_ms() + 1500u; }
}
static int lockable(int pg, int k)
{
    if (pg == PG_HOME) return 1;
    const Knob *kn = knob_of(pg, k); const int kd = kn->kind;
    return kn->where != 2 && kd != K_NONE && kd != K_PERS && kd != K_TEMPO && kd != K_ARR && kd != K_CLIP && kd != K_FRZ && kd != K_KICK && kd != K_KREC && kd != K_COFF && kd != K_LOWCUT && kd != K_VMODE &&   /* (VOICES: the envelopes themselves change hands, never cleanly mid-note) */
            kd < K_BT;
}
static void turn(int pg, int k, int d, int home)
{
    if (wk_clip >= 0) {
        wk_used = 1;
        if (!lockable(pg, k)) { if (knob_of(pg, k)->kind != K_NONE) { pop("NOT PER CLIP", knob_of(pg, k)->name, C_SUB); ui.pop_until = plat_ms() + 900u; } return; }
    }
    ed_begin(); ed_was = ed_p;
    if (pg == PG_HOME) home_turn(k, d, home); else knob_turn(k, d);
    ed_end();
}
/* whether a knob's setting is one of the shown clip's own */
static int knob_locked(int pg, int k)
{
    const int c = ed_clip(); const Knob *kn = knob_of(pg, k); const uint8_t *p = 0; int n = 1;
    if (kn->kind == K_SPC) { int h, o = spc_at(kn->off, &h); return lock_find(&lk, c, o, h) >= 0; }
    if (kn->kind == K_SEND) { for (int s = 0; s < NSRC; s++) if (lock_find(&lk, c, (int)(send_of(&CUR, kn->off, s) - (uint8_t *)&CUR), 0) >= 0) return 1; return 0; }
    if (kn->kind == K_FROM || kn->kind == K_TO || kn->kind == K_AMT) {
        if (slot_is_lane()) { if (kn->kind == K_FROM) return 0; p = kn->kind == K_TO ? &slot_lane()->lane_to : &slot_lane()->lane_amt; }
        else if (slot_is_lfo()) p = kn->kind == K_FROM ? &slot_lfo()->shape : kn->kind == K_TO ? &slot_lfo()->to : &slot_lfo()->depth;
        else { Cable *x = slot_cab(); if (kn->kind == K_FROM && lock_find(&lk, c, (int)(&x->on - (uint8_t *)&CUR), 0) >= 0) return 1; p = kn->kind == K_FROM ? &x->from : kn->kind == K_TO ? &x->to : &x->amt; }
    } else { if (kn->where == 2 || kn->where == 5 || kn->kind == K_NONE) return 0; p = knob_ptr(pg, k); if (kn->kind == K_OSCS) n = 2; }
    for (int i = 0; p && i < n; i++) if (lock_find(&lk, c, (int)(p + i - (uint8_t *)&CUR), 0) >= 0) return 1;
    return 0;
}
static void lock_mark(int x, int y, uint16_t c) { cv_rect(x + 1, y, 3, 1, c); cv_rect(x + 1, y, 1, 3, c); cv_rect(x + 3, y, 1, 3, c); cv_rect(x, y + 3, 5, 4, c); }   /* (a padlock) */
static void chain_text(char *t)                  /* (the clips picked, by number: the last eight) */
{
    t[0] = 0; int a = ch_n > 8 ? ch_n - 7 : 0; if (a) text_cat(t, "..");
    for (int i = a; i < ch_n; i++) { if (t[0]) text_cat(t, " "); char n[4]; int_text(ch_k[i] + 1, n); text_cat(t, n); }
}
static void clip_label(char *t, int k) { t[0] = 0; int_text(k + 1, t); text_cat(t, " "); text_cat(t, CLIP_NAME[k & 15]); }

/* ------------------------------------------------------------------ the keys
 * White keys: the voice played in the scale, every oscillator to the key's note (at its own octave and ratio), bottom
 * to top the scale's degrees from the key's root (OCT- / OCT+ shift them by octaves). Black keys: randomisers, a new
 * value at each note while held (sample and hold), in Expectation Reality's groups: A's SHAPE, NOTE, CUTOFF; B's SHAPE,
 * NOTE; C's SHAPE, NOTE, CUTOFF; D's SHAPE, NOTE; the top one every oscillator's three. HOME held: the bottom four
 * white keys mute A, B, C, D */
static const struct { int8_t src; uint8_t bits; } RND_KEY[11] = {
    { 0, 1 }, { 0, 4 }, { 0, 2 }, { 1, 1 }, { 1, 4 }, { 2, 1 }, { 2, 4 }, { 2, 2 }, { 3, 1 }, { 3, 4 }, { -1, 7 } };
#define RND_WHAT(j) (RND_KEY[j].bits == 7 ? "SHAPE, NOTE, CUTOFF" : RND_KEY[j].bits == 1 ? "SHAPE" : RND_KEY[j].bits == 2 ? "CUTOFF" : "NOTE")
static float key_depth(uint32_t kk)
{
    float v = (float)touch_vel(kk); if (v <= 0) v = 90.0f;
    float d = clamp01((v - 60.0f) / 67.0f);
    if (touch_sensed(kk)) d = fm_maxf(d * 0.5f, (float)touch_pressure(kk) / 127.0f);
    return d;
}

/* a black key's effect latched: k 1 for good (OCT+), 0 till the bar's end, at least a beat away (OCT-) */
static void latch(int j, int k, const char *name)
{
    const uint32_t t = eng.tick, end = (t / (uint32_t)BAR + 1u) * (uint32_t)BAR;
    ui.lat1 = (int8_t)(j + 1); ui.lat_until = k ? 0 : end - t < (uint32_t)TPB ? end + (uint32_t)BAR : end;
    pop(k ? "LATCHED" : "TILL THE BAR'S END", name, C_TXT);
}
static void keys_input(uint32_t keys, int home, int sel)
{
    static const uint8_t WK[16] = PLAT_WHITE_KEYS, BK[11] = PLAT_BLACK_KEYS;
    int sn = SCALES[set.cur.scale % NUM_SCALES].n;
    for (int i = 0; i < 16; i++) {
        int kk = WK[i]; uint32_t b = 1u << kk;
        if (kk >= NKEYS) continue;
        int down = (keys & b) && !(ui.keys & b), up = !(keys & b) && (ui.keys & b);
        if (wk_clip >= 0 && wk_key == kk && !(keys & b)) {   /* (v2.8: a clip's key let go: that one next, unless it was held to lock) */
            const int c = wk_clip; wk_clip = -1;
            if (ch_n > 1) {                      /* (others tapped as it was held: the CHAIN begins) */
                char t[24]; chain_text(t); engine_chain(&eng, ch_k, ch_n); changed(); key_events++; ch_n = 0;
                pop("CHAIN, LOOPING", t, C_TXT); ui.pop_until = plat_ms() + 1200u;
            } else if (ch_n) {                   /* (every other taken out again: no chain) */
                ch_n = 0; if (lk.nchain) { engine_chain(&eng, 0, 0); changed(); }
                pop("NO CHAIN", "", C_TXT); ui.pop_until = plat_ms() + 900u;
            } else if (!wk_used) {
                int was = eng.arr_latch, ch = lk.nchain; if (ch) { engine_chain(&eng, 0, 0); changed(); }
                engine_clip_arrange(&eng, c, 0); key_events++;
                char t[16]; clip_label(t, c);
                pop(ch ? "CHAIN LET GO, NEXT" : was ? "ARRANGE LET GO, NEXT" : c == eng.clip ? "CLIP, AGAIN" : "NEXT CLIP", t, C_TXT); ui.pop_until = plat_ms() + 900u;
            }
            continue;
        }
        if (sel && i < NSRC) {                   /* (SEL held: the bottom four mute and unmute) */
            if (down) { eng.mute[i] = (uint8_t)!eng.mute[i]; ui.mute_keys |= b; ui.sel_used = 1; pop(eng.mute[i] ? "MUTED" : "PLAYING", SRC_NAME[i], OSC_C[i]); ui.pop_until = plat_ms() + 700u; }
            continue;
        }
        if (ui.mute_keys & b) { if (up) ui.mute_keys &= ~b; continue; }   /* (a mute key let go after SEL: nothing) */
        if (down && home) {                      /* (HOME held: the voice played in the scale) */
            int vel = touch_vel((uint32_t)kk); if (vel <= 0) vel = 96;
            int deg = i + ui.oct * sn;
            ui.key_deg[kk] = (int8_t)deg; ui.note_keys |= b; ui.home_used = 1;
            engine_key(&eng, 1, deg, vel); key_events++;
        } else if (down) {                       /* CLIPS: this one next, when the playing one ends (as it's let go, v2.8: held, a
                                                  * knob turned is locked to it); OCT+ held, ARRANGE latched on from it (as a
                                                  * black key latches); alone, ARRANGE let go */
            int lat = ui.oct_held[1]; if (lat) ui.oct_used[1] = 1;
            char t[16]; clip_label(t, i);
            if (wk_clip >= 0 && !lat && plat_ms() - wk_t >= 200u) {   /* (CHAIN, the owner's: another held a moment already: this one after it) */
                if (!ch_n) {                     /* (v2.9: held one of the chain's own, lit: that chain changed; else a new one from it) */
                    int in = 0; if (engine_chained(&eng)) for (int j = 0; j < lk.nchain; j++) in |= (lk.chain[j] & 15) == wk_clip;
                    if (in) for (int j = 0; j < lk.nchain; j++) ch_k[ch_n++] = lk.chain[j] & 15; else ch_k[ch_n++] = (uint8_t)wk_clip;
                }
                int out = 0; for (int j = 0; j < ch_n; ) if (ch_k[j] == i) { out = 1; ch_n--; for (int m = j; m < ch_n; m++) ch_k[m] = ch_k[m + 1]; } else j++;   /* (the
                                                  * owner's: tapped again, taken out) */
                if (!out && ch_n < NCHAIN) ch_k[ch_n++] = (uint8_t)i;
                wk_used = 1; char c[24]; chain_text(c); pop("CHAIN", c, C_TXT); text_cat(ui.pop_3, "LET GO: THEY LOOP"); ui.pop_until = plat_ms() + 2500u;
                continue;
            }
            if (lat && lk.nchain) { engine_chain(&eng, 0, 0); changed(); }
            if (lat) { engine_clip_arrange(&eng, i, 1); key_events++; pop("ARRANGE, FROM", t, C_TXT); ui.pop_until = plat_ms() + 900u; }
            else { wk_clip = i; wk_key = kk; wk_used = 0; ch_n = 0; wk_t = plat_ms(); pop(i == eng.clip ? "CLIP, PLAYING" : "CLIP", t, C_TXT); text_cat(ui.pop_3, "HOLD IT, TURN A KNOB TO LOCK"); ui.pop_until = plat_ms() + 900u; }
        } else if (up && (ui.note_keys & b)) { engine_key(&eng, 0, ui.key_deg[kk], 0); ui.note_keys &= ~b; }
    }
    /* the black keys: PERFORMANCE EFFECTS while held (the last pressed wins), as Expectation Reality's; with HOME held,
     * the randomisers (a new value at each note) */
    /* (v2.10, the owner's order, left to right; SCATTER, one press in five, stutters too) */
    const uint8_t *const PK = KEY_PU;            /* (v3.1, the owner's order) */
    static int8_t pu_key = -1;
    if (pu_key >= 0 && !(keys >> BK[pu_key] & 1u)) {   /* (let go: another still held takes over, or none) */
        pu_key = -1;
        for (int j = 10; j >= 0; j--) if (BK[j] < NKEYS && (keys >> BK[j] & 1u) && !home) { pu_key = (int8_t)j; break; }
    }
    uint8_t bits[NSRC] = { 0, 0, 0, 0 }; float dep[NSRC] = { 0, 0, 0, 0 };
    for (int j = 0; j < 11; j++) {
        int kk = BK[j];
        if (kk >= NKEYS) continue;
        int held = keys >> kk & 1u, pressed = held && !(ui.keys >> kk & 1u);
        if (pressed && !home) {                  /* (a performance effect: held; or LATCHED, as Expectation Reality's: OCT- held
                                                  * as it's pressed, till the bar's end; OCT+ held, for good; pressed again, or
                                                  * OCT+ alone, let go) */
            key_events++;
            if (ui.oct_held[0] || ui.oct_held[1]) {
                int k = ui.oct_held[1] ? 1 : 0; ui.oct_used[k] = 1;
                if (ui.lat1 == j + 1) { ui.lat1 = 0; pop("PERFORM", "LET GO", C_TXT); }
                else latch(j, k, PU_NAME[PK[j]]);
                ui.pop_until = plat_ms() + 900u;
                continue;
            }
            if (ui.lat1 == j + 1) { ui.lat1 = 0; pop("PERFORM", "LET GO", C_TXT); ui.pop_until = plat_ms() + 700u; continue; }
            pu_key = (int8_t)j;
            pop("PERFORM", PU_NAME[PK[j]], C_TXT); ui.pop_until = plat_ms() + 700u;
            continue;
        }
        if (!home || pu_key == j) continue;
        if (pressed) {
            const char *what = RND_KEY[j].src < 0 ? "EVERY OSCILLATOR" : SRC_NAME[RND_KEY[j].src];
            pop("RANDOM", what, RND_KEY[j].src < 0 ? C_TXT : OSC_C[RND_KEY[j].src]);
            text_cat(ui.pop_3, RND_WHAT(j)); ui.pop_until = plat_ms() + 900u;
        }
        if (!held) continue;
        float d = 0.4f + 0.6f * key_depth((uint32_t)kk);
        for (int s = 0; s < NSRC; s++) if (RND_KEY[j].src < 0 || RND_KEY[j].src == s) { bits[s] |= RND_KEY[j].bits; if (d > dep[s]) dep[s] = d; }
    }
    for (int s = 0; s < NSRC; s++) { eng.rnd_depth[s] = dep[s]; eng.rnd_bits[s] = bits[s]; }
    if (ui.oct_tap) {                            /* (or the other way round, v3.0, as Expectation Reality's: a key held, OCT- or OCT+ tapped) */
        const int k = ui.oct_tap - 1; if (pu_key >= 0) { ui.oct_used[k] = 1; latch(pu_key, k, PU_NAME[PK[pu_key]]); ui.pop_until = plat_ms() + 900u; } ui.oct_tap = 0;
    }
    if (ui.lat1 && ui.lat_until) {               /* (OCT-'s: the bar's up. Stopped, it waits: the first bar once it plays) */
        if (!set.playing) ui.lat_until = (uint32_t)BAR; else if ((int32_t)(eng.tick - ui.lat_until) >= 0) ui.lat1 = 0;
    }
    eng.pu = pu_key >= 0 ? PK[pu_key] : ui.lat1 ? PK[ui.lat1 - 1] : PU_NONE;   /* (a key held over the latched one, while held) */
    if ((eng.pu == PU_STUTTER || eng.pu == PU_SCATTER)) {   /* (STUTTER and SCATTER together, both held or one latched: both at once) */
        const int o = eng.pu == PU_STUTTER ? 9 : 8; if ((BK[o] < NKEYS && (keys >> BK[o] & 1u) && !home) || ui.lat1 == o + 1) eng.pu = PU_SCATST;
    }
    {   /* FREEZE, held or latched, holds on under any other pressed after it, which works on its drone (v3.1); STUTTER and SCATTER whenever they're
         * held or latched. (One of the others held as FREEZE goes down has shaped what's caught, and does no more to it) */
        const int fh = BK[7] < NKEYS && (keys >> BK[7] & 1u) && !home && pu_key >= 0;
        eng.frz_lat = fh || ui.lat1 == 8; const int fm = frz_get(FRZ_MODE);
        eng.frz_ghost = fm == FM_PUMP; eng.frz_under = fm == FM_UNDER || (fm == FM_BOTH && !fh && ui.lat1 == 8 && !ui.lat_until);   /* (BOTH: held, or OCT-'s, all stops; OCT+'s, let go, the
                                                  * music plays on over it, pumping it) */
        eng.frz_pump = (float)FRZ_PCT[frz_get(FRZ_PUMP)] * 0.01f; eng.frz_lvl = (float)FRZ_PCT[frz_get(FRZ_LEVEL)] * 0.014f;
        eng.frz_life = (float)frz_get(FRZ_LIFE) * 0.5f;
        if (eng.pu == PU_DRONE) {
            const int s = 1u & (keys >> BK[8]) & (uint32_t)(BK[8] < NKEYS && !home), c = 1u & (keys >> BK[9]) & (uint32_t)(BK[9] < NKEYS && !home);
            const int a = s || ui.lat1 == 9, b = c || ui.lat1 == 10; if (a || b) eng.pu = a && b ? PU_SCATST : a ? PU_STUTTER : PU_SCATTER;
        }
    }
}

/* ------------------------------------------------------------------ input */
static int32_t enc(int e) { int32_t d = plat_enc(e); if (d) ui.touched = 1; return d; }

static void input(void)
{
    uint32_t btn = plat_buttons(), keys;
    touch_poll();
    keys = touch_keys();
    uint32_t down = btn & ~ui.btn, up = ui.btn & ~btn;
    int32_t d;
    int home = btn >> B_HOME & 1u;
    if (down || (keys & ~ui.keys)) ui.touched = 1;
    {   /* a page's button: its page; pressed again, the next of its pages */
        static const uint8_t BTNS[7] = { B_EDIT, B_SEQ, B_ENV, B_FX, B_LFO, B_GLO, B_ARP };
        for (int b = 0; b < 7; b++) {
            if (!(down >> BTNS[b] & 1u)) continue;
            int first = -1, next = -1, here = PAGE_BTN[ui.page] == BTNS[b], past = 0;
            for (int i = 1; i < NPAGES; i++) if (PAGE_BTN[PAGE_ORD[i]] == BTNS[b] && page_on(PAGE_ORD[i])) {
                if (first < 0) first = PAGE_ORD[i];
                if (past && next < 0) next = PAGE_ORD[i];
                if (PAGE_ORD[i] == ui.page) past = here;
            }
            page_to(here ? (next >= 0 ? next : first) : first);
        }
    }
    if (!page_on(ui.page)) page_to(PAGE_BTN[ui.page] == B_SEQ && page_on(PG_WEB) ? PG_WEB : PG_SEQ1);   /* (another kind of patch playing: its own pages) */
    if (down >> B_HOME & 1u) { ui.home_used = ui.page != PG_HOME; ui.home_from = ui.page; ui.home_back = 0; if (ui.page != PG_HOME) page_to(PG_HOME); }
    if ((up >> B_HOME & 1u) && ui.home_back && ui.page == PG_HOME && ui.home_from != PG_HOME) { const uint32_t t = ui.pop_until; page_to(ui.home_from); ui.pop_until = t; }   /* (CLEAR CHANGES: back to the page you
                                                  * were turning things on) */
    if ((up >> B_HOME & 1u) && !ui.home_used) info();
    if (down >> B_SEL & 1u) {
        ui.sel_used = 0;
        if (wk_clip >= 0) {                      /* (v2.8: a clip's key held + SEL: its locks let go) */
            char t[16]; clip_label(t, wk_clip); int n = locks_drop(&lk, wk_clip);
            ui.sel_used = 1; wk_used = 1; if (n) changed();
            pop(n ? "LOCKS LET GO" : "NO LOCKS", t, C_TXT); ui.pop_until = plat_ms() + 900u;
        }
    }
    if ((up >> B_SEL & 1u) && !ui.sel_used) select_osc(ui.sel + 1);
    const int held_clip = home || (btn >> B_SEL & 1u) ? -1 : wk_clip;   /* (a white key held, not HOME's or SEL's: its clip) */
    if (down >> B_REC & 1u) {
        if (held_clip >= 0) {                    /* (v2.1, the owner's) a white key held + REC: that clip alone re-rolled, new
                                                  * patterns of its kind (kept with the patch; sixteen re-rolls and it's back) */
            uint8_t *x = &set.cur.ext[1 + held_clip / 2]; int sh = (held_clip & 1) * 4, v = (*x >> sh & 15) + 1;
            *x = (uint8_t)((*x & ~(15 << sh)) | (v & 15) << sh); changed(); ui.rec_t = 0;
            char t[16]; t[0] = 0; int_text(held_clip + 1, t); text_cat(t, " "); text_cat(t, CLIP_NAME[held_clip]);
            pop("CLIP RE-ROLLED", t, C_TXT); ui.pop_until = plat_ms() + 900u;
        }
        else if (btn >> B_SEL & 1u) { roll(ROLL_INSTRUMENT); ui.sel_used = 1; ui.rec_t = 0; }
        else if (home) { roll(ROLL_CABLES); ui.home_used = 1; ui.rec_t = 0; }
        else if (btn >> B_FX & 1u) { roll(ROLL_FX); ui.rec_t = 0; }   /* (FX held: the effects only) */
        else if (btn >> B_ENV & 1u) { roll(ROLL_ENV); ui.rec_t = 0; }   /* (ENV held: the envelopes and filter only) */
        else if (btn >> B_LFO & 1u) { roll(ROLL_LFOS); ui.rec_t = 0; }   /* (LFO held: the LFOs only) */
        else if (btn >> B_EDIT & 1u) { roll(ROLL_TIMBRES); ui.rec_t = 0; }   /* (EDIT held: the oscillators' sounds moved) */
        else if (btn >> B_SEQ & 1u) { roll(ROLL_SEQS); ui.rec_t = 0; }   /* (v2.9, the owner's: SEQ held: new sequencers, as REC held) */
        else { ui.rec_t = plat_ms(); ui.rec_used = 0; }
    }
    if (ui.rec_t && (btn >> B_REC & 1u) && !ui.rec_used && plat_ms() - ui.rec_t >= 900u) { roll(ROLL_SEQS); ui.rec_used = 1; }
    if (ui.rec_t && (up >> B_REC & 1u)) { if (!ui.rec_used) roll(ROLL_ALL); ui.rec_t = 0; }
    if (down >> B_SAVE & 1u) { if (home) { clear_changes(); ui.home_used = 1; ui.home_back = 1; } else save_patch(); }   /* (HOME held: CLEAR CHANGES) */
    if (down >> B_PLAY & 1u) play_toggle();
    for (int k = 0; k < 2; k++) {                /* OCT- / OCT+: the keys' octave; HOME held: back and forward through history */
        int bt = k ? B_OCTUP : B_OCTDN;
        ui.oct_held[k] = btn >> bt & 1u;
        if (down >> bt & 1u) { ui.oct_used[k] = 0; if (!home) ui.oct_tap = (uint8_t)(k + 1); if (home) { hist_step(k ? 1 : -1); ui.home_used = 1; ui.oct_used[k] = 1; } }
        if ((up >> bt & 1u) && !ui.oct_used[k]) {   /* (let go, not used to latch: the keys' octave, on the release; OCT+ alone
                                                  * with an effect latched lets it go, as Expectation Reality's) */
            if (k == 1 && ui.lat1) { ui.lat1 = 0; pop("PERFORM", "LET GO", C_TXT); ui.pop_until = plat_ms() + 700u; }
            else { ui.oct = clamp(ui.oct + (k ? 1 : -1), -2, 2); char o[6]; if (ui.oct > 0) { o[0] = '+'; int_text(ui.oct, o + 1); } else int_text(ui.oct, o); pop("KEYS' OCTAVE", o, C_TXT); ui.pop_until = plat_ms() + 700u; }
        }
    }
    keys_input(keys, home, (int)(btn >> B_SEL & 1u));
    for (int k = 0; k < 4; k++) {
        if ((d = enc(EN_K1 + k)) == 0) continue;
        turn(ui.page, k, (int)d, home);
        if (ui.page == PG_HOME && home) ui.home_used = 1;
    }
    if ((d = enc(EN_SELECT)) != 0 && home && ui.page == PG_HOME) {   /* (HOME held + SELECT, v2.4: VENN's and SIERPINSKI's ZOOM, the
                                                  * whole screen seen: the octaves put away till HOME's let go) */
        ui.home_used = ui.zooming = 1; ui.panel_until = ui.pop_until = 0;
        if (zoomable()) { set.zoom = (uint8_t)clamp((int)set.zoom + (int)d, 0, ZOOM_MAX); autosave_at = plat_ms() + AUTOSAVE_MS; ui.zoom_until = plat_ms() + 900u; }
        else { pop("ZOOM", "VENN, SIERPINSKI", C_TXT); ui.pop_until = plat_ms() + 1200u; }
        if (ann_on() && zoomable()) { char t[12]; t[0] = 0; zoom_text(t); say_text("ZOOM", t); }
        d = 0;
    }
    if (!home) ui.zooming = 0;
    if (home && ui.page == PG_HOME && !ui.zooming) { ui.panel_kind = 1; ui.panel_until = plat_ms() + 300u; }
    if (d != 0) { if (ui.page == PG_MATRIX) { ui.slot = ((ui.slot + (int)d) % NSLOT + NSLOT) % NSLOT; ui.last_knob = 0; ui.knob_at = plat_ms(); } else select_osc(ui.sel + (int)d); }
    if ((d = enc(EN_ALGO)) != 0) load_step((int)d);
    if ((d = enc(EN_PRESET)) != 0) {             /* the chosen oscillator's TYPE, from any page */
        int pg = ui.page, lk = ui.last_knob; uint32_t ka = ui.knob_at;
        ui.page = PG_OSC; turn(PG_OSC, 0, (int)d, 0); ui.page = pg;
        if (pg != PG_OSC) { ui.last_knob = lk; ui.knob_at = ka; char s[24]; ed_begin(); knob_text(PG_OSC, 0, s); cur_ = &set.cur; pop(SRC_NAME[ui.sel], s, OSC_C[ui.sel]); }
    }
    ui.btn = btn; ui.keys = keys;
    {   /* the lights: the page's button lit, the others that do something glowing; SAVE lit while unsaved; PLAY green */
        uint32_t used = 1u << B_SEL | 1u << B_REC | 1u << B_SAVE | 1u << B_OCTDN | 1u << B_OCTUP | 1u << B_PLAY;
        for (int pg = 0; pg < NPAGES; pg++) used |= 1u << PAGE_BTN[pg];
        uint32_t lit = (btn & used) | 1u << PAGE_BTN[ui.page] | (set_dirty ? 1u << B_SAVE : 0u) | (set.playing ? LED_PLAY_GREEN : 0u);
        uint32_t klit = keys;
        if (ui.lat1) { static const uint8_t BKL[11] = PLAT_BLACK_KEYS; if (BKL[ui.lat1 - 1] < NKEYS) klit |= 1u << BKL[ui.lat1 - 1]; }   /* (a
                                                  * latched effect's key stays lit, as on Expectation Reality) */
        if (eng.mx_now) { static const uint8_t BKL[11] = PLAT_BLACK_KEYS; for (int k = 0; k < 11; k++) if ((eng.mx_now >> k & 1u) && BKL[k] < NKEYS) klit |= 1u << BKL[k]; }   /* (v3.4: and
                                                  * one the MATRIX presses, as it's pressed) */
        {   static const uint8_t WKM[16] = PLAT_WHITE_KEYS;
            if (btn >> B_SEL & 1u) { for (int s = 0; s < NSRC; s++) klit = eng.mute[s] ? klit & ~(1u << WKM[s]) : klit | 1u << WKM[s]; }   /* (SEL held: the mutes) */
            else if (!home) {                    /* (v3.0, the owner's: the clip playing flashes (stopped: lit); what's coming is lit: the one
                                                  * picked, else ARRANGE's or a CHAIN's next, and all of a CHAIN's, playing or being picked) */
                const int now = eng.clip & 15, next = engine_clip_after(&eng) & 15, pick = wk_clip >= 0 && ch_n;
                if (pick || engine_chained(&eng)) {
                    const uint8_t *cl = pick ? ch_k : lk.chain; const int cn = pick ? ch_n : lk.nchain;
                    for (int i = 0; i < cn && i < NCHAIN; i++) if (WKM[cl[i] & 15] < NKEYS) klit |= 1u << WKM[cl[i] & 15];
                }
                if (WKM[next] < NKEYS) klit |= 1u << WKM[next];
                if (WKM[now] < NKEYS) { if ((set.playing || next != now) && (plat_ms() / 250u & 1u)) klit &= ~(1u << WKM[now]); else klit |= 1u << WKM[now]; }
            }
        }
#ifdef PLAT_HOST
        klit_now = klit; mx_seen |= eng.mx_now;
        {   static const uint8_t WKM[16] = PLAT_WHITE_KEYS; static uint32_t was, at[16];   /* (the tests': which are flashing) */
            for (int i = 0; i < 16; i++) { const uint32_t b = 1u << WKM[i]; if ((klit ^ was) & b & ~keys) { if (plat_ms() - at[i] < 300u) klit_flash |= 1u << i; at[i] = plat_ms(); } else if (plat_ms() - at[i] > 600u) klit_flash &= ~(1u << i); }
            was = klit; }
#endif
        plat_lights(lit, klit, used | LED_PLAY_GREEN, 0x7FFFFFFu, 1);
    }
}

void app_overload(void) { engine_overload(&eng); }
void app_input_only(void) { input(); }

/* ------------------------------------------------------------------ the view: a matrix of coloured lines
 * A grid of cells, each holding a shape drawn in lines that morphs between a circle and a square (and a diamond, the
 * square turned), joined to its neighbours by lines: an interconnected lattice. The oscillators' notes split cells
 * into four smaller ones (and those again: a fractal), which merge back as the sound dies away; each shape swells
 * past its cell's edge with its oscillator's sound, so they overlap and fill the gaps; every so often (VISUALS'
 * SPEED) a cell mutates into another shape. REC lays the grid out anew. STYLE PATCH draws the patch instead: the four
 * oscillators and the filter, the cables between them */
#define HEAD_H 30
static int full_now(void) { return ui.page == PG_HOME; }
#define VIEW_Y (full_now() ? 0 : HEAD_H)
#define VIEW_H (240 - VIEW_Y)
#define PANEL_H 110
#define PANEL_TOP (VIEW_H - PANEL_H)
#define VG 4                             /* the grid's cells across */
typedef struct {
    uint8_t osc;                         /* whose colour */
    float m, m_t;                        /* its shape: 0 circle .. 1 square, and where it's going */
    float rot, rot_t;                    /* turned: 0 .. 1 a quarter turn (a square to a diamond) */
    float split[4];                      /* each quarter's subdivision, 0 none .. 1 split (falling back as the sound dies) */
    float glow;
} VCell;
static VCell vg[VG][VG];
static uint32_t jrng = 0x2545F491u;
static uint32_t jr(void) { jrng ^= jrng << 13; jrng ^= jrng >> 17; jrng ^= jrng << 5; return jrng; }
static float jf(void) { return (float)(jr() % 10000u) * 0.0001f; }

static uint16_t dim(uint16_t c, float k)
{
    if (k >= 1) return c;
    if (k <= 0) return C_BLACK;
    uint32_t r = (c >> 11) & 31u, g = (c >> 5) & 63u, b = c & 31u;
    return (uint16_t)(((uint32_t)((float)r * k) << 11) | ((uint32_t)((float)g * k) << 5) | (uint32_t)((float)b * k));
}

static void venn_deal(void); static void sierp_deal(void);
static float vis_z; static int view_top;   /* (the strip being drawn) */
static void venn_step(float dt, float sp); static void sierp_step(float dt, float sp);
static float vn_p[NSRC];
static void vis_deal(void)
{
    venn_deal(); sierp_deal();
    for (int y = 0; y < VG; y++)
        for (int x = 0; x < VG; x++) {
            VCell *c = &vg[y][x];
            c->osc = (uint8_t)((x + y * 3 + (int)(jr() % 4u)) % NSRC);
            c->m = c->m_t = jf(); c->rot = c->rot_t = jr() % 3u ? 0.0f : 0.5f;
            for (int q = 0; q < 4; q++) c->split[q] = 0;
            c->glow = 0;
        }
}

static void sierp_note(const UiNote *u);
static void vis_note(const UiNote *u)
{
    if (VIS == 1) vn_p[u->src % NSRC] = fm_minf(1.0f, vn_p[u->src % NSRC] + 0.4f + 0.6f * (float)u->vel / 127.0f);
    if (VIS == 2) sierp_note(u);
    VCell *c = &vg[jr() % VG][jr() % VG];
    c->osc = u->src % NSRC;
    c->split[jr() % 4u] = 0.6f + 0.4f * (float)u->vel / 127.0f;   /* a quarter split: the fractal */
    c->glow = fm_maxf(c->glow, (float)u->vel / 127.0f);
    if (jr() % 3u == 0) c->m_t = jf();           /* a note now and then pushes the shape somewhere new */
}

static void vis_step(float dt)
{
    uint32_t head = eng.uiq_head;
    if (head - ui.uiq_tail > UI_Q) ui.uiq_tail = head - UI_Q;
    while (ui.uiq_tail != head) { UiNote u = eng.uiq[ui.uiq_tail % UI_Q]; ui.uiq_tail++; if (set.playing) vis_note(&u); }
    float sp = 0.2f + (float)set.speed * 0.02f;  /* SPEED: how fast it all mutates */
    vis_z += (zoom_oct() - vis_z) * clamp01(dt * 6.0f); if (fm_fabsf(zoom_oct() - vis_z) < 0.002f) vis_z = zoom_oct();   /* (ZOOM: glided to) */
    venn_step(dt, sp); sierp_step(dt, sp);
    float fall = fm_expf(-dt * (1.2f + 0.6f * sp));
    for (int y = 0; y < VG; y++)
        for (int x = 0; x < VG; x++) {
            VCell *c = &vg[y][x];
            if (jf() < dt * 0.08f * sp) c->m_t = jf();        /* mutating: circle, square, between */
            if (jf() < dt * 0.04f * sp) c->rot_t = c->rot_t > 0.25f ? 0.0f : 0.5f;   /* turned to a diamond and back */
            c->m += (c->m_t - c->m) * clamp01(dt * 1.5f * sp);
            c->rot += (c->rot_t - c->rot) * clamp01(dt * 1.2f * sp);
            for (int q = 0; q < 4; q++) c->split[q] *= fall;
            c->glow *= fm_expf(-dt * 2.5f);
        }
}

/* a shape in lines: a circle (m 0) to a square (m 1), turned by rot (0..0.5: a square to a diamond), radius r; its edge
 * the wave w (an oscillator's, as it sounds: cyc cycles round it, amt deep), or plain (w NULL) */
static void shape_w(int cx, int cy, float r, float m, float rot, uint16_t col, const int8_t *w, float amt, int cyc)
{
    if (r < 1.5f) return;
    if (cy + (int)r + 2 + cv_oy < cv_y0 || cy - (int)r - 2 + cv_oy >= cv_y1) return;   /* (outside this band: nothing) */
    int px = 0, py = 0;
    const int N = !w ? (r > 18.0f ? 20 : 12) : r > 18.0f ? 16 * cyc + 16 : r > 9.0f ? 12 * cyc + 8 : 8 * cyc + 4;
    if (w) r *= 1.0f - 0.5f * amt;           /* (the wave round a slightly smaller shape, so it swells no further out) */
    const float wk = amt * r * (1.0f / 80.0f);
    for (int k = 0; k <= N; k++) {
        float a = (float)k / (float)N, c = sine_c(a + 0.25f), s = sine_c(a);
        float mx = fm_maxf(fm_fabsf(c), fm_fabsf(s)), sq = 1.0f / (mx > 0.01f ? mx : 0.01f);
        float rr = r * (1.0f + (sq - 1.0f) * m);   /* (the square's corners reached as m comes to 1) */
        if (w) rr += wk * (float)w[(k == N ? 0 : (k * cyc * WAVE_N) / N) & (WAVE_N - 1)];   /* (the edge: the wave) */
        float ra = a + rot * 0.25f, cx2 = sine_c(ra + 0.25f), sy2 = sine_c(ra);
        int x = cx + (int)(rr * cx2), y = cy + (int)(rr * sy2);
        if (k) cv_line(px, py, x, y, col);
        px = x; py = y;
    }
}

static void shape(int cx, int cy, float r, float m, float rot, uint16_t col) { shape_w(cx, cy, r, m, rot, col, 0, 0.0f, 1); }

static void draw_cell(int x0, int y0, int sz, const VCell *c, float lvl, float br, int depth)
{
    int cx = x0 + sz / 2, cy = y0 + sz / 2;
    uint16_t col = dim(OSC_C[c->osc % NSRC], br * (0.45f + 0.55f * clamp01(lvl + c->glow)));
    float r = (float)sz * (0.3f + 0.28f * clamp01(lvl * 1.5f + c->glow));   /* (past half a cell: overlapping) */
    /* its edge its oscillator's wave, rippling deeper as it sounds (two cycles round a big shape, one round a small) */
    shape_w(cx, cy, r, c->m, c->rot, col, eng.wave[c->osc % NSRC], 0.08f + 0.2f * clamp01(lvl * 2.0f + c->glow), depth ? 2 : 3);
    if (depth >= 2) return;
    for (int q = 0; q < 4; q++) {
        if (c->split[q] < 0.3f) continue;
        int h = sz / 2, qx = x0 + (q & 1) * h, qy = y0 + (q >> 1) * h;
        VCell sub = *c; sub.m = 1.0f - c->m; sub.rot = c->rot + 0.25f * c->split[q];   /* (the children the parent's opposite) */
        sub.split[0] = sub.split[3] = depth == 0 ? c->split[q] * 0.7f : 0.0f; sub.split[1] = sub.split[2] = 0;
        cv_line(cx, cy, qx + h / 2, qy + h / 2, dim(col, 0.6f));   /* (the fractal's links: parent to child) */
        draw_cell(qx, qy, h, &sub, lvl * c->split[q], br, depth + 1);
    }
}

static void draw_matrix(int bx, int by, int bw, int bh)
{
    int sz = (bw < bh ? bw : bh) / VG, ox = bx + (bw - sz * VG) / 2, oy = by + (bh - sz * VG) / 2;
    float br = 0.35f + 0.65f * (float)set.bright * 0.01f;
    /* the lattice: each cell's middle joined to its neighbours', in the colour of the one it leaves */
    for (int y = 0; y < VG; y++)
        for (int x = 0; x < VG; x++) {
            const VCell *c = &vg[y][x];
            int cx = ox + x * sz + sz / 2, cy = oy + y * sz + sz / 2;
            uint16_t lc = dim(OSC_C[c->osc % NSRC], br * (0.18f + 0.4f * eng.env_s[c->osc % NSRC]));
            if (x + 1 < VG) cv_line(cx, cy, cx + sz, cy, lc);
            if (y + 1 < VG) cv_line(cx, cy, cx, cy + sz, lc);
            if (x + 1 < VG && y + 1 < VG && ((x + y) & 1)) cv_line(cx, cy, cx + sz, cy + sz, dim(lc, 0.6f));
        }
    for (int y = 0; y < VG; y++)
        for (int x = 0; x < VG; x++) {
            const VCell *c = &vg[y][x];
            draw_cell(ox + x * sz, oy + y * sz, sz, c, eng.meter[c->osc % NSRC], br, 0);
        }
}

/* soft edges (v2.5): a colour in eight strengths, each as it goes on black (most of the screen) and to be added to what's
 * there; a line or a circle's edge shared between the pixels it passes between, so a slow move glides, never steps */
static struct { uint16_t c, on[8]; uint32_t add[8]; } sfe;
static void soft_set(uint16_t c)
{
    if (c == sfe.c && sfe.on[7]) return;
    sfe.c = c;
    const uint32_t rb = c & 0xF81Fu, g = c & 0x07E0u;
    for (uint32_t k = 0; k < 8; k++) { const uint32_t a = (rb * (k + 1u) >> 3 & 0xF81Fu), b = (g * (k + 1u) >> 3 & 0x07E0u); sfe.on[k] = swap16(a | b); sfe.add[k] = a | b << 16; }
}
static inline uint32_t add565(uint32_t c, uint32_t add);
static inline void soft_px(uint16_t *q, int k) { *q = *q ? swap16(add565(swap16(*q), sfe.add[k])) : sfe.on[k]; }
/* a line: only the part of it in this band and on the screen, so one off the screen costs nothing, and the same pixels
 * whichever band it's drawn from (x, y in pixels) */
static void line_soft(float x0, float y0, float x1, float y1)
{
    const float ya = (float)(cv_y0 - cv_oy) - 1.0f, yb = (float)(cv_y1 - cv_oy);
    if ((y0 < ya && y1 < ya) || (y0 > yb && y1 > yb) || (x0 < -1.0f && x1 < -1.0f) || (x0 > 240.0f && x1 > 240.0f)) return;
    const float dx = x1 - x0, dy = y1 - y0;
    if (fm_fabsf(dx) >= fm_fabsf(dy)) {          /* (nearer level: two pixels a column) */
        if (dx < 0.0f) { float t = x0; x0 = x1; x1 = t; t = y0; y0 = y1; y1 = t; }
        const float k = x1 - x0 > 0.01f ? (y1 - y0) / (x1 - x0) : 0.0f;
        float lo = fm_maxf(x0, 0.0f), hi = fm_minf(x1, 239.0f);
        if (fm_fabsf(k) > 0.001f) { float a = x0 + (ya - y0) / k, b = x0 + (yb + 1.0f - y0) / k; lo = fm_maxf(lo, fm_minf(a, b)); hi = fm_minf(hi, fm_maxf(a, b)); }
        const int32_t ks = (int32_t)(k * 65536.0f); const int xa = (int)lo, xb = (int)hi;
        int32_t y = (int32_t)((y0 + k * ((float)xa - x0)) * 65536.0f) + (cv_oy << 16);
        uint16_t *px = cv_px + xa;
        for (int x = xa; x <= xb; x++, y += ks, px++) {
            const int r = y >> 16, f = (int)(y >> 13 & 7);
            if (r >= cv_y0 && r < cv_y1) soft_px(px + r * 240, 7 - f);
            if (f && r + 1 >= cv_y0 && r + 1 < cv_y1) soft_px(px + (r + 1) * 240, f - 1);
        }
    } else {                                     /* (nearer upright: two a row) */
        if (dy < 0.0f) { float t = x0; x0 = x1; x1 = t; t = y0; y0 = y1; y1 = t; }
        const float k = (x1 - x0) / (y1 - y0);
        const int a = (int)fm_maxf(y0, ya + 1.0f), b = (int)fm_minf(y1, yb - 1.0f);
        const int32_t ks = (int32_t)(k * 65536.0f); int32_t x = (int32_t)((x0 + k * ((float)a - y0)) * 65536.0f);
        uint16_t *row = cv_px + (a + cv_oy) * 240;
        for (int y = a; y <= b; y++, x += ks, row += 240) {
            const int q = x >> 16, f = (int)(x >> 13 & 7);
            if ((unsigned)q < 240u) soft_px(row + q, 7 - f);
            if (f && (unsigned)(q + 1) < 240u) soft_px(row + q + 1, f - 1);
        }
    }
}
/* a circle's edge, by each pixel's distance from it */
static void ring_soft(float cx, float cy, float r, uint16_t c)
{
    if (r < 1.5f || !c) return;
    soft_set(c);
    int y0 = (int)(cy - r) - 1, y1 = (int)(cy + r) + 1;
    if (y0 + cv_oy < cv_y0) y0 = cv_y0 - cv_oy;
    if (y1 + cv_oy >= cv_y1) y1 = cv_y1 - cv_oy - 1;
    const float ro = (r + 1.0f) * (r + 1.0f), ri = (r - 1.0f) * (r - 1.0f), r2 = r * r, k = 4.0f / r;   /* (8 strengths over a pixel: 8 / 2r) */
    for (int y = y0; y <= y1; y++) {
        const float d = (float)y - cy, d2 = d * d, ho = ro - d2, hi = ri - d2;
        if (ho <= 0.0f) continue;
        const float xo = fm_sqrtf(ho), xi = hi > 0.0f ? fm_sqrtf(hi) : -1.0f;
        uint16_t *row = cv_px + (y + cv_oy) * 240;
        for (int side = 0; side < (xi < 0.0f ? 1 : 2); side++) {
            int a = (int)(xi < 0.0f || !side ? cx - xo : cx + xi) + 1, b = (int)(xi < 0.0f || side ? cx + xo : cx - xi + 1.0f);
            if (a < 0) a = 0;
            if (b > 239) b = 239;
            for (int x = a; x <= b; x++) { const float e = (float)x - cx; const int v = 7 - (int)fm_fabsf((e * e + d2 - r2) * k); if (v >= 0) soft_px(row + x, v); }
        }
    }
}
/* STYLE PATCH (and always on the MATRIX page): the whole of it (v2.4, the owner's; before, the oscillators alone): the six
 * LFOs along the top, a sequencer either side, the four oscillators round the filter, the envelope and the mix, the
 * output's effects along the bottom in the order the sound goes through them; every cable, LFO, lane, send and
 * sequencer's notes a line from where it comes to where it goes, in its source's colour, brighter as it moves; the chosen
 * slot white */
enum { ND_F = NSRC, ND_ENV, ND_MIX, ND_SEQ, ND_LFO = ND_SEQ + NSEQ, ND_FX = ND_LFO + NLFO, ND_SHIFT = ND_FX, ND_CHOR, ND_LOFI, ND_REV, ND_ECHO, ND_COMP, ND_WIDE, ND_KEYS, NNODE };
static const char *const FXN[ND_KEYS - ND_FX] = { "SHFT", "CHOR", "LOFI", "REV", "ECHO", "CMP", "WID" };
#define C_SEQN RGB(255, 170, 70)
#define C_LFON RGB(120, 150, 215)
static int nd_x[NNODE], nd_y[NNODE];
static int node_of(int to)                   /* where a destination is */
{
    if (to < DST_LP) return to / NKINDS;
    if (to >= DST_EXC && to < DST_RVS) return (to - DST_EXC) % NSRC;
    if (to >= DST_KEY) return ND_KEYS;
    if (to >= DST_RVS) return (to < DST_ECS || to == DST_RDEC || to == DST_RTONE) ? ND_REV : ND_ECHO;
    if (to >= DST_PAN && to < DST_PAN + 2 * NSRC) return (to - DST_PAN) % NSRC;
    switch (to) {
    case DST_LP: case DST_HP: case DST_RESO: case DST_SQUELCH: return ND_F;
    case DST_DECAY: case DST_FDECAY: case DST_ATTACK: case DST_FATTACK: return ND_ENV;
    case DST_CHORUS: return ND_CHOR;
    case DST_LOFI: case DST_LTYPE: return ND_LOFI;
    case DST_SHIFT: case DST_SHMIX: return ND_SHIFT;
    case DST_WIDTH: return ND_WIDE;
    case DST_COMP: return ND_COMP;
    case DST_GATE1: case DST_BUSY1: case DST_RATE1: case DST_ACC1: return ND_SEQ;
    case DST_GATE1 + 1: case DST_BUSY1 + 1: case DST_RATE1 + 1: case DST_ACC1 + 1: return ND_SEQ + 1;
    default: return ND_MIX;                      /* (TANGLE, SWING, VECTOR X and Y) */
    }
}
/* a cable sagging under its weight: a curve, its middle lowered by sag; two = twice as thick */
static void cable(int a, int b, int sag, uint16_t c, int two)
{
    const float x0 = (float)nd_x[a], y0 = (float)nd_y[a], x1 = (float)nd_x[b], y1 = (float)nd_y[b];
    const float mx = (x0 + x1) * 0.5f, my = (y0 + y1) * 0.5f + (float)sag;
    if (fm_minf(y0, fm_minf(y1, my)) + (float)cv_oy > (float)cv_y1 || fm_maxf(y0, fm_maxf(y1, my)) + (float)cv_oy < (float)cv_y0 - 1.0f) return;   /* (none of it in this band) */
    float px = x0, py = y0; soft_set(c);
    for (int k = 1; k <= 10; k++) {
        const float t = (float)k * 0.1f, u = 1.0f - t, x = u * u * x0 + 2.0f * u * t * mx + t * t * x1, y = u * u * y0 + 2.0f * u * t * my + t * t * y1;
        line_soft(px, py, x, y); if (two) line_soft(px, py + 1.0f, x, y + 1.0f);
        px = x; py = y;
    }
}
static void node_label(int n, const char *t, uint16_t c, int box)   /* (its name, on black, so the cables end at it) */
{
    const int w = text_w(&FONT_T, t), y = nd_y[n] - 6; int x = nd_x[n] - w / 2; if (x + w + 3 > 239) x = 236 - w;   /* (GATE's box whole) */
    if (y + 14 + cv_oy < cv_y0 || y - 2 + cv_oy >= cv_y1) return;
    cv_rect(x - 3, y - 1, w + 6, 14, C_BLACK);
    if (box) { cv_rect(x - 3, y - 1, w + 6, 1, c); cv_rect(x - 3, y + 12, w + 6, 1, c); cv_rect(x - 3, y - 1, 1, 14, c); cv_rect(x + w + 2, y - 1, 1, 14, c); }
    cv_text(x, y, &FONT_T, t, c);
}
static void draw_patch(int bx, int by, int bw, int bh)
{
    const Patch *p = &CUR; const float br = 0.35f + 0.65f * (float)set.bright * 0.01f;
    const int r = (bh < bw ? bh : bw) / 11, sag = bh / 12, slot = ui.page == PG_MATRIX ? ui.slot : -1;
    static const uint8_t PX[ND_LFO] = { 29, 71, 29, 71, 50, 50, 50, 5, 95 }, PY[ND_LFO] = { 33, 33, 66, 66, 50, 29, 72, 50, 50 };   /* (per cent) */
    for (int i = 0; i < ND_LFO; i++) { nd_x[i] = bx + PX[i] * bw / 100; nd_y[i] = by + PY[i] * bh / 100; }
    for (int i = 0; i < NLFO; i++) { nd_x[ND_LFO + i] = bx + (2 * i + 1) * bw / (2 * NLFO); nd_y[ND_LFO + i] = by + 7; }
    {   int tw = 0, at = bx;                     /* (the effects along the bottom, the gaps between their boxes even: v3.4, they ran into each other) */
        for (int i = ND_FX; i < ND_KEYS; i++) tw += text_w(&FONT_T, FXN[i - ND_FX]) + 6;
        for (int i = ND_FX; i < ND_KEYS; i++) { const int w = text_w(&FONT_T, FXN[i - ND_FX]) + 6; nd_x[i] = at + w / 2; nd_y[i] = by + bh - 8; at += w; if (i < ND_KEYS - 1) { const int g = (bw - tw) / (ND_KEYS - ND_FX - 1); at += g > 0 ? g : 0; } }
    }
    nd_x[ND_KEYS] = bx + 93 * bw / 100; nd_y[ND_KEYS] = by + 74 * bh / 100;   /* (v3.4: the black keys, where anything's patched to one) */
    uint32_t used = 0;                           /* (the nodes something's patched to or from) */
    /* the sends, faint, brighter as their oscillator sounds */
    for (int s = 0; s < NSRC; s++) for (int k = 0; k < 2; k++) {
        const int v = k ? p->s[s].esend : p->s[s].rsend; if (!v) continue;
        cable(s, k ? ND_ECHO : ND_REV, sag / 2, dim(OSC_C[s], br * (float)v * 0.01f * (0.25f + 0.6f * clamp01(eng.env_s[s]))), 0); used |= 1u << (k ? ND_ECHO : ND_REV);
    }
    /* each sequencer's notes to its two oscillators, lit as they play */
    for (int q = 0; q < NSEQ; q++) for (int k = 0; k < 2; k++) {
        const int s = p->q[q].to[k] % NSRC; if (k && s == p->q[q].to[0] % NSRC) continue;
        cable(ND_SEQ + q, s, -sag / 2, dim(C_SEQN, br * (0.25f + 0.65f * clamp01(eng.env_s[s]))), 0);
    }
    for (int q = 0; q < NSEQ; q++) {             /* the lanes */
        const SeqP *sq = &p->q[q]; const int sel = slot == NCAB + NLFO + q; if (!sq->lane_amt && !sel) continue;
        const int n = node_of(sq->lane_to); if (n == ND_SEQ + q) { used |= 1u << n; continue; }
        cable(ND_SEQ + q, n, sag, sel ? C_WHITE : dim(C_SEQN, br * (0.3f + 0.5f * (float)sq->lane_amt * 0.01f)), sel); used |= 1u << n;
    }
    for (int i = 0; i < NLFO; i++) {             /* the LFOs, brighter the further each is from its middle */
        const LfoP *l = &p->l[i]; const int sel = slot == NCAB + i; if (!l->depth && !sel) continue;
        const int n = node_of(l->to); used |= 1u << n | 1u << (ND_LFO + i);
        cable(ND_LFO + i, n, sag / 2 + (i & 1) * 4, sel ? C_WHITE : dim(C_LFON, br * (0.25f + (0.25f + 0.5f * (float)l->depth * 0.01f) * clamp01(fm_fabsf(eng.lfo_now[i])))), sel);
    }
    int loops[NSRC] = { 0, 0, 0, 0 };
    for (int i = 0; i < NCAB; i++) {             /* the cables */
        const Cable *c = pcab_c(p, i);
        if (!c->on) continue;
        const int a = c->from < NSRC ? c->from : ND_SEQ + (c->from - NSRC) % NSEQ, b = node_of(c->to), sel = slot == i;
        const float lv = c->from < NSRC ? clamp01(eng.cab_lvl[i]) : (float)c->amt * 0.01f;
        const uint16_t col = sel ? C_WHITE : dim(c->from < NSRC ? OSC_C[c->from] : C_SEQN, br * (0.3f + 0.7f * lv));
        used |= 1u << b;
        if (a == b) { if (a < NSRC) { const int o = loops[a]++; shape(nd_x[a], nd_y[a] - r - 3 - 2 * o, (float)r * 0.45f + 2.0f * (float)o, 0.0f, 0.0f, col); } continue; }   /* (into itself: a loop) */
        cable(a, b, sag + (i % 3) * 5, col, sel);
    }
    if (p->algo && p->algo < NUM_ALGOS)          /* ALGORITHM's links: straight and taut (a DX's wiring, not a cable) */
        for (int c = 0; c < NSRC; c++) for (int m = 0; m < NSRC; m++) if (ALGO_MODS[p->algo][c] >> m & 1u) cable(m, c, 0, dim(OSC_C[m], br * 0.8f), 1);
    for (int i = 0; i <= ND_F; i++) {            /* the oscillators, each ringed by its wave, and the filter */
        const int x = nd_x[i], y = nd_y[i];
        uint16_t col = i < NSRC ? dim(OSC_C[i], br * (p->s[i].level ? 1.0f : 0.45f)) : dim(C_TXT, br);
        if (r <= 14) { node_label(i, i < NSRC ? SRC_NAME[i] : "F", i < NSRC ? dim(col, 0.6f + 0.4f * clamp01(eng.meter[i] * 2.0f)) : col, 1); continue; }   /* (v3.4: on the MATRIX page too small to
                                                  * ring: its letter in a box as the others, not under its own wave and its cables) */
        float rr = (float)r * (i < NSRC ? 1.0f + 0.4f * eng.meter[i] : 0.7f + 0.4f * eng.env_s[0]);
        if (i < NSRC) shape_w(x, y, rr, 0.0f, 0.0f, col, eng.wave[i], 0.3f, 1);
        else shape(x, y, rr, 1.0f, 0.5f, col);
        const char *t = i < NSRC ? SRC_NAME[i] : "F";
        const int tw = text_w(&FONT_B, t); cv_rect(x - tw / 2 - 2, y - 7, tw + 3, 15, C_BLACK);
        if (y - 6 + cv_oy >= cv_y0 - 12 && y - 6 + cv_oy < cv_y1) cv_text(x - tw / 2, y - 7, &FONT_B, t, col);
        if (i < NSRC && r > 14) { const char *tn = TYPE_SHORT[p->s[i].type % NUM_TYPES]; cv_text(x - text_w(&FONT_XS, tn) / 2, y + (int)rr + 2, &FONT_XS, tn, dim(col, 0.8f)); }
    }
    if (used >> ND_ENV & 1u) node_label(ND_ENV, "ENV", dim(C_TXT, br * 0.8f), 1);
    if (used >> ND_MIX & 1u) node_label(ND_MIX, "MIX", dim(C_TXT, br * 0.8f), 1);
    for (int q = 0; q < NSEQ; q++) node_label(ND_SEQ + q, p->ext[0] & EXT_WEB ? (q ? "GATE" : "CLK") : q ? "S2" : "S1", dim(C_SEQN, br), 1);
    for (int i = 0; i < NLFO; i++) { char t[6] = "L1"; t[1] = (char)('1' + i); node_label(ND_LFO + i, t, dim(C_LFON, br * (used >> (ND_LFO + i) & 1u ? 1.0f : 0.35f)), 1); }
    if (used >> ND_KEYS & 1u) node_label(ND_KEYS, "KEYS", eng.mx_now ? C_WHITE : dim(C_TXT, br * 0.6f), 1);
    {   const int on[ND_KEYS - ND_FX] = { p->shmix > 0, p->drive > 0, p->lofi > 0, 0, 0, p->comp > 0, 0 };
        for (int i = ND_FX; i < ND_KEYS; i++) node_label(i, FXN[i - ND_FX], dim(C_TXT, br * (used >> i & 1u ? 1.0f : on[i - ND_FX] ? 0.65f : 0.3f)), 1);
    }
}

/* ------------------------------------------------------------------ STYLE VENN and SIERPINSKI (v2.1, the owner's)
 * VENN: a fan of eight translucent circles round the middle, two for each oscillator in its colour, the two rings of
 * them turning against each other; each swells with its oscillator's sound and is pushed out by its notes, so they
 * overlap, part and blend (where they cross their colours add, brighter). SIERPINSKI: the triangle of triangles, its
 * recursion going deeper as the music gets busier and louder and shallower as it calms, turning slowly and breathing;
 * each note lights a path down into it in its oscillator's colour. Both follow SPEED and BRIGHT, and REC deals them anew */
static float vn_rot, vn_ph[8], vn_cam, sp_rot, sp_fine = 12.0f, sp_zoom;
/* vis_z: ZOOM (v2.4) as it is now, in octaves: gliding to the knob's (above) */
/* SIERPINSKI's place in the endless triangle, as a path of corners (0..2): SP_UP above the whole one seen at x1 (where
 * it's been), then the corner it's diving to and the ones after (where it's going: ZOOM looks at the point they lead to) */
#define SP_UP 4
#define SP_PATH 24
static uint8_t sp_path[SP_PATH], sp_col0;   /* (sp_col0: the top one's colour) */
/* the triangles notes have lit: the corners down to each from the top of the path, two bits each */
#define SP_LIT 24
static struct { uint32_t way; float g; uint8_t n, src; } sp_lit[SP_LIT]; static int sp_lit_at;
static int sp_levels = 3;                /* (the levels seen at the moment, from the whole one: a note's path goes that deep) */

/* (a colour's channels spread apart in a word, its green in the top half, so one addition adds all three, and each
 * overflow saturates its own channel: a pixel's colour plus another's in a dozen operations) */
static uint32_t spread565(uint16_t col, float a)
{
    uint32_t r = (uint32_t)((float)((col >> 11) & 31u) * a), g = (uint32_t)((float)((col >> 5) & 63u) * a), b = (uint32_t)((float)(col & 31u) * a);
    return r << 11 | b | g << 21;
}
static inline uint32_t add565(uint32_t c, uint32_t add)
{
    uint32_t s = ((c & 0xF81Fu) | (c & 0x07E0u) << 16) + add;
    uint32_t mrb = s & (1u << 16 | 1u << 5), mg = s & 1u << 27;   /* (the three channels' overflow bits) */
    s |= (mrb - (mrb >> 5)) | (mg - (mg >> 6));
    return (s & 0xF81Fu) | (s >> 16 & 0x07E0u);
}

/* a stretch of a row with a colour added (most of it one flat colour after another: each worked out once) */
static void add_span(uint16_t *row, int xa, int xb, uint32_t add)
{
    if (xa > xb) return;
    uint16_t was = (uint16_t)~(unsigned)row[xa], now = 0;
    for (int x = xa; x <= xb; x++) { const uint16_t c = row[x]; if (c != was) { was = c; now = swap16(add565(swap16(c), add)); } row[x] = now; }
}

/* a disc added to the canvas (each pixel's colour plus the disc's, clipped: overlaps blend brighter), row by row */
static void disc_add(float cx, float cy, float r, uint16_t col, float a)
{
    if (r < 1.0f || a <= 0.0f) return;
    int y0 = (int)(cy - r), y1 = (int)(cy + r) + 1;
    if (y0 + cv_oy < cv_y0) y0 = cv_y0 - cv_oy;
    if (y1 + cv_oy >= cv_y1) y1 = cv_y1 - cv_oy - 1;
    const uint32_t add = spread565(col, a);
    if (!add) return;
    const float r2 = r * r;
    for (int y = y0; y <= y1; y++) {
        float dy = (float)y - cy, h2 = r2 - dy * dy;
        if (h2 <= 0.0f) continue;
        const float hw = fm_sqrtf(h2); int xa = (int)(cx - hw + 1.0f), xb = (int)(cx + hw);
        if (xa < 0) xa = 0;
        if (xb >= (int)cv_w) xb = (int)cv_w - 1;
        uint16_t *row = cv_px + (uint32_t)(y + cv_oy) * cv_w;
        add_span(row, xa, xb, add);
    }
}

static void venn_deal(void) { vn_rot = jf(); vn_cam = jf(); for (int k = 0; k < 8; k++) vn_ph[k] = jf(); for (int s = 0; s < NSRC; s++) vn_p[s] = 0; }

static void venn_step(float dt, float sp)
{
    vn_rot += dt * 0.025f * sp;
    if (vn_rot >= 1.0f) vn_rot -= 1.0f;
    vn_cam -= dt * 0.014f * sp; if (vn_cam < 0.0f) vn_cam += 1.0f;
    for (int k = 0; k < 8; k++) { vn_ph[k] += dt * (0.05f + 0.013f * (float)k) * sp; if (vn_ph[k] >= 1.0f) vn_ph[k] -= 1.0f; }
    for (int s = 0; s < NSRC; s++) vn_p[s] *= fm_expf(-dt * 2.2f);
}

static int in_band(float y, float r) { return y + r + 2.0f + (float)cv_oy >= (float)cv_y0 && y - r - 2.0f + (float)cv_oy < (float)cv_y1; }
static void draw_venn(int bx, int by, int bw, int bh)
{
    float br = 0.35f + 0.65f * (float)set.bright * 0.01f;
    /* ZOOM: everything larger, looking not at the middle (where they all just overlap) but at a point out where the edges
     * cross, going slowly round against the inner ring, so crescents and lenses keep passing */
    const float z = fm_exp2f(vis_z), w = clamp01(vis_z);
    float m = (float)(bw < bh ? bw : bh) * 0.5f;
    const float fx = m * z * w * 0.45f;
    const float cx = (float)(bx + bw / 2) - fx * sine_c(vn_cam + 0.25f), cy = (float)(by + bh / 2) - fx * sine_c(vn_cam);
    m *= z;
    for (int k = 0; k < 8; k++) {
        int s = k % NSRC, outer = k >= NSRC;
        float lv = clamp01(eng.meter[s] * 1.4f), en = eng.env_s[s], pu = vn_p[s];
        int heard = CUR.s[s].level != 0;
        /* (the inner ring turning one way, the outer the other; each circle wandering a little round its place) */
        float a = (float)(k % NSRC) / (float)NSRC + (outer ? 0.125f - vn_rot : vn_rot) + 0.03f * sine_c(vn_ph[k]);
        float d = m * (0.28f + 0.08f * en + 0.14f * pu + 0.05f * sine_c(vn_ph[k] * 2.0f + 0.25f));   /* (one ring, a rosette: the
                                                  * two sets passing through each other as they turn) */
        float r = m * (0.38f + 0.1f * lv + 0.06f * pu);   /* (each reaching past the middle: all of them meeting there) */
        const float x = cx + d * sine_c(a + 0.25f), y = cy + d * sine_c(a);
        float al = br * (heard ? 0.2f + 0.3f * lv + 0.25f * pu : 0.07f), ed = br * (heard ? 0.35f + 0.5f * lv : 0.15f);
        if (!outer) disc_add(x, y, r, OSC_C[s], al);   /* (the four filled, blending; the other four their echoes in line) */
        ring_soft(x, y, r, dim(OSC_C[s], fm_minf(1.0f, ed * 1.1f)));   /* (its edge, drawn) */
        /* closer in, each holds a fan of its own, and each of those another: the whole again, smaller, turning the other way */
        if (w <= 0.0f || x + r < 0.0f || x - r > 239.0f || !in_band(y, r)) continue;
        for (int q = 0; q < NSRC; q++) {
            float a1 = (float)q / (float)NSRC - 2.0f * a + 0.05f * sine_c(vn_ph[(k + q) & 7]), r1 = r * (0.4f + 0.06f * eng.env_s[q]);
            const float x1 = x + r * 0.42f * sine_c(a1 + 0.25f), y1 = y + r * 0.42f * sine_c(a1);
            if (x1 + r1 < 0.0f || x1 - r1 > 239.0f || !in_band(y1, r1)) continue;
            ring_soft(x1, y1, r1, dim(OSC_C[q], fm_minf(0.7f, ed) * 0.75f * w));
            const float w2 = clamp01(vis_z - 1.0f); if (w2 <= 0.0f || outer) continue;
            for (int t = 0; t < NSRC; t++) {
                float a2 = (float)t / (float)NSRC + 3.0f * a; const float x2 = x1 + r1 * 0.42f * sine_c(a2 + 0.25f), y2 = y1 + r1 * 0.42f * sine_c(a2);
                if (in_band(y2, r1 * 0.42f)) ring_soft(x2, y2, r1 * 0.42f, dim(OSC_C[t], fm_minf(0.7f, ed) * 0.5f * w2));
            }
        }
    }
}

static uint8_t sp_next(int i)                /* (a corner at random, never the same three times running) */
{
    int c = (int)(jr() % 3u);
    if (i >= 2 && sp_path[i - 1] == c && sp_path[i - 2] == c) c = (c + 1 + (int)(jr() & 1u)) % 3;
    return (uint8_t)c;
}
static void sierp_deal(void)
{
    sp_rot = jf(); sp_zoom = jf();
    for (int i = 0; i < SP_PATH; i++) sp_path[i] = sp_next(i);
    for (int i = 0; i < SP_LIT; i++) sp_lit[i].g = 0.0f;
}

/* a note lights a path down into it: the whole one, a corner of that, and so on to the finest seen; ZOOMED in, it starts
 * from the triangle that fills the screen, wherever that is on the way down */
static void sierp_note(const UiNote *u)
{
    int in = (int)vis_z, n = sp_levels; if (n > in + 5) n = in + 5;
    if (n < in + 1) n = in + 1;
    int l = SP_UP + n; if (l > 15) l = 15;
    uint32_t way = 0;
    for (int i = 0; i < l; i++) way |= (uint32_t)(i < SP_UP + in ? sp_path[i] : (uint8_t)(jr() % 3u)) << (2 * i);
    sp_lit[sp_lit_at].way = way; sp_lit[sp_lit_at].n = (uint8_t)l; sp_lit[sp_lit_at].src = u->src % NSRC;
    sp_lit[sp_lit_at].g = 0.5f + 0.5f * (float)u->vel / 127.0f;
    sp_lit_at = (sp_lit_at + 1) % SP_LIT;
}

static void sierp_step(float dt, float sp)
{
    float act = 0.0f; for (int s = 0; s < NSRC; s++) act += eng.meter[s];
    /* the finest triangle drawn: finer as the music gets busier and louder (more of the recursion seen); a hair coarser
     * zoomed in, where it fills the whole screen */
    float want = (14.0f - clampf(act * 6.0f, 0.0f, 10.0f)) * (1.0f + 0.1f * clamp01(vis_z));
    sp_fine += (want - sp_fine) * clamp01(dt * 0.9f);
    sp_rot += dt * 0.012f * sp; if (sp_rot >= 1.0f) sp_rot -= 1.0f;
    /* DIVING in, always, toward one corner: at twice the size that corner's triangle is the whole again, so the path moves
     * down one (the lit triangles with it) and a new corner is added at its end; quicker as the music gets busier */
    sp_zoom += dt * (0.08f + 0.1f * clamp01(act)) * sp;
    if (sp_zoom >= 1.0f) {
        sp_zoom -= 1.0f;
        for (int i = 0; i < SP_LIT; i++) {       /* (one off the top of the path: gone, if it wasn't on the way) */
            if ((sp_lit[i].way & 3u) != sp_path[0] || sp_lit[i].n <= SP_UP + 1) sp_lit[i].g = 0.0f;
            sp_lit[i].way >>= 2; if (sp_lit[i].n) sp_lit[i].n--;
        }
        sp_col0 = (uint8_t)((sp_col0 + 1 + sp_path[0]) & 3);   /* (its corner's colour: as sierp_node hands them down) */
        for (int i = 0; i + 1 < SP_PATH; i++) sp_path[i] = sp_path[i + 1];
        sp_path[SP_PATH - 1] = sp_next(SP_PATH - 1);
    }
    float f = fm_expf(-dt * 2.0f);
    for (int i = 0; i < SP_LIT; i++) sp_lit[i].g *= f;
}

static void tri_lines(float x0, float y0, float x1, float y1, float x2, float y2, uint16_t c) { soft_set(c); line_soft(x0, y0, x1, y1); line_soft(x1, y1, x2, y2); line_soft(x2, y2, x0, y0); }

/* a triangle added to the canvas (as disc_add: overlaps blend brighter), row by row */
static void tri_add(float x0, float y0, float x1, float y1, float x2, float y2, uint16_t col, float a)
{
    const uint32_t add = spread565(col, a);
    if (!add) return;
    int ya = (int)fm_minf(y0, fm_minf(y1, y2)), yb = (int)fm_maxf(y0, fm_maxf(y1, y2));
    if (ya + cv_oy < cv_y0) ya = cv_y0 - cv_oy;
    if (yb + cv_oy >= cv_y1) yb = cv_y1 - cv_oy - 1;
    const float ex[3][4] = { { x0, y0, x1, y1 }, { x1, y1, x2, y2 }, { x2, y2, x0, y0 } };
    for (int y = ya; y <= yb; y++) {
        float fy = (float)y + 0.5f, xl = 1e9f, xr = -1e9f;
        for (int k = 0; k < 3; k++) {            /* (where the row crosses each edge) */
            float ay = ex[k][1], by = ex[k][3];
            if ((fy < ay) == (fy < by)) continue;
            float x = ex[k][0] + (fy - ay) * (ex[k][2] - ex[k][0]) / (by - ay);
            xl = fm_minf(xl, x); xr = fm_maxf(xr, x);
        }
        int xa = (int)(xl + 0.5f), xb = (int)(xr - 0.5f);
        if (xa < 0) xa = 0;
        if (xb >= (int)cv_w) xb = (int)cv_w - 1;
        uint16_t *row = cv_px + (uint32_t)(y + cv_oy) * cv_w;
        add_span(row, xa, xb, add);
    }
}

/* a node l corners down the path's top: its middle triangle (the hole) drawn, then its three corners' nodes, down to the
 * finest size (the smallest fading in as they grow past it); a lit node filled. v: its three points; side: its side in
 * pixels; s its colour (each corner one of the other three's, so it's the same however far down it's come from); lit: the
 * notes' triangles in it, a bit each; way: still on the path; up: how much is seen of what's outside the whole one at x1 */
typedef struct { float x[3], y[3]; } Tri;
static void sierp_node(const Tri *v, int l, float side, int s, uint32_t lit, int way, float br, float up)
{
    float lo = fm_minf(v->y[0], fm_minf(v->y[1], v->y[2])), hi = fm_maxf(v->y[0], fm_maxf(v->y[1], v->y[2]));
    if (hi + (float)cv_oy < (float)cv_y0 - 1.0f || lo + (float)cv_oy >= (float)cv_y1 + 1.0f) return;   /* (the whole branch outside the band) */
    if (fm_maxf(v->x[0], fm_maxf(v->x[1], v->x[2])) < -1.0f || fm_minf(v->x[0], fm_minf(v->x[1], v->x[2])) > 241.0f) return;   /* (or off the screen) */
    const int in = l - SP_UP; float g = 0.0f; int gs = s;   /* (in: how far inside the whole one at x1) */
    if (lit) for (int i = 0; i < SP_LIT; i++) if (lit >> i & 1u) {
        if (sp_lit[i].g < 0.04f || sp_lit[i].n < l) { lit &= ~(1u << i); continue; }
        float a = sp_lit[i].g * (sp_lit[i].n == l ? 1.0f : 0.5f);
        if (a > g) { g = a; gs = sp_lit[i].src; }
    }
    if (in < (int)vis_z) g = 0.0f;               /* (larger than the screen: not a flash of the whole of it) */
    if (g > 0.04f) tri_add(v->x[0], v->y[0], v->x[1], v->y[1], v->x[2], v->y[2], OSC_C[gs], br * 0.45f * g);
    float half = side * 0.5f;
    if (half < sp_fine) return;
    if (in + 1 > sp_levels) sp_levels = in + 1;
    float frac = clamp01((half - sp_fine) / sp_fine) * (in < 0 && way ? up : 1.0f);   /* (the hole fading in as it grows past the finest size) */
    Tri m; for (int k = 0; k < 3; k++) { int q = k == 2 ? 0 : k + 1; m.x[k] = (v->x[k] + v->x[q]) * 0.5f; m.y[k] = (v->y[k] + v->y[q]) * 0.5f; }   /* (between k and the next) */
    float k_ = br * frac * (0.45f + 0.4f * clamp01(eng.env_s[s]) / (1.0f + 0.2f * (float)(in > 0 ? in : 0)) + 0.6f * g);
    if (k_ > 0.01f) tri_lines(m.x[0], m.y[0], m.x[1], m.y[1], m.x[2], m.y[2], dim(OSC_C[s], fm_minf(k_, 1.0f)));
    for (int k = 0; k < 3; k++) {
        const int on = way && l < SP_PATH && sp_path[l] == k;
        float b = br; if (in < 0 && way && !on) { b *= up; if (b < 0.01f) continue; }   /* (outside the whole one: only seen as it's zoomed) */
        const int pv = k == 0 ? 2 : k - 1; Tri c;
        c.x[k] = v->x[k]; c.y[k] = v->y[k];
        c.x[k == 2 ? 0 : k + 1] = m.x[k]; c.y[k == 2 ? 0 : k + 1] = m.y[k]; c.x[pv] = m.x[pv]; c.y[pv] = m.y[pv];
        uint32_t lt = 0; if (lit && l < 16) for (int i = 0; i < SP_LIT; i++) if ((lit >> i & 1u) && (sp_lit[i].way >> (2 * l) & 3u) == (uint32_t)k) lt |= 1u << i;
        sierp_node(&c, l + 1, half, (s + 1 + k) & 3, lt, on, b, up);
    }
}

static void draw_sierp(int bx, int by, int bw, int bh)
{
    float br = 0.35f + 0.65f * (float)set.bright * 0.01f;
    float cx = (float)(bx + bw / 2), cy = (float)(by + bh / 2) + (float)bh * 0.06f;
    float R = (float)(bw < bh ? bw : bh) * 0.5f;
    float a0 = -0.25f + 0.04f * sine_c(sp_rot);   /* (swaying a little either way of upright) */
    Tri t;
    for (int k = 0; k < 3; k++) { float a = a0 + (float)k / 3.0f; t.x[k] = cx + R * sine_c(a + 0.25f); t.y[k] = cy + R * sine_c(a); }
    /* diving about the corner it's heading for: 1 to 2 times, then the path moves down one (sierp_step) */
    float z = fm_exp2f(sp_zoom), side = R * 1.732f * z; const int c = sp_path[SP_UP] % 3; { const float px = t.x[c], py = t.y[c];
    for (int k = 0; k < 3; k++) { t.x[k] = px + (t.x[k] - px) * z; t.y[k] = py + (t.y[k] - py) * z; } }
    const float w = clamp01(vis_z);
    if (vis_z > 0.0f) {
        /* ZOOM (v2.4): larger again, about the very point the dive is falling to (the path's end), brought to the middle of
         * the screen over the first doubling: there's always more of it there, however close */
        float px = 0.0f, py = 0.0f, h = 0.5f;
        for (int i = SP_UP; i < SP_PATH; i++) { int k = sp_path[i]; px += t.x[k] * h; py += t.y[k] * h; h *= 0.5f; }
        px += t.x[0] * 2.0f * h; py += t.y[0] * 2.0f * h;
        const float mx = (float)(bx + bw / 2), my = (float)(by + bh / 2), Z = fm_exp2f(vis_z), fx = mx + (px - mx) * w, fy = my + (py - my) * w;
        for (int k = 0; k < 3; k++) { t.x[k] = mx + (t.x[k] - fx) * Z; t.y[k] = my + (t.y[k] - fy) * Z; }
        side *= Z;
    }
    if (view_top == 0) sp_levels = 0;            /* (the top band first: the deepest of all the bands kept) */
    if (w < 1.0f) tri_lines(t.x[0], t.y[0], t.x[1], t.y[1], t.x[2], t.y[2], dim(OSC_C[3], br * 0.7f * (1.0f - w)));   /* (the outline) */
    for (int i = SP_UP - 1; i >= 0; i--) {       /* (up to the top of the path: the triangle this is a corner of, and that one's) */
        const int q = sp_path[i]; const float px = t.x[q], py = t.y[q];
        for (int k = 0; k < 3; k++) { t.x[k] = px + 2.0f * (t.x[k] - px); t.y[k] = py + 2.0f * (t.y[k] - py); }
        side *= 2.0f;
    }
    uint32_t lit = 0; for (int i = 0; i < SP_LIT; i++) if (sp_lit[i].g >= 0.04f) lit |= 1u << i;
    sierp_node(&t, 0, side, sp_col0, lit, 1, br, w);
}

/* ------------------------------------------------------------------ the panel, the header, the popups */
static int panel_on_(void) { return ui.page != PG_HOME || plat_ms() < ui.panel_until; }
static void frame_box(int x, int y, int w, int h, uint16_t c)
{
    cv_rect(x, y, w, h, C_BLACK);
    cv_rect(x, y, w, 2, c); cv_rect(x, y + h - 2, w, 2, c); cv_rect(x, y, 2, h, c); cv_rect(x + w - 2, y, 2, h, c);
}
static void draw_popup(void)
{
    /* (v1.8: a line too wide for the box in its font drawn in a smaller one: nothing past the box's sides) */
    const felucca_font_t *fs = text_w(&FONT_M, ui.pop_s) <= 208 ? &FONT_M : text_w(&FONT_B, ui.pop_s) <= 208 ? &FONT_B : &FONT_XS;
    const felucca_font_t *ft = text_w(&FONT_S, ui.pop_t) <= 208 ? &FONT_S : &FONT_XS, *f3 = text_w(&FONT_S, ui.pop_3) <= 208 ? &FONT_S : &FONT_XS;
    int wt = text_w(ft, ui.pop_t), ws = text_w(fs, ui.pop_s), w3 = ui.pop_3[0] ? text_w(f3, ui.pop_3) : 0;
    int w = wt > ws ? wt : ws; if (w3 > w) w = w3;
    w = clamp(w + 28, 120, 236);
    int h = ui.pop_3[0] ? 78 : ui.pop_s[0] ? 58 : 31, y0 = ((panel_on_() ? PANEL_TOP : VIEW_H) - h) / 2 + 4;
    frame_box(120 - w / 2, y0, w, h, ui.pop_c);
    cv_text(120 - wt / 2, y0 + 7, ft, ui.pop_t, ui.pop_c);
    cv_text(120 - ws / 2, y0 + (fs == &FONT_M ? 25 : 29), fs, ui.pop_s, C_TXT);
    if (ui.pop_3[0]) cv_text(120 - w3 / 2, y0 + 54, f3, ui.pop_3, C_SUB);
}
static void draw_list(void)
{
    int sl = eng.pend_on && ui.pend_kind == PEND_SLOT ? ui.pend_slot : set.slot;
    int n = set.nsaved, cur = sl == 255 ? 0 : sl, rows = 4;
    int first = clamp(cur - rows / 2, 0, n > rows ? n - rows : 0);
    frame_box(6, 4, 228, 94, C_TXT);
    cv_text(14, 6, &FONT_S, eng.pend_on && ui.pend_kind == PEND_SLOT ? "PATCHES: NEXT BAR" : "PATCHES", C_TXT);
    for (int i = 0; i < rows && first + i < n; i++) {
        char t[40], nm[32]; int y = 26 + i * 18;
        int_text(first + i + 1, t); text_cat(t, "  "); patch_name(set.saved[first + i].seed, nm); text_cat(t, nm);
        if (first + i == cur) { cv_rect(10, y - 1, 220, 18, C_TXT); cv_text(16, y, &FONT_S, t, C_BLACK); }
        else cv_text(16, y, &FONT_S, t, C_SUB);
    }
}
static void draw_panel_rows(int y0);

static void draw_view(void)
{
    uint32_t now = plat_ms();
    int panel = panel_on_();
    int vh = panel ? PANEL_TOP : VIEW_H;
    ed_begin();                                  /* (v2.8: what's shown is what plays, the clip's locks and all; a clip's key held, that clip's) */
    /* strips of 30 rows (v2.5), in the canvas's two halves in turn: each is drawn while the one before is still being sent
     * (~21 ms for the whole screen), so the drawing and the sending share the time, not one waiting for the other */
    cv_begin(240, 60, C_BLACK);
    for (int top = 0; top < VIEW_H; top += 30) {
        int h = VIEW_H - top < 30 ? VIEW_H - top : 30, half = (top / 30 & 1) * 30;
        if (top >= 60) { uint32_t *w = (uint32_t *)(void *)&cv_px[half * 240]; for (int i = 0; i < 30 * 120; i++) w[i] = 0u; }   /* (sent: lcd_blit waits
                                                  * for the last before it starts the next) */
        cv_oy = half - top; cv_y0 = half; cv_y1 = half + h; view_top = top;
        if (top < vh) {
            if (set.style || ui.page == PG_MATRIX) draw_patch(4, 4, 232, vh - 8);
            else if (VIS == 1) draw_venn(0, 0, 240, vh);
            else if (VIS == 2) draw_sierp(0, 0, 240, vh);
            else draw_matrix(0, 0, 240, vh);
        }
        if (!set.playing && (ui.page == PG_MATRIX || set.style)) { const int w = text_w(&FONT_B, "STOPPED"); cv_rect(120 - w / 2 - 3, vh / 2 - 7, w + 6, 15, C_BLACK); cv_text(120 - w / 2, vh / 2 - 7, &FONT_B, "STOPPED", C_SUB); }   /* (v3.4:
                                                  * between the patch's oscillators, not over them) */
        else if (!set.playing) { int w = text_w(&FONT_M, "STOPPED"); int yy = vh / 2 - 12; cv_rect(120 - w / 2 - 6, yy - 3, w + 12, 28, C_BLACK); cv_text(120 - w / 2, yy, &FONT_M, "STOPPED", C_SUB); }
        if (panel && top + h > PANEL_TOP) { cv_rect(0, PANEL_TOP, 240, PANEL_H, C_BLACK); draw_panel_rows(PANEL_TOP); }
        if (now < ui.zoom_until && full_now() && !panel) {   /* (v3.4: not over the levels) */ char t[12]; t[0] = 0; zoom_text(t); int w = text_w(&FONT_M, t); cv_rect(4, VIEW_H - 32, w + 12, 28, C_BLACK); cv_text(10, VIEW_H - 30, &FONT_M, t, C_TXT); }
        if (now < ui.list_until) draw_list();
        else if (now < ui.pop_until) draw_popup();
        lcd_blit(0, (uint32_t)(VIEW_Y + top), 240, (uint32_t)h, &cv_px[half * 240]);
    }
    cur_ = &set.cur;
}

#define BEAT_X 214
#define BEAT_Y 5
#define BEAT_S 18
static int beat_state(void)
{
    if (!set.playing) return 0;
    float b = eng.beat, ph = b - fm_floorf(b);
    if (ph >= 0.2f) return 0;
    return (int)b % 4 == 0 ? 2 : 1;
}
static void beat_rect(int x, int y, int st) { cv_rect(x, y, BEAT_S, BEAT_S, st == 2 ? OSC_C[0] : st == 1 ? C_WHITE : RGB(34, 34, 42)); }
static int beat_shown = -1;
static void beat_box(void)
{
    int st = beat_state();
    if (st == beat_shown || full_now()) return;
    beat_shown = st;
    cv_begin(BEAT_S, BEAT_S, C_BLACK);
    beat_rect(0, 0, st);
    cv_blit(BEAT_X, BEAT_Y);
}

static void draw_header(void)
{
    char name[40];
    patch_label(name);
    cv_begin(240, HEAD_H, C_BLACK);
    cv_text(4, 2, &FONT_B, name, C_TXT);
    {
        char t[16]; int_text(shown_bpm(), t); text_cat(t, eng.ext_bpm > 20.0f ? " BPM IN" : " BPM");
        cv_text(4, 17, &FONT_XS, t, C_SUB);
        int x = 4 + text_w(&FONT_XS, t) + 10;
        for (int s = 0; s < NSRC; s++) { cv_rect(x, 19, 6, 6, dim(OSC_C[s], 0.3f + 0.7f * eng.meter[s])); x += 10; }
    }
    beat_shown = beat_state(); beat_rect(BEAT_X, BEAT_Y, beat_shown);
    cv_rect(0, HEAD_H - 1, 240, 1, C_RULE);
    cv_blit(0, 0);
}

static void draw_levels(int y0, int octaves)       /* HOME: the four levels (HOME held: their octaves) */
{
    cv_rect(0, y0, 240, 1, C_RULE);
    for (int s = 0; s < NSRC; s++) {
        int cx = 30 + 60 * s, top = y0 + 26, h = 54, hot = ui.knob_at && plat_ms() - ui.knob_at < 2000u && ui.last_knob == s;
        if (hot) cv_rect(60 * s + 1, y0 + 1, 58, PANEL_H - 1, RGB(20, 20, 26));
        const char *nm = TYPE_SHORT[CUR.s[s].type % NUM_TYPES];
        cv_text(cx - text_w(&FONT_B, SRC_NAME[s]) / 2 - 12, y0 + 6, &FONT_B, SRC_NAME[s], OSC_C[s]);
        cv_text(cx - 2, y0 + 8, &FONT_XS, nm, dim(OSC_C[s], 0.8f));
        cv_rect(cx - 9, top, 18, h, C_WELL);
        char v[8];
        if (octaves) {
            int o = CUR.s[s].octave, my = top + 2 + (2 - o) * (h - 4) / 5;   /* (-3 at the bottom, +2 at the top) */
            cv_rect(cx - 13, my - 1, 26, 3, C_WHITE);
            if (o > 0) { v[0] = '+'; int_text(o, v + 1); } else int_text(o, v);
        } else {
            int m = (int)(eng.meter[s] * (float)h);
            cv_rect(cx - 7, top + h - m, 14, m, dim(OSC_C[s], 0.65f));
            int lv = CUR.s[s].level, my = top + h - lv * h / 100;
            cv_rect(cx - 13, my - 1, 26, 3, C_WHITE);
            int_text(lv, v);
            if (!lv) { v[0] = 0; text_cat(v, "HID"); }
            if (eng.mute[s]) { v[0] = 0; text_cat(v, "MUTE"); }
        }
        cv_text(cx - text_w(&FONT_B, v) / 2, top + h + 5, &FONT_B, v, eng.mute[s] ? OSC_C[s] : hot ? C_WHITE : C_TXT);
        if (lock_find(&lk, ed_clip(), (int)((octaves ? (const uint8_t *)&CUR.s[s].octave : &CUR.s[s].level) - (const uint8_t *)&CUR), 0) >= 0) lock_mark(cx + 23, top + h + 9, C_LOCK);   /* (clear of MUTE) */
    }
    if (octaves) cv_text(6, y0 + PANEL_H - 12, &FONT_T, "OCTAVES", C_SUB);
}

/* (v1.8, the owner's: "where text overlaps in the menus") a knob's value laid out in its own room: 58 px (a knob beside
 * an empty one: 114), the first knob's from the screen's edge; the biggest font it fits, then the bold, then the small;
 * still too wide (a WAVETABLE, a RESONANCE), its short name, then letters dropped. draw_panel_rows and the tests'
 * text_check use it, so what is checked is what is drawn */
static int val_cut;                      /* (a name had letters dropped: the tests look) */
static const felucca_font_t *val_fit(int pg, int k, char *v, int *x)
{
    int lim = k < 3 && knob_of(pg, k + 1)->kind == K_NONE ? 112 : 56, cx = 60 * k + 30;   /* (2 px clear of each edge: never touching
                                                  * the next knob's value) */
    const felucca_font_t *f = text_w(&FONT_M, v) <= lim - 2 ? &FONT_M : text_w(&FONT_B, v) <= lim ? &FONT_B : &FONT_XS;
    if (text_w(f, v) > lim + (f == &FONT_XS)) {   /* (the small one's last column is the gap after its last letter: REV DECAY is 57 with it, v3.4) */
        const Knob *kn = knob_of(pg, k);
        if (kn->kind == K_TYPE) { uint8_t *p = knob_ptr(pg, k); if (p) { v[0] = 0; text_cat(v, TYPE_SHORT[*p % NUM_TYPES]); } }
        if (kn->kind == K_ALGO) for (int i = 0; v[i]; i++) if (v[i] == ' ') { v[i] = 0; break; }   /* (its number: the line above names it
                                                  * in full) */
        static const char *const SHORT[][2] = { { "RESONANCE", "RESO" }, { "WAVETABLE", "WAVETBL" }, { "LOW-PASS", "LP" },
                                                 { "DIMENSIONS", "DIMENSN" }, { "CROSSTALK", "CROSSTLK" }, { "MELTDOWN", "MELTDWN" }, { "SUSPENDED", "SUSPEND" }, { "HEXATONIC", "HEXATON" } };
        for (unsigned i = 0; i < sizeof SHORT / sizeof SHORT[0]; i++) {   /* (a long word in it shortened, the rest kept) */
            const char *w0 = SHORT[i][0];
            for (int a = 0; v[a]; a++) {
                int m = 0; while (w0[m] && v[a + m] == w0[m]) m++;
                if (w0[m]) continue;
                char t[24]; int o = 0;
                for (int j = 0; j < a && o < 23; j++) t[o++] = v[j];
                for (int j = 0; SHORT[i][1][j] && o < 23; j++) t[o++] = SHORT[i][1][j];
                for (int j = a + m; v[j] && o < 23; j++) t[o++] = v[j];
                t[o] = 0;
                for (int j = 0; j <= o; j++) v[j] = t[j];
                break;
            }
        }
        f = text_w(&FONT_B, v) <= lim ? &FONT_B : &FONT_XS;
        int n = 0; while (v[n]) n++;
        while (n > 1 && text_w(f, v) > lim + (f == &FONT_XS)) { v[--n] = 0; val_cut = 1; }
    }
    int w = text_w(f, v), vx = cx - w / 2;
    if (vx < 60 * k + 2) vx = 60 * k + 2;        /* (never into the knob on the left: a wide room runs right) */
    if (vx + w > 238) vx = 238 - w;
    *x = vx;
    return f;
}

/* (v3.4) a value of two words too wide for its room even in the small font, or a black key's: on two lines (WHOLE TONE, HARM MINOR, KEY FREEZE);
 * where it's split, or 0 */
static int val_two(int pg, int k, const char *v)
{
    if (k < 3 && knob_of(pg, k + 1)->kind == K_NONE) return 0;
    if (knob_of(pg, k)->kind == K_ALGO || knob_of(pg, k)->kind == K_TYPE) return 0;
    int sp = 0; for (int i = 1; v[i]; i++) if (v[i] == ' ') { sp = i; break; }
    if (!sp || (text_w(&FONT_XS, v) <= 57 && !(v[0] == 'K' && v[1] == 'E' && v[2] == 'Y' && sp == 3))) return 0;
    char a[24]; for (int i = 0; i < sp; i++) a[i] = v[i];
    a[sp] = 0;
    return text_w(&FONT_XS, a) <= 57 && text_w(&FONT_XS, v + sp + 1) <= 57 ? sp : 0;
}

static void draw_panel_rows(int y0)
{
    int pg = ui.page, lay = page_has_osc(pg);
    uint16_t pc = lay ? OSC_C[ui.sel] : C_TXT;
    if (pg == PG_HOME) { draw_levels(y0, ui.panel_kind == 1); return; }
    cv_rect(0, y0, 240, lay ? 2 : 1, lay ? pc : C_RULE);
    int tx = cv_text(6, y0 + 4, &FONT_B, PAGE_NAME[pg], lay ? pc : C_TXT);
    {
        int at, n = wk_clip >= 0 ? 0 : page_dots(pg, &at);   /* (v3.4: not behind the name of a clip being locked) */
        for (int d = 0; n > 1 && d < n; d++) cv_rect(tx + 8 + d * 8, y0 + 10, 5, 5, d == at ? (lay ? pc : C_TXT) : C_RULE);
    }
    const int wk = wk_clip;
    if (wk >= 0) { char t[20]; clip_label(t, wk); int w = text_w(&FONT_B, t), x = (lay ? 212 : 234) - w; cv_rect(x - 5, y0 + 4, w + 10, 16, C_LOCK); cv_text(x, y0 + 4, &FONT_B, t, C_BLACK); }   /* (the clip being locked) */
    if (lay) { const char *n = SRC_NAME[ui.sel]; cv_text(234 - text_w(&FONT_B, n), y0 + 4, &FONT_B, n, pc); }
    int focus = ui.knob_at && plat_ms() - ui.knob_at < 2500u;
    if (focus) {
        char v[24]; knob_text(pg, ui.last_knob, v);
        const char *nm = knob_of(pg, ui.last_knob)->name;
        /* (v1.8: the name and the value in full if they fit; else the value in bold; else the value alone) */
        int wn = text_w(&FONT_S, nm);
        if (6 + wn + 10 + text_w(&FONT_M, v) <= 236) { int x = cv_text(6, y0 + 24, &FONT_S, nm, C_SUB); cv_text(x + 10, y0 + 20, &FONT_M, v, pc); }
        else if (6 + wn + 10 + text_w(&FONT_B, v) <= 236) { int x = cv_text(6, y0 + 24, &FONT_S, nm, C_SUB); cv_text(x + 10, y0 + 22, &FONT_B, v, pc); }
        else cv_text(6, y0 + 22, text_w(&FONT_B, v) <= 230 ? &FONT_B : &FONT_S, v, pc);
    } else {
        static const char *const HINT[NPAGES] = {
            "", "SELECT CHOOSES THE OSCILLATOR", "SELECT CHOOSES THE OSCILLATOR", "ITS OWN LENGTH: POLYMETERS", "WHICH TWO IT PLAYS, AND HOW",
            "ITS OWN LENGTH: POLYMETERS", "WHICH TWO IT PLAYS, AND HOW", "EACH SEQUENCER'S MODULATION LANE", "A 303'S ACCENTS AND SLIDES", "THE ONE ENVELOPE FOR ALL FOUR",
            "THE ONE FILTER FOR ALL FOUR", "EACH NOTE OPENS THE LOW PASS", "THE OUTPUT'S EFFECTS", "EACH EFFECT'S CHARACTER, PANNING", "THE FREQUENCY SHIFTER", "CABLES, LFOS, LANES: SELECT TOO", "THE LFOS' SHAPES AND RATES",
            "TANGLE: HOW HARD THE CABLES BITE", "WHERE IT GOES", "WHAT REC DEALS", "THE SCREEN", "THE NOTES, THE TEMPO",
            "THE CHORDS; WHAT REC PATCHES", "SYNC, AND EXPECTATION REALITY HEARD", "HEARD ON ONE, OUT ON THREE", "THE RECORDING'S LEVEL", "",
            "HOW MUCH OF ALL FOUR, AND ITS SOUND", "", "HOW MUCH OF ALL FOUR, AND ITS SOUND", "THIS SOUND'S OWN; VELOCITY: ALL FOUR'S", "", "CLOCKS, GATES, CHANCE: NO SEQUENCER", "HOW FAR IT REACHES, WHAT IT KEEPS" };
        _Static_assert(PG_CHORDS == 22 && PG_RV == 27 && PG_CLIPS == 31 && PG_WEB2 == 33 && NPAGES == 34, "a hint for every page (v1.8: CHORDS had none, the rest a page late)");
        const char *h = pg == PG_BT ? bt_hint() : HINT[pg]; char ch[40];
        if (pg == PG_CLIPS) {                    /* (what's playing, and what comes after it) */
            const int nx = engine_clip_after(&eng); ch[0] = 0; text_cat(ch, "NOW "); text_cat(ch, CLIP_NAME[eng.clip & 15]); text_cat(ch, "   NEXT "); text_cat(ch, CLIP_NAME[nx & 15]); h = ch;
            const int in = engine_clip_left(&eng); if (in) { char n[4]; int_text(in, n); text_cat(ch, " IN "); text_cat(ch, n); }   /* (RANDOM: in how many bars) */
        }
        if (pg == PG_FRZ) { static const char *const FH[4] = { "THE MUSIC STOPS, THE SOUND HOLDS", "THE MUSIC STOPS, BUT STILL PUMPS IT", "THE MUSIC PLAYS ON, AND PUMPS IT", "HELD: PLAIN. LATCHED: UNDER THE MUSIC" }; h = FH[frz_get(FRZ_MODE)]; }
        if (pg == PG_MATRIX && slot_key()) h = "IT PRESSES THAT BLACK KEY, IN TIME";
        if (wk >= 0) h = locks_count(&lk, wk) ? "TURN A KNOB: LOCKED. SEL: LET GO" : "TURN A KNOB: LOCKED TO THIS CLIP";
        cv_text(6, y0 + 26, &FONT_XS, h, wk >= 0 ? C_LOCK : dim(C_SUB, 0.8f));
    }
    for (int k = 0; k < 4; k++) {
        int cx = 60 * k + 30, y = y0 + 50, hot = focus && k == ui.last_knob;
        const char *nm = knob_of(pg, k)->name;
        {   char w1[16]; int sp = -1;
            for (int j = 0; nm[j] && j < 15; j++) if (nm[j] == ' ') { sp = j; break; }
            if (sp > 0 && text_w(&FONT_XS, nm) > 56) {
                for (int j = 0; j < sp; j++) w1[j] = nm[j];
                w1[sp] = 0;
                cv_text(cx - text_w(&FONT_XS, w1) / 2, y - 10, &FONT_XS, w1, hot ? pc : C_SUB);
                cv_text(cx - text_w(&FONT_XS, nm + sp + 1) / 2, y, &FONT_XS, nm + sp + 1, hot ? pc : C_SUB);
            } else { int tx2 = cx - text_w(&FONT_XS, nm) / 2; cv_text(tx2 < 4 ? 4 : tx2, y, &FONT_XS, nm, hot ? pc : C_SUB); }
        }
        char v[24]; knob_text(pg, k, v);
        const uint16_t vc = hot ? C_WHITE : C_TXT;
        const int sp = val_two(pg, k, v);
        if (sp) {
            v[sp] = 0; cv_text(cx - text_w(&FONT_XS, v) / 2, y + 13, &FONT_XS, v, v[0] == 'K' && sp == 3 ? C_SUB : vc); cv_text(cx - text_w(&FONT_XS, v + sp + 1) / 2, y + 26, &FONT_XS, v + sp + 1, vc);
        } else {
            int vx; const felucca_font_t *f = val_fit(pg, k, v, &vx);
            if (knob_of(pg, k)->kind == K_BTDEV) vx = cx - 26;
            cv_text(vx, y + (f == &FONT_M ? 14 : 18), f, v, vc);
        }
        if (knob_of(pg, k)->kind == K_NONE) continue;
        int bw = 48, fill = (int)(knob_frac(pg, k) * (float)bw + 0.5f);
        cv_rect(cx - bw / 2, y + 44, bw, 4, C_WELL);
        const int lkd = knob_locked(pg, k);      /* (v2.8: the clip's own: its bar amber, a padlock over its end) */
        cv_rect(cx - bw / 2, y + 44, fill, 4, lkd ? C_LOCK : dim(pc, hot ? 1.0f : 0.7f));
        if (lkd) lock_mark(cx + bw / 2 - 5, y + 36, C_LOCK);
    }
}

static void speak(void)
{
    if (ann_on() && ann_where()) {
        char t[160] = "", n[40]; ed_begin();
        patch_label(n); text_cat(t, n); text_cat(t, ". ");
        text_cat(t, PAGE_NAME[ui.page]); text_cat(t, " page");
        if (page_has_osc(ui.page)) { text_cat(t, ", oscillator "); text_cat(t, SRC_NAME[ui.sel]); }
        for (int k = 0; k < 4; k++) {
            char v[24];
            if (ui.page == PG_HOME) { int_text(CUR.s[k].level, v); text_cat(t, ". "); text_cat(t, SRC_NAME[k]); }
            else { knob_text(ui.page, k, v); text_cat(t, ". "); text_cat(t, knob_of(ui.page, k)->name); }
            text_cat(t, " "); text_cat(t, v);
        }
        cur_ = &set.cur;
        ann_say(t, 0, ANN_NOW);
    }
    ann_tick(plat_ms());
}

/* ------------------------------------------------------------------ the opening: the lattice growing, the name */
#define SPLASH_MS 2600u
void app_splash(void) { lcd_fill(0, 0, 240, 240, C_BLACK); vis_deal(); }
static void splash_frame(uint32_t ms)
{
    float k = clampf((float)ms / 1800.0f, 0.0f, 1.0f), fade = 1.0f - clampf(((float)ms - 2000.0f) / 500.0f, 0.0f, 1.0f);
    for (int s = 0; s < NSRC; s++) eng.meter[s] = 0.0f;
    for (int top = 0; top < 240; top += 60) {
        cv_begin(240, 60, C_BLACK);
        cv_oy = -top; cv_y0 = 0; cv_y1 = 60;
        for (int y = 0; y < VG; y++)
            for (int x = 0; x < VG; x++) {
                if ((float)(x + y) / (float)(2 * VG - 2) > k) continue;
                VCell c = vg[y][x]; c.glow = 0.5f * fade;
                draw_cell(x * 60, y * 60, 60, &c, 0.4f * fade, fade * 0.8f, 1);
            }
        const char *a = "BUBBLE", *b = "GARDENS";
        if (k >= 1.0f) {
            cv_rect(120 - text_w(&FONT_L, b) / 2 - 8, 84, text_w(&FONT_L, b) + 16, 70, C_BLACK);
            cv_text(120 - text_w(&FONT_L, a) / 2, 88, &FONT_L, a, dim(OSC_C[0], fade));
            cv_text(120 - text_w(&FONT_L, b) / 2, 120, &FONT_L, b, dim(OSC_C[2], fade));
        }
        cv_blit(0, (uint32_t)top);
    }
}
static void splash_end(void) { ui.splash_on = 0; lcd_fill(0, 0, 240, 240, C_BLACK); ui.last_view = plat_ms(); }

void app_ui_init(void)
{
    touch_on(1);
    ui.sel = 0;
    settings_apply(); clean_boot();
    ui.page = PG_HOME;
    ui.uiq_tail = eng.uiq_head; ui.swaps_seen = eng.swaps;
    lcd_fill(0, 0, 240, 240, C_BLACK);
    app_splash();
    ui.splash_on = 1; ui.splash_t0 = plat_ms(); ui.touched = 0;
}

void app_frame(void)
{
    swap_seen();
    if (!vol_ready) {
        static uint32_t last_m = 0xFFFFFFFFu; static int calm, passes;
        uint32_t m = plat_master();
        if (last_m != 0xFFFFFFFFu && (m > last_m ? m - last_m : last_m - m) <= 4u) calm++; else calm = 0;
        last_m = m; passes++;
        if ((passes >= 20 && calm >= 12) || plat_ms() > 5000u) vol_ready = 1;
    }
    uint32_t now = plat_ms();
    {   uint32_t xr = plat_xruns();
        if (xr != xr_seen) { if (!audio_in || (save_end && now - save_end < 500u)) xr_saves += xr - xr_seen; xr_seen = xr; }
    }
    input();
    {   int ev;
        btdev_page(ui.page == PG_BT && BT_MODE == BT_HOST);
        while ((ev = btdev_event()) != BTDEV_NONE)
            if (ev != BTDEV_COMPUTER && ev != BTDEV_COMPUTER_GONE) app_say("BT MIDI", btdev_word(ev));
    }
    speak();
    if (ui.splash_on) {
        static uint32_t last;
        if (ui.touched || now - ui.splash_t0 >= SPLASH_MS) splash_end();
        else { if (now - last >= 30u) { last = now; splash_frame(now - ui.splash_t0); } return; }
    }
    {   static uint32_t mut_seen;
        if (eng.mutated != mut_seen) { mut_seen = eng.mutated; changed(); }
    }
    if (now - ui.last_view >= 25u) {              /* (v2.5: as quick as the screen takes them, up to 40 a second; 25 before) */
        float dt = (float)(now - ui.last_view) / 1000.0f;
        if (dt > 0.2f) dt = 0.2f;
        ui.last_view = now; ui.t += dt;
        vis_step(dt);
        draw_view();
    }
    if (save_pending && (gain_now < 0.004f || now - save_t > 250u)) { store_now(save_pending - 1); save_pending = 0; save_hold = 0; }
    /* the settings kept (8 s after a change), only while stopped: erasing the flash stops the audio for tens of ms, so the
     * output is faded to nothing first and back after. It waits for the tails to die away (or 6 s), and for the keys and
     * MIDI notes to have been still 8 s (a note during its fade calls it off, as After Images'). A DRONE sounds on while
     * stopped: then it waits 20 s of nothing touched and dips slowly (~1 s down, ~1 s back): a breath, never a cut */
    static int auto_fading; static uint32_t key_seen, key_at, slow_until;
    if (key_events != key_seen) { key_seen = key_events; key_at = now; if (auto_fading) { auto_fading = 0; save_hold = save_pending != 0; } }
    /* (v3.4: and a knob turned or SAVE pressed just as it fades calls it off too: it stayed faded, a drone gone for eight seconds or till the
     * next key) */
    if (auto_fading && (set.playing || !autosave_at || (int32_t)(now - autosave_at) < 0)) { auto_fading = 0; save_hold = save_pending != 0; }
    if (save_slow && !auto_fading && (int32_t)(now - slow_until) >= 0) save_slow = 0;
    int droning = set.cur.vca == V_DRONE && out_lvl >= 0.002f;
    if (autosave_at && (int32_t)(now - autosave_at) >= 0 && !set.playing && now - stopped_at >= 2500u && !save_pending
        && now - key_at >= 8000u
        && (out_lvl < 0.002f || (!droning && now - stopped_at >= 6000u) || (droning && now - stopped_at >= 20000u && (int32_t)(now - autosave_at) >= 12000))
        && (auto_fading || (save_hold = 1, auto_fading = 1, save_slow = droning, save_t = now, 0))
        && (gain_now <= 0.004f || now - save_t >= (save_slow ? 1500u : 250u))) {
        autosave_at = 0; auto_fading = 0;
        store_ok = store_save(-1);
        save_hold = 0; slow_until = now + 2000u;   /* (the way back as slow as the way down) */
    }
    if (now - ui.last_head >= 100u && !full_now()) { ui.last_head = now; draw_header(); }
    else beat_box();
}
#ifdef PLAT_HOST
static uint32_t mark_seed_v; static Patch mark_p, mark_s[2];   /* (the tests': a seed noted, to see that it stays) */
/* (the host's only: __builtin_printf, the device never builds this) (the tests': every page's text measured as draw_panel lays it out, every knob turned through its values (on a copy of
 * the settings, put back), each name and value against its own room, the header, the hints and the focus line against
 * the screen's edge; each overlap printed, their count returned) */
static int text_check(void)
{
    static settings_t keep; static int n; n = 0;
    keep = set; int kp = ui.page, ks = ui.sel, kslot = ui.slot, klfo = ui.lfo;
    for (int pg = 1; pg < NPAGES; pg++) {
        ui.page = pg; pages_all = pg == PG_WEB || pg == PG_WEB2;
        int hw = 6 + text_w(&FONT_B, PAGE_NAME[pg]) + 8;   /* (the name, then its button's page dots) */
        { int at; hw += 8 * page_dots(pg, &at); }
        if (page_has_osc(pg)) { int rw = 234 - text_w(&FONT_B, "D"); if (hw > rw - 4) { __builtin_printf("OVERLAP %s: the page name runs into the oscillator's letter\n", PAGE_NAME[pg]); n++; } }
        else if (hw > 238) { __builtin_printf("OVERLAP %s: the page name past the edge\n", PAGE_NAME[pg]); n++; }
        for (int c = 0; c < NCLIP; c++) {        /* (v2.8: a clip's key held, its name at the right: clear of the page's) */
            char t[20]; clip_label(t, c);
            if (6 + text_w(&FONT_B, PAGE_NAME[pg]) + 4 > (page_has_osc(pg) ? 212 : 234) - text_w(&FONT_B, t) - 5) { __builtin_printf("OVERLAP %s: clip %s over the page's name\n", PAGE_NAME[pg], t); n++; }
        }
        for (int k = 0; k < 4; k++) {
            const Knob *kn = knob_of(pg, k);
            const char *nm = kn->name;
            int cx = 60 * k + 30, sp = -1;
            for (int j = 0; nm[j] && j < 15; j++) if (nm[j] == ' ') { sp = j; break; }
            if (sp > 0 && text_w(&FONT_XS, nm) > 56) {
                char w1[16]; for (int j = 0; j < sp; j++) w1[j] = nm[j];
                w1[sp] = 0;
                int a1 = text_w(&FONT_XS, w1), a2 = text_w(&FONT_XS, nm + sp + 1);
                if (a1 > 56 || a2 > 56) { __builtin_printf("OVERLAP %s K%d: the name \"%s\" (%d, %d px over two lines; 58 fit)\n", PAGE_NAME[pg], k + 1, nm, a1, a2); n++; }
            } else {
                int w = text_w(&FONT_XS, nm), x0 = cx - w / 2; if (x0 < 4) x0 = 4;
                if ((k < 3 && x0 + w > 60 * k + 58 && knob_of(pg, k + 1)->kind != K_NONE) || x0 + w > 238 || (k > 0 && x0 < 60 * k + 2)) {
                    __builtin_printf("OVERLAP %s K%d: the name \"%s\" (%d px; 58 fit)\n", PAGE_NAME[pg], k + 1, nm, w); n++; }
            }
            if (kn->kind == K_NONE || kn->kind >= K_BT || kn->kind == K_REC) continue;
            int room = k < 3 && knob_of(pg, k + 1)->kind == K_NONE ? 112 : 56, worst = 0, slots = kn->where == 5 && kn->kind != K_SPC && kn->kind != K_CLIP && kn->kind != K_SEND && kn->kind != K_FRZ && kn->kind != K_KICK && kn->kind != K_KREC && kn->kind != K_COFF ? NCAB + NLFO + 2 : 1;
            char wv[24] = "", fv[24] = "";
            int fworst = 0;
            for (int sl = 0; sl < slots; sl++) {
                set = keep; ui.page = pg; ui.sel = 0; ui.lfo = 0; ui.slot = sl;
                for (int g = 0; g < 400; g++) knob_turn(k, -1);
                for (int g = 0; g < 400; g++) {
                    char v[24]; knob_text(pg, k, v);
                    if (val_two(pg, k, v)) { knob_turn(k, 1); continue; }
                    char full[24]; strcpy(full, v); val_cut = 0;
                    int x0; const felucca_font_t *ft = val_fit(pg, k, v, &x0);
                    if (val_cut) { __builtin_printf("CUT SHORT %s K%d: \"%s\" shown as \"%s\"\n", PAGE_NAME[pg], k + 1, full, v); n++; }   /* (v3.4: letters dropped count too) */
                    int w = text_w(ft, v) - (ft == &FONT_XS), over = x0 + w - (60 * k + (room > 56 ? 118 : 58));
                    if (k > 0 && 60 * k + 2 - x0 > over) over = 60 * k + 2 - x0;
                    if (x0 + w > 238 && x0 + w - 238 > over) over = x0 + w - 238;
                    if (over > worst) { worst = over; { int j = 0; do wv[j] = v[j]; while (v[j++]); } }
                    knob_text(pg, k, v);                 /* (the focus line: at least the value alone fits) */
                    int fw = 6 + text_w(&FONT_B, v);
                    if (fw - 236 > fworst) { fworst = fw - 236; { int j = 0; do fv[j] = v[j]; while (v[j++]); } }
                    knob_turn(k, 1);
                }
            }
            if (worst > 0) { __builtin_printf("OVERLAP %s K%d %s: the value \"%s\" %d px past its room\n", PAGE_NAME[pg], k + 1, nm, wv, worst); n++; }
            if (fworst > 0) { __builtin_printf("OVERLAP %s K%d %s: turned, \"%s %s\" %d px past the edge\n", PAGE_NAME[pg], k + 1, nm, nm, fv, fworst); n++; }
        }
    }
    pages_all = 0; set = keep; ui.page = kp; ui.sel = ks; ui.slot = kslot; ui.lfo = klfo; ui.knob_at = 0;
    {   int worst = 0; uint32_t ws = 0;          /* (the header: every patch name, with its *, clear of the beat's box) */
        for (uint32_t sd = 0; sd < 200000u; sd++) { char t[40]; patch_name(sd * 2654435761u, t); text_cat(t, "*"); int w = text_w(&FONT_B, t); if (w > worst) { worst = w; ws = sd * 2654435761u; } }
        if (4 + worst > BEAT_X - 4) { char t[40]; patch_name(ws, t); __builtin_printf("OVERLAP the header: the name \"%s*\" %d px, into the beat's box\n", t, worst); n++; }
    }
    {   int worst = 0; uint32_t ws = 0;          /* (the PATCHES list: "99  NAME" inside its box) */
        for (uint32_t sd = 0; sd < 200000u; sd++) { char t[40] = "99  ", nm[32]; patch_name(sd * 2654435761u, nm); text_cat(t, nm); int w = text_w(&FONT_S, t); if (w > worst) { worst = w; ws = sd * 2654435761u; } }
        if (16 + worst > 228) { char t[40]; patch_name(ws, t); __builtin_printf("OVERLAP the PATCHES list: \"99  %s\" %d px, past its box\n", t, worst); n++; }
    }
    return n;
}

int app_expect(const char *what, int *got)
{
    if (!strcmp(what, "overlaps")) { *got = text_check(); return 1; }
    if (!strncmp(what, "tw", 2) && strchr(what, ':')) {   /* (tw:TEXT the small font's width, twb: the bold's, twm: the
                                                  * medium's, tws: the S; _ for a space) */
        char t[40]; int i = 0; const char *q = strchr(what, ':') + 1;
        for (; q[i] && i < 39; i++) t[i] = q[i] == '_' ? ' ' : q[i];
        t[i] = 0;
        const felucca_font_t *ft = what[2] == 'b' ? &FONT_B : what[2] == 'm' ? &FONT_M : what[2] == 's' ? &FONT_S : &FONT_XS;
        *got = text_w(ft, t); return 1;
    }
    if (!strncmp(what, "live.", 5)) {            /* (v2.8: a setting as it plays, the clip's locks over it: live.lp) */
        static Patch kept; kept = set.cur; set.cur = eng.live; const int r = app_expect(what + 5, got); set.cur = kept; return r; }
    if (!strncmp(what, "keylit", 6)) { static const uint8_t WKM[16] = PLAT_WHITE_KEYS; *got = klit_now >> WKM[(atoi(what + 6) - 1) & 15] & 1; return 1; }   /* (white key N, from 1) */
    if (!strncmp(what, "keyflash", 8)) { *got = (klit_flash >> ((atoi(what + 8) - 1) & 15) & 1); return 1; }   /* (white key N going on and off this last second) */
    if (!strcmp(what, "clipleft")) { *got = engine_clip_left(&eng); return 1; }
    if (!strcmp(what, "chain")) *got = lk.nchain;
    else if (!strcmp(what, "locks")) *got = locks_count(&lk, -1);
    else if (!strncmp(what, "locksof", 7)) *got = locks_count(&lk, atoi(what + 7) - 1);
    else if (!strcmp(what, "lp")) *got = set.cur.lp;
    else if (!strcmp(what, "reso")) *got = set.cur.reso;
    else if (!strcmp(what, "key")) *got = set.cur.key;
    else if (!strncmp(what, "lvl", 3)) *got = set.cur.s[atoi(what + 3) & 3].level;
    else if (!strncmp(what, "typ", 3) && what[3] >= '0' && what[3] <= '3') *got = set.cur.s[what[3] - '0'].type;
    else if (!strcmp(what, "plays0")) *got = set.cur.q[0].to[0] * 10 + set.cur.q[0].to[1];
    else if (!strcmp(what, "page")) *got = ui.page;
    else if (!strcmp(what, "sel")) *got = ui.sel;
    else if (!strcmp(what, "slot")) *got = ui.slot;
    else if (!strcmp(what, "nsaved")) *got = set.nsaved;
    else if (!strcmp(what, "saved")) *got = set.slot == 255 ? -1 : set.slot;
    else if (!strcmp(what, "playing")) *got = set.playing;
    else if (!strcmp(what, "dirty")) *got = set_dirty;
    else if (!strcmp(what, "seed")) *got = (int)(set.cur.seed & 0x7FFFFFFF);
    else if (!strcmp(what, "pseed")) *got = (int)(set.cur.pseed & 0x7FFFFFFF);
    else if (!strcmp(what, "tempo")) *got = 40 + set.cur.tempo;
    else if (!strcmp(what, "mood")) *got = set.cur.mood;
    else if (!strcmp(what, "activity")) *got = set.cur.activity;
    else if (!strcmp(what, "evolve")) *got = set.cur.evolve;
    else if (!strcmp(what, "drift")) *got = set.cur.drift;
    else if (!strcmp(what, "tangle")) *got = set.cur.tangle;
    else if (!strcmp(what, "drvtype")) *got = set.cur.drvtype;
    else if (!strcmp(what, "lofitype")) *got = set.cur.lofitype;
    else if (!strcmp(what, "cmptype")) *got = set.cur.cmptype;
    else if (!strcmp(what, "chorus")) *got = set.cur.drive;
    else if (!strcmp(what, "markseed")) { mark_seed_v = set.cur.seed; *got = 0; }
    else if (!strcmp(what, "markall")) { mark_p = set.cur; *got = 0; }   /* (the patch noted whole: which parts a roll kept) */
    else if (!strcmp(what, "sametypes")) { int k = 1; for (int i = 0; i < NSRC; i++) k &= set.cur.s[i].type == mark_p.s[i].type && set.cur.s[i].octave == mark_p.s[i].octave && set.cur.s[i].ratio == mark_p.s[i].ratio && set.cur.s[i].level == mark_p.s[i].level; *got = k; }
    else if (!strcmp(what, "sametimbres")) { int k = 1; for (int i = 0; i < NSRC; i++) k &= set.cur.s[i].shape == mark_p.s[i].shape && set.cur.s[i].var == mark_p.s[i].var; *got = k; }
    else if (!strcmp(what, "sameenv")) { const Patch *a = &set.cur, *b = &mark_p; *got = a->vca == b->vca && a->attack == b->attack && a->decay == b->decay && a->lp == b->lp && a->reso == b->reso && a->hp == b->hp && a->fattack == b->fattack && a->fdecay == b->fdecay && a->squelch == b->squelch && a->keytrk == b->keytrk; }
    else if (!strcmp(what, "samelfos")) *got = !memcmp(set.cur.l, mark_p.l, sizeof mark_p.l);
    else if (!strcmp(what, "samecables")) { int k = 1; for (int i = 0; i < NCAB; i++) k &= !memcmp(pcab_c(&set.cur, i), pcab_c(&mark_p, i), sizeof(Cable)); *got = k; }
    else if (!strcmp(what, "sameseqs")) { int k = 1; for (int i = 0; i < NSEQ; i++) k &= set.cur.q[i].gen == mark_p.q[i].gen && set.cur.q[i].len == mark_p.q[i].len && set.cur.q[i].rate == mark_p.q[i].rate && set.cur.q[i].range == mark_p.q[i].range; *got = k; }
    else if (!strcmp(what, "samefx")) *got = set.cur.drive == mark_p.drive && set.cur.lofi == mark_p.lofi && set.cur.comp == mark_p.comp && set.cur.cmptype == mark_p.cmptype;
    else if (!strcmp(what, "sameseed")) { *got = set.cur.seed == mark_seed_v; }
    else if (!strcmp(what, "panning")) *got = set.cur.panning;
    else if (!strcmp(what, "fattack")) *got = set.cur.fattack;
    else if (!strcmp(what, "keytrk")) *got = set.cur.keytrk;
    else if (!strcmp(what, "vca")) *got = set.cur.vca;
    else if (!strcmp(what, "vmode")) *got = set.cur.vmode;
    else if (!strcmp(what, "acc0")) *got = set.cur.q[0].accent;
    else if (!strcmp(what, "range0")) *got = set.cur.q[0].range;
    else if (!strcmp(what, "root0")) *got = set.cur.q[0].root;
    else if (!strcmp(what, "slide1")) *got = set.cur.q[1].slide;
    else if (!strcmp(what, "shift")) *got = set.cur.shift;
    else if (!strcmp(what, "shmix")) *got = set.cur.shmix;
    else if (!strcmp(what, "dyn")) *got = set.cur.dyn;
    else if (!strcmp(what, "brk")) *got = set.cur.brk;
    else if (!strcmp(what, "algo")) *got = set.cur.algo;
    else if (!strcmp(what, "prog")) *got = set.cur.prog;
    else if (!strcmp(what, "samemark")) { Patch x = mark_p; x.tempo = set.cur.tempo; x.lowcut = set.cur.lowcut; x.arr = set.cur.arr; x.cr = set.cur.cr;   /* (all of it, but what CLEAR CHANGES leaves) */
        for (int q = 0; q < NSEQ; q++) x.q[q].muts = set.cur.q[q].muts;
        *got = !memcmp(&x, &set.cur, sizeof x); }
    else if (!strcmp(what, "cleansame")) *got = clean_same(0);   /* (CLEAR CHANGES: nothing turned since it arrived) */
    else if (!strcmp(what, "lpnot66")) *got = set.cur.lp != 66;
    else if (!strcmp(what, "arr")) *got = set.cur.arr;
    else if (!strcmp(what, "cr")) *got = set.cur.cr;
    else if (!strncmp(what, "salgo", 5) && what[5] >= '0' && what[5] < '0' + NSAVED) *got = set.saved[what[5] - '0'].algo;   /* (a saved patch's) */
    else if (!strncmp(what, "sseed", 5) && what[5] >= '0' && what[5] < '0' + NSAVED) *got = (int)set.saved[what[5] - '0'].seed;
    else if (!strcmp(what, "progbars")) *got = set.cur.prog_bars;
    else if (!strcmp(what, "lowcut")) *got = set.cur.lowcut;
    else if (!strcmp(what, "width")) *got = set.cur.width;
    else if (!strcmp(what, "ltrig0")) *got = set.cur.ltrig[0];
    else if (!strcmp(what, "lrate0")) *got = set.cur.l[0].rate;
    else if (!strcmp(what, "rate0")) *got = set.cur.q[0].rate;
    else if (!strcmp(what, "lane0amt")) *got = set.cur.q[0].lane_amt;
    else if (!strcmp(what, "lane1amt")) *got = set.cur.q[1].lane_amt;
    else if (!strcmp(what, "pers")) *got = set.cur.pers;
    else if (!strcmp(what, "clean")) *got = eng.clean;
    else if (!strcmp(what, "style")) *got = style_val();
    else if (!strcmp(what, "vis")) *got = VIS;
    else if (!strcmp(what, "zoom")) *got = set.zoom;
    else if (!strcmp(what, "sync")) *got = set.sync;
    else if (!strcmp(what, "thru")) *got = CLK_THRU;
    else if (!strcmp(what, "bt_on")) *got = (int)BT_MODE;
    else if (!strcmp(what, "hist")) *got = hist_n;
    else if (!strcmp(what, "pend")) *got = eng.pend_on;
    else if (!strcmp(what, "heard")) *got = (int)eng.er_notes;
    else if (!strcmp(what, "audible")) *got = engine_audible(&eng);
    else if (!strcmp(what, "puauto")) *got = eng.pu_auto != 0;
    else if (!strcmp(what, "kicks")) *got = (int)eng.er_kick;
    else if (!strcmp(what, "keysdown")) *got = eng.keys_down;
    else if (!strcmp(what, "clip")) *got = eng.clip + 1;
    else if (!strcmp(what, "arrlatch")) *got = eng.arr_latch;
    else if (!strcmp(what, "clipmoved")) *got = eng.clip_ord > 3 || (set.cur.arr == ARR_RANDOM && eng.clip_t0 >= (uint32_t)(32 * TPB));   /* (RANDOM: eight bars in or more) */
    else if (!strncmp(what, "clipvar", 7)) *got = (set.cur.ext[1 + (atoi(what + 7) & 15) / 2] >> ((atoi(what + 7) & 1) * 4)) & 15;
    else if (!strcmp(what, "arr")) *got = set.cur.arr;
    else if (!strcmp(what, "clipafter")) *got = engine_clip_after(&eng) + 1;
    else if (!strcmp(what, "clipnext")) *got = eng.clip_next + 1;
    else if (!strcmp(what, "cmute")) *got = eng.cmute[0] | eng.cmute[1] << 1 | eng.cmute[2] << 2 | eng.cmute[3] << 3;
    else if (!strcmp(what, "ext0")) *got = set.cur.ext[0] & 1;
    else if (!strncmp(what, "spc", 3)) *got = spc_get(&set.cur, atoi(what + 3) % NUM_SPC);
    else if (!strcmp(what, "savedsends")) { int k = 0; for (int i = 0; i < set.nsaved; i++) for (int o = 0; o < NSRC; o++) k += set.saved[i].s[o].rsend + set.saved[i].s[o].esend; *got = k; }
    else if (!strcmp(what, "ramount")) *got = send_amount(&set.cur, 0);
    else if (!strcmp(what, "eamount")) *got = send_amount(&set.cur, 1);
    else if (!strncmp(what, "rsend", 5)) *got = set.cur.s[atoi(what + 5) & 3].rsend;
    else if (!strncmp(what, "esend", 5)) *got = set.cur.s[atoi(what + 5) & 3].esend;
    else if (!strcmp(what, "ext0all")) *got = set.cur.ext[0];
    else if (!strcmp(what, "kbdoct")) *got = ui.oct;
    else if (!strcmp(what, "cables")) *got = patch_ncables(&set.cur);
    else if (!strcmp(what, "clockbpm")) *got = (int)(eng.bpm + 0.5f);
    else if (!strcmp(what, "beatlag")) {
        float err = clk_beat() - eng.beat; err -= 4.0f * fm_floorf(err * 0.25f + 0.5f);
        *got = (int)(err * 100.0f + (err < 0 ? -0.5f : 0.5f));
    }
    else if (!strcmp(what, "kick4")) *got = (set.cur.s[1].sflags & SX_KICK) != 0;
    else if (!strcmp(what, "clkoff")) *got = clk_off;
    else if (!strcmp(what, "clkpos")) *got = (int)(clk_n % 96u);
    else if (!strcmp(what, "type")) *got = set.cur.s[ui.sel].type;
    else if (!strcmp(what, "setver")) *got = set.ver;
    else if (!strcmp(what, "seqlen0")) *got = set.cur.q[0].len;
    else if (!strcmp(what, "seqlen1")) *got = set.cur.q[1].len;
    else if (!strcmp(what, "seqgen0")) *got = set.cur.q[0].gen;
    else if (!strcmp(what, "web")) *got = (set.cur.ext[0] & EXT_WEB) != 0;
    else if (!strcmp(what, "webraw")) *got = set.cur.q[0].gen >= WEB_SHORT;
    else if (!strcmp(what, "webchance")) *got = set.cur.q[0].density;
    else if (!strcmp(what, "webforget")) *got = set.cur.q[1].slide;
    else if (!strcmp(what, "notes")) { static uint32_t was; *got = (int)(eng.ntrig - was); was = eng.ntrig; }   /* (since last asked) */
    else if (!strcmp(what, "played")) { static uint32_t was; *got = eng.ntrig - was > 3u; was = eng.ntrig; }   /* (more than three notes since last asked) */
    else if (!strcmp(what, "cab0amt")) *got = set.cur.c[0].amt;
    else if (!strcmp(what, "lfo0depth")) *got = set.cur.l[0].depth;
    else if (!strncmp(what, "level", 5)) *got = set.cur.s[atoi(what + 5) & 3].level;
    else if (!strncmp(what, "sent", 4)) *got = set.saved[0].s[atoi(what + 4) & 3].ent;   /* (the first saved patch's ENTROPY) */
    else if (!strncmp(what, "ent", 3)) *got = set.cur.s[atoi(what + 3) & 3].ent;
    else if (!strcmp(what, "slofitype")) *got = set.saved[0].lofitype;
    else if (!strncmp(what, "oct", 3)) *got = set.cur.s[atoi(what + 3) & 3].octave;
    else if (!strncmp(what, "events", 6)) *got = eng.events[atoi(what + 6) & 3];
    else if (!strncmp(what, "mute", 4)) *got = eng.mute[atoi(what + 4) & 3];
    else if (!strncmp(what, "rnd", 3)) *got = eng.rnd_bits[atoi(what + 3) & 3];
    else if (!strcmp(what, "pu")) *got = eng.pu;
    else if (!strcmp(what, "spoil")) { set.saved[1].s[0].type = 250; set.sync = 9; *got = 1; }   /* (the second saved patch and a setting made nonsense) */
    else if (!strncmp(what, "sseed", 5)) *got = (int)(set.saved[atoi(what + 5) % NSAVED].seed & 0xFFFFFFu);
    else if (!strcmp(what, "marksaved")) { mark_s[0] = set.saved[0]; mark_s[1] = set.saved[2]; *got = 0; }
    else if (!strcmp(what, "samesaved")) *got = !memcmp(&mark_s[0], &set.saved[0], sizeof(Patch)) && !memcmp(&mark_s[1], &set.saved[2], sizeof(Patch));   /* (the first and the third) */
    else if (!strcmp(what, "markpend")) { mark_s[0] = eng.pend; *got = eng.pend_on; }
    else if (!strcmp(what, "pendslots")) {      /* (how many of the waiting roll's cables and LFOs have changed since) */
        *got = 0; for (int i = 0; i < NCAB; i++) *got += memcmp(pcab(&eng.pend, i), pcab(&mark_s[0], i), sizeof(Cable)) != 0;
        for (int i = 0; i < NLFO; i++) *got += memcmp(&eng.pend.l[i], &mark_s[0].l[i], sizeof eng.pend.l[i]) != 0; }
    else if (!strcmp(what, "gain")) *got = (int)(gain_now * 1000.0f);   /* (what the output's turned by: 0 a save's fade, or the MASTER down) */
    else if (!strcmp(what, "holds")) *got = (save_hold != 0) | (save_pending != 0) << 1 | (muted != 0) << 2;
    else if (!strcmp(what, "bad")) {            /* (the sweep's: what must always hold: 1 the patch sound, 2 the saved ones, 4 a waiting one, 8 a black
                                                  * key's effect only with a key down or latched, 16 the clip's locks sound, 32 one that loads as it's kept) */
        int b = !patch_ok(&set.cur); for (int i = 0; i < set.nsaved; i++) if (!patch_ok(&set.saved[i])) b |= 2;
        if (eng.pend_on && !patch_ok(&eng.pend)) b |= 4;
        if (eng.pu && !ui.lat1) { static const uint8_t BKL[11] = PLAT_BLACK_KEYS; int any = 0; for (int k = 0; k < 11; k++) any |= ui.keys >> BKL[k] & 1u; if (!any) b |= 8; }
        for (int i = 0; i < NLOCK; i++) if (lk.l[i].clip != 255 && (lk.l[i].clip & 15) >= NCLIP) b |= 16;
        static Patch t; for (int i = -1; i < set.nsaved; i++) { const Patch *p = i < 0 ? &set.cur : &set.saved[i]; t = *p; pers_pack(&t); if (!patch_ok(&t)) b |= 32; pers_unpack(&t); if (memcmp(&t, p, sizeof t)) b |= 32; }
        *got = b;
    }
    else if (!strcmp(what, "keyrec")) *got = patch_keys;
    else if (!strcmp(what, "keypatched")) { *got = 0; for (int i = 0; i < NLFO; i++) *got += set.cur.l[i].to >= DST_KEY && set.cur.l[i].depth; for (int i = 0; i < NCAB; i++) *got += pcab(&set.cur, i)->on && pcab(&set.cur, i)->to >= DST_KEY; }
    else if (!strcmp(what, "mxseen")) { *got = (int)mx_seen; mx_seen = 0; }   /* (a bit a key, left to right) */
    else if (!strcmp(what, "mxlit")) { static const uint8_t BKL[11] = PLAT_BLACK_KEYS; *got = 1; for (int k = 0; k < 11; k++) if ((eng.mx_now >> k & 1u) && !(klit_now >> BKL[k] & 1u)) *got = 0; }
    else if (!strncmp(what, "lfoto", 5)) *got = set.cur.l[atoi(what + 5) % NLFO].to;
    else if (!strncmp(what, "slfoto", 6)) *got = set.saved[0].l[atoi(what + 6) % NLFO].to;
    else if (!strncmp(what, "laneto", 6)) *got = set.cur.q[atoi(what + 6) & 1].lane_to;
    else if (!strncmp(what, "cabto", 5)) *got = pcab(&set.cur, atoi(what + 5) % NCAB)->to;
    else if (!strcmp(what, "flags")) *got = (set.cur.s[0].sflags & 0xFC) | (set.cur.s[1].sflags & 0xF2) | (set.cur.s[2].sflags & 0xFE) | (set.cur.s[3].sflags & 0xFE);   /* (what pers_pack keeps the black keys in) */
    else if (!strcmp(what, "drone")) *got = (int)(dr.wet * 100.0f + 0.5f);   /* (FREEZE: how far its drone has come in; its partials) */
    else if (!strcmp(what, "under")) *got = eng.frz_under;       /* (the music back over it; the voices' own level) */
    else if (!strcmp(what, "ghost")) *got = dr.ghost;
    else if (!strcmp(what, "voices")) *got = (int)(dr.dry * 100.0f + 0.5f);
    else if (!strncmp(what, "frz", 3) && what[3]) *got = frz_get((what[3] - '0') & 3);
    else if (!strcmp(what, "partials")) *got = dr.on ? dr.n >= 8 : 0;
    else if (!strcmp(what, "trail")) *got = (int)(eng.trl[0] * 100.0f + 0.5f);
    else if (!strcmp(what, "trailecho")) *got = (int)(eng.trl[1] * 100.0f + 0.5f);
    else if (!strncmp(what, "pux", 3) && what[3]) *got = (int)(eng.pu_x[(what[3] - '0') % NPX] * 100.0f + 0.5f);   /* (how far a black key's "full" has come) */
    else if (!strcmp(what, "keyoct")) *got = ui.oct;
    else if (!strcmp(what, "muts")) *got = set.cur.q[0].muts + set.cur.q[1].muts;
    else return 0;
    return 1;
}
#endif
