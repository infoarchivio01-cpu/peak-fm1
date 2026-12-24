"""The real FM-1: patches played over MIDI while the Mac records its USB audio; then what was recorded, and the FM-1's own log."""
import subprocess, sys, time, wave
import mido, numpy as np
OUT = "demo/PEAK real FM-1 recording.wav"
port = [n for n in mido.get_output_names() if any(k in n for k in ("PEAK", "Felucca"))]
assert len(port) == 1, port
rec = subprocess.Popen(["build/rec", "PEAK FM-1", "build/hw.f32", "25"], stdout=subprocess.PIPE, text=True)   # app/tests/rec.c: Core Audio itself (ffmpeg drops blocks)
time.sleep(1.5)
with mido.open_output(port[0]) as o:
    def play(patch, notes, hold, tail):
        o.send(mido.Message("program_change", program=patch)); time.sleep(0.6)
        for n in notes: o.send(mido.Message("note_on", note=n, velocity=96)); time.sleep(0.01)
        time.sleep(hold)
        for n in notes: o.send(mido.Message("note_off", note=n))
        time.sleep(tail)
    play(4, [48, 55, 60, 64, 67, 71, 74, 79], 6, 2)      # WIDE VALLEY: the heaviest, eight notes
    play(12, [45, 52, 59, 60], 6, 2)                     # NORTH FACE
    play(53, [48, 60], 0.25, 3)                          # RAVE STAB
    o.send(mido.Message("program_change", program=0)); o.send(mido.Message("control_change", control=123, value=0))
print(rec.communicate(timeout=30)[0].strip())
d = np.fromfile("build/hw.f32", np.float32).reshape(-1, 2); x = d[:, 0]
w = wave.open(OUT, "wb"); w.setnchannels(2); w.setsampwidth(2); w.setframerate(44100); w.writeframes((np.clip(d, -1, 1) * 32767).astype(np.int16).tobytes()); w.close()
j = np.abs(np.diff(x, 2)); env = np.sqrt(np.convolve(j ** 2, np.ones(441) / 441, "same")) + 1e-5
print(f"{len(d) / 44100:.2f} s, peak {np.abs(d).max():.3f}, isolated jumps {int(((j / env > 14) & (j > 0.02)).sum())}")
print("level a second (dB):", [int(20 * np.log10(np.sqrt((d[i:i + 44100] ** 2).mean()) + 1e-6)) for i in range(0, len(d) - 44100, 44100)])
