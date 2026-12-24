"""The real firmware in the emulator: the patch changed over MIDI while the sequencer follows MIDI clock. Level each 250 ms."""
import os, subprocess, sys, numpy as np
sys.path.insert(0, "app/tests"); import load
def run(tag, clock=True, new=86):
    ev = ["880:mB02000", "900:mC074"]
    if clock:
        ev += ["1600:mFA"] + [f"{1601 + i * 20}:mF8" for i in range(250)] + ["6700:mFC"]
    else: ev += ["1600:PLAY", "1660:PLAY^"]
    ev += [f"3990:mB000{0:02X}", f"3995:mB020{new >> 7:02X}", f"4005:mC0{new & 127:02X}"]
    ev.sort(key=lambda s: int(s.split(":")[0]))
    f = f"build/pcc_{tag}.raw"
    env = dict(os.environ, FM1_STRICT="1", FM1_ADC_QUIET="1", FM1_BENCH_WAV=f, FM1_BENCH_KEYS=",".join(ev))
    subprocess.run([load.EMU, "--fwsc", load.PKG, "--mhz", "360", "--midi", "none", "--bench", "7500"], env=env, capture_output=True, timeout=200)
    x = np.frombuffer(open(f, "rb").read(), np.int16).reshape(-1, 2)[:, 0] / 32768
    return tag, [int(20 * np.log10(np.sqrt((x[i:i + 11025] ** 2).mean()) + 1e-6)) for i in range(0, len(x) - 11025, 11025)]
if __name__ == "__main__":
    from concurrent.futures import ThreadPoolExecutor
    with ThreadPoolExecutor(4) as ex:
        for t, l in ex.map(lambda a: run(*a), [("clock_bells", True, 86), ("own_bells", False, 86), ("clock_titan", True, 127), ("own_titan", False, 127)]): print(t, l)
