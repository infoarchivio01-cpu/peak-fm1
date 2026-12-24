"""A listening tour: patches played with chords and lines, faded one into the next -> WAV"""
import subprocess, wave, sys, re, numpy as np
from concurrent.futures import ThreadPoolExecutor
names = re.findall(r'\{"([^"]+)", CAT_\w+, \w+\}', open("app/dsp/presets.c").read())
def tour(out, items, xf=1.2):
    def one(j):
        k, (n, notes, hold, secs, extra) = j
        f = f"build/d_{abs(hash(out))}_{k}.wav"; subprocess.run(["build/render", f, str(secs), notes, str(hold), str(names.index(n)), *extra.split()], check=True, capture_output=True)
        w = wave.open(f); return np.frombuffer(w.readframes(w.getnframes()), np.int16).reshape(-1, 2) / 32768
    with ThreadPoolExecutor(8) as ex:
        parts = list(ex.map(one, enumerate(items)))
    X = int(xf * 44100); y = np.zeros((0, 2)); marks = []
    for (n, *_), p in zip(items, parts):
        p = p.copy(); p[-X:] *= np.cos(np.linspace(0, np.pi / 2, X))[:, None]; marks.append((max(len(y) - X, 0) / 44100, n))
        if len(y):
            y = np.concatenate([y, np.zeros((len(p) - X, 2))]); y[-len(p):] += p
        else:
            y = p
    y *= 0.89 / np.abs(y).max(); w = wave.open(out, "wb"); w.setnchannels(2); w.setsampwidth(2); w.setframerate(44100); w.writeframes((y * 32767).astype(np.int16).tobytes()); w.close()
    print(out, f"{len(y) / 44100:.0f} s"); print("\n".join(f"  {int(t) // 60}:{int(t) % 60:02d}  {n}" for t, n in marks))
which = sys.argv[1:] or ["1", "2", "3", "4"]
if "1" in which: tour("demo/PEAK demo 1 - ambient pad texture.wav", [("ALPENGLOW", "48,55,59,64", 8, 11, ""), ("NORTH FACE", "45,52,59,60", 10, 14, ""), ("HIGH CHOIR", "50,57,62,65", 8, 12, ""), ("AURORA", "43,50,57,59", 9, 13, ""),
     ("SNOWFALL", "57,60,64,71", 12, 16, ""), ("CROWD GHOSTS", "45,52,57", 9, 13, ""), ("DARK RIDGE", "36,48,51,55", 9, 13, ""), ("INSECTARIUM", "50,57", 8, 12, ""), ("SINE TEMPLE", "38", 11, 15, ""), ("PURE LIGHT", "53,60,64,69", 9, 15, "")], 2.5)
if "2" in which: tour("demo/PEAK demo 2 - techno.wav", [("NIGHT DRIVE", "45,48,52", 8, 10, ""), ("DUB ENGINE", "48,51,55", 8, 11, ""), ("ACID CLIMB", "33,36,45", 8, 9, ""), ("TRANCE GATE", "45,48,52,55", 8, 10, ""), ("TUNNEL", "38,41,45", 8, 9, ""),
     ("MODULAR", "50,57", 8, 10, ""), ("GLASS STAIRS", "50,53,57,60", 8, 11, ""), ("DUB CHORD", "48,55", 0.25, 6, ""), ("DETROIT", "48,60", 0.25, 5, ""), ("REESE", "33", 5, 6, ""), ("WAREHOUSE", "33", 0.4, 2, ""), ("FM RAIN", "50,57,60,65", 8, 12, "")], 1.0)

if "3" in which: tour("demo/PEAK demo 3 - poly keys plucks.wav", [("CHORUS POLY", "48,55,60,63", 3, 4.6, ""), ("KALIMBA", "60,67,72,75", 0.3, 3, ""), ("GLASS PLUCK", "57,64,69,72", 0.3, 5, ""), ("STRING SECT", "48,55,60,64", 4, 6, ""), ("VIBES", "53,60,64,69", 1.5, 4, ""),
     ("SUPER SAW", "45,52,57,60", 3, 4.6, ""), ("REED PIANO", "50,57,60,65", 2, 3.6, ""), ("HOOVER", "45", 2.5, 3.6, ""), ("WAVE WALK", "48,55,60,67", 6, 8.5, ""), ("CHURCH BELL", "55", 1, 6, ""), ("BERLIN", "45,52,57,60", 8, 11, "")], 0.8)
def hit(n, notes, hold, secs):
    f = f"build/g_{names.index(n)}_{notes.replace(',', '_')}.wav"; subprocess.run(["build/render", f, str(secs), notes, str(hold), str(names.index(n))], check=True, capture_output=True)
    w = wave.open(f); return np.frombuffer(w.readframes(w.getnframes()), np.int16).reshape(-1, 2) / 32768
if "4" in which:                     # a loop in layers, each a PEAK patch, as recorded track by track into a DAW: 126 BPM, 16 bars
    st = 60 / 126 / 4; B = 16; N = int((B * 16 * st + 5) * 44100); tr = {}
    def put(track, x, t, g=1.0):
        y = tr.setdefault(track, np.zeros((N, 2))); a = int(t * 44100); m = min(len(x), N - a); y[a:a + m] += x[:m] * g
    kick, clap, ch, oh, sh = hit("HARD KICK", "50", 0.2, 0.8), hit("CLAP", "60", 0.2, 1.2), hit("CLOSED HAT", "60", 0.1, 0.4), hit("OPEN HAT", "60", 0.15, 0.6), hit("SHAKER", "60", 0.1, 0.4)
    bass = {k: hit("WAREHOUSE", str(k), 0.12, 0.6) for k in (45, 48, 43)}; stab = hit("DUB CHORD", "57,60", 0.15, 6); pad = hit("WIND CHAPEL", "45,52,57,60", 14, 20); bell = hit("GLASS PLUCK", "69,76", 0.2, 5)
    line = [0, 0, 45, 0, 0, 45, 0, 48, 0, 0, 45, 0, 0, 43, 0, 45]
    for b in range(B):
        T = b * 16 * st
        for q in range(16):
            t = T + (q + (0.12 if q & 1 else 0)) * st
            if q % 4 == 0 and b < 15: put("kick", kick, t, 0.95)
            if b >= 2 and q % 4 == 2: put("hat", oh, t, 0.42)
            if b >= 2 and q % 2 == 1: put("hat", ch, t, 0.30 if q % 4 == 1 else 0.22)
            if b >= 4 and q in (4, 12): put("clap", clap, t, 0.5)
            if b >= 8: put("hat", sh, t, 0.16 if q % 4 else 0.24)
            if b >= 4 and line[q] and b < 15: put("bass", bass[line[q]], t, 0.62)
        if b % 2 == 0 and b < 15: put("stab", stab, T + 3 * st, 0.42)
        if b >= 8 and b % 4 == 2: put("stab", bell, T + 6 * st, 0.35)
    put("pad", pad, 0, 0.5); put("pad", pad, 8 * 16 * st, 0.5)
    duck = np.ones(N); r = int(0.26 * 44100)
    for b in range(15):
        for q in range(4): a = int((b * 16 + q * 4) * st * 44100); duck[a:a + r] = np.minimum(duck[a:a + r], 0.25 + 0.75 * np.linspace(0, 1, r) ** 1.5)
    y = sum(v * (duck[:, None] if k in ("pad", "stab", "bass") else 1) for k, v in tr.items()); y = np.tanh(y * 0.95); y *= 0.89 / np.abs(y).max(); y[-88200:] *= np.linspace(1, 0, 88200)[:, None]
    w = wave.open("demo/PEAK demo 4 - layered techno loop.wav", "wb"); w.setnchannels(2); w.setsampwidth(2); w.setframerate(44100); w.writeframes((y * 32767).astype(np.int16).tobytes()); w.close(); print("loop", round(N / 44100, 1), "s", list(tr))
