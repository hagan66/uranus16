/* SPDX-License-Identifier: GPL-3.0-only */
/* URANUS 16: an early-80s analog-style drum machine, beside the synth. Eight analog-style voices (bass drum, snare, low
 * tom, clap, rim shot, cowbell, closed and open hi-hat), each with TUNE, DECAY and LEVEL; eight patterns of 16
 * steps with an accent row, played by the same clock as the arpeggiator and the sequencer. From 1.2 there is a second kit, HARD (jp_hard), in the
 * manner of the digital-and-analog machines that came after: the same eight, the same knobs, each hit another sound. Everything here runs
 * in the render, on core 0; included by jp_engine.h. */
#ifndef JP_DRUMS_H
#define JP_DRUMS_H

static volatile uint16_t jp_pat[DR_PATTERNS][DR_ROWS];   /* bit s: step s */
static volatile uint8_t jp_dk[3][DR_N];                  /* [0] tune [1] decay [2] level, 0..127 */
static volatile uint8_t jp_dr_step_shown = 255;

typedef struct {
    uint8_t on, hard;                           /* hard: the kit it was hit with */
    float env, k, env2, k2;                     /* the body and a second envelope (noise, click, bursts) */
    float ph3, inc3, sweep, fall, kfall;        /* HARD's: one more oscillator, how far it falls, one more envelope, */
    float bell, kbell, kkbell, lp2, bp2;        /* one that bends (dr_bell), one more filter */
    float ph, ph2, inc, inc2, drop, kdrop;      /* oscillators, a pitch drop */
    float lp, bp, f;                            /* a filter */
    float vel;
    uint32_t t;                                 /* frames since the hit */
} jp_drum_t;

static jp_drum_t dr[DR_N];
static uint8_t dr_pend[DR_N];                   /* a hit waiting for its control step (+1), 0: none */
static float dr_pvel[DR_N];
static float hat_ph[6], hat_hp1, hat_hp1x, hat_hp2, hat_hp2x;
static uint32_t dr_nz = 0x2545F491u;
static float dbufL[JP_MAXN], dbufR[JP_MAXN];

static const float DR_PAN[DR_N] = {0.0f, 0.05f, -0.3f, 0.12f, 0.3f, -0.32f, 0.38f, -0.22f};
static uint8_t hat_hard;                        /* the kit of the hat that was hit last */
static const float HAT_F[6] = {205.3f, 304.4f, 369.6f, 522.7f, 540.0f, 800.0f};

static inline float dr_noise(void)
{
    dr_nz ^= dr_nz << 13; dr_nz ^= dr_nz >> 17; dr_nz ^= dr_nz << 5;
    return (float)(int32_t)dr_nz * (1.0f / 2147483648.0f);
}

static inline float dr_sin(float ph)            /* one cycle over 0..1, from 0 */
{
    float w = 2.0f * ph - 1.0f;
    return -4.0f * w * (1.0f - jp_absf(w));
}

static inline float dr_k(float tau) { return jp_exp2(-1.442695f / (tau * JP_SR)); }   /* per-frame decay */

static void dr_trigger(uint32_t i, float vel, uint32_t sb)   /* from the clock or MIDI: at control step sb */
{
    if (i >= DR_N) return;
    dr_pend[i] = (uint8_t)(sb + 1u);
    dr_pvel[i] = vel;
}

/* ---- the HARD kit. Each sound is made up here from how such a drum is built, and then held against measurements of a real one (pitch, envelope and
 * spectrum over time, at several places of its knobs). None of it is a recording */
#define jp_hard ((jp_g[G_KIT] & 3u) == 2u)
#define DR_MS(ms) ((uint32_t)((ms) * 44.1f))
static const float HAT_H[6] = {3870.0f, 5010.0f, 5790.0f, 6690.0f, 7150.0f, 8030.0f};

static void dr_bell(jp_drum_t *d, float a)      /* an envelope that bends downwards: -a dB at 1 ms, -100 a at 10 */
{
    float c = a * 0.3321928f / (44.1f * 44.1f);     /* (in octaves: 2^(-c/2 t^2)) */
    d->bell = 1.0f; d->kbell = 1.0f; d->kkbell = 1.0f - 0.6931472f * c * (float)JP_SUB;    /* (too near 1 for jp_exp2) */
}

static void dr_start_hard(jp_drum_t *d, uint32_t i, float t, float dc, float dk)
{
    d->ph = d->ph2 = d->ph3 = d->lp = d->bp = d->lp2 = d->bp2 = 0.0f;
    d->drop = d->fall = 1.0f;
    d->kdrop = d->kfall = 0.0f;
    d->bell = d->kbell = d->kkbell = 1.0f;
    switch (i) {
    case DR_BD:                                 /* always the same deep tone in the end; TUNE: how high it falls from, and how slowly */
        d->inc = 49.5f / JP_SR;
        d->sweep = 2.1f + 1.5f * t;
        d->kdrop = dr_k(0.0075f * jp_exp2(2.0f * t)); d->kfall = dr_k(0.009f);
        d->k = dr_k(0.013f * jp_exp2(dc * 3.6f));
        d->k2 = dr_k(0.0014f);
        break;
    case DR_SD:                                 /* two tones that fall into place; noise that swells up behind them */
        d->inc = 132.0f * jp_exp2(0.83f * t) / JP_SR; d->inc2 = d->inc * 1.435f;
        d->k = dr_k(0.029f);
        d->k2 = dr_k(0.0025f);
        d->kdrop = dr_k(0.009f); d->kfall = dr_k(0.006f);
        dr_bell(d, 1.45e-3f * jp_exp2(-2.6f * dc));
        break;
    case DR_LT:                                 /* a tone, its octave and its twelfth, and a stick */
        d->inc = 64.0f * jp_exp2(t) / JP_SR;
        d->sweep = 0.4f;
        d->k = dr_k(0.078f * jp_exp2(1.4f * dc));
        d->kdrop = dr_k(0.03f); d->kfall = dr_k(0.025f);
        d->k2 = dr_k(0.004f);
        break;
    case DR_CP:
        d->f = 6.2831853f * (800.0f + t * 530.0f) / JP_SR;
        d->k = dr_k(0.0035f);
        d->k2 = dr_k(0.024f * dk);
        d->kfall = dr_k(0.145f * dk);
        d->env2 = d->fall = 0.0f;
        break;
    case DR_RS:                                 /* three tones, overdriven while they are strong: a crack that ends as a tone */
        d->inc = (180.0f + t * 80.0f) / JP_SR; d->inc2 = d->inc * 2.071f; d->inc3 = d->inc * 4.52f;
        d->ph = 0.516f; d->ph2 = 0.772f; d->ph3 = 0.515f;
        dk = jp_exp2(2.0f * (dc - 0.39f));
        d->k = dr_k(0.0083f * dk); d->kfall = dr_k(0.0047f * dk); d->k2 = dr_k(0.0023f * dk);
        d->kdrop = dr_k(0.0004f);
        break;
    case DR_CB:                                 /* a thinner, brighter bell */
        d->inc = 587.0f * (0.8f + 0.4f * t) / JP_SR; d->inc2 = 879.0f * (0.8f + 0.4f * t) / JP_SR;
        d->f = 6.2831853f * 3400.0f * (0.8f + 0.4f * t) / JP_SR;
        d->k = dr_k(0.004f);
        d->k2 = dr_k(0.065f * dk);
        break;
    case DR_CH:
        d->k = dr_k(0.013f * jp_exp2(2.8f * dc)); d->k2 = dr_k(0.006f);
        hat_hard = 1;
        dr[DR_OH].k = dr_k(0.004f); dr[DR_OH].t = DR_MS(100);
        break;
    case DR_OH:
        d->k = dr_k(0.06f * jp_exp2(1.7f * dc)); d->k2 = dr_k(0.006f);
        hat_hard = 1;
        break;
    }
}

static inline float dr_wrap(float ph) { return ph >= 1.0f ? ph - 1.0f : ph; }
static inline float dr_over(float ph, float n) { ph *= n; return dr_sin(ph - (float)(int32_t)ph); }     /* its n:th harmonic */

static inline float dr_hard(jp_drum_t *d, uint32_t i)          /* one frame of it */
{
    float x, y = 0.0f, hp;
    if (!(d->t % JP_SUB)) d->kbell *= d->kkbell;
    d->bell *= d->kbell;
    switch (i) {
    case DR_BD:
        d->ph = dr_wrap(d->ph + d->inc * (1.0f + d->sweep * d->drop));
        if (d->t > DR_MS(5)) d->drop *= d->kdrop;
        if (d->t > DR_MS(12)) d->fall *= d->kfall;
        if (d->t < DR_MS(60)) d->env *= 0.99991f / d->k;       /* (the knob's decay begins after that) */
        x = dr_noise();
        d->lp += (x - d->lp) * 0.45f;
        y = 1.08f * jp_clip((0.62f + 1.5f * d->fall) * (dr_sin(d->ph) - 0.13f * dr_over(d->ph, 3.0f)) * d->env) + 0.6f * d->lp * d->env2;
        break;
    case DR_SD:
        x = 1.0f + 0.35f * d->drop;
        d->ph = dr_wrap(d->ph + d->inc * x); d->ph2 = dr_wrap(d->ph2 + d->inc2 * x);
        d->drop *= d->kdrop; d->fall *= d->kfall;
        x = dr_noise();
        d->lp += (x - d->lp) * 0.36f;           /* the snares: between ~3 and ~8 kHz */
        d->bp += (x - d->lp - d->bp) * 0.66f;
        d->lp2 += (d->bp - d->lp2) * 0.58f;
        y = 0.62f * jp_clip((1.35f * dr_sin(d->ph) + 0.48f * dr_sin(d->ph2)) * d->env) + d->lp2 * d->bell * (1.0f - d->fall) * 0.88f + x * d->env2 * 0.35f;
        break;
    case DR_LT:
        d->ph = dr_wrap(d->ph + d->inc * (1.0f + d->sweep * d->drop));
        d->drop *= d->kdrop; d->fall *= d->kfall;
        if (d->t < DR_MS(70)) d->env *= 0.99985f / d->k;
        y = 0.9f * jp_clip(1.2f * (dr_sin(d->ph) + (0.06f + 0.5f * d->fall) * dr_over(d->ph, 2.0f) + (0.13f + 0.1f * d->fall) * dr_over(d->ph, 3.0f)) * d->env)
          + dr_noise() * (d->env2 * 0.3f + d->env * 0.01f);
        break;
    case DR_CP:                                 /* three bursts and a longer one, and a room that darkens */
        if (d->t == DR_MS(11) || d->t == DR_MS(23) || d->t == DR_MS(32)) d->env = 1.0f;
        if (d->t == DR_MS(32)) { d->env2 = 0.5f; d->fall = 0.14f; }
        x = dr_noise();
        hp = x * (d->env + d->env2);
        d->lp += d->f * d->bp;
        hp = hp - d->lp - 0.9f * d->bp;
        d->bp += d->f * hp;
        d->lp2 += d->f * d->bp2;
        d->bp2 += d->f * (x * d->fall - d->lp2 - 0.3f * d->bp2);
        d->fall *= d->kfall;
        y = 1.25f * (d->bp + hp * 0.03f + d->bp2);
        break;
    case DR_RS:
        d->ph = dr_wrap(d->ph + d->inc); d->ph2 = dr_wrap(d->ph2 + d->inc2); d->ph3 = dr_wrap(d->ph3 + d->inc3);
        x = 3.3f * dr_sin(d->ph) * d->env + 5.4f * dr_sin(d->ph2) * d->fall + 2.55f * dr_sin(d->ph3) * d->env2;
        x = x > 0.0f ? jp_clip(x) : 0.685f * jp_clip(x * 1.46f);       /* (it gives way sooner downwards) */
        x += dr_noise() * d->drop * 0.5f;
        d->fall *= d->kfall; d->drop *= d->kdrop;
        d->lp += (x - d->lp) * 0.0176f;         /* without what is under ~125 Hz */
        y = (x - d->lp) * 0.66f;
        break;
    case DR_CB:
        d->ph = dr_wrap(d->ph + d->inc); d->ph2 = dr_wrap(d->ph2 + d->inc2);
        x = ((d->ph < 0.5f ? 1.0f : -1.0f) + (d->ph2 < 0.5f ? 1.0f : -1.0f)) * (0.6f * d->env + 0.4f * d->env2);
        d->lp += d->f * d->bp;
        hp = x - d->lp - 0.5f * d->bp;
        d->bp += d->f * hp;
        y = d->bp * 0.42f;
        break;
    }
    return y;
}

/* its two hats, n frames: a cymbal, which is noise with some tones in it, between 4 and 10 kHz, dense (so clipped a little), and a clank when closed */
static void dr_hats_hard(float *L, float *R, uint32_t n)
{
    static float h[4];
    jp_drum_t *c = &dr[DR_CH], *o = &dr[DR_OH];
    float ht = (float)jp_dk[0][c->on ? DR_CH : DR_OH] * (1.0f / 127.0f), hm = (0.8f + 0.4f * ht) / JP_SR;
    uint32_t i, j;
    for (j = 0; j < n; j++) {
        float m = 0.0f, x, yc, yo;
        for (i = 0; i < 6u; i++) {
            hat_ph[i] = dr_wrap(hat_ph[i] + HAT_H[i] * hm);
            m += hat_ph[i] < 0.5f ? 1.0f : -1.0f;
        }
        x = m * 0.16f + dr_noise() * 0.9f;
        h[0] = 0.58f * (h[0] + x - h[1]); h[1] = x;
        h[2] += (h[0] - h[2]) * 0.76f;
        h[3] += (h[2] - h[3]) * 0.76f;
        x = jp_clip(2.2f * h[3]) * 0.21f;
        yc = c->on ? (x * c->env + 0.07f * dr_sin(c->ph) * c->env2) * c->vel : 0.0f;
        yo = o->on ? x * o->env * o->vel : 0.0f;
        c->ph = dr_wrap(c->ph + 330.0f / JP_SR);
        c->env *= c->k; c->env2 *= c->k2;
        o->env *= o->t++ < DR_MS(45) ? 0.9999f : o->k;
        L[j] += yc * (1.0f - DR_PAN[DR_CH]) + yo * (1.0f - DR_PAN[DR_OH]);
        R[j] += yc * (1.0f + DR_PAN[DR_CH]) + yo * (1.0f + DR_PAN[DR_OH]);
    }
}

static void dr_start(uint32_t i)
{
    jp_drum_t *d = &dr[i];
    float t = (float)jp_dk[0][i] * (1.0f / 127.0f), dc = (float)jp_dk[1][i] * (1.0f / 127.0f);
    float lv = (float)jp_dk[2][i] * (1.0f / 127.0f), dk = jp_exp2(dc * 4.0f - 2.0f);   /* 0.25 .. 4 */
    d->on = 1;
    d->t = 0;
    d->vel = dr_pvel[i] * lv * lv * 1.25f;
    d->env = 1.0f;
    d->env2 = 1.0f;
    d->hard = jp_hard;
    if (d->hard) { dr_start_hard(d, i, t, dc, dk); return; }
    if (i == DR_CH || i == DR_OH) hat_hard = 0;
    switch (i) {
    case DR_BD:
        d->inc = (38.0f + t * 42.0f) / JP_SR;
        d->ph = 0.0f;
        d->k = dr_k(0.07f * jp_exp2(dc * 4.6f));   /* 70 ms .. 1.7 s: long ones are the booming bass */
        d->drop = 1.0f; d->kdrop = dr_k(0.006f);
        d->k2 = dr_k(0.0012f);
        break;
    case DR_SD:
        d->inc = (150.0f + t * 160.0f) / JP_SR; d->inc2 = d->inc * 1.62f;
        d->k = dr_k(0.06f * dk);
        d->k2 = dr_k(0.07f * dk);
        d->lp = 0.0f;
        break;
    case DR_LT:
        d->inc = (70.0f + t * 130.0f) / JP_SR;
        d->k = dr_k(0.16f * dk);
        d->drop = 1.0f; d->kdrop = dr_k(0.03f);
        d->k2 = dr_k(0.004f);
        break;
    case DR_CP:
        d->f = 6.2831853f * (850.0f + t * 900.0f) / JP_SR;
        d->k = dr_k(0.003f);
        d->k2 = dr_k(0.12f * dk);
        d->env2 = 0.0f;
        break;
    case DR_RS:
        d->inc = (1450.0f + t * 500.0f) / JP_SR; d->inc2 = (440.0f + t * 120.0f) / JP_SR;
        d->ph = d->ph2 = 0.0f;
        d->k = dr_k(0.012f * dk);
        break;
    case DR_CB:
        d->inc = 540.0f * (0.8f + 0.4f * t) / JP_SR; d->inc2 = 800.0f * (0.8f + 0.4f * t) / JP_SR;
        d->f = 6.2831853f * 2640.0f * (0.8f + 0.4f * t) / JP_SR;
        d->k = dr_k(0.006f);
        d->k2 = dr_k(0.09f * dk);
        break;
    case DR_CH:
        d->k = dr_k(0.022f * dk);
        dr[DR_OH].k = dr_k(0.004f);             /* the closed hat chokes the open one */
        break;
    case DR_OH:
        d->k = dr_k(0.2f * dk);
        break;
    }
}

static void drums_render(uint32_t n)
{
    uint32_t sb, nsb = n / JP_SUB, i, j;
    float hpk = 0.62f;                          /* the hats' high-pass: ~7 kHz */
    for (j = 0; j < n; j++) dbufL[j] = dbufR[j] = 0.0f;
    for (sb = 0; sb < nsb; sb++) {
        float *L = dbufL + sb * JP_SUB, *R = dbufR + sb * JP_SUB;
        uint32_t hats;
        for (i = 0; i < DR_N; i++)
            if (dr_pend[i] && dr_pend[i] - 1u <= sb) { dr_pend[i] = 0; dr_start(i); }
        for (i = 0; i < DR_N; i++) {
            jp_drum_t *d = &dr[i];
            float pl = 1.0f - DR_PAN[i], pr = 1.0f + DR_PAN[i], g = d->vel, y = 0.0f, x;
            if (!d->on || i == DR_CH || i == DR_OH) continue;
            for (j = 0; j < JP_SUB; j++) {
                if (d->hard) y = dr_hard(d, i);
                else switch (i) {
                case DR_BD:
                    d->ph += d->inc * (1.0f + 2.4f * d->drop);
                    if (d->ph >= 1.0f) d->ph -= 1.0f;
                    y = jp_clip(1.25f * dr_sin(d->ph) * d->env) + 0.35f * dr_noise() * d->env2;
                    d->drop *= d->kdrop;
                    break;
                case DR_SD:
                    d->ph += d->inc; if (d->ph >= 1.0f) d->ph -= 1.0f;
                    d->ph2 += d->inc2; if (d->ph2 >= 1.0f) d->ph2 -= 1.0f;
                    x = dr_noise();
                    d->lp += (x - d->lp) * 0.18f;   /* the snares: noise above ~1.4 kHz */
                    y = (0.6f * dr_sin(d->ph) + 0.4f * dr_sin(d->ph2)) * d->env * 0.6f + (x - d->lp) * d->env2 * 0.55f;
                    break;
                case DR_LT:
                    d->ph += d->inc * (1.0f + 0.4f * d->drop);
                    if (d->ph >= 1.0f) d->ph -= 1.0f;
                    y = dr_sin(d->ph) * d->env * 0.9f + dr_noise() * d->env2 * 0.15f;
                    d->drop *= d->kdrop;
                    break;
                case DR_CP: {                   /* three quick bursts, then the room */
                    float hp;
                    if (d->t == 441u || d->t == 882u || d->t == 1323u) d->env = 1.0f;
                    if (d->t == 1323u) d->env2 = 0.75f;
                    x = dr_noise() * (d->env + d->env2);
                    d->lp += d->f * d->bp;
                    hp = x - d->lp - 0.55f * d->bp;
                    d->bp += d->f * hp;
                    y = d->bp * 0.9f;
                    break;
                }
                case DR_RS:
                    d->ph += d->inc; if (d->ph >= 1.0f) d->ph -= 1.0f;
                    d->ph2 += d->inc2; if (d->ph2 >= 1.0f) d->ph2 -= 1.0f;
                    y = (dr_sin(d->ph) + 0.6f * dr_sin(d->ph2)) * d->env * 0.6f;
                    break;
                case DR_CB: {
                    float hp;
                    d->ph += d->inc; if (d->ph >= 1.0f) d->ph -= 1.0f;
                    d->ph2 += d->inc2; if (d->ph2 >= 1.0f) d->ph2 -= 1.0f;
                    x = ((d->ph < 0.5f ? 1.0f : -1.0f) + (d->ph2 < 0.5f ? 1.0f : -1.0f)) * (0.6f * d->env + 0.4f * d->env2);
                    d->lp += d->f * d->bp;
                    hp = x - d->lp - 0.7f * d->bp;
                    d->bp += d->f * hp;
                    y = d->bp * 0.45f;
                    break;
                }
                }
                d->env *= d->k;
                d->env2 *= d->k2;
                d->t++;
                y *= g;
                L[j] += y * pl;
                R[j] += y * pr;
            }
            if (d->env < 0.0002f && d->env2 < 0.0002f && !(d->hard && ((i == DR_SD && d->bell > 0.0002f) || (i == DR_CP && d->fall > 0.0002f)))) d->on = 0;
        }
        /* the hats: six square waves, high-passed twice, under the closed and the open envelope */
        hats = dr[DR_CH].on | dr[DR_OH].on;
        if (hats) {
            jp_drum_t *c = &dr[DR_CH], *o = &dr[DR_OH];
            float ht = (float)jp_dk[0][DR_CH] * (1.0f / 127.0f), hm = 0.85f + 0.35f * ht, inc[6];
            for (i = 0; i < 6; i++) inc[i] = HAT_F[i] * hm / JP_SR;
            if (hat_hard) dr_hats_hard(L, R, JP_SUB);
            else for (j = 0; j < JP_SUB; j++) {
                float m = 0.0f, h1, h2, yc, yo;
                for (i = 0; i < 6; i++) {
                    hat_ph[i] += inc[i];
                    if (hat_ph[i] >= 1.0f) hat_ph[i] -= 1.0f;
                    m += hat_ph[i] < 0.5f ? 1.0f : -1.0f;
                }
                m = m * (1.0f / 6.0f) + 0.15f * dr_noise();
                h1 = hpk * (hat_hp1 + m - hat_hp1x); hat_hp1x = m; hat_hp1 = h1;
                h2 = hpk * (hat_hp2 + h1 - hat_hp2x); hat_hp2x = h1; hat_hp2 = h2;
                yc = c->on ? h2 * c->env * c->vel : 0.0f;
                yo = o->on ? h2 * o->env * o->vel : 0.0f;
                c->env *= c->k; o->env *= o->k;
                L[j] += yc * (1.0f - DR_PAN[DR_CH]) + yo * (1.0f - DR_PAN[DR_OH]);
                R[j] += yc * (1.0f + DR_PAN[DR_CH]) + yo * (1.0f + DR_PAN[DR_OH]);
            }
            if (c->env < 0.0002f) c->on = 0;
            if (o->env < 0.0002f) o->on = 0;
        }
    }
}

/* one step of the pattern, from the clock */
static void drums_step(uint32_t step, uint32_t sb)
{
    uint32_t pat = jp_g[G_PATTERN] % DR_PATTERNS, i, bit = 1u << (step & 15u);
    float acc = (float)jp_g[G_ACCENT] * (1.0f / 127.0f);
    float vel = (jp_pat[pat][DR_AC] & bit) ? 1.0f : 1.0f - 0.45f * acc;
    for (i = 0; i < DR_N; i++)
        if (jp_pat[pat][i] & bit) dr_trigger(i, vel, sb);
    jp_dr_step_shown = (uint8_t)(step & 15u);
}

/* the factory patterns and kit (main loop, at start) */
static const char *const DR_FACTORY[DR_PATTERNS][DR_ROWS] = {
    /*  BD                  SD                  LT                  CP                  RS                  CB
        CH                  OH                  AC */
    {"x...x...x...x...", "................", "................", "....x.......x...", "................", "................",
     "xx.xxx.xxx.xxx.x", "..x...x...x...x.", "x...x...x...x..."},                               /* 1 ITALO */
    {"x...x...x...x...", "....x.......x...", "................", "................", "................", "................",
     "x...x...x...x...", "..x...x...x...x.", "....x.......x..."},                               /* 2 DISCO */
    {"x.....x...x.....", "....x.......x...", "................", "....x.......x...", "...x..........x.", "..........x...x.",
     "x.x.x.x.x.x.x.x.", "................", "x.....x.....x..."},                               /* 3 ELECTRO */
    {"x...x...x...x...", "................", "................", "....x.......x...", "......x.......x.", "................",
     "...x...x...x...x", "..x...x...x...x.", "x...x...x...x..."},                               /* 4 HOUSE */
    {"x..x......x.....", "....x.......x...", "................", "................", "................", "................",
     "x.x.x.x.x.x.x.x.", "..............x.", "....x.......x..."},                               /* 5 HIP HOP */
    {"x......x..x.....", "....x.......x...", "............x.x.", "................", "................", "...x.......x....",
     "xxxxxxxxxxxxxxxx", "................", "x...x...x...x..."},                               /* 6 MIAMI */
    {"x...x...x...x...", "................", "x..x..x...x..x..", "................", "..x.....x.x.....", "x.....x.....x...",
     "..x...x...x...x.", "................", "x.......x......."},                               /* 7 CONGA */
    {"x...x...x...x...", "................", "................", "................", "................", "................",
     "................", "................", "................"},                               /* 8 a start */
};
static const uint8_t DR_KIT0[3][DR_N] = {
    {32, 60, 50, 60, 64, 64, 64, 64},           /* tune */
    {64, 50, 60, 50, 50, 50, 50, 60},           /* decay */
    {118, 96, 92, 98, 80, 74, 84, 80},          /* level */
};

static void drums_defaults(void)
{
    uint32_t p, r, s;
    for (p = 0; p < DR_PATTERNS; p++)
        for (r = 0; r < DR_ROWS; r++) {
            uint16_t m = 0;
            for (s = 0; s < 16u; s++) if (DR_FACTORY[p][r][s] == 'x') m |= (uint16_t)(1u << s);
            jp_pat[p][r] = m;
        }
    for (r = 0; r < 3u; r++) for (s = 0; s < DR_N; s++) jp_dk[r][s] = DR_KIT0[r][s];
}

#endif
