const rows: [string, string, string][] = [
  ["Alerts, sending, lamps, faults", "Real firmware", "One copy per vehicle. The same C++ files go into the chip program, the laptop tests and this page"],
  ["GPS text", "Real format", "Standard NMEA sentences, fed one byte at a time at 9600 baud speed"],
  ["Messages", "Real 30 bytes", "Made and checked by the firmware. You can save and decode them"],
  ["Radio", "Modelled", "71.9 ms on air, messages can collide, a box cannot hear while it sends, and the chance of hearing falls with distance"],
  ["GPS error", "Modelled", "A slow drift of 3.5 m in each box, so about 5 m between two boxes"],
  ["Vehicles and drivers", "Modelled", "A driver reacts in 2 s and brakes at 3 m/s2 after the voice. Without a box, the driver brakes only when the hazard is in sight. Our assumption: blinking hazard lamps are seen from 3 times as far, at most 400 m"],
  ["Hindi voice", "Real clips", "A computer voice. The same sound files are packed for the box. The buzzer is a tone made here"],
  ["Battery", "Modelled", "Size, lamp load and voltage drop"],
  ["The box itself", "Not built yet", "The 3D model, sizes and prices are a design. No unit has been built, fitted or driven"],
];
export function Reality() {
  return <div className="stack"><h2>What is real here?</h2>
    <p>The virtual world moves vehicles, adds GPS error and loses messages. It never decides when to warn. Only the firmware decides.</p>
    <table><thead><tr><th>Part</th><th>Real or modelled</th><th>How</th></tr></thead><tbody>{rows.map((r) => <tr key={r[0]}><td><b>{r[0]}</b></td><td className={r[1].startsWith("Real") ? "ok" : "amber"} style={{ whiteSpace: "nowrap" }}>{r[1]}</td><td>{r[2]}</td></tr>)}</tbody></table>
    <h3>Where it is weak</h3>
    <ul style={{ paddingLeft: 20 }}><li>Trucks between two boxes block the radio, so the warning can come late. After 5 minutes of standing the radio law allows fewer messages, and this gets worse.</li><li>If a vehicle follows too close, no radio warning can come early enough (scenario S11).</li><li>A vehicle parked 18 m beside the road often causes a wrong warning.</li></ul>
  </div>;
}
