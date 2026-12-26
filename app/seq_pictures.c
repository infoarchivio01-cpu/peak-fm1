/* PEAK: the sequencer's pictures (part of app.c) */
static int view_bar(void)                /* the sixteen steps shown: the cursor's, or the ones playing */
{
    int st = seq_step(), now_ = plat_ms() - sq.view_t < 2500u || seq_recording();
    return (st >= 0 && !now_ ? st : seq_cursor) / 16;
}
static void bars(int y, int bar)         /* the pattern's four bars: there, shown, playing */
{
    int i, n = (sp()->len + 15) / 16, st = seq_step();
    for (i = 0; i < 4; i++) {
        cv_rect(8 + i * 57, y, 53, 3, i >= n ? K_DEEP : i == bar ? K_TEXT : K_LINE);
        if (st >= 0 && st / 16 == i)
            cv_rect(8 + i * 57 + (st % 16) * 50 / 16, y, 4, 3, K_LAMP);
    }
}

static void pic_roll(void)               /* the steps as notes over time */
{
    const pat_t *p = sp();
    int bar = view_bar(), i, k, lo = 127, hi = 0, any = 0, st = seq_step(), h, span, cw = p->len <= 8 ? 28 : 14;      /* a short pattern takes the width */
    for (i = 0; i < p->len; i++)
        for (k = 0; k < 4; k++)
            if (p->s[i].note[k] && p->s[i].flags & ST_ON) {
                lo = p->s[i].note[k] < lo ? p->s[i].note[k] : lo;
                hi = p->s[i].note[k] > hi ? p->s[i].note[k] : hi;
                any = 1;
            }
    if (!any)
        lo = 54, hi = 66;
    while (hi - lo < 12) {
        hi++;
        if (hi - lo < 12)
            lo--;
    }
    span = hi - lo + 1;
    h = clamp(80 / span, 2, 6);
    bars(2, bar);
    for (i = 0; i < 16; i++) {
        int n = bar * 16 + i, x = 8 + i * cw;
        if (n >= p->len)
            break;
        cv_rect(x, 10, cw - 1, 84, n == seq_cursor ? K_LINE : (i >> 2) & 1 ? RGB(12, 18, 24) : K_DEEP);
        if (n == st)
            cv_rect(x, 8, cw - 1, 2, K_LAMP);
        if (n == seq_cursor)
            cv_rect(x, 93, cw - 1, 3, seq_recording() ? K_LAMP : K_TEXT);
    }
    for (i = 0; i < 16; i++) {
        const step_t *s = &p->s[bar * 16 + i];
        int n = bar * 16 + i, x = 9 + i * cw, w, r = (int)ST_RAT(s->flags), q;
        uint16_t c = n == st ? K_LAMP : s->vel >= 108 ? K_TEXT : s->vel >= 64 ? K_LABEL : K_STEEL;
        if (n >= p->len || !(s->flags & ST_ON))
            continue;
        w = s->flags & ST_SLIDE ? cw + 1 : s->gate <= 8 ? clamp(s->gate * (cw - 2) / 8, 2, cw - 2) : (s->gate - 7) * cw - 2;
        if (x + w > 232)
            w = 232 - x;
        for (k = 0; k < 4; k++) {
            int y;
            if (!s->note[k])
                continue;
            y = 11 + (hi - s->note[k]) * (82 - h) / (span - 1);
            if (r > 1) {
                for (q = 0; q < r; q++)
                    cv_rect(x + q * (cw - 2) / r, y, (cw - 2) / r - 1, h, c);
            } else {
                cv_rect(x, y, w, h, c);
                if (s->prob < 100 && h > 2 && w > 4)      /* a chance: hollow */
                    cv_rect(x + 1, y + 1, w - 2, h - 2, K_BG);
            }
        }
    }
    if (!any) {
        ctext(120, 36, &FONT_B, "EMPTY PATTERN", K_LABEL);
        ctext(120, 56, &FONT_XS, "KNOB 2 ADDS A NOTE, OR PRESS REC", K_LABEL);
    }
}

static void pic_trig(void)               /* the white keys are the steps */
{
    const pat_t *p = sp();
    int bar = view_bar(), i, st = seq_step();
    char t[20];
    bars(2, bar);
    for (i = 0; i < 16; i++) {
        int n = bar * 16 + i, x = 8 + (i & 7) * 28, y = 12 + (i >> 3) * 28, on = n < p->len && p->s[n].flags & ST_ON;
        cv_rect(x, y, 24, 24, n >= p->len ? RGB(8, 12, 16) : on ? (p->s[n].vel >= 108 ? K_LABEL : K_STEEL) : K_DEEP);
        if (n == st)
            cv_rect(x, y, 24, 24, on ? K_LAMP : K_LAMP2);
        if (n == sq.hold) {
            cv_rect(x, y, 24, 2, K_TEXT);
            cv_rect(x, y + 22, 24, 2, K_TEXT);
        }
    }
    if (sq.hold >= 0) {
        scopy(t, "STEP ", 20);
        itoa10(sq.hold + 1, t + 5);
        cv_text(8, 74, &FONT_B, t, K_LAMP);
        rtext(232, 77, &FONT_XS, "THE KNOBS CHANGE THIS STEP", K_LABEL);
    } else {
        cv_text(8, 77, &FONT_XS, "WHITE KEYS: STEPS     BLACK 1-4: BARS", K_LABEL);
    }
}

static void pic_pats(void)
{
    int i, k;
    char t[8];
    for (i = 0; i < NPAT; i++) {
        int x = 8 + (i & 7) * 28, y = 6 + (i >> 3) * 30, full = 0, on = i == seq_cur();
        for (k = 0; k < seq_pats[i].len && !full; k++)
            full = seq_pats[i].s[k].flags & ST_ON;
        cv_rect(x, y, 25, 26, on ? K_LAMP : i == seq_cued() ? K_LAMP2 : full ? K_LINE : K_DEEP);
        itoa10(i + 1, t);
        ctext(x + 12, y + 5, &FONT_B, t, on ? K_BG : full ? K_TEXT : K_LABEL);
        if (sq.dirty >> i & 1u)
            cv_rect(x + 19, y + 3, 3, 3, on ? K_BG : K_LAMP);
    }
    cv_text(8, 74, &FONT_XS, sq.dirty ? "SAVE KEEPS WHAT CHANGED" : "ALL SAVED", K_LABEL);
    if (seq_cued() >= 0)
        rtext(232, 74, &FONT_XS, "CHANGES AT THE END", K_LAMP);
}

static void pic_scale(void)              /* an octave, the scale's notes lit */
{
    static const uint8_t WH[7] = {0, 2, 4, 5, 7, 9, 11}, BL[5] = {1, 3, 6, 8, 10}, BX[5] = {0, 1, 3, 4, 5};
    const pat_t *p = sp();
    int i;
    for (i = 0; i < 7; i++) {
        int on = seq_quant(p, 60 + WH[i]) == 60 + WH[i];
        cv_rect(50 + i * 20, 8, 18, 60, WH[i] == p->root ? K_LAMP : on ? K_LABEL : K_DEEP);
    }
    for (i = 0; i < 5; i++) {
        int on = seq_quant(p, 60 + BL[i]) == 60 + BL[i];
        cv_rect(61 + BX[i] * 20, 6, 16, 36, K_BG);
        cv_rect(63 + BX[i] * 20, 8, 12, 32, BL[i] == p->root ? K_LAMP : on ? K_STEEL : K_LINE);
    }
    ctext(120, 77, &FONT_XS, two.on ? "THE KEYS PLAY THEIR OWN SOUND" : p->keys == SK_TRANS ? "WHILE IT PLAYS THE KEYS TRANSPOSE IT" : "WHILE IT PLAYS THE KEYS PLAY OVER IT", K_LABEL);
}

static void pic_lane(void)
{
    const pat_t *p = sp();
    int bar = view_bar(), i, id = p->lane_id[sq.lane], st = seq_step();
    bars(2, bar);
    if (id >= NP) {
        ctext(120, 34, &FONT_B, "FREE LANE", K_LABEL);
        ctext(120, 54, &FONT_XS, "WITH PLAY AND REC ON, TURN ANY KNOB", K_LABEL);
        return;
    }
    cv_text(8, 9, &FONT_XS, PARAM[id].label, K_LAMP);
    for (i = 0; i < 16; i++) {
        int n = bar * 16 + i, x = 8 + i * 14, v = p->lane[sq.lane][n], h;
        if (n >= p->len)
            break;
        cv_rect(x, 26, 13, 66, n == seq_cursor ? K_LINE : K_DEEP);
        if (v != LN_NONE) {
            h = 2 + (v - PARAM[id].lo) * 62 / (PARAM[id].hi - PARAM[id].lo);
            cv_rect(x + 1, 92 - h, 11, h, n == st ? K_LAMP : K_STEEL);
        }
    }
}

static void pic_tool(void)
{
    static const char *const SAYS[NTOOL] = {"A NEW LINE IN THE SCALE", "EVERY STEP EMPTY", "REMEMBER THIS PATTERN", "THE COPIED PATTERN HERE", "TWICE AS LONG, REPEATED",
                                            "ONE STEP EARLIER", "ONE STEP LATER", "EVERY NOTE A STEP HIGHER", "EVERY NOTE A STEP LOWER", "BACK TO FRONT", "KNOB MOVEMENTS REMOVED", "BEFORE THE LAST TAKE OR TOOL"};
    ctext(120, 14, &FONT_M, N_TOOL[sq.tool], K_TEXT);
    ctext(120, 46, &FONT_XS, SAYS[sq.tool], K_LABEL);
    ctext(120, 72, &FONT_B, "PRESS SAVE TO DO IT", K_LAMP);
}

static void pic_ask(void)                /* HOME + OCT-, pressed once */
{
    char t[40] = "";
    int n = seq_used(sq.ask == 2);
    scopy(t, sq.ask == 1 ? "EMPTY PATTERN " : "NOTES BACK IN ", 24);
    itoa10(seq_cur() + 1, t + 14);
    scat(t, "?");
    ctext(120, 4, &FONT_M, t, K_TEXT);
    t[0] = 0;
    itoa10(n, t);
    scat(t, n == 1 ? " STEP WITH NOTES" : " STEPS WITH NOTES");
    ctext(120, 34, &FONT_XS, t, K_LABEL);
    cv_rect(8, 53, 224, 20, K_LAMP);
    ctext(120, 55, &FONT_XS, "YES: PRESS OCT- AGAIN", K_BG);
    ctext(120, 79, &FONT_XS, "NO: LET GO OF HOME", K_TEXT);
}

#define BAND_H (ui.page ? 96 : 88)       /* the picture's place: HOME's is lower */
#define BAND_Y (ui.page ? 53 : 79)
static void pic_metro(void)              /* HOME + OCT+: the metronome's three settings */
{
    static const char *const W[3][2] = {{"OFF", "SILENT"}, {"IN REC", "WHILE YOU RECORD"}, {"ALWAYS", "WHENEVER PLAY IS ON"}};
    int i;
    cv_begin(240, BAND_H, K_BG);
    ctext(120, 2, &FONT_XS, "METRONOME", K_LABEL);
    for (i = 0; i < 3; i++) {
        int on = i == seq_click;
        cv_rect(8 + i * 76, 20, 72, 22, on ? K_LAMP : K_DEEP);
        ctext(44 + i * 76, 23, &FONT_B, W[i][0], on ? K_BG : K_LABEL);
    }
    ctext(120, 47, &FONT_XS, W[seq_click][1], K_TEXT);
    ctext(120, 67, &FONT_XS, "FROM THE SPEAKER AND THE PHONES, NOT USB", K_LABEL);
    cv_blit(0, BAND_Y);
}

static void pic_shift(void)              /* HOME held: what it does with the others */
{
    static const char *const R[10][2] = {{"SEL", "SOUND 2"}, {"PLAY", "OPEN FILTER"}, {"REC", "ECHO + HALL"}, {"SEQ", "LATCH"}, {"ARP", "TAP TEMPO"}, {"SAVE", "NEW PATCH"},
                                        {"EDIT", "EDIT / ORIG."}, {"GLO", "RANDOM"}, {"OCT+", "METRONOME"}, {"OCT-", "EMPTY SEQ"}};
    int i;
    cv_begin(240, BAND_H, K_BG);
    for (i = 0; i < 10; i++) {
        int x = 8 + i / 5 * 116, y = i % 5 * 18;
        cv_rect(x, y, 34, 16, K_DEEP);
        ctext(x + 17, y + 1, &FONT_XS, R[i][0], K_LAMP);
        cv_text(x + 40, y + 1, &FONT_XS, R[i][1], K_TEXT);
    }
    cv_blit(0, BAND_Y);
}

static void pic_two(void)                /* who plays what, and how loud */
{
    float q = (float)two.bal * (1.0f / 16.0f), g[2] = {q > 0.0f ? 1.0f - q : 1.0f, q < 0.0f ? 1.0f + q : 1.0f};
    int i;
    for (i = 0; i < 2; i++) {
        int y = 4 + 46 * i;
        cv_text(8, y, &FONT_XS, i ? "THE SEQUENCER" : "THE KEYS", K_LABEL);
        if (i && two.on && two.loose)
            rtext(232, y, &FONT_XS, "NOT SAVED YET", K_LAMP);
        cv_text(8, y + 13, &FONT_M, !i ? edit.name : two.on || two.at >= 0 ? two.name : edit.name, i && !two.on ? K_STEEL : K_TEXT);
        if (two.on) {
            cv_rect(176, y + 24, 56, 4, K_LINE);
            cv_rect(176, y + 24, (int)(56.0f * g[i]), 4, i ? K_LAMP : K_STEEL);
        }
    }
    if (!two.on)
        rtext(232, 50, &FONT_XS, "OFF: IT PLAYS THE KEYS' SOUND", K_LABEL);
}

static void pic_tune(void)               /* the three oscillators on a ruler of ten octaves; white: the keys do not move it */
{
    int o, k;
    for (k = 0; k <= 10; k++)
        cv_rect(20 + k * 20, 6, 1, 80, k == 5 ? K_LABEL : K_LINE);
    for (o = 0; o < 3; o++) {
        int y = 12 + o * 26, x = 120 + tune_get(o) / 60, r = eng_get(P_O1RNG + o * OSZ), a = x < 120 ? x : 120, b = x < 120 ? 120 : x;
        char t[4] = "";
        itoa10(o + 1, t);
        cv_text(4, y + 1, &FONT_B, t, eng_get(P_LV1 + o) ? K_TEXT : K_STEEL);
        cv_rect(a, y + 8, b - a + 1, 2, K_STEEL);
        cv_rect(x - 3, y, 7, 18, r >= RNG_FREE ? K_TEXT : K_LAMP);
        rtext(238, y + 4, &FONT_XS, PARAM[P_O1RNG].names[r], K_LABEL);
    }
}

static void pic_chord(void)              /* two octaves: what a C plays */
{
    static const uint8_t WH[7] = {0, 2, 4, 5, 7, 9, 11}, BL[5] = {1, 3, 6, 8, 10}, BX[5] = {0, 1, 3, 4, 5};
    int n[4], k = eng_chord(60, n), i, j;
    uint32_t on = 0;
    for (i = 0; i < k; i++)
        if (n[i] >= 60 && n[i] < 88)
            on |= 1u << (n[i] - 60);
    for (i = 0; i < 14; i++)
        cv_rect(8 + i * 16, 8, 15, 60, on >> (i / 7 * 12 + WH[i % 7]) & 1u ? K_LAMP : K_LINE);
    for (j = 0; j < 2; j++)
        for (i = 0; i < 5; i++) {
            cv_rect(16 + (j * 7 + BX[i]) * 16, 6, 14, 36, K_BG);
            cv_rect(18 + (j * 7 + BX[i]) * 16, 8, 10, 32, on >> (j * 12 + BL[i]) & 1u ? K_LAMP : K_DEEP);
        }
    ctext(120, 77, &FONT_XS, eng_global()->chord == CH_MINE ? "HOLD KEYS WHILE CHOOSING MINE" : eng_global()->chord ? "ONE KEY PLAYS THIS, FROM ITS NOTE" : "ONE KEY, ONE NOTE", K_LABEL);
}
