/* PEAK: the wavetables, made from their harmonics when a patch needs them (nothing sampled) */
#include "wave.h"
#include "plat.h"
#include "fastmath.h"

float sine_tab[SINE_N + 1];
PLAT_POOL wt_slot_t wt_slot[WT_SLOTS];
const uint16_t WT_AT[WT_LEV] = {0, 513, 770, 1027, 1156, 1221};
const uint8_t WT_SH[WT_LEV] = {23, 24, 24, 25, 26, 26};
static const uint8_t WT_H[WT_LEV] = {96, 48, 24, 12, 6, 3};    /* harmonics */

void wave_init(void)
{
    int i;
    for (i = 0; i <= SINE_N; i++)
        sine_tab[i] = fm_sinf((float)i * (FM_TWO_PI / (float)SINE_N));
}

/* a bump in the spectrum: centre c and width w in harmonics */
static float bump(float h, float c, float w)
{
    float d = (h - c) / w;
    return 1.0f / (1.0f + d * d * d * d);
}
static uint32_t hash(uint32_t x)
{
    x ^= x >> 16;
    x *= 0x7FEB352Du;
    x ^= x >> 15;
    x *= 0x846CA68Bu;
    return x ^ x >> 16;
}
static float rnd01(uint32_t a, uint32_t b, uint32_t c) { return (float)(hash(a * 7919u + b * 104729u + c * 31u + 17u) >> 8) * (1.0f / 16777216.0f); }

/* vowel formants as harmonics of a 130 Hz voice: a, e, i, o, u */
static const float VOW[5][3] = {{5.6f, 8.4f, 18.8f}, {3.1f, 14.2f, 19.1f}, {2.1f, 17.6f, 23.2f}, {3.5f, 6.2f, 18.5f}, {2.3f, 4.7f, 17.0f}};

/* the level of harmonic h (1..96) in wave c (0..4) of a table */
static float level(int table, int c, int h)
{
    float x = (float)h, u = (float)c * 0.25f;            /* u: 0..1 over the five waves */
    int odd = h & 1;
    switch (table) {
    case WT_SINES: {                                     /* a sine gathering harmonics one octave at a time */
        static const uint8_t TOP[5] = {1, 2, 4, 8, 16};
        return h <= TOP[c] ? 1.0f / x : 0.0f;
    }
    case WT_STRING:                                      /* a bowed string: body resonances over a falling series */
        return (0.6f + 1.6f * bump(x, 3.0f + 3.0f * u, 1.6f) + 1.2f * bump(x, 9.0f + 8.0f * u, 3.0f)) / (x * (1.6f - 0.7f * u));
    case WT_ORGAN: {                                     /* drawbars: 8', 4', 2 2/3', 2', 1 3/5', 1 1/3', 1' */
        static const float DR[5][16] = {{1, .7f}, {1, .8f, .6f}, {1, .5f, .8f, .7f}, {.8f, .9f, .6f, .8f, .4f, .5f}, {1, .8f, .8f, .9f, .6f, .7f, 0, .9f}};
        return h <= 16 ? DR[c][h - 1] : 0.0f;
    }
    case WT_EPIANO:                                      /* tine and tone bar, more bark to the right */
        return (h == 1 ? 1.0f : 0.0f) + (h == 2 ? 0.25f + 0.4f * u : 0.0f) + (h == 3 ? 0.1f + 0.3f * u : 0.0f) + (h == 7 ? 0.16f : 0.0f) +
               (h == 14 ? 0.10f + 0.1f * u : 0.0f) + (h > 3 && h < 13 ? 0.35f * u * u / x : 0.0f);
    case WT_GLASS: {                                     /* sparse high partials */
        static const uint8_t PA[5][5] = {{1, 5, 9, 14, 20}, {1, 6, 11, 17, 25}, {1, 4, 13, 19, 31}, {2, 7, 11, 23, 34}, {1, 8, 15, 27, 41}};
        int i;
        for (i = 0; i < 5; i++)
            if (h == PA[c][i])
                return 1.0f / (1.0f + (float)i * (0.9f - 0.35f * u));
        return 0.0f;
    }
    case WT_CHOIR:                                       /* soft vowels, breath above */
        return (0.35f / x + bump(x, VOW[(c + 3) % 5][0], 1.6f) + 0.45f * bump(x, VOW[(c + 3) % 5][1], 2.0f)) / (1.0f + 0.05f * x) * (h > 28 ? 0.2f : 1.0f);
    case WT_VOWEL:                                       /* sharp formants */
        return 0.12f / x + bump(x, VOW[c][0], 1.0f) + 0.7f * bump(x, VOW[c][1], 1.3f) + 0.4f * bump(x, VOW[c][2], 1.8f);
    case WT_DIDGE:                                       /* a drone whose overtone climbs */
        return 1.0f / (x * x * 0.4f + 0.6f) + 0.8f * bump(x, 4.0f + 4.0f * (float)c, 1.2f);
    case WT_HARSH:                                       /* flat, comb-like */
        return h < 64 ? (0.25f + 0.75f * fm_fabsf(fm_sinf(x * (0.31f + 0.23f * u)))) / fm_sqrtf(x) : 0.0f;
    case WT_OCTAVES:                                     /* octaves alone, climbing */
        return h == 1 << c ? 1.0f : h == 1 << (c + 1) ? 0.6f : (h & (h - 1)) == 0 && h < 64 ? 0.18f : 0.0f;
    case WT_CHORDS: {                                    /* a chord over a missing root: major, minor, sus4, 7th, 5ths */
        static const uint8_t CH[5][4] = {{4, 5, 6, 8}, {10, 12, 15, 20}, {6, 8, 9, 12}, {4, 5, 6, 7}, {4, 6, 9, 12}};
        float s = 0.0f;
        int i, m;
        for (i = 0; i < 4; i++)
            for (m = 1; m <= 6; m++)
                if (h == CH[c][i] * m)
                    s += 1.0f / (float)(m * m);
        return s;
    }
    case WT_TUBE:                                        /* a closed pipe opening */
        return (odd ? 1.0f : u * 0.8f) / fm_powf(x, 1.9f - 0.8f * u);
    case WT_WINDS:                                       /* flute to reed */
        return h == 1 ? 1.0f : (odd ? 0.9f : 0.45f) * u / (1.0f + fm_fabsf(x - 3.0f - 5.0f * u) * 0.5f) + (h < 6 ? 0.12f / x : 0.0f);
    case WT_STEEL: {                                     /* clangorous clusters */
        float a = fm_fabsf(fm_sinf(x * 1.618f * (1.0f + 0.12f * (float)c)));
        return a * a * a / (1.0f + 0.06f * x) + (h == 1 ? 0.5f : 0.0f);
    }
    case WT_BUZZ:                                        /* a narrowing pulse */
        return fm_fabsf(fm_sinf(x * FM_PI * (0.5f - 0.115f * (float)c))) / x * (1.0f + 0.03f * x * u);
    default:                                             /* RANDOM: five spectra of dice */
        return rnd01((uint32_t)c, (uint32_t)h, 5u) * rnd01((uint32_t)c, (uint32_t)h, 9u) / fm_powf(x, 0.55f);
    }
}

/* harmonics to a wave of n points, at one go: x[i] = the sum of a[h] sin(2 pi h i / n + phase h), h = 1..top (top < n / 2).
 * An inverse Fourier transform of n / 2 complex points, whose real and imaginary parts are the even and odd points of x */
static uint32_t phase_of(int h)          /* the same for a harmonic in every wave, so a sweep fades between spectra and never cancels */
{
    return h == 1 ? 0u : hash((uint32_t)h * 2654435761u) & 0x3FFFFFFFu;
}
static void harmonics(const float *a, float g, int top, int n, float *x)
{
    int m = n / 2, i, j, k, h, len;
    uint32_t one = 0xFFFFFFFFu / (uint32_t)n + 1u;         /* a turn over n */
    for (i = 0; i < n; i++)
        x[i] = 0.0f;
    for (h = 1; h <= top; h++) {
        uint32_t ph = phase_of(h);
        float v = a[h] * g * 0.5f, re = v * sin_u32(ph), im = -v * sin_u32(ph + 0x40000000u);
        float c = sin_u32((uint32_t)h * one + 0x40000000u), d = sin_u32((uint32_t)h * one), p = 1.0f - d;       /* 1 + j w: p + j c */
        if (a[h] * g < 1e-4f)
            continue;
        x[2 * h] += re * p - im * c;
        x[2 * h + 1] += re * c + im * p;
        k = m - h;                       /* its mirror: conj(C) (1 + j conj(w)) = conj(C) (1 + d + j c) */
        p = 1.0f + d;
        x[2 * k] += re * p + im * c;
        x[2 * k + 1] += re * c - im * p;
    }
    for (i = 1, j = 0; i < m; i++) {     /* bit-reversed order */
        for (k = m >> 1; j & k; k >>= 1)
            j ^= k;
        j ^= k;
        if (i < j) {
            float t = x[2 * i], u = x[2 * i + 1];
            x[2 * i] = x[2 * j];
            x[2 * i + 1] = x[2 * j + 1];
            x[2 * j] = t;
            x[2 * j + 1] = u;
        }
    }
    for (len = 2; len <= m; len <<= 1) {
        uint32_t w = 0xFFFFFFFFu / (uint32_t)len + 1u;
        for (k = 0; k < len / 2; k++) {
            float c = sin_u32((uint32_t)k * w + 0x40000000u), d = sin_u32((uint32_t)k * w);
            for (i = k; i < m; i += len) {
                float *u = x + 2 * i, *v = x + 2 * (i + len / 2), re = v[0] * c - v[1] * d, im = v[0] * d + v[1] * c;
                v[0] = u[0] - re;
                v[1] = u[1] - im;
                u[0] += re;
                u[1] += im;
            }
        }
    }
}

void wt_build(int table, wt_slot_t *out)
{
    static float amp[97];
    static float acc[513];
    int c, l, h, i;
    for (c = 0; c < WT_COL; c++) {
        float pw = 0.0f, g;
        for (h = 1; h <= 96; h++) {
            amp[h] = level(table, c, h);
            pw += amp[h] * amp[h];
        }
        g = 0.52f * fm_rsqrtf(pw * 0.5f + 1e-9f);        /* every wave at a saw's power */
        for (l = 0; l < WT_LEV; l++) {
            int n = 1 << (32 - WT_SH[l]);
            int16_t *w = out->w[c] + WT_AT[l];
            harmonics(amp, g, WT_H[l], n, acc);
            for (i = 0; i < n; i++)
                w[i] = (int16_t)(fm_clampf(acc[i], -3.9f, 3.9f) * 8192.0f);
            w[n] = w[0];
        }
    }
}

void wt_wave(int table, float pos, float *out, int n)    /* for the screen: 20 harmonics are plenty */
{
    int c = (int)pos, h, i;
    float f = pos - (float)c;
    if (c >= WT_COL - 1) {
        c = WT_COL - 2;
        f = 1.0f;
    }
    for (i = 0; i < n; i++)
        out[i] = 0.0f;
    for (h = 1; h <= 20; h++) {
        float a = level(table, c, h) * (1.0f - f) + level(table, c + 1, h) * f;
        uint32_t ph = h == 1 ? 0u : hash((uint32_t)h * 2654435761u) & 0x3FFFFFFFu, inc = (uint32_t)h * (0xFFFFFFFFu / (uint32_t)n);
        for (i = 0; i < n; i++, ph += inc)
            out[i] += a * sin_u32(ph);
    }
}
