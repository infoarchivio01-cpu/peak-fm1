/* PEAK: the step sequencer (dsp/seq.h) */
#include "seq.h"
#include "plat.h"
#include "fastmath.h"

PLAT_POOL pat_t seq_pats[NPAT];
volatile int seq_cursor;
extern const uint8_t FX_TICKS[19];
static struct {
    volatile uint8_t play, rec, want;    /* want: 1 start, 2 stop, asked by the main loop */
    volatile int8_t cue;
    uint8_t cur, slid, based;
    int step, count, reps, sgn, struck, nrat;
    float pos, len;
    int ktr;                             /* the transposition played on the keys */
    struct { uint8_t n; float left; } on[12];
    int non;
    uint32_t rnd, changes, moves;
    uint8_t base[NLANE], before;         /* the parameters without their lanes; a knob's value before it was turned */
    struct { uint8_t n, at, pat; float t; } held[8];                /* a live recording's keys down */
    int skip;                            /* a step just recorded ahead: heard already, not again */
    float pre, beat;                     /* ticks left of the count before a recording; since the last beat */
    int nbeat, early;                    /* early: a first note played just before the count ended */
    volatile uint8_t erase;
    int tlane;                           /* the lane whose knob is in the hand, for tleft ticks more */
    float tleft;
    int nkeys;                           /* step recording: the keys down */
    uint8_t snap, odd, quiet, mute;      /* the next write is a take's first (UNDO); swing's odd step; the lanes wait; the lanes a hand took over */
    float T;                             /* the ticks of a step as it began */
    uint32_t wrote;                      /* the patterns a recording wrote in */
    uint8_t ahead;                       /* a note is in the next pattern already: UNDO has that one as it was */
    uint32_t taken[4];                   /* the keys down that move the pattern, not sounding */
} Q = {.cue = -1, .step = -1, .skip = -1, .early = -1, .tlane = -1, .rnd = 0x51F15EEDu};
PLAT_POOL static pat_t clip;             /* TOOLS' copy: one pattern */
static uint8_t clip_full;
PLAT_POOL static pat_t undo;
static int8_t undo_at = -1;
static void keep(void) { if (Q.snap) { Q.snap = 0; undo = seq_pats[Q.cur]; undo_at = (int8_t)Q.cur; } }
static int ktr(const pat_t *p) { return p->keys == SK_TRANS ? Q.ktr : 0; }
#define HELD_ON 100000.0f
#define IS_SLID(x) ((x) > 50000.0f)
volatile uint8_t seq_click = 1, seq_beat;

static const uint16_t SCALE[NSC] = {0xFFF, 0xAB5, 0x5AD, 0x6AD, 0x5AB, 0x6B5, 0x9AD, 0x4A9, 0x295, 0x4E9, 0x555};      /* bit n: n semitones over the root */

static uint32_t rnd(uint32_t n)
{
    Q.rnd ^= Q.rnd << 13;
    Q.rnd ^= Q.rnd >> 17;
    Q.rnd ^= Q.rnd << 5;
    return (Q.rnd >> 8) % n;
}
static int in_scale(const pat_t *p, int n) { return SCALE[p->scale] >> ((n + 120 - p->root) % 12) & 1u; }
int seq_quant(const pat_t *p, int n)
{
    int k;
    for (k = 0; k < 6; k++) {
        if (in_scale(p, n - k))
            return clamp(n - k, 1, 127);
        if (in_scale(p, n + k))
            return clamp(n + k, 1, 127);
    }
    return clamp(n, 1, 127);
}
int seq_shift(const pat_t *p, int n, int d)
{
    int s = d > 0 ? 1 : -1, k = d > 0 ? d : -d;
    while (k && n + s >= 1 && n + s <= 127) {
        n += s;
        if (in_scale(p, n))
            k--;
    }
    return n;
}

/* ----------------------------------------------------------------- playing --- */
int seq_holds(int note)
{
    int i;
    for (i = 0; i < Q.non; i++)
        if (Q.on[i].n == note)
            return 1;
    return 0;
}
static void off_all(void)
{
    int i;
    for (i = 0; i < Q.non; i++) {
        eng_seq_off(Q.on[i].n);
        eng_seq_out(Q.on[i].n, 0);
    }
    Q.non = 0;
}
static void sound(int n, int vel, float ticks, int slide)
{
    int i;
    for (i = 0; i < Q.non; i++)          /* the same note again: let go first, or simply held on in a slide */
        if (Q.on[i].n == n) {
            if (slide) {
                Q.on[i].left = ticks;
                return;
            }
            eng_seq_off(n);
            eng_seq_out(n, 0);
            Q.on[i] = Q.on[--Q.non];
            break;
        }
    if (Q.non == 12) {
        int k = 0;
        for (i = 1; i < 12; i++)
            if (Q.on[i].left < Q.on[k].left)
                k = i;
        eng_seq_off(Q.on[k].n);
        eng_seq_out(Q.on[k].n, 0);
        Q.on[k] = Q.on[--Q.non];
    }
    eng_seq_on(n, vel, slide);
    eng_seq_out(n, vel);
    Q.on[Q.non].n = (uint8_t)n;
    Q.on[Q.non++].left = ticks;
}

static float ticks_of(const pat_t *p, int gate)
{
    float T = (float)FX_TICKS[p->rate];
    return gate <= 8 ? T * (float)gate * 0.125f - 0.02f : T * (float)(gate - 7) - 0.02f;
}

/* the notes of the step, once a strike */
static void strike(const pat_t *p, int first)
{
    const step_t *s = &p->s[Q.step];
    int i, k, r = (int)ST_RAT(s->flags), shift = p->trans - 64 + ktr(p), vel = s->vel, slide = Q.slid && first, was = Q.non;
    uint8_t old[12];
    float t = ticks_of(p, s->gate);
    if (r > 1)
        t = fm_minf(t, Q.len / (float)r * 0.7f);
    if (s->flags & ST_SLIDE)
        t = HELD_ON;                     /* until the next step comes */
    if (p->mutate && first && rnd(100) < p->mutate) {      /* a variation, heard once and not kept */
        switch (rnd(4)) {
        case 0: shift += 12; break;
        case 1: shift -= 12; break;
        case 2: vel = vel > 40 ? vel - 30 : vel; Q.nrat = 2; break;
        default: shift += (int)rnd(2) ? 7 : 5;
        }
    }
    for (i = 0; i < was; i++)
        old[i] = Q.on[i].n;
    for (i = 0; i < 4; i++)
        if (s->note[i])
            sound(seq_quant(p, s->note[i] + shift), vel, t, slide);
    if (slide)                           /* the notes it came from end now, after the new ones began: legato */
        for (i = 0; i < was; i++) {
            for (k = 0; k < 4; k++)
                if (s->note[k] && seq_quant(p, s->note[k] + shift) == old[i])
                    break;
            if (k == 4)
                for (k = 0; k < Q.non; k++)
                    if (Q.on[k].n == old[i]) {
                        eng_seq_off(old[i]);
                        eng_seq_out(old[i], 0);
                        Q.on[k] = Q.on[--Q.non];
                        break;
                    }
        }
}

static void lanes(const pat_t *p)
{
    int i;
    if (Q.quiet)
        return;
    if (Q.rec && Q.tlane >= 0 && Q.tleft > 0.0f && p->lane_id[Q.tlane] < NP)                 /* the hand on the knob wins over what is there */
        seq_pats[Q.cur].lane[Q.tlane][Q.step] = (uint8_t)clamp(eng_lane_get(p->lane_id[Q.tlane]), 0, 254);
    for (i = 0; i < NLANE; i++)
        if (p->lane_id[i] < NP && p->lane[i][Q.step] != LN_NONE && !(Q.mute >> i & 1u)) {
            eng_lane_set(p->lane_id[i], p->lane[i][Q.step]);
            Q.moves++;
        }
}
/* between two steps that both have a value: a line from one to the other */
static void glide(const pat_t *p)
{
    int i, to = p->dir == SD_FWD ? (Q.step + 1) % p->len : p->dir == SD_REV ? (Q.step + p->len - 1) % p->len : -1;
    if (!p->smooth || to < 0 || Q.rec || Q.quiet)
        return;
    for (i = 0; i < NLANE; i++) {
        int id = p->lane_id[i], a, b;
        if (id >= NP || PARAM[id].kind == K_ENUM || Q.mute >> i & 1u)
            continue;
        a = p->lane[i][Q.step];
        b = p->lane[i][to];
        if (a == LN_NONE || b == LN_NONE || a == b)
            continue;
        eng_lane_set(id, a + (int)((float)(b - a) * Q.pos / Q.len + (b > a ? 0.5f : -0.5f)));
        Q.moves++;
    }
}
static void base_take(void)
{
    const pat_t *p = &seq_pats[Q.cur];
    int i;
    for (i = 0; i < NLANE; i++)
        Q.base[i] = p->lane_id[i] < NP ? eng_lane_get(p->lane_id[i]) : 0;
    Q.based = 1;
    Q.mute = 0;
}
static void base_back(void)
{
    const pat_t *p = &seq_pats[Q.cur];
    int i;
    for (i = 0; i < NLANE && Q.based; i++)
        if (p->lane_id[i] < NP)
            eng_lane_set(p->lane_id[i], Q.base[i]);
    Q.based = 0;
    Q.moves++;
}
/* the sound it moves becomes another one (a second sound comes or goes): what it moved goes back, and the new one's values are where its lanes
 * return to. The audio locked out */
int seq_leave(void)
{
    int was = Q.based;
    base_back();
    return was;
}
void seq_join(int was)
{
    if (was)
        base_take();
}
void seq_loaded(const uint8_t *v)
{
    const pat_t *p = &seq_pats[Q.cur];
    int i;
    for (i = 0; i < NLANE && Q.based; i++)
        if (p->lane_id[i] < NP)
            Q.base[i] = v[p->lane_id[i]];
}
void seq_base(uint8_t *out)
{
    const pat_t *p = &seq_pats[Q.cur];
    int i;
    if (eng_split())                     /* its lanes move the other sound */
        return;
    for (i = 0; i < NLANE && Q.based; i++)
        if (p->lane_id[i] < NP)
            out[p->lane_id[i]] = Q.base[i];
}

static void enter(void)                  /* a step begins */
{
    const pat_t *p = &seq_pats[Q.cur];
    const step_t *s = &p->s[Q.step];
    float T = (float)FX_TICKS[p->rate], sw = (float)p->swing * 0.02f;
    int heard = Q.skip == Q.step;
    if (Q.erase && Q.rec && !heard) {
        keep();
        seq_pats[Q.cur].s[Q.step].flags &= (uint8_t)~ST_ON;
        Q.changes++;
    }
    Q.T = T;
    Q.len = Q.odd ? T * (2.0f - sw) : T * sw;
    Q.struck = 1;
    Q.nrat = (int)ST_RAT(s->flags);
    Q.skip = -1;
    lanes(p);
    if (!(s->flags & ST_ON) || !(s->note[0] | s->note[1] | s->note[2] | s->note[3]) || heard || (s->prob < 100 && rnd(100) >= s->prob)) {
        int i;
        for (i = 0; i < Q.non; i++)      /* a slide into silence ends */
            if (IS_SLID(Q.on[i].left))
                Q.on[i].left = 0.0f;
        Q.nrat = 1;
        Q.slid = 0;
        return;
    }
    if (!Q.slid) {
        int i;
        for (i = 0; i < Q.non; i++)
            if (IS_SLID(Q.on[i].left))
                Q.on[i].left = 0.0f;
    }
    strike(p, 1);
    Q.slid = (s->flags & ST_SLIDE) != 0;
}
static int first_step(const pat_t *p) { return p->dir == SD_REV ? p->len - 1 : 0; }
static void begin(void)
{
    Q.count = Q.reps = 0;
    Q.sgn = 1;
    Q.step = first_step(&seq_pats[Q.cur]);
    Q.pos = 0.0f;
    Q.slid = 0;
    Q.skip = Q.early;                    /* heard as it was played, a moment before */
    Q.early = -1;
}
static void change(int i)                /* to another pattern, its lanes in place of the last one's */
{
    base_back();
    Q.cur = (uint8_t)i;
    Q.snap = Q.rec && !(Q.ahead && undo_at == i);
    Q.ahead = 0;
    Q.tlane = -1;
    base_take();
    begin();
}
static int follows(void)                 /* the pattern that comes when this step ends, -1: this one goes on */
{
    const pat_t *p = &seq_pats[Q.cur];
    if (Q.count + 1 < p->len)
        return -1;                       /* its end: the one asked for, the one it names, or itself */
    return Q.cue >= 0 ? Q.cue : p->next && Q.reps + 1 >= p->reps ? p->next - 1 : -1;
}
static void advance(void)
{
    const pat_t *p = &seq_pats[Q.cur];
    int n = p->len, to = follows();
    Q.odd ^= 1u;
    if (++Q.count >= n) {
        Q.count = 0;
        Q.reps++;
        if (to >= 0) {
            Q.cue = -1;
            change(to);
            return;
        }
    }
    if (Q.ahead)                         /* the change was called off after a note for it */
        Q.ahead = 0, Q.early = -1;
    switch (p->dir) {
    case SD_REV: Q.step = Q.step > 0 ? Q.step - 1 : n - 1; break;
    case SD_PING:
        if (n < 2)
            break;
        if (Q.step + Q.sgn < 0 || Q.step + Q.sgn >= n)
            Q.sgn = -Q.sgn;
        Q.step += Q.sgn;
        break;
    case SD_RANDOM: Q.step = (int)rnd((uint32_t)n); break;
    case SD_DRUNK: Q.step = (Q.step + n + (int)rnd(3) - 1 + (rnd(3) == 0u)) % n; break;
    default: Q.step = (Q.step + 1) % n;
    }
    if (Q.step >= n)
        Q.step = 0;
}

static void beat(float adv)              /* the metronome: quarter notes */
{
    Q.beat += adv;
    if (Q.beat >= 24.0f) {
        Q.beat = fm_minf(Q.beat - 24.0f, 24.0f);
        Q.nbeat++;
        if (seq_click == 2 || (seq_click == 1 && (Q.rec || Q.pre > 0.0f)))
            seq_beat = Q.nbeat & 3 ? 1 : 2;
    }
}
static void start(void)
{
    Q.pre = 0.0f;
    if (Q.cue >= 0)
        Q.cur = (uint8_t)Q.cue, Q.snap = Q.rec;
    Q.cue = -1;
    Q.odd = 0;
    Q.nkeys = 0;
    base_take();
    begin();
    Q.beat = 24.0f;                      /* the first step is a beat */
    Q.nbeat = -1;
    beat(0.0f);
    Q.play = 1;
    if (!eng_following())
        eng_seq_sync();
    enter();
}
void seq_run(float adv)
{
    int i;
    if (Q.want == 1u || Q.want == 3u) {
        int now = Q.want == 3u;          /* the computer's Start: no count */
        if (!now && !eng_on_bar())
            return;                      /* another's clock runs: in on its next bar */
        Q.want = 0;
        off_all();
        base_back();
        Q.ktr = 0;
        if (!now && Q.rec && seq_click) {
            Q.play = 0;
            Q.nkeys = 0;
            Q.pre = 96.0f;
            Q.beat = 24.0f;
            Q.nbeat = -1;
            beat(0.0f);
            return;
        }
        start();
        return;
    }
    if (Q.want == 2u) {
        Q.want = 0;
        Q.play = 0;
        Q.pre = 0.0f;
        Q.early = -1;
        off_all();
        base_back();
        Q.step = -1;
        if (Q.cue >= 0)
            Q.cur = (uint8_t)Q.cue, Q.snap = Q.rec;
        Q.cue = -1;
        for (i = 0; i < 8; i++)
            Q.held[i].n = 0;
        Q.ahead = 0;
        Q.early = -1;
    }
    if (Q.pre > 0.0f) {
        beat(adv);
        Q.pre -= adv;
        if (Q.pre > 0.02f)
            return;
        start();
        return;
    }
    if (!Q.play)
        return;
    beat(adv);
    {
        float T = (float)FX_TICKS[seq_pats[Q.cur].rate], k = T / Q.T;
        if (T != Q.T && Q.T > 0.0f) {
            Q.T = T;
            Q.pos *= k;
            Q.len *= k;
            for (i = 0; i < Q.non; i++)
                if (!IS_SLID(Q.on[i].left))
                    Q.on[i].left *= k;
        }
    }
    Q.tleft -= adv;
    for (i = 0; i < 8; i++)
        if (Q.held[i].n)
            Q.held[i].t += adv;
    for (i = 0; i < Q.non; i++)
        if ((Q.on[i].left -= adv) <= 0.0f) {
            eng_seq_off(Q.on[i].n);
            eng_seq_out(Q.on[i].n, 0);
            Q.on[i--] = Q.on[--Q.non];
        }
    Q.pos += adv;
    if (Q.pos >= Q.len) {
        Q.pos = fm_minf(Q.pos - Q.len, Q.len);
        advance();
        enter();
    } else if (Q.struck < Q.nrat && Q.pos >= Q.len * (float)Q.struck / (float)Q.nrat) {
        Q.struck++;
        strike(&seq_pats[Q.cur], 0);
    }
    glide(&seq_pats[Q.cur]);
}

void seq_play(int on) { Q.want = on ? 1u : 2u; }
int seq_playing(void) { return Q.want == 1u || Q.want == 3u || ((Q.play || Q.pre > 0.0f) && Q.want != 2u); }
int seq_counting(void) { return Q.pre > 0.0f; }
void seq_erase(int on) { Q.erase = (uint8_t)on; }
int seq_recording(void) { return Q.rec; }
void seq_rec(int on)
{
    int i;
    if (on != Q.rec)
        Q.snap = (uint8_t)(on != 0);
    Q.rec = (uint8_t)(on != 0);
    Q.nkeys = 0;
    for (i = 0; i < 8; i++)
        Q.held[i].n = 0;
}
int seq_cur(void) { return Q.cur; }
int seq_cued(void) { return Q.cue; }
void seq_select(int i)
{
    i = clamp(i, 0, NPAT - 1);
    if (Q.play)
        Q.cue = (int8_t)(i == Q.cur ? -1 : i);
    else if (i != Q.cur)
        Q.cur = (uint8_t)i, Q.snap = Q.rec;
}
int seq_step(void) { return Q.play ? Q.step : -1; }
uint32_t seq_wrote(void)
{
    uint32_t f = plat_lock(), w = Q.wrote;
    Q.wrote = 0;
    plat_unlock(f);
    return w;
}
uint32_t seq_changes(void) { return Q.changes; }
uint32_t seq_moves(void) { return Q.moves; }
void seq_transport(uint32_t st)
{
    if (st == 0xFAu || (st == 0xFBu && !Q.play))
        Q.want = 3u;
    else if (st == 0xFCu && seq_playing())
        seq_play(0);
}

/* --------------------------------------------------------------- recording --- */
static void step_add(step_t *s, int note, int vel, int fresh)
{
    int i;
    if (fresh || !(s->flags & ST_ON)) {
        for (i = 0; i < 4; i++)
            s->note[i] = 0;
        s->flags = ST_ON;
        s->prob = 100;
        s->gate = 6;
    }
    for (i = 0; i < 4; i++)
        if (s->note[i] == note)
            break;
    if (i == 4)
        for (i = 0; i < 3 && s->note[i]; i++)
            ;
    s->note[i] = (uint8_t)note;
    s->vel = (uint8_t)vel;
    Q.changes++;
}
static int gate_of(const pat_t *p, float ticks)
{
    float u = ticks / (float)FX_TICKS[p->rate];
    return u < 1.2f ? clamp((int)(u * 8.0f + 0.5f), 1, 8) : clamp((int)(u + 0.5f) + 7, 9, 71);
}

int seq_trans(int note, int vel)
{
    const pat_t *p = &seq_pats[Q.cur];
    if (!vel && (Q.taken[note >> 5] >> (note & 31) & 1u)) {
        Q.taken[note >> 5] &= ~(1u << (note & 31));
        return 1;
    }
    if (vel && Q.play && p->keys == SK_TRANS && !Q.rec) {  /* the keys move the pattern: middle C is where it was written */
        Q.ktr = note - 60;
        Q.taken[note >> 5] |= 1u << (note & 31);
        return 1;
    }
    return 0;
}
static void hold_on(int note, int pat, int at)
{
    int i;
    for (i = 0; i < 8; i++)
        if (!Q.held[i].n) {
            Q.held[i].n = (uint8_t)note;
            Q.held[i].at = (uint8_t)at;
            Q.held[i].pat = (uint8_t)pat;
            Q.wrote |= 1u << pat;
            Q.held[i].t = 0.0f;
            return;
        }
}

static int written(const pat_t *p, int note) { return clamp(note - (p->trans - 64) - (Q.play ? ktr(p) : 0), 1, 127); }
static void let_go(int note)
{
    int i;
    for (i = 0; i < 8; i++)
        if (Q.held[i].n == note) {
            pat_t *p = &seq_pats[Q.held[i].pat];
            p->s[Q.held[i].at].gate = (uint8_t)gate_of(p, Q.held[i].t);
            Q.wrote |= 1u << Q.held[i].pat;
            Q.held[i].n = 0;
            Q.changes++;
            return;
        }
}
void seq_nokeys(void)
{
    int i;
    if (Q.rec && !Q.play && Q.nkeys > 0)
        seq_cursor = (seq_cursor + 1) % seq_pats[Q.cur].len;
    Q.nkeys = 0;
    for (i = 0; i < 8; i++)
        Q.held[i].n = 0;
}
void seq_key(int note, int vel)
{
    pat_t *p = &seq_pats[Q.cur];
    int to;
    if (!Q.rec)
        return;
    if (vel && Q.play && Q.pos > Q.len * 0.55f && (to = follows()) >= 0) {       /* a little early for the pattern that comes: into that one */
        int at = first_step(&seq_pats[to]);
        if (!Q.ahead) {
            Q.ahead = 1;
            undo = seq_pats[to];
            undo_at = (int8_t)to;
        }
        Q.early = at;
        step_add(&seq_pats[to].s[at], written(&seq_pats[to], note), vel, 0);
        hold_on(note, to, at);
        return;
    }
    if (vel)
        keep();
    if (Q.pre > 0.0f) {                  /* the count: only a note at its very end is meant, for the first step */
        if (vel && Q.pre < (float)FX_TICKS[p->rate] * 0.5f && Q.pre < 14.0f) {
            Q.early = first_step(p);
            step_add(&p->s[Q.early], written(p, note), vel, 0);
            hold_on(note, Q.cur, Q.early);
        } else if (!vel) {
            let_go(note);
        }
        return;
    }
    if (Q.play) {                        /* live: to the nearest step, its length as held */
        if (vel) {
            int at = Q.step;
            if (Q.pos > Q.len * 0.55f && p->dir <= SD_REV) {
                at = p->dir == SD_REV ? (at + p->len - 1) % p->len : (at + 1) % p->len;
                Q.skip = at;
            }
            step_add(&p->s[at], written(p, note), vel, 0);
            hold_on(note, Q.cur, at);
        } else {
            let_go(note);
        }
        return;
    }
    if (vel) {                           /* stopped: a step a chord; all keys up, on to the next */
        if (seq_cursor >= p->len)
            seq_cursor = 0;
        step_add(&p->s[seq_cursor], written(p, note), vel, Q.nkeys == 0);
        Q.nkeys++;
    } else if (Q.nkeys > 0 && --Q.nkeys == 0) {
        seq_cursor = (seq_cursor + 1) % p->len;
    }
}
void seq_rest(void)
{
    pat_t *p = &seq_pats[Q.cur];
    keep();
    if (seq_cursor >= p->len)
        seq_cursor = 0;
    p->s[seq_cursor].flags &= (uint8_t)~ST_ON;
    seq_cursor = (seq_cursor + 1) % p->len;
    Q.changes++;
}
int seq_motion(int id, int was, int v)
{
    pat_t *p = &seq_pats[Q.cur];
    int i, k, at = Q.step;               /* read once: the audio may stop it meanwhile */
    Q.before = (uint8_t)was;
    if (!Q.play || id >= NP || at < 0 || eng_split())      /* (with two sounds the knobs are the keys' sound's, the lanes the sequencer's) */
        return 0;
    for (i = 0; i < NLANE && p->lane_id[i] != id; i++)
        ;
    if (!Q.rec) {                        /* turned by hand: where the lane returns to */
        if (i < NLANE) {                 /* and it lets go of the knob until STOP, or it would turn it back at every round */
            Q.base[i] = (uint8_t)v;
            Q.mute |= (uint8_t)(1u << i);
        }
        return 0;
    }
    if ((id >= P_GLT && id <= P_VMD) || (id >= P_ARO && id <= P_ARK))
        return 0;                        /* how it is played is set, not moved: GLO's and the arpeggiator's are never recorded */
    keep();
    if (i == NLANE) {                    /* a lane of its own, if one is free */
        for (i = 0; i < NLANE && p->lane_id[i] < NP; i++)
            ;
        if (i == NLANE)
            return 0;
        for (k = 0; k < NSTEP; k++)
            p->lane[i][k] = LN_NONE;
        Q.base[i] = Q.before;
        p->lane_id[i] = (uint8_t)id;
    }
    p->lane[i][at] = (uint8_t)clamp(v, 0, 254);
    Q.tlane = i;
    Q.tleft = 9.0f;
    Q.changes++;
    return 1;
}

/* ------------------------------------------------------- patterns, tools --- */
static void step_clear(step_t *s)
{
    s->note[0] = s->note[1] = s->note[2] = s->note[3] = 0;
    s->vel = 100;
    s->gate = 6;
    s->prob = 100;
    s->flags = 0;
}
void seq_step_clear(int i) { step_clear(&seq_pats[Q.cur].s[i & (NSTEP - 1)]); }
static void pat_clear(pat_t *p, int all)
{
    int i, k;
    for (i = 0; i < NSTEP; i++) {
        step_clear(&p->s[i]);
        for (k = 0; k < NLANE; k++)
            p->lane[k][i] = LN_NONE;
    }
    for (k = 0; k < NLANE; k++)
        p->lane_id[k] = 255;
    if (!all)
        return;
    p->len = 16;
    p->rate = 15;                        /* sixteenths */
    p->dir = SD_FWD;
    p->swing = 50;
    p->trans = 64;
    p->root = p->scale = p->mutate = p->keys = p->next = 0;
    p->reps = 1;
    p->rsv[0] = 'P';
    p->rsv[1] = 'K';
    p->rsv[2] = 1;
    p->smooth = 1;
    p->spare = 0;
}
void seq_check(pat_t *p)
{
    int i, k;
    p->len = (uint8_t)clamp(p->len, 1, NSTEP);
    p->rate = (uint8_t)clamp(p->rate, 0, 18);
    p->dir = (uint8_t)clamp(p->dir, 0, NSD - 1);
    p->swing = (uint8_t)clamp(p->swing, 50, 80);
    p->trans = (uint8_t)clamp(p->trans, 40, 88);
    p->root = (uint8_t)clamp(p->root, 0, 11);
    p->scale = (uint8_t)clamp(p->scale, 0, NSC - 1);
    p->mutate = (uint8_t)clamp(p->mutate, 0, 100);
    p->keys = (uint8_t)clamp(p->keys, 0, NSK - 1);
    p->next = (uint8_t)clamp(p->next, 0, NPAT);
    p->reps = (uint8_t)clamp(p->reps, 1, 16);
    p->smooth = p->smooth != 0;
    for (i = 0; i < NSTEP; i++) {
        for (k = 0; k < 4; k++)
            p->s[i].note[k] &= 127u;
        p->s[i].vel = (uint8_t)clamp(p->s[i].vel, 1, 127);
        p->s[i].gate = (uint8_t)clamp(p->s[i].gate, 1, 71);
        p->s[i].prob = (uint8_t)clamp(p->s[i].prob, 0, 100);
    }
    for (k = 0; k < NLANE; k++)
        if (p->lane_id[k] >= NP)
            p->lane_id[k] = 255;
}

int seq_undo_of(void) { return undo_at; }
int seq_used(int before)
{
    const pat_t *p = before ? &undo : &seq_pats[Q.cur];
    int i, n = 0;
    if (before && undo_at != Q.cur)
        return 0;
    for (i = 0; i < p->len; i++)
        n += (p->s[i].flags & ST_ON) != 0;
    for (i = 0; i < NLANE && !n; i++)
        n = p->lane_id[i] < NP;
    return n;
}
void seq_undo(void)
{
    pat_t t;
    int live = Q.play && undo_at == Q.cur;
    if (undo_at < 0)
        return;
    Q.snap = Q.rec;
    Q.quiet = 1;
    if (live)
        base_back();
    t = seq_pats[undo_at];
    seq_pats[undo_at] = undo;
    undo = t;
    if (live)
        base_take();
    Q.quiet = 0;
    if (seq_cursor >= seq_pats[Q.cur].len)
        seq_cursor = 0;
    Q.changes++;
}

void seq_tool(int t)
{
    pat_t *p = &seq_pats[Q.cur];
    int i, k, n = p->len;
    step_t s;
    if (t == TL_UNDO) {
        seq_undo();
        return;
    }
    if ((t == TL_PASTE && !clip_full) || (t == TL_DOUBLE && n > NSTEP / 2))
        return;                          /* nothing to do: UNDO keeps what it has */
    if (t != TL_COPY) {
        undo = *p;
        undo_at = (int8_t)Q.cur;
    }
    Q.quiet = t == TL_CLEAR || t == TL_PASTE || t == TL_NOMOTION;      /* the lanes wait while they are taken away */
    switch (t) {
    case TL_RANDOM: {                    /* a new line in the pattern's scale (minor pentatonic if it has none), around its root */
        int sc = p->scale, at = 48 + p->root, lo = at;
        if (!sc)
            p->scale = SC_PENTA;
        for (i = 0; i < n; i++) {
            step_clear(&p->s[i]);
            if (i % 4 == 0 ? rnd(100) < 78u : rnd(100) < 46u) {
                at = clamp(seq_shift(p, at, (int)rnd(7) - 3 + (at < lo ? 2 : 0)), lo - 5, lo + 26);
                p->s[i].note[0] = (uint8_t)seq_quant(p, i % 8 == 0 && rnd(2) ? lo : at);
                p->s[i].flags = (uint8_t)(ST_ON | (rnd(8) == 0u ? ST_SLIDE : 0u) | (rnd(14) == 0u ? 1u << 4 : 0u));
                p->s[i].vel = (uint8_t)(i % 4 == 0 ? 108 : 72 + rnd(40));
                p->s[i].gate = (uint8_t)(3 + rnd(5));
            }
        }
        p->scale = (uint8_t)sc;
        break;
    }
    case TL_CLEAR:                       /* (what its lanes had moved goes back first) */
        if (Q.play)
            base_back();
        pat_clear(p, 0);
        if (Q.play)
            base_take();
        break;
    case TL_COPY: clip = *p; clip_full = 1; return;
    case TL_PASTE:
        if (Q.play)
            base_back();
        *p = clip;
        if (Q.play)
            base_take();
        break;
    case TL_DOUBLE:                      /* twice as long, the second half as the first */
        for (i = 0; i < n; i++) {
            p->s[n + i] = p->s[i];
            for (k = 0; k < NLANE; k++)
                p->lane[k][n + i] = p->lane[k][i];
        }
        p->len = (uint8_t)(2 * n);
        break;
    case TL_LEFT:
        s = p->s[0];
        for (i = 0; i < n - 1; i++)
            p->s[i] = p->s[i + 1];
        p->s[n - 1] = s;
        break;
    case TL_RIGHT:
        s = p->s[n - 1];
        for (i = n - 1; i > 0; i--)
            p->s[i] = p->s[i - 1];
        p->s[0] = s;
        break;
    case TL_UP:
    case TL_DOWN:
        for (i = 0; i < NSTEP; i++)
            for (k = 0; k < 4; k++)
                if (p->s[i].note[k])
                    p->s[i].note[k] = (uint8_t)seq_shift(p, p->s[i].note[k], t == TL_UP ? 1 : -1);
        break;
    case TL_REVERSE:
        for (i = 0; i < n / 2; i++) {
            s = p->s[i];
            p->s[i] = p->s[n - 1 - i];
            p->s[n - 1 - i] = s;
        }
        break;
    case TL_NOMOTION:
        if (Q.play)
            base_back();
        for (k = 0; k < NLANE; k++)
            p->lane_id[k] = 255;
        if (Q.play)
            base_take();
        break;
    default:;
    }
    Q.quiet = 0;
    if (seq_cursor >= p->len)
        seq_cursor = 0;
    Q.changes++;
}

/* The factory patterns, as text: a note with its octave (C3 is middle C), notes joined by commas a chord, "." a rest, "-"
 * holds the last step on; after a note ! an accent, ~ a slide, *2 *3 *4 strikes, %50 a chance */
static const struct { uint8_t rate, swing, scale, root, keys; const char *t; } FACT[NPAT] = {
    {15, 50, 0, 0, 1, "A1! . A1 A1 . A1 . A1 C2 . A1 . G1! . A1 E1~"},                                            /* 1 rolling bass */
    {15, 50, 0, 0, 1, "A1!~ A2 A1 . C2~ A1! . A1*2 G2~ G1 A1 . E2! D2~ C2 A1"},                                   /* 2 acid */
    {15, 54, 0, 0, 1, ". . . A2,C3,E3! . . A2,C3,E3%70 . . . A2,C3,E3 . . . . G2,B2,D3%60"},                      /* 3 dub chords */
    {3, 50, 0, 0, 1, "A2,C3,E3,G3 F2,A2,C3,E3 D2,A2,C3,F3 E2,B2,D3,G3"},                                          /* 4 slow chords */
    {12, 50, 0, 0, 1, "A3 E3 C4 B3 E4 C4 G3 D4 A3 E3 F3 C4 E4 B3 D4 G3"},                                         /* 5 bells */
    {15, 50, 0, 0, 1, "A1 A2 A1 A2 A1 A2 A1 A2 F1 F2 F1 F2 G1 G2 G1 G2"},                                         /* 6 octaves */
    {15, 50, 0, 0, 1, "A2! . . E3 . . A3 . . G3 . . E3 . C3 ."},                                                  /* 7 threes */
    {15, 58, 0, 0, 1, "A1! . . A1 . . A1 . . . C2 . . G1 . ."},                                                   /* 8 sub, shuffled */
    {14, 50, 0, 0, 1, "A2 C3 E3 G3 B3 E3 A2 D3 F3 A3 C4 E3"},                                                     /* 9 triplets */
    {15, 50, 0, 0, 1, "A3! . E3%80 . C4 . A3%50 E4 . D4 . A3*2 . G3%60 . E3"},                                    /* 10 chances */
    {9, 50, 0, 0, 1, "A1 - - - F1 - - - C2 - - - G1 - - -"},                                                      /* 11 long roots */
    {15, 50, 0, 0, 1, "A2,E3! . . A2,E3 . . A2,E3 . A2,E3! . . G2,D3 . . F2,C3 ."},                               /* 12 stabs */
    {15, 50, 0, 0, 0, "C3! . . . C3! . . . C3! . . . C3! . . C3%30"},                                             /* 13 four on the floor */
    {15, 56, 0, 0, 0, ". . C3! . . . C3! C3%40 . . C3! . . C3%50 C3! C3*2"},                                      /* 14 offbeats */
    {6, 50, 0, 0, 1, "A2~ C3~ E3~ D3~ G3~ E3~ C3~ B2~"},                                                          /* 15 gliding line */
    {15, 50, 0, 0, 1, ""},                                                                                        /* 16 empty */
};
void seq_init(void)
{
    static const uint8_t SEMI[7] = {9, 11, 0, 2, 4, 5, 7};
    int i;
    for (i = 0; i < NPAT; i++) {
        pat_t *p = &seq_pats[i];
        const char *c = FACT[i].t;
        int n = 0;
        pat_clear(p, 1);
        p->rate = FACT[i].rate;
        p->swing = FACT[i].swing;
        p->keys = FACT[i].keys;
        while (*c && n < NSTEP) {
            step_t *s = &p->s[n];
            int k = 0;
            if (*c == '-') {
                int b = n - 1;
                while (b > 0 && !(p->s[b].flags & ST_ON))
                    b--;
                p->s[b].gate = (uint8_t)(p->s[b].gate < 9 ? 9 : p->s[b].gate + 1);
                c++;
            } else if (*c == '.') {
                c++;
            } else {
                s->flags = ST_ON;
                s->vel = 92;
                s->gate = FACT[i].rate < 8 ? 8 : 5;
                while (*c >= 'A' && *c <= 'G' && k < 4) {
                    s->note[k++] = (uint8_t)(SEMI[*c - 'A'] + 12 * (c[1] - '0' + 2));
                    c += 2;
                    if (*c == ',')
                        c++;
                }
                for (; *c && *c != ' '; c++)
                    if (*c == '!')
                        s->vel = 120;
                    else if (*c == '~')
                        s->flags |= ST_SLIDE;
                    else if (*c == '*')
                        s->flags |= (uint8_t)((*++c - '1') << 4);
                    else if (*c == '%') {
                        s->prob = (uint8_t)((c[1] - '0') * 10 + c[2] - '0');
                        c += 2;
                    }
            }
            n++;
            while (*c == ' ')
                c++;
        }
        if (n)
            p->len = (uint8_t)n;
    }
    Q.changes = 0;
}

#ifdef PLAT_HOST
#include <string.h>
void seq_forget(void)                    /* the simulator's restart: RAM as it comes, not as it was */
{
    memset(&Q, 0, sizeof Q);
    memset(seq_pats, 0xA5, sizeof seq_pats);
    Q.cue = -1;
    Q.step = Q.skip = Q.early = Q.tlane = -1;
    undo_at = -1;
    seq_click = 1;
    seq_beat = 0;
    Q.rnd = 0x51F15EEDu;
    clip_full = 0;
    seq_cursor = 0;
}
#endif
