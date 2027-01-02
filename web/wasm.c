/* SPDX-License-Identifier: GPL-3.0-only */
/* URANUS 16 in a browser: the module's own code (uranus88.c, unchanged) on a stand-in for fm1-dock's host,
 * compiled to WebAssembly (web/build.sh). The page calls the exports below. */
#define JP_NO_SPLASH                             /* the page has its own start */
#include <stdint.h>
static int rec_curve(int kind, int32_t x0, int32_t n, float a, float b, uint32_t c);
static uint32_t rec_anchor;
#define PIC_HOOK(kind, x0, n, a, b, c) rec_curve(kind, x0, n, (float)(a), (float)(b), dc(c))
#define PIC_ANCHOR(at) (rec_anchor = (at))
#include "../modules/uranus88/uranus88.c"

typedef struct { uint8_t h, pad, first, last; const uint8_t *adv, *bw; const uint16_t *off; const uint8_t *data; uint8_t x2; } felucca_font_t;
#include "felucca_font.h"
#ifndef FONT_PAD                                 /* the big font as gfx.c has it: FONT_S doubled */
static const felucca_font_t FONT_L = { 32, 4, 32, 95, FONT_S_ADV, FONT_S_BW, FONT_S_OFF, FONT_S_DATA, 1 };
#endif

#define EXPORT __attribute__((visibility("default")))

void *memcpy(void *d, const void *s, unsigned long n) { uint8_t *a = d; const uint8_t *b = s; while (n--) *a++ = *b++; return d; }
void *memset(void *d, int c, unsigned long n) { uint8_t *a = d; while (n--) *a++ = (uint8_t)c; return d; }

static uint16_t fb[240 * 240], cv[240 * 96];
static int32_t cvw, cvh;
static uint32_t now_ms, frames, seed = 12345u;
static uint8_t ledv[64];
static float fout[2 * 1024];
static int32_t iout[2 * 1024];
static uint8_t store_set[256], store_bank[2][4][sizeof libbank + 16];     /* the banks; [1]: those of a file (jp_merge) */
static uint32_t store_set_n, store_bank_n[2][4], from, dirty = 1, saves;   /* from: which of the two is read; dirty: the screen was drawn on */

static uint32_t f_ms(void) { return now_ms; }
static uint32_t f_ticks(void) { return 0; }
static void f_log(const char *s) { (void)s; }
static void f_log_u32(const char *s, uint32_t v) { (void)s; (void)v; }
static void f_fill(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
    dirty = 1;
    int32_t i, j;
    for (j = y; j < y + h; j++) for (i = x; i < x + w; i++)
        if (i >= 0 && i < 240 && j >= 0 && j < 240) fb[j * 240 + i] = c;
}
static void pset(int32_t x, int32_t y, uint16_t c) { if (x >= 0 && y >= 0 && x < cvw && y < cvh) cv[y * cvw + x] = c; }
static uint32_t glyph(const felucca_font_t *f, uint32_t ch)
{
    if (ch >= 'a' && ch <= 'z' && f->last < 'a') ch -= 32u;
    if (ch < f->first || ch > f->last) ch = '?';
    return ch - f->first;
}

/* a page's picture for the editor, as what it is made of and not as dots: rec[0] is how many floats, then 0 x y w h colour (a rectangle);
 * 1 x y big anchor colour length letters.. (a text; anchor 0: x is its left, 1: its middle, 2: its right); 2 x0 n mid amp colour y.. (a line, y -1..1
 * round mid); 3 x0 n top h colour y.. (a curve 0..1 with what is under it filled) */
static float rec[8192];
static uint32_t rec_n, rec_on;
static void put_f(float v) { if (rec_n < sizeof rec / sizeof *rec) rec[rec_n++] = v; }
static int rec_curve(int kind, int32_t x0, int32_t n, float a, float b, uint32_t c)
{
    int32_t i;
    if (!rec_on) return 0;
    put_f((float)kind); put_f((float)x0); put_f((float)n); put_f(a); put_f(b); put_f((float)c);
    for (i = 0; i < n; i++) { float lo = kind == 2 ? -1.0f : 0.0f; put_f(pic_y[i] > 1.0f ? 1.0f : pic_y[i] > lo ? pic_y[i] : lo); }
    return 1;
}
static int32_t f_text_w(uint32_t big, const char *s);
static void rec_text(int32_t x, int32_t y, uint32_t big, const char *s, uint32_t c)
{
    uint32_t n = 0;
    while (s[n]) n++;
    put_f(1.0f); put_f((float)(x + (int32_t)rec_anchor * f_text_w(big, s) / 2)); put_f((float)y); put_f((float)big); put_f((float)rec_anchor); put_f((float)c); put_f((float)n);
    while (*s) put_f((float)(uint8_t)*s++);
    rec_anchor = 0;
}
static void f_cv_text(int32_t x, int32_t y, uint32_t big, const char *s, uint16_t c)
{
    if (rec_on) { rec_text(x, y, big, s, c); return; }
    const felucca_font_t *f = big ? &FONT_L : &FONT_S;
    for (; *s; s++) {
        uint32_t gi = glyph(f, (uint8_t)*s), w = f->bw[gi], bpr = (w + 7u) / 8u, k = f->x2, gx, gy, u;
        const uint8_t *gd = f->data + f->off[gi];
        for (gy = 0; gy < f->h; gy++) for (gx = 0; gx < w << k; gx++)
            if (u = gx >> k, gd[(gy >> k) * bpr + u / 8u] >> (7u - (u & 7u)) & 1u) pset(x - f->pad + (int32_t)gx, y + (int32_t)gy, c);
        x += f->adv[gi] << k;
    }
}
static void f_cv_begin(int32_t w, int32_t h, uint16_t bg)
{
    int32_t i;
    if (w > 240) w = 240;
    if (w * h > 240 * 96) h = 240 * 96 / w;
    cvw = w; cvh = h;
    for (i = 0; i < w * h; i++) cv[i] = bg;
}
static void f_cv_rect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
    int32_t i, j;
    if (rec_on) {                               /* (what is outside is cut off, as it is on the screen) */
        if (x < 0) { w += x; x = 0; }
        if (y < 0) { h += y; y = 0; }
        if (x + w > cvw) w = cvw - x;
        if (y + h > cvh) h = cvh - y;
        if (w > 0 && h > 0) { put_f(0.0f); put_f((float)x); put_f((float)y); put_f((float)w); put_f((float)h); put_f((float)c); }
        return;
    }
    for (j = y; j < y + h; j++) for (i = x; i < x + w; i++) pset(i, j, c);
}
static void f_cv_line(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint16_t c)
{
    int32_t dx = x1 > x0 ? x1 - x0 : x0 - x1, sx = x0 < x1 ? 1 : -1, dy = y1 > y0 ? y0 - y1 : y1 - y0, sy = y0 < y1 ? 1 : -1;
    int32_t e = dx + dy, guard = 2000;
    while (guard--) {
        int32_t e2 = 2 * e;
        pset(x0, y0, c);
        if (x0 == x1 && y0 == y1) break;
        if (e2 >= dy) { e += dy; x0 += sx; }
        if (e2 <= dx) { e += dx; y0 += sy; }
    }
}
static void f_cv_blit(int32_t x, int32_t y)
{ int32_t i, j; if (rec_on) return; dirty = 1; for (j = 0; j < cvh; j++) for (i = 0; i < cvw; i++) if (x + i < 240 && y + j < 240) fb[(y + j) * 240 + x + i] = cv[j * cvw + i]; }
static int32_t f_text_w(uint32_t big, const char *s)
{ const felucca_font_t *f = big ? &FONT_L : &FONT_S; int32_t w = 0; for (; *s; s++) w += f->adv[glyph(f, (uint8_t)*s)] << f->x2; return w; }
static void f_text(int32_t x, int32_t y, int32_t w, uint32_t big, const char *s, uint16_t fg, uint32_t center)
{
    int32_t tw = f_text_w(big, s);
    f_cv_begin(w, big ? 32 : 16, 0);
    f_cv_text(center ? (w - tw) / 2 : 0, 0, big, s, fg);
    f_cv_blit(x, y);
}
static void f_led(uint32_t id, uint32_t on) { if (id < 64u) ledv[id] = (uint8_t)on; }
static uint32_t f_rand(void) { seed = seed * 1103515245u + 12345u; return seed >> 8; }
static int f_load(void *p, uint32_t n)
{
    if (!store_set_n || store_set_n != n) return -1;
    memcpy(p, store_set, n);
    return 0;
}
static void f_save(const void *p, uint32_t n) { if (n <= sizeof store_set) { memcpy(store_set, p, n); store_set_n = n; saves++; } }
static void f_midi_send(uint32_t a, uint32_t b, uint32_t c) { (void)a; (void)b; (void)c; }
static uint32_t f_master(void) { return 4096; }
static int f_bank_load_n(uint32_t i, void *p, uint32_t n)
{ if (i > 3u || !n || store_bank_n[from][i] != n) return -1; memcpy(p, store_bank[from][i], n); return (int)n; }
static int f_bank_save_n(uint32_t i, const void *p, uint32_t n)
{ if (i > 3u || n > sizeof store_bank[0][0]) return -1; memcpy(store_bank[0][i], p, n); store_bank_n[0][i] = n; saves++; return 0; }
static int f_bank_load(void *p, uint32_t n) { return f_bank_load_n(0, p, n) < 0 ? -1 : 0; }
static int f_bank_save(const void *p, uint32_t n) { return f_bank_save_n(0, p, n); }
static uint32_t f_bank_free(void) { return 9; }
static int f_c1_run(void (*fn)(uint32_t), uint32_t arg) { fn(arg); return 1; }
static int f_c1_wait(void) { return 0; }

static hb_host_t HOST;

/* what is kept: 0 the settings, 1..4 the banks 0..3; 5..8 a file's banks, for jp_merge */
EXPORT uint8_t *jp_store(uint32_t w) { return w ? store_bank[w > 4u][(w - 1u) & 3u] : store_set; }
EXPORT uint32_t jp_store_n(uint32_t w) { return w ? store_bank_n[w > 4u][(w - 1u) & 3u] : store_set_n; }
EXPORT void jp_store_set_n(uint32_t w, uint32_t n) { if (w) store_bank_n[w > 4u][(w - 1u) & 3u] = n; else store_set_n = n; }

EXPORT void jp_init(void)
{
    HOST.abi = HB_ABI; HOST.size = sizeof(hb_host_t);
    HOST.ms = f_ms; HOST.ticks = f_ticks; HOST.log = f_log; HOST.log_u32 = f_log_u32;
    HOST.fill = f_fill; HOST.text = f_text; HOST.cv_begin = f_cv_begin; HOST.cv_rect = f_cv_rect;
    HOST.cv_line = f_cv_line; HOST.cv_pixel = pset; HOST.cv_text = f_cv_text; HOST.cv_blit = f_cv_blit;
    HOST.led = f_led; HOST.rand = f_rand; HOST.load = f_load; HOST.save = f_save; HOST.midi_send = f_midi_send;
    HOST.master = f_master; HOST.text_w = f_text_w; HOST.bank_load = f_bank_load; HOST.bank_save = f_bank_save;
    HOST.bank_load_n = f_bank_load_n; HOST.bank_save_n = f_bank_save_n; HOST.bank_free = f_bank_free;
    HOST.c1_run = f_c1_run; HOST.c1_wait = f_c1_wait;
    hb_module.init(&HOST);
    hb_module.draw(1);
}
/* the page's three demos, played from here so that they keep time: 1 an arpeggio, 2 a pad, 3 bass and drums. The
 * settings they change come back when they stop. */
static uint8_t demo, demo_g[NG], demo_n, demo_keys[6];
static uint32_t demo_at, demo_step;
static void demo_off(void) { uint32_t i; for (i = 0; i < demo_n; i++) key_push(KE_OFF, demo_keys[i], 0); demo_n = 0; }
static uint8_t demo_sound(const char *name)
{
    uint32_t i, k;
    for (i = 0; i < JP_PATCHES; i++) {
        for (k = 0; k < JP_NAME && lib[i].name[k] == name[k]; k++) if (!name[k]) return (uint8_t)i;
        if (k == JP_NAME) return (uint8_t)i;
    }
    return 0;
}
EXPORT void jp_demo(uint32_t d)
{
    uint32_t i;
    if (demo) {
        demo_off(); jp_seq_play = 0; jp_arp_on = 0;
        for (i = 0; i < NG; i++) jp_g[i] = demo_g[i];
        demo = 0;
    }
    if (!d) return;
    for (i = 0; i < NG; i++) demo_g[i] = jp_g[i];
    demo = (uint8_t)d; demo_step = 0; demo_at = frames; jp_seq_rec = 0; jp_g[G_KEYMODE] = KM_WHOLE;
    jp_g[G_DLYTIME] = 6; jp_g[G_DLYFB] = 70; jp_g[G_DLYMODE] = DL_PONG; jp_g[G_REVTYPE] = RV_HALL; jp_g[G_REVTIME] = 80;
    if (d == 1u) { patch_load(demo_sound("MIAMI NIGHTS")); jp_g[G_TEMPO] = 72; jp_g[G_ARPMODE] = AR_UPDOWN; jp_g[G_ARPRANGE] = 1; jp_g[G_HOLD] = 0; jp_arp_on = 1; page = PG_DELAY; }
    if (d == 2u) { patch_load(demo_sound("WIEN STRINGS")); page = PG_VCF; }
    if (d == 3u) { patch_load(demo_sound("MUNICH DISCO")); jp_g[G_TEMPO] = 78; jp_g[G_PLAYMODE] = PM_BOTH; jp_g[G_PATTERN] = 0; seq_choose(SQ_SOUND); phr_pick(); jp_seq_play = 1; page = PG_SEQ; }
}
EXPORT uint32_t jp_demo_on(void) { return demo; }
static void demo_tick(void)
{
    static const uint8_t ARP[4][4] = {{57, 60, 64, 67}, {53, 57, 60, 64}, {48, 55, 60, 64}, {55, 59, 62, 69}};
    static const uint8_t PAD[4][5] = {{45, 57, 64, 67, 72}, {41, 57, 60, 64, 72}, {48, 55, 64, 67, 71}, {43, 55, 62, 66, 71}};
    uint32_t i;
    if (!demo || demo == 3u || (int32_t)(frames - demo_at) < 0) return;
    demo_off();
    demo_n = demo == 1u ? 4u : 5u;
    for (i = 0; i < demo_n; i++) { demo_keys[i] = demo == 1u ? ARP[demo_step & 3u][i] : PAD[demo_step & 3u][i]; key_push(KE_ON, demo_keys[i], 92); }
    demo_step++;
    demo_at += demo == 1u ? 94500u : 154350u;   /* one bar at 112 BPM; 3.5 s */
}

EXPORT float *jp_render(uint32_t n)             /* n frames (a multiple of 256, up to 1024), as floats L R */
{
    uint32_t i;
    if (n > 1024u) n = 1024u;
    demo_tick();
    for (i = 0; i < 2u * n; i++) iout[i] = 0;
    for (i = 0; i < n; i += 256u) hb_module.render(iout + 2u * i, 256u);
    for (i = 0; i < 2u * n; i++) fout[i] = (float)iout[i] * (1.0f / 32768.0f);
    frames += n;
    now_ms = (uint32_t)((float)frames * (1000.0f / 44100.0f));
    return fout;
}
EXPORT void jp_tick(uint32_t ms) { if (ms > now_ms) now_ms = ms; }
EXPORT void jp_ui(uint32_t ev, int32_t arg) { hb_module.ui(ev, arg); }
EXPORT void jp_midi(uint32_t st, uint32_t d1, uint32_t d2) { hb_module.midi(st, d1, d2); }
EXPORT void jp_draw(uint32_t full) { hb_module.draw(full); }
EXPORT uint16_t *jp_fb(void) { return fb; }
/* the Rhythm tab: a byte of the rhythm (uranus88.c, "the rhythm, by USB"); what plays (1 the drums, 2 the sequence; what is added starts both from
 * their first step), which pattern, how fast; and the steps that sound: the drums', the sequence's << 8, 255 none */
EXPORT void jp_rh(uint32_t i, uint32_t v) { if (i < RH_N && rh_can(i, v)) rh_set(i, v); }
EXPORT uint32_t jp_rh_at(uint32_t i) { return rh_get(i % RH_N); }
EXPORT void jp_play(uint32_t what, uint32_t pat, uint32_t bpm)
{
    static uint32_t is;
    jp_g[G_PATTERN] = (uint8_t)(pat % DR_PATTERNS);
    jp_g[G_TEMPO] = (uint8_t)((bpm < 40u ? 40u : bpm > 240u ? 240u : bpm) - 40u);
    if (what) jp_g[G_PLAYMODE] = what == 3u ? PM_BOTH : what == 1u ? PM_DRUMS : PM_SEQ;
    if (what & ~is) { ck_restart = 1; ck_step = 0; sq_step = 0; }
    if (!(what & 1u)) jp_dr_step_shown = 255;
    is = what;
    seq_choose(SQ_MINE); phr_pick();            /* the sequence that the page shows, not the sound's phrase */
    jp_seq_play = what != 0;
}
EXPORT uint32_t jp_step(void) { return (uint32_t)jp_dr_step_shown | (uint32_t)jp_seq_pos_shown << 8; }
EXPORT float *jp_pic(uint32_t pg) { rec_n = 1; rec_on = 1; pic_draw(pg % NPAGES); rec_on = 0; rec[0] = (float)rec_n; return rec; }
EXPORT uint8_t *jp_leds(void) { return ledv; }
EXPORT uint32_t jp_cpu_shown(void) { return jp_cpu; }
EXPORT uint32_t jp_dirty(void) { uint32_t d = dirty; dirty = 0; return d; }
EXPORT uint32_t jp_saves(void) { return saves; }
EXPORT uint32_t jp_cur(void) { return cur; }
/* the editor (web/editor.html): a value set, a slot's values, a plain sound's */
EXPORT void jp_set(uint32_t i, uint32_t v) { const jp_knob_t *k = i < NP ? knob_of(i) : 0; if (k) valset(k, (int32_t)v); }
static uint8_t vals[NP];
EXPORT const uint8_t *jp_slot(uint32_t i) { uint32_t j; for (j = 0; j < NP; j++) vals[j] = slot_val(i % JP_PATCHES, j); return vals; }
EXPORT const uint8_t *jp_blank(void) { uint32_t j; for (j = 0; j < NP; j++) vals[j] = j < NS ? INIT_PATCH.p[j] : NEW0[j - NS]; return vals; }
/* A file's banks (5..8) are to take the place of an FM-1's (1..4): the store that has to be written before them, into its place here. For the
 * slots of the file's halves it has the file's values; for a slot whose sound in the file has none, but would find some that an FM-1's copy
 * still has, what it has without one; every other record is the FM-1's own. The other copy is left: until a half is written its slots are as they were.
 * Returns the bank, 2 or 3 */
EXPORT uint32_t jp_merge(void)
{
    static uint8_t v[JP_PATCHES][ST_VALS];
    static uint16_t ck[JP_PATCHES], left[JP_PATCHES];
    uint32_t i, j, next, n;
    jp_init();                                  /* (the host) */
    banks_load(); store_load();
    next = st_next; n = st_n + 1u;
    for (i = 0; i < JP_PATCHES; i++) { ck[i] = (uint16_t)(libr[i] & R_FITS ? sound_check(i) : 0u); left[i] = 0; for (j = 0; j < NX; j++) v[i][j] = libx[i][j]; }
    if (st_have >> (next ^ 1u) & 1u && store_read(next ^ 1u))
        for (i = 0; i < JP_PATCHES; i++) left[i] = (uint16_t)(libbank.x.s[i].ck[0] | libbank.x.s[i].ck[1] << 8);
    from = 1; banks_load(); store_load(); from = 0;
    for (i = 0; i < JP_PATCHES; i++) {
        uint32_t c = sound_check(i);
        if (!store_bank_n[1][i / LIB_BANK]) continue;                   /* that half is not in the file */
        if (libr[i] & R_FITS) for (j = 0; j < NX; j++) v[i][j] = libx[i][j];
        else if (c == ck[i] || c == left[i]) for (j = 0; j < NX; j++) v[i][j] = plain_x(i, &lib[i])[j];
        else continue;
        ck[i] = (uint16_t)c;
    }
    libbank.x.magic = ST_MAGIC; libbank.x.n = n;
    for (i = 0; i < JP_PATCHES; i++) {
        libbank.x.s[i].ck[0] = (uint8_t)ck[i]; libbank.x.s[i].ck[1] = (uint8_t)(ck[i] >> 8);
        for (j = 0; j < ST_VALS; j++) libbank.x.s[i].v[j] = !ck[i] ? 0u : j < NX ? v[i][j] : 0u;
    }
    f_bank_save_n(2u + next, &libbank.x, sizeof libbank.x);
    return 2u + next;
}
/* An FM-1's banks (1..4) with the old list: what they are with the new one, as a file's (5 to 7). A factory sound as it came, in its own slot, gives way.
 * Every other sound is somebody's and is kept: where it is, or, where the list is now, in the first free slot after it. Returns 512 * how many were moved
 * + how many were kept; or 0xFFFFFF when there is no room for them all, 0xFFFFFE when nothing is saved and 0xFFFFFD when it has the new list */
EXPORT uint32_t jp_relist(void)
{
    static jp_patch_t was[JP_PATCHES];
    static uint8_t wasx[JP_PATCHES][NX], own[JP_PATCHES];
    uint32_t i, j, k, to = JP_LIST, moved = 0, kept = 0;
    jp_init();
    if (!lib_have) return 0xFFFFFEu;
    if (list_new) return 0xFFFFFDu;
    for (i = 0; i < JP_PATCHES; i++) {
        was[i] = lib[i]; own[i] = !slot_free(i);
        for (j = 0; j < NX; j++) wasx[i][j] = libx[i][j];
        if (i < JP_FACTORY && patch_eq(&lib[i], &FACTORY[i])) {
            const uint8_t *x = plain_x(i, &lib[i]);
            for (j = 0; j < NX && libx[i][j] == x[j]; j++) { }
            if (j == NX) own[i] = 0;
        }
    }
    library_defaults(1);
    for (i = JP_LIST; i < JP_PATCHES; i++) if (own[i]) { lib[i] = was[i]; for (j = 0; j < NX; j++) libx[i][j] = wasx[i][j]; kept++; }
    for (i = 0; i < JP_LIST; i++) if (own[i]) {
        while (to < JP_PATCHES && own[to]) to++;
        if (to >= JP_PATCHES) return 0xFFFFFFu;
        lib[to] = was[i]; for (j = 0; j < NX; j++) libx[to][j] = wasx[i][j];
        to++; moved++; kept++;
    }
    for (k = 0; k < 2u; k++) {
        libbank.n.magic = LIB_MAGIC;
        for (j = 0; j < LIB_BANK; j++) libbank.n.p[j] = lib[k * LIB_BANK + j];
        for (j = 0; j < sizeof libbank.n; j++) store_bank[1][k][j] = ((const uint8_t *)&libbank.n)[j];
        store_bank_n[1][k] = sizeof libbank.n;
    }
    libbank.x.magic = ST_MAGIC; libbank.x.n = 1;
    for (i = 0; i < JP_PATCHES; i++) {
        uint32_t c = 0;
        for (j = 0; j < NX; j++) if (libx[i][j] != NEW0[j]) c = sound_check(i);
        libbank.x.s[i].ck[0] = (uint8_t)c; libbank.x.s[i].ck[1] = (uint8_t)(c >> 8);
        for (j = 0; j < ST_VALS; j++) libbank.x.s[i].v[j] = c && j < NX ? libx[i][j] : 0u;
    }
    for (j = 0; j < sizeof libbank.x; j++) store_bank[1][2][j] = ((const uint8_t *)&libbank.x)[j];
    store_bank_n[1][2] = sizeof libbank.x;
    return moved << 9 | kept;
}
EXPORT const char *jp_name(uint32_t i) { return lib[i % JP_PATCHES].name; }   /* up to 12 characters */
EXPORT void jp_sound(uint32_t i) { if (demo) jp_demo(0); save_mode = 0; if (DRUM_PAGE) page = PG_VCO1; patch_load(i); }   /* the keys play again */
