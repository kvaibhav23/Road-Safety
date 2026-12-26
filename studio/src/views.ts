// Draws the road. Everything drawn comes from the virtual world and the firmware's outputs.
import { F, type Sim } from "./engine";
import { fmt, shortName } from "./words";

const LEN: Record<string, [len: number, wide: number, high: number]> = { truck: [9, 2.5, 3.3], bus: [11, 2.5, 3.1], tractor: [6, 2, 2.4], pickup_lcv: [5, 1.8, 1.9], motorcycle: [2, 0.8, 1.6], scooter: [2, 0.8, 1.6], moped: [2, 0.8, 1.6], escooter: [2, 0.8, 1.6], auto_rickshaw: [2.8, 1.4, 1.8], e_rickshaw: [2.8, 1.1, 1.8] };
const dims = (t: string) => LEN[t] ?? [4.2, 1.7, 1.5];
const LIGHT = ["", "#30d070", "#ffb81c", "#ff4b3e"];
export interface ViewState { x: number; span: number; dir: Map<number, number>; px: Map<number, number>; rings: { t: number; x: number; left: number; born: number }[]; tx: Map<number, boolean> }
export const newView = (): ViewState => ({ x: NaN, span: 600, dir: new Map(), px: new Map(), rings: [], tx: new Map() });
const font = (px: number, bold = true) => `${bold ? 700 : 400} ${px}px Overpass, "Noto Sans Devanagari", sans-serif`;
function label(c: CanvasRenderingContext2D, text: string, x: number, y: number, W: number, colour = "#f3f6f4", bg = "rgb(16 23 27 / .82)") {
  c.font = font(14); const w = c.measureText(text).width + 10; x = Math.max(4, Math.min(W - w - 4, x - w / 2)); c.fillStyle = bg; c.fillRect(x, y - 15, w, 20); c.fillStyle = colour; c.textAlign = "left"; c.fillText(text, x + 5, y);
}

/** Top view on a straightened road. Across the road is drawn larger so vehicles can be seen. */
export function topView(c: CanvasRenderingContext2D, W: number, H: number, sim: Sim, sel: number, watch: number, stopping: number, v: ViewState) {
  const f = sim.frame(), n = sim.cars.length, me = f(sel, F.x), dirOf = (i: number) => v.dir.get(i) ?? 1, now = sim.time;
  for (let i = 0; i < n; i++) { const x = f(i, F.x), p = v.px.get(i); if (p !== undefined && Math.abs(x - p) > 0.02 && Math.abs(x - p) < 50) v.dir.set(i, x > p ? 1 : -1); v.px.set(i, x);
    const tx = f(i, F.tx) > 0; if (tx && !v.tx.get(i)) v.rings.push({ t: now, x, left: f(i, F.left), born: now }); v.tx.set(i, tx); }
  const dir = dirOf(sel); let gap = Infinity, ahead = -1;
  for (let i = 0; i < n; i++) if (i !== sel && f(i, F.x) < 1e8) { const d = (f(i, F.x) - me) * dir; if (d > 0 && d < gap && sim.cars[i].role === "hazard") { gap = d; ahead = i; } }
  if (ahead < 0) for (let i = 0; i < n; i++) if (i !== sel && f(i, F.x) < 1e8) { const d = (f(i, F.x) - me) * dir; if (d > 0 && d < gap) { gap = d; ahead = i; } }
  const want = Math.min(1100, Math.max(260, (gap < 1500 ? gap : 500) * 1.3)), centre = me + dir * want * 0.36;
  if (!Number.isFinite(v.x) || Math.abs(v.x - centre) > 1500) { v.x = centre; v.span = want; }
  v.span += (want - v.span) * 0.08; v.x += (centre - v.x) * 0.35;
  const sx = (x: number) => W / 2 + ((x - v.x) / v.span) * W, sy = (left: number) => H * 0.55 - left * (H / 80) * (Math.abs(left) > 12 ? 1 : 2.1);
  c.fillStyle = "#22302a"; c.fillRect(0, 0, W, H);
  c.fillStyle = "#363f45"; c.fillRect(0, sy(3.2), W, sy(-6.7) - sy(3.2));
  if (sim.cars.some((_, i) => Math.abs(f(i, F.left)) > 12 && f(i, F.x) < 1e8)) { const side = sim.cars.map((_, i) => f(i, F.left)).find((l) => Math.abs(l) > 12)!; c.fillStyle = "#2f383d"; c.fillRect(0, sy(side) - 9, W, 18); c.fillStyle = "#b4c1c4"; c.font = font(14, false); c.textAlign = "right"; c.fillText(`${fmt(Math.abs(side))} m to the side`, W - 8, sy(side) - 13); }
  c.strokeStyle = "#f3f6f4"; c.lineWidth = 2; for (const l of [2.6, -6.1]) { c.beginPath(); c.moveTo(0, sy(l)); c.lineTo(W, sy(l)); c.stroke(); }
  c.lineWidth = 2; c.beginPath(); const step = v.span > 700 ? 40 : 20; for (let x = Math.floor((v.x - v.span / 2) / step) * step; x < v.x + v.span / 2; x += step) { c.moveTo(sx(x), sy(-1.75)); c.lineTo(sx(x + step * 0.4), sy(-1.75)); } c.stroke();
  c.fillStyle = "#b4c1c4"; c.font = font(14, false); c.textAlign = "center"; for (let x = Math.ceil((v.x - v.span / 2) / 100) * 100; x < v.x + v.span / 2; x += 100) { c.fillRect(sx(x), H - 24, 1, 6); if (v.span < 800 || x % 200 === 0) c.fillText(`${fmt((x - me) * dir)} m`, sx(x), H - 6); }
  v.rings = v.rings.filter((r) => now - r.born < 0.9 && now >= r.born);
  for (const r of v.rings) { const k = (now - r.born) / 0.9; c.strokeStyle = `rgb(143 208 255 / ${1 - k})`; c.lineWidth = 3; c.beginPath(); c.arc(sx(r.x), sy(r.left), 8 + k * W * 0.3, 0, 7); c.stroke(); }
  if (f(sel, F.kmh) > 3 && stopping > 0) { const a = sx(me), b = sx(me + dir * stopping), y = sy(f(sel, F.left)); c.fillStyle = "rgb(255 184 28 / .28)"; c.fillRect(Math.min(a, b), y - 13, Math.abs(b - a), 26); c.fillStyle = "#ffb81c"; c.fillRect(b - 1.5, y - 17, 3, 34); label(c, `stops in ${fmt(stopping)} m`, b, y + 34, W, "#ffb81c"); }
  if (ahead >= 0 && gap < 3000) { const y = sy(8.6); c.strokeStyle = "#f3f6f4"; c.lineWidth = 1.5; c.beginPath(); c.moveTo(sx(me), y); c.lineTo(sx(f(ahead, F.x)), y); c.stroke(); label(c, `${fmt(gap)} m`, (Math.max(0, Math.min(W, sx(me))) + Math.max(0, Math.min(W, sx(f(ahead, F.x))))) / 2, y + 5, W); }
  const names = n <= 6;
  for (let i = 0; i < n; i++) {
    const x = sx(f(i, F.x)); if (x < -40 || x > W + 40) continue; const y = sy(f(i, F.left)), [len, wide] = dims(sim.cars[i].type), w = Math.max(14, (len / v.span) * W), h = Math.max(9, wide * 6), d = dirOf(i);
    c.fillStyle = f(i, F.hit) ? "#ff6b61" : i === sel ? "#ffffff" : sim.cars[i].box ? "#7fd0ab" : "#93a1a6"; c.beginPath(); c.roundRect(x - w / 2, y - h / 2, w, h, 3); c.fill();
    c.fillStyle = "#1c2328"; c.fillRect(d > 0 ? x + w / 2 - 5 : x - w / 2 + 2, y - h / 2 + 2, 3, h - 4);
    if (f(i, F.lamp) > 0) { c.fillStyle = "#ffb81c"; for (const q of [-1, 1]) for (const e of [-1, 1]) { c.beginPath(); c.arc(x + (e * w) / 2, y + (q * h) / 2, 4.5, 0, 7); c.fill(); } }
    const tri = LIGHT[f(i, F.triangle)]; if (tri) { c.fillStyle = tri; c.beginPath(); c.moveTo(x, y - h / 2 - 15); c.lineTo(x + 8, y - h / 2 - 2); c.lineTo(x - 8, y - h / 2 - 2); c.fill(); }
    if (names || i === sel || i === watch || sim.cars[i].role === "hazard") label(c, `${sim.cars[i].box ? "" : "no box, "}${shortName[sim.cars[i].type] ?? sim.cars[i].name} ${fmt(f(i, F.kmh))} km/h`, x, f(i, F.left) < -1 || (i !== sel && Math.abs(x - sx(me)) < 170) ? y + h / 2 + 24 : y - h / 2 - 19, W, i === sel ? "#ffffff" : "#cfe0d8");
  }
}

/** What the driver of one vehicle sees */
export function driverView(c: CanvasRenderingContext2D, W: number, H: number, sim: Sim, sel: number, sight: number, voice: string, v: ViewState) {
  const f = sim.frame(), me = f(sel, F.x), dir = v.dir.get(sel) ?? 1, dark = sight < 1000, hz = H * 0.44, foc = W * 0.85, eye = 1.5;
  const sky = c.createLinearGradient(0, 0, 0, hz); sky.addColorStop(0, dark ? "#0a1016" : "#8fb6d6"); sky.addColorStop(1, dark ? "#1a252d" : "#dbe6ea"); c.fillStyle = sky; c.fillRect(0, 0, W, hz + 1); c.fillStyle = dark ? "#131c18" : "#6f8161"; c.fillRect(0, hz, W, H - hz);
  if (me > 1e8) return;
  const N = 60, far = 500, pts = sim.road(me, me + dir * far, N), h0 = Math.atan2(pts[2] - pts[0], pts[3] - pts[1]), sn = Math.sin(h0), cs = Math.cos(h0), E = f(sel, F.e), Nn = f(sel, F.n);
  const cam = (e: number, n: number): [number, number] => [(e - E) * cs - (n - Nn) * sn, (e - E) * sn + (n - Nn) * cs];             // metres right, metres ahead
  const px = (right: number, ahead: number, up = 0): [number, number] => [W / 2 + (right / ahead) * foc, hz + ((eye - up) / ahead) * foc];
  const at = (i: number, left: number) => { const j = Math.min(N - 2, i), e = pts[2 * j + 2] - pts[2 * j], n = pts[2 * j + 3] - pts[2 * j + 1], q = Math.hypot(e, n) || 1, l = left * dir; return cam(pts[2 * i] - (n / q) * l, pts[2 * i + 1] + (e / q) * l); };
  const strip = (a: number, b: number, colour: string, from = 0, to = N - 1) => { const L: [number, number][] = [], R: [number, number][] = []; for (let i = from; i <= to; i++) { const p = at(i, a), q = at(i, b); if (p[1] < 2.2) { p[0] = at(i, a)[0]; p[1] = 2.2; q[1] = 2.2; } L.push(px(p[0], p[1])); R.push(px(q[0], Math.max(2.2, q[1]))); } c.fillStyle = colour; c.beginPath(); L.forEach((p, i) => (i ? c.lineTo(...p) : c.moveTo(...p))); R.reverse().forEach((p) => c.lineTo(...p)); c.fill(); };
  strip(3.2, -6.7, dark ? "#2a3237" : "#59636a"); strip(2.7, 2.5, "#e9eeeb"); strip(-6, -6.2, "#e9eeeb");
  const seg = far / (N - 1), off = ((me * dir) % 18 + 18) % 18; for (let s = -off; s < far; s += 18) { const i0 = (s + 0) / seg, i1 = (s + 6) / seg; if (i1 < 0.3 || i1 > N - 2) continue; const lerp = (t: number, l: number) => { t = Math.max(0, t); const k = Math.floor(t), a = at(k, l), b = at(k + 1, l), u = t - k; return [a[0] + (b[0] - a[0]) * u, Math.max(2.2, a[1] + (b[1] - a[1]) * u)] as [number, number]; }; const q = [lerp(i0, -1.68), lerp(i1, -1.68), lerp(i1, -1.82), lerp(i0, -1.82)].map((p) => px(...p)); c.fillStyle = "#e9eeeb"; c.beginPath(); q.forEach((p, i) => (i ? c.lineTo(...p) : c.moveTo(...p))); c.fill(); }
  const cars = sim.cars.map((_, i) => i).filter((i) => i !== sel && f(i, F.x) < 1e8).map((i) => ({ i, p: cam(f(i, F.e), f(i, F.n)) })).filter((q) => q.p[1] > 3 && q.p[1] < 1500).sort((a, b) => b.p[1] - a.p[1]);
  for (const { i, p } of cars) {
    const [, w, h] = dims(sim.cars[i].type), a = px(p[0] - w / 2, p[1], h), b = px(p[0] + w / 2, p[1], 0), bw = b[0] - a[0], bh = b[1] - a[1], seen = p[1] <= sight * 1.02, fade = seen ? Math.min(1, Math.max(0.35, 1.25 - p[1] / sight)) : 0, blink = f(i, F.lamp) > 0;
    if (fade) { c.globalAlpha = fade; c.fillStyle = dims(sim.cars[i].type)[2] > 3 ? "#8b5a33" : "#75838a"; c.fillRect(a[0], a[1], bw, bh); c.fillStyle = "#14191c"; c.fillRect(a[0], b[1] - bh * 0.14, bw, bh * 0.14); c.fillStyle = "#d3262b"; c.fillRect(a[0] + bw * 0.05, b[1] - bh * 0.32, bw * 0.12, bh * 0.09); c.fillRect(b[0] - bw * 0.17, b[1] - bh * 0.32, bw * 0.12, bh * 0.09); c.globalAlpha = 1; }
    if (blink) { const r = Math.max(2.2, bw * 0.09), y = b[1] - bh * 0.42; for (const x of [a[0] + bw * 0.08, b[0] - bw * 0.08]) { const g = c.createRadialGradient(x, y, 0, x, y, r * 4); g.addColorStop(0, "rgb(255 190 40 / .95)"); g.addColorStop(1, "rgb(255 170 0 / 0)"); c.fillStyle = g; c.fillRect(x - r * 4, y - r * 4, r * 8, r * 8); } }
    if (p[1] < 1200 && sim.cars[i].role === "hazard") label(c, `${shortName[sim.cars[i].type]}, ${fmt(p[1])} m`, (a[0] + b[0]) / 2, a[1] - 8, W, "#f3f6f4");
  }
  const dy = H * 0.86; c.fillStyle = "#0c1114"; c.beginPath(); c.moveTo(0, H); c.lineTo(0, dy + 14); c.quadraticCurveTo(W / 2, dy - 18, W, dy + 14); c.lineTo(W, H); c.fill();
  c.fillStyle = "#f3f6f4"; c.font = font(22); c.textAlign = "left"; c.fillText(`${fmt(f(sel, F.kmh))} km/h`, 14, H - 10);
  const tri = f(sel, F.triangle), tx = W - 34, ty = H - 34; if (f(sel, F.state) >= 0) { c.fillStyle = LIGHT[tri] || "#28343a"; c.strokeStyle = "#8b9a9f"; c.lineWidth = 1.5; c.beginPath(); c.moveTo(tx, ty); c.lineTo(tx + 17, ty + 27); c.lineTo(tx - 17, ty + 27); c.closePath(); c.fill(); c.stroke(); }
  if (voice) { c.font = font(18); const w = Math.min(W - 24, c.measureText(voice).width + 26); c.fillStyle = tri === 3 ? "#ff6b61" : "#ffb81c"; c.beginPath(); c.roundRect(W / 2 - w / 2, H * 0.08, w, 36, 6); c.fill(); c.fillStyle = "#1c1300"; c.textAlign = "center"; c.fillText(voice, W / 2, H * 0.08 + 25, w - 14); }
  if (f(sel, F.hit)) { c.fillStyle = "rgb(200 16 46 / .82)"; c.fillRect(0, H * 0.3, W, 46); c.fillStyle = "#fff"; c.font = font(22); c.textAlign = "center"; c.fillText(`Crash at ${fmt(f(sel, F.hitKmh))} km/h`, W / 2, H * 0.3 + 31); }
}
