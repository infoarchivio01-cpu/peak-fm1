"""The real FM-1's panel, control by control: pressed from the Mac, checked in the firmware's own readout. panel.py [part...]"""
import sys, os; sys.path.insert(0, os.path.dirname(__file__)); from fm1 import *
d = Dev(); bad = []; count = 0
XR = [None]; WHERE = [""]
def st():
    o = _st()
    if XR[0] is not None and o["ldxr"] != XR[0]: print(f"  ** xrun {XR[0]} -> {o['ldxr']}, after: {WHERE[0]}; patch {o['atpt']} page {o['atpg']} voices {o['atvo']} load {o['ldpc']}", flush=True)
    XR[0] = o["ldxr"]; return o
def _st():
    """a line can be lost while the sequencer's notes go out by the same cable: asked again then, three times"""
    for _ in range(4):
        o = _st1()
        if all(k in o for k in ("atpg", "sqon", "paln", "mdar", "ldpc")): return o
        d.wait(.15)
    return o
def _st1():
    o = {"s": {}, "k": {}, "l": {}}
    for x in d.log():
        w = x.split()
        if not w: continue
        if w[0] in ("at", "sq", "pa", "md", "ld"): o.update({w[0] + w[i]: int(w[i + 1]) for i in range(1, len(w) - 1, 2)})
        elif re.fullmatch(r"k[1-4]", w[0]): o["k"][int(w[0][1])] = x[3:].split("=", 1)
        elif re.fullmatch(r"s\d+", w[0]): o["s"][int(w[0][1:])] = dict(n=[int(z) for z in w[1:5] if z != "0"], v=int(w[5][1:]), g=int(w[6][1:]), p=int(w[7][1:]), f=int(w[8][1:]))
        elif re.fullmatch(r"l\d", w[0]): o["l"][int(w[0][1])] = (int(w[2]), int(w[4]))
    return o
def ok(what, cond, got=""):
    global count; count += 1; WHERE[0] = what
    if not cond: bad.append(what); print("  FAIL", what, got, flush=True)
def goto(btn, title):
    d.tap("HOME"); d.wait(.05); d.tap(btn); d.wait(.08)
    for _ in range(27):
        w = d.where()
        if w[-1:] == [title]: return True
        d.turn("SELECT", 1)
    ok(f"page {title}", False, w); return False
def pc(i): d.out.send(mido.Message("control_change", control=32, value=i >> 7)); d.out.send(mido.Message("program_change", program=i & 127))
def loaded(i): pc(INIT); d.wait(.15); pc(i); d.wait(.25)      # by way of INIT: nothing of the last sound is left
INIT = 77

def pages(secs=("SEL", "EDIT", "ENV")):
    """every section's pages, and each knob of each page: up, then back where it was"""
    loaded(0); sec = {"SEL": 14, "EDIT": 5, "ENV": 6, "LFO": 26, "FX": 0, "GLO": 5, "SEQ": 7}; n = 0
    for b in secs:
        d.tap("HOME"); d.tap(b); d.wait(.1); seen = []
        for _ in range(28):
            s = st(); t = d.where()[-1]
            if s["atpg"] in seen: break
            seen.append(s["atpg"])
            for i, (lab, v) in s["k"].items():
                if lab in ("ALL", "TOOL") or (lab == "VALUE" and v == "--"): continue
                k = f"K{i}"; d.turn(k, 1); a = st()["k"].get(i, ["", ""])[1]; d.turn(k, -1); z = st()["k"].get(i, ["", ""])[1]
                if a == v: a = z; d.turn(k, 1); z = st()["k"][i][1]             # it stood at its top
                n += 1; ok(f"{t}: {lab} moves", a != v, (v, a)); ok(f"{t}: {lab} comes back", z == v or lab in ("NOTE", "LENGTH", "VALUE", "PATTERN", "STEPS"), (v, z))
            d.turn("SELECT", 1); d.wait(.06)
        print(f"{b}: {len(seen)} pages", flush=True)
    print(n, "knobs tried")
def pages3(): pages(("LFO",))
def pages2(): pages(("FX", "GLO", "SEQ"))
def presets():
    """PRESETS and SELECT on HOME, ALGORITHM, the octave, the name spoken"""
    loaded(0); d.tap("HOME"); d.wait(.1); a = st()["atpt"]; d.turn("PRESET", 1); d.wait(.3); ok("PRESETS up", st()["atpt"] == a + 1); d.turn("PRESET", -1); d.wait(.3); ok("PRESETS down", st()["atpt"] == a)
    cats = []
    for _ in range(18): cats.append(st()["atpt"]); d.turn("SELECT", 1); d.wait(.28)
    ok("SELECT goes through the 18 categories", len(set(cats)) == 18, cats); ok("and round again", st()["atpt"] == cats[0], st()["atpt"])
    d.turn("SELECT", -1); d.wait(.3); ok("SELECT back", st()["atpt"] == cats[-1]); loaded(0); d.tap("HOME")
    e = st()["ated"]; d.turn("ALGO", -3); ok("ALGORITHM edits", e == 0 and st()["ated"] == 1)
    d.press("HOME"); d.tap("EDIT"); d.release("HOME"); d.wait(.1); ok("HOME+EDIT: the original", st()["ated"] == 0); d.press("HOME"); d.tap("EDIT"); d.release("HOME"); d.wait(.1); ok("HOME+EDIT: the edit again", st()["ated"] == 1)
    d.turn("PRESET", 2); d.wait(.3); d.press("HOME"); d.tap("EDIT"); d.release("HOME"); d.wait(.2); x = st(); ok("an edit lost to PRESETS comes back", x["atpt"] == 0 and x["ated"] == 1, x["atpt"])
    d.press("HOME"); d.tap("GLO"); d.release("HOME"); d.wait(.2); d.down(7, 10); d.wait(.4); x = st(); ok("HOME+GLO: a random sound that sounds", x["ated"] == 1 and x["atvo"] >= 1, x["atvo"]); d.up()
    for b, w in (("OCT+", 3), ("OCT+", 4), ("OCT+", 4), ("OCT-", 3), ("OCT-", 2), ("OCT-", 1), ("OCT-", 0), ("OCT-", 0)): d.tap(b); ok(f"{b}", st()["atoc"] == w, st()["atoc"])
    d.press("OCT-"); d.press("OCT+"); d.release("OCT+"); d.release("OCT-"); ok("both octave buttons: 0", st()["atoc"] == 2, st()["atoc"])
    d.press("HOME")
    for _ in range(5): d.tap("ARP", .05); d.wait(.35)
    d.release("HOME"); b = st()["mdbp"]; ok("tap tempo", 95 < b < 135, b); print("tapped", b); goto("GLO", "CLOCK, TUNING")
    while st()["k"][1][1] != "120": d.turn("K1", 1 if int(st()["k"][1][1]) < 120 else -1, .05)
def loads():
    """how long each patch takes to load on the instrument, and a note right behind the program change"""
    T = []
    for i in list(range(0, 214, 7)) + [85, 26, 9]: pc(INIT); d.wait(.06); pc(i); d.wait(.3); x = st(); T.append((x["ldlt"], i)); ok(f"patch {i} there", x["atpt"] == i, x["atpt"])
    print("load ms: longest", sorted(T)[-4:], "median", sorted(T)[len(T) // 2])
    for i in (85, 26, 0, 100): pc(INIT); d.wait(.3); pc(i); d.out.send(mido.Message("note_on", note=60, velocity=100)); d.wait(.12); x = st(); ok(f"a note right behind program {i} sounds in it", x["atpt"] == i and x["atvo"] >= 1, (x["atpt"], x["atvo"])); d.out.send(mido.Message("note_off", note=60)); d.wait(.05)
def store():
    """a patch, a pattern and the settings written to the flash; then (store2, after a restart) all there; then as they were"""
    loaded(40); d.tap("HOME"); d.turn("ALGO", -5); d.tap("SAVE"); d.wait(.1); ok("the save page", d.where()[-1] == "SAVE PATCH", d.where()); d.turn("PRESET", 31, .03); d.turn("K2", 3); d.turn("K3", -4); d.tap("SAVE"); d.wait(.5); x = st(); ok("saved in USER 32", x["atpt"] == 270 and x["ated"] == 0, x["atpt"]); print("name:", d.where())
    goto("SEQ", "PATTERNS"); d.turn("K1", -15, .03); d.turn("K1", 15, .03); d.tap("REC"); d.down(3, 8); d.up(); d.down(12); d.up(); d.tap("REC"); ok("changed", st()["pady"] != 0); d.tap("SAVE"); d.wait(.5); ok("patterns saved", st()["pady"] == 0, st()["pady"])
    goto("GLO", "SETTINGS"); r = d.says(lambda: d.tap("SAVE"), .6); ok("settings saved", "SETTINGS SAVED" in r, r)
def store2():
    d.wait(.5); x = st(); ok("starts with USER 32", x["atpt"] == 270, x["atpt"]); d.tap("HOME"); print("name:", d.where()); goto("SEQ", "PATTERNS"); d.turn("K1", 15, .03); x = st(); ok("pattern 16 kept", {k: v["n"] for k, v in x["s"].items()} == {0: [56, 61], 1: [65]}, x["s"]); goto("GLO", "SETTINGS"); ok("the light kept", st()["k"][4][1] == "2" or st()["k"][4][1] != "3", st()["k"][4])
    # and back: the pattern empty, the place empty, the settings as from the factory
    goto("SEQ", "TOOLS, TEMPO"); d.turn("K1", 1); r = st()["k"][1]; ok("CLEAR", r[1] == "CLEAR", r); d.tap("SAVE"); goto("SEQ", "PATTERNS"); d.tap("SAVE"); d.wait(.5); ok("pattern 16 empty and saved", not st()["s"] and st()["pady"] == 0)
    d.tap("HOME"); d.tap("SAVE"); d.wait(.1); print(d.says(lambda: d.turn("K4", 1), .2)); r = d.says(lambda: d.tap("SAVE"), .6); ok("erased", "ERASE DONE" in r, r); d.wait(.2); ok("on the first patch", st()["atpt"] == 0, st()["atpt"]); goto("GLO", "SETTINGS"); d.turn("K4", 1); print("light", st()["k"][4]); r = d.says(lambda: d.tap("SAVE"), .6); ok("settings back", "SETTINGS SAVED" in r, r)
def store3():
    d.wait(.5); ok("starts with patch 1", st()["atpt"] == 0); goto("SEQ", "PATTERNS"); d.turn("K1", 15, .03); ok("pattern 16 is empty", not st()["s"]); loaded(270); d.tap("HOME"); ok("USER 32 is empty", d.where() == ["- EMPTY -"], d.where()); loaded(0)
def newpatch():
    """a patch from nothing, as a newcomer: HOME+SAVE, the six buttons in order, SAVE, SAVE; found again under USER; erased"""
    d.press("HOME"); d.tap("SAVE"); d.release("HOME"); d.wait(.2); x = st(); ok("HOME+SAVE: a new patch", d.where() == ["NEW PATCH"] and x["ated"] == 1 and x["atpt"] == 77, (d.where(), x["atpt"])); d.down(7); d.wait(.15); ok("it sounds", st()["atvo"] == 1); d.up()
    for b, title, k in (("SEL", "OSCILLATOR 1", "K2"), ("EDIT", "FILTER", "K1"), ("ENV", "AMP ENVELOPE", "K4"), ("LFO", "LFO 1", "K2"), ("FX", "EFFECTS", "K4")): d.tap(b); d.wait(.05); w = d.where(); ok(f"{b} opens {title}", w == [title], w); d.turn(k, 6)
    d.turn("ALGO", -12); d.tap("SAVE"); d.wait(.1); ok("SAVE opens its page", d.where() == ["SAVE PATCH"]); d.turn("K2", 2); d.tap("SAVE"); d.wait(.6); x = st(); ok("kept in USER 1", x["atpt"] == 175 and x["ated"] == 0, x["atpt"]); n = d.where(); loaded(5); d.tap("HOME"); d.turn("SELECT", -1); d.wait(.4); ok("SELECT goes round to USER", st()["atpt"] == 175, st()["atpt"]); ok("with its name", d.where() == n, (d.where(), n)); d.down(7); d.wait(.2); ok("and it sounds", st()["atvo"] == 1); d.up()
    d.tap("SAVE"); d.turn("K4", 1); r = d.says(lambda: d.tap("SAVE"), .6); ok("erased again", "ERASE DONE" in r, r)
def mistakes():
    """HOME + SAVE or HOME + GLO by mistake over work in hand: HOME + EDIT brings it back"""
    h = lambda *b: (d.press("HOME"), [d.tap(x) for x in b], d.release("HOME"), d.wait(.15)); loaded(4); d.tap("HOME"); d.turn("ALGO", -9); h("SAVE"); ok("a new patch took its place", st()["atpt"] == 77); h("EDIT"); x = st(); ok("the work is back", x["atpt"] == 4 and x["ated"] == 1, x["atpt"]); h("GLO", "GLO", "EDIT"); x = st(); ok("after two random sounds too", x["atpt"] == 4 and x["ated"] == 1, x["atpt"]); h("EDIT"); ok("then the original", st()["ated"] == 0); loaded(0)
def click():
    """the metronome: HOME + OCT+, its page, and recording with and without the count"""
    h = lambda: (d.press("HOME"), d.tap("OCT+"), d.release("HOME"), d.wait(.05)); a = st()["mdck"]; ok("IN REC at first", a == 1, a); h(); ok("HOME+OCT+: ALWAYS", st()["mdck"] == 2 and st()["atoc"] == 2); h(); ok("again: OFF", st()["mdck"] == 0); goto("SEQ", "TOOLS, TEMPO"); ok("OFF on its page", st()["k"][3] == ["CLICK", "OFF"], st()["k"])
    d.tap("REC"); d.tap("PLAY"); d.wait(.15); x = st(); ok("off: REC starts at once", x["sqst"] >= 0, x["sqst"]); d.tap("PLAY"); d.tap("REC"); h(); ok("on again", st()["mdck"] == 1); goto("SEQ", "TOOLS, TEMPO"); d.turn("K3", 1); ok("ALWAYS", st()["k"][3][1] == "ALWAYS"); h(); h(); ok("round to IN REC", st()["mdck"] == 1, st()["mdck"]); d.tap("REC"); d.tap("PLAY"); d.wait(.3); ok("on: the count first", st()["sqst"] == -1); d.tap("PLAY"); d.tap("REC")
def savelive():
    """patterns and a patch saved while the sequencer plays and the computer records: is there a hole in the sound?"""
    import subprocess, numpy as np
    loaded(116); goto("SEQ", "PATTERNS"); d.turn("K1", -15, .03); d.turn("K1", 1); rec = subprocess.Popen(["build/rec", "PEAK FM-1", "build/sv.f32", "12"], stdout=subprocess.PIPE, text=True); d.wait(1); x = st()["ldxr"]; d.tap("PLAY"); d.wait(2)
    for _ in range(3): goto("SEQ", "SEQUENCE"); d.turn("K4", 1); r = d.says(lambda: d.tap("SAVE"), .5); ok("saved while it plays", "PATTERNS SAVED" in r, r); d.wait(.5)
    d.turn("K4", -3); d.tap("SAVE"); d.wait(.6); y = st(); ok("no late audio while saving", y["ldxr"] == x, y["ldxr"] - x); d.tap("PLAY"); print(rec.communicate(timeout=30)[0].strip()); a = np.fromfile("build/sv.f32", np.float32).reshape(-1, 2)[:, 0]; b = np.abs(a[int(2.2 * 44100):int(7 * 44100)]); z = 0; m = 0
    for v in b: z = z + 1 if v < 1e-5 else 0; m = max(m, z)
    ok("no hole in the recording", m < 200, m); print("longest silence while saving: %.1f ms" % (m / 44.1))
def midi():
    """from a computer: notes, velocity, the pedal, the wheel, pressure, controllers, clock at three tempos, all notes off"""
    o = lambda *m: [d.out.send(x) for x in m]; M = mido.Message; loaded(4); d.tap("HOME")
    o(M("note_on", note=60, velocity=90)); d.wait(.1); ok("a note", st()["atvo"] == 1); o(M("note_on", note=60, velocity=0)); d.wait(.05); loaded(100)
    loaded(174 - 60); o(M("control_change", control=64, value=127), M("note_on", note=50, velocity=90), M("note_off", note=50)); d.wait(.3); ok("the pedal holds it", st()["atvo"] >= 1); o(M("control_change", control=64, value=0)); d.wait(.2)
    loaded(0); g = lambda: st()["k"]
    goto("EDIT", "FILTER"); o(M("control_change", control=79, value=100)); d.wait(.08); ok("CC 79 resonance", g()[1][1] == "100", g()[1]); o(M("control_change", control=80, value=50)); d.wait(.08); ok("CC 80 overdrive", g()[2][1] == "50", g()[2])
    goto("FX", "EFFECTS"); [o(M("control_change", control=c, value=v)) for c, v in ((104, 11), (105, 22), (108, 33), (112, 44))]; d.wait(.1); ok("CC 104 105 108 112 the effects", [g()[i][1] for i in (1, 2, 3, 4)] == ["11", "22", "33", "44"], g())
    o(M("pitchwheel", pitch=8191), M("control_change", control=1, value=127), M("aftertouch", value=100), M("pitchwheel", pitch=0), M("control_change", control=1, value=0), M("aftertouch", value=0))
    goto("GLO", "CLOCK, TUNING"); ok("CLOCK on TEMPO", st()["k"][2][1] == "TEMPO", st()["k"][2]); o(M("start"))
    for i in range(30): o(M("clock")); d.wait(.02)
    ok("Start leaves the sequencer alone", st()["sqon"] == 0); o(M("stop")); d.turn("K2", 1); ok("TEMPO+SEQ", st()["k"][2][1] == "TEMPO+SEQ"); d.wait(.7)
    for bpm in (90, 174, 125, 140, 60):
        o(M("start")); t = time.perf_counter()
        for i in range(int(bpm * 24 / 60 * 2.2)): o(M("clock")); d.wait(max(0, t + (i + 1) * 60 / bpm / 24 - time.perf_counter()))
        x = st(); ok(f"follows clock at {bpm}", abs(x["mdbp"] - bpm) <= 1 and x["sqon"] == 1, (x["mdbp"], x["sqon"])); o(M("stop")); d.wait(.08); ok("and stops", st()["sqon"] == 0)
    d.wait(.7); x = st(); ok("the clock gone, its tempo stays and TEMPO shows it", x["mdbp"] == 60 and abs(int(x["k"][1][1]) - 60) <= 1, (x["mdbp"], x["k"][1])); d.turn("K1", 5); x = st(); ok("and the knob answers at once", 64 <= x["mdbp"] <= 66, x["mdbp"]); d.turn("K2", -1); tempo(120)
    for k in range(48, 56): o(M("note_on", note=k, velocity=80))
    d.wait(.1); ok("eight notes", st()["atvo"] == 8); loaded(116); o(M("note_on", note=40, velocity=80), M("control_change", control=123, value=0)); d.wait(.6); ok("all notes off", st()["atvo"] == 0, st()["atvo"]); d.wait(.6)
def play():
    """keys, voices, latch, ANIMATE, the arpeggiator, chords"""
    loaded(0); d.tap("HOME")
    for n in (1, 4, 8): d.down(*range(0, 2 * n, 2)); d.wait(.15); v = st()["atvo"]; ok(f"{n} keys, {n} voices", v == n, v); d.up(); d.wait(.1); loaded(0)
    d.down(*range(0, 24, 2)); d.wait(.2); ok("12 keys: 8 voices", st()["atvo"] == 8, st()["atvo"]); d.up(); loaded(100)
    d.press("HOME"); d.tap("SEQ"); d.release("HOME"); d.down(5, 9); d.up(); d.wait(.6); x = st(); ok("LATCH holds", x["mdla"] == 1 and x["atvo"] >= 2, x["atvo"]); d.press("HOME"); d.tap("SEQ"); d.release("HOME"); d.wait(.1); ok("LATCH off", st()["mdla"] == 0)
    d.tap("ARP"); d.wait(.1); ok("ARP on", st()["mdar"] == 1); d.notes.clear(); d.down(4, 7, 11); d.wait(1); ok("ARP plays", st()["atvo"] >= 1); d.up(); d.tap("ARP"); d.wait(.1); ok("ARP off", st()["mdar"] == 0)
    loaded(0); goto("GLO", "CHORD"); d.turn("K1", 4); ok("CHORD minor", st()["k"][1][1] == "MINOR", st()["k"][1]); d.down(7); d.wait(.2); ok("one key, three voices", st()["atvo"] == 3, st()["atvo"]); d.up(); d.wait(.1)
    loaded(0); d.down(7, 11, 14, 17); d.wait(.05); d.turn("K1", 11); d.up(); loaded(0); ok("CHORD mine", st()["k"][1][1] == "MINE", st()["k"][1]); d.down(4); d.wait(.2); ok("MINE plays its four", st()["atvo"] == 4, st()["atvo"]); d.up(); d.turn("K1", -15); ok("CHORD off", st()["mdch"] == 0)
def tempo(b):
    goto("GLO", "CLOCK, TUNING")
    while int(st()["k"][1][1]) != b: d.turn("K1", 1 if int(st()["k"][1][1]) < b else -1, .05)
def seqrec():
    """REC: step by step, live after the count, erase, undo; STEP KEYS; pattern 16, left empty as it was"""
    tempo(120); loaded(0); goto("SEQ", "PATTERNS"); d.turn("K1", 15, .05); d.wait(.1); x = st(); ok("pattern 16", x["sqpa"] == 15, x["sqpa"]); ok("it is empty", not x["s"])
    d.tap("REC"); ok("REC, stopped", st()["sqrc"] == 1); d.down(7); d.down(10, 14); d.up(); d.tap("OCT+"); d.down(9); d.up(); x = st(); ok("a chord of three", x["s"].get(0, {}).get("n") == [60, 63, 67], x["s"]); ok("a rest", 1 not in x["s"]); ok("a note after it", x["s"].get(2, {}).get("n") == [62], x["s"]); ok("on step 4 now", x["sqcu"] == 3, x["sqcu"])
    d.tap("OCT-"); ok("OCT- goes back", st()["sqcu"] == 2); d.tap("REC"); ok("REC off", st()["sqrc"] == 0)
    goto("SEQ", "SEQUENCE"); d.turn("K1", -2); d.turn("K3", 2); d.turn("K4", 3); d.turn("K2", 1); x = st()["s"][0]; ok("the knobs change step 1", x["n"] == [61, 64, 68] and x["g"] == 8, x)
    d.tap("SEQ"); d.turn("K2", -5); d.turn("K3", 2); d.turn("K4", 1); x = st()["s"][0]; ok("chance, strikes, slide", x["p"] == 95 and x["f"] & 0x32 == 0x22, x)
    goto("SEQ", "STEP KEYS"); W = [0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26]
    for i in (4, 7, 12, 15): d.down(W[i]); d.up(W[i])
    x = st()["s"]; ok("white keys switch steps on", all(i in x for i in (4, 7, 12, 15)), sorted(x)); d.down(W[4]); d.up(W[4]); ok("and off", 4 not in st()["s"]); d.down(W[7]); d.turn("K1", 5); d.up(W[7]); x = st()["s"]; ok("held, the knob changes its note", 7 in x and x[7]["n"] != x[12]["n"], x.get(7))
    goto("SEQ", "TOOLS, TEMPO"); d.turn("K1", -12, .02); d.turn("K1", 1); d.tap("SAVE"); d.wait(.1); ok("CLEAR", not st()["s"]); d.turn("K1", 10); ok("UNDO chosen", st()["k"][1][1] == "UNDO", st()["k"][1]); d.tap("SAVE"); ok("UNDO", len(st()["s"]) == 5, len(st()["s"])); d.turn("K1", -10); d.tap("SAVE"); ok("CLEAR again", not st()["s"]); d.turn("K1", -1)
    # live: the count, then four notes on the beat
    d.tap("REC"); t = time.perf_counter(); d.tap("PLAY"); d.wait(.7); x = st(); ok("the count: no step yet", x["sqon"] == 1 and x["sqst"] == -1, x["sqst"])
    for i in range(4): d.wait(t + 2 + .5 * i - time.perf_counter()); d.down(7 + i); d.wait(.12); d.up(7 + i)
    d.wait(.35); x = st(); g = {k: v["n"] for k, v in x["s"].items()}; ok("four notes played on the beat, on steps 1 5 9 13", g == {0: [60], 4: [61], 8: [62], 12: [63]}, g)
    d.tap("SEL"); d.turn("ALGO", -6, .09); goto("SEQ", "MOVES"); ok("a knob's movement is recorded", len(st()["l"]) == 1, st()["l"]); d.press("OCT-"); d.wait(2.2); d.release("OCT-"); x = st(); ok("OCT- held empties it", not x["s"], x["s"]); d.tap("OCT+"); x = st(); ok("OCT+ undoes the take", not x["s"] and not x["l"], (x["s"], x["l"])); d.tap("OCT+"); d.tap("REC"); d.tap("PLAY"); d.wait(.1); x = st(); ok("stopped, REC off", x["sqon"] == 0 and x["sqrc"] == 0)
    goto("SEQ", "TOOLS, TEMPO"); d.turn("K1", 1); d.tap("SAVE"); d.turn("K1", 9); d.wait(.05); d.turn("K1", 0); d.turn("K1", -10); print("undo and clear done")
def tools():
    """TOOLS on pattern 1, each checked, and UNDO after it"""
    goto("SEQ", "PATTERNS"); d.turn("K1", -15, .05); d.wait(.05); F = st()["s"]; ok("pattern 1", st()["sqpa"] == 0 and len(F) > 8); goto("SEQ", "TOOLS, TEMPO"); names = []
    sh = lambda k: {(i + k) % 16: v for i, v in F.items()}
    want = {"DOUBLE": lambda x: x["paln"] == 32 and len(x["s"]) == 2 * len(F), "LEFT": lambda x: x["s"] == sh(-1), "RIGHT": lambda x: x["s"] == sh(1), "UP": lambda x: all(x["s"][i]["n"][0] == F[i]["n"][0] + 1 for i in F), "DOWN": lambda x: all(x["s"][i]["n"][0] == F[i]["n"][0] - 1 for i in F), "REVERSE": lambda x: x["s"] == {15 - i: v for i, v in F.items()}, "RANDOM": lambda x: x["s"] != F and x["s"], "CLEAR": lambda x: not x["s"], "COPY": lambda x: x["s"] == F, "PASTE": lambda x: x["s"] == F, "NO MOVES": lambda x: x["s"] == F}
    for i in range(11):
        nm = st()["k"][1][1]; names.append(nm); d.tap("SAVE"); d.wait(.05); x = st(); ok(f"tool {nm}", nm in want and want[nm](x), x["s"])
        if nm not in ("COPY",): d.turn("K1", 11 - i); d.tap("SAVE"); d.wait(.05); ok(f"UNDO after {nm}", st()["s"] == F and st()["paln"] == 16); d.turn("K1", i - 11)
        d.turn("K1", 1)
    d.turn("K1", -11); print("tools:", names)
def empty():
    """HOME + OCT-: asks, keeps, empties, brings back; live and while it plays; what a recorded knob had moved goes back. Nothing is saved"""
    def ask(): d.press("HOME"); return d.says(lambda: d.tap("OCT-"), .2)
    def again(): return d.says(lambda: d.tap("OCT-"), .2)
    def let(): r = d.says(lambda: d.release("HOME"), .2); return r
    goto("SEQ", "PATTERNS"); d.turn("K1", -15, .03); d.wait(.05); F = st()["s"]; oc = st()["atoc"]; ck = st()["mdck"]; ok("pattern 1 has notes", len(F) > 8, F)
    r = ask(); ok("asks", any("EMPTY IT?" in x for x in r), r); r = let(); ok("HOME let go: kept", any("NOTHING ERASED" in x for x in r) and st()["s"] == F, r)
    ok("no: back on the page it was asked on", d.where()[-1:] == ["PATTERNS"], d.where()); ok("the octave stays", st()["atoc"] == oc)
    ask(); r = again(); let(); x = st(); ok("emptied", any("EMPTIED" in y for y in r) and not x["s"] and x["pady"] & 1, (r, x["s"]))
    r = ask(); ok("asks to bring back", any("NOTES BACK?" in y for y in r), r); again(); let(); ok("back as they were", st()["s"] == F)
    ask(); d.tap("OCT+"); let(); d.press("HOME"); d.tap("OCT+"); d.tap("OCT+"); d.release("HOME"); goto("SEQ", "SEQUENCE"); ok("another button: no", st()["s"] == F and st()["mdck"] == ck, st()["mdck"])
    # a knob recorded live, then the pattern emptied while it plays
    goto("EDIT", "FILTER"); k0 = st()["k"][1][1]; d.tap("PLAY"); d.wait(.3); d.tap("REC"); d.turn("K1", 6, .12); d.wait(.4); k1 = st()["k"][1][1]; d.tap("REC"); d.wait(.2); goto("SEQ", "SEQUENCE"); x = st(); ok("a knob recorded", k1 != k0 and x["l"], (k0, k1, x["l"]))
    ask(); again(); let(); x = st(); ok("emptied while it plays", x["sqon"] == 1 and not x["s"] and not x["l"], x["l"]); goto("EDIT", "FILTER"); ok("the knob is back", st()["k"][1][1] == k0, (k0, st()["k"][1])); d.tap("PLAY")
    # HOME + OCT- while recording live does not erase the steps that pass
    goto("SEQ", "SEQUENCE"); ask(); again(); let(); n = len(st()["s"]); ok("notes back after that", n > 8, n); d.tap("PLAY"); d.wait(.2); d.tap("REC"); d.press("HOME"); d.press("OCT-"); d.wait(2.4); d.release("OCT-"); d.release("HOME"); d.wait(.1); m = len(st()["s"]); ok("live: none erased by HOME + OCT-", m == n, (n, m))
    d.press("OCT-"); d.wait(2.4); d.release("OCT-"); m = len(st()["s"]); ok("live: OCT- held alone erases", m < n, m); d.tap("OCT+"); d.wait(.1); ok("live: OCT+ undoes", len(st()["s"]) >= n, len(st()["s"])); d.tap("REC"); d.tap("PLAY"); d.wait(.2)
    ok("no late audio", st()["ldxr"] == 0, st()["ldxr"])
def step():
    """one note taken out of pattern 1 and put back; HOME with another button keeps the page; pressed nearly together too. Nothing is saved"""
    goto("SEQ", "PATTERNS"); d.turn("K1", -15, .03); goto("SEQ", "SEQUENCE"); d.turn("K1", -16, .02); F = st()["s"]; oc = st()["atoc"]; on = sorted(F)
    for i in on[1:4]:
        d.turn("K1", i - st()["sqcu"]); r = d.says(lambda: d.tap("OCT-"), .2); x = st(); ok(f"step {i + 1} out", set(x["s"]) == set(F) - {i} and any("REMOVED" in y for y in r), (r, sorted(x["s"]))); d.tap("OCT+"); d.wait(.05); ok(f"step {i + 1} back", st()["s"] == F)
    for i in on[1:4]: d.turn("K1", i - st()["sqcu"]); d.tap("OCT-")
    ok("three out", len(st()["s"]) == len(F) - 3); [d.tap("OCT+") for _ in range(3)]; ok("three back", st()["s"] == F); r = d.says(lambda: d.tap("OCT+"), .2); ok("nothing more to put back", any("NOTHING" in y for y in r) and st()["s"] == F, r); ok("the octave stays", st()["atoc"] == oc)
    d.turn("K1", -16, .06); d.wait(.03); v = [0]
    for i in on[1:4]: d.turn("K1", i - st()["sqcu"], .02); d.wait(.05); v.append(st()["atvo"])
    ok("the step in hand is heard", max(v) > 0, v)
    for sec, page in (("SEQ", "SEQUENCE"), ("EDIT", "FILTER"), ("FX", "DELAY"), ("GLO", "CHORD")):
        goto(sec, page); a = st(); d.press("HOME"); d.wait(.5); d.tap("OCT+"); b = st(); d.tap("OCT+"); d.tap("OCT+"); d.release("HOME"); d.wait(.1); ok(f"HOME + OCT+ stays on {page}", st()["atpg"] == a["atpg"] and b["mdck"] != a["mdck"] and st()["mdck"] == a["mdck"], (d.where(), a["mdck"], b["mdck"]))
        d.press("OCT+"); d.press("HOME"); d.release("HOME"); d.release("OCT+"); b = st(); ok(f"OCT+ just before HOME, on {page}", b["atpg"] == a["atpg"] and b["mdck"] != a["mdck"] and b["atoc"] == oc, (d.where(), b["mdck"], b["atoc"])); d.press("HOME"); d.tap("OCT+"); d.tap("OCT+"); d.release("HOME")
        d.b |= 1 << BTN.index("HOME") | 1 << BTN.index("OCT+"); d.btns(); d.wait(.1); d.b = 0; d.btns(); d.wait(.05); b = st(); ok(f"both in one instant, on {page}", b["atpg"] == a["atpg"] and b["mdck"] != a["mdck"] and b["atoc"] == oc, (d.where(), b["mdck"], b["atoc"])); d.press("HOME"); d.tap("OCT+"); d.tap("OCT+"); d.release("HOME")
        d.tap("HOME"); ok(f"HOME alone goes home from {page}", st()["atpg"] == 0)
    ok("no late audio", st()["ldxr"] == 0, st()["ldxr"])
def glo():
    """GLO and ARP under held keys, on the INIT patch: whatever is turned meanwhile, the notes end with the keys; and what the screen says. Nothing is saved"""
    def quiet(what): d.wait(.9); v = st()["atvo"]; ok(what + ": silent after it", v == 0, v)
    loaded(INIT); goto("GLO", "VOICE"); d.turn("K1", -4); d.turn("K1", 3)
    d.down(12); d.wait(.1); d.tap("ARP"); d.wait(.4); d.up(); quiet("ARP on under a key"); d.tap("ARP"); quiet("ARP off again")
    d.tap("ARP"); d.down(7, 11); d.wait(.4); d.tap("ARP"); d.wait(.2); d.up(); quiet("ARP off under two keys"); d.tap("ARP"); quiet("ARP on with no key"); d.tap("ARP")
    d.press("HOME"); d.tap("SEQ"); d.release("HOME"); d.down(9); d.up(); d.wait(.1); d.tap("ARP"); d.wait(.3); d.press("HOME"); d.tap("SEQ"); d.release("HOME"); quiet("LATCH, ARP, LATCH off"); d.tap("HOME"); d.tap("ARP"); d.wait(.05); a = st()["mdar"]
    if a: d.tap("ARP")
    ok("ARP off at the end", st()["mdar"] == 0); goto("GLO", "VOICE"); d.turn("K1", -4)
    for m in range(5):
        for m2 in (1, -1):
            d.down(5, 9, 14); d.wait(.05); d.turn("K1", m2); d.turn("K2", 4); d.up(); d.turn("K2", -4); d.turn("K1", -m2); quiet(f"MODE {m} moved {m2:+d} and UNISON 8 under three keys")
        d.turn("K1", 1)
    d.turn("K1", -4); d.turn("K1", 3)
    d.out.send(mido.Message("control_change", control=64, value=127)); d.turn("K1", -3); d.down(5); d.down(9); d.up(); d.wait(.1); d.out.send(mido.Message("control_change", control=64, value=0)); quiet("MONO with the pedal"); d.turn("K1", 3)
    goto("GLO", "SETTINGS"); d.out.send(mido.Message("note_on", note=60, velocity=90)); d.wait(.1); d.turn("K1", 5); quiet("MIDI CH moved under a note of the computer"); d.turn("K1", -5); ok("MIDI CH back to ALL", st()["k"][1][1] == "ALL", st()["k"][1])
    goto("GLO", "CHORD"); d.turn("K1", 4); d.down(5); d.wait(.1); v = st()["atvo"]; d.turn("K1", -4); d.up(); quiet("CHORD off under a key"); ok("a chord it was", v == 3, v)
    for k in range(60, 72): pc(INIT - 1); pc(INIT); d.out.send(mido.Message("note_on", note=k, velocity=90)); d.wait(.01); d.out.send(mido.Message("note_off", note=k)); d.wait(.12)
    quiet("a short note right after a program change, twelve times"); ok("no late audio", st()["ldxr"] == 0, st()["ldxr"])
def newsounds():
    """DETROIT and AMB TECH on the real FM-1, recorded over USB: each loads, sounds with its eight or four notes, is not clipped, and nothing is late"""
    import subprocess, numpy as np
    rec = subprocess.Popen(["build/rec", "PEAK FM-1", "build/new.f32", "42"], stdout=subprocess.PIPE, text=True); d.wait(1); t0 = time.time(); x = st()["ldxr"]; T = []; hi = 0
    for i in range(215, 255):
        pc(i); d.wait(.12); T.append(time.time() - t0); [d.out.send(mido.Message("note_on", note=n, velocity=95)) for n in (48, 55, 58, 60, 63, 67, 70, 72)]; d.wait(.75); y = st(); hi = max(hi, y["ldpc"])
        ok(f"patch {i + 1} loaded and sounding", y["atpt"] == i and (y["atvo"] > 0 or y["mdar"]), (y["atpt"], y["atvo"])); [d.out.send(mido.Message("note_off", note=n)) for n in (48, 55, 58, 60, 63, 67, 70, 72)]; d.wait(.1)
        if y["ldxr"] != x: ok(f"patch {i + 1}: no late audio", False, y["ldxr"] - x); x = y["ldxr"]
    pc(0); print("highest load %d %%" % hi, rec.communicate(timeout=60)[0].strip()); a = np.abs(np.fromfile("build/new.f32", np.float32).reshape(-1, 2)).max(axis=1); ok("recorded", len(a) > 44100 * 35 and a.max() > .1, a.max()); ok("not clipped", a.max() < .999, a.max())
    print("peaks, dB:", [int(20 * np.log10(a[int((1 + t) * 44100):int((1.8 + t) * 44100)].max() + 1e-6)) for t in T])
def edges(): pedal(); follow()
def pedal():
    """the pedal across a patch change; a note played a little before one pattern follows another. In RAM only: nothing is saved, a restart puts the patterns back"""
    M = mido.Message; o = d.out.send; ped = lambda v: o(M("control_change", control=64, value=v))
    def tap(n): o(M("note_on", note=n, velocity=95)); d.wait(.06); o(M("note_off", note=n)); d.wait(.9); return st()["atvo"]
    loaded(INIT); goto("GLO", "VOICE"); v = tap(60); ok("no pedal: it ends", v == 0, v); ped(127); v = tap(60); ok("pedal: it stays", v == 1, v); pc(5); d.wait(.4); pc(INIT); d.wait(.4); v = st()["atvo"]; ok("the last patch's notes end with it", v == 0, v); v = tap(62); ok("the pedal held across a patch change", v == 1, v); ped(0); d.wait(.9); v = st()["atvo"]; ok("pedal up: silence", v == 0, v)
def follow():
    M = mido.Message; o = d.out.send
    ck = st()["mdck"]; d.press("HOME"); [d.tap("OCT+") for _ in range((3 - ck) % 3)]; d.release("HOME"); ok("no click", st()["mdck"] == 0)
    hit = 0; R = []; sp = 15 / st()["mdbp"]
    for part in (.62, .7, .78, .86, .94):            # of the last step, at the tempo it has
        off = sp * (15 + part)
        goto("SEQ", "PATTERNS"); d.turn("K1", -15, .02); d.turn("K1", 12, .02); d.wait(.05); a0 = st()["s"].get(0, {}).get("n"); d.turn("K1", 1, .02); b0 = st()["s"].get(0, {}).get("n"); d.turn("K1", -1, .02); d.turn("K2", 14, .02); d.wait(.05)
        d.tap("REC"); t = time.perf_counter(); d.press("PLAY"); d.release("PLAY"); d.wait(max(0, off - (time.perf_counter() - t))); o(M("note_on", note=84, velocity=95)); x = st(); d.wait(.1); o(M("note_off", note=84)); d.wait(.5); y = st(); d.tap("PLAY"); d.tap("REC"); d.wait(.1); goto("SEQ", "PATTERNS"); z = st(); n1 = z["s"].get(0, {}).get("n", []); d.turn("K1", -15, .02); d.turn("K1", 12, .02); d.wait(.05); w = st(); old = any(84 in q["n"] for q in w["s"].values()); o0 = 84 in w["s"].get(0, {}).get("n", [])
        R.append((part, x["sqpa"], x["sqst"], "in the next: %s" % (84 in n1), "in the old one's first step: %s" % o0)); ok(f"{part} of the last step: not in the first step of the pattern that ends", not o0, R[-1]); hit += 84 in n1; d.turn("K2", -14, .02)
    print(*R, sep="\n"); ok("a note before the change is in the pattern that comes", hit > 0, hit); d.press("HOME"); [d.tap("OCT+") for _ in range(ck)]; d.release("HOME"); ok("the metronome as it was", st()["mdck"] == ck); ok("no late audio", st()["ldxr"] == 0)
def give(): d.press("HOME"); d.wait(.08); d.tap("SEL"); d.release("HOME"); d.wait(.4)
def memory():
    """each section opens again on the page it was left on; pressed again, the next group; SEQ never on TOOLS; REC at rest on the steps. Nothing is saved"""
    at = lambda: st()["atpg"]; seen = {}
    for b, n in (("SEL", 3), ("EDIT", 2), ("ENV", 2), ("LFO", 6), ("FX", 4), ("SEQ", 3), ("GLO", 2)):
        goto(b, {"SEL": "OSCILLATOR 1", "EDIT": "FILTER", "ENV": "AMP ENVELOPE", "LFO": "LFO 1", "FX": "EFFECTS", "SEQ": "SEQUENCE", "GLO": "VOICE"}[b]); d.turn("SELECT", n); d.wait(.05); seen[b] = at()
    for turn in range(2):
        for b in ("LFO", "ENV", "LFO", "SEL", "GLO", "EDIT", "SEQ", "FX"): d.tap(b); d.wait(.05); x = at(); ok(f"{b} where it was left", x == seen[b], (d.where(), x, seen[b])); (turn and d.tap("HOME"))
    d.tap("LFO"); d.tap("ENV"); d.tap("LFO"); d.wait(.05); ok("MATRIX 1 after ENV", d.where() == ["MATRIX 1"], d.where()); d.tap("LFO"); d.wait(.05); ok("pressed again: the next group", d.where() == ["FX MATRIX 1"], d.where())
    goto("SEQ", "MOVES"); d.turn("SELECT", 1); d.wait(.05); ok("TOOLS", d.where() == ["TOOLS, TEMPO"], d.where()); d.tap("ENV"); d.tap("SEQ"); d.wait(.05); ok("SEQ not on TOOLS", d.where() == ["MOVES"], d.where())
    d.tap("ENV"); d.tap("REC"); d.wait(.1); w = d.where(); d.tap("REC"); d.wait(.1); x = st(); ok("REC shows the steps", w[-1:] == ["SEQUENCE"], w); ok("REC off, nothing written", x["sqrc"] == 0 and x["pady"] == 0, (x["sqrc"], x["pady"])); d.tap("HOME")
def two():
    """two sounds: HOME + SEL gives one to the sequencer, the keys take others while it plays, both recorded over USB; the heaviest pairs; the second's
    MIDI channel; one sound again. It keeps nothing but the settings' own note of the second sound"""
    import subprocess, numpy as np; N = [n for n, _ in re.findall(r'\{"([^"]+)", CAT_(\w+), \w+\}', open("app/dsp/presets.c").read())]; I = N.index; M = mido.Message
    on = lambda c, *n: [d.out.send(M("note_on", channel=c, note=k, velocity=90)) for k in n]; off = lambda c, *n: [d.out.send(M("note_off", channel=c, note=k)) for k in n]
    d.tap("HOME"); x = st(); ok("one sound to begin with", x["mdtw"] == 0 and x["sqon"] == 0, x["mdtw"]); loaded(I("ROLLER")); give(); x = st(); ok("HOME + SEL gives it", x["mdtw"] == I("ROLLER") + 1 and x["atpg"] == 0, (x["mdtw"], x["atpg"]))
    pc(0); d.wait(.4); x = st(); ok("the keys take another", x["atpt"] == 0 and x["mdtw"] == I("ROLLER") + 1, (x["atpt"], x["mdtw"])); xr = x["ldxr"]
    rec = subprocess.Popen(["build/rec", "PEAK FM-1", "build/two.f32", "27"], stdout=subprocess.PIPE, text=True); d.wait(1); t0 = time.time(); at = lambda: time.time() - t0 + 1; T = {}
    d.tap("PLAY"); d.wait(.6); T["seq"] = at(); most = lambda sec: (lambda e, v: ([(v.append(st()["atvo"]), d.wait(.05)) for _ in iter(lambda: time.time() < e, False)], max(v))[1])(time.time() + sec, [0]); v = most(5); ok("the sequencer plays", st()["sqon"] == 1 and v > 0, v); T["both"] = at(); on(0, 57, 64, 67, 72); v = most(5); ok("and the keys with it", v >= 5, v); off(0, 57, 64, 67, 72); d.wait(3)
    T["change"] = at()
    for k in range(12): pc(3 + 7 * k); d.wait(.45)
    T["end"] = at(); x = st(); ok("twelve other sounds for the keys, the sequencer on", x["sqon"] == 1 and x["mdtw"] == I("ROLLER") + 1 and x["atpt"] == 80, (x["sqon"], x["mdtw"], x["atpt"])); d.tap("PLAY"); d.wait(.2); print("  recorded:", rec.communicate(timeout=60)[0].strip()); ok("no late audio", st()["ldxr"] == xr, st()["ldxr"] - xr)
    a = np.fromfile("build/two.f32", np.float32).reshape(-1, 2).mean(1); seg = lambda p, q: a[int(p * 44100):int(q * 44100)]; db = lambda v: 10 * np.log10((v ** 2).mean() + 1e-12); hi = lambda v: 10 * np.log10((np.abs(np.fft.rfft(v))[(f := np.fft.rfftfreq(len(v), 1 / 44100)) > 400] ** 2).mean() + 1e-12)
    s1, b1 = seg(T["seq"], T["seq"] + 4.5), seg(T["both"] + .4, T["both"] + 4.9); ok("the pad over the bass", hi(b1) > hi(s1) + 3, (round(hi(s1), 1), round(hi(b1), 1))); w = int(60 / st()["mdbp"] * 44100); q = lambda v: [round(db(v[i:i + w]), 1) for i in range(0, len(v) - w, w)]
    c = seg(T["change"] + .6, T["end"]); ok("no hole in the bass under the changes", min(q(c)) > min(q(s1)) - 4, (q(s1), q(c))); print("  the bass a beat at a time, dB: alone", q(s1), "under twelve changes", q(c)); jump = np.abs(np.diff(a)).max(); print("  largest step between two samples %.2f, peak %.2f" % (jump, np.abs(a).max()))
    for p, r in (("LASER STAB", "BREATH GATE"), ("SUPER WIDE", "BREATH GATE"), ("SUPER WIDE", "ALPENGLOW"), ("WIDE VALLEY", "MUTANT"), ("SUPER SAW", "MUTANT")):
        give() if st()["mdtw"] else None; loaded(I(r)); give(); pc(I(p)); d.wait(.4); x0 = st()["ldxr"]; on(0, 60, 64, 67, 71); on(1, 36, 43, 48, 55); d.wait(1.2); x = st(); ok(f"{p} + {r}: eight voices, nothing late", x["atvo"] == 8 and x["ldxr"] == x0 and x["mdtw"] == I(r) + 1, (x["atvo"], x["ldxr"] - x0)); print(f"  {p} + {r}: load {x['ldpc']} %, cores {x['ldc2']}"); off(0, 60, 64, 67, 71); off(1, 36, 43, 48, 55); d.wait(.2)
    pc(INIT); d.wait(.4); d.out.send(M("control_change", channel=1, control=32, value=0)); d.out.send(M("program_change", channel=1, program=INIT)); d.wait(.5); x = st(); ok("Program Change on channel 2", x["mdtw"] == INIT + 1 and x["atpt"] == INIT, (x["mdtw"], x["atpt"])); d.wait(.8)
    on(1, 60); d.wait(.1); ok("a note on channel 2", st()["atvo"] >= 1); d.out.send(M("control_change", channel=1, control=64, value=127)); off(1, 60); d.wait(.3); ok("its own pedal holds it", st()["atvo"] >= 1); d.out.send(M("control_change", channel=1, control=64, value=0)); d.wait(1.5); ok("and lets it go", st()["atvo"] == 0, st()["atvo"])
    goto("SEQ", "SECOND SOUND"); k = st()["k"]; ok("its page", k[1][1] == "ON", k); d.turn("K4", 3); ok("BALANCE", st()["k"][4][1] == "SEQ 3", st()["k"][4]); d.turn("K4", -3); ok("and back", st()["k"][4][1] == "EVEN", st()["k"][4]); d.tap("HOME"); give(); x = st(); ok("one sound again", x["mdtw"] == 0, x["mdtw"]); d.wait(2.5)
if __name__ == "__main__":
    for a in sys.argv[1:]:
        t = time.time(); globals()[a](); print(f"-- {a}: {time.time() - t:.0f} s")
    d.done(); print(f"{count} checks, {len(bad)} failed", bad if bad else "", flush=True); d.inp.close(); d.out.close(); os._exit(0)
