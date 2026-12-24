"""The firmware's own screens in motion, for the instrument on the page: each scene is played in the simulator and photographed 20 times a second,
   then laid on one lossless sheet.   site/3d/screens.py -> site/src/screens/NAME.webp + screens.json"""
import json, os, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
import numpy as np
from PIL import Image
sys.path.insert(0, "instagram/make"); HOST = "app/build/host/peak_host"; OUT = "site/src/screens"; os.makedirs(OUT, exist_ok=True)
import re; NAMES = [n for n, _ in re.findall(r'\{"([^"]+)", CAT_(\w+), \w+\}', open("app/dsp/presets.c").read())]
pc = lambda n: [f"midi B0 20 {NAMES.index(n) >> 7:02X}", f"midi C0 {NAMES.index(n) & 127:02X} 00", "wait 700"]; on = lambda *n: [f"midi 90 {k:02X} 64" for k in n]
def sweep(knob, up, frames): return [(f, f"turn {knob} {1 if (f // up) % 2 == 0 else -1} 1") for f in range(2, frames)]
#  name: what is set up, what moves while it is photographed (frame, line), how many frames
SC = {
 "home": (pc("ALPENGLOW") + on(48, 55, 63, 70), [], 48),
 "macros": (pc("LAST ROOM") + on(41, 53, 60), sweep("K1", 12, 14) + [(f, f"turn K2 1 1") for f in range(14, 27)] + [(f, "turn K3 1 1") for f in range(27, 40)] + [(f, "turn K4 1 1") for f in range(40, 52)], 56),
 "osc": (pc("PLAIN SAW") + ["tap SEL"] + on(48), sweep("K2", 20, 40), 40),
 "filter": (pc("PLAIN SAW") + ["tap EDIT"] + on(36), [(f, f"turn ALGO {1 if (f // 20) % 2 else -1} 1") for f in range(1, 40)] + [(f, f"turn K1 {3 if (f // 20) % 2 == 0 else -3} 1") for f in range(1, 40, 2)], 40),
 "env": (pc("PLAIN SAW") + ["tap ENV"] + on(48), sweep("K1", 20, 40) + [(f, f"turn K4 {1 if (f // 20) % 2 == 0 else -1} 1") for f in range(1, 40)], 40),
 "lfo": (pc("LOW ORBIT") + ["tap LFO"] + on(48, 55), [], 40),
 "fx": (pc("DEAD ECHO") + ["tap FX"] + on(53), sweep("K3", 10, 40) + [(f, f"turn K4 {1 if (f // 14) % 2 == 0 else -1} 1") for f in range(1, 40)], 40),
 "arp": (pc("NIGHT DRIVE") + ["tap ARP", "wait 200"] + on(41, 48, 56), [], 40),
 "seq": (pc("ACID LINE") + ["tap SEQ", "wait 60", "tap PLAY", "wait 400"], [], 48),
 "stepkeys": (pc("ACID LINE") + ["tap SEQ", "wait 60", "turn SELECT 2 60", "tap PLAY", "wait 400"], [], 48)}
for n in ("NIGHT DRIVE", "BLACK STAB", "SMOKE ROOM", "DUB CHORD", "MIN9 STAB", "HOLLOW", "AURORA", "TITAN"): SC["p-" + n.lower().replace(" ", "-")] = (pc(n) + on(*((41, 48, 53) if n != "TITAN" else (29,))), [], 14)
COST = {"midi": 2, "turn": 1}
def go(k):
    pre, ev, n = SC[k]; d = f"build/3d/s-{k}"; os.makedirs(d, exist_ok=True); L = ["wait 700"] + pre; at = 0
    for f in range(n):
        for g, l in ev:
            if g == f: L.append(l); at += COST.get(l.split()[0], 0) * (abs(int(l.split()[2])) if l.startswith("turn") else 1)
        L.append(f"shot {f:03d}.png"); w = 50 * (f + 1) - at; L.append(f"wait {max(w, 1)}"); at += max(w, 1)
    open(d + "/s.txt", "w").write("\n".join(L) + "\n"); r = subprocess.run([HOST, d + "/s.txt", d], capture_output=True, text=True); F = [Image.open(f"{d}/{f:03d}.png").convert("RGB") for f in range(n)]
    cols = 8; sh = Image.new("RGB", (cols * 240, -(-n // cols) * 240)); [sh.paste(x.resize((240, 240)) if x.size != (240, 240) else x, ((i % cols) * 240, (i // cols) * 240)) for i, x in enumerate(F)]; sh.save(f"{OUT}/{k}.webp", lossless=True, quality=100, method=6)
    return k, n, os.path.getsize(f"{OUT}/{k}.webp"), F[n // 2]
if __name__ == "__main__":
    with ThreadPoolExecutor(4) as ex: R = list(ex.map(go, SC))
    json.dump({k: n for k, n, *_ in R}, open(OUT + "/screens.json", "w")); o = Image.new("RGB", (7 * 246, -(-len(R) // 7) * 246), (90, 90, 90)); [o.paste(x[3].resize((240, 240)), ((i % 7) * 246 + 3, (i // 7) * 246 + 3)) for i, x in enumerate(R)]; o.save("build/3d/screens.png")
    print(sum(x[2] for x in R) // 1000, "KB in tutto;", [(x[0], x[2] // 1000) for x in R])
