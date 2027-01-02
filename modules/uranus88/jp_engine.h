/* SPDX-License-Identifier: GPL-3.0-only */
/* URANUS 16: the sound engine. Sixteen voices of two VCOs (cross mod, sync, PWM), a non-resonant HPF, a resonant
 * 4-pole low-pass with a 12 dB tap, two ADSRs, one LFO with a per-voice delay, a little analog drift per voice,
 * POLY1 / POLY2 / UNISON / SOLO key assign with portamento, an arpeggiator, a 16-step sequencer and a stereo
 * BBD-style chorus.
 *
 * Single-precision floats (the chip's FPU: -mcpu=r3 -mfprev1), every literal with an f. Everything that touches a
 * voice runs in the render (the audio interrupt): the main loop only queues key events and writes the patch's
 * values, which the render reads once per block. Voices 4..7 render on the second core when the host lends it.
 * Control (envelopes, LFO, pitch, the filter's coefficients) is computed every JP_SUB frames, the level ramps
 * across them. */
#ifndef JP_ENGINE_H
#define JP_ENGINE_H
#include <stdint.h>
#include "jp_params.h"

#define JP_SR      44100.0f
#define JP_SUB     32u                          /* frames per control step (0.7 ms) */
#define JP_SUBT    (32.0f / 44100.0f)           /* its length in seconds */
#define JP_NV      16u
#define JP_MAXN    512u                         /* the longest render() block handled in one go */
#define JP_MAXSB   (JP_MAXN / JP_SUB)

/* ------------------------------------------------------------------------------------------------ maths */
typedef union { float f; uint32_t u; int32_t i; } jp_fu_t;

static inline float jp_exp2(float x)            /* 2^x, ~1e-5 relative, x in -60..60 */
{
    jp_fu_t r;
    int32_t i;
    float f, p;
    if (x < -60.0f) x = -60.0f;
    if (x > 60.0f) x = 60.0f;
    i = (int32_t)x;
    if ((float)i > x) i--;
    f = x - (float)i;
    p = 1.0f + f * (0.6931472f + f * (0.2402265f + f * (0.0555041f + f * (0.0096181f + f * 0.0013334f))));
    r.f = p;
    r.u += (uint32_t)i << 23;
    return r.f;
}

static inline float jp_sqrt1(float a)          /* sqrt(a) for 0.1..1 (Newton) */
{
    float s = 0.5f + 0.5f * a;
    s = 0.5f * (s + a / s); s = 0.5f * (s + a / s);
    return 0.5f * (s + a / s);
}
static inline float jp_tan(float x)             /* tan(x) for 0..1.35 (Pade [3/2]) */
{
    float x2 = x * x;
    return x * (15.0f - x2) / (15.0f - 6.0f * x2);
}

static inline float jp_clip(float x)            /* a soft clip: linear-ish to ~0.6, 1 at 1.5 */
{
    if (x > 1.5f) return 1.0f;
    if (x < -1.5f) return -1.0f;
    return x - 0.148148f * x * x * x;
}

static inline float jp_absf(float x) { return x < 0.0f ? -x : x; }

static uint32_t jp_rng = 0x9E3779B9u;
static inline uint32_t jp_rand(void)
{
    uint32_t x = jp_rng;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    return jp_rng = x;
}
static inline float jp_randf(void) { return (float)(int32_t)jp_rand() * (1.0f / 2147483648.0f); }   /* -1..1 */

static inline float jp_blep(float t, float dt)  /* the polyBLEP residual at phase t (0..1), step dt */
{
    if (t < dt) {
        float x = t / dt;
        return x + x - x * x - 1.0f;
    }
    if (t > 1.0f - dt) {
        float x = (t - 1.0f) / dt;
        return x * x + x + x + 1.0f;
    }
    return 0.0f;
}

/* ------------------------------------------------------------------------------------------------ state */
typedef struct {
    uint8_t sb, type, note, vel, from, layer;
    float uni, vlev;                            /* ON / LEGATO: the voice's detune (semitones) and level */
} jp_vev_t;
enum { EV_ON = 1, EV_OFF, EV_LEGATO, EV_TRIG };     /* TRIG: LEGATO with a new attack */

typedef struct {
    /* logical state: what the events queued so far leave (the key assign's view) */
    uint8_t lnote, lgate;
    uint32_t age;
    /* events for this block, in order */
    uint8_t nev;
    jp_vev_t ev[6];
    /* the voice */
    uint8_t note, gate, st1, st2, st3, layer, llayer;   /* its layer, as playing and as assigned */
    float krnd;                                 /* LFO KEY: this note's random value */
    uint8_t clean;                              /* its phases and filter were set for a clean start: take them up */
    uint8_t lkey;                               /* the key that started it (DUO, CHORD, the subs: not its note) */
    float vlev;
    float vel, pitch, target, uni;
    float p1, p2, o2;
    uint32_t nz;
    float s1, s2, s3, s4, hpz;
    float e1, e2, e3, amp, fade;
    float drift, dvel, cutoff_off, det_off, pan_l, pan_r;
} jp_voice_t;

/* what the render derives from the patch once per block (shared by both cores, read only while they run) */
typedef struct {
    float tune, bend, wheel;
    float lfo_vco, env_vco, xmod, pwm_lfo, pwm_env, pwm_man, pw2_lfo, pw2_env, pw2_man;
    uint8_t w1, w2, dest, sync, slope, vcfenv, nv, uni, keyr, env3;   /* uni: UNISON; keyr: the LFO is KEY; env3: ENV-3 has its own values */
    float r1, r2, fine;
    float m1, m2, hp_k, level;
    float cut, res_k, comp, envmod, vcflfo, keyflw, vcfvel;
    float a1t, d1t, s1, r1t, a2t, d2t, s2, r2t, a3t, d3t, s3, r3t, envkf;
    float ka1, kd1, kr1, ka2, kd2, kr2, ka3, kd3, kr3;         /* the envelopes' coefficients (no key follow), once per block */
    float trem, vcavel, glide_k, analog, delay_k, spread;
    float lfo[JP_MAXSB + 1];                    /* the LFO at each control step */
    float vib[JP_MAXSB + 1];                    /* aftertouch's vibrato (semitones) at each control step */
} jp_ctl_t;

static jp_voice_t jv[JP_NV];
static jp_ctl_t jcl[2];                         /* UPPER, LOWER */
static float bufL[2][JP_MAXN], bufR[2][JP_MAXN];

/* the patch and the global values (written by the main loop) */
static volatile uint8_t jp_p[NP];
static volatile uint8_t jp_g[NG];

/* ------------------------------------------------------------------------------------------------ voices */
static float env_k(float t, float tau_div)      /* a one-pole coefficient per control step for a time t */
{
    float tau = t / tau_div;
    if (tau < 0.00005f) return 1.0f;
    return 1.0f - jp_exp2(-1.442695f * JP_SUBT / tau);
}

static inline float par_time(uint8_t v)         /* 0..127 -> 1 ms .. 12 s */
{
    return 0.001f * jp_exp2((float)v * 0.10669f);
}

static float key_rnd[2];                        /* LFO KEY: the last key's random value, per layer */
static void voice_event(jp_voice_t *v, const jp_vev_t *e)
{
    const jp_ctl_t *c;
    if (e->type == EV_OFF) {
        if (v->note == e->note || !v->gate) {
            v->gate = 0;
            if (v->st1) v->st1 = 4;
            if (v->st2) v->st2 = 4;
            if (v->st3) v->st3 = 4;
        }
        return;
    }
    if (e->type == EV_ON) v->layer = e->layer;  /* (a voice keeps its layer for the note's whole life) */
    v->uni = e->uni;
    v->vlev = e->vlev;
    v->krnd = key_rnd[v->layer & 1u];
    c = &jcl[v->layer];
    v->target = (float)e->note;
    if (e->type != EV_ON && v->gate) {          /* on from the note before: its pitch and its envelopes go on */
        if (c->glide_k >= 1.0f) v->pitch = v->target;
        v->note = e->note;
        if (e->type == EV_TRIG) {               /* (UNI TR, SOLO TR: with an attack of its own) */
            v->vel = (float)e->vel * (1.0f / 127.0f);
            v->st1 = v->st2 = v->st3 = 1;
            v->fade = c->delay_k < 1.0f ? 0.0f : 1.0f;
        }
        return;
    }
    v->pitch = (c->glide_k < 1.0f && e->from < 128u) ? (float)e->from : v->target;
    v->note = e->note;
    v->gate = 1;
    v->vel = (float)e->vel * (1.0f / 127.0f);
    v->st1 = v->st2 = v->st3 = 1;               /* from the level they are at, as an analog envelope */
    if (c->delay_k < 1.0f) v->fade = 0.0f; else v->fade = 1.0f;
    if (v->e2 < 0.001f) {                       /* a fresh start: the oscillators where an analog voice might be */
        v->p1 = (float)(jp_rand() >> 9) * (1.0f / 8388608.0f);
        v->p2 = (float)(jp_rand() >> 9) * (1.0f / 8388608.0f);
        if (c->uni) {                           /* UNISON: every voice from its own place (all from one, they would add up */
            uint32_t i = (uint32_t)(v - jv), q = i * i * 128u / JP_NV;      /* to one voice 16 times as loud), spread as */
            v->p1 = (float)(q & 255u) * (1.0f / 256.0f);        /* squares: every overtone adds up alike, every note too */
            v->p2 = (float)((q + 16u * i + 90u) & 255u) * (1.0f / 256.0f);
            v->s1 = v->s2 = v->s3 = v->s4 = v->hpz = 0.0f;
            v->clean = 1;
        } else if (c->a2t < 0.012f && e->uni == 0.0f && v->note < 72u) {   /* a quick low note: from where the waves cross zero, */
            v->p1 = c->w1 == W1_TRI ? 0.75f : c->w1 == W1_SAW ? 0.5f : 0.0f;   /* rising (a pulse: its high half, so */
            v->p2 = c->w2 == W2_PULSE ? 0.0f : 0.5f;            /* that it adds to a saw), and an empty filter: no click, */
                                                                /* and every note starts alike */
            v->s1 = v->s2 = v->s3 = v->s4 = v->hpz = 0.0f;
            v->clean = 1;
        }
    }
}

/* one voice over n frames into L/R (n a multiple of JP_SUB, sb0 = the first control step's index) */
/* L1, R1: where layer 1 plays while the sequence has effects of its own; otherwise L0, R0 */
static void voice_render(jp_voice_t *v, float *L0, float *R0, float *L1, float *R1, uint32_t n)
{
    const float inc0 = 440.0f / JP_SR;
    uint32_t sb, nsb = n / JP_SUB, ei = 0;
    float p1 = v->p1, p2 = v->p2, o2 = v->o2;
    float s1 = v->s1, s2 = v->s2, s3 = v->s3, s4 = v->s4, hpz = v->hpz;
    float amp = v->amp;
    uint32_t nz = v->nz | 1u;
    const jp_ctl_t *c = &jcl[v->layer];

    for (sb = 0; sb < nsb; sb++) {
        float lfo, kf, a1, d1, r1, a2, d2, r2, a3, d3, r3, semi, n1, n2, inc1, inc2, pw, pw2, oct, fc, g, G, b, G2, G3, G4;
        float k, inv, amp_to, damp, comp, tmp;
        float *L, *R;
        uint32_t i;
        while (ei < v->nev && v->ev[ei].sb <= sb)
            voice_event(v, &v->ev[ei++]);
        if (v->clean) { v->clean = 0; p1 = v->p1; p2 = v->p2; s1 = s2 = s3 = s4 = hpz = 0.0f; }
        c = &jcl[v->layer];
        L = v->layer ? L1 : L0; R = v->layer ? R1 : R0;
        if (!v->st2 && amp < 0.00001f) {       /* silent: skip the rest of this block's audio */
            amp = 0.0f;
            continue;
        }
        lfo = c->keyr ? v->krnd : c->lfo[sb];

        /* envelopes (key follow shortens them up the keyboard) */
        if (c->envkf > 0.0f) {                  /* key follow: this note's own coefficients */
            kf = jp_exp2(-c->envkf * ((float)v->note - 60.0f) * (1.0f / 24.0f));
            a1 = env_k(c->a1t * kf, 1.466f); d1 = env_k(c->d1t * kf, 4.6f); r1 = env_k(c->r1t * kf, 4.6f);
            a2 = env_k(c->a2t * kf, 1.466f); d2 = env_k(c->d2t * kf, 4.6f); r2 = env_k(c->r2t * kf, 4.6f);
            if (c->env3) { a3 = env_k(c->a3t * kf, 1.466f); d3 = env_k(c->d3t * kf, 4.6f); r3 = env_k(c->r3t * kf, 4.6f); }
            else a3 = d3 = r3 = 0.0f;
        } else {
            a1 = c->ka1; d1 = c->kd1; r1 = c->kr1; a2 = c->ka2; d2 = c->kd2; r2 = c->kr2;
            a3 = c->ka3; d3 = c->kd3; r3 = c->kr3;
        }
        if (v->st1 == 1) { v->e1 += (1.3f - v->e1) * a1; if (v->e1 >= 1.0f) { v->e1 = 1.0f; v->st1 = 2; } }
        else if (v->st1 == 2) { v->e1 += (c->s1 - v->e1) * d1; }
        else if (v->st1 == 4) { v->e1 -= v->e1 * r1; if (v->e1 < 0.0003f) { v->e1 = 0.0f; v->st1 = 0; } }
        if (v->st2 == 1) { v->e2 += (1.3f - v->e2) * a2; if (v->e2 >= 1.0f) { v->e2 = 1.0f; v->st2 = 2; } }
        else if (v->st2 == 2) { v->e2 += (c->s2 - v->e2) * d2; }
        else if (v->st2 == 4) { v->e2 -= v->e2 * r2; if (v->e2 < 0.0003f) { v->e2 = 0.0f; v->st2 = 0; } }
        if (!c->env3) { v->e3 = v->e1; v->st3 = v->st1; }       /* =ENV-1 */
        else if (v->st3 == 1) { v->e3 += (1.3f - v->e3) * a3; if (v->e3 >= 1.0f) { v->e3 = 1.0f; v->st3 = 2; } }
        else if (v->st3 == 2) { v->e3 += (c->s3 - v->e3) * d3; }
        else if (v->st3 == 4) { v->e3 -= v->e3 * r3; if (v->e3 < 0.0003f) { v->e3 = 0.0f; v->st3 = 0; } }

        /* LFO delay, glide, drift */
        if (v->fade < 1.0f) { v->fade += c->delay_k; if (v->fade > 1.0f) v->fade = 1.0f; }
        v->pitch += (v->target - v->pitch) * c->glide_k;
        /* slow drift: a new random target about every 2 s, glided to over ~0.8 s (rate-independent) */
        if (jp_randf() < JP_SUBT * 1.0f - 1.0f) v->dvel = jp_randf();
        v->drift += (v->dvel - v->drift) * (JP_SUBT * 1.25f);

        /* pitch */
        semi = v->pitch + c->tune + c->bend + v->uni + v->drift * c->analog * 0.03f + c->vib[sb];
        tmp = lfo * v->fade * c->lfo_vco + c->lfo[sb] * c->wheel + v->e3 * c->env_vco;
        n1 = semi + c->r1 + (c->dest != MD_VCO2 ? tmp : 0.0f);
        n2 = semi + c->r2 + c->fine + v->det_off * c->analog + (c->dest != MD_VCO1 ? tmp : 0.0f);
        inc1 = inc0 * jp_exp2((n1 - 69.0f) * (1.0f / 12.0f));
        inc2 = inc0 * jp_exp2((n2 - 69.0f) * (1.0f / 12.0f));
        if (inc1 > 0.45f) inc1 = 0.45f;
        if (inc2 > 0.45f) inc2 = 0.45f;
        pw = c->pwm_man + c->pwm_lfo * (0.5f + 0.5f * lfo) * v->fade + c->pwm_env * v->e3;
        if (pw > 0.48f) pw = 0.48f;
        pw = 0.5f - pw;                         /* 0.5 (square) .. 0.02 */
        pw2 = c->pw2_man + c->pw2_lfo * (0.5f + 0.5f * lfo) * v->fade + c->pw2_env * v->e3;     /* VCO-2's */
        if (pw2 > 0.48f) pw2 = 0.48f;
        pw2 = 0.5f - pw2;

        /* VCF */
        oct = c->cut + c->envmod * (c->vcfenv == 2u ? v->e3 : c->vcfenv ? v->e2 : v->e1) + c->vcflfo * lfo * v->fade
            + c->keyflw * ((float)v->note - 60.0f) * (1.0f / 12.0f) + c->vcfvel * (v->vel - 0.6f)
            + v->cutoff_off * c->analog;
        fc = 16.0f * jp_exp2(oct);
        if (fc > 0.42f * JP_SR) fc = 0.42f * JP_SR;
        if (fc < 8.0f) fc = 8.0f;
        g = jp_tan(3.14159265f * fc / JP_SR);
        b = 1.0f / (1.0f + g);
        G = g * b;
        G2 = G * G; G3 = G2 * G; G4 = G3 * G;
        k = c->res_k;
        inv = 1.0f / (1.0f + k * G4);
        comp = 1.0f + c->comp * k;

        /* VCA */
        amp_to = v->e2 * c->level * v->vlev * (1.0f - c->vcavel * (1.0f - v->vel))
               * (1.0f - c->trem * (0.5f + 0.5f * lfo) * v->fade);
        damp = (amp_to - amp) * (1.0f / (float)JP_SUB);

        for (i = 0; i < JP_SUB; i++) {
            float o1, x, S, u, y, di1, w;
            uint32_t j = sb * JP_SUB + i, wrap = 0;
            di1 = inc1 + c->xmod * inc1 * o2;
            if (di1 < 0.0f) di1 = 0.0f;
            if (di1 > 0.45f) di1 = 0.45f;
            p1 += di1;
            if (p1 >= 1.0f) { p1 -= 1.0f; wrap = 1; }
            switch (c->w1) {
            case W1_SAW: o1 = 2.0f * p1 - 1.0f - jp_blep(p1, di1); break;
            case W1_PULSE:
            case W1_SQR: {
                float q = c->w1 == W1_SQR ? 0.5f : pw, t2 = p1 - q;
                if (t2 < 0.0f) t2 += 1.0f;
                o1 = (p1 < q ? 1.0f : -1.0f) + jp_blep(p1, di1) - jp_blep(t2, di1);
                break;
            }
            default: o1 = 4.0f * jp_absf(p1 - 0.5f) - 1.0f; break;
            }
            if (c->sync && wrap) {
                p2 = di1 > 0.0f ? p1 / di1 * inc2 : 0.0f;
            } else {
                p2 += inc2;
                if (p2 >= 1.0f) p2 -= 1.0f;
            }
            switch (c->w2) {
            case W2_SAW: o2 = 2.0f * p2 - 1.0f - jp_blep(p2, inc2); break;
            case W2_PULSE: {
                float t2 = p2 - pw2;
                if (t2 < 0.0f) t2 += 1.0f;
                o2 = (p2 < pw2 ? 1.0f : -1.0f) + jp_blep(p2, inc2) - jp_blep(t2, inc2);
                break;
            }
            case W2_NOISE:
                nz ^= nz << 13; nz ^= nz >> 17; nz ^= nz << 5;
                o2 = (float)(int32_t)nz * (1.0f / 2147483648.0f);
                break;
            default: w = 2.0f * p2 - 1.0f; o2 = 4.0f * w * (1.0f - jp_absf(w)); break;
            }
            x = o1 * c->m1 + o2 * c->m2;
            if (c->hp_k > 0.0f) {               /* the HPF: what is left above its corner */
                hpz += (x - hpz) * c->hp_k;
                x -= hpz;
            }

            /* the ladder: solved for its feedback (zero delay), the input soft clipped */
            S = b * (G3 * s1 + G2 * s2 + G * s3 + s4);
            u = jp_clip((x * comp - k * S) * inv);
            w = (u - s1) * G; y = w + s1; s1 = y + w;
            w = (y - s2) * G; y = w + s2; s2 = y + w;
            if (c->slope) {                     /* 12 dB: the second stage's output */
                float y2 = y;
                w = (y - s3) * G; y = w + s3; s3 = y + w;
                w = (y - s4) * G; y = w + s4; s4 = y + w;
                y = y2;
            } else {
                w = (y - s3) * G; y = w + s3; s3 = y + w;
                w = (y - s4) * G; y = w + s4; s4 = y + w;
            }
            amp += damp;
            y *= amp;
            L[j] += y * v->pan_l;
            R[j] += y * v->pan_r;
        }
        amp = amp_to;
    }
    while (ei < v->nev)                         /* (events past the block: none, by construction) */
        voice_event(v, &v->ev[ei++]);
    v->nev = 0;
    /* a denormal guard on the states */
    if (jp_absf(s1) < 1e-15f) s1 = 0.0f;
    if (jp_absf(s2) < 1e-15f) s2 = 0.0f;
    if (jp_absf(s3) < 1e-15f) s3 = 0.0f;
    if (jp_absf(s4) < 1e-15f) s4 = 0.0f;
    v->p1 = p1; v->p2 = p2; v->o2 = o2;
    v->s1 = s1; v->s2 = s2; v->s3 = s3; v->s4 = s4; v->hpz = hpz;
    v->amp = amp; v->nz = nz;
}

/* ------------------------------------------------------------------------------------------------ key assign */
/* Two layers, as the original's panel had them: UPPER (the patch on the panel) and LOWER (G_LOWER). WHOLE gives
 * every voice to UPPER; SPLIT and DUAL give half the voices to each (UPPER on core 0, LOWER on core 1: 8 + 8). A layer
 * assigns its own voices by its own patch's KEY ASSIGN. */
static const uint8_t ORDER[JP_NV] = {0, 8, 1, 9, 2, 10, 3, 11, 4, 12, 5, 13, 6, 14, 7, 15};   /* alternating cores */
typedef struct {
    uint32_t rr;
    uint8_t stack[16], nstack, last, mode, nv;
    uint8_t vl[JP_NV];                          /* its voices */
    uint8_t held[16], sus[16];                  /* bitmaps of 128 notes */
    uint8_t trig;                               /* UNI TR, SOLO TR: each key its own attack */
} jp_layer_t;
static jp_layer_t LA[2] = {{0, {0}, 0, 255, 255, 8, {0}, {0}, {0}, 0}, {0, {0}, 0, 255, 255, 0, {0}, {0}, {0}, 0}};
static uint32_t as_age;
static uint8_t as_sustain, as_km = 255, as_split;
static int8_t as_lowoff;
static volatile uint8_t jp_p2[NP];              /* the LOWER patch (the main loop copies it) */

static const volatile uint8_t *lay_p(uint32_t L) { return L ? jp_p2 : jp_p; }

static void vev2(jp_voice_t *v, uint32_t L, uint8_t sb, uint8_t type, uint8_t note, uint8_t vel, uint8_t key,
                 float uni, float vlev)
{
    jp_vev_t *e = &v->ev[v->nev >= 6 ? 5 : v->nev];  /* full: the last one gives way */
    e->sb = sb; e->type = type; e->note = note; e->vel = vel; e->from = LA[L].last; e->layer = (uint8_t)L;
    e->uni = uni; e->vlev = vlev;
    if (v->nev < 6) v->nev++;
    if (type == EV_OFF) v->lgate = 0;
    else { v->lgate = 1; v->lnote = note; v->lkey = key; v->llayer = (uint8_t)L; v->age = ++as_age; }
}
static void vev(jp_voice_t *v, uint32_t L, uint8_t sb, uint8_t type, uint8_t note, uint8_t vel)
{
    vev2(v, L, sb, type, note, vel, note, 0.0f, 1.0f);
}

/* VOICE DEPTH (P_VDEPTH), as on a prologue: POLY two voices a key (DUO), the second louder and wider as it
 * turns; SOLO sub oscillators an octave and two below; UNISON the detune; CHORD the chord a key plays */
static const int8_t CHORDS_IV[14][4] = {
    {0, 7, 12, -1}, {0, 2, 7, -1}, {0, 3, 7, -1}, {0, 4, 7, -1}, {0, 5, 7, -1}, {0, 3, 7, 10}, {0, 4, 7, 10},
    {0, 5, 7, 10}, {0, 4, 7, 11}, {0, 4, 8, -1}, {0, 3, 6, -1}, {0, 3, 6, 10}, {0, 3, 7, 11}, {0, 4, 6, 11}};
static float la_depth(uint32_t L) { return (float)lay_p(L)[P_VDEPTH] * (1.0f / 127.0f); }

static void la_mono_play(uint32_t L, uint8_t sb, uint8_t note, uint8_t vel, uint8_t on)   /* on: how it joins a note held */
{
    jp_layer_t *a = &LA[L];
    float d = la_depth(L);
    uint32_t i, nv;
    if (a->mode == AS_SOLO) {                   /* the note, then subs: -1 octave, -2 octaves */
        nv = 1u + (d > 0.0f ? 1u : 0u) + (d > 0.5f ? 1u : 0u);
        if (nv > a->nv) nv = a->nv;
        for (i = 0; i < nv; i++) {
            jp_voice_t *v = &jv[a->vl[i]];
            int32_t n = (int32_t)note - 12 * (int32_t)i;
            float lv = i == 0u ? 1.0f : i == 1u ? (d * 2.0f > 1.0f ? 1.0f : d * 2.0f) : d * 2.0f - 1.0f;
            if (n < 0) n += 12;
            vev2(v, L, sb, v->lgate && v->llayer == L ? on : EV_ON, (uint8_t)n, vel, note, 0.0f, lv);
        }
        for (; i < a->nv; i++)                  /* subs turned down: their voices let go */
            if (jv[a->vl[i]].lgate) vev(&jv[a->vl[i]], L, sb, EV_OFF, jv[a->vl[i]].lnote, 0);
        return;
    }
    nv = a->nv;
    {                                           /* UNISON: every voice, spread up to +-50 cents; past 8 voices each */
        float lv = nv > 8u ? 0.5f + 4.0f / (float)nv : 1.0f;   /* a little softer (~1/sqrt): as loud as 8 */
        for (i = 0; i < nv; i++) {
            jp_voice_t *v = &jv[a->vl[i]];
            float u = nv > 1u ? d * 0.5f * ((float)i - 0.5f * (float)(nv - 1u)) / (0.5f * (float)(nv - 1u)) : 0.0f;
            vev2(v, L, sb, v->lgate && v->llayer == L ? on : EV_ON, note, vel, note, u, lv);
        }
    }
}

static uint32_t la_pick(uint32_t L)             /* a voice for a new note: silent, else releasing, else the oldest */
{
    jp_layer_t *a = &LA[L];
    uint32_t i, pick = 0, nv = a->nv, best = 0xFFFFFFFFu;
    for (i = 0; i < nv; i++) {
        uint32_t idx = a->mode == AS_POLY1 ? (a->rr + 1u + i) % nv : i;
        jp_voice_t *v = &jv[a->vl[idx]];
        uint32_t score;
        if (v->lgate) score = 0x80000000u + (v->age & 0x7FFFFFFFu);   /* gated: the oldest, last of all */
        else if (!v->st2 && !v->nev) score = i;                        /* silent */
        else score = 0x1000u + i;                                     /* releasing */
        if (score < best) { best = score; pick = idx; }
    }
    if (a->mode == AS_POLY1) a->rr = pick;
    return a->vl[pick];
}

static void la_on(uint32_t L, uint8_t note, uint8_t vel, uint8_t sb)
{
    jp_layer_t *a = &LA[L];
    uint32_t i, nv = a->nv;
    float d = la_depth(L);
    if (note > 127u || !nv) return;
    key_rnd[L] = jp_randf();
    a->held[note >> 3] |= (uint8_t)(1u << (note & 7u));
    a->sus[note >> 3] &= (uint8_t)~(1u << (note & 7u));
    if (a->mode == AS_UNISON || a->mode == AS_SOLO) {
        for (i = 0; i < a->nstack; i++)
            if (a->stack[i] == note) break;
        if (i < a->nstack) { for (; i + 1u < a->nstack; i++) a->stack[i] = a->stack[i + 1u]; a->nstack--; }
        if (a->nstack >= 16u) { for (i = 0; i < 15u; i++) a->stack[i] = a->stack[i + 1u]; a->nstack = 15; }
        a->stack[a->nstack++] = note;
        la_mono_play(L, sb, note, vel, a->trig ? EV_TRIG : EV_LEGATO);
        a->last = note;
        return;
    }
    if (a->mode != AS_CHORD && d <= 0.0f)       /* the same note again: its own voice, as before */
        for (i = 0; i < nv; i++) {
            jp_voice_t *v = &jv[a->vl[i]];
            if (v->lnote == note && v->lkey == note && (v->lgate || v->e2 > 0.0f)) {
                vev(v, L, sb, EV_ON, note, vel);
                a->last = note;
                return;
            }
        }
    for (i = 0; i < JP_NV; i++)                 /* the same key again (DUO, CHORD): let its voices go first */
        if (jv[i].lgate && jv[i].lkey == note && jv[i].llayer == L) vev(&jv[i], L, sb, EV_OFF, jv[i].lnote, 0);
    if (a->mode == AS_CHORD) {                  /* the chord VOICE DEPTH chooses, a voice a note */
        const int8_t *iv = CHORDS_IV[(uint32_t)(d * 13.99f)];
        for (i = 0; i < 4u && iv[i] >= 0; i++) {
            int32_t n = (int32_t)note + iv[i];
            if (n < 128) vev2(&jv[la_pick(L)], L, sb, EV_ON, (uint8_t)n, vel, note, 0.0f, 0.8f);
        }
    } else {
        vev2(&jv[la_pick(L)], L, sb, EV_ON, note, vel, note, 0.0f, 1.0f);
        if (d > 0.0f && nv > 1u)                /* DUO: a second voice, detuned up to 25 cents, louder as it turns */
            vev2(&jv[la_pick(L)], L, sb, EV_ON, note, vel, note, 0.04f + d * 0.21f, 0.35f + d * 0.65f);
        if (d > 0.6f && nv >= 12u)              /* TRIO (12 voices or more): past 60 %, a third, detuned the other way */
            vev2(&jv[la_pick(L)], L, sb, EV_ON, note, vel, note, -(0.04f + d * 0.21f), (d - 0.6f) * 2.5f);
    }
    a->last = note;
}

static void la_off(uint32_t L, uint8_t note, uint8_t sb)
{
    jp_layer_t *a = &LA[L];
    uint32_t i;
    if (note > 127u) return;
    a->held[note >> 3] &= (uint8_t)~(1u << (note & 7u));
    if (as_sustain) { a->sus[note >> 3] |= (uint8_t)(1u << (note & 7u)); return; }
    if (a->mode == AS_UNISON || a->mode == AS_SOLO) {
        uint32_t top;
        for (i = 0; i < a->nstack; i++)
            if (a->stack[i] == note) break;
        if (i == a->nstack) return;
        top = i + 1u == a->nstack;
        for (; i + 1u < a->nstack; i++) a->stack[i] = a->stack[i + 1u];
        a->nstack--;
        if (!a->nstack) {
            for (i = 0; i < JP_NV; i++)
                if (jv[i].lgate && jv[i].llayer == L) vev(&jv[i], L, sb, EV_OFF, jv[i].lnote, 0);
        } else if (top) {
            la_mono_play(L, sb, a->stack[a->nstack - 1u], 100, EV_LEGATO);     /* back to a key still held: no attack */
            a->last = a->stack[a->nstack - 1u];
        }
        return;
    }
    for (i = 0; i < JP_NV; i++)                 /* every voice the key started (DUO, CHORD: more than one) */
        if (jv[i].lgate && jv[i].lkey == note && jv[i].llayer == L)
            vev(&jv[i], L, sb, EV_OFF, jv[i].lnote, 0);
}

static void as_all_off(uint8_t sb)
{
    uint32_t i, L;
    for (i = 0; i < JP_NV; i++)
        if (jv[i].lgate) vev(&jv[i], jv[i].llayer, sb, EV_OFF, jv[i].lnote, 0);
    for (L = 0; L < 2u; L++) {
        LA[L].nstack = 0;
        for (i = 0; i < 16u; i++) LA[L].held[i] = LA[L].sus[i] = 0;
    }
}

/* what the keys, the arpeggiator and the sequencer's first track play: routed by the key mode */
static void as_on(uint8_t note, uint8_t vel, uint8_t sb)
{
    int32_t lo = (int32_t)note + (int32_t)as_lowoff;
    if (as_km == KM_SPLIT) {
        if (note < as_split) { if (lo >= 0 && lo < 128) la_on(1, (uint8_t)lo, vel, sb); }
        else la_on(0, note, vel, sb);
    } else {
        la_on(0, note, vel, sb);
        if (as_km == KM_DUAL && lo >= 0 && lo < 128) la_on(1, (uint8_t)lo, vel, sb);
    }
}

static void as_off(uint8_t note, uint8_t sb)
{
    int32_t lo = (int32_t)note + (int32_t)as_lowoff;
    if (as_km == KM_SPLIT) {
        if (note < as_split) { if (lo >= 0 && lo < 128) la_off(1, (uint8_t)lo, sb); }
        else la_off(0, note, sb);
    } else {
        la_off(0, note, sb);
        if (as_km == KM_DUAL && lo >= 0 && lo < 128) la_off(1, (uint8_t)lo, sb);
    }
}

/* the sequencer's second track: the LOWER layer (WHOLE: the only one), its octave too */
#define KM_LOCK 3u                               /* (below: jp_seqlock) */
static void as_on_lower(uint8_t note, uint8_t vel, uint8_t sb)
{
    int32_t lo = (int32_t)note + (int32_t)as_lowoff;
    if (as_km == KM_WHOLE) la_on(0, note, vel, sb);
    else if (lo >= 0 && lo < 128) la_on(1, (uint8_t)lo, vel, sb);
}
static void as_off_lower(uint8_t note, uint8_t sb)
{
    int32_t lo = (int32_t)note + (int32_t)as_lowoff;
    if (as_km == KM_WHOLE || as_km == KM_LOCK) la_off(0, note, sb);
    else if (lo >= 0 && lo < 128) la_off(1, (uint8_t)lo, sb);
}

static void as_sustain_set(uint8_t on, uint8_t sb)
{
    uint32_t n, L;
    as_sustain = on;
    if (on) return;
    for (L = 0; L < 2u; L++)
        for (n = 0; n < 128u; n++)
            if (LA[L].sus[n >> 3] >> (n & 7u) & 1u) {
                LA[L].sus[n >> 3] &= (uint8_t)~(1u << (n & 7u));
                if (!(LA[L].held[n >> 3] >> (n & 7u) & 1u)) la_off(L, (uint8_t)n, sb);
            }
}

/* ------------------------------------------------------------------------------------------------ key events */
#define KQ 64u
static volatile struct { uint8_t type, a, b; } kq[KQ];
static volatile uint32_t kq_w, kq_r;
enum { KE_ON = 1, KE_OFF, KE_SUSTAIN, KE_PANIC, KE_BEND, KE_WHEEL, KE_DRUM, KE_AFTER };

static void key_push(uint8_t type, uint8_t a, uint8_t b)    /* main loop only */
{
    uint32_t w = kq_w;
    if (w - kq_r >= KQ) return;
    kq[w % KQ].type = type; kq[w % KQ].a = a; kq[w % KQ].b = b;
    kq_w = w + 1u;
}

#include "jp_drums.h"
#include "jp_phrases.h"

/* ------------------------------------------------------------------------------------------------ arp and sequencer */
/* jp_seq_play is the transport (PLAY): it runs the drum machine, the sequencer or both (G_PLAYMODE) on one clock,
 * and the arpeggiator follows that clock while it runs */
static volatile uint8_t jp_arp_on, jp_seq_play, jp_seq_rec;
static uint8_t eng_seq_on, eng_dr_on, tp_was, ck_step;
static volatile uint8_t jp_seq[JP_STEPS], jp_seq2[JP_STEPS];   /* track 1 (the keys' way), track 2 (LOWER) */
static volatile uint8_t jp_seq_pos_shown = 255;
static volatile int8_t jp_transpose;
static uint8_t ar_list[16], ar_n, ar_phys, ar_note = 255, ar_pos, ar_vel = 100, ar_was;
static uint8_t sq_n[2] = {255, 255}, sq_tie[2], sq_step, sq_was;
/* The sequence's sound, locked (PLAY held, uranus88.c): WHOLE, but both tracks play the sound in jp_p2, on a layer of their own. KM_LOCK is that,
 * inside the engine only. Nothing is let go when it comes or goes: each note ends on the layer it began on. */
static volatile uint8_t jp_seqlock;
static uint8_t sq_lk[2];                        /* the track's note is on the locked layer */
static void sq_on(uint32_t t, uint8_t sb)
{
    sq_lk[t] = as_km == KM_LOCK;
    if (sq_lk[t]) la_on(1, sq_n[t], 100, sb);
    else if (t) as_on_lower(sq_n[t], 100, sb);
    else as_on(sq_n[t], 100, sb);
}
static void sq_off(uint32_t t, uint8_t sb)
{
    if (sq_lk[t]) la_off(1, sq_n[t], sb);
    else if (t) as_off_lower(sq_n[t], sb);
    else as_off(sq_n[t], sb);
    sq_n[t] = 255;
}
/* The phrase that a factory sound brings with it (jp_phrases.h), in the place of the two tracks: uranus88.c says which (jp_phr, 0: the tracks), and a
 * new one begins with a bar. A note is as long as it is written, GATE does not change it: each has the step that it ends in, and how far into it. */
#define PH_N 12u
static volatile uint16_t jp_phr;                /* FACTORY's index + 1 */
static volatile int8_t jp_phr_oct;              /* moved by so many octaves (PLAY and OCT) */
static volatile uint16_t ph_now;                 /* what plays */
static uint16_t ph_at, ph_next;                 /* steps since the start, round and round; the next of its notes */
static struct { uint16_t at; uint8_t on, q, n, lk; } ph_v[PH_N];   /* ends q quarters into step `at` */
static void ph_off(uint32_t i, uint8_t sb)
{
    ph_v[i].on = 0;
    if (ph_v[i].lk) la_off(1, ph_v[i].n, sb); else as_off(ph_v[i].n, sb);
}
static void ph_on(uint8_t n, uint8_t vel, uint32_t len, uint8_t sb)
{
    uint32_t i, to = 0;
    for (i = 0; i < PH_N; i++) if (ph_v[i].on && ph_v[i].n == n) ph_off(i, sb);      /* (its end would be the new one's) */
    for (i = 0; i < PH_N && ph_v[to].on; i++) if (!ph_v[i].on || (int16_t)(ph_v[i].at - ph_v[to].at) < 0) to = i;
    if (ph_v[to].on) ph_off(to, sb);            /* (none free: the one that would end first) */
    ph_v[to].on = 1; ph_v[to].n = n; ph_v[to].lk = as_km == KM_LOCK;
    ph_v[to].at = (uint16_t)(ph_at + (len >> 2)); ph_v[to].q = (uint8_t)(len & 3u);
    if (ph_v[to].lk) la_on(1, n, vel, sb); else as_on(n, vel, sb);
}
static void seq_let_go(uint8_t sb)
{
    uint32_t i;
    for (i = 0; i < 2u; i++) if (sq_n[i] != 255u) sq_off(i, sb);
    for (i = 0; i < PH_N; i++) if (ph_v[i].on) ph_off(i, sb);
}
static uint32_t ph_bars(uint32_t k) { return PHRASE[PHRASE_AT[k - 1u]]; }
static void ph_step(uint8_t sb)                 /* sq_step: what ends with it, and then what begins */
{
    const uint8_t *h = PHRASE + PHRASE_AT[ph_now - 1u], *e = PHRASE + PHRASE_AT[ph_now], *p;
    uint32_t i, len = ph_bars(ph_now) * JP_STEPS;
    if (sq_step >= len) sq_step = 0;
    if (!sq_step) ph_next = 0;
    ph_at++;
    for (i = 0; i < PH_N; i++) if (ph_v[i].on && (int16_t)(ph_v[i].at - ph_at) < (ph_v[i].q ? 0 : 1)) ph_off(i, sb);
    for (p = h + 2u + 3u * ph_next; p < e && p[0] == sq_step; p += 3, ph_next++) {
        int32_t n = (int32_t)(p[2] & 127u) + jp_transpose + 12 * jp_phr_oct, v = h[1] + (p[2] & 128u ? 22 : 0);
        ph_on((uint8_t)(n < 0 ? 0 : n > 127 ? 127 : n), (uint8_t)(v > 127 ? 127 : v), p[1], sb);
    }
    jp_seq_pos_shown = sq_step;
    sq_step = (uint8_t)((sq_step + 1u) % len);
}
static float ck_pos, ck_len = 1.0f, ck_gate = 1.0f;
static uint8_t ck_gated, ck_restart;
static void ph_gate(uint8_t sb)                 /* what ends inside a step */
{
    uint32_t i;
    for (i = 0; i < PH_N; i++) if (ph_v[i].on && ph_v[i].at == ph_at && ck_pos >= ck_len * 0.25f * (float)ph_v[i].q) ph_off(i, sb);
}
/* MIDI clock (USB / BLE): 24 ticks a quarter, six a sixteenth. While it comes (jp_ext, the main loop's), the steps
 * follow the ticks and not TEMPO; the gate's length, from the ticks' measured spacing. */
static volatile uint8_t jp_ext;
static volatile float jp_ext_bpm = 120.0f;
static uint32_t ext_pending, ext_frames;
static float ext_per = 918.75f;                 /* frames a tick (120 BPM) */
/* The tempo from the clock: over the last four quarters, since a tick is only known to the block it came in (5.8 ms).
 * Tick by tick it would wander by tens of BPM. A real change (the last quarter 4 % off) starts the measure anew. */
#define EXT_HIST 96u
static uint32_t ext_at[EXT_HIST], ext_n;
static void ext_measure(void)                   /* a tick at ext_frames */
{
    uint32_t n = ext_n, span;
    if (n && ext_frames - ext_at[(n - 1u) % EXT_HIST] > 22050u) n = 0;   /* it had stopped */
    ext_at[n % EXT_HIST] = ext_frames;
    if (n >= 2u * EXT_HIST) n -= EXT_HIST;      /* (the same place in the ring) */
    ext_n = n + 1u;
    if (n < 6u) return;
    if (n >= 24u) {
        float q = (float)(ext_frames - ext_at[(n - 24u) % EXT_HIST]) * (1.0f / 24.0f), d = q / ext_per - 1.0f;
        if (d > 0.04f || d < -0.04f) {          /* another tempo: from the last quarter on */
            uint32_t i, from = n - 24u, keep[25];
            for (i = 0; i < 25u; i++) keep[i] = ext_at[(from + i) % EXT_HIST];
            for (i = 0; i < 25u; i++) ext_at[i] = keep[i];
            n = 24u; ext_n = 25u;
        }
    }
    span = n < EXT_HIST - 1u ? n : EXT_HIST - 1u;
    ext_per = (float)(ext_frames - ext_at[(n - span) % EXT_HIST]) / (float)span;
    if (ext_per < 100.0f) ext_per = 100.0f;
    jp_ext_bpm = JP_SR * 2.5f / ext_per;
}
static uint8_t ext_cnt, ext_need = 6u, ext_wait;
static float bend_v, wheel_v, after_v;          /* after_v: aftertouch past its dead zone, 0..1 */

static void ar_add(uint8_t note)
{
    uint32_t i, j;
    if (jp_g[G_HOLD] && ar_phys == 0u) ar_n = 0;     /* a new chord after letting go */
    ar_phys++;
    for (i = 0; i < ar_n; i++) if (ar_list[i] == note) return;
    if (ar_n >= 16u) return;
    for (i = 0; i < ar_n && ar_list[i] < note; i++) ;
    for (j = ar_n; j > i; j--) ar_list[j] = ar_list[j - 1u];
    ar_list[i] = note;
    if (!ar_n && !jp_seq_play) ck_restart = 1;   /* (with the transport running, the arp joins its clock) */
    ar_n++;
}

static void ar_remove(uint8_t note)
{
    uint32_t i;
    if (ar_phys) ar_phys--;
    if (jp_g[G_HOLD]) return;
    for (i = 0; i < ar_n; i++) if (ar_list[i] == note) break;
    if (i == ar_n) return;
    for (; i + 1u < ar_n; i++) ar_list[i] = ar_list[i + 1u];
    ar_n--;
}

static uint8_t ar_next(void)
{
    uint32_t range = (uint32_t)jp_g[G_ARPRANGE] + 1u, L = ar_n * range, idx, per;
    int32_t n;
    if (!L) return 255;
    switch (jp_g[G_ARPMODE]) {
    case AR_DOWN: idx = L - 1u - ar_pos % L; break;
    case AR_UPDOWN:
        per = L > 1u ? 2u * L - 2u : 1u;
        idx = ar_pos % per;
        if (idx >= L) idx = per - idx;
        break;
    case AR_RANDOM: idx = jp_rand() % L; break;
    default: idx = ar_pos % L; break;
    }
    ar_pos++;
    n = (int32_t)ar_list[idx % ar_n] + 12 * (int32_t)(idx / ar_n);
    return (uint8_t)(n > 127 ? 127 : n);
}

static void clock_set(void)
{
    ck_gate = (0.1f + 0.9f * (float)jp_g[G_GATE] * (1.0f / 127.0f));
}

static void clock_step(uint8_t sb)
{
    float sw = (float)jp_g[G_SWING] * (0.33f / 127.0f);
    float base = JP_SR * 60.0f / (40.0f + (float)jp_g[G_TEMPO]) * 0.25f;   /* a sixteenth */
    ck_gated = 1;                               /* (nothing to let go of, unless a note starts below) */
    if (eng_dr_on) drums_step(ck_step, sb);
    if (eng_seq_on && !(ck_step & 15u) && ph_now != jp_phr) { seq_let_go(sb); ph_now = jp_phr; sq_step = 0; }
    if (eng_seq_on && ph_now) ph_step(sb);
    else if (eng_seq_on) {
        uint8_t len = (uint8_t)(jp_g[G_SEQLEN] + 1u), t;
        if (sq_step >= len) sq_step = 0;
        for (t = 0; t < 2u; t++) {
            const volatile uint8_t *q = t ? jp_seq2 : jp_seq;
            uint8_t s = q[sq_step];
            if (s != SEQ_TIE && sq_n[t] != 255u) sq_off(t, sb);
            if (s < 128u) {
                int32_t n = (int32_t)s + jp_transpose;
                if (n < 0) n = 0;
                if (n > 127) n = 127;
                sq_n[t] = (uint8_t)n;
                sq_on(t, sb);
            }
            sq_tie[t] = q[(sq_step + 1u) % len] == SEQ_TIE;   /* tied on: no gate off */
            if (sq_n[t] != 255u && !sq_tie[t]) ck_gated = 0;
        }
        jp_seq_pos_shown = sq_step;
        sq_step = (uint8_t)((sq_step + 1u) % len);
    } else if (jp_arp_on) {
        if (ar_note != 255u) { as_off(ar_note, sb); ar_note = 255; }
        ar_note = ar_next();
        if (ar_note != 255u) { as_on(ar_note, ar_vel, sb); ck_gated = 0; }
    }
    ck_len = base * ((ck_step & 1u) ? 1.0f - sw : 1.0f + sw);   /* the swing: long, short */
    if (jp_ext) {                               /* the swing in whole ticks: 6, or 7/5 .. 8/4 */
        int32_t d = (int32_t)(sw * 6.0f + 0.5f);
        ext_need = (uint8_t)((ck_step & 1u) ? 6 - d : 6 + d);
        ck_len = ext_per * (float)ext_need;
    }
    ck_step++;
}

static void clock_gate_off(uint8_t sb)
{
    if (eng_seq_on) {
        if (sq_n[0] != 255u && !sq_tie[0]) sq_off(0, sb);
        if (sq_n[1] != 255u && !sq_tie[1]) sq_off(1, sb);
    } else if (ar_note != 255u) { as_off(ar_note, sb); ar_note = 255; }
}

/* ----------------------------------------------------------------------------------------------- flanger */
/* Not on the original: a FLANGER or a PHASER, for each side by itself, between the voices and the chorus; the drums are beside it. Both add the
 * sound to itself with its phase turned: the flanger by a delay of 0.35 to 7 ms, the phaser by six all-pass filters, which makes three
 * notches that wander. FEEDBACK is what has been through once more, either way up; the louder it rings, the less goes in. Below 0 what is added is
 * turned over too, from 1.2 on: the right way up it all but undid what the feedback did (at 0.71 exactly, for the phaser). A change of MODE
 * fades out what is there and then fades the next in, what goes into it too (its delay would else begin with a step). OFF does nothing at all. */
#define FL_N 512u
typedef struct {
    float line[2][FL_N], ap[2][6], y[2];        /* per side: the delay, the all-passes, what comes back */
    float c[2];                                 /* the delay in samples, or the all-passes' coefficient */
    float ph, m, dep, fb, up;                   /* the sweep; how much of it is heard (the fades); DEPTH, FEEDBACK, gliding; which way up (1, -1) */
    uint32_t w;
    uint8_t on;                                 /* what is sounding: FL_ */
} jp_fl_t;
static jp_fl_t fl[2];                           /* the sound's, and the locked sequence's (fx_two, below) */

static float fl_to(const jp_fl_t *F, uint32_t s)               /* where side s's sweep is now: a rounded triangle, the right a quarter after the left */
{
    float p = F->ph + 0.25f * (float)s, t, x;
    if (p >= 1.0f) p -= 1.0f;
    t = 4.0f * jp_absf(p - 0.5f) - 1.0f;
    x = t * (1.5f - 0.5f * t * t) * F->dep;
    if (F->on == FL_FLANGER) return 0.00035f * JP_SR * jp_exp2(2.16f + 2.16f * x);
    t = jp_tan(3.14159265f * 700.0f * jp_exp2(2.0f * x) / JP_SR);
    return (t - 1.0f) / (t + 1.0f);
}

static void flanger(uint32_t u, float *L, float *R, uint32_t n)
{
    jp_fl_t *F = &fl[u];
    const volatile uint8_t *p = lay_p(u);
    uint32_t want = p[P_FLMODE] > FL_PHASER ? FL_OFF : p[P_FLMODE], i, j, s, k;
    float inc = 0.03f * (float)JP_SUB / JP_SR * jp_exp2((float)p[P_FLRATE] * (8.06f / 127.0f));      /* 0.03 .. 8 Hz */
    float dep = (float)p[P_FLDEPTH] * (1.0f / 127.0f), fb = ((float)p[P_FLFB] - 64.0f) * (0.9f / 63.0f), up = fb < 0.0f ? -1.0f : 1.0f;
    if (fb < -0.9f) fb = -0.9f;
    if (!F->on) {
        if (want == FL_OFF) return;
        F->on = (uint8_t)want; F->m = F->ph = 0.0f; F->dep = dep; F->fb = fb; F->up = up;
        for (s = 0; s < 2u; s++) {
            for (i = 0; i < FL_N; i++) F->line[s][i] = 0.0f;
            for (i = 0; i < 6u; i++) F->ap[s][i] = 0.0f;
            F->y[s] = 0.0f; F->c[s] = fl_to(F, s);
        }
    }
    for (i = 0; i < n; i += JP_SUB) {
        float dm = want == F->on ? 1.0f / (0.015f * JP_SR) : -1.0f / (0.015f * JP_SR), m = F->m, wet;
        F->ph += inc; if (F->ph >= 1.0f) F->ph -= 1.0f;
        if (jp_absf(dep - F->dep) > 1e-4f) F->dep += (dep - F->dep) * 0.03f; else F->dep = dep;      /* (there, and not nearer and nearer: towards 0 */
        if (jp_absf(fb - F->fb) > 1e-4f) F->fb += (fb - F->fb) * 0.03f; else F->fb = fb;             /* that ends in numbers too small to be numbers) */
        if (jp_absf(up - F->up) > 1e-4f) F->up += (up - F->up) * 0.03f; else F->up = up;
        wet = F->up * jp_sqrt1(1.0f - F->fb * F->fb);    /* what rings is as strong as what goes in, whatever FEEDBACK is */
        if (F->on == FL_FLANGER)
            for (s = 0; s < 2u; s++) {
                float *b = s ? R : L, *l = F->line[s], c = F->c[s], dc = (fl_to(F, s) - c) * (1.0f / (float)JP_SUB), y = F->y[s];
                m = F->m;
                for (j = 0; j < JP_SUB; j++) {
                    float x = b[i + j], f;
                    uint32_t w = (F->w + j) & (FL_N - 1u), d;
                    m += dm; if (m > 1.0f) m = 1.0f; else if (m < 0.0f) m = 0.0f;
                    c += dc; d = (uint32_t)c; f = c - (float)d;
                    l[w] = m * x + F->fb * y + 1e-15f;      /* (never quite 0: numbers too small to be numbers are slow) */
                    y = l[(w - d) & (FL_N - 1u)] * (1.0f - f) + l[(w - d - 1u) & (FL_N - 1u)] * f;
                    b[i + j] = x + m * (0.7071f * (x + wet * y) - x);
                }
                F->c[s] = c; F->y[s] = y;
            }
        else {                                  /* both sides at once: each filter has to wait for the one before it */
            float *z = F->ap[0], *q = F->ap[1], c = F->c[0], e = F->c[1], dc = (fl_to(F, 0) - c) * (1.0f / (float)JP_SUB), de = (fl_to(F, 1) - e) * (1.0f / (float)JP_SUB);
            float y = F->y[0], v = F->y[1];
            for (j = 0; j < JP_SUB; j++) {
                float x = L[i + j], u = R[i + j];
                m += dm; if (m > 1.0f) m = 1.0f; else if (m < 0.0f) m = 0.0f;
                c += dc; e += de;
                y = m * x + F->fb * y + 1e-15f; v = m * u + F->fb * v + 1e-15f;
                for (k = 0; k < 6u; k++) {
                    float a = c * y + z[k], b = e * v + q[k];
                    z[k] = y - c * a; q[k] = v - e * b;
                    y = a; v = b;
                }
                L[i + j] = x + m * (0.7071f * (x + wet * y) - x);
                R[i + j] = u + m * (0.7071f * (u + wet * v) - u);
            }
            F->c[0] = c; F->c[1] = e; F->y[0] = y; F->y[1] = v;
        }
        F->m = m; F->w += JP_SUB;
        if (m <= 0.0f && want != F->on) { F->on = FL_OFF; return; }     /* (the rest of the block as it is) */
    }
}

/* ------------------------------------------------------------------------------------------------ chorus */
#define CH_N 1024u
typedef struct { float buf[CH_N], ph, lpL, lpR; uint32_t w; } jp_ch_t;
static jp_ch_t ch[2];
static float dl_send, rv_send;                  /* DELAY and REVERB AMOUNT, gliding */

static void chorus(uint32_t u, float *L, float *R, uint32_t n)
{
    jp_ch_t *C = &ch[u];
    const volatile uint8_t *p = lay_p(u);
    static const float RATE[4] = {0.0f, 0.513f, 0.863f, 9.75f};
    static const float DEPTH[4] = {0.0f, 1.0f, 1.0f, 0.18f};
    uint8_t mode = p[P_CHMODE];
    float rate, depth, mix, dry, base = 0.0035f * JP_SR, inc, a;
    uint32_t i;
    if (mode > 3u) mode = 3;
    if (mode == CH_OFF) {                       /* keep the line filled, so turning it on does not pop */
        for (i = 0; i < n; i++) { C->buf[C->w] = 0.5f * (L[i] + R[i]); C->w = (C->w + 1u) & (CH_N - 1u); }
        return;
    }
    rate = RATE[mode] * jp_exp2(((float)p[P_CHRATE] - 64.0f) * (1.0f / 32.0f));
    depth = DEPTH[mode] * (float)p[P_CHDEPTH] * (1.0f / 127.0f) * 0.0019f * JP_SR;
    mix = (float)p[P_CHMIX] * (1.0f / 127.0f);
    dry = 1.0f - 0.35f * mix;
    inc = rate / JP_SR;
    a = 0.62f;                                  /* the BBD's darkness: a one-pole at ~7 kHz */
    for (i = 0; i < n; i++) {
        float tri, dl, dr, fl, fr, xl, xr, rl, rr;
        uint32_t il, ir;
        C->buf[C->w] = 0.5f * (L[i] + R[i]);
        C->ph += inc;
        if (C->ph >= 1.0f) C->ph -= 1.0f;
        tri = 4.0f * jp_absf(C->ph - 0.5f) - 1.0f;
        dl = base + depth * tri;
        dr = base - depth * tri;
        il = (uint32_t)dl; fl = dl - (float)il;
        ir = (uint32_t)dr; fr = dr - (float)ir;
        xl = C->buf[(C->w - il) & (CH_N - 1u)] * (1.0f - fl) + C->buf[(C->w - il - 1u) & (CH_N - 1u)] * fl;
        xr = C->buf[(C->w - ir) & (CH_N - 1u)] * (1.0f - fr) + C->buf[(C->w - ir - 1u) & (CH_N - 1u)] * fr;
        C->lpL += (xl - C->lpL) * a;
        C->lpR += (xr - C->lpR) * a;
        rl = L[i] * dry + C->lpL * mix * 0.9f;
        rr = R[i] * dry + C->lpR * mix * 0.9f;
        L[i] = rl; R[i] = rr;
        C->w = (C->w + 1u) & (CH_N - 1u);
    }
}

/* ------------------------------------------------------------------------------------- the locked sequence's own effects */
/* While the sequence's sound is locked (KM_LOCK), and until its last note has rung out, its voices go a way of their own: a flanger and a chorus of its
 * sound, and its own amounts into the delay and the reverb, of which there is only one each. Their echoes come back mixed (fx_el), so what the reverb
 * gets of them is between the two sounds' amounts, as the two have sent into the delay. In all other modes nothing of this runs. */
static uint8_t fx_two;
static uint32_t fx_left;                        /* frames it goes on after the last voice: what the flanger rings */
static float fx_l[2][JP_MAXN], fx_r[2][JP_MAXN];        /* the voices of layer 1, from each core */
static float fx_el[JP_MAXN], fx_er[JP_MAXN], fx_in[JP_MAXN];    /* the echoes; what goes into the delay or the reverb, in mono */
static float fx_dly, fx_rev, fx_erev;           /* its amounts, and the echoes', gliding */

static void fx_begin(void)                      /* as the keys' sound has it just now: the two are the same when it is locked */
{
    uint32_t i, k;
    for (k = 0; k < 2u; k++) for (i = 0; i < FL_N; i++) fl[1].line[k][i] = 0.0f;
    for (k = 0; k < 2u; k++) {
        for (i = 0; i < 6u; i++) fl[1].ap[k][i] = 0.0f;
        fl[1].y[k] = 0.0f; fl[1].c[k] = fl[0].c[k];
    }
    fl[1].ph = fl[0].ph; fl[1].m = fl[0].m; fl[1].dep = fl[0].dep; fl[1].fb = fl[0].fb; fl[1].up = fl[0].up; fl[1].w = fl[0].w; fl[1].on = fl[0].on;
    for (i = 0; i < CH_N; i++) ch[1].buf[i] = 0.0f;
    ch[1].ph = ch[0].ph; ch[1].w = ch[0].w; ch[1].lpL = ch[1].lpR = 0.0f;
    fx_dly = dl_send; fx_rev = fx_erev = rv_send;
}
static float fx_amount(uint32_t u, uint32_t i) { float t = (float)lay_p(u)[i] * (1.0f / 127.0f); return t * (0.35f + 0.65f * t); }

/* ------------------------------------------------------------------------------------------------- delay */
/* Not on the original either: an echo in time with TEMPO (or the MIDI clock), between the chorus and the reverb.
 * The sound's DELAY AMOUNT (P_DLYSEND) sends it in, so the echoes ring on when the sound changes; TIME, REPEATS and
 * MODE are global. The line runs at half the sample rate, so what goes in is first cut steeply above 6 kHz (else the
 * highest overtones fold back as false tones) and what comes out is interpolated over four points; a gentle low-pass
 * in the loop makes every repeat a little darker, as a tape's would be. PING-PONG needs one line only: the left hears it at one TIME, the right at two. */
#define DL_LN 36000u                            /* 1.63 s at 22.05 kHz: two times 0.81 s */
static int16_t dl_line[DL_LN];
static uint32_t dl_w, dl_t, dl_new, dl_still = DL_LN;   /* dl_still: how long the line has taken in nothing but zeros */
static float dl_z[4];                           /* the input filter: Butterworth, 4th order, 6 kHz at 44.1 kHz */
static const float DL_B[2] = {0.10125608f, 0.13333802f}, DL_A1[2] = {-0.77349497f, -1.01856889f}, DL_A2[2] = {0.17851927f, 0.55192098f};
static float dl_hl[4], dl_hr[4];                /* the last four taps, for the way back to the full rate */
static float dl_lp1, dl_lp2, dl_hp, dl_xf;

/* the tempo the echoes keep. A MIDI clock's: held until it has been another for a while (0.5 % off for a second, or
 * 6 % for a sixth of one), since each new time is a cross-fade in the sound */
static float dl_bpm;
static uint32_t dl_off;
static float dl_tempo(void)
{
    float b, d;
    if (!jp_ext) { dl_bpm = 0.0f; return 40.0f + (float)jp_g[G_TEMPO]; }
    b = jp_ext_bpm;
    if (dl_bpm <= 0.0f) { dl_bpm = b; dl_off = 0; }
    d = b / dl_bpm - 1.0f;
    if (d < 0.0f) d = -d;
    dl_off = d > 0.06f ? dl_off + 6u : d > 0.005f ? dl_off + 1u : 0u;
    if (dl_off >= 172u) { dl_bpm = b; dl_off = 0; }
    return dl_bpm;
}

static uint32_t dl_time(void)                   /* the note value in half-rate samples; too long for the line: halved */
{
    static const float BEATS[DL_TIMES] = {0.125f, 0.25f, 0.3333333f, 0.375f, 0.5f, 0.6666667f, 0.75f, 1.0f};
    float bpm = dl_tempo(), t;
    if (bpm < 20.0f) bpm = 20.0f;
    t = JP_SR * 0.5f * 60.0f / bpm * BEATS[jp_g[G_DLYTIME] % DL_TIMES];
    while (t > (float)(DL_LN / 2u - 1u)) t *= 0.5f;
    return (uint32_t)t;
}
static inline float dl_tap(uint32_t back) { return (float)dl_line[dl_w >= back ? dl_w - back : dl_w + DL_LN - back] * (1.0f / 16000.0f); }

static inline float dl_in(float x)              /* the input filter, a sample */
{
    uint32_t k;
    for (k = 0; k < 2u; k++) {
        float *z = &dl_z[2u * k], b = x * DL_B[k], y = b + z[0];
        z[0] = 2.0f * b - DL_A1[k] * y + z[1];
        z[1] = b - DL_A2[k] * y;
        x = y;
    }
    return x;
}
static inline float dl_mid(float *h, float x)   /* takes a tap in; h[1] is the output, this the point just before it */
{
    h[3] = h[2]; h[2] = h[1]; h[1] = h[0]; h[0] = x;
    return 0.5625f * (h[1] + h[2]) - 0.0625f * (h[0] + h[3]);
}

static void delay(float *L, float *R, uint32_t n)       /* (fx_two: it takes fx_in, and L and R are for the echoes alone) */
{
    float target = (float)jp_p[P_DLYSEND] * (1.0f / 127.0f), ds, fb = (float)jp_g[G_DLYFB] * (0.9f / 127.0f), fbl;
    uint32_t i, want, pong = jp_g[G_DLYMODE] == DL_PONG;
    target *= 0.35f + 0.65f * target;           /* AMOUNT: the reverb's curve */
    if (target == 0.0f && dl_send < 1e-4f && !(fx_two && (fx_dly > 1e-4f || lay_p(1)[P_DLYSEND])) && dl_still >= DL_LN) { dl_send = 0.0f; return; }   /* the line is empty: no work */
    ds = (target - dl_send) / (float)n;
    want = dl_time();
    if (!dl_t || dl_still >= DL_LN) { dl_t = dl_new = want; dl_xf = 0.0f; }
    if (dl_new == dl_t) {                       /* a new TIME: over to it in 40 ms, no swoop (a MIDI clock's jitter: ignored) */
        uint32_t d = want > dl_t ? want - dl_t : dl_t - want;
        if (d > dl_t / 128u + 2u) { dl_new = want; dl_xf = 0.0f; }
    }
    fbl = pong ? fb * fb : fb;                  /* round once in two TIMEs, or in one */
    for (i = 0; i + 1u < n; i += 2u) {
        float a, b, l, r, x, v;
        int32_t q;
        dl_send += 2.0f * ds;
        dl_in((fx_two ? fx_in[i] : 0.5f * (L[i] + R[i]) * dl_send) + 1e-12f);     /* every other output is the line's */
        x = dl_in((fx_two ? fx_in[i + 1u] : 0.5f * (L[i + 1u] + R[i + 1u]) * dl_send) + 1e-12f);
        a = dl_tap(dl_t); b = pong ? dl_tap(2u * dl_t) : a;
        if (dl_new != dl_t) {
            float a2 = dl_tap(dl_new), b2 = pong ? dl_tap(2u * dl_new) : a2;
            dl_xf += 1.0f / (0.04f * 0.5f * JP_SR);
            if (dl_xf >= 1.0f) { dl_t = dl_new; a = a2; b = b2; }
            else { a += (a2 - a) * dl_xf; b += (b2 - b) * dl_xf; }
        }
        l = a; r = pong ? b * fb : a;
        v = x + (pong ? b : a) * fbl;
        dl_lp1 += (v - dl_lp1) * 0.85f;         /* ~6.5 kHz, two poles */
        dl_lp2 += (dl_lp1 - dl_lp2) * 0.85f;
        dl_hp += (dl_lp2 - dl_hp) * 0.028f;     /* and ~100 Hz: the repeats never grow muddy */
        v = jp_clip(0.5f * (dl_lp2 - dl_hp)) * 32000.0f;
        q = (int32_t)(v > 8.0f ? v + 0.5f : v < -8.0f ? v - 0.5f : v);   /* rounded; the last few steps cut toward zero: the tail ends */
        dl_line[dl_w] = (int16_t)q;
        if (++dl_w >= DL_LN) dl_w = 0;
        dl_still = q ? 0u : dl_still < DL_LN ? dl_still + 1u : dl_still;
        v = dl_mid(dl_hl, l); x = dl_mid(dl_hr, r);
        L[i] += v * 0.9f; R[i] += x * 0.9f;     /* the point between, then the tap itself */
        L[i + 1u] += dl_hl[1] * 0.9f; R[i + 1u] += dl_hr[1] * 0.9f;
    }
}

/* ------------------------------------------------------------------------------------------------ reverb */
/* Not on the original: a reverb after the chorus. The sound's REVERB AMOUNT (P_REVSEND) sends it in; TYPE, TIME
 * and TONE are global. A pre-delay, four allpasses that smear the attack, then four delay lines that feed each
 * other through a Householder matrix, each with a low-pass in its loop (TONE) and a gain from the decay time
 * (TIME); two of them wobble a little, so the tail does not ring. */
#define RV_LN 4096u                             /* a loop line: 93 ms */
#define RV_AN 1024u                             /* a diffuser */
#define RV_PN 4096u                             /* the pre-delay */
static float rv_line[4][RV_LN], rv_ap[4][RV_AN], rv_pre[RV_PN], rv_lp[4];
static uint32_t rv_w, rv_aw[4], rv_pw;
static float rv_ph[2];

static void reverb(float *L, float *R, uint32_t n)
{
    static const float LEN[4] = {1499.0f, 1867.0f, 2269.0f, 2719.0f};
    static const float APL[4] = {142.0f, 107.0f, 379.0f, 277.0f};
    static const float SCALE[4] = {0.0f, 0.42f, 1.0f, 0.62f};       /* ROOM, HALL, PLATE: the space's size */
    static const float PRE[4] = {0.0f, 0.004f, 0.022f, 0.0f};        /* s */
    static const float APG[4] = {0.0f, 0.62f, 0.7f, 0.75f};          /* the plate: densest at once */
    uint8_t type = jp_g[G_REVTYPE];
    float sc, t60, g[4], damp, apg, target, ds, inc0, inc1, wet;
    uint32_t len[4], apl[4], pre, i, k;
    if (type > 3u) type = 3;
    if (type == RV_OFF) { rv_send = 0.0f; return; }
    sc = SCALE[type];
    t60 = 0.25f * jp_exp2((float)jp_g[G_REVTIME] * (5.0f / 127.0f));   /* 0.25 .. 8 s */
    if (type == RV_ROOM) t60 *= 0.6f;
    for (k = 0; k < 4u; k++) {
        float l = LEN[k] * sc;
        len[k] = (uint32_t)l;
        apl[k] = (uint32_t)(APL[k] * (type == RV_ROOM ? 0.6f : 1.0f));
        g[k] = jp_exp2(-9.966f * l / (JP_SR * t60));                /* 10^(-3 l / (SR t60)) */
    }
    pre = (uint32_t)(PRE[type] * JP_SR);
    damp = 0.12f + 0.8f * (float)jp_g[G_REVTONE] * (1.0f / 127.0f); /* the loop's one-pole: dark .. bright */
    apg = APG[type];
    target = (float)jp_p[P_REVSEND] * (1.0f / 127.0f);
    target *= 0.35f + 0.65f * target;           /* AMOUNT: a curve (about x^1.5), fine at the low end */
    ds = (target - rv_send) / (float)n;          /* the amount glides over the block: no click */
    inc0 = 0.43f / JP_SR; inc1 = 0.61f / JP_SR;
    wet = 0.8f;
    for (i = 0; i < n; i++) {
        float x, d[4], m, w0, w1, f0, f1, ol, orr;
        uint32_t i0, i1;
        rv_send += ds;
        x = (fx_two ? fx_in[i] : 0.5f * (L[i] + R[i]) * rv_send) + 1e-12f;   /* a whisper of DC: the loops never sink to denormals */
        rv_pre[rv_pw] = x;
        x = rv_pre[(rv_pw - pre) & (RV_PN - 1u)];
        rv_pw = (rv_pw + 1u) & (RV_PN - 1u);
        for (k = 0; k < 4u; k++) {                 /* the diffusers */
            float b = rv_ap[k][(rv_aw[k] - apl[k]) & (RV_AN - 1u)], v = x + apg * b;
            rv_ap[k][rv_aw[k]] = v;
            rv_aw[k] = (rv_aw[k] + 1u) & (RV_AN - 1u);
            x = b - apg * v;
        }
        rv_ph[0] += inc0; if (rv_ph[0] >= 1.0f) rv_ph[0] -= 1.0f;
        rv_ph[1] += inc1; if (rv_ph[1] >= 1.0f) rv_ph[1] -= 1.0f;
        w0 = (float)len[0] - 6.0f - 6.0f * (4.0f * jp_absf(rv_ph[0] - 0.5f) - 1.0f);
        w1 = (float)len[2] - 6.0f - 6.0f * (4.0f * jp_absf(rv_ph[1] - 0.5f) - 1.0f);
        i0 = (uint32_t)w0; f0 = w0 - (float)i0;
        i1 = (uint32_t)w1; f1 = w1 - (float)i1;
        d[0] = rv_line[0][(rv_w - i0) & (RV_LN - 1u)] * (1.0f - f0) + rv_line[0][(rv_w - i0 - 1u) & (RV_LN - 1u)] * f0;
        d[1] = rv_line[1][(rv_w - len[1]) & (RV_LN - 1u)];
        d[2] = rv_line[2][(rv_w - i1) & (RV_LN - 1u)] * (1.0f - f1) + rv_line[2][(rv_w - i1 - 1u) & (RV_LN - 1u)] * f1;
        d[3] = rv_line[3][(rv_w - len[3]) & (RV_LN - 1u)];
        for (k = 0; k < 4u; k++) { rv_lp[k] += (d[k] - rv_lp[k]) * damp; d[k] = rv_lp[k] * g[k]; }
        m = 0.5f * (d[0] + d[1] + d[2] + d[3]);
        for (k = 0; k < 4u; k++) rv_line[k][rv_w] = d[k] - m + x;
        rv_w = (rv_w + 1u) & (RV_LN - 1u);
        ol = d[0] - d[2] + 0.5f * d[1];
        orr = d[1] - d[3] + 0.5f * d[2];
        L[i] += ol * wet;
        R[i] += orr * wet;
    }
}

/* ------------------------------------------------------------------------------------------------ the block */
static float lf_ph[2], lf_val[2], lf_rnd[2], vb_ph[2], vb_amt[2];
static uint8_t eng_nv = JP_NV;
static volatile uint8_t jp_nv_now = JP_NV, jp_cpu = 0, jp_active = 0, jp_cores = 1;
static uint32_t eng_under;

/* The knobs' values glide (~30 ms) where a jump would step audibly: cutoff, resonance, PW, the mix, ... A patch
 * change glides the same way, which is no click either. */
static float sm[2][NP];
static uint8_t sm_ok[2];
static const uint8_t SMOOTH[] = {P_XMOD, P_PW, P_V2FINE, P_MIX1, P_MIX2, P_HPF, P_LEVEL, P_CUTOFF, P_RES, P_ENVMOD,
                                 P_VCFLFO, P_KEYFLW, P_VCFVEL, P_LFOVCO, P_ENVVCO, P_TREM, P_S1, P_S2, P_PW2, P_S3};

static const float JP_RANGE1[6] = {-36.0f, -24.0f, -12.0f, 0.0f, 12.0f, 24.0f};
static const float JP_RANGE2[9] = {-36.0f, -24.0f, -12.0f, 0.0f, 12.0f, 24.0f, 5.0f, 7.0f, -5.0f};   /* and intervals */
static void derive(uint32_t L, uint32_t nsb)
{
    const volatile uint8_t *p = lay_p(L);
    jp_ctl_t *c = &jcl[L];
    float lr, x, inc, *q = sm[L];
    uint32_t i;
    {
        float dt = (float)nsb * JP_SUBT, k = dt / (0.03f + dt);
        for (i = 0; i < sizeof SMOOTH; i++) {
            float t = (float)p[SMOOTH[i]];
            q[SMOOTH[i]] = sm_ok[L] ? q[SMOOTH[i]] + (t - q[SMOOTH[i]]) * k : t;
        }
        sm_ok[L] = 1;
        if (p[P_PWM2] == PW2_VCO1) q[P_PW2] = q[P_PW];      /* it follows, and takes over from there */
        if (!p[P_A3]) q[P_S3] = q[P_S1];
    }
    c->tune = ((float)jp_g[G_TUNE] - 64.0f) * (1.0f / 64.0f) * 0.5f;
    c->bend = bend_v * (float)p[P_BEND];
    c->wheel = wheel_v * (float)p[P_WHEEL] * (1.5f / 127.0f);
    x = q[P_LFOVCO] * (1.0f / 127.0f); c->lfo_vco = x * x * x * 12.0f;   /* fine at the bottom: 26 ~ 10 cent */
    x = q[P_ENVVCO] * (1.0f / 127.0f); c->env_vco = x * x * 36.0f;
    x = q[P_XMOD] * (1.0f / 127.0f); c->xmod = x * x * 4.0f;
    c->w1 = p[P_V1WAVE] & 3u; c->w2 = p[P_V2WAVE] & 3u;
    c->dest = p[P_MODDEST] > 2u ? 1u : p[P_MODDEST];
    c->sync = p[P_SYNC] ? 1u : 0u;
    c->slope = p[P_SLOPE] ? 1u : 0u;
    c->vcfenv = p[P_VCFE3] ? 2u : p[P_VCFENV] == VE_ENV2 ? 1u : 0u;
    x = q[P_PW] * (0.46f / 127.0f);
    c->pwm_man = p[P_PWMSRC] == PWM_MAN ? x : 0.0f;
    c->pwm_lfo = p[P_PWMSRC] == PWM_LFO ? x : 0.0f;
    c->pwm_env = p[P_PWMSRC] == PWM_ENV3 ? x : 0.0f;
    x = q[P_PW2] * (0.46f / 127.0f);
    i = p[P_PWM2] == PW2_VCO1 ? p[P_PWMSRC] : p[P_PWM2] - 1u;       /* as PWM_ */
    c->pw2_man = i == PWM_MAN ? x : 0.0f;
    c->pw2_lfo = i == PWM_LFO ? x : 0.0f;
    c->pw2_env = i == PWM_ENV3 ? x : 0.0f;
    c->r1 = JP_RANGE1[p[P_V1RANGE] > 5u ? 5u : p[P_V1RANGE]];
    c->r2 = JP_RANGE2[p[P_V2RANGE] > 8u ? 8u : p[P_V2RANGE]];
    c->fine = (q[P_V2FINE] - 64.0f) * (1.0f / 64.0f);
    c->m1 = q[P_MIX1] * (0.8f / 127.0f);
    c->m2 = q[P_MIX2] * (0.8f / 127.0f);
    c->hp_k = q[P_HPF] > 0.5f ? 1.0f - jp_exp2(-1.442695f * 6.2831853f * 15.0f * jp_exp2(q[P_HPF] * (6.5f / 127.0f)) / JP_SR) : 0.0f;
    x = q[P_LEVEL] * (1.0f / 127.0f); c->level = x * x * 0.42f;
    if (as_base(p[P_ASSIGN]) == AS_SOLO) c->level *= 2.0f;        /* one voice as loud as a chord */
    else if (as_base(p[P_ASSIGN]) == AS_UNISON) c->level *= 0.68f;   /* and unison as loud as SOLO */
    c->uni = as_base(p[P_ASSIGN]) == AS_UNISON ? 1u : 0u;
    c->cut = q[P_CUTOFF] * (10.0f / 127.0f);
    x = q[P_RES] * (1.0f / 127.0f); c->res_k = 4.15f * x * (0.45f + 0.55f * x);
    c->comp = 0.35f;
    c->envmod = q[P_ENVMOD] * (9.0f / 127.0f) * (p[P_VCFENV] == VE_NEG1 && !p[P_VCFE3] ? -1.0f : 1.0f);   /* ENV-1 upside down */
    c->vcflfo = q[P_VCFLFO] * (3.0f / 127.0f);
    c->keyflw = q[P_KEYFLW] * (1.0f / 127.0f);
    c->vcfvel = q[P_VCFVEL] * (3.0f / 127.0f);
    c->a1t = par_time(p[P_A1]); c->d1t = par_time(p[P_D1]); c->r1t = par_time(p[P_R1]);
    c->a2t = par_time(p[P_A2]); c->d2t = par_time(p[P_D2]); c->r2t = par_time(p[P_R2]);
    c->env3 = p[P_A3] ? 1u : 0u;                /* 1 is its shortest attack: as ENV-1's 0 */
    c->a3t = par_time(p[P_A3] > 1u ? p[P_A3] : 0u); c->d3t = par_time(p[P_D3]); c->r3t = par_time(p[P_R3]);
    c->s1 = q[P_S1] * (1.0f / 127.0f);
    c->s3 = q[P_S3] * (1.0f / 127.0f);
    c->s2 = q[P_S2] * (1.0f / 127.0f);
    c->envkf = (float)p[P_ENVKF] * (1.0f / 127.0f);
    c->ka1 = env_k(c->a1t, 1.466f); c->kd1 = env_k(c->d1t, 4.6f); c->kr1 = env_k(c->r1t, 4.6f);
    c->ka2 = env_k(c->a2t, 1.466f); c->kd2 = env_k(c->d2t, 4.6f); c->kr2 = env_k(c->r2t, 4.6f);
    c->ka3 = env_k(c->a3t, 1.466f); c->kd3 = env_k(c->d3t, 4.6f); c->kr3 = env_k(c->r3t, 4.6f);
    c->trem = q[P_TREM] * (0.9f / 127.0f);
    c->vcavel = (float)p[P_VCAVEL] * (1.0f / 127.0f);
    c->glide_k = p[P_PORTA] ? env_k(0.004f * jp_exp2((float)p[P_PORTA] * (9.5f / 127.0f)), 2.3f) : 1.0f;
    c->analog = (float)p[P_ANALOG] * (1.0f / 127.0f);
    c->delay_k = p[P_LFODELAY] ? JP_SUBT / (0.02f * jp_exp2((float)p[P_LFODELAY] * (7.6f / 127.0f))) : 1.0f;
    c->spread = (float)jp_g[G_SPREAD] * (0.45f / 127.0f);

    /* the LFO, one value per control step */
    lr = 0.05f * jp_exp2((float)p[P_LFORATE] * (9.2f / 127.0f));
    inc = lr * JP_SUBT;
    c->keyr = p[P_LFOWAVE] == LW_KEY;
    for (i = 0; i < nsb; i++) {
        float v;
        lf_ph[L] += inc;
        if (lf_ph[L] >= 1.0f) { lf_ph[L] -= 1.0f; lf_rnd[L] = jp_randf(); }
        switch (p[P_LFOWAVE]) {                 /* (KEY: a triangle for the wheel's vibrato) */
        case LW_SAW: v = 1.0f - 2.0f * lf_ph[L]; break;
        case LW_SQR: v = lf_ph[L] < 0.5f ? 1.0f : -1.0f; break;
        case LW_RND: v = lf_rnd[L]; break;
        default: v = 4.0f * jp_absf(lf_ph[L] - 0.5f) - 1.0f; break;
        }
        lf_val[L] += (v - lf_val[L]) * 0.35f;   /* a little smoothing: no clicks from the square */
        c->lfo[i] = lf_val[L];
        /* aftertouch: its own vibrato, a singer's (5.5 Hz, up to 20 cent), eased in and out (~60 ms) */
        vb_amt[L] += (after_v - vb_amt[L]) * (JP_SUBT / 0.06f);
        vb_ph[L] += 5.5f * JP_SUBT;
        if (vb_ph[L] >= 1.0f) vb_ph[L] -= 1.0f;
        v = 2.0f * vb_ph[L] - 1.0f;             /* a parabolic sine */
        c->vib[i] = vb_amt[L] * 0.2f * 4.0f * v * (1.0f - jp_absf(v));
    }
}

static void voices_core(uint32_t half, uint32_t n)
{
    uint32_t v, i;
    float *L = bufL[half], *R = bufR[half];
    for (i = 0; i < n; i++) L[i] = R[i] = 0.0f;
    if (fx_two) for (i = 0; i < n; i++) fx_l[half][i] = fx_r[half][i] = 0.0f;
    for (v = half * (JP_NV / 2u); v < (half + 1u) * (JP_NV / 2u); v++)
        voice_render(&jv[v], L, R, fx_two ? fx_l[half] : L, fx_two ? fx_r[half] : R, n);
}

static void eng_init(void)
{
    uint32_t i;
    for (i = 0; i < JP_NV; i++) {
        jv[i].lnote = jv[i].note = 255;
        jv[i].nz = 0x1234567u * (i + 1u);
        jv[i].cutoff_off = jp_randf() * 0.18f;
        jv[i].det_off = jp_randf() * 0.07f;
        jv[i].drift = jv[i].dvel = jp_randf() * 0.5f;
        jv[i].pan_l = jv[i].pan_r = 1.0f;
    }
}

/* block prologue (core 0): the queued keys, the clock, the voices' events. Returns the control steps. */
static uint32_t eng_prologue(uint32_t n)
{
    uint32_t nsb = n / JP_SUB, sb, i, L;
    uint8_t mode = as_base(jp_p[P_ASSIGN]), km = jp_g[G_KEYMODE] <= KM_DUAL ? jp_g[G_KEYMODE] : KM_WHOLE;
    uint8_t nv, locks = 0;

    /* the voices allowed: the setting, or (AUTO) what the load allows */
    switch (jp_g[G_VOICES]) {
    case VO_8: nv = 8; break;
    case VO_12: nv = 12; break;
    case VO_16: nv = 16; break;
    default: nv = eng_nv; break;
    }
    jp_nv_now = nv;
    /* the layers: a change of key mode, split or octave lets every note go first */
    if (km == KM_WHOLE && jp_seqlock) km = KM_LOCK;
    if (km == KM_LOCK && as_km == KM_WHOLE) { as_km = KM_LOCK; locks = 1; sm_ok[1] = 0; }
    else if (km == KM_WHOLE && as_km == KM_LOCK) as_km = KM_WHOLE;
    if (km != as_km || jp_g[G_SPLIT] != as_split || (int8_t)(12 * ((int32_t)jp_g[G_LOWOCT] - 2)) != as_lowoff) {
        as_all_off(0);
        as_km = km;
        as_split = jp_g[G_SPLIT];
        as_lowoff = (int8_t)(12 * ((int32_t)jp_g[G_LOWOCT] - 2));
    }
    if (km == KM_LOCK) { if (!fx_two) fx_begin(); fx_two = 1; fx_left = (uint32_t)(0.5f * JP_SR); }
    else if (fx_two) {                          /* free: until the last of its notes is gone */
        for (i = 0; i < JP_NV; i++) if (jv[i].layer && (jv[i].st2 || jv[i].amp > 0.00001f)) fx_left = (uint32_t)(0.5f * JP_SR);
        fx_left = fx_left > n ? fx_left - n : 0u;
        if (!fx_left || km != KM_WHOLE) fx_two = 0;
    }
    if (km == KM_WHOLE) {
        LA[0].nv = nv; LA[1].nv = 0;
        for (i = 0; i < nv; i++) LA[0].vl[i] = ORDER[i];
    } else {                                    /* UPPER the even places of ORDER (core 0), LOWER the odd (core 1) */
        LA[0].nv = (uint8_t)((nv + 1u) / 2u); LA[1].nv = (uint8_t)(nv / 2u);
        for (i = 0; i < nv; i++) LA[i & 1u].vl[i / 2u] = ORDER[i];
    }
    if (locks && (LA[0].mode == AS_UNISON || LA[0].mode == AS_SOLO))    /* the voices that this layer has no more would stay on their note */
        for (i = 1; i < JP_NV; i += 2u)
            if (jv[ORDER[i]].lgate) vev(&jv[ORDER[i]], 0, 0, EV_OFF, jv[ORDER[i]].lnote, 0);
    for (L = 0; L < 2u; L++) {
        uint8_t m = as_base(lay_p(L)[P_ASSIGN]);
        LA[L].trig = lay_p(L)[P_ASSIGN] == AS_UNI_TR || lay_p(L)[P_ASSIGN] == AS_SOLO_TR;
        if (m != LA[L].mode) {
            uint32_t j;
            for (j = 0; j < JP_NV; j++)
                if (jv[j].lgate && jv[j].llayer == L) vev(&jv[j], L, 0, EV_OFF, jv[j].lnote, 0);
            LA[L].nstack = 0;
            LA[L].mode = m;
        }
    }
    derive(0, nsb);
    derive(1, nsb);
    for (i = 0; i < JP_NV; i++) {
        float sp = (i & 1u) ? jcl[0].spread : -jcl[0].spread;
        if (((i >> 1) & 1u)) sp *= 0.5f;
        if (km == KM_WHOLE ? mode == AS_SOLO : km == KM_LOCK && as_base(lay_p(jv[i].llayer)[P_ASSIGN]) == AS_SOLO) sp = 0.0f;   /* one voice: in the middle */
        jv[i].pan_l = 1.0f - sp;
        jv[i].pan_r = 1.0f + sp;
    }
    eng_seq_on = jp_seq_play && jp_g[G_PLAYMODE] != PM_DRUMS;
    eng_dr_on = jp_seq_play && jp_g[G_PLAYMODE] != PM_SEQ;

    while (kq_r != kq_w) {
        uint32_t r = kq_r % KQ;
        uint8_t t = kq[r].type, a = kq[r].a, b = kq[r].b;
        kq_r++;
        switch (t) {
        case KE_ON:
            if (eng_seq_on && !jp_seq_rec && jp_g[G_SEQKEY]) { jp_transpose = (int8_t)((int32_t)a - 60); break; }
            if (jp_arp_on && !eng_seq_on) { ar_vel = b; ar_add(a); break; }
            as_on(a, b, 0);
            break;
        case KE_OFF:
            if (eng_seq_on && !jp_seq_rec && jp_g[G_SEQKEY]) break;
            if (jp_arp_on && !eng_seq_on) { ar_remove(a); break; }
            as_off(a, 0);
            break;
        case KE_SUSTAIN: as_sustain_set(a, 0); break;
        case KE_BEND: bend_v = ((float)((int32_t)a << 7 | b) - 8192.0f) * (1.0f / 8192.0f); break;
        case KE_WHEEL: wheel_v = (float)a * (1.0f / 127.0f); break;
        case KE_AFTER: after_v = a > 72u ? (float)(a - 72u) * (1.0f / 55.0f) : 0.0f; break;   /* only a hard press */
        case KE_DRUM: dr_trigger(a, (float)b * (1.0f / 127.0f), 0); break;
        case KE_PANIC:
            as_sustain = 0;
            after_v = 0.0f;
            as_all_off(0);
            ar_n = ar_phys = 0; ar_note = 255; sq_n[0] = sq_n[1] = 255;
            for (i = 0; i < PH_N; i++) ph_v[i].on = 0;
            break;
        }
    }
    /* the transport, the sequencer, the arp: on and off */
    if (jp_seq_play != tp_was) {
        tp_was = jp_seq_play;
        if (tp_was) { ck_restart = 1; ck_step = 0; sq_step = 0; }
        else jp_dr_step_shown = 255;
    }
    if (eng_seq_on != sq_was) {
        sq_was = eng_seq_on;
        if (sq_was) { sq_step = 0; ph_now = jp_phr; jp_transpose = 0; if (ar_note != 255u) { as_off(ar_note, 0); ar_note = 255; } }
        else {
            seq_let_go(0);
            jp_seq_pos_shown = 255;
        }
    }
    if (jp_arp_on != ar_was) {
        ar_was = jp_arp_on;
        if (!ar_was) { if (ar_note != 255u) { as_off(ar_note, 0); ar_note = 255; } ar_n = ar_phys = 0; }
        else ar_pos = 0;
    }
    if (jp_arp_on && !eng_seq_on && !ar_n && ar_note != 255u) { as_off(ar_note, 0); ar_note = 255; }

    if (jp_ext) {                               /* MIDI clock: a step on every sixth tick (at the block's start) */
        uint32_t run = jp_seq_play || (jp_arp_on && ar_n);
        while (ext_pending) {
            ext_pending--;
            ext_measure();
            if (!run) continue;
            if (ck_restart || ext_wait) {       /* START, the transport, the arp's first note: on this tick */
                ck_restart = ext_wait = 0; ck_pos = 0.0f; ar_pos = 0; ext_cnt = 0;
                clock_set(); clock_step(0);
            } else if (++ext_cnt >= ext_need) { ext_cnt = 0; ck_pos = 0.0f; clock_set(); clock_step(0); }
        }
        if (run)
            for (sb = 0; sb < nsb; sb++) {
                ck_pos += (float)JP_SUB;
                if (!ck_gated && ck_pos >= ck_len * ck_gate) { ck_gated = 1; clock_gate_off((uint8_t)sb); }
                if (ph_now) ph_gate((uint8_t)sb);
            }
        ext_frames += nsb * JP_SUB;
    } else if (jp_seq_play || (jp_arp_on && ar_n)) {
        ext_frames += nsb * JP_SUB;
        if (ck_restart) { ck_restart = 0; ck_pos = 0.0f; ar_pos = 0; clock_set(); clock_step(0); }
        else clock_set();
        for (sb = 0; sb < nsb; sb++) {
            ck_pos += (float)JP_SUB;
            if (!ck_gated && ck_pos >= ck_len * ck_gate) { ck_gated = 1; clock_gate_off((uint8_t)sb); }
            if (ck_pos >= ck_len) { ck_pos -= ck_len; clock_step((uint8_t)sb); }
            if (ph_now) ph_gate((uint8_t)sb);
        }
    }
    return nsb;
}

/* the voices' load: AUTO voices follow it (busy is the time that a block of n samples took over its budget, x 256). Every block takes something
 * else, and a figure that shows each one flickers: GLOBAL has the most there was in the last two seconds, looked at twice a second */
static void eng_load(uint32_t busy, uint32_t n)
{
    static uint8_t most[4], at;                 /* of each half second; the one that is going on */
    static uint32_t gone;
    uint32_t i, act = 0, pc = busy * 100u >> 8;
    for (i = 0; i < JP_NV; i++) if (jv[i].st2) act++;
    jp_active = (uint8_t)act;
    if (pc > most[at]) most[at] = (uint8_t)(pc > 255u ? 255u : pc);
    if ((gone += n) >= 22050u) {
        for (gone = pc = i = 0; i < 4u; i++) if (most[i] > pc) pc = most[i];
        jp_cpu = (uint8_t)pc;
        at = (at + 1u) & 3u; most[at] = 0;
    }
    if (busy > 230u) {                          /* over 90 %: one voice less, now */
        if (eng_nv > 6u) eng_nv--;
        eng_under = 0;
    } else if (busy < 140u && act >= eng_nv) {  /* under 55 % with all of them playing: one more, after a while */
        if (++eng_under > 400u && eng_nv < JP_NV) { eng_nv++; eng_under = 0; }
    }
}

/* LOW COMP: the low band lifted and held, last before the output (the idea of an analog low-frequency compressor).
 * One knob: more of it lowers the threshold and raises the gain. A one-pole band (no phase trouble when it is added
 * back), one detector for both sides (the image stays put), a soft knee and a little saturation in the band only. */
static float lc_l, lc_r, lc_env, lc_amt, lc_gr = 1.0f, lc_pre = 1.0f, lc_hl, lc_hr;
static volatile float jp_lc_gr = 1.0f;           /* for the meter: 1 = not holding back */
static void low_comp(float *L, float *R, uint32_t n)
{
    float t = (float)jp_g[G_LOWC] * (1.0f / 127.0f), k = 1.0f - jp_exp2(-1.442695f * 6.2831853f * 210.0f / JP_SR);
    float kh = 1.0f - jp_exp2(-1.442695f * 6.2831853f * 900.0f / JP_SR);
    float at = 1.0f - jp_exp2(-1.442695f / (0.008f * JP_SR)), re = 1.0f - jp_exp2(-1.442695f / (0.16f * JP_SR));
    uint32_t i;
    if (jp_g[G_LOWC] == 0u && lc_amt < 0.001f) { lc_amt = 0.0f; jp_lc_gr = lc_gr = 1.0f; return; }
    for (i = 0; i < n; i++) {
        float d, thr, x, gr, a, b, w, trim;
        if (!(i & 15u)) { lc_amt += (t - lc_amt) * 0.012f; lc_pre = jp_exp2(lc_amt * 3.0f); }   /* to +18 dB */
        lc_l += (L[i] - lc_l) * k;
        lc_r += (R[i] - lc_r) * k;
        d = jp_absf(lc_l) > jp_absf(lc_r) ? jp_absf(lc_l) : jp_absf(lc_r);
        lc_env += (d - lc_env) * (d > lc_env ? at : re);
        thr = 0.30f;
        x = lc_env * lc_pre;
        gr = x > thr ? (thr + (x - thr) * 0.22f) / x : 1.0f;
        lc_gr += (gr - lc_gr) * 0.02f;
        a = lc_l * lc_pre * lc_gr; b = lc_r * lc_pre * lc_gr;
        w = 1.0f + 1.6f * lc_amt;                /* the warmth: the band driven, its overtones make the bass audible */
        a = jp_clip(a * w + 0.12f * lc_amt) - jp_clip(0.12f * lc_amt); b = jp_clip(b * w + 0.12f * lc_amt) - jp_clip(0.12f * lc_amt);
        a *= 1.0f / (1.0f + 0.75f * lc_amt); b *= 1.0f / (1.0f + 0.75f * lc_amt);
        lc_hl += (a - lc_hl) * kh; lc_hr += (b - lc_hr) * kh;
        w = lc_amt > 0.05f ? 1.0f : lc_amt * 20.0f;
        trim = 1.0f - 0.12f * lc_amt;            /* room for it */
        L[i] = L[i] * trim + (lc_hl - lc_l) * w;
        R[i] = R[i] * trim + (lc_hr - lc_r) * w;
    }
    jp_lc_gr = lc_gr;
}

/* the chorus and what follows it, with the locked sequence beside the keys' sound */
static void fx_apart(float *L, float *R, uint32_t n)
{
    float *A = fx_l[0], *B = fx_r[0], k = 1.0f / (float)n, d0 = dl_send, r0 = rv_send, t, e, dd[2], dr[3];
    uint32_t i;
    for (i = 0; i < n; i++) { A[i] += fx_l[1][i]; B[i] += fx_r[1][i]; fx_el[i] = fx_er[i] = 0.0f; }
    flanger(1, A, B, n);
    chorus(1, A, B, n);
    dd[0] = (fx_amount(0, P_DLYSEND) - d0) * k; dd[1] = (fx_amount(1, P_DLYSEND) - fx_dly) * k;
    for (i = 0; i < n; i++) {
        d0 += dd[0]; fx_dly += dd[1];
        fx_in[i] = 0.5f * ((L[i] + R[i]) * d0 + (A[i] + B[i]) * fx_dly);
    }
    delay(fx_el, fx_er, n);
    t = d0 + fx_dly;
    e = t > 1e-4f ? (d0 * fx_amount(0, P_REVSEND) + fx_dly * fx_amount(1, P_REVSEND)) / t : fx_erev;   /* (nothing goes in: what rings on keeps its own) */
    dr[0] = (fx_amount(0, P_REVSEND) - r0) * k; dr[1] = (fx_amount(1, P_REVSEND) - fx_rev) * k; dr[2] = (e - fx_erev) * k;
    for (i = 0; i < n; i++) {
        r0 += dr[0]; fx_rev += dr[1]; fx_erev += dr[2];
        fx_in[i] = 0.5f * ((L[i] + R[i]) * r0 + (A[i] + B[i]) * fx_rev + (fx_el[i] + fx_er[i]) * fx_erev);
        L[i] += A[i] + fx_el[i]; R[i] += B[i] + fx_er[i];
    }
    reverb(L, R, n);
}

/* the mix into the host's Q15 frames (a DC block at ~8 Hz, then the soft clip) */
static float dc_xl, dc_xr, dc_yl, dc_yr;
static void eng_out(int32_t *out, uint32_t n, uint32_t both)
{
    uint32_t i;
    float *L = bufL[0], *R = bufR[0];
    float dg = (float)jp_g[G_DRLEVEL] * (1.0f / 127.0f);
    if (both)
        for (i = 0; i < n; i++) { L[i] += bufL[1][i]; R[i] += bufR[1][i]; }
    flanger(0, L, R, n);
    chorus(0, L, R, n);
    if (!fx_two) { delay(L, R, n); reverb(L, R, n); }
    else fx_apart(L, R, n);
    drums_render(n);                            /* the drums: beside the chorus, not through it */
    dg = dg * dg * 0.8f;
    if (!jp_g[G_LOWCDR]) low_comp(L, R, n);
    for (i = 0; i < n; i++) { L[i] += dbufL[i] * dg; R[i] += dbufR[i] * dg; }
    if (jp_g[G_LOWCDR]) low_comp(L, R, n);
    for (i = 0; i < n; i++) {
        float l, r;
        dc_yl = L[i] - dc_xl + 0.9989f * dc_yl; dc_xl = L[i];
        dc_yr = R[i] - dc_xr + 0.9989f * dc_yr; dc_xr = R[i];
        l = jp_clip(dc_yl) * 32000.0f;
        r = jp_clip(dc_yr) * 32000.0f;
        out[2u * i] += (int32_t)l;
        out[2u * i + 1u] += (int32_t)r;
    }
}

#endif
