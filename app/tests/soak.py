"""The real FM-1 left running: the sequencer, a patch every eight seconds, chords over it, pages turned; its load, lateness and voices watched.
soak.py MINUTES"""
import sys, random; sys.path.insert(0, "app/tests"); import panel; from panel import *
R = random.Random(12); M = float(sys.argv[1]); t0 = time.time(); x = st(); a = x["ldxr"]; hi = 0; n = 0; noans = 0
def note(k, on): d.out.send(mido.Message("note_on" if on else "note_off", note=k, velocity=90 if on else 0))
goto("SEQ", "PATTERNS"); d.turn("K1", -15, .03); d.tap("PLAY"); nxt = 0
while time.time() - t0 < M * 60:
    if time.time() > nxt: pc(R.randrange(255)); nxt = time.time() + 8; n += 1; d.wait(.2); d.tap(R.choice(["SEL", "EDIT", "ENV", "LFO", "FX", "GLO", "SEQ", "ARP" if n % 5 == 0 else "SEQ"])); 
    c = [k + R.randrange(12) for k in (45, 52, 57, 64)]; [note(k, 1) for k in c]; d.wait(R.random() * 1.5 + .2); [note(k, 0) for k in c]; d.turn(R.choice(["SELECT", "ALGO"]), R.choice([-1, 1])); s = panel._st()
    if "ldpc" not in s: noans += 1; continue
    hi = max(hi, s["ldpc"])
s = panel._st()
if s["sqon"]: d.tap("PLAY")
if s["mdar"]: goto("GLO", "VOICE")
pc(77); d.wait(3); e = panel._st(); print(f"{M:g} minutes, {n} patches: late {e['ldxr'] - a}, highest load {hi} %, readouts lost {noans}, voices left on {e['atvo']}, {[l for l in d.log() if 'crash' in l]}", flush=True); pc(0); d.done(); os._exit(0)
