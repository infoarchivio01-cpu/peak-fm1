"""Patterns kept in the flash, on the real firmware in the emulator: record a chord into step 1, SAVE, switch off, on again, look."""
import os, subprocess, sys
sys.path.insert(0, "app/tests"); import load
def ram(chip, flash, keys, tag):
    f = f"build/st_{chip}_{tag}.ram"
    env = dict(os.environ, FM1_BENCH_KEYS=keys, FM1_DUMPRAM=f, FM1_ADC_QUIET="1")
    p = subprocess.run([load.EMU, "--fwsc", load.PKG, "--mhz", "360", "--midi", "none", "--flash", flash, "--flash-chip", chip, "--bench", "4500"], env=env, capture_output=True, text=True, timeout=200)
    if not os.path.exists(f): return (p.stdout + p.stderr)[-400:]
    a = load.SY["seq_pats"][0] - 0x01C00000; return open(f, "rb").read()[a:a + 24]
for chip in sys.argv[1:]:
    fl = f"build/st_{chip}.bin"
    if os.path.exists(fl): os.remove(fl)
    a = ram(chip, fl, "1500:REC,1560:REC^,1800:C4@100,1820:E4@90,2000:C4^,2010:E4^,2200:REC,2260:REC^,2600:SAVE,2660:SAVE^", "a")
    b = ram(chip, fl, "1500:HOME,1560:HOME^", "b")
    show = lambda r: r if isinstance(r, str) else f"step 1 notes {list(r[:4])} vel {r[4]} flags {r[7]}; step 2 notes {list(r[8:12])}"
    print(chip, "| recorded:", show(a), "| after power off and on:", show(b), "| same:", not isinstance(a, str) and a == b)
