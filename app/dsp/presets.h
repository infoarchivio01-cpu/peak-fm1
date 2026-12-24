/* PEAK: the factory patches */
#pragma once
#include "peak.h"
/* the categories of the original (its Classic is SYNTH here, its Drum PERC, its SFX FX), and those ambient and techno ask for */
enum { CAT_PAD, CAT_AMBIENT, CAT_TEXTURE, CAT_DRONE, CAT_MOTION, CAT_STRING, CAT_POLY, CAT_SYNTH, CAT_KEYS, CAT_BELL, CAT_PLUCK, CAT_LEAD, CAT_BASS, CAT_ARP, CAT_STAB, CAT_PERC, CAT_FX, CAT_USER, CAT_DETROIT, CAT_AMBTECH, CAT_CHORDS, CAT_TECHNO, NCAT };
extern const char *const CAT_NAME[NCAT];
extern const char *const PARAM_ID[NP];   /* the parameters' ids by name, for tools */
int preset_count(void);
int preset_init(void);                   /* INIT: the plain one to start from */
const char *preset_name(int i);
int preset_cat(int i);
void preset_get(int i, uint8_t *p);      /* all its values */
void preset_random(int cat, uint32_t seed, uint8_t *p, uint8_t *tmp);   /* a new sound in the manner of a category; tmp: NP bytes */
