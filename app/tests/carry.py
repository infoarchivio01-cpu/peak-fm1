"""What 0.17 kept, read by 0.18, and what 0.18 keeps with two sounds, on both flash chips, in the emulator: a pattern, a patch, the settings. The same chip goes
from one firmware to the other as an install does it: the firmware's area written, what lies after it left alone. carry.py OLD.fwsc"""
import os, struct, subprocess, sys
sys.path.insert(0, "app/tests"); import load as L
old = sys.argv[1]; SY = L.SY; NP = SY["PS"][1] // 2
def go(pkg, chip, flash, keys, ms=5200):
    f = f"build/carry_{chip}.ram"; env = dict(os.environ, FM1_BENCH_KEYS=keys, FM1_DUMPRAM=f, FM1_ADC_QUIET="1", FM1_BENCH_PANEL=f"build/carry_{chip}.ppm")
    p = subprocess.run([L.EMU, "--fwsc", pkg, "--mhz", "360", "--midi", "none", "--flash", flash, "--flash-chip", chip, "--bench", str(ms)], env=env, capture_output=True, text=True, timeout=200); assert os.path.exists(f), (p.stdout + p.stderr)[-300:]; return open(f, "rb").read()
APP_END = 0x93000
def install(pkg, chip, flash):
    new = f"build/carry_new_{chip}.bin"
    if os.path.exists(new): os.remove(new)
    go(pkg, chip, new, "1000:HOME,1060:HOME^", 1500); a, b = open(new, "rb").read(), open(flash, "rb").read(); assert len(a) == len(b) and a[0x4000:APP_END] != b[0x4000:APP_END]; open(flash, "wb").write(a[:APP_END] + b[APP_END:])
at = lambda r, n, k=0: SY[n][0] - 0x01C00000 + k
def look(r):
    s = at(r, "set"); b = at(r, "bank_ram") + 4; name = r[b:b + 13].split(b"\0")[0].decode("latin1"); q = at(r, "two"); a = at(r, "seq_pats")
    return dict(tempo=r[s + 6], octave=r[s + 14], user1=name, step1=list(r[a:a + 4]), two=r[q], twoat=struct.unpack_from("<h", r, q + 4)[0], split=L.u32(r, "split"), voices=None)
if __name__ == "__main__":
    for chip in ("p25q80", "uc25hq80"):
        fl = f"build/carry_{chip}.bin"
        if os.path.exists(fl): os.remove(fl)
        go(old, chip, fl, "1100:REC,1160:REC^,1400:C4@100,1420:E4@90,1600:C4^,1610:E4^,1800:REC,1860:REC^,2100:SAVE,2160:SAVE^,2500:HOME,2560:HOME^,2800:SAVE,2860:SAVE^,3200:SAVE,3260:SAVE^,3700:OCT+,3760:OCT+^")
        install(L.PKG, chip, fl); a = look(go(L.PKG, chip, fl, "1500:HOME,1560:HOME^")); print(chip, "0.17's, read by 0.18:", a)
        b = look(go(L.PKG, chip, fl, "1000:mB02000,1020:mC008,1500:HOME,1580:SEL,1650:SEL^,1720:HOME^", 6500)); print(chip, "HOME + SEL:            ", b)
        c = look(go(L.PKG, chip, fl, "1500:HOME,1560:HOME^")); print(chip, "off and on again:      ", c)
        install(old, chip, fl); d = go(old, chip, fl, "1500:HOME,1560:HOME^"); print(chip, "and back in 0.17: its patterns are", "there" if bytes(a["step1"] + [90]) [:4] in d else "GONE", "| no fault")
        print(chip, "OK" if a["two"] == 0 and a["user1"] and a["step1"][0] and b["two"] == b["split"] == c["two"] == c["split"] == 1 and b["twoat"] == c["twoat"] == 8 and a["step1"] == c["step1"] and a["user1"] == c["user1"] and a["octave"] == c["octave"] else "DIFFERENT")
