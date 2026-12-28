/* SPDX-License-Identifier: MPL-2.0 */
enum { A, B, C, D };
#define PMk K_PM
#define FMk K_FM
/* ---- 1 DIVIDERS: one clock, divided by 3, 4, 5 and 7, the divisions fighting through logic; pitches the divisions added up like a staircase */
static int w1[12], n1; static float ph1[6], cv1[4];
static void i1(void)
{
    base(116, 2, 10);                                      /* D, suspended */
    osc(A, T_SINE, 12, 0, 0, 74, 42, 14, 26);              /* the bleep */
    osc(B, T_BONGO, 46, 0, 0, 70, 66, 18, 14); p.s[B].var = 1;
    osc(C, T_SINE, 26, -2, 0, 78, 50, 4, 0);               /* the bloop */
    osc(D, T_SINE, 0, 0, 1, 0, 50, 0, 0);                  /* a hidden modulator, twice A's pitch */
    cable(D, A, PMk, 100); cable(A, B, PMk, 70); cable(B, C, FMk, 90); cable(A, D, PMk, 60); cable(C, A, FMk, 60);
    spc_set(&p, SPC_RTYPE, RV_SPRING); spc_set(&p, SPC_RDEC, 5); spc_set(&p, SPC_RTONE, 8); spc_set(&p, SPC_ETYPE, EC_PING); spc_set(&p, SPC_ETIME, 9); spc_set(&p, SPC_EREP, 6);
    p.lp = 54; p.squelch = 62; p.reso = 34; p.decay = 56; p.fdecay = 48;
}
static void s1(void)
{
    float L1 = tri(ramp(&ph1[0], 0.071f)), L2 = tri(ramp(&ph1[1], 0.113f)), L3 = sn(ramp(&ph1[2], 0.31f + 0.25f * L1));
    int fast = L2 > 0.72f && T > 16;                         /* a comparator on LFO 2: the clock doubled */
    int ck = clk(fast ? 0.125 : 0.25) < 0.5f;
    if (rise(&w1[0], ck)) n1 += 1;
    int d3 = n1 / 3 & 1, d4 = n1 / 2 & 1, d5 = n1 / 5 & 1, d7 = n1 / 7 & 1, d8 = n1 >> 3 & 1, d2 = n1 & 1;
    float in = ramp01(0, 1);
    /* A: divide by 3 against divide by 4 */
    int gA = (d3 ^ d4) && ck, gB = (d5 && !d4) && ck, gC = d7 ^ d8;
    int st = d3 * 2 + d4 * 3 + d5 * 1 + d7 * 4 + (L1 > 0 ? 2 : 0);
    if (rise(&w1[1], gA)) { int dg = st; float v = 0.62f + 0.3f * (d8 ? 1 : 0) * in; trig(A, dg, v, -0.9f + 1.5f * (0.5f + 0.5f * L3) + (d7 ? 0.6f : 0)); follow(D, dg); }
    if (T > 13 && rise(&w1[2], gB)) trig(B, 7 - st / 2 + (d3 ? 5 : 0), 0.55f + 0.3f * d7, -0.6f);
    if (T > 24 && rise(&w1[3], gC)) { trig(C, d3 ? 2 : 0, 0.9f, 0.9f); cv1[0] = 1; }
    cv1[0] *= expf(-DT / 0.028f); e.jsemi[C] = cv1[0] * 17;     /* the bloop: its pitch dropping in */
    float fm = ramp01(6, 14);
    e.jcab[0] = fm * (0.08f + 1.1f * (0.5f + 0.5f * L2)) * (0.25f + 0.75f * env(A));
    e.jcab[1] = ramp01(18, 26) * 1.0f * (0.5f + 0.5f * L3) * env(A);
    e.jcab[2] = ramp01(28, 36) * 0.9f * env(B);
    e.jcab[3] = ramp01(36, 46) * (0.5f + 0.5f * L1) * 1.1f * env(A);      /* A back into its own modulator: a loop */
    e.jcab[4] = ramp01(34, 42) * 0.7f * env(C) * (L3 > 0);
    e.jshp[B] = 0.25f * L2; e.jshp[A] = 0.15f + 0.15f * L3 * fm; e.jlp[A] = 0.9f * L2 * fm; e.jlp[B] = 0.6f * L1; e.jlp[C] = -0.7f;
    e.jes[A] = d7 && d8 ? 0.35f : 0; e.jpan[A] = 0.25f * L3; e.jpan[B] = -0.25f * L3;
}
/* ---- 2 CROSSTALK: two LFOs bending each other's speed, clocking a shift register (a Benjolin's); two oscillators in each other's PM and FM */
static int w2[12]; static float ph2[8], cv2[8]; static unsigned r2 = 0x9D;
static float dac(unsigned r, int a, int b, int c) { return (float)((r >> a & 1) + 2 * (r >> b & 1) + 4 * (r >> c & 1)) / 7.0f; }
static void i2(void)
{
    base(120, 0, 9);                                       /* C, hirajoshi */
    osc(A, T_SINE, 30, 0, 0, 72, 36, 16, 18); osc(B, T_FOLD, 22, -1, 0, 68, 64, 12, 16); osc(C, T_PING, 62, 1, 0, 62, 50, 30, 34); osc(D, T_SINE, 10, 0, 5, 0, 50, 0, 0);
    cable(A, B, PMk, 100); cable(B, A, PMk, 100); cable(D, A, FMk, 100); cable(D, B, K_RING, 100); cable(A, C, FMk, 80); cable(B, D, FMk, 100); cable(B, 0, 100 + DST_LP, 60);
    spc_set(&p, SPC_RTYPE, RV_ROOM); spc_set(&p, SPC_RDEC, 7); spc_set(&p, SPC_RTONE, 7); spc_set(&p, SPC_ETYPE, EC_TAPE); spc_set(&p, SPC_ETIME, 5); spc_set(&p, SPC_EREP, 8);
    p.lp = 54; p.squelch = 60; p.reso = 44; p.decay = 62; p.fdecay = 54;
}
static void s2(void)
{
    float pull = 0.25f + 0.75f * ramp01(8, 30), slow = sn(ramp(&ph2[4], 0.043f)), sl2 = tri(ramp(&ph2[5], 0.029f));
    float D1 = dac(r2, 0, 3, 5), D2 = dac(r2, 1, 4, 7);
    float o1 = tri(ph2[0]), o2 = tri(ph2[1]);
    ramp(&ph2[0], 3.1f * exp2f(pull * (1.5f * o2 + 1.6f * (D1 - 0.5f)) + 0.9f * slow));
    ramp(&ph2[1], 0.83f * exp2f(pull * (1.1f * o1 + 1.4f * (D2 - 0.5f)) + 1.1f * sl2));
    int k1 = o1 > 0, k2 = o2 > 0, cmp = o2 > o1;
    if (rise(&w2[0], k1)) {                                  /* the register steps: a bit in, from the two LFOs compared, against its own last */
        r2 = (r2 << 1 | (unsigned)(cmp ^ (int)(r2 >> 7 & 1))) & 0xFF; D1 = dac(r2, 0, 3, 5); D2 = dac(r2, 1, 4, 7);
        int hit = (r2 & 1) || (r2 & 0x18) == 0x10 || T < 5;
        if (hit) { int dg = (int)(D1 * 7.99f) - 1; trig(A, dg, 0.55f + 0.4f * D2, -1.6f + 3.4f * D2 * D2); cv2[0] = D1; if (r2 >> 2 & 1) follow(D, dg); }
        if (T > 22 && (r2 & 9) == 9) trig(C, 3 + (int)(D2 * 9), 0.5f + 0.4f * D1, -0.2f);
    }
    if (T > 10 && rise(&w2[1], k2)) { trig(B, (int)(D2 * 5.99f) - 2, 0.7f + 0.25f * D1, 0.3f + 2.0f * D1); cv2[1] = 1; }
    if (T > 34 && rise(&w2[2], cmp && (r2 >> 5 & 1))) trig(B, (int)(D1 * 5.99f), 0.5f, -1.4f);
    cv2[1] *= expf(-DT / 0.05f); slew(&cv2[2], D2, 0.02f); slew(&cv2[3], D1, 0.004f);
    float x = ramp01(14, 34);
    e.jcab[0] = x * (0.12f + 1.1f * cv2[2]) * (0.35f + 0.65f * env(A));
    e.jcab[1] = ramp01(4, 16) * (0.06f + 0.95f * cv2[3]) * (0.3f + 0.7f * env(B));
    e.jcab[2] = ramp01(24, 34) * 1.3f * cv2[2] * (o2 > 0.0f);
    e.jcab[3] = ramp01(38, 46) * (sl2 > 0.1f ? 0.9f : 0.0f) * 0.9f;
    e.jcab[4] = ramp01(24, 34) * 0.3f; e.jcab[5] = ramp01(34, 44) * 0.6f * cv2[3]; e.jcab[6] = ramp01(18, 30) * 0.4f * (0.5f + 0.5f * slow);
    e.jsemi[B] = 12 * cv2[1] * (D1 > 0.5f); e.jlp[A] = 1.7f * (cv2[3] - 0.4f); e.jlp[B] = 1.3f * o1 * x + 0.3f; e.jlp[C] = 1.5f;
    e.jshp[A] = 0.3f * cv2[2]; e.jshp[B] = 0.35f * cv2[3] * x; e.jpan[A] = 0.5f * (D2 - 0.5f); e.jpan[B] = -0.5f * (D1 - 0.5f); e.jes[A] = (r2 & 0x60) == 0x60 ? 0.4f : 0;
}
/* ---- 3 KRELL: no clock at all: each envelope, as it dies away, starts the next; its length, pitch and FM held from slow LFOs */
static int w3[8]; static float ph3[8], cv3[10], wait3[4]; static int deg3[4];
static void i3(void)
{
    base(90, 7, 6);                                        /* G, major pentatonic */
    osc(A, T_SINE, 6, 0, 0, 72, 34, 40, 34); osc(B, T_SINE, 12, 1, 0, 60, 66, 46, 40); osc(C, T_CZ, 34, -2, 0, 74, 50, 14, 6); osc(D, T_SINE, 0, 0, 2, 0, 50, 0, 0);
    cable(D, A, PMk, 120); cable(D, B, PMk, 100); cable(A, C, PMk, 80); cable(B, D, FMk, 80); cable(C, A, FMk, 50); cable(A, D, PMk, 60);
    spc_set(&p, SPC_RTYPE, RV_AMBIENT); spc_set(&p, SPC_RDEC, 10); spc_set(&p, SPC_RTONE, 7); spc_set(&p, SPC_ETYPE, EC_TAPE); spc_set(&p, SPC_ETIME, 10); spc_set(&p, SPC_EREP, 8);
    p.attack = 14; p.lp = 52; p.squelch = 52; p.reso = 22; p.decay = 78; p.fdecay = 70; p.drvtype = CH_ENSEMBLE; p.drive = 14; wait3[A] = 0.05f; wait3[B] = wait3[C] = -1;
}
static void fire3(int s, float L1, float L2, float L3)
{
    float r = rb();
    if (s == A) { deg3[A] = (int)floorf(3.5f + 4.5f * L1 + 2.2f * r); trig(A, deg3[A], 0.55f + 0.35f * rf(), -2.0f + 3.2f * (0.5f + 0.5f * L2) + 0.7f * r); follow(D, deg3[A] + (rf() < 0.25f ? 5 : 0)); cv3[4] = rf(); cv3[6] = 1; }
    else if (s == B) { deg3[B] = deg3[A] + (rf() < 0.5f ? 2 : rf() < 0.5f ? 4 : -1); trig(B, deg3[B], 0.4f + 0.4f * rf(), -1.6f + 2.6f * rf()); cv3[5] = rf(); }
    else { trig(C, (int)floorf(1.4f + 1.4f * L3), 0.8f, 0.9f + 0.9f * rf()); cv3[7] = 1; }
}
static void s3(void)
{
    float L1 = sn(ramp(&ph3[0], 0.083f)), L2 = tri(ramp(&ph3[1], 0.047f + 0.03f * L1)), L3 = sn(ramp(&ph3[2], 0.121f)), L4 = tri(ramp(&ph3[3], 0.37f + 0.3f * L2));
    for (int s = 0; s < 3; s++) if (wait3[s] >= 0) { wait3[s] -= DT; if (wait3[s] < 0) fire3(s, L1, L2, L3); }
    /* the envelopes' ends */
    if (rise(&w3[0], env(A) < 0.06f)) { if (T > 9) wait3[B] = 0.001f; else wait3[A] = 0.001f; }
    if (rise(&w3[1], env(B) < 0.06f) && T > 9) { if (T > 24 && L4 > -0.1f && env(C) < 0.1f) wait3[C] = 0.001f; wait3[A] = 0.03f + (L2 > 0.55f ? 0.6f * rf() : 0.0f); }
    if (T > 9 && rise(&w3[2], env(A) < 0.02f && env(B) < 0.02f && wait3[A] < 0 && wait3[B] < 0)) wait3[A] = 0.02f;      /* (never stuck) */
    slew(&cv3[0], cv3[4], 0.01f); slew(&cv3[1], cv3[5], 0.01f); cv3[6] *= expf(-DT / 0.018f); cv3[7] *= expf(-DT / 0.06f);
    float x = ramp01(5, 20);
    e.jcab[0] = x * (0.08f + 1.1f * cv3[0]) * env(A); e.jcab[1] = x * 0.9f * cv3[1] * env(B); e.jcab[2] = ramp01(26, 40) * 0.9f * env(A) * (0.5f + 0.5f * L3);
    e.jcab[3] = ramp01(30, 44) * 0.5f * (0.5f + 0.5f * L4); e.jcab[4] = ramp01(36, 48) * 0.4f * env(C); e.jcab[5] = ramp01(20, 36) * 0.9f * cv3[1];
    e.jsemi[A] = cv3[6] * 5; e.jsemi[C] = cv3[7] * 9; e.jlp[A] = 0.8f * L3; e.jlp[B] = 0.9f * L2 + 0.4f; e.jlp[C] = -0.5f + 0.7f * L4; e.jpan[A] = 0.3f * L4; e.jpan[B] = -0.35f * L1; e.jshp[C] = 0.3f * L4;
}
/* ---- 4 BURSTS: comparators on wandering LFOs throwing handfuls of notes, each a bouncing ball, into ringing filters and hard-synced, ring-modulated oscillators */
typedef struct { int left; float wait, gap, k, vel; int deg, st, s; float dec; } Burst;
static Burst b4[3]; static int w4[8]; static float ph4[8], cv4[8];
static void burst(int i, int s, int n, float gap, float k, int deg, int st, float vel, float dec) { Burst *q = &b4[i]; q->left = n; q->wait = 0; q->gap = gap; q->k = k; q->deg = deg; q->st = st; q->s = s; q->vel = vel; q->dec = dec; }
static void i4(void)
{
    base(138, 4, 5);                                       /* E, minor pentatonic */
    osc(A, T_PING, 55, 0, 0, 72, 30, 20, 18); osc(B, T_SINE, 34, 0, 0, 70, 68, 14, 20); osc(C, T_BONGO, 60, -1, 0, 76, 48, 8, 6); p.s[C].var = 3; osc(D, T_SINE, 20, -1, 1, 0, 50, 0, 0);
    cable(D, A, FMk, 100); cable(D, B, PMk, 120); cable(C, B, K_RING, 100); cable(B, D, PMk, 80); cable(A, C, PMk, 90); cable(D, B, K_SYNC, 100); cable(B, C, FMk, 80);
    spc_set(&p, SPC_RTYPE, RV_SPRING); spc_set(&p, SPC_RDEC, 8); spc_set(&p, SPC_RTONE, 9); spc_set(&p, SPC_ETYPE, EC_TAPE); spc_set(&p, SPC_ETIME, 4); spc_set(&p, SPC_EREP, 7);
    p.lp = 58; p.squelch = 58; p.reso = 38; p.decay = 52; p.fdecay = 46;
}
static void s4(void)
{
    float L1 = tri(ramp(&ph4[0], 0.42f + 0.3f * tri(ph4[1]))), L2 = tri(ramp(&ph4[1], 0.27f + 0.2f * sn(ph4[2]))), L3 = sn(ramp(&ph4[2], 0.061f)), L4 = sn(ramp(&ph4[3], 6.2f + 4 * L1));
    int ck = clk(0.25) < 0.5f, k = 0; if (rise(&w4[0], ck)) k = 1;
    if (T < 8 ? rise(&w4[1], L1 > 0) : rise(&w4[1], L1 > 0.1f + 0.4f * L3)) burst(0, A, 5 + (int)(6 * rf()), 0.17f + 0.08f * L2, 0.80f, (int)(3 + 4 * L2), L3 > 0 ? 1 : -1, 0.9f, 0.2f);
    if (T > 9 && rise(&w4[2], L2 > L1)) burst(1, B, 3 + (int)(9 * rf()), 0.045f + 0.05f * rf(), L3 > 0 ? 1.13f : 0.9f, (int)(6 - 5 * L1), L1 > 0 ? -1 : 2, 0.8f, -0.9f);
    if (T > 18 && k && (L1 > 0.35f || L2 < -0.55f) && rf() < 0.42f) { trig(C, (int)(2 + 2.9f * L2), 0.75f + 0.2f * rf(), 0.9f); cv4[0] = 1; }
    if (T > 30 && rise(&w4[3], L4 > 0 && L2 > 0.6f)) trig(B, 5 + (int)(4 * L1), 0.5f, -1.2f);
    for (int i = 0; i < 3; i++) { Burst *q = &b4[i]; if (q->left > 0 && (q->wait -= DT) <= 0) { trig(q->s, q->deg, q->vel, q->dec); if (q->s == B) follow(D, q->deg); cv4[1 + i] = 1; q->deg += q->st; if (q->deg > 14 || q->deg < -5) q->st = -q->st; q->vel = fmaxf(0.25f, q->vel * 0.93f); q->wait += q->gap; q->gap = clampf(q->gap * q->k, 0.018f, 0.4f); q->left--; } }
    cv4[0] *= expf(-DT / 0.035f); cv4[2] *= expf(-DT / 0.012f); float x = ramp01(4, 16);
    e.jcab[0] = x * 0.7f * (0.5f + 0.5f * L3) * (L2 > 0 ? 1 : 0.15f); e.jcab[1] = ramp01(9, 20) * (0.2f + 1.3f * (0.5f + 0.5f * L2)) * (0.2f + 0.8f * env(B)); e.jcab[2] = ramp01(24, 34) * (L1 > 0.2f ? 0.85f : 0.1f);
    e.jcab[3] = ramp01(28, 40) * 0.9f * (0.5f + 0.5f * L1); e.jcab[4] = ramp01(18, 28) * 1.1f * env(A); e.jcab[5] = T > 36 && L3 > 0 && L1 < 0 ? 1 : 0; e.jcab[6] = ramp01(32, 44) * 0.5f * env(B);
    e.jsemi[C] = 14 * cv4[0]; e.jsemi[B] = 10 * cv4[2] * L3; e.jsemi[D] = 12 * L2 * ramp01(22, 36); e.jshp[A] = 0.35f * L3; e.jlp[B] = 1.2f * L2 + 0.4f; e.jlp[A] = 1.6f; e.jlp[C] = 0.4f * L1; e.jpan[A] = 0.35f * L2; e.jpan[B] = -0.4f * L1; e.jes[A] = L2 > 0.5f ? 0.35f : 0;
}
/* ---- CHANCE: coin-toss gates with an LFO on the odds, sample & holds of noise, of LFOs and of an oscillator itself, a loop that forgets */
static int w6[8], coin6; static float ph6[8], cv6[10], mem6[8], wav6; static int at6;
static void i6(void)
{
    base(104, 5, 1);                                       /* F, dorian */
    osc(A, T_FM, 34, 0, 0, 72, 36, 18, 22); p.s[A].var = 1; osc(B, T_SINE, 24, 0, 0, 70, 64, 18, 24); osc(C, T_FOLD, 30, -2, 0, 74, 50, 6, 4); osc(D, T_SINE, 0, 1, 0, 0, 50, 0, 0);
    cable(D, A, PMk, 100); cable(D, B, PMk, 100); cable(B, A, FMk, 100); cable(A, B, PMk, 120); cable(A, C, PMk, 100); cable(C, D, FMk, 100); cable(C, B, K_RING, 100);
    spc_set(&p, SPC_RTYPE, RV_ROOM); spc_set(&p, SPC_RDEC, 8); spc_set(&p, SPC_RTONE, 8); spc_set(&p, SPC_ETYPE, EC_PING); spc_set(&p, SPC_ETIME, 9); spc_set(&p, SPC_EREP, 7);
    p.lp = 56; p.squelch = 58; p.reso = 36; p.decay = 58; p.fdecay = 50; p.s[A].glide = 0; for (int i = 0; i < 8; i++) mem6[i] = rf();
}
static void s6(void)
{
    float L1 = tri(ramp(&ph6[0], 0.057f)), L2 = sn(ramp(&ph6[1], 0.19f + 0.12f * L1)), L3 = tri(ramp(&ph6[2], 1.37f));
    float odds = 0.5f + 0.38f * L1, x = ramp01(5, 18);
    wav6 = e.S[C].last;                                         /* (an oscillator's own wave, sampled by the clock) */
    if (rise(&w6[0], clk(0.25) < 0.5f)) {
        /* a random value on every pulse, looping round eight; the loop forgets more as LFO 2 rises */
        at6 = (at6 + 1) & 7; if (rf() < 0.08f + 0.4f * fmaxf(0, L2)) mem6[at6] = rf();
        float sh = mem6[at6]; cv6[0] = sh;
        if (rf() < (T < 5 ? 0.6f : 0.82f)) {                    /* a gate that sometimes doesn't come */
            coin6 = rf() < odds;                                /* the coin: heads to A, tails to B, the LFO leaning on it */
            if (coin6 || T < 9) { int dg = (int)(sh * 9) - 1; trig(A, dg, 0.5f + 0.45f * mem6[(at6 + 3) & 7], -1.4f + 2.6f * mem6[(at6 + 5) & 7]); if (sh > 0.5f) follow(D, dg); cv6[1] = rf(); }
            else { int dg = (int)floorf(3 + 4 * L3 + 2 * L2); trig(B, dg, 0.5f + 0.4f * sh, -1.0f + 2.4f * rf()); follow(D, dg); cv6[2] = 0.5f + 0.5f * clampf(wav6 * 1.5f, -1, 1); }
        }
    }
    if (T > 9 && rise(&w6[1], clk(0.125) < 0.5f) && L2 > 0.45f && rf() < 0.5f) trig(coin6 ? B : A, (int)(cv6[0] * 9) + 4, 0.4f, -2.0f);      /* (chance ratchets) */
    if (T > 18 && rise(&w6[2], clk(0.75) < 0.5f) && rf() < 0.62f) { trig(C, (int)(mem6[2] * 3.9f) - 1, 0.85f, 0.4f + 1.2f * rf()); cv6[3] = rf() < 0.5f ? 1 : -0.4f; }
    slew(&cv6[4], cv6[1], 0.006f); slew(&cv6[5], cv6[2], 0.006f); slew(&cv6[6], mem6[at6], 0.12f); cv6[3] *= expf(-DT / 0.03f);
    e.jcab[0] = x * (0.05f + 1.0f * cv6[4]) * env(A); e.jcab[1] = ramp01(9, 20) * 1.1f * cv6[5] * (0.25f + 0.75f * env(B)); e.jcab[2] = ramp01(24, 34) * 1.2f * (cv6[6] > 0.55f) * env(B);
    e.jcab[3] = ramp01(30, 40) * 0.9f * cv6[6] * env(A); e.jcab[4] = ramp01(22, 32) * 0.9f * cv6[4] * env(C); e.jcab[5] = ramp01(34, 44) * 0.8f * (L1 > 0); e.jcab[6] = ramp01(38, 46) * 0.9f * (cv6[5] > 0.6f);
    e.jsemi[C] = 14 * cv6[3]; e.jlp[A] = 1.4f * (cv6[6] - 0.4f); e.jlp[B] = 1.2f * L2; e.jshp[A] = 0.4f * (cv6[4] - 0.3f); e.jpan[A] = 0.5f * (cv6[6] - 0.5f); e.jpan[B] = -0.3f * L3; e.jes[B] = cv6[2] > 0.8f ? 0.35f : 0;
}
/* ---- 5 with Expectation Reality: the clock shared: a low loop and its bleeps round the drums */
static int w5[8], n5; static float ph5[8], cv5[8]; static unsigned r5 = 0xB5;
static void i5(void)
{
    base(getenv("BPM") ? atoi(getenv("BPM")) : 128, getenv("KEY") ? atoi(getenv("KEY")) : 9, 5);
    osc(A, T_SINE, 40, -2, 0, 80, 50, 0, 0); osc(B, T_BONGO, 50, 0, 0, 64, 32, 16, 28); p.s[B].var = 0; osc(C, T_SINE, 16, 1, 0, 58, 70, 24, 30); osc(D, T_SINE, 10, -1, 0, 0, 50, 0, 0);
    cable(D, A, PMk, 120); cable(A, D, PMk, 100); cable(A, B, FMk, 60); cable(B, C, PMk, 110); cable(C, B, PMk, 90); cable(C, 0, 100 + DST_LP, 40); cable(D, C, FMk, 80);
    spc_set(&p, SPC_RTYPE, RV_ROOM); spc_set(&p, SPC_RDEC, 5); spc_set(&p, SPC_RTONE, 6); spc_set(&p, SPC_ETYPE, EC_PING); spc_set(&p, SPC_ETIME, 9); spc_set(&p, SPC_EREP, 7);
    p.lp = 46; p.squelch = 68; p.reso = 48; p.decay = 56; p.fdecay = 48; p.link = 80;
}
static void s5(void)
{
    float L1 = tri(ramp(&ph5[0], 0.052f)), L2 = tri(ramp(&ph5[1], 0.13f + 0.06f * L1)), L3 = sn(ramp(&ph5[2], 0.34f));
    int ck = clk(0.25) < 0.5f, k = rise(&w5[0], ck); if (k) n5++;
    int d3 = (n5 % 3) == 0, d4 = (n5 & 3) == 0, d5 = (n5 % 5) == 0, d7 = (n5 % 7) == 0;
    if (k) {
        if (d3) { int in = (int)(r5 >> 7 & 1) ^ (rf() < 0.12f); r5 = (r5 << 1 | (unsigned)in) & 0xFF; }       /* a register looping, now and then a bit flipped */
        int off = (n5 & 3) != 1;                                    /* (the kick's own step left to the kick) */
        if (off && (d3 ^ ((r5 & 1) && !d4))) { trig(A, (r5 >> 3 & 1) * 3 + (r5 >> 5 & 1) * 2 - (r5 >> 6 & 1), 0.75f + 0.25f * d5, -0.4f + 0.8f * (r5 >> 2 & 1)); follow(D, (r5 >> 3 & 1) * 3 + (r5 >> 5 & 1) * 2 - (r5 >> 6 & 1)); }
        if (T > 7.5 && (d5 ^ d7) && ck) { trig(B, (int)(dac(r5, 1, 2, 6) * 7.9f), 0.5f + 0.35f * d4, -0.8f + 0.8f * L2); }
        if (T > 15 && (d7 || (L2 > 0.5f && (n5 & 1)))) trig(C, 2 + (int)(dac(r5, 0, 4, 5) * 7.9f), 0.45f + 0.4f * d3, -1.2f + 1.2f * (L3 > 0.3f));
    }
    float x = ramp01(4, 22);
    e.jcab[0] = (0.08f + 0.9f * (0.5f + 0.5f * L1) * x) * (0.2f + 0.8f * env(A)); e.jcab[1] = ramp01(24, 40) * (0.5f + 0.5f * L2) * env(A); e.jcab[2] = ramp01(16, 28) * 0.3f * env(A);
    e.jcab[3] = ramp01(18, 30) * (0.1f + 1.1f * (0.5f + 0.5f * L2)) * env(C); e.jcab[4] = ramp01(26, 38) * 1.0f * (0.5f + 0.5f * L3) * env(B); e.jcab[5] = 0; e.jcab[6] = ramp01(34, 46) * 0.35f * (L2 > 0);
    e.jlp[A] = 0.3f + 1.0f * L2 * x; e.jlp[B] = 1.0f + 0.7f * L1; e.jlp[C] = 1.6f; e.jshp[B] = 0.3f * L2; e.jpan[B] = 0.2f * L3; e.jpan[C] = -0.3f * L3; e.jes[B] = d7 ? 0.3f : 0;
}
/* ================================================================ RAW */
static void raw_base(int bpm) { base(bpm, 0, 5); p.width = 70; p.comp = 45; p.cmptype = CM_FOLD; p.lofi = 0; p.dyn = 60; p.keytrk = 30; p.attack = 0; }
static void lv(int s, float g) { e.jlvl[s] = g - 1; }
static unsigned rg = 0xA7; static float rq[10], rs_[10];     /* the cables' held values, and slid */
static float bitf(int i) { return (float)(rg >> i & 1); }
/* ---- R1 SHORT CIRCUIT: four oscillators all bending each other in loops, always on; a shift register clocked by its own output's pitch chops them and moves every cable */
static float p7[8]; static int w7[8]; static float lg[4], st7[4], reg7, wild7;
static void i7(void)
{
    raw_base(120);
    osc(A, T_SINE, 40, 0, 0, 72, 25, 4, 6); osc(B, T_SINE, 55, 0, 0, 70, 75, 4, 6); osc(C, T_FOLD, 45, -1, 0, 72, 50, 0, 0); osc(D, T_CHAOS, 60, 0, 0, 56, 40, 6, 8);
    for (int s = 0; s < 4; s++) p.s[s].sflags = SX_HOLD;
    cable(A, B, FMk, 100); cable(B, A, FMk, 100); cable(B, C, PMk, 100); cable(C, A, PMk, 100); cable(D, A, FMk, 100); cable(A, D, FMk, 100); cable(C, D, PMk, 100); cable(D, B, K_RING, 100); cable(D, 0, 100 + DST_LP, 100); cable(C, B, K_SYNC, 100);
    p.lp = 76; p.reso = 66; p.squelch = 0; p.lofi = 14; p.lofitype = 66;
    spc_set(&p, SPC_RTYPE, RV_SPRING); spc_set(&p, SPC_RDEC, 5); spc_set(&p, SPC_ETYPE, EC_TAPE); spc_set(&p, SPC_ETIME, 1); spc_set(&p, SPC_EREP, 11);
    for (int s = 0; s < 4; s++) st7[s] = 0.5f;
}
static void s7(void)
{
    if (T < 0.01) for (int s = 0; s < 4; s++) push_ev(&e, ev_t, ev_s, s, 0, 100, 4000, 0);
    /* a slow, uneven clock turns the whole thing over: crawling, frantic, or in between */
    if (rise(&w7[0], tri(ramp(&p7[0], 0.33f + 0.5f * wild7)) > 0)) { wild7 = rf(); reg7 = rf(); }
    float o1 = tri(p7[1]), o2 = tri(p7[2]), D1 = dac(rg, 0, 3, 6), D2 = dac(rg, 1, 4, 7), sp = -1.0f + 5.5f * reg7;
    ramp(&p7[1], 1.1f * exp2f(sp + 2.6f * (D1 - 0.5f) + 1.4f * o2)); ramp(&p7[2], 0.7f * exp2f(sp * 0.8f + 2.8f * (D2 - 0.5f) + 1.2f * o1));
    if (rise(&w7[1], o1 > 0)) {
        rg = (rg << 1 | (unsigned)((o2 > o1) ^ (int)(rg >> 7 & 1) ^ (e.S[B].last > 0.6f))) & 0xFF; D1 = dac(rg, 0, 3, 6); D2 = dac(rg, 1, 4, 7);
        st7[A] = D1; if (rg & 2) st7[B] = D2; if (rg & 16) st7[C] = rf(); if ((rg & 5) == 5) st7[D] = rf();
        for (int i = 0; i < 10; i++) if (rf() < 0.45f) rq[i] = rf() * rf();
    }
    {   static float q7; int any = 0; static const int gb_[4] = { 0, 3, 5, 6 }; for (int k = 0; k < 4; k++) if (k == A || T > 3.0 * k) any |= (int)bitf(gb_[k]); q7 = any ? 0 : q7 + DT; if (q7 > 0.35f) { rg ^= 0x29; wild7 = rf(); reg7 = rf(); q7 = 0; } }   /* (never stuck silent) */
    float on = ramp01(0, 6);
    for (int s = 0; s < 4; s++) { static const int gb[4] = { 0, 3, 5, 6 }; float g = bitf(gb[s]) * (s == A || T > 3.0 * s ? 1.0f : 0.0f); if (wild7 > 0.85f && s != C) g *= (float)(sn(ramp(&p7[3 + s], 22.0f + 19 * D1)) > 0); slew(&lg[s], g, 0.0012f); lv(s, lg[s]); }
    static float pg[4]; const float gt = bitf(2) > 0 && wild7 < 0.6f ? 0.09f : 0.0015f;       /* (some jumps, some long slides) */
    e.jsemi[A] = slew(&pg[0], -22 + 64 * st7[A] + 7 * o2, gt); e.jsemi[B] = slew(&pg[1], -26 + 66 * st7[B] - 9 * o1, gt); e.jsemi[C] = slew(&pg[2], -20 + 34 * st7[C], 0.002f); e.jsemi[D] = slew(&pg[3], -30 + 76 * st7[D], gt);
    static const float mx[10] = { 3.4f, 0.8f, 1.0f, 0.35f, 3.2f, 0.7f, 0.9f, 1, 0.8f, 1 }; const float storm = reg7 > 0.8f ? 5.0f : 1.0f;   /* (now and then the loops let go) */
    for (int i = 0; i < 10; i++) { slew(&rs_[i], rq[i], 0.003f); e.jcab[i] = (0.15f + 0.85f * on) * mx[i] * rs_[i] * (i == 1 || i == 3 || i == 5 ? storm : 1.0f); } e.jcab[9] = rq[9] > 0.4f;
    e.l_reso = 0; for (int s = 0; s < 4; s++) { e.jlp[s] = -2.6f + 4.2f * (s & 1 ? D2 : D1); e.jpan[s] = 0.7f * (rs_[s] - 0.3f) * (s & 1 ? 1 : -1); } e.jes[A] = e.jes[B] = (rg & 0xC1) == 0xC1 ? 0.6f : 0;
}
/* ---- R2 MELTDOWN: one clock wound up from a crawl until its ticks are a note, and dropped again; everything hung off its divisions */
static float p8[8], f8 = 2, to8 = 6, kv8[6]; static int w8[8], c8; static float hold8;
static void i8(void)
{
    raw_base(120);
    osc(A, T_SINE, 50, 0, 0, 76, 35, 0, 6); osc(B, T_FOLD, 60, 0, 0, 68, 66, 4, 8); osc(C, T_SINE, 70, -2, 0, 82, 50, 0, 0); osc(D, T_LOGIC, 40, 0, 0, 50, 50, 6, 6);
    cable(D, A, FMk, 100); cable(A, D, FMk, 100); cable(A, B, PMk, 100); cable(B, A, FMk, 100); cable(C, B, FMk, 100); cable(B, C, PMk, 100); cable(D, C, FMk, 100); cable(C, 0, 100 + DST_LP, 100);
    p.lp = 60; p.reso = 66; p.squelch = 48; p.decay = 50; p.fdecay = 40; p.lofi = 14; p.lofitype = 72;
    spc_set(&p, SPC_RTYPE, RV_ROOM); spc_set(&p, SPC_RDEC, 4); spc_set(&p, SPC_ETYPE, EC_CLEAN); spc_set(&p, SPC_ETIME, 0); spc_set(&p, SPC_EREP, 10);
}
static void s8(void)
{
    /* the clock's speed: heading somewhere, then somewhere else */
    if ((hold8 -= DT) < 0) { float r = rf(); to8 = T < 6 ? 5 : r < 0.3f ? 1.5f + 3 * rf() : r < 0.7f ? 7 + 14 * rf() : 45 + 150 * rf(); hold8 = to8 > 30 ? 0.5f + 1.4f * rf() : 0.8f + 2.2f * rf(); if (rf() < 0.35f) f8 = to8; }
    f8 *= exp2f((log2f(to8) - log2f(f8)) * DT * 3.0f);
    float hot = clamp01((log2f(f8) - 3) / 4), L1 = sn(ramp(&p8[1], 0.23f)), L2 = tri(ramp(&p8[2], 0.41f + 0.3f * L1));
    if (rise(&w8[0], ramp(&p8[0], f8) < 0.5f)) {
        c8++; float dc = -1.0f - 1.6f * hot; int m = c8 & 15;
        kv8[0] = (float)((c8 * 5) & 15) / 15.0f; if ((c8 & 3) == 0) kv8[1] = rf(); if (rf() < 0.2f) kv8[2] = rf();
        if (hot > 0.7f || rf() < 0.85f) trig(A, 0, 0.6f + 0.4f * (m == 0), dc);
        if (c8 % 3 == 0) trig(B, 0, 0.8f, dc + 0.8f * kv8[1]);
        if (c8 % (hot > 0.6f ? 13 : 4) == 0) { trig(C, 0, 1.0f, 0.3f + kv8[2]); kv8[3] = 1; }
        if (c8 % 7 == 0 || (L2 > 0.6f && c8 & 1)) trig(D, 0, 0.7f, dc);
    }
    kv8[3] *= expf(-DT / 0.03f); slew(&kv8[4], kv8[1], 0.002f); slew(&kv8[5], kv8[2], 0.002f); float on = ramp01(2, 12);
    e.jsemi[A] = -12 + 40 * kv8[0] * (1 - 0.5f * hot) + 28 * kv8[4] + (kv8[1] > 0.5f ? 30 : -20) * env(A) * env(A) * (1 - hot); e.jsemi[B] = -16 + 54 * kv8[4] + 8 * L2 + 26 * env(B) * (kv8[2] > 0.5f); e.jsemi[C] = -4 + 34 * kv8[3]; e.jsemi[D] = -20 + 64 * kv8[5];
    e.jcab[0] = on * (0.2f + 4 * kv8[4] * kv8[4]) * (0.15f + env(A)); e.jcab[1] = on * (kv8[5] > 0.85f ? 3.0f : 0.3f * kv8[5]); e.jcab[2] = on * 0.9f * kv8[0]; e.jcab[3] = on * (L1 > 0.4f) * 1.0f * kv8[5]; e.jcab[4] = on * 2.4f * env(C) * (kv8[2] > 0.4f); e.jcab[5] = on * 0.45f * kv8[4] * env(C); e.jcab[6] = on * (L2 > 0.4f) * 1.6f; e.jcab[7] = on * 0.5f;
    e.jlp[A] = 1.6f * hot + 1.2f * L2; e.jlp[B] = 2.0f * kv8[4]; e.jlp[C] = -0.6f + 1.8f * kv8[5]; e.jlp[D] = 1.5f; e.jpan[A] = 0.8f * (kv8[0] - 0.5f); e.jpan[B] = -0.8f * (kv8[5] - 0.5f); e.jpan[D] = 0.6f * L2; e.jes[B] = c8 % 11 < 2 ? 0.6f : 0;
}
/* ---- R3 RIPPED CABLES: a hand in the patch bay: on random gates the cables and the oscillators themselves are swapped, mid-note */
static float p9[8], hold9, gap9, kv9[10]; static int w9[8], md9;
static void i9(void)
{
    raw_base(150);
    osc(A, T_SYNC, 60, 0, 0, 66, 30, 6, 6); osc(B, T_BITS, 60, 0, 0, 62, 70, 6, 8); osc(C, T_REESE, 60, -1, 0, 74, 50, 0, 0); osc(D, T_METAL, 50, 0, 0, 56, 50, 8, 8);
    for (int s = 0; s < 4; s++) p.s[s].sflags = SX_HOLD;
    cable(A, B, FMk, 100); cable(B, A, FMk, 100); cable(A, B, K_SYNC, 100); cable(D, A, K_RING, 100); cable(B, C, FMk, 100); cable(C, A, K_SHAPE, 100); cable(D, C, PMk, 100); cable(C, D, FMk, 100); cable(B, 0, 100 + DST_LP, 100); cable(D, B, K_RING, 100);
    p.lp = 76; p.reso = 62; p.squelch = 0; p.lofi = 24; p.lofitype = 48;
    spc_set(&p, SPC_RTYPE, RV_GRAINS); spc_set(&p, SPC_RDEC, 5); spc_set(&p, SPC_ETYPE, EC_PING); spc_set(&p, SPC_ETIME, 0); spc_set(&p, SPC_EREP, 11);
}
static void s9(void)
{
    static const uint8_t TY[12] = { T_SYNC, T_BITS, T_LOGIC, T_FM, T_SINE, T_FOLD, T_DIGINOISE, T_METAL, T_CHAOS, T_VOICE, T_CZ, T_REESE };
    if (T < 0.01) for (int s = 0; s < 4; s++) push_ev(&e, ev_t, ev_s, s, 0, 100, 4000, 0);
    if ((hold9 -= DT) < 0) {
        float u = 60.0f / 150 / 4; int len = rf() < 0.35f ? 1 : rf() < 0.6f ? 2 : rf() < 0.7f ? 4 : 8; hold9 += u * (float)len; md9 = (int)(rf() * 6); gap9 = rf() < 0.17f ? 1 : 0;
        for (int i = 0; i < 10; i++) rq[i] = rf() < 0.45f ? rf() : 0;
        for (int i = 0; i < 6; i++) if (rf() < 0.6f) kv9[i] = rf();
        int s = (int)(rf() * 4); if (T > 5 && rf() < 0.7f) p.s[s].type = TY[(int)(rf() * 12)];
        for (int k = 0; k < 4; k++) lg[k] = T < 4 ? (float)(k == 0) : rf() < 0.45f; if (lg[0] + lg[1] + lg[2] + lg[3] < 0.5f) lg[(int)(rf() * 4)] = 1;
        e.S[(int)(rf() * 4)].exc = 1;
    }
    float ck = ramp(&p9[0], 4.0f * exp2f(floorf(kv9[0] * 5))), sw = tri(ramp(&p9[1], 1.0f + 14 * kv9[1] * kv9[1]));
    int chop = md9 >= 2 ? ck < 0.5f : 1;
    for (int s = 0; s < 4; s++) { slew(&st7[s], gap9 > 0 ? 0 : lg[s] * (s == C || chop ? 1.0f : 0.0f), 0.0009f); lv(s, st7[s]); }
    float glide = md9 == 1 || md9 == 4 ? 30 * sw : md9 == 5 ? -40 * ck : 0;
    e.jsemi[A] = -20 + 52 * kv9[2] + glide; e.jsemi[B] = -28 + 60 * kv9[3] - 0.6f * glide; e.jsemi[C] = -18 + 22 * kv9[4]; e.jsemi[D] = -20 + 48 * kv9[5] + 12 * sw;
    const float mx[10] = { 3, md9 == 0 ? 5 : 0.5f, 1, 1, 1.2f, 0.9f, 0.5f, 2.5f, 0.9f, 1 };   /* (one time in six the loops let go) */
    for (int i = 0; i < 10; i++) e.jcab[i] = mx[i] * rq[i] * ramp01(1, 8); e.jcab[2] = rq[2] > 0.5f;
    for (int s = 0; s < 4; s++) { e.jlp[s] = -2.0f + 3.4f * kv9[(s + 1) % 6] + (md9 == 3 ? 1.5f * sw : 0); e.jpan[s] = 0.9f * (kv9[(s + 3) % 6] - 0.5f); } e.jes[A] = e.jes[D] = rq[7] > 0.5f ? 0.6f : 0; e.jrs[B] = rq[4] > 0.6f ? 0.5f : 0;
}
/* ---- R4 RAW WITH THE DRUMS: the same violence on Expectation Reality's clock */
static float p10[8], kv10[12], bt10[4]; static int w10[8], c10, roll10;
static void i10(void)
{
    raw_base(getenv("BPM") ? atoi(getenv("BPM")) : 150); p.key = 9;
    osc(A, T_SINE, 70, -2, 0, 86, 50, 0, 0); osc(B, T_FM, 70, 0, 0, 64, 28, 6, 8); osc(C, T_SYNC, 50, 0, 0, 58, 72, 6, 10); osc(D, T_SINE, 60, 0, 0, 0, 50, 0, 0);
    cable(D, A, FMk, 100); cable(A, D, PMk, 100); cable(B, A, PMk, 100); cable(D, B, FMk, 100); cable(B, C, FMk, 100); cable(C, B, K_RING, 100); cable(C, D, FMk, 100); cable(D, 0, 100 + DST_LP, 100);
    p.lp = 58; p.reso = 64; p.squelch = 56; p.decay = 54; p.fdecay = 44; p.lofi = 18; p.lofitype = 70; p.link = 90;
    spc_set(&p, SPC_RTYPE, RV_ROOM); spc_set(&p, SPC_RDEC, 4); spc_set(&p, SPC_ETYPE, EC_PING); spc_set(&p, SPC_ETIME, 4); spc_set(&p, SPC_EREP, 9);
}
static void s10(void)
{
    int bar = (int)(bt / 4), fill = (bar & 3) == 3 && bt - bar * 4 >= 2; float L1 = tri(ramp(&p10[0], 0.19f)), L2 = sn(ramp(&p10[1], 0.47f + 0.3f * L1));
    float div = fill ? (kv10[8] > 0.6f ? 0.0625f : 0.125f) : L2 > 0.8f ? 0.125f : 0.25f;
    if (rise(&w10[0], clk(div) < 0.5f)) {
        c10++; int o = (int)floor(bt * 4 + 0.01) & 15, d3 = (c10 % 3) == 0, d5 = (c10 % 5) == 0, d7 = (c10 % 7) == 0;
        if ((o & 3) == 0) kv10[0] = rf(); if (rf() < 0.5f) kv10[1] = rf(); if (d3) kv10[2] = rf(); if (rf() < 0.3f) kv10[3] = rf(); kv10[8] = rf();
        if (fill) kv10[4] = (float)(c10 & 7) / 7.0f; else kv10[4] = 0.0f;
        if ((o & 3) != 0 && (d3 || d5 || fill)) { trig(A, (d7 ? 3 : 0) + (kv10[0] > 0.6f ? 2 : 0), 1.0f, fill ? -1.6f : -0.5f + 1.8f * kv10[1] * kv10[1]); bt10[0] = 1; }
        if (T > 5 && (d5 ^ d7)) trig(B, 0, 0.8f, -1.2f + 2.0f * kv10[2]);
        if (T > 9 && (d7 || (fill && c10 & 1) || rf() < 0.1f)) trig(C, 0, 0.75f, -1.7f + 1.2f * kv10[3]);
        push_ev(&e, ev_t, ev_s, D, 0, 90, 24, 0);
    }
    bt10[0] *= expf(-DT / 0.025f); for (int i = 0; i < 4; i++) slew(&kv10[9 - (i == 3 ? 4 : i)], kv10[i], 0.002f); float on = ramp01(1, 12);
    float a = kv10[9], b = kv10[8], c = kv10[7]; (void)b;
    e.jsemi[A] = 14 * bt10[0] + 24 * kv10[4]; e.jsemi[B] = -8 + 46 * kv10[2] + 20 * L2 * (kv10[1] > 0.7f) + 30 * env(B) * (kv10[3] > 0.5f); e.jsemi[C] = -8 + 50 * kv10[3] - 24 * kv10[4] - 26 * env(C) * (kv10[0] > 0.5f); e.jsemi[D] = -12 + 36 * kv10[1];
    e.jcab[0] = on * (0.3f + 3.4f * kv10[1] * kv10[1]) * (0.1f + env(A)); e.jcab[1] = on * (fill ? 1.0f : 0.25f) * a; e.jcab[2] = on * (L1 > 0.3f) * 0.5f * kv10[2]; e.jcab[3] = on * 2.4f * kv10[3] * env(B); e.jcab[4] = on * 2.6f * env(B); e.jcab[5] = kv10[2] > 0.6f; e.jcab[6] = on * (fill ? 3.0f : 0.4f) * c * (L2 > 0); e.jcab[7] = on * 0.4f * kv10[0];
    e.jlp[A] = 0.2f + 1.8f * kv10[1]; e.jlp[B] = 2.0f * kv10[3] + 0.5f; e.jlp[C] = 1.6f; e.jpan[B] = 0.7f * (kv10[3] - 0.5f); e.jpan[C] = -0.7f * (kv10[2] - 0.5f); e.jes[C] = kv10[0] > 0.7f ? 0.5f : 0;
}
typedef struct { const char *name; void (*init)(void), (*step)(void); } Demo;
static const Demo DEMOS[] = { { "DIVIDERS", i1, s1 }, { "CROSSTALK", i2, s2 }, { "KRELL", i3, s3 }, { "BURSTS", i4, s4 }, { "CHANCE", i6, s6 }, { "WITH THE DRUMS", i5, s5 },
    { "SHORT CIRCUIT", i7, s7 }, { "MELTDOWN", i8, s8 }, { "RIPPED CABLES", i9, s9 }, { "RAW WITH THE DRUMS", i10, s10 } };
