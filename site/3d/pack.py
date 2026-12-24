"""The rendered frames, packed for the page: site/src/unit/{wide,phone}/{n,s,h}FFF.webp and path.json.   site/3d/pack.py [wide|phone]"""
import json, os, shutil, sys
from concurrent.futures import ThreadPoolExecutor
from PIL import Image
for k in sys.argv[1:] or ("wide", "phone"):
    I, O = f"build/3d/{k}", f"site/src/unit/{k}"; shutil.rmtree(O, ignore_errors=True); os.makedirs(O)
    def one(f):
        im = Image.open(f"{I}/{f}"); p, n = f[:-4].split("-"); half = (im.width // 2, im.height // 2)
        if p == "screen": im = im.resize(half, Image.LANCZOS); q = 72      # clear where the instrument is not: added up, black would still veil the page
        else: q = 80 if p == "night" else 82
        im.save(f"{O}/{p[0]}{n}.webp", quality=q, method=6, alpha_quality=80)
    F = sorted(f for f in os.listdir(I) if f.endswith(".png"))
    with ThreadPoolExecutor(6) as ex: list(ex.map(one, F))
    shutil.copy(f"{I}/path.json", O + "/path.json"); print(k, len(F), "pictures,", sum(os.path.getsize(f"{O}/{x}") for x in os.listdir(O)) // 1000, "KB")
