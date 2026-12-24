"""The picture shown when the page is shared: the instrument in its own light, its display, and the name.   site/3d/card.py -> site/src/img/card.png"""
import json, numpy as np
from PIL import Image, ImageDraw, ImageFont
g = lambda p: np.asarray(Image.open(p).convert("RGBA")).astype(np.float32) / 255; n, s = g("build/3d/wide/night-000.png"), g("build/3d/wide/screen-000.png"); H, W = n.shape[:2]; y, x = np.mgrid[0:H, 0:W]
haze = np.exp(-(((x - W * .56) / (W * .34)) ** 2 + ((y - H * .44) / (H * .42)) ** 2) * 1.6)[..., None] * np.array([88, 132, 170]) / 255 * .22; c = np.array([5, 7, 10]) / 255 + haze
im = Image.fromarray((np.clip(n[..., :3] * n[..., 3:] + c * (1 - n[..., 3:]) + s[..., :3] * s[..., 3:] * .6, 0, 1) * 255).astype(np.uint8)); q = [(p[0] * W, p[1] * H) for p in json.load(open("build/3d/wide/path.json"))["f"][0]["d"]]
A, B = [], []
for (X, Y), (u, v) in zip(q, ((0, 0), (960, 0), (960, 960), (0, 960))): A += [[X, Y, 1, 0, 0, 0, -u * X, -u * Y], [0, 0, 0, X, Y, 1, -v * X, -v * Y]]; B += [u, v]
scr = Image.open("site/src/screens/home.webp").crop((0, 240, 240, 480)).resize((960, 960), Image.NEAREST).transform((W, H), Image.PERSPECTIVE, tuple(np.linalg.solve(np.array(A), np.array(B))), Image.BICUBIC); m = Image.new("L", (W, H), 0); ImageDraw.Draw(m).polygon(q, fill=255); im.paste(scr, (0, 0), m)
im = im.crop((40, 20, 1600, 839)).resize((1200, 630), Image.LANCZOS); d = ImageDraw.Draw(im); F = lambda z, w: ImageFont.truetype(f"fm1-base/assets/fonts/BarlowSemiCondensed-{w}.ttf", z)
d.text((56, 40), "PEAK", font=F(124, "Bold"), fill=(236, 243, 247)); d.text((60, 172), "An eight-voice synth\nfor the M-VAVE FM-1", font=F(42, "SemiBold"), fill=(210, 221, 229), spacing=6); im.quantize(256, dither=Image.Dither.FLOYDSTEINBERG).save("site/src/img/card.png", optimize=True); im.save("build/3d/card.jpg", quality=88)
