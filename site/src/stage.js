// The instrument on the page. Its pictures were rendered in three lights (the room at night, what the screen gives off, the house
// lights) and are added up here, so that the screen's light can move with the music. On top of them, in the same perspective:
// the firmware's own screens, the lit buttons, the steps running over the keys.
const calm = matchMedia("(prefers-reduced-motion: reduce)").matches;
const el = document.getElementById("stage"), cv = document.getElementById("unit"), g = cv.getContext("2d"), lcdEl = document.getElementById("lcd");
const phone = matchMedia("(max-width: 52rem)"), PER = 24, N = 121, HOUSE0 = 84;
export const S = { level: 0, playing: false, scene: "home", button: null, knob: null, steps: false, live: null, status: null };   // what main.js sets
let set = "", path = null, want = 0, at = 0, dir = 1, W = 0, H = 0, dpr = 1, last = 0, step = 0, level = 0;
const blobs = new Map(), maps = new Map(), busy = new Set(), sheets = new Map(); let COUNT = {};

/* ---- the pictures: the files kept as they came, only those near the camera unpacked ---- */
const url = (k, f) => `unit/${set}/${k}${String(f).padStart(3, "0")}.webp`;
async function get(k, f) { const u = url(k, f); if (!blobs.has(u)) blobs.set(u, fetch(u).then((r) => { if (!r.ok) throw 0; return r.blob(); }).catch(() => null)); return blobs.get(u); }
async function unpack(k, f) {
  const u = url(k, f); if (maps.has(u) || busy.has(u)) return; busy.add(u);
  const b = await get(k, f); if (b && u.includes(`/${set}/`)) { try { maps.set(u, await createImageBitmap(b)); } catch (_) { /* this one stays out */ } } busy.delete(u); kick();
}
function keepNear() {
  const c = Math.round(at), R = phone.matches ? 6 : 8;
  for (const [u, m] of maps) { const f = +u.slice(-8, -5); if (Math.abs(f - c) > R + 3 && Math.abs(f - Math.round(want)) > 1) { m.close(); maps.delete(u); } }
  for (let i = 0; i <= R; i++) for (const f of i ? [c + i * dir, c - i * dir] : [c]) if (f >= 0 && f < N && (i <= R / 2 || Math.sign(f - c) === dir)) { unpack("n", f); unpack("s", f); if (f >= HOUSE0) unpack("h", f); }
}
const near = (k, f) => { for (let d = 0; d < 7; d++) for (const x of [f - d * dir, f + d * dir]) { const m = maps.get(url(k, x)); if (m) return [m, x]; } return null; };
async function fetchAll() {                       /* the stops first, then what lies between them, finer and finer */
  const mine = set, seen = new Set(), order = [];
  for (const s of [24, 12, 6, 3, 1]) for (let f = 0; f < N; f += s) if (!seen.has(f)) { seen.add(f); order.push(f); }
  for (let i = 0; i < order.length; i += 4) { if (mine !== set) return; await Promise.all(order.slice(i, i + 4).flatMap((f) => [get("n", f), get("s", f), ...(f >= HOUSE0 ? [get("h", f)] : [])])); }
}
async function choose() {
  const s = phone.matches ? "phone" : "wide"; if (s === set) return; set = s; for (const m of maps.values()) m.close(); maps.clear();
  path = await fetch(`unit/${set}/path.json`).then((r) => r.json()); size(); keepNear(); kick();
  const save = navigator.connection && navigator.connection.saveData; if (!save) setTimeout(fetchAll, 1200);
}
phone.addEventListener("change", choose);

/* ---- where the camera is: every stop holds still while you read it, and the way to the next begins as you leave ---- */
const stops = [...document.querySelectorAll("[data-stop]")];
const smooth = (x) => x * x * (3 - 2 * x);
export let here = 0;
function measure() {
  const mid = innerHeight / 2; let f = null;
  stops.forEach((e, i) => { const r = e.getBoundingClientRect(), p = (mid - r.top) / r.height; if (p >= 0 && p < 1) { here = i; const o = p < .22 ? (p - .22) / .44 : p > .78 ? (p - .78) / .44 : 0; f = PER * (i + o); S.p = p; } });
  if (f == null) f = stops[0].getBoundingClientRect().top > mid ? 0 : PER * (stops.length - 1);
  want = Math.max(0, Math.min(N - 1, f)); if (calm) want = PER * Math.round(want / PER);
  const r = stops[stops.length - 1].getBoundingClientRect(), h = Math.max(0, Math.min(1, (innerHeight * .95 - r.top) / (innerHeight * .75))); house = smooth(h); document.documentElement.style.setProperty("--house", house.toFixed(3)); document.documentElement.classList.toggle("lit", house > .5);
  kick();
}
let house = 0;
addEventListener("scroll", measure, { passive: true });
function size() { dpr = Math.min(devicePixelRatio || 1, phone.matches ? 2 : 1.75); W = el.clientWidth; H = el.clientHeight; cv.width = Math.round(W * dpr); cv.height = Math.round(H * dpr); }
addEventListener("resize", () => { size(); measure(); });

/* ---- the display ---- */
const lc = lcdEl.getContext("2d"); lc.imageSmoothingEnabled = false;
async function sheet(k) { if (!sheets.has(k)) { sheets.set(k, null); const b = await fetch(`screens/${k}.webp`).then((r) => r.blob()); sheets.set(k, await createImageBitmap(b)); kick(); } return sheets.get(k); }
fetch("screens/screens.json").then((r) => r.json()).then((j) => { COUNT = j; sheet("home"); });
export const warm = (...k) => k.forEach((x) => sheet(x));
let shown = "", since = 0;
function display(now) {
  const own = S.status || (S.live && (S.scene === "home" || S.scene.startsWith("p-")));
  if (own) { S.draw(lc); shown = ""; return; }
  const k = sheets.get(S.scene) ? S.scene : shown && sheets.get(shown) ? shown : "home", m = sheets.get(k); if (!sheets.has(S.scene) && COUNT[S.scene]) sheet(S.scene); if (!m) return;
  if (k !== shown) { shown = k; since = now; }
  const n = COUNT[k], q = Math.floor((now - since) / 50), i = calm ? Math.floor(n / 2) : ["home", "macros", "osc", "filter", "env", "fx"].includes(k) || k[1] === "-" ? (q % (2 * n - 2) < n ? q % (2 * n - 2) : 2 * n - 2 - (q % (2 * n - 2))) : q % n;
  S.at = i; lc.setTransform(1, 0, 0, 1, 0, 0); lc.imageSmoothingEnabled = false; lc.drawImage(m, (i % 8) * 240, Math.floor(i / 8) * 240, 240, 240, 0, 0, lcdEl.width, lcdEl.height);
}
/* the 3 x 3 matrix that lays a square on four points, as CSS wants it */
function lay(p, w) {
  const [a, b, c, d] = p, dx1 = b[0] - c[0], dx2 = d[0] - c[0], dx3 = a[0] - b[0] + c[0] - d[0], dy1 = b[1] - c[1], dy2 = d[1] - c[1], dy3 = a[1] - b[1] + c[1] - d[1], D = dx1 * dy2 - dx2 * dy1;
  const g_ = (dx3 * dy2 - dx2 * dy3) / D, h_ = (dx1 * dy3 - dx3 * dy1) / D; const m = [b[0] - a[0] + g_ * b[0], b[1] - a[1] + g_ * b[1], 0, g_, d[0] - a[0] + h_ * d[0], d[1] - a[1] + h_ * d[1], 0, h_, 0, 0, 1, 0, a[0], a[1], 0, 1];
  for (let i = 0; i < 8; i++) m[i] /= w; return `matrix3d(${m.map((x) => +x.toFixed(7)).join(",")})`;
}

/* the shadow falls where the words are: on the instrument and on its display, as deep as there are words in the window */
const sh = document.getElementById("shade"), sg = sh.getContext("2d"), words = stops.map((e) => e.firstElementChild);
function shade() {
  const q = 4, w = Math.ceil(W / q), h = Math.ceil(H / q), top = el.getBoundingClientRect().top; if (sh.width !== w || sh.height !== h) { sh.width = w; sh.height = h; } else { sg.setTransform(1, 0, 0, 1, 0, 0); sg.clearRect(0, 0, w, h); }
  if (house >= 1 || phone.matches) return; sg.setTransform(1 / q, 0, 0, 1 / q, 0, 0);
  words.forEach((e, i) => {
    if (i === stops.length - 1) return; const r = e.getBoundingClientRect(), a0 = Math.max(r.top, 0), a1 = Math.min(r.bottom, innerHeight); if (a1 <= a0) return;
    const a = .95 * smooth(Math.min(1, (a1 - a0) / Math.min(150, r.height))) * (1 - house); let v;
    if (stops[i].classList.contains("low")) { const y0 = a0 - top, y1 = a1 - top; v = sg.createLinearGradient(0, y0 - 90, 0, y1 + 130); v.addColorStop(0, "rgba(5,7,10,0)"); v.addColorStop(90 / (y1 - y0 + 220), `rgba(5,7,10,${a})`); v.addColorStop((y1 - y0 + 95) / (y1 - y0 + 220), `rgba(5,7,10,${a})`); v.addColorStop(1, "rgba(5,7,10,0)"); }
    else { const left = r.left + r.width / 2 < W / 2, x = left ? r.right : r.left, d = left ? 1 : -1; v = sg.createLinearGradient(x + d * 14, 0, x + d * Math.min(200, W * .13), 0); v.addColorStop(0, `rgba(5,7,10,${a})`); v.addColorStop(.35, `rgba(5,7,10,${a * .62})`); v.addColorStop(1, "rgba(5,7,10,0)"); }
    sg.fillStyle = v; sg.fillRect(0, 0, W, H);
  });
}

/* ---- one picture ---- */
let raf = 0; const kick = () => { if (!raf) raf = requestAnimationFrame(paint); };
function lamp(x, y, r, c, a) { const q = g.createRadialGradient(x, y, 0, x, y, r); q.addColorStop(0, `rgba(${c},${a})`); q.addColorStop(1, `rgba(${c},0)`); g.fillStyle = q; g.fillRect(x - r, y - r, 2 * r, 2 * r); }
function paint(now) {
  raf = 0; if (!path) return; if (S.tick) S.tick(); display(now); if (S.tick) S.tick(); const dt = Math.min(60, now - last || 16); last = now;
  const gap = want - at; if (Math.abs(gap) > .02) { dir = Math.sign(gap) || dir; at = calm ? want : at + gap * (1 - Math.exp(-dt / 110)); } else at = want;
  keepNear(); level += ((S.playing ? S.level : calm ? .4 : .34 + .10 * Math.sin(now / 1500)) - level) * (S.playing ? .45 : .06);
  const F = Math.round(at), n = near("n", F); g.setTransform(1, 0, 0, 1, 0, 0); g.clearRect(0, 0, cv.width, cv.height);
  if (n) {
    const f = n[1], P = path.f[f], A = path.w / path.h, ph = phone.matches, fit = W / path.w, near1 = smooth(Math.max(0, Math.min(1, at / 16, (92 - at) / 16))), s = ph ? Math.max(fit, (H * .62) / path.h) : fit + Math.max(0, H / path.h - fit) * near1, w = path.w * s, h = path.h * s, ox = (W - w) / 2, oy = ph ? Math.max(-h * .04, H * .30 - h / 2) : (H - h) / 2, X = (p) => [ox + p[0] * w, oy + p[1] * h];
    g.setTransform(dpr, 0, 0, dpr, 0, 0);
    const c = X([(P.d[0][0] + P.d[2][0]) / 2, (P.d[0][1] + P.d[2][1]) / 2]), dw = Math.hypot(...X(P.d[1]).map((v, i) => v - X(P.d[0])[i]));
    if (house < 1) { g.globalAlpha = 1 - house; lamp(c[0], c[1], Math.max(dw * 3.4, W * .34), "88,132,170", .10 + .22 * level); g.globalAlpha = 1; }                      /* the haze its light hangs in */
    g.globalAlpha = 1; g.drawImage(n[0], ox, oy, w, h);
    const hh = house > 0 && near("h", f); if (hh) { g.globalAlpha = house; g.drawImage(hh[0], ox, oy, w, h); g.globalAlpha = 1; }
    if (house < 1) { g.globalCompositeOperation = "lighter"; g.globalAlpha = .38 * (1 - house); g.drawImage(n[0], ox, oy, w, h); g.globalCompositeOperation = "source-over"; g.globalAlpha = 1; }      /* a little more of the night light: screens in daylight swallow it */
    const sc = near("s", f); if (sc) { g.globalCompositeOperation = "lighter"; g.globalAlpha = Math.min(1, (.25 + 1.0 * level) * (1 - .75 * house)); g.drawImage(sc[0], ox, oy, w, h); }
    g.globalCompositeOperation = "lighter"; g.globalAlpha = 1;
    if (S.button && P.b[S.button]) { const q = P.b[S.button].map(X), m = [(q[0][0] + q[2][0]) / 2, (q[0][1] + q[2][1]) / 2], r = Math.hypot(q[1][0] - q[0][0], q[1][1] - q[0][1]); g.beginPath(); q.forEach((p, i) => g[i ? "lineTo" : "moveTo"](...p)); g.closePath(); g.fillStyle = "rgba(255,116,18,.62)"; g.lineJoin = "round"; g.strokeStyle = "rgba(255,116,18,.62)"; g.lineWidth = r * .10; g.fill(); lamp(...m, r * 1.7, "255,116,18", .30); }
    if (S.steps && here >= 3) { const a = Math.max(0, 1 - Math.abs(at - 4 * PER) / 9); if (a > 0) { step = calm ? 5 : Math.floor(now / 121) % 16; P.k.forEach((k, i) => { const on = [1, 0, 1, 1, 0, 1, 0, 1, 1, 0, 0, 1, 0, 1, 1, 0][i], cur = i === step; if (!on && !cur) return; const p = X(k), q = X(k.slice(2)), L = Math.hypot(q[0] - p[0], q[1] - p[1]); g.lineCap = "round"; for (const [lw, al] of [[.42, .10], [.22, .20], [.10, 1]]) { g.beginPath(); g.moveTo(...p); g.lineTo(...q); g.lineWidth = L * lw; g.strokeStyle = cur ? `rgba(255,122,20,${al * a})` : `rgba(120,176,220,${al * a * .8})`; g.stroke(); } if (cur) lamp((p[0] + q[0]) / 2, (p[1] + q[1]) / 2, L * 1.3, "255,122,20", .34 * a); }); } }
    if (S.knob && P.c[S.knob]) lamp(...X(P.c[S.knob]), dw * .26, "255,122,20", .42);
    g.globalCompositeOperation = "source-over"; g.globalAlpha = 1;
    lcdEl.style.transform = lay(P.d.map(X), lcdEl.width); lcdEl.style.opacity = 1; shade(); el.classList.add("on");
  }
  const seen = el.getBoundingClientRect().bottom > 0 && !document.hidden;
  if (seen && (!calm || Math.abs(want - at) > .02 || S.playing || S.status)) kick();
}
document.addEventListener("visibilitychange", kick); new IntersectionObserver(kick).observe(el);
export const redraw = kick;
size(); measure(); choose();
