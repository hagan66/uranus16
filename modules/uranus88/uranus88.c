/* SPDX-License-Identifier: GPL-3.0-only */
/* URANUS 16: a sixteen-voice analog-style polysynth for the M-VAVE FM-1 after the great 1981 flagship, as a
 * fm1-dock module (built alone as its own firmware with tools/build.py --modules ... --name). Not affiliated with
 * Roland or M-VAVE.
 *
 *   KNOB1..4     the page's four values             SELECT     the page
 *   ALGORITHM    the cutoff, on any page            PRESETS    the patch, 1..256
 *   EDIT         VCO-1 > VCO-2 > PULSE WIDTH > VCO MOD > MIXER       SEL        VCF > VCF MOD > VCA/KEY
 *   ENV          ENV-1 > ENV-2 > ENV-3              LFO        LFO
 *   FX           CHORUS > FLANGER > DELAY > REVERB > LOW COMP       GLO        ASSIGN > GLOBAL > KEY MODE
 *   KEY MODE     WHOLE, or SPLIT / DUAL with a LOWER patch (four voices each); track 2 of the sequencer plays LOWER
 *   ARP          the arpeggiator on / off           SEQ        the sequencer's page
 *   PLAY         the sequencer runs / stops         REC        step entry: keys write steps, SEL a rest, EDIT a tie
 *   SAVE         SAVE, turn PRESETS to the slot, SAVE again (any other button: cancel)
 *   SEQ          SEQUENCER > DRUM MACHINE > DRUM KIT. On the two drum pages the keys are a step sequencer's: the 16 white
 *                keys the steps of the instrument chosen, the black keys choose it (BD SD LT CP RS CB CH OH AC)
 *   PLAY         runs the sequencer and the drums; held while they run: the sequence keeps its sound; held with OCT-, OCT+: its notes an octave away
 *   OCT- / OCT+  the keys' octave                   HOME       the first page (held: fm1-dock's menu)
 *   GLO          ASSIGN > GLOBAL > KEY MODE > LIGHTS (the screen's brightness, the buttons' glow, the keys' LEDs,
 *                dimming when nothing is touched) */
#include "hb_module.h"
#include "jp_engine.h"
#include "jp_presets.h"
#include "jp_oldlib.h"
#if defined(__has_include) && !defined(JP_NO_SPLASH)
#if __has_include("jp_splash.h")
#include "jp_splash.h"                          /* the picture at start (tools/splash.py); without it: none */
#endif
#endif

static const hb_host_t *H;

/* ------------------------------------------------------------------------------------------------ brightness */
/* The panel's backlight is the host's (always on), so LIGHTS > SCREEN dims what is drawn: every colour scaled. */
static uint32_t dim_q = 256u;                   /* 32..256: 1/8 .. full */
static uint16_t dc(uint16_t c)
{
    uint32_t r, g, b;
    if (dim_q >= 256u) return c;
    r = (c >> 11) * dim_q >> 8; g = (c >> 5 & 63u) * dim_q >> 8; b = (c & 31u) * dim_q >> 8;
    return (uint16_t)(r << 11 | g << 5 | b);
}
static void D_fill(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c) { H->fill(x, y, w, h, dc(c)); }
static void D_cv_begin(int32_t w, int32_t h, uint16_t bg) { H->cv_begin(w, h, dc(bg)); }
static void D_cv_rect(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c) { H->cv_rect(x, y, w, h, dc(c)); }
static void D_cv_pixel(int32_t x, int32_t y, uint16_t c) { H->cv_pixel(x, y, dc(c)); }
static void D_cv_text(int32_t x, int32_t y, uint32_t big, const char *t, uint16_t fg) { H->cv_text(x, y, big, t, dc(fg)); }

/* ------------------------------------------------------------------------------------------------ the pages */
enum { K_10, K_ENUM, K_BPM, K_PM, K_INT1, K_INT0, K_PATCH, K_NOTE, K_OCT, K_VDEPTH, K_AMT, K_NONE };   /* K_AMT: 0 is OFF; K_NONE: no knob there */
typedef struct {
    uint8_t glob, idx, max, kind;
    const char *label;
    const char *const *names;
} jp_knob_t;
typedef struct {
    const char *title;
    uint8_t color;
    jp_knob_t k[4];
} jp_page_t;

static const char *const N_W1[] = {"TRI", "SAW", "PULSE", "SQR"};
static const char *const N_W2[] = {"SINE", "SAW", "PULSE", "NOISE"};
static const char *const N_RANGE[] = {"64'", "32'", "16'", "8'", "4'", "2'"};
static const char *const N_RANGE2[] = {"64'", "32'", "16'", "8'", "4'", "2'", "8'+4TH", "8'+5TH", "8'-4TH"};
static const char *const N_ONOFF[] = {"OFF", "ON"};
static const char *const N_DEST[] = {"VCO-1", "BOTH", "VCO-2"};
static const char *const N_PWM[] = {"MAN", "LFO", "ENV-3"};
static const char *const N_PW2[] = {"=VCO-1", "MAN", "LFO", "ENV-3"};
static const char *const N_SLOPE[] = {"24 DB", "12 DB"};
static const char *const N_ENVSEL[] = {"ENV-1", "ENV-2", "-ENV-1", "ENV-3"};
static const char *const N_LW[] = {"TRI", "SAW", "SQR", "RAND", "KEY"};
static const char *const N_CH[] = {"OFF", "I", "II", "I+II"};
static const char *const N_AS[] = {"POLY1", "POLY2", "UNISON", "SOLO", "CHORD", "UNI TR", "SOLO TR"};
static const char *const N_CHORD[14] = {"5TH", "SUS2", "M", "MAJ", "SUS4", "M7", "7", "7SUS4", "MAJ7", "AUG", "DIM",
                                        "M7B5", "MMAJ7", "MAJ7B5"};
static const char *const N_AR[] = {"UP", "DOWN", "U&D", "RAND"};
static const char *const N_VO[] = {"AUTO", "8", "12", "16"};
static const char *const N_SK[] = {"PLAY", "TRANSP"};
static const char *const N_PM[] = {"BOTH", "DRUMS", "SEQ"};
static const char *const N_KM[] = {"WHOLE", "SPLIT", "DUAL"};
static const char *const N_DRI[] = {"BD", "SD", "LT", "CP", "RS", "CB", "CH", "OH", "AC"};
static const char *const N_KIT[] = {"SOFT", "HARD"};
static const char *const N_BTNLT[] = {"OFF", "GLOW", "FULL"};
static const char *const N_KEYLT[] = {"OFF", "PLAYED", "STEPS", "GLOW", "ALL"};
static const char *const N_DIM[] = {"NEVER", "1 MIN", "5 MIN", "15 MIN"};
static const char *const N_FL[] = {"OFF", "FLANGER", "PHASER"};
static const char *const N_RV[] = {"OFF", "ROOM", "HALL", "PLATE"};
static const char *const N_DLT[DL_TIMES] = {"1/32", "1/16", "1/8T", "1/16D", "1/8", "1/4T", "1/8D", "1/4"};
static const char *const N_DLM[] = {"CENTER", "P-PONG"};

enum { CO_RED, CO_ORANGE, CO_YELLOW, CO_WHITE, CO_BLUE, CO_GREY };
#define NPAGES 25u
static const jp_page_t PAGES[NPAGES] = {
    {"VCO-1", CO_RED, {{0, P_V1WAVE, 3, K_ENUM, "WAVE", N_W1}, {0, P_V1RANGE, 5, K_ENUM, "RANGE", N_RANGE},
                       {0, P_XMOD, 127, K_10, "X-MOD", 0}, {0, P_PW, 127, K_10, "P.WIDTH", 0}}},
    {"VCO-2", CO_RED, {{0, P_V2WAVE, 3, K_ENUM, "WAVE", N_W2}, {0, P_V2RANGE, 8, K_ENUM, "RANGE", N_RANGE2},
                       {0, P_V2FINE, 127, K_PM, "FINE", 0}, {0, P_SYNC, 1, K_ENUM, "SYNC", N_ONOFF}}},
    {"VCO MODULATOR", CO_RED, {{0, P_LFOVCO, 127, K_10, "LFO", 0}, {0, P_ENVVCO, 127, K_10, "ENV-3", 0},
                               {0, P_MODDEST, 2, K_ENUM, "DEST", N_DEST}, {0, P_PWMSRC, 2, K_ENUM, "PWM", N_PWM}}},
    {"SOURCE MIX", CO_ORANGE, {{0, P_MIX1, 127, K_10, "VCO-1", 0}, {0, P_MIX2, 127, K_10, "VCO-2", 0},
                               {0, P_HPF, 127, K_10, "HPF", 0}, {0, P_LEVEL, 127, K_10, "LEVEL", 0}}},
    {"VCF", CO_ORANGE, {{0, P_CUTOFF, 127, K_10, "CUTOFF", 0}, {0, P_RES, 127, K_10, "RESO", 0},
                        {0, P_SLOPE, 1, K_ENUM, "SLOPE", N_SLOPE}, {0, P_ENVMOD, 127, K_10, "ENV MOD", 0}}},
    {"VCF MODULATION", CO_ORANGE, {{0, P_VCFENV, 2, K_ENUM, "ENV", N_ENVSEL}, {0, P_VCFLFO, 127, K_10, "LFO", 0},
                                   {0, P_KEYFLW, 127, K_10, "KEY FLW", 0}, {0, P_VCFVEL, 127, K_10, "VELO", 0}}},
    {"ENV-1", CO_YELLOW, {{0, P_A1, 127, K_10, "ATTACK", 0}, {0, P_D1, 127, K_10, "DECAY", 0},
                          {0, P_S1, 127, K_10, "SUSTAIN", 0}, {0, P_R1, 127, K_10, "RELEASE", 0}}},
    {"ENV-2  (VCA)", CO_YELLOW, {{0, P_A2, 127, K_10, "ATTACK", 0}, {0, P_D2, 127, K_10, "DECAY", 0},
                                 {0, P_S2, 127, K_10, "SUSTAIN", 0}, {0, P_R2, 127, K_10, "RELEASE", 0}}},
    {"LFO", CO_WHITE, {{0, P_LFORATE, 127, K_10, "RATE", 0}, {0, P_LFODELAY, 127, K_10, "DELAY", 0},
                       {0, P_LFOWAVE, 4, K_ENUM, "WAVE", N_LW}, {0, P_TREM, 127, K_10, "VCA MOD", 0}}},
    {"CHORUS", CO_BLUE, {{0, P_CHMODE, 3, K_ENUM, "MODE", N_CH}, {0, P_CHDEPTH, 127, K_10, "DEPTH", 0},
                         {0, P_CHRATE, 127, K_PM, "RATE", 0}, {0, P_CHMIX, 127, K_10, "MIX", 0}}},
    {"VCA / KEYBOARD", CO_WHITE, {{0, P_VCAVEL, 127, K_10, "VELO", 0}, {0, P_ENVKF, 127, K_10, "ENV KEY", 0},
                                  {0, P_PORTA, 127, K_10, "PORTA", 0}, {0, P_ANALOG, 127, K_10, "ANALOG", 0}}},
    {"KEY ASSIGN", CO_WHITE, {{0, P_ASSIGN, 6, K_ENUM, "MODE", N_AS}, {0, P_VDEPTH, 127, K_VDEPTH, "V.DEPTH", 0},
                              {0, P_BEND, 12, K_INT0, "BEND", 0}, {0, P_WHEEL, 127, K_10, "MOD WHL", 0}}},
    {"ARPEGGIO", CO_BLUE, {{1, G_ARPMODE, 3, K_ENUM, "MODE", N_AR}, {1, G_ARPRANGE, 3, K_INT1, "RANGE", 0},
                           {1, G_TEMPO, 200, K_BPM, "TEMPO", 0}, {1, G_HOLD, 1, K_ENUM, "HOLD", N_ONOFF}}},
    {"SEQUENCER", CO_BLUE, {{1, G_TEMPO, 200, K_BPM, "TEMPO", 0}, {1, G_SEQLEN, 15, K_INT1, "LENGTH", 0},
                            {1, G_GATE, 127, K_10, "GATE", 0}, {1, G_SWING, 127, K_10, "SWING", 0}}},
    {"GLOBAL", CO_GREY, {{1, G_VOICES, 3, K_ENUM, "VOICES", N_VO}, {1, G_TUNE, 127, K_PM, "TUNE", 0},
                         {1, G_SEQKEY, 1, K_ENUM, "SEQ KEY", N_SK}, {1, G_SPREAD, 127, K_10, "SPREAD", 0}}},
    {"DRUM MACHINE", CO_ORANGE, {{1, G_PATTERN, 7, K_INT1, "PATTERN", 0}, {1, G_PLAYMODE, 2, K_ENUM, "PLAY", N_PM},
                                 {1, G_DRLEVEL, 127, K_10, "LEVEL", 0}, {1, G_ACCENT, 127, K_10, "ACCENT", 0}}},
    {"DRUM KIT", CO_ORANGE, {{3, G_KIT, 1, K_ENUM, "KIT", N_KIT}, {2, 0, 127, K_10, "TUNE", 0},
                             {2, 1, 127, K_10, "DECAY", 0}, {2, 2, 127, K_10, "LEVEL", 0}}},
    {"KEY MODE", CO_WHITE, {{1, G_KEYMODE, 2, K_ENUM, "MODE", N_KM}, {1, G_LOWER, JP_PATCHES - 1, K_PATCH, "LOWER", 0},
                            {1, G_SPLIT, 127, K_NOTE, "SPLIT", 0}, {1, G_LOWOCT, 3, K_OCT, "LOW OCT", 0}}},
    {"LIGHTS", CO_GREY, {{1, G_SCREEN, 7, K_INT1, "SCREEN", 0}, {1, G_BTNLT, 2, K_ENUM, "BUTTONS", N_BTNLT},
                         {1, G_KEYLT, 4, K_ENUM, "KEYS", N_KEYLT}, {1, G_DIM, 3, K_ENUM, "DIM", N_DIM}}},
    {"REVERB", CO_BLUE, {{1, G_REVTYPE, 3, K_ENUM, "TYPE", N_RV}, {1, G_REVTIME, 127, K_10, "TIME", 0},
                         {1, G_REVTONE, 127, K_10, "TONE", 0}, {0, P_REVSEND, 127, K_10, "AMOUNT", 0}}},
    {"LOW COMP", CO_BLUE, {{1, G_LOWC, 127, K_AMT, "GAIN", 0}, {1, G_LOWCDR, 1, K_ENUM, "DRUMS", N_ONOFF},
                           {1, G_LOWC, 127, K_NONE, "", 0}, {1, G_LOWC, 127, K_NONE, "", 0}}},   /* there: the meter */
    {"DELAY", CO_BLUE, {{1, G_DLYTIME, DL_TIMES - 1, K_ENUM, "TIME", N_DLT}, {1, G_DLYFB, 127, K_10, "REPEATS", 0},
                        {1, G_DLYMODE, 1, K_ENUM, "MODE", N_DLM}, {0, P_DLYSEND, 127, K_10, "AMOUNT", 0}}},
    {"PULSE WIDTH", CO_RED, {{0, P_PW, 127, K_10, "WIDTH 1", 0}, {0, P_PWMSRC, 2, K_ENUM, "PWM 1", N_PWM},
                             {0, P_PW2, 127, K_10, "WIDTH 2", 0}, {0, P_PWM2, 3, K_ENUM, "PWM 2", N_PW2}}},
    {"ENV-3", CO_YELLOW, {{0, P_A3, 127, K_10, "ATTACK", 0}, {0, P_D3, 127, K_10, "DECAY", 0},
                          {0, P_S3, 127, K_10, "SUSTAIN", 0}, {0, P_R3, 127, K_10, "RELEASE", 0}}},
    {"FLANGER", CO_BLUE, {{0, P_FLMODE, 2, K_ENUM, "MODE", N_FL}, {0, P_FLRATE, 127, K_10, "RATE", 0},
                          {0, P_FLDEPTH, 127, K_10, "DEPTH", 0}, {0, P_FLFB, 127, K_PM, "F.BACK", 0}}},
};
enum { PG_VCO1, PG_VCO2, PG_VCOMOD, PG_MIX, PG_VCF, PG_VCFMOD, PG_ENV1, PG_ENV2, PG_LFO, PG_CHORUS, PG_VCA,
       PG_ASSIGN, PG_ARP, PG_SEQ, PG_GLOBAL, PG_DRUMS, PG_KIT, PG_KEYMODE, PG_LIGHTS, PG_REVERB, PG_LOWCOMP, PG_DELAY,
       PG_PW, PG_ENV3, PG_FLANGER };            /* a new page last: the settings keep a page's number */
#define DRUM_PAGE (page == PG_DRUMS || page == PG_KIT)
/* the button that leads to a page, and the order it goes through its pages in */
typedef struct { uint8_t btn, n, pg[5]; const char *name; } jp_row_t;
static const jp_row_t ROWS[8] = {
    {HB_BTN_EDIT, 5, {PG_VCO1, PG_VCO2, PG_PW, PG_VCOMOD, PG_MIX}, "EDIT"},
    {HB_BTN_SEL, 3, {PG_VCF, PG_VCFMOD, PG_VCA}, "SEL"},
    {HB_BTN_ENV, 3, {PG_ENV1, PG_ENV2, PG_ENV3}, "ENV"},
    {HB_BTN_LFO, 1, {PG_LFO}, "LFO"},
    {HB_BTN_FX, 5, {PG_CHORUS, PG_FLANGER, PG_DELAY, PG_REVERB, PG_LOWCOMP}, "FX"},
    {HB_BTN_GLO, 4, {PG_ASSIGN, PG_GLOBAL, PG_KEYMODE, PG_LIGHTS}, "GLO"},
    {HB_BTN_ARP, 1, {PG_ARP}, "ARP"},
    {HB_BTN_SEQ, 3, {PG_SEQ, PG_DRUMS, PG_KIT}, "SEQ"},
};
static const jp_row_t *row_of(uint32_t pg, uint32_t *at)
{
    uint32_t i, j;
    for (i = 0; i < 8u; i++) for (j = 0; j < ROWS[i].n; j++) if (ROWS[i].pg[j] == pg) { *at = j; return &ROWS[i]; }
    *at = 0;
    return &ROWS[0];
}

/* ------------------------------------------------------------------------------------------------ state */
static jp_patch_t lib[JP_PATCHES];
static uint8_t libx[JP_PATCHES][NX];            /* a slot's values from P_PW2 on: in the store, not in its bank */
static uint8_t libr[JP_PATCHES];                /* what the store has for it: */
#define R_ANY 1u                                /* a record in one of its copies, perhaps of an earlier sound */
#define R_FITS 2u                               /* one that is this sound's */
static const uint8_t NEW0[NX] = {0, 0, 0, 64, 64, 64, 0, 44, 90, 96, 0};     /* the values of a sound from before 1.1: it sounds as it did
                                                 * (and FLANGER, turned from OFF, starts with something to hear) */
static uint8_t slot_val(uint32_t i, uint32_t j) { return j < NS ? lib[i].p[j] : libx[i][j - NS]; }
static uint8_t cur, page, edited, octave = 2;  /* octave 2: the keys from F3 */
static uint8_t save_mode, save_to;
static uint8_t rec_pos, rec_len;
static uint8_t key_note[27];
static uint8_t cc1, press_max;
static volatile uint8_t leds_due;               /* the transport changed in the audio interrupt: the lights, in draw() */
static volatile uint32_t clk_ms;                /* the last MIDI clock tick (written in the audio interrupt) */
/* a sound sent by the web editor is in no slot yet: its name here, and whether it is a new one (or the slot's, renamed) */
static char ed_name[JP_NAME];
static uint8_t ed_named, ed_new, ed_seq;        /* ed_seq: counts the names, for the screen */
static uint8_t ed_dirty;                        /* another slot was chosen here: the editor has to hear of it */
static uint8_t hot = 255u, hot_page;           /* the knob turned last, lit for a moment */
static uint32_t hot_ms;
static uint32_t settings_due, msg_until, touched;   /* touched: the last ms a hand was on it (LIGHTS > DIM) */
static const char *msg;

#define SET_MAGIC 0x4A503840u                   /* "JP8@": + DELAY */
#define SET_MAGIC_LC 0x4A50383Fu                /* "JP8?": + LOW COMP */
#define SET_MAGIC_80 0x4A50383Eu                /* "JP8>": the list of 80 */
#define SET_MAGIC_171 0x4A50383Du               /* "JP8=": the same record as JP8>, with the list of 171 */
#define SET_MAGIC_PREV 0x4A50383Cu              /* "JP8<": the record from before REVERB */
#define NG_LC (NG - 3u)
#define NG_80 (NG_LC - 2u)
#define NG_PREV (NG_80 - 3u)
#define LIB_MAGIC 0x4A50424Fu                   /* "JPBO": a bank of 128 patches (two of them: 1..128, 129..256) */
#define LIB_MAGIC_80 0x4A50424Eu                /* "JPBN": 61-byte patches, before DELAY AMOUNT; the list of 80 */
#define LIB_MAGIC_171 0x4A50424Du               /* "JPBM": the same, saved with the list of 171 */
#define LIB_MAGIC_PREV 0x4A50424Cu              /* "JPBL": 60-byte patches, before REVERB AMOUNT */
#define LIB_BANK 128u
#define ST_MAGIC 0x4A505831u                    /* "JPX1": the store, what 1.1 brought to all 256 sounds. Two copies of it, banks 2 and 3 */
#define ST_VALS 29u                             /* room for so many values a sound; those not used yet are 0 */
#define NP_RV (NS - 1u)                         /* a patch's values before DELAY AMOUNT */
#define NP_PREV (NS - 2u)                       /* and before REVERB AMOUNT */
typedef struct {
    uint32_t magic;
    uint8_t g[NG];
    uint8_t seq[JP_STEPS], seq2[JP_STEPS];
    uint8_t cur, octave, page;
    uint16_t pat[DR_PATTERNS][DR_ROWS];
    uint8_t dk[3][DR_N];
} jp_settings_t;                                /* the host's 240 bytes, all of them */
#define KIT_12 0x40u                            /* in the record's G_KIT, which no version before 1.2 looks at: cur and G_LOWER were written by one that knows LIST */
typedef char jp_settings_fits[sizeof(jp_settings_t) <= 240u ? 1 : -1];
static union {
    struct { uint32_t magic; jp_patch_t p[LIB_BANK]; } n;   /* 7940 B: one flash bank (8176 at most) */
    struct { uint32_t magic; uint8_t p[LIB_BANK][NP_RV + JP_NAME]; } r;     /* 7812 B: the bank before DELAY */
    struct { uint32_t magic; uint8_t p[LIB_BANK][NP_PREV + JP_NAME]; } o;   /* 7684 B: and before REVERB */
    struct { uint32_t magic, n; struct { uint8_t ck[2], v[ST_VALS]; } s[JP_PATCHES]; } x;    /* 7944 B: the store */
} libbank;
typedef char jp_bank_fits[sizeof libbank <= 8176u && sizeof(jp_patch_t) == 62u && NX <= ST_VALS ? 1 : -1];
static int lib_put(uint32_t i, const volatile uint8_t *v, const char *name);
static uint8_t pc_bank;                         /* MIDI bank select (CC 0 / 32): program change 0..127 in 1..128 or 129..256 */

/* VCF MODULATION's ENV has a fourth choice, ENV-3, which came in 1.2 and has a value of its own: a longer list would change what CC 85 and
 * the saved sounds mean. P_VCFENV is ENV-1 beside it, for the versions that do not know it */
static const jp_knob_t K_VCFE3 = {0, P_VCFE3, 1, K_ENUM, "ENV", N_ONOFF};
static int env_knob(const jp_knob_t *k) { return !k->glob && k->idx == P_VCFENV; }

/* What PLAY plays. Every sound of the new list has a phrase of its own (jp_phrases.h), and that is it, until there is a sequence of one's own: another
 * than the one that is there from the start, recorded or sent. So nobody's sequence gives way to a phrase. LENGTH chooses by hand: one click past 16 is
 * SOUND, the phrase, and the way back is one's own as it was. SQ_MINE, SQ_SOUND are in G_KIT beside the kit. */
#define SQ_MINE 8u
#define SQ_SOUND 4u
static const uint8_t SEQ0[JP_STEPS] = {48, 48, 60, SEQ_REST, 48, 55, 58, 60, 46, 46, 58, SEQ_REST, 46, 53, 55, 58};
static uint16_t lock_phr;                       /* the locked sound's phrase (seq_lock) */
static const char *name_now(void);
static uint32_t phr_of(const char *name)        /* by its name, in whatever slot it is: FACTORY's index + 1; 0: it has none */
{
    static char was[JP_NAME];
    static uint16_t is;
    uint32_t i, j;
    for (j = 0; j < JP_NAME && was[j] == name[j]; j++) { }
    if (j == JP_NAME) return is;                /* (asked for at every draw) */
    for (j = 0; j < JP_NAME; j++) was[j] = name[j];
    for (is = 0, i = 0; i < JP_FACTORY && !is; i++) {
        for (j = 0; j < JP_NAME && FACTORY[i].name[j] == name[j]; j++) { }
        if (j == JP_NAME && PHRASE_AT[i + 1u] > PHRASE_AT[i]) is = (uint16_t)(i + 1u);
    }
    return is;
}
static uint32_t phr_has(void) { return jp_seqlock ? lock_phr : phr_of(name_now()); }
static int seq_mine(void)
{
    uint32_t i;
    if (jp_g[G_KIT] & (SQ_MINE | SQ_SOUND)) return jp_g[G_KIT] & SQ_MINE;
    for (i = 0; i < JP_STEPS; i++) if (jp_seq[i] != SEQ0[i] || jp_seq2[i] != SEQ_REST) return 1;
    return jp_g[G_SEQLEN] != JP_STEPS - 1u;
}
static void seq_choose(uint32_t how) { jp_g[G_KIT] = (uint8_t)((jp_g[G_KIT] & ~(SQ_MINE | SQ_SOUND)) | how); }    /* 0: by what the sequence is */
static void phr_pick(void)                      /* (draw, and before PLAY starts) */
{
    uint32_t k = jp_seq_rec || seq_mine() ? 0u : phr_has();
    if (k != jp_phr) { jp_phr_oct = 0; jp_phr = (uint16_t)k; }
}
static int len_knob(const jp_knob_t *k) { return k->glob == 1u && k->idx == G_SEQLEN; }
static uint8_t knob_max(const jp_knob_t *k) { return env_knob(k) ? 3u : len_knob(k) && phr_has() ? JP_STEPS : k->max; }
static uint8_t valget(const jp_knob_t *k)
{
    if (env_knob(k) && jp_p[P_VCFE3]) return 3u;
    if (k->glob == 2u) return jp_g[G_DRINST] < DR_N ? jp_dk[k->idx][jp_g[G_DRINST]] : 0u;   /* the kit's chosen voice */
    if (k->glob == 3u) return jp_hard;
    if (len_knob(k) && !jp_seq_rec && !seq_mine() && phr_has()) return JP_STEPS;
    if (!k->glob && k->idx == P_PW2 && jp_p[P_PWM2] == PW2_VCO1) return jp_p[P_PW];     /* it follows: what is heard */
    if (!k->glob && k->idx >= P_A3 && k->idx <= P_R3 && !jp_p[P_A3]) return jp_p[k->idx - P_A3 + P_A1];
    return k->glob ? jp_g[k->idx] : jp_p[k->idx];
}

static void valset(const jp_knob_t *k, int32_t v)       /* (of ENV, in VCF MODULATION: its three first) */
{
    if (v < 0) v = 0;
    if (v > k->max) v = k->max;
    if (k->glob == 2u) {
        if (jp_g[G_DRINST] < DR_N) jp_dk[k->idx][jp_g[G_DRINST]] = (uint8_t)v;
        settings_due = H->ms() + 2000u;
    } else if (k->glob) {
        jp_g[k->idx] = (uint8_t)(k->glob == 3u ? (jp_g[G_KIT] & ~3) | (v + 1) : v);
        settings_due = H->ms() + 2000u;
    } else if (jp_p[k->idx] != (uint8_t)v) {
        jp_p[k->idx] = (uint8_t)v;
        edited = 1;
    }
}

static void patch_load(uint32_t i)
{
    uint32_t j;
    cur = (uint8_t)(i % JP_PATCHES);
    for (j = 0; j < NP; j++) jp_p[j] = slot_val(cur, j);
    edited = ed_named = ed_new = 0;
    ed_dirty = 1;
    settings_due = H->ms() + 2000u;
}

/* The settings go to flash only in a pause, and only when they changed: a flash write stops the chip for a moment
 * (a click, and the button lights blink), so never while anything plays. */
static jp_settings_t set_now, set_last;        /* static: their padding stays zero, so whole records compare */
static void settings_build(jp_settings_t *ps)
{
    jp_settings_t s = *ps;
    uint32_t i;
    s.magic = SET_MAGIC;
    for (i = 0; i < NG; i++) s.g[i] = jp_g[i];
    s.g[G_KIT] |= KIT_12;
    for (i = 0; i < JP_STEPS; i++) { s.seq[i] = jp_seq[i]; s.seq2[i] = jp_seq2[i]; }
    s.cur = cur; s.octave = octave; s.page = page;
    for (i = 0; i < DR_PATTERNS * DR_ROWS; i++) s.pat[i / DR_ROWS][i % DR_ROWS] = jp_pat[i / DR_ROWS][i % DR_ROWS];
    for (i = 0; i < 3u * DR_N; i++) s.dk[i / DR_N][i % DR_N] = jp_dk[i / DR_N][i % DR_N];
    *ps = s;
}

static int settings_save(void)                 /* 1: written */
{
    const uint8_t *a = (const uint8_t *)&set_now, *b = (const uint8_t *)&set_last;
    uint32_t i;
    settings_build(&set_now);
    for (i = 0; i < sizeof set_now; i++) if (a[i] != b[i]) break;
    if (i == sizeof set_now) return 0;          /* as stored: nothing to write */
    H->save(&set_now, sizeof set_now);
    set_last = set_now;
    return 1;
}

static int quiet(uint32_t now)                  /* a pause: no key down, nothing running, nothing sounding, 3 s */
{
    uint32_t k;
    for (k = 0; k < 27u; k++) if (key_note[k]) return 0;
    return !jp_seq_play && !(jp_arp_on && ar_n) && !jp_active && now - touched > 3000u;
}

static void say(const char *s, uint32_t ms) { msg = s; msg_until = H->ms() + ms; }

/* ------------------------------------------------------------------------------------------------ panel */
static void leds(void)
{
    uint32_t i, here = row_of(page, &i)->btn, o = jp_g[G_BTNLT] >= 2u ? 1u : jp_g[G_BTNLT] ? 2u : 0u;   /* LIGHTS > BUTTONS: OFF, GLOW (what is not
                                                * lit glows), FULL (every button lit) */
    for (i = 0; i < 8u; i++) if (ROWS[i].btn != HB_BTN_ARP) H->led(ROWS[i].btn, ROWS[i].btn == here ? 1u : o);
    H->led(HB_BTN_ARP, jp_arp_on ? 1u : here == HB_BTN_ARP ? 2u : o);
    H->led(HB_BTN_PLAY, jp_seq_play ? 1u : o);
    H->led(HB_BTN_REC, jp_seq_rec ? 1u : o);
    H->led(HB_BTN_SAVE, save_mode ? 1u : o);
    H->led(HB_BTN_OCT_DOWN, octave < 2u ? 1u : o);
    H->led(HB_BTN_OCT_UP, octave > 2u ? 1u : o);
    H->led(HB_BTN_HOME, page == PG_VCO1 ? 1u : o);
}

static const uint8_t WHITE_KEY[16] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};
static const uint8_t BLACK_KEY[DR_ROWS] = {1, 3, 5, 8, 10, 13, 15, 17, 20};   /* the drum pages: BD SD .. OH AC */
static uint32_t key_leds_shown = 0xFFFFFFFFu, key_glow_shown = 0xFFFFFFFFu;

static uint32_t phr_shown(uint32_t *bar)         /* the phrase on SEQUENCER, 0: the tracks; which bar of it */
{
    uint32_t at = jp_seq_pos_shown, k = jp_seq_rec ? 0u : at < 255u ? ph_now : jp_phr;
    *bar = k && at < 255u ? at / JP_STEPS % ph_bars(k) : 0u;
    return k;
}

static void key_leds(void)                      /* held keys lit; on the sequencer, its steps glow on the white keys */
{
    uint32_t want = 0, glow = 0, k, i, held, steps = 0;
    for (k = 0; k < 27u; k++) if (key_note[k]) want |= 1u << k;
    held = want;
    if (DRUM_PAGE && !jp_seq_rec) {             /* the row's steps glow, the playhead and the instrument are lit */
        steps = 1;
        uint32_t row = jp_g[G_DRINST] < DR_ROWS ? jp_g[G_DRINST] : 0u, bits = jp_pat[jp_g[G_PATTERN] % DR_PATTERNS][row];
        for (i = 0; i < 16u; i++) if (bits >> i & 1u) glow |= 1u << WHITE_KEY[i];
        if (jp_dr_step_shown < 16u) want |= 1u << WHITE_KEY[jp_dr_step_shown];
        want |= 1u << BLACK_KEY[row];
    } else if (page == PG_SEQ || jp_seq_rec) {
        steps = 1;
        uint32_t len = (uint32_t)jp_g[G_SEQLEN] + 1u, at = jp_seq_rec ? rec_pos : jp_seq_pos_shown, bar, ph = phr_shown(&bar);
        if (ph) {
            for (i = PHRASE_AT[ph - 1u] + 2u; i < PHRASE_AT[ph]; i += 3u) if (PHRASE[i] / JP_STEPS == bar) glow |= 1u << WHITE_KEY[PHRASE[i] % JP_STEPS];
            if (at < 255u) at %= JP_STEPS;
        } else for (i = 0; i < len; i++)
            if ((jp_seq_rec == 2u ? jp_seq2[i] : jp_seq[i]) < 128u || (!jp_seq_rec && jp_seq2[i] < 128u))
                glow |= 1u << WHITE_KEY[i];
        if (at < 16u) want |= 1u << WHITE_KEY[at];
    }
    switch (jp_g[G_KEYLT]) {                    /* LIGHTS > KEYS */
    case 0: want = glow = 0; break;             /* OFF */
    case 1: want = held; glow = 0; break;       /* PLAYED: only the keys held */
    case 3: if (!steps) glow = 0x7FFFFFFu; break;   /* GLOW: every key dim, the held ones lit */
    case 4: if (!steps) want = 0x7FFFFFFu & ~held; break;   /* ALL: every key lit, a held one goes dark */
    default: break;                             /* STEPS: the held ones, and a sequencer page's steps (GLOW, ALL there too) */
    }
    if (want == key_leds_shown && glow == key_glow_shown) return;
    for (k = 0; k < 27u; k++)
        if (((want ^ key_leds_shown) | (glow ^ key_glow_shown)) >> k & 1u)
            H->led(HB_LED_KEY(k), want >> k & 1u ? 1u : glow >> k & 1u ? 2u : 0u);
    key_leds_shown = want;
    key_glow_shown = glow;
}

/* PLAY held while the sequence plays: its sound is locked, and PRESETS and the knobs are the keys' alone, until PLAY is held again or the sequence
 * stops. So a press that may become a hold stops only when it is let go; a start is at once. PLAY held and OCT-, OCT+: the sequence's notes an
 * octave down or up, for good, and the press is then neither a lock nor a stop. */
#define HOLD_MS 700u
enum { PH_UP, PH_WAIT, PH_DONE, PH_LOCKED };    /* PLAY: not down; it may stop or lock; it has done what it does; it has locked or freed */
static uint8_t play_hold, lock_told;            /* (PRESETS has said that it is locked) */
static uint32_t play_t0, lock_no;               /* the locked sound's number, 0: one from the editor, in no slot */
static uint8_t lock_p[NP];                      /* the locked sound (jp_p2 is LOWER's again when it is free) */
static void lock_set(void)
{
    uint32_t j;
    for (j = 0; j < NP; j++) jp_p2[j] = lock_p[j];
    lock_told = 0;
    jp_seqlock = 1;
}
static void seq_lock(void)
{
    uint32_t j;
    play_hold = PH_DONE;
    if (jp_g[G_KEYMODE] != KM_WHOLE) { say("NOT IN SPLIT OR DUAL", 2000); return; }    /* (both layers are taken) */
    play_hold = PH_LOCKED;
    if (jp_seqlock) { jp_seqlock = 0; say("SEQ FOLLOWS PRESETS", 2000); return; }
    for (j = 0; j < NP; j++) lock_p[j] = jp_p[j];   /* as it sounds now, saved or not */
    lock_phr = (uint16_t)phr_of(name_now());
    lock_no = ed_new ? 0u : cur + 1u;
    lock_set();
    say("SEQ SOUND LOCKED", 2000);
}
static char *put(char *b, const char *s);
static char *put_note(char *b, uint32_t v);
static void seq_octave(int32_t up)              /* both tracks, all of it or nothing: so the way back is always there. A sound's phrase: only while the sound is chosen */
{
    static char text[32];
    volatile uint8_t *const T[2] = {jp_seq, jp_seq2};
    int32_t lo = 128, hi = 0, by = up ? 12 : -12;
    uint32_t t, i;
    char *e;
    if (play_hold == PH_LOCKED) { if (jp_seqlock) jp_seqlock = 0; else lock_set(); }   /* PLAY was down long enough to lock: that was not meant */
    play_hold = PH_DONE;
    phr_pick();
    if (jp_phr) for (i = PHRASE_AT[jp_phr - 1u] + 4u; i < PHRASE_AT[jp_phr]; i += 3u) {
        int32_t n = (PHRASE[i] & 127) + 12 * jp_phr_oct;
        if (n < lo) lo = n;
        if (n > hi) hi = n;
    }
    else for (t = 0; t < 2u; t++) for (i = 0; i < JP_STEPS; i++) if (T[t][i] < 128u) { if (T[t][i] < lo) lo = T[t][i]; if (T[t][i] > hi) hi = T[t][i]; }
    if (lo > 127) { say("SEQ IS EMPTY", 1500); return; }
    if (up ? hi > 115 : lo < 24) { say(up ? "SEQ: NO HIGHER" : "SEQ: NO LOWER", 1500); return; }
    if (jp_phr) jp_phr_oct = (int8_t)(jp_phr_oct + (up ? 1 : -1));
    else for (t = 0; t < 2u; t++) for (i = 0; i < JP_STEPS; i++) if (T[t][i] < 128u) T[t][i] = (uint8_t)(T[t][i] + by);
    e = put_note(put(text, up ? "SEQ UP: " : "SEQ DOWN: "), (uint32_t)(lo + by));
    if (hi != lo) put_note(put(e, " TO "), (uint32_t)(hi + by));
    say(text, 2000);
    if (!jp_phr) settings_due = H->ms() + 2000u;
}
static void play_down(void)
{
    if (jp_seq_play && jp_g[G_PLAYMODE] != PM_DRUMS) { play_hold = PH_WAIT; play_t0 = H->ms(); return; }
    phr_pick();
    jp_seq_play = !jp_seq_play;
    play_hold = PH_DONE;
    if (jp_seq_play && !jp_phr && phr_has() && jp_g[G_PLAYMODE] != PM_DRUMS) say("YOUR OWN SEQ (LENGTH: SOUND)", 2500);
}
static void play_up(void)
{
    if (play_hold == PH_WAIT) { if (H->ms() - play_t0 >= HOLD_MS) seq_lock(); else jp_seq_play = 0; }
    play_hold = PH_UP;
}
static void lock_poll(uint32_t now)             /* (draw) */
{
    uint32_t i, busy = 0;
    if (!jp_seq_play || jp_g[G_PLAYMODE] == PM_DRUMS) { jp_seqlock = 0; if (play_hold) play_hold = PH_DONE; }     /* stopped, by whatever it was */
    if (jp_g[G_KEYMODE] != KM_WHOLE) jp_seqlock = 0;
    if (play_hold == PH_WAIT && now - play_t0 >= HOLD_MS) seq_lock();
    if (jp_g[G_KEYMODE] == KM_WHOLE) {          /* the locked sound stays till its last note is gone */
        busy = jp_seqlock;
        for (i = 0; i < JP_NV; i++) if ((jv[i].layer && jv[i].st2) || (jv[i].llayer && jv[i].lgate)) busy = 1;
    }
    if (!busy) for (i = 0; i < NP; i++) jp_p2[i] = slot_val(jp_g[G_LOWER] % JP_PATCHES, i);   /* the LOWER patch, as saved */
    phr_pick();
}

static void page_go(uint32_t p) { page = (uint8_t)(p % NPAGES); }

static void rec_store(void)                     /* a track's recording ends: track 1 sets the length, track 2 may grow it */
{
    if (rec_len && (jp_seq_rec == 1u || rec_len - 1u > jp_g[G_SEQLEN])) jp_g[G_SEQLEN] = (uint8_t)(rec_len - 1u);
    settings_due = H->ms() + 500u;
}

static void seq_rec_toggle(void)                /* REC: track 1, again: track 2 (LOWER), again: stored */
{
    if (!jp_seq_rec) {
        jp_seq_rec = 1; rec_pos = 0; rec_len = 0; page = PG_SEQ;
        say("REC TRACK 1: SEL REST EDIT TIE", 2500);
    } else if (jp_seq_rec == 1u) {
        rec_store();
        jp_seq_rec = 2; rec_pos = 0; rec_len = 0;
        say("REC TRACK 2 (LOWER)", 2500);
    } else {
        rec_store();
        jp_seq_rec = 0;
        say("SEQUENCE STORED", 1200);
    }
}

static void rec_write(uint8_t v)
{
    seq_choose(0);
    if (jp_seq_rec == 2u) jp_seq2[rec_pos] = v; else jp_seq[rec_pos] = v;
    if (rec_len < rec_pos + 1u) rec_len = (uint8_t)(rec_pos + 1u);
    rec_pos = (uint8_t)((rec_pos + 1u) % JP_STEPS);
    if (!rec_pos) say("16 STEPS: FROM THE TOP", 1000);
}

static int slot_free(uint32_t i);
static const char *name_now(void) { return ed_named ? ed_name : lib[cur].name; }
static uint32_t save_first(void)                /* where SAVE starts: a sound from the editor goes to the slot of its name,
                                                 * or to the first free one, never over the slot that happens to be chosen */
{
    uint32_t i, j;
    if (!ed_new) return cur;
    for (i = 0; i < JP_PATCHES; i++) {
        for (j = 0; j < JP_NAME && lib[i].name[j] == ed_name[j]; j++) { }
        if (j == JP_NAME) return i;
    }
    for (i = 0; i < JP_PATCHES; i++) if (slot_free(i)) return i;
    return cur;
}

static void row_next(uint32_t id)               /* a button: the first of its pages, or the one after this */
{
    uint32_t at, i;
    const jp_row_t *r = row_of(page, &at);
    if (r->btn == id) { page_go(r->pg[(at + 1u) % r->n]); return; }
    for (i = 0; i < 8u; i++) if (ROWS[i].btn == id) page_go(ROWS[i].pg[0]);
}

static void button(uint32_t id)
{
    if (save_mode && id != HB_BTN_SAVE) { save_mode = 0; say("SAVE CANCELLED", 1000); return; }
    if (jp_seq_rec && id == HB_BTN_SEL) { rec_write(SEQ_REST); return; }
    if (jp_seq_rec && id == HB_BTN_EDIT) { rec_write(SEQ_TIE); return; }
    switch (id) {
    case HB_BTN_EDIT: case HB_BTN_SEL: case HB_BTN_ENV: case HB_BTN_LFO: case HB_BTN_FX: case HB_BTN_GLO: case HB_BTN_SEQ: row_next(id); break;
    case HB_BTN_HOME:                           /* home: the first page (held 1.5 s, the host opens its menu, and keeps PLAY's way up to itself) */
        play_hold = PH_UP;
        if (jp_seq_rec) { rec_store(); jp_seq_rec = 0; say("SEQUENCE STORED", 1200); }
        page_go(PG_VCO1);
        if (!msg || H->ms() >= msg_until) say("HOME  (HOLD: MENU)", 1200);
        break;
    case HB_BTN_ARP:
        jp_arp_on = !jp_arp_on;
        page_go(PG_ARP);
        say(jp_arp_on ? "ARPEGGIO ON" : "ARPEGGIO OFF", 900);
        break;
    case HB_BTN_PLAY:
        if (jp_seq_rec) { rec_store(); jp_seq_rec = 0; say("SEQUENCE STORED", 1200); jp_seq_play = !jp_seq_play; play_hold = PH_DONE; }
        else play_down();
        break;
    case HB_BTN_REC: seq_rec_toggle(); break;
    case HB_BTN_SAVE:
        if (!save_mode) { save_mode = 1; save_to = (uint8_t)save_first(); break; }
        {
            save_mode = 0;
            {
                int r = lib_put(save_to, jp_p, name_now());
                if (r <= 0) { say(r ? "NOT SAVED: NO ROOM" : "SAVE FAILED", 2500); break; }     /* the sound stays on the panel, the slot as it was */
            }
            cur = save_to;
            edited = ed_named = ed_new = 0;
            say("SAVED", 1200);
            settings_due = H->ms() + 500u;
        }
        break;
    case HB_BTN_OCT_DOWN: if (play_hold) { seq_octave(0); break; } if (octave > 0u) octave--; settings_due = H->ms() + 2000u; break;
    case HB_BTN_OCT_UP: if (play_hold) { seq_octave(1); break; } if (octave < 4u) octave++; settings_due = H->ms() + 2000u; break;
    default: break;
    }
}

static void drum_key(uint32_t k)                /* the drum pages: a white key sets a step, a black one an instrument */
{
    uint32_t i, pat = jp_g[G_PATTERN] % DR_PATTERNS, row = jp_g[G_DRINST] < DR_ROWS ? jp_g[G_DRINST] : 0u;
    for (i = 0; i < 16u; i++)
        if (WHITE_KEY[i] == k) { jp_pat[pat][row] ^= (uint16_t)(1u << i); settings_due = H->ms() + 2000u; return; }
    for (i = 0; i < DR_ROWS; i++)
        if (BLACK_KEY[i] == k) {
            jp_g[G_DRINST] = (uint8_t)i;
            if (i < DR_N) key_push(KE_DRUM, (uint8_t)i, 110);
            return;
        }
}

/* ------------------------------------------------------------------------------------------------ MIDI CC */
/* Every patch value has a CC, in and out (a turn sends its CC, scaled to 0..127): the common ones where there are
 * common ones (5 portamento, 71 resonance, 72 release, 73 attack, 74 cutoff, 75 decay, 76 LFO rate, 93 chorus). */
static const uint8_t P_CC[NP] = {
    14, 15, 16, 17,         /* VCO-1: wave, range, cross mod, PW */
    18, 19, 20, 21,         /* VCO-2: wave, range, fine, sync */
    22, 23, 24, 25,         /* VCO MOD: LFO, ENV-3, destination, PWM source */
    26, 27, 28, 29,         /* MIX: VCO-1, VCO-2, HPF, level */
    74, 71, 30, 31,         /* VCF: cutoff, resonance, slope, env mod */
    85, 86, 87, 88,         /* VCF MOD: env, LFO, key follow, velocity */
    102, 103, 104, 105,     /* ENV-1: A D S R */
    73, 75, 79, 72,         /* ENV-2: A D S R */
    76, 78, 89, 90,         /* LFO: rate, delay, wave, tremolo */
    106, 107, 108, 93,      /* CHORUS: mode, depth, rate, mix */
    109, 110, 5, 111,       /* VCA / KEY: velocity, env key follow, portamento, analog */
    112, 113, 114, 115,     /* KEY ASSIGN: mode, voice depth, bend, wheel */
    91,                     /* REVERB: amount (the usual reverb send) */
    94,                     /* DELAY: amount */
    3, 9,                   /* PULSE WIDTH: VCO-2's width, PWM */
    80, 81, 82, 83,         /* ENV-3: A D S R */
    116, 117, 95, 118,      /* FLANGER: mode, rate, depth, feedback */
    92,                     /* VCF MOD: ENV is ENV-3 (64 and up) */
};

static const jp_knob_t *knob_of(uint32_t idx)  /* the patch value's knob, for its range */
{
    uint32_t pg, j;
    if (idx == P_VCFE3) return &K_VCFE3;
    for (pg = 0; pg < NPAGES; pg++)
        for (j = 0; j < 4u; j++)
            if (!PAGES[pg].k[j].glob && PAGES[pg].k[j].idx == idx && PAGES[pg].k[j].label) return &PAGES[pg].k[j];
    return 0;
}

static uint32_t ed_got;                         /* which of the new values (bit 0: P_PW2) have come with the sound that is being sent */
static int cc_in(uint32_t cc, uint32_t v)       /* 1: a patch value's CC */
{
    uint32_t i;
    for (i = 0; i < NP; i++)
        if (P_CC[i] == cc) {
            const jp_knob_t *k = knob_of(i);
            ed_got = i ? i < NS ? ed_got : ed_got | 1u << (i - NS) : 0u;     /* (a sound is sent from its first value on) */
            if (k) valset(k, (int32_t)((v * k->max * 2u + 127u) / 254u));
            if (i == P_VCFENV) valset(&K_VCFE3, 0);     /* (its own CC comes after this one) */
            return 1;
        }
    return 0;
}

/* The web editor and the synth tell each other which sound is on, on one CC of their own:
 *   0, the letters (32..95), then 1 (a sound: its values came first) or 5 (the same sound, another name)
 *   3 from the editor every other second: it listens. Only then does the synth send: 2, all values, the name.
 *   4 from the editor: does the synth know what 1.1 brought? 6: yes, and 7: what 1.2 did too (an older one says nothing)
 *   8, 9: KIT is SOFT, is HARD. From the editor it is set; the synth says it after 7, and to an editor that listens when it changes */
#define CC_ED 119u
enum { ED_BEGIN = 0, ED_SOUND = 1, ED_ALL = 2, ED_HERE = 3, ED_ASK = 4, ED_RENAME = 5, ED_YES = 6, ED_YES12 = 7, ED_SOFT = 8, ED_HARD = 9 };
#define ED_IDLE 255u
static char ed_buf[JP_NAME];
static uint8_t ed_n = ED_IDLE, ed_on, ed_at = ED_IDLE, ed_asked, ed_kit;      /* ed_kit: the kit that the editor knows of (8, 9), 0 none */
static uint32_t ed_ms;

static void ed_end(uint32_t sound)
{
    uint32_t i, j, k;
    if (sound)                                  /* an editor page from before 1.1 does not know the new values: not the last sound's */
        for (j = NS; j < NP; j++) if (!(ed_got >> (j - NS) & 1u)) jp_p[j] = NEW0[j - NS];
    ed_got = 0;
    for (k = 0; k < JP_PATCHES; k++) {          /* just as a slot has it (the chosen one first): that slot */
        i = (cur + k) % JP_PATCHES;
        for (j = 0; j < JP_NAME && lib[i].name[j] == ed_buf[j]; j++) { }
        if (j < JP_NAME) continue;
        for (j = 0; j < NP && slot_val(i, j) == jp_p[j]; j++) { }
        if (j == NP) { patch_load(i); ed_dirty = 0; return; }
    }
    for (j = 0; j < JP_NAME; j++) ed_name[j] = ed_buf[j];
    ed_named = edited = 1;
    if (sound) ed_new = 1;
    ed_dirty = 0;
    ed_seq++;
}

static void ed_in(uint32_t v)
{
    uint32_t j;
    if (v == ED_HERE) { ed_on = 1; ed_ms = H->ms(); return; }
    if (v == ED_ASK) { ed_asked = 1; return; }
    if (v == ED_SOFT || v == ED_HARD) { ed_kit = (uint8_t)v; if (v - ED_SOFT != jp_hard) valset(&PAGES[PG_KIT].k[0], (int32_t)(v - ED_SOFT)); return; }
    if (v == ED_BEGIN) { for (j = 0; j < JP_NAME; j++) ed_buf[j] = 0; ed_n = 0; ed_at = ED_IDLE; return; }
    if (ed_n == ED_IDLE) return;
    if (v >= 32u) {
        if (v >= 'a' && v <= 'z') v -= 32u;
        if (v < 96u && ed_n < JP_NAME) ed_buf[ed_n++] = (char)v;
        return;
    }
    if (ed_n && (v == ED_SOUND || v == ED_RENAME)) ed_end(v == ED_SOUND);
    ed_n = ED_IDLE;
}

static void ed_poll(uint32_t now)               /* a few messages a time: the host's queue takes 64 */
{
    uint32_t n, asked = ed_asked, kit = ED_SOFT + jp_hard;
    if (asked) { ed_asked = ed_kit = 0; H->midi_send(0xB0u, CC_ED, ED_YES); H->midi_send(0xB0u, CC_ED, ED_YES12); }
    if (ed_on && now - ed_ms > 5000u) { ed_on = ed_kit = 0; ed_at = ED_IDLE; }
    if (ed_kit != kit && (ed_on || asked)) { ed_kit = (uint8_t)kit; H->midi_send(0xB0u, CC_ED, kit); }
    if (!ed_on) return;
    if (ed_dirty) { ed_dirty = 0; ed_at = 0; H->midi_send(0xB0u, CC_ED, ED_ALL); }
    for (n = 0; n < 8u && ed_at != ED_IDLE; n++, ed_at++) {
        if (ed_at < NP) {
            const jp_knob_t *k = knob_of(ed_at);
            if (k) H->midi_send(0xB0u, P_CC[ed_at], (uint32_t)jp_p[ed_at] * 127u / k->max);
        } else if (ed_at == NP) H->midi_send(0xB0u, CC_ED, ED_BEGIN);
        else if (ed_at <= NP + JP_NAME && name_now()[ed_at - NP - 1u]) H->midi_send(0xB0u, CC_ED, (uint8_t)name_now()[ed_at - NP - 1u]);
        else { H->midi_send(0xB0u, CC_ED, ED_SOUND); ed_at = ED_IDLE; break; }
    }
}

/* How far a click goes follows how fast the knob turns. The host hands clicks over nearly one by one, so their count
 * says nothing: the time between them does. 0 (slow, or the first click, or turned back) .. 4 (spun). */
static uint32_t turn_speed(uint32_t id, int32_t arg)
{
    static uint32_t last[8], iv[8];
    static int8_t dir[8];
    uint32_t now = H->ms(), n = (uint32_t)(arg < 0 ? -arg : arg), dt;
    int8_t d = arg < 0 ? -1 : 1;
    id &= 7u;
    dt = (now - last[id]) / (n ? n : 1u);
    last[id] = now;
    if (dt > 300u || d != dir[id]) { dir[id] = d; iv[id] = 300u; return 0; }
    iv[id] = (iv[id] + dt) / 2u;                /* evened out: a lone quick click does not leap */
    return iv[id] >= 160u ? 0u : iv[id] >= 100u ? 1u : iv[id] >= 60u ? 2u : iv[id] >= 35u ? 3u : 4u;
}

static void val_send(const jp_knob_t *k) { H->midi_send(0xB0u, P_CC[k->idx], (uint32_t)(jp_p[k->idx] * 127 / k->max)); }
static void own_set(uint32_t i, uint32_t v, uint32_t turned) { jp_p[i] = (uint8_t)v; edited = 1; if (i != turned) val_send(knob_of(i)); }
static void own_first(uint32_t idx)             /* a value that follows another's is about to be turned by hand: it starts where that one is */
{
    uint32_t i;
    if (jp_p[P_PWM2] == PW2_VCO1 && (idx == P_PW2 || idx == P_PWM2)) {
        own_set(P_PWM2, PW2_MAN + (jp_p[P_PWMSRC] > PWM_ENV3 ? PWM_MAN : jp_p[P_PWMSRC]), idx);
        own_set(P_PW2, jp_p[P_PW], idx);
    }
    if (!jp_p[P_A3] && idx >= P_A3 && idx <= P_R3) {
        for (i = P_D3; i <= P_R3; i++) own_set(i, jp_p[i - P_A3 + P_A1], idx);
        own_set(P_A3, jp_p[P_A1] ? jp_p[P_A1] : 1u, idx);
    }
}

static void knob(const jp_knob_t *k, uint32_t id, int32_t arg)
{
    static const uint8_t SWEEP[5] = {1, 2, 4, 6, 9};     /* 0..127: a full sweep in about one brisk turn */
    static const uint8_t FINE[5] = {1, 1, 2, 3, 5};      /* a pitch, a note, the tempo: gentler */
    static const uint8_t SLOTS[5] = {1, 1, 1, 3, 8};     /* a sound's number */
    uint32_t sp = turn_speed(id, arg);
    int32_t v = valget(k), t;
    if (k->kind == K_NONE) return;
    if (k->kind == K_ENUM || k->max <= 20u) t = v + arg;    /* steps: one a click, however fast */
    else if (k->kind == K_PATCH) t = v + arg * SLOTS[sp];
    else if (k->kind == K_PM || k->kind == K_NOTE || k->kind == K_BPM) t = v + arg * FINE[sp];
    else t = v + arg * SWEEP[sp];
    if (k->kind == K_PM && ((v < 64 && t > 64) || (v > 64 && t < 64))) t = 64;   /* stops at its middle */
    if (t < 0) t = 0;
    if (t > (int32_t)knob_max(k)) t = knob_max(k);
    if (len_knob(k) && (t == (int32_t)JP_STEPS) != (v == (int32_t)JP_STEPS)) {     /* past 16: the sound's phrase; back: one's own, as long as it was */
        seq_choose(t == (int32_t)JP_STEPS ? SQ_SOUND : SQ_MINE);
        settings_due = H->ms() + 2000u;
        return;
    }
    if (env_knob(k)) {                          /* (P_VCFENV first: its CC turns ENV-3 off) */
        if (jp_p[P_VCFENV] != (t < 3 ? t : 0)) own_set(P_VCFENV, t < 3 ? (uint32_t)t : 0u, NP);
        if (jp_p[P_VCFE3] != (t == 3)) own_set(P_VCFE3, t == 3, NP);
        return;
    }
    if (!k->glob && k->idx == P_A3 && !jp_p[P_A3] && arg < 0) return;     /* =ENV-1 is furthest to the left */
    if (!k->glob && t != v) own_first(k->idx);
    valset(k, t);
    if (!k->glob && k->max && t != v) val_send(k);
}

static void val_text(const jp_knob_t *k, uint8_t v, char *b);
static void cutoff_say(void)                    /* ALGORITHM turned: its value on the bottom line, on every page but VCF's own */
{
    static char b[24] = "FILTER CUTOFF ";
    if (page == PG_VCF) return;
    val_text(&PAGES[PG_VCF].k[0], jp_p[P_CUTOFF], b + 14);
    say(b, 1200);
}

static void ui(uint32_t ev, int32_t arg)
{
    uint32_t id = HB_EV_ID(ev), k;
    touched = H->ms();
    switch (HB_EV_KIND(ev)) {
    case HB_EV_ENC:
        if (id >= HB_ENC_KNOB1 && id <= HB_ENC_KNOB4) { hot = (uint8_t)(id - HB_ENC_KNOB1); hot_page = page; hot_ms = touched; knob(&PAGES[page].k[hot], id, arg); }
        else if (id == HB_ENC_SELECT) page_go((uint32_t)((int32_t)page + NPAGES * 4 + arg));
        else if (id == HB_ENC_ALGORITHM) { if (page == PG_VCF) { hot = 0; hot_page = page; hot_ms = touched; } knob(&PAGES[PG_VCF].k[0], id, arg); cutoff_say(); }
        else if (id == HB_ENC_PRESETS) {
            static const uint8_t FAR[5] = {1, 1, 1, 3, 8};     /* fast: further */
            int32_t step = arg * FAR[turn_speed(id, arg)];
            int32_t t = ((save_mode ? save_to : cur) + JP_PATCHES * 4 + step) % JP_PATCHES;
            if (save_mode) save_to = (uint8_t)t;
            else {
                patch_load((uint32_t)t);
                if (jp_seqlock && !lock_told) { lock_told = 1; say("SEQ LOCKED  HOLD PLAY: FREE", 3000); }
            }
        }
        break;
    case HB_EV_BTN_DOWN: button(id); break;
    case HB_EV_BTN_UP: if (id == HB_BTN_PLAY) play_up(); break;
    case HB_EV_KEY_DOWN:
        if (id < 27u && DRUM_PAGE && !jp_seq_rec) { drum_key(id); break; }
        if (id < 27u) {
            int32_t n = 41 + (int32_t)octave * 12 + (int32_t)id;   /* octave 2: F3 = 53 */
            uint8_t vel = arg > 0 ? (uint8_t)arg : 100u;
            if (n > 127) n = 127;
            key_note[id] = (uint8_t)n;
            if (jp_seq_rec) rec_write((uint8_t)n);
            key_push(KE_ON, (uint8_t)n, vel);
            H->midi_send(0x90u, (uint32_t)n, vel);
        }
        break;
    case HB_EV_KEY_UP:
        if (id < 27u && key_note[id]) {
            key_push(KE_OFF, key_note[id], 0);
            H->midi_send(0x80u, key_note[id], 0);
            key_note[id] = 0;
            for (k = 0; k < 27u && !key_note[k]; k++) {}
            if (k == 27u) { press_max = 0; key_push(KE_AFTER, 0, 0); }   /* all keys up: no pressure is left */
        }
        break;
    case HB_EV_KEY_PRESSURE: {                  /* aftertouch: a hard press, a gentle vibrato of its own */
        uint8_t m = (uint8_t)(arg > 127 ? 127 : arg < 0 ? 0 : arg);
        press_max = m;
        key_push(KE_AFTER, m, 0);
        break;
    }
    default: break;
    }
}

/* ------------------------------------------------------------------------------------------------ MIDI */
static void midi(uint32_t st, uint32_t d1, uint32_t d2)
{
    if (st >= 0xF8u) {                          /* MIDI clock and transport: follow them. HB_F_MIDI_RT: these come in the
                                                 * audio interrupt, just before render(), so straight to the engine; the
                                                 * panel's lights wait for draw() */
        switch (st) {
        case 0xF8u: clk_ms = H->ms(); if (!jp_ext) ext_n = 0; jp_ext = 1; ext_pending++; break;
        case 0xFAu: clk_ms = H->ms(); if (!jp_ext) ext_n = 0; jp_ext = 1; ext_wait = 1; ext_pending = 0; jp_seq_play = 1; leds_due = 1; break;
        case 0xFBu: jp_seq_play = 1; leds_due = 1; break;
        case 0xFCu: jp_seq_play = 0; leds_due = 1; break;
        default: break;
        }
        return;
    }
    if ((st & 0xF0u) == 0x90u && d2) touched = H->ms();
    if ((st & 15u) == 9u && (st & 0xF0u) == 0x90u) {   /* channel 10: the drums, General MIDI's notes */
        static const int8_t GM[24] = {DR_BD, DR_BD, DR_RS, DR_SD, DR_CP, DR_SD, DR_LT, DR_CH, DR_LT, DR_CH, DR_LT,
                                      DR_OH, DR_LT, DR_LT, -1, DR_LT, -1, -1, -1, -1, -1, DR_CB, -1, -1};   /* 35.. */
        if (d2 && d1 >= 35u && d1 < 59u && GM[d1 - 35u] >= 0) key_push(KE_DRUM, (uint8_t)GM[d1 - 35u], (uint8_t)d2);
        return;
    }
    switch (st & 0xF0u) {
    case 0x90u: key_push(d2 ? KE_ON : KE_OFF, (uint8_t)d1, (uint8_t)d2); break;
    case 0x80u: key_push(KE_OFF, (uint8_t)d1, 0); break;
    case 0xE0u: key_push(KE_BEND, (uint8_t)d2, (uint8_t)d1); break;
    case 0xC0u: patch_load(d1 + (uint32_t)pc_bank * LIB_BANK); break;
    case 0xD0u: key_push(KE_AFTER, (uint8_t)d1, 0); break;
    case 0xB0u:
        switch (d1) {
        case 1: cc1 = (uint8_t)d2; key_push(KE_WHEEL, (uint8_t)d2, 0); break;
        case 0: case 32: pc_bank = (uint8_t)(d2 ? 1u : 0u); break;   /* bank select: 0 = 1..128, 1 = 129..256 */
        case 64: key_push(KE_SUSTAIN, d2 >= 64u ? 1u : 0u, 0); break;
        case 120: case 123: key_push(KE_PANIC, 0, 0); break;
        case CC_ED: ed_in(d2); break;
        default: cc_in(d1, d2); break;
        }
        break;
    default: break;
    }
}
static void note(uint32_t ch, uint32_t key, uint32_t vel) { midi(0x90u | (ch & 15u), key, vel); }
static void cc(uint32_t ch, uint32_t num, uint32_t val) { midi(0xB0u | (ch & 15u), num, val); }

/* ------------------------------------------------------------------------------------------------ audio */
static uint8_t two_cores;
static void c1_job(uint32_t n) { voices_core(1, n); }

static void render(int32_t *out, uint32_t n)
{
    uint32_t t0 = H->ticks();
    while (n >= JP_SUB) {
        uint32_t m = n > JP_MAXN ? JP_MAXN : n & ~(JP_SUB - 1u), busy, took = 0;
        eng_prologue(m);
        if (two_cores) took = (uint32_t)H->c1_run(c1_job, m);
        voices_core(0, m);
        if (took) { if (H->c1_wait() != 0) voices_core(1, m); }
        else voices_core(1, m);
        jp_cores = (uint8_t)(took ? 2u : 1u);
        eng_out(out, m, 1);
        busy = (H->ticks() - t0) * 256u / (m * 544u);
        eng_load(busy, m);
        out += 2u * m;
        n -= m;
        t0 = H->ticks();
    }
}

/* ------------------------------------------------------------------------------------------------ the screen */
static const uint16_t SEC[6] = {HB_RGB(214, 56, 40), HB_RGB(236, 124, 34), HB_RGB(240, 200, 48),
                                HB_RGB(228, 224, 212), HB_RGB(84, 140, 210), HB_RGB(150, 150, 150)};
/* four colours of four steps, as the panel of its stand has its sixteen */
static const uint16_t STEP4[4] = {HB_RGB(218, 56, 44), HB_RGB(240, 178, 44), HB_RGB(40, 150, 84), HB_RGB(44, 104, 204)};
#define C_BG     HB_RGB(0, 0, 0)
#define C_PANEL  HB_RGB(30, 30, 34)
#define C_LINE   HB_RGB(70, 70, 76)
#define C_TEXT   HB_RGB(210, 210, 200)
#define C_DIM    HB_RGB(90, 90, 96)
#define C_AMBER  HB_RGB(255, 172, 48)
#define C_LED    HB_RGB(255, 44, 30)
#define C_LEDOFF HB_RGB(52, 10, 8)
#define C_WIN    HB_RGB(18, 4, 4)

static char *put(char *b, const char *s) { while (*s) *b++ = *s++; *b = 0; return b; }
static char *put_u(char *b, uint32_t v)
{
    char t[12];
    uint32_t i = 0;
    do { t[i++] = (char)('0' + v % 10u); v /= 10u; } while (v && i < 11u);
    while (i) *b++ = t[--i];
    *b = 0;
    return b;
}
static char *put_note(char *b, uint32_t v)      /* C0 = 12 */
{
    static const char *const NN[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
    b = put(b, NN[v % 12u]);
    return v >= 12u ? put_u(b, v / 12u - 1u) : b;
}

static void val_text(const jp_knob_t *k, uint8_t v, char *b)
{
    if (k->idx == P_A3 && !k->glob && !jp_p[P_A3]) { put(b, "=ENV-1"); return; }
    switch (k->kind) {
    case K_ENUM: put(b, k->names[v > knob_max(k) ? knob_max(k) : v]); break;
    case K_BPM:
        if (jp_ext) { b = put(b, "EXT "); put_u(b, (uint32_t)(jp_ext_bpm + 0.5f)); }   /* MIDI clock's tempo */
        else { b = put_u(b, 40u + v); put(b, " BPM"); }
        break;
    case K_INT1: if (len_knob(k) && v >= JP_STEPS) put(b, "SOUND"); else put_u(b, v + 1u); break;
    case K_INT0: put_u(b, v); break;
    case K_PATCH: put_u(b, v + 1u); break;
    case K_NOTE: put_note(b, v); break;
    case K_VDEPTH: {                            /* what VOICE DEPTH does in this KEY ASSIGN mode */
        uint32_t m = as_base(jp_p[P_ASSIGN]);
        if (m == AS_CHORD) { put(b, N_CHORD[(uint32_t)v * 14u / 128u]); break; }
        if (m == AS_UNISON) { b = put_u(b, ((uint32_t)v * 50u + 63u) / 127u); put(b, " CENT"); break; }
        if (!v) { put(b, "OFF"); break; }
        b = put(b, m == AS_SOLO ? (v > 63u ? "SUB2 " : "SUB ") : "DUO ");
        put_u(b, ((uint32_t)v * 9u + 63u) / 127u + 1u);
        break;
    }
    case K_OCT: put(b, v == 0u ? "-2" : v == 1u ? "-1" : v == 2u ? "0" : "+1"); break;
    case K_PM: {
        int32_t d = (int32_t)v - 64;
        if (d > 0) *b++ = '+'; else if (d < 0) { *b++ = '-'; d = -d; }
        put_u(b, (uint32_t)d);
        break;
    }
    case K_NONE: b[0] = 0; break;
    default: {                                  /* 0.0 .. 10, as the sliders were marked */
        if (k->kind == K_AMT && !v) { put(b, "OFF"); break; }
        uint32_t t = ((uint32_t)v * 100u + 63u) / 127u;
        b = put_u(b, t / 10u);
        if (t < 100u) { *b++ = '.'; *b++ = (char)('0' + t % 10u); *b = 0; }
        break;
    }
    }
}

/* The battery. fm1-dock hands a module no reading, and the key scan owns the converter, so the scan takes it in one of
 * the MASTER knob's slots and the host's table ends with it: tools/battery.py puts both into the build. Averaged here
 * over some ten seconds more, as a chord on the speaker pulls it down for a moment. M-VAVE's V15 says
 * LOW BATTERY at 524 and not at 565 (in fm1-emu); the steps are the ones Felucca and dxsloop use. While it charges the reading is the charger's: more than the battery holds. */
#define BATT_MS 500u
#define BATT_HYST 3                             /* a step back up needs this much more, so that it does not flicker */
static const int16_t BATT_T[3] = {531, 561, 591};       /* from here: 1, 2, 3 bars */
static int32_t batt_avg = -1;                   /* x 16; -1: no reading (not an FM-1, or a browser) */
static uint32_t batt_ms, batt_said;
static uint8_t batt_lvl;                        /* 0 (low) .. 3 bars */
#if defined(__PI32V2__)
static int32_t batt_read(void)                  /* 0..1023 x 16, -1: none */
{
    const uint32_t *x = (const uint32_t *)(const void *)(&H->sound_name + 1);   /* after fm1-dock's own table */
    if (!HB_HOST_HAS(H, sound_name) || H->size < (uint32_t)((const uint8_t *)(x + 2) - (const uint8_t *)H)) return -1;
    return x[0] == 0x42415454u ? ((int32_t (*)(void))x[1])() : -1;   /* the tag, then the reading */
}
#elif defined(JP_BATT_FAKE)
static int32_t batt_fake = -1;                  /* the tests' */
static int32_t batt_read(void) { return batt_fake < 0 ? -1 : batt_fake * 16; }
#else
static int32_t batt_read(void) { return -1; }
#endif
static void batt_poll(uint32_t now)
{
    int32_t v, r;
    if (batt_ms && now - batt_ms < BATT_MS) return;
    batt_ms = now | 1u;
    if ((v = batt_read()) <= 0) return;         /* nothing on the pin: no symbol, no warning */
    if (batt_avg < 0) {
        batt_avg = v;
        for (batt_lvl = 0; batt_lvl < 3u && v >= BATT_T[batt_lvl] * 16; batt_lvl++) ;
    } else batt_avg += (v - batt_avg) / 20 + (v > batt_avg ? 1 : v < batt_avg ? -1 : 0);
    r = (batt_avg + 8) / 16;
    while (batt_lvl < 3u && r >= BATT_T[batt_lvl] + BATT_HYST) batt_lvl++;
    while (batt_lvl && r < BATT_T[batt_lvl - 1u]) batt_lvl--;
    if (batt_lvl) batt_said = 0;
    else if (!batt_said || now - batt_said > 60000u) { batt_said = now | 1u; say("LOW BATTERY: CHARGE IT", 4000); }
}
static void draw_batt(void)
{
    uint32_t i;
    uint16_t o = batt_lvl ? C_DIM : C_LED;      /* empty: the outline red */
    if (batt_avg < 0) return;
    D_fill(212, 5, 19, 10, o);
    D_fill(213, 6, 17, 8, C_WIN);
    D_fill(231, 8, 2, 4, o);
    for (i = 0; i < batt_lvl; i++) D_fill(215 + (int32_t)i * 5, 7, 3, 6, batt_lvl == 1u ? C_AMBER : C_TEXT);
}

static uint32_t sh_patch = ~0u, sh_page = ~0u, sh_vals = ~0u, sh_status = ~0u, sh_bottom = ~0u, sh_pic = ~0u, pic_ms;

#include "jp_pics.h"

/* rows 0..37 the sound, 39..60 the page, 63..142 its picture (jp_pics.h), 146..211 the knobs, 212..239 the bottom line */
#define C_SOFT HB_RGB(150, 150, 150)
static int32_t chip(int32_t x, const char *s)   /* something that is on, right to left */
{
    int32_t w = H->text_w(0, s);
    D_cv_rect(x - w - 6, 20, w + 6, 16, C_LED);
    D_cv_text(x - w - 3, 20, 0, s, C_BG);
    return x - w - 8;
}
/* a red digit of seven segments, 15 x 28, the dark ones seen too (0..9, 10: all dark, 11: a dash) */
static void seg_digit(int32_t x, int32_t y, uint32_t d)
{
    static const uint8_t SEG[12] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F, 0, 0x40},   /* gfedcba */
                         AT[7][4] = {{3, 0, 9, 3}, {12, 2, 3, 11}, {12, 15, 3, 11}, {3, 25, 9, 3}, {0, 15, 3, 11}, {0, 2, 3, 11}, {3, 13, 9, 3}};
    uint32_t i;
    for (i = 0; i < 7u; i++) D_cv_rect(x + AT[i][0], y + AT[i][1], AT[i][2], AT[i][3], SEG[d] >> i & 1u ? C_LED : C_LEDOFF);
}
static void draw_patch(void)
{
    char b[24], *e;
    uint32_t dash = ed_new && !save_mode, no = (save_mode ? save_to : cur) + 1u, j;     /* a sound from the editor, in no slot yet: --- */
    const char *from = save_mode ? lib[save_to].name : name_now();
    int32_t x = 234;
    D_cv_begin(240, 38, C_WIN);
    seg_digit(5, 5, dash ? 11u : no >= 100u ? no / 100u : 10u);     /* 1..256, the leading zeros dark */
    seg_digit(23, 5, dash ? 11u : no >= 10u ? no / 10u % 10u : 10u);
    seg_digit(41, 5, dash ? 11u : no % 10u);
    if (edited && !save_mode) D_cv_rect(59, 30, 3, 3, C_LED);   /* the edit dot */
    for (j = 0; j < JP_NAME; j++) b[j] = from[j];   /* (a 12-letter name has no 0 after it) */
    b[JP_NAME] = 0;
    if (save_mode) {                            /* what would be written over */
        uint32_t fr = slot_free(save_to);
        D_cv_text(68, 2, 0, fr ? "SAVE TO" : "SAVE OVER", C_LED);
        D_cv_text(68, 20, 0, fr ? "EMPTY" : b, C_AMBER);
    } else {
        D_cv_text(68, 2, 0, b, C_AMBER);
        if (jp_g[G_KEYMODE] == KM_SPLIT || jp_g[G_KEYMODE] == KM_DUAL) {    /* the LOWER patch beside */
            e = put(b, jp_g[G_KEYMODE] == KM_SPLIT ? "SPLIT " : "DUAL ");
            put_u(e, (uint32_t)jp_g[G_LOWER] + 1u);
        } else put(b, N_AS[jp_p[P_ASSIGN] <= AS_SOLO_TR ? jp_p[P_ASSIGN] : 0u]);
        D_cv_text(68, 20, 0, b, C_SOFT);
        if (jp_seq_rec) x = chip(x, jp_seq_rec == 1 ? "REC 1" : "REC 2");
        if (jp_seqlock) { e = put(b, "SEQ "); if (lock_no) put_u(e, lock_no); else put(e, "---"); }     /* whose sound it keeps */
        if (jp_seq_play) x = chip(x, jp_seqlock ? b : "SEQ");
        if (jp_arp_on && x >= 148) chip(x, "ARP");     /* (no room beside REC and a locked SEQ) */
    }
    H->cv_blit(0, 0);
    draw_batt();
}

static void draw_page(void)
{
    const jp_page_t *pg = &PAGES[page];
    uint16_t c = SEC[pg->color];
    uint32_t at, i;
    const jp_row_t *r = row_of(page, &at);
    int32_t x = 232 - (int32_t)r->n * 11;
    D_cv_begin(240, 22, c);
    D_cv_text(8, 3, 0, pg->title, C_BG);
    D_cv_text(9, 3, 0, pg->title, C_BG);        /* (bold) */
    for (i = 0; i < r->n; i++) {                /* the button's pages, this one filled */
        D_cv_rect(x + (int32_t)i * 11 + 1, 7, 9, 9, C_BG);
        if (i != at) D_cv_rect(x + (int32_t)i * 11 + 2, 8, 7, 7, c);
    }
    D_cv_text(x - 5 - H->text_w(0, r->name), 3, 0, r->name, C_BG);
    H->cv_blit(0, 39);
}

static void draw_knobs(uint32_t lit)            /* lit: the knob turned just now, or 4 and more */
{
    const jp_page_t *pg = &PAGES[page];
    uint16_t c = SEC[pg->color];
    uint32_t i, j;
    D_cv_begin(240, 66, C_BG);
    for (i = 0; i < 4u; i++) {
        const jp_knob_t *k = &pg->k[i];
        int32_t x = (int32_t)i * 60, at;
        uint8_t v = valget(k);
        char b[16];
        uint32_t big;
        if (k->kind == K_NONE) continue;
        D_cv_rect(x + 2, 0, 56, 65, i == lit ? HB_RGB(48, 48, 56) : HB_RGB(17, 17, 20));
        D_cv_text(x + 30 - H->text_w(0, k->label) / 2, 3, 0, k->label, i == lit ? HB_RGB(255, 255, 255) : C_SOFT);
        val_text(k, v, b);
        big = H->text_w(1, b) <= 54;
        D_cv_text(x + 30 - H->text_w(big, b) / 2, big ? 18 : 26, big, b, C_AMBER);
        if (k->kind == K_ENUM) {                /* a lamp for each choice */
            int32_t n = knob_max(k) + 1, d = 50 / n > 14 ? 14 : 50 / n;
            for (j = 0; j < (uint32_t)n; j++) D_cv_rect(x + 30 - d * n / 2 + (int32_t)j * d + 1, 55, d - 2, 5, j == v ? C_LED : C_LEDOFF);
            continue;
        }
        at = x + 6 + (int32_t)v * 46 / (len_knob(k) ? JP_STEPS : k->max);  /* a thin bar: from the left, or from its middle */
        D_cv_rect(x + 6, 56, 48, 3, HB_RGB(52, 52, 58));
        if (k->kind == K_PM) D_cv_rect(at < x + 29 ? at : x + 29, 56, (at < x + 29 ? x + 29 - at : at - x - 29) + 1, 3, c);
        else D_cv_rect(x + 6, 56, at - x - 6, 3, c);
        D_cv_rect(at, 53, 3, 9, C_TEXT);
    }
    H->cv_blit(0, 146);
}

static void draw_bottom(void)
{
    char b[40], *e;
    const char *m = msg && H->ms() < msg_until ? msg : save_mode ? "PRESETS: WHERE  SAVE: YES" : 0;
    D_cv_begin(240, 28, C_BG);
    if (m) D_cv_text(120 - H->text_w(0, m) / 2, 7, 0, m, C_AMBER);
    else {
        e = put(b, "OCT ");
        if (octave > 2u) { e = put(e, "+"); put_u(e, octave - 2u); } else { if (octave < 2u) e = put(e, "-"); put_u(e, 2u - octave); }
        D_cv_text(8, 7, 0, b, C_DIM);
        e = put(b, "VOICES "); e = put_u(e, jp_active); e = put(e, "/"); put_u(e, jp_nv_now);
        D_cv_text(232 - H->text_w(0, b), 7, 0, b, C_DIM);
    }
    H->cv_blit(0, 212);
}

static uint32_t vals_sig(void)
{
    const jp_page_t *pg = &PAGES[page];
    return ((uint32_t)valget(&pg->k[0]) | (uint32_t)valget(&pg->k[1]) << 8 | (uint32_t)valget(&pg->k[2]) << 16
            | (uint32_t)valget(&pg->k[3]) << 24) ^ (jp_ext ? 0x5A000000u ^ (uint32_t)(jp_ext_bpm + 0.5f) * 2654435761u : 0u);
}

#ifdef JP_SPLASH
#define SPLASH_MS 2200u
static uint32_t splash_at, splash_touched;      /* the picture stays SPLASH_MS, or till a hand is on the FM-1 */
static uint8_t splash_on;                       /* 1: to be drawn, 2: shown */
static void splash_draw(void)
{
    uint32_t at, x, y;                          /* in bands of 80 rows: the host's canvas holds 96 */
    dim_q = ((uint32_t)(jp_g[G_SCREEN] & 7u) + 1u) * 32u;   /* LIGHTS > SCREEN, as the pages */
    for (at = 0; at < 240u; at += 80u) {
        D_cv_begin(240, 80, C_BG);
        for (y = 0; y < 80u; y++) for (x = 0; x < 240u; x++) D_cv_pixel((int32_t)x, (int32_t)y, SPLASH_PAL[SPLASH[(at + y) * 240u + x]]);
        H->cv_blit(0, (int32_t)at);
    }
}
#endif

#define PIC_MS 40u
static void draw(uint32_t full)
{
    static uint8_t batt_shown;
#ifdef JP_SPLASH
    if (splash_on) {
        if (H->ms() - splash_at < SPLASH_MS && touched == splash_touched) {
            if (full || splash_on == 1u) { splash_draw(); leds(); splash_on = 2; }
            return;
        }
        splash_on = 0; full = 1;
    }
#endif
    static uint8_t btnlt_shown = 0xFFu;
    static const uint32_t DIM_MS[4] = {0u, 60000u, 300000u, 900000u};
    uint32_t sig, now = H->ms(), j, q = ((uint32_t)(jp_g[G_SCREEN] & 7u) + 1u) * 32u;
    if (leds_due) { leds_due = 0; leds(); }
    batt_poll(now);
    ed_poll(now);
    if (jp_ext && (int32_t)(now - clk_ms) > 500) jp_ext = 0;   /* the clock stopped coming: TEMPO again */
    if (jp_g[G_DIM] & 3u && now - touched > DIM_MS[jp_g[G_DIM] & 3u] && q > 32u) q = 32u;   /* idle: the lowest */
    if (q != dim_q) { dim_q = q; full = 1; }    /* every colour changes: all of it again */
    if (jp_g[G_BTNLT] != btnlt_shown) { btnlt_shown = jp_g[G_BTNLT]; leds(); }
    lock_poll(now);
    j = batt_avg < 0 ? 0u : batt_lvl + 1u;
    if (!full && j != batt_shown) draw_batt();
    batt_shown = (uint8_t)j;
    if (full) {
        D_fill(0, 0, 240, 240, C_BG);
        sh_patch = sh_page = sh_vals = sh_status = sh_bottom = ~0u; pic_ms = now - 1000u;
        key_leds_shown = key_glow_shown = 0xFFFFFFFFu;
    }
    sig = (save_mode ? 0x100u + save_to : cur) | (uint32_t)edited << 9 | (uint32_t)jp_arp_on << 10
        | (uint32_t)jp_seq_play << 11 | (uint32_t)(jp_seq_rec ? 1u : 0u) << 12 | (uint32_t)(jp_p[P_ASSIGN] & 7u) << 13
        | (uint32_t)(jp_g[G_KEYMODE] & 3u) << 16 | (uint32_t)jp_g[G_LOWER] << 18
        | (ed_named ? 1u + ed_seq % 63u : 0u) << 26;
    if (jp_seqlock) sig = mix(sig, lock_no + 1u);
    if (sig != sh_patch) { sh_patch = sig; draw_patch(); leds(); }
    if (page != sh_page) { sh_page = page; sh_vals = ~0u; pic_ms = now - 1000u; draw_page(); leds(); }
    j = hot < 4u && hot_page == page && now - hot_ms < 1500u ? hot : 4u;
    sig = mix(vals_sig(), j);
    if (sig != sh_vals) { sh_vals = sig; draw_knobs(j); }
    if (full || now - pic_ms >= PIC_MS) {       /* the picture, not oftener than this: a knob that is spun does not wait for it */
        uint32_t pg = jp_seq_rec ? (uint32_t)PG_SEQ : page;     /* (while recording: the steps, on every page) */
        sig = pic_sig(pg);
        if (full || sig != sh_pic) { sh_pic = sig; pic_ms = now; pic_draw(pg); }
    }
    sig = (uint32_t)jp_active | (uint32_t)jp_nv_now << 5 | (uint32_t)octave << 10 | (uint32_t)save_mode << 13 | (msg && now < msg_until ? 1u << 14 : 0u);
    if (msg && now < msg_until) for (j = 0; msg[j]; j++) sig = mix(sig, (uint32_t)(uint8_t)msg[j]);
    if (sig != sh_bottom) { sh_bottom = sig; draw_bottom(); }
    key_leds();
    if (settings_due && (int32_t)(now - settings_due) >= 0 && quiet(now)) { settings_due = 0; settings_save(); }
}

/* ------------------------------------------------------------------------------------------------ start */
static void defaults(void)
{
    static const uint8_t G0[NG] = {AR_UP, 0, 80, 0, 15, 70, 0, 0, VO_AUTO, 64, 1, 60, 0, PM_BOTH, 100, 80, DR_BD,
                                   KM_WHOLE, JP_LOWER0, 60, 1, 7, 2, 2, 0, RV_HALL, 80, 80, 0, 1, 6, 70, DL_PONG};
    uint32_t i;
    for (i = 0; i < NG; i++) jp_g[i] = G0[i];
    for (i = 0; i < JP_STEPS; i++) { jp_seq[i] = SEQ0[i]; jp_seq2[i] = SEQ_REST; }
    drums_defaults();
}

static void user_patch(jp_patch_t *d, uint32_t i)   /* an empty slot: INIT, named USER and its number */
{
    uint32_t j;
    *d = INIT_PATCH;
    for (j = 0; j < JP_NAME; j++) d->name[j] = 0;
    put_u(put(d->name, "USER "), i + 1u);
}

static int slot_free(uint32_t i)                /* 1: slot i is an untouched USER patch */
{
    jp_patch_t d;
    uint32_t k;
    user_patch(&d, i);
    for (k = 0; k < NS; k++) if (lib[i].p[k] != d.p[k]) return 0;
    for (k = 0; k < NX; k++) if (libx[i][k] != NEW0[k]) return 0;
    for (k = 0; k < JP_NAME; k++) if (lib[i].name[k] != d.name[k]) return 0;
    return 1;
}

static int patch_eq(const jp_patch_t *a, const jp_patch_t *b)
{
    const uint8_t *x = (const uint8_t *)a, *y = (const uint8_t *)b;
    uint32_t k;
    for (k = 0; k < sizeof *a; k++) if (x[k] != y[k]) return 0;
    return 1;
}

/* There are two lists of factory sounds. An FM-1 that has no sounds saved has the new one, LIST (from 1.2). One that had some saved before keeps the
 * old one, FACTORY's first 85 in their order, with what has come since in slots still free: nothing of it may move. Which one it is, the banks alone say:
 * none, the new; bank 1 alone, the old (a first SAVE with the new list writes bank 0 too: lib_save); else the one that bank 0 has most of (list_is_new). */
static uint8_t list_new;
static uint32_t list_slot(uint32_t k, uint32_t none)    /* where the new list has what the old one has in slot k; none: where it has not */
{
    uint32_t i;
    for (i = 0; i < JP_LIST; i++) if (LIST[i] == k) return i;
    return none;
}

/* what slot i has from P_PW2 on when no record in the store says it: the factory's own, for an untouched factory sound that has some, in
 * the slot that the one or the other order has it in */
static const uint8_t *plain_x(uint32_t i, const jp_patch_t *q)
{
    if (i >= JP_LIST_1_1 && i < JP_FACTORY && patch_eq(q, &FACTORY[i])) return FACTORY_X[i - JP_LIST_1_1];
    return i < JP_LIST && LIST[i] >= JP_LIST_1_1 && patch_eq(q, &FACTORY[LIST[i]]) ? FACTORY_X[LIST[i] - JP_LIST_1_1] : NEW0;
}

/* the library in flash: bank 0 (the module's first bank) 1..128, bank 1 129..256; a save writes only its bank */
static uint8_t lib_old;                         /* the library came from an older version's banks: a save writes both */
static uint8_t lib_have;                        /* bit 0, 1: bank 0, 1 is in the flash */
static int bank_write(uint32_t b)               /* 1: saved */
{
    uint32_t j;
    libbank.n.magic = LIB_MAGIC;
    for (j = 0; j < LIB_BANK; j++) libbank.n.p[j] = lib[b * LIB_BANK + j];
    if (b == 0u) return HB_HOST_HAS(H, bank_save) && H->bank_save(&libbank.n, sizeof libbank.n) == 0;
    return HB_HOST_HAS(H, bank_save_n) && H->bank_save_n(1u, &libbank.n, sizeof libbank.n) >= 0;
}
static int lib_save(uint32_t b)                 /* the bank asked for last: until it is written its slots are as they were */
{
    if (lib_old && !bank_write(b ^ 1u)) return 0;
    if (b && list_new && !(lib_have & 1u)) {    /* the first SAVE, above 128: bank 1 alone would mean the old order. Bank 0 first: a cut in between changes nothing */
        if (!bank_write(0)) return 0;
        lib_have |= 1u;
    }
    if (!bank_write(b)) return 0;
    lib_have |= (uint8_t)(lib_old ? 3u : 1u << b);
    lib_old = 0;
    return 1;
}
static int bank_read(uint32_t b, void *p, uint32_t n)   /* 1: bank b held exactly n bytes */
{
    if (b == 0u) return HB_HOST_HAS(H, bank_load) && H->bank_load(p, n) == 0;
    return HB_HOST_HAS(H, bank_load_n) && H->bank_load_n(b, p, n) == (int)n;
}
static uint32_t sound_hash(const uint8_t *v, const uint8_t *name)   /* as jp_oldlib.h has them */
{
    uint32_t k, h = 2166136261u;
    for (k = 0; k < NP_PREV; k++) h = (h ^ v[k]) * 16777619u;
    for (k = 0; k < JP_NAME; k++) h = (h ^ name[k]) * 16777619u;
    return (h ^ h >> 16) & 0xFFFFu;
}
/* an older version's slot i (61 bytes, or 60 from before REVERB AMOUNT: rev < 0): its factory sounds, untouched, give
 * way to the new list; the user's own stay in their slots, or move to the first free one where the list now is (none left: in the place of
 * the last of the sounds that are new since 1.1, which nobody has had yet) */
static void old_slot(uint32_t i, const uint8_t *v, int32_t rev, const uint8_t *name)
{
    uint32_t k, h = sound_hash(v, name), to = i;
    if (i < OLD_FACTORY && h == OLD_HASH[i] && (rev < 0 || rev == OLD_REV[i])) return;
    if (i < JP_LIST_1_1) for (to = JP_FACTORY; to < JP_PATCHES && !slot_free(to); to++) { }
    if (to >= JP_PATCHES) for (to = JP_FACTORY - 1u; to >= JP_LIST_1_1 && !slot_free(to) && !patch_eq(&lib[to], &FACTORY[to]); to--) { }
    if (to != i && to < JP_LIST_1_1) return;
    for (k = 0; k < NP_PREV; k++) lib[to].p[k] = v[k];
    for (k = 0; k < NX; k++) libx[to][k] = NEW0[k];
    lib[to].p[P_REVSEND] = (uint8_t)(rev < 0 ? 0 : rev);
    lib[to].p[P_DLYSEND] = 0;
    for (k = 0; k < JP_NAME; k++) lib[to].name[k] = (char)name[k];
}
/* a bank from just before DELAY: the same list, so every slot stays; a factory sound as it was takes its delay from
 * the list, everything else has none */
static void slot_80(uint32_t i, const uint8_t *v)
{
    uint32_t k, same = i < JP_LIST_1_1 && v[P_REVSEND] == FACTORY[i].p[P_REVSEND] && sound_hash(v, v + NP_RV) == BEFORE_VEL[i];
    for (k = 0; k < NP_RV; k++) lib[i].p[k] = v[k];
    lib[i].p[P_DLYSEND] = same ? FACTORY[i].p[P_DLYSEND] : 0u;
    for (k = 0; k < JP_NAME; k++) lib[i].name[k] = (char)v[NP_RV + k];
}
/* what a sound that an older version saved in slot j has become since; 1: something else. Not for a sound with a record in the store */
static int old_rules(uint32_t j, jp_patch_t *q)
{
    const jp_patch_t was = *q;
    uint32_t k;
    if (list_new) return 0;                     /* (no older version has written these) */
    for (k = 0; k < sizeof FIXED / sizeof FIXED[0]; k++)     /* a factory sound saved as it first was: the corrected one */
        if (FIXED[k].slot == j && sound_hash(q->p, (const uint8_t *)q->name) == FIXED[k].hash) *q = FACTORY[j];
    if (j < JP_LIST_1_1 && sound_hash(q->p, (const uint8_t *)q->name) == BEFORE_VEL[j]) {   /* and one from before the VELOCITY was */
        uint8_t rv = q->p[P_REVSEND], dl = q->p[P_DLYSEND];                                /* raised; its reverb and delay stay */
        *q = FACTORY[j];
        q->p[P_REVSEND] = rv; q->p[P_DLYSEND] = dl;
    }
    for (k = 0; k < sizeof BEFORE_UNI / sizeof BEFORE_UNI[0]; k++)       /* one changed since 1.0: its new level and key mode */
        if (BEFORE_UNI[k].slot == j && sound_hash(q->p, (const uint8_t *)q->name) == BEFORE_UNI[k].hash) {
            q->p[P_LEVEL] = FACTORY[j].p[P_LEVEL]; q->p[P_ASSIGN] = FACTORY[j].p[P_ASSIGN];
        }
    if ((j == 81u || j == 82u) && sound_hash(q->p, (const uint8_t *)q->name) == (j == 81u ? 0x6F2Au : 0xB53Du))
        user_patch(q, j);                       /* test builds before 1.0.3 had two more: free again, unless changed */
    if (j >= JP_LIST_1_0 && j < JP_FACTORY) {   /* a library saved before the list grew: the new sounds, in slots still free */
        jp_patch_t d;
        user_patch(&d, j);
        if (patch_eq(q, &d)) *q = FACTORY[j];
    }
    return !patch_eq(q, &was);
}

/* The store: the values from P_PW2 on, for all slots. The banks 0 and 1 stay as every version since 1.0 reads them. Each record has a
 * check of the sound that it belongs to, so that one of a sound that 1.0.3 has written over since says nothing. Two copies take turns:
 * the one that is written over is never the one in use. */
static uint8_t st_have, st_next, st_at;         /* bit 0, 1: the copies in the flash; the one to write next; the one written last */
static uint32_t st_n;                           /* the number of the one in use: the higher is the newer */
static uint32_t sound_check(uint32_t i)         /* 1..65535 */
{
    const uint8_t *b = (const uint8_t *)&lib[i];
    uint32_t k, h = 2166136261u;
    for (k = 0; k < sizeof lib[i]; k++) h = (h ^ b[k]) * 16777619u;
    h = (h ^ h >> 16) & 0xFFFFu;
    return h ? h : 1u;
}
static int store_read(uint32_t c) { return bank_read(2u + c, &libbank.x, sizeof libbank.x) && libbank.x.magic == ST_MAGIC; }
static void store_load(void)
{
    uint32_t n[2] = {0, 0}, c, k, i, j, newer, only_new = 0, only_old = 0;
    st_have = st_next = 0; st_n = 0;
    for (c = 0; c < 2u; c++) if (store_read(c)) { st_have |= (uint8_t)(1u << c); n[c] = libbank.x.n; }
    if (!st_have) return;
    newer = st_have == 3u ? (int32_t)(n[1] - n[0]) > 0 : st_have == 2u;
    st_n = n[newer];
    st_next = (uint8_t)(newer ^ 1u);
    for (k = 0; k < 2u; k++) {                  /* the older first, the newer over it */
        c = k ? newer : newer ^ 1u;
        if (!(st_have >> c & 1u) || !store_read(c)) continue;
        for (i = 0; i < JP_PATCHES; i++) {
            const uint8_t *r = libbank.x.s[i].v;
            uint32_t ck = libbank.x.s[i].ck[0] | (uint32_t)libbank.x.s[i].ck[1] << 8;
            if (ck) libr[i] |= R_ANY;
            if (ck && ck == sound_check(i)) {
                if (!(libr[i] & R_FITS)) only_new = k;
                libr[i] |= R_FITS;
                for (j = 0; j < NX; j++) libx[i][j] = r[j] > 127u ? 127u : r[j];
            } else if (!ck) {                   /* never had anything new, says this one */
                libr[i] &= (uint8_t)~R_FITS;
                for (j = 0; j < NX; j++) libx[i][j] = NEW0[j];
            } else if (libr[i] & R_FITS) only_old = 1;   /* another sound's: the older copy is right */
        }
    }
    if (only_old && !only_new) st_next = (uint8_t)newer;    /* a SAVE was cut off after the store: that copy is the one to lose */
}
static int store_write(uint32_t second)         /* 1: a copy of all that libx has is kept. second: there is room for another copy */
{
    uint32_t i, j;
    st_at = (uint8_t)(st_next ^ (!(st_have >> st_next & 1u) && st_have && !second));      /* none: the only one is written over */
    libbank.x.magic = ST_MAGIC; libbank.x.n = st_n + 1u;
    for (i = 0; i < JP_PATCHES; i++) {
        uint32_t ck = libr[i] ? sound_check(i) : 0u;
        libbank.x.s[i].ck[0] = (uint8_t)ck; libbank.x.s[i].ck[1] = (uint8_t)(ck >> 8);
        for (j = 0; j < ST_VALS; j++) libbank.x.s[i].v[j] = !ck ? 0u : j < NX ? libx[i][j] : 0u;
    }
    if (!HB_HOST_HAS(H, bank_save_n) || H->bank_save_n(2u + st_at, &libbank.x, sizeof libbank.x) < 0) return 0;
    st_have |= (uint8_t)(1u << st_at);
    return 1;
}
static void store_done(void) { st_n++; st_next = (uint8_t)(st_at ^ 1u); }     /* the slot's bank is kept too: that copy is the one in use */

static void library_defaults(uint32_t anew);
static int name_eq(const char *a, const char *b) { uint32_t k; for (k = 0; k < JP_NAME; k++) if (a[k] != b[k]) return 0; return 1; }
static int list_is_new(void)                    /* by the names that bank 0 still has where the one and the other list have them */
{
    uint32_t i, b, old = 0, anew = 0;
    if (bank_read(0, &libbank.n, sizeof libbank.n) && libbank.n.magic == LIB_MAGIC) {
        for (i = 0; i < LIB_BANK; i++) {
            if (i < JP_LIST && name_eq(libbank.n.p[i].name, FACTORY[LIST[i]].name)) anew++;
            if (i < JP_LIST_1_2 && name_eq(libbank.n.p[i].name, FACTORY[i].name)) old++;
        }
        return anew > old;
    }
    for (b = 0; b < 2u; b++) {
        if (bank_read(b, &libbank.n, sizeof libbank.n) && libbank.n.magic == LIB_MAGIC) return 0;
        if (bank_read(b, &libbank.r, sizeof libbank.r) && (libbank.r.magic == LIB_MAGIC_80 || libbank.r.magic == LIB_MAGIC_171)) return 0;
        if (bank_read(b, &libbank.o, sizeof libbank.o) && libbank.o.magic == LIB_MAGIC_PREV) return 0;
    }
    return 1;
}
static void banks_load(void)                    /* the banks 0 and 1, of this or an older kind, just as they are; what they do not say is the factory's */
{
    uint32_t pass, b, j;
    lib_old = lib_have = 0;
    library_defaults((uint32_t)list_is_new());
    for (pass = 0; pass < 2u; pass++)            /* old banks: the slots after the list first, then those under it */
        for (b = 0; b < JP_PATCHES / LIB_BANK; b++) {
            int kind = 0;
            if (bank_read(b, &libbank.n, sizeof libbank.n) && libbank.n.magic == LIB_MAGIC) {
                lib_have |= (uint8_t)(1u << b);
                if (!pass) for (j = 0; j < LIB_BANK; j++) lib[b * LIB_BANK + j] = libbank.n.p[j];
                continue;
            }
            if (bank_read(b, &libbank.r, sizeof libbank.r))
                kind = libbank.r.magic == LIB_MAGIC_80 ? 3 : libbank.r.magic == LIB_MAGIC_171 ? 2 : 0;
            if (!kind && bank_read(b, &libbank.o, sizeof libbank.o) && libbank.o.magic == LIB_MAGIC_PREV) kind = 1;
            if (!kind) continue;
            lib_old = 1; lib_have |= (uint8_t)(1u << b);
            for (j = 0; j < LIB_BANK; j++) {
                uint32_t i = b * LIB_BANK + j;
                if (kind == 3) { if (!pass) slot_80(i, libbank.r.p[j]); continue; }
                if ((i < JP_LIST_1_1) != (pass == 1u)) continue;
                if (kind == 2) old_slot(i, libbank.r.p[j], libbank.r.p[j][P_REVSEND], &libbank.r.p[j][NP_RV]);
                else old_slot(i, libbank.o.p[j], -1, &libbank.o.p[j][NP_PREV]);
            }
        }
}
static void lib_load(void)
{
    uint32_t j, k;
    banks_load();
    store_load();
    for (j = 0; j < JP_PATCHES; j++) if (!(libr[j] & R_FITS)) {
        const uint8_t *x;
        old_rules(j, &lib[j]);
        x = plain_x(j, &lib[j]);
        for (k = 0; k < NX; k++) libx[j][k] = x[k];
    }
}

/* A sound into slot i, in the memory and in the flash. 1: kept; 0, or -1 when there is no room: nothing was changed, in neither. First the store, when it has something
 * to say about the slot, then the slot's bank: if the power goes in between, the slot is the old sound with the old copy's record. */
static int lib_put(uint32_t i, const volatile uint8_t *v, const char *name)
{
    const jp_patch_t was = lib[i];
    uint8_t wasx[NX], wasr = libr[i], neu = 0, store;
    int bad = 0;
    uint32_t j, b = i / LIB_BANK, need = lib_old ? 0u : lib_have >> b & 1u ? 0u : 1u, room;
    const uint8_t *x;
    jp_patch_t q;
    for (j = 0; j < JP_NAME; j++) q.name[j] = name[j];
    for (j = 0; j < NS; j++) q.p[j] = v[j];
    lib[i] = q;
    x = plain_x(i, &q);
    for (j = 0; j < NX; j++) { wasx[j] = libx[i][j]; libx[i][j] = v[NS + j]; if (v[NS + j] != x[j]) neu = 1; }
    store = neu || wasr || old_rules(i, &q);    /* (one that would be taken for an old factory sound at the next start: it is the user's) */
    if (lib_old) for (j = 0; j < 2u; j++) if (!(lib_have >> j & 1u)) need++;
    room = HB_HOST_HAS(H, bank_free) ? H->bank_free() : 9u;
    if (b && list_new && !(lib_have & 1u) && room < ++need) { bad = -1; goto no; }     /* (lib_save: bank 0 too) */
    if (store && !st_have && room < need + 1u) { if (neu) { bad = -1; goto no; } store = 0; }
    if (store) {
        libr[i] = R_ANY | R_FITS;
        if (!store_write(room > need)) goto no;
        if (!lib_save(b)) {
            lib[i] = was; for (j = 0; j < NX; j++) libx[i][j] = wasx[j]; libr[i] = wasr;
            if (store_write(0)) store_done(); else st_n++;      /* (its number is used: the next copy has to be newer) */
            return 0;
        }
        store_done();
        return 1;
    }
    if (lib_save(b)) return 1;
no:
    lib[i] = was; libr[i] = wasr;
    for (j = 0; j < NX; j++) libx[i][j] = wasx[j];
    return bad;
}

static void library_defaults(uint32_t anew)     /* 1: the new list */
{
    uint32_t i;
    list_new = (uint8_t)anew;
    for (i = 0; i < JP_PATCHES; i++) {
        uint32_t k;
        if (i < (anew ? JP_LIST : JP_FACTORY)) lib[i] = FACTORY[anew ? LIST[i] : i];
        else user_patch(&lib[i], i);
        for (k = 0; k < NX; k++) libx[i][k] = plain_x(i, &lib[i])[k];
        libr[i] = 0;
    }
}

/* an older version's settings, from its record as stored: magic, ng global values, the two tracks, sound / octave /
 * page / a pad, the drum patterns (at an even place) and the kit. What it did not have yet keeps its default. */
static void settings_old(const uint8_t *r, uint32_t ng, uint32_t renumbered)
{
    uint32_t i, at = 4u;
    for (i = 0; i < ng; i++) jp_g[i] = r[at + i];
    at += ng;
    for (i = 0; i < JP_STEPS; i++) { jp_seq[i] = r[at + i]; jp_seq2[i] = r[at + JP_STEPS + i]; }
    at += 2u * JP_STEPS;
    cur = r[at]; octave = r[at + 1u]; page = r[at + 2u];
    at = (at + 5u) & ~1u;
    for (i = 0; i < DR_PATTERNS * DR_ROWS; i++)
        jp_pat[i / DR_ROWS][i % DR_ROWS] = (uint16_t)(r[at + 2u * i] | r[at + 2u * i + 1u] << 8);
    at += 2u * DR_PATTERNS * DR_ROWS;
    for (i = 0; i < 3u * DR_N; i++) jp_dk[i / DR_N][i % DR_N] = r[at + i];
    if (renumbered) { cur = 0; jp_g[G_LOWER] = JP_LOWER0; }   /* the sounds have other numbers now */
}

static uint8_t set_moved;                       /* settings_load gave the sounds other numbers: that has to be stored, or the next start would not know */
static void settings_load(void)
{
    static union { jp_settings_t s; uint8_t b[240]; } u;
    uint32_t i, is = 0;
    set_moved = 0;
    if (H->load(&u.s, sizeof u.s) == 0) {
        if (u.s.magic == SET_MAGIC) {
            for (i = 0; i < NG; i++) jp_g[i] = u.s.g[i];
            for (i = 0; i < JP_STEPS; i++) { jp_seq[i] = u.s.seq[i]; jp_seq2[i] = u.s.seq2[i]; }
            for (i = 0; i < DR_PATTERNS * DR_ROWS; i++) jp_pat[i / DR_ROWS][i % DR_ROWS] = u.s.pat[i / DR_ROWS][i % DR_ROWS];
            for (i = 0; i < 3u * DR_N; i++) jp_dk[i / DR_N][i % DR_N] = u.s.dk[i / DR_N][i % DR_N];
            cur = u.s.cur; octave = u.s.octave; page = u.s.page;
            is = jp_g[G_KIT] & KIT_12 ? 2u : 1u; jp_g[G_KIT] &= (uint8_t)~KIT_12;
        } else if (u.s.magic == SET_MAGIC_LC) { settings_old(u.b, NG_LC, 0); is = 1; }
    } else if (H->load(u.b, 236u) == 0) {       /* both of the older records are 236 bytes */
        is = 1;
        if (u.s.magic == SET_MAGIC_80 || u.s.magic == SET_MAGIC_171) settings_old(u.b, NG_80, u.s.magic == SET_MAGIC_171);
        else if (u.s.magic == SET_MAGIC_PREV) settings_old(u.b, NG_PREV, 1);
    }
    if (list_new && (!is || (!lib_have && is < 2u))) {     /* the numbers are the old list's: the same sounds where they are now, or the first */
        if (is) { cur = (uint8_t)list_slot(cur, 0); set_moved = 1; }
        jp_g[G_LOWER] = (uint8_t)list_slot(jp_g[G_LOWER], JP_LOWER1);
    }
    if (octave > 4u) octave = 2;
    if (page >= NPAGES) page = 0;
}

static int init(const hb_host_t *h)
{
    H = h;
    eng_init();
    defaults();
    lib_load();
    cur = 0;
    settings_load();
    patch_load(cur);
    phr_pick();
    settings_due = 0;
    settings_build(&set_last);                  /* what is stored now (or the defaults): no write until it changes */
    touched = H->ms();
    if (set_moved) { set_last.magic = 0; settings_due = touched + 2000u; }
#ifdef JP_SPLASH
    splash_at = splash_touched = touched; splash_on = 1;
#endif
    two_cores = HB_HOST_HAS(H, c1_wait) ? 1u : 0u;
    H->log("uranus88: ready");
    return 0;
}

static void release(void)
{
    uint32_t i;
    for (i = 0; i < JP_NV; i++) {
        jv[i].gate = jv[i].lgate = 0;
        jv[i].st1 = jv[i].st2 = jv[i].st3 = 0;
        jv[i].e1 = jv[i].e2 = jv[i].e3 = jv[i].amp = 0.0f;
        jv[i].nev = 0;
    }
    LA[0].nstack = LA[1].nstack = 0;
    jp_seq_play = jp_seq_rec = jp_seqlock = play_hold = 0;
    for (i = 0; i < 27u; i++) key_note[i] = 0;
    after_v = 0.0f;
}

/* ------------------------------------------------------------------------------------------------ the rhythm, by USB
 * The drum patterns, the sequence and the kit, to and from the web editor (its Rhythm tab, and its backup). fm1-dock carries a
 * message to data() with a check on it, and the answer back: 0, or one byte. So it is read one byte at a time, all of it with a
 * check of its own ('k': a step may be changed here meanwhile), and written a pattern at a time or everything at once.
 *   the bytes: the patterns (rows of 16 bits, the low byte first), LENGTH, track 1, track 2, the kit's TUNE, DECAY, LEVEL
 *              (128 more in the first of those: KIT is HARD)
 *   'r' at          the byte at `at`                       'k' i             byte i of their CRC-32, taken at 'k' 0
 *   'w' at bytes..  written, all of them or none           'p' n             pattern n is the chosen one
 * Errors: 1 what cannot be, 2 it is recording, 3 not a message of these. A byte that was asked for has 256 added to it. */
#define RH_LEN (2u * DR_PATTERNS * DR_ROWS)
#define RH_SEQ (RH_LEN + 1u)
#define RH_KIT (RH_SEQ + 2u * JP_STEPS)
#define RH_N   (RH_KIT + 3u * DR_N)
typedef char jp_rhythm_fits[RH_N == 201u ? 1 : -1];     /* (web/rhythm.js has the same) */

static uint8_t rh_get(uint32_t i)
{
    if (i < RH_LEN) return (uint8_t)(jp_pat[i / 2u / DR_ROWS][i / 2u % DR_ROWS] >> (i & 1u) * 8u);
    if (i == RH_LEN) return jp_g[G_SEQLEN];
    if (i < RH_KIT) return i < RH_SEQ + JP_STEPS ? jp_seq[i - RH_SEQ] : jp_seq2[i - RH_SEQ - JP_STEPS];
    return (uint8_t)(jp_dk[(i - RH_KIT) / DR_N][(i - RH_KIT) % DR_N] | (i == RH_KIT && jp_hard ? 128u : 0u));
}
static int rh_can(uint32_t i, uint32_t v) { return i < RH_LEN || (i == RH_LEN ? v < JP_STEPS : i < RH_KIT ? v < 128u || v >= SEQ_TIE : i == RH_KIT || (i < RH_N && v < 128u)); }
static void rh_set(uint32_t i, uint32_t v)
{
    if (i >= RH_LEN && i < RH_KIT && v != rh_get(i)) seq_choose(0);      /* another sequence: that is the one to play */
    if (i < RH_LEN) {
        volatile uint16_t *w = &jp_pat[i / 2u / DR_ROWS][i / 2u % DR_ROWS];
        *w = (uint16_t)(i & 1u ? (*w & 0xFFu) | v << 8 : (*w & 0xFF00u) | v);
    } else if (i == RH_LEN) jp_g[G_SEQLEN] = (uint8_t)v;
    else if (i < RH_SEQ + JP_STEPS) jp_seq[i - RH_SEQ] = (uint8_t)v;
    else if (i < RH_KIT) jp_seq2[i - RH_SEQ - JP_STEPS] = (uint8_t)v;
    else {
        if (i == RH_KIT && (v >> 7) != jp_hard) jp_g[G_KIT] = (uint8_t)((jp_g[G_KIT] & ~3u) | ((v >> 7) + 1u));
        jp_dk[(i - RH_KIT) / DR_N][(i - RH_KIT) % DR_N] = (uint8_t)(v & 127u);
    }
}
static uint32_t rh_crc(void)
{
    uint32_t c = 0xFFFFFFFFu, i, k;
    for (i = 0; i < RH_N; i++) for (c ^= rh_get(i), k = 0; k < 8u; k++) c = c >> 1 ^ (c & 1u ? 0xEDB88320u : 0u);
    return ~c;
}
static int data(const uint8_t *p, uint32_t n)
{
    static uint32_t crc;
    uint32_t i;
    if (!n || (p[0] != 'r' && p[0] != 'k' && p[0] != 'w' && p[0] != 'p')) return 3;
    if (n < (p[0] == 'w' ? 3u : 2u)) return 1;
    switch (p[0]) {
    case 'r': return p[1] < RH_N ? 256 + rh_get(p[1]) : 1;
    case 'k': if (!p[1]) crc = rh_crc(); return p[1] < 4u ? (int)(256u + (crc >> p[1] * 8u & 255u)) : 1;
    case 'p': if (p[1] >= DR_PATTERNS) return 1; jp_g[G_PATTERN] = p[1]; break;
    default:
        if (jp_seq_rec) return 2;
        for (i = 2; i < n; i++) if (!rh_can(p[1] + i - 2u, p[i])) return 1;
        for (i = 2; i < n; i++) rh_set(p[1] + i - 2u, p[i]);
        break;
    }
    settings_due = H->ms() + 2000u;
    return 0;
}

HB_DESC = {HB_ABI, "URANUS 16", init, release, note, cc, render, ui, draw, 0, 0, HB_F_SCREEN | HB_F_PANEL | HB_F_MIDI_RT | HB_F_DATA, midi, data};
