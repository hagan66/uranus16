// SPDX-License-Identifier: GPL-3.0-only
// The memory that another version left behind, under this one, on finished files in fm1-emu:
//   node tests/emulator/memory.mjs FM1-LIVE OLD.fwsc OLD.syms NEW.fwsc NEW.syms      (OLD from before 1.2, such as the released 1.1.0)
// The .syms are fm1-dock/build/modules/uranus88/module.syms of the builds that made the files (a build can be made again: the same bytes), for what the synth
// has in its memory, all 256 slots of it, is read out of the emulator's RAM. Sounds are saved with OLD in 1 to 128, above 128, in both or nowhere; NEW starts
// on that, and every sound has to be there in its slot, with the list that belongs to it. Then NEW's own first SAVE, above 128, with the power cut at every
// stage of it; OLD on what NEW saved, and back; what PLAY plays; and the editor's button for the new list (after web/build.sh and tests/editor/run.sh: its page
// in Chrome is asked what it would send to this FM-1, and that is sent to the real firmware).
import { execFileSync } from "node:child_process";
import { copyFileSync, mkdirSync, readFileSync, rmSync, writeFileSync } from "node:fs";
import { resolve } from "node:path";
const [live, OLD, oldSyms, NEW, newSyms] = process.argv.slice(2, 7).map(p => resolve(p)), root = new URL("../../", import.meta.url).pathname, dir = root + "build/emulator/memory/";
const FM1Bank = new Function(readFileSync(root + "web/fm1bank.js", "utf8") + "return FM1Bank")();
rmSync(dir, { recursive: true, force: true }); mkdirSync(dir + "work", { recursive: true });
let bad = 0; const ck = (c, t) => { console.log((c ? "ok   " : "FAIL ") + t); if (!c) bad++; return c; };
const syms = f => Object.fromEntries([...readFileSync(f, "utf8").matchAll(/^([0-9a-f]{8}) .*\t ?([0-9a-f]{8}) (\S+)$/gm)].map(x => [x[3], [parseInt(x[1], 16) - 0x1C00000, parseInt(x[2], 16)]])), SYM = { [OLD]: syms(oldSyms), [NEW]: syms(newSyms) };
const T = 5000, press = (t, k) => `${t}:${k},${t + 80}:${k}^`, m = (t, ...b) => `${t}:m${b.map(x => x.toString(16).padStart(2, "0")).join("").toUpperCase()}`;
function run(fw, flash, keys = "", ms = 3500, sends = []) {     // -> what the synth has in its memory then, and its answers to sends: [ms, frame]
  writeFileSync(dir + "sends.txt", sends.flatMap(([t, f]) => [[t, f], [t + 15, f]]).map(([t, f]) => t + ":" + Buffer.from(f).toString("hex")).join(";"));      // (twice: see backup.mjs)
  const out = execFileSync(live, ["--fwsc", fw, "--usb", "--lcd-only", "--flash", dir + flash, "--shot", String(ms)], { cwd: dir, env: { ...process.env, FM1_USB_SEND: "@" + dir + "sends.txt", FM1_BENCH_KEYS: keys || press(900000, "HOME"), FM1_DUMPRAM: dir + "ram.bin" }, maxBuffer: 1 << 26 }).toString();
  const ram = readFileSync(dir + "ram.bin"), get = n => { const s = SYM[fw][n]; return s ? ram.subarray(s[0], s[0] + s[1]) : null; }, lib = get("lib"), x = get("libx"), nx = x.length / 256;
  const slot = i => { const b = lib.subarray(62 * i - 62, 62 * i); return { name: b.subarray(50).toString("latin1").replace(/\0.*/, ""), is: b.toString("hex"), x: [...x.subarray(nx * (i - 1), nx * i), ...Array(11 - nx).fill(0)].join() }; };
  const usb = [...out.matchAll(/usb in: +(f0 7d 48 42[ 0-9a-f]*)/g)].map(m => FM1Bank.parse(Uint8Array.from(m[1].trim().split(" "), h => parseInt(h, 16)))).filter(Boolean);
  return { usb, s: [null, ...Array.from({ length: 256 }, (_, i) => slot(i + 1))], cur: get("cur")[0] + 1, play: get("jp_seq_play")[0], seq: get("jp_seq").toString("hex"), newList: get("list_new")?.[0], phrase: get("jp_phr")?.readUInt16LE(0), plays: get("ph_now")?.readUInt16LE(0), len: get("jp_g")[4] + 1 };
}
const same = (a, b) => a.is === b.is && a.x === b.x, differ = (a, b, but = []) => a.s.map((s, i) => i && !but.includes(i) && !same(s, b.s[i]) ? i : 0).filter(Boolean);
const choose = (t, slot) => [m(t, 0xB0, 0, slot > 128 ? 1 : 0), m(t + 20, 0xC0, (slot - 1) % 128)].join();
// a sound into a slot: that one chosen, its CUTOFF turned, a name as the editor gives it, SAVE and SAVE
const save = (t, slot, name, cut) => [choose(t, slot), m(t + 100, 0xB0, 74, cut), ...[0, ...[...name].map(c => c.charCodeAt(0)), 5].map((v, i) => m(t + 200 + 20 * i, 0xB0, 119, v)), press(t + 700, "SAVE"), press(t + 1200, "SAVE")].join(), DONE = T + 6500;
function under(from, fw) {                          // the program of fw under the memory in `from`: a flash file of its own
  const to = fw === OLD ? "old" : "new", a = readFileSync(dir + from), b = readFileSync(dir + to + ".bin"), f = from.replace(".bin", "") + "-" + to + ".bin"; b.copy(a, 0, 0, 0x70000); writeFileSync(dir + f, a); return f;
}
const SAVED = 0x70000, flashIs = f => readFileSync(dir + f).subarray(SAVED);

const O = run(OLD, "old.bin"), N = run(NEW, "new.bin"), free = (s, i) => s.name === "USER " + i, LIST = N.s.findIndex((s, i) => i && free(s, i)) - 1;      // (as many as the new list has)
ck(!N.newList === false && O.s[1].name !== N.s[1].name && LIST >= 100 && N.s.slice(LIST + 1).every((s, i) => free(s, i + LIST + 1)), `nothing saved: ${O.s[1].name} in 1.1, and the new list of ${LIST}, from ${N.s[1].name} to ${N.s[LIST].name}`);

for (const where of [[3], [200], [3, 200], [86, 129], [255, 81]]) {
  const f = "a" + where.join("_") + ".bin"; let was; where.forEach(s => { was = run(OLD, f, save(T, s, "MINE " + s, 30 + s % 50), DONE); });
  const g = under(f, NEW), before = flashIs(g), is = run(NEW, g), d = differ(was, is);
  ck(where.every(s => was.s[s].name === "MINE " + s), "1.1, a SAVE in " + where.join(" and ") + ":"); ck(!is.newList && d.every(i => free(was.s[i], i)) && where.every(s => !d.includes(s)), `  every sound that was there is as it was, the rest of its list too (new in free slots: ${d.length}, from ${d[0]} to ${d.at(-1)})`);
  ck(Buffer.compare(before, flashIs(g)) === 0, "  and nothing was written by the start"); const then = run(NEW, g, save(T, 100, "LATER", 77), DONE), again = run(NEW, g);
  ck(again.s[100].name === "LATER" && !differ(is, again, [100]).length && !differ(then, again).length, "  a SAVE in 1.2, in 100: it is there after a start, and nothing else has changed");
}
{ const was = run(OLD, "s.bin", [choose(T, 20), press(T + 500, "SEQ"), press(T + 900, "REC"), ...[3, 5, 7, 8].flatMap((k, i) => [press(T + 1300 + 300 * i, "N" + k)]), press(T + 2700, "REC"), press(T + 3100, "REC"), press(T + 3500, "HOME")].join(), T + 11000), g = under("s.bin", NEW), is = run(NEW, g);
  ck(is.newList && !differ(is, N).length, "1.1 with a sequence and no sound saved: the new list"); ck(was.len === 4 && is.len === 4 && is.seq === was.seq && is.seq !== O.seq, "  and the sequence (" + is.len + " steps)");
  const p = run(NEW, g, [press(T, "SEQ"), press(T + 500, "PLAY")].join(), T + 2000); copyFileSync(dir + "work/lcd.ppm", dir + "own.ppm"); ck(p.play && !p.plays && !p.phrase, "  PLAY plays it, and no phrase"); }

const n = run(NEW, "n.bin", save(T, 200, "MINE 200", 44), DONE), n2 = run(NEW, "n.bin"); ck(n2.newList && n2.s[200].name === "MINE 200" && !differ(n2, N, [200]).length && !differ(n, n2).length, "1.2's first SAVE, in 200: the new list still, and the sound");
{ let ok = true; const at = [];
  for (let c = 1198; c <= 1222; c++) { rmSync(dir + "cut.bin", { force: true }); run(NEW, "cut.bin", save(T, 200, "MINE 200", 44), T + c); const k = run(NEW, "cut.bin"), has = k.s[200].name === "MINE 200"; at.push(has ? "+" : "-");
    const good = k.newList && !differ(k, N, [200]).length && same(k.s[200], (has ? n2 : N).s[200]); run(NEW, "cut.bin", save(T, 200, "AGAIN", 45), DONE); const a = run(NEW, "cut.bin"), after = a.newList && a.s[200].name === "AGAIN" && !differ(a, N, [200]).length;
    if (!good || !after) { ok = false; console.log(`     cut at ${c}: ${good ? "" : "NOT "}right, the SAVE after it ${after ? "" : "NOT "}right (1 is ${k.s[1].name}, 200 ${k.s[200].name})`); } }
  ck(ok && at.includes("+") && at.includes("-"), "the power cut at every millisecond of it, " + at.join("") + ": the new list, the sound whole or not there, and the next SAVE works"); }

{ const g = under("n.bin", OLD), o = run(OLD, g); ck(!o.s.some((s, i) => i && i !== 200 && s.is !== N.s[i].is) && o.s[200].name === "MINE 200", "1.1 on what 1.2 saved: the same sounds in the same slots (without what is new in 1.2)");
  run(OLD, g, save(T, 60, "MINE 60", 50), DONE); const h = under(g, NEW), z = run(NEW, h); ck(z.newList && z.s[60].name === "MINE 60" && !differ(z, n2, [60]).length, "a SAVE there, and 1.2 again: everything as it was, and the new one"); }

{ const p = run(NEW, "new.bin", [press(T, "SEQ"), press(T + 500, "PLAY")].join(), T + 2000), q = run(NEW, "new.bin", [press(T, "PLAY"), choose(T + 700, 2)].join(), T + 1900), r = run(NEW, "new.bin", [press(T, "PLAY"), choose(T + 700, 2)].join(), T + 3200); copyFileSync(dir + "work/lcd.ppm", dir + "phrase.ppm");
  ck(p.play && p.plays && p.plays === p.phrase, "PLAY, on an FM-1 where nobody has recorded anything: the phrase of sound 1"); ck(q.cur === 2 && q.plays === p.plays && q.phrase !== p.phrase && r.plays === q.phrase, "another sound while it plays: its phrase, from the next bar"); }
{ run(OLD, "r.bin", save(T, 3, "MINE 3", 33), DONE); run(OLD, "r.bin", save(T, 200, "MINE 200", 44), DONE); const g = under("r.bin", NEW), was = run(NEW, g, "", T + 400, [[T, FM1Bank.frame(0x24, 1, [])]]), u32 = (d, i) => d[i] | d[i + 1] << 8 | d[i + 2] << 16;
  const b = [...new Map(was.usb.filter(a => a.cmd === 0x24 && a.d[1] !== 255).map(a => [a.d[1], { slot: a.d[1], size: u32(a.d, 8), idx: u32(a.d, 16) }])).values()], ask = b.flatMap(k => Array.from({ length: Math.ceil(k.size / 240) }, (_, i) => [k.slot, 0, 0, 0, i * 240 & 255, i * 240 >> 8, 0, 0]));
  const a = run(NEW, g, "", T + 800 + 40 * ask.length, ask.map((p, i) => [T + 40 * i, FM1Bank.frame(0x25, i, p)])).usb, part = i => a.find(x => x.cmd === 0x25 && x.seq === i).d.subarray(8); let at = 0;
  writeFileSync(dir + "banks.json", JSON.stringify(b.map(k => { const n = Math.ceil(k.size / 240), d = Array.from({ length: n }, (_, i) => [...part(at + i)]).flat().slice(0, k.size); at += n; return [k.idx, d]; })));
  console.log(execFileSync("python3", ["tests/editor/backup.py", "real", dir], { cwd: root }).toString().split("\n").filter(l => l.startsWith("FAIL") || l.startsWith("     ")).join("\n"));
  let t = T; const sent = JSON.parse(readFileSync(dir + "sent.json", "utf8")).map(f => { const p = FM1Bank.parse(Uint8Array.from(f)), at = t; t += p && p.cmd === 0x26 && p.d[0] === 0x45 ? 2500 : 40; return [at, f]; });
  const l = run(NEW, g, "", t + 2000, sent), is = run(NEW, g), no = l.usb.filter((x, i, a) => x.cmd === 0x26 && x.d[0] && a[i - 1]?.seq !== x.seq).length; console.log(`     ${sent.length} messages, ${b.length} banks there, ${no} refused`);
  ck(!was.newList && is.newList && is.s.every((s, i) => !i || (i === LIST + 1 ? same(s, was.s[3]) : i === 200 ? same(s, was.s[200]) : same(s, N.s[i]))), "the editor's button for the new list, on the real firmware: the list, the one of one's own from 3 in " + (LIST + 1) + " (" + is.s[LIST + 1].name + ") and the one in 200 (" + is.s[200].name + ")"); }
console.log(bad ? "FAILED" : "KLART"); process.exit(bad ? 1 : 0);
