/* SPDX-License-Identifier: MPL-2.0 */
/* Bubble Gardens: the patch (patch.h): its names and tables, and REC's dealing, personality by personality. */
#include "patch.h"

const char *const SRC_NAME[NSRC] = { "A", "B", "C", "D" };
const char *const TYPE_NAME[NUM_TYPES] = { "ANALOG", "SINE", "FOLD", "FM", "SYNC", "NOISE", "STRING", "PING", "SUB", "BUBBLE", "VOICE", "BITS", "KEYS", "REESE", "BOWED", "CZ", "WAVETABLE", "SCANNED", "MODAL", "CHAOS", "GRAINS",
                                           "LOGIC", "TERRAIN",
                                          "CRACKLE", "RAIN", "HISS", "WIND", "GLASS", "RUMBLE", "DIGITAL", "METAL", "BREATH",
                                          "808", "BONGO", "SPECTRAL", "FREEZE" };
const char *const TYPE_SHORT[NUM_TYPES] = { "ANLG", "SINE", "FOLD", "FM", "SYNC", "NOIS", "STRG", "PING", "SUB", "BUBL", "VOX", "BITS", "KEYS", "REES", "BOW", "CZ", "WAVE", "SCAN", "MODL", "CHAO", "GRN", "LOGC", "TERR", "CRKL", "RAIN", "HISS", "WIND", "GLAS", "RUMB", "DIGI", "METL", "BRTH", "808", "BONG", "SPEC", "FRZ" };
const char *const KIND_NAME[NKINDS] = { "FM", "PM", "SHAPE", "RING", "SYNC" };
const char *const VCA_NAME[NUM_VCA] = { "ENV", "GATE", "DRONE", "LEGATO" };
const char *const RATIO_NAME[NUM_RATIOS] = { "1:1", "2:1", "3:1", "4:1", "1:2", "3:2", "4:3", "5:4", "7:4", "1.41", "2.76", "3.53" };
const float RATIO_MUL[NUM_RATIOS] = { 1.0f, 2.0f, 3.0f, 4.0f, 0.5f, 1.5f, 1.33333f, 1.25f, 1.75f, 1.41421f, 2.76f, 3.53f };
/* ALGORITHMS, the DX100's (TX81Z's): A B C D as operators 1 2 3 4; who modulates whom */
const char *const ALGO_NAME[NUM_ALGOS] = { "OFF", "1 CHAIN", "2 BRANCH", "3 TWO INTO 1", "4 TWO STACKS", "5 TWO PAIRS", "6 ONE TO THREE",
                                           "7 PAIR + TWO", "8 ALL FOUR" };
#define M_(a, b, c, d) { a, b, c, d }
const uint8_t ALGO_MODS[NUM_ALGOS][NSRC] = {
    M_(0, 0, 0, 0),
    M_(2, 4, 8, 0),        /* 1: D > C > B > A */
    M_(2, 12, 0, 0),       /* 2: C and D > B > A */
    M_(10, 4, 0, 0),       /* 3: C > B > A, D > A */
    M_(6, 0, 8, 0),        /* 4: D > C > A, B > A */
    M_(2, 0, 8, 0),        /* 5: B > A, D > C */
    M_(8, 8, 8, 0),        /* 6: D > A, B and C */
    M_(0, 0, 8, 0),        /* 7: D > C; A and B alone */
    M_(0, 0, 0, 0),        /* 8: all four heard */
};
#undef M_
int algo_is_mod(int algo, int s) { if (algo <= 0 || algo >= NUM_ALGOS) return 0; for (int c = 0; c < NSRC; c++) if (ALGO_MODS[algo][c] >> s & 1u) return 1; return 0; }
int algo_root(int algo, int s)
{
    for (int g = 0; g < NSRC && algo_is_mod(algo, s); g++)
        for (int c = 0; c < NSRC; c++) if (ALGO_MODS[algo][c] >> s & 1u) { s = c; break; }
    return s;
}
/* PROGRESSIONS (v1.4, the owner's: riffs, and chords under them): the sequencers' notes moved through the scale with the
 * chord, each chord one, two or four bars, from tick 0 (the bar Expectation Reality's on); roman numerals as the scale's
 * degrees (in a minor key, i VI III VII is Am F C G in A minor) */
const char *const PROG_NAME[NUM_PROGS] = { "OFF", "I VI III VII", "I IV VI V", "I VII VI VII", "I I VI VII", "I III VII IV",
                                           "I VI", "I IV", "I VII" };
const int8_t PROG_DEG[NUM_PROGS][4] = {
    { 0, 0, 0, 0 }, { 0, -2, 2, -1 }, { 0, 3, -2, -3 }, { 0, -1, -2, -1 }, { 0, 0, -2, -1 }, { 0, 2, -1, 3 },
    { 0, -2, 0, -2 }, { 0, 3, 0, 3 }, { 0, -1, 0, -1 } };
const char *const ARR_NAME[NUM_ARR] = { "OFF", "16 BARS", "32 BARS", "64 BARS", "RANDOM" };
const char *const CR_NAME[NUM_CR] = { "OFF", "1/2 BAR", "1 BAR", "2 BARS", "RANDOM" };

int prog_off(const Patch *p, uint32_t tick)
{
    if (!p->prog || p->prog >= NUM_PROGS) return 0;
    uint32_t bar = tick / (uint32_t)(4 * TPB);
    return PROG_DEG[p->prog][(bar >> (p->prog_bars > 2 ? 2 : p->prog_bars)) & 3u];
}

const char *const VOICING_NAME[NUM_VOICINGS] = { "UNISON", "HOCKET", "HARMONY", "DRONE", "CANON", "SPLIT", "RANDOM", "CYCLE", "WAVE SEQ" };
const char *const LSHAPE_NAME[NUM_LSHAPES] = { "SINE", "TRIANGLE", "RAMP", "SAW", "SQUARE", "RANDOM", "SMOOTH", "SEQ 1", "SEQ 2", "FUNC 1", "FUNC 2", "SLEW 1", "SLEW 2", "VEL 1", "VEL 2" };
const char *const FROM_NAME[NFROM] = { "A", "B", "C", "D", "SEQ 1", "SEQ 2", "VEL 1", "VEL 2" };
const uint8_t FXTO[NFXTO] = { DST_CHORUS, DST_LOFI, DST_LTYPE, DST_COMP, DST_SHIFT, DST_SHMIX, DST_WIDTH };
const char *const REVERB_NAME[NUM_REVERBS] = { "ROOM", "SPRING", "AMBIENT", "REVERSE", "GRAINS" };
const char *const ECHO_NAME[NUM_ECHOS] = { "CLEAN", "PING PONG", "TAPE" };
const char *const ETIME_NAME[NUM_ETIMES] = { "15 MS", "40 MS", "90 MS", "1/32", "1/16T", "1/16", "1/8T", "3/32", "1/8", "1/4T", "3/16", "1/4", "5/16", "1/2T", "3/8", "1/2" };
const float ETIME_VAL[NUM_ETIMES] = { -0.015f, -0.040f, -0.090f, 0.125f, 1.0f / 6.0f, 0.25f, 1.0f / 3.0f, 0.375f, 0.5f, 2.0f / 3.0f, 0.75f, 1.0f, 1.25f, 4.0f / 3.0f, 1.5f, 2.0f };
/* (each one's byte, its lowest bit, its bits, and what 0 stands for) */
static const struct { uint8_t at, sh, bits, def; } SPCF[NUM_SPC] = { { 0, 1, 3, 0 }, { 9, 0, 4, 6 }, { 9, 4, 4, 9 }, { 11, 0, 4, 0 }, { 0, 4, 2, 0 }, { 10, 0, 4, 10 }, { 10, 4, 4, 6 }, { 11, 4, 4, 0 } };
_Static_assert(sizeof(Patch) <= 256, "a lock names a patch's byte in one");
int spc_get(const Patch *p, int w)
{
    int m = (1 << SPCF[w].bits) - 1, v = ((p->ext[SPCF[w].at] >> SPCF[w].sh) & m) ^ SPCF[w].def;
    if (w == SPC_RVEL || w == SPC_EVEL) { if (v > 7) v -= 16; return v < -7 ? -7 : v; }
    if (w == SPC_RTYPE) return v % NUM_REVERBS;
    return w == SPC_ETYPE ? v % NUM_ECHOS : v;
}
void spc_set(Patch *p, int w, int v)
{
    int m = (1 << SPCF[w].bits) - 1; uint8_t *b = &p->ext[SPCF[w].at];
    *b = (uint8_t)((*b & ~(m << SPCF[w].sh)) | (((v & m) ^ SPCF[w].def) << SPCF[w].sh));
}
const char *const LRATE_NAME[NUM_LRATES] = { "4 BARS", "2 BARS", "1 BAR", "1/2", "1/4", "1/8", "1/16", "1/4T", "1/8T", "1/16T",
                                             "0.05 HZ", "0.1 HZ", "0.25 HZ", "0.6 HZ", "1.5 HZ", "4 HZ", "9 HZ", "20 HZ", "45 HZ", "110 HZ",
                                             "8 BARS", "16 BARS", "32 BARS" };
const float LRATE_VAL[NUM_LRATES] = { 16.0f, 8.0f, 4.0f, 2.0f, 1.0f, 0.5f, 0.25f, 0.666667f, 0.333333f, 0.166667f,
                                      0.05f, 0.1f, 0.25f, 0.6f, 1.5f, 4.0f, 9.0f, 20.0f, 45.0f, 110.0f, 32.0f, 64.0f, 128.0f };
const uint8_t LRATE_ORD[NUM_LRATES] = { 22, 21, 20, 0, 1, 2, 3, 4, 7, 5, 8, 6, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19 };   /* (32 bars
                                                  * down to 1/16T, then free from 0.05 Hz up) */
const char *const LTRIG_NAME[NUM_LTRIG] = { "OFF", "SEQ 1", "SEQ 2", "ANY NOTE" };
const char *const CHORUS_NAME[NUM_CHORUS] = { "JUNO I", "JUNO II", "ENSEMBLE", "WARBLE", "VHS" };
const char *const CMODE_NAME[NUM_CMODES] = { "GLUE", "SP-404", "FOLD" };
const char *const PERS_NAME[NUM_PERS] = { "FIZZ", "BLOOM", "TEMPLE", "SWAMP", "DIMENSIONS", "ENTITY" };
const uint8_t PERS_TEMPO[NUM_PERS] = { 140, 130, 65, 85, 116, 140 };
int patch_cab_max = 10;   /* (Expectation Reality's: BRAINDANCE, FLOORS, CLOUDS, IMPLODE) */
const char *const LOWCUT_NAME[NUM_LOWCUTS] = { "OFF", "60 HZ", "90 HZ", "120 HZ", "160 HZ", "220 HZ" };
const float LOWCUT_HZ[NUM_LOWCUTS] = { 20.0f, 60.0f, 90.0f, 120.0f, 160.0f, 220.0f };

static int clampi(int x, int lo, int hi) { return x < lo ? lo : x > hi ? hi : x; }

static const char *const KEYD_NAME[NKEYD] = { "H-PASS", "REVERB", "ECHO", "OCT DN", "OCT UP", "CABLES", "LFOS", "FREEZE", "STUTTER", "SCATTER", "L-PASS" };
void dst_text(int dst, char *out)
{
    const char *a = "", *b;
    if (dst < DST_LP) { a = SRC_NAME[dst / NKINDS]; b = KIND_NAME[dst % NKINDS]; }
    else if (dst == DST_LP) b = "LOW-PASS";
    else if (dst == DST_HP) b = "HIGH-PASS";
    else if (dst == DST_RESO) b = "RESONANCE";
    else if (dst < DST_LEVEL) { a = SRC_NAME[(dst - DST_PAN) % NSRC]; b = "PAN"; }
    else if (dst == DST_DECAY) b = "DECAY";
    else if (dst == DST_FDECAY) b = "F.DECAY";
    else if (dst == DST_ATTACK) b = "ATTACK";
    else if (dst == DST_FATTACK) b = "F.ATTACK";
    else if (dst == DST_SQUELCH) b = "SQUELCH";
    else if (dst == DST_CHORUS) b = "CHORUS";
    else if (dst == DST_LOFI) b = "LO-FI";
    else if (dst == DST_SHIFT) b = "SHIFT";
    else if (dst == DST_WIDTH) b = "WIDTH";
    else if (dst == DST_TANGLE) b = "TANGLE";
    else if (dst >= DST_GATE1 && dst < DST_BUSY1) b = dst == DST_GATE1 ? "GATE 1" : "GATE 2";
    else if (dst >= DST_BUSY1 && dst < DST_COMP) b = dst == DST_BUSY1 ? "BUSY 1" : "BUSY 2";
    else if (dst == DST_COMP) b = "COMP";
    else if (dst == DST_SHMIX) b = "SHIFT MIX";
    else if (dst == DST_LTYPE) b = "LO-FI TYPE";
    else if (dst == DST_SWING) b = "SWING";
    else if (dst >= DST_RATE1 && dst < DST_ACC1) b = dst == DST_RATE1 ? "RATE 1" : "RATE 2";
    else if (dst >= DST_ACC1 && dst < DST_VECX) b = dst == DST_ACC1 ? "ACCENT 1" : "ACCENT 2";
    else if (dst >= DST_EXC && dst < DST_FOL) { a = SRC_NAME[dst - DST_EXC]; b = "EXCITE"; }
    else if (dst >= DST_FOL && dst < DST_ENT) { a = SRC_NAME[dst - DST_FOL]; b = "FOLLOW"; }
    else if (dst >= DST_RVS && dst < DST_ECS) { a = SRC_NAME[dst - DST_RVS]; b = "REVERB"; }
    else if (dst >= DST_ECS && dst < DST_RDEC) { a = SRC_NAME[dst - DST_ECS]; b = "ECHO"; }
    else if (dst == DST_RDEC) b = "REV DECAY";
    else if (dst == DST_RTONE) b = "REV TONE";
    else if (dst == DST_ETIME) b = "ECHO TIME";
    else if (dst == DST_EREP) b = "FEEDBACK";
    else if (dst >= DST_ENT && dst < DST_RVS) { a = SRC_NAME[dst - DST_ENT]; b = "ENTROPY"; }
    else if (dst >= DST_KEY && dst < NCDST) { a = "KEY"; b = KEYD_NAME[dst - DST_KEY]; }
    else if (dst == DST_VECX) b = "VECTOR X";
    else if (dst == DST_VECY) b = "VECTOR Y";
    else { a = SRC_NAME[(dst - DST_LEVEL) % NSRC]; b = "LEVEL"; }
    int n = 0;
    while (*a) out[n++] = *a++;
    if (n) out[n++] = ' ';
    while (*b) out[n++] = *b++;
    out[n] = 0;
}

/* ------------------------------------------------------------------ the personalities' dealing */
typedef struct {
    uint8_t types[NUM_TYPES];            /* the heard sources' types, by weight */
    uint8_t mtypes[NUM_TYPES];           /* a hidden modulator's */
    uint8_t gens[NUM_GENS];
    uint8_t rates[NUM_RATES];
    uint8_t cab_lo, cab_hi;              /* cables */
    uint8_t kinds[6];                    /* a cable's kind: FM, PM, SHAPE, the FILTER's cutoffs, RING, SYNC */
    uint8_t lrates[NUM_LRATES];
    uint8_t lshapes[NUM_LSHAPES];
    uint8_t dec_lo, dec_hi, att_hi;
    uint8_t vca[NUM_VCA];
    uint8_t voicing[NUM_VOICINGS];
    uint8_t scales[NUM_SCALES];
    uint8_t sdrv_lo, sdrv_hi, swing_lo, swing_hi;   /* the sources' DRIVE; SWING */
    uint8_t mods;                        /* the chance (%) a pair's second source is a hidden modulator */
    uint8_t len_lo, len_hi, odd;         /* lengths; odd: the chance (%) of an odd one (polymeters) */
    uint8_t reso_hi, squelch_hi;
    int8_t root2;                        /* the second pair's root, degrees above the first's (plus a scale's octave) */
    uint8_t fx[8];                       /* the output's: DRIVE, LO-FI, COMP (each lo, hi); two spare */
} Prof;

/*                         types: ANLG SINE FOLD FM SYNC NOIS STRG PING SUB BUBL VOX BITS */
static const Prof PROF[NUM_PERS] = {
    {   /* FIZZ, beside BRAINDANCE: a long acid or classic-synth lead over a DX, Reese or SH-101 bass, tangled (its roles:
         * fizz_seqs, fizz_instrument) */
        { 3, 4, 3, 7, 4, 1, 2, 3, 1, 2, 2, 3, 0 }, { 2, 4, 1, 3, 1, 1, 0, 0, 2, 0, 0, 1, 0 },
        /* gens: EUC TUR MRK LOR BNC ORB LIF CHM PHS DRK MEL ACD ARP PRB RAT GLT MUT */
        { 2, 4, 1, 2, 2, 1, 3, 0, 1, 1, 0, 1, 1, 3, 4, 5, 3 },
        /* rates: 1/4 1/4T 1/8 3/16 1/8T 1/16 1/16T 1/32 */
        { 0, 0, 1, 2, 1, 5, 2, 2 },
        2, 4, { 0, 1, 5, 5, 0, 1 },             /* (fewer, gentler: the timbres and the filter, little FM: not crunchy) */
        /* lrates: tied 4B 2B 1B 1/2 1/4 1/8 1/16 1/4T 1/8T 1/16T; free .05 .1 .25 .6 1.5 4 9 20 45 110 */
        { 0, 0, 1, 2, 2, 3, 0, 1, 0, 0, 0, 0, 1, 1, 2, 2, 0, 0, 0, 0 },   /* (nothing faster than an eighth or 4 Hz: a fast LFO
                                                  * on a level or a timbre is a buzz, a cheap grit) */
        { 2, 1, 0, 0, 0, 2, 6, 1, 1 },          /* (smooth mostly, a few stepped) */
        38, 70, 10, { 7, 3, 1, 1 }, { 5, 2, 3, 1, 2, 1 },   /* (DECAY: longer tails, the owner's) */
        /* scales: MIN DOR PHR MAJ LYD MINP MAJP WHL HARM HIRA SUS HEX */
        { 3, 0, 5, 0, 0, 1, 0, 0, 4, 2, 0, 0 },   /* (v1.5, the owner's: "too light and jolly"; v1.7 "twee": Phrygian and
                                                  * harmonic minor most, the pentatonic rare, no Dorian) */
        10, 45, 0, 14, 45, 5, 16, 55, 80, 75, 7,
        { 20, 50, 0, 40, 30, 60, 40, 60 } },
    {   /* BLOOM, beside FLOORS: techno, a deep bassline and stabs or a plucked line on lengths against it (its roles:
         * bloom_seqs, bloom_instrument); round, not acid */
        { 6, 2, 4, 5, 3, 1, 1, 3, 3, 1, 2, 1, 1 }, { 3, 4, 1, 2, 1, 1, 0, 0, 2, 0, 0, 1, 0 },
        { 5, 4, 0, 0, 0, 0, 1, 0, 2, 0, 0, 6, 4, 1, 1, 0, 2 },
        { 0, 0, 2, 3, 0, 7, 1, 1 },
        1, 3, { 0, 0, 5, 5, 0, 0 },             /* (the timbres and the filter only: a clean tone) */
        { 3, 3, 3, 2, 2, 1, 1, 0, 1, 0, 0, 0, 1, 1, 1, 0, 0, 0, 0, 0 },
        { 2, 1, 1, 1, 1, 4, 5, 2, 1 },
        42, 75, 6, { 5, 5, 1, 4 }, { 5, 1, 3, 2, 2, 1 },   /* (DECAY: longer tails, the owner's) */
        { 5, 2, 4, 0, 0, 3, 0, 0, 1, 1, 0, 0 },   /* (v1.5: darker) */
        5, 30, 0, 6, 40, 5, 16, 70, 45, 30, 7,
        { 25, 55, 0, 15, 40, 70, 35, 55 } },
    {   /* TEMPLE, beside CLOUDS: always a DRONE (the voice open, the filter envelope swelling each note): slow merging
         * drones, a few long notes falling, now and then a bell; gentle cables */
        { 0, 7, 2, 2, 0, 0, 1, 1, 2, 0, 3, 0, 1, 0, 4, 0, 2 }, { 0, 6, 1, 2, 0, 0, 0, 0, 2, 0, 0, 0, 0 },   /* (smooth: sines, soft
                                                  * FM, vowels, bowed strings, soft wavetables) */
        /* gens: EUC TUR MRK LOR BNC ORB LIF CHM PHS DRK MEL ACD ARP PRB RAT GLT MUT CHD FALL */
        { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1 },   /* (FALL only: the home chord's notes) */
        { 6, 2, 1, 0, 0, 0, 0, 0 },
        2, 4, { 3, 4, 3, 2, 0, 0 },             /* (no ring, no sync: no clashing partials) */
        { 2, 2, 2, 1, 0, 0, 0, 0, 0, 0, 3, 3, 3, 2, 1, 0, 0, 0, 0, 0 },
        { 2, 1, 0, 0, 0, 0, 7, 0, 0 },           /* (smooth only: sine, triangle, wandering) */
        45, 92, 45, { 0, 0, 1, 0 }, { 3, 0, 1, 5, 2, 0 },
        /* scales: MIN DOR PHR MAJ LYD MINP MAJP WHL HARM HIRA SUS HEX (the consonant ones) */
        { 2, 2, 0, 3, 0, 2, 3, 0, 0, 0, 2, 0 },
        0, 0, 0, 10, 35, 12, 32, 40, 25, 35, 9,   /* (v1.5, the owner's: "too rough": no drive on a source, softer resonance) */
        { 5, 25, 0, 20, 20, 45, 30, 50 } },
    {   /* SWAMP, beside IMPLODE: lo-fi hip hop: dusty minor 7th chords on KEYS over a SUB, a Moog-ish saw lead gliding
         * above, swung, tape-worn (its roles dealt by swamp_roles) */
        { 4, 2, 0, 4, 0, 0, 1, 1, 3, 0, 1, 0, 6 }, { 1, 5, 0, 2, 0, 0, 0, 0, 1, 0, 0, 0, 0 },
        { 0, 0, 4, 0, 0, 0, 0, 0, 0, 3, 5, 0, 0, 0, 0, 0, 2 },
        { 1, 0, 4, 1, 2, 4, 0, 0 },
        3, 5, { 3, 4, 4, 3, 2, 1 },
        { 2, 3, 2, 1, 1, 0, 0, 0, 0, 0, 2, 2, 2, 1, 0, 0, 0, 0, 0, 0 },   /* (slow: bars, and under a hertz) */
        { 1, 1, 0, 0, 0, 2, 7, 1, 1 },
        30, 70, 15, { 0, 6, 0, 1 }, { 5, 1, 4, 1, 2, 0 },   /* (held: GATE or LEGATO, never a stab) */
        { 6, 2, 1, 0, 0, 0, 0, 0, 2, 0, 0, 0 },   /* (v1.7, the owner's: "twee, jolly": minor most, no major) */
        10, 40, 20, 55, 40, 8, 16, 20, 60, 70, 7,
        { 20, 45, 15, 50, 30, 60, 30, 50 } },
};

static int pick(Rng *r, const uint8_t *w, int n)
{
    int sum = 0; for (int i = 0; i < n; i++) sum += w[i];
    if (sum <= 0) return rng_int(r, n);
    int x = rng_int(r, sum);
    for (int i = 0; i < n; i++) { if (x < w[i]) return i; x -= w[i]; }
    return n - 1;
}
static int rr(Rng *r, int lo, int hi) { return lo + rng_int(r, hi - lo + 1); }

static const Prof *prof_of(const Patch *p) { return &PROF[p->pers % NUM_PERS]; }

/* is source s heard (its level up) or a hidden modulator (level 0: it only ever reaches the others through cables) */
static int hidden(const Patch *p, int s) { return p->s[s].level == 0; }

static int pitch_kind(Rng *r) { return rng_chance(r, 0.5f) ? K_FM : K_PM; }   /* (into a pitch: FM or PM, half and half) */

/* a cable's destination into oscillator `to`, by the personality's weights: its FM, PM, SHAPE, RING or SYNC, or the
 * voice's filter (the low-pass mostly). Noise never sets a pitch or a level: it would wash the notes away */
static int pick_dst(Rng *r, const Prof *pf, int to, int from_noise)
{
    for (int g = 0; g < 10; g++) {
        int k = pick(r, pf->kinds, 6);
        if (k == 3) return rng_chance(r, 0.75f) ? DST_LP : DST_HP;
        int kind = k < 3 ? k : k - 1;
        if (from_noise && (kind <= K_PM || kind == K_RING)) continue;
        return to * NKINDS + kind;
    }
    return DST_LP;
}

static int cable_exists(const Patch *p, int n, int from, int to)
{
    for (int i = 0; i < n; i++) if (pcab_c(p, i)->on && pcab_c(p, i)->from == from && pcab_c(p, i)->to == to) return 1;
    return 0;
}
static void add_cable(Patch *p, int *n, int from, int dst, int amt)
{
    if (*n >= NCAB || cable_exists(p, *n, from, dst)) return;
    Cable *c = pcab(p, (*n)++); c->on = 1; c->from = (uint8_t)from; c->to = (uint8_t)dst;
    c->amt = (uint8_t)clampi((amt * patch_cab_max + 42) / 85, 1, patch_cab_max);   /* (dealt gentle: up to patch_cab_max) */
}

/* the cables. Every roll an interacting instrument, not four oscillators side by side: each hidden modulator into
 * another's pitch; a chain of FM or PM through the others (one into the next, now and then back again: a loop, cross-
 * modulation); then the rest at random, from any oscillator into any input, itself included (feedback, held gentler) */
static void deal_cables(Patch *p, Rng *r)
{
    const Prof *pf = prof_of(p);
    memset(p->c, 0, sizeof p->c); memset(p->cx, 0, sizeof p->cx);
    int want = rr(r, pf->cab_lo, pf->cab_hi), n = 0;
    for (int s = 0; s < NSRC; s++) {
        if (!hidden(p, s)) continue;
        int to = (s + 1 + rng_int(r, 3)) % NSRC;
        int dst = p->s[s].type == T_NOISE ? (rng_chance(r, 0.5f) ? DST_LP : to * NKINDS + K_SHAPE) : to * NKINDS + (rng_chance(r, 0.8f) ? pitch_kind(r) : K_RING);
        add_cable(p, &n, s, dst, rr(r, 40, 85));
    }
    {   /* the chain: a random order of the four, each into the next's pitch */
        int ord[NSRC] = { 0, 1, 2, 3 };
        for (int i = NSRC - 1; i > 0; i--) { int j = rng_int(r, i + 1), t = ord[i]; ord[i] = ord[j]; ord[j] = t; }
        int links = 1 + rng_int(r, 3);
        for (int i = 0; i < links && n < want; i++) {
            int a = ord[i], b = ord[i + 1];
            if (p->s[a].type == T_NOISE) continue;
            add_cable(p, &n, a, b * NKINDS + (rng_chance(r, 0.8f) ? pitch_kind(r) : K_RING), rr(r, 25, 75));
            if (rng_chance(r, 0.35f) && p->s[b].type != T_NOISE && n < want) add_cable(p, &n, b, a * NKINDS + pitch_kind(r), rr(r, 15, 55));
        }
    }
    int guard = 0;
    while (n < want && guard++ < 40) {
        int from = rng_int(r, NSRC), to = rng_int(r, NSRC), dst = pick_dst(r, pf, to, p->s[from].type == T_NOISE);
        if (dst < DST_LP && hidden(p, to) && dst % NKINDS == K_RING) continue;   /* (a hidden one's level: pointless) */
        add_cable(p, &n, from, dst, from == to && dst < DST_LP ? rr(r, 15, 50) : rr(r, 20, 80));
    }
}

/* the LFOs: six, mostly sample-and-hold and wandering random, each to a place of its own: the oscillators' timbres
 * and pitches, the filter, the pans and levels, now and then a ring or a sync */
static void deal_lfos(Patch *p, Rng *r, int shapes_too)
{
    const Prof *pf = prof_of(p);
    static const uint8_t W0[10] = { 0, 0, 6, 2, 1, 6, 2, 2, 3, 2 }, WC[10] = { 0, 0, 6, 0, 0, 7, 1, 0, 3, 1 };   /* (FIZZ, BLOOM: no
                                                  * ring or sync from an LFO, fewer levels: a clean tone) */
    const uint8_t *W = p->pers == PERS_FIZZ || p->pers == PERS_BLOOM ? WC : W0;   /* (never the pitch: the owner's, out of tune) FM PM SHAPE RING SYNC  LOW-PASS HIGH-PASS RESO  PAN LEVEL */
    for (int i = 0; i < NLFO; i++) {
        LfoP *l = &p->l[i];
        if (shapes_too) { l->shape = (uint8_t)pick(r, pf->lshapes, NUM_LSHAPES); l->rate = (uint8_t)pick(r, pf->lrates, NUM_LRATES); }
        int to = DST_LP;
        for (int g = 0; g < 16; g++) {
            int s = rng_int(r, NSRC), k = pick(r, W, 10);
            if (hidden(p, s) && k >= 8) continue;
            if ((p->pers == PERS_TEMPLE || p->pers == PERS_SWAMP) && (k == K_FM || k == K_PM || k == K_SYNC)) continue;   /* (TEMPLE,
                                                  * SWAMP: never the pitch: the drones still, the bass and chords steady) */
            to = k < NKINDS ? s * NKINDS + k : k == 5 ? DST_LP : k == 6 ? DST_HP : k == 7 ? DST_RESO : k == 8 ? DST_PAN + s : DST_LEVEL + s;
            int taken = 0; for (int j = 0; j < i; j++) taken |= p->l[j].to == to;
            if (!taken) break;
        }
        l->to = (uint8_t)to;
        l->depth = (uint8_t)(p->pers == PERS_TEMPLE ? (rng_chance(r, 0.5f) ? 0 : rr(r, 5, 20)) : p->pers == PERS_SWAMP ? rr(r, 10, 40) : rr(r, 20, 75));   /* (lo-fi and
                                                  * the temple: gentler) */
    }
}

static void deal_source(Patch *p, Rng *r, int s, int as_mod)
{
    const Prof *pf = prof_of(p);
    SrcP *q = &p->s[s];
    q->type = (uint8_t)pick(r, as_mod ? pf->mtypes : pf->types, NUM_TYPES);
    q->shape = (uint8_t)rr(r, 10, 90);
    q->ent = (uint8_t)(rng_chance(r, 0.6f) ? rr(r, pf->sdrv_lo, pf->sdrv_hi) : 0);
    q->var = (uint8_t)rng_int(r, 8);
    { int o = rng_int(r, 100); q->octave = (int8_t)(o < 70 ? 0 : o < 85 ? -1 : 1); }
    q->glide = (uint8_t)(rng_chance(r, 0.08f) ? rr(r, 3, 15) : 0);   /* (a slide is rare and short) */
    q->sflags = q->rsend = q->esend = 0;
    if (as_mod) {
        q->level = 0;
        static const uint8_t HARM[NUM_RATIOS - 5] = { 5, 1, 2, 0, 1, 3, 4 };   /* (the old dice kept, but only harmonic ratios:
                                                  * whole numbers, a half, a fifth; never 4:3, 5:4, 7:4 or the irrational
                                                  * ones, out of tune and clanging, the owner's; by hand they're all there) */
        q->ratio = (uint8_t)(rng_chance(r, 0.6f) || p->pers == PERS_TEMPLE ? rng_int(r, 5) : HARM[rng_int(r, NUM_RATIOS - 5)]);
        q->ent = 0;
    } else {
        /* (balanced by measurement against pink noise and each other: the struck ones, dying away, louder; under a
         * drone the sustained ones quieter, so the plucks and pings aren't buried) */
        int struck = q->type == T_PING || q->type == T_STRING;
        q->level = (uint8_t)(struck ? rr(r, 82, 95) : rr(r, 58, 84));
        q->ratio = (uint8_t)(rng_chance(r, 0.75f) ? 0 : rng_chance(r, 0.6f) ? 1 + 3 * rng_int(r, 2) : 5);   /* (in key: 1:1, an
                                                  * octave either way, now and then a fifth) */
        if (q->ratio == 3) q->ratio = 4;
    }
    static const int8_t PAN_C[NSRC] = { -20, 18, 22, -16 };
    q->pan = (uint8_t)clampi(50 + PAN_C[s] + rr(r, -14, 14), 8, 92);
}

/* the voice: one filter and one envelope for all four */
static void deal_voice(Patch *p, Rng *r)
{
    const Prof *pf = prof_of(p);
    p->vca = (uint8_t)pick(r, pf->vca, NUM_VCA);
    p->vmode = VM_PAIRS;                         /* (SWAMP, TEMPLE: PAIRS, each sequencer's notes ringing out over the other's) */
    if (p->pers == PERS_FIZZ || p->pers == PERS_BLOOM) {   /* (FIZZ, BLOOM: half ONE, one tangled voice, half PAIRS: the
                                                  * owner's; their own dice, nothing else dealt moves) */
        Rng v; rng_seed(&v, p->seed ^ 0x0E1Au);
        p->vmode = (uint8_t)(rng_chance(&v, 0.5f) ? VM_ONE : VM_PAIRS);
    }
    p->attack = (uint8_t)rr(r, 0, pf->att_hi);
    p->decay = (uint8_t)rr(r, pf->dec_lo, pf->dec_hi);
    p->squelch = (uint8_t)(rng_chance(r, 0.75f) ? rr(r, 10, pf->squelch_hi) : 0);
    p->lp = (uint8_t)rr(r, 28, 70);                  /* (mostly closed a good way: dark, not glassy) */
    p->reso = (uint8_t)rr(r, 5, pf->reso_hi * 8 / 10);
    p->hp = (uint8_t)(rng_chance(r, 0.6f) ? 0 : rr(r, 5, 35));
    /* the filter's own envelope (its own dice, so nothing else dealt moves): quick to open, its decay near the voice's,
     * often shorter (a pluck in the filter), and KEY mostly near half (the high notes a little brighter) */
    Rng f; rng_seed(&f, p->seed ^ 0xF17E2u ^ ((uint32_t)p->decay << 8));
    p->fattack = (uint8_t)(rng_chance(&f, 0.7f) ? rr(&f, 0, 8) : rr(&f, 5, pf->att_hi > 10 ? pf->att_hi : 10));
    p->fdecay = (uint8_t)clampi(p->decay - rr(&f, 0, 25), 5, 100);
    p->keytrk = (uint8_t)rr(&f, 35, 80);
}

static void deal_instrument(Patch *p, Rng *r)
{
    const Prof *pf = prof_of(p);
    int nmod = 0;
    for (int s = 0; s < NSRC; s++) {
        int m = nmod < 1 && rng_chance(r, (float)pf->mods * 0.005f);   /* (one hidden modulator at most: mostly all four heard, layered) */
        nmod += m;
        deal_source(p, r, s, m);
    }
    /* the octaves: -1, 0, 0, +1 shared out (its own dice, so nothing else dealt moves), the lowest to a hidden
     * modulator when there is one (heard, a sub-octave is the drums' ground), never a SUB's (an octave down already) */
    {   Rng o; rng_seed(&o, p->seed ^ 0x0C7A7Eu);
        int8_t oc[NSRC] = { -1, 0, 0, 1 };      /* (none two up: the owner's ear, lower and darker) */
        for (int i = NSRC - 1; i > 0; i--) { int j = rng_int(&o, i + 1); int8_t t = oc[i]; oc[i] = oc[j]; oc[j] = t; }
        for (int s = 0; s < NSRC; s++) if (hidden(p, s)) for (int k = 0; k < NSRC; k++) if (oc[k] == -1) { int8_t t = oc[s]; oc[s] = oc[k]; oc[k] = t; }
        for (int s = 0; s < NSRC; s++) if (p->s[s].type == T_SUB && !hidden(p, s) && oc[s] < 0) {   /* (a heard SUB) */
            for (int k = 0; k < NSRC; k++) if (k != s && p->s[k].type != T_SUB && !hidden(p, k) && oc[k] >= 0) { int8_t t = oc[s]; oc[s] = oc[k]; oc[k] = t; break; }
        }
        for (int s = 0; s < NSRC; s++) p->s[s].octave = oc[s];
    }
    /* TEMPLE: now and then a NOISE among them, pitched down an octave and quiet: a breath of dark air under the drone */
    if (p->pers == PERS_TEMPLE && rng_chance(r, 0.1f)) {   /* (rare: the owner's: a temple mostly without it) */
        int s = rng_int(r, NSRC), guard = 0; while (hidden(p, s) && guard++ < 8) s = rng_int(r, NSRC);
        if (!hidden(p, s)) {
            SrcP *q = &p->s[s];
            for (int k = 0; k < NSRC; k++) if (p->s[k].octave == -1) { p->s[k].octave = q->octave; break; }
            q->type = T_NOISE; q->octave = -1; q->shape = (uint8_t)rr(r, 55, 85); q->level = (uint8_t)rr(r, 22, 32); q->ent = 0; q->ratio = 0;
        }
    }
    deal_voice(p, r);
    if (p->pers == PERS_TEMPLE) {                /* (TEMPLE: the notes merging, slow glides; the filter swelling, not plucking) */
        for (int s = 0; s < NSRC; s++) p->s[s].glide = 0;   /* (meditative: steady notes, never a pitch sweep) */
        p->fattack = (uint8_t)rr(r, 78, 94); p->fdecay = (uint8_t)rr(r, 70, 92);   /* (a swell: ~0.4-2.5 s in) */ p->squelch = (uint8_t)rr(r, 15, 40);
    }
    if (p->vca == V_DRONE)                       /* (a drone: the sustained ones under the struck ones) */
        for (int s = 0; s < NSRC; s++) {
            SrcP *q = &p->s[s];
            if (!q->level) continue;
            /* (measured, when each plays, against the whole: a drone's sines and subs held all the time sit far over the
             * plucks, so they're taken well down; the moving ones a little; the struck ones ring long and loud) */
            if (q->type == T_SINE || q->type == T_SUB) q->level = (uint8_t)(q->level * 40 / 100);
            else if (q->type == T_PING || q->type == T_STRING) { q->level = (uint8_t)rr(r, 92, 100); q->shape = (uint8_t)(65 + q->shape * 30 / 100); }
            else if (q->type != T_KEYS && q->type != T_NOISE) q->level = (uint8_t)(q->level * 75 / 100);
        }
    deal_cables(p, r);
    deal_lfos(p, r, 1);
}

/* LENGTHS, musical (the owner's: interesting, never aimless): one sequencer ANCHORS the bar (8, 16 or 32 steps), the
 * other leans against it, mostly three against four (12, 6 or 24: back on the one every few bars, so the ear hears it
 * come round), sometimes 10 or 14, only now and then an odd 5, 7, 9 or 13; never the anchor's length, nor dividing it */
static int poly_len(Rng *r, int anchor)
{
    static const uint8_t PL[9] = { 12, 6, 24, 10, 14, 5, 7, 9, 13 }, PW[9] = { 30, 12, 15, 10, 10, 3, 5, 3, 3 };
    int l = 12, guard = 0;
    do l = PL[pick(r, PW, 9)]; while ((l == anchor || l % anchor == 0 || anchor % l == 0) && guard++ < 20);
    if (l == anchor || l % anchor == 0 || anchor % l == 0) l = 12;
    return l;
}

static void deal_patterns(Patch *p, Rng *r)
{
    const Prof *pf = prof_of(p);
    int sn = SCALES[p->scale % NUM_SCALES].n;
    int ord[NSRC] = { 0, 1, 2, 3 };               /* the oscillators shared out at random, two each */
    for (int i = NSRC - 1; i > 0; i--) { int j = rng_int(r, i + 1), t = ord[i]; ord[i] = ord[j]; ord[j] = t; }
    for (int i = 0; i < NSEQ; i++) {
        SeqP *q = &p->q[i];
        q->to[0] = (uint8_t)ord[2 * i]; q->to[1] = (uint8_t)ord[2 * i + 1]; q->accent = q->slide = 0;
        q->gen = (uint8_t)pick(r, pf->gens, NUM_GENS);
        if (i == 1 && q->gen == p->q[0].gen && rng_chance(r, 0.6f)) q->gen = (uint8_t)pick(r, pf->gens, NUM_GENS);
        int len = rr(r, pf->len_lo, pf->len_hi);
        if (rng_chance(r, (float)pf->odd * 0.01f)) len |= 1; else if (rng_chance(r, 0.6f)) len = len <= 10 ? 8 : len <= 20 ? 16 : 32;
        if (p->pers == PERS_BLOOM && i == 0) len = rng_chance(r, 0.7f) ? 16 : 8;   /* (BLOOM: the first holds the bar, the second
                                                  * loops on an odd length against it, as FLOORS' perc) */
        q->len = (uint8_t)clampi(len, MINLEN, MAXLEN);
        if (i == 1) {                            /* polymeters: the second never the first's length, nor a multiple of it */
            int a = p->q[0].len, guard = 0;
            while ((q->len == a || q->len % a == 0 || a % q->len == 0) && guard++ < 20) q->len = (uint8_t)clampi(rr(r, pf->len_lo, pf->len_hi) | 1, MINLEN, MAXLEN);
            if (q->len == a) q->len = (uint8_t)(a < MAXLEN ? a + 1 : a - 1);
            /* (then made musical, by dice of their own: the first an anchor, the second leaning against it) */
            Rng L; rng_seed(&L, p->seed * 2654435761u ^ (uint32_t)(p->q[0].len * 977 + q->len * 131 + p->q[0].gen * 7 + q->gen));
            int an = p->q[0].len <= 11 ? 8 : p->q[0].len <= 23 ? 16 : 32;
            p->q[0].len = (uint8_t)an; q->len = (uint8_t)poly_len(&L, an);
        }
        q->density = (uint8_t)rr(r, 10, 25);   /* (dealt sparse: ACTIVITY to fill it up; DENSITY up to 100 by hand) */
        q->rate = (uint8_t)pick(r, pf->rates, NUM_RATES);
        q->voicing = (uint8_t)pick(r, pf->voicing, NUM_VOICINGS);
        q->range = (uint8_t)(RANGE_OCT | (rng_chance(r, 0.65f) ? 2 : 4));   /* (an octave, or two) */
        q->interval = (uint8_t)(q->voicing == VO_CANON ? rr(r, 1, 3) : 2 + 2 * rng_int(r, 2) + (rng_chance(r, 0.2f) ? 1 : 0));   /* (a third, a
                                                  * fifth, now and then a fourth or sixth; CANON: its delay in steps) */
        q->root = (uint8_t)(i == 0 ? 0 : rr(r, 2, 4) + (pf->root2 > 8 ? sn / 2 : 0));   /* (the second pair close above the
                                                  * first, a third to a fifth: the two layered, not apart) */
        (void)sn;
        static const uint8_t LW[8] = { 0, 0, 6, 1, 0, 6, 2, 1 };   /* (never the pitch) */   /* FM PM SHAPE RING SYNC  LOW-PASS  PAN LEVEL */
        int s = q->to[rng_int(r, 2)], k = pick(r, LW, 8);
        q->lane_to = (uint8_t)(k < NKINDS ? s * NKINDS + k : k == 5 ? DST_LP : k == 6 ? DST_PAN + s : DST_LEVEL + s);
        q->lane_amt = (uint8_t)(rng_chance(r, 0.8f) ? rr(r, 20, 70) : 0);
        if (p->pers == PERS_TEMPLE) {            /* (TEMPLE: never the pitch, gently; both on the home chord's root, a
                                                  * HARMONY a fifth) */
            if (q->lane_to < DST_LP && q->lane_to % NKINDS != K_SHAPE) q->lane_to = (uint8_t)DST_LP;
            q->lane_amt = (uint8_t)rr(r, 0, 25);
            q->root = (uint8_t)(i == 0 ? 0 : (rng_chance(r, 0.5f) ? 0 : sn));
            if (q->voicing == VO_HARMONY) q->interval = 4;
        }
        q->muts = 0;
    }
    p->pseed = rng_u32(r) | 1u;
}

/* (v1.7, the owner's: LO-FI's DISTORTION and FOLD for FIZZ, SWAMP and TEMPLE; their own dice) FIZZ: two rolls in five
 * a distortion or a fold, bright and close (no tape or crush: woolly); SWAMP: two in five past the digital into the
 * distortion or the fold (its LO-FI CHORDS keep their tape: swamp_fresh); TEMPLE: one in three a fold barely turned,
 * a warm round saturation, glassy at most */
static void deal_grit(Patch *p)
{
    Rng g; rng_seed(&g, p->seed ^ 0x6A17u);
    int x = rng_int(&g, 100);
    if (p->pers == PERS_FIZZ) {
        if (x < 40) { p->lofitype = (uint8_t)rr(&g, 58, 100); p->lofi = (uint8_t)rr(&g, 15, 45); } else p->lofi = 0;
    } else if (p->pers == PERS_SWAMP) {
        if (x < 40) { p->lofitype = (uint8_t)rr(&g, 45, 100); p->lofi = (uint8_t)rr(&g, 20, 50); }
    } else if (p->pers == PERS_TEMPLE) {
        if (x < 33) { p->lofitype = (uint8_t)rr(&g, 88, 100); p->lofi = (uint8_t)rr(&g, 8, 22); } else p->lofi = 0;
    }
}

static void deal_fx(Patch *p, Rng *r)
{
    const Prof *pf = prof_of(p);
    (void)rr(r, pf->fx[0], pf->fx[1]);         /* (the old DRIVE's dice, kept so nothing else dealt moves) */
    p->lofi = (uint8_t)(rng_chance(r, 0.6f) ? rr(r, pf->fx[2], pf->fx[3]) : 0);
    p->comp = (uint8_t)rr(r, pf->fx[4], pf->fx[5]);
    p->swing = (uint8_t)rr(r, pf->swing_lo, pf->swing_hi);
    /* the effects' characters (their own dice, so nothing else dealt moves) */
    Rng f; rng_seed(&f, p->seed ^ 0xFC7A5u);
    /* CHORUS (Patch.drive its amount, drvtype its type) and COMP's mode, by personality: FIZZ now and then a chorus, its
     * COMP often FOLD; BLOOM JUNO, SP-404 or GLUE; TEMPLE ENSEMBLE or WARBLE, lush, GLUE; SWAMP JUNO or WARBLE, SP-404 */
    static const uint8_t CHW[NUM_PERS][NUM_CHORUS] = { { 3, 3, 1, 1, 1 }, { 4, 3, 2, 1, 1 }, { 0, 1, 5, 3, 2 }, { 1, 0, 1, 3, 4 } };   /* (SWAMP:
                                                  * a Juno's chorus mostly, VHS now and then: its wobble muddied the chords) */
    static const uint8_t CMW[NUM_PERS][NUM_CMODES] = { { 1, 0, 0 }, { 1, 0, 0 }, { 1, 0, 0 }, { 1, 3, 1 } };   /* (SWAMP: GLUE mostly, SP-404's saturation now and then) */   /* (FIZZ, BLOOM, TEMPLE: GLUE,
                                                  * clean; SP-404's saturation SWAMP's dust only) */
    static const uint8_t CHA[NUM_PERS][2] = { { 20, 45 }, { 20, 45 }, { 20, 45 }, { 15, 40 } };   /* (FIZZ, BLOOM: a chorus always: richer) */
    int pe = p->pers % NUM_PERS;
    p->drvtype = (uint8_t)pick(&f, CHW[pe], NUM_CHORUS);
    if (pe == PERS_FIZZ) (void)rng_chance(&f, 0.25f);   /* (the old dice, kept: nothing else dealt moves) */
    p->drive = (uint8_t)rr(&f, CHA[pe][0], CHA[pe][1]);
    p->lofitype = (uint8_t)rr(&f, 0, 33);       /* (TAPE .. DIGITAL: v1.7's first third, as it always was) */
    p->cmptype = (uint8_t)pick(&f, CMW[pe], NUM_CMODES);
    if (p->pers == PERS_TEMPLE) p->lofi = 0;     /* (TEMPLE: clean) */
    if (p->pers == PERS_SWAMP) {                 /* (SWAMP: dusty: tape lo-fi worn in, squashed, swung) */
        p->lofi = (uint8_t)rr(&f, 25, 55); p->lofitype = (uint8_t)rr(&f, 0, 33);   /* (tape and the digital crush both) */
        p->comp = (uint8_t)rr(&f, 25, 50);
        p->swing = (uint8_t)rr(&f, 0, 25);
    }
    p->panning = (uint8_t)(rng_chance(&f, 0.5f) ? 50 : rng_chance(&f, 0.4f) ? rr(&f, 0, 30) : rr(&f, 60, 85));
    p->shift = 50; p->shmix = 0;
    deal_grit(p);
    if (p->pers == PERS_SWAMP && rng_chance(&f, 0.3f)) { p->shift = (uint8_t)rr(&f, 52, 56); p->shmix = (uint8_t)rr(&f, 25, 45); }   /* (now
                                                  * and then the shifter's slow swirl) */
}

/* the next key, from the last one's round the circle of fifths (as After Images' pieces), so each REC leads on from the
 * one before: up a fifth 35 %, down a fifth 30 % (the same scale mostly: one sharp or flat away), the relative major or
 * minor 15 %, the same root in another mode 20 %; the scales always the personality's */
static const uint8_t SC_MINOR[NUM_SCALES] = { 1, 1, 1, 0, 0, 1, 0, 0, 1, 1, 0, 0 };
static int deal_scale_of(Rng *r, const Prof *pf, int fam, int not)   /* (fam: 1 minor, 0 major, -1 either) */
{
    uint8_t w[NUM_SCALES]; int any = 0;
    for (int i = 0; i < NUM_SCALES; i++) { w[i] = (fam < 0 || SC_MINOR[i] == fam) && i != not ? pf->scales[i] : 0; any += w[i]; }
    if (!any) for (int i = 0; i < NUM_SCALES; i++) { w[i] = i != not ? pf->scales[i] : 0; any += w[i]; }
    return any ? pick(r, w, NUM_SCALES) : pick(r, pf->scales, NUM_SCALES);
}

static void deal_key(Patch *p, Rng *r)
{
    const Prof *pf = prof_of(p);
    int key = p->key % 12, sc = p->scale % NUM_SCALES, x = rng_int(r, 100), minor = SC_MINOR[sc];
    if (x < 65) {
        p->key = (uint8_t)((key + (x < 35 ? 7 : 5)) % 12);
        p->scale = (uint8_t)(rng_chance(r, 0.65f) && pf->scales[sc] ? sc : deal_scale_of(r, pf, -1, -1));
    } else if (x < 80) {                         /* (relative: a minor's major a minor third up, a major's minor below) */
        p->key = (uint8_t)((key + (minor ? 3 : 9)) % 12);
        p->scale = (uint8_t)deal_scale_of(r, pf, minor ? 0 : 1, -1);
    } else {
        p->key = (uint8_t)key;
        p->scale = (uint8_t)deal_scale_of(r, pf, -1, sc);
    }
}

/* SWAMP: lo-fi hip hop, two ways. KEYS: the first sequencer's CHORDS on KEYS (a 7th chord from each note) over a SUB, the
 * second a saw lead gliding above. DYADS (dy): no KEYS, ordinary oscillators, each sequencer playing two-note chords (a
 * third, or a fifth, between its pair: HARMONY), the chords' and the slow melody's overlapping into fuller harmony */
static void set_src(SrcP *q, int type, int shape, int ent, int level, int oct, int glide)
{
    q->type = (uint8_t)type; q->shape = (uint8_t)shape; q->ent = (uint8_t)ent; q->level = (uint8_t)level;
    q->octave = (int8_t)oct; q->ratio = 0; q->glide = (uint8_t)glide;
}

/* SWAMP, remade (the owner's: experimental, slow and fast, unpredictable, broken). Two worlds at once: the first
 * sequencer SLOW, a step a half note to two bars, long sounds (a bowed string, a voice, a wavetable, struck keys or a
 * string ringing), drifting by FALL, DRUNK, MELODY or TURING; the second FAST and BROKEN, sixteenth triplets to
 * thirty-seconds, GLITCH, MUTANT, TURING or RATCHET throwing cells about, on bit-crushed BITS and BUBBLE or a PING and
 * a CZ's resonant zap, accented, sliding. BREAKS throw in performance effects by themselves (freeze, stutter, half and
 * double time...); the tape and the digital crush both; a VHS wobble or a WARBLE; now and then a frequency shifter's slow
 * swirl. (dy: the slow world's family, bowed/voice or keys/string; bass: the fast one's, bits/bubble or ping/CZ) */
static void swamp_voicings(Patch *p, Rng *r, int dy)
{
    SeqP *a = &p->q[0], *b = &p->q[1];
    a->voicing = (uint8_t)(rng_chance(r, 0.4f) ? VO_HARMONY : VO_UNISON); a->interval = (uint8_t)(dy ? 4 : 2);
    b->voicing = (uint8_t)(rng_chance(r, 0.5f) ? VO_HOCKET : VO_UNISON);
}

static void swamp_seq2(Patch *p, Rng *r, int dy, int bass)
{
    SeqP *b = &p->q[1];
    (void)dy; (void)bass;
    static const uint8_t FG[4] = { G_GLITCH, G_MUTANT, G_TURING, G_RATCHET }, FGW[4] = { 3, 3, 2, 1 };
    static const uint8_t FR[4] = { R_16T, R_32, R_16, R_8T }, FRW[4] = { 3, 2, 2, 1 };
    b->gen = FG[pick(r, FGW, 4)]; b->rate = FR[pick(r, FRW, 4)];
    b->len = (uint8_t)poly_len(r, p->q[0].len);
    b->range = (uint8_t)(RANGE_OCT | (unsigned)(rng_chance(r, 0.3f) ? 1 : 2)); b->root = (uint8_t)rr(r, 0, 4); b->density = (uint8_t)rr(r, 30, 55);
    b->accent = (uint8_t)rr(r, 20, 40); b->slide = (uint8_t)rr(r, 10, 25);
    b->lane_to = (uint8_t)(rng_chance(r, 0.5f) ? DST_FDECAY : DST_LP); b->lane_amt = (uint8_t)rr(r, 25, 60);
}

static void swamp_seqs(Patch *p, Rng *r, int dy, int bass)
{
    /* (RANGE dealt as octave spreads: the scale's size no longer needed here) */
    SeqP *a = &p->q[0];
    int lofi = dy == 2; if (lofi) dy = 0;        /* (dy 2: LO-FI CHORDS, the keys family's slow world) */
    static const uint8_t SG[4] = { G_FALL, G_DRUNK, G_MELODY, G_TURING }, SGW[4] = { 2, 2, 2, 1 };
    static const uint8_t SRT[4] = { R_1B, R_2, R_4, R_2B }, SRTW[4] = { 3, 3, 2, 1 };
    a->gen = SG[pick(r, SGW, 4)]; a->rate = SRT[pick(r, SRTW, 4)];
    a->len = (uint8_t)(rng_chance(r, 0.6f) ? 8 : 16);
    a->range = (uint8_t)(RANGE_OCT | 2); a->root = 0; a->density = (uint8_t)rr(r, 30, 55);
    a->accent = 0; a->slide = 0;
    a->lane_to = (uint8_t)(a->to[0] * NKINDS + K_SHAPE); a->lane_amt = (uint8_t)rr(r, 20, 50);
    swamp_seq2(p, r, dy, bass);
    swamp_voicings(p, r, dy);
    if (lofi) {                                  /* (v1.5, the owner's: "fresh lo-fi chords with simpler melodies", not deep or
                                                  * distorted) 7th chords on KEYS, a chord a bar or two, comped now and then;
                                                  * over them a simple melody, eighths or quarters, a few notes, an octave.
                                                  * Their own dice */
        Rng c; rng_seed(&c, rng_u32(r) ^ 0x10F1C4u);
        SeqP *b = &p->q[1];
        a->gen = G_CHORDS; a->rate = (uint8_t)(rng_chance(&c, 0.65f) ? R_4 : R_2); a->len = (uint8_t)(rng_chance(&c, 0.6f) ? 16 : 8);
        a->range = (uint8_t)(RANGE_OCT | 2); a->root = 0; a->density = (uint8_t)rr(&c, 15, 35); a->voicing = VO_UNISON;
        a->accent = 0; a->slide = 0;
        a->lane_to = (uint8_t)(a->to[0] * NKINDS + K_SHAPE); a->lane_amt = (uint8_t)rr(&c, 0, 20);
        static const uint8_t MG[3] = { G_MELODY, G_MARKOV, G_DRUNK }, MGW[3] = { 6, 2, 1 };   /* (the owner's pick, SWAMP 7: a MELODY) */
        b->gen = MG[pick(&c, MGW, 3)]; b->rate = (uint8_t)(rng_chance(&c, 0.6f) ? R_8 : R_4);
        b->len = (uint8_t)(rng_chance(&c, 0.5f) ? a->len : poly_len(&c, a->len));
        b->range = (uint8_t)(RANGE_OCT | 2); b->root = (uint8_t)rr(&c, 2, 4); b->density = (uint8_t)rr(&c, 25, 45);
        b->accent = (uint8_t)rr(&c, 0, 15); b->slide = (uint8_t)rr(&c, 0, 8);
        b->voicing = (uint8_t)(rng_chance(&c, 0.2f) ? VO_HOCKET : VO_UNISON);
        b->lane_to = (uint8_t)DST_LP; b->lane_amt = (uint8_t)rr(&c, 0, 20);
    }
}

static void swamp_instrument(Patch *p, Rng *r, int dy, int bass)
{
    int k = p->q[0].to[0], bs = p->q[0].to[1], l = p->q[1].to[0], m = p->q[1].to[1];
    int lofi = dy == 2; if (lofi) dy = 0;
    if (dy) {                                    /* (slow: a bowed string and a voice or a wavetable, breathing) */
        set_src(&p->s[k], T_BOWED, rr(r, 20, 60), 0, rr(r, 64, 76), 0, rr(r, 0, 15));
        set_src(&p->s[bs], rng_chance(r, 0.5f) ? T_VOICE : T_WAVE, rr(r, 20, 80), 0, rr(r, 48, 60), -1, p->s[k].glide);
    } else {                                     /* (slow: struck keys or a ringing string, a wavetable under them) */
        if (rng_chance(r, 0.5f)) { set_src(&p->s[k], T_KEYS, rr(r, 25, 60), 0, rr(r, 54, 64), 0, 0); p->s[k].var = (uint8_t)rng_int(r, 8); }
        else set_src(&p->s[k], T_STRING, rr(r, 30, 80), 0, rr(r, 64, 76), 0, 0);
        set_src(&p->s[bs], T_WAVE, rr(r, 10, 70), 0, rr(r, 44, 56), -1, 0);
    }
    if (bass) {                                  /* (fast: bit-crushed BITS and a BUBBLE) */
        set_src(&p->s[l], T_BITS, rr(r, 20, 80), 0, rr(r, 58, 70), 0, 0);
        set_src(&p->s[m], T_BUBBLE, rr(r, 20, 80), 0, rr(r, 54, 66), 0, 0);
    } else {                                     /* (fast: a PING and a CZ's resonant zap) */
        set_src(&p->s[l], T_PING, rr(r, 30, 80), 0, rr(r, 62, 74), 0, 0);
        set_src(&p->s[m], T_CZ, rr(r, 30, 80), 0, rr(r, 50, 62), 0, 0); p->s[m].var = 1;
    }
    p->vmode = VM_PAIRS;
    p->vca = (uint8_t)(rng_chance(r, 0.6f) ? V_ENV : V_GATE);
    p->decay = (uint8_t)rr(r, 35, 65); p->attack = (uint8_t)rr(r, 0, 20);
    p->lp = (uint8_t)rr(r, 40, 72); p->reso = (uint8_t)rr(r, 15, 40); p->squelch = (uint8_t)rr(r, 25, 60);
    p->fattack = 0; p->fdecay = (uint8_t)rr(r, 20, 45); p->hp = 0;
    if (lofi) {                                  /* (LO-FI CHORDS: an electric piano's 7th chords with a bell or a soft pad an
                                                  * octave over them (no sub: light, not deep); the melody a warm saw, a voice, a
                                                  * sine, an e-piano or a pluck; nothing driven) */
        Rng c; rng_seed(&c, p->seed ^ 0x10F1D5u);
        set_src(&p->s[k], T_KEYS, rr(&c, 25, 50), 0, rr(&c, 56, 64), 0, 0); p->s[k].var = (uint8_t)rng_int(&c, 8);
        if (rng_chance(&c, 0.35f)) { set_src(&p->s[bs], T_SINE, rr(&c, 10, 40), 0, 0, 0, 0); p->s[bs].ratio = 1; }   /* (a hidden tine) */
        else set_src(&p->s[bs], T_FOLD, rr(&c, 8, 22), 0, rr(&c, 28, 38), 0, 0);   /* (a soft pad in the chords' octave: v1.7, an
                                                  * octave up was twee) */
        static const uint8_t MT[5] = { T_ANALOG, T_VOICE, T_SINE, T_FM, T_PING }, MW[5] = { 1, 2, 1, 2, 4 };   /* (a pluck most: SWAMP 7's) */
        int mt = MT[pick(&c, MW, 5)], gl = rr(&c, 0, 10);
        set_src(&p->s[l], mt, mt == T_ANALOG ? rr(&c, 20, 45) : rr(&c, 10, 35), 0, rr(&c, 64, 76), 0, gl);   /* (v1.7: the melody in
                                                  * the chords' octave, its partner one under; a pluck struck softly: up
                                                  * high and bright was twee) */
        set_src(&p->s[m], mt, mt == T_ANALOG ? rr(&c, 20, 45) : rr(&c, 10, 35), 0, rr(&c, 46, 58), -1, gl);
        p->s[l].var = p->s[m].var = (uint8_t)(mt == T_FM ? (rng_chance(&c, 0.5f) ? 0 : 3) : 0);   /* (v1.7: an e-piano
                                                  * without the bell) */
        p->vca = V_ENV; p->decay = (uint8_t)rr(&c, 62, 76); p->attack = (uint8_t)rr(&c, 0, 12);
        p->lp = (uint8_t)rr(&c, 44, 60); p->reso = (uint8_t)rr(&c, 5, 20); p->squelch = (uint8_t)rr(&c, 10, 25);   /* (soft, a little
                                                  * dusky: v1.7) */
    }
    deal_cables(p, r);
    deal_lfos(p, r, 1);
}

static int swamp_dyads(const Patch *p)
{
    if (p->s[p->q[0].to[0] % NSRC].type == T_KEYS && p->q[0].gen == G_CHORDS) return 2;   /* (LO-FI CHORDS) */
    for (int s = 0; s < NSRC; s++) if (p->s[s].type == T_BOWED) return 1;
    return 0;
}
static int swamp_lofi_dice(uint32_t seed, int dy) { Rng c; rng_seed(&c, seed ^ 0x10F1B3u); return rng_chance(&c, 0.75f) ? 2 : dy; }   /* (LO-FI
                                                  * CHORDS three rolls in four, the owner's; the broken, experimental SWAMP the rest) */

/* SWAMP's LO-FI CHORDS kept fresh (the owner's: "too deep and distorted"): nothing driven or crushed, a little tape, the
 * gentle glue, few breaks, the cables a timbre or a glassy PM, no fast wobbles */
static void swamp_fresh(Patch *p, int all)
{
    for (int i = 0; i < NCAB; i++) {
        Cable *c = pcab(p, i);
        if (!c->on || c->from >= NSRC || c->to >= DST_LP) continue;
        int k = c->to % NKINDS;
        if (k == K_FM || k == K_RING || k == K_SYNC) c->to = (uint8_t)(c->to / NKINDS * NKINDS + K_PM);
        if (c->amt > 18) c->amt = 18;
        for (int j = 0; j < i; j++) if (pcab(p, j)->on && pcab(p, j)->from == c->from && pcab(p, j)->to == c->to) { c->on = 0; break; }
    }
    for (int i = 0; i < NLFO; i++) { LfoP *l = &p->l[i]; if (l->rate >= 14 && l->rate <= 19) l->rate = 13; }
    if (!all) return;
    for (int s = 0; s < NSRC; s++) p->s[s].ent = 0;
    p->lofi = (uint8_t)(15 + p->lofi % 20); p->lofitype = (uint8_t)(p->lofitype % 7);   /* (tape, a touch of wear; never the crush) */
    p->cmptype = CM_GLUE; if (p->comp > 35) p->comp = 35;
    if (p->brk > 12) p->brk = (uint8_t)(p->brk % 12);
    p->shmix = 0; p->shift = 50;
    if (p->drive < 18) p->drive = (uint8_t)(18 + p->drive % 16);   /* (a chorus always: the keys' shimmer) */
}
static int swamp_bass(const Patch *p) { int a = p->q[1].to[0] % NSRC, b = p->q[1].to[1] % NSRC; return p->s[a].type == T_BITS || p->s[b].type == T_BITS; }

/* FIZZ, BLOOM: their cables kept clean (the owner's: a rich tone, never a cheap overdrive): one oscillator into another's
 * pitch, level or sync (a grinding, out-of-tune buzz between unrelated notes) turned into its SHAPE instead (a timbre
 * moving), a second into the same SHAPE dropped */
static void clean_cables(Patch *p)
{
    for (int i = 0; i < NCAB; i++) {
        Cable *c = pcab(p, i);
        if (!c->on || c->to >= DST_LP || c->to % NKINDS == K_SHAPE) continue;
        c->to = (uint8_t)(c->to / NKINDS * NKINDS + K_SHAPE);
        for (int j = 0; j < i; j++) if (pcab(p, j)->on && pcab(p, j)->from == c->from && pcab(p, j)->to == c->to) { c->on = 0; break; }
    }
}

/* BLOOM: techno, its roles fixed (the owner's: deep, polymetric basslines, not acid). The first sequencer a BASSLINE: a SUB
 * (or a dark FM bass) with a saw under it, sixteenths or eighths, a short low phrase, the bar or a length against it; the
 * second, on a length that never lines up with the bass's, either STABS (two oscillators a third or a fifth apart:
 * dub-techno chords) or a plucked LINE (PING or STRING, hypnotic). Little resonance or squelch: round, not squealing */
static void bloom_seqs(Patch *p, Rng *r, int stab)
{
    /* (RANGE dealt as octave spreads: the scale's size no longer needed here) */
    SeqP *a = &p->q[0], *b = &p->q[1];
    static const uint8_t BG[4] = { G_EUCLID, G_TURING, G_MARKOV, G_PHASE }, BGW[4] = { 4, 3, 3, 1 };
    static const uint8_t BL[5] = { 16, 16, 16, 8, 32 };   /* (the bass anchors the bar) */
    a->gen = BG[pick(r, BGW, 4)]; a->rate = (uint8_t)(rng_chance(r, 0.6f) ? R_16 : R_8);
    a->len = BL[rng_int(r, 5)]; a->range = (uint8_t)(RANGE_OCT | 1); a->root = 0; a->density = (uint8_t)rr(r, 18, 25);
    a->voicing = VO_UNISON; a->lane_to = (uint8_t)DST_LP; a->lane_amt = (uint8_t)rr(r, 0, 30);
    b->len = (uint8_t)poly_len(r, a->len);       /* (the stabs or the line leaning against it) */
    b->density = (uint8_t)rr(r, 15, 25);
    if (stab) {
        static const uint8_t SG[4] = { G_EUCLID, G_MARKOV, G_TURING, G_PHASE }, SGW[4] = { 3, 3, 2, 1 };
        b->gen = SG[pick(r, SGW, 4)];
        int x = rng_int(r, 100); b->rate = (uint8_t)(x < 40 ? R_8 : x < 75 ? R_8D : R_16);
        b->range = (uint8_t)(RANGE_OCT | 2); b->root = (uint8_t)(rng_chance(r, 0.5f) ? 0 : rr(r, 2, 4));
        b->voicing = VO_HARMONY; b->interval = (uint8_t)(rng_chance(r, 0.55f) ? 4 : 2);   /* (a fifth, or a third) */
    } else {
        static const uint8_t LG[4] = { G_TURING, G_ARP, G_MARKOV, G_EUCLID }, LGW[4] = { 3, 3, 2, 1 };
        b->gen = LG[pick(r, LGW, 4)];
        b->rate = (uint8_t)(rng_chance(r, 0.6f) ? R_16 : R_8D);
        b->range = (uint8_t)(RANGE_OCT | 2); b->root = (uint8_t)rr(r, 2, 4);
        b->voicing = (uint8_t)(rng_chance(r, 0.3f) ? VO_HOCKET : VO_UNISON);
    }
    a->accent = (uint8_t)rr(r, 10, 30); a->slide = (uint8_t)rr(r, 0, 10);   /* (the bassline's accents; a slide now and then) */
    b->accent = (uint8_t)rr(r, 5, 20); b->slide = 0;
    {   /* (v1.4, the owner's: its own dice) a BASSLINE most times, in the gaps of a four-on-the-floor kick, a bar or two
         * long; the stabs or the line still polymetric against it */
        Rng t; rng_seed(&t, rng_u32(r) ^ 0xB1A5u);
        if (rng_chance(&t, 0.85f)) { a->gen = G_BASS; a->len = (uint8_t)(rng_chance(&t, 0.5f) ? 32 : 16); a->rate = R_16; a->density = (uint8_t)rr(&t, 70, 92); a->range = (uint8_t)(RANGE_OCT | 2); }
    }
    {   /* (v1.5, the owner's: darker, sparser, less melodic, hard driving and hypnotic; their own dice) the bassline
         * driving, a bar long most times; the stabs a single chord shape (a fifth, or the sound alone) on half an
         * octave, sparser; the line half an octave too */
        Rng t; rng_seed(&t, rng_u32(r) ^ 0xB10Fu);
        if (a->gen == G_BASS) { a->len = (uint8_t)(rng_chance(&t, 0.65f) ? 16 : 32); a->density = (uint8_t)rr(&t, 80, 96); }
        a->range = (uint8_t)(RANGE_OCT | 1);
        b->range = (uint8_t)(RANGE_OCT | 1); b->density = (uint8_t)rr(&t, 12, 22);
        if (stab) { if (rng_chance(&t, 0.35f)) b->voicing = VO_UNISON; else b->interval = 4; }   /* (no thirds: no major or minor) */
        else if (b->voicing == VO_HOCKET && rng_chance(&t, 0.5f)) b->voicing = VO_UNISON;
    }
}

static void bloom_instrument(Patch *p, Rng *r, int stab)
{
    int a0 = p->q[0].to[0], a1 = p->q[0].to[1], b0 = p->q[1].to[0], b1 = p->q[1].to[1];
    int bt = rng_int(r, 100);                    /* (a SUB, a dark FM bass, or a REESE) */
    if (bt < 50) set_src(&p->s[a0], T_SUB, rr(r, 30, 75), 0, rr(r, 72, 84), -1, rr(r, 0, 6));
    else if (bt < 75) set_src(&p->s[a0], T_REESE, rr(r, 15, 50), rr(r, 0, 8), rr(r, 70, 82), -1, rr(r, 0, 6));
    else { set_src(&p->s[a0], T_FM, rr(r, 8, 28), rr(r, 0, 10), rr(r, 68, 80), -1, rr(r, 0, 6)); p->s[a0].var = 0; }
    set_src(&p->s[a1], rng_chance(r, 0.7f) ? T_ANALOG : T_FOLD, rr(r, 5, 30), 0, rr(r, 36, 50), -1, p->s[a0].glide);
    if (stab) {
        static const uint8_t ST[5] = { T_FM, T_ANALOG, T_FOLD, T_REESE, T_WAVE }, STW[5] = { 3, 2, 1, 4, 1 };   /* (REESE: detuned
                                                  * saws, the dub-techno chord's richness; a wavetable's glass) */
        int t = ST[pick(r, STW, 5)];
        set_src(&p->s[b0], t, rr(r, 15, 45), 0, rr(r, 60, 72), 0, 0);
        set_src(&p->s[b1], t, rr(r, 15, 45), 0, rr(r, 54, 66), 0, 0);
        p->s[b0].var = p->s[b1].var = (uint8_t)rng_int(r, 2);
        if (t == T_REESE) { p->s[b0].shape = (uint8_t)rr(r, 10, 28); p->s[b1].shape = (uint8_t)rr(r, 10, 28); }
    } else {
        int t = rng_chance(r, 0.6f) ? T_PING : T_STRING;
        set_src(&p->s[b0], t, rr(r, 30, 70), 0, rr(r, 70, 84), 0, 0);
        set_src(&p->s[b1], t, rr(r, 30, 70), 0, rr(r, 56, 70), 0, 0);
    }
    p->reso = (uint8_t)rr(r, 5, 35); p->squelch = (uint8_t)rr(r, 0, 18); p->lp = (uint8_t)rr(r, 22, 42);   /* (v1.5: darker) */
    if (p->vca == V_DRONE || p->vca == V_LEGATO) p->vca = V_GATE;   /* (techno: the notes cut, the bass's gaps the groove) */
    p->hp = 0;
    if (p->lofi) { p->lofi = (uint8_t)(p->lofi > 20 ? 20 : p->lofi); p->lofitype = 0; }
    for (int s = 0; s < NSRC; s++) p->s[s].ent = 0;
    deal_cables(p, r); clean_cables(p);
    deal_lfos(p, r, 1);
}

/* FIZZ: braindance (the owner's: Warp records, acid, long complex melodies repeating, classic synths). The first sequencer
 * a LEAD: a long phrase (20-32 steps, sixteenths mostly) on an SH-101 (a saw or square, its sub under it, the filter
 * squelching: acid), a Juno (pulses, PWM, its chorus), a DX bell, or the old FIZZ's glitches as dealt; the second a
 * BASS on a length against it: a DX "Lately" FM bass, a Reese (two saws beating) or an SH-101 square, a sub under each */
static void fizz_seqs(Patch *p, Rng *r)
{
    /* (RANGE dealt as octave spreads: the scale's size no longer needed here) */
    SeqP *a = &p->q[0], *b = &p->q[1];
    static const uint8_t LG[2] = { G_ARP, G_TURING }, LGW[2] = { 1, 1 };   /* (the owner's: an ARP or a TURING, busy, in
                                                  * sixteenths) */
    static const uint8_t LL[5] = { 32, 16, 32, 16, 32 };   /* (the lead anchors the bar: a long phrase of 32, or 16) */
    a->gen = LG[pick(r, LGW, 2)]; a->len = LL[rng_int(r, 5)];
    (void)rng_chance(r, 0.75f); a->rate = R_16;  /* (the old dice kept) */
    a->range = (uint8_t)(RANGE_OCT | (rng_chance(r, 0.5f) ? 2 : 4)); a->root = 0; a->density = (uint8_t)rr(r, 65, 85);
    a->voicing = (uint8_t)(rng_chance(r, 0.2f) ? VO_UNISON : VO_UNISON);   /* (the lead and its sub together; the dice kept) */
    static const uint8_t BG[4] = { G_TURING, G_MARKOV, G_EUCLID, G_ACID }, BGW[4] = { 3, 3, 2, 2 };
    b->gen = BG[pick(r, BGW, 4)];
    b->len = (uint8_t)poly_len(r, a->len);       /* (the bass leaning against it) */
    b->rate = (uint8_t)(rng_chance(r, 0.6f) ? R_16 : R_8);
    b->range = (uint8_t)(RANGE_OCT | 1); b->root = 0; b->density = (uint8_t)rr(r, 18, 25);
    b->voicing = VO_UNISON;
    if (b->lane_to < DST_LP && b->lane_to % NKINDS != K_SHAPE) { b->lane_to = (uint8_t)DST_LP; b->lane_amt = (uint8_t)rr(r, 0, 30); }
    a->accent = (uint8_t)rr(r, 15, 35); a->slide = (uint8_t)rr(r, 8, 22);   /* (a 303's accents and slides: the lead's) */
    b->accent = (uint8_t)rr(r, 10, 25); b->slide = (uint8_t)rr(r, 0, 12);
    {   /* (v1.4, the owner's: "a more defined riff"; their own dice) a RIFF lead most times, a BASSLINE off the kick's 1
         * and 3 (Expectation Reality's braindance) under it, both in bars */
        Rng t; rng_seed(&t, rng_u32(r) ^ 0x21FFu);
        if (rng_chance(&t, 0.75f)) { a->gen = G_RIFF; a->len = (uint8_t)(rng_chance(&t, 0.6f) ? 32 : 16); a->density = (uint8_t)rr(&t, 75, 95); a->range = (uint8_t)(RANGE_OCT | 2); }
        if (rng_chance(&t, 0.8f)) { b->gen = G_BASS; b->len = (uint8_t)(rng_chance(&t, 0.5f) ? 32 : 16); b->rate = R_16; b->density = (uint8_t)rr(&t, 70, 92); b->range = (uint8_t)(RANGE_OCT | 2); }
    }
    {   /* (v1.5, the owner's: "too light and jolly and melodic", "simpler, less melodic", then "too euro techno, boring:
         * more interesting rhythms, less driving"; their own dice) the lead's notes few, half an octave, its interest in
         * the rhythm: a braindance riff, notes rolled into bursts, a bouncing ball's falling and quickening, a cell cut up
         * and thrown, a fragment mutating, a Euclid pattern on an odd length or in triplets or dotted eighths against the
         * bar, two phases drifting; the bassline off the kick's 1 and 3, thinner, a two-bar phrase most times, or a sparse
         * line in eighths */
        Rng t; rng_seed(&t, rng_u32(r) ^ 0xD4C1u);
        static const uint8_t HG[8] = { G_RIFF, G_RATCHET, G_BOUNCE, G_GLITCH, G_MUTANT, G_EUCLID, G_PHASE, G_PROB };
        static const uint8_t HW[8] = { 0, 1, 1, 1, 4, 3, 4, 2 };   /* (v1.7.1, the owner's: "why so many notes so fast": the
                                                  * rolls and cut-ups rare; mutating fragments, drifting phases, a Euclid most) */   /* (the owner's: the riff and the plain Euclid "generic,
                                                  * boring"; the rolls, the cut-ups, the phases more interesting) */
        static const uint8_t OL[6] = { 5, 7, 9, 11, 13, 10 };
        a->gen = HG[pick(&t, HW, 8)]; a->root = 0; a->range = (uint8_t)(RANGE_OCT | (rng_chance(&t, 0.7f) ? 1 : 2));
        a->rate = (uint8_t)(rng_chance(&t, 0.7f) ? R_8 : R_16); a->len = (uint8_t)(rng_chance(&t, 0.6f) ? 16 : 32); a->density = (uint8_t)rr(&t, 25, 45);   /* (v1.7.1:
                                                  * eighths half the time, and sparse: room between the notes) */
        if (a->gen == G_EUCLID || a->gen == G_PHASE) {   /* (against the bar: an odd length, or triplets, or dotted eighths) */
            int x = a->gen == G_EUCLID ? 1 + rng_int(&t, 2) : rng_int(&t, 3);   /* (a Euclid in triplets or dotted only) */
            if (x == 0) a->len = OL[rng_int(&t, 6)];
            else { a->rate = (uint8_t)(x == 1 ? R_8T : R_8D); a->len = (uint8_t)(x == 1 ? 12 : 16); }   /* (v1.7.1: eighth-note triplets, not
                                                  * sixteenths) */
            a->density = (uint8_t)rr(&t, 25, 45);
        } else if (a->gen == G_GLITCH || a->gen == G_MUTANT) {
            a->len = (uint8_t)(rng_chance(&t, 0.5f) ? 12 : 16); if (rng_chance(&t, 0.3f)) a->rate = R_8T;
        } else if (a->gen == G_RATCHET || a->gen == G_BOUNCE) a->density = (uint8_t)rr(&t, 20, 35);
        a->slide = (uint8_t)rr(&t, 0, 12); a->accent = (uint8_t)rr(&t, 15, 35);
        if (rng_chance(&t, 0.7f)) {
            b->gen = G_BASS; b->len = (uint8_t)(rng_chance(&t, 0.65f) ? 32 : 16); b->rate = R_16; b->density = (uint8_t)rr(&t, 20, 40);   /* (v1.7.1:
                                                  * sparser) */
        } else {
            static const uint8_t SB[3] = { G_MARKOV, G_EUCLID, G_TURING };
            b->gen = SB[rng_int(&t, 3)]; b->rate = R_8; b->len = (uint8_t)(a->len % 4 ? 16 : poly_len(&t, 16));   /* (under an odd lead, the bar kept) */ b->density = (uint8_t)rr(&t, 25, 45);
        }
        b->range = (uint8_t)(RANGE_OCT | 1); b->accent = (uint8_t)rr(&t, 10, 25);
        if (rng_chance(&t, 0.6f)) {               /* (the lead hopping between its sounds: each note another, in turn, or a
                                                  * note stepping through them) */
            int v = rng_int(&t, 3); a->voicing = (uint8_t)(v == 0 ? VO_RANDOM : v == 1 ? VO_CYCLE : VO_WSEQ);
        }
    }
}

static void fizz_instrument(Patch *p, Rng *r)
{
    int a0 = p->q[0].to[0], a1 = p->q[0].to[1], b0 = p->q[1].to[0], b1 = p->q[1].to[1];
    int x = rng_int(r, 100);
    if (x < 30) {                                /* SH-101: a dark saw (v1.5: no acid, the owner's: the resonance and squelch down) */
        set_src(&p->s[a0], T_ANALOG, rr(r, 0, 55), rr(r, 0, 10), rr(r, 74, 86), 0, rr(r, 0, 10));
        set_src(&p->s[a1], T_SUB, rr(r, 0, 40), 0, rr(r, 28, 42), p->s[a0].octave, p->s[a0].glide);
        p->reso = (uint8_t)rr(r, 25, 45); p->squelch = (uint8_t)rr(r, 40, 65); p->lp = (uint8_t)rr(r, 40, 60);   /* (v1.5.1: a blip, a
                                                  * quick filter snap, not a squelching acid sweep) */
        p->fattack = 0; p->fdecay = (uint8_t)rr(r, 10, 24); p->keytrk = (uint8_t)rr(r, 60, 80);
    } else if (x < 40) {                         /* JUNO: pulses, PWM, chorus (v1.5: rarer, the chorus lighter: less sweet) */
        set_src(&p->s[a0], T_ANALOG, rr(r, 55, 80), 0, rr(r, 70, 80), 0, rr(r, 0, 8));
        if (rng_chance(r, 0.5f)) { p->s[a0].type = T_REESE; p->s[a0].shape = (uint8_t)rr(r, 8, 22); }   /* (two saws a hair
                                                  * apart: a Juno's strings, slowly moving) */
        set_src(&p->s[a1], T_ANALOG, rr(r, 50, 75), 0, rr(r, 46, 58), -1, p->s[a0].glide);
        p->reso = (uint8_t)rr(r, 15, 35); p->squelch = (uint8_t)rr(r, 15, 40); p->lp = (uint8_t)rr(r, 44, 60);
        Rng f; rng_seed(&f, p->seed ^ 0x7A0u);
        p->drvtype = (uint8_t)(rng_chance(&f, 0.5f) ? CH_JUNO1 : CH_JUNO2); p->drive = (uint8_t)rr(&f, 12, 22);
    } else if (x < 60) {                         /* CZ: phase distortion, a saw bending or a resonant zap (v1.5: more of them) */
        set_src(&p->s[a0], T_CZ, rr(r, 20, 70), 0, rr(r, 72, 84), 0, rr(r, 0, 8)); p->s[a0].var = (uint8_t)rng_int(r, 2);
        set_src(&p->s[a1], T_CZ, rr(r, 10, 40), 0, rr(r, 40, 52), -1, p->s[a0].glide); p->s[a1].var = 0;
        p->reso = (uint8_t)rr(r, 10, 35); p->squelch = (uint8_t)rr(r, 20, 50); p->lp = (uint8_t)rr(r, 52, 72);
    } else if (x < 72) {                         /* DX: an FM growl (v1.5: deeper, darker; no bells) */
        set_src(&p->s[a0], T_FM, rr(r, 45, 75), 0, rr(r, 70, 82), 0, 0); p->s[a0].var = (uint8_t)(rng_chance(r, 0.5f) ? 3 : 5);   /* (v1.7:
                                                  * the modulator a half or 1.5: a growl, a gritty metal; 2 and 3 rang like bells) */
        set_src(&p->s[a1], T_FM, rr(r, 20, 45), 0, rr(r, 40, 52), -1, 0); p->s[a1].var = 0;
        p->reso = (uint8_t)rr(r, 5, 25); p->squelch = (uint8_t)rr(r, 10, 35); p->lp = (uint8_t)rr(r, 50, 70);
    } else if (x < 84) {                         /* BITS: a crushed digital lead over a dark wavetable (v1.5: rough) */
        set_src(&p->s[a0], T_BITS, rr(r, 20, 80), 0, rr(r, 62, 72), 0, 0); p->s[a0].var = (uint8_t)(1 | rng_int(r, 4));   /* (v1.7: a
                                                  * crushed saw, never the chiptune square: twee) */
        set_src(&p->s[a1], T_WAVE, rr(r, 10, 50), 0, rr(r, 40, 52), -1, 0);
        p->reso = (uint8_t)rr(r, 10, 30); p->squelch = (uint8_t)rr(r, 20, 45); p->lp = (uint8_t)rr(r, 50, 70);
    } else {                                     /* WAVETABLE: a PPG lead, the waves swept by its LFOs and lane (the old
                                                  * dealt glitch sources gone: a sine an octave over the top, whistling on, the
                                                  * owner's) */
        set_src(&p->s[a0], T_WAVE, rr(r, 20, 80), 0, rr(r, 72, 84), 0, rr(r, 0, 8));
        set_src(&p->s[a1], T_WAVE, rr(r, 10, 50), 0, rr(r, 40, 52), -1, p->s[a0].glide);
        p->reso = (uint8_t)rr(r, 10, 35); p->squelch = (uint8_t)rr(r, 20, 50); p->lp = (uint8_t)rr(r, 48, 68);
    }
    int y = rng_int(r, 100);
    if (y < 45) {                                /* DX "Lately": FM 1:1, its index falling with each note */
        set_src(&p->s[b0], T_FM, rr(r, 40, 62), 0, rr(r, 66, 76), -1, 0); p->s[b0].var = 0;
    } else if (y < 70) {                         /* REESE */
        set_src(&p->s[b0], T_REESE, rr(r, 25, 60), 0, rr(r, 64, 74), -1, rr(r, 0, 10));
    } else {                                     /* SH-101: a square bass */
        set_src(&p->s[b0], T_ANALOG, rr(r, 40, 60), 0, rr(r, 64, 74), -1, rr(r, 0, 10));
    }
    set_src(&p->s[b1], T_SUB, rr(r, 40, 80), 0, rr(r, 24, 34), -1, p->s[b0].glide);   /* (the sub: an octave under the bass, deep) */
    if (p->vca == V_DRONE) p->vca = V_GATE;
    p->hp = 0;                                   /* (no high-pass: the depth kept) */
    if (p->lofi) { p->lofi = (uint8_t)(p->lofi > 20 ? 20 : p->lofi); p->lofitype = 0; }   /* (LO-FI: a little tape (TYPE all
                                                  * the way left), never the digital crush's grit) */
    for (int s = 0; s < NSRC; s++) p->s[s].ent = 0;   /* (no oscillator overdriven: clean, the owner's) */
    deal_cables(p, r); clean_cables(p);
    deal_lfos(p, r, 1);
    {   /* (v1.5, the owner's: "more of the unpredictable rougher sounds" in FIZZ; their own dice) the lead's timbre thrown
         * about each step (a stepped random LFO on its SHAPE, a sixteenth or an eighth, or its lane), its oscillator
         * driven now and then */
        Rng u; rng_seed(&u, p->seed ^ 0x5C2Au);
        if (rng_chance(&u, 0.3f)) {               /* (v1.5.1: "vague and woolly": the timbre thrown at random less often; a
                                                  * lane most times, the same each time round: a figure you can hear) */
            int i = 0; for (int k = 1; k < NLFO; k++) if (p->l[k].depth < p->l[i].depth) i = k;
            LfoP *l = &p->l[i]; l->shape = LS_RANDOM; l->rate = (uint8_t)(rng_chance(&u, 0.6f) ? 6 : 5);
            l->to = (uint8_t)(a0 * NKINDS + K_SHAPE); l->depth = (uint8_t)rr(&u, 20, 40);
            if (rng_chance(&u, 0.5f)) { l->to = (uint8_t)(DST_ENT + a0); l->depth = (uint8_t)rr(&u, 25, 50); }   /* (v1.7: or its ENTROPY
                                                  * thrown each step: warped, bent, now and then grained) */
        } else { p->q[0].lane_to = (uint8_t)(a0 * NKINDS + K_SHAPE); p->q[0].lane_amt = (uint8_t)rr(&u, 35, 65); }
        if (rng_chance(&u, 0.45f)) p->s[a0].ent = (uint8_t)(rng_chance(&u, 0.7f) ? rr(&u, 15, 45) : rr(&u, 45, 70));   /* (v1.7: ENTROPY,
                                                  * in DRIVE's place: warped, or bent, now and then grained) */
        if (rng_chance(&u, 0.0f)) {               /* (v1.7.1: off, the owner's: too fast) (the lead's RATE stepping now and then, a bar or two at a time: into
                                                  * triplets, thirty-seconds or eighths and back, braindance's lurches) */
            int i = -1; for (int k = 0; k < NLFO; k++) if (p->l[k].to != (uint8_t)(a0 * NKINDS + K_SHAPE) && (i < 0 || p->l[k].depth < p->l[i].depth)) i = k;
            if (i >= 0) { LfoP *l = &p->l[i]; l->shape = LS_RANDOM; l->rate = (uint8_t)(rng_chance(&u, 0.6f) ? 2 : 1); l->to = DST_RATE1; l->depth = (uint8_t)rr(&u, 22, 40); }
        }
    }
}

static int bloom_stab(const Patch *p) { int t = p->s[p->q[1].to[0] % NSRC].type; return t != T_PING && t != T_STRING; }

/* ------------------------------------------------------------------ TEMPERAMENTS (v1.2, the owner's: "too nice, a bit
 * generic"). Each REC dealt TAME (as before), ALIVE or FERAL: the wilder ones bring back the strangeness the cleaning-up
 * took away, never the out-of-tune buzz: cross modulation only between oscillators playing the same notes (or a hidden
 * one, which always follows) on whole-number ratios; deeper cables; the new types, voicings, ALGORITHMS and VECTOR; the
 * polish (the chorus, the glue) not always on; the roles broken now and then */
int patch_temper = 0, patch_temper_force = -1;
static void deal_prog(Patch *p, uint32_t seed);
static void deal_form(Patch *p);
const char *const TEMPER_NAME[NUM_TEMPERS] = { "TAME", "ALIVE", "FERAL" };

static int ratio_whole(int r) { return r <= 5; }   /* (1:1 2:1 3:1 4:1 1:2 3:2: a harmonic between them) */
static int same_notes(const Patch *p, int a, int b)   /* (a and b always on the same note: in tune into each other) */
{
    if (hidden(p, a) || hidden(p, b)) return 1;
    for (int q = 0; q < NSEQ; q++) {
        const SeqP *sq = &p->q[q];
        if (((sq->to[0] == a && sq->to[1] == b) || (sq->to[0] == b && sq->to[1] == a)) && sq->voicing == VO_UNISON) return 1;
    }
    return 0;
}
static int free_cable(Patch *p) { for (int i = 0; i < NCAB; i++) if (!pcab(p, i)->on) return i; return -1; }
static int body_type(int t) { return t == T_STRING || t == T_BOWED || t == T_PING || t == T_MODAL || t == T_SCANNED || t == T_VOICE; }

static void wild_cables(Patch *p, Rng *r, int n, int lo, int hi)
{
    for (int k = 0, g = 0; k < n && g < 40; g++) {
        int a = rng_int(r, NSRC), b = rng_int(r, NSRC), slot = free_cable(p);
        if (slot < 0) return;
        if (a == b || hidden(p, b) || !ratio_whole(p->s[a].ratio) || !ratio_whole(p->s[b].ratio)) continue;
        int to;
        if (body_type(p->s[b].type) && rng_chance(r, 0.4f)) to = DST_EXC + b;             /* (one playing another's body) */
        else if (rng_chance(r, 0.06f)) to = DST_FOL + b;                                   /* (one following another) */
        else {
            if (!same_notes(p, a, b)) continue;  /* (into a pitch, ring or sync: only on the same notes) */
            static const uint8_t KW[NKINDS] = { 3, 4, 0, 2, 2 };   /* FM PM - RING SYNC */
            int kd = pick(r, KW, NKINDS);
            if (p->pers == PERS_TEMPLE && kd != K_PM) kd = K_PM;   /* (TEMPLE: only a glassy PM) */
            to = b * NKINDS + kd;
        }
        int dup = 0; for (int i = 0; i < NCAB; i++) dup |= pcab(p, i)->on && pcab(p, i)->from == a && pcab(p, i)->to == to;
        if (dup) continue;
        Cable *c = pcab(p, slot); c->on = 1; c->from = (uint8_t)a; c->to = (uint8_t)to; c->amt = (uint8_t)rr(r, lo, hi);
        k++;
    }
}

static int heard_pick(const Patch *p, Rng *r, int avoid_sub)
{
    int c[NSRC], n = 0;
    for (int s = 0; s < NSRC; s++) if (!hidden(p, s) && !(avoid_sub && p->s[s].type == T_SUB)) c[n++] = s;
    return n ? c[rng_int(r, n)] : -1;
}

/* ALGORITHMS dealt (FIZZ's DX leads and "Lately" basses, BLOOM's FM stabs and basses): the four oscillators made
 * operators, the first sequencer on A and B, the second on C and D */
static void deal_algo(Patch *p, Rng *r, int wild)
{
    static const uint8_t AF[NUM_ALGOS] = { 0, 2, 0, 0, 3, 8, 0, 4, 0 };   /* (1, 4 a stack and a branch, 5 two pairs, 7 a pair and two) */
    static const uint8_t AW[NUM_ALGOS] = { 0, 3, 2, 3, 3, 4, 0, 3, 0 };   /* (FERAL's: any but 6) */
    int al = pick(r, wild ? AW : AF, NUM_ALGOS);
    if (al < 1) al = 5;
    p->algo = (uint8_t)al;
    p->q[0].to[0] = 0; p->q[0].to[1] = 1; p->q[1].to[0] = 2; p->q[1].to[1] = 3;
    static const uint8_t MR[NUM_RATIOS] = { 4, 4, 2, 1, 2, 1, 0, 0, 0, 0, 0, 0 };   /* (a modulator's ratio: whole numbers, a half) */
    int lo = p->pers == PERS_TEMPLE ? 15 : 30, hi = p->pers == PERS_TEMPLE ? 40 : wild ? 85 : 70;
    for (int s = 0; s < NSRC; s++) {
        SrcP *q = &p->s[s];
        int mod = algo_is_mod(al, s);
        q->type = T_SINE; q->ent = 0; q->glide = s == 0 ? q->glide : 0; q->var = 0;
        q->shape = (uint8_t)(mod ? (s == 3 ? rr(r, 0, 55) : rr(r, 0, 15)) : rr(r, 0, 12));   /* (SINE's feedback: D's most, a DX's op 4) */
        q->ratio = (uint8_t)(mod ? pick(r, MR, NUM_RATIOS) : (rng_chance(r, 0.8f) ? 0 : 1));
        q->level = (uint8_t)(mod ? rr(r, lo, hi) : rr(r, 58, 72));   /* (a modulator's LEVEL its depth) */
    }
    p->s[0].octave = 0; p->s[1].octave = 0;
    p->s[2].octave = p->pers == PERS_FIZZ || p->pers == PERS_BLOOM ? -1 : 0; p->s[3].octave = p->s[2].octave;
    p->q[0].voicing = VO_UNISON; p->q[1].voicing = VO_UNISON;
    for (int i = 0; i < NCAB; i++) { Cable *c = pcab(p, i); if (c->on && c->from < NSRC && c->to < DST_LP && c->to % NKINDS <= K_PM) c->on = 0; }   /* (the
                                                  * algorithm's FM is the FM: no other pitch cables) */
    if (p->fdecay < 30) p->fdecay = (uint8_t)rr(r, 30, 55);   /* (the FILTER ENV its brightness's fall too) */
}

static void temper(Patch *p, Rng *r, int seqs_too)
{
    static const uint8_t TW[NUM_PERS][NUM_TEMPERS] = { { 20, 45, 35 }, { 35, 45, 20 }, { 65, 35, 0 }, { 35, 45, 20 } };   /* (FIZZ spicier, the owner's) */
    int t = pick(r, TW[p->pers % NUM_PERS], NUM_TEMPERS), pe = p->pers;
    if (patch_temper_force >= 0 && patch_temper_force < NUM_TEMPERS) t = patch_temper_force;   /* (tools/render's TEMPER=) */
    patch_temper = t;
    if (t == 0) return;
    const int fe = t == 2, clean = pe == PERS_FIZZ || pe == PERS_BLOOM;
    /* ALGORITHMS: FIZZ and BLOOM's DX patches, sometimes the others' */
    float pa = pe == PERS_FIZZ ? (fe ? 0.35f : 0.22f) : pe == PERS_BLOOM ? (fe ? 0.3f : 0.2f) : pe == PERS_TEMPLE ? 0.1f : (fe ? 0.15f : 0.0f);
    int al = rng_chance(r, pa);
    if (al) deal_algo(p, r, fe);
    /* the new types in, by personality (never two GRAINS: the heaviest) */
    if (!al) {
        static const uint8_t NT[NUM_PERS][6] = {   /* SCAN MODAL CHAOS GRAINS LOGIC TERRAIN */
            { 3, 1, 3, 0, 4, 3 }, { 3, 4, 0, 1, 1, 2 }, { 4, 5, 0, 1, 0, 1 }, { 2, 2, 4, 3, 4, 3 } };   /* (TEMPLE: no CHAOS or LOGIC) */
        float pn = pe == PERS_SWAMP ? (fe ? 0.75f : 0.45f) : pe == PERS_TEMPLE ? 0.4f : pe == PERS_FIZZ ? (fe ? 0.65f : 0.35f) : fe ? 0.45f : 0.22f;
        int nn = rng_chance(r, pn) ? (fe && rng_chance(r, 0.4f) ? 2 : 1) : 0, grains = 0;
        for (int k = 0; k < nn; k++) {
            int s = heard_pick(p, r, 1); if (s < 0) break;
            int ty = T_SCANNED + pick(r, NT[pe % NUM_PERS], 6);
            if (ty == T_GRAINS && grains++) ty = T_SCANNED;
            if (ty == T_CHAOS && pe == PERS_TEMPLE && !fe) ty = T_MODAL;
            SrcP *q = &p->s[s]; q->type = (uint8_t)ty; q->var = (uint8_t)rng_int(r, 8);
            q->shape = (uint8_t)(ty == T_CHAOS ? rr(r, fe ? 30 : 15, fe ? 85 : 55) : rr(r, 25, 80));
        }
    }
    /* cross modulation back, in tune; and the cables deeper */
    for (int i = 0; i < NCAB; i++) { Cable *c = pcab(p, i); if (c->on && c->from < NSRC) c->amt = (uint8_t)clampi(c->amt * (fe ? 3 : 2), 1, fe ? 60 : 32); }
    wild_cables(p, r, fe ? rr(r, 2, 3) : rr(r, 1, 2), fe ? 18 : 10, fe ? 55 : 30);
    /* an oscillator's own drive (FERAL), the chorus and the glue not always on */
    if (fe) { int s = heard_pick(p, r, 1); if (s >= 0 && !al) p->s[s].ent = (uint8_t)rr(r, clean ? 12 : 20, clean ? 30 : 55); }
    if (rng_chance(r, fe ? 0.55f : 0.3f)) p->drive = 0;
    if (fe && rng_chance(r, 0.35f)) p->cmptype = (uint8_t)(rng_chance(r, 0.6f) ? CM_SP404 : CM_FOLD);
    /* VECTOR: a slow morph across the four on one LFO (two: round them) */
    if (rng_chance(r, pe == PERS_TEMPLE ? 0.55f : fe ? 0.45f : 0.25f) && !al) {
        int i = 0; for (int k = 1; k < NLFO; k++) if (p->l[k].depth < p->l[i].depth) i = k;
        static const uint8_t VR[5] = { 1, 2, 20, 21, 12 };   /* (2 bars, 1 bar, 8 and 16 bars, 0.25 Hz) */
        LfoP *l = &p->l[i]; l->shape = (uint8_t)(rng_chance(r, 0.6f) ? LS_SMOOTH : LS_SINE); l->rate = VR[rng_int(r, 5)]; l->to = DST_VECX; l->depth = (uint8_t)rr(r, 45, 90);
        if (rng_chance(r, 0.5f)) { int j = (i + 1) % NLFO; LfoP *m = &p->l[j]; m->shape = l->shape; m->rate = VR[rng_int(r, 5)]; m->to = DST_VECY; m->depth = (uint8_t)rr(r, 45, 90); }
    }
    /* FERAL: an LFO quick on a timbre (gurgling), BREAKS for the others too */
    if (fe) {
        int s = heard_pick(p, r, 0), i = rng_int(r, NLFO);
        if (s >= 0) { LfoP *l = &p->l[i]; l->shape = (uint8_t)(rng_chance(r, 0.5f) ? LS_RANDOM : LS_SMOOTH); l->rate = (uint8_t)rr(r, 14, 17); l->to = (uint8_t)(s * NKINDS + K_SHAPE); l->depth = (uint8_t)rr(r, 25, 60); }
        if (pe != PERS_SWAMP) p->brk = (uint8_t)rr(r, 15, 40);
    } else if (pe != PERS_SWAMP && rng_chance(r, 0.15f) && pe != PERS_TEMPLE) p->brk = (uint8_t)rr(r, 5, 20);
    if (!seqs_too || al) return;
    /* the voicings: a melody hopping between the sounds (RANDOM, CYCLE) or stepping through them in a note (WAVE SEQ) */
    {   int q = pe == PERS_FIZZ ? 0 : 1;          /* (FIZZ's lead; the others' second: BLOOM's stabs, SWAMP's fast one) */
        if (pe == PERS_TEMPLE) q = rng_int(r, NSEQ);
        if (rng_chance(r, pe == PERS_FIZZ ? (fe ? 0.5f : 0.25f) : fe ? 0.35f : 0.15f)) {
            int v = rng_int(r, 3);
            p->q[q].voicing = (uint8_t)(v == 0 ? VO_RANDOM : v == 1 ? VO_CYCLE : (pe == PERS_BLOOM && !fe ? VO_CYCLE : VO_WSEQ));
        }
    }
    /* FERAL: the roles broken now and then: the second sequencer glitching */
    if (fe && pe != PERS_SWAMP && p->q[1].gen != G_BASS && p->q[1].gen != G_RIFF && rng_chance(r, 0.3f)) {   /* (never a riff's) */
        static const uint8_t BG[4] = { G_GLITCH, G_MUTANT, G_RATCHET, G_PROB };
        p->q[1].gen = BG[rng_int(r, 4)];
    }
}

/* FIZZ defined (v1.5.1, the owner's: "too vague and woolly sounding, low character, even with MOOD turned up"), after
 * the temperament too: the filter open (never under 44), no lo-fi, the chorus light (a Juno's a little more), the
 * notes short, the subs lower, the filter's movement from the notes (its envelope), not from slow LFOs or lanes
 * sweeping it shut, slides rare (a slide smears), the lead busier: its figure clear */
static void fizz_define(Patch *p, int what)   /* (what: 1 the sound, 2 the sequencers, 0 the LFOs and lanes only) */
{
    for (int i = 0; i < NLFO; i++) if (p->l[i].to == DST_LP && p->l[i].depth > 18) p->l[i].depth = 18;
    for (int q = 0; q < NSEQ; q++) if (p->q[q].lane_to == DST_LP) { p->q[q].lane_to = (uint8_t)(p->q[q].to[0] % NSRC * NKINDS + K_SHAPE); }
    if (what & 2) {
        for (int q = 0; q < NSEQ; q++) if (p->q[q].slide > 4) p->q[q].slide = (uint8_t)(p->q[q].slide % 5);
        if (p->q[0].density > 50) p->q[0].density = (uint8_t)(30 + p->q[0].density % 20);   /* (v1.7.1: never busy) */
    }
    if (!(what & 1)) return;
    if (p->lp < 44) p->lp = (uint8_t)(44 + p->lp % 14);
    {   /* (the filter envelope's snap held to about 2.7 kHz at its peak, over the cutoff's own: wide open at a note's start, a bright
         * saw's or zap's edge cracks like a click) */
        if (p->lp > 62) p->lp = 62;
        int sq_max = (int)((5.5f - (float)p->lp * 0.08f) / 0.036f);
        if (sq_max < 10) sq_max = 10;
        if (p->squelch > sq_max) p->squelch = (uint8_t)sq_max;
    }
    deal_grit(p);                                 /* (v1.7: a distortion or fold two rolls in five; tape or crush never: woolly) */
    if (p->lofitype < 50 || p->lofi > 45) p->lofi = 0;
    if (p->drive > 22) p->drive = 22;
    if (p->decay > 45) p->decay = (uint8_t)(25 + p->decay % 20);
    if (p->attack > 4) p->attack = 4;
    if (p->fdecay > 35) p->fdecay = (uint8_t)(15 + p->fdecay % 20);
    for (int s = 0; s < NSRC; s++) if (p->s[s].type == T_SUB && p->s[s].level > 34) p->s[s].level = 34;
    {   /* (the lead over the bass: its level up, the bass's down; a lead hopping between its sounds hops to a sound with a
         * character of its own (a DX growl, a CZ zap, a FOLD or a REESE, in its register), never to a sub or a quiet pad) */
        int a0 = p->q[0].to[0] % NSRC, a1 = p->q[0].to[1] % NSRC, b0 = p->q[1].to[0] % NSRC;
        Rng c; rng_seed(&c, p->seed ^ 0xDEF1u);
        if (p->algo == 0) {
            if (p->s[a0].level < 76) p->s[a0].level = (uint8_t)rr(&c, 76, 84);
            if (p->s[b0].level > 74 && b0 != a0 && b0 != a1) p->s[b0].level = (uint8_t)rr(&c, 66, 74);
            int v = p->q[0].voicing;
            if ((v == VO_RANDOM || v == VO_CYCLE || v == VO_WSEQ) && (p->s[a1].type == T_SUB || p->s[a1].level < 60 || p->s[a1].octave < 0)) {
                static const uint8_t HT[4] = { T_FM, T_CZ, T_FOLD, T_REESE };   /* (v1.7: no bell or pluck: twee) */
                int t = HT[rng_int(&c, 4)];
                set_src(&p->s[a1], t, rr(&c, 30, 70), 0, rr(&c, 68, 78), 0, 0);
                p->s[a1].var = (uint8_t)(t == T_FM ? 5 : t == T_CZ ? 1 : 0);
            }
        }
    }
}

/* TEMPLE calmed (v1.5, the owner's: "gone too rough, it needs to sound more ambient and meditative"): no grit on any
 * sound, the filter mostly closed and soft, cross modulation only a glassy PM and gentle, nothing breaking, no LFO
 * quicker than a slow breath on a sound's timbre or level */
static void temple_calm(Patch *p, int all)
{
    for (int i = 0; i < NCAB; i++) {
        Cable *c = pcab(p, i);
        if (!c->on || c->from >= NSRC || c->to >= DST_LP) continue;
        int k = c->to % NKINDS;
        if (k == K_FM || k == K_RING || k == K_SYNC) c->to = (uint8_t)(c->to / NKINDS * NKINDS + K_PM);
        if (c->amt > 16) c->amt = 16;
        for (int j = 0; j < i; j++) if (pcab(p, j)->on && pcab(p, j)->from == c->from && pcab(p, j)->to == c->to) { c->on = 0; break; }
    }
    for (int i = 0; i < NLFO; i++) {
        LfoP *l = &p->l[i];
        if (l->rate >= 14 && l->rate <= 19) l->rate = 13;   /* (no wobble faster than 0.6 Hz) */
        if (l->rate >= 5 && l->rate <= 9) l->rate = 1;      /* (nor an eighth's or a sixteenth's: two bars) */
    }
    if (!all) return;                            /* (HOME + REC, LFO + REC: the cables and LFOs only) */
    {   /* (v1.7) ENTROPY only its gentlest third (the cycle warped), on one sound in three; and one roll in three a slow
         * breath of it, a sine over four or eight bars */
        Rng t; rng_seed(&t, p->seed ^ 0x7E4Bu);
        int any = -1;
        for (int s = 0; s < NSRC; s++) { p->s[s].ent = (uint8_t)(p->s[s].level && rng_chance(&t, 0.33f) ? rr(&t, 8, 25) : 0); if (p->s[s].level && any < 0) any = s; }
        if (any >= 0 && rng_chance(&t, 0.33f)) {
            int i = 0; for (int k = 1; k < NLFO; k++) if (p->l[k].depth < p->l[i].depth) i = k;
            p->l[i].shape = LS_SINE; p->l[i].rate = (uint8_t)(rng_chance(&t, 0.5f) ? 0 : 20); p->l[i].to = (uint8_t)(DST_ENT + any); p->l[i].depth = (uint8_t)rr(&t, 20, 30);
            if (p->s[any].ent < 15) p->s[any].ent = 15;
        }
    }
    for (int s = 0; s < NSRC; s++) { if (p->s[s].type == T_FOLD && p->s[s].shape > 25) p->s[s].shape = (uint8_t)(10 + p->s[s].shape / 6); }   /* (a FOLD
                                                  * barely folded: warm, not buzzing) */
    if (p->lp > 50) p->lp = (uint8_t)(38 + (p->lp - 50) / 2);   /* (28..70 dealt: now 28..48) */
    if (p->reso > 22) p->reso = 22;
    if (p->squelch > 30) p->squelch = 30;
    if (p->cmptype == CM_SP404 || p->cmptype == CM_FOLD) p->cmptype = 0;
    p->brk = 0;
}


/* ------------------------------------------------------------------ v2.1: the personalities remade (the owner's)
 * FIZZ after his references (Autechre, Richard Devine), measured: it had no top, was mostly silence between notes,
 * clean tones, loops too regular. BLOOM peak-time hypnotic techno; TEMPLE a facelift toward Tim Hecker and Oneohtrix
 * Point Never, modern ambient drone; SWAMP lo-fi hip hop and Burial. Every one: VOICES EACH (each oscillator its own
 * envelope and filter, never blurring into one), four fixed roles, a BED held open (HOLD) so it never falls silent,
 * grain where it belongs. Each in parts, so REC's partial rolls deal only theirs: 1 the instrument (the sounds, the
 * envelope and filter), 2 the sequencers, 4 the LFOs and lanes, 8 the effects. Rolls before v2.1 (saved patches) are
 * untouched: these only deal */
static void lfo(Patch *p, int i, int shape, int rate, int to, int depth);
int patch_stac = 1;                       /* (v3.3: FIZZ short; the renderer's STAC=0 as v3.2, for comparing) */
int patch_4x4 = 1;                        /* (v3.2: every roll on 4X4; the renderer's FREE=1 as before, for comparing) */
int patch_keys = 0;                       /* (v3.4: KEYS IN REC) */
int patch_new = 15;                       /* (the personalities remade, a bit each: the renderer's NEW=0 the old, for comparing) */
static int is_new(const Patch *p) { return (patch_new >> (p->pers % NUM_PERS)) & 1; }

static void src_set(Patch *p, int s, Rng *z, const uint8_t *types, const uint8_t *w, int n, int sh_lo, int sh_hi, int ent_lo, int ent_hi, int lv_lo, int lv_hi, int oct, int glide)
{
    int t = types[pick(z, w, n)];
    set_src(&p->s[s], t, rr(z, sh_lo, sh_hi), rr(z, ent_lo, ent_hi), rr(z, lv_lo, lv_hi), oct, glide);
    p->s[s].ratio = 0; p->s[s].sflags = 0; p->s[s].var = (uint8_t)rng_int(z, 4);
    if (t == T_BITS) p->s[s].var |= 1;           /* (a crushed saw, never the chiptune square: twee) */
}

static void new_voice(Patch *p, Rng *z, int vca, int dec_lo, int dec_hi, int lp_lo, int lp_hi, int rs_lo, int rs_hi, int sq_lo, int sq_hi, int fd_lo, int fd_hi, int air)
{
    p->algo = 0; p->vmode = VM_EACH; p->vca = (uint8_t)vca; p->hp = 0;
    p->decay = (uint8_t)rr(z, dec_lo, dec_hi); p->lp = (uint8_t)rr(z, lp_lo, lp_hi); p->reso = (uint8_t)rr(z, rs_lo, rs_hi);
    p->squelch = (uint8_t)rr(z, sq_lo, sq_hi); p->fdecay = (uint8_t)rr(z, fd_lo, fd_hi);
    if (air) p->s[0].sflags |= SX_AIR;
}

/* (the owner's: "the noise too dominant across all rolls: some rolls where it's not there or a bit quieter") the bed
 * or texture: one roll in four none (hidden), two in five quieter, the rest as dealt */
static void bed_dice(Patch *p, int s, Rng *z)
{
    int t = p->s[s].type;
    if (t == T_CRACKLE) p->s[s].shape = (uint8_t)rr(z, 15, 55);   /* (pops now and then, not a fire) */
    if (t == T_RAIN) p->s[s].shape = (uint8_t)rr(z, 10, 45);
    if (t == T_GLASS) p->s[s].shape = (uint8_t)rr(z, 15, 60);
    int x = rng_int(z, 100);
    if (x < 25) p->s[s].level = 0;
    else if (x < 65) p->s[s].level = (uint8_t)(p->s[s].level * 3 / 5);
}
/* (and ENTROPY's grain: a roll in three nearly clean) */
static void ent_dice(Patch *p, Rng *z) { if (rng_chance(z, 0.33f)) for (int s = 0; s < NSRC; s++) p->s[s].ent = (uint8_t)(p->s[s].ent / 4); }

static void roles(Patch *p, int a0, int a1, int b0, int b1) { p->q[0].to[0] = (uint8_t)a0; p->q[0].to[1] = (uint8_t)a1; p->q[1].to[0] = (uint8_t)b0; p->q[1].to[1] = (uint8_t)b1; }
static void lanes_off(Patch *p) { for (int q = 0; q < NSEQ; q++) { p->q[q].lane_to = 0; p->q[q].lane_amt = 0; } }
static void lfos_off(Patch *p) { for (int i = 0; i < NLFO; i++) { p->l[i].depth = 0; p->ltrig[i] = 0; } }

/* FIZZ: a LEAD of detailed metallic or digital tone whose notes hop onto the DETAIL (small struck, grained or whistling
 * sounds an octave up), a BASS line an octave down, and a BED held open underneath, churning */
static void new_fizz(Patch *p, Rng *z, int what)
{
    SeqP *a = &p->q[0], *b = &p->q[1];
    roles(p, 0, 1, 2, 3);
    if (what & 1) {
        static const uint8_t LT[7] = { T_FM, T_CZ, T_BITS, T_LOGIC, T_SYNC, T_TERRAIN, T_WAVE }, LW[7] = { 4, 3, 2, 2, 2, 2, 1 };
        src_set(p, 0, z, LT, LW, 7, 30, 80, 15, 55, 74, 82, rng_chance(z, 0.4f) ? 0 : 1, 0);
        if (p->s[0].type == T_FM) p->s[0].var = (uint8_t)(rng_chance(z, 0.5f) ? 5 : 6); else if (p->s[0].type == T_CZ) p->s[0].var = 1;
        static const uint8_t DT[9] = { T_MODAL, T_PING, T_GRAINS, T_NOISE, T_BITS, T_LOGIC, T_GLASS, T_DIGINOISE, T_BONGO }, DW[9] = { 3, 2, 3, 2, 3, 3, 2, 1, 3 };
        src_set(p, 1, z, DT, DW, 9, 25, 75, 10, 55, 60, 72, 1, 0);
        if (p->s[1].type == T_NOISE) p->s[1].shape = (uint8_t)(rng_chance(z, 0.5f) ? rr(z, 5, 30) : rr(z, 70, 95));
        if (p->s[1].type == T_MODAL) p->s[1].var = (uint8_t)(rng_chance(z, 0.5f) ? 1 : 2);
        static const uint8_t BT[5] = { T_FM, T_CZ, T_REESE, T_SYNC, T_ANALOG }, BW[5] = { 4, 2, 2, 1, 1 };
        src_set(p, 2, z, BT, BW, 5, 25, 65, 10, 35, 64, 72, -1, rng_chance(z, 0.3f) ? rr(z, 3, 8) : 0);
        if (p->s[2].type == T_FM) p->s[2].var = (uint8_t)(rng_chance(z, 0.5f) ? 0 : 3); else p->s[2].var = 0;
        static const uint8_t ET[12] = { T_GRAINS, T_CHAOS, T_TERRAIN, T_SCANNED, T_NOISE, T_BOWED, T_WAVE, T_DIGINOISE, T_METAL, T_GLASS, T_SPECTRAL, T_FREEZE }, EW[12] = { 3, 3, 3, 2, 1, 2, 1, 2, 2, 2, 1, 1 };
        src_set(p, 3, z, ET, EW, 12, 20, 70, 20, 60, 26, 36, rng_chance(z, 0.5f) ? 0 : 1, 30);
        for (int s = 0; s < NSRC; s++) p->s[s].pan = (uint8_t)rr(z, 25, 75);
        /* v3.3, the owner's: "vca env max decay 30 and voices single or pair", then "just take the drone out or add
         * it to the env and we can keep each"; "some background drone which I don't like but the staccato
         * sounds good now we have 4x4 mode": short notes, the fourth sound one of them (v2.1 to v3.2 held it open behind the rest) */
        if (!patch_stac) p->s[3].sflags = SX_HOLD;
        bed_dice(p, 3, z); ent_dice(p, z);
        const int gated = !rng_chance(z, 0.6f);
        new_voice(p, z, gated && !patch_stac ? V_GATE : V_ENV, patch_stac ? 16 : 25, patch_stac ? 30 : 55, 78, 96, 10, 35, 25, 50, 10, 30, 1);
        if (patch_stac) { Rng v = *z; rng_u32(&v); p->vmode = (uint8_t)rng_int(&v, NUM_VMODES); }   /* ("if we can get some variety": ONE, PAIRS, EACH) */
        p->attack = (uint8_t)rr(z, 0, 2); p->fattack = 0; p->keytrk = (uint8_t)rr(z, 50, 75);
    }
    if (what & 2) {
        static const uint8_t AG[6] = { G_GLITCH, G_MUTANT, G_PHASE, G_EUCLID, G_TURING, G_RATCHET }, AW[6] = { 3, 3, 2, 2, 2, 1 };
        static const uint8_t OL[7] = { 12, 16, 10, 14, 9, 11, 16 };   /* (a loop to hear, a little against the bar) */
        a->gen = AG[pick(z, AW, 6)]; a->len = OL[rng_int(z, 7)]; a->rate = (uint8_t)(rng_chance(z, 0.85f) ? R_16 : R_8T);
        if (patch_4x4) a->rate = R_16;           /* (v3.2: straight; its odd lengths start again with the bar) */
        a->density = (uint8_t)rr(z, 40, 60); a->range = (uint8_t)(RANGE_OCT | (rng_chance(z, 0.5f) ? 1 : 2)); a->root = 0;
        a->accent = (uint8_t)rr(z, 20, 40); a->slide = (uint8_t)rr(z, 0, 8);
        a->voicing = (uint8_t)(rng_chance(z, 0.5f) ? VO_RANDOM : VO_CYCLE);
        static const uint8_t BG2[4] = { G_EUCLID, G_TURING, G_MARKOV, G_PHASE }, BW2[4] = { 4, 2, 2, 1 };
        b->gen = BG2[pick(z, BW2, 4)]; b->len = (uint8_t)poly_len(z, a->len < 8 ? 16 : a->len); b->rate = (uint8_t)(rng_chance(z, 0.5f) ? R_8 : R_16);
        if (patch_4x4) b->rate = R_16;           /* (v3.2: eighths off the beat were every techno bassline) */
        b->density = (uint8_t)rr(z, 20, 35); b->range = (uint8_t)(RANGE_OCT | 1); b->root = 0; b->voicing = VO_UNISON;
        b->accent = (uint8_t)rr(z, 10, 25); b->slide = (uint8_t)rr(z, 0, 15);
    }
    if (what & 4) {   /* (the lead's timbre thrown each step; the bed churning slowly, its grain breathing; the detail moving) */
        lfos_off(p); lanes_off(p);
        a->lane_to = (uint8_t)(rng_chance(z, 0.5f) ? DST_ENT + 0 : 0 * NKINDS + K_SHAPE); a->lane_amt = (uint8_t)rr(z, 30, 60);
        lfo(p, 0, LS_RANDOM, rng_chance(z, 0.6f) ? 6 : 5, 0 * NKINDS + K_SHAPE, rr(z, 20, 40));
        lfo(p, 1, LS_SMOOTH, rr(z, 10, 12), 3 * NKINDS + K_SHAPE, rr(z, 30, 60));
        lfo(p, 2, LS_SMOOTH, rr(z, 10, 12), DST_ENT + 3, rr(z, 25, 50));
        lfo(p, 3, LS_RANDOM, 6, DST_ENT + 1, rr(z, 15, 35));
        lfo(p, 4, LS_SINE, rr(z, 1, 2), DST_PAN + 3, rr(z, 30, 60));
        lfo(p, 5, LS_RANDOM, rr(z, 5, 6), 1 * NKINDS + K_SHAPE, rr(z, 15, 35));
    }
    if (what & 8) {
        p->panning = (uint8_t)rr(z, 55, 80);
        if (rng_chance(z, 0.4f)) { p->lofitype = (uint8_t)rr(z, 28, 40); p->lofi = (uint8_t)rr(z, 15, 40); }   /* (a digital crush's grain) */
    }
}

/* BLOOM: peak-time hypnotic techno. A rolling BASS off the kick, the STABS on a length against the bar (a fifth, or
 * the sound alone), their filter snapping, slowly swept; a BED of dark hiss or air held under it all */
static void warehouse(Patch *p, Rng *z, int what);
static void new_bloom(Patch *p, Rng *z, int what)
{
    SeqP *a = &p->q[0], *b = &p->q[1];
    if (patch_stac) { warehouse(p, z, what); return; }
    roles(p, 0, 3, 1, 2);
    if (what & 1) {
        static const uint8_t BT[5] = { T_FM, T_REESE, T_ANALOG, T_SUB, T_808 }, BW[5] = { 4, 3, 2, 1, 1 };
        src_set(p, 0, z, BT, BW, 5, 15, 50, 0, 20, 76, 84, -1, 0);
        if (p->s[0].type == T_FM) p->s[0].var = 0; else if (p->s[0].type == T_ANALOG) p->s[0].shape = (uint8_t)rr(z, 0, 20);
        static const uint8_t ST[6] = { T_REESE, T_KEYS, T_WAVE, T_FM, T_ANALOG, T_BONGO }, SW[6] = { 3, 2, 2, 2, 1, 1 };
        src_set(p, 1, z, ST, SW, 6, 15, 45, 0, 25, 62, 72, 0, 0);
        if (p->s[1].type == T_FM) p->s[1].var = (uint8_t)(rng_chance(z, 0.5f) ? 3 : 5);
        if (p->s[1].type == T_ANALOG) p->s[1].shape = (uint8_t)rr(z, 50, 70);
        p->s[2] = p->s[1]; p->s[2].level = (uint8_t)(p->s[1].level - 6);   /* (its partner: a fifth up, a little under it) */
        if (rng_chance(z, 0.25f)) { set_src(&p->s[2], T_FM, rr(z, 30, 60), rr(z, 10, 30), rr(z, 52, 60), 1, 0); p->s[2].var = 5; p->s[2].ratio = 0; }   /* (or a metal ping over it) */
        static const uint8_t ET[8] = { T_HISS, T_WIND, T_RUMBLE, T_METAL, T_NOISE, T_GRAINS, T_WAVE, T_BOWED }, EW[8] = { 3, 3, 1, 2, 2, 1, 1, 1 };
        src_set(p, 3, z, ET, EW, 8, 10, 40, 20, 50, 22, 32, rng_chance(z, 0.5f) ? 0 : 1, 40);
        p->s[3].sflags = SX_HOLD; bed_dice(p, 3, z);
        p->s[0].pan = 50; p->s[1].pan = (uint8_t)rr(z, 35, 50); p->s[2].pan = (uint8_t)rr(z, 50, 65); p->s[3].pan = 50;
        new_voice(p, z, V_GATE, 25, 45, 50, 70, 15, 45, 30, 60, 8, 25, 1);
        p->attack = 0; p->fattack = 0; p->keytrk = (uint8_t)rr(z, 60, 80);
    }
    if (what & 2) {
        a->gen = G_BASS; a->len = (uint8_t)(rng_chance(z, 0.65f) ? 16 : 32); a->rate = R_16; a->density = (uint8_t)rr(z, 80, 96);
        a->range = (uint8_t)(RANGE_OCT | 1); a->root = 0; a->voicing = VO_UNISON; a->accent = (uint8_t)rr(z, 15, 35); a->slide = (uint8_t)rr(z, 0, 10);
        static const uint8_t SG[4] = { G_EUCLID, G_PHASE, G_MARKOV, G_RIFF }, SGW[4] = { 4, 2, 2, 1 };
        static const uint8_t SL[6] = { 3, 5, 6, 7, 12, 10 };   /* (hypnotic: a length against the bar's 16) */
        b->gen = SG[pick(z, SGW, 4)]; b->len = SL[rng_int(z, 6)];
        { int x = rng_int(z, 100); b->rate = (uint8_t)(x < 45 ? R_16 : x < 80 ? R_8 : R_8D); }
        b->density = (uint8_t)rr(z, 18, 34); b->range = (uint8_t)(RANGE_OCT | 1); b->root = (uint8_t)(rng_chance(z, 0.6f) ? 0 : rr(z, 2, 4));
        if (rng_chance(z, 0.6f)) { b->voicing = VO_HARMONY; b->interval = 4; } else b->voicing = VO_UNISON;
        b->accent = (uint8_t)rr(z, 15, 35); b->slide = 0;
        p->swing = (uint8_t)rr(z, 0, 12);
    }
    if (what & 4) {   /* (the filter swept over bars, each stab brighter or darker, the stabs' colour and the bed breathing) */
        lfos_off(p); lanes_off(p);
        b->lane_to = (uint8_t)DST_LP; b->lane_amt = (uint8_t)rr(z, 20, 40);
        lfo(p, 0, LS_SINE, rng_chance(z, 0.5f) ? 20 : 0, DST_LP, rr(z, 20, 40));
        lfo(p, 1, LS_SMOOTH, rr(z, 1, 2), 1 * NKINDS + K_SHAPE, rr(z, 20, 40));
        lfo(p, 2, LS_SMOOTH, rr(z, 10, 11), DST_LEVEL + 3, rr(z, 20, 40));
        lfo(p, 3, LS_SMOOTH, rr(z, 0, 1), 0 * NKINDS + K_SHAPE, rr(z, 15, 30));
        lfo(p, 4, LS_RANDOM, 5, DST_PAN + 1, rr(z, 15, 35));
        lfo(p, 5, LS_SINE, 21, DST_RESO, rr(z, 10, 25));
    }
    if (what & 8) {
        p->drive = (uint8_t)rr(z, 0, 25); p->drvtype = (uint8_t)(rng_chance(z, 0.5f) ? CH_JUNO1 : CH_JUNO2);
        if (rng_chance(z, 0.4f)) { p->lofitype = (uint8_t)rr(z, 67, 80); p->lofi = (uint8_t)rr(z, 10, 25); } else p->lofi = 0;   /* (driven, now and then) */
        p->cmptype = CM_GLUE; p->comp = (uint8_t)rr(z, 40, 60); p->panning = (uint8_t)rr(z, 30, 50);
    }
}

/* BLOOM since v3.3 (the owner's: it "hasn't got that warehouse techno driving polyrhythm hypnotic feeling"): a dark BASS rolling in sixteenths between
 * the kicks, a TICK of noise or metal with it, and a STAB on a length of its own turning against the four, its PARTNER in with it or
 * answering every other note; nothing held open (a quarter of rolls: a little air), everything short, a dotted echo, the filter moving over
 * eight bars and more */
static void warehouse(Patch *p, Rng *z, int what)
{
    SeqP *a = &p->q[0], *b = &p->q[1];
    roles(p, 0, 3, 1, 2);
    if (what & 1) {
        static const uint8_t BT[6] = { T_FM, T_REESE, T_ANALOG, T_SUB, T_CZ, T_808 }, BW[6] = { 4, 2, 3, 2, 2, 1 };
        src_set(p, 0, z, BT, BW, 6, 10, 42, 0, 22, 78, 84, -1, 0);
        if (p->s[0].type == T_FM) p->s[0].var = 0; else if (p->s[0].type == T_ANALOG) p->s[0].shape = (uint8_t)rr(z, 0, 20); else if (p->s[0].type == T_CZ) p->s[0].var = 0;
        static const uint8_t ST[8] = { T_FM, T_REESE, T_ANALOG, T_CZ, T_WAVE, T_BONGO, T_KEYS, T_SYNC }, SW[8] = { 5, 2, 2, 2, 2, 2, 1, 1 };
        src_set(p, 1, z, ST, SW, 8, 20, 60, 5, 35, 64, 73, 0, 0);
        if (p->s[1].type == T_FM) p->s[1].var = (uint8_t)(rng_chance(z, 0.4f) ? 3 : 5); else if (p->s[1].type == T_ANALOG) p->s[1].shape = (uint8_t)rr(z, 50, 70); else if (p->s[1].type == T_CZ) p->s[1].var = 1;
        static const uint8_t PT[6] = { T_FM, T_PING, T_METAL, T_MODAL, T_GLASS, T_BITS }, PW[6] = { 3, 2, 2, 2, 1, 2 };
        if (rng_chance(z, 0.35f)) { p->s[2] = p->s[1]; p->s[2].level = (uint8_t)(p->s[1].level - 6); }
        else { src_set(p, 2, z, PT, PW, 6, 25, 65, 5, 35, 54, 64, rng_chance(z, 0.6f) ? 1 : 0, 0); if (p->s[2].type == T_FM) p->s[2].var = 5; else if (p->s[2].type == T_MODAL) p->s[2].var = 2; }
        static const uint8_t TT[6] = { T_HISS, T_METAL, T_NOISE, T_DIGINOISE, T_GLASS, T_WIND }, TW[6] = { 4, 3, 3, 1, 1, 1 };
        src_set(p, 3, z, TT, TW, 6, 40, 80, 10, 45, 30, 42, rng_chance(z, 0.5f) ? 0 : 1, 0);
        if (rng_chance(z, 0.25f)) { p->s[3].sflags = SX_HOLD; p->s[3].level = (uint8_t)rr(z, 14, 22); p->s[3].glide = 40; }
        p->s[0].pan = 50; p->s[1].pan = (uint8_t)rr(z, 32, 48); p->s[2].pan = (uint8_t)rr(z, 52, 70); p->s[3].pan = (uint8_t)rr(z, 40, 60);
        new_voice(p, z, V_GATE, 8, 20, 48, 68, 20, 50, 30, 60, 6, 22, 1);   /* (GATE: a body to each note, cut short; ENV's were 6 dB quieter, all click) */
        if (rng_chance(z, 0.2f)) { p->vca = V_ENV; p->decay = (uint8_t)(p->decay + 16); }
        if (!(p->s[3].sflags & SX_HOLD) && rng_chance(z, 0.4f)) p->vmode = VM_PAIRS;
        p->attack = 0; p->fattack = 0; p->keytrk = (uint8_t)rr(z, 55, 80);
    }
    if (what & 2) {
        p->s[1].sflags |= SX_ROLL;
        a->gen = G_BASS; a->len = (uint8_t)(rng_chance(z, 0.4f) ? 16 : 32); a->rate = R_16; a->density = (uint8_t)rr(z, 80, 96);
        a->range = (uint8_t)(RANGE_OCT | 2); a->root = 0; a->voicing = VO_UNISON; a->accent = (uint8_t)rr(z, 10, 25); a->slide = (uint8_t)(rng_chance(z, 0.3f) ? rr(z, 5, 15) : 0);
        static const uint8_t SG[4] = { G_RIFF, G_EUCLID, G_PHASE, G_MARKOV }, SGW[4] = { 13, 3, 2, 2 };
        static const uint8_t SL[8] = { 3, 5, 7, 6, 9, 12, 10, 11 }, SLW[8] = { 5, 5, 4, 3, 2, 2, 1, 1 };   /* (against the bar's sixteen) */
        b->gen = SG[pick(z, SGW, 4)]; b->len = SL[pick(z, SLW, 8)]; b->rate = (uint8_t)(b->len < 8 && rng_chance(z, 0.22f) ? R_8 : R_16);
        b->density = (uint8_t)(b->gen == G_RIFF ? rr(z, 10, 60) : rr(z, 34, 55)); b->range = (uint8_t)(RANGE_OCT | (b->gen == G_RIFF ? 2 : 1)); b->root = 0;
        { const int x = rng_int(z, 100); b->voicing = x < 40 ? VO_CYCLE : x < 65 ? VO_HARMONY : VO_UNISON; b->interval = 4; }
        b->accent = (uint8_t)rr(z, 15, 35); b->slide = 0; p->swing = 0;
    }
    if (what & 4) {   /* (slow, and over long bars: the filter, the stab's colour; the accents turning on the bass's; each stab a little brighter or darker) */
        lfos_off(p); lanes_off(p);
        b->lane_to = (uint8_t)DST_LP; b->lane_amt = (uint8_t)rr(z, 15, 35);
        a->lane_to = (uint8_t)(0 * NKINDS + K_SHAPE); a->lane_amt = (uint8_t)rr(z, 20, 45);
        lfo(p, 0, rng_chance(z, 0.6f) ? LS_SINE : LS_TRI, rng_chance(z, 0.5f) ? 20 : 21, DST_LP, rr(z, 25, 45));
        lfo(p, 1, LS_SINE, rng_chance(z, 0.5f) ? 0 : 20, 1 * NKINDS + K_SHAPE, rr(z, 25, 50));
        lfo(p, 2, LS_SMOOTH, rr(z, 1, 2), DST_LEVEL + 3, rr(z, 15, 35));
        lfo(p, 3, LS_SINE, 21, DST_RESO, rr(z, 15, 35));
        lfo(p, 4, LS_SMOOTH, 2, DST_PAN + 2, rr(z, 25, 50));
        lfo(p, 5, LS_TRI, 20, DST_ENT + 1, rr(z, 15, 35));
    }
    if (what & 8) {
        p->drive = (uint8_t)rr(z, 0, 15); p->drvtype = (uint8_t)(rng_chance(z, 0.5f) ? CH_JUNO1 : CH_JUNO2);
        if (rng_chance(z, 0.55f)) { p->lofitype = (uint8_t)rr(z, 67, 82); p->lofi = (uint8_t)rr(z, 12, 30); } else p->lofi = 0;   /* (driven) */
        p->cmptype = CM_GLUE; p->comp = (uint8_t)rr(z, 45, 65); p->panning = (uint8_t)rr(z, 30, 50);
    }
}

/* TEMPLE: modern ambient drone (Tim Hecker, Oneohtrix Point Never). Two DRONES held open on a slow line of chord tones,
 * swelling and saturating; over them an ARP or glints (OPN's loops), and a TEXTURE of hiss or grains, all held */
static void new_temple(Patch *p, Rng *z, int what)
{
    SeqP *a = &p->q[0], *b = &p->q[1];
    roles(p, 0, 1, 2, 3);
    if (what & 1) {
        static const uint8_t DT[5] = { T_BOWED, T_WAVE, T_SCANNED, T_REESE, T_VOICE }, DW[5] = { 3, 2, 2, 1, 1 };
        src_set(p, 0, z, DT, DW, 5, 20, 70, 15, 55, 60, 72, rng_chance(z, 0.5f) ? -1 : 0, rr(z, 30, 60));
        static const uint8_t D2[7] = { T_GRAINS, T_VOICE, T_WAVE, T_BOWED, T_CHAOS, T_SPECTRAL, T_FREEZE }, D2W[7] = { 3, 2, 2, 1, 1, 2, 2 };
        src_set(p, 1, z, D2, D2W, 7, 20, 60, 20, 60, 48, 60, rng_chance(z, 0.6f) ? 0 : 1, rr(z, 30, 60));
        if (p->s[1].type == T_CHAOS) p->s[1].shape = (uint8_t)rr(z, 10, 35);
        static const uint8_t AT[7] = { T_WAVE, T_ANALOG, T_MODAL, T_FM, T_PING, T_BONGO, T_SPECTRAL }, AW[7] = { 2, 2, 2, 1, 1, 1, 1 };
        src_set(p, 2, z, AT, AW, 7, 20, 70, 0, 30, 50, 62, rng_chance(z, 0.7f) ? 1 : 0, 0);
        if (p->s[2].type == T_MODAL) p->s[2].var = 1; else if (p->s[2].type == T_FM) p->s[2].var = 2;
        static const uint8_t TT[8] = { T_WIND, T_BREATH, T_RUMBLE, T_GLASS, T_HISS, T_GRAINS, T_NOISE, T_CHAOS }, TW[8] = { 3, 2, 1, 3, 1, 2, 1, 1 };
        src_set(p, 3, z, TT, TW, 8, 5, 30, 40, 80, 30, 40, 1, 40);
        p->s[0].sflags = SX_HOLD; p->s[1].sflags = SX_HOLD; p->s[3].sflags = SX_HOLD; bed_dice(p, 3, z); ent_dice(p, z);
        for (int s = 0; s < NSRC; s++) p->s[s].pan = (uint8_t)rr(z, 25, 75);
        new_voice(p, z, V_ENV, 45, 75, 45, 70, 10, 30, 10, 30, 30, 60, 1);
        p->attack = (uint8_t)rr(z, 0, 10); p->fattack = (uint8_t)rr(z, 0, 20); p->keytrk = (uint8_t)rr(z, 40, 60);
    }
    if (what & 2) {
        static const uint8_t DG[3] = { G_FALL, G_DRUNK, G_MELODY }, DGW[3] = { 3, 2, 1 };
        a->gen = DG[pick(z, DGW, 3)]; a->rate = (uint8_t)(rng_chance(z, 0.5f) ? R_1B : R_2B); a->len = (uint8_t)rr(z, 4, 8);
        a->density = (uint8_t)rr(z, 60, 90); a->range = (uint8_t)(RANGE_OCT | 1); a->root = 0;
        a->voicing = VO_HARMONY; a->interval = (uint8_t)(rng_chance(z, 0.5f) ? 2 : 4);   /* (the two drones a third or a fifth apart) */
        a->accent = 0; a->slide = 0;
        int sparse = rng_chance(z, 0.3f);         /* (three rolls in ten no arp: glints, Hecker's) */
        static const uint8_t BG2[3] = { G_ARP, G_TURING, G_MUTANT }, BW2[3] = { 4, 2, 1 };
        static const uint8_t BL[4] = { 8, 12, 16, 16 };
        b->gen = BG2[pick(z, BW2, 3)]; b->len = BL[rng_int(z, 4)];
        b->rate = (uint8_t)(sparse ? R_8D : rng_chance(z, 0.5f) ? R_8 : R_16);
        b->density = (uint8_t)(sparse ? rr(z, 15, 25) : rr(z, 40, 75)); b->range = (uint8_t)(RANGE_OCT | 2); b->root = 0;
        b->voicing = VO_UNISON; b->accent = (uint8_t)rr(z, 0, 20); b->slide = 0;
        p->swing = 0;
    }
    if (what & 4) {   /* (the drones swelling and saturating over many seconds, the filter breathing, the arp drifting across) */
        lfos_off(p); lanes_off(p);
        lfo(p, 0, LS_SMOOTH, 10, DST_LEVEL + 0, rr(z, 35, 60));
        lfo(p, 1, LS_SMOOTH, 11, DST_ENT + 0, rr(z, 25, 50));
        lfo(p, 2, LS_SMOOTH, 10, DST_LEVEL + 1, rr(z, 40, 65));
        lfo(p, 3, LS_SINE, 20, DST_LP, rr(z, 15, 30));
        lfo(p, 4, LS_SMOOTH, 11, DST_ENT + 3, rr(z, 30, 50));
        lfo(p, 5, LS_SINE, 12, DST_PAN + 2, rr(z, 30, 50));
    }
    if (what & 8) {
        p->drvtype = CH_ENSEMBLE; p->drive = (uint8_t)rr(z, 25, 50);
        if (rng_chance(z, 0.6f)) { p->lofitype = (uint8_t)rr(z, 67, 85); p->lofi = (uint8_t)rr(z, 25, 50); }   /* (Hecker's saturation) */
        else { p->lofitype = (uint8_t)rr(z, 0, 10); p->lofi = (uint8_t)rr(z, 30, 55); }   /* (or worn tape) */
        if (rng_chance(z, 0.5f)) { p->cmptype = CM_SP404; p->comp = (uint8_t)rr(z, 40, 65); } else { p->cmptype = CM_GLUE; p->comp = (uint8_t)rr(z, 25, 45); }
        if (rng_chance(z, 0.25f)) { p->shift = (uint8_t)rr(z, 52, 58); p->shmix = (uint8_t)rr(z, 10, 25); } else p->shmix = 0;   /* (a shimmer) */
        p->panning = (uint8_t)rr(z, 40, 70); p->brk = 0;
    }
}

/* SWAMP: lo-fi hip hop and Burial. 7th CHORDS on an e-piano (or, a roll in three, Burial's ghostly pad drifting) with
 * a SUB on their roots; a VOICE singing a few notes (or a pluck), sliding; the crackle and rain of an old record held
 * under it; worn tape, swung */
static void new_swamp(Patch *p, Rng *z, int what)
{
    SeqP *a = &p->q[0], *b = &p->q[1];
    roles(p, 0, 1, 2, 3);
    int ghost = ((p->seed * 2654435761u) >> 28) % 3u == 0;   /* (Burial's: the pad and the ghost voice; the same for each part's roll) */
    if (what & 1) {
        if (ghost) { static const uint8_t GT[2] = { T_WAVE, T_BOWED }, GW[2] = { 1, 1 }; src_set(p, 0, z, GT, GW, 2, 15, 45, 0, 20, 58, 68, 0, 20); }
        else { static const uint8_t KT[2] = { T_KEYS, T_WAVE }, KW[2] = { 3, 1 }; src_set(p, 0, z, KT, KW, 2, 20, 50, 0, 15, 60, 70, 0, 0); }
        static const uint8_t ST[2] = { T_SUB, T_808 }, SW[2] = { 1, 1 };
        src_set(p, 1, z, ST, SW, 2, 50, 90, 0, 0, 62, 72, -1, 0);
        if (p->s[1].type == T_808) p->s[1].shape = (uint8_t)rr(z, 10, 45);   /* (an 808 under the chords: warm, a little driven) */
        static const uint8_t VT[6] = { T_VOICE, T_PING, T_KEYS, T_WAVE, T_BOWED, T_BONGO }, VW[6] = { 4, 2, 1, 1, 1, 1 };
        src_set(p, 2, z, VT, VW, 6, 20, 60, 0, 20, 56, 66, rng_chance(z, ghost ? 0.7f : 0.4f) ? 1 : 0, 0);
        if (p->s[2].type == T_VOICE) p->s[2].glide = (uint8_t)rr(z, 5, 15);
        static const uint8_t NT[4] = { T_CRACKLE, T_RAIN, T_HISS, T_NOISE }, NW[4] = { 4, 2, 3, 1 };
        src_set(p, 3, z, NT, NW, 4, 15, 55, 0, 30, 18, 28, 1, 0);   /* (the record's crackle, the rain, the tape's hiss) */
        if (p->s[3].type == T_NOISE) { p->s[3].shape = (uint8_t)rr(z, 0, 20); p->s[3].ent = (uint8_t)rr(z, 50, 80); }
        p->s[3].sflags = SX_HOLD; bed_dice(p, 3, z);
        p->s[0].pan = (uint8_t)rr(z, 40, 60); p->s[1].pan = 50; p->s[2].pan = (uint8_t)rr(z, 30, 70); p->s[3].pan = 50;
        new_voice(p, z, V_GATE, 40, 65, 64, 82, 5, 20, 5, 20, 30, 55, 0);
        p->attack = (uint8_t)rr(z, 2, 10); p->fattack = (uint8_t)rr(z, 5, 15); p->keytrk = (uint8_t)rr(z, 40, 60);
    }
    if (what & 2) {
        if (ghost) { a->gen = G_FALL; a->rate = R_2B; a->len = (uint8_t)rr(z, 4, 6); a->density = (uint8_t)rr(z, 70, 90); }
        else { a->gen = G_CHORDS; a->rate = R_1B; a->len = (uint8_t)(rng_chance(z, 0.5f) ? 4 : 8); a->density = (uint8_t)rr(z, 70, 95); }
        a->range = (uint8_t)(RANGE_OCT | 1); a->root = 0; a->voicing = VO_UNISON; a->accent = 0; a->slide = 0;
        static const uint8_t MG[3] = { G_MELODY, G_MARKOV, G_DRUNK }, MW[3] = { 3, 2, 1 };
        b->gen = MG[pick(z, MW, 3)]; b->len = (uint8_t)(rng_chance(z, 0.5f) ? 8 : 16);
        b->rate = (uint8_t)(ghost ? R_16 : R_8); b->density = (uint8_t)(ghost ? rr(z, 20, 35) : rr(z, 25, 45));
        b->range = (uint8_t)(RANGE_OCT | 1); b->root = (uint8_t)rr(z, 0, 4); b->voicing = VO_UNISON; b->accent = (uint8_t)rr(z, 5, 20); b->slide = (uint8_t)(ghost ? rr(z, 10, 30) : 0);
        p->swing = (uint8_t)rr(z, 55, 70);
    }
    if (what & 4) {   /* (the voice's vowel moving, the crackle swelling, the filter and the tape drifting) */
        lfos_off(p); lanes_off(p);
        lfo(p, 0, LS_SMOOTH, 12, DST_PAN + 2, rr(z, 25, 45));
        lfo(p, 1, LS_SMOOTH, 11, DST_LP, rr(z, 10, 20));
        lfo(p, 2, LS_SMOOTH, 10, DST_LEVEL + 3, rr(z, 20, 40));
        lfo(p, 3, LS_RANDOM, 5, 2 * NKINDS + K_SHAPE, rr(z, 15, 30));
        lfo(p, 4, LS_SMOOTH, 11, DST_ENT + 3, rr(z, 20, 40));
        lfo(p, 5, LS_SINE, 13, DST_PAN + 0, rr(z, 10, 20));
    }
    if (what & 8) {
        p->drvtype = (uint8_t)(rng_chance(z, 0.5f) ? CH_VHS : CH_WARBLE); p->drive = (uint8_t)rr(z, 25, 50);   /* (the tape's wow) */
        p->lofitype = (uint8_t)rr(z, 0, 15); p->lofi = (uint8_t)rr(z, 25, 45);
        if (rng_chance(z, 0.6f)) { p->cmptype = CM_SP404; p->comp = (uint8_t)rr(z, 40, 65); } else { p->cmptype = CM_GLUE; p->comp = (uint8_t)rr(z, 30, 50); }
        p->panning = (uint8_t)rr(z, 30, 50); p->shmix = 0; p->brk = 0;
    }
}

/* (v2.7) a clean balance for a patch with nothing sent: each oscillator's share of the REVERB (echo 0) or the ECHO (1), 0..100. The
 * bass and the lowest left out (a touch in TEMPLE's reverb, whose drones live in it), the beds and noises held back and never
 * echoed, a hidden one nothing; the rest, the leads and chords, all the way */
void space_balance(const Patch *p, int echo, uint8_t *out)
{
    const int te = p->pers == PERS_TEMPLE; int best = -1, any = 0;
    for (int s = 0; s < NSRC; s++) {
        const SrcP *q = &p->s[s]; int bass = q->type == T_SUB || q->type == T_808 || q->type == T_RUMBLE || q->octave < 0, v = 100;
        for (int i = 0; i < NSEQ; i++) if (p->q[i].gen == G_BASS && (p->q[i].to[0] == s || p->q[i].to[1] == s)) bass = 1;
        const int noise = q->type == T_NOISE || (q->type >= T_CRACKLE && q->type <= T_BREATH && q->type != T_GLASS && q->type != T_METAL), bed = noise || (q->sflags & SX_HOLD);
        if (bass) v = te && !echo ? 50 : 0;
        else if (bed) v = echo ? 0 : 50;
        if (!q->level) v = 0;
        out[s] = (uint8_t)v; any |= v;
        if (q->level && (best < 0 || q->octave > p->s[best].octave)) best = s;
    }
    if (!any) out[best < 0 ? 0 : best] = 100;    /* (nothing but bass and beds: the highest) */
}

/* SPACE dealt (v2.2, the owner's): each personality its own kinds of room and echo, each of its four roles its own sends,
 * the bass always dry; velocity throwing the hard notes into the echo, or sinking the soft ones into the reverb. One roll
 * in ten dry. what: 1 the sends, 8 the sends and the settings, 4 the wiring */
typedef struct { uint8_t rl, rh, el, eh; } SendR;
static void space_deal(Patch *p, uint32_t seed, int what)
{
    static const SendR SR_[NUM_PERS][NSRC] = {
        { { 6, 20, 8, 30 }, { 20, 50, 25, 65 }, { 0, 0, 0, 0 }, { 20, 45, 0, 15 } },      /* FIZZ: lead, detail, bass, bed */
        { { 0, 0, 0, 0 }, { 14, 38, 25, 60 }, { 18, 45, 20, 55 }, { 15, 40, 0, 0 } },      /* BLOOM: bass, stab, partner, bed */
        { { 30, 60, 0, 12 }, { 40, 75, 0, 20 }, { 40, 70, 30, 65 }, { 25, 60, 0, 25 } },   /* TEMPLE: drones, arp, texture */
        { { 15, 40, 0, 22 }, { 0, 0, 0, 0 }, { 32, 65, 20, 55 }, { 0, 12, 0, 0 } } };      /* SWAMP: chords, sub, voice, crackle */
    static const uint8_t RT[NUM_PERS][NUM_REVERBS] = { { 3, 3, 1, 2, 4 }, { 4, 2, 2, 1, 1 }, { 0, 0, 6, 2, 4 }, { 3, 5, 2, 2, 1 } };
    static const uint8_t ET[NUM_PERS][NUM_ECHOS] = { { 3, 5, 2 }, { 2, 3, 4 }, { 1, 4, 4 }, { 1, 1, 6 } };
    static const uint8_t DEC[NUM_PERS][2] = { { 2, 8 }, { 4, 9 }, { 8, 14 }, { 4, 10 } }, TON[NUM_PERS][2] = { { 8, 14 }, { 6, 11 }, { 5, 11 }, { 4, 9 } }, REP[NUM_PERS][2] = { { 3, 9 }, { 6, 11 }, { 7, 12 }, { 5, 10 } };
    static const uint8_t TM[NUM_PERS][NUM_ETIMES] = {
        { 1, 2, 2, 2, 3, 2, 3, 4, 1, 1, 3, 0, 3, 0, 0, 0 }, { 0, 0, 0, 0, 0, 0, 1, 3, 2, 2, 6, 2, 4, 0, 1, 0 },   /* (BLOOM's since v3.3: below) */
        { 0, 0, 0, 0, 0, 0, 0, 1, 2, 2, 5, 2, 3, 2, 3, 2 }, { 0, 0, 1, 0, 0, 0, 1, 1, 2, 4, 5, 4, 0, 0, 1, 0 } };
    const int pe = p->pers % NUM_PERS;
    Rng z; rng_seed(&z, seed ^ 0x59ACEu);
    int dry = rng_chance(&z, 0.1f) && pe != PERS_TEMPLE;
    if (what & 9) for (int s = 0; s < NSRC; s++) {
        const SendR *r = &SR_[pe][s];
        p->s[s].rsend = (uint8_t)(dry ? 0 : rr(&z, r->rl, r->rh)); p->s[s].esend = (uint8_t)(dry || !rng_chance(&z, 0.8f) ? 0 : rr(&z, r->el, r->eh));
        if (r->rh == 0) p->s[s].rsend = 0;
        if (r->eh == 0) p->s[s].esend = 0;
    }
    if (what & 8) {
        spc_set(p, SPC_RTYPE, pick(&z, RT[pe], NUM_REVERBS)); spc_set(p, SPC_ETYPE, pick(&z, ET[pe], NUM_ECHOS)); spc_set(p, SPC_ETIME, pick(&z, TM[pe], NUM_ETIMES)); if (pe == PERS_BLOOM && patch_stac && spc_get(p, SPC_ETIME) != 14) spc_set(p, SPC_ETIME, rng_u32(&z) & 3u ? 10 : 8);   /* (dotted) */
        spc_set(p, SPC_RDEC, rr(&z, DEC[pe][0], DEC[pe][1])); spc_set(p, SPC_RTONE, rr(&z, TON[pe][0], TON[pe][1])); spc_set(p, SPC_EREP, rr(&z, REP[pe][0], REP[pe][1]));
        spc_set(p, SPC_EVEL, rng_chance(&z, 0.75f) ? rr(&z, 3, 7) : 0); spc_set(p, SPC_RVEL, rng_chance(&z, 0.5f) ? -rr(&z, 2, 6) : rr(&z, 0, 4));
    }
    if ((what & 4) && !dry) {                    /* (the wiring into it: one LFO, and now and then a velocity) */
        static const uint8_t MS[NUM_PERS] = { 1, 1, 2, 2 };   /* (each one's most played with) */
        int i = 5, x = rng_int(&z, 100), s = MS[pe];
        if (x < 22) lfo(p, i, LS_SMOOTH, rr(&z, 10, 11), DST_RVS + s, rr(&z, 35, 70));
        else if (x < 44) lfo(p, i, rng_chance(&z, 0.5f) ? LS_RANDOM : LS_SMOOTH, rr(&z, 1, 3), DST_ECS + s, rr(&z, 40, 80));
        else if (x < 56) lfo(p, i, LS_SMOOTH, 10, DST_RDEC, rr(&z, 30, 60));
        else if (x < 68) lfo(p, i, LS_SMOOTH, rr(&z, 10, 11), DST_EREP, rr(&z, 25, 50));
        else if (x < 78 && (pe == PERS_FIZZ || pe == PERS_TEMPLE)) lfo(p, i, LS_RANDOM, rr(&z, 0, 2), DST_ETIME, rr(&z, 30, 60));
    }
    if ((what & 1) && !dry && rng_chance(&z, 0.6f)) {   /* (a sequencer's velocity patched to one of its own two's sends: the
                                                  * hard notes thrown out into the space, the soft ones left dry) */
        int s = -1, n = 0;
        for (int k = 0; k < NSRC; k++) if (SR_[pe][k].eh && (p->q[0].to[0] == k || p->q[0].to[1] == k || p->q[1].to[0] == k || p->q[1].to[1] == k) && rng_int(&z, ++n) == 0) s = k;
        for (int i = 0; s >= 0 && i < NCAB; i++) if (!pcab(p, i)->on) {
            Cable *c = pcab(p, i); c->on = 1; c->from = (uint8_t)(SRC_VEL1 + (p->q[0].to[0] == s || p->q[0].to[1] == s ? 0 : 1));
            c->to = (uint8_t)((rng_chance(&z, 0.7f) ? DST_ECS : DST_RVS) + s); c->amt = (uint8_t)rr(&z, 35, 75);
            break;
        }
    }
}

/* the parts dealt (what: 1 the instrument, 2 the sequencers, 4 the LFOs, 8 the effects) on a seed of their own */
static void new_part(Patch *p, uint32_t seed, int what)
{
    if (!is_new(p)) return;
    for (int k = 0; k < 4; k++) {
        if (!(what >> k & 1)) continue;
        Rng z; rng_seed(&z, seed ^ 0xF1220u ^ ((uint32_t)k * 0x9E3779B1u));
        switch (p->pers) {
        case PERS_FIZZ: new_fizz(p, &z, 1 << k); break;
        case PERS_BLOOM: new_bloom(p, &z, 1 << k); break;
        case PERS_TEMPLE: new_temple(p, &z, 1 << k); break;
        default: new_swamp(p, &z, 1 << k); break;
        }
    }
    if (what & 1) clean_cables(p);
    space_deal(p, seed, what);
}

static void cab(Patch *p, int i, int from, int to, int amt);
/* ------------------------------------------------------------------ DIMENSIONS and ENTITY (v2.9, the owner's: "raw modular bleep
 * and bloop jam", "with full fm and pm and oscillators interacting"): no sequencers, the web (web.h): a bleep, a second voice,
 * a bloop under them and a hidden modulator, all bending each other. The kind first, the instrument to suit it. what: 1 the
 * instrument and its cables, 2 the web, 4 the LFOs, 8 the effects */
int patch_web_force = -1;
const char *const WEB_NAME[NUM_WEBS] = { "DIVIDERS", "CROSSTALK", "KRELL", "BURSTS", "CHANCE", "LOOP", "SHORT CIRCUIT", "MELTDOWN", "RIPPED CABLES", "RIOT" };
/* (v3.4) the black keys as destinations, kept so an older version can read the patch (one it doesn't know it would throw everything away at):
 * the nearest place it does know, and a bit in the oscillators' spare flags saying which it was. Every LFO's, lane's and cable's TO in turn */
#define NCONN (NLFO + NSEQ + NCAB)
static const uint8_t KEY_AS[NKEYD] = { DST_HP, DST_RVS, DST_ECS, DST_RTONE, DST_ETIME, DST_RVS + 1, DST_ECS + 1, DST_RDEC, DST_EREP, DST_RVS + 2, DST_LP };
static const struct { uint8_t s, b; } KEY_BIT[NCONN] = { { 0, 2 }, { 0, 3 }, { 0, 4 }, { 0, 5 }, { 0, 6 }, { 0, 7 }, { 1, 1 }, { 1, 4 }, { 1, 5 }, { 1, 6 },
    { 1, 7 }, { 2, 1 }, { 2, 2 }, { 2, 3 }, { 3, 1 }, { 3, 2 }, { 3, 3 }, { 3, 4 } };
static uint8_t *conn_to(Patch *p, int i) { return i < NLFO ? &p->l[i].to : i < NLFO + NSEQ ? &p->q[i - NLFO].lane_to : &pcab(p, i - NLFO - NSEQ)->to; }
void pers_pack(Patch *p)
{
    if (p->arr == ARR_RANDOM) { p->arr = 2; p->s[3].sflags |= SX_ARR; } else p->s[3].sflags &= (uint8_t)~SX_ARR;
    if (p->cr == CR_RANDOM) { p->cr = 2; p->s[3].sflags |= SX_CR; } else p->s[3].sflags &= (uint8_t)~SX_CR;
    if (PERS_WEB(p)) { p->pers = p->pers == PERS_DIM ? PERS_BLOOM : PERS_FIZZ; p->ext[0] |= EXT_PERS; } else p->ext[0] &= (uint8_t)~EXT_PERS;
    for (int i = 0; i < NCONN; i++) {
        uint8_t *to = conn_to(p, i), *f = &p->s[KEY_BIT[i].s].sflags; const uint8_t b = (uint8_t)(1u << KEY_BIT[i].b);
        if (*to >= DST_KEY && *to < NCDST) { *to = KEY_AS[*to - DST_KEY]; *f |= b; } else *f &= (uint8_t)~b;
    }
}
void pers_unpack(Patch *p)
{
    if ((p->s[3].sflags & SX_ARR) && p->arr == 2) p->arr = ARR_RANDOM;
    if ((p->s[3].sflags & SX_CR) && p->cr == 2) p->cr = CR_RANDOM;
    p->s[3].sflags &= (uint8_t)~(SX_ARR | SX_CR);
    if ((p->ext[0] & EXT_PERS) && p->pers <= PERS_BLOOM) p->pers = p->pers == PERS_BLOOM ? PERS_DIM : PERS_ENTITY;
    p->ext[0] &= (uint8_t)~EXT_PERS;
    for (int i = 0; i < NCONN; i++) {
        uint8_t *to = conn_to(p, i), *f = &p->s[KEY_BIT[i].s].sflags; const uint8_t b = (uint8_t)(1u << KEY_BIT[i].b);
        if (*f & b) for (int k = 0; k < NKEYD; k++) if (KEY_AS[k] == *to) { *to = (uint8_t)(DST_KEY + k); break; }
        *f &= (uint8_t)~b;
    }
}

static void web_osc(Patch *p, Rng *z, int s, const uint8_t *t, int n, int sl, int sh, int oct, int lv)
{
    set_src(&p->s[s], t[rng_int(z, n)], rr(z, sl, sh), 0, lv, oct, 0); p->s[s].ratio = 0; p->s[s].sflags = 0; p->s[s].var = (uint8_t)rng_int(z, 8);
    if (p->s[s].type == T_BITS) p->s[s].var |= 1;
}
static void web_cab(Patch *p, int *n, int from, int to, int kind, int amt) { if (*n < NCAB) { cab(p, *n, from, kind >= 100 ? kind - 100 + to : to * NKINDS + kind, amt); ++*n; } }
#define CUT_LP (100 + DST_LP)
static void web_deal(Patch *p, uint32_t seed, int what)
{
    Rng z; const int en = p->pers == PERS_ENTITY;
    if (what & 2) {                              /* the web: its kind, its clock, how much of it comes */
        rng_seed(&z, seed * 2246822519u ^ 0x3EB2u); rng_u32(&z); rng_u32(&z); SeqP *a = &p->q[0], *b = &p->q[1];
        static const uint8_t RD[NUM_WEBS] = { R_16, R_16, R_16, R_16, R_16, R_16, R_16, R_16, R_16, R_16 };
        const int was = (p->ext[0] & EXT_WEB) ? a->gen % NUM_WEBS : -1; int k = en ? WEB_SHORT + rng_int(&z, 4) : rng_int(&z, 6);
        if (!(what & 1) && was >= 0 && (was >= WEB_SHORT) == en && (en || rng_chance(&z, 0.4f))) k = was;   /* (REC held: ENTITY's kinds keep to their
                                                  * instrument) */
        if (patch_web_force >= 0) k = patch_web_force % NUM_WEBS;
        memset(a, 0, sizeof *a); memset(b, 0, sizeof *b);
        a->gen = (uint8_t)k; a->len = b->len = 16; a->rate = b->rate = RD[k];
        if (k == WEB_DIV && rng_chance(&z, 0.25f)) a->rate = R_8;
        if (k == WEB_CHANCE && rng_chance(&z, 0.3f)) a->rate = (uint8_t)(rng_chance(&z, 0.5f) ? R_8 : R_8T);
        if (k == WEB_KRELL && rng_chance(&z, 0.4f)) a->rate = R_8;
        a->density = (uint8_t)rr(&z, 42, 62); b->density = 50; a->range = (uint8_t)(RANGE_OCT | (rng_chance(&z, 0.6f) ? 2 : rng_chance(&z, 0.6f) ? 1 : 4)); b->range = RANGE_OCT | 2;
        a->accent = (uint8_t)rr(&z, 40, 70); a->slide = (uint8_t)rr(&z, 40, 75); b->accent = (uint8_t)rr(&z, 35, 90); b->slide = (uint8_t)rr(&z, 12, 55);
        a->to[0] = 0; a->to[1] = 1; b->to[0] = 2; b->to[1] = 3; a->voicing = b->voicing = VO_UNISON;
        p->pseed = seed * 2654435761u ^ 0x5EB0u; p->ext[0] |= EXT_WEB; for (int i = 1; i < 9; i++) p->ext[i] = 0;
        static const uint8_t SC[6][4] = { { 10, 5, 1, 6 }, { 9, 5, 10, 8 }, { 6, 4, 10, 1 }, { 5, 10, 9, 11 }, { 1, 5, 11, 10 }, { 5, 9, 11, 2 } };   /* (each kind its scales) */
        if (k < WEB_SHORT) p->scale = SC[k][rng_int(&z, 4)]; else p->scale = (uint8_t)(rng_chance(&z, 0.5f) ? 5 : 9);
        p->swing = 0; p->prog = 0; p->prog_bars = 1; p->arr = 0; p->cr = 0;
        p->dyn = (uint8_t)(en ? rr(&z, 50, 75) : rr(&z, 40, 65));
    }
    const int k = (p->ext[0] & EXT_WEB) ? p->q[0].gen % NUM_WEBS : en ? WEB_MELT : WEB_DIV, raw = k >= WEB_SHORT, hold = k == WEB_SHORT || k == WEB_RIPPED;
    if (what & 1) {                              /* the instrument, and who bends whom */
        rng_seed(&z, seed ^ 0x3EB1u); int n = 0;
        for (int i = 0; i < NCAB; i++) { Cable *c = pcab(p, i); c->on = 0; c->amt = 0; c->from = 0; c->to = 0; }
        static const uint8_t BL[8] = { T_SINE, T_SINE, T_PING, T_FM, T_CZ, T_TERRAIN, T_BONGO, T_SINE }, B2[8] = { T_BONGO, T_SINE, T_FOLD, T_PING, T_MODAL, T_FM, T_SINE, T_WAVE },
            LO[6] = { T_SINE, T_FOLD, T_CZ, T_BONGO, T_SINE, T_808 }, MD[5] = { T_SINE, T_SINE, T_SINE, T_FM, T_CHAOS };
        static const uint8_t RA[7] = { T_SINE, T_SINE, T_SYNC, T_FM, T_LOGIC, T_FOLD, T_CZ }, RB[8] = { T_BITS, T_FOLD, T_SINE, T_FM, T_LOGIC, T_METAL, T_REESE, T_CHAOS }, RC[5] = { T_SINE, T_FOLD, T_REESE, T_FM, T_CZ },
            RM[6] = { T_SINE, T_CHAOS, T_LOGIC, T_METAL, T_DIGINOISE, T_FM };
        if (!raw) {
            web_osc(p, &z, 0, BL, 8, 6, 45, 0, rr(&z, 70, 76)); web_osc(p, &z, 1, B2, 8, 12, 50, k == WEB_KRELL ? 1 : rng_chance(&z, 0.25f) ? 1 : 0, rr(&z, 62, 70));
            web_osc(p, &z, 2, LO, 6, 14, 40, -2, rr(&z, 74, 79)); web_osc(p, &z, 3, MD, 5, 0, 20, rng_chance(&z, 0.2f) ? 1 : 0, 0);
            static const uint8_t RT_[6] = { 0, 0, 1, 1, 2, 5 }; p->s[3].ratio = RT_[rng_int(&z, 6)];
            if (p->s[1].type == T_BONGO) p->s[1].level = (uint8_t)(p->s[1].level + 2);
            if (p->s[0].type == T_PING) p->s[0].shape = (uint8_t)rr(&z, 40, 65);
            if (p->s[1].type == T_PING) { p->s[1].shape = (uint8_t)rr(&z, 45, 68); if (p->s[0].type == T_PING) p->s[1].type = rng_chance(&z, 0.5f) ? T_FM : T_BONGO; }   /* (never two: little for
                                                  * the FM to bite on) */
            /* the modulator into both, the two into each other, the bloop and the filter too: always a loop somewhere */
            web_cab(p, &n, 3, 0, rng_chance(&z, 0.75f) ? K_PM : K_FM, 100); web_cab(p, &n, 3, 1, rng_chance(&z, 0.75f) ? K_PM : K_FM, rr(&z, 80, 100));
            web_cab(p, &n, 0, 1, rng_chance(&z, 0.6f) ? K_PM : K_FM, rr(&z, 70, 100)); web_cab(p, &n, 1, rng_chance(&z, 0.5f) ? 0 : 3, rng_chance(&z, 0.5f) ? K_PM : K_FM, rr(&z, 60, 100));
            web_cab(p, &n, 0, rng_chance(&z, 0.5f) ? 3 : 2, K_PM, rr(&z, 60, 90)); web_cab(p, &n, rng_int(&z, 2), 2, rng_chance(&z, 0.5f) ? K_PM : K_FM, rr(&z, 60, 90));
            web_cab(p, &n, 2, rng_chance(&z, 0.5f) ? 0 : 3, K_FM, rr(&z, 40, 70));
            if (rng_chance(&z, 0.45f)) web_cab(p, &n, rng_chance(&z, 0.6f) ? 3 : 2, 1, K_RING, 90);
            if (rng_chance(&z, 0.25f)) web_cab(p, &n, 3, 1, K_SYNC, 100);
            if (rng_chance(&z, 0.4f)) web_cab(p, &n, rng_int(&z, 2), 0, CUT_LP, rr(&z, 35, 65));
        } else {
            web_osc(p, &z, 0, RA, 7, 35, 65, 0, rr(&z, 66, 76)); web_osc(p, &z, 1, RB, 8, 45, 70, 0, rr(&z, 60, 70)); web_osc(p, &z, 2, RC, 5, 45, 72, k == WEB_SHORT || k == WEB_RIPPED ? -1 : -2, rr(&z, 73, 82));
            web_osc(p, &z, 3, RM, 6, 30, 60, 0, k == WEB_RIOT ? 0 : rr(&z, 48, 56));
            if (k == WEB_RIOT) p->s[3].type = T_SINE;
            static const uint8_t CP[12][3] = { { 0, 1, K_FM }, { 1, 0, K_FM }, { 1, 2, K_PM }, { 2, 0, K_PM }, { 3, 0, K_FM }, { 0, 3, K_FM }, { 2, 3, K_PM }, { 3, 1, K_RING }, { 1, 2, K_FM }, { 2, 1, K_SYNC }, { 3, 2, K_FM }, { 2, 0, K_SHAPE } };
            int used = 0;                         /* (eight of these, the first loops always) */
            web_cab(p, &n, 0, 1, K_FM, 100); web_cab(p, &n, 1, 0, K_FM, 100); web_cab(p, &n, 3, 0, K_FM, 100); used = 1 | 2 | 16;
            for (int t = 0; t < 40 && n < 9; t++) { const int i = rng_int(&z, 12); if (used >> i & 1) continue; used |= 1 << i; web_cab(p, &n, CP[i][0], CP[i][1], CP[i][2], 100); }
            web_cab(p, &n, rng_chance(&z, 0.5f) ? 3 : 1, 0, CUT_LP, 100);
        }
        p->algo = 0; p->vmode = VM_EACH; p->vca = V_ENV; p->hp = 0; p->attack = (uint8_t)(k == WEB_KRELL ? rr(&z, 6, 20) : 0); p->fattack = 0;
        if (!raw) { p->decay = (uint8_t)(k == WEB_KRELL ? rr(&z, 70, 80) : rr(&z, 48, 62)); p->fdecay = (uint8_t)(p->decay - rr(&z, 4, 10)); p->lp = (uint8_t)rr(&z, 48, 58); p->reso = (uint8_t)rr(&z, 20, 46); p->squelch = (uint8_t)rr(&z, 50, 66); p->keytrk = 60; }
        else { p->decay = (uint8_t)rr(&z, 48, 56); p->fdecay = (uint8_t)rr(&z, 38, 46); p->lp = (uint8_t)(hold ? rr(&z, 72, 80) : rr(&z, 56, 64)); p->reso = (uint8_t)rr(&z, 56, 68); p->squelch = (uint8_t)(hold ? 0 : rr(&z, 44, 58)); p->keytrk = 30; }
        for (int s = 0; s < NSRC; s++) p->s[s].pan = (uint8_t)(s == 0 ? rr(&z, 28, 44) : s == 1 ? rr(&z, 56, 72) : 50);
        if (rng_chance(&z, 0.5f)) { const int t = p->s[0].pan; p->s[0].pan = p->s[1].pan; p->s[1].pan = (uint8_t)t; }
    }
    if (what & 4) {                              /* the LFOs: yours beside the web's own: two slow ones, the rest free */
        rng_seed(&z, seed ^ 0x3EB3u); lfos_off(p); lanes_off(p);
        lfo(p, 0, LS_SMOOTH, rr(&z, 10, 11), DST_LP, rr(&z, 12, 30)); lfo(p, 1, LS_SMOOTH, 10, rng_chance(&z, 0.5f) ? DST_RVS + rng_int(&z, 2) : DST_ECS + rng_int(&z, 2), rr(&z, 25, 55));
        if (raw) lfo(p, 2, LS_RANDOM, rr(&z, 4, 6), DST_ENT + rng_int(&z, 2), rr(&z, 20, 50));
    }
    if (what & 8) {                              /* the effects and the space */
        rng_seed(&z, seed ^ 0x3EB4u);
        p->drive = (uint8_t)(!raw && rng_chance(&z, 0.3f) ? rr(&z, 8, 18) : 0); p->drvtype = CH_ENSEMBLE; p->shift = 50; p->shmix = 0; p->panning = 50; p->width = (uint8_t)rr(&z, 58, 72);
        p->lofi = (uint8_t)(raw ? rr(&z, 10, 26) : 0); p->lofitype = (uint8_t)(raw ? rr(&z, 46, 76) : 0); p->comp = (uint8_t)(raw ? rr(&z, 38, 52) : rr(&z, 18, 30)); p->cmptype = (uint8_t)(raw ? CM_FOLD : CM_GLUE);
        static const uint8_t RVT[NUM_WEBS][2] = { { RV_SPRING, RV_ROOM }, { RV_ROOM, RV_GRAINS }, { RV_AMBIENT, RV_AMBIENT }, { RV_SPRING, RV_ROOM }, { RV_ROOM, RV_AMBIENT }, { RV_ROOM, RV_SPRING }, { RV_SPRING, RV_ROOM }, { RV_ROOM, RV_REVERSE }, { RV_GRAINS, RV_ROOM }, { RV_ROOM, RV_SPRING } };
        static const uint8_t ECT[NUM_WEBS][2] = { { EC_PING, EC_TAPE }, { EC_TAPE, EC_PING }, { EC_TAPE, EC_PING }, { EC_TAPE, EC_PING }, { EC_PING, EC_TAPE }, { EC_PING, EC_TAPE }, { EC_TAPE, EC_CLEAN }, { EC_CLEAN, EC_PING }, { EC_PING, EC_CLEAN }, { EC_PING, EC_TAPE } };
        spc_set(p, SPC_RTYPE, RVT[k][rng_int(&z, 2)]); spc_set(p, SPC_ETYPE, ECT[k][rng_int(&z, 2)]);
        spc_set(p, SPC_RDEC, k == WEB_KRELL ? rr(&z, 8, 12) : raw ? rr(&z, 3, 6) : rr(&z, 4, 9)); spc_set(p, SPC_RTONE, rr(&z, 6, 10));
        static const uint8_t ETD[6] = { 9, 10, 9, 5, 7, 4 }, ETR[6] = { 0, 1, 4, 0, 2, 5 };
        spc_set(p, SPC_ETIME, raw ? ETR[rng_int(&z, 6)] : ETD[rng_int(&z, 6)]); spc_set(p, SPC_EREP, raw ? rr(&z, 8, 11) : rr(&z, 5, 8)); spc_set(p, SPC_EVEL, rr(&z, 0, 4)); spc_set(p, SPC_RVEL, 0);
        for (int s = 0; s < NSRC; s++) { p->s[s].rsend = (uint8_t)(s == 2 ? (raw ? 0 : rr(&z, 0, 8)) : raw ? rr(&z, 3, 8) : k == WEB_KRELL ? rr(&z, 34, 48) : rr(&z, 14, 28)); p->s[s].esend = (uint8_t)(s == 2 ? 0 : raw ? rr(&z, 4, 9) : rr(&z, 14, 34)); }
    }
}
/* (its key: round the circle of fifths, as the others', the scale the kind's) */
static void web_key(Patch *p, uint32_t seed)
{
    Rng z; rng_seed(&z, seed ^ 0x3EB5u); const int x = rng_int(&z, 100);
    p->key = (uint8_t)((p->key + (x < 35 ? 7 : x < 65 ? 5 : x < 80 ? 3 : x < 90 ? 10 : 0)) % 12);
}

/* 4X4 (v3.2, the owner's: FIZZ and DIMENSIONS "too all over the place sound swung and the rhythms are just bonkers"; "all the personalities should
 * be able to work against a simple 4x4 kick drum"): the engine's rules (SX_KICK), and here what would pull against the beat set straight:
 * triplet and 3/32 steps, triplet echoes, the swing (SWAMP's kept light, hip hop's). The knobs show it, and can be turned back by hand */
static void kick_echo(Patch *p)
{
    static const uint8_t ST[NUM_ETIMES] = { 0, 1, 2, 5, 5, 5, 8, 8, 8, 10, 10, 11, 11, 14, 14, 15 };   /* (1/32, 1/16T -> 1/16; 1/8T, 3/32 -> 1/8; 1/4T -> 3/16 ...) */
    const int e = spc_get(p, SPC_ETIME); if (ST[e] != e) spc_set(p, SPC_ETIME, ST[e]);
    for (int i = 0; i < NLFO; i++) if (p->l[i].to == DST_ETIME && p->l[i].shape == LS_RANDOM) p->l[i].depth = 0;   /* (the echo's time thrown about) */
}
void patch_kick(Patch *p, int on)
{
    p->s[1].sflags = (uint8_t)((p->s[1].sflags & ~SX_KICK) | (on ? SX_KICK : 0u));
    if (!on) return;
    for (int q = 0; q < NSEQ; q++) { uint8_t *r = &p->q[q].rate; *r = (uint8_t)(*r == R_4T ? R_4 : *r == R_8T ? R_8 : *r == R_8D || *r == R_16T ? R_16 : *r); }
    const int most = p->pers == PERS_SWAMP ? 25 : 0; if (p->swing > most) p->swing = (uint8_t)(p->swing > 50 && most ? most - 10 + (p->swing - 50) / 5 : most);
    kick_echo(p);
}

static void roll_all(Patch *p, uint32_t seed, int all);
static void keys_deal(Patch *p, uint32_t seed);
void patch_roll(Patch *p, uint32_t seed, int all) { roll_all(p, seed, all); if (patch_keys) keys_deal(p, seed); if (patch_4x4) patch_kick(p, 1); }
static void roll_all(Patch *p, uint32_t seed, int all)
{
    if (PERS_WEB(p)) {                           /* (v2.9: DIMENSIONS, ENTITY: the web) */
        p->seed = seed; patch_temper = 0; if (all) web_key(p, seed);
        web_deal(p, seed, 15); p->ext[0] |= EXT_CLIPS; return;
    }
    p->ext[0] &= (uint8_t)~EXT_WEB;
    Rng r; rng_seed(&r, seed);
    p->seed = seed; p->algo = 0;
    if (all) deal_key(p, &r);
    deal_instrument(p, &r);
    deal_patterns(p, &r);
    deal_fx(p, &r);
    /* (LOW CUT never dealt: the owner's, one setting for every patch, kept through REC and loads; 90 Hz to start) */
    if (p->pers == PERS_SWAMP) { int dy = rng_chance(&r, 0.5f), bass = rng_chance(&r, 0.3f); dy = swamp_lofi_dice(seed, dy); swamp_seqs(p, &r, dy, bass); swamp_instrument(p, &r, dy, bass); }
    if (p->pers == PERS_BLOOM) { int st = rng_chance(&r, 0.6f); bloom_seqs(p, &r, st); bloom_instrument(p, &r, st); }
    if (p->pers == PERS_FIZZ) { fizz_seqs(p, &r); fizz_instrument(p, &r); }
    {   int wmax = p->pers == PERS_FIZZ && is_new(p) ? 45 : 20;   /* (v2.1: the new FIZZ wider, as its references) */
        if ((p->pers == PERS_FIZZ || p->pers == PERS_BLOOM) && p->width > wmax) p->width = (uint8_t)wmax; }   /* (WIDTH, otherwise yours through a
                                                  * roll: FIZZ and BLOOM never wider than 20, near mono, the owner's) */
    {   /* DYNAMICS (its own dice: nothing else dealt moves) */
        static const uint8_t DY[NUM_PERS][2] = { { 50, 75 }, { 40, 60 }, { 20, 40 }, { 40, 65 } };
        Rng d; rng_seed(&d, seed ^ 0xD1Au);
        p->dyn = (uint8_t)rr(&d, DY[p->pers % NUM_PERS][0], DY[p->pers % NUM_PERS][1]);
        p->brk = (uint8_t)(p->pers == PERS_SWAMP ? rr(&d, 45, 75) : 0);   /* (BREAKS: SWAMP's, broken) */
    }
    {   int lofi = p->pers == PERS_SWAMP && swamp_dyads(p) == 2;
        SrcP sv[NSRC]; SeqP qv[NSEQ]; for (int s = 0; s < NSRC; s++) sv[s] = p->s[s]; for (int q = 0; q < NSEQ; q++) qv[q] = p->q[q];
        Rng t; rng_seed(&t, seed ^ 0x7E3Fu); temper(p, &t, 1);   /* (the temperament: its own dice) */
        if (lofi) {                              /* (LO-FI CHORDS: the sounds and their voicings kept as dealt; fresh) */
            for (int s = 0; s < NSRC; s++) p->s[s] = sv[s];
            for (int q = 0; q < NSEQ; q++) p->q[q] = qv[q];
            p->algo = 0; swamp_fresh(p, 1);
        }
    }
    if (p->pers == PERS_TEMPLE) temple_calm(p, 1);
    if (p->pers == PERS_FIZZ) fizz_define(p, 3);
    new_part(p, seed, 15);                        /* (v2.1: the personalities remade) */
    deal_prog(p, seed); deal_form(p);
    p->ext[0] |= EXT_CLIPS;                       /* (v2.1: ARRANGE plays through the clips) */
    if (is_new(p)) p->arr = 0;                   /* (v2.1, the owner's: ARRANGE off from REC; latched on from the keys) */
}

/* FX held + REC (the owner's): new effects for the patch playing, all else as it is: the CHORUS, LO-FI and COMP, their
 * kinds, PANNING; dealt as a roll of its personality would, but on a seed of their own; the swing (the groove) kept */
static void roll_fx(Patch *p, uint32_t seed)
{
    if (PERS_WEB(p)) { web_deal(p, seed ^ 0xEFFu, 8); return; }
    Patch q = *p; q.seed = seed;
    Rng r; rng_seed(&r, seed ^ 0xEFFu);
    deal_fx(&q, &r);
    if (q.pers == PERS_BLOOM) { if (q.lofi > 20) q.lofi = 20; q.lofitype = 0; }   /* (clean, as its rolls) */
    if (q.pers == PERS_FIZZ && q.lofitype < 50) q.lofi = 0;   /* (FIZZ: a distortion or fold, or nothing) */
    p->drive = q.drive; p->drvtype = q.drvtype; p->lofi = q.lofi; p->lofitype = q.lofitype;
    p->comp = q.comp; p->cmptype = q.cmptype; p->panning = q.panning;
    new_part(p, seed ^ 0xEFFu, 8);
}

/* ENV held + REC (the owner's): the ENVELOPE, FILTER and FILTER ENV pages dealt anew, as this personality's rolls deal
 * them (a whole instrument dealt aside, only those taken from it): VCA, ATTACK, DECAY, VOICES, LOW PASS, RESO, HIGH
 * PASS, the FILTER ENV's ATTACK, DECAY, SQUELCH and KEY. The sounds, sequences, cables, LFOs and effects kept, LOW CUT
 * too (yours, for every patch) */
void patch_roll_env(Patch *p, uint32_t seed)
{
    Patch q = *p;
    patch_roll_instrument(&q, seed);
    p->vca = q.vca; p->attack = q.attack; p->decay = q.decay; p->vmode = q.vmode;
    p->lp = q.lp; p->reso = q.reso; p->hp = q.hp;
    p->fattack = q.fattack; p->fdecay = q.fdecay; p->squelch = q.squelch; p->keytrk = q.keytrk;
}

/* LFO held + REC (the owner's): the six LFOs dealt anew, their shapes, rates, destinations and depths, as this
 * personality's rolls deal them (FIZZ and BLOOM's slow and clean, TEMPLE's and SWAMP's gentle, never a pitch); the
 * cables, lanes and everything else kept. (HOME held + REC rewires the cables, and moves the LFOs, as before) */
static void roll_lfos(Patch *p, uint32_t seed)
{
    if (PERS_WEB(p)) { web_deal(p, seed ^ 0x1F05u, 4); return; }
    Rng r; rng_seed(&r, seed ^ 0x1F05u);
    deal_lfos(p, &r, 1);
    if (p->pers == PERS_TEMPLE) temple_calm(p, 0);
    if (p->pers == PERS_FIZZ) fizz_define(p, 0);
    if (p->pers == PERS_SWAMP && swamp_dyads(p) == 2) swamp_fresh(p, 0);
    new_part(p, seed ^ 0x1F05u, 4);
}

/* EDIT held + REC (the owner's): the oscillators kept, what they are, their octaves, ratios, levels and pans (the
 * patch's tuning and balance), and their sounds moved: each one's SHAPE somewhere else (a good way from where it was,
 * either way), its hidden character anew (FM's partner, the wavetable's waves, KEYS' voicing, CZ's SAW or RESO,
 * BITS' wave), its DRIVE as the personality deals it (none on FIZZ and BLOOM: clean) */
void patch_roll_timbres(Patch *p, uint32_t seed)
{
    Rng r; rng_seed(&r, seed ^ 0x7B12u);
    const Prof *pf = prof_of(p);
    int clean = (p->pers == PERS_FIZZ || p->pers == PERS_BLOOM) && !is_new(p);
    for (int s = 0; s < NSRC; s++) {
        SrcP *q = &p->s[s];
        int sh = (int)q->shape + (rng_chance(&r, 0.5f) ? 1 : -1) * rr(&r, 18, 40);
        if (sh < 8) sh = 16 - sh; else if (sh > 92) sh = 184 - sh;   /* (off an end: turned back, still a good way away) */
        q->shape = (uint8_t)clampi(sh, 8, 92);
        q->var = (uint8_t)rng_int(&r, 8);
        q->ent = (uint8_t)(clean ? 0 : rng_chance(&r, 0.6f) ? rr(&r, pf->sdrv_lo, pf->sdrv_hi) : 0);
    }
}

/* PROGRESSION dealt (v1.4): FIZZ and BLOOM most times (two bars a chord mostly), TEMPLE and SWAMP now and then (slower) */
static void deal_prog(Patch *p, uint32_t seed)
{
    Rng t; rng_seed(&t, seed ^ 0x9A0Cu);
    static const float PP[NUM_PERS] = { 0.0f, 0.0f, 0.0f, 0.0f };   /* (the owner's: "corny": never dealt; the knob stays) */
    static const uint8_t PW[NUM_PROGS] = { 0, 3, 3, 3, 3, 2, 2, 2, 2 };
    p->prog = 0; p->prog_bars = 1;
    if (!rng_chance(&t, PP[p->pers % NUM_PERS])) return;
    p->prog = (uint8_t)pick(&t, PW, NUM_PROGS);
    if (p->pers == PERS_TEMPLE) p->prog_bars = 2;
    else { int x = rng_int(&t, 10); p->prog_bars = (uint8_t)(x < 1 ? 0 : x < 7 ? 1 : 2); }
}

/* the track's form: ARRANGE and TAKE TURNS off. Both are yours, sticking through REC (ARRANGE since v2.5, TAKE TURNS since v3.1: from v1.5
 * REC had dealt them, SWAMP and TEMPLE most often) */
static void deal_form(Patch *p) { p->arr = 0; p->cr = 0; }

/* STYLES (v1.5 trial, the owner's: FIZZ and BLOOM "don't sound very good", "four sounds randomly layered, muddy and
 * blurry"; references FIZZ: Aphex Twin, Squarepusher, Boards of Canada, Plaid; BLOOM: Chlar, Ben Pest, Richie Hawtin,
 * Phil Berg, Antigone, Francois X). Each a whole recipe: at most two heard voices (lead and bass, each on its own
 * envelope and filter: VOICES PAIRS), the other oscillators hidden, shaping them (FM, PM, SHAPE, EXCITE) rather than
 * layered; one strong sound and a simple structure, nothing stacked on top. Rolled within the style by the seed */
static void cab(Patch *p, int i, int from, int to, int amt) { Cable *c = pcab(p, i); c->on = 1; c->from = (uint8_t)from; c->to = (uint8_t)to; c->amt = (uint8_t)amt; }
static void lfo(Patch *p, int i, int shape, int rate, int to, int depth) { LfoP *l = &p->l[i]; l->shape = (uint8_t)shape; l->rate = (uint8_t)rate; l->to = (uint8_t)to; l->depth = (uint8_t)depth; }
static void seqp(SeqP *q, int gen, int len, int rate, int dens, int range, int a, int b)
{
    q->gen = (uint8_t)gen; q->len = (uint8_t)len; q->rate = (uint8_t)rate; q->density = (uint8_t)dens; q->range = (uint8_t)range;
    q->to[0] = (uint8_t)a; q->to[1] = (uint8_t)b; q->voicing = VO_UNISON; q->root = 0; q->interval = 0; q->lane_amt = 0; q->muts = 0;
    q->accent = 0; q->slide = 0;
}
void patch_style(Patch *p, uint32_t seed, int style)
{
    Rng t; rng_seed(&t, seed ^ 0x57A1u); Rng *r = &t;
    for (int i = 0; i < NCAB; i++) pcab(p, i)->on = 0;
    for (int i = 0; i < NLFO; i++) { p->l[i].depth = 0; p->ltrig[i] = 0; }
    p->algo = 0; p->prog = 0; p->arr = 0; p->cr = 0; p->brk = 0; p->vmode = VM_PAIRS; p->shift = 0; p->shmix = 0;
    p->hp = 0; p->keytrk = 50; p->fattack = 0; p->panning = 1; p->dyn = (uint8_t)rr(r, 30, 50);   /* (WIDTH yours, capped at 20 on
                                                  * FIZZ and BLOOM, the owner's; the macros and MOTION left alone: the player's) */
    p->swing = 0;
    for (int s = 0; s < NSRC; s++) { p->s[s].pan = 50; p->s[s].var = 0; p->s[s].ratio = 0; p->s[s].glide = 0; p->s[s].ent = 0; }
    const uint8_t RH = RANGE_OCT | 1;
    /* (v1.5, the owner's, after BELLS and HYPNOTIC "too melodic", "two melodies", "basic", "boring"; TEMPLE and SWAMP
     * "awesome"): no tune and no bassline: one rhythmic part on a note or two whose sound does the moving (a strange type,
     * a hidden oscillator cross-modulating it in tune, its colour stepping with a quick random LFO), over a texture that
     * evolves slowly (grains, scanned, bowed or modal, a long note every bar or two, excited by noise or a hidden sine) */
    static const uint8_t RT[2][5] = { { T_CHAOS, T_LOGIC, T_SCANNED, T_CZ, T_MODAL }, { T_FM, T_LOGIC, T_CZ, T_TERRAIN, T_MODAL } };
    static const uint8_t TX[2][4] = { { T_GRAINS, T_SCANNED, T_MODAL, T_TERRAIN }, { T_BOWED, T_GRAINS, T_SCANNED, T_WAVE } };
    const int fz = style == STYLE_BELLS;
    p->pers = (uint8_t)(fz ? PERS_FIZZ : PERS_BLOOM);
    p->tempo = (uint8_t)((fz ? rr(r, 126, 140) : rr(r, 130, 138)) - 40);
    { static const uint8_t SC[2][3] = { { 1, 0, 9 }, { 2, 0, 8 } }; p->scale = SC[!fz][rng_int(r, 3)]; }
    int pt = RT[!fz][rng_int(r, 5)], tx = TX[!fz][rng_int(r, 4)];
    set_src(&p->s[0], pt, rr(r, 30, 70), 0, 60, fz && rng_chance(r, 0.4f) ? 1 : 0, 0); p->s[0].var = (uint8_t)rng_int(r, 8);
    set_src(&p->s[1], T_SINE, rr(r, 0, 30), 0, 0, 0, 0); p->s[1].ratio = (uint8_t)rng_int(r, 4);   /* (hidden: 1:1 .. 4:1, in tune) */
    set_src(&p->s[2], tx, rr(r, 25, 65), 0, 48, fz ? 0 : -1, 0); p->s[2].var = (uint8_t)rng_int(r, 8);
    set_src(&p->s[3], rng_chance(r, 0.5f) ? T_NOISE : T_SINE, rr(r, 20, 60), 0, 0, 0, 0);
    if (fz) {
        static const uint8_t PG[4] = { G_GLITCH, G_RATCHET, G_EUCLID, G_RIFF };
        seqp(&p->q[0], PG[rng_int(r, 4)], rng_chance(r, 0.4f) ? 12 : 16, rng_chance(r, 0.25f) ? R_32 : R_16, rr(r, 50, 75), RH, 0, 1);
    } else seqp(&p->q[0], rng_chance(r, 0.6f) ? G_EUCLID : G_RIFF, rng_chance(r, 0.35f) ? 12 : 16, R_16, rr(r, 35, 55), RH, 0, 1);
    p->q[0].accent = (uint8_t)rr(r, 20, 40);
    seqp(&p->q[1], G_FALL, 8, rng_chance(r, 0.5f) ? R_1B : R_2B, 60, RH, 2, 3);   /* (the texture: a long note a bar or two, near the root) */
    {   static const uint8_t PK[3] = { K_FM, K_PM, K_RING };
        cab(p, 0, 1, 0 * NKINDS + PK[rng_int(r, 3)], rr(r, fz ? 25 : 15, fz ? 50 : 35)); }
    int body = tx == T_BOWED || tx == T_MODAL || tx == T_SCANNED;
    cab(p, 1, 3, body ? DST_EXC + 2 : 2 * NKINDS + K_PM, rr(r, 15, 35));
    if (rng_chance(r, 0.4f)) cab(p, 2, 2, 0 * NKINDS + K_SHAPE, rr(r, 10, 25));   /* (the texture nudging the pulse's colour) */
    p->vca = V_ENV; p->attack = 0; p->decay = (uint8_t)rr(r, fz ? 20 : 25, fz ? 35 : 40); p->lp = (uint8_t)rr(r, fz ? 55 : 40, fz ? 75 : 58);
    p->reso = (uint8_t)rr(r, 15, 35); p->squelch = (uint8_t)rr(r, 25, 45); p->fdecay = (uint8_t)rr(r, 18, 32);
    p->drive = (uint8_t)(rng_chance(r, 0.4f) ? rr(r, 10, 25) : 0); p->drvtype = (uint8_t)(fz ? CH_WARBLE : CH_ENSEMBLE);
    p->lofi = (uint8_t)rr(r, fz ? 8 : 0, fz ? 25 : 12); p->lofitype = (uint8_t)(fz ? rr(r, 17, 33) : 30);
    p->comp = (uint8_t)rr(r, 20, 35); p->cmptype = CM_SP404;
    if (rng_chance(r, fz ? 0.3f : 0.25f)) { p->shift = (uint8_t)rr(r, 51, 57); p->shmix = (uint8_t)rr(r, 20, 40); }
    p->brk = (uint8_t)(fz ? rr(r, 20, 45) : 0);
    lfo(p, 0, LS_RANDOM, fz ? 6 : 5, 0 * NKINDS + K_SHAPE, rr(r, fz ? 30 : 15, fz ? 55 : 30));   /* (the pulse's colour stepping) */
    lfo(p, 1, LS_SMOOTH, rng_chance(r, 0.5f) ? 21 : 20, DST_LP, rr(r, 25, 45));
    lfo(p, 2, LS_SMOOTH, rng_chance(r, 0.5f) ? 1 : 0, 2 * NKINDS + K_SHAPE, rr(r, 25, 45));   /* (the texture breathing) */
    if (rng_chance(r, 0.5f)) lfo(p, 3, LS_SMOOTH, 21, DST_VECY, rr(r, 20, 40));   /* (the pulse and the texture leaning one way, then the other) */
}

static void roll_patterns(Patch *p, uint32_t seed)
{
    if (PERS_WEB(p)) { web_deal(p, seed ^ 0x5EEDu, 2); return; }
    p->ext[0] &= (uint8_t)~EXT_WEB;
    Rng r; rng_seed(&r, seed ^ 0x5EEDu);
    uint8_t to[NSEQ][2]; for (int i = 0; i < NSEQ; i++) { to[i][0] = p->q[i].to[0]; to[i][1] = p->q[i].to[1]; }
    int st = bloom_stab(p);                      /* (BLOOM's role, as it is before the dealing) */
    deal_patterns(p, &r);
    p->swing = (uint8_t)rr(&r, prof_of(p)->swing_lo, prof_of(p)->swing_hi);
    if (p->pers == PERS_SWAMP) {                 /* (SWAMP: its roles kept, the chords on the keys, the lead on the saw) */
        for (int i = 0; i < NSEQ; i++) { p->q[i].to[0] = to[i][0]; p->q[i].to[1] = to[i][1]; }
        swamp_seqs(p, &r, swamp_dyads(p), swamp_bass(p));
        p->swing = (uint8_t)rr(&r, 45, 70);
    }
    if (p->pers == PERS_BLOOM || p->pers == PERS_FIZZ) {   /* (their roles kept: the bass on the bass, the ground on the ground) */
        for (int i = 0; i < NSEQ; i++) { p->q[i].to[0] = to[i][0]; p->q[i].to[1] = to[i][1]; }
        if (p->pers == PERS_BLOOM) bloom_seqs(p, &r, st); else { fizz_seqs(p, &r); fizz_define(p, 2); }
    }
    new_part(p, seed ^ 0x5EEDu, 2);
    deal_prog(p, seed ^ 0x5EEDu); deal_form(p);   /* (new sequencers: a new progression under them, a new form) */
    if (is_new(p)) p->arr = 0;

}

static void roll_instrument(Patch *p, uint32_t seed)
{
    if (PERS_WEB(p)) { p->seed = seed; web_deal(p, seed ^ 0x1257u, 1); return; }
    Rng r; rng_seed(&r, seed ^ 0x1257u);
    p->seed = seed;
    deal_instrument(p, &r);
    if (p->pers == PERS_SWAMP) {
        int dy = rng_chance(&r, 0.5f), bass = rng_chance(&r, 0.3f), lofi = swamp_lofi_dice(seed, dy) == 2 && p->q[0].gen == G_CHORDS;
        if (!lofi) { swamp_voicings(p, &r, dy); swamp_seq2(p, &r, dy, bass); if (bass) p->q[1].voicing = VO_UNISON; }   /* (LO-FI CHORDS
                                                  * only over a pattern of chords: the patterns kept, the melody's too) */
        else dy = 2;
        swamp_instrument(p, &r, dy, bass);
    }
    if (p->pers == PERS_BLOOM) {                 /* (stabs or a line, anew; the patterns kept) */
        int st = rng_chance(&r, 0.6f); SeqP *b = &p->q[1];
        if (st) { b->voicing = VO_HARMONY; b->interval = (uint8_t)(rng_chance(&r, 0.55f) ? 4 : 2); } else b->voicing = VO_UNISON;
        bloom_instrument(p, &r, st);
    }
    if (p->pers == PERS_FIZZ) fizz_instrument(p, &r);
    p->algo = 0;
    {   int lofi = p->pers == PERS_SWAMP && swamp_dyads(p) == 2;
        SrcP sv[NSRC]; SeqP qv[NSEQ]; for (int s = 0; s < NSRC; s++) sv[s] = p->s[s]; for (int q = 0; q < NSEQ; q++) qv[q] = p->q[q];
        Rng t; rng_seed(&t, seed ^ 0x7E3Fu); temper(p, &t, 0);   /* (SEL + REC: a temperament for the instrument too) */
        if (lofi) { for (int s = 0; s < NSRC; s++) p->s[s] = sv[s]; for (int q = 0; q < NSEQ; q++) p->q[q] = qv[q]; p->algo = 0; swamp_fresh(p, 1); }
    }
    if (p->pers == PERS_TEMPLE) temple_calm(p, 1);
    if (p->pers == PERS_FIZZ) fizz_define(p, 1);
    new_part(p, seed ^ 0x1257u, 1);
}

static void roll_cables(Patch *p, uint32_t seed)
{
    if (PERS_WEB(p)) {                           /* (the oscillators kept: the cables, the LFOs, and how the web's plugged in) */
        Patch q = *p; web_deal(&q, seed ^ 0xCAB1Eu, 1); for (int i = 0; i < NCAB; i++) *pcab(p, i) = *pcab(&q, i);
        web_deal(p, seed ^ 0xCAB1Eu, 4); return;
    }
    Rng r; rng_seed(&r, seed ^ 0xCAB1Eu);
    deal_cables(p, &r);
    if (p->pers == PERS_FIZZ || p->pers == PERS_BLOOM) clean_cables(p);
    deal_lfos(p, &r, 0);
    if (p->pers == PERS_TEMPLE) temple_calm(p, 0);
    if (p->pers == PERS_FIZZ) fizz_define(p, 0);
    if (p->pers == PERS_SWAMP && swamp_dyads(p) == 2) swamp_fresh(p, 0);
    new_part(p, seed ^ 0xCAB1Eu, 4);
}

/* the rolls of a part: new sequencers on 4X4, as a whole roll; the rest leave it as it is (a new instrument deals its flags anew) */
void patch_roll_patterns(Patch *p, uint32_t seed) { p->s[1].sflags &= (uint8_t)~SX_ROLL; roll_patterns(p, seed); if (patch_4x4) patch_kick(p, 1); }
void patch_roll_instrument(Patch *p, uint32_t seed) { const uint8_t k = p->s[1].sflags & (SX_KICK | SX_ROLL); roll_instrument(p, seed); if (patch_keys) keys_deal(p, seed); p->s[1].sflags = (uint8_t)((p->s[1].sflags & ~(SX_KICK | SX_ROLL)) | k); }
void patch_roll_cables(Patch *p, uint32_t seed) { roll_cables(p, seed); if (patch_keys) keys_deal(p, seed); }
void patch_roll_fx(Patch *p, uint32_t seed) { roll_fx(p, seed); if (p->s[1].sflags & SX_KICK) kick_echo(p); }
void patch_roll_lfos(Patch *p, uint32_t seed) { roll_lfos(p, seed); if (patch_keys) keys_deal(p, seed); if (p->s[1].sflags & SX_KICK) kick_echo(p); }

/* KEYS IN REC: what a roll patches to the black keys. One at a phrase's end (an LFO on RAMP over 2, 4 or 8 bars, down for its last beat, two or
 * four), and more often than not one by chance (RANDOM, or how hard the notes are), each personality's own: the LFO that did least gives way */
static int lfo_least(const Patch *p, int not_) { int b = -1; for (int i = NLFO - 1; i >= 1; i--) if (i != not_ && (b < 0 || p->l[i].depth < p->l[b].depth)) b = i; return b; }
static void keys_deal(Patch *p, uint32_t seed)
{
    static const uint8_t END[NUM_PERS][6] = { { KD_STUT, KD_SCAT, KD_FRZ, KD_REV, KD_STUT, KD_HP }, { KD_HP, KD_FRZ, KD_REV, KD_STUT, KD_HP, KD_ECHO }, { KD_FRZ, KD_FRZ, KD_REV, KD_UP, KD_LP, KD_ECHO },
        { KD_ECHO, KD_FRZ, KD_LP, KD_REV, KD_DN, KD_STUT }, { KD_FRZ, KD_STUT, KD_SCAT, KD_REV, KD_LFO, KD_UP }, { KD_SCAT, KD_FRZ, KD_STUT, KD_CAB, KD_LFO, KD_DN } };
    static const uint8_t NOW[NUM_PERS][4] = { { KD_ECHO, KD_STUT, KD_REV, KD_LFO }, { KD_ECHO, KD_REV, KD_ECHO, KD_LFO }, { KD_ECHO, KD_UP, KD_REV, KD_REV }, { KD_ECHO, KD_REV, KD_ECHO, KD_LP },
        { KD_REV, KD_STUT, KD_UP, KD_LFO }, { KD_STUT, KD_CAB, KD_REV, KD_SCAT } };
    static const uint8_t LEN[5][2] = { { 1, 25 }, { 0, 25 }, { 20, 25 }, { 1, 50 }, { 0, 50 } };   /* (its rate and HOW OFTEN: a beat of 2 bars, two of 4, a bar of 8; two of 2, a bar of 4) */
    Rng z; rng_seed(&z, seed ^ 0x4B3Du); rng_u32(&z); const int pe = p->pers % NUM_PERS, k = END[pe][rng_int(&z, 6)], long_ = k == KD_FRZ || k == KD_HP || k == KD_LP || pe == PERS_TEMPLE;
    const int n = long_ ? 1 + rng_int(&z, 2) + 2 * (rng_int(&z, 4) == 0) : rng_int(&z, 5), a = lfo_least(p, -1), l = n > 4 ? 4 : n;
    lfo(p, a, LS_RAMP, LEN[l][0], DST_KEY + k, LEN[l][1]); p->ltrig[a] = 0;
    if (!rng_chance(&z, 0.65f)) return;
    int m = NOW[pe][rng_int(&z, 4)]; if (m == k) m = k == KD_ECHO ? KD_REV : KD_ECHO;
    if (!PERS_WEB(p) && (m == KD_ECHO || m == KD_REV) && rng_chance(&z, 0.5f)) for (int i = NCAB - 1; i >= 0; i--) if (!pcab(p, i)->on) {   /* (the hard notes splash) */
        cab(p, i, SRC_VEL1 + rng_int(&z, 2), DST_KEY + m, rr(&z, 35, 60)); return;
    }
    const int b = lfo_least(p, a); lfo(p, b, LS_RANDOM, rng_chance(&z, 0.6f) ? 4 : 3, DST_KEY + m, rr(&z, 35, 60)); p->ltrig[b] = 0;
}

void patch_type_changed(Patch *p, int src) { p->s[src].var = (uint8_t)((p->seed >> (src * 3)) & 7u); }

int patch_ncables(const Patch *p) { int n = 0; for (int i = 0; i < NCAB; i++) n += pcab_c(p, i)->on != 0; return n; }

void patch_default(Patch *p)
{
    memset(p, 0, sizeof *p);
    p->mood = 50; p->activity = 0; p->evolve = 0; p->drift = 10;   /* (MOOD at 12: the patch as set; sparse; steady; a little drift) */
    p->link = 50; p->tangle = 60; p->flow = 50; p->chaos = 10;
    p->tempo = 100 - 40; p->pers = PERS_FIZZ; p->lowcut = 2; p->width = 70;
    patch_roll(p, 0xB0BB1E5u, 1);
    p->algo = 0; p->brk = 0;                 /* (v2.6: off till you turn them; they stick, REC never moves them) */
    p->key = 9; p->scale = 0;                /* (A minor: Expectation Reality's own first key) */
}

/* a patch saved before settings version 2: its FILTER ENV (three spare bytes then, zero) set to follow the envelope, as
 * SQUELCH did, and KEY at half an octave an octave, as the low-pass followed the notes */
void patch_bring(Patch *p)
{
    p->drive = 0; p->drvtype = CH_JUNO1; p->lofitype = 100; p->cmptype = CM_GLUE; p->panning = 50;   /* (DRIVE, gone, now
                                                  * CHORUS: off; a digital lo-fi as it was; COMP on GLUE; no panner) */
    p->vmode = VM_ONE; p->shift = 50; p->shmix = 0; for (int i = 0; i < NLFO; i++) p->ltrig[i] = 0; p->dyn = 0; p->brk = 0; p->algo = 0;
    p->prog = 0; p->prog_bars = 1; for (int i = 0; i < (int)sizeof p->ext; i++) p->ext[i] = 0;
    p->mood = 50;                                /* (MOOD means something new from v0.3: 12 o'clock, the patch as set) */
    if (p->fattack || p->fdecay || p->keytrk) return;
    p->fattack = p->attack; p->fdecay = p->decay; p->keytrk = 50;
}

int patch_ok(const Patch *p)
{
    if (p->mood > 100 || p->activity > 100 || p->evolve > 100 || p->drift > 100) return 0;
    if (p->link > 100 || p->tangle > 100 || p->flow > 100 || p->chaos > 100) return 0;
    if (p->key > 11 || p->scale >= NUM_SCALES || p->swing > 100 || p->tempo > 160) return 0;
    if (p->pers >= NUM_PERS || p->drive > 100 || p->lofi > 100 || p->comp > 100 || p->lowcut >= NUM_LOWCUTS || p->width > 100) return 0;
    if (p->vca >= NUM_VCA || p->attack > 100 || p->decay > 100 || p->squelch > 100 || p->lp > 100 || p->reso > 100 || p->hp > 100
        || p->fattack > 100 || p->fdecay > 100 || p->keytrk > 100
        || p->vmode >= NUM_VMODES || p->drvtype >= NUM_CHORUS || p->lofitype > 100 || p->cmptype >= NUM_CMODES || p->panning > 100) return 0;
    for (int s = 0; s < NSRC; s++) {
        const SrcP *q = &p->s[s];
        if (q->type >= NUM_TYPES || q->shape > 100 || q->ent > 100 || q->octave < -3 || q->octave > 2 || q->ratio >= NUM_RATIOS) return 0;
        if (q->glide > 100 || q->pan > 100 || q->level > 100 || q->rsend > 100 || q->esend > 100) return 0;
    }
    for (int i = 0; i < NCAB; i++) { const Cable *c = pcab_c(p, i);   /* (from an oscillator, to its inputs or the cutoffs; from a
                                                  * sequencer, to anything an LFO can) */
        if (c->on > 1 || c->from >= NFROM || !cab_to_ok(c->from, c->to) || c->amt > 100) return 0; }
    for (int i = 0; i < NLFO; i++) if (p->ltrig[i] >= NUM_LTRIG) return 0;
    if (p->dyn > 100 || p->brk > 100 || p->algo >= NUM_ALGOS || p->prog >= NUM_PROGS || p->prog_bars > 2 || p->arr >= NUM_ARR || p->cr >= NUM_CR) return 0;
    for (int i = 0; i < NLFO; i++) if (p->l[i].shape >= NUM_LSHAPES || p->l[i].rate >= NUM_LRATES || !ldst_ok(p->l[i].to) || p->l[i].depth > 100) return 0;
    for (int i = 0; i < NSEQ; i++) {
        const SeqP *q = &p->q[i];
        if (q->gen >= NUM_GENS || q->len < MINLEN || q->len > MAXLEN || q->density > 100 || q->rate >= NUM_RATES) return 0;
        if (q->voicing >= NUM_VOICINGS || (q->range & RANGE_OCT ? !(q->range == (RANGE_OCT | 1) || q->range == (RANGE_OCT | 2) || q->range == (RANGE_OCT | 4)) : q->range < 3 || q->range > 14) || !ldst_ok(q->lane_to) || q->lane_amt > 100) return 0;
        if (q->to[0] >= NSRC || q->to[1] >= NSRC || q->accent > 100 || q->slide > 100) return 0;
        if (q->root > 14 || q->interval > 8) return 0;   /* (a damaged save: CANON's delay of 255 steps once filled the notes'
                                                  * queue and the sequencer fell silent) */
    }
    return 1;
}

/* ------------------------------------------------------------------ CLIP LOCKS */
void locks_clear(Locks *k) { for (int i = 0; i < NLOCK; i++) k->l[i].clip = 0xFFu; k->nchain = 0; }
int lock_half(int off) { int e = off - (int)__builtin_offsetof(Patch, ext); return e == 0 || e >= 9; }
int spc_at(int w, int *half) { *half = SPCF[w].sh >= 4 ? 2 : 1; return (int)__builtin_offsetof(Patch, ext) + SPCF[w].at; }
int lock_find(const Locks *k, int clip, int off, int half)
{
    const uint8_t c = (uint8_t)(clip | half << 4);
    for (int i = 0; i < NLOCK; i++) if (k->l[i].clip == c && k->l[i].off == off) return i;
    return -1;
}
int lock_put(Locks *k, int clip, int off, int half, int val)
{
    int i = lock_find(k, clip, off, half);
    if (i >= 0) { k->l[i].val = (uint8_t)val; return 1; }
    for (i = 0; i < NLOCK; i++) if (k->l[i].clip == 0xFFu) break;
    if (i == NLOCK) return 0;
    k->l[i].off = (uint8_t)off; k->l[i].val = (uint8_t)val;
    __asm__ volatile("" ::: "memory");           /* (the clip last: the sound never sees half a lock) */
    k->l[i].clip = (uint8_t)(clip | half << 4);
    return 1;
}
int locks_drop(Locks *k, int clip)
{
    int n = 0;
    for (int i = 0; i < NLOCK; i++) if (k->l[i].clip != 0xFFu && (clip < 0 || (k->l[i].clip & 15) == clip)) { k->l[i].clip = 0xFFu; n++; }
    return n;
}
int locks_count(const Locks *k, int clip) { int n = 0; for (int i = 0; i < NLOCK; i++) n += k->l[i].clip != 0xFFu && (clip < 0 || (k->l[i].clip & 15) == clip); return n; }
void locks_over(Patch *p, const Locks *k, int clip)
{
    Patch was; int n = 0; uint8_t *b = (uint8_t *)p;
    for (int i = 0; i < NLOCK; i++) {
        const Lock l = k->l[i];
        if (l.clip == 0xFFu || (l.clip & 15) != clip || l.off >= sizeof(Patch) || l.off < 8u) continue;   /* (never the seeds) */
        if (!n++) was = *p;
        b[l.off] = l.clip & 0x10u ? (uint8_t)((b[l.off] & 0xF0u) | (l.val & 0x0Fu)) : l.clip & 0x20u ? (uint8_t)((b[l.off] & 0x0Fu) | (l.val & 0xF0u)) : l.val;
    }
    if (n && !patch_ok(p)) {                     /* (a cable half locked, its other end moved since: that cable out; still wrong, none) */
        for (int i = 0; i < NCAB; i++) { Cable *c = pcab(p, i); if (c->from >= NFROM || !cab_to_ok(c->from, c->to)) *c = *pcab(&was, i); }
        if (!patch_ok(p)) *p = was;
    }
    if (n) p->ext[0] = (uint8_t)((p->ext[0] & 0x3Fu) | (was.ext[0] & 0xC0u));   /* (never the web: it shares a byte with the ECHO's TYPE) */
}

void patch_name(uint32_t seed, char *out)
{
    static const char *const A[24] = { "VELVET", "COPPER", "GLASS", "HOLLOW", "MOSSY", "FIZZING", "MOLTEN", "FERAL",
        "SUNKEN", "NEON", "TANGLED", "BRINY", "AMBER", "SPECTRAL", "RUSTED", "ACID", "LUNAR", "WOOLLY", "FERROUS",
        "TIDAL", "SOLAR", "MURKY", "ELECTRIC", "PALE" };
    static const char *const B[24] = { "SPORE", "FERN", "LILY", "BLOOM", "ORCHID", "MOSS", "CORAL", "VINE", "POLLEN",
        "BULB", "LICHEN", "KELP", "THISTLE", "SEED", "NETTLE", "ROOT", "TENDRIL", "CACTUS", "PETAL", "FUNGUS", "MARSH",
        "GOURD", "ALGAE", "BRAMBLE" };
    uint32_t h = seed * 2654435761u; h ^= h >> 15;
    const char *a = A[h % 24u], *b = B[(h >> 8) % 24u];
    int n = 0;
    while (*a) out[n++] = *a++;
    out[n++] = ' ';
    while (*b) out[n++] = *b++;
    out[n] = 0;
}
