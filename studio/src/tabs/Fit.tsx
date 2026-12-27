import { fileLink } from "../files";
import { useEffect, useState } from "react";
import { artLegend, vehicleArt } from "../../shared/vehicleArt.mjs";
import type { Go } from "../App";
import { session } from "../session";
import { data, shortName, vehicle as byId, type Vehicle } from "../words";
const tools = (v: Vehicle) => ["Multimeter", "10 mm spanner for the break-off bolts", "Wire stripper and crimper", v.sound === "SPEAKER" ? "Plastic trim tools" : "Zip ties and side cutter", "SANKET phone page for the final check"];
export const wiresOf = (v: Vehicle) => [["Red", "battery +, through the fuse"], ["Black", "vehicle body earth"], ...(v.lamp_mode === "HAZ_PULSE" ? [["Blue", "hazard button signal"], ["Yellow and green", "only listen, never feed power"]] : [["Yellow", "left indicator wire"], ["Green", "right indicator wire"]]), ...(v.sound === "SPEAKER" ? [["White pair", "driver-side front speaker"], ["Grey pair", "from the stereo"]] : []), ["Thin brown", "seal loop through the bracket bolt"]];
export function Fit({ vehicle, go }: { vehicle: string; go: Go }) {
  const [id, setId] = useState(vehicle || "car_older"), v = byId(id);
  useEffect(() => { if (vehicle) setId(vehicle); }, [vehicle]);
  const test = () => { const front = v.sound === "BUZZER" ? "truck" : ""; session.start({ scenario: "S01", front, rear: v.id, rearBox: 1, frontBox: 1, rearKmh: v.vclass === "TRACTOR" || /rickshaw|moped/.test(v.id) ? 40 : v.vclass === "HEAVY" ? 80 : 0 }, { road: "scenario", compare: false }); go("road"); };
  return <div className="stack" style={{ gap: 16 }}>
    <h2 className="no-print">Pick the vehicle</h2>
    <div className="vehicles no-print" data-testid="vehicles">{data.vehicles.map((x) => <button key={x.id} data-vehicle={x.id} aria-pressed={x.id === id} onClick={() => { setId(x.id); go("fit", x.id); requestAnimationFrame(() => document.getElementById("card")?.scrollIntoView({ behavior: "auto", block: "start" })); }}><span dangerouslySetInnerHTML={{ __html: vehicleArt(x.id, x.name) }} /><b>{shortName[x.id]}</b><span>{x.model}, kit {x.kit}, {x.minutes} minutes</span></button>)}</div>
    <article className="fitcard" id="card" data-testid="card">
      <div className="row" style={{ justifyContent: "space-between" }}><h2>{v.name}</h2><div className="row no-print" style={{ color: "#fff" }}><button onClick={() => { document.body.classList.add("card-print"); window.print(); document.body.classList.remove("card-print"); }}>Print this card</button><button onClick={() => go("wiring", v.id)}>Show wiring for this vehicle</button><button onClick={test}>Test this vehicle</button></div></div>
      {v.caution && <p className="caution">Caution: {v.caution}</p>}
      <div style={{ maxWidth: 680 }}><div dangerouslySetInnerHTML={{ __html: vehicleArt(v.id, v.name) }} /><p className="legend">{artLegend(v.id).map(([n, t]) => <span key={n}><b>{n}</b> {t}</span>)}</p></div>
      <table><tbody>
        <tr><th>Model and kit</th><td>{v.model}, kit {v.kit} ({v.kit_name}): {v.kit_extra}</td></tr><tr><th>Time</th><td>About {v.minutes} minutes. This is a plan, not a measured time</td></tr>
        <tr><th>1. Box</th><td>{v.box_at}</td></tr><tr><th>2. Light pod</th><td>{v.pod_at}</td></tr><tr><th>3. Power</th><td>{v.power}</td></tr><tr><th>4. Fuse</th><td>{v.fuse_a} A, within 150 mm of the battery tap. Wire {v.wire_mm2} mm2</td></tr>
        <tr><th>Warning sound</th><td>{v.voice}</td></tr><tr><th>Lamps</th><td>{v.lamp_tap ?? (v.lamp_mode === "HAZ_PULSE" ? "blue wire to the hazard button signal" : "left and right indicator wires. The fitter finds them on the vehicle")}{v.lamps_assumed ? ". Lamp size is assumed, check the vehicle" : ""}</td></tr>
        <tr><th>Wires</th><td>{wiresOf(v).map(([c, t]) => <div key={c}><b>{c}</b>: {t}</div>)}</td></tr><tr><th>Tools</th><td>{tools(v).join(", ")}</td></tr></tbody></table>
      <p className="soft">"Usual" places are common on most models. The fitter must confirm them on the actual vehicle. The drawing shows a general shape, not a make.</p>
    </article>
    <p className="no-print">Full build and fitting manual: <a href={fileLink("docs/SANKET-SOP.html")}>web page</a>, <a href={fileLink("docs/SANKET-SOP.pdf")}>PDF</a>. One-page overview: <a href={fileLink("drawings/how-it-connects.pdf")}>how it connects</a>.</p>
    <p className="soft no-print">Not supported: {data.not_supported.join("; ")}.</p>
  </div>;
}
