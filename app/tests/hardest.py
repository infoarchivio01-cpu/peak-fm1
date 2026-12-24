"""The real FM-1, every patch: eight notes at once right behind the program change. Which of them make the audio late?"""
import sys; sys.path.insert(0,"app/tests"); import panel; from panel import *
def note(n,on): d.out.send(mido.Message("note_on" if on else "note_off", note=n, velocity=100 if on else 0))
C=[45,52,57,60,64,67,71,76]; bad_=[]; load=[]; few=[]
import subprocess; N=[n for n,_,_ in re.findall(r'\{"([^"]+)", CAT_(\w+), (\w+)\}',open("app/dsp/presets.c").read())]
a,b=(int(x) for x in sys.argv[1:3]); s=panel._st(); x=s["ldxr"]; x0=x
for i in range(a,b):
    if i==77: continue
    pc(77); d.wait(.05); pc(i)
    for k in C: note(k,1)
    d.wait(.22); s=panel._st(); load.append((s["ldpc"],N[i]))
    if s["ldxr"]!=x: bad_.append((N[i],s["ldxr"]-x)); x=s["ldxr"]
    if s["atpt"]!=i: few.append((N[i],s["atpt"]))
    for k in C: note(k,0)
    d.wait(.03)
print(f"patches {a}-{b-1}: late audio in",bad_ or "none","| not loaded:",few or "none","| highest load",sorted(load)[-3:]); d.done()
sys.stdout.flush(); d.inp.close(); d.out.close(); import os; os._exit(0)
