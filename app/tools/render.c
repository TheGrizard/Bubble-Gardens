/* SPDX-License-Identifier: MPL-2.0 */
/* Bubble Gardens on the desktop: the sound engine to a WAV, without the screen (Expectation Reality's render, made
 * over for the patch).
 *   render SEED SECONDS OUT.wav           the patch REC would deal from SEED, in PERS's personality (0..4)
 *   render default SECONDS OUT.wav        the patch the FM-1 starts with
 *   render types OUT.wav                  each source type alone, a few notes each (for their balance: TGAIN)
 *   render bench SECONDS                  the cost: the busiest patches, timed
 * Settings from the environment: PERS, MOOD ACT EVO DRIFT LINK TANGLE FLOW CHAOS (0..100), BPM, KEY, SCALE,
 * ROLL=patterns|instrument|cables (REC's kinds, from SEED2), KICKS=FILE (Expectation Reality's hits: its render's
 * hit log, "tick part" a line: its kicks and snares heard, as over MIDI), CLEAN=1.
 * SET="field=value,..." any of the patch's own settings by name (vca attack decay squelch lp reso hp fattack fdecay keytrk
 * drive lofi comp width drvtype lofitype cmptype panning lowcut), LFO0..LFO5="shape,rate,to,depth", STOP=SECONDS (PLAY
 * stopped then), KEYLOG=1 (the black keys the MATRIX presses, 79.. as an LFO's to), SWEEP="field,from,to" (turned steadily across the render). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <math.h>
#if defined(__has_include) && __has_include(<valgrind/callgrind.h>)
#include <valgrind/callgrind.h>
#else
#define CALLGRIND_DUMP_STATS_AT(s) ((void)0)
#endif
#include "../dsp/engine.h"

static Engine eng;
static Patch pt;

static void w32(FILE *f, uint32_t v) { fputc(v & 255, f); fputc(v >> 8 & 255, f); fputc(v >> 16 & 255, f); fputc(v >> 24 & 255, f); }
static void w16(FILE *f, uint32_t v) { fputc(v & 255, f); fputc(v >> 8 & 255, f); }
typedef struct { FILE *f; long frames; float peak; double ss; int jumps; float last[2]; long nans, quiet, quiet_max; long peak_at; } Wav;
static int wav_open(Wav *w, const char *path) { memset(w, 0, sizeof *w); w->f = fopen(path, "wb"); if (!w->f) return 0; for (int i = 0; i < 44; i++) fputc(0, w->f); return 1; }
static float lim_g = 1.0f;
static void wav_put(Wav *w, float l, float r)
{
    float in[2] = { l, r };
    float pk = fm_maxf(fm_fabsf(l), fm_fabsf(r));   /* (the app's limiter: -1 dBFS) */
    if (pk * lim_g > 0.891f) lim_g = 0.891f / pk; else lim_g += (1.0f - lim_g) * 0.00028f;
    for (int c = 0; c < 2; c++) {
        if (!(in[c] == in[c]) || in[c] > 1e30f || in[c] < -1e30f) { w->nans++; in[c] = 0; }
        float a = fm_fabsf(in[c]); if (a > w->peak) { w->peak = a; w->peak_at = w->frames; }
        w->ss += (double)(in[c] * in[c]);
        if (fm_fabsf(in[c] - w->last[c]) > 0.6f) w->jumps++;
        w->last[c] = in[c];
        w16(w->f, (uint32_t)(int16_t)(clampf(in[c] * lim_g, -1.0f, 1.0f) * 32000.0f));
    }
    if (fm_fabsf(l) + fm_fabsf(r) < 1e-5f) { if (++w->quiet > w->quiet_max) w->quiet_max = w->quiet; } else w->quiet = 0;
    w->frames++;
}
static void wav_close(Wav *w, const char *name)
{
    fseek(w->f, 0, SEEK_SET);
    fwrite("RIFF", 1, 4, w->f); w32(w->f, 36 + (uint32_t)w->frames * 4); fwrite("WAVEfmt ", 1, 8, w->f);
    w32(w->f, 16); w16(w->f, 1); w16(w->f, 2); w32(w->f, 44100); w32(w->f, 44100 * 4); w16(w->f, 4); w16(w->f, 16);
    fwrite("data", 1, 4, w->f); w32(w->f, (uint32_t)w->frames * 4);
    fclose(w->f);
    fprintf(stderr, "%s: %.1f s, peak %.2f at %.2f s, rms %.3f, jumps %d, nans %ld, longest silence %.1f s\n", name, (double)w->frames / 44100.0, (double)w->peak, (double)w->peak_at / 44100.0,
            w->frames ? sqrt(w->ss / (double)(w->frames * 2)) : 0.0, w->jumps, w->nans, (double)w->quiet_max / 44100.0);
}

static uint8_t *field(Patch *p, const char *k)
{
#define M(x) if (!strcmp(k, #x)) return &p->x;
    M(vca) M(attack) M(decay) M(squelch) M(lp) M(reso) M(hp) M(fattack) M(fdecay) M(keytrk) M(drive) M(lofi) M(comp)
    M(width) M(drvtype) M(lofitype) M(cmptype) M(panning) M(lowcut) M(mood) M(drift) M(tangle) M(chaos) M(flow) M(vmode)
    M(shift) M(shmix) M(dyn) M(brk) M(swing) M(algo) M(prog) M(arr) M(cr) M(activity) M(evolve)
#undef M
    if (!strcmp(k, "acc0")) return &p->q[0].accent;
    if (!strcmp(k, "sl0")) return &p->q[0].slide;
    if (!strcmp(k, "acc1")) return &p->q[1].accent;
    if (!strcmp(k, "sl1")) return &p->q[1].slide;
    if (!strcmp(k, "voi0")) return &p->q[0].voicing;
    if (!strcmp(k, "voi1")) return &p->q[1].voicing;
    if (k[0] == 't' && k[1] == 'y' && k[2] >= '0' && k[2] <= '3' && !k[3]) return &p->s[k[2] - '0'].type;
    if (k[0] == 'l' && k[1] == 'v' && k[2] >= '0' && k[2] <= '3' && !k[3]) return &p->s[k[2] - '0'].level;
    if (k[0] == 'r' && k[1] == 't' && k[2] >= '0' && k[2] <= '3' && !k[3]) return &p->s[k[2] - '0'].ratio;
    if (k[0] == 'o' && k[1] == 'c' && k[2] >= '0' && k[2] <= '3' && !k[3]) return (uint8_t *)&p->s[k[2] - '0'].octave;
    if (k[0] == 'd' && k[1] == 'r' && k[2] >= '0' && k[2] <= '3' && !k[3]) return &p->s[k[2] - '0'].ent;
    if (k[0] == 's' && k[1] == 'h' && k[2] >= '0' && k[2] <= '3' && !k[3]) return &p->s[k[2] - '0'].shape;
    if (k[0] == 'r' && k[1] == 's' && k[2] >= '0' && k[2] <= '3' && !k[3]) return &p->s[k[2] - '0'].rsend;
    if (k[0] == 'e' && k[1] == 's' && k[2] >= '0' && k[2] <= '3' && !k[3]) return &p->s[k[2] - '0'].esend;
    return 0;
}
static int env_i(const char *k, int def) { const char *v = getenv(k); return v ? atoi(v) : def; }
static void apply_env(Patch *p)
{
    p->mood = (uint8_t)env_i("MOOD", p->mood); p->activity = (uint8_t)env_i("ACT", p->activity);
    p->evolve = (uint8_t)env_i("EVO", p->evolve); p->drift = (uint8_t)env_i("DRIFT", p->drift);
    p->link = (uint8_t)env_i("LINK", p->link); p->tangle = (uint8_t)env_i("TANGLE", p->tangle);
    p->flow = (uint8_t)env_i("FLOW", p->flow); p->chaos = (uint8_t)env_i("CHAOS", p->chaos);
    if (getenv("BPM")) p->tempo = (uint8_t)(atoi(getenv("BPM")) - 40);
    if (getenv("KEY")) p->key = (uint8_t)(atoi(getenv("KEY")) % 12);
    if (getenv("SCALE")) p->scale = (uint8_t)(atoi(getenv("SCALE")) % NUM_SCALES);
    const char *set = getenv("SET");
    while (set && *set) {
        char k[16]; int v, n = 0;
        if (sscanf(set, "%15[a-z0-9]=%d%n", k, &v, &n) < 2) break;
        if (!strncmp(k, "spc", 3)) { spc_set(p, k[3] - '0', v); set += n; if (*set == ',') set++; continue; }   /* (SPACE's: SPC_*) */
        uint8_t *f = field(p, k); if (f) *f = (uint8_t)v; else fprintf(stderr, "SET: no %s\n", k);
        set += n; if (*set == ',') set++;
    }
    for (int i = 0; i < NLFO; i++) {
        char k[8]; snprintf(k, sizeof k, "LFO%d", i);
        int a, b, c, d; if (getenv(k) && sscanf(getenv(k), "%d,%d,%d,%d", &a, &b, &c, &d) == 4) { p->l[i].shape = (uint8_t)a; p->l[i].rate = (uint8_t)b; p->l[i].to = (uint8_t)c; p->l[i].depth = (uint8_t)d; }
    }
    if (getenv("NOCAB")) for (int i = 0; i < NCAB; i++) pcab(p, i)->on = 0;   /* (NOCAB=1: every cable off, CABn= to set some) */
    for (int i = 0; i < NCAB; i++) {             /* (CABn=from,to,amount: a cable set by hand) */
        char k[8]; snprintf(k, sizeof k, "CAB%d", i);
        int a, b, c; if (getenv(k) && sscanf(getenv(k), "%d,%d,%d", &a, &b, &c) == 3) { Cable *cb = pcab(p, i); cb->on = 1; cb->from = (uint8_t)a; cb->to = (uint8_t)b; cb->amt = (uint8_t)c; }
    }
}

static void describe(const Patch *p)
{
    char nm[40]; patch_name(p->seed, nm);
    static const char *const NOTE[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    fprintf(stderr, "%s (%s, %s, ALGORITHM %s, PROGRESSION %s %d, ARRANGE %d, TURNS %d), %d BPM, %s %s\n", nm, PERS_NAME[p->pers % NUM_PERS], TEMPER_NAME[patch_temper % NUM_TEMPERS], ALGO_NAME[p->algo % NUM_ALGOS], PROG_NAME[p->prog % NUM_PROGS], 1 << p->prog_bars, p->arr, p->cr, p->tempo + 40, NOTE[p->key % 12], SCALES[p->scale % NUM_SCALES].name);
    for (int s = 0; s < NSRC; s++) {
        const SrcP *q = &p->s[s];
        fprintf(stderr, "  %s %-6s shape %3d ent %3d oct %+d %s lvl %d%s\n", SRC_NAME[s], TYPE_NAME[q->type], q->shape, q->ent, q->octave, RATIO_NAME[q->ratio], q->level, q->level ? "" : " (hidden)");
    }
    fprintf(stderr, "  voice: %s %s a%d d%d squelch %d  low-pass %d reso %d high-pass %d  out: CHORUS %d LO-FI %d TYPE %d COMP %d DYN %d\n", VCA_NAME[p->vca], p->vmode == VM_EACH ? "EACH" : p->vmode == VM_PAIRS ? "PAIRS" : "ONE", p->attack, p->decay, p->squelch, p->lp, p->reso, p->hp, p->drive, p->lofi, p->lofitype, p->comp, p->dyn);
    fprintf(stderr, "  REVERB %s decay %d tone %d vel %d sends %d %d %d %d  ECHO %s %s feedback %d vel %d sends %d %d %d %d\n", REVERB_NAME[spc_get(p, SPC_RTYPE)], spc_get(p, SPC_RDEC), spc_get(p, SPC_RTONE), spc_get(p, SPC_RVEL),
            p->s[0].rsend, p->s[1].rsend, p->s[2].rsend, p->s[3].rsend, ECHO_NAME[spc_get(p, SPC_ETYPE)], ETIME_NAME[spc_get(p, SPC_ETIME)], spc_get(p, SPC_EREP), spc_get(p, SPC_EVEL), p->s[0].esend, p->s[1].esend, p->s[2].esend, p->s[3].esend);
    for (int i = 0; i < NCAB; i++) if (pcab_c(p, i)->on) { char d[16]; dst_text(pcab_c(p, i)->to, d); fprintf(stderr, "  cable %s -> %s %d\n", FROM_NAME[pcab_c(p, i)->from % NFROM], d, pcab_c(p, i)->amt); }
    for (int i = 0; i < NLFO; i++) { char d[16]; dst_text(p->l[i].to, d); fprintf(stderr, "  LFO %d %s %s -> %s %d\n", i + 1, LSHAPE_NAME[p->l[i].shape], LRATE_NAME[p->l[i].rate], d, p->l[i].depth); }
    if (p->ext[0] & EXT_WEB) { fprintf(stderr, "  WEB %s clock %s chance %d range %d root %d sweep %d lengths %d bursts %d forget %d\n", WEB_NAME[p->q[0].gen % NUM_WEBS], RATE_NAME[p->q[0].rate], p->q[0].density, p->q[0].range & 127, p->q[0].root, p->q[0].accent, p->q[0].slide, p->q[1].accent, p->q[1].slide); return; }
    for (int q = 0; q < NSEQ; q++) { const SeqP *s = &p->q[q]; char d[16]; dst_text(s->lane_to, d);
        fprintf(stderr, "  SEQ %d -> %s+%s %s len %d %s dens %d %s range %d root %d lane -> %s %d\n", q + 1, SRC_NAME[s->to[0]], SRC_NAME[s->to[1]], GEN_NAME[s->gen], s->len, RATE_NAME[s->rate], s->density,
                VOICING_NAME[s->voicing], seq_range(s->range, SCALES[p->scale % NUM_SCALES].n), s->root, d, s->lane_amt); }
}

static uint32_t kick_t[4096]; static uint8_t kick_p[4096]; static int nkick, kick_at;
static void load_kicks(const char *f)
{
    FILE *k = fopen(f, "r"); if (!k) return;
    unsigned t; int part;
    while (nkick < 4096 && fscanf(k, "%u %d", &t, &part) == 2) if (part <= 1) { kick_t[nkick] = t; kick_p[nkick++] = (uint8_t)part; }
    fclose(k);
}

static void run(Wav *w, double seconds)
{
    static float L[BLKN], R[BLKN];
    long blocks = (long)(seconds * 44100.0 / BLKN);
    for (long b = 0; b < blocks; b++) {
        while (kick_at < nkick && kick_t[kick_at] <= eng.tick + 24u) { engine_hear(&eng, kick_p[kick_at] ? 38 : 36, 110); kick_at++; }
        if (b == 1 && getenv("CLIP")) engine_clip(&eng, atoi(getenv("CLIP")) - 1);   /* (CLIP=1..16: that one after the first four bars) */
        engine_block_begin(&eng, ENGINE_SUB);
        engine_block_patch(&eng);
        engine_block_mix(&eng, L, R);
        engine_block_end(&eng);
        if (w) for (int i = 0; i < BLKN; i++) wav_put(w, L[i], R[i]);
        double t = (double)(b + 1) * BLKN / 44100.0;
        {   static int last = -1;                /* (CLIPS: each one's start told) */
            if (eng.clip != last) { last = eng.clip; fprintf(stderr, "  %5.1f s: clip %d %s\n", t, eng.clip + 1, CLIP_NAME[eng.clip & 15]); }
        }
        if (getenv("KEYLOG")) {                  /* (KEYLOG=1: the black keys the MATRIX presses, and when: bar.beat.sixteenth) */
            static unsigned was = 0; const unsigned m = eng.mx_now; char d[24];
            if (m != was) { const unsigned u = (unsigned)eng.tick; fprintf(stderr, "K %u %u.%u.%u", u, u / 384u + 1u, u / 96u % 4u + 1u, u / 24u % 4u + 1u); for (int k = 0; k < NKEYD; k++) if (m >> k & 1u) { dst_text(DST_KEY + k, d); fprintf(stderr, "  %s", d); } fputc(10, stderr); was = m; }
        }
        if (getenv("STOP") && eng.playing && t >= atof(getenv("STOP"))) { eng.playing = 0; engine_all_off(&eng); }
        if (getenv("LFOOFF") && t >= atof(getenv("LFOOFF"))) for (int i = 0; i < NLFO; i++) pt.l[i].depth = 0;   /* (the LFOs off from then: to see what they leave behind) */
        if (getenv("PART")) {                    /* (PART=env|lfo|edit|fx: that part re-dealt every 12 s, as its button + REC) */
            static int done = 0; int k = (int)(t / 12.0);
            if (k > done) { done = k; uint32_t sd = pt.seed * 2654435761u + (uint32_t)k * 7919u; const char *pw = getenv("PART");
                if (!strcmp(pw, "env")) patch_roll_env(&pt, sd); else if (!strcmp(pw, "lfo")) patch_roll_lfos(&pt, sd);
                else if (!strcmp(pw, "edit")) patch_roll_timbres(&pt, sd); else if (!strcmp(pw, "fx")) patch_roll_fx(&pt, sd);
                fprintf(stderr, "  %.1f s: %s re-dealt\n", t, pw); describe(&pt); } }
        if (getenv("SWEEP")) {                   /* (a knob turned steadily across the render) */
            char k[16]; int a, z;
            if (sscanf(getenv("SWEEP"), "%15[a-z],%d,%d", k, &a, &z) == 3) { uint8_t *f = field(&pt, k); if (f) *f = (uint8_t)(a + (double)(z - a) * t / seconds + 0.5); }
        }
    }
}

static void start(void)
{
    engine_init(&eng, &pt);
    eng.playing = 1; eng.sync_req = 1; eng.midi = 0;
    if (getenv("PU")) { eng.pu = atoi(getenv("PU")) % 100; eng.frz_lat = atoi(getenv("PU")) >= 100; eng.frz_under = atoi(getenv("PU")) >= 200; }   /* (PU=n: a black key held all the render: 9 OCTAVE DOWN...; 100 more: over a held FREEZE; 200: that under the music) */
    eng.clean = env_i("CLEAN", 0);
}

static void note_log(int s, uint32_t tick, int note, float vel, int tie, int flags)
{
    fprintf(stderr, "N %u %d %d %.2f %d %d\n", (unsigned)tick, s, note, (double)vel, tie, flags);
}

/* render mood: MOOD heard on every personality (v2.9: it faded unnoticed at v2.1): the share of 1.5-8 kHz with it at 0, 12
 * o'clock and 100, (the mean of four rolls: at least 1.8 dB down to the left and up to the right, through a gentle
 * filter: v2.1 to v2.8 gave 0.3 to 1.3) */
static int mood_check(void)
{
    static float L[BLKN], R[BLKN]; int bad = 0;
    for (int ps = 0; ps < NUM_PERS; ps++) {
        double sh[3] = { 0, 0, 0 };
        for (int k = 0; k < 12; k++) {
            static const uint32_t SD[4] = { 22, 31, 47, 58 }; const int m = k % 3;
            patch_default(&pt); pt.pers = (uint8_t)ps; patch_roll(&pt, SD[k / 3], 1); pt.activity = 50; pt.mood = (uint8_t)(50 * m);
            engine_init(&eng, &pt); eng.playing = 1; eng.sync_req = 1; eng.midi = 0;
            float lo = 0, hi = 0; double eh = 0, ea = 0;
            for (long b = 0; b < 20L * 44100 / BLKN; b++) {
                engine_block_begin(&eng, ENGINE_SUB); engine_block_patch(&eng); engine_block_mix(&eng, L, R); engine_block_end(&eng);
                for (int i = 0; i < BLKN; i++) { const float x = 0.5f * (L[i] + R[i]); lo += 0.193f * (x - lo); hi += 0.68f * (x - hi); const float h = hi - lo; if (b > 700) { eh += (double)(h * h); ea += (double)(x * x); } }
            }
            sh[m] += 10.0 * log10((eh + 1e-12) / (ea + 1e-12)) / 4.0;
        }
        const double l = sh[0] - sh[1], r = sh[2] - sh[1]; const int no = l > -1.8 || r < 1.8; bad |= no;
        printf("%s MOOD on %s: left %+.1f dB, right %+.1f dB of its top\n", no ? "FAIL" : "  ok", PERS_NAME[ps], l, r);
    }
    return bad;
}

int main(int argc, char **argv)
{
    if (getenv("NOTELOG")) engine_note_hook = note_log;
    if (getenv("CAP")) patch_cab_max = atoi(getenv("CAP"));
    if (getenv("TEMPER")) patch_temper_force = atoi(getenv("TEMPER"));   /* (0 TAME, 1 ALIVE, 2 FERAL: a roll made so) */   /* (the cables' greatest dealt AMOUNT) */
    if (getenv("STAC")) patch_stac = atoi(getenv("STAC"));   /* (STAC=0: FIZZ as v3.2 dealt it) */
    if (getenv("FREE")) patch_4x4 = 0;           /* (FREE=1: rolls without 4X4, as before v3.2) */
    if (getenv("NEW")) patch_new = atoi(getenv("NEW"));   /* (v2.1: the personalities remade, a bit each; 0 the old) */
    if (getenv("RAW")) { extern int engine_raw; engine_raw = 1; }   /* (RAW=1: the leveller off, for measuring levels) */
    dsp_init();
    if (argc < 2) { fprintf(stderr, "render SEED|default|types|bench ...\n"); return 1; }
    if (getenv("KICKS")) load_kicks(getenv("KICKS"));
    Wav w;
    if (!strcmp(argv[1], "mood")) return mood_check();
    if (!strcmp(argv[1], "types")) {             /* each type alone: A only, a simple pattern, every other source silent */
        if (argc < 3 || !wav_open(&w, argv[2])) return 1;
        extern int engine_raw; engine_raw = 1;
        for (int t = env_i("TFROM", 0); t < NUM_TYPES; t++) {   /* (TFROM=, TSECS=, TVCA= 2 a drone, SHAPE=: to hear some held) */
            patch_default(&pt); pt.tempo = 80; pt.activity = 50;
            for (int i = 0; i < NCAB; i++) pcab(&pt, i)->on = 0;
            for (int i = 0; i < NLFO; i++) pt.l[i].depth = 0;
            for (int s = 0; s < NSRC; s++) pt.s[s].level = 0;
            SrcP *a = &pt.s[0]; a->type = (uint8_t)t; a->level = 80; a->shape = (uint8_t)env_i("SHAPE", 50); a->ent = 0; a->octave = 0; a->ratio = 0; a->glide = 0;
            pt.lp = 100; pt.reso = 0; pt.hp = 0; pt.squelch = 0; pt.vca = (uint8_t)env_i("TVCA", V_ENV); pt.attack = 2; pt.decay = 45; pt.drive = 0; pt.lofi = 0; pt.comp = 0;
            pt.q[0].to[0] = 0; pt.q[0].to[1] = 1; pt.q[1].to[0] = 2; pt.q[1].to[1] = 3; pt.drift = 0;
            pt.q[0].gen = G_ARP; pt.q[0].len = 8; pt.q[0].rate = R_8; pt.q[0].voicing = VO_UNISON; pt.q[0].lane_amt = 0;
            pt.q[1].lane_amt = 0;
            start(); eng.mute[1] = eng.mute[2] = eng.mute[3] = 1;   /* (A's notes alone open the envelope) */
            double ss0 = w.ss; long f0 = w.frames;
            run(&w, (double)env_i("TSECS", 3));
            fprintf(stderr, "  %-7s rms %.3f\n", TYPE_NAME[t], sqrt((w.ss - ss0) / (double)((w.frames - f0) * 2)));
        }
        wav_close(&w, argv[2]);
        return 0;
    }
    if (!strcmp(argv[1], "entsweep")) {          /* (v1.7) ENTROPY 0 to 100 on one type, A alone: entsweep TYPE SECS out.wav */
        if (argc < 5 || !wav_open(&w, argv[4])) return 1;
        int t = atoi(argv[2]) % NUM_TYPES; double secs = atof(argv[3]);
        patch_default(&pt); pt.tempo = 80; pt.activity = 50;
        for (int i = 0; i < NCAB; i++) pcab(&pt, i)->on = 0;
        for (int i = 0; i < NLFO; i++) pt.l[i].depth = 0;
        for (int s = 0; s < NSRC; s++) pt.s[s].level = 0;
        SrcP *a = &pt.s[0]; a->type = (uint8_t)t; a->level = 80; a->shape = (uint8_t)env_i("SHAPE", 30); a->ent = 0; a->octave = (int8_t)env_i("OCT", 0); a->ratio = 0; a->glide = 0;
        pt.lp = 100; pt.reso = 0; pt.hp = 0; pt.squelch = 0; pt.vca = V_ENV; pt.attack = 2; pt.decay = 55; pt.drive = 0; pt.lofi = 0; pt.comp = 0;
        pt.q[0].to[0] = 0; pt.q[0].to[1] = 1; pt.q[1].to[0] = 2; pt.q[1].to[1] = 3; pt.drift = 0;
        pt.q[0].gen = G_ARP; pt.q[0].len = 8; pt.q[0].rate = R_8; pt.q[0].voicing = VO_UNISON; pt.q[0].lane_amt = 0; pt.q[1].lane_amt = 0;
        start(); eng.mute[1] = eng.mute[2] = eng.mute[3] = 1;
        if (getenv("STEPS")) {                   /* (STEPS=1: one held note, ENTROPY 0, 25, 50, 75, 100, each secs/5) */
            pt.vca = V_DRONE; pt.q[0].gen = G_EUCLID; pt.q[0].density = 0; pt.q[0].len = 16;
            for (int k = 0; k <= 4; k++) { a->ent = (uint8_t)(k * 25); run(&w, secs / 5.0); }
        } else if (getenv("SMOOTH")) {           /* (SMOOTH=1: one held note, ENTROPY swept 0 to 100 and back, a step every 10 ms) */
            pt.vca = V_DRONE; pt.q[0].gen = G_EUCLID; pt.q[0].density = 0; pt.q[0].len = 16;
            int n = (int)(secs * 100.0);
            for (int k = 0; k < n; k++) { double u = (double)k / (double)n; a->ent = (uint8_t)(100.0 * (u < 0.5 ? u * 2.0 : 2.0 - u * 2.0) + 0.5); run(&w, 0.01); }
        } else for (int k = 0; k <= 20; k++) { a->ent = (uint8_t)(k * 5); run(&w, secs / 21.0); }
        wav_close(&w, argv[4]);
        return 0;
    }
    if (!strcmp(argv[1], "bench")) {            /* the cost: rolls at their busiest (six cables, CHAOS, every ghost) */
        double secs = argc > 2 ? atof(argv[2]) : 10.0;
        patch_default(&pt); pt.pers = PERS_FIZZ; pt.tangle = 100;   /* (the heaviest: FIZZ, every cable at twice) */
        clock_t t0 = clock(); double total = 0;
        for (int k = 0; k < 8; k++) {
            patch_roll(&pt, 1000u + (uint32_t)k * 7919u, 1);
            pt.activity = 100; pt.chaos = 60; pt.tangle = 100; pt.flow = 100; pt.drift = 100;
            start(); run(0, secs / 8.0); total += secs / 8.0;
        }
        double cpu = (double)(clock() - t0) / CLOCKS_PER_SEC;
        fprintf(stderr, "bench: %.1f s of sound in %.2f s (%.1f%% of real time on this computer)\n", total, cpu, 100.0 * cpu / total);
        return 0;
    }
    if (argc < 4 || !wav_open(&w, argv[3])) return 1;
    patch_default(&pt);
    if (strcmp(argv[1], "default")) {
        uint32_t seed = (uint32_t)strtoul(argv[1], 0, 0);
        pt.pers = (uint8_t)(env_i("PERS", 0) % NUM_PERS); patch_web_force = env_i("WEB", -1);   /* (WEB=0..9: DIMENSIONS' or ENTITY's kind) */
        if (getenv("KEYREC")) patch_keys = atoi(getenv("KEYREC"));   /* (KEYREC=1: KEYS IN REC on) */
        patch_roll(&pt, seed, 1);
        pt.tempo = (uint8_t)(PERS_TEMPO[pt.pers] - 40);
        if (getenv("STYLE")) patch_style(&pt, seed, atoi(getenv("STYLE")));   /* (STYLE=0..5: the v1.5 trial recipes) */
        if (getenv("ROLL")) {
            uint32_t s2 = (uint32_t)env_i("SEED2", 7);
            if (!strcmp(getenv("ROLL"), "patterns")) patch_roll_patterns(&pt, s2);
            else if (!strcmp(getenv("ROLL"), "instrument")) patch_roll_instrument(&pt, s2);
            else patch_roll_cables(&pt, s2);
        }
    }
    apply_env(&pt);
    if (getenv("SOLO")) for (int s = 0; s < NSRC; s++) if (s != atoi(getenv("SOLO"))) pt.s[s].level = 0;   /* (one source heard) */
    describe(&pt);
    start();
    run(&w, atof(argv[2]));
    wav_close(&w, argv[3]);
    fprintf(stderr, "  notes: A %d B %d C %d D %d; EVOLVE's rewrites %u\n", eng.events[0], eng.events[1], eng.events[2], eng.events[3], eng.mutated);
    return 0;
}
