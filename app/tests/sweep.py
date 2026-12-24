"""Every patch on the real FM-1, next to the simulator: the same notes at the same moments, both recorded over USB, compared patch by patch.
   sweep.py sim | dev | cmp"""
import sys, re, time, subprocess, os, wave, json, numpy as np
P = [(n, c) for n, c, _ in re.findall(r'\{"([^"]+)", CAT_(\w+), (\w+)\}', open("app/dsp/presets.c").read())]
SLOT, ON, OFF, CH = 1.25, .4, .9, 44            # 44 patches a take: the recorder stops at a minute
notes = lambda c: [36] if c == "BASS" else [48] if c == "PERC" else [60] if c == "LEAD" else [48, 55, 60, 63]
LIST = [int(x) for x in os.environ.get("LIST", "").split(",") if x]       # LIST=26,27,.. : these alone, with time to load before the note
if LIST: SLOT, ON, OFF, CH = 2.4, 1.5, 2.0, 24
cut = lambda q: LIST[q * CH:(q + 1) * CH] if LIST else range(q * CH, min((q + 1) * CH, len(P)))
def sim(q, v):
    d = f"build/sweep/s{q}{v}"; os.makedirs(d, exist_ok=True); L = [f"wait {700 + 331 * v}"] + (["midi C0 05 00", "wait 377", "midi 90 30 60", "wait 211", "midi 80 30 00", "wait 1500"] if v else []) + ["usb_rec usb.wav"]
    for i in cut(q):
        c = P[i][1]; L += [f"midi B0 20 {i >> 7:02X}", f"midi C0 {i & 127:02X} 00", f"wait {int(ON * 1000)}"] + [f"midi 90 {k:02X} 60" for k in notes(c)] + [f"wait {round((OFF - ON) * 1000)}"] + [f"midi 80 {k:02X} 00" for k in notes(c)] + [f"wait {round((SLOT - OFF) * 1000)}"]
    open(d + "/s.txt", "w").write("\n".join(L + ["usb_recstop"]) + "\n"); subprocess.run(["app/build/host/peak_host", d + "/s.txt", d], capture_output=True)
if sys.argv[1] == "sim":
    from concurrent.futures import ThreadPoolExecutor
    with ThreadPoolExecutor(6) as ex: list(ex.map(lambda a: sim(*a), [(q, v) for q in (range((len(LIST) - 1) // CH + 1) if LIST else range(4)) for v in range(3)]))
    print("simulated")
elif sys.argv[1] == "dev":
    import mido; M = mido.Message; port = [n for n in mido.get_output_names() if "PEAK" in n or "Felucca" in n][0]
    with mido.open_output(port) as o:
        for q in [int(x) for x in sys.argv[2:]] or (range((len(LIST) - 1) // CH + 1) if LIST else range(4)):
            rec = subprocess.Popen(["build/rec", "PEAK FM-1", f"build/sweep/dev{q}.f32", str(int(len(cut(q)) * SLOT + 4))], stdout=subprocess.PIPE, text=True); t0 = time.perf_counter() + 1.5
            at = lambda t: time.sleep(max(0, t0 + t - time.perf_counter()))
            for j, i in enumerate(cut(q)):
                c = P[i][1]; t = j * SLOT; at(t); o.send(M("control_change", control=0, value=0)); o.send(M("control_change", control=32, value=i >> 7)); o.send(M("program_change", program=i & 127))
                at(t + ON); [o.send(M("note_on", note=k, velocity=96)) for k in notes(c)]
                at(t + OFF); [o.send(M("note_off", note=k)) for k in notes(c)]
            print(q, rec.communicate(timeout=30)[0].strip(), flush=True)
else:
    db = lambda x: 20 * np.log10(np.sqrt((x ** 2).mean()) + 1e-6); D = []; bad = 0; pk = 0
    cen = lambda x: (lambda S, f: float((S * f).sum() / (S.sum() + 1e-9)))(np.abs(np.fft.rfft(x.mean(1) * np.hanning(len(x)))) ** 2, np.fft.rfftfreq(len(x), 1 / 44100))
    for q in [int(x) for x in sys.argv[2:]] or (range((len(LIST) - 1) // CH + 1) if LIST else range(4)):
        S = []
        for v in range(3): w = wave.open(f"build/sweep/s{q}{v}/usb.wav"); S.append(np.frombuffer(w.readframes(w.getnframes()), "<i2").reshape(-1, 2) / 32768)
        d = np.fromfile(f"build/sweep/dev{q}.f32", np.float32).reshape(-1, 2); pk = max(pk, float(np.abs(d).max()))
        env = lambda x: np.log(np.sqrt((x[:len(x) // 441 * 441].reshape(-1, 441, 2) ** 2).mean((1, 2))) + 1e-3); A, B = env(S[0]), env(d); real = len(S[0]) / 44100 / len(cut(q)); A = A[np.minimum((np.arange(int(len(A) * SLOT / real)) * real / SLOT).astype(int), len(A) - 1)]; n = min(len(A), len(B)) - 200      # (the simulator's waits are a hair long)
        lag = max(range(0, 200), key=lambda k: np.corrcoef(A[:n], B[k:k + n])[0, 1]); print(f"take {q}: offset {lag / 100:.2f} s, likeness {np.corrcoef(A[:n], B[lag:lag + n])[0, 1]:.3f}")
        for j, i in enumerate(cut(q)):
            k = int((j * SLOT + ON) * 44100); m = int((SLOT - ON - .02) * 44100); ks = int((j * real + ON) * 44100); u = [x[ks:ks + m] for x in S]; v = d[k + lag * 441:k + lag * 441 + m]
            L = [db(x) for x in u]; C = [cen(x) for x in u]; y, z = db(v), cen(v); D.append(y - np.mean(L))
            if y < min(L) - 3 or y > max(L) + 3 or z < min(C) * .55 or z > max(C) * 1.8 or y < -52: bad += 1; print(f"  {i:3d} {P[i][0]:13s} {P[i][1]:8s} simulator {min(L):6.1f}..{max(L):6.1f} dB  FM-1 {y:6.1f} dB | {min(C):5.0f}..{max(C):5.0f} Hz  FM-1 {z:5.0f} Hz")
    print(f"{len(D)} patches, {bad} outside what the simulator does by itself; level difference: median {np.median(D):+.2f} dB, 90% within {np.percentile(np.abs(D), 90):.1f} dB; loudest peak {pk:.2f}")
