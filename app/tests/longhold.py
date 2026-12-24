"""A chord held for three minutes: no patch may grow by itself (the shimmer fed back what is under hearing, in 0.15 and 0.16). longhold.py [BENCH]
   Every patch with shimmer or a very long hall as it is, and the worst that the knobs can ask for"""
import re, subprocess, sys, wave
from concurrent.futures import ThreadPoolExecutor
import numpy as np
B = sys.argv[1] if len(sys.argv) > 1 else "build/render"; src = open("app/dsp/presets.c").read()
P = re.findall(r'\{"([^"]+)", CAT_\w+, (\w+)\}', src); body = lambda i: (re.search(r"PATCH\(" + i + r",(.*?)\)\n", src, re.S) or [0, ""])[1]
J = [(k, n, ()) for k, (n, i) in enumerate(P) if (m := re.search(r"P_SHM, (\d+)", body(i))) or ((v := re.search(r"VERB\(\d+, (\d+)", body(i))) and int(v[1]) >= 100)]
at = {n: k for k, (n, _) in enumerate(P)}
J += [(at[n], n, x) for n in ("AFTERGLOW", "UNDER ICE", "PLAIN SAW") for x in (("SHM=127", "RVT=125", "RVS=127", "RLP=0", "RVL=127"), ("SHM=127", "RVT=127", "RVS=127", "RLP=0", "RVL=127", "RHP=0"), ("SHM=127", "RVT=110", "RVS=30", "RLP=127", "RVL=127"), ("SHM=127", "RVT=120", "RVS=90", "RMD=0", "RVL=127"))]
def one(a):
    n, (k, name, x) = a; f = f"build/lh{n}.wav"; subprocess.run([B, f, "180", "48,55,60,64", "175", str(k), *x], capture_output=True, check=True)
    w = wave.open(f); d = np.frombuffer(w.readframes(w.getnframes()), np.int16).reshape(-1, 2) / 32768; s = 44100 * 10
    r = [10 * np.log10((d[i:i + s] ** 2).mean() + 1e-12) for i in range(0, 175 * 44100 - s, s)]; dc = abs(d[150 * 44100:170 * 44100].mean()); return name, x, r, dc
bad = 0
with ThreadPoolExecutor(10) as ex:
    for name, x, r, dc in ex.map(one, enumerate(J)):
        g = max(r[9:]) - max(r[2:6]); no = g > 3; bad += no; print(f"{'GROWS ' if no else 'ok    '}{name:13s} {' '.join(x):44s} at 30 s {max(r[2:6]):6.1f} dB, later {max(r[9:]):6.1f} dB, 0 Hz {dc:.4f}")
print(len(J), "checked,", bad, "grow"); sys.exit(bad > 0)
