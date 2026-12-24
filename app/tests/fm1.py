"""The real FM-1 as a test bench: its buttons, keys and encoders pressed from the Mac, what its screen reader says, the MIDI it sends."""
import sys, time, os, threading, re
sys.path.insert(0, os.path.join(os.path.dirname(__file__), "../../fm1-base/tools"))
import mido, fm1ports
BTN = "FX SEL ENV LFO EDIT GLO HOME SAVE ARP SEQ PLAY REC OCT- OCT+".split(); ENC = "SELECT ALGO PRESET K1 K2 K3 K4".split()
LC, SR, LG = [0x7D, 0x4C, 0x43], [0x7D, 0x53, 0x52], [0x7D, 0x4C, 0x47]
class Dev:
    def __init__(s):
        s.inp, s.out, s.name = fm1ports.connect(None, mido=mido); s.b = s.k = 0; s.notes = []; s.said = []; s.lg = []
        s.hello(); time.sleep(.25); s.pump(); s.said.clear()
    def hello(s): s.hi = time.perf_counter(); s.out.send(mido.Message("sysex", data=SR + [1, 1]))
    def pump(s):
        for m in s.inp.iter_pending():
            t = time.perf_counter()
            if m.type == "sysex":
                h, d = list(m.data[:3]), bytes(m.data[3:])
                if h == SR and d and d[0] == 16: s.said.append((t, d[2:].decode("latin1")))
                elif h == LG: s.lg.append(d.decode("latin1"))
            elif m.type != "clock": s.notes.append((t, m))
    def wait(s, sec):
        e = time.perf_counter() + sec
        while time.perf_counter() < e:
            s.pump(); time.sleep(.002)
            if time.perf_counter() - s.hi > 1.8: s.hello()              # a reader not heard for 5 s is gone
        s.pump()
    def sx(s, *d): s.out.send(mido.Message("sysex", data=LC + list(d)))
    def btns(s): s.sx(1, s.b & 127, s.b >> 7 & 127)
    def press(s, n): s.b |= 1 << BTN.index(n); s.btns(); s.wait(.05)
    def release(s, n): s.b &= ~(1 << BTN.index(n)); s.btns(); s.wait(.05)
    def tap(s, n, hold=.06): s.press(n); s.wait(hold); s.release(n)
    def keys(s): s.sx(2, *[s.k >> i & 127 for i in (0, 7, 14, 21)])
    def down(s, *k):
        for x in k: s.k |= 1 << x
        s.keys(); s.wait(.03)
    def up(s, *k):
        for x in k or range(27): s.k &= ~(1 << x)
        s.keys(); s.wait(.03)
    def turn(s, e, n, gap=.06):
        """one detent at a time, slowly: gap over 45 ms is not a spin"""
        for _ in range(abs(n)): s.sx(3, ENC.index(e), 65 if n > 0 else 63); s.wait(gap)
    def says(s, f, settle=.25):
        s.wait(.02); s.said.clear(); f(); s.wait(settle); return [x for _, x in s.said]
    def where(s):
        s.pump(); s.said.clear(); s.out.send(mido.Message("sysex", data=SR + [3])); e = time.perf_counter() + .4
        while time.perf_counter() < e and not s.said: s.wait(.004)
        return [x for _, x in s.said] or ["?"]
    def log(s):
        s.lg.clear(); s.out.send(mido.Message("sysex", data=LG)); e = time.time() + 2.5
        while time.time() < e and "end" not in s.lg: s.wait(.01)
        return [x for x in s.lg if x != "end"]
    def done(s): s.b = s.k = 0; s.btns(); s.wait(.05); s.keys(); s.wait(.05)
