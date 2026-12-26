// Runs the WebAssembly build in Node: same vectors, same scenarios, same numbers as the laptop build.
// node tools/test_wasm.mjs [part of N, e.g. 0/4]
import fs from "node:fs";
import { spawn } from "node:child_process";
import { fileURLToPath } from "node:url";
const root = new URL("..", import.meta.url), me = fileURLToPath(import.meta.url);
const load = async () => { const M = await (await import(new URL("studio/src/wasm/sanket.js", root))).default(); return { M, call: (n, r, t, a) => M.ccall(n, r, t, a) }; };
const ids = Array.from({ length: 15 }, (_, i) => "S" + String(i + 1).padStart(2, "0"));
if (process.argv[2]) {
  const { call } = await load(), res = [];
  for (const id of process.argv[2].split(",")) for (let s = 1; s <= 5; s++) res.push({ seed: s, ...JSON.parse(call("sk_scenario", "string", ["string", "number"], [id, s])) });
  process.stdout.write(JSON.stringify(res));
} else {
  const { call } = await load();
  const vec = call("sk_vectors", "number", [], []);
  const groups = [["S14"], ["S09"], ["S15", "S05"], ids.filter((i) => !["S14", "S09", "S15", "S05"].includes(i))];
  const parts = await Promise.all(groups.map((g) => new Promise((ok, no) => { const p = spawn(process.execPath, [me, g.join(",")]); let o = ""; p.stdout.on("data", (d) => (o += d)); p.stderr.pipe(process.stderr); p.on("close", (c) => (c ? no(new Error("exit " + c)) : ok(JSON.parse(o)))); })));
  const all = parts.flat();
  const host = fs.readFileSync(new URL("evidence/scenarios.csv", root), "utf8").trim().split("\n").slice(1).map((l) => l.match(/("([^"]*)"|[^,]*)(,|$)/g).map((x) => x.replace(/,$/, "").replace(/^"|"$/g, "")));
  const key = (a, b, c) => [a, b, c].join("|"), H = new Map(host.map((r) => [key(r[0], r[2], r[3]), r[5]]));
  let same = 0, diff = [], pass = 0;
  for (const r of all) { pass += r.pass; for (const c of r.rows) { const h = H.get(key(r.id, r.seed, c.check)); if (h === c.measured) same++; else diff.push(`${r.id} seed ${r.seed} ${c.check}: laptop ${h}, web ${c.measured}`); } }
  const lines = [`WebAssembly build ${call("sk_version", "string", [], [])}, run in Node ${process.version}. Made by: simulation, real firmware`, "", `${vec === 3 ? "pass" : "FAIL"}  message vectors match byte for byte (${vec} of 3)`,
    `${pass === all.length ? "pass" : "FAIL"}  scenarios S01 to S15 with five seeds: ${pass} of ${all.length} pass`, `${diff.length ? "FAIL" : "pass"}  same measured values as the laptop build: ${same} of ${same + diff.length}`, ...diff.slice(0, 20)];
  fs.writeFileSync(new URL("evidence/wasm-tests.txt", root), lines.join("\n") + "\n");
  console.log(lines.join("\n"));
  process.exit(vec === 3 && pass === all.length && !diff.length ? 0 : 1);
}
