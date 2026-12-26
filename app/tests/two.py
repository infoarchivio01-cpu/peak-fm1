"""Two sounds at once, by ear of the computer: the keys' sound is what it is alone, the sequencer's goes on while the other changes, and the
pattern moves its own."""
import os, re, subprocess, sys, wave
import numpy as np
from concurrent.futures import ThreadPoolExecutor
H = os.environ.get("FM1_HOST", "app/build/host/peak_host"); O = "build/two/py"; os.makedirs(O, exist_ok=True)
N = [n for n, _ in re.findall(r'\{"([^"]+)", CAT_(\w+), \w+\}', open("app/dsp/presets.c").read())]
def run(name, s):
    d = f"{O}/{name}"; os.makedirs(d, exist_ok=True); open(f"{d}/s.txt", "w").write("\n".join(s) + "\n"); r = subprocess.run([H, f"{d}/s.txt", d], capture_output=True, text=True); f = f"{d}/x.wav"; x = None
    if "usbwav x.wav" in s: w = wave.open(f); x = np.frombuffer(w.readframes(w.getnframes()), np.int16).reshape(-1, 2).astype(float) / 32768
    return x, r.stdout + r.stderr
pc = lambda c, i: [f"midi b{c} 20 {i >> 7:02x}", f"midi c{c} {i & 127:02x}", "wait 300"]
GIVE = ["press HOME", "wait 60", "tap SEL", "release HOME", "wait 300"]
def alone(i):
    """one note of sound i, by itself and beside a silent second one: the same to the ear"""
    a, _ = run(f"a{i}", ["wait 700"] + pc(0, i) + ["wait 800", "usbwav x.wav", "midi 90 3c 60", "wait 900", "midi 80 3c 00", "wait 500"])
    b, _ = run(f"b{i}", ["wait 700"] + GIVE + pc(0, i) + ["wait 500", "usbwav x.wav", "midi 90 3c 60", "wait 900", "midi 80 3c 00", "wait 500"]); n = min(len(a), len(b)); a, b = a[:n], b[:n]
    bands = lambda x: np.array([10 * np.log10((np.abs(np.fft.rfft(x.mean(1)))[(f := np.fft.rfftfreq(n, 1 / 44100)) >= u][: int(1e9)] ** 2).sum() + 1e-9) for u in (40, 300, 2000)])
    d = lambda p, q: max(abs(10 * np.log10(((p ** 2).mean() + 1e-12) / ((q ** 2).mean() + 1e-12))), float(np.abs(bands(p) - bands(q)).max())); own = 0
    if d(a, b) > 1.5:                    # a sound with chance in it is never twice the same: how far it is from itself
        T = [run(f"c{i}", ["wait 700"] + pc(0, i) + [f"wait {800 + 137 * k}", "usbwav x.wav", "midi 90 3c 60", "wait 900", "midi 80 3c 00", "wait 500"])[0] for k in range(1, 9)]; T = [x[:n] for x in T if len(x) >= n] + [a]; own = max(d(p, q) for p in T for q in T); b2 = min(d(b, q) for q in T); return i, b2, own
    return i, d(a, b), own
def goes_on():
    """the second sound held while the keys go through twelve patches: no hole in it"""
    dry = [i for i, l in enumerate(N) if i % 21 == 3]; s = ["wait 700"] + pc(0, N.index("PLAIN SAW")) + GIVE + ["midi 91 48 60", "wait 600", "usbwav x.wav"]
    for i in dry: s += pc(0, i)
    x, _ = run("goes", s + ["wait 100"]); e = 10 * np.log10((x[: len(x) // 882 * 882].reshape(-1, 882, 2) ** 2).mean((1, 2)) + 1e-12); return len(dry), float(np.median(e) - e.min()), float(np.median(e))
def moves():
    """a recorded knob moves the sequencer's sound, and leaves the keys' alone; one sound again: each value back where it was"""
    base = ["wait 700"] + pc(0, 5) + ["tap SEQ", "turn SELECT 3 60", "turn K1 15 30", "tap REC", "tap PLAY", "wait 2300", "tap EDIT"]; rec = base + ["turn K1 3 30", "wait 90"] * 8 + ["tap REC", "wait 100"]
    s = rec + GIVE + pc(0, 9)
    for _ in range(12): s += ["wait 130", "expect RES -7", "expect twopRES -7"]
    s += ["tap PLAY", "wait 200", "expect twopRES -7", "expect RES -7"] + GIVE + ["expect RES -7", "expect two 0"]; _, t = run("moves", s); g = lambda k: [int(v) for v in re.findall(rf"expect {k} == -7, got (-?\d+)", t)]; return g("RES"), g("twopRES")
if __name__ == "__main__":
    with ThreadPoolExecutor(6) as ex: R = list(ex.map(alone, range(0, len(N), int(os.environ.get("STEP", "4")))))
    bad = [(N[i], round(b, 1), round(o, 1)) for i, b, o in R if b > max(1.5, o * .6)]; print(len(R), "sounds alone and beside another: up to %.1f dB apart where nothing is left to chance;" % max(b for _, b, o in R if not o), "different:", bad, "| with chance in them:", [(N[i], round(b, 1), round(o, 1)) for i, b, o in R if o])
    print("the second sound under %d changes of the first: its quietest 20 ms %.1f dB under its usual (%.0f dB)" % goes_on())
    a, b = moves(); print("the keys' RESO", a, "(it must stay)\nthe sequencer's", b, "(it must move, and come back)")
