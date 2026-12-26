/* PEAK: the effects: distortion, then chorus, delay and reverb, in parallel or in any order */
#pragma once
#include "peak.h"
void fx_init(void);
/* p: the patch's values; xm: the effects matrix, one amount a destination (X_*); bpm: for the synced delay */
void fx_cook(const uint8_t *p, const float *xm, float bpm);
void fx_run(float *l, float *r, int n);
/* two sounds (engine.c): the second's amounts, both run (lb, rb: the second, dry; il, ir: room for a block each), and the change to or from two */
void fx_cook2(const uint8_t *p, const float *xm);
void fx_run2(float *l, float *r, float *lb, float *rb, float *il, float *ir, int n);
void fx_split(void);
extern float fx_wl[], fx_wr[];           /* the effects' working blocks, ENG_MAXN each: a block uses half */
void fx_clear(void);
