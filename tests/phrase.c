/* SPDX-License-Identifier: GPL-3.0-only */
/* URANUS 16 tests: the phrase that a factory sound brings with it (PLAY plays it, until somebody has a sequence of their own). With four phrases of
 * its own, so that what is heard, and when, does not hang on what the factory's happen to be; `phrase DIR` also makes the picture. Then the factory's. */
#ifdef REAL_PHRASES
#include "host_fm1.h"
#else
#define JP_PHRASES_H                            /* in the place of modules/uranus88/jp_phrases.h */
#include <stdint.h>
static uint16_t PHRASE_AT[257];                 /* (filled in at the start: by FACTORY's index) */
static const uint8_t PHRASE[] = {
    2, 90,  0, 8, 60,  0, 8, 64 | 128,  4, 3, 67,  6, 6, 69,  16, 64, 48,  31, 4, 72,          /* A: two bars */
    1, 120,  0, 4, 50,  8, 32, 52 | 128,                                         /* B: one bar; its accent is past 127 */
    1, 100,  0, 18, 57,  4, 18, 60,  8, 18, 64,  12, 16, 57,                                    /* C: slurred */
    1, 100,  0, 4, 20,  4, 4, 118,                                                              /* D: nearly from end to end */
};
#include "host_fm1.h"
#endif

enum { A = 20, B, C, D, NONE };                 /* FACTORY's indexes; its first 85 are the slots too, in the list that start() gives */
static int fails;
#define DOWN(b) hb_module.ui(HB_EV_BTN_DOWN | (b), 0)
#define UP(b) hb_module.ui(HB_EV_BTN_UP | (b), 0)
#define TURN(n, d) hb_module.ui(HB_EV_ENC | (HB_ENC_KNOB1 + (n)), d)

/* what is heard: when each key goes down and up, in sixteenths since PLAY (a block is a twentieth of one at 120 BPM) */
typedef struct { float at; uint8_t key, layer, on, vel; } ev_t;
static ev_t ev[2048]; static int evn; static double frames; static uint8_t down[2][128];
static void hear(float steps)
{
    double end = frames + steps * 5512.5;
    while (frames < end) {
        uint8_t now[2][128] = {{0}}; 
        hb_module.draw(0); block();
        for (int v = 0; v < (int)JP_NV; v++) if (jv[v].lgate) now[jv[v].llayer][jv[v].lkey] = (uint8_t)(1 + (int)(jv[v].vel * 126.99f));
        for (int L = 0; L < 2; L++) for (int k = 0; k < 128; k++) if (!now[L][k] != !down[L][k] && evn < 2048)
            ev[evn++] = (ev_t){(float)(frames / 5512.5), (uint8_t)k, (uint8_t)L, now[L][k] != 0, now[L][k]};
        memcpy(down, now, sizeof down); frames += 256.0;
    }
}
static void press(void) { DOWN(HB_BTN_PLAY); hear(1); UP(HB_BTN_PLAY); }
static void stop(void) { press(); CHECK(!jp_seq_play, "(stopped)"); hear(16); }
static int still(void) { int n = 0; for (int v = 0; v < (int)JP_NV; v++) n += jv[v].lgate; return n; }
static void go(int sound) { patch_load((uint32_t)sound); jp_p[P_R2] = 0; jp_p[P_ASSIGN] = AS_POLY1; jp_p[P_VDEPTH] = 0; hear(.5f); evn = 0; frames = 0; press(); }
static int at(float t, int key, int on) { for (int i = 0; i < evn; i++) if (ev[i].key == key && ev[i].on == on && fabsf(ev[i].at - t) < .1f) return 1; return 0; }
static int keys(int layer) { static uint8_t k[128]; int n = 0; memset(k, 0, sizeof k); for (int i = 0; i < evn; i++) if (ev[i].on && ev[i].layer == layer && !k[ev[i].key]) { k[ev[i].key] = 1; n++; } return n; }
static int count(int key) { int n = 0; for (int i = 0; i < evn; i++) n += ev[i].on && ev[i].key == key; return n; }
static void show(void) { for (int i = 0; i < evn; i++) printf("   %6.2f %s %d (%d) layer %d\n", ev[i].at, ev[i].on ? "on " : "off", ev[i].key, ev[i].vel, ev[i].layer); }
static void fresh(void)
{
    ld_len = -1; start();
#ifdef JP_SPLASH
    splash_on = 0;                              /* (the picture at start is there only where tools/splash.py has been run) */
#endif
    hear(1);
}

int main(int argc, char **argv)
{
#ifndef REAL_PHRASES
    static const uint16_t AT[5] = {0, 20, 28, 42, 50};
    for (int i = 0; i < 257; i++) PHRASE_AT[i] = AT[i <= A ? 0 : i >= NONE ? 4 : i - A];
    CHECK(sizeof PHRASE == 50, "(the test's own phrases: %zu)", sizeof PHRASE);
    fresh(); jp_g[G_SWING] = 0; jp_g[G_TEMPO] = 80;

    /* a phrase, as it is written */
    go(A); hear(40);
    CHECK(at(0, 60, 1) && at(2, 60, 0) && at(0, 64, 1) && at(2, 64, 0), "a chord on the first step, two steps long");
    CHECK(at(4, 67, 1) && at(4.75f, 67, 0) && at(6, 69, 1) && at(7.5f, 69, 0), "lengths in quarters of a step");
    CHECK(at(16, 48, 1) && at(32, 48, 0) && at(31, 72, 1) && at(32, 72, 0), "the second bar, to its very end");
    CHECK(at(32, 60, 1) && at(32, 64, 1) && at(36, 67, 1) && keys(0) == 6 && !keys(1), "and from the top again, and nothing else (%d)", keys(0));
    { int v[2] = {0, 0}; for (int i = 0; i < evn; i++) if (ev[i].on && ev[i].at < 1) v[ev[i].key == 64] = ev[i].vel; CHECK(abs(v[0] - 90) < 2 && abs(v[1] - 112) < 2, "its velocity, and the accent's (%d, %d)", v[0], v[1]); }
    stop(); CHECK(!still(), "stopped: nothing hangs");
    go(B); hear(20); { int v = 0; for (int i = 0; i < evn; i++) if (ev[i].key == 52 && ev[i].on) v = ev[i].vel; CHECK(v >= 126, "an accent is 127 at most (%d)", v); } CHECK(at(16, 50, 1) && at(16, 52, 0), "one bar: round and round"); stop();

    /* SWING moves the steps, and so the ends; MIDI clock leads */
    jp_g[G_SWING] = 127; go(A); hear(10); CHECK(at(2, 60, 0) && at(4, 67, 1) && at(4.9975f, 67, 0) && at(6, 69, 1), "with SWING"); stop(); jp_g[G_SWING] = 0;

    /* SOLO: a note that reaches into the next is slurred */
    patch_load(C); jp_p[P_ASSIGN] = AS_SOLO; jp_p[P_S2] = 100; hear(.5f); evn = 0; frames = 0; press(); hear(3.3f);
    { float e = 0, low = 9; hear(.3f); for (int i = 0; i < 20; i++) { hear(.05f); for (int v = 0; v < (int)JP_NV; v++) if (jv[v].lgate) { e = jv[v].e2; if (e < low) low = e; } } CHECK(low > .3f && at(4, 60, 1), "SOLO: slurred into the next (%.2f)", low); }
    hear(12); stop(); CHECK(!still(), "and nothing hangs");

    /* another sound while it runs: its phrase from the next bar, and the drums go on */
    go(A); hear(3); patch_load(B); hear(.5f); evn = 0; hear(11); CHECK(!count(50) && at(6, 69, 1), "another sound: the phrase goes on to the bar's end"); hear(10);
    CHECK(at(16, 50, 1) && at(24, 52, 1) && !count(48), "then the new sound's, from its first step");
    { int s = (int)(frames / 5512.5) & 15; CHECK(abs((int)jp_dr_step_shown - s) <= 1 || s == 0 || s == 15, "the drums kept time (%d, %d)", jp_dr_step_shown, s); }
    patch_load(NONE); hear(16); evn = 0; hear(16); CHECK(count(48) >= 2 && count(60) >= 2 && count(46) >= 2, "a sound with no phrase: the sequence, as it always was"); patch_load(A); hear(16); evn = 0; hear(32); CHECK(count(72) == 1 && count(48) == 1, "and back");
    stop(); CHECK(!still(), "nothing hangs");

    /* PLAY held: the sound and its phrase */
    go(A); DOWN(HB_BTN_PLAY); hear(8); UP(HB_BTN_PLAY); CHECK(jp_seqlock, "PLAY held: locked"); patch_load(B); hear(24); evn = 0; hear(32);
    CHECK(count(72) == 1 && !count(50) && keys(1) == 6 && !keys(0), "another sound: the locked one's phrase still, with its sound (%d, %d)", keys(1), keys(0));
    DOWN(HB_BTN_PLAY); hear(8); UP(HB_BTN_PLAY); hear(16); evn = 0; hear(16); CHECK(!jp_seqlock && count(50) == 1 && keys(0) == 2 && !keys(1), "free: the phrase of the sound that is chosen"); stop(); CHECK(!still(), "nothing hangs");

    /* PLAY and OCT+: the phrase, while this sound is chosen; TRANSP: the keys move it */
    { uint8_t was[32]; for (int i = 0; i < 16; i++) { was[i] = jp_seq[i]; was[16 + i] = jp_seq2[i]; }
      go(A); DOWN(HB_BTN_PLAY); DOWN(HB_BTN_OCT_UP); CHECK(msg && !strcmp(msg, "SEQ UP: C4 TO C6"), "PLAY and OCT+: %s", msg ? msg : "-"); UP(HB_BTN_OCT_UP); UP(HB_BTN_PLAY); CHECK(jp_seq_play && octave == 2, "(it plays on)"); hear(32); evn = 0; hear(32);
      CHECK(count(72) == 1 && count(84) == 1 && count(60) == 1 && !count(48), "the phrase an octave up");
      { int same = 1; for (int i = 0; i < 16; i++) same &= was[i] == jp_seq[i] && was[16 + i] == jp_seq2[i]; CHECK(same, "one's own sequence is not touched"); }
      patch_load(B); hear(16); evn = 0; hear(16); CHECK(count(50) == 1 && !count(62), "another sound: its phrase as it is written"); stop();
      go(D); DOWN(HB_BTN_PLAY); DOWN(HB_BTN_OCT_UP); CHECK(!strcmp(msg, "SEQ: NO HIGHER"), "no higher than the notes go"); DOWN(HB_BTN_OCT_DOWN); CHECK(!strcmp(msg, "SEQ: NO LOWER"), "nor lower"); UP(HB_BTN_PLAY); stop();
      jp_g[G_SEQKEY] = 1; go(A); hear(16); on(67, 100); off(67); hear(14.5f); evn = 0; hear(16); CHECK(count(67) == 1 && count(71) == 1 && count(74) == 1, "TRANSP: a key moves the phrase"); stop(); jp_g[G_SEQKEY] = 0; }

    /* a sequence of one's own: it is played, whatever the sound, and nothing but REC changes it */
    { const jp_knob_t *len = &PAGES[PG_SEQ].k[1]; char b[24]; uint8_t mine[16]; static const uint8_t REC[4] = {55, 59, 62, 65};
      patch_load(A); hear(1); page = PG_SEQ; CHECK(valget(len) == 16, "LENGTH while the sound's phrase is what PLAY plays (%u)", valget(len)); val_text(len, valget(len), b); CHECK(!strcmp(b, "SOUND"), "LENGTH says %s", b);
      DOWN(HB_BTN_REC); hear(.3f); octave = 1; for (int i = 0; i < 4; i++) { hb_module.ui(HB_EV_KEY_DOWN | (uint32_t)(REC[i] - 53), 100); hear(1); hb_module.ui(HB_EV_KEY_UP | (uint32_t)(REC[i] - 53), 0); hear(1); } DOWN(HB_BTN_REC); DOWN(HB_BTN_REC); hear(4);
      CHECK(!jp_seq_rec && jp_g[G_SEQLEN] == 3 && valget(len) == 3, "four notes recorded: LENGTH %u", valget(len) + 1u); for (int i = 0; i < 16; i++) mine[i] = jp_seq[i];
      go(A); hear(16); CHECK(count(55) >= 4 && !count(72) && !count(67), "PLAY: one's own"); CHECK(msg && !strcmp(msg, "YOUR OWN SEQ (LENGTH: SOUND)"), "and the screen says that there is another: %s", msg ? msg : "-");
      patch_load(B); hear(16); evn = 0; hear(16); CHECK(count(55) == 4 && !count(50), "with another sound too"); stop();
      patch_load(NONE); hear(1); TURN(1, 1); TURN(1, 20); CHECK(valget(len) == 15 && jp_g[G_SEQLEN] == 15, "a sound with no phrase: LENGTH ends at 16"); TURN(1, -12); CHECK(jp_g[G_SEQLEN] == 3, "(4 again)");
      /* LENGTH past 16: the sound's; and back */
      patch_load(A); hear(1); for (int i = 0; i < 12; i++) TURN(1, 1); CHECK(valget(len) == 15, "LENGTH 16"); TURN(1, 1); CHECK(valget(len) == 16, "one more: SOUND"); msg = 0; go(A); hear(32); CHECK(count(72) == 1 && !count(55), "PLAY: the sound's"); CHECK(!msg, "(and no word about it)");
      { int same = 1; for (int i = 0; i < 16; i++) same &= mine[i] == jp_seq[i]; CHECK(same, "one's own is still there"); } stop();
      /* kept: through a start */
      settings_build(&set_now); memcpy(ld_buf, &set_now, sizeof set_now); ld_len = (int32_t)sizeof set_now; start(); patch_load(A); hear(1); CHECK(valget(len) == 16 && !jp_hard, "SOUND after a start"); jp_g[G_KIT] = 2; 
      { uint8_t was = jp_g[G_KIT]; (void)was; } TURN(1, -1); CHECK(valget(len) == jp_g[G_SEQLEN] && jp_hard, "one click back: one's own, and KIT is as it was"); settings_build(&set_now); memcpy(ld_buf, &set_now, sizeof set_now); start(); patch_load(A); hear(1); CHECK(valget(len) == jp_g[G_SEQLEN] && jp_seq[0] == 55 && jp_hard, "after a start too");
      valset(&PAGES[PG_KIT].k[0], 0); CHECK(!jp_hard && valget(len) != 16, "KIT leaves it alone");
      /* locked: the knob still chooses */
      go(A); DOWN(HB_BTN_PLAY); hear(8); UP(HB_BTN_PLAY); patch_load(NONE); hear(1); CHECK(jp_seqlock, "(locked)"); TURN(1, 20); CHECK(valget(len) == 16, "locked: SOUND is the locked sound's"); hear(16); evn = 0; hear(32); CHECK(count(72) == 1 && keys(1) == 6, "and plays"); stop();
      /* from a computer: a sequence that is sent is one's own; the one that was there from the start is not */
      fresh(); patch_load(A); hear(1); { uint8_t m[40]; m[0] = 'w'; m[1] = RH_SEQ; for (int i = 0; i < 16; i++) m[2 + i] = (uint8_t)(70 + i % 3); uint8_t was[16]; for (int i = 0; i < 16; i++) was[i] = jp_seq[i];
        hb_module.data(m, 18); hear(1); CHECK(valget(len) == 15, "sent from the editor: it is what PLAY plays"); TURN(1, 1); CHECK(valget(len) == 16, "(SOUND)"); hb_module.data(m, 18); hear(1); CHECK(valget(len) == 16, "the same sent once more changes nothing");
        m[2] = 80; hb_module.data(m, 18); hear(1); CHECK(valget(len) == 15, "another: that one"); memcpy(m + 2, was, 16); hb_module.data(m, 18); hear(1); CHECK(valget(len) == 16, "put back as it was from the start: the sound's again"); }
      /* what 1.1 left: a sequence of one's own, or none */
      { static jp_settings_t o; fresh(); settings_build(&o); o.g[G_KIT] = 1; memcpy(ld_buf, &o, sizeof o); ld_len = (int32_t)sizeof o; start(); patch_load(A); hear(1); CHECK(valget(len) == 16, "1.1 with nothing recorded: the sound's"); o.seq[2] = 33; memcpy(ld_buf, &o, sizeof o); start(); patch_load(A); hear(1); CHECK(valget(len) == 15 && jp_seq[2] == 33, "1.1 with a sequence: that one"); ld_len = -1; } }

    /* the sound is known by its name: in another slot, and when the editor has sent it */
    fresh(); lib[200] = FACTORY[A]; patch_load(200); hear(1); CHECK(jp_phr == A + 1, "in another slot: the same phrase (%u)", jp_phr); lib[200].name[0] = 'X'; patch_load(200); hear(1); CHECK(!jp_phr, "with another name: none");
    /* every way to stop, DRUMS alone, the arpeggio, SPLIT and DUAL: nothing hangs */
    fresh(); go(A); hear(1); hb_module.midi(0xFC, 0, 0); hear(1); CHECK(!still(), "a MIDI Stop");
    go(A); hear(16); jp_g[G_PLAYMODE] = PM_DRUMS; hear(1); CHECK(!still(), "DRUMS: the phrase is silent"); jp_g[G_PLAYMODE] = PM_BOTH; hear(20); CHECK(still(), "BOTH: it plays again"); stop();
    go(A); hear(18); CHECK(still(), "(a long note)"); hb_module.midi(0xB0, 123, 0); hear(.5f); CHECK(!still(), "all notes off"); hear(40); CHECK(count(60) >= 2, "and it goes on"); stop();
    for (int km = KM_SPLIT; km <= KM_DUAL; km++) { jp_g[G_KEYMODE] = (uint8_t)km; go(A); hear(33); CHECK(keys(0) && keys(1), "%s: through it, as the keys", N_KM[km]); stop(); CHECK(!still(), "nothing hangs"); } jp_g[G_KEYMODE] = KM_WHOLE;
    jp_arp_on = 1; go(A); hear(10); CHECK(count(67) == 1, "with the arpeggio on: the sequence has the clock, as always"); stop(); jp_arp_on = 0;
    { patch_load(A); jp_p[P_R2] = 0; hear(1); hb_module.midi(0xFA, 0, 0); { int n = 0; for (int i = 0; i < 32; i++) { clock_ticks(6, 90); n += still(); } CHECK(n >= 20 && n <= 24, "MIDI clock: the phrase follows (%d)", n); } hb_module.midi(0xFC, 0, 0); hear(4); CHECK(!still(), "and stops"); hear(10); }

    /* the picture and the keys' lights: a bar at a time */
    { static uint16_t pic[4][240 * 240]; static const uint8_t WK[16] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26}; char p[300];
      #define GLOWS() ({ uint32_t g_ = 0; for (int i_ = 0; i_ < 16; i_++) if (ledstate[HB_LED_KEY(WK[i_])]) g_ |= 1u << i_; g_; })
      fresh(); page = PG_SEQ;
      for (int i = 0; i < 3; i++) { patch_load(i == 2 ? NONE : A + (uint32_t)i); hear(1); hb_module.draw(1); memcpy(pic[i], fb + 62 * 240, 82 * 240 * 2); if (argc > 1) { snprintf(p, sizeof p, "%s/phrase%d.ppm", argv[1], i); ppm(p); }
        CHECK(GLOWS() == (i == 0 ? 0x51u : i == 1 ? 0x101u : 0xF7F7u), "the steps that its notes begin on glow (%04x)", GLOWS()); }
      CHECK(memcmp(pic[0], pic[1], 82 * 480) && memcmp(pic[0], pic[2], 82 * 480), "each phrase has its picture");
      go(A); page = PG_SEQ; hear(19.5f); hb_module.draw(1); if (argc > 1) { snprintf(p, sizeof p, "%s/phrase3.ppm", argv[1]); ppm(p); } CHECK(GLOWS() == 0x8011u, "the second bar: its steps, and where it is (%04x)", GLOWS());
      patch_load(B); hear(2); CHECK((GLOWS() & 0x8001u) == 0x8001u, "what plays, until the next bar (%04x)", GLOWS()); hear(16); CHECK((GLOWS() & 0x101u) == 0x101u, "and then the new one"); stop(); }
    if (fails && argc > 2) show();
#else
    /* the factory's own: each as it has to be, and played through */
    int n = 0, most = 0; uint32_t bytes = 0;
    ld_len = -1; hb_module.init(&HOST);
    for (uint32_t i = 0; i < JP_LIST; i++) CHECK(PHRASE_AT[LIST[i] + 1u] > PHRASE_AT[LIST[i]], "%.12s has a phrase", lib[i].name);
    for (uint32_t k = 0; k < JP_FACTORY; k++) {
        const uint8_t *h = PHRASE + PHRASE_AT[k], *e = PHRASE + PHRASE_AT[k + 1u], *p; int ok = 1, notes = 0, lo = 127, hi = 0, top = 0; uint32_t last = 0, at;
        if (h == e) continue;
        ok &= (h[0] == 1 || h[0] == 2 || h[0] == 4) && h[1] >= 40 && h[1] < 128 && (e - h) % 3 == 2 && h[2] == 0;
        for (p = h + 2; p < e; p += 3, notes++) { int m = p[2] & 127; ok &= p[0] >= last && p[0] < 16 * h[0] && p[1] && 4 * p[0] + p[1] <= 64 * h[0]; last = p[0]; if (m < lo) lo = m; if (m > hi) hi = m;
            for (const uint8_t *q = h + 2; q < p; q += 3) if ((q[2] & 127) == m && 4 * q[0] + q[1] > 4 * p[0]) ok = 0; }
        for (at = 0; at < 64u * h[0]; at++) { int c = 0; for (p = h + 2; p < e; p += 3) c += 4u * p[0] <= at && 4u * p[0] + p[1] > at; if (c > top) top = c; }
        ok &= top <= 6 && lo >= 12 && hi <= 115;
        lib[200] = FACTORY[k]; patch_load(200); jp_g[G_TEMPO] = 80; jp_g[G_PLAYMODE] = PM_SEQ; jp_g[G_VOICES] = VO_16; 
        { int began = 0, was = 0; peak = 0; DOWN(HB_BTN_PLAY); UP(HB_BTN_PLAY); ok &= jp_phr == k + 1u; for (uint32_t b = 0; b < 5500u * 16u * h[0] / 256u; b++) { block(); wav_n = 0; if (ph_next != was) { if (ph_next > was) began += ph_next - was; was = ph_next; } } ok &= began == notes && peak > 1000;
          DOWN(HB_BTN_PLAY); UP(HB_BTN_PLAY); block(); block(); for (int v = 0; v < (int)JP_NV; v++) ok &= !jv[v].lgate; hear(16); wav_n = 0; }
        if (!ok) CHECK(0, "%.12s: %u bars, velocity %u, %d notes, %d..%d, %d at once", FACTORY[k].name, h[0], h[1], notes, lo, hi, top);
        n++; if (top > most) most = top; bytes += (uint32_t)(e - h);
    }
    CHECK(n >= (int)JP_LIST, "%d phrases, %u bytes, %d notes at once at the most", n, bytes, most);
    (void)argc; (void)argv; (void)show; (void)count; (void)keys; (void)go; (void)stop; (void)fresh; (void)at;
#endif
    printf("%s\n", fails ? "PHRASE TESTS FAILED" : "all phrase tests ok");
    return fails ? 1 : 0;
}
