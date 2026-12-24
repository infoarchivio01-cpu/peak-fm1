"""The real FM-1, 44 s: the sequencer on MIDI clock without a pause while the patch changes every five seconds. Any gap is found, and any
key somebody plays on the instrument meanwhile is heard over MIDI (it sends its keys)."""
import subprocess, time, threading
import mido, numpy as np
BPM = 125.0; P = lambda ns: [n for n in ns if any(k in n for k in ("PEAK", "Felucca"))]
port, inp = P(mido.get_output_names()), P(mido.get_input_names()); assert len(port) == 1 and len(inp) == 1, (port, inp)
heard = []; rec = subprocess.Popen(["build/rec", "PEAK FM-1", "build/hwl.f32", "44"], stdout=subprocess.PIPE, text=True); t00 = time.perf_counter()
i_ = mido.open_input(inp[0], callback=lambda m: heard.append((round(time.perf_counter() - t00, 2), str(m)[:60])) if m.type in ("note_on", "note_off", "control_change", "start", "stop") else None)
M = mido.Message; run = True; late = [0.0]; marks = []
with mido.open_output(port[0]) as o:
    lock = threading.Lock()
    def send(*m):
        with lock:
            for x in m: o.send(x)
    def prog(i): marks.append((round(time.perf_counter() - t00, 2), i)); send(M("control_change", control=0, value=0), M("control_change", control=32, value=i >> 7), M("program_change", program=i & 127))
    def clock():
        dt, t = 60 / BPM / 24, time.perf_counter()
        while run:
            send(M("clock")); t += dt; d = t - time.perf_counter(); late[0] = max(late[0], -d)
            if d > 0: time.sleep(d)
    time.sleep(3); prog(116); time.sleep(0.7); t1 = time.perf_counter() - t00
    send(M("start")); th = threading.Thread(target=clock); th.start()
    for p in (86, 127, 97, 116, 76, 70, 116): time.sleep(4.6); prog(p)
    time.sleep(4.6); t2 = time.perf_counter() - t00; send(M("stop")); run = False; th.join(); prog(0); time.sleep(0.3)
print(rec.communicate(timeout=40)[0].strip()); i_.close()
d = np.fromfile("build/hwl.f32", np.float32).reshape(-1, 2)[:, 0]; L = [20 * np.log10(np.sqrt((d[k:k + 11025] ** 2).mean()) + 1e-6) for k in range(0, len(d) - 11025, 11025)]
print(f"before anything was sent (0-3 s): {max(L[:12]):.0f} dB; start {t1:.2f}, stop {t2:.2f}; Mac's clock late at most {late[0] * 1000:.1f} ms")
print("patches at", marks); print("keys or messages from the FM-1:", heard[:12] or "none")
q = [round(k / 4, 2) for k, x in enumerate(L) if t1 + 0.3 < k / 4 < t2 - 0.6 and x < -45]; print("quarter seconds under -45 dB while it plays:", q or "none"); print([int(x) for x in L[12:160:2]])
