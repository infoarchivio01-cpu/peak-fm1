"""The filter: slopes measured with noise, and the pitch of its self-oscillation across the keyboard."""
import subprocess, wave, numpy as np
def run(secs, note, a):
    subprocess.run(["build/render", "build/a.wav", str(secs), str(note), str(secs), *a.split()], check=True, capture_output=True)
    w = wave.open("build/a.wav"); return np.frombuffer(w.readframes(w.getnframes()), np.int16).reshape(-1, 2)[:, 0] / 32768
def band(x, f):
    s = np.abs(np.fft.rfft(x * np.hanning(len(x)))) ** 2; hz = np.fft.rfftfreq(len(x), 1 / 44100); m = (hz > f / 1.12) & (hz < f * 1.12); return 10 * np.log10(s[m].mean() + 1e-20)
for name, a in [("LP24", "FSH=0 FSL=1"), ("LP12", "FSH=0 FSL=0"), ("BP24", "FSH=1 FSL=1"), ("BP12", "FSH=1 FSL=0"), ("HP24", "FSH=2 FSL=1"), ("HP12", "FSH=2 FSL=0")]:
    x = run(12, 60, f"LV1=0 LVN=200 FRQ=149 KEY=0 {a}"); y = [band(x, f) for f in (60, 125, 250, 500, 1000, 2000, 4000, 8000)]
    print(name, " ".join(f"{v - max(y):6.1f}" for v in y), " dB at 60 125 250 500 1k 2k 4k 8k")
out = []
for n in (48, 60, 72, 84):
    x = run(4, n, "LV1=0 RES=127 KEY=127 FRQ=150")[-65536:]; s = np.abs(np.fft.rfft(x * np.hanning(65536))); out.append(np.argmax(s) * 44100 / 65536)
print("self-oscillation Hz", [round(v, 1) for v in out], "octaves in cents off:", [round(1200 * np.log2(out[i + 1] / out[i]) - 1200, 1) for i in range(3)])
