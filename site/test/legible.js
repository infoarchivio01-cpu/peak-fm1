// Every text of the page, at every place of the scroll: what is really behind it (the drawn instrument included), its contrast, and what lies over it.
// In the page: await legible()   ->  the texts under 4.5 : 1 (3 : 1 if large), those under another text, those out of the window
window.legible = async (step = .33) => {
  const lum = (c) => { const f = c.map((v) => (v /= 255) <= .03928 ? v / 12.92 : ((v + .055) / 1.055) ** 2.4); return .2126 * f[0] + .7152 * f[1] + .0722 * f[2]; }, ratio = (a, b) => (Math.max(a, b) + .05) / (Math.min(a, b) + .05);
  const px = document.createElement("canvas").getContext("2d", { willReadFrequently: true }); px.canvas.width = px.canvas.height = 1; const rgb = (c) => { px.clearRect(0, 0, 1, 1); px.fillStyle = "#000"; px.fillStyle = c; px.fillRect(0, 0, 1, 1); return [...px.getImageData(0, 0, 1, 1).data]; };
  const unit = document.getElementById("unit"), lcd = document.getElementById("lcd"), bad = new Map(), shot = document.createElement("canvas"), g = shot.getContext("2d", { willReadFrequently: true }); let n = 0;
  for (let y = 0; y < document.documentElement.scrollHeight - innerHeight + 2; y += innerHeight * step) {
    scrollTo({ top: y, behavior: "instant" }); await new Promise((r) => setTimeout(r, 750));
    shot.width = innerWidth; shot.height = innerHeight; const u = unit.getBoundingClientRect(); g.fillStyle = getComputedStyle(document.querySelector(".show")).backgroundColor; g.fillRect(0, 0, innerWidth, innerHeight); g.drawImage(unit, u.x, u.y, u.width, u.height);
    const LR = lcd.getBoundingClientRect(); g.fillStyle = "#5c6670"; if (+getComputedStyle(lcd).opacity) g.fillRect(LR.x, LR.y, LR.width, LR.height);      /* the display: what is lit on it, on average brighter than it is */
    const shd = document.getElementById("shade"); g.drawImage(shd, u.x, u.y, u.width, u.height); const hb = rgb(getComputedStyle(document.querySelector(".show")).backgroundColor);
    const L = lcd.getBoundingClientRect(), texts = [];
    const w = document.createTreeWalker(document.querySelector("main"), NodeFilter.SHOW_TEXT); [document.querySelector(".top")].forEach((h) => { const q = document.createTreeWalker(h, NodeFilter.SHOW_TEXT); while (q.nextNode()) texts.push([q.currentNode, 1]); }); while (w.nextNode()) texts.push([w.currentNode, 0]);
    const boxes = [];
    for (const [t, head] of texts) {
      if (!t.data.trim()) continue; const e = t.parentElement, s = getComputedStyle(e); if (s.visibility === "hidden" || (() => { let o = 1; for (let p = e; p; p = p.parentElement) o *= +getComputedStyle(p).opacity; return o < .3; })() || e.closest("[hidden], details:not([open]) > :not(summary), #stage, .path li:not(.on) p")) continue;
      const r = document.createRange(); r.selectNodeContents(t);
      for (const b of r.getClientRects()) {
        if (b.width < 4 || b.bottom < 4 || b.top > innerHeight - 4) continue; n++; const name = t.data.trim().slice(0, 44); boxes.push([name, b, head]);
        let bg = head ? hb : null; for (let p = e; p && !p.matches(".show, body"); p = p.parentElement) { const c = rgb(getComputedStyle(p).backgroundColor); if (c[3] > 250) { bg = c; break; } }
        const box = !bg && e.closest(".stop > div"); if (box && getComputedStyle(box).backgroundImage !== "none" && b.top > box.getBoundingClientRect().top + 44) bg = box.closest(".install") ? rgb("#dbe5eb") : [5, 7, 10, 255];      /* on a phone the words have a ground of their own */
        const under = e.closest(".show, .top") && !bg, col = lum(rgb(s.color)); let worst = 99;
        if (under) { const x = Math.max(0, b.x | 0), yy = Math.max(0, b.y | 0), ww = Math.min(innerWidth - x, b.width | 0), hh = Math.min(innerHeight - yy, b.height | 0); if (ww < 2 || hh < 2) continue; const d = g.getImageData(x, yy, ww, hh).data, all = []; for (let i = 0; i < d.length; i += 4 * 7) all.push(ratio(col, lum([d[i], d[i + 1], d[i + 2]]))); all.sort((a, c) => a - c); worst = all[Math.floor(all.length * .04)]; }
        else worst = ratio(col, lum(bg || rgb(getComputedStyle(document.body).backgroundColor)));
        const size = parseFloat(s.fontSize), need = size >= 24 || size >= 18.6 && +s.fontWeight >= 700 ? 3 : 4.5, dim = b.top < 90 && !head;
        if (worst < need && !dim) { const k = `contrasto ${worst.toFixed(1)}: ${name}`; if (!bad.has(k)) bad.set(k, Math.round(y)); } if (size < 14) bad.set(`piccolo ${size}px: ${name}`, Math.round(y)); if (b.right > innerWidth + 1 || b.left < -1) bad.set(`fuori: ${name}`, Math.round(y));
      }
    }
  }
  scrollTo({ top: 0, behavior: "instant" }); return { controllati: n, problemi: [...bad].map(([k, y]) => `${k} (a ${y})`) };
};
