/* PEAK: the sequencer's controls, as the four knobs see them (part of app.c) */
enum { QS_STEP = 300, QS_NOTE, QS_GATE, QS_VEL, QS_PROB, QS_RAT, QS_SLIDE, QP_PAT, QP_LEN, QP_RATE, QP_DIR, QP_SWING, QP_TRANS, QP_ROOT,
       QP_SCALE, QP_MUT, QP_KEYS, QP_NEXT, QP_REPS, QL_LANE, QL_VAL, QT_TOOL, QT_CLICK, QL_SMOOTH, QC_CHORD, QC_INV, QC_OPEN, QW_ON, QW_CAT, QW_NUM, QW_BAL, QO_TUNE1, QO_TUNE2, QO_TUNE3, QO_ALL, Q_END };
static const char *const Q_LABEL[] = {"STEP", "NOTE", "LENGTH", "VELOCITY", "CHANCE", "STRIKES", "SLIDE", "PATTERN", "STEPS", "RATE", "ORDER", "SWING",
                                      "TRANSP", "ROOT", "SCALE", "VARIATE", "KEYS", "THEN", "TIMES", "LANE", "VALUE", "TOOL", "CLICK", "SMOOTH", "CHORD", "INVERT", "OPEN", "SOUND 2", "TYPE", "SOUND", "BALANCE", "TUNE 1", "TUNE 2", "TUNE 3", "ALL"};
static const char *const N_DIR[] = {"FORWARD", "REVERSE", "PING", "RANDOM", "DRUNK"};
static const char *const N_SCALE[] = {"OFF", "MAJOR", "MINOR", "DORIAN", "PHRYG", "MIXOLYD", "HARM MIN", "PENTA", "MAJ PEN", "BLUES", "WHOLE"};
static const char *const N_SKEYS[] = {"PLAY", "TRANSP"};
static const char *const N_TOOL[] = {"RANDOM", "CLEAR", "COPY", "PASTE", "DOUBLE", "LEFT", "RIGHT", "UP", "DOWN", "REVERSE", "NO MOVES", "UNDO"};
static const char *const N_CLICK[] = {"OFF", "IN REC", "ALWAYS"};
static const char *const N_CHORD[] = {"OFF", "OCTAVE", "FIFTH", "POWER", "MINOR", "MAJOR", "SUS 2", "SUS 4", "MIN 7", "MAJ 7", "DOM 7", "MIN 9", "MAJ 9", "MIN 11", "DIMIN", "MINE"};
static const char *const N_KEYN[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static struct {
    uint32_t dirty, seen, moves, view_t; /* the patterns changed since they were saved, a bit each */
    int ask, ask_from, ask_pat;                   /* HOME + OCT- pressed once: 1 empty the pattern? 2 its notes back?; the page it was pressed on */
    int ncut;                            /* the steps taken out with OCT- on SEQUENCE, for OCT+ */
    uint32_t hint_t, hear_t;             /* the step in hand changed; it was sounded */
    uint8_t hear[4];
    int lane, tool, hold, used, last;    /* HOLD: a step's key down on STEP KEYS, -1 none; the note last given to an empty step */
} sq = {.hold = -1, .last = 57};

PLAT_POOL static struct { step_t s; uint8_t pat, at; } cuts[16];

static pat_t *sp(void) { return &seq_pats[seq_cur()]; }
static step_t *ss(void) { return &sp()->s[seq_cursor]; }
static void sq_changed(void) { sq.dirty |= 1u << seq_cur(); }
static void note_name(int n, char *b) { scat(b, N_KEYN[n % 12]); itoa10(n / 12 - 2, b + (N_KEYN[n % 12][1] ? 2 : 1)); }   /* C3 is middle C */

/* the step in hand sounds as it is chosen or changed, so that the wrong one is found by ear; not while anything else runs */
static void hear_off(void)
{
    int i;
    for (i = 0; i < 4; i++)
        if (sq.hear[i])
            eng_note_seq(sq.hear[i], 0);
    sq.hear[0] = sq.hear[1] = sq.hear[2] = sq.hear[3] = 0;
    sq.hear_t = 0;
}
static void hear_step(void)
{
    const step_t *s = ss();
    int i;
    hear_off();
    sq.hint_t = plat_ms();
    if (seq_playing() || seq_recording() || (!two.on && (eng_latched() || eng_get(P_ARO) || eng_global()->chord)) || !(s->flags & ST_ON))
        return;
    for (i = 0; i < 4; i++)
        if (s->note[i]) {
            sq.hear[i] = (uint8_t)clamp(s->note[i] + sp()->trans - 64, 1, 127);
            eng_note_seq(sq.hear[i], s->vel);
        }
    sq.hear_t = plat_ms() | 1u;
}
/* OCT- on SEQUENCE: the step in hand taken out, whole; OCT+: the last one taken out put back */
static int step_cut(char *what)
{
    int i, n = 0;
    step_t *s = ss();
    if (!(s->flags & ST_ON) || !s->note[0])
        return 0;
    for (i = 0; i < 4; i++)
        n += s->note[i] != 0;
    what[0] = 0;
    if (n == 1)
        note_name(s->note[0], what);
    else
        scat(what, "CHORD");
    if (sq.ncut == 16) {
        for (i = 0; i < 15; i++)
            cuts[i] = cuts[i + 1];
        sq.ncut = 15;
    }
    cuts[sq.ncut].s = *s;
    cuts[sq.ncut].pat = (uint8_t)seq_cur();
    cuts[sq.ncut++].at = (uint8_t)seq_cursor;
    hear_off();
    seq_step_clear(seq_cursor);
    sq_changed();
    return 1;
}
static int step_uncut(void)
{
    int k, i, at;
    for (k = sq.ncut - 1; k >= 0 && cuts[k].pat != seq_cur(); k--)
        ;
    if (k < 0)
        return 0;
    at = cuts[k].at;
    if (at >= sp()->len || (sp()->s[at].flags & ST_ON))
        return 0;
    seq_cursor = at;
    *ss() = cuts[k].s;
    for (i = k, sq.ncut--; i < sq.ncut; i++)
        cuts[i] = cuts[i + 1];
    sq_changed();
    hear_step();
    return 1;
}

/* TUNE: an oscillator's COARSE and FINE as one knob in cents, five octaves each way without a step in it */
#define TUNE_MAX 6000
static int tune_get(int o) { return (eng_get(P_O1CRS + o * OSZ) - 64) * 100 + eng_get(P_O1FIN + o * OSZ) - 128; }
static int tune_kept;                    /* the last turn of TUNE was recorded, all of it: a movement, not an edit */
static void tune_put(int o, int c)
{
    int id = P_O1CRS + o * OSZ, f = P_O1FIN + o * OSZ, s, was = eng_get(id), wasf = eng_get(f);
    c = clamp(c, -TUNE_MAX, TUNE_MAX);
    s = (c + (c >= 0 ? 50 : -50)) / 100; /* the nearest semitone, and up to half a one beside it */
    eng_set(id, 64 + s);
    eng_set(f, 128 + c - s * 100);
    if (eng_get(id) != was)
        tune_kept &= seq_motion(id, was, eng_get(id));
    if (eng_get(f) != wasf)
        tune_kept &= seq_motion(f, wasf, eng_get(f));
}
static void tune_turn(int id, int d, int fast)             /* slowly two cents at a time; the longer it spins the wider it goes */
{
    static int run;
    int o, step;
    tune_kept = 1;
    run = fast ? run + 1 : 0;
    step = !fast ? 2 : run < 4 ? 20 : run < 10 ? 60 : 150;
    if (id < QO_ALL) {
        tune_put(id - QO_TUNE1, tune_get(id - QO_TUNE1) + d * step);
        return;
    }
    for (o = 0; o < 3; o++)              /* all of them, as far apart as they are: the first at an end holds the rest */
        if (tune_get(o) + d * step > TUNE_MAX || tune_get(o) + d * step < -TUNE_MAX)
            return;
    for (o = 0; o < 3; o++)
        tune_put(o, tune_get(o) + d * step);
}
static void tune_text(int o, char *b)    /* semitones and cents; in hertz where the keys do not decide */
{
    int c = tune_get(o), a = c < 0 ? -c : c, r = eng_get(P_O1RNG + o * OSZ);
    if (r < RNG_FREE) {
        scat(b, c < 0 ? "-" : c > 0 ? "+" : "");
        itoa10(a / 100, b + strlen_(b));
        scat(b, a % 100 < 10 ? ".0" : ".");
        itoa10(a % 100, b + strlen_(b));
        return;
    }
    {
        float hz = 261.6256f * fm_exp2f((float)c * (1.0f / 1200.0f) - (r == RNG_SLOW ? 7.0f : 0.0f));
        int m = (int)(hz * 100.0f + 0.5f);
        itoa10(hz < 100.0f ? m / 100 : (int)(hz + 0.5f), b);
        if (hz < 100.0f) {
            scat(b, ".");
            itoa10(hz < 10.0f ? m / 10 % 10 : m / 10 % 10, b + strlen_(b));
            if (hz < 10.0f)
                itoa10(m % 10, b + strlen_(b));
        }
        scat(b, "Hz");
    }
}

/* a control's range and value; 1: a choice from a list */
static int q_range(int id, int *lo, int *hi, int *v)
{
    const pat_t *p = sp();
    const step_t *s = ss();
    *lo = 0;
    switch (id) {
    case QS_STEP: *hi = p->len - 1; *v = seq_cursor; return 0;
    case QS_NOTE: *lo = 24; *hi = 108; *v = s->flags & ST_ON && s->note[0] ? s->note[0] : 24; return 0;
    case QS_GATE: *hi = 71; *v = s->flags & ST_ON ? s->gate : 0; return 0;
    case QS_VEL: *lo = 1; *hi = 127; *v = s->vel; return 0;
    case QS_PROB: *hi = 100; *v = s->prob; return 0;
    case QS_RAT: *lo = 1; *hi = 4; *v = (int)ST_RAT(s->flags); return 1;
    case QS_SLIDE: *hi = 1; *v = (s->flags & ST_SLIDE) != 0; return 1;
    case QP_PAT: *hi = NPAT - 1; *v = seq_cued() >= 0 ? seq_cued() : seq_cur(); return 1;
    case QP_LEN: *lo = 1; *hi = NSTEP; *v = p->len; return 0;
    case QP_RATE: *hi = 18; *v = p->rate; return 1;
    case QP_DIR: *hi = NSD - 1; *v = p->dir; return 1;
    case QP_SWING: *lo = 50; *hi = 80; *v = p->swing; return 0;
    case QP_TRANS: *lo = 40; *hi = 88; *v = p->trans; return 0;
    case QP_ROOT: *hi = 11; *v = p->root; return 1;
    case QP_SCALE: *hi = NSC - 1; *v = p->scale; return 1;
    case QP_MUT: *hi = 100; *v = p->mutate; return 0;
    case QP_KEYS: *hi = NSK - 1; *v = p->keys; return 1;
    case QP_NEXT: *hi = NPAT; *v = p->next; return 1;
    case QP_REPS: *lo = 1; *hi = 16; *v = p->reps; return 0;
    case QL_LANE: *hi = NLANE - 1; *v = sq.lane; return 1;
    case QL_VAL: *hi = 254; *v = p->lane_id[sq.lane] < NP && p->lane[sq.lane][seq_cursor] != LN_NONE ? p->lane[sq.lane][seq_cursor] : 0; return 0;
    case QT_CLICK: *hi = 2; *v = seq_click; return 1;
    case QL_SMOOTH: *hi = 1; *v = p->smooth; return 1;
    case QC_CHORD: *hi = NCHORD - 1; *v = eng_global()->chord; return 1;
    case QC_INV: *hi = 3; *v = eng_global()->inv; return 1;
    case QC_OPEN: *hi = 1; *v = eng_global()->open; return 1;
    case QW_ON: *hi = 1; *v = two.on; return 1;
    case QW_CAT: *hi = NCAT - 1; *v = cat_of(two.at < 0 ? cur : two.at); return 1;
    case QW_NUM: *hi = npatch() - 1; *v = two.at < 0 ? cur : two.at; return 0;
    case QW_BAL: *lo = -15; *hi = 15; *v = two.bal; return 0;
    case QO_TUNE1:
    case QO_TUNE2:
    case QO_TUNE3: *lo = -TUNE_MAX; *hi = TUNE_MAX; *v = tune_get(id - QO_TUNE1); return 0;
    case QO_ALL: *lo = -TUNE_MAX; *hi = TUNE_MAX; *v = (tune_get(0) + tune_get(1) + tune_get(2)) / 3; return 0;
    default: *hi = NTOOL - 1; *v = sq.tool; return 1;
    }
}

static void q_text(int id, char *b)
{
    int lo, hi, v, i, n = 0;
    const pat_t *p = sp();
    const step_t *s = ss();
    q_range(id, &lo, &hi, &v);
    switch (id) {
    case QS_NOTE:
        if (!(s->flags & ST_ON) || !s->note[0]) {
            scat(b, "--");
            break;
        }
        note_name(v, b);
        for (i = 1; i < 4; i++)
            n += s->note[i] != 0;
        if (n) {
            scat(b, " +");
            itoa10(n, b + strlen_(b));
        }
        break;
    case QS_GATE:
        if (!v)
            scat(b, "OFF");
        else if (v <= 8)
            itoa10(v * 100 / 8, b), scat(b, "%");
        else
            itoa10(v - 7, b), scat(b, " ST");
        break;
    case QS_PROB:
    case QP_MUT: itoa10(v, b); scat(b, "%"); break;
    case QT_CLICK: scat(b, N_CLICK[v]); break;
    case QC_CHORD: scat(b, N_CHORD[v]); break;
    case QW_CAT: scat(b, CAT_NAME[v]); break;
    case QW_NUM: itoa10(is_user(v) ? v - preset_count() + 1 : v + 1, b); break;
    case QW_BAL: scat(b, v < 0 ? "KEYS " : v ? "SEQ " : "EVEN"); if (v) itoa10(v < 0 ? -v : v, b + strlen_(b)); break;
    case QW_ON:
    case QL_SMOOTH:
    case QC_OPEN:
    case QS_SLIDE: scat(b, v ? "ON" : "OFF"); break;
    case QS_STEP:
    case QP_PAT:
    case QL_LANE: itoa10(v + 1, b); break;
    case QP_RATE: scat(b, PARAM[P_ARR].names[v]); break;
    case QP_DIR: scat(b, N_DIR[v]); break;
    case QP_TRANS: if (v > 64) scat(b, "+"); itoa10(v - 64, b + (v > 64)); break;
    case QP_ROOT: scat(b, N_KEYN[v]); break;
    case QP_SCALE: scat(b, N_SCALE[v]); break;
    case QP_KEYS: scat(b, N_SKEYS[v]); break;
    case QP_NEXT: v ? (void)itoa10(v, b) : scat(b, "LOOP"); break;
    case QL_VAL: p->lane_id[sq.lane] < NP && p->lane[sq.lane][seq_cursor] != LN_NONE ? (void)itoa10(v, b) : scat(b, "--"); break;
    case QT_TOOL: scat(b, N_TOOL[v]); break;
    case QO_TUNE1:
    case QO_TUNE2:
    case QO_TUNE3: tune_text(id - QO_TUNE1, b); break;
    case QO_ALL: scat(b, "MOVE"); break;
    default: itoa10(v, b);
    }
}

static void two_turn(int id, int d, int fast);
static void q_turn(int id, int d, int fast)
{
    int lo, hi, v, i;
    pat_t *p = sp();
    step_t *s = ss();
    if (id >= QO_TUNE1) {
        tune_turn(id, d, fast);
        return;
    }
    if (id >= QW_ON) {
        two_turn(id, d, fast);
        return;
    }
    q_range(id, &lo, &hi, &v);
    if (id == QS_NOTE) {                 /* the whole chord moves, along the scale if there is one; an empty step gets a note */
        if (!(s->flags & ST_ON) || !s->note[0]) {
            if (!s->note[0])
                s->note[0] = (uint8_t)seq_quant(p, sq.last);
            s->flags |= ST_ON;
        } else {
            for (i = 0; i < 4; i++)
                if (s->note[i])
                    s->note[i] = (uint8_t)seq_shift(p, s->note[i], fast ? d * 3 : d);
        }
        sq.last = s->note[0];
        sq_changed();
        hear_step();
        return;
    }
    v = clamp(v + d * (fast && hi - lo > 40 ? 5 : 1), lo, hi);
    switch (id) {
    case QS_STEP:
        if (v != seq_cursor) {
            seq_cursor = v;
            hear_step();
        }
        return;
    case QS_GATE:
        if (!v) {
            s->flags &= (uint8_t)~ST_ON;
        } else {
            if (!s->note[0])
                s->note[0] = (uint8_t)seq_quant(p, sq.last);
            s->flags |= ST_ON;
            s->gate = (uint8_t)v;
        }
        break;
    case QS_VEL: s->vel = (uint8_t)v; break;
    case QS_PROB: s->prob = (uint8_t)v; break;
    case QS_RAT: s->flags = (uint8_t)((s->flags & 0xCFu) | (uint32_t)(v - 1) << 4); break;
    case QS_SLIDE: s->flags = (uint8_t)((s->flags & ~ST_SLIDE) | (v ? ST_SLIDE : 0u)); break;
    case QP_PAT: seq_select(v); seq_cursor = 0; return;    /* another pattern: from its first step */
    case QP_LEN: p->len = (uint8_t)v; if (seq_cursor >= v) seq_cursor = v - 1; break;
    case QP_RATE: p->rate = (uint8_t)v; break;
    case QP_DIR: p->dir = (uint8_t)v; break;
    case QP_SWING: p->swing = (uint8_t)v; break;
    case QP_TRANS: p->trans = (uint8_t)v; break;
    case QP_ROOT: p->root = (uint8_t)v; break;
    case QP_SCALE: p->scale = (uint8_t)v; break;
    case QP_MUT: p->mutate = (uint8_t)v; break;
    case QP_KEYS: p->keys = (uint8_t)v; break;
    case QP_NEXT: p->next = (uint8_t)v; break;
    case QP_REPS: p->reps = (uint8_t)v; break;
    case QL_LANE: sq.lane = v; return;
    case QT_CLICK:
        seq_click = (uint8_t)v;
        set_t = plat_ms() | 1u;
        return;
    case QL_SMOOTH: p->smooth = (uint8_t)v; break;
    case QC_CHORD:
        if (v == CH_MINE)                /* the keys held now, or the last ones kept */
            eng_chord_learn();
        eng_global()->chord = (uint8_t)v;
        return;
    case QC_INV: eng_global()->inv = (uint8_t)v; return;
    case QC_OPEN: eng_global()->open = (uint8_t)v; return;
    case QL_VAL:                         /* below nothing: the step moves nothing again */
        if (p->lane_id[sq.lane] >= NP)
            return;
        {
            uint8_t *l = &p->lane[sq.lane][seq_cursor];
            int a = PARAM[p->lane_id[sq.lane]].lo, b = clamp(PARAM[p->lane_id[sq.lane]].hi, 0, 254), n = d * (fast && b - a > 40 ? 5 : 1);
            if (*l == LN_NONE)
                *l = (uint8_t)(d > 0 ? a : LN_NONE);
            else
                *l = (uint8_t)(*l + n < a ? LN_NONE : clamp(*l + n, a, b));
        }
        break;
    default: sq.tool = v; return;
    }
    sq_changed();
}

/* the patterns' store: four objects of four, written from where they live */
static int seq_store(void)
{
    int i, bad = held;
    for (i = 0; i < NPAT / 4; i++)
        if (!held && sq.dirty >> (4 * i) & 15u) {
            if (plat_store_save((uint32_t)(OBJ_SEQ0 + i), &seq_pats[4 * i], 4u * sizeof(pat_t)) == 0)
                sq.dirty &= ~(15u << (4 * i));
            else
                bad = 1;
        }
    return bad;
}
static void seq_restore(void)
{
    int i, k;
    for (i = 0; i < NPAT / 4; i++) {
        pat_t *p = &seq_pats[4 * i];
        int ok = plat_store_size((uint32_t)(OBJ_SEQ0 + i)) == (int)(4u * sizeof(pat_t)) &&
                 plat_store_load((uint32_t)(OBJ_SEQ0 + i), p, 4u * sizeof(pat_t)) == (int)(4u * sizeof(pat_t));
        for (k = 0; k < 4 && ok; k++)
            seq_check(&p[k]);
    }
}
