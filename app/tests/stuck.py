"""Held notes and what may change under them: LATCH, the pedal, ARP, MODE, CHORD, a patch change, the sequencer. Nothing may stay on"""
import sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__))); import fuzz
P=['wait 700','midi B0 20 00','midi C0 4D 00','wait 400']; W=['wait 300','expect held 0','expect arpstep -1']
T={
 'MONO, pedal, two keys':['tap GLO','turn K1 -3 60','midi B0 40 7F','key 6 down 80','key 12 down 80','key 6 up','key 12 up','wait 100','midi B0 40 00'],
 'MONO, LATCH, two keys':['tap GLO','turn K1 -3 60','press HOME','tap SEQ','release HOME','key 6 down 80','key 12 down 80','key 6 up','key 12 up','wait 100','press HOME','tap SEQ','release HOME'],
 'MONO 2, UNISON 4, pedal':['tap GLO','turn K1 -1 60','turn K2 3 60','midi B0 40 7F','key 6 down 80','key 12 down 80','key 9 down 80','key 6 up','key 12 up','key 9 up','wait 100','midi B0 40 00'],
 'LATCH, then ARP, then LATCH off':['press HOME','tap SEQ','release HOME','key 12 down 100','key 12 up','wait 100','tap ARP','wait 300','press HOME','tap SEQ','release HOME'],
 'ARP and LATCH, ARP off, LATCH off':['tap ARP','press HOME','tap SEQ','release HOME','key 12 down 100','key 12 up','wait 300','tap ARP','wait 200','press HOME','tap SEQ','release HOME'],
 'pedal, ARP on, pedal up':['midi B0 40 7F','key 12 down 100','key 12 up','tap ARP','wait 200','midi B0 40 00'],
 'MONO, ARP under keys':['tap GLO','turn K1 -3 60','key 12 down 100','key 14 down 100','tap ARP','wait 200','key 12 up','key 14 up'],
 'MONO to POLY under two keys':['tap GLO','turn K1 -3 60','key 12 down 100','key 14 down 100','turn K1 3 60','key 12 up','key 14 up'],
 'POLY to MONO under two keys':['tap GLO','key 12 down 100','key 14 down 100','turn K1 -3 60','key 12 up','key 14 up'],
 'pattern, ARP on and off':['tap PLAY','wait 500','tap ARP','wait 700','tap ARP','wait 500','tap ARP','wait 300','tap PLAY','wait 200'],
 'pattern with ARP and LATCH':['tap PLAY','tap ARP','press HOME','tap SEQ','release HOME','wait 900','tap PLAY','wait 100','press HOME','tap SEQ','release HOME'],
 'ARP on, program change, key up':['key 12 down 100','tap ARP','wait 100','midi C0 05 00','wait 300','key 12 up','wait 100'],
 'CHORD and ARP under a key':['tap GLO','turn SELECT 1 60','turn K1 4 60','key 12 down 100','wait 40','tap ARP','wait 200','key 12 up'],
 'ARP on under a key':['key 12 down 100','wait 100','tap ARP','wait 300','key 12 up'],
 'ARP off under a key':['tap ARP','wait 60','key 12 down 100','wait 300','tap ARP','wait 100','key 12 up'],
 'ARP on and off under a key':['key 12 down 100','wait 100','tap ARP','wait 300','tap ARP','wait 100','key 12 up'],
 'HOME, ARP on, under a key':['key 12 down 100','wait 40','tap HOME','press ARP','wait 40','key 12 up','release ARP','wait 100','tap ARP'],
 'new patch under a key':['key 12 down 100','press HOME','tap SAVE','release HOME','wait 60','key 12 up'],
 'new patch, key, ARP':['press HOME','press SAVE','key 12 down 60','wait 5','release HOME','wait 60','press ARP','wait 60','key 12 up','release SAVE','release ARP','wait 100','tap HOME','wait 60','tap ARP','wait 60','tap HOME'],
 'LATCH on and off':['press HOME','tap SEQ','release HOME','key 12 down 100','key 12 up','wait 200','press HOME','tap SEQ','release HOME'],
 'LATCH, MONO and back':['press HOME','tap SEQ','release HOME','key 12 down 100','key 12 up','tap GLO','turn K1 -3 60','wait 100','press HOME','tap SEQ','release HOME'],
 'pedal and program change':['midi B0 40 7F','key 12 down 100','key 12 up','wait 100','midi C0 05 00','wait 300','midi C0 4D 00','wait 300','midi B0 40 00'],
 'patch change with ARP and a key':['tap ARP','key 12 down 100','wait 100','turn PRESET 1 60','wait 400','key 12 up','wait 100','midi C0 4D 00','wait 300'],
 'octave under a key':['key 12 down 100','tap OCT+','wait 40','key 12 up'],
 'CHORD on under a key, then off':['tap GLO','turn SELECT 1 60','key 12 down 100','turn K1 4 60','wait 60','key 14 down 100','turn K1 -4 60','key 12 up','key 14 up'],
 'STEP KEYS under a key':['key 12 down 100','tap SEQ','turn SELECT 2 60','wait 60','key 12 up'],
 'KEYS on TRANSP and a key':['tap SEQ','turn SELECT 4 60','turn K3 1 60','tap PLAY','wait 300','key 12 down 100','wait 200','tap PLAY','wait 60','key 12 up'],
 'key, then PLAY with TRANSP':['tap SEQ','turn SELECT 4 60','turn K3 1 60','key 12 down 100','wait 100','tap PLAY','wait 300','key 12 up','wait 300','tap PLAY'],
}
for n,L in T.items():
    o,rc=fuzz.run(P+L+W,'t'); b=[l for l in o.splitlines() if 'FAIL' in l or 'runtime' in l]; print(('STUCK  ' if b else 'ok     ')+n, b[:1])
