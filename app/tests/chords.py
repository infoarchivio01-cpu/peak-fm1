"""CHORDS: one key must sound the chord in the patch's name. Plays C and looks for its three notes among the twelve"""
import re, subprocess, sys, wave
from concurrent.futures import ThreadPoolExecutor
import numpy as np
KIND = {"OPEN MINOR": (0, 7, 15), "OPEN MAJOR": (0, 7, 16), "MIN7": (0, 3, 10), "MAJ7": (0, 4, 11), "SUS2": (0, 2, 7), "SUS4": (0, 5, 7), "MIN9": (0, 3, 14), "MIN6": (0, 3, 9), "QUARTAL": (0, 5, 10), "NINTH": (0, 7, 14), "MINOR": (0, 3, 7), "MAJOR": (0, 4, 7), "SUS": (0, 5, 7), "SWELL": (0, 3, 7)}
P = [(k, n) for k, (n, c) in enumerate(re.findall(r'\{"([^"]+)", CAT_(\w+), \w+\}', open("app/dsp/presets.c").read())) if c == "CHORDS"]
def one(a):
    k, n = a; f = f"build/cd{k}.wav"; subprocess.run(["build/render", f, "3", "60", "2.2", str(k), "DLL=0", "RVL=0", "CHL=0", "DIV=0", "DRF=0", "O1L2P=64", "O2L2P=64", "O3L2P=64", "O1DEN=0", "O2DEN=0", "O3DEN=0"], capture_output=True, check=True)
    w = wave.open(f); x = np.frombuffer(w.readframes(w.getnframes()), np.int16).reshape(-1, 2).mean(1)[2000:int(2.4 * 44100)]; q = np.abs(np.fft.rfft(x * np.hanning(len(x)), 1 << 19)); hz = np.fft.rfftfreq(1 << 19, 1 / 44100)
    pk = lambda m: q[np.abs(hz / (440 * 2 ** ((m - 69) / 12)) - 1) < .012].max(); want = next(v for w_, v in KIND.items() if w_ in n); o = max((-12, 0, 12), key=lambda o: sum(np.log(pk(60 + o + i) + 1e-6) for i in want))
    e = {s: pk(60 + o + s) for s in range(max(want) + 1) if s != 12}; top = set(sorted(e, key=lambda z: -e[z])[:3]); want = set(want); lo = min(e[s] for s in want) / max(e.values()); return n, want, top, lo      # (12: the root's own octave)
bad = 0
with ThreadPoolExecutor(8) as ex:
    for n, want, top, lo in ex.map(one, P): no = top != want or lo < .06; bad += no; print(f"{'WRONG' if no else 'ok   '} {n:13s} wants {sorted(want)} hears {sorted(top)}, weakest note {20 * np.log10(lo + 1e-9):4.0f} dB")
print(len(P), "patches,", bad, "wrong"); sys.exit(bad > 0)
