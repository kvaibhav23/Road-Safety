import { fileLink } from "../files";
import { useEffect, useMemo, useState } from "react";
import { GROUP_COLOUR, SIZE, layout, netVolts, rowInKit } from "../../shared/schematic.mjs";
import { FAULT, decode, type Detail } from "../engine";
import { session, useSession } from "../session";
import { classWord, data, fmt, lightWord, logWord, msgStateWord, stateWord, vehicle as vehicleOf, type Net } from "../words";

type Lab = { x: number; y: number; anchor: string; text: string };
/** Live level of a net, read from the running firmware's own output register */
function live(net: string, d: Detail | null): string {
  const fw = d?.fw; if (!d || !fw) return "";
  if (d.wireCut) return "0 V, wire cut";
  const pin = data.netlist.find((r) => r.net === net && r.from.startsWith("U6.Q"));
  if (pin) return fw.outputs & (1 << Number(pin.from.slice(4))) ? "ON" : "off";
  if (net === "VBAT_IN" || net === "VBAT_F") return `${fmt(d.volts, 1)} V`;
  if (net === "VBAT_SENSE") return `${fmt(d.volts / 16, 2)} V`;
  if (net === "LAMP_LEFT") return d.cutL ? "wire cut" : d.lampL ? "ON" : "off";
  if (net === "LAMP_RIGHT") return d.cutR ? "wire cut" : d.lampR ? "ON" : "off";
  if (net === "SEAL") return d.sealBroken ? "high, loop broken" : "low, loop whole";
  if (net === "GPS_TX") return d.gpsUnplugged ? "silent" : "NMEA text";
  return "";
}
export function Wiring({ vehicle }: { vehicle: string }) {
  const s = useSession(), [kit, setKit] = useState(vehicle ? vehicleOf(vehicle).kit : ""), [sel, setSel] = useState<number | null>(null), [whole, setWhole] = useState(false);
  useEffect(() => { if (vehicle) setKit(vehicleOf(vehicle).kit); }, [vehicle]);
  const rows = useMemo(() => data.netlist.filter((r) => rowInKit(r, kit)), [kit]), draw = useMemo(() => layout(rows), [rows]), used = new Set(rows.flatMap((r) => [r.from, r.to]));
  const d = s.detail, fw = d?.fw ?? null, row = rows.find((r) => r.id === sel) ?? null, volts = kit ? data.kits[kit].voltage : d ? (fw?.is24v ? 24 : 12) : 12, car = session.sim.cars[s.selected];
  const msg = fw?.lastTx ? { hex: fw.lastTx, who: "sent" } : fw?.lastRx ? { hex: fw.lastRx, who: "heard" } : null, m = msg ? decode(msg.hex) : null;
  const fault = (on: boolean, kind: number, a: string, b: string, onv = 1, offv = 0, extra?: () => void) => <button aria-pressed={on} onClick={() => { session.fault(kind, on ? offv : onv); if (on) extra?.(); if (!session.playing && session.time < session.length) session.play(true); }}>{on ? b : a}</button>;
  return <div className="wiring">
    <div className="stack">
      <div className="row"><h2 style={{ marginRight: 8 }}>Wiring{vehicle ? ` for ${vehicleOf(vehicle).name}` : ""}</h2>
        <label>Kit <select value={kit} onChange={(e) => setKit(e.target.value)}><option value="">All wires</option>{Object.entries(data.kits).map(([k, v]) => <option key={k} value={k}>{k}, {v.name}</option>)}</select></label>
        <span className="soft">{rows.length} of {data.netlist.length} connections, drawn from data/netlist.csv</span><button aria-pressed={whole} onClick={() => setWhole(!whole)}>Fit whole drawing</button><a href={fileLink("drawings/schematic.pdf")} download>Schematic PDF</a>{kit && <a href={`./drawings/harness-${kit}.pdf`} download>Harness {kit} PDF</a>}</div>
      <div className={"sheet" + (whole ? " fit" : "")} tabIndex={0} aria-label="Wiring drawing">
        <svg viewBox={`0 0 ${SIZE[0]} ${SIZE[1]}`} data-testid="schematic">
          {draw.wires.map((w: { row: unknown; colour: string; d: string; label?: Lab; labelA?: Lab }) => { const r = w.row as Net, l = live(r.net, d), on = l === "ON", same = row?.net === r.net;
            return <g key={r.id} className={"wire" + (same ? " lit" : "") + (on ? " live" : "")} data-row={r.id} data-net={r.net} data-from={r.from} data-to={r.to} tabIndex={0} role="button" aria-label={`${r.net}, ${r.from} to ${r.to}`} onMouseEnter={() => setSel(r.id)} onFocus={() => setSel(r.id)} onClick={() => setSel(r.id)}>
              <path className="hit" d={w.d} /><path className="ink" d={w.d} stroke={w.colour} strokeDasharray={/cut|broken|silent/.test(l) ? "6 6" : undefined} />
              {w.label && [w.label, w.labelA!].map((q, i) => <text key={i} x={q.x} y={q.y} textAnchor={q.anchor as "start"} fill={w.colour} fontSize="14">{q.text}</text>)}</g>; })}
          {draw.blocks.filter((b) => Object.keys(b.pins).length).map((b) => <g key={b.id} pointerEvents="none"><rect x={b.x} y={b.y} width={b.w} height={b.h} fill="#fff" stroke={GROUP_COLOUR[b.group as "Power"]} strokeWidth="2" /><text x={b.x + 8} y={b.y + 21} fontSize="14" fontWeight="700" fill={GROUP_COLOUR[b.group as "Power"]}>{(b.ref ? b.ref + " " : "") + b.title}</text>
            {Object.entries(b.pins as Record<string, { x: number; y: number; side: number; name: string }>).map(([n, p]) => <g key={n} opacity={used.size ? 1 : 0.4}><circle cx={p.x} cy={p.y} r="3.5" fill={GROUP_COLOUR[b.group as "Power"]} /><text x={p.x - p.side * 9} y={p.y + 5} fontSize="14" textAnchor={p.side > 0 ? "end" : "start"} fill="#1b2327">{n}</text></g>)}</g>)}
        </svg></div>
      <p className="soft">Power and earth wires are shown as short stubs with their name, as in a normal circuit drawing. Thick wires are switched on right now.</p>
    </div>
    <div className="stack">
      <section className="panel" aria-live="polite" style={{ minHeight: 128 }}>{row ? <><h3>{row.net}</h3><p>{row.from} to {row.to}</p><p>Voltage: {netVolts(row.net, volts)}{live(row.net, d) && <>. Now: <b className="amber">{live(row.net, d)}</b></>}</p><p className="soft">{row.note || "No note in the netlist"}</p></> : <><h3>Pick a wire</h3><p className="soft">Point at a wire, or use Tab, to see its name, voltage and note.</p></>}</section>
      <section className="panel stack"><h3>Live from the firmware</h3>
        <div className="row"><select aria-label="Vehicle" value={s.selected} onChange={(e) => session.select(+e.target.value)}>{session.sim.cars.map((c, i) => <option key={c.id + i} value={i}>{c.id}, {c.name}{c.box ? "" : " (no box)"}</option>)}</select><button onClick={() => (s.time >= s.length ? session.start() : session.play(!s.playing))}>{s.playing ? "Pause" : "Run"}</button><span className="num">{fmt(s.time, 1)} s</span></div>
        {fw && d ? <table data-testid="live"><tbody>
          <tr><td>State</td><td data-testid="state">{stateWord[fw.state]}, {fmt(fw.kmh, 0)} km/h</td></tr><tr><td>Battery</td><td className="num">{fmt(d.volts, 1)} V, {fmt(d.soc * 100, 0)} % full, engine {d.engine ? "on" : "off"}</td></tr>
          <tr><td>Current now</td><td className="num">{fmt(d.amp, 2)} A, {fmt(d.amp * d.volts, 0)} W ({car.lamps} lamps of {fmt(car.watt)} W)</td></tr>
          <tr><td>Lamps</td><td>Left {d.lampL ? "ON" : "off"}, right {d.lampR ? "ON" : "off"}</td></tr><tr><td>Triangle light</td><td>{lightWord[fw.triangle]}</td></tr>
          <tr><td>Health light</td><td data-testid="health" className={fw.health === 1 ? "ok" : "amber"}>{lightWord[fw.health]}</td></tr><tr><td>GPS</td><td>{fw.hasFix ? `fix, ${fw.sats} satellites` : "no fix"}</td></tr><tr><td>On air this hour</td><td className="num">{fmt(fw.duty * 100, 2)} %, limit 2.5 %</td></tr></tbody></table> : <p>{car.name}{car.box ? ": the box has no power." : " has no box in this test. Pick another vehicle."}</p>}</section>
      {car.box && d && <section className="panel stack"><h3>Break something</h3><p className="soft">These buttons change the vehicle, not the program. The firmware must notice by itself.</p>
        <div className="faults">{fault(d.wireCut, FAULT.POWER, "Cut battery wire", "Join battery wire", 1, -60)}{fault(d.cutL, FAULT.LAMP_L, "Cut left lamp wire", "Join left lamp wire")}{fault(d.cutR, FAULT.LAMP_R, "Cut right lamp wire", "Join right lamp wire")}{fault(d.sealBroken, FAULT.SEAL, "Break the seal", "Repair the seal")}{fault(d.gpsUnplugged, FAULT.GPS, "Unplug GPS", "Plug GPS in")}{fault(!d.engine && d.soc < 0.2, FAULT.BATTERY, "Low battery", "Charge battery", 0.05, 0.9, () => session.fault(FAULT.ENGINE, 1))}<button onClick={() => { session.fault(FAULT.SELFTEST, 1); session.play(true); }}>Run self test</button><button onClick={() => session.skip(600)}>Skip 10 minutes</button></div><p className="soft">A lost GPS counts as a fault after 10 minutes with the engine on. A low battery is logged, but the health light stays green.</p>
        <h3>Black box log</h3><ol className="events" data-testid="log">{d.log.length ? [...d.log].reverse().map((l, i) => <li key={d.log.length - i}><b>{logWord[l.code]}</b> <span className="soft num">{fmt(l.volts, 1)} V</span></li>) : <li>Empty</li>}</ol></section>}
      <section className="panel stack"><h3>Last message {msg?.who}</h3>{msg && m ? <><p className="mono" data-testid="hex">{msg.hex.match(/../g)!.join(" ")}</p><p>{m.genuine ? "Security code is right. " : "Security code is wrong. "}A {classWord[m.vclass]}, {msgStateWord[m.state]}, at {m.lat.toFixed(5)}, {m.lon.toFixed(5)}, facing {fmt(m.heading, 0)} degrees at {fmt(m.kmh, 0)} km/h. Its trail has {m.trail.length} points behind it.</p></> : <p className="soft">No message yet. Run the road test.</p>}</section>
    </div>
  </div>;
}
