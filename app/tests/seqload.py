"""The sequencer on the real firmware in the FM-1 emulator: its load over a held chord, its timing, and its patterns kept in the flash."""
import os, subprocess, sys, numpy as np
from concurrent.futures import ThreadPoolExecutor
sys.path.insert(0, "app/tests"); import load
N = [n for n, _ in load.names()]
PLAY = ",1300:PLAY,1360:PLAY^"
def heavy(i): return i, load.run(i, load.CHORD[:4], ms=4200, extra=PLAY)
def timing():
    env = dict(os.environ, FM1_STRICT="1", FM1_ADC_QUIET="1", FM1_BENCH_WAV="build/seqt.raw", FM1_BENCH_KEYS=f"880:mB02000,900:mC0{N.index('CLOSED HAT'):02X},1500:PLAY,1560:PLAY^" if N.index('CLOSED HAT') < 128 else f"880:mB02001,900:mC0{N.index('CLOSED HAT') - 128:02X},1500:PLAY,1560:PLAY^")
    subprocess.run([load.EMU, "--fwsc", load.PKG, "--mhz", "360", "--midi", "none", "--bench", "7000"], env=env, capture_output=True, timeout=200)
    x = np.frombuffer(open("build/seqt.raw", "rb").read(), np.int16).reshape(-1, 2)[:, 0] / 32768
    e = np.sqrt(np.convolve(x ** 2, np.ones(64) / 64, "same")); on, last = [], -9999
    for i in range(400, len(e)):
        if e[i] > 0.02 and e[i] > 3 * e[i - 300] and i - last > 2500: on.append(i); last = i
    return np.array(on) / 44.1
if __name__ == "__main__":
    with ThreadPoolExecutor(5) as ex:
        t = ex.submit(timing); H = list(ex.map(heavy, [N.index(n) for n in ("MUTANT", "TECTONIC", "UNISON", "SUPER SAW", "WIDE SAWS", "ALPENGLOW")])); on = t.result()
    for i, r in H: print(f"{N[i]:12s} chord of 4 + sequencer:", r.get("err") or f"cpu {r['cpu']}%  longest {r['dbg'][2]} us of 2902  late {r['dbg'][5]}  xruns {r['xruns']}  peak {r['peak']:.2f}")
    d = np.diff(on); print("pattern 1 with a hat: onsets", len(on), " gaps ms:", np.round(d[:16], 1))
    s = 60000 / 120 / 4; k = np.round(d / s); print("tempo 120, sixteenth %.1f ms; worst error %.2f ms" % (s, np.abs(d - k * s).max() if len(d) else -1))
