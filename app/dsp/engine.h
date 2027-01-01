/* SPDX-License-Identifier: MPL-2.0 */
/* Bubble Gardens: the engine. Four sources run together a sample at a time, each reading the others' last sample
 * through the cables (so any source can modulate any other, itself included, and loops feed back a sample late); three
 * LFOs and the two sequencers' lanes moving them at the control rate; the two sequencers dealing notes from a clock of
 * 96 ticks a beat (as Expectation Reality's, so their polymeters stay locked to it for hours); the mixer and the
 * output's effects (fx.c); Expectation Reality heard (its kick ducks the garden, its snare pokes it). Plain C, no hardware calls: the
 * FM-1, the host simulator and tools/render. */
#ifndef BG_ENGINE_H
#define BG_ENGINE_H

#include "patch.h"

#define ENGINE_SUB 8                     /* control steps an app block holds (fm1-base's 256 samples) */
#define BLKN (ENGINE_SUB * BLK)
#define BAR (TPB * 4)
#define KS_MAX 1024                      /* a STRING's longest line: 43 Hz */
#define EVQ 48                           /* notes waiting for their moment */
#define UI_Q 64

/* the white keys' punch-ins, bottom to top */
enum { PU_NONE, PU_HPF, PU_REVERB, PU_CABLES, PU_FREEZE, PU_STUTTER, PU_RATCHET, PU_HALF, PU_DOUBLE, PU_OCTDN,
       PU_OCTUP, PU_SCATTER, PU_REVERSE, PU_LFOS, PU_LANES, PU_ECHO, PU_LPF, PU_SLIDE, PU_SCATST, PU_DRONE, NUM_PU };   /* (v2.10, the owner's: REVERB, ECHO,
                                                  * CABLES, LFOS and LANES: everything of that kind at full while held (pu_x); SCATST a
                                                  * SCATTER that stutters) */
enum { PX_REVERB, PX_ECHO, PX_CABLES, PX_LFOS, PX_LANES, NPX };
extern const char *const PU_NAME[NUM_PU];

typedef struct { uint32_t tick; float sub; uint8_t src, vel, flags; int8_t deg; uint16_t gate; int8_t qv; uint8_t q; } Ev;   /* (q: its
                                                  * sequencer, 255 a key's) */   /* qv: its
                                                  * sequencer's melody, -100..100 (a SEQ 1 / SEQ 2 source), with EF_Q1 << q */
#define EF_Q1 0x40   /* a note: gate in
                                                  * ticks; flags: SF_SLIDE */
#define WAVE_N 64
typedef struct { uint8_t src, note, vel; } UiNote;   /* the screen's: a note played */

typedef struct {
    /* the control values: this sub-block's start, and each sample's step to the next's */
    float inc, inc_d, shp, shp_d, gl, gl_d, gr, gr_d, ent, ent_d;
    float ent_s, ent_j, ent_dc, ent_w, eb_g, eb_o, eb_so, eb_nk, ent_hv; int ent_hc; uint32_t ent_r;   /* (ent_hv, ent_hc: disorder's held
                                                  * sample and how long it's held) */   /* (eb_: the bend's, worked out once a control
                                                  * step) */   /* (ENTROPY: its pitch's wander, the bend's offset followed out, how much
                                                  * of that is taken out; its own dice) */
    /* its state */
    float ph, ph2, last, last2, fb, sw, hold, hcnt;
    float r1lp, r1bp, r2lp, r2bp, exc;
    uint32_t noise;
    int16_t ks[KS_MAX]; int ks_len, ks_pos; float ks_frac, ks_lp, ks_gl, bw;
    float sc_y[16], sc_yo[16], sc_v[16], sc_t, sc_in, sc_dc;   /* SCANNED: the masses now and a block ago, their speeds */
    float md_lp[4], md_bp[4], md_r[4];   /* MODAL: four resonances, their ratios to the note */
    float lz[3];                         /* CHAOS: its Lorenz attractor */
    float gp[4], gw[4], gra[4], grs[5];  /* GRAINS: each grain's phase, window, ratio; the scale's ratios near the note */
    float rot;                           /* TERRAIN: the orbit's slow turn */
    uint8_t ws_q; uint32_t ws_t0; float wsg, vgs, syd, agm;   /* (WAVE SEQ: the sequencer that played it last, when; its spotlight's
                                                  * gain; VECTOR's gain, smoothed; a SYNC cable's reset, eased) */
    float own; int own_on, own_att; uint32_t own_off;   /* (VOICES ONE: its own note's life, so it sounds only after its own
                                                  * notes, not under every note of the other sequencer's) */
    /* the note */
    float note, note_t;                  /* the pitch now and where it's going (MIDI, gliding) */
    int deg; float glide_k;              /* its scale degree (an LFO's stepped notes add to it) */
    float meter;
    float kr[4], kp[4], kenv, kt; int kstrike;   /* KEYS: its chord's four tones (ratios to the note, phases), struck and fading */
    float pan_r, pan_rt;                 /* PANNING's MOVE: its random place now, and where it's going (each note anew) */
    uint32_t wp;                         /* the screen's: a steady phase at its pitch, to catch one cycle of its wave */
    float rnd_shp, rnd_f; int rnd_deg;   /* the black keys': held till the next note */
    float vshp;                          /* DYNAMICS: its note's velocity in its SHAPE (harder: brighter, more complex) */
    float mute_g;                        /* muted: faded */
    uint8_t ty_on;                       /* (v3.4: the TYPE its numbers belong to: type_fresh) */
    float ty_g; uint8_t ty_w;            /* (v2.8: faded out while its TYPE, or the ALGO, waits to change: live_make) */
    float vn, rs, es, l_rvs, l_ecs;      /* SPACE: its last note's velocity; its sends now, and the wiring's on them */
    float l_semi, l_shp, l_amp, l_pan, l_lvl, l_ent; int l_deg;   /* the LFOs' and lanes' sum this control step */
    float sync_lfo;                      /* an LFO into its SYNC: its last value (a rising edge strikes it again) */
    Drift dp, dt;                        /* its pitch's wandering (CHAOS), its timbre's (DRIFT) */
    Drift dl, dn;                        /* DRIFT, the mixer: its level fading in and out, its place in the stereo */
    float ev_g, ev_t; int ev_q;          /* EVOLVE: its level in this section (0 out .. 1 as set), and where it's going (ev_q:
                                          * quickly) */
    float dcap;                          /* DRIFT: how far it may fade (the first heard half, the others nearly out), glided */
} Src;

typedef struct {
    Pattern pat; uint32_t sig;           /* the pattern, and what it was written from */
    uint32_t next_tick; int pos;         /* its next step: when, and where in the pattern */
    uint32_t eff_tps;                    /* (the step's length as last played: RATE, an LFO's on it, HALF / DOUBLE)*/
    uint32_t count;                      /* steps dealt since the start (HOCKET's turn) */
    int8_t shift;                        /* EVOLVE past 60: the pair wandering a degree or two (not kept) */
    float lane, lane_t;                  /* the lane: now (smoothed), the step's */
    uint32_t last_t; int last_i;         /* (the last step dealt: when; the last that played a note: where) */
    int last_deg; uint8_t thr;           /* the last note's degree; ACTIVITY's threshold */
    uint8_t poke;                        /* Expectation Reality's snare: the next note rolled */
    uint8_t cyc;                         /* CYCLE's turn */
} SeqS;

/* a voice: an envelope, a FILTER ENV and the filter (low-pass, high-pass, stereo), its own notes' (VOICES: one for all four,
 * or one for each sequencer's pair, all set by the same knobs) */
typedef struct {
    float env, vel, vel_t; int stage;    /* (stage: 0 rest, 1 attack, 2 decay or held, 3 release); its velocity, glided */
    float fenv, fkey; int fstage;        /* FILTER ENV (fkey: the note's push) */
    uint8_t acc, slide_next;             /* its note accented; the last note a SLIDE (the next ties on, gliding) */
    uint32_t off_tick; int off_on;       /* its gate's end */
    uint32_t on_tick; int on_set, on_tie;   /* its last note's start (notes starting together are one note) */
    float lpf, lpf_d, hpf, hpf_d, sq;    /* its cutoffs (following its own notes), its SQUELCH */
    float lad[2][4], hlp[2], hbp[2];   /* the LOW PASS (a four-pole ladder, each side), the HIGH PASS */
    float lG, linv;                      /* (the ladder's coefficients, worked out every 8 samples and glided between) */
} Voice;

/* (v2.3) the output's effects run from RAM on the device, out of the way of the one instruction cache both cores share
 * (32 KB): the first core's oscillators have it to themselves. Called through PLAT_FAR (plat.h); it calls nothing that isn't
 * with it */
#ifdef PLAT_HOST
#define FX_RAM
#else
#define FX_RAM __attribute__((section(".c1_text")))
#endif
/* what the second core needs of a control step to filter and mix the voices (v2.5; vmix.h): each value at the step's end
 * (gt, ev, own: at each eighth sample), glided to from the last */
#define FZ_N 53248                       /* (FREEZE's memory of what's sounding: 2.4 s at half the rate) */
typedef struct {
    float gt[NSRC][2 * (BLK / 8)];       /* a voice's LOW PASS */
    float ev[NSRC][BLK / 8], own[NSRC][BLK / 8];   /* a voice's envelope and velocity; an oscillator's own life (VOICES ONE) */
    float gl[NSRC], gr[NSRC], rs[NSRC], es[NSRC], ho[NSRC];   /* an oscillator's level each side; a voice's sends, its HIGH PASS */
    float ow, hw, lk, lcomp;             /* how far the LOW PASS is out, the HIGH PASS in; the ladder's feedback and level */
    float hit;                           /* (v3.1) a note begun in it, how hard (0 none): what pumps a FREEZE the music's silent under */
    uint8_t nv, live, heard, fz, own_on, cut, grp[NSRC];   /* (live: a bit a voice; heard, fz: a bit an oscillator; cut: a cable
                                          * into the HIGH PASS, in vcuth) */
} VStep;
extern VStep vsteps[2][ENGINE_SUB];
extern float vcuth[2][BLKN];
extern int16_t fz_buf[FZ_N];
extern volatile int fz_w;
/* THE FREEZE (v3.0, v3.1; drone.h): what's sounding held by sixty-four sines */
#define DR_P 64
#define DR_N 8192                        /* (what it listens to: 0.37 s at half the rate) */
#define DR_FFT 2048
#define DR_LOG 10
#define DR_READY 14
#define DR_U 32                          /* (how many play under the music) */
typedef struct {
    float c[DR_P], s[DR_P], kc[DR_P], ks[DR_P], al[DR_P], ar[DR_P], dl[DR_P], dr[DR_P];   /* (the sines: where each is, its step, its level each side) */
    float a[DR_P], f[DR_P], ph[DR_P], hz[DR_P], lx[DR_P], nz[DR_P], bb[DR_P], bt[DR_P]; int16_t k[DR_P];   /* (each partial's level and pitch, its slow swell, its octave, its noise) */
    float wet, dry, sr, se, o[2], rms, age, grow, sp, sc, dn, dp, dc, lv;
    float br, bs, am, gt, g0, gs[ENGINE_SUB], clk, hop, oct, hp, lp, sf, sl, fa, pg, rg, rel, lvl, dep; uint32_t slot;   /* (the other black keys on it: drone_keys) */
    int n, nn, hush; volatile int st, w; uint32_t rnd;
    uint8_t key, want, on, quick, idle, under, ghost, few; volatile uint8_t mute;   /* (mute: the voices out for a moment, VOICES changing) */
} Drone;
extern Drone dr; extern int16_t dr_ring[DR_N];
/* THE WEB (v2.9; web.h): what's patched (made from the seed), and its modules' state */
enum { CV_NONE, CV_L0, CV_L1, CV_L2, CV_L3, CV_DA, CV_DB, CV_MEM, CV_M3, CV_M5, CV_ST, CV_OSC, CV_B2, CV_SLOW, CV_R0, CV_R1, CV_R2, CV_R3, CV_CQ, NWV };   /* voltages, 0..1: the
                                                  * LFOs, the register's two readings, the loop's step (and three and five on), the
                                                  * divisions' staircase, an oscillator's own wave sampled, a bit, a very slow LFO, each
                                                  * voice's held at its note, (CQ) each cable's own held */
enum { WG_ON, WG_D2, WG_D3, WG_D4, WG_D5, WG_D7, WG_D8, WG_P3, WG_P4, WG_P5, WG_P7, WG_L0, WG_L1, WG_L2, WG_L10, WG_SLOW, WG_B0, WG_B1, WG_B2, WG_B3, WG_B4, WG_B5, WG_B6,
       WG_COIN, WG_NK, NWG, WG_R0 = 32, WG_R1, WG_R2, WG_R3 };   /* gates: the clock's divisions (square), its every third, fourth, fifth, seventh (a
                                                  * pulse), the LFOs compared, the register's bits, the coin, off the kick; (R: RIPPED's own) */
enum { WT_NONE, WT_CK, WT_HALF, WT_DOT, WT_O1, WT_O2, WT_C0, WT_C1, WT_C2, WT_E0, WT_E1, WT_E2, WT_E3, WT_CHAIN };   /* what strikes a voice */
enum { WO_AND, WO_XOR, WO_NOT, WO_OR };          /* two gates into one */
typedef struct {
    uint8_t tk, a, b, c, op, edge, odds, pcv, vcv, dcv, lcv, hcv, ncv, ta, tb, fol, jit, near_, bn, bgap, bk, blipt, gate, slide;
    int8_t span, off, dlo, dsp, blip, llo, lsp, hsp, nsp, esw;   /* (pitch: degrees, or semitones with no scale; lengths and the filter: tenths of an
                                                  * octave; blip: semitones it drops in from; esw: its envelope into its pitch) */
} WVoice;
typedef struct { uint8_t cv, lo, sp, env, gate, storm; } WCable;   /* (depth: fiftieths) */
typedef struct { float hz, xd; uint8_t xm, sine; } WLfo;
typedef struct { int8_t left, deg, st; float wait, gap, k, vel, dec; } WBurst;
typedef struct { float semi[NSRC], lp[NSRC], shp[NSRC], pan[NSRC], es[NSRC], lvl[NSRC], hot; } WStep;   /* (a step of what comes out of it) */
typedef struct {
    WVoice v[NSRC]; WCable c[NCAB]; WLfo l[4]; float slow_hz, ohz[2]; uint8_t st_w[5], tap[2][3], loop, regdiv, ratch; uint32_t muts, sig;
    uint32_t start, n, h, ck, was, sec, r, reg; uint16_t t2; uint8_t at, coin, nk, last, mode, gap, lg[NSRC], ty[NSRC]; int8_t left, ldeg[NSRC];
    uint32_t late, sec4; uint8_t bars, forgot, low;   /* (4X4: triggers waiting for their sixteenth; which time round; how many bars it is; how much of the
                                                  * loop has been written over; the low voice waiting for the off-beat) */
    float lph[4], sph, oph[2], fx, to, hold, hot, wild, wild2, range, quiet, mem[8], r_[NSRC], rq[NCAB], cv[NWV], cs[NWV], bl[NSRC], pg[NSRC], wait[NSRC], fake[NSRC], lvel[NSRC], ldec[NSRC];
    WBurst b[3];
    float jsemi[NSRC], jlp[NSRC], jshp[NSRC], jpan[NSRC], jes[NSRC], jlvl[NSRC], jdec[NSRC], jcab[NCAB];   /* what comes out of it */
    float at_fr; WStep st[ENGINE_SUB];   /* (v3.0: a block's steps, worked out together: web_ahead) */
} Web;
typedef struct Engine Engine;
struct Engine {
    Patch *p;                            /* the settings as they play (v2.8): live, made anew each block from the app's (base; EVOLVE
                                          * counts up its muts) with the playing clip's locks (0 none) over them */
    Patch *base, live; Locks *locks, pend_lk;   /* (pend_lk: the waiting patch's) */
    Src S[NSRC];
    SeqS Q[NSEQ];
    Ev q[EVQ]; int nq;
    /* the clock */
    uint32_t tick; float frac, rate, bpm, ext_bpm, beat;
    volatile float beat_adj;             /* following a clock: how far our beat is off the leader's */
    volatile uint32_t sync_tick;         /* (where a Start begins: 0, or the leader's place, started by hand while it runs) */
    volatile int sync_req;               /* a Start: the top of the bar, both sequencers from their first steps */
    int playing;
    uint32_t clk_tick, last_bar;
    /* a patch waiting for the phrase's end (REC and its kinds, a saved patch, history, while it plays) */
    Patch pend; uint32_t pend_at; volatile uint8_t pend_on, pend_carry; volatile uint32_t swaps;
    Rng rng;
    /* the LFOs */
    uint32_t qtrig[NSEQ], ntrig, lt_seen[NLFO]; float lt_beat[NLFO];   /* (RESTART: the notes counted, where each LFO began)
                                                  */
    uint32_t fn_seen[NLFO]; float fn_v[NLFO]; uint8_t fn_st[NLFO];   /* FUNC's and SLEW's: each sequencer's notes
                                                  * counted, each LFO's rise and fall */
    float lph[NLFO], lval[NLFO], lrnd[NLFO], lrnd_t[NLFO], beat0;   /* (beat0: the block's first beat, for the tied ones) */
    /* this block's sound: the dry mix, the sends (written now), the effects' returns (from the last block's sends) */
    struct { int rtype, etype; float rdec, rtone, time_s, rep, trl, ect; int held; } spk;   /* (SPACE's settings, worked out before its core starts) */
    float raw[2][NSRC][BLKN + 2]; int dcur;   /* the four oscillators' own samples (v2.5), two blocks', the patch writing one
                                          * (the first core) while the filters, the mix and the effects take the other (the
                                          * second), a block behind; [0], [1] the two samples before the block */
    int nblk;
    /* the output's effects: TONE, DRIVE, LO-FI, COMP (each gliding), their state */
    float drv_v, lofi_v, cmp_v, lf_cnt, lf_h[2], cmp_env, cmp_g;
    float dty_v, lty_v, cty_v;           /* the effects' characters, glided (DRIVE TYPE, LO-FI TYPE, COMP TYPE) */
#define TAPE_N 256
    float tp_buf[2][TAPE_N]; int tp_w;   /* LO-FI's tape: a short line, read wobbling (wow and flutter) */
    float tp_amt, tp_wow, tp_flut, tp_d;
    float ds_a, fd_a, ds_z[2], fd_z[2], ds_x[2], fd_x[2], df_env;   /* (v1.7: LO-FI's DISTORTION and FOLD: their amounts last control step,
                                          * their tone filters, the last input (for the half-sample between)) */
    float tp_lp[2];
    float dc_x[2], dc_y[2];              /* the DC blocker, before LOW CUT (which can be OFF) */
    float dr_lp[2];                      /* DRIVE TYPE's tone (TAPE's dulled top, TUBE's warmth) */
    float dr_in, dr_out, dr_mk;          /* COMP's shaper's level match: what goes in and comes out (mean squares, ~0.3 s) */
#define CH_N 1024
    float ch_buf[2][CH_N]; int ch_w;     /* CHORUS: a line of ~23 ms a side */
    float ch_ph, ch_ph2, ch_rnd, ch_rt, ch_drift, ch_d[2][3], ch_vw[3], ch_wet, ch_dg; uint32_t ch_seed;
    float fs_x[2][8][2], fs_y[2][8][2], fs_dly[2], fs_ph, fs_hz, fs_mix;   /* the FREQUENCY SHIFTER (the FX core's) */   /* its LFOs, WARBLE's drift, each voice's delay now (samples),
                                          * its voices' weights (ENSEMBLE's three), its mix */
    float cmp_avg;                       /* (unused since v0.6: COMP's make-up is cm_*) */
    float cm_in, cm_out, cm_mk, cm_gr;   /* COMP's make-up: the stage's level in and out (mean squares, ~0.5 s), its gain;
                                          * the compressor's own gain, followed (the make-up's ceiling) */
    float tl_m[4], tl_elo, tl_ehi, tl_db, tl_md, tl_s[2];   /* the balance: the mix's 125-500 Hz and 1-4 kHz weighed, the mix tilted
                                          * round 700 Hz toward a pink balance (see engine_block_mix) */
    Svf lc[4]; float lc_hz;              /* LOW CUT: the garden kept off the kick's floor (24 dB: two stages a side) */
    float top[2];                        /* the top's gentle slope */
    float duck, duck_g;                  /* Expectation Reality's kick: its dip */
    float lev_ss, lev_g, lev_pk, lev_gc, lev_thin; /* the leveller: the loudness, its gain (and as last applied), the recent peak */
    float la[2][BLK], la_pk;             /* (the leveller's look ahead: the block before, waiting, and its peak) */
    /* the voice: one filter, one envelope */
    float att_k, dec_k, fatt_k, fdec_k;  /* the envelopes' rates (ENVELOPE's and FILTER ENV's, MOOD's), shared */
    Voice V[NSRC]; int nv, grp[NSRC];       /* the voices: one (VOICES ONE) or each sequencer's pair's (PAIRS); each oscillator's */
    float vv[NSEQ], vv_s[NSEQ];          /* each sequencer's last velocity, -1..1 (VEL 1, VEL 2), and slid */
    float qv[NSEQ], qv_s[NSEQ];          /* each sequencer's melody now (and slid), -1..1: SEQ 1, SEQ 2 as LFO shapes */
    float lpq, lk, lcomp; int lp_open, hp_on; float lp_ow, hp_w;   /* (lk: the ladder's feedback, RESO; lcomp its level
                                                  * made up) */   /* the filters' resonance and their fading in and out, shared */
    float l_lp, l_hp, l_reso, rnd_lp, l_dec, l_fdec, l_att, l_fatt, l_sq, l_width, l_tangle, l_gate[NSEQ], l_act[NSEQ];
    float fxa[10]; volatile float fx_add[9], l_shift;   /* (fx_add: CHORUS, LO-FI, COMP, SHIFT MIX, LO-FI TYPE) */
    float l_swing, l_rate[NSEQ], l_acc[NSEQ], l_vx, l_vy; uint32_t tk_now; uint8_t cur_q; float aix_s[NSRC], cfol[NCAB], arr_f, arr_b;   /* (the LFOs' on SWING, the RATEs, the ACCENTS) */
    /* (v3.4) the black keys pressed from the MATRIX (keys_mod), a bit each: worked out a sixteenth at a time (mx_t: which) as its notes are
     * dealt (mx_dl, and what the notes make of it: pu_deal), heard from the sixteenth itself (mx_now, in pu_eff); mx_fix those known ahead
     * (an LFO's in time, a lane's), mx_live those that follow what's sounding, looked at again just after its notes have started */
    uint32_t mx_t; volatile uint16_t mx_now; uint16_t mx_dl, mx_fix, mx_live; uint8_t mx_st; int pu_deal; float mx_lo[NLFO + NSEQ + NCAB], mx_hi[NLFO + NSEQ + NCAB], mx_v[NLFO + NSEQ + NCAB]; uint8_t mx_n[NLFO + NSEQ + NCAB];   /* (how far each
                                                  * of those has been going lately, so its top is its own; its last value, how long it's stayed there) */
    int pu_auto, pu_eff, brk_beat; float brk_left;   /* BREAKS: an effect thrown in by itself; pu_eff the one in play */
      /* (the LFOs' on the CHORUS's and LO-FI's amounts and the SHIFT's Hz;
                                                  * gathered in fxa, handed to the FX core once whole) */
    Drift df, dres, ddec, dfdec;  /* the LFOs', lanes' and DRIFT's on the cutoffs and resonance */
    Drift dfx[3]; float fx_dr[3];        /* DRIFT: the effects' amounts (DRIVE, LO-FI, COMP) morphing (1: as set), for the
                                          * effects' core */
    int ev_sec;                          /* EVOLVE: the two-bar section it last looked at */
    float lfo_now[NLFO];                 /* (the screen's) */
    Drift cw[NCAB];                      /* DRIFT: each cable's depth wandering */
    /* Expectation Reality heard */
    uint32_t er_notes; float er_act; volatile uint32_t er_kick, er_snare, er_kick_seen, er_snare_seen; volatile float er_kick_vel;
    /* MIDI out */
    void (*midi)(uint32_t pkt);
    uint8_t midi_on, midi_ch, midi_clock;
    uint8_t mo_note[4]; int mo_left[4];  /* each channel's note sounding, blocks until its note-off */
    /* the keys: punch-ins, randomisers, mutes (the UI's) */
    volatile int pu_want; volatile float pu_press; int pu; float pu_mix, pu_lp, pu_hp, pu_x[NPX], pu_xc;   /* (pu: the black key held: a
                                                  * performance effect; pu_lp its LOW-PASS, glided) */
    volatile float pu_hpw, pu_lpw;
    /* CLEAR CHANGES (v3.1, the owner's, as an Elektron's reload): this patch and these locks put in place of what's playing, at the next block,
     * the sequencers and the clips running on; the tempo, LOW CUT, ARRANGE, TAKE TURNS and the CHAIN stay as they are */
    const Patch *back_p; const Locks *back_l; volatile uint8_t back_on;
    volatile float frz_pump, frz_lvl, frz_life;   /* (FREEZE's page: how hard the music ducks it and how loud it is under it, 0..1; how much it moves, 1 as made) */
    uint8_t eased_dr;                    /* (the guard: FREEZE's drone down to its sixteen strongest, before anything else goes) */
    float hit; uint32_t hit_t, hit_b; volatile uint8_t frz_ghost;   /* (a note begun this step, the beds' aside; and FREEZE's MODE PUMP: all stops, the silent notes pump it) */
    volatile uint8_t frz_under;          /* (and the music back over it: FREEZE latched for good, its key let go) */
    volatile uint8_t frz_lat;            /* FREEZE latched: it holds on under any other key held over it */
    /* TRAILS (v3.0, the owner's: "the reverb has no trails"): let go of REVERB or ECHO and what's in it rings on for seconds, however
     * short the patch's own DECAY or FEEDBACK, and fills up more while it's held ([0] the reverb, [1] the echo: 0..1, how much longer; how long still to hold it there) */
    float trl[2], trl_h[2]; uint8_t trl_on[2];
    /* HELD (v3.0): the leveller and the balance as they were when a black key went down, put back when it comes up: they'd have
     * followed what the key did, and left everything up to 7 dB down (or up) for seconds after it */
    struct { float ss, pk, g, db, elo, ehi, back, got, mx; uint32_t seed, of; uint8_t on, hand; } lh;
    volatile uint8_t rnd_bits[NSRC]; volatile float rnd_depth[NSRC];
    uint8_t mute[NSRC];
    /* CLIPS (v2.1, the owner's): sixteen parts of one track on the white keys, each the patterns anew (the same settings, a
     * seed of its own, busier or sparser, now and then a fourth up, twice or half as fast) and which oscillators play;
     * a clip picked starts when the playing one ends; ARRANGE (a v2.1 patch's) plays through them by itself */
    int clip, clip_next, clip_ord; uint32_t clip_t0, clip_seed, rn_r; uint8_t rn_on, rn_cut, rn_len, rn_fill; int8_t rn_next, rn_prev;   /* (rn_: ARRANGE
                                                  * RANDOM's: how many bars this one lasts, the one after it, a fill's own bars) */
    uint8_t cmute[NSRC];
    volatile int chain_at;               /* CHAIN: which of its clips is playing (-1: about to begin) */
    int8_t clip_root, clip_rate, rate_was; float clip_act; uint8_t clip_algo, clip_alone, lvl[NSRC]; int pu_was, first;   /* (lvl: each LEVEL as it plays) */
    uint8_t arr_latch, clip_var;                   /* (v2.1, the owner's: ARRANGE latched on from the keys, OCT+ held + a white key) */
    /* the FM-1's keys: notes played on the whole voice (a ring from the UI loop to the render: on, degree, velocity) */
    volatile uint32_t kq[16]; volatile uint32_t kq_w, kq_r; int keys_down;
    int frozen_pos[NSEQ];
    /* costs, the load guard */
    uint32_t (*clock)(void);
    float cost_patch, cost_fx;           /* (each part's last block, on the clock's 24 ticks a microsecond) */
    /* THE GUARD (v2.3): the load watched, each core's, as a part of the block's time (load[0] the oscillators', [1] the
     * effects'); held over 92 % for about an eighth of a second, something is faded out before the sound can break up: the REVERB
     * and ECHO when it's the effects', a held bed or the quietest oscillator when it's theirs; back when there's room */
    float load[2], g_wait, g_hold; uint8_t guard, cores, eased, eased_fx; float space_g;
    float gov; volatile uint32_t shed; uint32_t shed_seen;
    volatile int clean;                  /* USB AUDIO's OUTPUT CLEAN: the garden without the output's effects */
    float clean_g;
    /* the screen's */
    UiNote uiq[UI_Q]; volatile uint32_t uiq_head;
    float meter[NSRC], env_s[NSRC], cab_lvl[NCAB]; int events[NSRC];
    int8_t wave[NSRC][WAVE_N];           /* the screen's: one cycle of each oscillator's wave, as it sounds now */
    uint32_t mutated;
    Web W;
};

void engine_init(Engine *e, Patch *p);
extern void (*engine_note_hook)(int s, uint32_t tick, int note, float vel, int tie, int flags);
void engine_block_begin(Engine *e, int nsub);   /* the clock, the sequencers, the LFOs (one core) */
void engine_block_patch(Engine *e);             /* the four sources together, a sample at a time */
void engine_fx_init(void);              /* (fx.c: the effects' lines) */
void engine_fx_begin(Engine *e, int nsub);   /* (the REVERB's and the ECHO's sums for the block, while the second core's idle) */
void engine_block_mix(Engine *e, float *outL, float *outR) FX_RAM;   /* the output's effects, on the last block's voice (either
                                                  * core, beside engine_block_patch) */
void engine_block_end(Engine *e);               /* after both: the voice's two blocks swapped */
void engine_clip(Engine *e, int k);             /* a white key: clip k (0..15) next, when the playing one ends */
void engine_clip_arrange(Engine *e, int k, int on);   /* OCT+ held + a white key: ARRANGE latched on from clip k; a key alone: off */
extern const char *const CLIP_NAME[16];
int engine_clip_after(const Engine *e);
int engine_clip_left(const Engine *e);       /* (ARRANGE RANDOM: the bars this one has left, this bar too; 0 otherwise) */
int engine_audible(const Engine *e);
void engine_chain(Engine *e, const uint8_t *k, int n);   /* clips to play in order, looping (n under 2: let go) */
int engine_chained(const Engine *e);
#define NCLIP 16
void engine_key(Engine *e, int on, int deg, int vel);   /* a key: the whole voice plays a scale degree (from the UI loop) */
void engine_all_off(Engine *e);
void engine_overload(Engine *e);
void engine_hear(Engine *e, int note, int vel);   /* a note from Expectation Reality (its NOTES OUT channel) */
float engine_seq_pos(const Engine *e, int q);   /* where a sequencer is in its pattern (the screen) */

#endif
