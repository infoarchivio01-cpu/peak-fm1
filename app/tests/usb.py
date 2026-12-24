"""The real firmware on an emulated USB cable: what a Mac sees, and what a recording program gets from the audio input."""
import os, subprocess, sys, numpy as np
sys.path.insert(0, "app/tests"); import load
chip = sys.argv[1] if len(sys.argv) > 1 else "p25q80"
env = dict(os.environ, FM1_BENCH_KEYS="1700:mC008,2300:pot:60,2600:m903064,2610:m903764,2620:m903C64,2630:m903F64", FM1_USB_WAV=f"build/usb_{chip}.raw", FM1_BENCH_WAV=f"build/out_{chip}.raw", FM1_DUMPRAM=f"build/usb_{chip}.ram", FM1_ADC_QUIET="1")
p = subprocess.run([load.EMU, "--fwsc", "app/build/peak.fwsc", "--mhz", "360", "--midi", "none", "--usb", "--flash-chip", chip, "--bench", "8000"], env=env, capture_output=True, text=True, timeout=100)
print("\n".join(l for l in (p.stdout + p.stderr).splitlines() if any(w in l.lower() for w in ("usb", "iso", "audio", "packet", "halt", "fault")))[:1500])
f = f"build/usb_{chip}.raw"
if os.path.exists(f):
    d = np.frombuffer(open(f, "rb").read(), np.int16); d = d[: len(d) // 2 * 2].reshape(-1, 2) / 32768; t = d[-44100 * 3:]
    o = np.frombuffer(open(f"build/out_{chip}.raw", "rb").read(), np.int16).reshape(-1, 2)[-44100 * 3:] / 32768
    s = np.abs(np.fft.rfft(t[:, 0] * np.hanning(len(t)))); hz = np.fft.rfftfreq(len(t), 1 / 44100); pk = [round(float(hz[(hz > a) & (hz < b)][np.argmax(s[(hz > a) & (hz < b)])]), 1) for a, b in ((125, 137), (190, 202), (255, 268), (305, 318))]
    print(chip, "USB peak %.3f" % np.abs(t).max(), "speaker (MASTER low) %.3f" % np.abs(o).max(), "stereo", bool((t[:, 0] != t[:, 1]).any()), "notes at", pk, "Hz (C 130.8, G 196, C 261.6, Eb 311.1)", "jumps", int((np.abs(np.diff(t[:, 0])) > 0.25).sum()))
