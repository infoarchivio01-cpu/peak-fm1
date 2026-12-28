"""The load of the real firmware in the FM-1 emulator, as an FM-1 is (FM1_STRICT: measured cycles, both cores, timed LCD).
   load.py [-m MHZ] [-n NOTES] PATCH...      each patch: a chord held, then the firmware's own counters read from its RAM"""
import os, struct, subprocess, sys, time, tempfile
from concurrent.futures import ThreadPoolExecutor
PKG = "app/build/peak-0.18.2.fwsc"      # the build whose peak.elf this reads
EMU = "emu/fm1-emu-0.6.1-macos-universal/fm1-live"
def symbols(path):
    d = open(path, "rb").read(); sh = struct.unpack_from("<I", d, 32)[0]; es, n = struct.unpack_from("<HH", d, 46); out = {}
    S = [struct.unpack_from("<10I", d, sh + i * es) for i in range(n)]
    for s in S:
        if s[1] == 2:
            st = S[s[6]][4]
            for o in range(s[4], s[4] + s[5], 16):
                nm, val, sz, *_ = struct.unpack_from("<IIIBBH", d, o); e = d.index(b"\0", st + nm); out.setdefault(d[st + nm:e].decode("latin1"), (val, sz))
    return out
SY = symbols("app/build/peak.elf")
def u32(ram, name, i=0): return struct.unpack_from("<I", ram, SY[name][0] - 0x01C00000 + 4 * i)[0]
def run(patch, notes, mhz=360, ms=5200, extra="", more=()):
    with tempfile.TemporaryDirectory(dir="build") as t:
        keys = f"880:mB020{patch >> 7:02X},900:mC0{patch & 127:02X}," + ",".join(f"{1700 + 12 * i}:m90{n:02X}64" for i, n in enumerate(notes)) + extra
        env = dict(os.environ, FM1_STRICT="1", FM1_BENCH_KEYS=keys, FM1_DUMPRAM=f"{t}/ram", FM1_BENCH_WAV=f"{t}/wav", FM1_BENCH_PANEL=f"{t}/p.ppm", FM1_ADC_QUIET="1")
        t0 = time.time(); p = subprocess.run([EMU, "--fwsc", PKG, "--mhz", str(mhz), "--midi", "none", "--bench", str(ms), *more], env=env, capture_output=True, text=True, timeout=300)
        if not os.path.exists(f"{t}/ram"): return dict(err=(p.stdout + p.stderr)[-600:])
        ram = open(f"{t}/ram", "rb").read(); wav = open(f"{t}/wav", "rb").read(); keep = sys.argv[-1] == "keep"
        if keep: os.replace(f"{t}/p.ppm", "build/emu.ppm"); open("build/emu.raw", "wb").write(wav)
        d = SY["fm1b_dbg"][0]; f = struct.unpack_from("<14I", ram, d - 0x01C00000)
        import array; a = array.array("h", wav[-44100 * 4:]); 
        return dict(cpu=u32(ram, "audio_cpu_pct"), xruns=u32(ram, "audio_xruns"), dbg=f, peak=max(map(abs, a), default=0) / 32768, secs=time.time() - t0, log=(p.stdout + p.stderr)[-300:])
def names():
    import re
    return [(a, b) for a, b in re.findall(r'\{"([^"]+)", CAT_(\w+), \w+\}', open("app/dsp/presets.c").read())]
CHORD = [48, 55, 60, 64, 67, 71, 74, 79]
if __name__ == "__main__":
    a = [x for x in sys.argv[1:] if x != "keep"]; nn = 8
    if a and a[0] == "-n": nn = int(a[1]); a = a[2:]
    more = ["--flaky-core1", "1"] if "flaky" in a else []; a = [x for x in a if x != "flaky"]
    N = names(); todo = [int(x) for x in a] or list(range(len(N)))
    with ThreadPoolExecutor(5) as ex:
        R = list(ex.map(lambda i: run(i, CHORD[:nn], ms=3300, more=more), todo))
    for i, r in sorted(zip(todo, R), key=lambda x: -x[1].get("cpu", 999)):
        print(f"{i:3d} {N[i][0]:13s} " + (r["err"] if "err" in r else f"cpu {r['cpu']:3d}%  longest {r['dbg'][2]:4d} us of 2902  late {r['dbg'][5]}  xruns {r['xruns']}  peak {r['peak']:.2f}"))
