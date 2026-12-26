/* PEAK for the M-VAVE FM-1: parameters, patches and the engine's interface.
 *
 * The voice follows the architecture published in the Novation Peak user guide: three oscillators with Shape, Vsync and
 * Saw Density, ring modulator and noise, overdrive -> 12 / 24 dB multimode filter -> post drive -> VCA, three AHDSR
 * envelopes, two LFOs a voice and two global, a 16-slot matrix with two sources a slot, distortion, chorus, delay and
 * reverb. All code, wavetables and patches here are original. Not affiliated with Novation. */
#pragma once
#include <stdint.h>

#define SR 44100.0f
#define CR 16                            /* frames per control tick: 0.36 ms */
#define NV 8                             /* voices */
#define NSLOT 16                         /* matrix slots */
#define NFXS 4                           /* effects matrix slots */
#define ENG_MAXN 256                     /* frames per block, at most */

enum { W_SINE, W_TRI, W_SAW, W_PULSE, W_MORE, NWAVE };
enum { F_LP, F_BP, F_HP };
enum { VM_MONO, VM_MONOLG, VM_MONO2, VM_POLY, VM_POLY2 };
enum { L_TRI, L_SAW, L_SQR, L_SH };
enum { ARP_UP, ARP_DOWN, ARP_UD1, ARP_UD2, ARP_PLAYED, ARP_RANDOM, ARP_CHORD };

/* the wavetables ("more"): five waves each, Shape sweeps across them */
enum { WT_SINES, WT_STRING, WT_ORGAN, WT_EPIANO, WT_GLASS, WT_CHOIR, WT_VOWEL, WT_DIDGE, WT_HARSH, WT_OCTAVES, WT_CHORDS,
       WT_TUBE, WT_WINDS, WT_STEEL, WT_BUZZ, WT_RANDOM, NWT };

/* matrix sources and destinations, in the user guide's order (CV is a random value per note here) */
enum { S_DIRECT, S_WHEEL, S_AFTER, S_EXPR, S_BREATH, S_VEL, S_KEY, S_L1P, S_L1, S_L2P, S_L2, S_AENV, S_ENV1, S_ENV2,
       S_ANI1, S_ANI2, S_RAND, S_L3P, S_L3, S_L4P, S_L4, S_BENDP, S_BENDM, NSRC };
enum { D_PITCH, D_P1, D_P2, D_P3, D_VS1, D_VS2, D_VS3, D_SH1, D_SH2, D_SH3, D_LV1, D_LV2, D_LV3, D_NOISE, D_RING, D_VCA,
       D_FDRV, D_FDIST, D_FREQ, D_RES, D_L1R, D_L2R, D_AA, D_AD, D_AR, D_1A, D_1D, D_1R, D_2A, D_2D, D_2R, D_FM12, D_FM23,
       D_FM31, D_FMN1, D_O3F, D_NF, NDST };
enum { X_DIST, X_CHLEV, X_CHRATE, X_CHDEP, X_CHFB, X_DLLEV, X_DLTIME, X_DLFB, X_RVLEV, X_RVTIME, X_RVSIZE, X_SHIM, NFXD };

/* the parameters: X(id, label, kind, min, max, default, names) */
#define OSC_PARAMS(X, n) \
    X(O##n##RNG, "RANGE", K_ENUM, 0, 7, 2, N_RANGE)      X(O##n##CRS, "COARSE", K_SEMI, 4, 124, 64, 0) \
    X(O##n##FIN, "FINE", K_CENT, 28, 228, 128, 0)        X(O##n##WAV, "WAVE", K_ENUM, 0, 4, W_SAW, N_WAVE) \
    X(O##n##MOR, "MORE", K_ENUM, 0, NWT - 1, 0, N_WT)    X(O##n##E2P, "ENV2>PIT", K_BI, 0, 127, 64, 0) \
    X(O##n##L2P, "LFO2>PIT", K_BI, 0, 127, 64, 0)        X(O##n##SHP, "SHAPE", K_BI, 0, 127, 64, 0) \
    X(O##n##SHE, "ENV1>SHP", K_BI, 0, 127, 64, 0)        X(O##n##SHL, "LFO1>SHP", K_BI, 0, 127, 64, 0) \
    X(O##n##VSY, "VSYNC", K_U, 0, 127, 0, 0)             X(O##n##DEN, "DENSITY", K_U, 0, 127, 0, 0) \
    X(O##n##DET, "DENS DET", K_U, 0, 127, 64, 0)
#define ENV_PARAMS(X, n, a, d, s, r) \
    X(E##n##A, "ATTACK", K_ATT, 0, 127, a, 0)  X(E##n##H, "HOLD", K_HOLD, 0, 127, 0, 0)  X(E##n##D, "DECAY", K_DEC, 0, 127, d, 0) \
    X(E##n##S, "SUSTAIN", K_U, 0, 127, s, 0)   X(E##n##R, "RELEASE", K_REL, 0, 127, r, 0) \
    X(E##n##V, "VELOCITY", K_BI, 0, 127, 64, 0) X(E##n##L, "REPEAT", K_ENUM, 0, 1, 0, N_ONOFF)
#define LFO_PARAMS(X, n) \
    X(L##n##TYP, "TYPE", K_ENUM, 0, 3, 0, N_LFO)     X(L##n##RNG, "RANGE", K_ENUM, 0, 2, 0, N_LRNG) \
    X(L##n##RAT, "RATE", K_LFO##n, 0, 255, 110, 0)   X(L##n##FAD, "FADE", K_FADE, 0, 127, 0, 0) \
    X(L##n##FMD, "FADEMODE", K_ENUM, 0, 3, 0, N_FADE) X(L##n##SLW, "SLEW", K_U, 0, 127, 0, 0) \
    X(L##n##PHS, "PHASE", K_ENUM, 0, 1, 0, N_PHASE)  X(L##n##COM, "COMMON", K_ENUM, 0, 1, 0, N_ONOFF)
#define GLFO_PARAMS(X, n) \
    X(L##n##TYP, "TYPE", K_ENUM, 0, 3, 0, N_LFO)  X(L##n##RAT, "RATE", K_LFOG, 0, 255, 60, 0) \
    X(L##n##SYN, "SYNC", K_ENUM, 0, 35, 0, N_LSYN)
#define SLOT_PARAMS(X, n) \
    X(M##n##A, "SOURCE A", K_ENUM, 0, NSRC - 1, 0, N_SRC)  X(M##n##B, "SOURCE B", K_ENUM, 0, NSRC - 1, 0, N_SRC) \
    X(M##n##D, "DEST", K_ENUM, 0, NDST - 1, 0, N_DST)      X(M##n##Z, "DEPTH", K_BI, 0, 127, 64, 0)
#define FXS_PARAMS(X, n) \
    X(X##n##A, "SOURCE A", K_ENUM, 0, NSRC - 1, 0, N_SRC)  X(X##n##B, "SOURCE B", K_ENUM, 0, NSRC - 1, 0, N_SRC) \
    X(X##n##D, "DEST", K_ENUM, 0, NFXD - 1, 0, N_FXD)      X(X##n##Z, "DEPTH", K_BI, 0, 127, 64, 0)

#define PARAMS(X) \
    OSC_PARAMS(X, 1) OSC_PARAMS(X, 2) OSC_PARAMS(X, 3) \
    X(DIV, "DIVERGE", K_U, 0, 127, 0, 0)    X(DRF, "DRIFT", K_U, 0, 127, 0, 0) \
    X(NLP, "NOISE LP", K_U, 0, 127, 127, 0) X(KSY, "KEYSYNC", K_ENUM, 0, 1, 0, N_ONOFF) \
    X(LV1, "OSC 1", K_U, 0, 255, 255, 0)    X(LV2, "OSC 2", K_U, 0, 255, 0, 0)  X(LV3, "OSC 3", K_U, 0, 255, 0, 0) \
    X(LVR, "RING 1*2", K_U, 0, 255, 0, 0)   X(LVN, "NOISE", K_U, 0, 255, 0, 0)  X(VCA, "VCA GAIN", K_U, 0, 127, 127, 0) \
    X(FSH, "SHAPE", K_ENUM, 0, 2, F_LP, N_FSH)  X(FSL, "SLOPE", K_ENUM, 0, 1, 1, N_FSL) \
    X(FRQ, "FREQ", K_FREQ, 0, 255, 255, 0)  X(RES, "RESO", K_U, 0, 127, 0, 0) \
    X(OVD, "OVERDRV", K_U, 0, 127, 0, 0)    X(FEA, "AMP ENV", K_BI, 0, 127, 64, 0) \
    X(FE1, "MOD ENV1", K_BI, 0, 127, 64, 0) X(FL1, "LFO 1", K_BI, 0, 127, 64, 0) \
    X(FO3, "OSC3 MOD", K_U, 0, 127, 0, 0)   X(KEY, "KEYTRACK", K_U, 0, 127, 64, 0) \
    X(FPD, "POST DRV", K_U, 0, 127, 0, 0)   X(FDV, "FLT DIV", K_U, 0, 127, 0, 0) \
    ENV_PARAMS(X, A, 2, 90, 127, 40) ENV_PARAMS(X, 1, 2, 75, 35, 45) ENV_PARAMS(X, 2, 2, 75, 35, 45) \
    LFO_PARAMS(X, 1) LFO_PARAMS(X, 2) GLFO_PARAMS(X, 3) GLFO_PARAMS(X, 4) \
    X(GLT, "GLIDE", K_U, 0, 127, 60, 0)     X(GLO, "GLIDE ON", K_ENUM, 0, 1, 0, N_ONOFF) \
    X(PRE, "PREGLIDE", K_SEMI, 52, 76, 64, 0) \
    X(UNI, "UNISON", K_ENUM, 0, 4, 0, N_UNI) X(UDT, "UNI DET", K_U, 0, 127, 25, 0) X(USP, "SPREAD", K_U, 0, 127, 0, 0) \
    X(VMD, "MODE", K_ENUM, 0, 4, VM_POLY, N_VMD) X(LVL, "LEVEL", K_U, 0, 127, 64, 0) \
    X(ARO, "ARP", K_ENUM, 0, 1, 0, N_ONOFF)  X(ARL, "LATCH", K_ENUM, 0, 1, 0, N_ONOFF) \
    X(ART, "TYPE", K_ENUM, 0, 6, 0, N_ARP)   X(ARH, "RHYTHM", K_ONE, 0, 32, 0, 0) \
    X(ARC, "OCTAVES", K_ONE, 0, 5, 0, 0)     X(ARG, "GATE", K_U, 0, 127, 64, 0) \
    X(ARW, "SWING", K_U, 20, 80, 50, 0)      X(ARR, "RATE", K_ENUM, 0, 18, 15, N_SYNC) \
    X(ARK, "KEYSYNC", K_ENUM, 0, 1, 0, N_ONOFF) \
    X(DIS, "DISTORT", K_U, 0, 127, 0, 0) \
    X(CHL, "CHORUS", K_U, 0, 127, 0, 0)      X(CHT, "TYPE", K_ONE, 0, 2, 1, 0) \
    X(CHR, "RATE", K_U, 0, 127, 20, 0)       X(CHD, "DEPTH", K_U, 0, 127, 64, 0) X(CHF, "FEEDBK", K_BI, 0, 127, 64, 0) \
    X(DLL, "DELAY", K_U, 0, 127, 0, 0)       X(DLT, "TIME", K_DTIME, 0, 127, 64, 0) \
    X(DLS, "SYNC", K_ENUM, 0, 1, 1, N_ONOFF) X(DLY, "DIVISION", K_ENUM, 0, 18, 10, N_SYNC) \
    X(DLF, "FEEDBK", K_U, 0, 127, 64, 0)     X(DLP, "LP DAMP", K_U, 0, 127, 85, 0) \
    X(DLH, "HP DAMP", K_U, 0, 127, 0, 0)     X(DLQ, "L/R", K_ENUM, 0, 10, 0, N_RATIO) \
    X(DLW, "SLEW", K_U, 0, 127, 32, 0)       X(DWD, "WIDTH", K_U, 0, 127, 127, 0) \
    X(RVL, "REVERB", K_U, 0, 127, 0, 0)      X(RVT, "TIME", K_RTIME, 0, 127, 90, 0) \
    X(RVS, "SIZE", K_U, 0, 127, 64, 0)       X(RPD, "PREDELAY", K_U, 0, 127, 40, 0) \
    X(RLP, "LP DAMP", K_U, 0, 127, 50, 0)    X(RHP, "HP DAMP", K_U, 0, 127, 1, 0) \
    X(RMD, "MOD DEP", K_U, 0, 127, 64, 0)    X(RMR, "MOD RATE", K_U, 0, 127, 4, 0) \
    X(SHM, "SHIMMER", K_U, 0, 127, 0, 0)     X(FXR, "ROUTING", K_ENUM, 0, 6, 0, N_ROUTE) \
    X(MTB, "TIMBRE", K_BI, 0, 127, 64, 0)    X(MMO, "MOTION", K_BI, 0, 127, 64, 0) \
    X(MSP, "SPACE", K_BI, 0, 127, 64, 0)     X(MSO, "SOFT", K_BI, 0, 127, 64, 0) \
    SLOT_PARAMS(X, 1) SLOT_PARAMS(X, 2) SLOT_PARAMS(X, 3) SLOT_PARAMS(X, 4) SLOT_PARAMS(X, 5) SLOT_PARAMS(X, 6) \
    SLOT_PARAMS(X, 7) SLOT_PARAMS(X, 8) SLOT_PARAMS(X, 9) SLOT_PARAMS(X, 10) SLOT_PARAMS(X, 11) SLOT_PARAMS(X, 12) \
    SLOT_PARAMS(X, 13) SLOT_PARAMS(X, 14) SLOT_PARAMS(X, 15) SLOT_PARAMS(X, 16) \
    FXS_PARAMS(X, 1) FXS_PARAMS(X, 2) FXS_PARAMS(X, 3) FXS_PARAMS(X, 4)

#define X(id, label, kind, lo, hi, def, names) P_##id,
enum { PARAMS(X) NP };
#undef X
enum { RNG_FREE = 6, RNG_SLOW };        /* the ranges where an oscillator does not follow the keys: from middle C, and seven octaves lower */
#define OSZ (P_O2RNG - P_O1RNG)          /* the strides: oscillators, envelopes, LFOs 1-2, 3-4 */
#define ESZ (P_E1A - P_EAA)
#define LSZ (P_L2TYP - P_L1TYP)
#define GSZ (P_L4TYP - P_L3TYP)

enum { K_U, K_BI, K_ENUM, K_SEMI, K_CENT, K_FREQ, K_ATT, K_DEC, K_REL, K_HOLD, K_FADE, K_LFO1, K_LFO2, K_LFOG, K_ONE,
       K_DTIME, K_RTIME };
typedef struct {
    const char *label;
    uint8_t kind, lo, hi, def;
    const char *const *names;
} param_t;
extern const param_t PARAM[NP];

#define NAME_LEN 13                      /* 12 characters and the end */
typedef struct {
    char name[NAME_LEN];
    uint8_t cat;
    uint8_t p[NP];
} patch_t;

/* what the player sets beside the patch */
typedef struct {
    uint16_t bpm;                        /* 40..240 */
    uint8_t ext_clock;                   /* MIDI clock while it comes: 1 its tempo, 2 and its Start and Stop for the sequencer */
    int8_t tune;                         /* cents */
    uint8_t chord, inv, open;            /* one key, a chord: CH_*; how many of its notes go up an octave; its second one too */
    uint8_t mine[4], nmine;              /* CH_MINE: the notes held when it was chosen */
    int8_t bal;                          /* two sounds: -15 only the first is heard, 0 both, 15 only the second */
} eng_global_t;

enum { CH_OFF, CH_OCT, CH_FIFTH, CH_POWER, CH_MIN, CH_MAJ, CH_SUS2, CH_SUS4, CH_MIN7, CH_MAJ7, CH_DOM7, CH_MIN9, CH_MAJ9, CH_MIN11, CH_DIM, CH_MINE, NCHORD };
int eng_chord(int root, int *n);         /* the notes a key plays, 1 to 4 */
int eng_following(void);                 /* a MIDI clock is coming, and is followed */
int eng_took_tempo(void);                /* main: the tempo a clock left behind as it stopped, now the synth's own; once, else 0 */
int eng_on_bar(void);                    /* audio: the sequencer may start now: no clock, or a bar of it begins */
void eng_hold(int part, int on);         /* any context: sound 0 or 1 quiet, the notes that come wait for the patch on its way */
void eng_chord_learn(void);              /* main: the keys held now become CH_MINE */
/* ---- the engine (dsp/engine.c). "main": the main loop, "audio": the audio interrupt --- */
void eng_init(void);
void eng_defaults(uint8_t *p);                             /* the INIT patch's values */
void eng_load2(const uint8_t *p);                          /* main: the second sound, the sequencer's: the keys keep the first. 0: one sound */
int eng_split(void);                     /* two sounds now */
const uint8_t *eng_patch2(void);
uint8_t eng_lane_get(int id);            /* the sound the sequencer moves */
void eng_lane_set(int id, int v);
void eng_note_seq(int note, int vel);    /* main: a note with the sequencer's sound */
void eng_load(const uint8_t *p);                           /* main: a new patch (fades, makes its wavetables, starts) */
void eng_poll(void);                                       /* main, every frame: wavetables a knob asked for */
uint8_t eng_get(int id);
void eng_set(int id, int v);                               /* any context: clamped */
const uint8_t *eng_patch(void);
eng_global_t *eng_global(void);
void eng_note(int note, int vel);                          /* main: a key, vel 0 releases */
void eng_pressure(int note, int v);                        /* main: a key's pressure, 0..127 */
void eng_midi(uint32_t status, uint32_t d1, uint32_t d2);  /* audio */
void eng_clock(uint32_t status);                           /* audio: F8, FA, FB, FC */
void eng_animate(int which, int on);                       /* ANIMATE 1 / 2 */
void eng_latch(int on);                                    /* hold the notes (or the arpeggio) */
int eng_latched(void);
void eng_panic(void);
void eng_overload(void);
void eng_render(float *l, float *r, int n);                /* audio: n a multiple of CR */
uint32_t eng_voices(void);                                 /* the sounding voices, a bit each */
float eng_env(int voice);                                  /* a voice's amplitude, for the screen */
float eng_bpm_now(void);
int eng_edits(void);                                       /* a count: a MIDI controller changed a parameter */
float eng_lfo_now(int i);                                  /* LFO i (0..3) of the last voice, for the screen */
void wt_wave(int table, float pos, float *out, int n);     /* a wavetable's wave, drawn */
int eng_rhythm(int i);                                     /* an arpeggiator rhythm: 16 steps, bit 15 the first */
int eng_arp_step(void);                                    /* the step playing, -1 none */
uint32_t eng_sounding(int low);
extern volatile int eng_two_cores;
