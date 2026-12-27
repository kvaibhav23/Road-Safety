// Opens the built app in the installed Chrome with the network blocked, and checks the acceptance list.
// Usage: node test/app.mjs [screenshot folder]   Writes ../evidence/studio-tests.txt
import fs from "node:fs"; import http from "node:http"; import path from "node:path"; import { fileURLToPath } from "node:url"; import { chromium } from "playwright-core";
const here = path.dirname(fileURLToPath(import.meta.url)), dist = path.join(here, "../dist"), shots = process.argv[2], data = JSON.parse(fs.readFileSync(path.join(here, "../src/generated/data.json")));
const type = { ".html": "text/html", ".js": "text/javascript", ".css": "text/css", ".wasm": "application/wasm", ".glb": "model/gltf-binary", ".svg": "image/svg+xml" };
const server = http.createServer((q, r) => { const f = path.join(dist, decodeURIComponent(new URL(q.url, "http://x").pathname).replace(/\/$/, "/index.html")); if (!f.startsWith(dist) || !fs.existsSync(f)) { r.writeHead(404).end(); return; } r.writeHead(200, { "content-type": type[path.extname(f)] ?? "application/octet-stream" }).end(fs.readFileSync(f)); });
await new Promise((r) => server.listen(0, "127.0.0.1", r));
const base = `http://127.0.0.1:${server.address().port}/`, results = [], times = [], outside = new Set(), errors = [];
const ok = (n, what, pass, more = "") => results.push({ n, line: `${pass ? "PASS" : "FAIL"}  ${n}  ${what}${more ? ": " + more : ""}`, pass });
const browser = await chromium.launch({ channel: "chrome", headless: true, args: [process.platform === "darwin" ? "--use-angle=metal" : "--enable-unsafe-swiftshader", "--enable-gpu", "--autoplay-policy=no-user-gesture-required"] });
async function open(hash, size = [1366, 768]) {
  const page = await (await browser.newContext({ viewport: { width: size[0], height: size[1] }, acceptDownloads: true })).newPage();
  await page.route("**/*", (r) => { const u = r.request().url(); if (u.startsWith(base) || /^(data|blob):/.test(u)) return r.continue(); outside.add(u); return r.abort(); });
  page.on("pageerror", (e) => errors.push(`${hash}: ${e.message}`)); page.on("console", (m) => m.type() === "error" && errors.push(`${hash}: ${m.text()}`));
  await page.goto(base + "#" + hash); await page.waitForSelector("main"); return page;
}
const shot = async (p, n, full = false) => { if (shots) await p.screenshot({ path: path.join(shots, n + ".png"), fullPage: full }); };
const S = (p, f, a) => p.evaluate(f, a);

const jobs = {
  async doubleclick() {   // the single file straight from disk, as after a double-click: no server, no other file, no internet
    const file = "file://" + path.join(here, "../dist/index.html"), p = await (await browser.newContext({ viewport: { width: 1366, height: 768 } })).newPage(), bad = [], asked = [];
    p.on("pageerror", (e) => bad.push(e.message)); p.on("console", (m) => m.type() === "error" && bad.push(m.text())); p.on("request", (q) => { const u = q.url(); if (!/^(data|blob):/.test(u) && !u.startsWith(file)) asked.push(u); });
    await p.goto(file + "#device"); await p.waitForSelector("main"); await p.waitForFunction(() => !document.querySelector(".viewer .tag")); const parts = await p.locator("[data-part]").count(); await shot(p, "doubleclick-device");
    await p.getByRole("tab", { name: "Road test" }).click(); await S(p, () => window.sanket.start({ scenario: "S01", seed: 1 }, { play: true })); await S(p, () => window.sanket.skip(24)); await p.waitForFunction(() => window.sanketPlayed.some((x) => x.clip === 2), null, { timeout: 30000 });
    const v = await S(p, () => [window.sanket.others[0].firstVoiceM, window.sanketPlayed.map((x) => x.clip + ":" + x.seconds.toFixed(2)).join(" ")]); await shot(p, "doubleclick-road");
    ok(18, "opens with a double-click: 3D model, firmware and road test work from one file", parts > 30 && v[0] > 380 && v[0] < 420, `${parts} parts, first voice ${v[0].toFixed(0)} m`); ok(18, "the recorded Hindi line plays", /2:2\.3/.test(v[1]), `clips played with length in seconds: ${v[1]}`);
    await p.getByRole("tab", { name: "Evidence" }).click(); await p.getByTestId("again").click(); await p.waitForFunction(() => /Pass/.test(document.querySelector('[data-testid="scenarios"]')?.textContent ?? "") && !/none/.test(document.querySelector('[data-testid="status"]')?.textContent ?? ""), null, { timeout: 60000 });
    ok(18, "double-click: nothing else is loaded, no errors", !bad.length && !asked.length, [...bad, ...asked].slice(0, 4).join(" | "));
  },
  async device() {
    const p = await open("device"); let hit = 0, all = 0; const missed = [];
    for (const m of ["SANKET-4", "SANKET-2"]) {
      await p.getByRole("button", { name: new RegExp("^" + m) }).click(); await p.waitForFunction(() => !document.querySelector(".viewer .tag")); await p.waitForTimeout(400); await shot(p, "device-" + m);
      for (const q of data.parts3d.parts.filter((x) => !x.only || x.only === m)) { all++; const b = p.locator(`[data-part="${q.ref}"]`); if (await b.count()) { await b.click(); if ((await p.locator("section h2").first().textContent()) === q.name) hit++; else missed.push(q.ref); } else missed.push(q.ref); }
    }
    ok(8, "every part in parts3d.json can be picked, both models", hit === all, `${hit} of ${all} ${missed}`);
    await p.getByRole("button", { name: /^SANKET-4/ }).click(); await p.waitForTimeout(700); await p.locator("input[type=range]").fill("100"); await p.waitForTimeout(500);
    const seen = new Set(), b = await p.locator(".viewer canvas").boundingBox();
    for (let y = 0.06; y < 0.97; y += 0.06) for (let x = 0.2; x < 0.82; x += 0.045) { await p.mouse.click(b.x + b.width * x, b.y + b.height * y); seen.add(await p.locator('.parts [aria-pressed="true"]').getAttribute("data-part")); }
    ok(8, "clicking in the 3D view picks parts", seen.size >= 12, `${seen.size} different parts hit by a grid of clicks`); await shot(p, "device-open");
  },
  async wiring() {
    const p = await open("wiring"), get = () => S(p, () => [...document.querySelectorAll("[data-row]")].map((g) => [g.dataset.net, g.dataset.from, g.dataset.to].join("|") + (g.querySelector(".ink").getTotalLength() > 0 ? "" : "|EMPTY")));
    const want = data.netlist.map((r) => [r.net, r.from, r.to].join("|")).sort(), got = (await get()).sort(); ok(9, "every netlist row is drawn, nothing extra", JSON.stringify(want) === JSON.stringify(got), `${got.length} of ${want.length}`); await shot(p, "wiring", true);
    const kits = {}; for (const k of Object.keys(data.kits)) { await p.locator("select").first().selectOption(k); kits[k] = (await get()).length; } ok(9, "kit filter hides unused wires", kits.K1 > kits.K2 && kits.K2 > kits.K4, JSON.stringify(kits));
  },
  async faults() {
    const p = await open("wiring");
    const test = async (button, code, light, seconds, prep) => { await S(p, (x) => { const s = window.sanket; s.start({ scenario: "S01", seed: 1 }, { play: false }); s.select(x ?? s.watch); s.skip(1); s.length = 7000; }, prep); await p.getByRole("button", { name: button, exact: true }).click(); await S(p, (n) => { const s = window.sanket; s.play(false); s.skip(n); }, seconds); await p.waitForTimeout(150);
      let log = await p.getByTestId("log").textContent(); const health = await S(p, () => document.querySelector('[data-testid="health"]')?.textContent ?? "dark, no power"); return { pass: log.includes(code) && (!light || light === health), text: `log "${log.trim()}", health light ${health}` }; };
    for (const [b, c, l, n] of [["Cut left lamp wire", "LAMP_L_OPEN", "red", 60], ["Cut right lamp wire", "LAMP_R_OPEN", "red", 60], ["Break the seal", "SEAL_OPEN", "red", 20], ["Unplug GPS", "GPS_LOST", "red", 640], ["Low battery", "LOW_BATTERY", "green", 200], ["Cut battery wire", "POWER_CUT", "dark, no power", 5]]) { const r = await test(b, c, l, n); ok(10, `${b}: ${c}`, r.pass, r.text); }
    await p.getByRole("button", { name: "Join battery wire" }).click(); await S(p, () => { window.sanket.play(false); window.sanket.skip(5); }); await p.waitForTimeout(150); ok(10, "after the power returns the box starts again", /START.*POWER_CUT/.test(await p.getByTestId("log").textContent())); await shot(p, "faults", true);
  },
  async road() {
    const p = await open("road"); await shot(p, "road-start");
    await S(p, () => { const s = window.sanket; s.start({ scenario: "S01", seed: 1, ignore: false }, { play: false }); const t = () => s.log.some((l) => l.ev[2] === 2 && l.ev[1] === s.watch && l.t > 0); while (!t()) s.advance(100, false); s.skip(1.2); }); await p.waitForTimeout(300); await shot(p, "road-voice", true);
    ok(5.1, "Why panel shows the five checks with numbers", (await p.locator(".check").count()) === 5, (await p.locator(".check").nth(2).textContent()).slice(1));
    await p.getByTestId("compare").click(); await S(p, () => { const s = window.sanket; s.play(false); s.skip(75); }); await p.waitForTimeout(400); await shot(p, "compare", true);
    const a = await p.getByTestId("result0").textContent(), c = await p.getByTestId("result1").textContent(); ok(5.2, "compare: same seed, without and with", /Crash/.test(a) && /No crash/.test(c), `without "${a}" with "${c}"`);
    const same = await S(p, () => { const s = window.sanket, r = () => { s.start({ scenario: "S01", seed: 7 }, { compare: false, play: false }); s.skip(70); return JSON.stringify([s.log, s.sim.radio(0)]); }; return r() === r(); }); ok(5.3, "same seed gives the same run", same);
    await p.getByTestId("road").selectOption("nh19"); await S(p, () => { const s = window.sanket; s.start({ seed: 1 }, { play: false }); s.skip(45); }); ok(5.4, "real NH-19 road: warns", (await S(p, () => window.sanket.others[0].firstVoiceM)) > 300, `first voice ${(await S(p, () => window.sanket.others[0].firstVoiceM)).toFixed(0)} m`); await p.waitForTimeout(300); await shot(p, "nh19");
    const nh = JSON.parse(fs.readFileSync(path.join(here, "../src/roads/nh19.json"))).points.slice(0, 120), t0 = Date.UTC(2026, 0, 1); let t = 0; const gpx = `<gpx xmlns="http://www.topografix.com/GPX/1/1"><trk><trkseg>${nh.map((q, i) => { if (i) t += Math.hypot((q[0] - nh[i - 1][0]) * 111320, (q[1] - nh[i - 1][1]) * 100200) / 22; return `<trkpt lat="${q[0]}" lon="${q[1]}"><time>${new Date(t0 + t * 1000).toISOString()}</time></trkpt>`; }).join("")}</trkseg></trk></gpx>`;
    await p.getByTestId("gpx").setInputFiles({ name: "synthetic-test-track.gpx", mimeType: "application/gpx+xml", buffer: Buffer.from(gpx) }); await p.waitForFunction(() => window.sanket.road === "gpx"); const g = await S(p, () => { const s = window.sanket; s.play(false); const w = s.others[0]; for (let i = 0; i < 400 && !(s.others[0]?.firstVoiceM > 0) && s.time < s.length; i++) s.skip(5); return [s.others[0]?.firstVoiceM, s.time, s.length]; }); ok(5.5, "GPX replay warns (made-up track, only to test the loader)", g[0] > 100, `first voice ${g[0]?.toFixed(0)} m at ${g[1].toFixed(0)} s of ${g[2].toFixed(0)} s`);
    await p.getByTestId("gpx").setInputFiles({ name: "bad.gpx", mimeType: "application/gpx+xml", buffer: Buffer.from("hello") }); await p.waitForTimeout(200); ok(5.6, "a bad GPX file gives a clear message", (await p.locator('[role="alert"]').count()) === 1);
    const [dl] = await Promise.all([p.waitForEvent("download"), p.getByRole("button", { name: "Save message log (CSV)" }).click()]), txt = fs.readFileSync(await dl.path(), "utf8"); ok(5.7, "message log has version and commit", /^# \d+\.\d+\.\d+\+\w+, commit \w+/.test(txt) && /"[0-9a-f]{60}"/i.test(txt), txt.split("\n")[0]);
  },
  async firstvoice() {
    const p = await open("road"); const first = await S(p, () => { const s = window.sanket; s.start({ scenario: "S01", seed: 1, ignore: true }, { play: false }); s.skip(60); return s.others[0].firstVoiceM; }), C = await S(p, () => document.querySelector('[data-testid="why"]').textContent);
    const set = Number(/First voice is set to ([\d.]+)/.exec(C)[1]), about = (set * 100) / 3.6; ok(2, `first voice at 100 km/h follows alert.first_voice_s (${set} s)`, first > about - 45 && first < about + 10, `${first.toFixed(1)} m, ${set} s of driving is ${about.toFixed(0)} m`);
    const many = await S(p, () => Array.from({ length: 100 }, (_, i) => window.sanketApproach(100, false, 5000 + i)).filter((x) => x >= 0).sort((a, b) => a - b)); ok(2, "first voice at 100 km/h, 100 other approaches", many.length === 100, `average ${(many.reduce((a, b) => a + b, 0) / many.length).toFixed(0)} m, from ${many[0].toFixed(0)} to ${many[99].toFixed(0)} m`);
  },
  async demo() {
    const p = await open("road"); await p.getByRole("button", { name: /demo/ }).click(); const t0 = Date.now(), seen = []; let last = "";
    while (Date.now() - t0 < 120000) { const c = await S(p, () => window.sanket.caption); if (c !== last) { last = c; if (!c) break; seen.push(c.split(":")[0].slice(0, 12)); setTimeout(() => shot(p, "demo" + seen.length).catch(() => 0), 4500); } await p.waitForTimeout(200); }
    const r = [await p.getByTestId("result0").textContent(), await p.getByTestId("result1").textContent()]; const n = (Date.now() - t0) / 1000; ok(17, "guided demo runs to the end", seen.length === 6 && n > 75 && n < 100 && /Crash/.test(r[0]) && !/Crash/.test(r[1]), `${n.toFixed(0)} s, ends with: without "${r[0]}", with "${r[1]}"`); await shot(p, "demo-end");
  },
  async fit() {
    const p = await open("fit"), ids = await S(p, () => [...document.querySelectorAll("[data-vehicle]")].map((x) => x.dataset.vehicle)); let good = 0; await shot(p, "fit");
    for (const id of ids) { await p.locator(`[data-vehicle="${id}"]`).click(); const c = p.getByTestId("card"); if ((await c.locator("svg").count()) === 1 && (await c.locator("h2").textContent()) === data.vehicles.find((v) => v.id === id).name) good++; }
    ok(12, "13 vehicle cards with a drawing", good === 13 && ids.length === 13, `${good}`); let one = 0;
    await S(p, () => document.body.classList.add("card-print")); for (const id of ids) { await S(p, (i) => { location.hash = "fit/" + i; }, id); await p.waitForTimeout(60); const pdf = (await p.pdf({ preferCSSPageSize: true })).toString("latin1"); const n = (pdf.match(/\/Type\s*\/Page[^s]/g) ?? []).length; if (n === 1) one++; else console.log("pages", id, n); } ok(12, "each card prints on one page", one === 13, `${one} of 13`);
    await S(p, () => document.body.classList.remove("card-print")); await p.locator('[data-vehicle="scooter"]').click(); await shot(p, "fit-card", true); await p.getByRole("button", { name: "Test this vehicle" }).click(); ok(12, "Test this vehicle opens the road test", (await S(p, () => window.sanket.sim.cars[window.sanket.watch].type)) === "scooter");
  },
  async evidence() {
    const p = await open("evidence"); await shot(p, "evidence", true); ok(3, "test vectors match in the browser", /3 of 3/.test(await p.getByTestId("vectors").textContent())); await p.getByTestId("again").click(); await p.waitForFunction(() => /Finished/.test(document.querySelector('[data-testid="status"]')?.textContent ?? ""), null, { timeout: 170000 });
    const t = await p.locator('[data-testid="scenarios"] tbody tr').evaluateAll((r) => r.map((x) => x.lastElementChild.textContent)); ok(4, "Run again now, seed 1", t.filter((x) => x === "Pass").length === 14 && t[10] === "Recorded", t.join(" ")); await shot(p, "evidence-again", true);
  },
  async size() { const bad = []; for (const h of ["device", "wiring", "road", "fit", "evidence"]) { const p = await open(h); await p.waitForTimeout(300); const r = await S(p, () => { const small = [...document.querySelectorAll("body *")].filter((e) => [...e.childNodes].some((n) => n.nodeType === 3 && n.textContent.trim()) && e.getClientRects().length && !e.closest("svg") && parseFloat(getComputedStyle(e).fontSize) < 14).length; const svg = [...document.querySelectorAll("svg text")].filter((e) => { const m = e.getScreenCTM(); return m && parseFloat(getComputedStyle(e).fontSize) * m.a < 13.9; }).length; return { small, svg, wide: document.documentElement.scrollWidth > innerWidth }; }); if (r.small || r.svg || r.wide) bad.push(h + JSON.stringify(r)); await p.context().close(); } ok(15, "no text under 14 px and no sideways scroll at 1366 x 768", !bad.length, bad.join(" ")); },
};
const only = process.argv[3]?.split(","), t0 = Date.now(), queue = Object.entries(jobs).filter(([k]) => !only || only.includes(k));
await Promise.all([0, 1, 2, 3].map(async () => { for (let j; (j = queue.shift()); ) { const t = Date.now(); await j[1]().catch((e) => ok(0, j[0], false, e.message.split("\n").slice(0, 3).join(" "))); times.push(`${j[0]} ${((Date.now() - t) / 1000).toFixed(0)} s`); } }));
if (!only || only.includes("speed")) {   // alone, so nothing else slows it: 40 firmware instances
  const count = () => new Promise((r) => { let n = 0; const t = performance.now(), f = () => { n++; performance.now() - t < 2500 ? requestAnimationFrame(f) : r(n / 2.5); }; requestAnimationFrame(f); });
  const e = await browser.newPage(); const cap = await e.evaluate(count); await e.close();      // what this computer gives an empty page: 30 in battery saving mode, 60 or more otherwise
  const p = await open("road"), cdp = await p.context().newCDPSession(p); await cdp.send("Performance.enable"); const busy = async () => Object.fromEntries((await cdp.send("Performance.getMetrics")).metrics.map((m) => [m.name, m.value])), b0 = await busy();
  const r = await S(p, async () => { const s = window.sanket; s.start({ scenario: "S05", seed: 1 }, { compare: true, play: true }); await new Promise((q) => setTimeout(q, 1500)); let n = 0, on = true; const t0 = performance.now(), sim0 = s.sim.time, f = () => { n++; if (on) requestAnimationFrame(f); }; requestAnimationFrame(f); await new Promise((q) => setTimeout(q, 5000)); on = false; s.play(false); const sim1 = s.sim.time, dt = (performance.now() - t0) / 1000, boxes = s.worlds.reduce((a, w) => a + w.cars.length, 0), t1 = performance.now(); s.advance(4000, false); return { fps: n / dt, rate: (sim1 - sim0) / dt, boxes, ms: (performance.now() - t1) / 4 }; });
  const b1 = await busy(), work = ((b1.TaskDuration - b0.TaskDuration) * 1000) / ((b1.Timestamp - b0.Timestamp) * r.fps);
  ok(16, "40 vehicles at normal speed", work < 12 && r.fps > Math.min(60, cap) * 0.9 && r.rate > 0.95, `${r.boxes} vehicles, ${work.toFixed(1)} ms of work per frame (60 frames per second leaves 16.7 ms). Shown: ${r.fps.toFixed(0)} frames per second; an empty page gets ${cap.toFixed(0)} on this computer right now`);
}
ok(13, "works with the network off: no outside requests", outside.size === 0, [...outside].join(" ")); ok(0, "no errors in the browser console", errors.length === 0, [...new Set(errors)].slice(0, 5).join(" | "));
await browser.close(); server.close();
results.sort((a, b) => a.n - b.n); const text = [`SANKET Studio in Chrome, built app, network blocked. Made by: simulation, real firmware`, ...results.map((r) => r.line), `RESULT ${results.every((r) => r.pass) ? "ALL OK" : "SOME FAILED"} (${results.filter((r) => r.pass).length} of ${results.length})`].join("\n");
console.log(text, `\n${((Date.now() - t0) / 1000).toFixed(0)} s: ${times.join(", ")}`); if (!only) fs.writeFileSync(path.join(here, "../../evidence/studio-tests.txt"), text + "\n"); process.exit(results.every((r) => r.pass) ? 0 : 1);
