"""The real FM-1 in careless hands: random buttons (never SAVE), knobs, keys and patches while the sequencer runs and the computer records;
after each take the first patch must sound as it always does. monkey.py SEED SECONDS [two]:
two, with a second sound that comes, changes and goes, and its MIDI channel"""
import sys, random, subprocess, numpy as np; sys.path.insert(0, "app/tests"); import panel; from panel import *
seed, secs = int(sys.argv[1]), int(sys.argv[2]); TWO = len(sys.argv) > 3; R = random.Random(seed); x0 = panel._st(); did = 0
def note(n, on): d.out.send(mido.Message("note_on" if on else "note_off", note=n, velocity=90 if on else 0))
rec = subprocess.Popen(["build/rec", "PEAK FM-1", f"build/mk{seed}.f32", str(secs + 6)], stdout=subprocess.PIPE, text=True); d.wait(1); end = time.time() + secs - 1; last = ""; xs = x0["ldxr"]; late = []
while time.time() < end:
    did += 1; w = R.random()
    if TWO and R.random() < .22:
        z = R.random(); M = mido.Message; i = R.randrange(255); last = f"two {z:.2f}"
        if z < .15 or not panel._st()["mdtw"]: give()
        elif z < .55: [d.out.send(x) for x in (M("control_change", channel=1, control=32, value=i >> 7), M("program_change", channel=1, program=i & 127))]; d.wait(R.random() * .3)
        else: ks = R.sample(range(36, 72), 4); [d.out.send(M("note_on", channel=1, note=k, velocity=95)) for k in ks]; d.wait(R.random() * .4); [d.out.send(M("note_off", channel=1, note=k)) for k in ks]
        w = 2
    if w == 2: pass
    elif w < .52 and any(v[0] in ("CLOCK", "MIDI CH", "TEMPO") for v in panel._st()["k"].values()): d.tap("HOME"); last = "HOME"      # the settings keep themselves: not touched
    elif w < .52: e = R.choice(["ALGO", "K1", "K2", "K3", "K4", "K1", "K2", "K3", "K4"]); n = R.choice([-1, 1]) * R.choice([1, 1, 2, 5, 20, 60]); last = f"{e} {n}"; d.turn(e, n, .004)
    elif w < .66: last = "SELECT"; d.turn("SELECT", R.choice([-1, 1, 1, 2]))
    elif w < .72: last = "PRESET"; d.turn("PRESET", R.randint(-9, 12), .01)
    elif w < .75: i = R.randrange(255); last = f"program {i}"; pc(i)
    elif w < .87:
        b = R.choice([x for x in BTN if x != "SAVE"]); last = b
        if b == "HOME" and R.random() < .6: d.press("HOME"); b2 = R.choice(["GLO", "EDIT", "ARP", "SEQ", "PLAY", "REC"]); last += "+" + b2; d.tap(b2); d.release("HOME")
        else: d.tap(b)
    else: ks = R.sample(range(27), R.randint(1, 6)); last = f"keys {ks}"; d.down(*ks); d.wait(R.random() * .3); d.up()
    s = panel._st()
    if not s.get("ldpc") and "ldpc" not in s: print("NO ANSWER after", last); break
    if s["ldxr"] != xs: late.append((last, s["atpt"], s["ldpc"], s["ldxr"] - xs)); xs = s["ldxr"]
d.done(); s = panel._st()
if s["sqrc"]: d.tap("REC")
if panel._st()["sqon"]: d.tap("PLAY")
if panel._st()["mdla"]: d.press("HOME"); d.tap("SEQ"); d.release("HOME")
if panel._st().get("mdtw"): d.tap("HOME"); give()
goto("GLO", "CHORD"); d.turn("K1", -15, .02); pc(77); d.wait(.4); pc(0); d.wait(.3); [note(k, 1) for k in (48, 55, 60, 63)]; d.wait(1.6); v = panel._st()["atvo"]; [note(k, 0) for k in (48, 55, 60, 63)]
print(rec.communicate(timeout=90)[0].strip()); a = np.fromfile(f"build/mk{seed}.f32", np.float32).reshape(-1, 2); L = [20 * np.log10(np.sqrt((a[i:i + 4410] ** 2).mean()) + 1e-6) for i in range(0, len(a), 4410)]
print(f"seed {seed}: {did} actions, late {late or 'none'}, peak {np.abs(a).max():.2f}, finite {bool(np.isfinite(a).all())}, crash line: {[x for x in d.log() if 'crash' in x]}, patch 1 after it: {v} voices, {max(L[-60:]):.0f} dB")
sys.stdout.flush(); d.inp.close(); d.out.close(); import os; os._exit(0)
