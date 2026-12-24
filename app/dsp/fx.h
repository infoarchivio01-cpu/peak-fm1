/* PEAK: the effects: distortion, then chorus, delay and reverb, in parallel or in any order */
#pragma once
#include "peak.h"
void fx_init(void);
/* p: the patch's values; xm: the effects matrix, one amount a destination (X_*); bpm: for the synced delay */
void fx_cook(const uint8_t *p, const float *xm, float bpm);
void fx_run(float *l, float *r, int n);
void fx_clear(void);
