"""A groovebox on the MIDI jack, no computer: Start, clock at 125 and a note every eighth, the real firmware in the emulator. How late, how even?"""
import os, subprocess, sys, numpy as np; sys.path.insert(0, "app/tests"); import load
load.PKG = "app/build/peak-0.18.1.fwsc"; N = [n for n, _ in load.names()]; i = N.index("CLOSED HAT"); T = 60000 / 125 / 24
ev = [(880, f"mB020{i >> 7:02X}"), (890, f"mC0{i & 127:02X}"), (1495, "mFA")] + [(1500 + k * T, "mF8") for k in range(24 * 8)]; sent = []
for k in range(16): t = 1501 + k * T * 12; ev += [(t, "m903C64"), (t + 60, "m803C00")]; sent.append(round(t))
ev.sort(key=lambda e: e[0]); env = dict(os.environ, FM1_STRICT="1", FM1_ADC_QUIET="1", FM1_BENCH_WAV="build/jack.raw", FM1_DUMPRAM="build/jack.ram", FM1_BENCH_KEYS="@build/jack.txt"); open("build/jack.txt", "w").write(",".join(f"{round(t)}:{m}" for t, m in ev))
p = subprocess.run([load.EMU, "--fwsc", load.PKG, "--mhz", "360", "--midi", "none", "--bench", "5600"], env=env, capture_output=True, text=True, timeout=200)
x = np.frombuffer(open("build/jack.raw", "rb").read(), np.int16).reshape(-1, 2)[:, 0] / 32768; r = open("build/jack.ram", "rb").read(); on = []; last = -9999
for k in np.nonzero(np.abs(x) > .1)[0]:
    if k - last > 4400: on.append(k / 44.1)
    last = k
D = np.array(on) - np.array(sent[:len(on)]); print(f"{len(on)} of {len(sent)} notes heard; one against another at most {D.max() - D.min():.1f} ms early or late; late blocks {load.u32(r, 'audio_xruns')}")      # (the recording's own start is not the bench's: only the evenness is told)
