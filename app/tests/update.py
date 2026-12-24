"""A whole update of an emulated FM-1 that runs PEAK, over the computer's own MIDI: PEAK -> its update entry -> the loader ->
the package written -> restart. Only the emulator's ports exist for it: a real FM-1 on the desk is never asked anything."""
import subprocess, sys, time, os
sys.path.insert(0, "fm1-base/tools"); import fm1_install as fi
sys.path.insert(0, "app/tests"); import load
only = lambda names: [n for n in names if "(emu)" in n]
class EmuOnly(fi.MidoBackend):
    def input_names(self): return only(super().input_names())
    def output_names(self): return only(super().output_names())
    def hello(self, skip, asking): return []
    def open(self, i, o):
        assert "(emu)" in i and "(emu)" in o, (i, o)
        return super().open(i, o)
pkg = sys.argv[1]; base = sys.argv[2] if len(sys.argv) > 2 else "app/build/peak.fwsc"; flash = f"build/upd_{os.getpid()}.bin"
if os.path.exists(flash): os.remove(flash)
p = subprocess.Popen([load.EMU, "--fwsc", base, "--mhz", "240", "--midi", "none", "--usb", "--flash", flash, "--remote", "0", "--headless"], stdout=open("build/upd_emu.log", "w"), stderr=subprocess.STDOUT)
try:
    be = EmuOnly(); end = time.time() + 20
    while time.time() < end and not be.input_names(): time.sleep(0.5)
    print("emulated ports:", be.input_names()); up = fi.Updater(be, None); product, image, digest = fi.load_package(pkg, False)
    t0 = time.time(); last = [None]
    def step(k, *a):
        if k != last[0]: print(f"  {time.time() - t0:5.1f} s  {k} {a[:1] if k in ('start', 'done') else ''}"); last[0] = k
    dev = up.find(); print("running:", dev.id.text, "on", dev.name)
    print("result:", up.install(dev, image, product, step, digest))
    dev = up.find(); print("after the restart:", dev.id.text)
finally:
    p.terminate(); p.wait(5)
