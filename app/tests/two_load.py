"""Two sounds on the real firmware in the FM-1 emulator, measured cycles: B given to the sequencer with HOME + SEL, A chosen after it, four notes
each; or PLAY and four notes. two_load.py worst|random|play|one; ONE=1: an FM-1 whose second core misreads."""
import os, random, struct, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor
import numpy as np
sys.path.insert(0, "app/tests"); import load as L
N = [n for n, _ in L.names()]; HI, LO = [60, 64, 67, 71], [36, 43, 48, 55]; pc = lambda t, i: f"{t}:mB020{i >> 7:02X},{t + 15}:mC0{i & 127:02X}"
def two(p, ms=4300):
    a, b, play = p
    with tempfile.TemporaryDirectory(dir="build") as t:
        keys = f"{pc(880, b)},1250:HOME,1330:SEL,1400:SEL^,1470:HOME^,{pc(1800, a)}," + ",".join(f"{2250 + 12 * i}:m90{n:02X}64" for i, n in enumerate(HI)) + "," + ("2300:PLAY,2360:PLAY^" if play else ",".join(f"{2310 + 12 * i}:m91{n:02X}64" for i, n in enumerate(LO)))
        env = dict(os.environ, FM1_STRICT="1", FM1_BENCH_KEYS=keys, FM1_DUMPRAM=f"{t}/ram", FM1_BENCH_WAV=f"{t}/wav", FM1_BENCH_PANEL=f"{t}/p.ppm", FM1_ADC_QUIET="1")
        r = subprocess.run([L.EMU, "--fwsc", L.PKG, "--mhz", "360", "--midi", "none", *(["--flaky-core1", "1"] if os.environ.get("ONE") else []), "--bench", str(ms)], env=env, capture_output=True, text=True, timeout=300)
        if not os.path.exists(f"{t}/ram"): return p, dict(err=(r.stdout + r.stderr)[-300:])
        ram = open(f"{t}/ram", "rb").read(); f = struct.unpack_from("<14I", ram, L.SY["fm1b_dbg"][0] - 0x01C00000); x = np.frombuffer(open(f"{t}/wav", "rb").read()[-44100 * 4:], np.int16).astype(float); va, sz = L.SY["VA"]; act = [ram[va - 0x01C00000 + i * (sz // 8) + 2] for i in range(8)]
        def free(lo, hi): w = np.frombuffer(ram, np.uint32, (L.SY[hi][0] - L.SY[lo][0]) // 4, L.SY[lo][0] - 0x01C00000)[64:]; return int(np.argmax(w != w[0])) * 4
        return p, dict(cpu=L.u32(ram, "audio_cpu_pct"), long=f[2], late=f[5], xr=L.u32(ram, "audio_xruns"), split=L.u32(ram, "split"), va=sum(act[::2]), vb=sum(act[1::2]), rms=20 * np.log10((x ** 2).mean() ** .5 / 32768 + 1e-9), main=free("_ustack_lo", "_ustack_top"), irq=free("_sstack_lo", "_sstack_top"))
W = [N.index(x) for x in ("WIDE VALLEY", "SUPER SAW", "LASER STAB", "SUPER WIDE", "MUTANT", "BREATH GATE", "ALPENGLOW", "SWARM")]
if __name__ == "__main__":
    k = sys.argv[1] if len(sys.argv) > 1 else "worst"; random.seed(int(os.environ.get("SEED", "3")))
    J = [(a, b, 0) for i, a in enumerate(W) for b in W[i:]][:: int(os.environ.get("STEP", "1"))] if k == "worst" else [(a, b, 1) for a in W[:4] for b in W[4:]] if k == "play" else [(W[2], W[5], 0), (W[1], W[4], 1)] if k == "one" else [(random.randrange(254), random.randrange(254), i & 1) for i in range(36)]
    with ThreadPoolExecutor(6) as ex: R = list(ex.map(two, J))
    E = [r for r in R if "err" in r[1]]; R = sorted((r for r in R if "err" not in r[1]), key=lambda q: -q[1]["long"])
    for (a, b, pl), r in R[: 4 if len(R) > 4 else 9]: print(f"{N[a]:13s}+ {N[b]:13s}{'PLAY' if pl else 'keys'}  cpu {r['cpu']:3d}%  longest {r['long']:4d} us of 2902 ({r['long'] / 29.02:.0f}%)  late {r['late']}  xruns {r['xr']}  voices {r['va']}+{r['vb']}  {r['rms']:.0f} dB")
    print(f"{k}: {len(R)} pairs, errors {len(E)}, cpu at most {max(r['cpu'] for _, r in R)}%, late {sum(r['late'] for _, r in R)}, xruns {sum(r['xr'] for _, r in R)}, two sounds in all: {all(r['split'] == 1 for _, r in R)}, both heard: {sum(r['va'] > 0 and r['vb'] > 0 for _, r in R)}; stack left untouched: main {min(r['main'] for _, r in R)} B, interrupts {min(r['irq'] for _, r in R)} B"); [print(e) for e in E[:2]]
