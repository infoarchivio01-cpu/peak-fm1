"""The real FM-1: its sequencer started, clocked and stopped over MIDI as a DAW does, the sound changed while it runs; recorded over USB."""
import subprocess, time, wave, threading, sys
import mido, numpy as np
OUT, BPM = "demo/PEAK real FM-1 sequencer.wav", 125.0
port = [n for n in mido.get_output_names() if any(k in n for k in ("PEAK", "Felucca"))]; assert len(port) == 1, port
rec = subprocess.Popen(["build/rec", "PEAK FM-1", "build/hw11.f32", "25"], stdout=subprocess.PIPE, text=True); t00 = time.perf_counter(); time.sleep(1.5)
M = mido.Message; run = True; marks = {}
with mido.open_output(port[0]) as o:
    lock = threading.Lock()
    def send(*m):
        with lock:
            for x in m: o.send(x)
    def prog(i): send(M("control_change", control=0, value=0), M("control_change", control=32, value=i >> 7), M("program_change", program=i & 127))
    def clock():
        dt, t = 60 / BPM / 24, time.perf_counter()
        while run:
            send(M("clock")); t += dt; d = t - time.perf_counter()
            if d > 0: time.sleep(d)
    prog(116); time.sleep(0.7)                                   # ACID LINE
    marks["start"] = time.perf_counter() - t00; send(M("start")); th = threading.Thread(target=clock); th.start()
    time.sleep(7.7); prog(86); time.sleep(3.8)                   # FM BELLS, the pattern goes on
    marks["stop"] = time.perf_counter() - t00; send(M("stop")); run = False; th.join(); time.sleep(3.5)
    prog(127); time.sleep(0.5)                                   # TITAN, one low note
    marks["titan"] = time.perf_counter() - t00
    send(M("note_on", note=36, velocity=100)); time.sleep(2); send(M("note_off", note=36)); time.sleep(1.2)
    prog(0); send(M("control_change", control=123, value=0))
print(rec.communicate(timeout=30)[0].strip())
d = np.fromfile("build/hw11.f32", np.float32).reshape(-1, 2)
w = wave.open(OUT, "wb"); w.setnchannels(2); w.setsampwidth(2); w.setframerate(44100); w.writeframes((np.clip(d, -1, 1) * 32767).astype(np.int16).tobytes()); w.close()
print({k: round(v, 2) for k, v in marks.items()}, f"{len(d) / 44100:.2f} s, peak {np.abs(d).max():.3f}")
print("level each half second (dB):", [int(20 * np.log10(np.sqrt((d[i:i + 22050] ** 2).mean()) + 1e-6)) for i in range(0, len(d) - 22050, 22050)])
