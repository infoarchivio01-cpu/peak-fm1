// The page: the drawn FM-1 and its live screen, the demos, the browser try-out, and the installer.
// The update protocol is fm1-base's (fm1ota.js, fm1pkg.js, fm1ports.js: MPL-2.0).
import { Updater, IS_MVAVE_LOADER } from "./fm1ota.js";
import { productOf, logicalImage, checkUfw, ufwEntries, stockChecksum, sha256hex } from "./fm1pkg.js";

const META = {"patches": {"ALPENGLOW": ["PAD", 1], "SOFT SNOW": ["PAD", 2], "HIGH CHOIR": ["PAD", 3], "PULSE CLOUD": ["PAD", 4], "WIDE VALLEY": ["PAD", 5], "DARK RIDGE": ["PAD", 6], "ICE LAKE": ["PAD", 7], "OLD POLAROID": ["PAD", 8], "HUMAN AIR": ["PAD", 9], "CLEAR DAWN": ["PAD", 10], "NORTH FACE": ["AMBIENT", 11], "SLOW SUNRISE": ["AMBIENT", 12], "WIND CHAPEL": ["AMBIENT", 13], "DISTANT KEYS": ["AMBIENT", 14], "PURE LIGHT": ["AMBIENT", 15], "DEEP FJORD": ["AMBIENT", 16], "CATHEDRAL": ["AMBIENT", 17], "WORN TAPE": ["AMBIENT", 18], "AURORA": ["AMBIENT", 19], "THIN AIR": ["AMBIENT", 20], "SNOWFALL": ["AMBIENT", 21], "FOG BANK": ["TEXTURE", 22], "BROKEN GLASS": ["TEXTURE", 23], "INSECTARIUM": ["TEXTURE", 24], "RUST": ["TEXTURE", 25], "RAIN ON TIN": ["TEXTURE", 26], "MOSS": ["TEXTURE", 27], "CROWD GHOSTS": ["TEXTURE", 28], "GRAIN CLOUD": ["TEXTURE", 29], "SWARM": ["TEXTURE", 30], "CAVE WATER": ["TEXTURE", 31], "BROKEN MOTOR": ["TEXTURE", 32], "BEDROCK": ["DRONE", 33], "OVERTONES": ["DRONE", 34], "POWER LINE": ["DRONE", 35], "SINE TEMPLE": ["DRONE", 36], "BLACK METAL": ["DRONE", 37], "PIPE HALL": ["DRONE", 38], "ENGINE ROOM": ["DRONE", 39], "HORIZON": ["DRONE", 40], "TECTONIC": ["DRONE", 41], "BREATH GATE": ["MOTION", 42], "TIDE POOLS": ["MOTION", 43], "WAVE WALK": ["MOTION", 44], "TURNING": ["MOTION", 45], "STEP FILTER": ["MOTION", 46], "PULSAR": ["MOTION", 47], "UNDERTOW": ["MOTION", 48], "TWO MOONS": ["MOTION", 49], "SILK STRINGS": ["STRING", 50], "STRING SECT": ["STRING", 51], "SOLO CELLO": ["STRING", 52], "DARK STRINGS": ["STRING", 53], "PIZZICATO": ["STRING", 54], "HIGH STRINGS": ["STRING", 55], "POLY BRASS": ["POLY", 56], "CHORUS POLY": ["POLY", 57], "WARM POLY": ["POLY", 58], "BRASS SWELL": ["POLY", 59], "SQUARE POLY": ["POLY", 60], "DUSTY POLY": ["POLY", 61], "WIDE SAWS": ["POLY", 62], "FIFTHS": ["POLY", 63], "RESO POLY": ["POLY", 64], "SOFT PULSE": ["POLY", 65], "PLAIN SAW": ["SYNTH", 66], "PLAIN SQUARE": ["SYNTH", 67], "OCTAVES": ["SYNTH", 68], "SYNC SWEEP": ["SYNTH", 69], "HOOVER": ["SYNTH", 70], "SUPER SAW": ["SYNTH", 71], "PULSE WIDTH": ["SYNTH", 72], "RING TONE": ["SYNTH", 73], "UNISON": ["SYNTH", 74], "VOX SYNTH": ["SYNTH", 75], "OFF THE MAP": ["SYNTH", 76], "MUTANT": ["SYNTH", 77], "INIT": ["SYNTH", 78], "TINE PIANO": ["KEYS", 79], "DRAWBARS": ["KEYS", 80], "CLAV": ["KEYS", 81], "DARK PIANO": ["KEYS", 82], "REED PIANO": ["KEYS", 83], "HOUSE ORGAN": ["KEYS", 84], "TOY PIANO": ["KEYS", 85], "CHOIR KEYS": ["KEYS", 86], "FM BELLS": ["BELL", 87], "MUSIC BOX": ["BELL", 88], "SOFT MALLET": ["BELL", 89], "CHURCH BELL": ["BELL", 90], "CRYSTAL": ["BELL", 91], "GAMELAN": ["BELL", 92], "ICE CHIMES": ["BELL", 93], "VIBES": ["BELL", 94], "HARP DUST": ["PLUCK", 95], "KALIMBA": ["PLUCK", 96], "NYLON": ["PLUCK", 97], "GLASS PLUCK": ["PLUCK", 98], "ANALOG PLUCK": ["PLUCK", 99], "DEEP PLUCK": ["PLUCK", 100], "TRANCE PLUCK": ["PLUCK", 101], "WATER DROP": ["PLUCK", 102], "KOTO": ["PLUCK", 103], "MUTED": ["PLUCK", 104], "SOLO SAW": ["LEAD", 105], "SYNC LEAD": ["LEAD", 106], "SUPER WIDE": ["LEAD", 107], "WHISTLE": ["LEAD", 108], "SQUARE ONE": ["LEAD", 109], "TALKER": ["LEAD", 110], "FILTER SING": ["LEAD", 111], "SCREAM": ["LEAD", 112], "PORTA SOLO": ["LEAD", 113], "FOLD LEAD": ["LEAD", 114], "IRON THROAT": ["LEAD", 115], "WAREHOUSE": ["BASS", 116], "ACID LINE": ["BASS", 117], "SUB TONE": ["BASS", 118], "REESE": ["BASS", 119], "RUBBER": ["BASS", 120], "GRINDER": ["BASS", 121], "CONCRETE": ["BASS", 122], "DEEP PULSE": ["BASS", 123], "SYNC BASS": ["BASS", 124], "FM BASS": ["BASS", 125], "DUB SUB": ["BASS", 126], "GROWL": ["BASS", 127], "TITAN": ["BASS", 128], "NIGHT DRIVE": ["ARP", 129], "ACID CLIMB": ["ARP", 130], "FM RAIN": ["ARP", 131], "TUNNEL": ["ARP", 132], "GLASS STAIRS": ["ARP", 133], "TRANCE GATE": ["ARP", 134], "DUB ENGINE": ["ARP", 135], "MODULAR": ["ARP", 136], "SLOW ORBIT": ["ARP", 137], "MACHINE": ["ARP", 138], "HYPNO": ["ARP", 139], "BERLIN": ["ARP", 140], "DUB CHORD": ["STAB", 141], "RAVE STAB": ["STAB", 142], "DETROIT": ["STAB", 143], "BASIC DUB": ["STAB", 144], "HARD FIFTH": ["STAB", 145], "ORGAN STAB": ["STAB", 146], "SMOKE CHORD": ["STAB", 147], "LASER STAB": ["STAB", 148], "FM STAB": ["STAB", 149], "BIG ROOM": ["STAB", 150], "LOW TOM": ["PERC", 151], "HARD KICK": ["PERC", 152], "LONG KICK": ["PERC", 153], "SNARE": ["PERC", 154], "CLAP": ["PERC", 155], "CLOSED HAT": ["PERC", 156], "OPEN HAT": ["PERC", 157], "RIM": ["PERC", 158], "COWBELL": ["PERC", 159], "SHAKER": ["PERC", 160], "ZAP": ["PERC", 161], "METAL HIT": ["PERC", 162], "WOOD BLOCK": ["PERC", 163], "RISER": ["FX", 164], "DOWNFALL": ["FX", 165], "ROBOT TALK": ["FX", 166], "IMPACT": ["FX", 167], "LIFT OFF": ["FX", 168], "SPACE WIND": ["FX", 169], "SIREN": ["FX", 170], "GLITCH": ["FX", 171], "REWIND": ["FX", 172], "ALARM": ["FX", 173], "METEOR": ["FX", 174], "DEEP SPACE": ["FX", 175], "NIGHT SHIFT": ["DETROIT", 176], "ASSEMBLY": ["DETROIT", 177], "CITY STRINGS": ["DETROIT", 178], "SKYLINE": ["DETROIT", 179], "STEEL TINES": ["DETROIT", 180], "FOUNDRY": ["DETROIT", 181], "UNDERPASS": ["DETROIT", 182], "CHROME BASS": ["DETROIT", 183], "TOMORROW": ["DETROIT", 184], "NEON KEYS": ["DETROIT", 185], "SATELLITE": ["DETROIT", 186], "WARM MACHINE": ["DETROIT", 187], "BLEEP RELAY": ["DETROIT", 188], "TUNNEL STAB": ["DETROIT", 189], "BLUE HOUR": ["DETROIT", 190], "GLIDE LINE": ["DETROIT", 191], "VOLTAGE": ["DETROIT", 192], "FREIGHT YARD": ["DETROIT", 193], "HEAT VENT": ["DETROIT", 194], "SUNDAY 6 AM": ["DETROIT", 195], "HARBOUR FOG": ["AMB TECH", 196], "BASALT": ["AMB TECH", 197], "SLOW TRAIN": ["AMB TECH", 198], "UNDER ICE": ["AMB TECH", 199], "LICHEN": ["AMB TECH", 200], "NORTH SEA": ["AMB TECH", 201], "WARM STATIC": ["AMB TECH", 202], "GHOST CHORD": ["AMB TECH", 203], "PULSE DRIFT": ["AMB TECH", 204], "MOONLIT PIER": ["AMB TECH", 205], "TAPE COAST": ["AMB TECH", 206], "DEEP CURRENT": ["AMB TECH", 207], "AFTERGLOW": ["AMB TECH", 208], "CONCRETE SEA": ["AMB TECH", 209], "LOW ORBIT": ["AMB TECH", 210], "COLD BREATH": ["AMB TECH", 211], "FAR SIGNAL": ["AMB TECH", 212], "VELVET LOOP": ["AMB TECH", 213], "GLACIER": ["AMB TECH", 214], "PEAT": ["AMB TECH", 215], "MIN7 PAD": ["CHORDS", 216], "MAJ7 PAD": ["CHORDS", 217], "SUS2 PAD": ["CHORDS", 218], "OPEN MINOR": ["CHORDS", 219], "OPEN MAJOR": ["CHORDS", 220], "NINTH SKY": ["CHORDS", 221], "SUS4 STRINGS": ["CHORDS", 222], "CHORD SWELL": ["CHORDS", 223], "MINOR STAB": ["CHORDS", 224], "MAJOR STAB": ["CHORDS", 225], "MIN7 HOUSE": ["CHORDS", 226], "MIN9 STAB": ["CHORDS", 227], "MAJ7 STAB": ["CHORDS", 228], "QUARTAL": ["CHORDS", 229], "RAVE MINOR": ["CHORDS", 230], "DUB MIN7": ["CHORDS", 231], "DUB SUS": ["CHORDS", 232], "MIN7 KEYS": ["CHORDS", 233], "MAJ7 KEYS": ["CHORDS", 234], "MIN6 ORGAN": ["CHORDS", 235], "GLASS MIN9": ["CHORDS", 236], "MINOR PLUCK": ["CHORDS", 237], "MIN7 PULSE": ["CHORDS", 238], "SUS2 GATE": ["CHORDS", 239], "CLUB KICK": ["TECHNO", 240], "RUMBLE": ["TECHNO", 241], "ROLLER": ["TECHNO", 242], "GRINDSTONE": ["TECHNO", 243], "HOLLOW": ["TECHNO", 244], "IRON LOOP": ["TECHNO", 245], "SIGNAL": ["TECHNO", 246], "BLACK STAB": ["TECHNO", 247], "DEAD ECHO": ["TECHNO", 248], "TURBINE": ["TECHNO", 249], "SMOKE ROOM": ["TECHNO", 250], "PRESSURE": ["TECHNO", 251], "CELLAR TOM": ["TECHNO", 252], "STROBE": ["TECHNO", 253], "METAL SHEET": ["TECHNO", 254], "LAST ROOM": ["TECHNO", 255]}, "name": "PEAK", "version": "0.17", "product": "FM-1_58001700", "prefix": "FM-1_58", "sha256": "24aa04f074830a13e4ba9b63fd597fbea617db11003f5c6473cd4e115ea4889e", "pkg": "firmware/peak-0.17.fwsc"};
const $ = (id) => document.getElementById(id);
const calm = matchMedia("(prefers-reduced-motion: reduce)").matches;

/* ---- the instrument, drawn to the FM-1's proportions ---- */
(() => {
  const r = (x, y, w, h, q, f, more = "") => `<rect x="${x}" y="${y}" width="${w}" height="${h}" rx="${q}" fill="${f}" ${more}/>`;
  const c = (x, y, w, h, q, f, more) => r(x - w / 2, y - h / 2, w, h, q, f, more);
  const t = (x, y, s, z, f = "#e8edf0") => `<text x="${x}" y="${y}" font-size="${z}" fill="${f}" text-anchor="middle">${s}</text>`;
  const knob = (x, y, n, a) => t(x, y - 28, n, 9.5, "#c9d1d6") + `<circle cx="${x}" cy="${y}" r="18" fill="#0a0b0c"/><circle cx="${x}" cy="${y}" r="13.5" fill="#33373b"/>` +
    `<path d="M${x} ${y - 5}V${y - 13}" stroke="#f3f6f8" stroke-width="2.4" stroke-linecap="round" transform="rotate(${a} ${x} ${y})"/>`;
  let s = r(0, 0, 756, 452, 44, "url(#b)", 'stroke="#0c0d0e" stroke-width="1.5"') + r(194, 32, 180, 180, 21, "#050607");
  [["Master", 59, 71, -130], ["Select", 142, 71, 0], ["Presets", 59, 149, 30], ["Algorithm", 142, 149, 65], ["Knob1", 427, 71, 0], ["Knob2", 512, 71, 20], ["Knob3", 597, 71, 95], ["Knob4", 683, 71, -30]]
    .forEach(([n, x, y, a]) => { s += knob(x, y, n, a); });
  s += r(402, 124, 304, 107, 11, "#0d0e0f") + r(40, 192, 124, 39, 9, "#0d0e0f");
  const B = ["FX", "SEL", "ENV", "LFO", "EDIT", "GLO", "HOME", "SAVE", "ARP", "SEQ", "PLAY", "REC"], X = [436, 484, 531, 579, 626, 674];
  B.forEach((n, i) => { const lit = n === "HOME", y = i < 6 ? 154 : 201; s += c(X[i % 6], y, 41, 39, 7, lit ? "#ff7d14" : "#1d1f21", 'stroke="#000"') + t(X[i % 6], y + 3.5, n, 9.5, lit ? "#170a00" : "#eef2f4"); });
  s += c(74, 211, 46, 25, 6, "#1d1f21", 'stroke="#000"') + t(74, 214.5, "OCT−", 9) + c(132, 211, 46, 25, 6, "#1d1f21", 'stroke="#000"') + t(132, 214.5, "OCT+", 9);
  s += r(25, 258, 705, 166, 17, "#101112");
  const key = (x, y, h, k) => { s += c(x, y, 37, h, 18.5, "#1b1c1e", 'stroke="#000" stroke-width="1.5"') + `<path data-k="${k}" d="M${x} ${y - 19}V${y + 19}" stroke="#f3f6f8" stroke-width="3.6" stroke-linecap="round"/>`; };
  const BK = [1, 3, 5, 8, 10, 13, 15, 17, 20, 22, 25], WK = [0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26];
  [77, 121, 164, 250, 293, 378, 421, 465, 550, 593, 679].forEach((x, i) => key(x, 303, 68, BK[i]));
  WK.forEach((k, i) => key(56 + i * 42.9, 377, 71, k));
  $("unit").insertAdjacentHTML("afterbegin", `<svg viewBox="0 0 756 452" aria-hidden="true" font-family="Barlow Semi Condensed, sans-serif" font-weight="600"><defs><linearGradient id="b" x2="0.25" y2="1"><stop stop-color="#4b5055"/><stop offset="1" stop-color="#2d3135"/></linearGradient></defs>${s}</svg>`);
})();

/* ---- its screen: the firmware's own HOME page, or what an install is doing ---- */
const CH = {                             /* where each patch comes in, in seconds */
  ambient: [[0, "ALPENGLOW"], [8, "NORTH FACE"], [19, "HIGH CHOIR"], [29, "AURORA"], [39, "SNOWFALL"], [53, "CROWD GHOSTS"], [63, "DARK RIDGE"], [74, "INSECTARIUM"], [83, "SINE TEMPLE"], [96, "PURE LIGHT"]],
  techno: [[0, "NIGHT DRIVE"], [8, "DUB ENGINE"], [18, "ACID CLIMB"], [26, "TRANCE GATE"], [35, "TUNNEL"], [43, "MODULAR"], [52, "GLASS STAIRS"], [62, "DUB CHORD"], [67, "DETROIT"], [71, "REESE"], [76, "WAREHOUSE"], [77, "FM RAIN"]],
  detroit: [[0, "NIGHT SHIFT"], [4, "CITY STRINGS"], [11, "FOUNDRY"], [13, "CHROME BASS"], [15.5, "WARM MACHINE"], [22.5, "BLUE HOUR"], [26.5, "TUNNEL STAB"], [30.5, "SATELLITE"], [35.5, "SUNDAY 6 AM"]],
  ambtech: [[0, "HARBOUR FOG"], [9, "SLOW TRAIN"], [18, "PULSE DRIFT"], [27, "GHOST CHORD"], [34, "VELVET LOOP"], [41, "LOW ORBIT"], [51, "MOONLIT PIER"], [58, "AFTERGLOW"]],
  poly: [[0, "CHORUS POLY"], [3, "KALIMBA"], [5, "GLASS PLUCK"], [10, "STRING SECT"], [15, "VIBES"], [18, "SUPER SAW"], [22, "REED PIANO"], [25, "HOOVER"], [27, "WAVE WALK"], [35, "CHURCH BELL"], [40, "BERLIN"]],
  seq: [[0, "ACID LINE"], [11.6, "FM BELLS"], [16.6, "GLASS PLUCK"], [23.8, "BASIC DUB"], [33.4, "TITAN"]],
  loop: [[0, "WIND CHAPEL"], [1.4, "DUB CHORD"], [7.6, "WAREHOUSE"], [17, "GLASS PLUCK"]],
};
const lcd = { cat: "PAD", num: 1, name: "ALPENGLOW", voices: 0, status: null };
const NR = 9, NX = 60;
/* at rest: a range of hills, always the same one */
const ridge = Array.from({ length: NR }, (_, r) => Float32Array.from({ length: NX }, (_, x) => {
  const u = x / (NX - 1), w = Math.sin(Math.PI * u) ** 2, a = 0.62 - r * 0.035;
  return w * a * Math.abs(Math.sin(u * (7 + r * 1.3) + r * 2.1) * 0.62 + Math.sin(u * 17.3 + r * 4.7) * 0.28 + Math.sin(u * 41 + r) * 0.1) * 44;
}));
function drawScreen(cv, big) {
  const g = cv.getContext("2d"), T = "#f4f8fc", S = "#5c84a4", L = "#2c3c4c", G = "#96a6b4", O = "#ff8010";
  const font = (px, w = 700) => { g.font = `${w} ${px}px "Barlow Semi Condensed", sans-serif`; };
  const text = (s, x, y, c, al = "left") => { g.fillStyle = c; g.textAlign = al; g.fillText(s, x, y); };
  g.setTransform(2, 0, 0, 2, 0, 0);
  g.fillStyle = "#000"; g.fillRect(0, 0, 240, 240);
  g.fillStyle = S; g.fillRect(0, 0, 240, 2);
  const st = big ? lcd.status : null;
  if (st) {
    font(15); text(st.head, 8, 20, O);
    font(st.title.length > 12 ? 23 : 30); text(st.title, 8, 56, T);
    font(13, 600); (st.lines || []).forEach((l, i) => text(l, 8, 84 + i * 18, G));
    if (st.pct != null) { font(54); text(`${Math.round(st.pct)}%`, 120, 176, T, "center"); g.fillStyle = L; g.fillRect(8, 200, 224, 10); g.fillStyle = O; g.fillRect(8, 200, 224 * st.pct / 100, 10); return; }
  } else {
    font(15); text(lcd.cat, 8, 20, O); const n = g.measureText(lcd.cat).width; font(12, 600); text(String(lcd.num), 16 + n, 20, G); text("120", 232, 20, G, "right");
    font(31); text(lcd.name, 8, 55, T);
    for (let i = 0; i < 8; i++) { g.fillStyle = i < lcd.voices ? O : L; g.fillRect(8 + i * 13, 68, 9, 5); }
  }
  for (let r = NR - 1; r >= 0; r--) {
    const base = 163 - r * 6, inset = r * 5, wd = 240 - 2 * inset;
    g.beginPath(); g.moveTo(inset, base + 2);
    for (let x = 0; x < NX; x++) g.lineTo(inset + (x * wd) / (NX - 1), base - (ridge[r][x] * (NR + 3 - r)) / (NR + 3));
    g.lineTo(240 - inset, base + 2); g.fillStyle = "#000"; g.fill();
    g.beginPath(); for (let x = 0; x < NX; x++) g.lineTo(inset + (x * wd) / (NX - 1), base - (ridge[r][x] * (NR + 3 - r)) / (NR + 3));
    g.strokeStyle = r === 0 ? O : r < 3 ? T : r < 6 ? S : L; g.lineWidth = 1.2; g.stroke();
  }
  g.fillStyle = S; g.fillRect(0, 168, 240, 1);
  ["TIMBRE", "MOTION", "SPACE", "SOFT"].forEach((l, i) => {
    const x = 30 + 60 * i; font(12, 600); text(l, x, 184, G, "center");
    g.beginPath(); g.arc(x, 204, 14.5, Math.PI * 0.75, Math.PI * 2.25); g.strokeStyle = L; g.lineWidth = 3.4; g.stroke();
    g.fillStyle = T; g.fillRect(x - 1, 193, 2, 7); font(14, 600); text("0", x, 234, T, "center");
  });
}
const draw = () => { drawScreen($("lcd"), false); drawScreen($("lcd2"), true); };
document.fonts.load('700 31px "Barlow Semi Condensed"').then(draw, draw);
Promise.all([document.fonts.load('600 12px "Barlow Semi Condensed"'), document.fonts.ready]).then(draw, draw);

/* ---- the demos: the screen moves with what is heard ---- */
const audio = $("audio");
let demo = null, an = null, wave = null, raf = 0, last = 0;
const mmss = (s) => `${Math.floor(s / 60)}:${String(Math.floor(s % 60)).padStart(2, "0")}`;
for (const k of Object.keys(CH))
  for (const [t, name] of $("ch-" + k) ? CH[k] : []) {
    const li = document.createElement("li"), b = document.createElement("button");
    b.type = "button"; b.dataset.t = t;
    b.innerHTML = `<time>${mmss(t)}</time><span>${(name[0] + name.slice(1).toLowerCase()).replace(/^Fm /, "FM ")}</span>`;
    b.addEventListener("click", () => playFrom(k, t));
    li.append(b); $("ch-" + k).append(li);
  }
function frame(now) {
  raf = requestAnimationFrame(frame);
  if (now - last < (calm ? 400 : 70)) return;
  last = now;
  an.getFloatTimeDomainData(wave);
  let z = 0; while (z < wave.length / 2 && !(wave[z] <= 0 && wave[z + 1] > 0)) z++;
  ridge.unshift(ridge.pop());
  for (let x = 0; x < NX; x++) ridge[0][x] = Math.sin(Math.PI * (x + 0.5) / NX) ** 2 * Math.min(Math.abs(wave[z + x * 8] || 0) * 95, 52);
  const c = CH[demo].filter(([t]) => t <= audio.currentTime + 0.3).pop();
  lcd.name = c[1]; [lcd.cat, lcd.num] = META.patches[c[1]]; lcd.voices = demo === "ambient" ? 4 : 3;
  document.querySelectorAll(".tracks button").forEach((b) => b.toggleAttribute("aria-current", b.closest("ol").id === "ch-" + demo && +b.dataset.t === c[0]));
  draw();
}
async function playFrom(k, t) {
  if (!an) {
    const ac = new AudioContext(); an = ac.createAnalyser(); an.fftSize = 2048; wave = new Float32Array(2048);
    ac.createMediaElementSource(audio).connect(an); an.connect(ac.destination);
  }
  an.context.resume();
  if (demo !== k) { audio.src = `audio/${k}.m4a`; demo = k; audio.load(); }
  if (t != null) {                       /* a place in the demo: only once its length is known */
    if (audio.readyState < 1) await new Promise((r) => audio.addEventListener("loadedmetadata", r, { once: true }));
    audio.currentTime = t;
  }
  await audio.play();
}
document.querySelectorAll("[data-demo]").forEach((b) => b.addEventListener("click", () => {
  if (demo === b.dataset.demo && !audio.paused) audio.pause(); else playFrom(b.dataset.demo, null);
}));
const reflect = () => {
  const on = !audio.paused && !audio.ended;
  document.querySelectorAll("[data-demo]").forEach((b) => b.setAttribute("aria-pressed", on && b.dataset.demo === demo));
  cancelAnimationFrame(raf);
  if (on) raf = requestAnimationFrame(frame); else { lcd.voices = 0; draw(); }
};
["play", "pause", "ended"].forEach((e) => audio.addEventListener(e, reflect));

/* ---- try it: the package itself, in fm1-emu's emulated FM-1 ---- */
$("try").addEventListener("click", () => {
  audio.pause();
  const url = new URL(META.pkg, location.href), box = $("demobox");
  if (url.protocol === "https:") {
    const f = document.createElement("iframe");
    f.title = `${META.name} on an emulated FM-1`; f.allow = "autoplay; midi";
    f.src = `https://joakimeriksson.github.io/fm1-emu/?embed=1&name=${encodeURIComponent(META.name)}&package=${encodeURIComponent(url.href)}`;
    box.replaceChildren(f);
  } else box.innerHTML = "<p>The browser demo loads the package from this page's public address, so it starts working once the page is online.</p>";
  $("demo").showModal();
});
$("democlose").addEventListener("click", () => $("demo").close());
$("demo").addEventListener("close", () => $("demobox").replaceChildren());

/* ---- the installer ---- */
const IS_OTA = (id) => /^ota-/i.test(id.model);
const REPLACES = $("replaces").textContent;                /* over another firmware: its sounds go */
let midi = null, image = null, busy = false, stock = null, found = null;
let picked = []; try { picked = JSON.parse(localStorage.getItem("fm1-ports") || "[]").filter((x) => typeof x === "string"); } catch (_) { /* none */ }
const updater = () => { const u = new Updater(midi); picked.forEach((n) => u.allow(n)); return u; };
const remember = (names) => { for (const n of names) if (!picked.includes(n)) picked.push(n); try { localStorage.setItem("fm1-ports", JSON.stringify(picked)); } catch (_) { /* this visit only */ } };
const screen = (head, title, lines, pct) => { lcd.status = head ? { head, title, lines, pct } : null; draw(); };
const say = (t) => { $("alert").textContent = ""; $("status").textContent = t; };
const oops = (t) => { $("status").textContent = ""; $("alert").textContent = t; };
const FAIL = {
  notfound: "The FM-1 did not answer. Check the cable, close other music apps, and press Detect again.",
  model: "The connected device is not an FM-1. This package is only for the FM-1.",
  stopped: "The update stopped. Connect the cable again and press Detect: the page picks up where it left off.",
  lost: "The USB connection dropped. Connect the cable again and press Detect: the page picks up where it left off.",
  noloader: "The FM-1 did not reach update mode. Connect the cable again and press Detect.",
  noreturn: "The firmware was written, but the FM-1 has not come back. Switch it off and on.",
  mismatch: "The firmware was written, but the FM-1 reports another version: ",
  foreign: "The FM-1 is waiting in M-VAVE's own update mode. Finish that update with M-VAVE's updater, then come back here.",
};
/* which firmware an identity is, in words */
function called(id) {
  let m;
  if ((m = new RegExp(`^${META.prefix}(\\d\\d)(\\d\\d)(\\d\\d)$`).exec(id.text))) return `${META.name} ${+m[1]}.${+m[2]}${+m[3] ? "." + +m[3] : ""}`;
  if (id.open) return "M-VAVE's FM1 Open firmware";
  if ((m = /^FM-1_0(\d\d)$/.exec(id.text))) return `M-VAVE's own firmware, V${+m[1]}`;
  return `another firmware (${id.text})`;
}
const setBar = (p) => { const b = $("bar"); b.hidden = p == null; if (p != null) { b.setAttribute("aria-valuenow", Math.round(p)); b.firstElementChild.style.width = p + "%"; } };
const ready = () => { $("go").disabled = busy || !found || !image || !$("agree").checked; };
$("agree").addEventListener("change", ready);

async function access() {
  if (midi) return true;
  if (!navigator.requestMIDIAccess) { $("found").textContent = "This browser cannot reach USB instruments. Open the page in Chrome or Edge."; return false; }
  try { midi = await navigator.requestMIDIAccess({ sysex: true }); return true; }
  catch (_) { $("found").textContent = "The browser blocked MIDI. Allow it in the site settings, next to the address, and press Detect again."; return false; }
}
function listPorts(up) {
  const names = up.ports().filter((n) => !up.askable(n)), ul = $("ports").querySelector("ul");
  ul.replaceChildren(...names.map((n) => {
    const li = document.createElement("li"), s = document.createElement("span"), b = document.createElement("button");
    s.textContent = n; b.type = "button"; b.className = "key small"; b.textContent = "Ask this one"; b.setAttribute("aria-label", `Ask ${n}`);
    b.addEventListener("click", async () => { const id = await updater().probe(n); if (id) { remember([n]); detect(); } else s.textContent = `${n}: not an FM-1`; });
    li.append(s, b); return li;
  }));
  $("ports").hidden = !names.length;
}
async function detect() {
  if (busy) return;
  busy = true; found = null; ready();
  $("detect").disabled = true; $("detect").classList.add("lit"); $("ports").hidden = true; $("s2").classList.remove("ok"); $("s3").classList.add("off"); $("agree").disabled = true;
  $("found").classList.remove("bad"); $("found").textContent = "Looking for an FM-1.";
  screen("USB", "LOOKING", ["Allow MIDI if the browser asks"]);
  let dev = null, up = null;
  if (await access()) {
    up = updater();
    try { dev = await up.findAny(); if (dev) dev.link.close(); remember(up.answered); } catch (_) { dev = null; }
    if (!dev) { $("found").textContent = FAIL.notfound; $("found").classList.add("bad"); listPorts(up); screen("USB", "NOT FOUND", ["Is the FM-1 switched on?", "Does the cable carry data?"]); }
  } else screen(null);
  busy = false; $("detect").disabled = false; $("detect").classList.remove("lit"); $("detect").textContent = dev ? "Detect again" : "Detect my FM-1";
  if (!dev) return;
  const ota = IS_OTA(dev.id);
  if (ota && IS_MVAVE_LOADER(dev.id)) { $("found").textContent = FAIL.foreign; $("found").classList.add("bad"); screen("FM-1", "UPDATE MODE", []); return; }
  if (!ota && dev.id.model !== "FM-1") { $("found").textContent = FAIL.model; $("found").classList.add("bad"); screen("USB", "OTHER DEVICE", [dev.id.text]); return; }
  found = dev.id;
  const now = ota ? "" : called(dev.id), same = !ota && dev.id.text === META.product;
  $("found").textContent = ota ? "FM-1 found, waiting in update mode. Press Finish the install." : same ? `FM-1 found. It already runs ${now}.` : `FM-1 found. It runs ${now}.`;
  $("replaces").textContent = now && now.startsWith(META.name + " ") ? `This updates ${META.name}. Your patches, patterns and settings stay on the FM\u20111. A backup is still a good habit.` : REPLACES;
  $("go").textContent = ota ? "Finish the install" : same ? "Install it again" : "Install firmware";
  $("s2").classList.add("ok"); $("s3").classList.remove("off"); $("agree").disabled = false;
  if (ota) $("agree").checked = true;
  say(""); setBar(null); ready();
  screen("FM-1", "CONNECTED", [ota ? "Waiting in update mode" : `Now: ${now}`, `Ready: ${META.name} ${META.version}`]);
}
$("detect").addEventListener("click", detect);

async function write(img, product, isStock, sha) {
  if (busy || !(await access())) return;
  busy = true; ready(); $("detect").disabled = $("stockgo").disabled = $("agree").disabled = true; $("go").classList.add("lit");
  audio.pause();
  const what = isStock ? "M-VAVE's firmware" : `${META.name} ${META.version}`, up = updater();
  /* the bar: the bytes the FM-1 reads. First it checks the package, then its loader reads it all and writes */
  const ent = ufwEntries(img), fl = ent[0], ldr = ent[100], CHECK = 0x800 + (ldr ? ldr.len - 0x20 : 0);
  const WRITE = fl && fl.len > 0x4000 && fl.len <= 0x100000 ? 0x420 + fl.len + (fl.len - 0x4000) : img.length, total = CHECK + WRITE;
  let said = "";
  const at = (t, title, p) => { if (t !== said) { said = t; say(t); } if (p != null) setBar(p); screen("DO NOT UNPLUG", title, [], p ?? 0); };
  const step = (k, a, b, pct) => {
    if (k === "start") at("Starting the update.", "STARTING", 0);
    if (k === "verify") at("The FM-1 is checking the package. Do not unplug it.", "CHECKING", (Math.min(b, CHECK) / total) * 100);
    if (k === "loader") at("Switching the FM-1 to update mode. Do not unplug it.", "SWITCHING", (CHECK / total) * 100);
    if (k === "write") at(`Writing ${what}. Do not unplug the FM-1 or switch it off.`, "WRITING", Math.min(99, ((CHECK + (pct == null ? b : (pct / 100) * WRITE)) / total) * 100));
    if (k === "reboot") at("Written. The FM-1 is restarting.", "RESTARTING", 99);
  };
  let ok = false;
  try {
    const ota = await up.find(IS_OTA);
    if (ota) { ota.link.close(); ok = await up.resume(img, step, product); if (!ok) oops(FAIL.stopped); }
    else { await up.install(img, product, step, sha); ok = true; }
  } catch (e) {
    if (isStock && e && e.code === "mismatch") ok = true;          /* M-VAVE's firmware names itself its own way */
    else oops(FAIL[e && e.code] ? FAIL[e.code] + (e.code === "mismatch" ? e.detail : "") : `The update failed: ${(e && e.message) || e}`);
  }
  remember(up.answered);
  busy = false; found = null; $("detect").disabled = false; $("detect").textContent = "Detect again"; $("stockgo").disabled = !stock; $("go").classList.remove("lit"); $("agree").checked = false; ready();
  if (ok) {
    $("found").textContent = "";
    setBar(100); say(`Installed. The FM-1 is running ${what}.`); $("s3").classList.add("ok");
    screen("FM-1", "INSTALLED", isStock ? ["M-VAVE's firmware is back"] : ["Turn Presets and play"]);
  } else { $("found").textContent = ""; $("s2").classList.remove("ok"); setBar(null); screen("USB", "STOPPED", ["Connect the cable again,", "then press Detect"]); }
}
$("go").addEventListener("click", () => { if (image && $("agree").checked) write(image, META.product, false, META.sha256); });
window.addEventListener("beforeunload", (e) => { if (busy && $("bar").hidden === false) { e.preventDefault(); e.returnValue = ""; } });

/* the package, checked before anything is offered */
(async () => {
  try {
    const r = await fetch(META.pkg); if (!r.ok) throw new Error(`HTTP ${r.status}`);
    const raw = new Uint8Array(await r.arrayBuffer());
    if ((await sha256hex(raw)) !== META.sha256 || productOf(raw) !== META.product) throw new Error("the file is damaged");
    const img = logicalImage(raw); checkUfw(img); image = img; ready();
  } catch (e) { oops(`The firmware file did not load (${e.message}). Reload the page.`); }
})();

/* M-VAVE's own firmware, from the user's file */
$("stockfile").addEventListener("change", async (e) => {
  const f = e.target.files[0]; stock = null; $("stockgo").disabled = true; if (!f) return;
  try {
    const raw = new Uint8Array(await f.arrayBuffer()), product = productOf(raw), sha = await sha256hex(raw);
    if (!/^FM-1_0\d\d$/.test(product) || product === "FM-1_099") throw new Error("That is not M-VAVE's FM-1 firmware.");
    const img = logicalImage(raw); checkUfw(img); stockChecksum(product, raw.length, sha);
    stock = { img, product, sha }; $("stockgo").disabled = busy;
    $("stockinfo").textContent = `M-VAVE firmware V${+product.slice(-2)}. Connect the FM-1 and press Install this file.`;
  } catch (err) { $("stockinfo").textContent = err.message.endsWith(".") ? err.message : `That file cannot be used: ${err.message}.`; }
});
$("stockgo").addEventListener("click", () => { if (stock) write(stock.img, stock.product, true, stock.sha); });
