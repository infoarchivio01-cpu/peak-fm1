/* PEAK: the parameters' names, ranges and defaults (dsp/peak.h PARAMS) */
#include "peak.h"

static const char *const N_ONOFF[] = {"OFF", "ON"};
static const char *const N_RANGE[] = {"32'", "16'", "8'", "4'", "2'", "1'", "FREE", "SLOW"};
static const char *const N_WAVE[] = {"SINE", "TRI", "SAW", "PULSE", "MORE"};
static const char *const N_WT[] = {"SINES", "STRING", "ORGAN", "E.PIANO", "GLASS", "CHOIR", "VOWEL", "DIDGE",
                                   "HARSH", "OCTAVES", "CHORDS", "TUBE", "WINDS", "STEEL", "BUZZ", "RANDOM"};
static const char *const N_LFO[] = {"TRI", "SAW", "SQUARE", "S+H"};
static const char *const N_LRNG[] = {"LOW", "HIGH", "SYNC"};
static const char *const N_FADE[] = {"FADE IN", "FADEOUT", "GATE IN", "GATEOUT"};
static const char *const N_PHASE[] = {"FREE", "RESET"};
static const char *const N_FSH[] = {"LP", "BP", "HP"};
static const char *const N_FSL[] = {"12 DB", "24 DB"};
static const char *const N_UNI[] = {"1", "2", "3", "4", "8"};
static const char *const N_VMD[] = {"MONO", "MONO LG", "MONO 2", "POLY", "POLY 2"};
static const char *const N_ARP[] = {"UP", "DOWN", "UP-DN 1", "UP-DN 2", "PLAYED", "RANDOM", "CHORD"};
static const char *const N_SYNC[] = {"8 BEAT", "6 BEAT", "5+1/3", "4 BEAT", "3 BEAT", "2+2/3", "2ND", "4TH D", "1+1/3",
                                     "4TH", "8TH D", "4TH T", "8TH", "16TH D", "8TH T", "16TH", "16TH T", "32ND", "32ND T"};
static const char *const N_LSYN[] = {"OFF", "64 BT", "48 BT", "42 BT", "36 BT", "32 BT", "30 BT", "28 BT", "24 BT",
                                     "21+1/3", "20 BT", "18+2/3", "18 BT", "16 BT", "13+1/3", "12 BT", "10+2/3",
                                     "8 BT", "6 BT", "5+1/3", "4 BT", "3 BT", "2+2/3", "2ND", "4TH D", "1+1/3", "4TH",
                                     "8TH D", "4TH T", "8TH", "16TH D", "8TH T", "16TH", "16TH T", "32ND", "32ND T"};
static const char *const N_RATIO[] = {"1/1", "4/3", "3/4", "3/2", "2/3", "2/1", "1/2", "3/1", "1/3", "4/1", "1/4"};
static const char *const N_ROUTE[] = {"PARALL", "D>R>C", "D>C>R", "R>D>C", "R>C>D", "C>D>R", "C>R>D"};
static const char *const N_SRC[] = {"DIRECT", "WHEEL", "AFTERT", "EXPR", "BREATH", "VELO", "KEYBRD", "LFO1+", "LFO1+-",
                                    "LFO2+", "LFO2+-", "AMP ENV", "ENV 1", "ENV 2", "ANIM 1", "ANIM 2", "RANDOM",
                                    "LFO3+", "LFO3+-", "LFO4+", "LFO4+-", "BEND+", "BEND-"};
static const char *const N_DST[] = {"PITCH", "OSC1 PIT", "OSC2 PIT", "OSC3 PIT", "OSC1 VS", "OSC2 VS", "OSC3 VS",
                                    "OSC1 SHP", "OSC2 SHP", "OSC3 SHP", "OSC1 LV", "OSC2 LV", "OSC3 LV", "NOISE LV",
                                    "RING LV", "VCA", "FLT DRV", "FLT DIST", "FLT FREQ", "FLT RES", "LFO1 RT",
                                    "LFO2 RT", "AMP A", "AMP D", "AMP R", "ENV1 A", "ENV1 D", "ENV1 R", "ENV2 A",
                                    "ENV2 D", "ENV2 R", "FM 1>2", "FM 2>3", "FM 3>1", "FM NS>1", "O3>FILT", "NS>FILT"};
static const char *const N_FXD[] = {"DISTORT", "CHO LEV", "CHO RATE", "CHO DEP", "CHO FB", "DLY LEV", "DLY TIME",
                                    "DLY FB", "REV LEV", "REV TIME", "REV SIZE", "SHIMMER"};

#define X(id, label, kind, lo, hi, def, names) {label, kind, lo, hi, def, names},
const param_t PARAM[NP] = {PARAMS(X)};
#undef X
