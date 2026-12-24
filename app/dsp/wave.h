/* PEAK: the sine table and the wavetables' store */
#pragma once
#include "peak.h"
#define SINE_BITS 10
#define SINE_N (1 << SINE_BITS)
extern float sine_tab[SINE_N + 1];

/* one table: five waves, each at six bandwidths. A level's harmonics stay under 20 kHz for the notes that use it */
#define WT_COL 5
#define WT_LEV 6
#define WT_LEN (513 + 257 + 257 + 129 + 65 + 65)
typedef struct { int16_t w[WT_COL][WT_LEN]; } wt_slot_t;
#define WT_SLOTS 4                       /* three oscillators and a spare to build in */
extern wt_slot_t wt_slot[WT_SLOTS];
extern const uint16_t WT_AT[WT_LEV];
extern const uint8_t WT_SH[WT_LEV];      /* phase shift to an index: 32 - log2(length) */

void wave_init(void);
void wt_build(int table, wt_slot_t *out);

/* phase (a whole turn is 2^32) to sine, linear between 1024 points */
static inline float sin_u32(uint32_t p)
{
    uint32_t i = p >> (32 - SINE_BITS);
    float f = (float)(int32_t)((p << SINE_BITS) >> 8) * (1.0f / 16777216.0f), a = sine_tab[i];
    return a + (sine_tab[i + 1] - a) * f;
}
