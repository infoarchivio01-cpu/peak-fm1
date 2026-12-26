"""The page's demo of two sounds: one take on a real FM-1, recorded over USB. Pattern 1 goes round with its own sound, chords are played over it with others.
Saves nothing on the instrument. -> build/demo2/take.f32, moments.json"""
import json, subprocess, sys, numpy as np; sys.path.insert(0, "app/tests"); sys.argv = ["x"]; import panel; from panel import *
N = [n for n, _ in re.findall(r'\{"([^"]+)", CAT_(\w+), \w+\}', open("app/dsp/presets.c").read())]; I = N.index; M = mido.Message
def two(i): d.out.send(M("control_change", channel=1, control=32, value=i >> 7)); d.out.send(M("program_change", channel=1, program=i & 127))
x = st(); assert not x["ated"] and not x["pady"] and not x["sqon"], "something on it is not saved"; bar = 240 / x["mdbp"]; assert x["sqpa"] == 0
Am, F, Dm, Em = (57, 64, 67, 72), (53, 60, 64, 69), (50, 57, 60, 65), (52, 59, 62, 67)
#  bar, what: a sound for the keys, a sound for the sequencer, a chord held for so many bars at so loud
S = [(2, "keys", "ALPENGLOW"), (2, Am, 2, 80), (4, F, 2, 80), (6, Dm, 2, 84), (8, Em, 1.9, 84), (9.95, "keys", "SLOW TRAIN"), (10, "seq", "HOLLOW"), (10.1, Am, 1.85, 84), (12, F, 2, 84), (14, Dm, 2, 88), (16, Em, 1.9, 88),
     (17.95, "keys", "DARK RIDGE"), (18, "seq", "ROLLER"), (18.1, Am, 1.8, 90), (20, F, 1.9, 92), (22, Am, 1.9, 96)]
E = []
for q in S:
    if q[1] == "keys": E.append((q[0], lambda n=q[2]: pc(I(n)))); 
    elif q[1] == "seq": E.append((q[0], lambda n=q[2]: two(I(n))))
    else: E.append((q[0], lambda c=q[1], v=q[3]: [d.out.send(M("note_on", note=k, velocity=v)) for k in c])); E.append((q[0] + q[2], lambda c=q[1]: [d.out.send(M("note_off", note=k)) for k in c]))
E.sort(key=lambda e: e[0]); d.tap("HOME"); loaded(I("ROLLER")); give(); pc(INIT); d.wait(.4)
rec = subprocess.Popen(["build/rec", "PEAK FM-1", "build/demo2/take.f32", str(int(24 * bar + 8))], stdout=subprocess.PIPE, text=True); d.wait(1.5); xr = st()["ldxr"]; d.press("PLAY"); t0 = time.perf_counter(); d.release("PLAY")
for b, f in E: d.wait(max(0, t0 + b * bar - time.perf_counter())); f()
d.wait(max(0, t0 + 24 * bar - .04 - time.perf_counter())); d.tap("PLAY"); d.wait(3.5); y = st(); give(); pc(INIT); d.wait(.3); print(rec.communicate(timeout=60)[0].strip(), "late", y["ldxr"] - xr, "bar", round(bar, 3), "tempo", x["mdbp"])
json.dump({"bar": bar, "marks": [[0, "ROLLER"]] + [[round(q[0] * bar, 1), q[2]] for q in S if q[1] == "keys"]}, open("build/demo2/moments.json", "w")); d.done(); sys.stdout.flush(); os._exit(0)
