import { useEffect, useRef, useState } from "react";
import { EV, version, type Check, type Ev } from "../engine";
import { readGpx } from "../gpx";
import { session, useSession, type LogLine } from "../session";
import { hindiVoice } from "../sound";
import { driverView, newView, topView } from "../views";
import { C, clips, data, download, fmt, lightWord, logWord, shortName, stateWord } from "../words";

const scenarios = data.scenarios.scenarios;
const kg = (e: Ev, id: string): string => { const [, , k, code, a, b] = e; switch (k) { case EV.VOICE: return ""; case EV.CLIP: return `${id}: ${clips[code].name === "BRAKE_NOW" ? "second warning" : "voice"} "${clips[code].words}"`; case EV.LAMPS_ON: return `${id}: hazard lamps start blinking`; case EV.LAMPS_OFF: return `${id}: hazard lamps stop`; case EV.LOG: return `${id}: log ${logWord[code]}`; case EV.HIT: return `${id}: crash at ${fmt(a || b)} km/h`; case EV.STOPPED: return `${id}: standing still`; case EV.POWER_OFF: return `${id}: box has no power`; case EV.POWER_ON: return `${id}: box has power again`; case EV.BRAKE: return `${id}: driver brakes`; default: return ""; } };
export function exportLog() {
  const w = session.sim, rows = w.radio(0).map((m) => [m.t.toFixed(3), w.cars[m.from]?.id ?? "attacker", m.hex, m.heard, m.lost, m.collided, m.attack ? 1 : 0].map((x) => `"${x}"`).join(","));
  download(`sanket-messages-${session.options.scenario}-seed${session.options.seed}.csv`, `# ${version()}, commit ${__COMMIT__}, simulation with real firmware, ${session.road === "gpx" ? "GPX replay" : session.options.scenario}, seed ${session.options.seed}\ntime_s,from,message_hex,heard_by,lost,collided,attack\n${rows.join("\n")}\n`);
}
const WHY: [string, (c: Check, own: number) => string][] = [
  ["Genuine and fresh", (c) => `${fmt(Math.max(0, c.value), 1)} s old, limit ${fmt(c.limit)} s`], ["Possible place", (c) => `${fmt(c.value)} m away, limit ${fmt(c.limit)} m`], ["Same path", (c) => `${fmt(c.value, 1)} m to the side, limit ${fmt(c.limit)} m`],
  ["Closing speed", (c, own) => `closing at ${fmt(c.value)} km/h, needs ${fmt(c.limit)}. Own speed ${fmt(own)} km/h, needs ${C.alert.min_own_speed_kmh}`], ["Time left", (c) => (c.value > 900 ? "not getting closer" : `${fmt(c.value, 1)} s left, warns at ${fmt(c.limit)} s`)],
];
function World({ k, title }: { k: number; title: string }) {
  const top = useRef<HTMLCanvasElement>(null), front = useRef<HTMLCanvasElement>(null), wrap = useRef<HTMLDivElement>(null);
  useEffect(() => {
    let id = 0, v = newView(), w0 = session.worlds[k];
    const fit = (c: HTMLCanvasElement, h: number) => { const r = Math.min(2, devicePixelRatio), w = wrap.current!.clientWidth; if (c.width !== Math.round(w * r) || c.height !== Math.round(h * r)) { c.width = Math.round(w * r); c.height = Math.round(h * r); c.style.height = h + "px"; } const g = c.getContext("2d")!; g.setTransform(r, 0, 0, r, 0, 0); return [g, w, h] as const; };
    const draw = () => {
      id = requestAnimationFrame(draw); const w = session.worlds[k]; if (!w || !top.current || !front.current) return; if (w !== w0) { v = newView(); w0 = w; }
      const s = Math.min(session.selected, w.cars.length - 1), short = innerHeight < 850, wide = session.worlds.length < 2, t = session.time;
      const said = session.log.filter((l) => l.world === k && l.ev[1] === s && l.ev[2] === EV.CLIP && t - l.t >= 0 && t - l.t < 3.2).pop();
      { const [g, W, H] = fit(top.current, short ? 210 : 250); topView(g, W, H, w, s, session.watch, (k === session.worlds.length - 1 ? session.detail : session.others[k])?.stopping ?? 0, v); }
      { const [g, W, H] = fit(front.current, short ? (wide ? 280 : 230) : wide ? 380 : 300); driverView(g, W, H, w, s, session.options.sight, said ? (session.detail?.fw && data.vehicles.find((q) => q.id === w.cars[s].type)?.sound === "BUZZER" ? `Buzzer: ${clips[said.ev[3]].beeps}` : clips[said.ev[3]].words) : "", v); }
    };
    draw(); return () => cancelAnimationFrame(id);
  }, [k]);
  const o = session.others[k], hazard = session.worlds[k]?.cars.some((c) => c.role === "hazard");
  return <div className="stack" style={{ gap: 8 }}>
    {title && <h3>{title}</h3>}
    <div className="view" ref={wrap}><canvas ref={front} role="img" aria-label="View from the driver's seat" /><canvas ref={top} role="img" aria-label="Road from above" /></div>
    {o && hazard && <p className="board panel num" data-testid={"result" + k}>{o.hit ? <span className="bad">Crash: hits the vehicle ahead at {fmt(o.hitKmh)} km/h</span> : o.kmh < 1 && o.gap > 0 && o.gap < 1000 ? <span className="ok">No crash: stopped {fmt(o.gap)} m before the vehicle ahead</span> : <>Speed {fmt(o.kmh)} km/h{o.gap > 0 && o.gap < 5000 ? `, ${fmt(o.gap)} m to go` : ""}</>}{o.firstVoiceM > 0 ? <span className="soft">. First voice at {fmt(o.firstVoiceM)} m</span> : ""}</p>}
  </div>;
}
export function RoadTest() {
  const s = useSession(), o = s.options, [gpxError, setGpx] = useState(""), sc = scenarios.find((x) => x.id === o.scenario)!, d = s.detail, fw = d?.fw, view = fw?.view, car = s.sim.cars[s.selected];
  const next = () => { s.play(false); const n = s.log.length, real = () => s.log.slice(n).some((l) => kg(l.ev, "") && l.ev[2] !== EV.BRAKE); for (let i = 0; i < 1200 && !real() && s.sim.time < s.length; i++) s.advance(100, false); s.refresh(); };
  const lines = s.log.map((l: LogLine) => ({ t: l.t, w: l.world, text: kg(l.ev, l.id) })).filter((l) => l.text && l.t > -1).sort((a, b) => b.t - a.t).slice(0, 60);
  const box = (label: string, k: "frontBox" | "rearBox") => <label>{label}<select value={o[k]} onChange={(e) => s.start({ [k]: +e.target.value })}><option value={-1}>As in the scenario</option><option value={1}>Yes</option><option value={0}>No</option></select></label>;
  const type = (label: string, k: "front" | "rear") => <label>{label}<select value={o[k]} onChange={(e) => s.start({ [k]: e.target.value })}><option value="">As in the scenario</option>{data.vehicles.map((v) => <option key={v.id} value={v.id}>{shortName[v.id]}</option>)}</select></label>;
  return <div className="road">
    <section className="panel stack" aria-label="Test settings">
      <label>Scenario<select data-testid="scenario" value={o.scenario} onChange={(e) => s.start({ scenario: e.target.value }, { road: s.road === "gpx" ? "scenario" : s.road })}>{scenarios.map((x) => <option key={x.id} value={x.id}>{x.id}: {x.name}</option>)}</select></label>
      {sc.note && <p className="soft">{sc.note}</p>}
      {type("Vehicle in front", "front")}{box("Box fitted in front vehicle", "frontBox")}{type("Vehicle behind", "rear")}{box("Box fitted in vehicle behind", "rearBox")}
      <label>Speed of vehicle behind: {o.rearKmh ? `${o.rearKmh} km/h` : "as in the scenario"}<input type="range" min={40} max={120} step={5} value={o.rearKmh || 100} onChange={(e) => s.start({ rearKmh: +e.target.value })} /></label>
      <label>Between the vehicles<select value={o.trucks ? 1 : 0} onChange={(e) => s.start({ trucks: e.target.value === "1" })}><option value={0}>Clear road</option><option value={1}>Trucks, which weaken the radio</option></select></label>
      <label>How far the driver can see<select value={o.sight} onChange={(e) => s.start({ sight: +e.target.value })}><option value={1000}>Day, 1,000 m</option><option value={80}>Night, 80 m</option><option value={40}>Fog, 40 m</option></select></label>
      <label className="tick"><input type="checkbox" checked={o.ignore} onChange={(e) => s.start({ ignore: e.target.checked })} />Driver ignores the voice</label>
      <label>Road<select data-testid="road" value={s.road} onChange={(e) => { if (e.target.value !== "gpx") s.start({}, { road: e.target.value as "nh19" }); }}><option value="scenario">Drawn road</option><option value="nh19">Real NH-19 near Fatehpur</option>{s.track && <option value="gpx">Your drive: {s.track.name}</option>}</select></label>
      <label>Replay a real drive (GPX file)<input type="file" accept=".gpx" data-testid="gpx" onChange={async (e) => { const f = e.target.files?.[0]; if (!f) return; try { s.track = { ...readGpx(await f.text()), name: f.name }; setGpx(""); s.start({}, { road: "gpx", compare: false }); if (s.error) setGpx(s.error); } catch (x) { setGpx((x as Error).message); } e.target.value = ""; }} /></label>
      {gpxError && <p className="bad" role="alert">{gpxError}</p>}{s.road === "gpx" && s.track && <p className="soft">{s.track.note}. A virtual broken-down truck is placed 60 % along your drive. The file stays on this computer.</p>}
      <label>Seed<input type="number" min={1} max={99999} value={o.seed} onChange={(e) => s.start({ seed: Math.max(1, +e.target.value || 1) })} /></label>
    </section>
    <div className="stack">
      <div className="row"><button className="main" data-testid="play" onClick={() => (s.time >= s.length ? s.start() : s.play(!s.playing))}>{s.playing ? "Pause" : s.time >= s.length ? "Run again" : "Run"}</button><button onClick={() => s.start({}, { play: false })}>Back to start</button><button onClick={() => { s.play(false); s.advance(100); s.refresh(); }}>Step 0.1 s</button><button onClick={next}>Skip to next event</button>
        <span role="group" aria-label="Speed of time" className="row" style={{ gap: 4 }}>{[1, 4, 16].map((x) => <button key={x} aria-pressed={s.speed === x} onClick={() => { s.speed = x; s.touch(); }}>x{x}</button>)}</span>
        <button data-testid="compare" aria-pressed={s.compare} disabled={s.road === "gpx"} onClick={() => s.start({}, { compare: !s.compare })}>Compare without and with</button><span className="num" data-testid="time">{fmt(s.time, 1)} s of {fmt(s.length)} s</span></div>
      <h2>{s.road === "gpx" ? "Your drive, replayed through the firmware" : `${sc.id}: ${sc.name}`}</h2>
      {s.worlds.length > 1 ? <div className="two"><World k={0} title="Without SANKET" /><World k={1} title="With SANKET, same seed" /></div> : <World k={0} title="" />}
      <section className="panel"><h3>What happened</h3><ol className="events" data-testid="events">{lines.map((l, i) => <li key={lines.length - i}><span className="num soft">{fmt(l.t, 1)} s</span> {s.worlds.length > 1 ? (l.w ? "With: " : "Without: ") : ""}{l.text}</li>)}{!lines.length && <li className="soft">Press Run. Events show here.</li>}</ol></section>
      <p className="soft">Across the road is drawn larger than along it. {s.road === "nh19" && "Road shape © OpenStreetMap contributors. "}{s.fps < 40 && s.playing ? `Drawing at ${fmt(s.fps)} frames per second on this computer; the firmware timing is not affected.` : ""}</p>
    </div>
    <section className="stack">
      <div className="panel stack"><label>Vehicle to look inside<select data-testid="vehicle" value={s.selected} onChange={(e) => s.select(+e.target.value)}>{s.sim.cars.map((c, i) => <option key={c.id + i} value={i}>{c.id}, {shortName[c.type] ?? c.name}{c.box ? "" : " (no box)"}</option>)}</select></label>
        {fw && d ? <><p><b>{stateWord[fw.state]}</b>. Triangle light {lightWord[fw.triangle]}, health light {lightWord[fw.health]}.</p><p className="soft num">Sent {fw.n.sent}, accepted {fw.n.accepted}, wrong code {fw.n.badCode}, warnings {fw.warnings}. Battery {fmt(d.volts, 1)} V.</p></> : <p className="soft">{car.name} has no SANKET box, so nothing warns this driver.</p>}</div>
      <div className="panel" data-testid="why"><h3>Why it warns or stays silent</h3>
        {view?.has ? <><p className="soft">About vehicle {view.id.toString(16).toUpperCase().padStart(4, "0")}</p>{WHY.map(([name, text], i) => { const c = view.checks[i]; return <div className="check" key={name}><b className={c.ok ? "ok" : "bad"} aria-hidden>{c.ok ? "✓" : "✗"}</b><span><b style={{ fontSize: "1rem" }}>{name}</b>: {text(c, fw!.kmh)}. <span className={c.ok ? "ok" : "bad"}>{c.ok ? "OK" : "Not met"}</span></span></div>; })}<p style={{ marginTop: 8 }}><b className={view.level > 1 ? "bad" : view.level ? "amber" : ""}>{fw!.alertActive ? (view.level > 1 ? "Second warning, red light" : "First warning, amber light") : view.checks.every((c) => c.ok) ? "All five are met. The rule must hold for 2 s before the voice" : "Silent, because not all five are met"}</b></p></> : <p className="soft">{fw ? "No message heard yet. The five checks start with the first message." : "Pick a vehicle with a box."}</p>}
        <p className="soft" style={{ marginTop: 6 }}>Read from the firmware. First voice is set to {C.alert.first_voice_s} s before reaching the hazard.</p></div>
      <div className="panel stack"><h3>Proof files</h3><button onClick={exportLog}>Save message log (CSV)</button><p className="soft">Every 30-byte message with who heard it. {hindiVoice() ? "" : "This computer has no Hindi voice, so you hear a tone and read the words."}</p></div>
    </section>
  </div>;
}
