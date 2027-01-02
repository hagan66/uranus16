/* SPDX-License-Identifier: GPL-3.0-only */
/* URANUS 16: the picture on each page, 240 x 80, of what its knobs do. All are computed from the values, with the engine's own formulas where it has
 * one, in the host's canvas; nothing is kept. pic_draw(page) draws it, pic_sig(page) says when it has to be drawn again (it covers all that is read here).
 * Included by uranus88.c, main loop only. */
#ifndef JP_PICS_H
#define JP_PICS_H

#define PIC_W 224                               /* the curve: x 8 .. 231 */
#define PIC_H 80
#ifndef PIC_HOOK                                /* the browser editor takes the curves as they are, and how a text is placed (web/wasm.c) */
#define PIC_HOOK(kind, x0, n, a, b, c) 0
#define PIC_ANCHOR(at) ((void)0)
#endif
#define C_GRID HB_RGB(26, 26, 30)
#define C_MID  HB_RGB(62, 62, 68)
static float pic_y[PIC_W];

static uint16_t shade(uint16_t c, uint32_t q)   /* q/32 of a colour */
{ return (uint16_t)(((uint32_t)(c >> 11) * q >> 5) << 11 | ((c >> 5 & 63u) * q >> 5) << 5 | ((c & 31u) * q >> 5)); }

static float pic_log2(float x)                  /* to about 1/1000 */
{
    jp_fu_t r;
    int32_t e;
    r.f = x < 1e-30f ? 1e-30f : x;
    e = (int32_t)(r.u >> 23) - 127;
    r.u = (r.u & 0x7FFFFFu) | 0x3F800000u;
    return (float)e - 2.512877f + r.f * (4.070136f + r.f * (-2.120699f + r.f * (0.645144f - 0.081614f * r.f)));
}
static float pic_sin(float t)                   /* t in turns, 0 or more */
{
    float w = 2.0f * (t - (float)(int32_t)t), y;
    if (w > 1.0f) w -= 2.0f;
    y = 4.0f * w * (1.0f - jp_absf(w));
    return y + 0.225f * (y * jp_absf(y) - y);
}
static uint32_t pic_rnd;                        /* the same noise each time: a picture that is drawn again does not flicker */
static float pic_noise(void) { pic_rnd = pic_rnd * 1103515245u + 12345u; return (float)(int32_t)pic_rnd * (1.0f / 2147483648.0f); }
static float unit(uint32_t v) { return (float)v * (1.0f / 127.0f); }

/* pic_y as a line, -1 .. 1 round a middle, two rows thick; or 0 .. 1 and filled below */
static void pic_line(int32_t x0, int32_t n, int32_t mid, float amp, uint16_t c)
{
    int32_t i, y, was = 0;
    if (PIC_HOOK(2, x0, n, mid, amp, c)) return;
    for (i = 0; i < n; i++) {
        float v = pic_y[i] > 1.0f ? 1.0f : pic_y[i] < -1.0f ? -1.0f : pic_y[i];
        y = mid - (int32_t)(v * amp + (v < 0.0f ? -0.5f : 0.5f));
        if (!i) was = y;
        D_cv_rect(x0 + i, y < was ? y : was, 1, (y < was ? was - y : y - was) + 2, c);
        was = y;
    }
}
static void pic_fill(int32_t x0, int32_t n, int32_t top, int32_t h, uint16_t c)
{
    int32_t i, y, was = 0;
    if (PIC_HOOK(3, x0, n, top, h, c)) return;
    for (i = 0; i < n; i++) {
        float v = pic_y[i] > 1.0f ? 1.0f : pic_y[i] < 0.0f ? 0.0f : pic_y[i];
        y = top + h - (int32_t)(v * (float)h + 0.5f);
        if (!i) was = y;
        D_cv_rect(x0 + i, y, 1, top + h - y, shade(c, 7));
        D_cv_rect(x0 + i, y < was ? y : was, 1, (y < was ? was - y : y - was) + 2, c);
        was = y;
    }
}
static void pic_text(int32_t x, int32_t y, const char *s, uint16_t c) { PIC_ANCHOR(0); D_cv_text(x, y, 0, s, c); }
static void pic_right(int32_t y, const char *s, uint16_t c) { PIC_ANCHOR(2); D_cv_text(232 - H->text_w(0, s), y, 0, s, c); }
static void pic_mid(int32_t x, int32_t y, uint32_t big, const char *s, uint16_t c) { PIC_ANCHOR(1); D_cv_text(x - H->text_w(big, s) / 2, y, big, s, c); }
static void pic_off(void) { pic_mid(120, 24, 1, "OFF", C_MID); }

/* ---- the oscillators: three periods at 8', computed as voice_render does, a step a column */
static float pic_width(uint32_t vco)            /* the pulse's width: where it is furthest from a square */
{
    uint32_t v = vco == 2u && jp_p[P_PWM2] != PW2_VCO1 ? jp_p[P_PW2] : jp_p[P_PW];
    return 0.5f - 0.46f * unit(v);
}
static void pic_osc(uint32_t what)              /* 1: VCO-1, 2: VCO-2, 3: the two mixed */
{
    const float u = 3.0f / (float)PIC_W;
    float i1 = u * jp_exp2(JP_RANGE1[jp_p[P_V1RANGE] > 5u ? 5u : jp_p[P_V1RANGE]] * (1.0f / 12.0f));
    float i2 = u * jp_exp2((JP_RANGE2[jp_p[P_V2RANGE] > 8u ? 8u : jp_p[P_V2RANGE]] + ((float)jp_p[P_V2FINE] - 64.0f) * (1.0f / 64.0f)) * (1.0f / 12.0f));
    float xm = unit(jp_p[P_XMOD]), w1 = pic_width(1), w2 = pic_width(2), p1 = 0.0f, p2 = 0.0f, o1, o2 = 0.0f, hp = 0.0f, hk = 0.0f, v;
    int32_t i;
    xm = xm * xm * 4.0f;
    if (what == 3u && jp_p[P_HPF])              /* its corner against a note of 220 Hz */
        hk = 1.0f - jp_exp2(-1.442695f * 6.2831853f * 15.0f * jp_exp2((float)jp_p[P_HPF] * (6.5f / 127.0f)) / (220.0f * (float)PIC_W / 3.0f));
    pic_rnd = 16u;
    for (i = what == 3u ? -2 * PIC_W : 0; i < PIC_W; i++) {
        float d = i1 + xm * i1 * o2;
        uint32_t wrap = 0;
        if (d < 0.0f) d = 0.0f;
        if (d > 0.45f) d = 0.45f;
        switch (jp_p[P_V1WAVE] & 3u) {
        case W1_SAW: o1 = 2.0f * p1 - 1.0f; break;
        case W1_PULSE: o1 = p1 < w1 ? 1.0f : -1.0f; break;
        case W1_SQR: o1 = p1 < 0.5f ? 1.0f : -1.0f; break;
        default: o1 = 4.0f * jp_absf(p1 - 0.5f) - 1.0f; break;
        }
        switch (jp_p[P_V2WAVE] & 3u) {
        case W2_SAW: o2 = 2.0f * p2 - 1.0f; break;
        case W2_PULSE: o2 = p2 < w2 ? 1.0f : -1.0f; break;
        case W2_NOISE: o2 = pic_noise(); break;
        default: v = 2.0f * p2 - 1.0f; o2 = 4.0f * v * (1.0f - jp_absf(v)); break;
        }
        v = what == 1u ? o1 : what == 2u ? o2 : (o1 * unit(jp_p[P_MIX1]) + o2 * unit(jp_p[P_MIX2])) * 0.5f * unit(jp_p[P_LEVEL]);
        if (hk > 0.0f) { hp += (v - hp) * hk; v -= hp; }
        if (i >= 0) pic_y[i] = v;
        p1 += d; if (p1 >= 1.0f) { p1 -= 1.0f; wrap = 1; }
        if (jp_p[P_SYNC] && wrap) p2 = d > 0.0f ? p1 / d * i2 : 0.0f;
        else p2 += i2;
        while (p2 >= 1.0f) p2 -= 1.0f;
    }
}

static void pic_pulse(int32_t y, uint32_t vco, uint16_t c)  /* PULSE WIDTH's two rows: two periods, 100 columns each */
{
    uint32_t w = vco == 2u ? jp_p[P_V2WAVE] : jp_p[P_V1WAVE], by = vco == 2u && jp_p[P_PWM2] != PW2_VCO1 ? jp_p[P_PWM2] - 1u : jp_p[P_PWMSRC];
    int32_t q = (int32_t)(pic_width(vco) * 100.0f + 0.5f), i;
    uint32_t on = w == (vco == 2u ? (uint32_t)W2_PULSE : (uint32_t)W1_PULSE);
    char b[24], *e;
    if (!on) c = C_MID;
    pic_text(8, y + 8, vco == 2u ? "2" : "1", on ? C_TEXT : C_DIM);
    for (i = 0; i < 2; i++) {
        int32_t x = 28 + i * 100;
        if (by != PWM_MAN) {                    /* it moves between a square and this */
            D_cv_rect(x + q, y, 50 - q, 32, shade(c, 9));
            D_cv_rect(x + 50, y, 1, 32, c);
        }
        D_cv_rect(x, y, 2, 32, c);
        D_cv_rect(x, y, q, 2, c);
        D_cv_rect(x + q, y, 2, 32, c);
        D_cv_rect(x + q, y + 30, 100 - q, 2, c);
    }
    if (on) return;                             /* a width is only heard in a pulse: say what is there instead */
    e = put(b, vco == 2u ? "VCO-2 IS " : "VCO-1 IS ");
    put(e, vco == 2u ? N_W2[w & 3u] : N_W1[w & 3u]);
    i = H->text_w(0, b);
    D_cv_rect(128 - i / 2 - 4, y + 7, i + 8, 18, C_BG);
    pic_mid(128, y + 8, 0, b, C_AMBER);
}

/* ---- envelopes and the LFO */
static int32_t pic_env(uint32_t a, uint32_t d, uint32_t s, uint32_t r)      /* into pic_y; where the key is let go */
{
    int32_t A = 4 + (int32_t)a * 48 / 127, D = 8 + (int32_t)d * 60 / 127, R = 8 + (int32_t)r * 48 / 127, up = A + D + 40, i;
    float sus = unit(s), at = sus;
    for (i = 0; i < PIC_W; i++) {
        if (i < A) pic_y[i] = 1.3f * (1.0f - jp_exp2(-2.115f * (float)i / (float)A));
        else if (i < up) pic_y[i] = at = sus + (1.0f - sus) * jp_exp2(-6.636f * (float)(i - A) / (float)D);
        else pic_y[i] = at * jp_exp2(-6.636f * (float)(i - up) / (float)R);
    }
    return up;
}
static int32_t pic_env3(void)
{ uint32_t i = jp_p[P_A3] ? P_A3 : P_A1; return pic_env(jp_p[i], jp_p[i + 1u], jp_p[i + 2u], jp_p[i + 3u]); }

static float pic_lfo(int32_t i)                 /* the LFO at column i, DELAY's fade in it: 1 .. 12 periods */
{
    static const int8_t RND[13] = {20, -90, 60, 110, -40, -120, 75, 5, -70, 125, -15, 90, -100};
    float t = (float)i * (1.0f / (float)PIC_W), fade = unit(jp_p[P_LFODELAY]) * 0.9f, p, v;
    uint32_t w = jp_p[P_LFOWAVE];
    p = t * (w == LW_KEY ? 4.0f : 1.0f + 11.0f * unit(jp_p[P_LFORATE]));
    fade = fade > 0.0f && t < fade ? t / fade : 1.0f;
    if (w == LW_RND || w == LW_KEY) v = (float)RND[(uint32_t)p % 13u] * (1.0f / 127.0f);
    else {
        p -= (float)(int32_t)p;
        v = w == LW_SAW ? 1.0f - 2.0f * p : w == LW_SQR ? (p < 0.5f ? 1.0f : -1.0f) : 4.0f * jp_absf(p - 0.5f) - 1.0f;
    }
    return v * fade;
}

/* ---- the filter */
static float vcf_g(float oct) { return jp_tan(3.14159265f * 16.0f / JP_SR * jp_exp2(oct)); }
static float vcf_db(float oct, float cut, float res, uint32_t slope)    /* its gain in dB, oct octaves above 16 Hz: the ladder voice_render solves */
{
    float x = res * (1.0f / 127.0f), k = 4.15f * x * (0.45f + 0.55f * x), w = vcf_g(oct) / vcf_g(cut * (10.0f / 127.0f));
    float ar = 1.0f - w * w, ai = 2.0f * w, dr = ar * ar - ai * ai + k, di = 2.0f * ar * ai, g = 1.0f + 0.35f * k;
    return 3.0103f * pic_log2(g * g * (slope ? ar * ar + ai * ai : 1.0f) / (dr * dr + di * di + 1e-6f));
}
static float pic_envmod(void) { return (float)jp_p[P_ENVMOD] * (jp_p[P_VCFENV] == VE_NEG1 && !jp_p[P_VCFE3] ? -9.0f / 127.0f : 9.0f / 127.0f); }
static void pic_reach(int32_t x0, int32_t w, int32_t y, int32_t h, float from, float to, uint16_t c)    /* from .. to, in octaves on an axis of ten */
{
    int32_t a, b;
    if (from > to) { float t = from; from = to; to = t; }
    if (from < 0.0f) from = 0.0f;
    if (to > 10.0f) to = 10.0f;
    if (to <= from) return;
    a = (int32_t)(from * 0.1f * (float)w); b = (int32_t)(to * 0.1f * (float)w);
    D_cv_rect(x0 + a, y, b - a + 1, h, c);
}

/* ---- a keyboard: whites w wide from note lo (a C); pic_key says which are coloured */
static uint8_t pic_key[128];
static const uint8_t PIC_WN[7] = {0, 2, 4, 5, 7, 9, 11};
static int32_t pic_key_x(uint32_t semis, int32_t w)      /* the middle of a key */
{
    static const uint8_t AT[12] = {1, 2, 3, 4, 5, 7, 8, 9, 10, 11, 12, 13};     /* in half whites */
    return ((int32_t)(semis / 12u) * 14 + AT[semis % 12u]) * w / 2;
}
static void pic_keys(int32_t x0, int32_t y, int32_t h, int32_t w, uint32_t lo, uint32_t whites, const uint16_t *col)
{
    uint32_t i, n;
    for (i = 0; i < whites; i++) {
        n = lo + i / 7u * 12u + PIC_WN[i % 7u];
        D_cv_rect(x0 + (int32_t)i * w, y, w > 4 ? w - 1 : w, h, pic_key[n & 127u] ? col[pic_key[n & 127u]] : col[0]);
        if (w <= 4 && i) D_cv_rect(x0 + (int32_t)i * w, y, 1, h, C_BG);
    }
    for (i = 0; i + 1u < whites; i++) {
        if (i % 7u == 2u || i % 7u == 6u) continue;
        n = lo + i / 7u * 12u + PIC_WN[i % 7u] + 1u;
        if (w > 4) {
            D_cv_rect(x0 + (int32_t)(i + 1u) * w - 4, y, 7, h * 5 / 8, C_BG);
            D_cv_rect(x0 + (int32_t)(i + 1u) * w - 3, y, 5, h * 5 / 8 - 1, pic_key[n & 127u] ? col[pic_key[n & 127u]] : HB_RGB(46, 46, 52));
        } else D_cv_rect(x0 + (int32_t)(i + 1u) * w - 1, y, 2, h * 5 / 8, C_BG);
    }
}

static void pic_assign(uint16_t c)              /* what one key plays */
{
    static const char *const SAY[7] = {"KEYS TAKE VOICES IN TURN", "KEYS TAKE THE FIRST FREE", "ALL VOICES ON ONE KEY", "ONE KEY AT A TIME",
                                       "ONE KEY PLAYS A CHORD", "ALL VOICES, EACH KEY ANEW", "ONE KEY, EACH TIME ANEW"};
    const uint16_t col[3] = {HB_RGB(170, 168, 158), C_LED, C_AMBER};
    uint32_t m = jp_p[P_ASSIGN] > AS_SOLO_TR ? 0u : jp_p[P_ASSIGN], b = as_base((uint8_t)m), i, nv = jp_nv_now;
    float d = unit(jp_p[P_VDEPTH]);
    int32_t x = 10 + pic_key_x(24, 10), w = (int32_t)jp_p[P_BEND];
    for (i = 0; i < 128u; i++) pic_key[i] = 0;
    pic_mid(120, 0, 0, SAY[m], C_TEXT);
#define VOICE(px, lv) D_cv_rect((px), 40 - (int32_t)((lv) * 20.0f), 2, (int32_t)((lv) * 20.0f) + 1, c)
    if (b == AS_CHORD) {
        const int8_t *iv = CHORDS_IV[(uint32_t)(d * 13.99f)];
        for (i = 0; i < 4u && iv[i] >= 0; i++) { pic_key[60 + iv[i]] = 2; VOICE(10 + pic_key_x(24u + (uint32_t)iv[i], 10) - 1, 0.8f); }
    } else if (b == AS_SOLO) {                  /* and its octaves below */
        VOICE(x - 1, 1.0f);
        if (d > 0.0f) { pic_key[48] = 2; VOICE(10 + pic_key_x(12, 10) - 1, d * 2.0f > 1.0f ? 1.0f : d * 2.0f); }
        if (d > 0.5f) { pic_key[36] = 2; VOICE(10 + pic_key_x(0, 10) - 1, d * 2.0f - 1.0f); }
    } else if (b == AS_UNISON)
        for (i = 0; i < nv; i++) VOICE(x - 1 + (int32_t)(d * 44.0f * ((float)i / (float)(nv > 1u ? nv - 1u : 1u) - 0.5f)), 1.0f);
    else {
        VOICE(x - 1, 1.0f);
        if (d > 0.0f) VOICE(x + 3 + (int32_t)(d * 18.0f), 0.35f + d * 0.65f);
        if (d > 0.6f && nv >= 12u) VOICE(x - 5 - (int32_t)(d * 18.0f), (d - 0.6f) * 2.5f);
    }
#undef VOICE
    pic_key[60] = 1;
    pic_keys(10, 42, 24, 10, 36, 22, col);
    for (i = 0; i < PIC_W; i++) pic_y[i] = pic_sin((float)i * (12.0f / (float)PIC_W));  /* the wheel's vibrato, and how far BEND goes */
    if (jp_p[P_WHEEL]) pic_line(8, PIC_W, 73, 5.0f * unit(jp_p[P_WHEEL]), C_MID);
    if (w) {
        D_cv_rect(x - w * 6, 72, w * 12 + 1, 2, c);
        D_cv_rect(x - w * 6, 69, 2, 8, c); D_cv_rect(x + w * 6 - 1, 69, 2, 8, c);
    }
}

static char *pic_sound(char *b, const char *what, uint32_t slot, const char *name)
{
    uint32_t i;
    b = put(b, what);
    if (slot < JP_PATCHES) b = put_u(b, slot + 1u); else b = put(b, "---");
    *b++ = ' ';
    for (i = 0; i < JP_NAME && name[i]; i++) *b++ = name[i];
    while (b[-1] == ' ') b--;
    *b = 0;
    return b;
}
static void pic_keymode(void)
{
    const uint16_t col[3] = {SEC[CO_WHITE], SEC[CO_ORANGE], SEC[CO_WHITE]};
    uint32_t m = jp_g[G_KEYMODE], low = jp_g[G_LOWER] % JP_PATCHES, i;
    char b[40], *e;
    for (i = 0; i < 128u; i++) pic_key[i] = m == KM_SPLIT && i < jp_g[G_SPLIT] ? 1 : 0;
    if (m == KM_DUAL) {
        pic_keys(8, 4, 16, 3, 0, 75, col);
        for (i = 0; i < 128u; i++) pic_key[i] = 1;
        pic_keys(8, 22, 16, 3, 0, 75, col);
    } else pic_keys(8, 4, 34, 3, 0, 75, col);
    pic_sound(b, m == KM_SPLIT || m == KM_DUAL ? "UPPER " : "ALL KEYS ", ed_new ? JP_PATCHES : cur, name_now());
    pic_text(8, 43, b, SEC[CO_WHITE]);
    if (m != KM_SPLIT && m != KM_DUAL) return;
    e = pic_sound(b, "LOWER ", low, lib[low].name);
    if (jp_g[G_LOWOCT] != 2u) put(e, jp_g[G_LOWOCT] == 0u ? " -2" : jp_g[G_LOWOCT] == 1u ? " -1" : " +1");
    pic_text(8, 62, b, SEC[CO_ORANGE]);
}

/* ---- the effects */
static float pic_comb(float hz, float fb, uint32_t mode)       /* the flanger's (or the phaser's) gain in dB, in the middle of its sweep */
{
    float re, im, a, b, n, wet = jp_sqrt1(1.0f - fb * fb) * (fb < 0.0f ? -1.0f : 1.0f);
    if (mode == FL_FLANGER) {                   /* 0.35 ms x 2^2.16 */
        float t = hz * 0.001564f;
        re = pic_sin(t + 0.25f); im = -pic_sin(t);
    } else {                                    /* six all-passes at 700 Hz */
        float w = hz * (1.0f / 700.0f), q = 1.0f / (1.0f + w * w), r1 = (1.0f - w * w) * q, i1 = -2.0f * w * q, r2 = r1 * r1 - i1 * i1, i2 = 2.0f * r1 * i1;
        float r4 = r2 * r2 - i2 * i2, i4 = 2.0f * r2 * i2;
        re = r4 * r2 - i4 * i2; im = r4 * i2 + i4 * r2;
    }
    a = 1.0f - fb * re; b = -fb * im; n = 1.0f / (a * a + b * b + 1e-6f);       /* x + wet * D / (1 - fb D) */
    { float r = (re * a + im * b) * n, i = (im * a - re * b) * n; re = 1.0f + wet * r; im = wet * i; }
    return 3.0103f * pic_log2(0.5f * (re * re + im * im) + 1e-6f);
}
static void pic_echo(int32_t x, float v, uint32_t up, uint32_t down, uint16_t c)
{
    int32_t h = (int32_t)(jp_sqrt1(v) * 35.0f + 0.5f);     /* (the root: a faint one is heard, so it is seen) */
    if (up) D_cv_rect(x, 39 - h, 4, h, c);
    if (down) D_cv_rect(x, 41, 4, h, c);
}
static float pic_send(uint32_t v) { float x = unit(v); return x * (0.35f + 0.65f * x); }    /* AMOUNT's curve */

static void pic_delay(uint16_t c)               /* one bar, four beats: the note, and what comes back */
{
    static const float T[DL_TIMES] = {0.5f, 1.0f, 1.33333f, 1.5f, 2.0f, 2.66667f, 3.0f, 4.0f};      /* in sixteenths */
    float t = T[jp_g[G_DLYTIME] % DL_TIMES] * 14.0f, a = pic_send(jp_p[P_DLYSEND]), fb = unit(jp_g[G_DLYFB]) * 0.9f;
    uint32_t n, pong = jp_g[G_DLYMODE] == DL_PONG;
    for (n = 0; n < 5u; n++) D_cv_rect(8 + (int32_t)n * 56, 4, 1, 72, C_GRID);
    D_cv_rect(8, 40, PIC_W, 1, C_MID);
    pic_echo(8, 1.0f, 1, 1, C_TEXT);
    for (n = 1; n < 34u && a > 0.012f; n++, a *= fb) {
        int32_t x = 8 + (int32_t)(t * (float)n + 0.5f);
        if (x > 228) break;
        pic_echo(x, a, !pong || (n & 1u), !pong || !(n & 1u), c);
    }
    if (pong) { pic_right(0, "L", C_DIM); pic_right(64, "R", C_DIM); }
    if (!jp_p[P_DLYSEND]) pic_text(40, 12, "AMOUNT 0: NO ECHO", C_AMBER);
}
static void pic_reverb(uint16_t c)              /* four seconds: the note, and the room after it; inside, how long its treble lasts */
{
    static const uint8_t STEP[4] = {3, 5, 3, 2};
    uint32_t type = jp_g[G_REVTYPE] & 3u;
    float t60 = 0.25f * jp_exp2((float)jp_g[G_REVTIME] * (5.0f / 127.0f)) * (type == RV_ROOM ? 0.6f : 1.0f), a = pic_send(jp_p[P_REVSEND]), hi = 0.12f + 0.8f * unit(jp_g[G_REVTONE]);
    int32_t x, h;
    if (type == RV_OFF) { pic_off(); return; }
    a = a > 0.0f ? jp_sqrt1(a) : 0.0f;          /* (roots here as well: half the fall) */
    pic_rnd = 7u;
    for (x = 8; x < PIC_W; x += STEP[type]) {
        float t = (float)x * (4.0f / (float)PIC_W), v = a * (0.78f + 0.22f * pic_noise());
        h = (int32_t)(v * jp_exp2(-4.983f * t / t60) * 70.0f + 0.5f);
        D_cv_rect(8 + x, 76 - h, STEP[type] - 1, h, shade(c, 14));
        h = (int32_t)(v * jp_exp2(-4.983f * t / (t60 * hi)) * 70.0f * (0.5f + 0.5f * hi) + 0.5f);
        D_cv_rect(8 + x, 76 - h, STEP[type] - 1, h, c);
    }
    D_cv_rect(8, 76, PIC_W, 1, C_MID);
    D_cv_rect(8, 4, 4, 72, C_TEXT);
    if (!jp_p[P_REVSEND]) pic_text(40, 32, "AMOUNT 0: NO REVERB", C_AMBER);
}

/* LOW COMP's meter: how hard it holds the low end back, 0 dB at the right (as such a needle does), 12 at the left */
static uint32_t meter_pos(void)
{
    static const float GR[12] = {0.281f, 0.316f, 0.355f, 0.398f, 0.447f, 0.501f, 0.562f, 0.631f, 0.708f, 0.794f, 0.891f, 0.97f};
    uint32_t i, p = 0;
    float g = jp_lc_gr;
    if (!jp_g[G_LOWC]) return 12;               /* off: at rest, 0 dB */
    for (i = 0; i < 12u; i++) if (g > GR[i]) p = i + 1u;
    return p;
}
static void draw_meter(uint32_t pos)
{
    static const int8_t DX[13] = {-31, -26, -22, -16, -11, -6, 0, 6, 11, 16, 22, 26, 31};
    static const int8_t DY[13] = {34, 38, 41, 43, 45, 46, 46, 46, 45, 43, 41, 38, 34};
    uint32_t on = jp_g[G_LOWC];                 /* a dark window as the sound's; at rest its marks go dim */
    uint16_t mark = on ? C_AMBER : HB_RGB(84, 58, 20), red = on ? C_LED : HB_RGB(96, 22, 14), nd = on ? C_TEXT : C_DIM;
    int32_t x0 = 122, y0 = 9, px = x0 + 54, py = y0 + 66, i;
    D_cv_rect(x0 - 2, y0 - 2, 112, 66, C_LINE);
    D_cv_rect(x0, y0, 108, 62, C_WIN);
    for (i = 0; i < 13; i++)                    /* the scale; red where it holds hardest */
        D_cv_rect(px + DX[i] * 5 / 4 - 1, py - DY[i] * 5 / 4, i % 3 ? 2 : 3, i % 3 ? 3 : 5, i < 2 ? red : mark);
    D_cv_text(x0 + 4, y0 + 44, 0, "12", red);
    D_cv_text(x0 + 82, y0 + 44, 0, "0DB", mark);
    for (i = 5; i <= DY[pos]; i++) D_cv_rect(px + DX[pos] * i / DY[pos], py - i, 2, 1, nd);
    D_cv_rect(px - 5, py - 8, 11, 4, nd);
}
static void pic_lowcomp(uint16_t c)             /* the low end, lifted; and the meter */
{
    static const uint8_t HT[9] = {22, 26, 24, 26, 22, 20, 17, 13, 9};
    int32_t i, up = (int32_t)jp_g[G_LOWC] * 26 / 127;
    for (i = 0; i < 9; i++) {
        int32_t x = 8 + i * 12, l = i < 3 ? up : i == 3 ? up / 2 : 0;
        D_cv_rect(x, 56 - HT[i], 9, HT[i], C_MID);
        if (l) D_cv_rect(x, 56 - HT[i] - l, 9, l, c);
    }
    pic_text(8, 60, !jp_g[G_LOWC] ? "OFF" : jp_g[G_LOWCDR] ? "WITH DRUMS" : "NOT THE DRUMS", !jp_g[G_LOWC] ? C_DIM : C_TEXT);
    draw_meter(meter_pos());
}

/* ---- what plays by itself */
static float pic_bpm(void) { return jp_ext ? jp_ext_bpm : 40.0f + (float)jp_g[G_TEMPO]; }
static void pic_arp(uint16_t c)                 /* C E G held for a while; HOLD goes on after the keys */
{
    static const uint8_t KEY[3] = {0, 4, 7};
    float w = pic_bpm(), x = 8.0f;
    uint32_t L = 3u * ((uint32_t)(jp_g[G_ARPRANGE] & 3u) + 1u), n, i, per = 2u * L - 2u;
    w = 840.0f / (w < 20.0f ? 20.0f : w > 300.0f ? 300.0f : w);
    pic_rnd = 99u;
    for (n = 0; x + w < 232.0f; n++, x += w) {
        uint32_t held = x + w <= 150.0f;
        if (!held && !jp_g[G_HOLD]) break;
        switch (jp_g[G_ARPMODE]) {
        case AR_DOWN: i = L - 1u - n % L; break;
        case AR_UPDOWN: i = n % per; if (i >= L) i = per - i; break;
        case AR_RANDOM: pic_noise(); i = (pic_rnd >> 16) % L; break;
        default: i = n % L; break;
        }
        i = KEY[i % 3u] + i / 3u * 12u;
        D_cv_rect((int32_t)x, 72 - (int32_t)i * 3 / 2, (int32_t)w > 2 ? (int32_t)w - 1 : 1, 5, held ? c : shade(c, 18));
    }
    D_cv_rect(150, 4, 1, 74, C_MID);
    if (!jp_g[G_HOLD]) pic_text(156, 0, "KEYS UP", C_DIM);
}
static void pic_phrase(uint32_t ph, uint32_t bar)    /* a bar of the sound's phrase, and which one */
{
    float sw = (float)jp_g[G_SWING] * (0.33f / 127.0f) * 14.0f;
    uint32_t i, a = PHRASE_AT[ph - 1u] + 2u, e = PHRASE_AT[ph], lo = 127, hi = 0, at = jp_seq_pos_shown;
    for (i = a; i < e; i += 3u) { uint32_t n = PHRASE[i + 2u] & 127u; if (n < lo) lo = n; if (n > hi) hi = n; }
    if (hi < lo + 12u) hi = lo + 12u;
    for (i = 0; i <= JP_STEPS; i += 4u) D_cv_rect(8 + (int32_t)i * 14, 6, 1, 72, C_GRID);
    for (i = a; i < e; i += 3u) {
        int32_t s = ((int32_t)PHRASE[i] - (int32_t)(bar * JP_STEPS)) * 14, x = s + (PHRASE[i] & 1u ? (int32_t)sw : 0), w = (int32_t)PHRASE[i + 1u] * 14 / 4, n = PHRASE[i + 2u] & 127;
        if (x < 0) { w += x; x = 0; }           /* (it began in the bar before) */
        if (x + w > 224) w = 224 - x;
        if (w > 0) D_cv_rect(8 + x, 72 - (n - (int32_t)lo) * 60 / (int32_t)(hi - lo), w > 2 ? w - 1 : w, 4, shade(SEC[CO_BLUE], PHRASE[i + 2u] & 128u ? 32u : 25u));
    }
    for (i = 0; i < ph_bars(ph) && ph_bars(ph) > 1u; i++) D_cv_rect(235, 8 + (int32_t)i * 8, 4, 6, i == bar ? C_LED : C_LEDOFF);
    if (at < 255u) D_cv_rect(8 + (int32_t)(at % JP_STEPS) * 14, 1, 13, 4, C_LED);
}
static void pic_seq(void)                       /* the 16 steps: track 1, and track 2 (LOWER) */
{
    uint32_t bar, ph = phr_shown(&bar);
    if (ph) { pic_phrase(ph, bar); return; }
    uint32_t len = (uint32_t)jp_g[G_SEQLEN] + 1u, at = jp_seq_rec ? rec_pos : jp_seq_pos_shown, t, i, lo = 127, hi = 0;
    float sw = (float)jp_g[G_SWING] * (0.33f / 127.0f) * 14.0f, gate = (0.1f + 0.9f * unit(jp_g[G_GATE])) * 14.0f;
    for (t = 0; t < 2u; t++) for (i = 0; i < JP_STEPS; i++) {
        uint32_t s = t ? jp_seq2[i] : jp_seq[i];
        if (s < 128u) { if (s < lo) lo = s; if (s > hi) hi = s; }
    }
    if (hi < lo + 12u) hi = lo + 12u;
    for (i = 0; i <= JP_STEPS; i += 4u) D_cv_rect(8 + (int32_t)i * 14, 6, 1, 72, C_GRID);
    if (len < JP_STEPS) D_cv_rect(8 + (int32_t)len * 14, 6, 1, 72, C_MID);
    for (t = 0; t < 2u; t++) {
        const volatile uint8_t *q = t ? jp_seq2 : jp_seq;
        uint32_t last = 255u;
        for (i = 0; i < JP_STEPS; i++) {
            uint32_t s = q[i], tied = i + 1u < JP_STEPS && q[i + 1u] == SEQ_TIE;
            int32_t x = 8 + (int32_t)i * 14 + (int32_t)(i & 1u ? sw : 0.0f), w = tied ? 14 : (int32_t)(gate + 0.5f);
            uint16_t c = shade(SEC[t ? CO_ORANGE : CO_BLUE], i < len ? 32u : 9u);
            if (s != SEQ_TIE) last = s;
            if (last < 128u) D_cv_rect(x, 72 - (int32_t)((last - lo) * 60u / (hi - lo)) + (int32_t)t, w > 13 && !tied ? 13 : w, 4, c);
            if (jp_seq_rec == t + 1u && i == at) D_cv_rect(8 + (int32_t)i * 14, 8, 13, 70, shade(SEC[t ? CO_ORANGE : CO_BLUE], last < 128u ? 14 : 7));     /* the track's own colour: which one is recorded */
        }
    }
    if (at < JP_STEPS) D_cv_rect(8 + (int32_t)at * 14, 1, 13, 4, C_LED);
}
static void pic_steps(int32_t y, int32_t h, uint32_t row)    /* a drum's 16 steps across, and where it is */
{
    uint32_t bits = jp_pat[jp_g[G_PATTERN] % DR_PATTERNS][row], i;
    for (i = 0; i < 16u; i++) D_cv_rect(8 + (int32_t)i * 14, y, 12, h, bits >> i & 1u ? STEP4[i / 4u] : HB_RGB(40, 40, 46));
}
static void pic_drums(void)
{
    uint32_t sel = jp_g[G_DRINST] < DR_ROWS ? jp_g[G_DRINST] : 0u, pat = jp_g[G_PATTERN] % DR_PATTERNS, r, i, y;
    uint32_t loud = 14u + (uint32_t)jp_g[G_DRLEVEL] * 18u / 127u, soft = loud - loud * jp_g[G_ACCENT] * 15u / (127u * 32u);
    if (jp_g[G_PLAYMODE] == PM_SEQ) loud = soft = 6u;           /* PLAY leaves them out */
    y = sel * 8u; if (y > 60u) y = 60u;
    pic_text(8, (int32_t)y + 3, N_DRI[sel], C_AMBER);
    for (r = 0; r < DR_ROWS; r++) {
        uint32_t bits = jp_pat[pat][r], acc = jp_pat[pat][DR_AC];
        for (i = 0; i < 16u; i++)
            D_cv_rect(32 + (int32_t)i * 12 + (int32_t)(i / 4u) * 2, 7 + (int32_t)r * 8, 10, 6, bits >> i & 1u ? shade(STEP4[i / 4u], acc >> i & 1u ? loud : soft)
                      : r == sel ? HB_RGB(64, 64, 72) : HB_RGB(32, 32, 37));
    }
    if (jp_dr_step_shown < 16u) D_cv_rect(32 + (int32_t)jp_dr_step_shown * 12 + jp_dr_step_shown / 4 * 2, 1, 10, 4, C_LED);
}
static void pic_kit(uint16_t c)                 /* the drum by itself, from its three knobs, and its steps */
{
    static const char *const NAME[DR_ROWS] = {"BASS DRUM", "SNARE DRUM", "LOW TOM", "HAND CLAP", "RIM SHOT", "COWBELL", "CLOSED HI-HAT", "OPEN HI-HAT", "ACCENT"};
    uint32_t in = jp_g[G_DRINST] < DR_ROWS ? jp_g[G_DRINST] : 0u, tune = in < DR_N ? jp_dk[0][in] : 0u, noise = in == DR_SD || in == DR_CP || in == DR_CH || in == DR_OH;
    int32_t i, hold = 1 + (127 - (int32_t)tune) / 32;
    float len, lev, v = 0.0f;
    pic_text(8, 0, NAME[in], C_TEXT);
    if (in == DR_AC) pic_text(8, 28, "THESE STEPS ARE LOUDER", C_DIM);
    else {
        len = 14.0f + (float)jp_dk[1][in] * 1.5f; lev = unit(jp_dk[2][in]);
        pic_rnd = 5u;
        for (i = 0; i < PIC_W; i++) {
            if (!noise) v = pic_sin((float)i * (3.0f + (float)tune * (17.0f / 127.0f)) * (1.0f / (float)PIC_W));
            else if (i % hold == 0) v = pic_noise();
            v *= jp_exp2(-4.0f * (float)i / len);
            if (jp_hard) { v *= 2.2f; if (v > 1.0f) v = 1.0f; if (v < -1.0f) v = -1.0f; }      /* HARD: driven flat */
            pic_y[i] = v * lev;
        }
        pic_line(8, PIC_W, 39, 20.0f, c);
    }
    pic_steps(66, 12, in);
    if (jp_dr_step_shown < 16u) D_cv_rect(8 + (int32_t)jp_dr_step_shown * 14, 62, 12, 3, C_LED);
}

/* ---- four small ones, each above its knob */
static void pic_vca(uint16_t c)
{
    int32_t i;
    float v = unit(jp_p[P_VCAVEL]), k = unit(jp_p[P_ENVKF]), p = unit(jp_p[P_PORTA]), a = unit(jp_p[P_ANALOG]);
    for (i = 0; i < 8; i++) {                   /* from a soft key to a hard one */
        int32_t h = 1 + (int32_t)(54.0f * (1.0f - v * (1.0f - (float)(i + 1) * 0.125f)));
        D_cv_rect(4 + i * 6, 74 - h, 5, h, i == 7 ? c : shade(c, 18));
    }
    for (i = 0; i < 7; i++) {                   /* how long the envelopes are, low keys below, high above */
        int32_t w = (int32_t)(24.0f * jp_exp2(k * (float)(i - 3) * (1.0f / 3.0f)));
        D_cv_rect(65, 20 + i * 8, w, 6, shade(c, 18));
        D_cv_rect(65 + w, 20 + i * 8, 2, 6, c);
    }
    D_cv_rect(125, 72, 12, 2, c);               /* a glide from a low note up to a high one */
    for (i = 0; i < 38; i++) pic_y[i] = p > 0.0f ? 1.0f - jp_exp2(-(float)i / (p * 14.0f)) : 1.0f;
    pic_line(137, 38, 72, 48.0f, c); D_cv_rect(137, p > 0.0f ? 72 : 24, 1, p > 0.0f ? 2 : 50, c);
    { int32_t s; for (s = 0; s < 3; s++) {      /* three voices that wander */
        for (i = 0; i < 50; i++) pic_y[i] = a * (0.6f * pic_sin((float)i * (0.017f + 0.006f * (float)s) + 0.3f * (float)s) + 0.4f * pic_sin((float)i * 0.041f + 0.41f * (float)s));
        pic_line(185, 50, 30 + s * 16, 8.0f, s == 1 ? c : shade(c, 18));
    } }
    pic_text(6, 0, "SOFT", C_DIM); pic_text(66, 0, "HIGH", C_DIM); pic_text(126, 0, "GLIDE", C_DIM); pic_text(186, 0, "DRIFT", C_DIM);
}
static void pic_global(void)
{
    static const uint8_t NV[4] = {0, 8, 12, 16};
    uint32_t nv = jp_g[G_VOICES] & 3u ? NV[jp_g[G_VOICES] & 3u] : jp_nv_now, i;
    int32_t s = 2 + (int32_t)jp_g[G_SPREAD] * 90 / 127;
    char b[24], *e;
    e = put(b, "CPU "); e = put_u(e, jp_cpu > 100u ? 100u : jp_cpu); put(e, "%");
    D_cv_text(8, 2, 1, b, jp_cpu > 85u ? C_LED : C_TEXT);
    e = put(b, "A="); e = put_u(e, (uint32_t)(440.0f * jp_exp2(((float)jp_g[G_TUNE] - 64.0f) * (1.0f / 1536.0f)) + 0.5f)); put(e, " HZ");
    pic_right(1, b, C_TEXT);
    pic_right(18, jp_g[G_SEQKEY] ? "KEYS MOVE IT" : "KEYS PLAY", C_DIM);
    for (i = 0; i < 16u; i++) D_cv_rect(9 + (int32_t)i * 14, 42, 12, 12, i < jp_active ? C_LED : i < nv ? C_LEDOFF : HB_RGB(22, 22, 26));
    pic_text(8, 62, "L", C_DIM); pic_right(62, "R", C_DIM);
    D_cv_rect(28, 69, 184, 2, C_GRID);
    D_cv_rect(120 - s, 67, 2 * s, 6, C_AMBER);
}
static void pic_lights(void)
{
    uint32_t q = jp_g[G_SCREEN] & 7u, bl = jp_g[G_BTNLT], kl = jp_g[G_KEYLT];
    int32_t i, at;
    for (i = 0; i < 8; i++) D_cv_rect(4 + i * 6, 66 - i * 5, 5, 8 + i * 5, (uint32_t)i <= q ? C_AMBER : C_PANEL);
    for (i = 0; i < 6; i++) D_cv_rect(68 + i % 3 * 16, 34 + i / 3 * 22, 13, 13, i == 1 ? C_LED : bl >= 2u ? C_LED : bl ? shade(C_LED, 10) : C_PANEL);
    for (i = 0; i < 7; i++) {                   /* the fourth key is held; steps glow on two others */
        uint32_t held = i == 3, step = kl == 2u && (i == 0 || i == 5), lit = kl == 4u ? !held : kl ? held : 0u, glow = kl == 3u || step;
        D_cv_rect(125 + i * 7, held ? 34 : 30, 6, 44, HB_RGB(120, 118, 110));
        D_cv_rect(126 + i * 7, 64, 4, 6, lit ? C_LED : glow ? shade(C_LED, 12) : C_BG);
    }
    at = jp_g[G_DIM] & 3u ? (int32_t)(jp_g[G_DIM] & 3u) * 13 : 50;       /* bright till then */
    D_cv_rect(185, 34, at, 40, shade(C_AMBER, 26));
    if (at < 50) D_cv_rect(185 + at, 66, 50 - at, 8, shade(C_AMBER, 10));
    if (jp_seq_rec || jp_seq_play) return;
}

/* ------------------------------------------------------------------------------------------------ all of them */
static void pic_draw(uint32_t pg)
{
    uint16_t c = SEC[PAGES[pg].color];
    int32_t i, x;
    char b[24], *e;
    float v, w;
    D_cv_begin(240, PIC_H, C_BG);
    switch (pg) {
    case PG_VCO1: case PG_VCO2: case PG_MIX:
        D_cv_rect(8, 40, PIC_W, 1, C_MID);
        pic_osc(pg == PG_VCO1 ? 1u : pg == PG_VCO2 ? 2u : 3u);
        pic_line(8, PIC_W, 39, 34.0f, c);
        break;
    case PG_PW: pic_pulse(4, 1, c); pic_pulse(44, 2, c); break;
    case PG_VCOMOD:                             /* the pitch, from the key on */
        put(put(b, "PITCH OF "), N_DEST[jp_p[P_MODDEST] > 2u ? 1u : jp_p[P_MODDEST]]); pic_text(8, 0, b, C_TEXT);
        put(put(b, "WIDTH: "), N_PWM[jp_p[P_PWMSRC] > 2u ? 0u : jp_p[P_PWMSRC]]); pic_right(0, b, C_DIM);
        D_cv_rect(8, 67, PIC_W, 1, C_MID);
        pic_env3();
        for (i = 0; i < PIC_W; i++) pic_y[i] = pic_y[i] * unit(jp_p[P_ENVVCO]) * 0.8f + pic_lfo(i) * unit(jp_p[P_LFOVCO]) * 0.2f;
        pic_line(8, PIC_W, 66, 56.0f, c);
        break;
    case PG_VCF:
        for (i = 1; i < 5; i++) D_cv_rect(8 + i * 45, 2, 1, 70, C_GRID);         /* two octaves apart */
        for (i = 0; i < PIC_W; i++) pic_y[i] = 0.62f + vcf_db((float)i * (10.0f / (float)PIC_W), (float)jp_p[P_CUTOFF], (float)jp_p[P_RES], jp_p[P_SLOPE]) * (1.0f / 60.0f);
        pic_fill(8, PIC_W, 2, 70, c);
        v = (float)jp_p[P_CUTOFF] * (10.0f / 127.0f);
        pic_reach(8, PIC_W - 1, 76, 3, v, v + pic_envmod(), C_AMBER);           /* as far as its envelope takes it */
        break;
    case PG_VCFMOD: {
        static const char *const ROW[4] = {"ENV-1", "LFO", "KEY", "VELO"};
        float lo[4], hi[4];
        v = (float)jp_p[P_CUTOFF] * (10.0f / 127.0f);
        lo[0] = 0.0f; hi[0] = pic_envmod();
        hi[1] = 3.0f * unit(jp_p[P_VCFLFO]); lo[1] = -hi[1];
        hi[2] = 2.0f * unit(jp_p[P_KEYFLW]); lo[2] = -hi[2];                    /* two octaves of keys to each side */
        hi[3] = 1.2f * unit(jp_p[P_VCFVEL]); lo[3] = -1.5f * hi[3];
        for (i = 0; i < 4; i++) {
            pic_text(8, i * 20 + 1, i ? ROW[i] : N_ENVSEL[valget(&PAGES[PG_VCFMOD].k[0]) & 3u], C_TEXT);
            D_cv_rect(64, i * 20 + 9, 168, 1, C_GRID);
            pic_reach(64, 167, i * 20 + 4, 11, v + lo[i], v + hi[i], i ? c : C_AMBER);
        }
        x = 64 + (int32_t)(v * 16.7f);
        D_cv_rect(x > 230 ? 230 : x, 0, 2, 80, C_TEXT);
        break;
    }
    case PG_ENV1: case PG_ENV2: case PG_ENV3:
        x = pg == PG_ENV3 ? pic_env3() : pg == PG_ENV2 ? pic_env(jp_p[P_A2], jp_p[P_D2], jp_p[P_S2], jp_p[P_R2]) : pic_env(jp_p[P_A1], jp_p[P_D1], jp_p[P_S1], jp_p[P_R1]);
        pic_fill(8, PIC_W, 6, 68, pg == PG_ENV3 && !jp_p[P_A3] ? C_DIM : c);
        D_cv_rect(8 + x, 6, 1, 70, C_MID);
        pic_text(8 + x + 6, 2, "KEY UP", C_DIM);
        if (pg == PG_ENV3 && !jp_p[P_A3]) pic_text(8 + x + 6, 20, "=ENV-1", C_AMBER);
        break;
    case PG_LFO:                                /* the wave, and below it the volume as VCA MOD moves it */
        D_cv_rect(8, 29, PIC_W, 1, C_MID);
        for (i = 0; i < PIC_W; i++) pic_y[i] = pic_lfo(i);
        pic_line(8, PIC_W, 28, 26.0f, c);
        if (jp_p[P_LFOWAVE] == LW_KEY) for (i = 0; i < 4; i++) pic_text(8 + i * 56, 42, "KEY", C_DIM);
        for (i = 0; i < PIC_W; i++) {
            v = unit(jp_p[P_LFODELAY]) * 0.9f * (float)PIC_W; v = v > 0.0f && (float)i < v ? (float)i / v : 1.0f;
            w = 1.0f - unit(jp_p[P_TREM]) * 0.9f * (0.5f * v + 0.5f * pic_y[i]);
            x = 1 + (int32_t)(w * 15.0f);
            D_cv_rect(8 + i, 78 - x, 1, x, shade(C_AMBER, 18));
        }
        break;
    case PG_VCA: pic_vca(c); break;
    case PG_ASSIGN: pic_assign(c); break;
    case PG_KEYMODE: pic_keymode(); break;
    case PG_CHORUS: {                           /* how the two sides' delay wanders, four seconds */
        static const float RATE[4] = {0.0f, 0.513f, 0.863f, 9.75f}, DEP[4] = {0.0f, 1.0f, 1.0f, 0.18f};
        uint32_t m = jp_p[P_CHMODE] & 3u;
        if (m == CH_OFF) { pic_off(); break; }
        w = RATE[m] * jp_exp2(((float)jp_p[P_CHRATE] - 64.0f) * (1.0f / 32.0f)) * 4.0f;
        if (w > 28.0f) w = 28.0f;               /* (closer, and it would be a block) */
        v = DEP[m] * unit(jp_p[P_CHDEPTH]);
        D_cv_rect(24, 40, 208, 1, C_MID);
        for (x = 1; x >= 0; x--) {
            for (i = 0; i < 208; i++) { float t = (float)i * w * (1.0f / 208.0f); t -= (float)(int32_t)t; pic_y[i] = (4.0f * jp_absf(t - 0.5f) - 1.0f) * (x ? -v : v); }
            pic_line(24, 208, 39, 34.0f, shade(x ? C_TEXT : c, 8u + (uint32_t)jp_p[P_CHMIX] * 24u / 127u));
        }
        pic_text(8, 2, "L", c); pic_text(8, 62, "R", C_TEXT);
        break;
    }
    case PG_FLANGER: {
        uint32_t m = jp_p[P_FLMODE];
        if (m == FL_OFF || m > FL_PHASER) { pic_off(); break; }
        v = ((float)jp_p[P_FLFB] - 64.0f) * (0.9f / 63.0f); if (v < -0.9f) v = -0.9f;
        for (i = 0; i < PIC_W; i++) pic_y[i] = (pic_comb(100.0f * jp_exp2((float)i * (6.0f / (float)PIC_W)), v, m) + 22.0f) * (1.0f / 35.0f);
        pic_fill(8, PIC_W, 2, 56, c);           /* 100 Hz .. 6.4 kHz */
        for (i = 0; i < PIC_W; i++) {           /* and how it sweeps */
            w = (float)i * (1.0f / (float)PIC_W) * (1.0f + 11.0f * unit(jp_p[P_FLRATE])); w -= (float)(int32_t)w; w = 4.0f * jp_absf(w - 0.5f) - 1.0f;
            pic_y[i] = w * (1.5f - 0.5f * w * w) * unit(jp_p[P_FLDEPTH]);
        }
        pic_line(8, PIC_W, 69, 8.0f, C_AMBER);
        break;
    }
    case PG_DELAY: pic_delay(c); break;
    case PG_REVERB: pic_reverb(c); break;
    case PG_LOWCOMP: pic_lowcomp(c); break;
    case PG_ARP: pic_arp(c); break;
    case PG_SEQ: pic_seq(); break;
    case PG_DRUMS: pic_drums(); break;
    case PG_KIT: pic_kit(c); break;
    case PG_GLOBAL: pic_global(); break;
    case PG_LIGHTS: pic_lights(); break;
    default: break;
    }
    (void)e;
    H->cv_blit(0, 63);
}

/* What a picture shows besides its page's own four knobs: values in groups of four, as they are in jp_params.h */
#define PS(p) (1u << ((p) / 4u))
static const uint16_t PIC_ALSO[NPAGES] = {
    [PG_VCO1] = PS(P_V2WAVE) | PS(P_PWMSRC) | PS(P_PW2), [PG_VCO2] = PS(P_V1WAVE) | PS(P_PWMSRC) | PS(P_PW2),
    [PG_MIX] = PS(P_V1WAVE) | PS(P_V2WAVE) | PS(P_PWMSRC) | PS(P_PW2), [PG_PW] = PS(P_V1WAVE) | PS(P_V2WAVE) | PS(P_PWMSRC) | PS(P_PW2),
    [PG_VCOMOD] = PS(P_LFORATE) | PS(P_A1) | PS(P_A3), [PG_VCF] = PS(P_VCFENV), [PG_VCFMOD] = PS(P_CUTOFF), [PG_ENV3] = PS(P_A1) | PS(P_A3)};

static uint32_t mix(uint32_t h, uint32_t v) { h = (h ^ v) * 0x01000193u; return h ^ h >> 15; }
static uint32_t pic_sig(uint32_t pg)
{
    uint32_t h = mix(0x811C9DC5u, pg), i, m = PIC_ALSO[pg];
    for (i = 0; i < 4u; i++) h = mix(h, valget(&PAGES[pg].k[i]));
    for (i = 0; m; i++, m >>= 1) if (m & 1u) h = mix(h, (uint32_t)jp_p[i * 4u] | (uint32_t)jp_p[i * 4u + 1u] << 8 | (uint32_t)jp_p[i * 4u + 2u] << 16 | (uint32_t)jp_p[i * 4u + 3u] << 24);
    switch (pg) {
    case PG_ASSIGN: h = mix(h, jp_nv_now); break;
    case PG_KEYMODE:
        h = mix(h, (uint32_t)cur | (uint32_t)ed_new << 8);
        for (i = 0; i < JP_NAME; i++) h = mix(h, (uint32_t)(uint8_t)name_now()[i] | (uint32_t)(uint8_t)lib[jp_g[G_LOWER] % JP_PATCHES].name[i] << 8);
        break;
    case PG_ARP: h = mix(h, (uint32_t)(pic_bpm() * 4.0f)); break;
    case PG_SEQ:
        for (i = 0; i < JP_STEPS; i++) h = mix(h, (uint32_t)jp_seq[i] | (uint32_t)jp_seq2[i] << 8);
        h = mix(h, phr_shown(&i) << 8 | i);
        h = mix(h, (uint32_t)jp_seq_rec | (uint32_t)(jp_seq_rec ? rec_pos : jp_seq_pos_shown) << 8);
        break;
    case PG_DRUMS: case PG_KIT:
        for (i = 0; i < DR_ROWS; i++) h = mix(h, jp_pat[jp_g[G_PATTERN] % DR_PATTERNS][i]);
        h = mix(h, (uint32_t)jp_dr_step_shown | (uint32_t)jp_g[G_DRINST] << 8);
        break;
    case PG_GLOBAL: h = mix(h, (uint32_t)jp_active | (uint32_t)jp_nv_now << 8 | (uint32_t)jp_cpu << 16); break;
    case PG_LOWCOMP: h = mix(h, meter_pos()); break;
    default: break;
    }
    return h;
}
#endif
