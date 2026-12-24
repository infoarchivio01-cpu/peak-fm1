"""The real FM-1: a patch and a pattern saved, backed up to a file, erased, restored from it (SEL pressed from here), and as they were."""
import sys, os, subprocess, threading; sys.path.insert(0, "app/tests"); import panel; from panel import *
PY = sys.executable; B = "fm1-base/tools/fm1_backup.py"; F = "build/test.bak"; port = d.name
def clean():
    for i in (175,):
        loaded(i); d.tap("HOME")
        if d.where() != ["- EMPTY -"]: d.tap("SAVE"); d.turn("K4", 1); d.tap("SAVE"); d.wait(.6)
    goto("SEQ", "PATTERNS"); d.turn("K1", 15, .03); goto("SEQ", "TOOLS, TEMPO"); d.turn("K1", -12, .02); d.turn("K1", 1); d.tap("SAVE"); d.wait(.05); goto("SEQ", "PATTERNS"); d.tap("SAVE"); d.wait(.6)
def look(): loaded(175); d.tap("HOME"); n = d.where(); goto("EDIT", "FILTER"); k = st()["k"]; goto("SEQ", "PATTERNS"); d.turn("K1", 15, .03); return n, k, st()["s"]
clean(); loaded(26); goto("EDIT", "FILTER"); d.turn("K1", 9); d.tap("SAVE"); d.turn("K2", 2); d.tap("SAVE"); d.wait(.6); goto("SEQ", "PATTERNS"); d.turn("K1", 15, .03); d.tap("REC"); d.down(2, 6, 9); d.up(); d.down(4); d.up(); d.tap("REC"); d.tap("SAVE"); d.wait(.6); A = look(); print("made:", A[0], A[2])
r = subprocess.run([PY, B, "backup", F, "--magic", "PEAK"], capture_output=True, text=True, timeout=90); print((r.stdout + r.stderr).strip()[-200:]); ok("backed up", r.returncode == 0)
clean(); C = look(); ok("gone", C[0] == ["- EMPTY -"] and not C[2], C[0]); loaded(0); d.tap("HOME")
p = subprocess.Popen([PY, B, "restore", F, "--yes"], stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True); t = time.time()
while p.poll() is None and time.time() - t < 60: time.sleep(1.5); d.tap("SEL")
print(p.communicate(timeout=30)[0].strip()[-240:]); d.wait(1); d.done(); D = look(); print("back:", D[0], D[2]); ok("the same as before", D == A, (A, D)); clean(); E = look(); ok("clean again", E[0] == ["- EMPTY -"] and not E[2]); loaded(0)
print(f"{panel.count} checks, {len(panel.bad)} failed", panel.bad or "", flush=True); d.done(); os._exit(0)
