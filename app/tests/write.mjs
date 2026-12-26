// The other half of an install, which the emulator cannot play: the FM-1's own update loader (its real C code, on a
// simulated flash chip) takes a PEAK package from the same updater the web page uses, and the flash is compared with it.
//   node app/tests/write.mjs PACKAGE.fwsc [cuts]
// cuts: the power cut at twenty points of the way, and twice in one install; each time switched on again and finished. A killed loader leaves the
// chip as a power cut does, and the next run is what the FM-1 starts by itself then (ldr_pipe.c). The first 16 KiB, what starts the FM-1 at all, must
// never change: an FM-1 whose first 16 KiB are whole can always be written again.
import { spawn, execFileSync } from "child_process";
import fs from "fs";
import path from "path";
import { Updater, unpack7 } from "../../fm1-base/web/fm1ota.js";
import { productOf, logicalImage, checkUfw, ufwEntries } from "../../fm1-base/web/fm1pkg.js";
const T = path.resolve(process.env.LDR_DIR || "build/ldr"); fs.mkdirSync(T, { recursive: true });
const exe = path.join(T, "loader"), nor = path.join(T, "chip.nor");
execFileSync("cc", ["-std=c11", "-D_DEFAULT_SOURCE", "-D_DARWIN_C_SOURCE", "-O1", "-w", "-Ichip", "-DLDR_FAST_CHUNK=4096u", "-DOTA_FRAME_MAX=4200u", "tests/ldr_pipe.c", "-o", exe], { cwd: "fm1-base/bsp" });
const raw = new Uint8Array(fs.readFileSync(process.argv[2])), product = productOf(raw), image = logicalImage(raw);
checkUfw(image);
const flash = ufwEntries(image)[0], bin = Buffer.from(image.subarray(flash.off, flash.off + flash.len));
async function run(label, classic, cut) {
  const proc = spawn(exe, ["run", nor], { stdio: ["pipe", "pipe", "pipe"], env: { ...process.env, LDR_PIPE_TRY_MS: "3000" } });
  const input = { name: "Felucca Update", state: "connected", open: async () => {}, onmidimessage: null };
  const output = { name: "Felucca Update", state: "connected", open: async () => {}, send: (b) => { if (output.state !== "connected") throw new Error("gone"); proc.stdin.write(Buffer.from(b)); } };
  let buf = [], reads = 0, exited; proc.stdin.on("error", () => {});
  const gone = new Promise((r) => proc.on("exit", (c) => { exited = c; input.state = output.state = "disconnected"; r(c); }));
  proc.stdout.on("data", (d) => { for (const x of d) { if (x === 0xF0) buf = []; buf.push(x); if (x === 0xF7 && buf[0] === 0xF0) {
    const u = unpack7(buf.slice(1, -1)); if (u.length === 15 && u[2] === 0x30 && ++reads === cut) { proc.kill("SIGKILL"); return; }
    input.onmidimessage && input.onmidimessage({ data: Uint8Array.from(buf) }); buf = []; } } });
  const up = new Updater({ inputs: new Map([["i", input]]), outputs: new Map([["o", output]]) }); up.classic = classic; up.pause = 0;
  let res; try { res = await up.resume(image, () => {}); } catch (e) { res = "refused: " + (e.code || e.message); }
  await Promise.race([gone, new Promise((r) => setTimeout(r, 4000))]); proc.kill();
  const chip = fs.readFileSync(nor), n = Math.min(bin.length, 0x93000), same = Buffer.compare(chip.subarray(0x4000, n), bin.subarray(0x4000, n)) === 0;
  const boot = Buffer.compare(chip.subarray(0, 0x4000), first) === 0; if (!boot) whole = false;
  if (!quiet) console.log(`${label.padEnd(44)} updater: ${String(res).padEnd(22)} reads ${String(reads).padStart(4)}  flash holds PEAK: ${same}  start area untouched: ${boot}`);
  return same;
}
let first, whole = true, quiet = false;
const fresh = () => { execFileSync(exe, ["init", nor, path.join(T, "other.img")]); first = Buffer.from(fs.readFileSync(nor).subarray(0, 0x4000)); };
console.log(product, raw.length, "bytes, firmware area", (Math.min(bin.length, 0x93000) - 0x4000) / 1024, "KB");
fresh(); const a = await run("over another firmware", false);
fresh(); await run("cable pulled half way", false, 40); const b = await run("  plugged in again, install resumed", false);
fresh(); const c = await run("the classic protocol (Linux)", true);
if (process.argv[3] === "cuts") {
  quiet = true; let ok = 0, n = 0; const [lo, hi] = (process.argv[4] || "0-22").split("-").map(Number), at = [1, 2, 3, 5, 8, 12, 18, 25, 32, 40, 50, 60, 70, 80, 90, 100, 110, 120, 130, 140, [30, 20], [90, 10]].slice(lo, hi);
  for (const k of at) { fresh(); for (const c of [k].flat()) await run("", false, c); const done = await run("", false); n++; ok += done; if (!done) console.log("NOT FINISHED after a cut at", k); }
  console.log(`power cut at ${n} points, switched on again: finished ${ok} of ${n}; start area untouched every time: ${whole}`);
  process.exit(a && b && c && ok === n && whole ? 0 : 1);
}
process.exit(a && b && c && whole ? 0 : 1);
