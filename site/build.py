#!/usr/bin/env python3
"""Make the site: site/src and a release package -> site/dist (what GitHub Pages serves).
   site/build.py app/build/peak-0.9.fwsc 0.9"""
import hashlib, json, re, shutil, sys, tomllib
from datetime import date
from pathlib import Path
ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "fm1-base" / "tools"))
from make_site import product_of, tool_pages  # noqa: E402
sys.path.insert(0, str(ROOT / "site"))
import guide  # noqa: E402
CONF = tomllib.loads((ROOT / "app" / "fm1.toml").read_text())
HARDWARE_TESTED = "0.18.2"            # the last version installed, played over MIDI and recorded over USB on a real FM-1
pkg, version = Path(sys.argv[1]), sys.argv[2]
raw, src, out = pkg.read_bytes(), ROOT / "site" / "src", ROOT / "site" / "dist"
product, sha, name = product_of(raw), hashlib.sha256(raw).hexdigest(), CONF["title"]
assert product == CONF["id_prefix"] + "%02d%02d%02d" % tuple(int(x) for x in (version.split(".") + ["0", "0"])[:3]), product
if out.exists(): shutil.rmtree(out)
shutil.copytree(src, out)
(out / "firmware").mkdir(); shutil.copy(pkg, out / "firmware" / pkg.name)
(out / ".nojekyll").write_text("")
(out / "sitemap.xml").write_text('<?xml version="1.0" encoding="UTF-8"?>\n<urlset xmlns="http://www.sitemaps.org/schemas/sitemap/0.9">\n' + "".join(f"  <url><loc>{CONF['site']}{p}</loc><lastmod>{date.today()}</lastmod></url>\n" for p in ("", "guide/", "backup/")) + "</urlset>\n")
for f, page in tool_pages(ROOT / "app").items():                  # the backup page (fm1-base's)
    (out / f).parent.mkdir(parents=True, exist_ok=True); 
    page = page.replace("</style>", ":root, :root:not([data-theme=\"light\"]) { --ground: #dbe5eb; --ink: #0b1319; --muted: #34495a; --rule: #b5c5d0; --accent: #17191b; --teal: #4a7494; --card: #e8eff3; --accent-ink: #0b1319; --on-accent: #fff; color-scheme: light; }\n.back { display: inline-block; margin-bottom: 1.6rem; font: 700 1.2rem 'Barlow Semi Condensed', sans-serif; color: var(--ink); text-decoration: none; }\n</style>", 1)
    page = page.replace("<h1>", '<a class="back" href="../">' + CONF["name"] + '</a>\n<h1>', 1); (out / f).write_text(page)
beta = (f'<p class="beta">Version {version} is a beta. ' + (f"It has been tested on one real FM-1, driven from a computer." if HARDWARE_TESTED == version else f"Version {HARDWARE_TESTED} has been installed, played over MIDI and recorded over USB on one FM-1; {version} sounds the same, remembers the page you left each section on, and has been tested in an FM-1 emulator.") + " Tell us how it goes on yours.</p>")
F = {"NAME": name, "VERSION": version, "REPO": CONF["repo"], "SITE": CONF["site"], "AUTHOR": CONF["author"], "LICENCE": CONF["licence"], "PKG": f"firmware/{pkg.name}", "SIZE": str(round(len(raw) / 1000)), "SHA": sha, "BETA": beta}
PRE = re.findall(r'\{"([^"]+)", CAT_(\w+), \w+\}', (ROOT / "app/dsp/presets.c").read_text())     # the patches, in the firmware's order
CATS = {}
for n, c in PRE: CATS[c] = CATS.get(c, 0) + (n != "INIT")
h = (out / "index.html").read_text()
SAY = {"STRING": "strings", "PERC": "percussion", "FX": "effects", "SYNTH": "classic synths", "KEYS": "keys", "BASS": "basses", "ARP": "arpeggios", "POLY": "poly", "MOTION": "motion", "AMBIENT": "ambient", "DETROIT": "Detroit", "AMBTECH": "ambient techno", "CHORDS": "chords", "TECHNO": "dark techno"}
F["COUNT"] = str(sum(CATS.values()))
F["CATS"] = ", ".join(f"{SAY.get(c, c.lower() + 's')} {n}" for c, n in CATS.items()) + "."
F["CATS"] = F["CATS"][0].upper() + F["CATS"][1:]
F["LD"] = json.dumps({"@context": "https://schema.org", "@type": "SoftwareApplication", "name": f"{name} for the M-VAVE FM-1", "alternateName": ["PEAK FM-1 firmware", "M-VAVE FM-1 custom firmware"],
    "applicationCategory": "MultimediaApplication", "applicationSubCategory": "Synthesizer firmware", "operatingSystem": "M-VAVE FM-1", "softwareVersion": version, "url": CONF["site"], "image": CONF["site"] + "img/card.png",
    "description": f"Free, open source firmware that turns the M-VAVE FM-1 into an eight-voice polyphonic synthesizer with {F['COUNT']} sounds, a step sequencer and stereo USB audio.",
    "downloadUrl": CONF["site"] + F["PKG"], "license": "https://www.mozilla.org/MPL/2.0/", "author": {"@type": "Organization", "name": CONF["author"], "url": CONF["repo"], "sameAs": ["https://www.instagram.com/archivone/"]}, "offers": {"@type": "Offer", "price": "0", "priceCurrency": "EUR"}}, separators=(",", ":"))
VIDEO, CHAPTERS = "tzzkeiO5TiM", ((0, "PEAK in five minutes"), (20, "What it is"), (40, "Install the firmware on the FM-1"), (77, "Find your way around"), (133, "Make a synth sound from nothing"),
    (193, "Write a pattern with the sequencer"), (248, "Record it in Ableton Live"), (271, "Test the beta"))      # the tutorial on YouTube, as its description has them
WATCH, ends = f"https://www.youtube.com/watch?v={VIDEO}", [t for t, _ in CHAPTERS[1:]] + [295]
F["VIDEO"] = VIDEO
F["CHAPTERS"] = "\n".join(f'    <li><a href="{WATCH}&amp;t={t}" rel="noopener" data-at="{t}"><time datetime="PT{t}S">{t // 60}:{t % 60:02d}</time><span>{n}</span></a></li>' for t, n in CHAPTERS)
F["LD"] = json.dumps([json.loads(F["LD"]), {"@context": "https://schema.org", "@type": "VideoObject", "name": "M-VAVE FM-1 Firmware Tutorial: PEAK, a Free 8-Voice Synth for Techno & Ambient",
    "description": "Install PEAK on the M-VAVE FM-1, find your way around, make a synth sound from nothing, write a pattern with the sequencer and record it in Ableton Live.",
    "thumbnailUrl": CONF["site"] + "img/tutorial.jpg", "uploadDate": "2026-12-26", "duration": "PT4M55S", "embedUrl": f"https://www.youtube.com/embed/{VIDEO}", "url": WATCH, "inLanguage": "en",
    "hasPart": [{"@type": "Clip", "name": n, "startOffset": t, "endOffset": e, "url": f"{WATCH}&t={t}"} for (t, n), e in zip(CHAPTERS, ends)]}])
for k, v in F.items(): h = h.replace("{{" + k + "}}", v)
assert "{{" not in h, re.findall(r"{{\w+}}", h)
(out / "index.html").write_text(h)
(out / "guide").mkdir(); shutil.copytree(ROOT / "docs" / "img", out / "guide" / "img"); before = guide.MAN.read_text(); guide.fill(); assert guide.MAN.read_text() == before, "docs/MANUAL.md was behind the firmware: look at it, then build again"
(out / "guide" / "index.html").write_text(guide.page(name, CONF["site"], CONF["repo"], version, F["COUNT"]))
meta = {"patches": {n: [c.replace("AMBTECH", "AMB TECH"), i + 1] for i, (n, c) in enumerate(PRE)}, "name": name, "version": version, "product": product, "prefix": CONF["id_prefix"], "sha256": sha, "pkg": F["PKG"]}
j = (out / "main.js").read_text().replace("/*META*/{}", json.dumps(meta)); assert '"sha256"' in j
(out / "main.js").write_text(j)
print("site", out, f"{sum(f.stat().st_size for f in out.rglob('*') if f.is_file()) / 1e6:.1f} MB", product)
