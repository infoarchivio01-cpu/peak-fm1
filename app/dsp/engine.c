/* PEAK: the voices, their modulation, the arpeggiator and MIDI in.
 *
 * Signal path of a voice (Novation Peak user guide, "Simplified block diagram"):
 *   osc 1..3, ring 1*2, noise -> mixer -> overdrive -> filter -> post drive -> VCA -> pan
 * Two cores: the even voices on the first, the odd ones on the second when it runs, so a small chord is shared too. */
#define inline inline __attribute__((always_inline))        /* the maths goes into the functions that run from RAM: they cannot call out of it */
#include "fastmath.h"
#include "peak.h"
#include "wave.h"
#undef inline
#include "fx.h"
#include "seq.h"
#include "plat.h"
#include "fastmath.h"

#define SUB 64                           /* frames between looks at notes, arpeggio and clock: 1.5 ms */
#define TICK_S ((float)CR / SR)
#define TWO32 4294967296.0f

/* One sound, or two (split): the keys' and the sequencer's. Two share the voices, four each: the first's on the first core, the
 * second's on the other, so the heaviest core has as much to do as with one sound of eight. Everything a sound has of its own is
 * here twice, and P, C and VX() are the one the audio is busy with (cp). cp is 0 whenever the audio interrupt is not running:
 * the main loop only ever sees the first through them. The voices themselves run on both cores at once and never look at cp. */
PLAT_POOL static uint8_t PS[2][NP];
static int cp, split;
#define P (PS[cp])
#define NVP (split ? NV / 2 : NV)        /* the voices of a sound */
#define VX(i) VA[split ? 2 * (i) + cp : (i)]
static eng_global_t G = {.bpm = 120, .ext_clock = 1};
volatile int eng_two_cores;

/* ------------------------------------------------------------------ state --- */
enum { E_OFF, E_ATT, E_HOLD, E_DEC, E_REL };
typedef struct { uint8_t st; float v, h; } env_t;
typedef struct { float ca, cd, cr, sus, hold, vel; int rep; } envc_t;
typedef struct {
    uint8_t gl;                          /* how it moves to its pitch: 0 at once, 1 as GLIDE says now, 2 the sequencer's slide */
    uint8_t on, act, uix;                /* a key holds it; it sounds; its place in the unison */
    uint8_t note;
    uint32_t age;
    float vel, rnd, press, press_to;
    float pitch, target, udet, pan;      /* udet: its place in the unison, -1..1 */
    uint32_t ph[3], pa[3], pb[3];        /* the oscillators and their two density copies */
    float hb[3][2];                      /* the oscillators' treble filters */
    float o3[CR];                        /* osc 3's last tick, for FM into osc 1 */
    float drift[3], drift_to[3];
    env_t e[3];
    uint32_t lph[2], lrnd;
    float lv[2], lsh[2], lt;             /* LFO values (slewed), held random, seconds since the note */
    float z[4], c[8];                    /* filter states and coefficients (two stages of a1 a2 a3 k) */
    float amp, nlp;
    uint32_t seed;
    int fresh;
    volatile uint8_t cut;                /* the render ran late: fade out in one tick and stop */
} voice_t;
static voice_t VA[NV];

typedef struct { uint8_t a, b, d; float z; } slot_t;
typedef struct {
    uint32_t ph12[2], ph34[2], sw[2];    /* sw: MOTION's sway, the filter's and the shape's */
    float sh12[2], sh34[2];
    float base[3], e2p[3], l2p[3], shp[3], she[3], shl[3], vs[3], den[3], det[3], lev[3];
    uint8_t wave[3];
    const wt_slot_t *wt[3];
    float div, drift, nlp, lring, lnoise, vca;
    int fsh, f24;
    float frq, res, ovd, fea, fe1, fl1, fo3, key, fpd, fdv;
    envc_t e[3];
    float linc[2], lslew[2], lfade[2], glide_c, slide_c, udt, tun[3];
    int fixed[3];
    int ltyp[2], lcom[2], lfmd[2];
    float g34[2];                        /* LFO 3 and 4 */
    float motion, sway, spread;          /* MOTION: how much the LFOs do; past the middle, a sway of its own that any patch has */
    slot_t slot[NSLOT];
    int nslot, uses_fm;
    float wheel, expr, breath, bend, ani[2], tune;
} cooked_t;
PLAT_POOL static cooked_t CS[2];
#define C (CS[cp])
static struct {
    float bend[2], wheel[2], expr[2], breath[2];           /* a sound each */
    float ani[2], ani_to[2];
    uint32_t seed, age, rr[2];
    int last[2], edits;                  /* last: the voice begun last, among its sound's */
    volatile uint8_t loading[2];
    volatile uint8_t wait[2];            /* the patch is on its way (eng_hold): quiet, what comes waits */
    uint8_t latch, sustain;
} S = {.seed = 0x1234567u, .expr = {1.0f, 1.0f}};
/* each voice's own calibration: how far its oscillators and filter sit from true (DIVERGE, FLT DIV) */
static const float DIVP[NV][3] = {{.31f, -.72f, .55f}, {-.48f, .22f, -.9f}, {.83f, -.15f, -.37f}, {-.66f, .94f, .12f},
                                  {.05f, -.51f, .78f}, {-.27f, .63f, -.44f}, {.91f, -.33f, .2f}, {-.12f, .4f, -.81f}};
static const float DIVF[NV] = {.4f, -.7f, .15f, .9f, -.35f, -.95f, .65f, -.1f};

static inline __attribute__((always_inline)) float rnd(uint32_t *s)            /* -1 .. 1 */
{
    *s ^= *s << 13;
    *s ^= *s >> 17;
    *s ^= *s << 5;
    return (float)(int32_t)*s * (1.0f / 2147483648.0f);
}
static inline __attribute__((always_inline)) float sat(float x)
{
    if (x > 1.5f)
        return 1.0f;
    if (x < -1.5f)
        return -1.0f;
    return x - x * x * x * 0.148148148f;
}
static float bi(int id) { return fm_clampf(((float)P[id] - 64.0f) * (1.0f / 63.0f), -1.0f, 1.0f); }
static float un(int id) { return (float)P[id] * (1.0f / 127.0f); }
static float sq2(float x) { return x * fm_fabsf(x); }       /* a square that keeps its sign: fine near the middle */

/* ------------------------------------------------------------------- cook --- */
/* the patch's bytes to the units the voices use, once a block */
static const uint16_t LSYN[36] = {0, 1536, 1152, 1002, 864, 768, 720, 672, 576, 512, 480, 448, 432, 384, 320, 288, 256, 192, 144,
                                  128, 96, 72, 64, 48, 36, 32, 24, 18, 16, 12, 9, 8, 6, 4, 3, 2};
extern const uint8_t FX_TICKS[19];
static float clk_bpm = 120.0f;           /* the tempo now, internal or the MIDI clock's */

static float lfo_hz(int rng, int rat)
{
    if (rng == 2)
        return clk_bpm * (24.0f / 60.0f) / (float)LSYN[1 + rat * 34 / 255];
    return fm_minf(0.02f * fm_exp2f((float)rat * (13.2877f / 255.0f)) * (rng ? 8.0f : 1.0f), 900.0f);
}

static void cook_env(envc_t *e, int id, float soft)
{
    float a = fm_clampf((float)P[id] + soft, 0.0f, 127.0f), r = fm_clampf((float)P[id + 4] + soft, 0.0f, 127.0f);
    /* attack to 18 s, decay to 22 s, release to 24 s, hold to 0.5 s: the original's ranges */
    float ta = 0.0008f * fm_exp2f(a * (14.46f / 127.0f)), td = 0.004f * fm_exp2f((float)P[id + 2] * (12.43f / 127.0f));
    float tr = 0.004f * fm_exp2f(r * (12.55f / 127.0f));
    e->ca = 1.609f / ta;                 /* per second: the tick turns them into its own coefficients */
    e->cd = 4.0f / td;
    e->cr = 4.0f / tr;
    e->hold = (float)P[id + 1] * (0.5f / 127.0f);
    e->sus = un(id + 3);
    e->vel = ((float)P[id + 5] - 64.0f) * (1.0f / 63.0f);
    e->rep = P[id + 6];
}

static int tune_jumps[2] = {1, 1};       /* a new patch: its tuning at once */
#define tune_jump (tune_jumps[cp])
static float balance(void)               /* two sounds: the one BALANCE leans away from gets quieter */
{
    float q = !split ? 0.0f : (float)(cp ? -G.bal : G.bal) * (1.0f / 16.0f);
    return q > 0.0f ? (1.0f - q) * (1.0f - q) : 1.0f;
}
static void cook(void)
{
    int i, k;
    float tmb = bi(P_MTB);
    for (i = 0; i < 3; i++) {
        int o = P_O1RNG + i * OSZ;
        float d = (float)P[o + 1] - 64.0f + ((float)P[o + 2] - 128.0f) * 0.01f;
        C.tun[i] = tune_jump ? d : C.tun[i] + (d - C.tun[i]) * 0.3f;       /* a turned knob sweeps, it does not step */
        C.fixed[i] = P[o] >= RNG_FREE;
        C.base[i] = C.tun[i] + (C.fixed[i] ? (P[o] == RNG_SLOW ? -24.0f : 60.0f) : ((float)P[o] - 2.0f) * 12.0f);
        C.wave[i] = P[o + 3];
        C.e2p[i] = sq2(bi(o + 5)) * 48.0f;
        C.l2p[i] = sq2(bi(o + 6)) * 24.0f;
        C.shp[i] = bi(o + 7) + tmb;
        C.she[i] = bi(o + 8) * 2.0f;
        C.shl[i] = bi(o + 9);
        C.vs[i] = (float)P[o + 10] * (1.0f / 16.0f);
        C.den[i] = un(o + 11);
        d = un(o + 12);
        C.det[i] = d * d * 0.028f;       /* up to about 48 cents each way */
        d = (float)P[P_LV1 + i] * (1.0f / 255.0f);
        C.lev[i] = d * d * 0.5f;
    }
    tune_jump = 0;
    C.div = un(P_DIV) * 0.35f;
    C.drift = un(P_DRF) * 0.30f;
    C.nlp = 0.004f + 0.996f * fm_powf(un(P_NLP), 2.6f);
    C.lring = (float)P[P_LVR] * (float)P[P_LVR] * (0.8f / 65025.0f);
    C.lnoise = (float)P[P_LVN] * (float)P[P_LVN] * (0.55f / 65025.0f);
    C.vca = un(P_VCA) * fm_exp2f(((float)P[P_LVL] - 64.0f) * (1.0f / 64.0f)) * 0.42f * balance();
    C.fsh = P[P_FSH];
    C.f24 = P[P_FSL];
    C.frq += ((float)P[P_FRQ] * (10.25f / 255.0f) - C.frq) * 0.18f;    /* octaves over 16 Hz, smoothed */
    C.res += (un(P_RES) - C.res) * 0.25f;
    C.ovd = un(P_OVD);
    C.fea = bi(P_FEA) * 8.0f;
    C.fe1 = bi(P_FE1) * 8.0f;
    C.fl1 = sq2(bi(P_FL1)) * 4.0f;
    C.fo3 = un(P_FO3);
    C.key = un(P_KEY);
    C.fpd = un(P_FPD);
    C.fdv = un(P_FDV) * 0.6f;
    {
        float soft = ((float)P[P_MSO] - 64.0f) * 1.1f;
        cook_env(&C.e[0], P_EAA, soft);
        cook_env(&C.e[1], P_E1A, 0.0f);
        cook_env(&C.e[2], P_E2A, 0.0f);
    }
    C.motion = (float)P[P_MMO] * (1.0f / 64.0f);
    C.sway = fm_maxf(C.motion - 1.0f, 0.0f);
    if (C.motion < 1.0f) {               /* the other way everything comes to rest, the drift too */
        C.drift *= C.motion;
        C.div *= C.motion;
    }
    for (i = 0; i < 2; i++) {
        int o = P_L1TYP + i * LSZ;
        float hz = lfo_hz(P[o + 1], P[o + 2]);
        C.ltyp[i] = P[o];
        C.linc[i] = hz * TICK_S;         /* turns a tick */
        C.lfade[i] = P[o + 3] ? 0.02f * fm_exp2f((float)P[o + 3] * (9.6f / 127.0f)) : 0.0f;
        C.lfmd[i] = P[o + 4];
        C.lslew[i] = P[o + 5] ? 1.0f - fm_expf(-TICK_S / (0.0006f * fm_exp2f((float)P[o + 5] * (11.0f / 127.0f)))) : 1.0f;
        C.lcom[i] = P[o + 7];
    }
    C.slide_c = 1.0f - fm_expf(-3.0f * TICK_S / (0.002f * fm_exp2f((float)P[P_GLT] * 0.1f)));
    C.glide_c = P[P_GLO] ? C.slide_c : 1.0f;
    C.udt = un(P_UDT) * un(P_UDT) * 0.75f;
    C.spread = un(P_USP);
    C.nslot = C.uses_fm = 0;
    for (i = 0; i < NSLOT; i++) {
        int o = P_M1A + i * 4;
        float z = ((float)P[o + 3] - 64.0f) * (1.0f / 63.0f);
        slot_t *s = &C.slot[C.nslot];
        if (P[o + 3] == 64)
            continue;
        s->a = P[o];
        s->b = P[o + 1];
        s->d = k = P[o + 2];
        s->z = k <= D_P3 ? sq2(z) * 48.0f : k <= D_VS3 ? z * 8.0f : k <= D_SH3 ? z * 2.0f : k == D_FREQ ? z * 8.0f :
               k == D_L1R || k == D_L2R ? z * 6.0f : k >= D_AA && k <= D_2R ? z * -8.0f :
               k >= D_FM12 && k <= D_FMN1 ? sq2(z) * 1.4f : z;
        if (k >= D_FM12 && k <= D_FMN1)
            C.uses_fm = 1;
        C.nslot++;
    }
    C.tune = (float)G.tune * 0.01f;
}
/* two sounds: cooking both every block cost what the heaviest pairs did not have left. One that has not moved is as it was: cooked again only
 * when something in it changes, and on until what glides there has arrived */
static struct { uint8_t p[NP], left; int8_t bal, tune; float bpm; } cooked[2];
static void cook_moved(void)
{
    int i, same = cooked[cp].bal == G.bal && cooked[cp].tune == G.tune;
    for (i = 0; i < NP && same; i++)
        same = cooked[cp].p[i] == P[i];
    if ((P[P_L1RNG] == 2 || P[P_L2RNG] == 2) && fm_fabsf(cooked[cp].bpm - clk_bpm) > 0.01f)
        same = 0;                        /* an LFO in time with the tempo */
    if (!same) {
        for (i = 0; i < NP; i++)
            cooked[cp].p[i] = P[i];
        cooked[cp].bal = G.bal;
        cooked[cp].tune = G.tune;
        cooked[cp].bpm = clk_bpm;
        cooked[cp].left = 80;
    }
    if (cooked[cp].left) {
        cooked[cp].left--;
        cook();
    }
}

/* ------------------------------------------------------------ oscillators --- */
/* A step rounded over four samples: the residual of a cubic B-spline step, x samples away from it (0..2). It leaves far
 * less to fold back than the usual two-sample polyBLEP; the treble it takes is given back by treble() below */
PLAT_RAM_CODE static inline float edge(float x)
{
    float y;
    if (x < 1.0f)
        return 1.0f + x * (-1.33333333f + x * x * (0.66666667f - 0.25f * x));
    y = 2.0f - x;
    y *= y;
    return y * y * 0.08333333f;
}
PLAT_RAM_CODE static inline float saw_at(uint32_t q, uint32_t inc2, float idt)
{
    float t = (float)(int32_t)(q >> 8) * (1.0f / 16777216.0f), s = t + t - 1.0f;
    if (q < inc2)
        s += edge(t * idt);
    else if (q > 0u - inc2)
        s -= edge((1.0f - t) * idt);
    return s;
}
PLAT_RAM_CODE static void saw_add(const uint32_t *pp, uint32_t off, uint32_t inc, float g, float *o)
{
    float idt = TWO32 / (float)(int32_t)inc;
    int i;
    for (i = 0; i < CR; i++)
        o[i] += g * saw_at(pp[i] + off, inc * 2u, idt);
}
/* the treble a rounded step loses (3 dB at 10 kHz), back again: a symmetric three-tap filter, a sample late */
PLAT_RAM_CODE static void treble(float *h, float *o)
{
    int i;
    float a = h[0], b = h[1];
    for (i = 0; i < CR; i++) {
        float x = o[i];
        o[i] = 1.52f * b - 0.26f * (a + x);
        a = b;
        b = x;
    }
    h[0] = a;
    h[1] = b;
}

/* the slave of a hidden master: Vsync. The phase is the master's times a ratio, so nothing is kept between ticks;
 * the master's reset is rounded as the saw's own step is, by the size of its jump */
PLAT_RAM_CODE static inline float frac1(float x) { return x - (float)(int32_t)x; }
PLAT_RAM_CODE static void sync_edge(const uint32_t *pp, uint32_t inc, float jump, float *o)
{
    float idt = TWO32 / (float)(int32_t)inc, h = 0.5f * jump;
    uint32_t inc2 = inc * 2u;
    int i;
    for (i = 0; i < CR; i++) {
        uint32_t q = pp[i];
        if (q < inc2)
            o[i] -= h * edge((float)(int32_t)(q >> 8) * (1.0f / 16777216.0f) * idt);
        else if (q > 0u - inc2)
            o[i] += h * edge((1.0f - (float)(int32_t)(q >> 8) * (1.0f / 16777216.0f)) * idt);
    }
}
PLAT_RAM_CODE static void saw_sync(const uint32_t *pp, uint32_t inc, float ratio, float off, float g, float *o)
{
    float dtm = (float)(int32_t)inc * (1.0f / TWO32), dts = dtm * ratio, idt = 1.0f / dts, idm = 1.0f / dtm, tmp[CR];
    int i, top = (int)(ratio + off);
    float last, first = (1.0f - off) * idt;
    if ((float)top >= ratio + off)       /* its last own step before the reset, and the first after, in samples from it */
        top--;
    last = top >= 1 ? (ratio + off - (float)top) * idt : 9.0f;
    for (i = 0; i < CR; i++) {
        float m = (float)(int32_t)(pp[i] >> 8) * (1.0f / 16777216.0f), x = m * ratio, y = x + off, t, s, d;
        int k = (int)y;
        t = y - (float)k;
        s = t + t - 1.0f;
        if (k >= 1 && t < 2.0f * dts)
            s += edge(t * idt);
        if (1.0f - t < 2.0f * dts && 1.0f - t < ratio - x)
            s -= edge((1.0f - t) * idt);
        if ((d = m * idm + last) < 2.0f) /* steps on the other side of the reset still reach here */
            s += edge(d);
        if ((d = (1.0f - m) * idm + first) < 2.0f && 1.0f - off < ratio)
            s -= edge(d);
        tmp[i] = s;
    }
    sync_edge(pp, inc, 2.0f * (off - (ratio + off - (float)top)), tmp);
    for (i = 0; i < CR; i++)
        o[i] += g * tmp[i];
}

static inline __attribute__((always_inline)) float tri_u32(uint32_t q)                    /* starts at 0 and rises, as the sine */
{
    int32_t s = (int32_t)(q + 0x40000000u);
    return 1.0f - 2.0f * fm_fabsf((float)s * (1.0f / 2147483648.0f));
}
/* the triangle's Shape: towards a square one way, folded over itself the other */
PLAT_RAM_CODE static inline float tri_shape(float t, float sh)
{
    if (sh >= 0.0f)
        return fm_clampf(t * (1.0f + sh * 9.0f), -1.0f, 1.0f);
    t *= 1.0f - sh * 3.2f;
    if (t > 1.0f || t < -1.0f) {
        t = (t + 1.0f) * 0.25f;
        t -= fm_floorf(t);
        t = t < 0.5f ? 4.0f * t - 1.0f : 3.0f - 4.0f * t;
    }
    return t;
}
PLAT_RAM_CODE static float wt_at(const wt_slot_t *w, int c, float f, int l, uint32_t q)
{
    uint32_t sh = WT_SH[l], i = q >> sh;
    float fr = (float)(int32_t)((q << (32u - sh)) >> 8) * (1.0f / 16777216.0f);
    const int16_t *a = w->w[c] + WT_AT[l] + i, *b = w->w[c + 1] + WT_AT[l] + i;
    float x = (float)a[0] + (float)(a[1] - a[0]) * fr, y = (float)b[0] + (float)(b[1] - b[0]) * fr;
    return (x + (y - x) * f) * (1.0f / 8192.0f);
}

#undef C                                 /* (on either core: by the voice, not by cp) */
#define C (*cc)
PLAT_RAM_CODE static void osc_tick(voice_t *v, int k, uint32_t inc, float sh, float vs, const float *fm, float fmk, const float *fn, float fnk,
                     float *o)
{
    const cooked_t *const cc = &CS[split ? (int)(v - VA) & 1 : 0];
    uint32_t pp[CR], p = v->ph[k];
    int i, w = C.wave[k];
    float ratio = 1.0f + vs;
    sh = fm_clampf(sh, -1.0f, 1.0f);
    for (i = 0; i < CR; i++, p += inc)
        pp[i] = p;
    v->ph[k] = p;
    if (fmk != 0.0f)                     /* linear FM as a phase offset, up to 1.4 turns */
        for (i = 0; i < CR; i++)
            pp[i] += (uint32_t)(int32_t)(fm_clampf(fm[i] * fmk, -1.9f, 1.9f) * 1073741824.0f) << 2;
    if (fnk != 0.0f)
        for (i = 0; i < CR; i++)
            pp[i] += (uint32_t)(int32_t)(fm_clampf(fn[i] * fnk, -1.9f, 1.9f) * 1073741824.0f) << 2;
    for (i = 0; i < CR; i++)
        o[i] = 0.0f;
    if (w == W_SAW) {
        float a = fm_fabsf(sh), den = C.den[k], g = den > 0.004f ? fm_rsqrtf(1.0f + 1.6f * den * den) : 1.0f;
        if (vs > 0.01f) {
            saw_sync(pp, inc, ratio, 0.0f, g * (a > 0.01f ? 0.62f : 1.0f), o);
            if (a > 0.01f)
                saw_sync(pp, inc, ratio, a * 0.5f, g * 0.62f, o);
        } else {
            saw_add(pp, 0u, inc, g * (a > 0.01f ? 0.62f : 1.0f), o);
            if (a > 0.01f)               /* Shape: a second saw slides away from the first */
                saw_add(pp, (uint32_t)(int32_t)(a * 2147483000.0f), inc, g * 0.62f, o);
        }
        if (den > 0.004f) {              /* Density: two more saws, detuned */
            uint32_t ia = (uint32_t)(int32_t)((float)(int32_t)inc * (1.0f + C.det[k])), ib = (uint32_t)(int32_t)((float)(int32_t)inc * (1.0f - C.det[k] * 0.94f));
            uint32_t qa[CR], qb[CR];
            for (i = 0; i < CR; i++) {
                qa[i] = v->pa[k];
                qb[i] = v->pb[k];
                v->pa[k] += ia;
                v->pb[k] += ib;
            }
            saw_add(qa, 0u, ia, g * den, o);
            saw_add(qb, 0u, ib, g * den, o);
        }
        treble(v->hb[k], o);
        return;
    }
    if (w == W_PULSE) {                  /* two saws apart by the width; Shape 0 is a square */
        float pw = 0.5f + sh * 0.47f;
        if (vs > 0.01f) {
            saw_sync(pp, inc, ratio, 0.0f, 0.8f, o);
            saw_sync(pp, inc, ratio, pw, -0.8f, o);
        } else {
            saw_add(pp, 0u, inc, 0.8f, o);
            saw_add(pp, (uint32_t)(int32_t)(pw * 2147483000.0f) << 1, inc, -0.8f, o);
        }
        treble(v->hb[k], o);
        return;
    }
    {
        uint32_t sp[CR], end = (uint32_t)(int32_t)(frac1(ratio) * 2147483000.0f) << 1;
        const uint32_t *q = pp;
        float jump = 0.0f;
        if (vs > 0.01f) {
            for (i = 0; i < CR; i++)
                sp[i] = (uint32_t)(int32_t)(frac1((float)(int32_t)(pp[i] >> 8) * (1.0f / 16777216.0f) * ratio) * 2147483000.0f) << 1;
            q = sp;
        }
        if (w == W_SINE) {               /* Shape bends the sine by itself: harmonics from none */
            float b = sh * 0.42f;
            for (i = 0; i < CR; i++)
                o[i] = sin_u32(q[i] + ((uint32_t)(int32_t)(b * sin_u32(q[i]) * 1073741824.0f) << 2));
            if (vs > 0.01f)
                jump = -sin_u32(end + ((uint32_t)(int32_t)(b * sin_u32(end) * 1073741824.0f) << 2));
        } else if (w == W_TRI) {
            sh *= fm_clampf(1.15f - (float)(int32_t)inc * ratio * (1.0f / 4.2e8f), 0.0f, 1.0f);   /* high notes: less folding, less folded back */
            for (i = 0; i < CR; i++)
                o[i] = tri_shape(tri_u32(q[i]), sh);
            if (vs > 0.01f)
                jump = -tri_shape(tri_u32(end), sh);
        } else {
            float x = (sh + 1.0f) * 2.0f;
            int c = (int)x, l = 0;
            const wt_slot_t *t = C.wt[k];
            float top = (float)(int32_t)inc * ratio;
            if (!t)
                return;
            if (c > WT_COL - 2)
                c = WT_COL - 2;
            x -= (float)c;
            while (l < WT_LEV - 1 && top * (float)(96 >> l) > 1.95e9f)
                l++;
            for (i = 0; i < CR; i++)
                o[i] = wt_at(t, c, x, l, q[i]);
            if (vs > 0.01f)
                jump = wt_at(t, c, x, l, 0u) - wt_at(t, c, x, l, end);
        }
        if (vs > 0.01f)
            sync_edge(pp, inc, jump, o);
    }
}

/* ------------------------------------------------------------------ voice --- */
static inline __attribute__((always_inline)) void env_step(env_t *e, const envc_t *c, float ma, float md, float mr, int gate)
{
    if (!gate && e->st != E_OFF && e->st != E_REL)
        e->st = E_REL;
    switch (e->st) {
    case E_ATT:
        e->v += (1.25f - e->v) * (1.0f - fm_expf(-TICK_S * c->ca * ma));
        if (e->v >= 1.0f) {
            e->v = 1.0f;
            e->h = 0.0f;
            e->st = E_HOLD;
        }
        break;
    case E_HOLD:
        e->h += TICK_S;
        if (e->h >= c->hold)
            e->st = E_DEC;
        break;
    case E_DEC:
        e->v += (c->sus - e->v) * (1.0f - fm_expf(-TICK_S * c->cd * md));
        if (c->rep && e->v - c->sus < 0.02f)
            e->st = E_ATT;               /* REPEAT: attack, hold and decay again while the key is down */
        break;
    case E_REL:
        e->v -= e->v * (1.0f - fm_expf(-TICK_S * c->cr * mr));
        if (e->v < 0.0004f) {
            e->v = 0.0f;
            e->st = E_OFF;
        }
        break;
    default:
        e->v = 0.0f;
    }
}

static inline __attribute__((always_inline)) float lfo_wave(int typ, uint32_t ph, float sh)
{
    switch (typ) {
    case L_TRI: return tri_u32(ph);
    case L_SAW: return 1.0f - 2.0f * (float)(int32_t)(ph >> 8) * (1.0f / 16777216.0f);
    case L_SQR: return ph < 0x80000000u ? 1.0f : -1.0f;
    default: return sh;
    }
}

static inline __attribute__((always_inline)) void coef(float *c, float f, float k)             /* a stage of the filter at f Hz, damping k */
{
    float g = fm_tanf(FM_PI * f * (1.0f / SR));
    c[0] = 1.0f / (1.0f + g * (g + k));
    c[1] = g * c[0];
    c[2] = g * c[1];
    c[3] = k;
}

/* the filter: two state-variable stages in a row (24 dB) or the second alone (12 dB). The resonance is held by a cubic
 * loss in its own feedback, so it sings, growls and never runs away. mod: osc 3 or noise moving the cutoff at audio rate */
PLAT_RAM_CODE static void filter_tick(voice_t *v, float *x, const float *to, const float *mod, float fhz)
{
    const cooked_t *const cc = &CS[split ? (int)(v - VA) & 1 : 0];
    float z1 = v->z[0], z2 = v->z[1], z3 = v->z[2], z4 = v->z[3], c[8], d[8];
    int i, k, f24 = C.f24, sh = C.fsh;
    for (k = 0; k < 8; k++) {
        c[k] = v->c[k];
        d[k] = (to[k] - c[k]) * (1.0f / CR);
    }
    for (i = 0; i < CR; i++) {
        float in = x[i], v1, v2, v3, y, q;
        if (mod) {                       /* a new cutoff every sample: its coefficients too (a tangent's first terms) */
            float w = FM_PI * (1.0f / SR) * fm_clampf(fhz * fm_maxf(1.0f + mod[i], 0.04f), 16.0f, 15000.0f), g = w * (1.0f + w * w * 0.38f);
            c[0] = c[4] = 0.0f;
            if (f24) {
                c[0] = 1.0f / (1.0f + g * (g + to[3]));
                c[1] = g * c[0];
                c[2] = g * c[1];
                c[3] = to[3];
            }
            c[4] = 1.0f / (1.0f + g * (g + to[7]));
            c[5] = g * c[4];
            c[6] = g * c[5];
            c[7] = to[7];
        } else {
            for (k = 0; k < 8; k++)
                c[k] += d[k];
        }
        y = in;
        if (f24) {
            v3 = y - z2;
            v1 = c[0] * z1 + c[1] * v3;
            v2 = z2 + c[1] * z1 + c[2] * v3;
            z1 = 2.0f * v1 - z1;
            z2 = 2.0f * v2 - z2;
            y = sh == F_LP ? v2 : sh == F_BP ? c[3] * v1 : y - c[3] * v1 - v2;
        }
        q = fm_clampf(z3, -1.8f, 1.8f);
        v3 = y - z4 - 0.2f * q * q * q;
        v1 = c[4] * z3 + c[5] * v3;
        v2 = z4 + c[5] * z3 + c[6] * v3;
        z3 = 2.0f * v1 - z3;
        z4 = 2.0f * v2 - z4;
        x[i] = sh == F_LP ? v2 : sh == F_BP ? (0.35f + c[7]) * v1 : y - c[7] * v1 - v2;
    }
    for (k = 0; k < 8; k++)
        v->c[k] = to[k];
    v->z[0] = fm_clampf(z1, -8.0f, 8.0f);
    v->z[1] = fm_clampf(z2, -8.0f, 8.0f);
    v->z[2] = fm_clampf(z3, -8.0f, 8.0f);
    v->z[3] = fm_clampf(z4, -8.0f, 8.0f);
}

PLAT_RAM_CODE static void voice_tick(voice_t *v, int vi, int tick, float *ol, float *or_)
{
    const cooked_t *const cc = &CS[split ? (int)(v - VA) & 1 : 0];
    float s[NSRC], d[NDST], o1[CR], o2[CR], ns[CR], x[CR], lfo[2], to[8];
    float e0, e1, e2, res, k2, fhz, oct, amp, da, pan, gl, gr, drv, pd, fo3, nf, kf;
    uint32_t inc[3];
    int i, k, need1, need2, need3, needn;
    /* the LFOs: one a voice, or in step across them (COMMON) */
    v->lt += TICK_S;
    for (k = 0; k < 2; k++) {
        uint32_t ph;
        float y, t = C.lfade[k], g = 1.0f;
        if (C.lcom[k]) {
            ph = C.ph12[k] + (uint32_t)tick * (uint32_t)(int32_t)(C.linc[k] * TWO32 * 0.5f) * 2u;
            y = lfo_wave(C.ltyp[k], ph, C.sh12[k]);
        } else {
            y = lfo_wave(C.ltyp[k], v->lph[k], v->lsh[k]);
        }
        v->lv[k] += (y - v->lv[k]) * C.lslew[k];
        if (t > 0.0f) {
            float u = v->lt / t;
            switch (C.lfmd[k]) {
            case 0: g = fm_minf(u, 1.0f); break;
            case 1: g = fm_maxf(1.0f - u, 0.0f); break;
            case 2: g = u >= 1.0f ? 1.0f : 0.0f; break;
            default: g = u >= 1.0f ? 0.0f : 1.0f;
            }
        }
        lfo[k] = v->lv[k] * g * C.motion;
    }
    v->press += (v->press_to - v->press) * 0.02f;
    /* velocity scales an envelope by its amount; at 0 the envelope ignores it */
    e0 = v->e[0].v * (C.e[0].vel >= 0.0f ? 1.0f - C.e[0].vel * (1.0f - v->vel) : 1.0f + C.e[0].vel * v->vel);
    e1 = v->e[1].v * (C.e[1].vel >= 0.0f ? 1.0f - C.e[1].vel * (1.0f - v->vel) : 1.0f + C.e[1].vel * v->vel);
    e2 = v->e[2].v * (C.e[2].vel >= 0.0f ? 1.0f - C.e[2].vel * (1.0f - v->vel) : 1.0f + C.e[2].vel * v->vel);
    for (i = 0; i < NDST; i++)
        d[i] = 0.0f;
    if (C.nslot) {
        s[S_DIRECT] = 1.0f;
        s[S_WHEEL] = C.wheel;
        s[S_AFTER] = v->press;
        s[S_EXPR] = C.expr;
        s[S_BREATH] = C.breath;
        s[S_VEL] = v->vel;
        s[S_KEY] = ((float)v->note - 60.0f) * (1.0f / 48.0f);
        s[S_L1] = lfo[0];
        s[S_L1P] = 0.5f * (lfo[0] + C.motion);
        s[S_L2] = lfo[1];
        s[S_L2P] = 0.5f * (lfo[1] + C.motion);
        s[S_AENV] = e0;
        s[S_ENV1] = e1;
        s[S_ENV2] = e2;
        s[S_ANI1] = C.ani[0];
        s[S_ANI2] = C.ani[1];
        s[S_RAND] = v->rnd;
        s[S_L3] = C.g34[0] * C.motion;
        s[S_L3P] = 0.5f * (C.g34[0] + 1.0f) * C.motion;
        s[S_L4] = C.g34[1] * C.motion;
        s[S_L4P] = 0.5f * (C.g34[1] + 1.0f) * C.motion;
        s[S_BENDP] = fm_maxf(C.bend, 0.0f);
        s[S_BENDM] = fm_maxf(-C.bend, 0.0f);
        for (i = 0; i < C.nslot; i++)    /* the two sources of a slot multiply; slots on one destination add */
            d[C.slot[i].d] += s[C.slot[i].a] * s[C.slot[i].b] * C.slot[i].z;
    }
    if (C.sway > 0.0f) {                 /* the voices a little after each other, as in a wave */
        uint32_t o = (uint32_t)vi * 0x09000000u;
        float a = sin_u32(C.sw[0] + o), b = sin_u32(C.sw[1] + 3u * o);
        d[D_FREQ] += C.sway * (1.7f * a - 0.5f);
        d[D_SH1] += C.sway * 0.5f * b;
        d[D_SH2] -= C.sway * 0.5f * b;
        d[D_SH3] += C.sway * 0.35f * a;
        d[D_PITCH] += C.sway * 0.09f * b;
    }
    for (k = 0; k < 2; k++) {
        float t = C.linc[k];
        uint32_t was = v->lph[k];
        if (d[D_L1R + k] != 0.0f)
            t *= fm_exp2f(d[D_L1R + k]);
        v->lph[k] += (uint32_t)(int32_t)(fm_minf(t, 0.49f) * TWO32 * 0.5f) * 2u;
        if (v->lph[k] < was)
            v->lsh[k] = rnd(&v->seed);
    }
    for (k = 0; k < 3; k++) {
        const float *m = d + D_AA + 3 * k;
        env_step(&v->e[k], &C.e[k], m[0] != 0.0f ? fm_exp2f(m[0]) : 1.0f, m[1] != 0.0f ? fm_exp2f(m[1]) : 1.0f,
                 m[2] != 0.0f ? fm_exp2f(m[2]) : 1.0f, v->on);
    }
    if (v->e[0].st == E_OFF) {
        v->act = 0;
        v->amp = 0.0f;
        return;
    }
    /* pitch */
    v->pitch += (v->target - v->pitch) * (!v->gl ? 1.0f : v->gl == 1u ? C.glide_c : C.slide_c);
    if ((tick & 3) == 0 && C.drift > 0.0f)
        for (k = 0; k < 3; k++) {        /* DRIFT: each oscillator wanders on its own */
            if (fm_fabsf(v->drift_to[k] - v->drift[k]) < 0.05f)
                v->drift_to[k] = rnd(&v->seed);
            v->drift[k] += (v->drift_to[k] - v->drift[k]) * 0.0016f;
        }
    for (k = 0; k < 3; k++) {
        float p = (C.fixed[k] ? 0.0f : v->pitch + C.bend * 2.0f) + C.tune + v->udet * C.udt + C.base[k] + d[D_PITCH] + d[D_P1 + k] + C.e2p[k] * e2 + C.l2p[k] * lfo[1] +
                  C.div * DIVP[vi][k] + C.drift * v->drift[k];
        float f = 440.0f * fm_exp2f((fm_clampf(p, -20.0f, 134.0f) - 69.0f) * (1.0f / 12.0f));
        inc[k] = (uint32_t)(int32_t)(fm_minf(f, 19500.0f) * (TWO32 / SR));
    }
    /* which sources are heard, or needed by another */
    fo3 = fm_maxf(C.fo3 * C.fo3 * 2.5f + d[D_O3F] * 2.5f, 0.0f);
    nf = d[D_NF] * 2.0f;
    {
        float l1 = fm_clampf(C.lev[0] + 0.5f * d[D_LV1], 0.0f, 1.0f), l2 = fm_clampf(C.lev[1] + 0.5f * d[D_LV2], 0.0f, 1.0f),
              l3 = fm_clampf(C.lev[2] + 0.5f * d[D_LV3], 0.0f, 1.0f), lr = fm_clampf(C.lring + d[D_RING], 0.0f, 1.2f),
              ln = fm_clampf(C.lnoise + 0.6f * d[D_NOISE], 0.0f, 1.0f), *o3 = v->o3, f31 = d[D_FM31];
        needn = ln > 1e-4f || nf != 0.0f || d[D_FMN1] != 0.0f;
        need1 = l1 > 1e-4f || lr > 1e-4f || d[D_FM12] != 0.0f;
        need3 = l3 > 1e-4f || fo3 > 1e-4f || (f31 != 0.0f && need1);
        need2 = l2 > 1e-4f || lr > 1e-4f || (d[D_FM23] != 0.0f && need3);
        if (needn)
            for (i = 0; i < CR; i++) {
                v->nlp += (rnd(&v->seed) - v->nlp) * C.nlp;
                ns[i] = v->nlp;
            }
        /* FM runs in a ring, 1 > 2 > 3 > 1: osc 3 reaches osc 1 a tick late, a phase nobody hears */
        if (need1)
            osc_tick(v, 0, inc[0], C.shp[0] + C.she[0] * e1 + C.shl[0] * lfo[0] + d[D_SH1], fm_clampf(C.vs[0] + d[D_VS1], 0.0f, 15.0f), o3, f31, ns,
                     needn ? d[D_FMN1] : 0.0f, o1);
        if (need2)
            osc_tick(v, 1, inc[1], C.shp[1] + C.she[1] * e1 + C.shl[1] * lfo[0] + d[D_SH2], fm_clampf(C.vs[1] + d[D_VS2], 0.0f, 15.0f), o1,
                     need1 ? d[D_FM12] : 0.0f, ns, 0.0f, o2);
        if (need3)
            osc_tick(v, 2, inc[2], C.shp[2] + C.she[2] * e1 + C.shl[2] * lfo[0] + d[D_SH3], fm_clampf(C.vs[2] + d[D_VS3], 0.0f, 15.0f), o2,
                     need2 ? d[D_FM23] : 0.0f, ns, 0.0f, o3);
        for (i = 0; i < CR; i++)
            x[i] = 1e-5f * (float)((i & 1) * 2 - 1);      /* a trace of hiss: a self-oscillating filter starts from it */
        if (l1 > 1e-4f)
            for (i = 0; i < CR; i++)
                x[i] += o1[i] * l1;
        if (l2 > 1e-4f)
            for (i = 0; i < CR; i++)
                x[i] += o2[i] * l2;
        if (l3 > 1e-4f)
            for (i = 0; i < CR; i++)
                x[i] += o3[i] * l3;
        if (lr > 1e-4f)
            for (i = 0; i < CR; i++)
                x[i] += o1[i] * o2[i] * lr;
        if (ln > 1e-4f)
            for (i = 0; i < CR; i++)
                x[i] += ns[i] * ln;
    }
    /* overdrive, before the filter */
    drv = fm_clampf(C.ovd + d[D_FDRV], 0.0f, 1.0f);
    {
        float g = 1.0f + drv * drv * 14.0f, m = fm_rsqrtf(1.0f + drv * drv * 5.0f);
        for (i = 0; i < CR; i++)
            x[i] = sat(x[i] * g) * m;
    }
    /* the filter's cutoff in octaves over 16 Hz */
    oct = C.frq + C.key * ((v->pitch - 60.0f) * (1.0f / 12.0f)) + C.fea * e0 + C.fe1 * e1 + C.fl1 * lfo[0] + d[D_FREQ] + C.fdv * DIVF[vi];
    fhz = fm_clampf(16.0f * fm_exp2f(fm_clampf(oct, 0.0f, 10.4f)), 16.0f, 17500.0f);
    res = fm_clampf(C.res + d[D_RES], 0.0f, 1.0f);
    k2 = (C.f24 ? 0.80f : 1.42f) * fm_powf(1.0f - res, 1.45f) - 0.045f * res * res * res;
    if (C.f24)
        coef(to, fhz, 1.85f - 0.75f * res);
    else
        to[0] = to[1] = to[2] = to[3] = 0.0f;
    coef(to + 4, fhz, k2);
    if (v->fresh)
        for (k = 0; k < 8; k++)
            v->c[k] = to[k];
    if (fo3 > 1e-4f || nf != 0.0f) {
        float m[CR];
        for (i = 0; i < CR; i++)
            m[i] = (fo3 > 1e-4f ? v->o3[i] * fo3 : 0.0f) + (nf != 0.0f ? ns[i] * nf : 0.0f);
        filter_tick(v, x, to, m, fhz);
    } else {
        filter_tick(v, x, to, 0, fhz);
    }
    kf = (1.0f + 0.55f * res) / (1.0f + 1.5f * res * res * res * res);   /* the bass a resonance hides, given back; a singing peak, tamed */
    pd = fm_clampf(C.fpd + d[D_FDIST], 0.0f, 1.0f);
    {
        float g = kf * (1.0f + pd * pd * 20.0f), m = fm_rsqrtf(1.0f + pd * pd * 5.0f);
        if (pd > 0.004f)
            for (i = 0; i < CR; i++)
                x[i] = sat(x[i] * g) * m;
        else
            for (i = 0; i < CR; i++)
                x[i] *= kf;
    }
    /* the VCA and the pan */
    amp = v->cut ? 0.0f : e0 * C.vca * fm_clampf(1.0f + d[D_VCA], 0.0f, 2.0f);
    da = (amp - v->amp) * (1.0f / CR);
    pan = v->pan * C.spread;
    gl = 1.0f - 0.85f * fm_maxf(pan, 0.0f);
    gr = 1.0f + 0.85f * fm_minf(pan, 0.0f);
    for (i = 0; i < CR; i++) {
        float y;
        v->amp += da;
        y = x[i] * v->amp;
        ol[i] += y * gl;
        or_[i] += y * gr;
    }
    v->amp = amp;
    v->fresh = 0;
    if (v->cut) {
        v->cut = v->act = v->on = 0;
        v->e[0].st = v->e[1].st = v->e[2].st = E_OFF;
    }
}

/* ------------------------------------------------------------------ notes --- */
#undef C
#define C (CS[cp])
static const uint8_t UNI_N[5] = {1, 2, 3, 4, 8};
static struct { uint8_t note, vel; } stacks[2][16];       /* the keys held in the mono modes, the last one on top */
static int nstacks[2];
#define stack (stacks[cp])
#define nstack (nstacks[cp])
static int slide_now;                                     /* a sequencer slide: glides even with GLIDE off */
static uint32_t phys[4];                                  /* the keys physically down */
static int nphys;

static void voice_start(int vi, int note, float vel, int u, int nu, int amp_trig, int mod_trig, float from, int gliding)
{
    voice_t *v = &VX(vi);
    int k, was = v->act;
    float c = nu > 1 ? 2.0f * (float)u / (float)(nu - 1) - 1.0f : 0.0f;
    v->udet = c;
    v->pan = nu > 1 ? (u & 1 ? fm_fabsf(c) : -fm_fabsf(c)) : (vi & 1 ? 0.75f : -0.75f);
    v->note = (uint8_t)note;
    v->uix = (uint8_t)u;
    v->vel = vel;
    v->target = (float)note;
    v->gl = !gliding ? 0 : slide_now ? 2 : 1;
    if (P[P_GLO] && P[P_PRE] != 64) {    /* PREGLIDE: each note arrives from its own interval */
        v->pitch = (float)note + (float)P[P_PRE] - 64.0f;
        v->gl = 1;
    } else if (gliding) {
        v->pitch = from;
    } else {
        v->pitch = (float)note;
    }
    v->rnd = rnd(&S.seed);
    v->press = v->press_to = 0.0f;
    v->on = 1;
    v->age = ++S.age;
    if (!was) {
        for (k = 0; k < 4; k++)
            v->z[k] = 0.0f;
        for (k = 0; k < 3; k++)
            v->e[k].v = 0.0f;
        v->amp = 0.0f;
        v->fresh = 1;
        v->lv[0] = v->lv[1] = 0.0f;
    }
    if (P[P_KSY])
        for (k = 0; k < 3; k++) {
            v->ph[k] = 0;
            v->pa[k] = 0x55555555u;
            v->pb[k] = 0xAAAAAAAAu;
        }
    if (amp_trig || !was)
        v->e[0].st = E_ATT;
    if (mod_trig || !was) {
        v->e[1].st = v->e[2].st = E_ATT;
        v->lt = 0.0f;
        for (k = 0; k < 2; k++)
            if (P[P_L1PHS + k * LSZ]) {
                v->lph[k] = 0;
                v->lsh[k] = rnd(&v->seed);
            }
    }
    v->cut = 0;
    v->act = 1;
    S.last[cp] = vi;
}

/* eight voices need both cores; an FM-1 left with one (its second misreads memory) plays five */
static int voices_max(void) { return split && eng_two_cores && plat_cpu2_on() ? NV / 2 : split ? 3 - cp : eng_two_cores && plat_cpu2_on() ? NVP : 5; }
void eng_overload(void)                                    /* audio: a render took over 90 % of its time: a voice goes */
{
    int i, best = -1;
    float low = 9.0f;
    for (i = 0; i < NV; i++)
        if (VA[i].act && !VA[i].cut && VA[i].e[0].v + (VA[i].on ? 2.0f : 0.0f) < low) {
            low = VA[i].e[0].v + (VA[i].on ? 2.0f : 0.0f);
            best = i;
        }
    if (best >= 0)
        VA[best].cut = 1;
}

static int pick(int note, uint32_t taken)                  /* a voice for a new note */
{
    const int nv = voices_max();
    int i, best = -1;
    float low = 9.0f;
    uint32_t old = 0xFFFFFFFFu;
    if (P[P_VMD] == VM_POLY2)
        for (i = 0; i < nv; i++)
            if (VX(i).act && VX(i).note == note && !(taken >> i & 1u))
                return i;
    for (i = 0; i < nv; i++) {
        int k = (int)((S.rr[cp] + (uint32_t)i) % (uint32_t)nv);
        if (!VX(k).act && !(taken >> k & 1u)) {
            S.rr[cp] = (uint32_t)k + 1u;
            return k;
        }
    }
    for (i = 0; i < nv; i++)             /* none free: the quietest of the released, else the oldest */
        if (!VX(i).on && !(taken >> i & 1u) && VX(i).e[0].v < low) {
            low = VX(i).e[0].v;
            best = i;
        }
    if (best >= 0)
        return best;
    for (i = 0; i < nv; i++)
        if (!(taken >> i & 1u) && VX(i).age < old) {
            old = VX(i).age;
            best = i;
        }
    return best < 0 ? 0 : best;
}

static void play_on(int note, int velo)
{
    int nu = clamp(UNI_N[P[P_UNI]], 1, voices_max()), u, mode = P[P_VMD];
    float vel = (float)velo * (1.0f / 127.0f), from = VX(S.last[cp]).pitch;
    if (mode >= VM_POLY) {
        uint32_t taken = 0;
        int glide = (P[P_GLO] || slide_now) && S.age;
        for (u = 0; u < nu; u++) {
            int k = pick(note, taken);
            taken |= 1u << k;
            voice_start(k, note, vel, u, nu, 1, 1, glide ? from : (float)note, glide);
        }
        return;
    }
    {
        int legato = nstack > 0, first = 0, i;
        for (i = 0; i < nstack; i++)     /* the same key again: moved to the top */
            if (stack[i].note == note)
                break;
        for (; i < nstack - 1; i++)
            stack[i] = stack[i + 1];
        if (i < nstack)
            nstack--;
        if (nstack == 16) {
            for (i = 0; i < 15; i++)
                stack[i] = stack[i + 1];
            nstack = 15;
        }
        stack[nstack].note = (uint8_t)note;
        stack[nstack++].vel = (uint8_t)velo;
        if (mode == VM_MONO2) {          /* each note its own voices, in turn */
            first = (int)(S.rr[cp] % (uint32_t)(voices_max() / nu)) * nu;
            S.rr[cp]++;
        }
        for (i = 0; i < NVP; i++)         /* the others end: the last note's, or those of a wider UNISON */
            if (mode == VM_MONO2 || i < first || i >= first + nu)
                VX(i).on = 0;
        for (u = 0; u < nu; u++)
            voice_start(first + u, note, vel, u, nu, mode == VM_MONO2 || !legato, mode != VM_MONOLG || !legato, from,
                        (P[P_GLO] || slide_now) && S.age && (mode != VM_MONOLG || legato));
    }
}

static void play_off(int note)
{
    int i, k;
    if (P[P_VMD] >= VM_POLY) {
        for (i = 0; i < NVP; i++)
            if (VX(i).on && VX(i).note == note)
                VX(i).on = 0;
        for (i = k = 0; i < nstack; i++)     /* (held since a mono mode: not a key still down any more) */
            if (stack[i].note != note)
                stack[k++] = stack[i];
        nstack = k;
        return;
    }
    for (i = k = 0; i < nstack; i++)
        if (stack[i].note != note)
            stack[k++] = stack[i];
    if (k == nstack) {                   /* not held (a mode changed under it) */
        for (i = 0; i < NVP; i++)
            if (VX(i).note == note)
                VX(i).on = 0;
        return;
    }
    nstack = k;
    if (!nstack) {
        for (i = 0; i < NVP; i++)
            VX(i).on = 0;
    } else if (VX(S.last[cp]).note == note) { /* back to the key still held */
        int nu = clamp(UNI_N[P[P_UNI]], 1, voices_max()), u, base = P[P_VMD] == VM_MONO2 ? clamp(S.last[cp] - VX(S.last[cp]).uix, 0, voices_max() - nu) : 0;
        float from = VX(S.last[cp]).pitch;
        for (i = 0; i < NVP; i++)
            if (i < base || i >= base + nu)
                VX(i).on = 0;
        for (u = 0; u < nu; u++)
            voice_start(base + u, stack[nstack - 1].note, (float)stack[nstack - 1].vel * (1.0f / 127.0f), u, nu,
                        0, 0, from, P[P_GLO]);
    }
}

/* ------------------------------------------------------------ arpeggiator --- */
/* 33 rhythms of 16 steps (bit 15 the first): steady, then with more holes and syncopation */
static const uint16_t RHY[33] = {0xFFFF, 0xAAAA, 0x8888, 0xEEEE, 0xBBBB, 0xDDDD, 0xF7F7, 0xFBFB, 0xB6DB, 0x9249, 0x9292, 0xA4A4, 0x9494, 0xD5D5, 0xB5B5,
                                 0xE9E9, 0xCBCB, 0xADAD, 0x8A8A, 0xA2A8, 0x9122, 0x8924, 0xB2B2, 0xECB6, 0xDB6D, 0xF0F6, 0xE4A9, 0x96D2, 0xC9A5, 0xB49A,
                                 0xEB5A, 0x8D29, 0xA6E5};
static struct {
    struct { uint8_t note, vel; } n[16];
    int num;
    float pos, len;                      /* the ticks since the step began, and its length */
    int step, idx, dir, playing, first;
    uint8_t cur[16];
    int ncur;
} A;

static void arp_stop_notes(void)
{
    int i;
    for (i = 0; i < A.ncur; i++)
        play_off(A.cur[i]);
    A.ncur = 0;
}
static void arp_on(int note, int vel)
{
    int i;
    if (A.ncur && A.cur[A.ncur - 1] == 255)
        return;
    play_on(note, vel);
    for (i = 0; i < A.ncur; i++)
        if (A.cur[i] == note)
            return;
    if (A.ncur < 16)
        A.cur[A.ncur++] = (uint8_t)note;
}
static void arp_step(void)
{
    int oct = P[P_ARC] + 1, tot = A.num * oct, i, j, k, typ = P[P_ART];
    uint8_t ord[16];
    arp_stop_notes();
    if (!(RHY[P[P_ARH]] >> (15 - (A.step & 15)) & 1u)) {
        A.step++;
        return;
    }
    A.step++;
    for (i = 0; i < A.num; i++)
        ord[i] = (uint8_t)i;
    if (typ != ARP_PLAYED)
        for (i = 1; i < A.num; i++)
            for (j = i; j > 0 && A.n[ord[j]].note < A.n[ord[j - 1]].note; j--) {
                uint8_t t = ord[j];
                ord[j] = ord[j - 1];
                ord[j - 1] = t;
            }
    if (typ == ARP_CHORD) {
        for (i = 0; i < A.num; i++)
            arp_on(clamp(A.n[i].note + 12 * (A.idx % oct), 0, 127), A.n[i].vel);
        A.idx++;
        return;
    }
    switch (typ) {
    case ARP_DOWN:
        k = tot - 1 - A.idx % tot;
        break;
    case ARP_UD1:                        /* the ends once */
        i = tot > 1 ? 2 * tot - 2 : 1;
        k = A.idx % i;
        k = k < tot ? k : i - k;
        break;
    case ARP_UD2:                        /* the ends twice */
        k = A.idx % (2 * tot);
        k = k < tot ? k : 2 * tot - 1 - k;
        break;
    case ARP_RANDOM:
        k = (int)((rnd(&S.seed) * 0.5f + 0.5f) * 0.9999f * (float)tot);
        break;
    default:
        k = A.idx % tot;
    }
    A.idx++;
    k = clamp(k, 0, tot - 1);
    j = ord[k % A.num];
    arp_on(clamp(A.n[j].note + 12 * (k / A.num), 0, 127), A.n[j].vel);
}
/* ARP turned on or off under held keys: what they hold changes hands, so that letting go of them ends it. The sequencer's own
 * notes stay as they are: it lets go of them itself */
static uint8_t aro_was;
static void arp_switched(void)
{
    int i, j, on = P[P_ARO] != 0;
    if (on == aro_was)
        return;
    aro_was = (uint8_t)on;
    if (!on) {                           /* the arpeggio's notes, held as a chord from here */
        int n = A.num;
        arp_stop_notes();
        A.num = A.playing = 0;
        for (i = 0; i < n; i++)
            play_on(A.n[i].note, A.n[i].vel);
        return;
    }
    A.num = A.playing = 0;
    for (i = 0; i < nstack; i++)         /* one note at a time: the keys under the one that sounds too */
        if (A.num < 16 && !seq_holds(stack[i].note)) {
            A.n[A.num].note = stack[i].note;
            A.n[A.num++].vel = stack[i].vel;
        }
    for (i = 0; i < NVP; i++) {
        if (!VX(i).on || seq_holds(VX(i).note))
            continue;
        VX(i).on = 0;
        for (j = 0; j < A.num && A.n[j].note != VX(i).note; j++)
            ;
        if (j == A.num && A.num < 16) {
            A.n[A.num].note = (uint8_t)VX(i).note;
            A.n[A.num++].vel = (uint8_t)clamp((int)(VX(i).vel * 127.0f + 0.5f), 1, 127);
        }
    }
    nstack = 0;
}
static void arp_run(float adv)                             /* adv: the clock's ticks since the last look */
{
    static float t_was = 6.0f;
    float t = (float)FX_TICKS[P[P_ARR]], sw = (float)P[P_ARW] * 0.02f;
    if (t != t_was) {                    /* RATE turned: the step under way takes the new measure, or a slow one would hold it for seconds */
        A.pos *= t / t_was;
        A.len *= t / t_was;
        t_was = t;
    }
    if (!P[P_ARO] || !A.num) {
        arp_stop_notes();
        A.playing = 0;
        return;
    }
    if (!A.playing) {
        A.playing = 1;
        A.step = A.idx = 0;
        A.pos = 0.0f;
        A.len = t * sw;
        arp_step();
        return;
    }
    A.pos += adv;
    if (A.pos >= A.len) {
        A.pos = fm_minf(A.pos - A.len, t);
        arp_step();
        A.len = A.step & 1 ? t * sw : t * (2.0f - sw);     /* SWING: how the pair of steps shares its time */
    } else if (A.ncur && P[P_ARG] < 127 && A.pos >= A.len * fm_maxf(un(P_ARG), 0.03f)) {
        arp_stop_notes();
    }
}

/* the second sound's notes: no arpeggiator, no LATCH, a pedal of its own. From the audio, or with it locked out */
static uint32_t two_keys[4];                              /* the panel's keys that play it (while they are recorded) */
static struct { uint32_t held[4]; uint8_t pedal; } second;   /* the notes its pedal holds */
static void two_on(int note, int vel, int slide)
{
    second.held[note >> 5] &= ~(1u << (note & 31));
    cp = 1;
    slide_now = slide;
    play_on(note, vel);
    slide_now = 0;
    cp = 0;
}
static void two_off(int note)
{
    if (second.pedal) {
        second.held[note >> 5] |= 1u << (note & 31);
        return;
    }
    cp = 1;
    play_off(note);
    cp = 0;
}
static void two_pedal(int on)
{
    int i;
    second.pedal = (uint8_t)on;
    for (i = 0; i < 128 && !on; i++)
        if (second.held[i >> 5] >> (i & 31) & 1u) {
            second.held[i >> 5] &= ~(1u << (i & 31));
            two_off(i);
        }
}

/* the keys, from the panel or MIDI, to the arpeggiator or the voices */
static int unheld(int n) { return !(phys[n >> 5] >> (n & 31) & 1u) && !seq_holds(n); }
static int K_following(void);
static void release_unheld(void)         /* the pedal or LATCH let go: what no key and no sequencer holds ends */
{
    int i, k;
    for (i = k = 0; i < A.num; i++)
        if (phys[A.n[i].note >> 5] >> (A.n[i].note & 31) & 1u)
            A.n[k++] = A.n[i];
    A.num = k;
    if (P[P_ARO])
        return;
    for (i = k = 0; i < nstack; i++)     /* one note at a time: those under it first, or they would sound again in turn */
        if (!unheld(stack[i].note) || stack[i].note == VX(S.last[cp]).note)
            stack[k++] = stack[i];
    nstack = k;
    for (i = 0; i < NVP; i++)
        if (VX(i).on && unheld(VX(i).note))
            play_off(VX(i).note);
}
/* LFO 3 and 4 in time with the tempo begin with the first key, or with the sequencer: a gate opens as it is played, not wherever it was. A clock from
 * outside has the last word */
static void lfo_sync(void)
{
    if (P[P_L3SYN])
        C.ph34[0] = 0;
    if (P[P_L4SYN])
        C.ph34[1] = 0;
}
void eng_seq_sync(void)                  /* the sequencer begins: its own sound's */
{
    cp = split;
    lfo_sync();
    cp = 0;
}
static void keys_down(int note, int vel)
{
    int i;
    if (split && seq_recording()) {      /* heard with the sound that will play them back */
        two_keys[note >> 5] |= 1u << (note & 31);
        two_on(note, vel, 0);
        return;
    }
    if (!nphys && !K_following() && !seq_playing()) {
        for (i = 0; i < NVP && !VX(i).on; i++)
            ;
        if (i == NVP)
            lfo_sync();
    }
    if (S.latch && !nphys) {             /* LATCH: a new chord takes the last one's place */
        A.num = 0;
        nstack = 0;
        if (!P[P_ARO])
            for (i = 0; i < NVP; i++)
                VX(i).on = 0;
        if (P[P_ARK])
            A.playing = 0;
    }
    if (!(phys[note >> 5] >> (note & 31) & 1u))
        nphys++;
    phys[note >> 5] |= 1u << (note & 31);
    if (P[P_ARO]) {
        for (i = 0; i < A.num; i++)
            if (A.n[i].note == note)
                return;
        if (A.num < 16) {
            A.n[A.num].note = (uint8_t)note;
            A.n[A.num++].vel = (uint8_t)vel;
        }
        return;
    }
    play_on(note, vel);
}
static void keys_up(int note)
{
    int i, k;
    if (two_keys[note >> 5] >> (note & 31) & 1u) {
        two_keys[note >> 5] &= ~(1u << (note & 31));
        two_off(note);
        return;
    }
    if (phys[note >> 5] >> (note & 31) & 1u)
        nphys--;
    phys[note >> 5] &= ~(1u << (note & 31));
    if (S.latch || S.sustain)
        return;
    for (i = k = 0; i < A.num; i++)
        if (A.n[i].note != note)
            A.n[k++] = A.n[i];
    if (k == A.num)                      /* not the arpeggiator's: a voice of its own, whatever ARP says now */
        play_off(note);
    A.num = k;
}

/* a key from the panel or MIDI: it moves the sequencer's pattern, or plays a note or a chord, recorded if REC is on */
static const uint8_t CHORD[NCHORD][4] = {{0}, {0, 12}, {0, 7}, {0, 7, 12}, {0, 3, 7}, {0, 4, 7}, {0, 2, 7}, {0, 5, 7}, {0, 3, 7, 10}, {0, 4, 7, 11},
                                         {0, 4, 7, 10}, {0, 3, 10, 14}, {0, 4, 11, 14}, {0, 3, 10, 17}, {0, 3, 6, 9}};
static struct { uint8_t key, k, n[4]; } chd[10];           /* the chords down, by their key */
int eng_chord(int root, int *n)
{
    const uint8_t *c = G.chord == CH_MINE ? G.mine : CHORD[G.chord];
    int i, k = 1;
    n[0] = root;
    for (i = 1; i < 4 && (G.chord == CH_MINE ? i < G.nmine : c[i] != 0); i++)
        n[k++] = root + c[i];
    if (k > 1) {
        for (i = 0; i < G.inv && i < k - 1; i++)
            n[i] += 12;
        if (G.open && k > 2)
            n[1] += 12;
    }
    for (i = 0; i < k; i++)
        n[i] = clamp(n[i], 0, 127);
    return k;
}
void eng_chord_learn(void)
{
    int i, j, lo = -1, k = 0;
    uint32_t m[4] = {phys[0], phys[1], phys[2], phys[3]};
    for (j = 0; j < 10; j++)             /* the keys, not the chords they play now */
        for (i = 0; i < chd[j].k; i++)
            m[chd[j].n[i] >> 5] &= ~(1u << (chd[j].n[i] & 31));
    for (j = 0; j < 10; j++)
        if (chd[j].k)
            m[chd[j].key >> 5] |= 1u << (chd[j].key & 31);
    for (i = 0; i < 128 && k < 4; i++)
        if (m[i >> 5] >> (i & 31) & 1u) {
            if (lo < 0)
                lo = i;
            G.mine[k++] = (uint8_t)(i - lo);
        }
    if (k > 1)
        G.nmine = (uint8_t)k;
}
static void key_on(int note, int vel)
{
    int i, j, n[4], k;
    if (!split && seq_trans(note, vel))  /* (with a sound of their own the keys play it, whatever KEYS says) */
        return;
    k = G.chord ? eng_chord(note, n) : 1;
    if (k > 1) {
        for (j = 0; j < 10 && !(chd[j].k && chd[j].key == note); j++)
            ;                            /* the same key again: its place, not a second one */
        for (j = j < 10 ? j : 0; j < 10 && chd[j].k && chd[j].key != note; j++)
            ;
        if (j < 10) {
            chd[j].key = (uint8_t)note;
            chd[j].k = (uint8_t)k;
            for (i = 0; i < k; i++) {
                chd[j].n[i] = (uint8_t)n[i];
                seq_key(n[i], vel);
                keys_down(n[i], vel);
            }
            return;
        }
    }
    seq_key(note, vel);
    keys_down(note, vel);
}
static void key_off(int note)
{
    int i, j, a, b;
    if (seq_trans(note, 0))              /* (a key that moved the pattern before there were two sounds, too) */
        return;
    for (j = 0; j < 10; j++)
        if (chd[j].k && chd[j].key == note) {
            int k = chd[j].k;
            chd[j].k = 0;
            for (i = 0; i < k; i++) {
                int still = 0;           /* another key's chord has the note too: it goes on */
                for (a = 0; a < 10; a++)
                    for (b = 0; b < chd[a].k; b++)
                        still |= chd[a].n[b] == chd[j].n[i];
                seq_key(chd[j].n[i], 0);         /* (step recording counts every one) */
                if (!still)
                    keys_up(chd[j].n[i]);
            }
            return;
        }
    seq_key(note, 0);
    keys_up(note);
}
static void press(int note, int v);
static void key_press(int note, int v)   /* a key's pressure: the whole chord's */
{
    int i, j;
    for (j = 0; j < 10; j++)
        if (chd[j].k && chd[j].key == note) {
            for (i = 0; i < chd[j].k; i++)
                press(chd[j].n[i], v);
            return;
        }
    press(note, v);
}
/* the sequencer's notes: to the voices, or held for the arpeggiator when it is on */
static uint32_t seq_arp[4];
void eng_seq_on(int note, int vel, int slide)
{
    if (split) {
        two_on(note, vel, slide);
        return;
    }
    if (P[P_ARO]) {
        seq_arp[note >> 5] |= 1u << (note & 31);
        keys_down(note, vel);
        return;
    }
    slide_now = slide;
    play_on(note, vel);
    slide_now = 0;
}
void eng_seq_off(int note)
{
    if (split) {
        two_off(note);
        return;
    }
    if (seq_arp[note >> 5] >> (note & 31) & 1u) {
        seq_arp[note >> 5] &= ~(1u << (note & 31));
        keys_up(note);
        return;
    }
    play_off(note);
}

/* ------------------------------------------------------------------ clock --- */
static struct { float acc, est; uint32_t since, quiet; int ext, armed; float ticks; uint32_t now, at[49]; int nat, pos, bar, onbar; volatile int took; } K = {.est = 1032.0f};    /* at: when the last ticks came, two beats of them */
static void clock_run(int n)                               /* n frames went by -> the arpeggiator */
{
    float adv;
    K.since += (uint32_t)n;
    K.now += (uint32_t)n;
    K.quiet += (uint32_t)n;
    if (K.ext && !G.ext_clock) {         /* CLOCK turned to OWN: at once, at TEMPO */
        K.ext = K.armed = 0;
        K.ticks = 0.0f;
    }
    if (K.ext && K.quiet > (uint32_t)(SR * 0.6f)) {
        K.ext = 0;                       /* the clock stopped: on at its last tempo, which is the synth's own from here */
        G.bpm = (uint16_t)clamp((int)(clk_bpm + 0.5f), 40, 240);
        K.took = 1;
    }
    if (K.ext) {
        if (K.nat > 1) {                                /* only a change that is one moves what is synced to it: an echo must not waver */
            float b = SR * 2.5f / K.est;
            if (fm_fabsf(b - clk_bpm) > 0.004f * clk_bpm)
                clk_bpm = b;
            else
                clk_bpm += (b - clk_bpm) * 0.001f;
        }
        adv = K.ticks;                   /* the ticks that came */
        K.ticks = 0.0f;
    } else {
        clk_bpm = (float)G.bpm;
        adv = (float)n * clk_bpm * (24.0f / 60.0f / SR);
    }
    K.bar = !K.ext || K.onbar;           /* a bar began among the ticks that came, wherever in the block */
    K.onbar = 0;
    seq_run(adv);
    arp_run(adv);
}
int eng_following(void) { return K.ext && G.ext_clock; }
static int K_following(void) { return eng_following(); }
int eng_on_bar(void) { return K.bar; }
int eng_took_tempo(void)
{
    if (!K.took)
        return 0;
    K.took = 0;
    return G.bpm;
}
void eng_clock(uint32_t st)
{
    if (!G.ext_clock)
        return;
    if (st == 0xF8u) {
        /* ticks are seen a block at a time, a fifth of one early or late: the tempo is taken over two beats of them */
        if (K.since < 200u || K.since > 6000u)
            K.nat = 0;
        if (K.nat == 49) {
            int i;
            for (i = 0; i < 48; i++)
                K.at[i] = K.at[i + 1];
            K.nat = 48;
        }
        K.at[K.nat++] = K.now;
        if (K.nat > 8) {                 /* a tempo that jumped: from the last ticks alone */
            float few = (float)(K.now - K.at[K.nat - 9]) * 0.125f, all = (float)(K.now - K.at[0]) / (float)(K.nat - 1);
            if (fm_fabsf(few - all) > 0.06f * all) {
                int i;
                for (i = 0; i < 9; i++)
                    K.at[i] = K.at[K.nat - 9 + i];
                K.nat = 9;
            }
        }
        if (K.nat > 1)
            K.est = (float)(K.now - K.at[0]) / (float)(K.nat - 1);
        K.since = K.quiet = 0;
        K.ext = 1;
        if (K.armed) {                   /* the first tick after Start is the downbeat itself: everything from its first step */
            K.armed = 0;
            K.pos = 0;
            K.onbar = 1;
            K.ticks = 0.0f;
            A.playing = 0;
            CS[0].ph12[0] = CS[0].ph12[1] = CS[0].ph34[0] = CS[0].ph34[1] = 0;
            CS[1].ph12[0] = CS[1].ph12[1] = CS[1].ph34[0] = CS[1].ph34[1] = 0;
            if (G.ext_clock == 2)
                seq_transport(0xFAu);
        } else {
            K.ticks += 1.0f;
            if (++K.pos % 96 == 0)
                K.onbar = 1;
        }
    } else if (st == 0xFAu) {
        K.armed = 1;
    } else {
        if (st == 0xFCu)
            K.armed = 0;                 /* stopped before its first tick */
        if (G.ext_clock == 2)
            seq_transport(st);
    }
}
float eng_bpm_now(void) { return clk_bpm; }

/* ----------------------------------------------------------- events, MIDI --- */
static volatile uint32_t evq[64];
static volatile uint32_t evw, evr;
static void ev_push(uint32_t e)          /* from the main loop, and from the audio while a patch loads: one at a time */
{
    uint32_t f = plat_lock();
    if (evw - evr < 64u) {
        evq[evw & 63u] = e;
        evw++;
    }
    plat_unlock(f);
}
void eng_note(int note, int vel) { ev_push((uint32_t)clamp(note, 0, 127) | (uint32_t)clamp(vel, 0, 127) << 8); }
void eng_pressure(int note, int v) { ev_push(1u << 16 | (uint32_t)clamp(note, 0, 127) | (uint32_t)clamp(v, 0, 127) << 8); }
void eng_note_seq(int note, int vel) { ev_push((split ? 3u << 16 : 0u) | (uint32_t)clamp(note, 0, 127) | (uint32_t)clamp(vel, 0, 127) << 8); }
void eng_latch(int on) { ev_push(2u << 16 | (on ? 1u : 0u)); }
int eng_latched(void) { return S.latch; }
void eng_animate(int which, int on) { S.ani_to[which & 1] = on ? 1.0f : 0.0f; }
int eng_edits(void) { return S.edits; }

static void press(int note, int v)
{
    int i, was = cp;
    if (note >= 0 && two_keys[note >> 5] >> (note & 31) & 1u)
        cp = 1;
    for (i = 0; i < NVP; i++)
        if (VX(i).act && (note < 0 || VX(i).note == note))
            VX(i).press_to = (float)v * (1.0f / 127.0f);
    cp = was;
}
static void latch_set(int on)
{
    S.latch = (uint8_t)on;
    if (!on && !S.sustain)
        release_unheld();
}

/* the original's own controller numbers, so an editor or a Live template made for it plays this too */
static const uint8_t CC_P[128] = {
    [3] = P_O1RNG + 1, [5] = P_GLT + 1, [9] = P_O1E2P + 1, [12] = P_O1SHP + 1, [33] = P_O1SHL + 1, [34] = P_O1VSY + 1, [119] = P_O1SHE + 1,
    [37] = P_O2RNG + 1, [38] = P_O2E2P + 1, [39] = P_O2SHP + 1, [40] = P_O2SHE + 1, [41] = P_O2SHL + 1, [42] = P_O2VSY + 1,
    [65] = P_O3RNG + 1, [43] = P_O3E2P + 1, [71] = P_O3SHP + 1, [72] = P_O3SHE + 1, [73] = P_O3SHL + 1, [44] = P_O3VSY + 1,
    [15] = P_O1FIN + 1, [16] = P_O1L2P + 1, [18] = P_O2FIN + 1, [19] = P_O2L2P + 1, [21] = P_O3FIN + 1, [22] = P_O3L2P + 1,
    [23] = P_LV1 + 1, [24] = P_LV2 + 1, [25] = P_LV3 + 1, [26] = P_LVR + 1, [27] = P_LVN + 1, [28] = P_FL1 + 1, [29] = P_FRQ + 1,
    [30] = P_L1RAT + 1, [31] = P_L2RAT + 1, [35] = P_GLO + 1, [36] = P_FPD + 1, [75] = P_KEY + 1, [76] = P_FO3 + 1, [77] = P_FEA + 1,
    [78] = P_FE1 + 1, [79] = P_RES + 1, [80] = P_OVD + 1, [82] = P_L1FAD + 1, [85] = P_L2FAD + 1, [83] = P_L2RNG + 1,
    [86] = P_EAA + 1, [87] = P_EAD + 1, [88] = P_EAS + 1, [89] = P_EAR + 1, [90] = P_E1A + 1, [91] = P_E1D + 1, [92] = P_E1S + 1, [93] = P_E1R + 1,
    [94] = P_E2A + 1, [95] = P_E2D + 1, [117] = P_E2S + 1, [103] = P_E2R + 1, [104] = P_DIS + 1, [105] = P_CHL + 1, [107] = P_CHF + 1,
    [118] = P_CHR + 1, [108] = P_DLL + 1, [109] = P_DLT + 1, [110] = P_DLF + 1, [112] = P_RVL + 1, [113] = P_RVT + 1, [116] = P_ARG + 1};

static void control(uint32_t cc, uint32_t v)
{
    int id;
    switch (cc) {
    case 1: S.wheel[cp] = (float)v * (1.0f / 127.0f); return;
    case 2: S.breath[cp] = (float)v * (1.0f / 127.0f); return;
    case 11: S.expr[cp] = (float)v * (1.0f / 127.0f); return;
    case 64:
        S.sustain = v >= 64u;
        if (!S.sustain && !S.latch)
            release_unheld();
        return;
    case 74:                             /* the usual "brightness" of any keyboard: the filter too */
        eng_set(P_FRQ, (int)v * 2 + 1);
        S.edits++;
        return;
    case 114: eng_animate(0, v > 0u); return;
    case 115: eng_animate(1, v > 0u); return;
    case 120:
    case 123: eng_panic(); return;
    default:;
    }
    if (cc >= 46u && cc <= 63u && CC_P[cc - 32u] && PARAM[CC_P[cc - 32u] - 1].hi > 127u) {   /* a pair's low half */
        id = CC_P[cc - 32u] - 1;
        eng_set(id, (P[id] & 0xFE) | (int)(v >> 6));
        S.edits++;
        return;
    }
    if (!CC_P[cc & 127u])
        return;
    id = CC_P[cc & 127u] - 1;
    if (id == P_O1RNG || id == P_O2RNG || id == P_O3RNG)
        eng_set(id, (int)v - 62);
    else if (PARAM[id].hi > 127u)
        eng_set(id, (int)v << 1 | (P[id] & 1));
    else if (PARAM[id].kind == K_ENUM)
        eng_set(id, PARAM[id].hi == 1u ? v > 0u : (int)v);
    else
        eng_set(id, (int)v);
    S.edits++;
}

static void two_silent(void)             /* every note of the second sound ends */
{
    int i;
    for (i = 1; i < NV && split; i += 2)
        VA[i].on = 0;
    for (i = 0; i < 4; i++)
        two_keys[i] = second.held[i] = 0;
    nstacks[1] = 0;
    second.pedal = 0;
}
static void two_midi(uint32_t st, uint32_t d1, uint32_t d2)                  /* the second sound's channel: played, not edited */
{
    if ((st & 0xF0u) == 0x90u && d2) {
        two_on((int)d1, (int)d2, 0);
    } else if ((st & 0xE0u) == 0x80u) {
        two_off((int)d1);
    } else if ((st & 0xF0u) == 0xB0u && d1 == 64u) {
        two_pedal(d2 >= 64u);
    } else if ((st & 0xF0u) == 0xB0u && (d1 == 120u || d1 == 123u)) {
        two_silent();
    } else {
        cp = 1;
        if ((st & 0xF0u) == 0xA0u)
            press((int)d1, (int)d2);
        else if ((st & 0xF0u) == 0xD0u)
            press(-1, (int)d1);
        else if ((st & 0xF0u) == 0xE0u)
            S.bend[1] = ((float)(d1 | d2 << 7) - 8192.0f) * (1.0f / 8192.0f);
        else if ((st & 0xF0u) == 0xB0u && (d1 == 1u || d1 == 2u || d1 == 11u))
            control(d1, d2);
        cp = 0;
    }
}
static void midi_do(uint32_t st, uint32_t d1, uint32_t d2)                   /* st: its channel is 1 for the second sound (app.c), else 0 */
{
    if (split && st & 15u) {
        two_midi(st, d1, d2);
        return;
    }
    switch (st & 0xF0u) {
    case 0x90u:
        if (d2)
            key_on((int)d1, (int)d2);
        else
            key_off((int)d1);
        break;
    case 0x80u: key_off((int)d1); break;
    case 0xA0u: key_press((int)d1, (int)d2); break;
    case 0xD0u: press(-1, (int)d1); break;
    case 0xB0u: control(d1, d2); break;
    case 0xE0u: S.bend[cp] = ((float)(d1 | d2 << 7) - 8192.0f) * (1.0f / 8192.0f); break;
    default:;
    }
}
/* while a patch is made everything waits, in the order it came: notes, pedal and controllers belong to the new one (audio only) */
static uint32_t mq[64];
static uint8_t mw, mr;
static int busy(int k) { return S.loading[k] || S.wait[k]; }
void eng_midi(uint32_t st, uint32_t d1, uint32_t d2)
{
    if ((busy(0) || busy(1) || mw != mr) && (uint8_t)(mw - mr) < 64u)
        mq[mw++ & 63u] = st | d1 << 8 | d2 << 16;
    else
        midi_do(st, d1, d2);
}

/* ----------------------------------------------------------------- render --- */
static float bus[2][2][SUB];
#define lb (&fx_wl[ENG_MAXN / 2])         /* the second sound, before the effects: in the halves of their buffers a block leaves free */
#define rb (&fx_wr[ENG_MAXN / 2])
PLAT_RAM_CODE static void voices_run(int core)
{
    int v, t, i;
    float *l = bus[core][0], *r = bus[core][1];
    for (i = 0; i < SUB; i++)
        l[i] = r[i] = 0.0f;
    for (v = core; v < NV; v += 2)
        for (t = 0; t < SUB / CR && VA[v].act; t++)
            voice_tick(&VA[v], v, t, l + t * CR, r + t * CR);
}
static void job(uint32_t arg) { PLAT_FAR(voices_run)((int)arg); }      /* (the voices run from RAM: no waiting for the flash) */

static void globals_run(void)                              /* LFO 3, 4 and the common phases; the smoothed controllers */
{
    int k;
    for (k = 0; k < 2; k++) {
        int o = P_L3TYP + k * GSZ;
        float hz = P[o + 2] ? clk_bpm * (24.0f / 60.0f) / (float)LSYN[P[o + 2]] : 0.01f * fm_exp2f((float)P[o + 1] * (13.0f / 255.0f));
        uint32_t was = C.ph34[k], wc = C.ph12[k];
        C.sw[k] += (uint32_t)(int32_t)((0.22f + 0.45f * C.sway) * (k ? 0.62f : 1.0f) * ((float)SUB / SR) * TWO32 * 0.5f) * 2u;
        C.ph34[k] += (uint32_t)(int32_t)(fm_minf(hz * ((float)SUB / SR), 0.49f) * TWO32 * 0.5f) * 2u;
        if (C.ph34[k] < was)
            C.sh34[k] = rnd(&S.seed);
        C.g34[k] = lfo_wave(P[o], C.ph34[k], C.sh34[k]);
        C.ph12[k] += (uint32_t)(int32_t)(fm_minf(C.linc[k] * (float)(SUB / CR), 0.49f) * TWO32 * 0.5f) * 2u;
        if (C.ph12[k] < wc)
            C.sh12[k] = rnd(&S.seed);
        if (!cp)
            S.ani[k] += (S.ani_to[k] - S.ani[k]) * 0.035f;       /* ANIMATE leans in over some 40 ms */
        C.ani[k] = S.ani[k];
    }
    C.wheel += (S.wheel[cp] - C.wheel) * 0.08f;
    C.expr += (S.expr[cp] - C.expr) * 0.08f;
    C.breath += (S.breath[cp] - C.breath) * 0.08f;
    C.bend += (S.bend[cp] - C.bend) * 0.12f;
}

static void fx_matrix(float *xm)
{
    const voice_t *v = &VX(S.last[cp]);
    float s[NSRC];
    int i;
    for (i = 0; i < NFXD; i++)
        xm[i] = 0.0f;
    s[S_DIRECT] = 1.0f;
    s[S_WHEEL] = C.wheel;
    s[S_AFTER] = v->press;
    s[S_EXPR] = C.expr;
    s[S_BREATH] = C.breath;
    s[S_VEL] = v->vel;
    s[S_KEY] = ((float)v->note - 60.0f) * (1.0f / 48.0f);
    s[S_L1] = v->lv[0] * C.motion;
    s[S_L1P] = 0.5f * (v->lv[0] + 1.0f) * C.motion;
    s[S_L2] = v->lv[1] * C.motion;
    s[S_L2P] = 0.5f * (v->lv[1] + 1.0f) * C.motion;
    s[S_AENV] = v->e[0].v;
    s[S_ENV1] = v->e[1].v;
    s[S_ENV2] = v->e[2].v;
    s[S_ANI1] = C.ani[0];
    s[S_ANI2] = C.ani[1];
    s[S_RAND] = v->rnd;
    s[S_L3] = C.g34[0] * C.motion;
    s[S_L3P] = 0.5f * (C.g34[0] + 1.0f) * C.motion;
    s[S_L4] = C.g34[1] * C.motion;
    s[S_L4P] = 0.5f * (C.g34[1] + 1.0f) * C.motion;
    s[S_BENDP] = fm_maxf(C.bend, 0.0f);
    s[S_BENDM] = fm_maxf(-C.bend, 0.0f);
    for (i = 0; i < NFXS; i++) {
        int o = P_X1A + 4 * i;
        if (P[o + 3] != 64)
            xm[P[o + 2]] += s[P[o]] * s[P[o + 1]] * ((float)P[o + 3] - 64.0f) * (1.0f / 63.0f);
    }
}

static inline float ceiling(float x)
{
    float a = fm_fabsf(x), y;
    if (a <= 0.63f)
        return x;
    y = a - 0.63f;
    y = 0.63f + 0.36f * y / (0.36f + y);
    return x > 0.0f ? y : -y;
}

void eng_render(float *l, float *r, int n)
{
    static float fades[2] = {1.0f, 1.0f};
    float xm[NFXD], ft = busy(0) ? 0.0f : 1.0f, ft2 = busy(1) ? 0.0f : 1.0f;
    const int sp = split;
    static int settle;                   /* after a new patch: its effects start in one block, its first note in a later one */
    int t, i;
    if (busy(0) || busy(1))
        settle = 2;
    else if (settle)
        settle--;
    else {
        arp_switched();
        while (mr != mw) {
            uint32_t e = mq[mr++ & 63u];
            midi_do(e & 0xFFu, e >> 8 & 0xFFu, e >> 16);
        }
        while (evr != evw) {
            uint32_t e = evq[evr & 63u];
            evr++;
            if (e >> 16 == 3u) {         /* a step listened to: with the sequencer's sound */
                if (e >> 8 & 0xFFu && split)
                    two_on((int)(e & 0xFFu), (int)(e >> 8 & 0xFFu), 0);
                else if (split)
                    two_off((int)(e & 0xFFu));
            } else if (e >> 16 == 2u)
                latch_set((int)(e & 1u));
            else if (e >> 16 == 1u)
                key_press((int)(e & 0xFFu), (int)(e >> 8 & 0xFFu));
            else if (e >> 8 & 0xFFu)
                key_on((int)(e & 0xFFu), (int)(e >> 8 & 0xFFu));
            else
                key_off((int)(e & 0xFFu));
        }
    }
    if (sp) {
        cook_moved();
        cp = 1;
        cook_moved();
        cp = 0;
    } else {
        cook();
    }
    for (t = 0; t < n; t += SUB) {
        int two, m = n - t < SUB ? n - t : SUB;
        clock_run(m);
        globals_run();
        if (sp) {
            cp = 1;
            globals_run();
            cp = 0;
        }
        two = eng_two_cores && plat_cpu2_on() && plat_cpu2_run(job, 1u);
        PLAT_FAR(voices_run)(0);
        if (!two || plat_cpu2_wait() != 0)
            PLAT_FAR(voices_run)(1);
        for (i = 0; i < m; i++) {
            float fade = fades[0] += (ft - fades[0]) * 0.012f;                  /* a patch change: the voices out in a few ms */
            if (sp) {                    /* two sounds: a core each, so a bus each */
                float fade2 = fades[1] += (ft2 - fades[1]) * 0.012f;
                l[t + i] = bus[0][0][i] * fade;
                r[t + i] = bus[0][1][i] * fade;
                lb[t + i] = bus[1][0][i] * fade2;
                rb[t + i] = bus[1][1][i] * fade2;
                continue;
            }
            l[t + i] = (bus[0][0][i] + bus[1][0][i]) * fade;
            r[t + i] = (bus[0][1][i] + bus[1][1][i]) * fade;
        }
    }
    fx_matrix(xm);
    fx_cook(P, xm, clk_bpm);
    if (sp) {
        cp = 1;
        fx_matrix(xm);
        fx_cook2(P, xm);
        cp = 0;
        PLAT_FAR(fx_run2)(l, r, lb, rb, &bus[0][0][0], &bus[1][0][0], n);        /* (the voices are done with their buses) */
    } else {
        PLAT_FAR(fx_run)(l, r, n);
    }
    for (i = 0; i < n; i++) {            /* the output stage: straight to -4 dB, then rounded under full scale */
        l[i] = ceiling(l[i]);
        r[i] = ceiling(r[i]);
    }
}

/* ------------------------------------------------------- patches, set-up --- */
static int8_t wt_in[WT_SLOTS];                             /* the table each slot holds, -1 none */
static int wt_find(int t)
{
    int i;
    for (i = 0; i < WT_SLOTS; i++)
        if (wt_in[i] == t)
            return i;
    return -1;
}
/* main: the table oscillator k of sound q plays, built if need be, in a slot no other oscillator plays from. Four slots are enough for
 * any two factory patches; two sounds edited until they want five share one, and the last asked for sounds as another does */
static uint8_t wt_short[2][3];                             /* the table that found no slot, + 1: not asked for again */
static int wt_taken(int i, int q, int k)                   /* by an oscillator that is not this one */
{
    int a, b;
    for (a = 0; a <= split || a <= q; a++)
        for (b = 0; b < 3; b++)
            if ((a != q || b != k) && CS[a].wt[b] == &wt_slot[i] && PS[a][P_O1WAV + b * OSZ] == W_MORE)
                return 1;
    return 0;
}
static void wt_use(int q, int k)
{
    const wt_slot_t **w = &CS[q].wt[k];
    int t = PS[q][P_O1MOR + k * OSZ], i;
    if (PS[q][P_O1WAV + k * OSZ] != W_MORE)
        return;
    wt_short[q][k] = 0;
    i = wt_find(t);
    if (i < 0) {
        for (i = 0; i < WT_SLOTS && (wt_taken(i, q, k) || *w == &wt_slot[i]); i++)
            ;                            /* (its own last: it is being played) */
        if (i == WT_SLOTS && *w && !wt_taken((int)(*w - wt_slot), q, k))
            i = (int)(*w - wt_slot);
        if (i == WT_SLOTS) {
            wt_short[q][k] = (uint8_t)(t + 1);
            if (!*w)
                *w = &wt_slot[0];
            return;
        }
        wt_in[i] = -1;
        wt_build(t, &wt_slot[i]);
        wt_in[i] = (int8_t)t;
    }
    *w = &wt_slot[i];
}
void eng_poll(void)
{
    int q, k;
    for (q = 0; q <= split; q++)
        for (k = 0; k < 3; k++) {
            int t = PS[q][P_O1MOR + k * OSZ];
            const wt_slot_t *w = CS[q].wt[k];
            if (PS[q][P_O1WAV + k * OSZ] == W_MORE && (!w || wt_in[w - wt_slot] != t) && wt_short[q][k] != t + 1)
                wt_use(q, k);
        }
}

void eng_defaults(uint8_t *p)
{
    int i;
    for (i = 0; i < NP; i++)
        p[i] = PARAM[i].def;
}
uint8_t eng_get(int id) { return PS[0][id]; }
void eng_set(int id, int v) { PS[0][id] = (uint8_t)clamp(v, PARAM[id].lo, PARAM[id].hi); }
const uint8_t *eng_patch(void) { return PS[0]; }
const uint8_t *eng_patch2(void) { return PS[1]; }
int eng_split(void) { return split; }
uint8_t eng_lane_get(int id) { return PS[split][id]; }    /* the sound the sequencer moves: its own */
void eng_lane_set(int id, int v) { PS[split][id] = (uint8_t)clamp(v, PARAM[id].lo, PARAM[id].hi); }
eng_global_t *eng_global(void) { return &G; }

static void keys_reset(void)             /* the first sound: nothing held, nothing arpeggiated; the audio locked out */
{
    int i;
    for (i = 0; i < NVP; i++)
        VX(i).on = 0;
    A.num = A.ncur = A.playing = nstack = nphys = 0;
    for (i = 0; i < 4; i++) {
        uint32_t m = two_keys[i];
        phys[i] = two_keys[i] = 0;
        for (; m; m &= m - 1u)           /* keys that were being recorded: they play the other one */
            two_off(32 * i + __builtin_ctz(m));
    }
    for (i = 0; i < 10; i++)
        chd[i].k = 0;
    S.sustain = 0;
    seq_nokeys();
}
void eng_panic(void)
{
    uint32_t f = plat_lock();            /* a note let go in the middle of it would leave the count of keys wrong */
    keys_reset();
    two_silent();
    plat_unlock(f);
}

void eng_hold(int part, int on) { S.wait[part & 1] = (uint8_t)on; }
static void fade_out(int a, int b)       /* main: these sounds quiet, in 12 ms */
{
    uint32_t t0 = plat_ms();
    S.loading[0] |= (uint8_t)a;
    S.loading[1] |= (uint8_t)b;
    while (plat_ms() - t0 < 12u && plat_ms() >= t0) {      /* the simulator's clock stands still: go on */
        static uint32_t spin;
        if (++spin > 200000u) {
            spin = 0;
            break;
        }
    }
}
static void part_load(int q, const uint8_t *p)             /* main, faded out: a patch's values and its wavetables */
{
    int i;
    for (i = 0; i < NP; i++)
        PS[q][i] = (uint8_t)clamp(p[i], PARAM[i].lo, PARAM[i].hi);
    for (i = 0; i < 3; i++)
        wt_use(q, i);
    for (i = 0; i < 3; i++)
        wt_short[!q][i] = 0;             /* (it may have left the other one a slot) */
    tune_jumps[q] = 1;
    CS[q].frq = (float)PS[q][P_FRQ] * (10.25f / 255.0f);
    CS[q].res = (float)PS[q][P_RES] * (1.0f / 127.0f);
}
void eng_load(const uint8_t *p)
{
    int i;
    uint32_t f;
    uint8_t pedal;
    fade_out(1, 0);
    pedal = S.sustain;
    f = plat_lock();
    keys_reset();
    S.sustain = pedal;                   /* the foot is still on it: the new sound's notes are held as well */
    plat_unlock(f);
    for (i = 0; i < NVP; i++)            /* (with two sounds the other one plays on) */
        VX(i).act = 0;
    part_load(0, p);
    if (!split)
        seq_loaded(p);
    S.latch = P[P_ARL];
    aro_was = P[P_ARO] != 0;
    S.loading[0] = 0;
}
/* main: the second sound, the sequencer's; 0: one sound again. The first plays on while the second changes; as they begin or end being two,
 * the voices change hands and what sounds stops */
void eng_load2(const uint8_t *p)
{
    int i, on = p != 0, moved;
    uint32_t f;
    if (!on && !split)
        return;
    fade_out(on != split, 1);
    f = plat_lock();
    two_silent();
    if (on != split) {
        uint8_t pedal = S.sustain;
        keys_reset();
        S.sustain = pedal;
        for (i = 0; i < 4; i++)
            seq_arp[i] = 0;
    }
    for (i = 0; i < NV; i++)
        if (on != split || i & 1)
            VA[i].act = VA[i].on = 0;
    plat_unlock(f);
    if (on) {
        if (!split)
            CS[1].wt[0] = CS[1].wt[1] = CS[1].wt[2] = 0;
        part_load(1, p);
        if (split)
            seq_loaded(p);
    }
    if (on != split) {
        f = plat_lock();
        moved = seq_leave();             /* what the pattern moved goes back in the sound it leaves */
        split = on;
        cooked[0].left = cooked[1].left = 80;
        seq_join(moved);
        S.last[0] = S.last[1] = 0;
        S.expr[1] = 1.0f;
        S.bend[1] = S.wheel[1] = S.breath[1] = 0.0f;
        fx_split();
        plat_unlock(f);
    }
    S.loading[0] = S.loading[1] = 0;
}

void eng_init(void)
{
    int i, k;
    static uint8_t p[NP];
    wave_init();
    fx_init();
    seq_init();
    for (i = 0; i < WT_SLOTS; i++)
        wt_in[i] = -1;
    for (i = 0; i < NV; i++) {
        VA[i].seed = 0x9E3779B9u * (uint32_t)(i + 1);
        for (k = 0; k < 3; k++) {
            VA[i].ph[k] = VA[i].seed * (uint32_t)(2 * k + 3);
            VA[i].pa[k] = VA[i].seed * (uint32_t)(2 * k + 7);
            VA[i].pb[k] = VA[i].seed * (uint32_t)(2 * k + 13);
        }
        VA[i].lph[0] = VA[i].seed * 5u;
        VA[i].lph[1] = VA[i].seed * 11u;
    }
    eng_defaults(p);
    eng_load(p);
}

uint32_t eng_voices(void)
{
    uint32_t i, m = 0;
    for (i = 0; i < NV; i++)
        m |= (uint32_t)(VA[i].act != 0) << i;
    return m;
}
float eng_env(int v) { return VA[v & 7].act ? VA[v & 7].e[0].v : 0.0f; }
float eng_lfo_now(int i) { return i < 2 ? VX(S.last[0]).lv[i] : C.g34[i & 1]; }
int eng_rhythm(int i) { return RHY[clamp(i, 0, 32)]; }
int eng_arp_step(void) { return A.playing ? (A.step + 15) & 15 : -1; }
uint32_t eng_sounding(int low)                             /* the notes held from low up, a bit each */
{
    uint32_t i, m = 0;
    for (i = 0; i < NV; i++)
        if (VA[i].act && VA[i].on && VA[i].note >= low && VA[i].note < low + 27)
            m |= 1u << (VA[i].note - low);
    return m;
}

#ifdef PLAT_HOST
int eng_held_state(void)                 /* the simulator's tests: 1 the first pedal, 2 the second, 4 notes the second pedal holds, 8 keys that play the second sound */
{
    int i, v = S.sustain | second.pedal << 1;
    for (i = 0; i < 4; i++)
        v |= (second.held[i] != 0) << 2 | (two_keys[i] != 0) << 3;
    return v;
}
#endif
