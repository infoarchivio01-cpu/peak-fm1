/* PEAK: what the screen says in plain words (part of app.c): a line for every control, the map of the sections, the steps of a new patch */
static const char *const H_OSC[OSZ] = {"THE OCTAVE. FREE, SLOW: NOT FROM THE KEYS", "THE PITCH, IN SEMITONES", "THE PITCH, IN CENTS", "THE KIND OF WAVE",
                                       "WHICH WAVETABLE, WITH WAVE ON MORE", "MOD ENVELOPE 2 BENDS THE PITCH", "LFO 2 BENDS THE PITCH: VIBRATO", "THE TONE OF THE WAVE",
                                       "MOD ENVELOPE 1 MOVES THE TONE", "LFO 1 MOVES THE TONE", "HARD, METALLIC EDGES", "COPIES OF THE SAW: THICKER", "HOW FAR APART THE COPIES ARE"};
static const char *const H_ENV[] = {"HOW SLOWLY A NOTE STARTS", "HOW LONG IT STAYS AT THE TOP", "HOW SLOWLY IT FALLS TO SUSTAIN", "THE LEVEL WHILE THE KEY IS DOWN",
                                    "HOW SLOWLY IT FADES WHEN YOU LET GO", "HARDER KEYS GIVE MORE", "STARTS OVER AND OVER"};
static const char *const H_LFO[] = {"THE SHAPE OF THE MOVEMENT", "SLOW, FAST, OR IN TIME WITH THE TEMPO", "HOW FAST IT MOVES", "HOW LONG BEFORE YOU HEAR IT",
                                    "WHETHER IT COMES IN OR GOES OUT", "ROUNDS ITS CORNERS", "STARTS AGAIN WITH EVERY NOTE", "THE SAME FOR ALL THE NOTES"};
static const char *const H_LFOG[] = {"THE SHAPE OF THE MOVEMENT", "HOW FAST IT MOVES", "IN TIME WITH THE TEMPO"};
static const char *const H_SLOT[] = {"WHAT DOES THE MOVING", "A SECOND ONE, TO CONTROL THE FIRST", "WHAT IS MOVED", "HOW MUCH, UP OR DOWN"};
static const char *const H_P[NP] = {
    [P_DIV] = "EVERY VOICE A LITTLE DIFFERENT", [P_DRF] = "THE PITCH WANDERS, LIKE OLD SYNTHS", [P_NLP] = "HOW BRIGHT THE NOISE IS", [P_KSY] = "EVERY NOTE STARTS THE SAME",
    [P_LV1] = "HOW LOUD OSCILLATOR 1 IS", [P_LV2] = "HOW LOUD OSCILLATOR 2 IS", [P_LV3] = "HOW LOUD OSCILLATOR 3 IS", [P_LVR] = "OSCILLATORS 1 AND 2 CLASH: BELLS",
    [P_LVN] = "NOISE: WIND, SURF, HATS", [P_VCA] = "THE LEVEL INTO THE EFFECTS", [P_LVL] = "HOW LOUD THE PATCH IS",
    [P_FSH] = "KEEPS THE LOWS, MIDDLE OR HIGHS", [P_FSL] = "HOW SHARPLY IT CUTS", [P_FRQ] = "WHERE IT CUTS: DARK TO BRIGHT", [P_RES] = "A PEAK WHERE IT CUTS: IT SINGS",
    [P_OVD] = "WARM DRIVE, BEFORE THE FILTER", [P_FEA] = "THE AMP ENVELOPE OPENS IT", [P_FE1] = "MOD ENVELOPE 1 OPENS IT", [P_FL1] = "LFO 1 OPENS AND CLOSES IT",
    [P_FO3] = "OSCILLATOR 3 SHAKES IT", [P_KEY] = "HIGH NOTES OPEN IT MORE", [P_FPD] = "ROUGH DRIVE, AFTER THE FILTER", [P_FDV] = "EVERY VOICE CUTS ELSEWHERE",
    [P_GLT] = "HOW SLOWLY NOTES SLIDE", [P_GLO] = "NOTES SLIDE INTO EACH OTHER", [P_PRE] = "EVERY NOTE STARTS THIS FAR OFF",
    [P_UNI] = "VOICES ON ONE KEY: BIG, FEWER NOTES", [P_UDT] = "HOW FAR APART THEY ARE TUNED", [P_USP] = "VOICES LEFT AND RIGHT", [P_VMD] = "MANY NOTES, OR ONE AT A TIME",
    [P_ART] = "THE ORDER OF THE NOTES", [P_ARH] = "WHICH STEPS PLAY", [P_ARC] = "HOW MANY OCTAVES IT CLIMBS", [P_ARG] = "HOW LONG EACH NOTE LASTS",
    [P_ARW] = "EVERY SECOND NOTE LATE: GROOVE", [P_ARR] = "HOW FAST, IN TIME WITH THE TEMPO", [P_ARK] = "A NEW CHORD STARTS IT AGAIN",
    [P_DIS] = "GRIT", [P_CHL] = "WIDE AND SOFT", [P_CHT] = "WHICH CHORUS", [P_CHR] = "HOW FAST IT TURNS", [P_CHD] = "HOW FAR IT TURNS", [P_CHF] = "SHARPER, LIKE A FLANGER",
    [P_DLL] = "HOW LOUD THE ECHO IS", [P_DLT] = "TIME BETWEEN ECHOES", [P_DLS] = "ECHO IN TIME WITH THE TEMPO", [P_DLY] = "TIME BETWEEN ECHOES, IN BEATS",
    [P_DLF] = "HOW MANY ECHOES", [P_DLP] = "HOW BRIGHT THE ECHOES ARE", [P_DLH] = "TAKES THE LOWS OUT OF THE ECHOES", [P_DLQ] = "LEFT AND RIGHT AT DIFFERENT TIMES",
    [P_DLW] = "HOW SMOOTHLY THE TIME CHANGES", [P_DWD] = "HOW WIDE THE ECHOES ARE", [P_RVL] = "HOW MUCH ROOM AROUND IT", [P_RVT] = "HOW LONG THE ROOM RINGS",
    [P_RVS] = "HOW BIG THE ROOM IS", [P_RPD] = "A GAP BEFORE THE ROOM ANSWERS", [P_RLP] = "HOW BRIGHT THE ROOM IS", [P_RHP] = "TAKES THE LOWS OUT OF THE ROOM",
    [P_RMD] = "MOVEMENT IN THE ROOM", [P_RMR] = "HOW FAST THAT MOVES", [P_SHM] = "AN OCTAVE ABOVE, GLOWING", [P_FXR] = "EFFECTS TOGETHER, OR IN A ROW",
    [P_MTB] = "THE TONE OF ALL THE WAVES", [P_MMO] = "RIGHT: IT SWAYS. LEFT: IT IS STILL", [P_MSP] = "ECHO AND ROOM", [P_MSO] = "SOFTER START, LONGER FADE",
};
static const char *const H_G[NGLOB] = {"BEATS A MINUTE", "ITS OWN, OR THE ONE THAT COMES IN", "THE WHOLE SYNTH, IN CENTS", "THE MIDI CHANNEL IT HEARS", "HOW HARD YOU HAVE TO PLAY",
                                  "FULL: RECORDS THE SAME AT ANY VOLUME", "WHAT IT SENDS TO THE COMPUTER"};
static const char *const H_Q[] = {"THE STEP YOU ARE CHANGING", "ITS NOTE. ON AN EMPTY STEP, ADDS ONE", "HOW LONG IT LASTS. OFF: SILENT", "HOW HARD IT IS PLAYED", "HOW OFTEN IT PLAYS",
                                  "HOW MANY TIMES INSIDE THE STEP", "SLIDES INTO THE NEXT STEP", "WHICH OF YOUR 16", "HOW MANY STEPS IT HAS", "HOW LONG A STEP IS", "WHICH WAY IT RUNS",
                                  "EVERY SECOND STEP LATE: GROOVE", "HIGHER OR LOWER, IN SEMITONES", "THE FIRST NOTE OF THE SCALE", "ALL NOTES MOVE INTO IT", "HOW OFTEN IT SURPRISES YOU",
                                  "KEYS PLAY OVER IT, OR MOVE IT", "THE PATTERN THAT COMES NEXT", "HOW OFTEN IT PLAYS BEFORE THAT", "WHICH RECORDED KNOB", "WHERE THAT KNOB IS HERE",
                                  "CHOOSE ONE, THEN PRESS SAVE", "THE METRONOME", "GLIDES FROM STEP TO STEP", "WHAT ONE KEY PLAYS", "THE LOWEST NOTES GO UP", "SPREADS IT OUT",
                                  "A SOUND OF ITS OWN FOR THE SEQUENCER", "THE KIND OF SOUND", "WHICH ONE THE SEQUENCER PLAYS", "LEFT: THE KEYS. RIGHT: THE SEQUENCER",
                                  "PITCH WITHOUT STEPS. TURN SLOWLY: FINE", "PITCH WITHOUT STEPS. TURN SLOWLY: FINE", "PITCH WITHOUT STEPS. TURN SLOWLY: FINE", "MOVES ALL THREE TOGETHER"};
static const char *help_of(int id)
{
    const char *h = 0;
    if (id == G_NONE)
        return "";
    if (id >= QS_STEP)
        return H_Q[id - QS_STEP];
    if (id >= G_BPM)
        return H_G[id - G_BPM];
    if (id < P_O1RNG + 3 * OSZ)
        h = H_OSC[(id - P_O1RNG) % OSZ];
    else if (id >= P_EAA && id < P_L1TYP)
        h = H_ENV[(id - P_EAA) % (P_E1A - P_EAA)];
    else if (id >= P_L1TYP && id < P_L3TYP)
        h = H_LFO[(id - P_L1TYP) % LSZ];
    else if (id >= P_L3TYP && id <= P_L4SYN)
        h = H_LFOG[(id - P_L3TYP) % (P_L4TYP - P_L3TYP)];
    else if (id >= P_M1A)
        h = H_SLOT[(id - P_M1A) & 3];
    else
        h = H_P[id];
    return h ? h : "";
}

static const char *idle_of(int id)       /* why a control changes nothing now, 0 if it does */
{
    return (id == P_UDT && !eng_get(P_UNI)) ? "NOTHING YET: UNISON IS 1" :
           (id == P_GLT || id == P_PRE) && !eng_get(P_GLO) ? "NOTHING YET: TURN GLIDE ON" :
           (id == QC_INV || id == QC_OPEN) && !eng_global()->chord ? "NOTHING YET: CHOOSE A CHORD" :
           id == QP_KEYS && two.on ? "THE KEYS HAVE THEIR OWN SOUND NOW" :
           id == QW_BAL && !two.on ? "NOTHING YET: TURN SOUND 2 ON" :
           id == G_BPM && eng_following() ? "THE TEMPO COMES IN BY MIDI CLOCK" : 0;
}

/* the sections in the order the sound goes through them, by their buttons */
static const struct { uint8_t btn; const char *name, *says; } SEC[] = {
    {B_SEL, "SEL", "THE WAVES: WHERE IT STARTS"}, {B_EDIT, "EDIT", "THE FILTER AND THE MIX"}, {B_ENV, "ENV", "HOW IT STARTS AND FADES"}, {B_LFO, "LFO", "WHAT MOVES BY ITSELF"},
    {B_FX, "FX", "ECHO, ROOM, COLOUR"}, {B_ARP, "ARP", "PLAYS CHORDS NOTE BY NOTE"}, {B_SEQ, "SEQ", "YOUR OWN SEQUENCES"}, {B_GLO, "GLO", "VOICES, CHORDS, SETTINGS"}};
#define NSEC ((int)(sizeof SEC / sizeof SEC[0]))
static void draw_map(void)               /* the band over the picture: where you are */
{
    int i;
    cv_begin(240, 19, K_BG);
    for (i = 0; i < NSEC; i++) {
        int on = SEC[i].btn == PAGE[ui.page].btn, x = 8 + i * 224 / NSEC;
        if (on)
            cv_rect(x, 0, 27, 15, K_LAMP);
        ctext(x + 13, 0, &FONT_XS, SEC[i].name, on ? K_BG : K_STEEL);
    }
    cv_blit(0, 34);
}
/* what the buttons do here and now, where it is not what they always do; two lines of it take turns on SEQUENCE */
static const char *hint(const page_t *p, const char **right)
{
    if (sq.ask) {
        *right = "";
        return "";
    }
    if (ui.btn >> B_HOME & 1u && !ui.home_used && ui.page) {
        *right = "";
        return "LET GO: THE HOME PAGE";
    }
    if (seq_recording()) {
        *right = seq_playing() ? "OCT+: UNDO IT ALL" : "OCT-: A STEP BACK";
        return seq_playing() ? "HOLD OCT-: ERASE" : "OCT+: LEAVE A REST";
    }
    switch (p->gx) {
    case GX_ROLL:                        /* three lines in turn; the one for the step in hand first, whenever it changes */
        switch ((plat_ms() - sq.hint_t) / 3000u % 3u) {
        case 0:
            if (sq.ncut && cuts[sq.ncut - 1].pat == seq_cur())
                *right = "OCT+: PUT IT BACK";
            if (ss()->flags & ST_ON && ss()->note[0])
                return "OCT-: REMOVE THIS NOTE";
            if (sq.ncut && cuts[sq.ncut - 1].pat == seq_cur())
                return "KNOB 1: ANOTHER STEP";
            break;
        case 1:
            if (seq_used(0))
                return "HOME + OCT-: EMPTY IT ALL";
            break;
        default:;
        }
        break;
    case GX_TOOL: return sq.dirty ? "TO KEEP IT: SAVE ON ANOTHER PAGE" : "HERE, SAVE RUNS THE TOOL";
    case GX_TWO: *right = ""; return two.on ? "HOME + SEL: ONE SOUND AGAIN" : "HOME + SEL: GIVE IT THE SOUND YOU HEAR";
    case GX_ARP: return eng_get(P_ARO) ? "PRESS ARP: OFF" : "PRESS ARP: ON";
    default:;
    }
    if (p->btn == B_SEQ && sq.dirty)
        return "PRESS SAVE TO KEEP IT";
    return p->gx == GX_ROLL ? "REC: PLAY YOUR OWN NOTES" : p->gx == GX_TRIG ? "HOLD A STEP, TURN A KNOB" : 0;
}
static uint32_t hint_state(void)         /* changes when the line has to be drawn again */
{
    const page_t *p = &PAGE[ui.page];
    return (uint32_t)seq_recording() | (uint32_t)seq_playing() << 1 | (uint32_t)(sq.dirty != 0) << 2 | (uint32_t)eng_get(P_ARO) << 3 |
           (p->gx == GX_ROLL ? (plat_ms() - sq.hint_t) / 3000u % 3u : 0u) << 4 | (uint32_t)sq.ask << 6 | (uint32_t)(ui.btn >> B_HOME & 1u && !ui.home_used) << 8 | (uint32_t)sq.ncut << 9;
}
static void draw_help(void)              /* the band under it: what the knob in hand does, or what the section is for */
{
    const page_t *p = &PAGE[ui.page];
    int i;
    cv_begin(240, 19, K_BG);
    if (p->gx == GX_SAVE) {
        cv_text(8, 1, &FONT_XS, "PRESETS: ANOTHER PLACE", K_LABEL);
        rtext(232, 1, &FONT_XS, "HOME: CANCEL", K_LABEL);
    } else if (ui.touched >= 0 && !(p->gx == GX_ROLL && card_id(ui.touched) == QS_STEP) && !sq.ask) {
        const char *w = idle_of(card_id(ui.touched));
        cv_text(8, 1, &FONT_XS, w ? w : help_of(card_id(ui.touched)), w ? K_LAMP : K_TEXT);
    } else {
        const char *right = sq.ask || (p->gx == GX_TOOL && sq.dirty) ? "" : "SELECT: MORE", *h = hint(p, &right);
        for (i = 0; i < NSEC && SEC[i].btn != p->btn; i++)
            ;
        if (h || i < NSEC)
            cv_text(8, 1, &FONT_XS, h ? h : SEC[i].says, h && (seq_recording() || (p->btn == B_SEQ && sq.dirty)) ? K_LAMP : K_LABEL);
        rtext(232, 1, &FONT_XS, right, seq_recording() ? K_LAMP : K_STEEL);
    }
    cv_blit(0, 149);
}
static void pic_guide(void)              /* a new patch: what to press, in order */
{
    static const char *const R[6][2] = {{"SEL", "THE WAVES"}, {"EDIT", "THE FILTER"}, {"ENV", "START, FADE"}, {"LFO", "MOVEMENT"}, {"FX", "ECHO, ROOM"}, {"SAVE", "KEEP IT"}};
    int i;
    char t[4];
    cv_begin(240, 88, K_BG);
    cv_text(8, 0, &FONT_XS, "PLAY A KEY, THEN GO THROUGH THESE:", K_LABEL);
    for (i = 0; i < 6; i++) {
        int x = 8 + i / 3 * 116, y = 21 + i % 3 * 21;
        itoa10(i + 1, t);
        cv_text(x, y + 1, &FONT_XS, t, K_LABEL);
        cv_rect(x + 10, y, 32, 16, i == 5 ? K_LAMP : K_DEEP);
        ctext(x + 26, y + 1, &FONT_XS, R[i][0], i == 5 ? K_BG : K_LAMP);
        cv_text(x + 47, y + 1, &FONT_XS, R[i][1], K_TEXT);
    }
    cv_blit(0, 79);
}
static void pic_save(void)               /* the place, the name, and what SAVE will do */
{
    char t[40];
    const patch_t *u = user_at(preset_count() + ui.save_slot);
    int i, x, there = u->name[0] != 0;
    scopy(t, "USER ", 24);
    itoa10(ui.save_slot + 1, t + 5);
    x = cv_text(8, 0, &FONT_B, t, K_LAMP);
    cv_text(x + 10, 2, &FONT_XS, there ? u->name : "EMPTY PLACE", there ? K_TEXT : K_LABEL);
    for (i = 0, x = 10; i < NAME_LEN - 1; i++, x += 18) {
        char c[2] = {ui.save_name[i] ? ui.save_name[i] : ' ', 0};
        cv_rect(x, 57, 16, 2, i == ui.save_pos ? K_LAMP : K_LINE);
        ctext(x + 8, 27, &FONT_M, c, ui.save_del ? K_STEEL : i == ui.save_pos ? K_LAMP : K_TEXT);
    }
    scopy(t, ui.save_del ? there ? "SAVE ERASES " : "NOTHING TO ERASE HERE" : there ? "SAVE REPLACES " : "PRESS SAVE TO KEEP IT HERE", 40);
    if (there)
        scat(t, u->name);
    cv_rect(8, 70, 224, 20, ui.save_del || there ? K_LAMP2 : K_LAMP);
    ctext(120, 72, &FONT_XS, t, ui.save_del || there ? K_TEXT : K_BG);
}
