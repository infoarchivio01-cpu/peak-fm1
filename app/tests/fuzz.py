"""Random handling of the simulator (buttons in any order, keys, knobs, MIDI, restarts); after it, everything let go, nothing may sound on,
and the panel must answer. fuzz.py FIRST LAST: a seed each. FM1_HOST: another simulator, built with -fsanitize=address,undefined. TWO=1: with a
second sound that comes, changes and goes, and its MIDI channel"""
import random,subprocess,sys,re,os,concurrent.futures as cf
R=os.path.abspath(os.path.join(os.path.dirname(__file__),'../..')); S=R+'/build/fuzz'; os.makedirs(S,exist_ok=True); EXE=os.environ.get('FM1_HOST',R+'/app/build/host/peak_host')
BTN="FX SEL ENV LFO EDIT GLO HOME SAVE ARP SEQ PLAY REC OCT- OCT+".split(); ENC="SELECT ALGO PRESET K1 K2 K3 K4".split(); TWO=os.environ.get('TWO'); GIVE=['press HOME','wait 20','tap SEL','release HOME']
def gen(seed,n=170):
    R=random.Random(seed); L=['wait 700']; kd=set(); bd=set(); glo=seed%3==0
    def rel():
        for k in sorted(kd): L.append(f'key {k} up')
        for b in sorted(bd): L.append(f'release {b}')
        kd.clear(); bd.clear()
    if TWO: L+=GIVE+['wait 50']
    for _ in range(n):
        w=R.random()
        if TWO and R.random()<.2:
            z=R.random()
            if z<.12 and 'HOME' not in bd: L+=GIVE
            elif z<.3: L+=['tap HOME','wait 20','tap SEQ','turn SELECT -1 60',f"turn K{R.randint(1,4)} {R.choice([-9,-2,-1,1,2,9])} {R.choice([20,60])}"]
            else: L.append('midi '+R.choice(['91 3C 64','91 3C 30','81 3C 00','B1 40 7F','B1 40 00','B1 7B 00','B1 20 0%d'%R.randrange(2),'C1 %02X 00'%R.randrange(128),'C1 %02X 00'%R.randrange(128),'E1 00 7F','E1 00 40','B1 01 7F','B1 0B 40','A1 3C 50','D1 50 00']))
            L.append(f'wait {R.choice([1,5,20,60,200])}')
            continue
        if w<.34: e=R.choice(ENC[:1]*2+ENC[1:3]+ENC[3:]*3); L.append(f'turn {e} {R.choice([-1,1])*R.choice([1,1,1,2,5,16,40])} {R.choice([20,60])}')
        elif w<.52: L.append('tap '+R.choice(BTN if not glo else BTN+['GLO']*14))
        elif w<.60 and len(bd)<6:
            b=R.choice([x for x in BTN if x not in bd]); L.append(f'press {b}'); bd.add(b)
        elif w<.70 and bd: b=R.choice(sorted(bd)); L.append(f'release {b}'); bd.discard(b)
        elif w<.84:
            k=R.randrange(27)
            if k in kd: L.append(f'key {k} up'); kd.discard(k)
            else: L.append(f'key {k} down {R.randint(1,127)}'); kd.add(k)
        elif w<.87: L.append('midi '+R.choice(['B0 40 7F','B0 40 00','B0 7B 00','C0 %02X 00'%R.randrange(128),'B0 20 0%d'%R.randrange(2),'E0 00 7F','E0 00 40','FA 00 00','FC 00 00','90 3C 64','80 3C 00','B0 01 7F']))
        elif w<.885:
            t=R.choice([10,14,20,31]); L+= [x for _ in range(24) for x in ('midi F8 00 00',f'wait {t}')]
        elif w<.89: rel(); L+=['reboot','wait 900']
        L.append(f'wait {R.choice([1,5,20,60,60,200,700])}')
    rel(); L+=['wait 100','midi B0 40 00','midi 80 3C 00','midi FC 00 00','wait 100']
    if TWO: L[-1:-1]=['midi B1 40 00','midi 81 3C 00']
    return L
ASK=['two','latch','seq','rec','arp','page','voices','chord','step','cursor','len','seqask','bpm']
def run(L,tag):
    f=f'{S}/f_{tag}.txt'; open(f,'w').write('\n'.join(L)+'\n'); d=f'{S}/o_{tag}'; os.makedirs(d,exist_ok=True)
    r=subprocess.run([EXE,f,d],capture_output=True,text=True,timeout=100,cwd=d); return r.stdout+r.stderr,r.returncode
def one(seed):
    L=gen(seed); o,rc=run(L+[f'expect {a} -99' for a in ASK],f'{seed}a')
    v={m[1]:int(float(m[2])) for m in re.finditer(r'expect (\w+) == -99, got (-?[\d.]+)',o)}
    san=[l for l in o.splitlines() if 'runtime error' in l or 'ERROR: Addr' in l]
    M=[]
    if v.get('two',0)>1: M.append('expect two 0')                    # (the screen and the engine disagree)
    if v.get('rec'): M.append('tap REC')
    if v.get('seq'): M.append('tap PLAY')
    M+=['wait 200','tap HOME','wait 60','expect page 0','expect seqask 0']
    if v.get('two'): M+=GIVE+['wait 300','expect two 0']
    if v.get('latch'): M+=['press HOME','tap SEQ','release HOME','wait 60','expect latch 0']
    M+=['wait 100','expect latch 0','expect seq 0','expect rec 0','expect held 0','expect arpstep -1','tap GLO','wait 60','turn SELECT 4 60','wait 40','turn K1 -16 20','wait 40','tap HOME','wait 40','tap GLO','turn SELECT 1 60','wait 30','turn K1 -15 30','wait 60','expect chord 0','midi B0 20 00','midi C0 05 00','wait 400','midi C0 4D 00','wait 400','key 7 down 100','wait 120','expect held 1','expect voices >0','key 7 up','wait 40','expect held 0','tap HOME','wait 40','expect page 0']
    o2,rc2=run(L+M,f'{seed}b'); san+=[l for l in o2.splitlines() if 'runtime error' in l or 'ERROR: Addr' in l]
    bad=[l for l in o2.splitlines() if 'FAIL' in l]
    return seed,rc,rc2,v,sorted(set(san))[:4],bad[:6],o2[-300:] if rc2 not in(0,1) else ''
if __name__=='__main__':
    a,b=int(sys.argv[1]),int(sys.argv[2]); n=0
    with cf.ThreadPoolExecutor(6) as ex:
        for s,rc,rc2,v,san,bad,t in ex.map(one,range(a,b)):
            n+=1
            if san or bad or t: print(s,rc,rc2,san,bad,t,flush=True)
    print(n,'paths')
