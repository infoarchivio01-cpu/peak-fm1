"""Two sounds on the real FM-1 for minutes, recorded over USB: the heaviest pair with the knobs turning, a clock from outside, chords held. Saves nothing.
two_long.py knobs|clock|hold SECONDS"""
import sys, subprocess, numpy as np; sys.path.insert(0, "app/tests"); A = sys.argv[1:]; sys.argv = ["x"]; import panel; from panel import *
kind, secs = A[0], int(A[1]); N = [n for n, _ in re.findall(r'\{"([^"]+)", CAT_(\w+), \w+\}', open("app/dsp/presets.c").read())]; I = N.index; M = mido.Message
on = lambda c, *n: [d.out.send(M("note_on", channel=c, note=k, velocity=90)) for k in n]; off = lambda c, *n: [d.out.send(M("note_off", channel=c, note=k)) for k in n]; o = lambda m: d.out.send(M(m))
pair = {"knobs": ("LASER STAB", "BREATH GATE"), "clock": ("SMOKE ROOM", "HOLLOW"), "hold": ("AFTERGLOW", "UNDER ICE")}[kind]
d.tap("HOME"); loaded(I(pair[1])); give(); pc(I(pair[0])); d.wait(.4); x0 = st(); rec = subprocess.Popen(["build/rec", "PEAK FM-1", f"build/long-{kind}.f32", str(secs + 4)], stdout=subprocess.PIPE, text=True); d.wait(1); t0 = time.time(); L, V, B = [], [], []; k = 0
if kind == "clock":
    o("start"); bpm = 128; t = time.perf_counter(); d.tap("PLAY"); i = 0
    while time.time() - t0 < secs:
        o("clock"); i += 1; d.wait(max(0, t + i * 60 / bpm / 24 - time.perf_counter()))
        if i % 96 == 48: on(0, 48, 55, 58, 63)
        if i % 96 == 90: off(0, 48, 55, 58, 63)
        if i % 240 == 0: x = panel._st1(); L.append(x.get("ldpc", 0)); B.append(x.get("mdbp", 0)); V.append(x.get("atvo", 0))
    o("stop"); off(0, 48, 55, 58, 63); d.wait(.3)
    if st()["sqon"]: d.tap("PLAY")
else:
    goto("EDIT", "FILTER"); on(1, 36, 43, 48, 55); on(0, 60, 64, 67, 71)
    while time.time() - t0 < secs:
        k += 1
        if kind == "knobs":
            d.turn(["K1", "ALGO", "K2", "K3"][k % 4], [7, -7][k // 4 % 2], .012)
            if k % 9 == 0: off(0, 60, 64, 67, 71); on(0, 60, 64, 67, 71)
            if k % 14 == 0: off(1, 36, 43, 48, 55); on(1, 36, 43, 48, 55)
        else: d.wait(1)
        x = st(); L.append(x["ldpc"]); V.append(x["atvo"])
    off(0, 60, 64, 67, 71); off(1, 36, 43, 48, 55)
x = st(); give(); pc(INIT); d.wait(.3); r = rec.communicate(timeout=60)[0].strip(); a = np.fromfile(f"build/long-{kind}.f32", np.float32).reshape(-1, 2); w = 44100 * 5; q = [round(float(10 * np.log10((a[i:i + w] ** 2).mean() + 1e-12)), 1) for i in range(44100 * 2, len(a) - w, w)]
print(f"{kind}: {pair[0]} + {pair[1]}, {secs} s; {r}; late {x['ldxr'] - x0['ldxr']}; load at most {max(L)} %; voices {min(V)}..{max(V)}; peak {np.abs(a).max():.2f}, finite {bool(np.isfinite(a).all())}" + (f"; tempo read {min(B)}..{max(B)} at 128" if B else "")); print("  level every 5 s, dB:", q); print("  ", [z for z in d.log() if "crash" in z], "two:", st()["mdtw"], "seq:", st()["sqon"]); d.done(); sys.stdout.flush(); os._exit(0)
