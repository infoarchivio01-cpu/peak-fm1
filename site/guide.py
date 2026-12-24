"""The guide. The tables of pages, knobs, sounds and MIDI controls come out of the firmware's own sources, so they say what the FM-1 does.
   site/guide.py            writes those tables into docs/MANUAL.md, between its markers
   page(conf, version)      docs/MANUAL.md as a page of the site (site/build.py)"""
import html, re, subprocess
from pathlib import Path
ROOT = Path(__file__).resolve().parents[1]; MAN = ROOT / "docs" / "MANUAL.md"
def cpp(f): return subprocess.run(["cc", "-E", "-P", "-DPLAT_HOST", "-Iapp", "-Iapp/dsp", "-Ifm1-base/include", f], cwd=ROOT, capture_output=True, text=True, check=True).stdout
def body(t, name):
    i = t.index("{", t.index("=", re.search(re.escape(name) + r"\s*\[[^=;]*\]\s*=", t).start())); n = 0
    for j in range(i, len(t)):
        n += {"{": 1, "}": -1}.get(t[j], 0)
        if not n: return t[i + 1:j]
S = lambda x: re.findall(r'"([^"]*)"', x)
def tables():
    A, B = cpp("app/app.c"), cpp("app/dsp/params.c"); P = re.findall(r"P_\w+", re.search(r"enum\s*\{\s*(P_O1RNG.*?)NP\s*\}", A, re.S)[1])
    par = re.findall(r'\{\s*"([^"]*)",\s*(K_\w+),\s*(\d+),\s*([\w \-]+),\s*[\w ]+,\s*(\w+)\s*\}', body(B, "PARAM")); assert len(par) == len(P), (len(par), len(P))
    Q = re.findall(r"Q[A-Z]_\w+", re.search(r"enum\s*\{\s*(QS_STEP = 300.*?)Q_END", A, re.S)[1]); G = "G_BPM G_CLK G_TUNE G_CHAN G_VELC G_USB G_KEYS".split()
    label = {**{p: x[0] for p, x in zip(P, par)}, **dict(zip(Q, S(body(A, "Q_LABEL")))), **dict(zip(G, re.findall(r'"(TEMPO|CLOCK|TUNE|MIDI CH|VEL CURVE|USB OUT|MIDI OUT)", \d', A)))}
    help_ = {**dict(re.findall(r'\[(P_\w+)\] = "([^"]*)"', body(A, "H_P"))), **dict(zip(Q, S(body(A, "H_Q")))), **dict(zip(G, S(body(A, "H_G"))))}
    at = {p: i for i, p in enumerate(P)}; osz = at["P_O2RNG"]; lsz = at["P_L2TYP"] - at["P_L1TYP"]; gsz = at["P_L4TYP"] - at["P_L3TYP"]; esz = at["P_E1A"] - at["P_EAA"]
    for name, a, b, step in (("H_OSC", "P_O1RNG", "P_O3RNG", osz), ("H_ENV", "P_EAA", "P_E2A", esz), ("H_LFO", "P_L1TYP", "P_L2TYP", lsz), ("H_LFOG", "P_L3TYP", "P_L4TYP", gsz)):
        H = S(body(A, name)); [help_.__setitem__(P[i], H[(i - at[a]) % step]) for i in range(at[a], at[b] + step)]
    for i in range(at["P_M1A"], len(P)): help_[P[i]] = S(body(A, "H_SLOT"))[(i - at["P_M1A"]) & 3]
    names = {n: S(body(B, n)) for n in set(re.findall(r"N_\w+", B)) if re.search(n + r"\s*\[\]", B)}; opt = {p: names[x[4]] for p, x in zip(P, par) if x[4] in names}
    opt.update({q: S(body(A, n)) for q, n in dict(QP_DIR="N_DIR", QP_SCALE="N_SCALE", QP_KEYS="N_SKEYS", QT_TOOL="N_TOOL", QT_CLICK="N_CLICK", QC_CHORD="N_CHORD").items()}); opt.update(G_CLK=["OWN", "TEMPO", "TEMPO+SEQ"], G_USB=["MASTER", "FULL"], G_KEYS=["OFF", "KEYS", "KEYS+SEQ"])
    pages = [(t, b, re.findall(r"[PQG][A-Z]?_\w+", ids)) for t, b, ids in re.findall(r'\{\s*((?:"[^"]*"\s*)+),\s*(B_\w+),\s*GX_\w+,\s*[^{]*?,\s*\{([^}]*)\}\s*\}', body(A, "PAGE"))]; pages = [("".join(S(t)), b, i) for t, b, i in pages]
    pre = re.findall(r'\{"([^"]+)", CAT_(\w+), \w+\}', (ROOT / "app/dsp/presets.c").read_text()); cats = S(body(cpp("app/dsp/presets.c"), "CAT_NAME"))
    cc = {int(n): p for n, p in re.findall(r"\[(\d+)\] = (P_\w+) \+ 1", body(cpp("app/dsp/engine.c"), "CC_P"))}
    return label, help_, opt, pages, pre, cats, cc
KEEP = r"\b(lfo|midi|usb|fm|free, slow|off(?=:)|full(?=:)|(?<=on )more)\b|\bsave\b"
def say(h):
    h = re.sub(r"(^|[.] )(\w)", lambda m: m[1] + m[2].upper(), h.lower()); h = re.sub(KEEP, lambda m: m[0].upper(), h, flags=re.I)
    return h + "."
SECT = [("B_HOME", "HOME: the four macros", "", "home"), ("B_SEL", "SEL: the waves", "Where the sound starts. Three oscillators, each with the same pages.", "osc"), ("B_EDIT", "EDIT: the filter and the mix", "ALGORITHM turns the filter's frequency from any page.", "filter"),
        ("B_ENV", "ENV: how a note starts and fades", "The amp envelope shapes the loudness. The two mod envelopes move something else, the filter and the pitch to begin with.", "env"), ("B_LFO", "LFO: what moves by itself, and the matrix", "", "matrix"),
        ("B_FX", "FX: echo, room, colour", "", "fx"), ("B_ARP", "ARP: chords played note by note", "", "arp"), ("B_SEQ", "SEQ: your own sequences", "", "stepkeys"), ("B_GLO", "GLO: voices, chords, settings", "The settings here belong to the FM-1, not to the patch. The voice, unison and glide pages belong to the patch.", "")]
LONG = {"MORE": "wavetables", "SOURCE A": None, "SOURCE B": None, "DEST": None, "SYNC": "OFF, or a time from 64 beats to a fraction of one", "RATE": "from 8 beats to a fraction of one", "DIVISION": "from 8 beats to a fraction of one"}
def reference():
    label, help_, opt, pages, pre, cats, cc = tables(); o = {}
    def title(t):
        for a, b in ((r"^(OSCILLATOR|OSC) 1\b(.*)", r"\1 1, 2, 3\2"), (r"^MOD ENVELOPE 1(.*)", r"MOD ENVELOPE 1, 2\1"), (r"^LFO 1(.*)", r"LFO 1, 2\1"), (r"^LFO 3$", "LFO 3, 4"), (r"^FX MATRIX 1$", "FX MATRIX 1 to 4"), (r"^MATRIX 1$", "MATRIX 1 to 16")):
            if re.match(a, t): return re.sub(a, b, t)
        return None if re.match(r"^(OSCILLATOR|OSC) [23]\b|^MOD ENVELOPE 2|^LFO [24]\b|^(FX )?MATRIX \d+$", t) else t
    def choices(i):
        v = opt.get(i)
        if not v or v == ["OFF", "ON"]: return ""
        k = LONG.get(label[i], "") if len(v) > 12 else ""
        return "" if k is None else f" {'Choices' if not k or k == 'wavetables' else 'Set to'}: {k if k and k != 'wavetables' else ', '.join(v)}."
    r = []
    for btn, head, intro, img in SECT:
        r += [f"### {head}", ""] + ([f"![{head.split(':')[0]} on the screen](img/screen-{img}.png)", ""] if img else []) + ([intro, ""] if intro else []) + ["| Page | Knob | Control | What it does |", "| --- | --- | --- | --- |"]
        for t, b, ids in pages:
            if b != btn or not (t2 := title(t)): continue
            first = f"**{t2}**" if t != "PEAK" else "**HOME**"
            for k, i in enumerate(ids):
                if i == "G_NONE": continue
                n = "TUNE" if i == "QO_TUNE1" and t.startswith("OSC") else label[i]; n = n if not (t.startswith("OSCILLATOR 1") and n == "OSC 1") else "OSC 1, 2, 3"; h = help_[i]
                h = re.sub(r"(OSCILLATOR|MOD ENVELOPE|LFO) 1\b", r"\1 1", h); h = "HOW LOUD IT IS" if n == "OSC 1, 2, 3" else h
                r.append(f"| {first} | {k + 1} | {n} | {say(h)}{choices(i)} |"); first = ""
        r.append("")
    r += ["### What the matrix can use and move", "", "A slot multiplies source A by source B and sends the result, by DEPTH, to its destination. LFO1+ goes up from zero; LFO1+- goes both ways. DIRECT means a steady full value.", "",
          "**Sources:** " + ", ".join(opt["P_M1A"]) + ".", "", "**Destinations:** " + ", ".join(opt["P_M1D"]) + ".", "", "**Destinations of the effects matrix:** " + ", ".join(opt["P_X1D"]) + ".", ""]; o["pages"] = "\n".join(r)
    keys = list(dict.fromkeys(c for _, c in pre)); r = ["The number is the one on the screen. For MIDI Program Change see below.", ""]
    for c, nm in zip(keys, cats): L = [(i + 1, n) for i, (n, k) in enumerate(pre) if k == c and n != "INIT"]; r += [f"**{nm}**", "", ", ".join(f"{n} {i}" for i, n in L) + ".", ""] if L else []
    o["sounds"] = "\n".join(r); where = {}
    for t, _, ids in pages: [where.setdefault(i, t) for i in ids]
    fixed = {1: "Mod wheel: vibrato", 2: "Breath, for the matrix", 11: "Expression", 32: "Bank Select, before a Program Change", 64: "Sustain pedal", 74: "Filter: FREQ, as CC 29", 114: "ANIMATE 1", 115: "ANIMATE 2", 120: "All sound off", 123: "All notes off"}
    def nm(p):
        m = re.match(r"P_O(\d)FIN", p); return f"Osc {m[1]}: FINE" if m else "Filter: FREQ" if p == "P_FRQ" else where[p].capitalize().replace("Lfo", "LFO").replace("Osc ", "Osc ") + ": " + label[p]
    L = sorted({**{n: nm(p) for n, p in cc.items()}, **fixed}.items()); h = -(-len(L) // 2); r = ["| CC | Control | CC | Control |", "| --- | --- | --- | --- |"] + [f"| {L[i][0]} | {L[i][1]} | " + (f"{L[i + h][0]} | {L[i + h][1]} |" if i + h < len(L) else " | |") for i in range(h)]; o["cc"] = "\n".join(r) + "\n"
    return o
def fill():
    s = MAN.read_text()
    for k, t in reference().items():
        a, b = f"<!-- {k}: made by site/guide.py -->", f"<!-- /{k} -->"; assert s.count(a) == s.count(b) == 1, k; s = s[:s.index(a) + len(a)] + "\n\n" + t.strip() + "\n\n" + s[s.index(b):]
    MAN.write_text(s)
def inline(t):
    t = html.escape(t, quote=False); t = re.sub(r"`([^`]+)`", r"<code>\1</code>", t); t = re.sub(r"!\[([^\]]*)\]\(([^)]+)\)", r'<img src="\2" alt="\1" width="240" height="240" loading="lazy">', t)
    t = re.sub(r"(?<!\!)\[([^\]]+)\]\(([^)]+)\)", r'<a href="\2">\1</a>', t); return re.sub(r"\*\*([^*]+)\*\*", r"<strong>\1</strong>", t)
def slug(t): return re.sub(r"[^a-z0-9]+", "-", t.lower()).strip("-")
def render(md):
    out, toc, L, i = [], [], re.sub(r"<!--.*?-->\n?", "", md).split("\n"), 0
    while i < len(L):
        l = L[i]
        if not l.strip(): i += 1; continue
        if m := re.match(r"(#+) (.*)", l):
            n = len(m[1]); s = slug(m[2]); toc += [(n, m[2], s)] if n in (2, 3) else []; out.append(f'<h{n} id="{s}">{inline(m[2])}</h{n}>'); i += 1
        elif l.startswith("    "):
            j = i
            while j < len(L) and L[j].startswith("    "): j += 1
            out.append("<pre><code>" + html.escape("\n".join(x[4:] for x in L[i:j])) + "</code></pre>"); i = j
        elif l.startswith("|"):
            j = i
            while j < len(L) and L[j].startswith("|"): j += 1
            R = [[c.strip() for c in x.strip().strip("|").split("|")] for x in L[i:j]]; out.append('<div class="scroll"><table><thead><tr>' + "".join(f"<th>{inline(c)}</th>" for c in R[0]) + "</tr></thead><tbody>" + "".join(f"<tr{' class=first' if r[0] else ''}>" + "".join(f"<td>{inline(c)}</td>" for c in r) + "</tr>" for r in R[2:]) + "</tbody></table></div>"); i = j
        elif m := re.match(r"(- |\d+\. )", l):
            tag = "ul" if m[1] == "- " else "ol"; items = []
            while i < len(L) and L[i].strip():
                if re.match(r"(- |\d+\. )", L[i]): items.append(re.sub(r"^(- |\d+\. )", "", L[i]))
                else: items[-1] += " " + L[i].strip()
                i += 1
            out.append(f"<{tag}>" + "".join(f"<li>{inline(x)}</li>" for x in items) + f"</{tag}>")
        else:
            p = []
            while i < len(L) and L[i].strip() and not re.match(r"[#|]|- |\d+\. |    ", L[i]): p.append(L[i].strip()); i += 1
            t = " ".join(p); out.append(f'<div class="shots">{inline(t)}</div>' if t.startswith("![") else f"<p>{inline(t)}</p>")
    return "\n".join(out), toc
def page(name, site, repo, version, count):
    body_, toc = render(MAN.read_text()); body_ = body_.replace(f'href="{site}', 'href="../').replace('href="../"', 'href="../"'); nav = []
    for n, t, s in toc: nav.append(f'<li class="l{n}"><a href="#{s}">{html.escape(t.split(":")[0] if n == 3 else t)}</a></li>')
    d = f"The complete guide to {name}, free firmware for the M-VAVE FM-1: every button and knob, the step sequencer, all {count} sounds, MIDI control numbers and Ableton Live setup."
    return f"""<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>{name} guide: every control of the M-VAVE FM-1 synth firmware</title>
<meta name="description" content="{d}">
<link rel="canonical" href="{site}guide/">
<meta property="og:type" content="article">
<meta property="og:url" content="{site}guide/">
<meta property="og:title" content="{name}: the complete guide">
<meta property="og:description" content="{d}">
<meta property="og:image" content="{site}img/card.png">
<link rel="icon" href="../img/icon.svg" type="image/svg+xml">
<link rel="stylesheet" href="../fonts/fonts.css">
<link rel="stylesheet" href="../style.css">
</head>
<body class="guide">
<a class="skip" href="#text">Skip to the guide</a>
<header class="top">
  <a class="mark" href="../">{name}</a>
  <nav aria-label="Site"><a href="../#install">Install</a><a href="../backup/">Backup</a><a href="{repo}">Source</a><a href="../#support">Follow and support</a></nav>
</header>
<div class="book">
  <details class="toc" open><summary>Contents</summary><nav aria-label="Contents"><ul>{"".join(nav)}</ul></nav></details>
  <main id="text">
{body_}
  </main>
</div>
<script>if (matchMedia("(max-width: 60rem)").matches) document.querySelector(".toc").open = false;</script>
</body>
</html>
"""
if __name__ == "__main__": fill(); print(MAN, len(MAN.read_text().split()), "words")
