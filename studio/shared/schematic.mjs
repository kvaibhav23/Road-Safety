// Lays out the wiring drawing from data/netlist.csv. Used by the Wiring tab and by tools/gen_drawings.py.
// Only the place of each block is chosen here. Pins, wires and names all come from the netlist.
export const BLOCKS = {
  H1: { of: "HARNESS", pins: ["RED", "BLACK"], title: "Battery wires", group: "Power", x: 70, y: 60 },
  F1: { title: "Fuse", group: "Power", x: 330, y: 60 },
  D1: { title: "Surge guard", group: "Power", x: 680, y: 60 },
  C1: { title: "Hold-up capacitors", group: "Power", x: 1030, y: 60 },
  U4: { title: "5 V converter", group: "Power", x: 1380, y: 60 },
  R1: { title: "150k", group: "Power", x: 330, y: 260 },
  R2: { title: "10k", group: "Power", x: 330, y: 390 },
  POD: { title: "Light pod", group: "Pod", x: 330, y: 540 },
  H4: { of: "HARNESS", pins: ["SEAL_LOOP"], title: "Seal loop", group: "Pod", x: 40, y: 600 },
  U1: { title: "Brain, ESP32-C3", group: "Brain", x: 600, y: 330 },
  U3: { title: "868 MHz radio", group: "Radio", x: 1000, y: 270 },
  AE1: { title: "Radio antenna", group: "Radio", x: 1330, y: 270 },
  U2: { title: "GPS receiver", group: "GPS", x: 1000, y: 500 },
  AE2: { title: "GPS antenna", group: "GPS", x: 1330, y: 370 },
  U6: { title: "Outputs, 74HC595", group: "Outputs", x: 1000, y: 680 },
  R3: { title: "100k", group: "Outputs", x: 1330, y: 480 },
  Q1: { title: "Left lamp switch", group: "Outputs", x: 1330, y: 580 },
  R4: { title: "220k", group: "Outputs", x: 1330, y: 720 },
  Q2: { title: "Right lamp switch", group: "Outputs", x: 1330, y: 820 },
  H2: { of: "HARNESS", pins: ["YELLOW", "GREEN", "BLUE"], title: "Indicator wires", group: "Outputs", x: 1640, y: 620 },
  U5: { title: "Amplifier", group: "Sound", x: 1000, y: 1010 },
  K1: { title: "Speaker relay", group: "Sound", x: 1330, y: 970 },
  H3: { of: "HARNESS", pins: ["STEREO_P", "STEREO_N", "SPEAKER_P", "SPEAKER_N"], title: "Stereo and speaker", group: "Sound", x: 1640, y: 980 },
};
export const SIZE = [1880, 1250];
const W = 170, PITCH = 24, HEAD = 34;
const RAILS = new Set(["GND", "5V", "3V3", "VBAT_F"]);
export const GROUP_COLOUR = { Power: "#c2410c", Pod: "#be185d", Brain: "#006b3c", Radio: "#1d4ed8", GPS: "#6d28d9", Outputs: "#a16207", Sound: "#0f766e" };
const NET_COLOUR = { VBAT_IN: "#d62828", VBAT_F: "#d62828", GND: "#222222", "5V": "#c2410c", "3V3": "#db2777", LAMP_LEFT: "#b98b00", LAMP_RIGHT: "#2a9d4a", HAZ_PULSE: "#2563c9", SEAL: "#7a4a24", SEAL_RET: "#7a4a24", STEREO_P: "#8a8a8a", STEREO_N: "#5f5f5f", SPK_P: "#64748b", SPK_N: "#334155" };
const CYCLE = ["#1d4ed8", "#6d28d9", "#0f766e", "#a16207", "#be185d", "#4d7c0f", "#0369a1", "#9f1239"];
export function netColour(net) { if (NET_COLOUR[net]) return NET_COLOUR[net]; let h = 0; for (const c of net) h = (h * 31 + c.charCodeAt(0)) >>> 0; return CYCLE[h % CYCLE.length]; }
export function netVolts(net, battery = 12) {
  if (net === "GND" || net === "SEAL_RET") return "0 V";
  if (/^(VBAT_IN|VBAT_F)$/.test(net)) return `${battery} V`;
  if (/^(LAMP_LEFT|LAMP_RIGHT|LAMP_SENSE|LAMP_L_CTL|LAMP_R_CTL|HAZ_PULSE)$/.test(net)) return `0 or ${battery} V`;
  if (net === "5V") return "5 V";
  if (/^(STEREO|SPK_[PN]|AMP_OUT)/.test(net)) return "sound signal, a few volts";
  if (/^ANT/.test(net)) return "radio signal";
  if (net === "VBAT_SENSE") return `battery / 16, about ${(battery / 16).toFixed(2)} V`;
  if (net === "BUZZER" || net === "SPK_SEL") return "0 or 5 V, through a transistor";
  return "0 or 3.3 V";
}
/** Which rows a wiring kit uses */
export function rowInKit(row, kit) {
  if (!kit) return true;
  const ends = [row.from, row.to].join(" "), open = ["K3", "K4", "K5", "K6"].includes(kit);
  if (open) return !/\bU5\.|\bK1\.|HARNESS\.(STEREO|SPEAKER|BLUE)/.test(ends);
  if (/POD\.BUZZER/.test(ends)) return false;
  return kit === "K1" || !/HARNESS\.BLUE/.test(ends);
}
const blockOf = (end) => { const [ref, pin] = end.split("."); return ref === "HARNESS" ? Object.keys(BLOCKS).find((k) => BLOCKS[k].of === "HARNESS" && BLOCKS[k].pins.includes(pin)) : ref; };

/** rows of the netlist -> blocks with pins, and one drawn item per row */
export function layout(rows) {
  const pins = {};                                                     // block -> pin -> {side, want}
  for (const r of rows) {
    const a = blockOf(r.from), b = blockOf(r.to);
    for (const [me, other, end] of [[a, b, r.from], [b, a, r.to]]) {
      if (!BLOCKS[me]) throw new Error("no place for " + end);
      const pin = end.split(".")[1], m = BLOCKS[me], o = BLOCKS[other], key = (pins[me] ??= {}), rail = RAILS.has(r.net);
      const p = (key[pin] ??= { pin, end, rail, votes: 0, want: 0, n: 0 });
      if (!rail) { p.rail = false; p.votes += o.x > m.x ? 1 : o.x < m.x ? -1 : 0.4; p.want += o.y; p.n++; }
    }
  }
  const blocks = {};
  for (const [id, b] of Object.entries(BLOCKS)) {
    const list = Object.values(pins[id] ?? {}), sig = list.filter((p) => !p.rail), left = sig.filter((p) => p.votes < 0), right = sig.filter((p) => p.votes >= 0), rails = list.filter((p) => p.rail);
    const byY = (p, q) => p.want / p.n - q.want / q.n;
    left.sort(byY); right.sort(byY);
    for (const p of rails) (left.length <= right.length ? left : right).push(p);
    const h = HEAD + Math.max(left.length, right.length, 1) * PITCH + 6, at = {};
    left.forEach((p, i) => (at[p.pin] = { x: b.x, y: b.y + HEAD + i * PITCH + 8, side: -1, name: p.pin }));
    right.forEach((p, i) => (at[p.pin] = { x: b.x + W, y: b.y + HEAD + i * PITCH + 8, side: 1, name: p.pin }));
    blocks[id] = { id, ref: b.of ? "" : id, title: b.title, group: b.group, x: b.x, y: b.y, w: W, h, pins: at };
  }
  const channel = {}; let lane = 0;
  const step = (x) => { const k = Math.round(x / 40); channel[k] = (channel[k] ?? 0) + 1; return channel[k]; };
  const wires = rows.map((r) => {
    const a = blocks[blockOf(r.from)].pins[r.from.split(".")[1]], b = blocks[blockOf(r.to)].pins[r.to.split(".")[1]], colour = netColour(r.net), base = { row: r, colour, a, b };
    if (RAILS.has(r.net)) {                                            // power and earth: a short stub with the name, as in normal schematics
      const s = (p) => `M${p.x},${p.y}h${p.side * 16}`;
      return { ...base, rail: true, d: s(b) + s(a), label: { x: b.x + b.side * 20, y: b.y + 5, anchor: b.side > 0 ? "start" : "end", text: r.net }, labelA: { x: a.x + a.side * 20, y: a.y + 5, anchor: a.side > 0 ? "start" : "end", text: r.net } };
    }
    const far = Math.abs(a.x - b.x) > 400 && !(a.side > 0 && b.side < 0 && Math.abs(a.x - b.x) < 480);
    if (a.side === b.side && Math.abs(a.x - b.x) < 60) { const x = Math.max(a.x * a.side, b.x * a.side) * a.side + a.side * (18 + 11 * step(a.x)); return { ...base, d: `M${a.x},${a.y}H${x}V${b.y}H${b.x}` }; }
    if (far || a.side === b.side || (a.side > 0 ? a.x > b.x : a.x < b.x)) {
      const y = 1190 + 14 * lane++, x1 = a.x + a.side * (18 + 11 * step(a.x)), x2 = b.x + b.side * (18 + 11 * step(b.x));
      return { ...base, d: `M${a.x},${a.y}H${x1}V${y}H${x2}V${b.y}H${b.x}` };
    }
    const l = a.x < b.x ? a : b, x = l.x + 18 + 11 * step(l.x);
    return { ...base, d: `M${a.x},${a.y}H${x}V${b.y}H${b.x}` };
  });
  return { blocks: Object.values(blocks), wires };
}
const esc = (s) => String(s).replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;").replace(/"/g, "&quot;");
/** Plain SVG text, for files. "only" keeps the wires between the named blocks, for the pictures in the SOP */
export function svg(rows, only) {
  let { blocks, wires } = layout(rows), view = [0, 0, ...SIZE];
  if (only) {
    const has = (p) => only.some((k) => Object.values(blocks.find((b) => b.id === k).pins).includes(p));
    wires = wires.filter((w) => (has(w.a) && has(w.b)) || (w.rail && (has(w.a) || has(w.b))));
    const ends = new Set(wires.flatMap((w) => [w.a, w.b]));
    blocks = blocks.filter((b) => only.includes(b.id)).map((b) => ({ ...b, pins: Object.fromEntries(Object.entries(b.pins).filter(([, p]) => ends.has(p))) }));
    const x0 = Math.min(...blocks.map((b) => b.x)) - 90, y0 = Math.min(...blocks.map((b) => b.y)) - 14, x1 = Math.max(...blocks.map((b) => b.x + b.w)) + 90, y1 = Math.max(...blocks.map((b) => b.y + b.h)) + 14;
    view = [x0, y0, x1 - x0, y1 - y0];
    wires = wires.map((w) => (w.rail ? { ...w, near: [has(w.b), has(w.a)] } : w));
  }
  const t = (x, y, s, o = "") => `<text x="${x}" y="${y}" ${o}>${esc(s)}</text>`;
  let o = `<svg xmlns="http://www.w3.org/2000/svg" viewBox="${view.join(" ")}" width="${view[2]}" height="${view[3]}" font-family="Helvetica" font-size="14"><rect width="${SIZE[0]}" height="${SIZE[1]}" fill="#ffffff"/>`;
  if (!only) o += t(20, 30, "SANKET circuit, drawn from data/netlist.csv", 'font-size="20" font-weight="bold"');
  const said = new Set();
  for (const w of wires) {
    o += `<path data-row="${w.row.id}" data-net="${esc(w.row.net)}" data-from="${esc(w.row.from)}" data-to="${esc(w.row.to)}" d="${w.d}" fill="none" stroke="${w.colour}" stroke-width="1.8"/>`;
    for (const l of (w.rail ? [w.label, w.labelA].filter((_, i) => !w.near || w.near[i]) : []).filter((q) => !said.has(q.x + "," + q.y) && said.add(q.x + "," + q.y))) o += t(l.x, l.y, l.text, `text-anchor="${l.anchor}" fill="${w.colour}" font-size="12"`);
  }
  for (const b of blocks) {
    o += `<rect x="${b.x}" y="${b.y}" width="${b.w}" height="${b.h}" fill="#ffffff" stroke="${GROUP_COLOUR[b.group]}" stroke-width="2"/>` + t(b.x + 8, b.y + 20, (b.ref ? b.ref + " " : "") + b.title, `font-size="12.5" font-weight="bold" fill="${GROUP_COLOUR[b.group]}"`);
    for (const p of Object.values(b.pins)) o += `<circle cx="${p.x}" cy="${p.y}" r="3" fill="${GROUP_COLOUR[b.group]}"/>` + t(p.x - p.side * 8, p.y + 5, p.name, `text-anchor="${p.side > 0 ? "end" : "start"}" font-size="12"`);
  }
  return o + "</svg>\n";
}
