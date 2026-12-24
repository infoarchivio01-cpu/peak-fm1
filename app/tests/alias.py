"""How clean are the oscillators? Energy off the harmonics of a held note, against the energy on them (dB)."""
import subprocess, sys, wave, numpy as np
def run(args, note, secs=2.0):
    subprocess.run(["build/render", "build/a.wav", str(secs), str(note), str(secs), "EAA=0", *args.split()], check=True, capture_output=True)
    w = wave.open("build/a.wav"); d = np.frombuffer(w.readframes(w.getnframes()), np.int16).reshape(-1, 2)[:, 0] / 32768
    return d[-65536:]
for name, a in [("saw", ""), ("pulse", "O1WAV=3 O1SHP=90"), ("saw sync", "O1VSY=37"), ("sine", "O1WAV=0"), ("sine shape", "O1WAV=0 O1SHP=127"),
                ("tri fold", "O1WAV=1 O1SHP=0"), ("wt vowel", "O1WAV=4 O1MOR=6"), ("wt harsh", "O1WAV=4 O1MOR=8")]:
    out = []
    for note in (36, 60, 84, 96):
        x = run(a, note) * np.blackman(65536); s = np.abs(np.fft.rfft(x)) ** 2; f0 = 440 * 2 ** ((note - 69) / 12); hz = np.fft.rfftfreq(65536, 1 / 44100)
        k = np.round(hz / f0); on = (np.abs(hz - k * f0) < 6) & (k > 0); lo = hz > 20
        out.append(10 * np.log10(s[lo & ~on].sum() / s[on].sum() + 1e-20))
    print(f"{name:11s}", " ".join(f"{v:7.1f}" for v in out))
