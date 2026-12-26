import { useEffect, useRef, useState } from "react";
import { version } from "./engine";
import { Reality } from "./Reality";
import { session, useSession } from "./session";
import { runDemo, stopDemo } from "./demo";
import { setSound, soundOn } from "./sound";
import { Device } from "./tabs/Device";
import { Evidence } from "./tabs/Evidence";
import { Fit } from "./tabs/Fit";
import { RoadTest } from "./tabs/RoadTest";
import { Wiring } from "./tabs/Wiring";

export const tabs = { device: "Device", wiring: "Wiring", road: "Road test", fit: "Vehicle fit", evidence: "Evidence" } as const;
export type Tab = keyof typeof tabs;
export interface Go { (tab: Tab, vehicle?: string): void }
const fromHash = (): [Tab, string] => { const [t, v] = location.hash.slice(1).split("/"); return [t in tabs ? (t as Tab) : "road", v ?? ""]; };

export function App() {
  const [[tab, vehicle], set] = useState(fromHash), s = useSession(), dialog = useRef<HTMLDialogElement>(null), [sound, setS] = useState(soundOn());
  const go: Go = (t, v = "") => { location.hash = v ? `${t}/${v}` : t; };
  useEffect(() => { const f = () => set(fromHash()); addEventListener("hashchange", f); return () => removeEventListener("hashchange", f); }, []);
  const keys = Object.keys(tabs) as Tab[];
  return <>
    <header className="gantry no-print">
      <div className="gantry-top">
        <h1>SANKET Studio</h1>
        <p>Every vehicle here runs the real firmware, {version()}</p>
        <button onClick={() => { setSound(!sound); setS(!sound); }} aria-pressed={sound}>Sound {sound ? "on" : "off"}</button>
        <button onClick={() => dialog.current?.showModal()}>What is real here?</button>
        <button className="main" onClick={() => { go("road"); runDemo(); }}>Play 90-second demo</button>
      </div>
      <div className="tabs" role="tablist" onKeyDown={(e) => { const d = e.key === "ArrowRight" ? 1 : e.key === "ArrowLeft" ? -1 : 0; if (d) { const n = keys[(keys.indexOf(tab) + d + keys.length) % keys.length]; go(n); document.getElementById("tab-" + n)?.focus(); } }}>
        {keys.map((k) => <button key={k} id={"tab-" + k} role="tab" aria-selected={tab === k} tabIndex={tab === k ? 0 : -1} onClick={() => go(k)}>{tabs[k]}</button>)}
      </div>
    </header>
    {s.caption && <div className="caption no-print" role="status"><span>{s.caption}</span><button onClick={stopDemo}>Stop demo</button></div>}
    <main role="tabpanel" aria-labelledby={"tab-" + tab}>
      {tab === "device" && <Device go={go} />}
      {tab === "wiring" && <Wiring vehicle={vehicle} />}
      {tab === "road" && <RoadTest />}
      {tab === "fit" && <Fit vehicle={vehicle} go={go} />}
      {tab === "evidence" && <Evidence />}
    </main>
    <footer className="no-print">Firmware {version()}, commit {__COMMIT__}. Simulation with real firmware. No physical SANKET has been built or driven yet. Road shape © OpenStreetMap contributors, ODbL.</footer>
    <dialog ref={dialog} aria-label="What is real here?"><Reality /><form method="dialog" style={{ marginTop: 16 }}><button className="main">Close</button></form></dialog>
  </>;
}
export { session };
