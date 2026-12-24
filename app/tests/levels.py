"""Every factory patch at the same loudness: plays each, measures its loudest second (weighted towards what the ear hears),
and writes the LEVEL that brings it to the target into app/dsp/levels.h. Prints what is too far off to be levelled."""
import re, subprocess, sys, wave
from concurrent.futures import ThreadPoolExecutor
import numpy as np
src = open("app/dsp/presets.c").read()
P = [(n, c, i) for n, c, i in re.findall(r'\{"([^"]+)", CAT_(\w+), (\w+)\}', src)]
TARGET = -18.0
def weigh(x):
    s = np.fft.rfft(x); f = np.fft.rfftfreq(len(x), 1 / 44100) + 1e-3
    w = (f ** 2 / (f ** 2 + 60 ** 2)) * np.sqrt((1 + (f / 1500) ** 2 * 2.5) / (1 + (f / 1500) ** 2)); return np.fft.irfft(s * w, len(x))
def split(g):
    """a gain in dB -> LEVEL and VCA GAIN: LEVEL first, the VCA for what is under its reach"""
    a = float(np.clip(g, -4, 5.9)); return int(round(64 + a / 6.02 * 64)), int(round(127 * 10 ** (min(g - a, 0) / 20)))
def play(i, lvl):
    n, cat, pid = P[i]
    body = re.search(r"PATCH\(" + pid + r",(.*?)\)\n", src, re.S); body = body.group(1) if body else ""
    mono = "VM_MONO" in body
    arp = "ARPG(" in body
    notes = "48,55" if cat == "CHORDS" else "41" if cat == "TECHNO" else "36" if cat == "BASS" else "40" if cat == "DRONE" else "48" if cat == "PERC" else "60" if mono else "48,51,55" if arp else "48,55,60,63"
    secs, hold = (3, 2) if not arp and cat in ("BASS", "STAB", "KEYS", "LEAD", "PERC", "PLUCK", "POLY", "BELL", "SYNTH", "DETROIT", "CHORDS", "TECHNO") else (8, 6) if cat in ("STRING", "FX", "ARP", "MOTION") else (12, 9)
    f = f"build/lv{i}.wav"
    out = subprocess.run(["build/render", f, str(secs), notes, str(hold), str(i), *[f"LVL={split(lvl)[0]}", f"VCA={split(lvl)[1]}"]], capture_output=True, text=True).stdout
    w = wave.open(f); d = np.frombuffer(w.readframes(w.getnframes()), np.int16).reshape(-1, 2) / 32768
    e = sum(weigh(d[:, c]) ** 2 for c in (0, 1)) / 2; k = 44100 // (3 if secs == 3 else 1)
    loud = np.convolve(e[::1], np.ones(1), "valid"); c = np.cumsum(loud); m = (c[k:] - c[:-k]).max() / k
    return 10 * np.log10(m + 1e-12), out.strip()
if __name__ == "__main__":
    with ThreadPoolExecutor(8) as ex:
        lv = [0.0] * len(P)
        for it in range(3):
            r = list(ex.map(lambda i: play(i, lv[i]), range(len(P))))
            for i, (db, _) in enumerate(r):
                lv[i] = float(np.clip(lv[i] + (TARGET - db), -24, 5.9))
        r = list(ex.map(lambda i: play(i, lv[i]), range(len(P))))
    for i, (db, out) in enumerate(r):
        print(f"{i:3d} {P[i][1]:8s} {P[i][0]:13s} {db:6.1f} dB  LEVEL {split(lv[i])[0]:3d} VCA {split(lv[i])[1]:3d} {'  <<<' if abs(db - TARGET) > 1.5 else ''}  {out}")
    open("app/dsp/levels.h", "w").write("/* made by app/tests/levels.py: every patch at the same loudness */\nstatic const uint8_t LEVELS[] = {" + ", ".join(str(split(g)[0]) for g in lv) + "};\nstatic const uint8_t VCAS[] = {" + ", ".join(str(split(g)[1]) for g in lv) + "};\n")
