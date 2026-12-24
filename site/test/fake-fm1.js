// A pretend FM-1 for testing the page: replaces the browser's MIDI, so no real instrument can be reached. It answers
// as a running firmware does, checks the package, comes back as the update loader, reads it all and restarts with it.
// window.fakeFM1({ id: "FM-1_980", pullAt: 0..1 }) before pressing Detect.
import { pack7, unpack7 } from "/dist/fm1ota.js";
window.fakeFM1 = (o = {}) => {
  const st = { id: o.id || "FM-1_980", mode: "run", written: 0, log: [], pullAt: o.pullAt || 0 }, inputs = new Map(), outputs = new Map(); let n = 0, cur = null;
  const ident = (t) => { const d = new Array(34).fill(0); d[1] = 0x59; d[2] = 0x11; [...t].forEach((c, i) => { d[6 + i] = c.charCodeAt(0); }); return [0xF0, ...pack7(d), 0xF7]; };
  const ask = (addr, len) => { const b = [0, 0x59, 0x30, 8, 0, 0, 0, addr & 255, addr >>> 8 & 255, addr >>> 16 & 255, addr >>> 24 & 255, len & 255, len >> 8 & 255, 0]; b.push(~b.slice(6).reduce((a, x) => a + x, 0) & 255); return [0xF0, ...pack7(b), 0xF7]; };
  const plug = (name) => {
    const i = { name, type: "input", state: "connected", open: async () => {}, onmidimessage: null }, u = { name, type: "output", state: "connected", open: async () => {}, send: (b) => { if (u.state !== "connected") throw new Error("gone"); setTimeout(() => got(Array.from(b)), 1); } };
    inputs.clear(); outputs.clear(); inputs.set("i" + ++n, i); outputs.set("o" + n, u); cur = { i, u };
  };
  const unplug = () => { cur.i.state = cur.u.state = "disconnected"; inputs.clear(); outputs.clear(); };
  const tell = (p) => cur.i.onmidimessage && cur.i.onmidimessage({ data: Uint8Array.from(p) });
  let plan = [], end = 0, size = 0;
  const next = () => {
    if (st.pullAt && st.mode === "ota" && 1 - plan.length / size > st.pullAt) { st.pullAt = 0; st.log.push("cable pulled"); unplug(); setTimeout(() => plug("Felucca Update"), 1500); return; }
    if (plan.length) tell(ask(...plan.shift())); else tell(ask(end, 32));
  };
  const got = (b) => {
    const h = b.map((x) => x.toString(16).padStart(2, "0")).join(" ");
    if (h === "f0 22 24 35 7f f7") { st.log.push("upgrade while " + st.mode); plan = st.mode === "run" ? Array.from({ length: 27 }, (_, k) => [k * 512, 512]) : Array.from({ length: 280 }, (_, k) => [1024 + k * 2048 % 500000, 512]); size = plan.length; end = st.mode === "run" ? 0xE0000000 : 0xF0000000; setTimeout(next, 50); return; }
    const u = unpack7(b.slice(1, -1));
    if (u[2] === 0x11 || /^f0 00 32 45/.test(h) && b.length < 14) { tell(ident(st.mode === "run" ? st.id : "ota-FM-1_980")); return; }
    if (u[2] === 0x30) {
      const addr = (u[7] | u[8] << 8 | u[9] << 16 | u[10] << 24) >>> 0;
      if (addr === 0xE0000000) { unplug(); setTimeout(() => { st.mode = "ota"; plug("Felucca Update"); }, 900); }
      else if (addr === 0xF0000000) { unplug(); st.log.push("written"); setTimeout(() => { st.mode = "run"; st.id = o.after || "FM-1_58001600"; plug("PEAK FM-1"); }, 1200); }
      else { st.written++; next(); }
    }
  };
  plug(o.port || "A1 FM-1");
  navigator.requestMIDIAccess = async () => ({ inputs, outputs, addEventListener() {}, onstatechange: null });
  window.fake = st; return st;
};
