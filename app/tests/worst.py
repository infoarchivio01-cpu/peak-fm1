"""The real FM-1 at its worst: the computer records, the sequencer plays chords, eight keys are held. Load over a second and late blocks."""
import sys,subprocess; sys.path.insert(0,"app/tests"); import panel; from panel import *
N=[n for n,_,_ in re.findall(r'\{"([^"]+)", CAT_(\w+), (\w+)\}',open("app/dsp/presets.c").read())]
L=sys.argv[1].split(",") if len(sys.argv)>1 else ["LASER STAB","MUTANT","WIDE VALLEY","SUPER SAW","UNISON","TECTONIC","AURORA","CROWD GHOSTS","ALPENGLOW","HOOVER"]
def note(n,on): d.out.send(mido.Message("note_on" if on else "note_off", note=n, velocity=100 if on else 0))
goto("SEQ","PATTERNS"); d.turn("K1",-15,.03); d.turn("K1",2,.05); d.wait(.05); d.tap("SEL")            # pattern 3: dub chords
rec=subprocess.Popen(["build/rec","PEAK FM-1","build/worst.f32",str(int(len(L)*2.6+6))],stdout=subprocess.PIPE,text=True); d.wait(1); d.tap("PLAY"); x=panel._st()["ldxr"]
for nm in L:
    pc(N.index(nm)); C=[45,52,57,60,64,67,71,76]
    for k in C: note(k,1)
    ld=[]
    for _ in range(20): d.wait(.11); ld.append(panel._st()["ldpc"])
    s=panel._st(); print(f"{nm:13s} load {min(ld)}..{max(ld)} %, settled {sorted(ld[8:])[6]} %  voices {s['atvo']}  late {s['ldxr']-x}",flush=True); x=s["ldxr"]
    for k in C: note(k,0)
    d.wait(.1)
d.tap("PLAY"); print(rec.communicate(timeout=60)[0].strip()); d.done()
sys.stdout.flush(); d.inp.close(); d.out.close(); import os; os._exit(0)
