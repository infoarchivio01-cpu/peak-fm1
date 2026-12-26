"""The first half of an install, on the real firmware in the emulator: OLD.fwsc running, asked over USB to take NEW.fwsc, reads it, finds it good and leaves for
the update loader (which the emulator cannot play: write.mjs). A damaged package must be refused, and OLD go on. check_half.py NEW.fwsc OLD.fwsc
Only the emulator's ports are ever opened: a real FM-1 on the desk is never asked anything."""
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
new, old = sys.argv[1:3]; ok = True
for damaged in (0, 1):
    p = subprocess.Popen([load.EMU, "--fwsc", old, "--mhz", "240", "--midi", "none", "--usb", "--remote", "0", "--headless"], stdout=subprocess.DEVNULL, stderr=subprocess.STDOUT)
    try:
        be = EmuOnly(); e = time.time() + 20
        while time.time() < e and not be.input_names(): time.sleep(.3)
        time.sleep(.5); up = fi.Updater(be, None); product, image, digest = fi.load_package(new, False); image = bytearray(image)
        if damaged: image[: 64] = bytes(64)                   # its header gone
        dev = up.find(); was = dev.id.text; dev.link.send(fi.UPGRADE); time.sleep(fi.DELAY["start"]); served, finished, lost = up.serve(dev.link, bytes(image), fi.FINISH_CHECK, fi.DELAY["idle_check"], lambda *a: None)
        time.sleep(2); there = bool(be.input_names()); good = (finished and not there) if not damaged else (not finished and there) or (there and up.find().id.text == was); ok &= bool(good)
        print(f"{was} {'offered a damaged package' if damaged else 'offered ' + product}: read {served} pieces, accepted {finished}, left for the loader {not there}: {'as it should' if good else 'WRONG'}", flush=True)
        dev.link.close()
    finally: p.kill(); p.wait(); time.sleep(1)
sys.exit(not ok)
