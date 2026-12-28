/* PEAK for the M-VAVE FM-1: the panel, the screen, the patches' store and MIDI. The sound is in dsp/.
 *
 *   SELECT   HOME: the category; elsewhere: the page          HOME  the patch and its four macros
 *   PRESET   the patch, from anywhere                         SEL   oscillators     EDIT  filter, mixer
 *   ALGO     the filter's frequency, from anywhere            ENV   envelopes       LFO   LFOs, matrix
 *   K1..K4   what the four cards show                         FX    effects         GLO   voice, clock, settings
 *   PLAY     the sequencer on / off, with any patch           REC   records: live while it plays, step by step when not
 *   SEQ      the sequencer's pages                            ARP   the arpeggiator on / off       SAVE  save
 *   on SEQUENCE: OCT- takes out the step in hand, OCT+ puts it back. HOME alone acts as it is let go: with another button the page stays
 *   HOME held, and: PLAY  ANIMATE 1   REC  ANIMATE 2   SEQ  latch (hold)
 *                  ARP   tap tempo    SAVE  a new patch
 *                  EDIT edit / original   GLO  a random sound   OCT+  the metronome on / off
 *                  OCT- twice  the pattern emptied; twice more, its notes back
 * Part of the unity build, after the platform: gfx.c and announce.c are in scope. */
#include "fastmath.h"
#include "peak.h"
#include "presets.h"
#include "seq.h"
#ifndef APP_VERSION
#define APP_VERSION "DEV"
#endif

/* the colours of the original's panel: black, steel-blue section lines, white legends, orange lamps */
#define K_BG 0x0000u
#define K_STEEL RGB(92, 132, 164)
#define K_DEEP RGB(24, 36, 48)
#define K_LINE RGB(44, 60, 76)
#define K_LABEL RGB(150, 166, 180)
#define K_TEXT RGB(244, 248, 252)
#define K_LAMP RGB(255, 128, 16)
#define K_LAMP2 RGB(120, 56, 8)

/* ------------------------------------------------------- settings, patches --- */
#define SET_MAGIC 0x5045414Bu            /* "KAEP" */
#define BANK_MAGIC 0x504B4231u
#define NUSER 32
enum { G_BPM = 240, G_CLK, G_TUNE, G_CHAN, G_VELC, G_USB, G_KEYS, G_END, G_NONE = 255 };
#define NGLOB (G_END - G_BPM)
static struct {
    uint32_t magic;
    int16_t patch;                       /* the patch at power-on */
    uint8_t bpm, clk, tune, chan, velc, usb, spare, keys, oct, rsv;     /* spare: LIGHT until 0.16. Dimming could leave the screen dark until the power was cut */
} set;
typedef struct { uint32_t magic; patch_t p[8]; } bank_t;
uint8_t bank_ram[NUSER / 8 * sizeof(bank_t)] __attribute__((aligned(4)));
#define bank ((bank_t *)bank_ram)
static int held;                         /* a backup is being read: nothing is written meanwhile */
PLAT_POOL static struct { uint8_t p[NP]; char name[NAME_LEN]; int16_t at; uint8_t full; } lost_edit;       /* the last edit left behind: HOME + EDIT brings it back */
static patch_t edit;                     /* its name and category; the values live in the engine */
static int cur;                          /* the patch playing: factory, then the user's */
/* the second sound (eng_load2), the sequencer's: its patch, -1 none chosen yet; loose: what sounds is not what is stored there */
static struct { uint8_t on, loose; int8_t bal; int16_t at; uint32_t load_at; char name[NAME_LEN]; } two;

static int npatch(void) { return preset_count() + NUSER; }
static int is_user(int i) { return i >= preset_count(); }
static patch_t *user_at(int i) { return &bank[(i - preset_count()) / 8].p[(i - preset_count()) % 8]; }
static const char *name_of(int i) { return !is_user(i) ? preset_name(i) : user_at(i)->name[0] ? user_at(i)->name : "- EMPTY -"; }
static int cat_of(int i) { return is_user(i) ? CAT_USER : preset_cat(i); }
/* a user patch's own category, for the screen: kept with 32 added (0.9 kept a number of its own there: no category) */
static int user_cat(int i) { int c = user_at(i)->cat - 32; return c >= 0 && c < NCAT ? c : CAT_USER; }

static void scopy(char *d, const char *s, int n)
{
    while (--n > 0 && *s)
        *d++ = *s++;
    *d = 0;
}
static void scat(char *d, const char *s)
{
    while (*d)
        d++;
    while (*s)
        *d++ = *s++;
    *d = 0;
}
static int strlen_(const char *s) { int n = 0; while (s[n]) n++; return n; }
static char *itoa10(int v, char *b)
{
    char t[12];
    int n = 0;
    char *r = b;
    unsigned u = (unsigned)(v < 0 ? -v : v);
    do
        t[n++] = (char)('0' + u % 10u);
    while ((u /= 10u) && n < 11);
    if (v < 0)
        *b++ = '-';
    while (n)
        *b++ = t[--n];
    *b = 0;
    return r;
}

static uint32_t set_t;                   /* a setting changed then and is not in the flash yet; 0: all kept */
static void globals_apply(void)
{
    eng_global_t *g = eng_global();
    g->bpm = set.bpm;
    g->ext_clock = set.clk;
    g->tune = (int8_t)(set.tune - 50);
    g->bal = two.bal;
    plat_usb_audio_full(set.usb);
    touch_curve(set.velc - 5);
    sn_cfg.t_curve = (uint16_t)(240.0f * fm_exp2f((float)(set.velc - 5) * 0.2f) + 0.5f);      /* the seven top keys are sensed another way, with a curve of their own: bent as much */
}
static void settings_default(void)
{
    set.magic = SET_MAGIC;
    set.patch = 0;
    set.bpm = 120;
    set.clk = 1;
    set.tune = 50;
    set.chan = 0;
    set.velc = 5;
    set.usb = 1;
    set.spare = 3;
    set.keys = 1;
    set.oct = 2;
    set.rsv = 1;
}
static const struct { const char *label; uint8_t lo, hi; } GDEF[NGLOB] = {
    {"TEMPO", 40, 240}, {"CLOCK", 0, 2}, {"TUNE", 0, 100}, {"MIDI CH", 0, 16}, {"VEL CURVE", 0, 10}, {"USB OUT", 0, 1}, {"MIDI OUT", 0, 2}};
static uint8_t *gval(int id)
{
    static uint8_t *const V_[NGLOB] = {&set.bpm, &set.clk, &set.tune, &set.chan, &set.velc, &set.usb, &set.keys};
    return V_[id - G_BPM];
}

/* ------------------------------------------------------------------ audio --- */
#define NSCOPE 128
static volatile int8_t scope[NSCOPE];    /* a wave of the output, taken from a rising zero crossing */
static volatile int scope_n = NSCOPE;
static uint32_t pbank[2];
static volatile int program2 = -1;       /* one for the second sound */
static volatile int program = -1;        /* a Program Change waiting for the main loop */

static void midi_in(void)
{
    static uint8_t chan;
    uint32_t pkt;
    int port, q;
    if (chan != set.chan) {              /* another channel: nobody lets go the notes and the pedal of the last one */
        chan = set.chan;
        eng_panic();
    }
    while (plat_midi_in(&pkt, &port)) {
        uint32_t st = (pkt >> 8) & 0xFFu, d1 = (pkt >> 16) & 0x7Fu, d2 = (pkt >> 24) & 0x7Fu;
        if (st >= 0xF8u) {               /* one clock at a time: the cable's or the jack's, whichever was there first */
            static int from = -1;
            static uint32_t seen;
            if (port != from && from >= 0 && plat_ms() - seen < 500u)
                continue;
            from = port;
            seen = plat_ms();
            eng_clock(st);
            continue;
        }
        q = two.on && (st & 15u) == (set.chan ? set.chan % 16u : 1u);        /* the second sound listens on the next channel; on 2 when the first hears ALL */
        if (st >= 0xF0u || (!q && set.chan && (st & 15u) != set.chan - 1u))
            continue;
        if ((st & 0xF0u) == 0xB0u && (d1 == 32u || d1 == 0u)) {      /* Bank Select: 128 patches a bank */
            if (d1 == 32u)
                pbank[q] = d2;
        } else if ((st & 0xF0u) == 0xC0u && q) {
            program2 = (int)(d1 + 128u * pbank[1]);
            if (program2 != two.at || two.loose)
                eng_hold(1, 1);
        } else if ((st & 0xF0u) == 0xC0u) {
            program = (int)(d1 + 128u * pbank[0]);
            if (program != cur)
                eng_hold(0, 1);          /* the notes after it are for the new sound */
        } else {
            eng_midi((st & 0xF0u) | (uint32_t)q, d1, d2);
        }
    }
}

_Static_assert(APP_BLOCK <= ENG_MAXN / 2, "engine.c: a block of the second sound");
PLAT_POOL static int32_t clean[2u * APP_BLOCK];            /* the block without the metronome */
static uint8_t clicked;
const int32_t *app_usb_capture(const int32_t *lr, uint32_t n)
{
    (void)n;
    return clicked ? clean : lr;
}
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    static float l[ENG_MAXN], r[ENG_MAXN], gain, last;
    float g = (float)master_q12 * (8388000.0f / 4096.0f);
    uint32_t i;
    midi_in();
    eng_render(l, r, (int)n);
    for (i = 0; i < n; i++) {
        gain += (g - gain) * 0.004f;
        lr[2u * i] = (int32_t)(l[i] * gain);
        lr[2u * i + 1u] = (int32_t)(r[i] * gain);
    }
    clicked = 0;
    {                                    /* the metronome: to the speaker and the headphones, never to the computer */
        static float ph, amp, inc;
        if (seq_beat) {
            inc = seq_beat == 2 ? 4186.0f / SR : 2794.0f / SR;           /* two cycles' worth a turn: -1..1 */
            amp = 0.30f;
            ph = 0.0f;
            seq_beat = 0;
        }
        if (amp > 0.002f && n <= APP_BLOCK) {
            clicked = 1;
            for (i = 0; i < n; i++) {
                int32_t c = (int32_t)(4.0f * ph * (1.0f - (ph < 0.0f ? -ph : ph)) * amp * gain);
                clean[2u * i] = lr[2u * i];
                clean[2u * i + 1u] = lr[2u * i + 1u];
                lr[2u * i] += c;
                lr[2u * i + 1u] += c;
                amp *= 0.9965f;
                if ((ph += inc) > 1.0f)
                    ph -= 2.0f;
            }
        }
    }
    for (i = 0; i < n; i += 4u) {        /* the picture: every fourth frame */
        float x = 0.5f * (l[i] + r[i]);
        if (scope_n < NSCOPE)
            scope[scope_n++] = (int8_t)(int32_t)fm_clampf(x * 240.0f, -127.0f, 127.0f);
        else if (scope_n == NSCOPE + 1 && last <= 0.0f && x > 0.0f)
            scope_n = 0;
        last = x;
    }
}

void eng_seq_out(int n, int v)            /* audio: a note of the sequencer, for the computer */
{
    static uint32_t out[4];              /* the notes sent, to be let go whatever MIDI OUT says by then */
    if (v ? set.keys == 2 : out[n >> 5] >> (n & 31) & 1u) {
        out[n >> 5] = v ? out[n >> 5] | 1u << (n & 31) : out[n >> 5] & ~(1u << (n & 31));
        plat_midi_send((v ? 0x09u | 0x90u << 8 : 0x08u | 0x80u << 8) | (uint32_t)n << 16 | (uint32_t)v << 24, TO_USB);
    }
}
void app_panic(void) { eng_panic(); }
void app_overload(void) { eng_overload(); }

#include "seq_values.c"

/* ------------------------------------------------------------------ pages --- */
enum { GX_HOME, GX_WAVE, GX_MIX, GX_FILT, GX_ENV, GX_LFO, GX_SLOT, GX_ARP, GX_FX, GX_VOICE, GX_SET, GX_SAVE, GX_ROLL, GX_TRIG, GX_PATS, GX_SCALE, GX_LANE, GX_TOOL, GX_TUNE, GX_CHORD, GX_TWO };
typedef struct {
    const char *title;
    uint8_t btn, gx, arg;                /* its button, its picture, which one */
    uint16_t id[4];                      /* its parameters: P_*, G_*, the sequencer's Q*_* */
} page_t;
#define O_PAGES(n) \
    {"OSCILLATOR " #n, B_SEL, GX_WAVE, n - 1, {P_O##n##WAV, P_O##n##SHP, P_O##n##RNG, P_LV##n}}, \
    {"OSC " #n " PITCH", B_SEL, GX_WAVE, n - 1, {QO_TUNE1 + n - 1, P_O##n##CRS, P_O##n##E2P, P_O##n##L2P}}, \
    {"OSC " #n " SHAPE", B_SEL, GX_WAVE, n - 1, {P_O##n##MOR, P_O##n##SHE, P_O##n##SHL, P_O##n##VSY}}, \
    {"OSC " #n " DENSITY", B_SEL, GX_WAVE, n - 1, {P_O##n##DEN, P_O##n##DET, G_NONE, G_NONE}}
#define E_PAGES(t, n, a) \
    {t, B_ENV, GX_ENV, a, {P_E##n##A, P_E##n##D, P_E##n##S, P_E##n##R}}, {t " +", B_ENV, GX_ENV, a, {P_E##n##H, P_E##n##V, P_E##n##L, G_NONE}}
#define SLOT(n) {"MATRIX " #n, B_LFO, GX_SLOT, n - 1, {P_M##n##A, P_M##n##B, P_M##n##D, P_M##n##Z}}
#define FSLOT(n) {"FX MATRIX " #n, B_LFO, GX_SLOT, 15 + n, {P_X##n##A, P_X##n##B, P_X##n##D, P_X##n##Z}}
static const page_t PAGE[] = {
    {"PEAK", B_HOME, GX_HOME, 0, {P_MTB, P_MMO, P_MSP, P_MSO}},
    O_PAGES(1), O_PAGES(2), O_PAGES(3), {"TUNING", B_SEL, GX_TUNE, 0, {QO_TUNE1, QO_TUNE2, QO_TUNE3, QO_ALL}}, {"OSC COMMON", B_SEL, GX_WAVE, 3, {P_DIV, P_DRF, P_NLP, P_KSY}},
    {"FILTER", B_EDIT, GX_FILT, 0, {P_RES, P_OVD, P_FE1, P_KEY}}, {"FILTER TYPE", B_EDIT, GX_FILT, 0, {P_FSH, P_FSL, P_FEA, P_FL1}},
    {"FILTER DRIVE", B_EDIT, GX_FILT, 0, {P_FO3, P_FPD, P_FDV, G_NONE}},
    {"MIXER", B_EDIT, GX_MIX, 1, {P_LV1, P_LV2, P_LV3, P_LVR}}, {"MIXER OUT", B_EDIT, GX_MIX, 1, {P_LVN, P_VCA, P_LVL, G_NONE}},
    E_PAGES("AMP ENVELOPE", A, 0), E_PAGES("MOD ENVELOPE 1", 1, 1), E_PAGES("MOD ENVELOPE 2", 2, 2),
    {"LFO 1", B_LFO, GX_LFO, 0, {P_L1TYP, P_L1RAT, P_L1RNG, P_L1FAD}}, {"LFO 1 +", B_LFO, GX_LFO, 0, {P_L1FMD, P_L1SLW, P_L1PHS, P_L1COM}},
    {"LFO 2", B_LFO, GX_LFO, 1, {P_L2TYP, P_L2RAT, P_L2RNG, P_L2FAD}}, {"LFO 2 +", B_LFO, GX_LFO, 1, {P_L2FMD, P_L2SLW, P_L2PHS, P_L2COM}},
    {"LFO 3", B_LFO, GX_LFO, 2, {P_L3TYP, P_L3RAT, P_L3SYN, G_NONE}}, {"LFO 4", B_LFO, GX_LFO, 3, {P_L4TYP, P_L4RAT, P_L4SYN, G_NONE}},
    SLOT(1), SLOT(2), SLOT(3), SLOT(4), SLOT(5), SLOT(6), SLOT(7), SLOT(8), SLOT(9), SLOT(10), SLOT(11), SLOT(12), SLOT(13), SLOT(14), SLOT(15), SLOT(16),
    FSLOT(1), FSLOT(2), FSLOT(3), FSLOT(4),
    {"EFFECTS", B_FX, GX_FX, 0, {P_DIS, P_CHL, P_DLL, P_RVL}}, {"CHORUS", B_FX, GX_FX, 1, {P_CHT, P_CHR, P_CHD, P_CHF}},
    {"DELAY", B_FX, GX_FX, 2, {P_DLY, P_DLF, P_DLQ, P_DLP}}, {"DELAY +", B_FX, GX_FX, 2, {P_DLS, P_DLT, P_DLW, P_DWD}},
    {"REVERB", B_FX, GX_FX, 3, {P_RVT, P_RVS, P_SHM, P_RLP}}, {"REVERB +", B_FX, GX_FX, 3, {P_RPD, P_RMD, P_RMR, P_RHP}},
    {"FX ROUTING", B_FX, GX_FX, 0, {P_FXR, P_DLH, G_NONE, G_NONE}},
    {"ARPEGGIATOR", B_ARP, GX_ARP, 0, {P_ART, P_ARR, P_ARC, P_ARG}}, {"ARP RHYTHM", B_ARP, GX_ARP, 0, {P_ARH, P_ARW, P_ARK, G_BPM}},
    {"SEQUENCE", B_SEQ, GX_ROLL, 0, {QS_STEP, QS_NOTE, QS_GATE, QS_VEL}}, {"SEQ STEP", B_SEQ, GX_ROLL, 1, {QS_STEP, QS_PROB, QS_RAT, QS_SLIDE}},
    {"STEP KEYS", B_SEQ, GX_TRIG, 0, {QP_LEN, QP_RATE, QP_DIR, QP_SWING}}, {"PATTERNS", B_SEQ, GX_PATS, 0, {QP_PAT, QP_NEXT, QP_REPS, QP_TRANS}},
    {"SCALE, KEYS", B_SEQ, GX_SCALE, 0, {QP_ROOT, QP_SCALE, QP_KEYS, QP_MUT}}, {"MOVES", B_SEQ, GX_LANE, 0, {QL_LANE, QS_STEP, QL_VAL, QL_SMOOTH}},
    {"TOOLS, TEMPO", B_SEQ, GX_TOOL, 0, {QT_TOOL, G_BPM, QT_CLICK, G_NONE}}, {"SECOND SOUND", B_SEQ, GX_TWO, 0, {QW_ON, QW_CAT, QW_NUM, QW_BAL}},
    {"VOICE", B_GLO, GX_VOICE, 0, {P_VMD, P_UNI, P_UDT, P_USP}}, {"CHORD", B_GLO, GX_CHORD, 0, {QC_CHORD, QC_INV, QC_OPEN, G_NONE}}, {"GLIDE", B_GLO, GX_VOICE, 1, {P_GLO, P_GLT, P_PRE, G_NONE}},
    {"CLOCK, TUNING", B_GLO, GX_SET, 0, {G_BPM, G_CLK, G_TUNE, G_VELC}}, {"SETTINGS", B_GLO, GX_SET, 1, {G_CHAN, G_KEYS, G_USB, G_NONE}},
    {"SAVE PATCH", B_SAVE, GX_SAVE, 0, {G_NONE, G_NONE, G_NONE, G_NONE}},
};
#define NPAGE ((int)(sizeof PAGE / sizeof PAGE[0]))

static struct {
    int page, touched;                   /* the page; the card last turned, -1 none */
    uint32_t touched_t, msg_until, load_at, home_t, oct_t, metro_t, tap_t, tap_ms, taps, dice, keys, btn, keys_btn, enc_t[NE], next_wave, next_scope;
    uint8_t home_used, oct_was, oct_did;  /* HOME was held for another button; what OCT did last: 1 the octave, 2 a step out, 3 a step back */
    char msg[2][24];
    int pend;                            /* the patch chosen, loading when the knob rests */
    uint8_t dirty_top, dirty_pic, dirty_cards, edited, lock[2], ani[2];
    uint8_t at[B_SEQ + 1];               /* the page each section was left on, 0 none yet */
    uint8_t vel[NKEYS], prs[NKEYS];
    int8_t note[NKEYS];                  /* the note each held key plays (the octave may change under it) */
    int save_slot, save_pos, save_cat, save_del, guide, fresh;            /* del: SAVE empties the place instead */
    char save_name[NAME_LEN];
    int edits, oct_at;
    uint8_t oct_fl;
    uint32_t sent;                       /* the keys whose note went to the computer */
    uint32_t stepk;                      /* the keys held that are steps, not notes */
} ui = {.touched = -1};

static void dirty(void) { ui.dirty_top = ui.dirty_pic = ui.dirty_cards = 1; }

void app_say(const char *a, const char *b)
{
    char t[52];
    scopy(ui.msg[0], a ? a : "", 24);
    scopy(ui.msg[1], b ? b : "", 24);
    ui.msg_until = plat_ms() + 1500u;
    ui.dirty_top = 1;
    if (ann_on()) {
        scopy(t, ui.msg[0], 24);
        scat(t, " ");
        scat(t, ui.msg[1]);
        ann_say(t, 0, ANN_NOW);
    }
}

/* the parameter behind knob i (0..3): the page's, or a held step's on STEP KEYS */
static int card_id(int i)
{
    static const uint16_t H[4] = {QS_NOTE, QS_GATE, QS_VEL, QS_PROB};
    return PAGE[ui.page].gx == GX_TRIG && sq.hold >= 0 ? H[i] : PAGE[ui.page].id[i];
}

/* ----------------------------------------------------------------- values --- */
static void fix(float v, const char *unit, char *b)        /* three figures and a unit */
{
    char t[12];
    int dec = v < 10.0f ? 2 : v < 100.0f ? 1 : 0, mul = dec == 2 ? 100 : dec == 1 ? 10 : 1, n = (int)(v * (float)mul + 0.5f);
    itoa10(n / mul, b);
    if (dec) {
        scat(b, ".");
        if (dec == 2 && n % mul < 10)
            scat(b, "0");
        scat(b, itoa10(n % mul, t));
    }
    scat(b, unit);
}
static void hertz(float f, char *b) { f >= 1000.0f ? fix(f * 0.001f, "k", b) : fix(f, "", b); }
static void secs(float t, char *b) { t < 1.0f ? fix(t * 1000.0f, "ms", b) : fix(t, "s", b); }

static void value_text(int id, char *b)
{
    int v;
    const param_t *q;
    b[0] = 0;
    if (id == G_NONE)
        return;
    if (id >= QS_STEP) {
        q_text(id, b);
        return;
    }
    if (id >= G_BPM) {
        v = *gval(id);
        switch (id) {
        case G_CLK: scat(b, v == 2 ? "TEMPO+SEQ" : v ? "TEMPO" : "OWN"); break;
        case G_TUNE: if (v > 50) scat(b, "+"); itoa10(v - 50, b + (v > 50)); scat(b, "c"); break;
        case G_CHAN: v ? (void)itoa10(v, b) : scat(b, "ALL"); break;
        case G_VELC: if (v > 5) scat(b, "+"); itoa10(v - 5, b + (v > 5)); break;
        case G_USB: scat(b, v ? "FULL" : "MASTER"); break;
        case G_KEYS: scat(b, v == 2 ? "KEYS+SEQ" : v ? "KEYS" : "OFF"); break;
        default: itoa10(v, b);
        }
        return;
    }
    v = eng_get(id);
    q = &PARAM[id];
    switch (q->kind) {
    case K_ENUM: scat(b, q->names[v]); break;
    case K_BI: if (v > 64) scat(b, "+"); itoa10(v - 64, b + (v > 64)); break;
    case K_SEMI: if (v > 64) scat(b, "+"); itoa10(v - 64, b + (v > 64)); break;
    case K_CENT: if (v > 128) scat(b, "+"); itoa10(v - 128, b + (v > 128)); scat(b, "c"); break;
    case K_FREQ: hertz(16.0f * fm_exp2f((float)v * (10.25f / 255.0f)), b); break;
    case K_ATT: secs(0.0008f * fm_exp2f((float)v * (14.46f / 127.0f)), b); break;
    case K_DEC: secs(0.004f * fm_exp2f((float)v * (12.43f / 127.0f)), b); break;
    case K_REL: secs(0.004f * fm_exp2f((float)v * (12.55f / 127.0f)), b); break;
    case K_HOLD: fix((float)v * (500.0f / 127.0f), "ms", b); break;
    case K_FADE: v ? secs(0.02f * fm_exp2f((float)v * (9.6f / 127.0f)), b) : scat(b, "OFF"); break;
    case K_LFO1:
    case K_LFO2: {
        int rng = eng_get(q->kind == K_LFO1 ? P_L1RNG : P_L2RNG);
        if (rng == 2)
            scat(b, PARAM[P_L3SYN].names[1 + v * 34 / 255]);
        else
            fix(fm_minf(0.02f * fm_exp2f((float)v * (13.2877f / 255.0f)) * (rng ? 8.0f : 1.0f), 900.0f), "Hz", b);
        break;
    }
    case K_LFOG: fix(0.01f * fm_exp2f((float)v * (13.0f / 255.0f)), "Hz", b); break;
    case K_ONE: itoa10(v + 1, b); break;
    case K_DTIME: secs(0.005f * fm_exp2f((float)v * (8.12f / 127.0f)), b); break;
    case K_RTIME: v >= 127 ? scat(b, "FREEZE") : secs(0.15f * fm_exp2f((float)v * (8.6f / 127.0f)), b); break;
    default: itoa10(v, b);
    }
}
static const char *label_of(int id) { return id == G_NONE ? "" : id >= QS_STEP ? Q_LABEL[id - QS_STEP] : id >= G_BPM ? GDEF[id - G_BPM].label : PARAM[id].label; }

/* turn a parameter by d detents, faster when turned fast */
static void turn(int id, int d, int fast)
{
    if (id < G_BPM || (id >= QO_TUNE1 && id < Q_END))
        ui.fresh = 0;                    /* touched: it is work now */
    int lo, hi, v, step;
    if (id == G_NONE)
        return;
    if (id >= QS_STEP) {
        q_turn(id, d, fast);
        if (id < QO_TUNE1)
            sq.view_t = plat_ms();
        else if (!tune_kept)
            ui.edited = 1;
        return;
    }
    if (id == G_BPM && eng_following()) {
        app_say("TEMPO COMES", "FROM MIDI CLOCK");
        return;
    }
    if (id >= G_BPM) {
        uint8_t *g = gval(id);
        lo = GDEF[id - G_BPM].lo;
        hi = GDEF[id - G_BPM].hi;
        step = fast && hi - lo > 60 ? 4 : 1;
        *g = (uint8_t)clamp(*g + d * step, lo, hi);
        set_t = plat_ms() | 1u;
        globals_apply();
        return;
    }
    lo = PARAM[id].lo;
    hi = PARAM[id].hi;
    v = eng_get(id);
    step = hi - lo > 200 ? (fast ? 9 : 2) : hi - lo > 60 ? (fast ? 5 : 1) : 1;
    if (PARAM[id].kind == K_CENT)
        step = fast ? 6 : 1;
    if (v < 64 && v + d * step > 64 && PARAM[id].kind == K_BI && fast)
        v = 64 - d * step;               /* a quick turn stops at the middle */
    lo = eng_get(id);
    eng_set(id, v + d * step);
    if (!seq_motion(id, lo, eng_get(id)))
        ui.edited = 1;
}

/* ---------------------------------------------------------------- patches --- */
static void put_aside(void)
{
    int k;
    for (k = 0; k < NP; k++)
        lost_edit.p[k] = eng_get(k);
    seq_base(lost_edit.p);
    scopy(lost_edit.name, edit.name, NAME_LEN);
    lost_edit.at = (int16_t)cur;
    lost_edit.full = 1;
}
static uint32_t load_ms;                 /* how long the last patch took */
static void patch_values(int i, uint8_t *p)               /* as it is stored; an empty place: the plain sound */
{
    int k;
    if (!is_user(i)) {
        preset_get(i, p);
        return;
    }
    if (!user_at(i)->name[0])
        eng_defaults(p);
    for (k = 0; k < NP && user_at(i)->name[0]; k++)
        p[k] = user_at(i)->p[k];
}
static void load_now(int i)
{
    uint32_t t0 = plat_ms();
    static uint8_t p[NP];
    if (ui.edited && !ui.fresh)
        put_aside();
    if (ui.page == NPAGE - 1)            /* SAVE PATCH was about the sound that goes now */
        ui.page = 0;
    ui.fresh = 0;
    cur = i;
    ui.pend = i;
    patch_values(i, p);
    scopy(edit.name, name_of(i), NAME_LEN);
    eng_load(p);
    load_ms = plat_ms() - t0;
    ui.edited = 0;
    ui.edits = eng_edits();
    dirty();
}
/* the second sound, as it is stored */
static void two_load(void)
{
    uint8_t p[NP];
    two.load_at = 0;
    two.loose = 0;
    two.on = 1;
    patch_values(two.at, p);
    scopy(two.name, name_of(two.at), NAME_LEN);
    eng_load2(p);
    dirty();
}
static void two_end(void)
{
    two.on = two.loose = 0;
    two.load_at = 0;
    eng_load2(0);
    dirty();
}
static void two_give(void)               /* the sequencer keeps the sound in hand, edits and all; the keys are free for another */
{
    uint8_t p[NP];
    int k;
    if (ui.pend != cur)
        load_now(ui.pend);
    for (k = 0; k < NP; k++)
        p[k] = eng_get(k);
    seq_base(p);
    two.on = 1;
    two.at = (int16_t)cur;
    two.loose = ui.edited;
    two.load_at = 0;
    scopy(two.name, edit.name, NAME_LEN);
    eng_load2(p);
    dirty();
}
static void two_say(void)
{
    app_say(two.on ? "SEQ PLAYS" : "ONE", two.on ? two.name : "SOUND");
    set_t = plat_ms() | 1u;
}
static int next_cat(int i, int d)        /* the first patch of the category after, or before */
{
    int c = cat_of(i), k = i;
    if (d > 0) {
        while (k < npatch() && cat_of(k) == c)
            k++;
        return k < npatch() ? k : i;
    }
    while (k >= 0 && cat_of(k) == c)
        k--;
    if (k < 0)
        return i;
    for (c = cat_of(k); k > 0 && cat_of(k - 1) == c; k--)
        ;
    return k;
}
static void two_turn(int id, int d, int fast)              /* the knobs of SECOND SOUND */
{
    int i, at = two.at < 0 ? cur : two.at;
    if (id == QW_BAL) {
        two.bal = (int8_t)clamp(two.bal + d, -15, 15);
        globals_apply();
        set_t = plat_ms() | 1u;
        return;
    }
    if (id == QW_ON) {
        if ((d > 0) == two.on)
            return;
        if (two.on)
            two_end();
        else if (two.at < 0)
            two_give();
        else
            two_load();
        two_say();
        return;
    }
    if (id == QW_CAT)
        for (i = 0; i < (d < 0 ? -d : d); i++)
            at = next_cat(at, d);
    else
        at = clamp(at + d * (fast ? 3 : 1), 0, npatch() - 1);
    if (at == two.at && !two.loose)
        return;
    two.at = (int16_t)at;
    two.loose = 0;
    scopy(two.name, name_of(at), NAME_LEN);
    if (two.on)
        two.load_at = (plat_ms() + 110u) | 1u;
    set_t = plat_ms() | 1u;
    ui.dirty_pic = 1;
}

static void choose(int i)                /* shown at once, loaded when the knob rests */
{
    i = clamp(i, 0, npatch() - 1);
    if (i == ui.pend)
        return;
    ui.pend = i;
    ui.load_at = plat_ms() + 110u;
    ui.dirty_top = 1;
    if (ui.page)
        app_say(CAT_NAME[cat_of(i)], name_of(i));
}

static void save_begin(void)
{
    int i, free_ = -1;
    if (ui.pend != cur)
        load_now(ui.pend);
    for (i = 0; i < NUSER && free_ < 0; i++)
        if (!user_at(preset_count() + i)->name[0])
            free_ = i;
    for (i = 0; is_user(cur) && i < NAME_LEN && edit.name[i] == user_at(cur)->name[i] && edit.name[i]; i++)
        ;                                /* its own place, unless it is another sound by now (random, new) */
    ui.save_slot = is_user(cur) && (i == NAME_LEN || edit.name[i] == user_at(cur)->name[i]) ? cur - preset_count() : free_ < 0 ? 0 : free_;
    for (i = 0; i < NAME_LEN; i++)
        ui.save_name[i] = 0;
    scopy(ui.save_name, edit.name[0] && edit.name[0] != '-' ? edit.name : "MY PATCH", NAME_LEN);
    ui.save_pos = ui.save_del = 0;
    ui.save_cat = is_user(cur) ? user_cat(cur) : preset_cat(cur);
    ui.page = NPAGE - 1;
    dirty();
}
static void two_saved(int i)             /* place i was written: is it the second sound? */
{
    const patch_t *u = user_at(i);
    const uint8_t *p = eng_patch2();
    int k, j, same = two.on;
    for (k = 0; k < NP && same; k++) {
        for (j = 0; j < NLANE && sp()->lane_id[j] != k; j++)
            ;                            /* (what the pattern moves may be anywhere) */
        same = j < NLANE || p[k] == u->p[k];
    }
    if (same && (two.loose || two.at == i)) {
        two.at = (int16_t)i;
        two.loose = 0;
        scopy(two.name, u->name, NAME_LEN);
        set_t = plat_ms() | 1u;
    } else if (two.at == i) {
        two.loose = two.on;
    }
}
static void save_commit(void)
{
    int i = preset_count() + ui.save_slot, b = ui.save_slot / 8, k, n;
    patch_t *u = user_at(i);
    const uint8_t *p = eng_patch();
    if (held) {
        app_say("WAIT FOR", "THE BACKUP");
        return;
    }
    if (ui.save_del) {                   /* the place empty again */
        for (k = 0; k < NAME_LEN; k++)
            u->name[k] = 0;
        bank[b].magic = BANK_MAGIC;
        k = plat_store_save((uint32_t)(OBJ_BANK0 + b), &bank[b], sizeof(bank_t));
        ui.page = 0;
        if (cur == i) {
            ui.edited = 0;
            load_now(0);
        }
        if (two.at == i)
            two.loose = two.on;          /* it sounds on; at the next start its place is empty */
        app_say("ERASE", k == 0 ? "DONE" : "FAILED");
        dirty();
        return;
    }
    for (k = 0; k < NAME_LEN; k++)
        u->name[k] = 0;
    for (n = NAME_LEN - 1; n > 0 && (ui.save_name[n - 1] == ' ' || !ui.save_name[n - 1]); n--)
        ui.save_name[n - 1] = 0;
    scopy(u->name, ui.save_name[0] ? ui.save_name : "MY PATCH", NAME_LEN);
    u->cat = (uint8_t)(32 + ui.save_cat);
    for (k = 0; k < NP; k++)
        u->p[k] = p[k];
    seq_base(u->p);                      /* the patch itself, not where a movement has taken it */
    bank[b].magic = BANK_MAGIC;
    if (plat_store_save((uint32_t)(OBJ_BANK0 + b), &bank[b], sizeof(bank_t)) == 0) {
        if (lost_edit.at == cur)         /* (another patch's lost edit is still that) */
            lost_edit.full = 0;
        cur = ui.pend = i;
        scopy(edit.name, u->name, NAME_LEN);
        ui.edited = 0;
        ui.page = 0;
        two_saved(i);
        app_say("SAVED", u->name);
    } else {
        app_say("SAVE", "FAILED");
    }
    dirty();
}

static void banks_load(void)
{
    int i, k;
    for (i = 0; i < NUSER / 8; i++)
        if (plat_store_load((uint32_t)(OBJ_BANK0 + i), &bank[i], sizeof(bank_t)) != (int)sizeof(bank_t) || bank[i].magic != BANK_MAGIC)
            for (k = 0; k < 8; k++)
                bank[i].p[k].name[0] = 0;
    for (i = 0; i < NUSER; i++)
        user_at(preset_count() + i)->name[NAME_LEN - 1] = 0;
}
static int settings_store(void)          /* by SAVE on their page, and by themselves once they are left alone; the patch at power-on only by SAVE */
{
    __typeof__(set) k;
    if (held)
        return -1;
    set.rsv = (uint8_t)((seq_click ^ 1u) << 4 | 1u);
    set_t = 0;
    k = set;                             /* the second sound, in bits that were 0 until 0.17: on, one of the user's; its place; BALANCE beside the octave */
    k.rsv |= (uint8_t)(two.on << 6 | (two.at >= 0 && is_user(two.at)) << 7);
    k.spare = (uint8_t)(two.at < 0 ? 3 : is_user(two.at) ? two.at - preset_count() : two.at);
    k.oct |= (uint8_t)((two.bal & 31) << 3);
    return plat_store_save(OBJ_SETTINGS, &k, sizeof k);
}
static void stored(void)                 /* everything the flash keeps, at the start and after a restore */
{
    int i;
    if (plat_store_load(OBJ_SETTINGS, &set, sizeof set) != (int)sizeof set || set.magic != SET_MAGIC)
        settings_default();
    for (i = 0; i < NGLOB; i++)
        *gval(G_BPM + i) = (uint8_t)clamp(*gval(G_BPM + i), GDEF[i].lo, GDEF[i].hi);
    two.bal = (int8_t)clamp(((set.oct >> 3) ^ 16) - 16, -15, 15);
    set.oct = (uint8_t)clamp(set.oct & 7, 0, 4);
    two.on = set.rsv >> 6 & 1u;
    two.at = (int16_t)(set.rsv >> 7 ? preset_count() + (set.spare & 31) : !two.on && set.spare == 3 ? -1 : clamp(set.spare, 0, preset_count() - 1));
    banks_load();
    seq_restore();
    if ((set.rsv & 15u) != 1u)                    /* saved by 0.9: its 95 factory patches, then the user's */
        set.patch = (int16_t)(set.patch >= 95 ? set.patch - 95 - NUSER : 0);
    set.rsv = (uint8_t)((set.rsv & 0x30u) | 1u);
    seq_click = (uint8_t)clamp((set.rsv >> 4 & 3u) ^ 1u, 0, 2);     /* kept as what differs from IN REC */
    load_now(clamp(set.patch < 0 ? npatch() + set.patch : set.patch, 0, npatch() - 1));
    if (two.on)
        two_load();
    else
        two_end();
    if (two.at >= 0)
        scopy(two.name, name_of(two.at), NAME_LEN);
}
void app_init(void)
{
    eng_init();
    eng_two_cores = plat_cpu2_set(1) == 0;
    stored();
}
int app_backup_playing(void) { return seq_playing(); }
void app_backup_flush(void) { (void)seq_store(); }
void app_backup_hold(int on) { held = on; }
void app_backup_restored(void)
{
    ui.edited = 0;                       /* what was in hand belonged to what was replaced */
    lost_edit.full = 0;
    seq_play(0);
    seq_init();
    sq.dirty = 0;
    stored();
    globals_apply();
    dirty();
}

/* HOME + EDIT: the patch as it was stored, and back to the edit; after another patch was chosen, the edit that was lost */
static void go(int page);
static void compare(void)
{
    if (ui.edited && !(ui.fresh == 1 && lost_edit.full)) {      /* (a new or random sound not touched yet: back to the work it took the place of) */
        load_now(cur);
        app_say("ORIGINAL", "");
    } else if (lost_edit.full) {
        ui.fresh = 0;
        cur = ui.pend = lost_edit.at;
        scopy(edit.name, lost_edit.name, NAME_LEN);
        eng_load(lost_edit.p);
        ui.edited = 1;
        ui.edits = eng_edits();
        dirty();
        app_say("YOUR EDIT", "");
    } else {
        app_say("NO EDITS", "");
    }
}
static void chance(void)                 /* HOME + GLO: a new sound of the current category */
{
    PLAT_POOL static uint8_t p[NP], tmp[NP];
    int fresh = !ui.edited ? 2 : ui.fresh ? ui.fresh : 1;                /* 1: it takes the place of work, 2: of a stored patch */
    if (ui.edited && !ui.fresh)
        put_aside();                     /* one random sound after another: the work before them stays the one kept */
    preset_random(is_user(cur) && user_at(cur)->cat >= 32 ? user_at(cur)->cat - 32 : cat_of(cur), plat_ms() * 7919u + ++ui.dice, p, tmp);
    p[P_ARO] = eng_get(P_ARO);
    scopy(edit.name, "RANDOM", NAME_LEN);
    eng_load(p);
    ui.edited = 1;
    ui.fresh = fresh;
    ui.edits = eng_edits();
    go(0);
    app_say("RANDOM", "SOUND");
}
static void blank(void)                  /* HOME + SAVE: a new patch from one plain saw, and the steps on the screen */
{
    int fresh = !ui.edited ? 2 : ui.fresh ? ui.fresh : 1;
    load_now(preset_init());
    scopy(edit.name, "NEW PATCH", NAME_LEN);
    ui.edited = ui.guide = 1;
    ui.fresh = fresh;
    go(0);
    app_say("NEW", "PATCH");
}
static void tap(void)                    /* HOME + ARP: the tempo, from two taps on */
{
    uint32_t now = plat_ms(), d = now - ui.tap_t;
    char t[8] = "";
    ui.tap_t = now;
    if (d > 1500u || d < 200u) {
        ui.taps = 0;
        app_say("TAP TEMPO", "");
        return;
    }
    ui.tap_ms = ui.taps ? (ui.tap_ms * ui.taps + d) / (ui.taps + 1u) : d;
    ui.taps = ui.taps < 7u ? ui.taps + 1u : 7u;
    set.bpm = (uint8_t)clamp((int)((60000u + ui.tap_ms / 2u) / ui.tap_ms), GDEF[0].lo, GDEF[0].hi);
    set_t = now | 1u;
    globals_apply();
    itoa10(set.bpm, t);
    app_say("TEMPO", t);
    ui.dirty_cards = 1;
}

/* ------------------------------------------------------------------ input --- */
static void go(int page)
{
    ui.page = page;
    ui.metro_t = 0;
    sq.hint_t = plat_ms();
    ui.touched = -1;
    dirty();
}
static void visit(int page)              /* a page someone chose: its section opens there next time. Not TOOLS, where SAVE carries out */
{
    if (PAGE[page].gx != GX_TOOL)
        ui.at[PAGE[page].btn] = (uint8_t)page;
    go(page);
}
static int first(int btn)
{
    int i;
    for (i = 0; PAGE[i].btn != btn; i++)
        ;
    return i;
}
static void section(int btn)             /* a section where it was left; pressed again, its next group */
{
    int i, p = ui.page;
    if (btn == B_SEQ && PAGE[p].btn == btn && PAGE[(p + 1) % NPAGE].btn == btn) {
        visit(p + 1);                    /* the sequencer's: each press the next */
        return;
    }
    if (PAGE[p].btn == btn) {
        for (i = p + 1; i < NPAGE && PAGE[i].btn == btn; i++)
            if (PAGE[i].gx != PAGE[p].gx || (PAGE[i].arg != PAGE[p].arg && PAGE[p].gx != GX_SLOT) ||
                (PAGE[p].gx == GX_SLOT && PAGE[p].arg < 16 && PAGE[i].arg >= 16)) {
                visit(i);
                return;
            }
    }
    visit(PAGE[p].btn != btn && ui.at[btn] ? ui.at[btn] : first(btn));
}

static void octave(int o)
{
    char t[4];
    o = clamp(o, 0, 4);
    ui.oct_was = set.oct;
    ui.oct_did = 1;
    set.oct = (uint8_t)o;
    t[0] = o < 2 ? '-' : '+';
    t[1] = (char)('0' + (o < 2 ? 2 - o : o - 2));
    t[2] = 0;
    app_say("OCTAVE", o == 2 ? "0" : t);
}

/* HOME + OCT-: the pattern in hand emptied. Once asks, on the sequencer's own page; again, with HOME still held, does it; HOME
 * let go keeps it (input()). On a pattern just emptied it asks to bring the notes back. */
static void empty_pattern(void)
{
    char t[24] = "PATTERN ";
    itoa10(seq_cur() + 1, t + 8);
    if (!sq.ask)
        sq.ask_from = ui.page;
    if (PAGE[ui.page].gx != GX_ROLL) {
        go(first(B_SEQ));
    }
    ui.dirty_pic = ui.dirty_cards = 1;
    if (sq.ask && sq.ask_pat != seq_cur())
        sq.ask = 0;                      /* the next one came in the meantime: asked again */
    if (!sq.ask) {
        sq.ask_pat = seq_cur();
        sq.ask = seq_used(0) ? 1 : seq_used(1) ? 2 : 0;
        if (sq.ask)
            app_say(sq.ask == 1 ? "EMPTY IT?" : "NOTES BACK?", "OCT- AGAIN");
        else
            app_say(t, "IS EMPTY");
        return;
    }
    if (sq.ask == 1)
        seq_tool(TL_CLEAR);
    else
        seq_undo();
    app_say(t, sq.ask == 1 ? "EMPTIED" : "IS BACK");
    sq.ask = sq.ncut = 0;
    sq_changed();
}

static void step_oct(int back)           /* OCT- and OCT+ on SEQUENCE, when nothing records */
{
    char t[12] = "";
    if (!back) {
        ui.oct_did = (uint8_t)(step_cut(t) ? 2u : 0u);
        app_say(ui.oct_did ? "REMOVED" : "NO NOTE", ui.oct_did ? t : "HERE");
    } else {
        ui.oct_did = (uint8_t)(step_uncut() ? 3u : 0u);
        if (ui.oct_did)
            ss()->note[1] ? scat(t, "CHORD") : note_name(ss()->note[0], t);
        app_say(ui.oct_did ? "PUT BACK" : "NOTHING", ui.oct_did ? t : "TO PUT BACK");
    }
    ui.touched = -1;
    sq.hint_t = plat_ms();
    ui.dirty_pic = ui.dirty_cards = 1;
}
static void press_btn(uint32_t k)
{
    if (k == B_OCTDN || k == B_OCTUP) {
        ui.oct_t = plat_ms();
        ui.oct_did = 0;
    }
    if (k != B_OCTDN)
        sq.ask = 0;
    if (k != B_HOME)
        ui.home_used = 1;
    if (k != B_HOME && !(ui.btn >> B_HOME & 1u))
        ui.guide = 0;
    if (ui.btn >> B_HOME & 1u) {         /* HOME held */
        if (k == B_ARP || k == B_EDIT || k == B_GLO) {
            k == B_ARP ? tap() : k == B_EDIT ? compare() : chance();
            return;
        }
        if (k == B_SAVE) {
            blank();
            return;
        }
        if (k == B_SEL) {                /* two sounds: the sequencer keeps this one; or one again */
            two.on ? two_end() : two_give();
            two_say();
            return;
        }
        if (k == B_OCTDN) {
            empty_pattern();
            return;
        }
        if (k == B_OCTUP) {              /* the metronome, on or off */
            seq_click = (uint8_t)((seq_click + 1) % 3);    /* while recording, while playing too, off */
            if (seq_click && !seq_playing())
                seq_beat = 2;                              /* as it sounds */
            app_say("METRONOME", seq_click ? N_CLICK[seq_click] : "OFF");
            set_t = ui.metro_t = plat_ms() | 1u;
            ui.dirty_pic = 1;
            ui.dirty_cards = 1;
            return;
        }
    }
    switch (k) {
    case B_HOME:                         /* home as it is let go, if no other button came (input()) */
        ui.home_t = plat_ms();
        ui.home_used = 0;
        if ((ui.keys_btn >> B_OCTUP | ui.keys_btn >> B_OCTDN) & 1u && ui.home_t - ui.oct_t < 300u) {     /* OCT a moment before HOME: together */
            int was = ui.keys_btn >> B_OCTUP & 1u ? B_OCTUP : B_OCTDN;
            char t[12];
            if (ui.oct_did == 1u)
                set.oct = ui.oct_was;
            else if (ui.oct_did == 2u)
                (void)step_uncut();
            else if (ui.oct_did == 3u)
                (void)step_cut(t);
            else if (ui.oct_did == 4u)
                seq_undo();
            else if (ui.oct_did >= 5u) {
                seq_cursor = ui.oct_at;
                if (ui.oct_did == 6u)
                    ss()->flags = ui.oct_fl;
            }
            ui.btn |= 1u << B_HOME;
            press_btn((uint32_t)was);
        }
        break;
    case B_SEL:
    case B_EDIT:
    case B_ENV:
    case B_LFO:
    case B_FX:
    case B_GLO: section((int)k); break;
    case B_ARP:                          /* on and shown; pressed again on its page, off */
        if (PAGE[ui.page].btn == B_ARP || !eng_get(P_ARO)) {
            eng_set(P_ARO, !eng_get(P_ARO));
            ui.edited = 1;
        }
        if (PAGE[ui.page].btn != B_ARP)
            section(B_ARP);
        app_say("ARP", eng_get(P_ARO) ? "ON" : "OFF");
        ui.dirty_pic = 1;
        break;
    case B_SEQ:                          /* the sequencer's pages; with HOME held, latch; with an ANIMATE on, that one stays */
        if (!(ui.btn >> B_HOME & 1u)) {
            section(B_SEQ);
        } else if (ui.ani[0] || ui.ani[1]) {
            ui.lock[0] |= ui.ani[0];
            ui.lock[1] |= ui.ani[1];
            app_say("ANIMATE", "HOLD");
        } else {
            int on = !eng_latched();
            eng_latch(on);
            app_say("LATCH", on ? "ON" : "OFF");
        }
        break;
    case B_PLAY:
    case B_REC: {
        int a = k == B_REC;
        if (ui.btn >> B_HOME & 1u) {     /* HOME held: ANIMATE, for as long as this one is down */
            if (ui.lock[a])
                ui.lock[a] = 2;          /* pressed again: let go on release */
            ui.ani[a] = 1;
            eng_animate(a, 1);
        } else if (!a) {
            char t[8] = "";
            seq_play(!seq_playing());
            itoa10(seq_cur() + 1, t);
            if (seq_playing() && seq_recording() && seq_click)
                app_say("RECORDS AFTER", "4 BEATS");
            else if (seq_playing() && eng_following())
                app_say("PLAYS ON", "THE NEXT BAR");
            else
                app_say(seq_playing() ? "PLAY PATTERN" : "STOP", seq_playing() ? t : "");
        } else {
            seq_rec(!seq_recording());
            if (seq_recording() && !seq_playing()) {     /* an empty pattern is written from its first step */
                int i = 0;
                while (i < sp()->len && !(sp()->s[i].flags & ST_ON))
                    i++;
                if (i == sp()->len)
                    seq_cursor = 0;
            }
            if (seq_recording() && !seq_playing() && PAGE[ui.page].btn != B_SEQ)
                visit(first(B_SEQ));     /* the steps, to see them being written */
            app_say("REC", !seq_recording() ? "OFF" : seq_playing() ? "LIVE" : "STEP BY STEP");
        }
        ui.dirty_pic = 1;
        break;
    }
    case B_SAVE:
        if (PAGE[ui.page].gx == GX_SAVE)
            save_commit();
        else if (PAGE[ui.page].gx == GX_TOOL) {
            if (sq.tool == TL_UNDO && seq_undo_of() >= 0)
                sq.dirty |= 1u << seq_undo_of();
            seq_tool(sq.tool);
            sq.ncut = 0;
            if (sq.tool != TL_COPY && sq.tool != TL_UNDO)
                sq_changed();
            app_say("DONE", N_TOOL[sq.tool]);
        } else if (PAGE[ui.page].gx == GX_CHORD) {
            app_say("CHORD: ALL PATCHES", "NOT SAVED");
        } else if (PAGE[ui.page].btn == B_SEQ) {
            app_say("PATTERNS", seq_store() ? "NOT SAVED" : "SAVED");
        }
        else if (PAGE[ui.page].gx == GX_SET) {
            set.magic = SET_MAGIC;
            set.patch = (int16_t)(is_user(cur) ? cur - npatch() : cur);
            app_say("SETTINGS", settings_store() == 0 ? "SAVED" : "FAILED");
        } else
            save_begin();
        break;
    case B_OCTDN:
        if (seq_recording() && !seq_playing()) {                 /* step recording: back a step, or a rest */
            ui.oct_at = seq_cursor;
            ui.oct_did = 5;
            seq_cursor = (seq_cursor + sp()->len - 1) % sp()->len;
            ui.dirty_pic = ui.dirty_cards = 1;
            break;
        }
        if (seq_recording()) {           /* live: held, the steps that pass are emptied (input()) */
            app_say("ERASE", "HOLD");
            break;
        }
        if (PAGE[ui.page].gx == GX_ROLL) {
            step_oct(0);
            break;
        }
        octave(ui.btn >> B_OCTUP & 1u ? 2 : set.oct - 1); break;
    case B_OCTUP:
        if (seq_recording() && !seq_playing()) {
            ui.oct_at = seq_cursor;
            ui.oct_fl = ss()->flags;
            ui.oct_did = 6;
            seq_rest();
            break;
        }
        if (seq_recording()) {
            if (seq_undo_of() >= 0)
                sq.dirty |= 1u << seq_undo_of();
            seq_undo();
            ui.oct_did = 4;
            app_say("UNDO", "");
            break;
        }
        if (PAGE[ui.page].gx == GX_ROLL) {
            step_oct(1);
            break;
        }
        octave(ui.btn >> B_OCTDN & 1u ? 2 : set.oct + 1); break;
    default:;
    }
}

static void save_turn(int k, int d)
{
    static const char CH[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-+.";
    if (k == EN_PRESET || k == EN_SELECT) {
        ui.save_slot = clamp(ui.save_slot + d, 0, NUSER - 1);
    } else if (k == EN_K1) {
        ui.save_pos = clamp(ui.save_pos + d, 0, NAME_LEN - 2);
    } else if (k == EN_K2) {
        int i, c, n = (int)sizeof CH - 1;
        for (i = 0; i < ui.save_pos; i++)
            if (!ui.save_name[i])
                ui.save_name[i] = ' ';
        for (c = 0; c < n && CH[c] != ui.save_name[ui.save_pos]; c++)
            ;
        c = c == n ? 0 : c;
        ui.save_name[ui.save_pos] = CH[((c + d) % n + n) % n];
    } else if (k == EN_K3) {
        ui.save_cat = clamp(ui.save_cat + d, 0, NCAT - 1);
    } else if (k == EN_K4) {
        ui.save_del = d > 0;
        app_say(ui.save_del ? "ERASE" : "KEEP", ui.save_del ? user_at(preset_count() + ui.save_slot)->name[0] ? user_at(preset_count() + ui.save_slot)->name : "AN EMPTY PLACE" : "");
    }
    dirty();
}

static const uint8_t WK[16] = PLAT_WHITE_KEYS, BK[11] = PLAT_BLACK_KEYS;
static int view_bar(void);
/* STEP KEYS: a white key is a step, on or off as it is let go; held, the knobs change that step. Black keys 1-4: the bars */
static void step_keys(uint32_t keys)
{
    int i;
    for (i = 0; i < 16; i++) {
        uint32_t bit = 1u << WK[i];
        int n = view_bar() * 16 + i;
        if ((keys & bit) && !((ui.keys | ui.stepk) & bit)) {
            ui.stepk |= bit;
            if (n < sp()->len && sq.hold < 0) {
                sq.hold = n;
                sq.used = 0;
                seq_cursor = n;
                sq.view_t = plat_ms();
                ui.dirty_cards = ui.dirty_pic = 1;
            }
        } else if (!(keys & bit) && (ui.stepk & bit)) {
            int first = sq.hold >= 0 && sq.hold % 16 == i;
            ui.stepk &= ~bit;
            if (first || n < sp()->len) {
                step_t *s = &sp()->s[first ? sq.hold : n];
                if (!first || !sq.used) {
                    if (!s->note[0])
                        s->note[0] = (uint8_t)seq_quant(sp(), sq.last);
                    s->flags ^= ST_ON;
                    sq_changed();
                }
                if (first)
                    sq.hold = -1;
                sq.view_t = plat_ms();
                ui.dirty_cards = ui.dirty_pic = 1;
            }
        }
    }
    for (i = 0; i < 11; i++) {
        uint32_t bit = 1u << BK[i];
        if ((keys & bit) && !((ui.keys | ui.stepk) & bit)) {
            ui.stepk |= bit;
            if (i < 4 && i * 16 < sp()->len) {
                seq_cursor = i * 16;
                sq.view_t = plat_ms();
                ui.dirty_cards = ui.dirty_pic = 1;
            }
        } else if (!(keys & bit)) {
            ui.stepk &= ~bit;
        }
    }
}

static void input(void)
{
    uint32_t keys, btn = plat_buttons(), k, now = plat_ms(), lit, low = 53u + 12u * set.oct - 24u;
    int e;
    touch_poll();
    keys = touch_keys();
    seq_erase(seq_recording() && seq_playing() && (btn >> B_OCTDN & 1u) && !(btn >> B_HOME & 1u));
    if (sq.ask && !(btn >> B_HOME & 1u)) {
        app_say(sq.ask == 1 ? "NOTHING ERASED" : "NOTHING CHANGED", "");
        sq.ask = 0;
        if (sq.ask_from != ui.page)
            go(sq.ask_from);             /* where it was asked */
        ui.dirty_pic = 1;
    }
    if (sq.hear_t && now - sq.hear_t > 260u)
        hear_off();
    if (PAGE[ui.page].gx == GX_TRIG) {
        step_keys(keys);
        keys &= ~ui.stepk;               /* (a key held since another page still sounds, and is let go below) */
    } else {
        sq.hold = -1;
        ui.stepk &= keys;
        keys &= ~ui.stepk;
    }
    for (k = 0; k < NKEYS; k++) {
        uint32_t bit = 1u << k;
        if ((keys & bit) && !(ui.keys & bit)) {
            uint32_t v = touch_vel(k);
            if (ui.pend != cur)
                load_now(ui.pend);       /* played before the knob had rested: with the patch it shows */
            int n = clamp((int)(low + k), 0, 127);
            ui.note[k] = (int8_t)n;
            ui.prs[k] = 0;
            eng_note(n, (int)(v ? v : 1u));
            ui.sent = set.keys ? ui.sent | bit : ui.sent & ~bit;
            if (set.keys)
                plat_midi_send(0x09u | 0x90u << 8 | (uint32_t)n << 16 | (v ? v : 1u) << 24, TO_USB);
        } else if (!(keys & bit) && (ui.keys & bit)) {
            eng_note(ui.note[k], 0);
            if (ui.sent & bit)
                plat_midi_send(0x08u | 0x80u << 8 | (uint32_t)ui.note[k] << 16, TO_USB);
        } else if ((keys & bit) && touch_pressure(k) != ui.prs[k]) {
            ui.prs[k] = touch_pressure(k);
            eng_pressure(ui.note[k], ui.prs[k]);
            if (set.keys)
                plat_midi_send(0x0Au | 0xA0u << 8 | (uint32_t)ui.note[k] << 16 | (uint32_t)ui.prs[k] << 24, TO_USB);
        }
    }
    ui.keys_btn = btn;
    if ((btn >> B_HOME & 1u) && !(ui.btn >> B_HOME & 1u)) {               /* first, so that one that comes with it finds it held */
        uint32_t with = btn & ~ui.btn;
        press_btn(B_HOME);
        ui.btn |= 1u << B_HOME;
        if (ui.home_used)
            ui.btn |= with & (1u << B_OCTUP | 1u << B_OCTDN);
    } else if (!(btn >> B_HOME & 1u) && (ui.btn >> B_HOME & 1u)) {
        if (!ui.home_used)
            go(0);
        ui.dirty_pic = ui.dirty_top = 1;
    }
    for (k = 0; k < NB; k++)
        if (k != B_HOME && (btn >> k & 1u) && !(ui.btn >> k & 1u))
            press_btn(k);
    for (k = 0; k < 2u; k++) {           /* ANIMATE is on while it is held, or locked by SEQ */
        uint32_t b = k ? B_REC : B_PLAY;
        if (!(btn >> b & 1u) && (ui.btn >> b & 1u) && ui.ani[k]) {
            ui.ani[k] = 0;
            if (ui.lock[k] == 2u)
                ui.lock[k] = 0;
            if (!ui.lock[k])
                eng_animate((int)k, 0);
        }
    }
    for (k = 0; k < NE; k++) {
        int fast, id;
        if ((e = plat_enc((int)k)) == 0)
            continue;
        fast = now - ui.enc_t[k] < 45u || e > 2 || e < -2;
        ui.enc_t[k] = now;
        if (PAGE[ui.page].gx == GX_SAVE) {
            save_turn((int)k, e);
            continue;
        }
        if (k == EN_PRESET) {
            choose(ui.pend + e);
        } else if (k == EN_SELECT) {
            if (ui.page == 0) {          /* HOME: the next category's first patch */
                int c = cat_of(ui.pend), i = ui.pend;
                if (e > 0) {
                    while (i < npatch() && cat_of(i) == c)
                        i++;
                    choose(i % npatch());                  /* after the last, the first */
                } else {
                    while (i >= 0 && cat_of(i) == c)
                        i--;
                    if (i < 0)
                        i = npatch() - 1;
                    c = cat_of(i);
                    while (i > 0 && cat_of(i - 1) == c)
                        i--;
                    choose(i);
                }
            } else {                     /* the section's pages */
                int p = ui.page, b = PAGE[p].btn;                /* round and round in the section */
                if (e > 0) {
                    if (++p == NPAGE || PAGE[p].btn != b)
                        for (p = 0; PAGE[p].btn != b; p++)
                            ;
                } else if (PAGE[--p].btn != b) {
                    for (p = NPAGE - 1; PAGE[p].btn != b; p--)
                        ;
                }
                visit(p);
            }
        } else if (k == EN_ALGO) {
            char t[16];
            turn(P_FRQ, e, fast);
            value_text(P_FRQ, t);
            app_say("FILTER", t);
            if (PAGE[ui.page].gx == GX_FILT)
                ui.dirty_pic = 1;
        } else {
            id = card_id((int)(k - EN_K1));
            if (id != G_NONE) {
                turn(id, e, fast);
                sq.used = 1;
                ui.touched = (int)(k - EN_K1);
                ui.touched_t = now;
                ui.dirty_cards = ui.dirty_pic = ui.dirty_top = 1;
            }
        }
    }
    ui.keys = keys;
    ui.btn = btn;
    lit = 1u << PAGE[ui.page].btn;
    if (eng_get(P_ARO))
        lit |= 1u << B_ARP;
    else
        lit &= ~(1u << B_ARP);
    if (seq_playing())
        lit |= ui.lock[0] || ui.ani[0] ? 1u << B_PLAY | LED_PLAY_GREEN : LED_PLAY_GREEN;
    else if (ui.lock[0] || ui.ani[0])
        lit |= 1u << B_PLAY;
    if (seq_recording() || ui.lock[1] || ui.ani[1])
        lit |= 1u << B_REC;
    if (PAGE[ui.page].gx == GX_SAVE ? now / 250u & 1u : ui.edited || sq.dirty)                /* something to keep; on its page it blinks */
        lit |= 1u << B_SAVE;
    if (PAGE[ui.page].gx == GX_TRIG) {   /* the keys show the steps, the one playing blinks through */
        uint32_t on = 0, there = 0;
        int bar = view_bar(), i;
        for (i = 0; i < 16; i++) {
            int n = bar * 16 + i;
            if (n < sp()->len)
                there |= 1u << WK[i];
            if (n < sp()->len && (((sp()->s[n].flags & ST_ON) != 0) != (n == seq_step())))
                on |= 1u << WK[i];
        }
        for (i = 0; i < 4; i++)
            if (i < (sp()->len + 15) / 16)
                there |= 1u << BK[i];
        on |= 1u << BK[bar];
        plat_lights(lit, on, ~lit & ((1u << NB) - 1u), there & ~on, 1);
    } else {
        plat_lights(lit, keys | eng_sounding((int)low), ~lit & ((1u << NB) - 1u), 0, 1);
    }
}

void app_input_only(void) { input(); }

/* ---------------------------------------------------------------- drawing --- */
static void rtext(int x, int y, const felucca_font_t *f, const char *s, uint16_t c) { cv_text(x - text_w(f, s), y, f, s, c); }
static void ctext(int x, int y, const felucca_font_t *f, const char *s, uint16_t c) { cv_text(x - text_w(f, s) / 2, y, f, s, c); }

/* a knob's ring: 270 degrees, lit from its start (or its middle) to the value v, 0..1 */
static void ring(int cx, int cy, float v, int bi, uint16_t on)
{
    int i;
    float a0 = bi ? fm_minf(v, 0.5f) : 0.0f, a1 = bi ? fm_maxf(v, 0.5f) : v;
    for (i = 0; i <= 72; i++) {
        float t = (float)i * (1.0f / 72.0f), a = (0.625f - 0.75f * t) * FM_TWO_PI, c = fm_cosf(a), s = -fm_sinf(a);
        uint16_t col = t >= a0 - 0.001f && t <= a1 + 0.001f ? on : K_LINE;
        int r;
        for (r = 26; r <= 32; r++)       /* half pixels: two rows thick, no holes */
            cv_pset(cx + (int)(c * (float)r * 0.5f + (c < 0.0f ? -0.5f : 0.5f)), cy + (int)(s * (float)r * 0.5f + (s < 0.0f ? -0.5f : 0.5f)), col);
    }
    {
        float a = (0.625f - 0.75f * v) * FM_TWO_PI, c = fm_cosf(a), s = -fm_sinf(a);
        cv_line(cx + (int)(c * 5.0f), cy + (int)(s * 5.0f), cx + (int)(c * 11.0f), cy + (int)(s * 11.0f), K_TEXT);
        cv_line(cx + 1 + (int)(c * 5.0f), cy + (int)(s * 5.0f), cx + 1 + (int)(c * 11.0f), cy + (int)(s * 11.0f), K_TEXT);
    }
}

static void draw_help(void);
static void draw_map(void);
static void draw_cards(void)
{
    int i;
    uint32_t now = plat_ms();
    cv_begin(240, 72, K_BG);
    cv_rect(0, 0, 240, 1, K_STEEL);
    if (PAGE[ui.page].gx == GX_SAVE) {   /* the same four knobs as everywhere, for the name */
        static const char *const L[4] = {"LETTER", "CHANGE", "TYPE", "SAVE KEY"};
        for (i = 0; i < 4; i++) {
            char t[16] = "";
            int cx = 30 + 60 * i;
            const felucca_font_t *f;
            if (i == 0)
                itoa10(ui.save_pos + 1, t);
            else if (i == 1) {
                t[0] = ui.save_name[ui.save_pos] ? ui.save_name[ui.save_pos] : ' ';
                t[1] = 0;
            } else
                scopy(t, i == 2 ? CAT_NAME[ui.save_cat] : ui.save_del ? "ERASES" : "KEEPS", 16);
            f = text_w(&FONT_B, t) <= 54 ? &FONT_B : &FONT_XS;
            ctext(cx, 5, &FONT_XS, L[i], K_LABEL);
            cv_rect(cx - 28, 24, 56, 25, i == 3 && ui.save_del ? K_LAMP2 : K_DEEP);
            ctext(cx, f == &FONT_B ? 28 : 30, f, t, K_TEXT);
        }
    }
    for (i = 0; i < 4; i++) {
        int id = card_id(i), cx = 30 + 60 * i, hot = ui.touched == i && now - ui.touched_t < 1200u, lo, hi, raw, list, bi = 0;
        char t[16] = "";
        if (id == G_NONE)
            continue;
        ctext(cx, 5, &FONT_XS, label_of(id), hot ? K_LAMP : K_LABEL);
        value_text(id, t);
        if (id >= QS_STEP) {
            list = q_range(id, &lo, &hi, &raw);
            bi = id == QP_TRANS || id >= QO_TUNE1;
        } else if (id >= G_BPM) {
            lo = GDEF[id - G_BPM].lo;
            hi = GDEF[id - G_BPM].hi;
            raw = *gval(id);
            list = hi - lo <= 20;
            bi = id == G_TUNE;
        } else {
            lo = PARAM[id].lo;
            hi = PARAM[id].hi;
            raw = eng_get(id);
            list = PARAM[id].kind == K_ENUM;
            bi = PARAM[id].kind == K_BI || PARAM[id].kind == K_SEMI || PARAM[id].kind == K_CENT;
        }
        if (!list) {
            ring(cx, 36, hi > lo ? (float)(raw - lo) / (float)(hi - lo) : 0.0f, bi, hot ? K_LAMP : K_STEEL);
            ctext(cx, 54, &FONT_S, t, K_TEXT);
        } else {                         /* a choice: its name, and where it is in the list */
            const felucca_font_t *f = text_w(&FONT_B, t) <= 57 ? &FONT_B : &FONT_XS;
            cv_rect(cx - 28, 24, 56, 25, hot ? K_LAMP2 : K_DEEP);
            ctext(cx, f == &FONT_B ? 28 : 30, f, t, K_TEXT);
            cv_rect(cx - 28, 55, 56, 2, K_LINE);
            cv_rect(cx - 28 + (raw - lo) * 50 / (hi - lo ? hi - lo : 1), 54, 6, 4, hot ? K_LAMP : K_STEEL);
        }
    }
    cv_blit(0, 168);
    if (ui.page)
        draw_help();
}

static void lamps(int x, int y)          /* the active voices, eight lamps as on the original */
{
    int i;
    for (i = 0; i < 8; i++) {
        float e = eng_env(i);
        cv_rect(x + i * 13, y, 9, 5, e > 0.35f ? K_LAMP : e > 0.004f ? K_LAMP2 : K_LINE);
    }
}

static void draw_top(void)
{
    char t[24];
    int show = ui.pend, n;
    const page_t *p = &PAGE[ui.page];
    if (ui.page == 0) {
        const char *nm = ui.pend == cur ? edit.name : name_of(ui.pend);
        cv_begin(240, 78, K_BG);
        cv_rect(0, 0, 240, 2, K_STEEL);
        n = cv_text(8, 7, &FONT_B, CAT_NAME[cat_of(show)], K_LAMP);
        if (is_user(show) && user_at(show)->name[0] && user_cat(show) != CAT_USER)
            n = cv_text(n + 6, 9, &FONT_XS, CAT_NAME[user_cat(show)], K_STEEL);
        itoa10(is_user(show) ? show - preset_count() + 1 : show + 1, t);
        cv_text(n + 8, 9, &FONT_XS, t, K_LABEL);
        if (ui.msg_until) {
            rtext(232, 7, &FONT_B, ui.msg[1], K_TEXT);
            rtext(226 - text_w(&FONT_B, ui.msg[1]), 9, &FONT_XS, ui.msg[0], K_LABEL);
        } else {
            itoa10((int)(eng_bpm_now() + 0.5f), t);
            n = 232 - text_w(&FONT_XS, t);
            cv_text(n, 9, &FONT_XS, t, K_LABEL);
            if (eng_get(P_ARO))
                rtext(n -= 8, 9, &FONT_XS, "ARP", K_LAMP), n -= text_w(&FONT_XS, "ARP");
            if (eng_global()->chord)
                rtext(n -= 8, 9, &FONT_XS, "CHORD", K_LAMP), n -= text_w(&FONT_XS, "CHORD");
            if (eng_latched())
                rtext(n -= 8, 9, &FONT_XS, "LATCH", K_LAMP), n -= text_w(&FONT_XS, "LATCH");
            if (seq_playing() || seq_recording())
                rtext(n - 8, 9, &FONT_XS, seq_recording() ? "REC" : "SEQ", K_LAMP);
        }
        cv_text(8, 27, text_w(&FONT_L, nm) <= 226 ? &FONT_L : &FONT_M, nm, K_TEXT);
        lamps(8, 68);
        if (seq_recording())
            rtext(232, 63, &FONT_XS, seq_playing() ? "OCT- ERASE  OCT+ UNDO" : "OCT+ REST  OCT- BACK", K_LAMP);
        else if (ui.edited)
            rtext(232, 63, &FONT_XS, "EDITED: PRESS SAVE", K_LAMP);
        else if (two.on)
            rtext(232 - text_w(&FONT_XS, two.name), 63, &FONT_XS, "SEQ: ", K_STEEL), rtext(232, 63, &FONT_XS, two.name, K_LAMP);
        else
            rtext(232, 63, &FONT_XS, "HOLD HOME: MORE", K_STEEL);
        cv_blit(0, 0);
        return;
    }
    cv_begin(240, 34, K_BG);
    cv_rect(0, 0, 240, 2, K_STEEL);
    if (ui.msg_until) {
        n = cv_text(8, 10, &FONT_S, ui.msg[0], K_LABEL);
        cv_text(n + 8, 10, &FONT_B, ui.msg[1], K_LAMP);
    } else {
        int a = ui.page, b = ui.page, i;
        n = cv_text(8, 10, &FONT_B, p->title, K_TEXT);
        if (p->btn == B_SEQ) {           /* the pattern, and what it is doing */
            itoa10(seq_cur() + 1, t);
            n = cv_text(n + 8, 10, &FONT_B, t, K_LAMP);
            if (seq_recording())
                cv_text(n + 8, 12, &FONT_XS, seq_playing() ? "REC" : "STEP REC", K_LAMP);
            else if (seq_playing())
                cv_text(n + 8, 12, &FONT_XS, "PLAY", K_LABEL);
        }
        while (a > 0 && PAGE[a - 1].btn == p->btn)
            a--;
        while (b < NPAGE - 1 && PAGE[b + 1].btn == p->btn)
            b++;
        if (b - a > 13) {
            itoa10(ui.page - a + 1, t);
            scat(t, "/");
            itoa10(b - a + 1, t + (ui.page - a + 1 > 9 ? 3 : 2));
            rtext(232, 12, &FONT_XS, t, K_LABEL);
        } else {
            for (i = a; i <= b; i++)
                cv_rect(232 - (b - i) * 7 - 4, 17, 4, 4, i == ui.page ? K_LAMP : K_LINE);
        }
    }
    cv_blit(0, 0);
    draw_map();
}

/* the ridges: the output's waves one behind another, the newest in front */
#define NR 9
#define NX 60
static int8_t ridge[NR][NX];
static const char *help_of(int id);
static void draw_ridges(void)
{
    int r, x, i;
    if (scope_n >= NSCOPE) {
        for (r = NR - 1; r > 0; r--)
            for (x = 0; x < NX; x++)
                ridge[r][x] = ridge[r - 1][x];
        for (x = 0; x < NX; x++) {       /* faded to the edges, lifted: slopes meeting in peaks */
            float w = fm_sinf(((float)x + 0.5f) * (FM_PI / (float)NX));
            ridge[0][x] = (int8_t)(int32_t)(w * w * fm_fabsf((float)scope[x * 2]) * 0.42f);
        }
        scope_n = NSCOPE + 1;            /* ask for the next */
    }
    cv_begin(240, 88, K_BG);
    for (r = NR - 1; r >= 0; r--) {
        int base = 85 - r * 6, inset = r * 5, wd = 240 - 2 * inset, px = 0, py = 0;
        uint16_t c = r == 0 ? K_LAMP : r < 3 ? K_TEXT : r < 6 ? K_STEEL : K_LINE;
        for (x = 0; x < NX; x++) {
            int sx = inset + x * wd / (NX - 1), sy = base - (int)ridge[r][x] * (NR + 3 - r) / (NR + 3);
            if (x) {
                for (i = px; i <= sx; i++) {     /* what lies behind this ridge is hidden by it */
                    int yy = sx > px ? py + (sy - py) * (i - px) / (sx - px) : sy;
                    cv_rect(i, yy, 1, base - yy + 2, K_BG);
                }
                cv_line(px, py, sx, sy, c);
            }
            px = sx;
            py = sy;
        }
    }
    if (ui.touched >= 0 && plat_ms() - ui.touched_t < 1600u)                    /* a macro in hand: what it does */
        cv_text(8, 1, &FONT_XS, help_of(card_id(ui.touched)), K_TEXT);
    cv_blit(0, 79);
}

/* a curve of n points y[] (0..1, 0 below) across a box, filled to its foot */
static void plot(const float *y, int n, int x0, int y0, int w, int h, uint16_t c, uint16_t fill)
{
    int i, px = 0, py = 0;
    for (i = 0; i < n; i++) {
        int x = x0 + i * (w - 1) / (n - 1), v = y0 + h - 1 - (int)(fm_clampf(y[i], 0.0f, 1.0f) * (float)(h - 1)), k;
        if (i) {
            if (fill)
                for (k = px; k < x; k++)
                    cv_rect(k, py + (v - py) * (k - px) / (x - px), 1, y0 + h - (py + (v - py) * (k - px) / (x - px)), fill);
            cv_line(px, py, x, v, c);
            cv_line(px, py + 1, x, v + 1, c);
        }
        px = x;
        py = v;
    }
}

static void pic_wave(int o)
{
    static float y[112];
    int i, b = P_O1RNG + (o < 3 ? o : 0) * OSZ, w = eng_get(b + 3);
    float sh = ((float)eng_get(b + 7) - 64.0f) * (1.0f / 63.0f), vs = 1.0f + (float)eng_get(b + 10) * (1.0f / 16.0f), mx = 0.01f;
    if (o == 3) {                        /* COMMON: how far the voices sit from each other */
        for (i = 0; i < 8; i++) {
            float d = ((float)eng_get(P_DIV) + (float)eng_get(P_DRF)) * (1.0f / 254.0f);
            int dy = (int)(d * 30.0f * fm_sinf((float)i * 2.4f + (float)plat_ms() * 0.0006f));
            cv_rect(24 + i * 25, 47, 18, 1, K_LINE);
            cv_rect(24 + i * 25, 45 + dy, 18, 4, K_LAMP);
        }
        return;
    }
    if (w == W_MORE)
        wt_wave(eng_get(b + 4), (fm_clampf(sh, -1.0f, 1.0f) + 1.0f) * 2.0f, y, 56);
    for (i = 111; i >= 0; i--) {
        float p = (float)i * (2.0f / 111.0f), t, v;
        p -= p >= 1.0f ? 1.0f : 0.0f;
        t = p * vs;
        t -= (float)(int)t;
        switch (w) {
        case W_SINE: v = fm_sinf(FM_TWO_PI * (t + 0.42f * sh * fm_sinf(FM_TWO_PI * t))); break;
        case W_TRI:
            v = t < 0.25f ? 4.0f * t : t < 0.75f ? 2.0f - 4.0f * t : 4.0f * t - 4.0f;
            if (sh >= 0.0f)
                v = fm_clampf(v * (1.0f + sh * 9.0f), -1.0f, 1.0f);
            else
                v = fm_sinf(v * (1.0f - 3.2f * sh) * FM_PI * 0.5f);
            break;
        case W_SAW: {
            float a = t + 0.5f * fm_fabsf(sh);
            a -= (float)(int)a;
            v = fm_fabsf(sh) > 0.01f ? t + a - 1.0f : 2.0f * t - 1.0f;
            break;
        }
        case W_PULSE: v = t < 0.5f - 0.47f * sh ? 0.9f : -0.9f; break;
        default: v = y[(int)(t * 55.9f)];
        }
        if (w == W_MORE && i < 56)
            break;
        y[i] = v;
    }
    if (w == W_MORE)
        for (i = 0; i < 56; i++)
            y[i] = y[i + 56 > 111 ? 111 : i + 56];
    for (i = 0; i < 112; i++)
        mx = fm_maxf(mx, fm_fabsf(y[i]));
    for (i = 0; i < 112; i++)
        y[i] = 0.5f + 0.46f * y[i] / mx;
    cv_rect(8, 47, 224, 1, K_LINE);
    plot(y, 112, 8, 8, 224, 78, K_TEXT, 0);
    if (w == W_MORE)
        cv_text(8, 2, &FONT_XS, PARAM[b + 4].names[eng_get(b + 4)], K_STEEL);
}

static void pic_filter(void)
{
    static float y[80];
    int i, sh = eng_get(P_FSH), f24 = eng_get(P_FSL);
    float fc = (float)eng_get(P_FRQ) * (10.25f / 255.0f), res = (float)eng_get(P_RES) * (1.0f / 127.0f);
    float k2 = fm_maxf((f24 ? 0.80f : 1.42f) * fm_powf(1.0f - res, 1.45f), 0.03f), k1 = 1.85f - 0.75f * res;
    char t[16];
    for (i = 0; i < 80; i++) {
        float x = fm_exp2f((float)i * (10.25f / 79.0f) - fc), n = 1.0f, a = 1.0f - x * x, d;
        d = a * a + k2 * k2 * x * x;
        n = sh == F_LP ? 1.0f : sh == F_BP ? k2 * k2 * x * x : x * x * x * x;
        n /= d;
        if (f24) {
            d = a * a + k1 * k1 * x * x;
            n *= (sh == F_LP ? 1.0f : sh == F_BP ? k1 * k1 * x * x : x * x * x * x) / d;
        }
        y[i] = 0.62f + 1.505f * fm_log2f(n + 1e-9f) * 2.0f / 60.0f;      /* 60 dB high, 0 dB at 0.62 */
    }
    for (i = 1; i < 5; i++)
        cv_rect(8 + i * 45, 6, 1, 84, K_DEEP);
    plot(y, 80, 8, 6, 224, 84, K_TEXT, K_DEEP);
    i = 8 + (int)(fc * (223.0f / 10.25f));
    cv_rect(i, 6, 1, 84, K_LAMP);
    value_text(P_FRQ, t);
    scat(t, " Hz");
    if (i < 130)
        rtext(232, 4, &FONT_B, t, K_LAMP);
    else
        cv_text(10, 4, &FONT_B, t, K_LAMP);
}

static void pic_env(int e)
{
    int b = P_EAA + e * ESZ, i, x[6], y[6];
    float w[5], s = (float)eng_get(b + 3) * (1.0f / 127.0f);
    w[0] = 4.0f + (float)eng_get(b) * 0.42f;
    w[1] = (float)eng_get(b + 1) * 0.14f;
    w[2] = 4.0f + (float)eng_get(b + 2) * 0.42f;
    w[3] = 34.0f;
    w[4] = 4.0f + (float)eng_get(b + 4) * 0.42f;
    x[0] = 8;
    for (i = 0; i < 5; i++)
        x[i + 1] = x[i] + (int)w[i];
    y[0] = 88;
    y[1] = y[2] = 8;
    y[3] = y[4] = 88 - (int)(s * 80.0f);
    y[5] = 88;
    cv_rect(8, 88, 224, 1, K_LINE);
    for (i = 0; i < 5; i++) {
        int k, n = x[i + 1] - x[i], px = x[i], py = y[i];
        for (k = 1; k <= n; k++) {       /* the curves as they sound: quick, then easing */
            float u = (float)k / (float)n, c = i == 0 ? 1.0f - (1.0f - u) * (1.0f - u) * (0.6f + 0.4f * (1.0f - u)) : i == 2 || i == 4 ? 1.0f - (1.0f - u) * (1.0f - u) * (1.0f - u) : u;
            int nx = x[i] + k, ny = y[i] + (int)((float)(y[i + 1] - y[i]) * c);
            cv_rect(nx, ny, 1, 88 - ny, K_DEEP);
            cv_line(px, py, nx, ny, K_TEXT);
            cv_line(px, py + 1, nx, ny + 1, K_TEXT);
            px = nx;
            py = ny;
        }
        cv_rect(x[i + 1] - 2, y[i + 1] - 2, 5, 5, ui.touched >= 0 && PAGE[ui.page].id[ui.touched] == b + (i == 0 ? 0 : i == 1 ? 1 : i == 2 ? 2 : i == 3 ? 3 : 4) ? K_LAMP : K_STEEL);
    }
    if (eng_get(b + 6))
        rtext(232, 4, &FONT_XS, "REPEAT", K_LAMP);
}

static void pic_lfo(int n)
{
    static float y[112];
    int i, ty = eng_get(n < 2 ? P_L1TYP + n * LSZ : P_L3TYP + (n - 2) * GSZ);
    float slew = n < 2 ? (float)eng_get(P_L1SLW + n * LSZ) * (1.0f / 127.0f) : 0.0f, v = 0.0f, l;
    static const int8_t SH[8] = {60, -30, 20, -80, 90, 10, -50, 35};
    for (i = 0; i < 112; i++) {
        float p = (float)i * (2.0f / 112.0f), t = p - (float)(int)p, x;
        x = ty == L_TRI ? (t < 0.25f ? 4.0f * t : t < 0.75f ? 2.0f - 4.0f * t : 4.0f * t - 4.0f) : ty == L_SAW ? 1.0f - 2.0f * t : ty == L_SQR ? (t < 0.5f ? 1.0f : -1.0f) : (float)SH[i / 14] * 0.01f;
        v += (x - v) * (1.0f - 0.97f * fm_sqrtf(slew));
        y[i] = 0.5f + 0.44f * v;
    }
    cv_rect(8, 47, 200, 1, K_LINE);
    plot(y, 112, 8, 8, 200, 78, K_TEXT, 0);
    l = eng_lfo_now(n);                  /* where it is now */
    cv_rect(222, 8, 2, 78, K_LINE);
    cv_rect(217, 44 - (int)(l * 36.0f), 12, 6, K_LAMP);
}

static void pic_mix(void)
{
    static const uint8_t ID[7] = {P_LV1, P_LV2, P_LV3, P_LVR, P_LVN, P_VCA, P_LVL};
    static const char *const NM[7] = {"OSC1", "OSC2", "OSC3", "RING", "NOISE", "VCA", "LEVEL"};
    int i;
    for (i = 0; i < 7; i++) {
        int x = 10 + i * 32, h = eng_get(ID[i]) * 66 / PARAM[ID[i]].hi, hot = ui.touched >= 0 && PAGE[ui.page].id[ui.touched] == ID[i];
        cv_rect(x + 9, 6, 2, 68, K_LINE);
        cv_rect(x + 7, 74 - h, 6, h, i < 5 ? K_STEEL : K_LABEL);
        cv_rect(x + 1, 72 - h, 18, 5, hot ? K_LAMP : K_TEXT);
        ctext(x + 10, 80, &FONT_XS, NM[i], hot ? K_LAMP : K_LABEL);
    }
}

static void pic_slot(int n)
{
    int b = n < 16 ? P_M1A + 4 * n : P_X1A + 4 * (n - 16), z = eng_get(b + 3) - 64, w = z * 100 / 64;
    const char *a = PARAM[b].names[eng_get(b)], *c = PARAM[b + 1].names[eng_get(b + 1)], *d = PARAM[b + 2].names[eng_get(b + 2)];
    cv_rect(8, 8, 98, 26, K_DEEP);
    ctext(57, 13, &FONT_B, a, z ? K_TEXT : K_LABEL);
    cv_rect(8, 40, 98, 26, K_DEEP);
    ctext(57, 45, &FONT_B, c, z ? K_TEXT : K_LABEL);
    ctext(119, 27, &FONT_B, "X", K_LABEL);
    cv_line(128, 37, 142, 37, K_STEEL);
    cv_line(138, 33, 142, 37, K_STEEL);
    cv_line(138, 41, 142, 37, K_STEEL);
    cv_rect(148, 24, 84, 26, z ? K_LAMP2 : K_DEEP);
    ctext(190, 29, &FONT_B, d, z ? K_TEXT : K_LABEL);
    cv_rect(20, 80, 200, 2, K_LINE);
    cv_rect(120, 76, 1, 10, K_LABEL);
    if (w > 0)
        cv_rect(120, 78, w, 6, K_LAMP);
    else if (w < 0)
        cv_rect(120 + w, 78, -w, 6, K_LAMP);
}

static void pic_arp(void)
{
    int i, m = eng_rhythm(eng_get(P_ARH)), st = eng_arp_step(), on = eng_get(P_ARO);
    char t[8];
    for (i = 0; i < 16; i++) {
        int x = 8 + (i & 7) * 28, y = 30 + (i >> 3) * 30, hit = m >> (15 - i) & 1;
        cv_rect(x, y, 24, 24, hit ? (on ? K_STEEL : K_LINE) : K_DEEP);
        if (i == st)
            cv_rect(x, y, 24, 24, hit ? K_LAMP : K_LAMP2);
    }
    cv_text(8, 8, &FONT_B, on ? "ON" : "OFF", on ? K_LAMP : K_LABEL);
    itoa10((int)(eng_bpm_now() + 0.5f), t);
    rtext(232 - text_w(&FONT_XS, " BPM"), 8, &FONT_B, t, K_TEXT);
    rtext(232, 10, &FONT_XS, "BPM", K_LABEL);
}

static void pic_fx(int which)
{
    static const char *const NM[4] = {"DIST", "CHORUS", "DELAY", "REVERB"};
    static const uint8_t LV[4] = {P_DIS, P_CHL, P_DLL, P_RVL};
    static const uint8_t ORD[7][3] = {{1, 2, 3}, {2, 3, 1}, {2, 1, 3}, {3, 2, 1}, {3, 1, 2}, {1, 2, 3}, {1, 3, 2}};
    int i, r = eng_get(P_FXR);
    for (i = 0; i < 4; i++) {
        int e = i ? ORD[r][i - 1] : 0, x = 8 + i * 58, h = eng_get(LV[e]) * 60 / 127;
        cv_rect(x, 8, 50, 62, K_DEEP);
        cv_rect(x, 70 - h, 50, h, e && e == which ? K_LAMP2 : K_LINE);
        cv_rect(x, 69 - h, 50, 2, e && e == which ? K_LAMP : K_STEEL);
        ctext(x + 25, 74, &FONT_XS, NM[e], e && e == which ? K_LAMP : K_LABEL);
        if (i && r)
            cv_text(x - 7, 32, &FONT_XS, ">", K_STEEL);
        else if (i > 1)
            cv_text(x - 7, 32, &FONT_XS, "+", K_STEEL);
    }
}

static void pic_text(int gx, int arg)
{
    char t[24];
    if (gx == GX_VOICE) {
        cv_text(8, 8, &FONT_XS, "ACTIVE VOICES", K_LABEL);
        lamps(8, 26);
        cv_text(8, 48, &FONT_XS, arg ? "PREGLIDE STARTS EACH NOTE FROM" : "UNISON STACKS VOICES ON A KEY,", K_LABEL);
        cv_text(8, 64, &FONT_XS, arg ? "THAT MANY SEMITONES AWAY" : "SPREAD PANS THEM", K_LABEL);
        return;
    }
    cv_text(8, 6, &FONT_XS, "PEAK FOR FM-1  " APP_VERSION, K_LABEL);
    scopy(t, "CPU ", 24);
    itoa10((int)plat_cpu_pct(), t + 4);
    scat(t, "%   CORES ");
    scat(t, plat_cpu2_on() ? "2" : "1");
    cv_text(8, 24, &FONT_B, t, K_TEXT);
    cv_text(8, 46, &FONT_XS, "USB: STEREO AUDIO AND MIDI", K_LABEL);
    cv_text(8, 66, &FONT_XS, "THESE KEEP THEMSELVES. SAVE: START HERE", K_STEEL);
}


#include "help.c"
#include "seq_pictures.c"

static void draw_pic(void)
{
    const page_t *p = &PAGE[ui.page];
    cv_begin(240, 96, K_BG);
    if (sq.ask) {
        pic_ask();
        cv_blit(0, 53);
        return;
    }
    switch (p->gx) {
    case GX_WAVE: pic_wave(p->arg); break;
    case GX_FILT: pic_filter(); break;
    case GX_ENV: pic_env(p->arg); break;
    case GX_LFO: pic_lfo(p->arg); break;
    case GX_MIX: pic_mix(); break;
    case GX_SLOT: pic_slot(p->arg); break;
    case GX_ARP: pic_arp(); break;
    case GX_FX: pic_fx(p->arg); break;
    case GX_SAVE: pic_save(); break;
    case GX_ROLL: pic_roll(); break;
    case GX_TRIG: pic_trig(); break;
    case GX_PATS: pic_pats(); break;
    case GX_SCALE: pic_scale(); break;
    case GX_LANE: pic_lane(); break;
    case GX_TOOL: pic_tool(); break;
    case GX_TUNE: pic_tune(); break;
    case GX_CHORD: pic_chord(); break;
    case GX_TWO: pic_two(); break;
    default: pic_text(p->gx, p->arg);
    }
    cv_blit(0, 53);
}

void app_splash(void)
{
    static const uint8_t PK[] = {0, 150, 40, 112, 66, 128, 120, 54, 150, 96, 172, 78, 240, 150};
    uint32_t i;
    lcd_fill(0, 0, 240, 240, K_BG);
    cv_begin(240, 96, K_BG);
    for (i = 0; i + 3 < sizeof PK; i += 2) {
        cv_line(PK[i], PK[i + 1] - 54, PK[i + 2], PK[i + 3] - 54, K_LAMP);
        cv_line(PK[i], PK[i + 1] - 53, PK[i + 2], PK[i + 3] - 53, K_LAMP);
    }
    cv_blit(0, 40);
    cv_begin(240, 60, K_BG);
    ctext(120, 4, &FONT_L, "PEAK", K_TEXT);
    ctext(120, 40, &FONT_XS, "EIGHT-VOICE POLYPHONIC SYNTHESISER", K_STEEL);
    cv_blit(0, 150);
}

void app_ui_init(void)
{
    banks_load();                        /* (a restore that was refused used their RAM) */
    touch_on(1);
    globals_apply();
    lcd_fill(0, 0, 240, 240, K_BG);
    dirty();
}
void app_redraw(void) { dirty(); }

/* the screen reader: the page or the patch when it changes or is asked for, and a knob's value once it rests */
static void speak(uint32_t now)
{
    static int page = -1, patch = -1;
    static uint32_t said;
    if (!ann_on())
        return;
    if (ann_where() || page != ui.page || (patch != cur && ui.pend == cur)) {
        ann_say(ui.page ? PAGE[ui.page].title : edit.name, 0, ANN_NOW);
        page = ui.page;
        patch = cur;
        said = ui.touched_t;
    }
    if (ui.touched >= 0 && ui.touched_t != said && now - ui.touched_t > 160u) {
        char t[52], v[24] = "";
        int id = card_id(ui.touched);
        said = ui.touched_t;
        value_text(id, v);
        scopy(t, label_of(id), 24);
        scat(t, " ");
        scat(t, v);
        ann_say(t, 0, ANN_NOW);
    }
}

/* the readout (tools/fm1_remote.py log): where the app is, its four values, its load, and the pattern in hand */
static char *num(char *q, const char *name, int v)
{
    while (*name)
        *q++ = *name++;
    if (v < 0) {
        *q++ = '-';
        v = -v;
    }
    itoa10(v, q);
    return q + strlen_(q);
}
void app_log(void (*line)(const char *t))
{
    char t[48], *q;
    int i, k;
    uint32_t m = eng_voices();
    const pat_t *p = sp();
    for (i = 0; m; m &= m - 1u)
        i++;
    q = num(t, "at pg ", ui.page), q = num(q, " pt ", cur), q = num(q, " ed ", ui.edited), q = num(q, " vo ", i), q = num(q, " oc ", set.oct);
    line(t);
    q = num(t, "sq on ", seq_playing()), q = num(q, " rc ", seq_recording()), q = num(q, " pa ", seq_cur()), q = num(q, " st ", seq_step()), q = num(q, " cu ", seq_cursor);
    line(t);
    q = num(t, "pa ln ", p->len), q = num(q, " rt ", p->rate), q = num(q, " tr ", p->trans - 64), q = num(q, " dy ", (int)sq.dirty);
    line(t);
    q = num(t, "md ar ", eng_get(P_ARO)), q = num(q, " la ", eng_latched()), q = num(q, " bp ", (int)(eng_bpm_now() + 0.5f)), q = num(q, " ch ", eng_global()->chord), q = num(q, " ck ", seq_click), q = num(q, " tw ", two.on ? two.at + 1 : 0);
    line(t);
    q = num(t, "ld pc ", (int)plat_cpu_pct()), q = num(q, " c2 ", plat_cpu2_on()), q = num(q, " xr ", (int)plat_xruns()), q = num(q, " lt ", (int)load_ms);
    line(t);
    for (i = 0; i < 4; i++) {
        int id = card_id(i);
        if (id == G_NONE)
            continue;
        q = num(t, "k", i + 1);
        *q++ = ' ';
        *q = 0;
        scat(t, label_of(id));
        scat(t, "=");
        value_text(id, t + strlen_(t));
        line(t);
    }
    if (PAGE[ui.page].btn != B_SEQ)
        return;
    for (i = 0; i < p->len; i++) {
        const step_t *s = &p->s[i];
        if (!(s->flags & ST_ON))
            continue;
        q = num(t, "s", i);
        for (k = 0; k < 4; k++)
            q = num(q, " ", s->note[k]);
        q = num(q, " v", s->vel), q = num(q, " g", s->gate), q = num(q, " p", s->prob), q = num(q, " f", s->flags);
        line(t);
    }
    for (i = 0; i < NLANE; i++)
        if (p->lane_id[i] < NP) {
            for (k = m = 0; k < p->len; k++)
                m += p->lane[i][k] != LN_NONE;
            q = num(t, "l", i), q = num(q, " id ", p->lane_id[i]), q = num(q, " n ", (int)m);
            line(t);
        }
}

void app_frame(void)
{
    static int page_was = -1;
    static int over_was;
    int over;
    static uint32_t latch_was, pic_t, cards_t, hint_was;
    uint32_t now = plat_ms(), v, i;
    int moving;
    if (seq_cursor >= sp()->len)
        seq_cursor = 0;
    input();
    speak(now);
    ann_tick(now);
    if (program >= 0) {                  /* from the computer: at once */
        int to = clamp(program, 0, npatch() - 1);
        program = -1;
        if (to != ui.pend)
            choose(to);
        if (to != cur)
            load_now(to);
        if (program < 0)
            eng_hold(0, 0);
    }
    if (program2 >= 0) {
        int to = clamp(program2, 0, npatch() - 1);
        program2 = -1;
        if (two.on && (to != two.at || two.loose)) {
            two.at = (int16_t)to;
            two_load();
        }
        if (program2 < 0)
            eng_hold(1, 0);
    }
    if (two.load_at && now >= two.load_at)
        two_load();
    if (ui.pend != cur && now >= ui.load_at)
        load_now(ui.pend);
    if (set_t && now - set_t > 2000u && PAGE[ui.page].gx != GX_SET && !held)
        (void)settings_store();
    eng_poll();
    if ((v = (uint32_t)eng_took_tempo()) != 0u) {          /* TEMPO shows it, and turns on from there */
        set.bpm = (uint8_t)v;
        ui.dirty_cards = 1;
    }
    if (seq_changes() != sq.seen) {      /* a recording wrote something */
        sq.seen = seq_changes();
        sq_changed();
        sq.dirty |= seq_wrote();         /* and in the pattern before or after this one */
        sq.view_t = now;
        ui.dirty_cards = ui.dirty_pic = 1;
    }
    if (seq_moves() != sq.moves) {       /* its lanes moved the patch: shown, not an edit */
        sq.moves = seq_moves();
        if (ui.page && PAGE[ui.page].btn != B_SEQ && now - cards_t > 90u) {
            cards_t = now;
            ui.dirty_cards = ui.dirty_pic = 1;
        }
    }
    if (eng_edits() != ui.edits) {       /* a controller from the computer moved something */
        ui.edits = eng_edits();
        ui.edited = 1;
        ui.fresh = 0;
        if (now - cards_t > 60u) {
            cards_t = now;
            ui.dirty_cards = ui.dirty_pic = 1;
        }
    }
    if (ui.msg_until && now >= ui.msg_until && !sq.ask) {          /* (a question stays until it is answered) */
        ui.msg_until = 0;
        ui.dirty_top = 1;
    }
    if (ui.touched >= 0 && now - ui.touched_t >= 1200u) {
        ui.touched = -1;
        ui.dirty_cards = ui.dirty_pic = 1;
    }
    for (i = v = 0; i < 8u; i++)         /* the voices' lamps: off, dim, lit */
        v |= (eng_env((int)i) > 0.35f ? 2u : eng_env((int)i) > 0.004f ? 1u : 0u) << (2u * i);
    v |= (uint32_t)eng_latched() << 16 | (uint32_t)eng_get(P_ARO) << 17 | (uint32_t)(eng_bpm_now() + 0.5f) << 18 | (uint32_t)seq_playing() << 27 | (uint32_t)seq_recording() << 28 |
         (uint32_t)(seq_cur() & 7) << 29;
    if (v != latch_was) {
        latch_was = v;
        if (ui.page == 0 || PAGE[ui.page].btn == B_SEQ)
            ui.dirty_top = 1;
    }
    if (page_was != ui.page) {
        if (page_was < 0 || (page_was == 0) != (ui.page == 0))
            lcd_fill(0, 0, 240, 240, K_BG);
        page_was = ui.page;
        dirty();
    }
    if (ui.dirty_top) {
        ui.dirty_top = 0;
        draw_top();
    }
    moving = ui.page == 0 ? 50 : PAGE[ui.page].gx == GX_LFO || PAGE[ui.page].gx == GX_ARP || PAGE[ui.page].btn == B_SEQ || PAGE[ui.page].arg == 3 ? 50 : PAGE[ui.page].gx == GX_VOICE || PAGE[ui.page].gx == GX_SET ? 200 : 0;
    over = ui.btn >> B_HOME & 1u && !ui.home_used && !sq.ask && now - ui.home_t > 350u ? 1 : ui.metro_t && now - ui.metro_t < 1800u && !sq.ask ? 2 : 0;
    if (over != over_was) {
        over_was = over;
        ui.dirty_pic = 1;
    }
    if (ui.dirty_pic || (moving && now - pic_t >= (uint32_t)moving)) {
        ui.dirty_pic = 0;
        pic_t = now;
        if (over == 2)
            pic_metro();
        else if (over)
            pic_shift();
        else if (ui.page == 0 && ui.guide)
            pic_guide();
        else if (ui.page == 0)
            draw_ridges();
        else
            draw_pic();
    }
    if (hint_state() != hint_was) {
        hint_was = hint_state();
        ui.dirty_cards = 1;
        if (ui.page == 0)
            ui.dirty_top = 1;
    }
    if (ui.dirty_cards) {
        ui.dirty_cards = 0;
        draw_cards();
    }
}

#ifdef PLAT_HOST
void app_host_reboot(void)               /* what the RAM held is gone; what the flash holds has to come back by itself */
{
    memset(&ui, 0, sizeof ui);
    memset(&sq, 0, sizeof sq);
    memset(&lost_edit, 0, sizeof lost_edit);
    memset(&two, 0, sizeof two);
    two.at = -1;
    memset(&set, 0, sizeof set);
    memset(bank_ram, 0, sizeof bank_ram);
    ui.touched = sq.hold = -1;
    sq.last = 57;
    seq_forget();
}
int app_expect(const char *what, int *got)
{
    int k;
    if (!strcmp(what, "page")) *got = ui.page;
    else if (!strcmp(what, "patch")) *got = cur;
    else if (!strcmp(what, "voices")) { uint32_t m = eng_voices(); for (*got = 0; m; m &= m - 1u) ++*got; }
    else if (!strcmp(what, "arp")) *got = eng_get(P_ARO);
    else if (!strcmp(what, "two")) *got = eng_split() + 2 * (two.on != eng_split());       /* (2, 3: the screen and the engine disagree) */
    else if (!strcmp(what, "twoat")) *got = two.at;
    else if (!strcmp(what, "holding")) { extern int eng_held_state(void); *got = eng_held_state(); }
    else if (!strcmp(what, "twoloose")) *got = two.loose;
    else if (!strcmp(what, "twobal")) *got = two.bal;
    else if (!strncmp(what, "twop", 4)) { for (*got = -9, k = 0; k < NP; k++) if (!strcmp(what + 4, PARAM_ID[k])) *got = eng_patch2()[k]; }
    else if (!strcmp(what, "voicesa")) *got = __builtin_popcount(eng_voices() & 0x55u);
    else if (!strcmp(what, "voicesb")) *got = __builtin_popcount(eng_voices() & 0xAAu);
    else if (!strcmp(what, "latch")) *got = eng_latched();
    else if (!strcmp(what, "edited")) *got = ui.edited;
    else if (!strncmp(what, "tune", 4)) *got = tune_get(atoi(what + 4) - 1);
    else if (!strcmp(what, "bpm")) *got = set.bpm;
    else if (!strcmp(what, "helpwide")) {                  /* every control explained, and no line wider than the screen */
        int i, j;
        for (*got = 0, i = 0; i < NPAGE; i++)
            for (j = 0; j < 4; j++) {
                int id = PAGE[i].id[j];
                if (id != G_NONE && (!help_of(id)[0] || text_w(&FONT_XS, help_of(id)) > 226)) {
                    printf("help: %s %s: %d px\n", PAGE[i].title, label_of(id), text_w(&FONT_XS, help_of(id)));
                    ++*got;
                }
            }
    }
    else if (!strcmp(what, "tempo10")) *got = (int)(eng_bpm_now() * 10.0f + 0.5f);
    else if (!strcmp(what, "click")) *got = seq_click;
    else if (!strcmp(what, "count")) *got = seq_counting();
    else if (!strcmp(what, "chord")) *got = eng_global()->chord;
    else if (!strncmp(what, "param", 5)) *got = eng_get(atoi(what + 5));
    else if (!strcmp(what, "seq")) *got = seq_playing();
    else if (!strcmp(what, "rec")) *got = seq_recording();
    else if (!strcmp(what, "pat")) *got = seq_cur();
    else if (!strcmp(what, "step")) *got = seq_step();
    else if (!strcmp(what, "cursor")) *got = seq_cursor;
    else if (!strcmp(what, "held")) {                      /* the notes held on, by a key or by mistake */
        int lo;
        for (*got = 0, lo = 0; lo < 128; lo += 27)
            *got += __builtin_popcount(eng_sounding(lo) & 0x7FFFFFFu);
    }
    else if (!strcmp(what, "arpstep")) *got = eng_arp_step();
    else if (!strcmp(what, "topcurve")) *got = sn_cfg.t_curve;
    else if (!strcmp(what, "seqask")) *got = sq.ask;
    else if (!strcmp(what, "sequsedsteps")) *got = seq_used(0);
    else if (!strcmp(what, "seqdirty")) *got = (int)sq.dirty;
    else if (!strcmp(what, "von")) { int l; uint32_t m; for (*got = 0, l = 0; l < 128; l += 27) for (m = eng_sounding(l); m; m &= m - 1u) ++*got; }
    else if (!strcmp(what, "vlow")) { int l, z; uint32_t m; *got = -1; for (l = 0; l < 128 && *got < 0; l += 27) if ((m = eng_sounding(l)) != 0) for (z = 0; z < 27; z++) if (m >> z & 1u) { *got = l + z; break; } }
    else if (what[0] == 'p' && what[1] == 'x') { int a1 = 0, b1 = 0; sscanf(what + 3, "%d_%d", &a1, &b1); const step_t *q = &seq_pats[a1].s[b1]; *got = what[2] == 'g' ? q->gate : what[2] == 'n' ? q->note[0] : what[2] == 'o' ? q->flags & 1 : seq_pats[a1].lane[0][b1]; }
    else if (!strcmp(what, "len")) *got = sp()->len;
    else if (!strncmp(what, "sn", 2)) *got = sp()->s[atoi(what + 2)].note[0];      /* snK, soK, sgK, svK: step K's note, on, length, velocity */
    else if (!strncmp(what, "sc", 2)) { const step_t *q = &sp()->s[atoi(what + 2)]; *got = (q->note[0] != 0) + (q->note[1] != 0) + (q->note[2] != 0) + (q->note[3] != 0); }
    else if (!strncmp(what, "so", 2)) *got = sp()->s[atoi(what + 2)].flags & 1;
    else if (!strncmp(what, "sg", 2)) *got = sp()->s[atoi(what + 2)].gate;
    else if (!strncmp(what, "sv", 2)) *got = sp()->s[atoi(what + 2)].vel;
    else if (!strncmp(what, "lane", 4)) *got = sp()->lane_id[atoi(what + 4)];
    else if (!strcmp(what, "octave")) *got = set.oct;
    else if (!strcmp(what, "bpm")) *got = (int)(eng_bpm_now() + 0.5f);
    else {
        for (k = 0; k < NP; k++)
            if (!strcmp(what, PARAM_ID[k])) { *got = eng_get(k); return 1; }
        return 0;
    }
    return 1;
}
#endif
