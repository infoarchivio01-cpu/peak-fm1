/* PEAK: the effects.
 *   distortion   on the sum of the voices, before the rest, as on the analogue original
 *   chorus       two taps, four taps or a three-phase ensemble
 *   delay        up to 1.4 s, left / right ratios, tape-style slew; it runs at 22.05 kHz
 *   reverb       an eight-line feedback delay network with modulated lines, predelay, and a shimmer (an octave up) */
#define inline inline __attribute__((always_inline))        /* (as in engine.c) */
#include "fastmath.h"
#include "fx.h"
#include "wave.h"
#undef inline
#include "plat.h"
#include "fastmath.h"

#define CH_N 2048
#define DL_N 30870                       /* 1.4 s at 22.05 kHz */
#define PD_N 11264                       /* 0.51 s */
#define SM_N 4096
#define NL 8
static float ch_buf[2][CH_N];
PLAT_POOL static int16_t dl_buf[2][DL_N];
PLAT_POOL static int16_t pd_buf[PD_N];
static float sm_buf[SM_N];
static const uint16_t RV_LEN[NL] = {1487, 1777, 2053, 2333, 2671, 2971, 3253, 3559};
#define RV_PAD 48                        /* room for the modulation */
#define RV_SUM (1487 + 1777 + 2053 + 2333 + 2671 + 2971 + 3253 + 3559 + NL * RV_PAD)
PLAT_POOL static float rv_buf[RV_SUM];
static const uint16_t AP_LEN[4] = {211, 159, 563, 411};
static float ap_buf[211 + 159 + 563 + 411];

static struct {
    int route;
    float dist, dist_c;
    /* chorus */
    int ch_type;
    float ch_lev, ch_dep, ch_fb;
    uint32_t ch_inc, ch_ph;
    uint32_t ch_w;
    float ch_d[6], ch_lp[2], ch_y[2];
    /* delay (samples at 22.05 kHz) */
    float dl_lev, dl_fb, dl_lp, dl_hp, dl_slew, dl_wid, dl_tl, dl_tr, dl_cl, dl_cr;
    uint32_t dl_w;
    float dl_sl, dl_sr, dl_hl, dl_hr, dl_ol, dl_or, dl_il, dl_ir;
    /* reverb */
    float rv_lev, rv_g[NL], rv_damp, rv_size, rv_csize, rv_mod, rv_hp, rv_shim, rv_pd, rv_cpd;
    uint32_t rv_inc, rv_ph;
    uint32_t rv_w[NL], ap_w[4], pd_w, sm_w;
    float rv_lp[NL], rv_in_lp, rv_in_hp, rv_lag[NL], pd_last, sm_ph, sm_fb, sm_dc;
} f;
static uint32_t rv_at[NL], ap_at[4];

PLAT_RAM_CODE static inline float sat(float x)         /* a cubic knee: x up to small levels, 1 at 1.5 */
{
    if (x > 1.5f)
        return 1.0f;
    if (x < -1.5f)
        return -1.0f;
    return x - x * x * x * 0.148148148f;
}

void fx_clear(void)
{
    uint32_t i;
    for (i = 0; i < CH_N; i++)
        ch_buf[0][i] = ch_buf[1][i] = 0.0f;
    for (i = 0; i < DL_N; i++)
        dl_buf[0][i] = dl_buf[1][i] = 0;
    for (i = 0; i < PD_N; i++)
        pd_buf[i] = 0;
    for (i = 0; i < SM_N; i++)
        sm_buf[i] = 0.0f;
    for (i = 0; i < RV_SUM; i++)
        rv_buf[i] = 0.0f;
    for (i = 0; i < sizeof ap_buf / sizeof ap_buf[0]; i++)
        ap_buf[i] = 0.0f;
}

void fx_init(void)
{
    uint32_t i, at = 0;
    for (i = 0; i < NL; i++) {
        rv_at[i] = at;
        at += RV_LEN[i] + RV_PAD;
    }
    for (i = 0, at = 0; i < 4; i++) {
        ap_at[i] = at;
        at += AP_LEN[i];
    }
    fx_clear();
    f.rv_csize = 0.7f;
    f.dl_cl = f.dl_cr = 5000.0f;
    f.rv_cpd = 100.0f;
}

const uint8_t FX_TICKS[19] = {192, 144, 128, 96, 72, 64, 48, 36, 32, 24, 18, 16, 12, 9, 8, 6, 4, 3, 2};

static float unit(const uint8_t *p, int id, float m) { return fm_clampf((float)p[id] * (1.0f / 127.0f) + m, 0.0f, 1.0f); }

/* SPACE scales what the patch has below its middle, and adds to it above, so it works on a dry patch too */
static float dl_amount(float u, float sp) { return u * u * (sp < 0.0f ? 1.0f + sp : 1.0f) + (sp > 0.0f ? sp * (1.0f - u) * 0.30f : 0.0f); }
static float rv_amount(float u, float sp) { return u * u * (sp < 0.0f ? 1.0f + sp : 1.0f) + (sp > 0.0f ? sp * (1.0f - u) * 0.55f : 0.0f); }
void fx_cook(const uint8_t *p, const float *xm, float bpm)
{
    static const uint8_t RA[11] = {1, 4, 3, 3, 2, 2, 1, 3, 1, 4, 1}, RB[11] = {1, 3, 4, 2, 3, 1, 2, 1, 3, 1, 4};
    float sp = ((float)p[P_MSP] - 64.0f) * (1.0f / 64.0f), t, u, g;
    int i;
    f.route = p[P_FXR];
    u = unit(p, P_DIS, xm[X_DIST]);
    f.dist = u > 0.004f ? 1.0f + u * u * 22.0f : 0.0f;
    f.dist_c = 1.0f / fm_powf(1.0f + u * u * 22.0f, 0.42f);

    f.ch_type = p[P_CHT];
    f.ch_lev = unit(p, P_CHL, xm[X_CHLEV]);
    f.ch_dep = unit(p, P_CHD, xm[X_CHDEP]);
    f.ch_fb = fm_clampf(((float)p[P_CHF] - 64.0f) * (0.9f / 64.0f) + xm[X_CHFB], -0.92f, 0.92f);
    u = unit(p, P_CHR, xm[X_CHRATE]);
    f.ch_inc = (uint32_t)(int32_t)(0.04f * fm_exp2f(u * 7.5f) * (4294967296.0f / SR));

    u = unit(p, P_DLL, xm[X_DLLEV]);
    f.dl_lev = dl_amount(u, sp);
    u = unit(p, P_DLF, xm[X_DLFB]);
    f.dl_fb = fm_minf(u * 1.0f, 0.985f);
    f.dl_lp = 0.02f + 0.98f * fm_powf((float)p[P_DLP] * (1.0f / 127.0f), 2.2f);
    f.dl_hp = 0.0008f + 0.25f * fm_powf((float)p[P_DLH] * (1.0f / 127.0f), 2.0f);
    f.dl_wid = (float)p[P_DWD] * (1.0f / 127.0f);
    f.dl_slew = p[P_DLW] >= 126 ? 1.0f : 0.00004f * fm_exp2f((float)p[P_DLW] * (9.0f / 127.0f));
    if (p[P_DLS]) {
        t = (float)FX_TICKS[p[P_DLY]] * (60.0f / 24.0f) / bpm;
        while (t > 1.39f)                /* too long for the line: halved, still in time */
            t *= 0.5f;
    } else {
        t = 0.005f * fm_exp2f((float)p[P_DLT] * (8.12f / 127.0f));
    }
    t = fm_clampf(t * fm_exp2f(xm[X_DLTIME] * 2.0f), 0.002f, 1.39f) * (SR * 0.5f);
    f.dl_tl = RA[p[P_DLQ]] >= RB[p[P_DLQ]] ? t : t * (float)RA[p[P_DLQ]] / (float)RB[p[P_DLQ]];
    f.dl_tr = RB[p[P_DLQ]] >= RA[p[P_DLQ]] ? t : t * (float)RB[p[P_DLQ]] / (float)RA[p[P_DLQ]];

    u = unit(p, P_RVL, xm[X_RVLEV]);
    f.rv_lev = rv_amount(u, sp);
    f.rv_size = 0.28f + 0.72f * unit(p, P_RVS, xm[X_RVSIZE]);
    u = unit(p, P_RVT, xm[X_RVTIME] + (sp > 0.0f ? sp * 0.12f : 0.0f));
    t = 0.15f * fm_exp2f(u * 8.6f);      /* 0.15 .. 58 s to -60 dB; at the end it hardly dies */
    for (i = 0; i < NL; i++) {
        g = fm_exp2f(-9.965784f * (float)RV_LEN[i] * f.rv_size / (t * SR));
        f.rv_g[i] = u >= 0.995f ? 0.9998f : g;
    }
    f.rv_damp = 0.10f + 0.90f * fm_powf(1.0f - (float)p[P_RLP] * (0.93f / 127.0f), 1.6f);
    f.rv_hp = 0.004f + 0.10f * fm_powf((float)p[P_RHP] * (1.0f / 127.0f), 2.0f);
    f.rv_mod = (float)p[P_RMD] * (22.0f / 127.0f);
    f.rv_inc = (uint32_t)(int32_t)((0.05f + 0.02f * (float)p[P_RMR]) * (float)CR * (4294967296.0f / SR));
    f.rv_pd = 8.0f + (float)p[P_RPD] * ((float)(PD_N - 16) / 127.0f);
    u = unit(p, P_SHM, xm[X_SHIM]);
    f.rv_shim = u * 0.75f * fm_sqrtf(1.0f - f.rv_g[3] * f.rv_g[3] * 0.94f);
}

PLAT_RAM_CODE static void distort(float *l, float *r, int n)
{
    int i;
    float g = f.dist, c = f.dist_c;
    if (g <= 0.0f)
        return;
    for (i = 0; i < n; i++) {
        l[i] = sat(l[i] * g) * c;
        r[i] = sat(r[i] * g) * c;
    }
}

/* each effect takes its input and adds its wet sound to the output */
PLAT_RAM_CODE static void chorus(const float *il, const float *ir, float *ol, float *or_, int n)
{
    int i, k, t, ntap = f.ch_type == 0 ? 1 : f.ch_type == 1 ? 2 : 3;
    float lev = f.ch_lev * (f.ch_type == 0 ? 1.0f : f.ch_type == 1 ? 0.72f : 0.6f), dep = f.ch_dep * f.ch_dep;
    for (t = 0; t < n; t += CR) {
        float d[6], dd[6];
        f.ch_ph += f.ch_inc * CR;
        for (k = 0; k < ntap; k++) {
            uint32_t ph = f.ch_ph + (uint32_t)k * (f.ch_type == 2 ? 0x55555555u : 0x40000000u);
            float ml = sin_u32(ph), mr = sin_u32(ph + (f.ch_type == 2 ? 0x2AAAAAAAu : 0x80000000u));
            if (f.ch_type == 2) {        /* the ensemble's second, faster vibrato */
                ml = 0.8f * ml + 0.2f * sin_u32(ph * 9u);
                mr = 0.8f * mr + 0.2f * sin_u32(ph * 9u + 0x60000000u);
            }
            d[2 * k] = 300.0f + 190.0f * (float)k + dep * 250.0f * ml;
            d[2 * k + 1] = 330.0f + 170.0f * (float)k + dep * 250.0f * mr;
        }
        for (k = 0; k < 2 * ntap; k++) {
            if (f.ch_d[k] < 10.0f)
                f.ch_d[k] = d[k];
            dd[k] = (d[k] - f.ch_d[k]) * (1.0f / CR);
        }
        for (i = t; i < t + CR; i++) {
            uint32_t w = f.ch_w & (CH_N - 1);
            float y[2] = {0.0f, 0.0f};
            for (k = 0; k < 2 * ntap; k++) {
                float dl = f.ch_d[k] += dd[k], fr;
                int32_t di = (int32_t)dl;
                const float *b = ch_buf[k & 1];
                fr = dl - (float)di;
                y[k & 1] += b[(w - (uint32_t)di) & (CH_N - 1)] * (1.0f - fr) + b[(w - (uint32_t)di - 1u) & (CH_N - 1)] * fr;
            }
            f.ch_y[0] += (y[0] - f.ch_y[0]) * 0.62f;      /* the chorus's own soft top */
            f.ch_y[1] += (y[1] - f.ch_y[1]) * 0.62f;
            ch_buf[0][w] = il[i] + sat(f.ch_y[0] * f.ch_fb);
            ch_buf[1][w] = ir[i] + sat(f.ch_y[1] * f.ch_fb);
            f.ch_w++;
            ol[i] += f.ch_y[0] * lev;
            or_[i] += f.ch_y[1] * lev;
        }
    }
}

PLAT_RAM_CODE static inline float dl_read(const int16_t *b, uint32_t w, float d)
{
    int32_t di = (int32_t)d, a = (int32_t)w - di, c;
    float fr = d - (float)di;
    if (a < 0)
        a += DL_N;
    c = a - 1;
    if (c < 0)
        c += DL_N;
    return ((float)b[a] * (1.0f - fr) + (float)b[c] * fr) * (1.0f / 16384.0f);
}

PLAT_RAM_CODE static void delay(const float *il, const float *ir, float *ol, float *or_, int n)
{
    int i;
    float cross = 0.5f - 0.5f * f.dl_wid;
    for (i = 0; i < n; i += 2) {
        float a, b, x, y, wl, wr;
        f.dl_cl += (f.dl_tl - f.dl_cl) * f.dl_slew;
        f.dl_cr += (f.dl_tr - f.dl_cr) * f.dl_slew;
        a = dl_read(dl_buf[0], f.dl_w, f.dl_cl);
        b = dl_read(dl_buf[1], f.dl_w, f.dl_cr);
        f.dl_sl += (a - f.dl_sl) * f.dl_lp;
        f.dl_sr += (b - f.dl_sr) * f.dl_lp;
        f.dl_hl += (f.dl_sl - f.dl_hl) * f.dl_hp;
        f.dl_hr += (f.dl_sr - f.dl_hr) * f.dl_hp;
        a = f.dl_sl - f.dl_hl;
        b = f.dl_sr - f.dl_hr;
        /* to 22.05 kHz: a [1 2 1] / 4 average */
        x = 0.25f * f.dl_il + 0.5f * il[i] + 0.25f * il[i + 1];
        y = 0.25f * f.dl_ir + 0.5f * ir[i] + 0.25f * ir[i + 1];
        f.dl_il = il[i + 1];
        f.dl_ir = ir[i + 1];
        if (++f.dl_w >= DL_N)
            f.dl_w = 0;
        dl_buf[0][f.dl_w] = (int16_t)(sat((x + a * f.dl_fb) * 0.72f) * 22700.0f);
        dl_buf[1][f.dl_w] = (int16_t)(sat((y + b * f.dl_fb) * 0.72f) * 22700.0f);
        wl = (a * (1.0f - cross) + b * cross) * f.dl_lev;
        wr = (b * (1.0f - cross) + a * cross) * f.dl_lev;
        ol[i] += 0.5f * (wl + f.dl_ol);              /* and back: a straight line between two samples */
        or_[i] += 0.5f * (wr + f.dl_or);
        ol[i + 1] += wl;
        or_[i + 1] += wr;
        f.dl_ol = wl;
        f.dl_or = wr;
    }
}

PLAT_RAM_CODE static void reverb(const float *il, const float *ir, float *ol, float *or_, int n)
{
    int i, k, t;
    float lev = f.rv_lev * 0.62f;
    for (t = 0; t < n; t += CR) {
        float len[NL], dlen[NL], shw = f.rv_shim;
        f.rv_ph += f.rv_inc;
        f.rv_csize += (f.rv_size - f.rv_csize) * 0.004f;
        f.rv_cpd += (f.rv_pd - f.rv_cpd) * 0.004f;
        for (k = 0; k < NL; k++) {
            float d = (float)RV_LEN[k] * f.rv_csize + f.rv_mod * (1.0f + sin_u32(f.rv_ph + (uint32_t)k * 0x2C000000u));
            if (f.rv_lag[k] < 1.0f)
                f.rv_lag[k] = d;
            len[k] = f.rv_lag[k];
            dlen[k] = (d - f.rv_lag[k]) * (1.0f / CR);
            f.rv_lag[k] = d;
        }
        for (i = t; i < t + CR; i++) {
            float x, y[NL], a, b, s = 0.0f;
            /* in: mono, predelay at half rate, a low cut, four allpasses to blur it */
            x = 0.5f * (il[i] + ir[i]);
            if (i & 1) {
                int32_t di = (int32_t)f.rv_cpd, at;
                if (++f.pd_w >= PD_N)
                    f.pd_w = 0;
                pd_buf[f.pd_w] = (int16_t)(sat((x + f.pd_last) * 0.36f) * 32000.0f);
                at = (int32_t)f.pd_w - di;
                if (at < 0)
                    at += PD_N;
                f.sm_fb = (float)pd_buf[at] * (1.3889f / 32000.0f);
            }
            f.pd_last = x;
            f.rv_in_lp += (f.sm_fb - f.rv_in_lp) * 0.5f;   /* smooth the half-rate steps */
            x = f.rv_in_lp;
            f.rv_in_hp += (x - f.rv_in_hp) * f.rv_hp;
            x -= f.rv_in_hp;
            if (shw > 0.001f) {          /* shimmer: the tail read back an octave up, two crossfaded heads */
                float p1 = f.sm_ph, p2 = p1 < 0.5f ? p1 + 0.5f : p1 - 0.5f, w1 = 1.0f - fm_fabsf(2.0f * p1 - 1.0f);
                uint32_t r1 = (f.sm_w - 4u - (uint32_t)(int32_t)((1.0f - p1) * 4000.0f)) & (SM_N - 1);
                uint32_t r2 = (f.sm_w - 4u - (uint32_t)(int32_t)((1.0f - p2) * 4000.0f)) & (SM_N - 1);
                s = sm_buf[r1] * w1 + sm_buf[r2] * (1.0f - w1);
                f.sm_ph += 1.0f / 4000.0f;
                if (f.sm_ph >= 1.0f)
                    f.sm_ph -= 1.0f;
                f.sm_dc += (s - f.sm_dc) * 0.012f;       /* nothing under 85 Hz goes round: an octave above 0 Hz is 0 Hz, and it would add up */
                x += sat((s - f.sm_dc) * shw * 0.8f);
            }
            for (k = 0; k < 4; k++) {
                float *q = ap_buf + ap_at[k] + f.ap_w[k], d = *q, v = x - 0.62f * d;
                *q = v;
                x = d + 0.62f * v;
                if (++f.ap_w[k] >= AP_LEN[k])
                    f.ap_w[k] = 0;
            }
            for (k = 0; k < NL; k++) {
                const float *q = rv_buf + rv_at[k];
                int32_t cap = RV_LEN[k] + RV_PAD, di, p0, p1;
                float d = len[k] += dlen[k], fr;
                di = (int32_t)d;
                fr = d - (float)di;
                p0 = (int32_t)f.rv_w[k] - di;
                if (p0 < 0)
                    p0 += cap;
                p1 = p0 ? p0 - 1 : cap - 1;
                f.rv_lp[k] += (q[p0] * (1.0f - fr) + q[p1] * fr - f.rv_lp[k]) * f.rv_damp;
                y[k] = f.rv_lp[k] * f.rv_g[k];
            }
            a = y[0] + y[2] * 0.9f - y[4] * 0.8f + y[6] * 0.7f;
            b = y[1] + y[3] * 0.9f - y[5] * 0.8f + y[7] * 0.7f;
            ol[i] += a * lev;
            or_[i] += b * lev;
            sm_buf[f.sm_w & (SM_N - 1)] = a + b;
            f.sm_w++;
            /* the eight lines mixed by a Hadamard matrix */
            for (k = 0; k < 4; k++) {
                float u = y[k], v = y[k + 4];
                y[k] = u + v;
                y[k + 4] = u - v;
            }
            for (k = 0; k < 8; k += 4) {
                float p = y[k], q = y[k + 1], u = y[k + 2], v = y[k + 3], e = p + u, g = q + v, h = p - u, j = q - v;
                y[k] = e + g;
                y[k + 1] = e - g;
                y[k + 2] = h + j;
                y[k + 3] = h - j;
            }
            for (k = 0; k < NL; k++) {
                if (++f.rv_w[k] >= (uint32_t)RV_LEN[k] + RV_PAD)
                    f.rv_w[k] = 0;
                rv_buf[rv_at[k] + f.rv_w[k]] = y[k] * 0.35355339f + (k & 2 ? -x : x) * 0.5f + 1e-18f;
            }
        }
    }
}

/* an effect with nothing to add does not run; when it comes back it starts empty, not with what it last heard */
PLAT_RAM_CODE static int awake(int k, float lev)
{
    static uint8_t asleep[3];
    uint32_t i;
    if (lev < 1e-5f) {
        asleep[k] = 1;
        return 0;
    }
    if (asleep[k]) {
        asleep[k] = 0;
        if (k == 0)
            for (i = 0; i < CH_N; i++)
                ch_buf[0][i] = ch_buf[1][i] = 0.0f;
        else if (k == 1)
            for (i = 0; i < DL_N; i++)
                dl_buf[0][i] = dl_buf[1][i] = 0;
        else {
            f.sm_dc = 0.0f;
            for (i = 0; i < RV_SUM; i++)
                rv_buf[i] = 0.0f;
            for (i = 0; i < PD_N; i++)
                pd_buf[i] = 0;
        }
    }
    return 1;
}

/* two sounds: one chorus, one delay and one reverb for both, as the first has them set (its routing too); each sound sends by its own
 * amounts. An effect runs at the larger of the two, and hears each sound turned down from there: with the first alone in it, it is what
 * that sound has by itself */
float fx_wl[ENG_MAXN], fx_wr[ENG_MAXN];
static struct { float dist, dist_c, lev[3], run[3], in[3][2]; } f2;
void fx_split(void)                      /* they begin, or end, being two */
{
    f2.run[0] = f.ch_lev;
    f2.run[1] = f.dl_lev;
    f2.run[2] = f.rv_lev;
    f2.in[0][0] = f2.in[1][0] = f2.in[2][0] = 1.0f;
    f2.in[0][1] = f2.in[1][1] = f2.in[2][1] = 0.0f;
}
void fx_cook2(const uint8_t *p, const float *xm)           /* the second sound's amounts */
{
    float sp = ((float)p[P_MSP] - 64.0f) * (1.0f / 64.0f), u = unit(p, P_DIS, xm[X_DIST]);
    f2.dist = u > 0.004f ? 1.0f + u * u * 22.0f : 0.0f;
    f2.dist_c = f2.dist > 0.0f ? 1.0f / fm_powf(f2.dist, 0.42f) : 1.0f;
    f2.lev[0] = unit(p, P_CHL, xm[X_CHLEV]);
    f2.lev[1] = dl_amount(unit(p, P_DLL, xm[X_DLLEV]), sp);
    f2.lev[2] = rv_amount(unit(p, P_RVL, xm[X_RVLEV]), sp);
}
PLAT_RAM_CODE static void send(int k, const float *l, const float *r, const float *lb, const float *rb, float *il, float *ir, int n)
{
    float m = f2.run[k] > 1e-5f ? 1.0f / f2.run[k] : 0.0f, own = k == 0 ? f.ch_lev : k == 1 ? f.dl_lev : f.rv_lev;
    float a = f2.in[k][0], b = f2.in[k][1], da = (fm_minf(own * m, 1.0f) - a) / (float)n, db = (fm_minf(f2.lev[k] * m, 1.0f) - b) / (float)n;
    int i;
    for (i = 0; i < n; i++) {
        a += da;
        b += db;
        il[i] = l[i] * a + lb[i] * b;
        ir[i] = r[i] * a + rb[i] * b;
    }
    f2.in[k][0] = a;
    f2.in[k][1] = b;
}
PLAT_RAM_CODE void fx_run2(float *l, float *r, float *lb, float *rb, float *il, float *ir, int n)
{
    static const uint8_t ORDER[7][3] = {{0, 1, 2}, {1, 2, 0}, {1, 0, 2}, {2, 1, 0}, {2, 0, 1}, {0, 1, 2}, {0, 2, 1}};       /* 0 chorus, 1 delay, 2 reverb: as fx_run's */
    float own[3] = {f.ch_lev, f.dl_lev, f.rv_lev}, d = f.dist, e = f.dist_c;
    int i, j;
    distort(l, r, n);
    f.dist = f2.dist;
    f.dist_c = f2.dist_c;
    distort(lb, rb, n);
    f.dist = d;
    f.dist_c = e;
    for (i = 0; i < n; i++)
        fx_wl[i] = fx_wr[i] = 0.0f;
    for (j = 0; j < 3; j++) {
        int k = ORDER[f.route][j];
        float to = fm_maxf(own[k], f2.lev[k]);
        f2.run[k] = to < 1e-5f && f2.run[k] < 1e-3f ? 0.0f : f2.run[k] + (to - f2.run[k]) * 0.2f;
        if (!awake(k, f2.run[k]))
            continue;
        send(k, l, r, lb, rb, il, ir, n);
        if (k == 0) {
            f.ch_lev = f2.run[0];
            chorus(il, ir, fx_wl, fx_wr, n);
            f.ch_lev = own[0];
        } else if (k == 1) {
            f.dl_lev = f2.run[1];
            delay(il, ir, fx_wl, fx_wr, n);
            f.dl_lev = own[1];
        } else {
            f.rv_lev = f2.run[2];
            reverb(il, ir, fx_wl, fx_wr, n);
            f.rv_lev = own[2];
        }
        if (f.route)                     /* in a row: the next one hears this one too */
            for (i = 0; i < n; i++) {
                l[i] += fx_wl[i];
                r[i] += fx_wr[i];
                fx_wl[i] = fx_wr[i] = 0.0f;
            }
    }
    for (i = 0; i < n; i++) {
        l[i] += lb[i] + fx_wl[i];
        r[i] += rb[i] + fx_wr[i];
    }
}

PLAT_RAM_CODE void fx_run(float *l, float *r, int n)
{
    float *const wl = fx_wl, *const wr = fx_wr;
    static const char ORDER[7][4] = {"", "DRC", "DCR", "RDC", "RCD", "CDR", "CRD"};
    int i, k;
    distort(l, r, n);
    if (f.route == 0) {                  /* side by side: all three hear the dry sound */
        for (i = 0; i < n; i++)
            wl[i] = wr[i] = 0.0f;
        if (awake(0, f.ch_lev))
            chorus(l, r, wl, wr, n);
        if (awake(1, f.dl_lev))
            delay(l, r, wl, wr, n);
        if (awake(2, f.rv_lev))
            reverb(l, r, wl, wr, n);
        for (i = 0; i < n; i++) {
            l[i] += wl[i];
            r[i] += wr[i];
        }
        return;
    }
    for (k = 0; k < 3; k++) {            /* in a row */
        for (i = 0; i < n; i++)
            wl[i] = wr[i] = 0.0f;
        if (ORDER[f.route][k] == 'D') {
            if (awake(1, f.dl_lev))
                delay(l, r, wl, wr, n);
        } else if (ORDER[f.route][k] == 'R') {
            if (awake(2, f.rv_lev))
                reverb(l, r, wl, wr, n);
        } else if (awake(0, f.ch_lev)) {
            chorus(l, r, wl, wr, n);
        }
        for (i = 0; i < n; i++) {
            l[i] += wl[i];
            r[i] += wr[i];
        }
    }
}
