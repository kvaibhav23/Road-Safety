import { useEffect, useMemo, useRef, useState } from "react";
import * as THREE from "three";
import { OrbitControls } from "three/examples/jsm/controls/OrbitControls.js";
import { GLTFLoader } from "three/examples/jsm/loaders/GLTFLoader.js";
import type { Go } from "../App";
import glb2 from "../generated/cad/SANKET-2.glb?inline";
import glb4 from "../generated/cad/SANKET-4.glb?inline";
import { bytes, fileLink } from "../files";
import parts2 from "../generated/cad/SANKET-2-parts.json";
import parts4 from "../generated/cad/SANKET-4-parts.json";
import { session, useSession } from "../session";
import { data, fmt, lightWord, rupees, vehicle } from "../words";

type Model = "SANKET-4" | "SANKET-2";
interface P { name: string; label: string; layer: string; color: string; size: number[]; center: number[] }
const partsOf = (m: Model) => { const j = (m === "SANKET-4" ? parts4 : parts2) as unknown as P[] | { parts: P[] }; return Array.isArray(j) ? j : j.parts; };
const layers = data.parts3d.layers_for_exploded_view;
const job: Record<string, string> = {
  U1: "Runs the firmware: reads GPS, decides, speaks and sends", U2: "Tells the box where it is and how fast it moves", U3: "Sends and hears the 30-byte messages", U4: "Turns 12 V or 24 V into a steady 5 V", U5: "Drives the car speaker during a warning", U6: "Eight extra output pins. All off until the firmware runs",
  L1: "Works with the power converter", C1a: "Keeps the box alive for a moment after a power cut", C1b: "Keeps the box alive for a moment after a power cut", Q1: "Switches the left indicator lamps", Q2: "Switches the right indicator lamps", D1: "Absorbs voltage spikes from the vehicle", K1: "Moves the speaker from the stereo to SANKET and back", J1: "Holds the soldered wires where they leave the board", AE2: "Hears the GPS satellites. Must face the sky",
  BASE: "Holds everything. No screws, no connector", LID: "Glued shut. Label side faces the sky", PCB: "Holds and connects all the parts", BRACKET: "Fixes the box to metal inside the vehicle", GLAND: "Seals the place where the wires leave", RESIN: "Fills the box so water and tampering cannot reach the board", STRAP_PLATE: "Straps the box to the frame of a two-wheeler",
  POD_SHELL: "The only part the driver sees", POD_WINDOW: "Triangle light: amber first, red when close", POD_HEALTH: "Health light: green is good, amber or red is a fault", POD_BUZZER: "Loud buzzer for vehicles without speakers", POD_LEDS: "Seven small lights behind the triangle", POD_BOARD: "Holds the lights", POD_BACK: "Closes the pod", POD_CABLE: "Joins the pod to the box", MIRROR_WASHER: "Another way to mount the pod, under the mirror stem",
};
const jobOf = (n: string) => job[n] ?? (/_HEX$/.test(n) ? "The spanner fits here. It snaps off when tight, so the bolt cannot be undone easily" : /^BOLT/.test(n) ? "Break-off bolt. After fitting, only a smooth head is left" : /^NUT/.test(n) ? "Holds the bolt" : /^CLAMP/.test(n) ? "Holds the pod on the handlebar" : "");
const wireOf: Record<string, string> = { WIRE_RED: "RED", WIRE_BLACK: "BLACK", WIRE_YELLOW: "YELLOW", WIRE_GREEN: "GREEN", WIRE_BLUE: "BLUE", WIRE_WHITE: "SPEAKER_P", WIRE_WHITE_BLACK: "SPEAKER_N", WIRE_GREY: "STEREO_P", WIRE_GREY_BLACK: "STEREO_N", WIRE_SEAL_LOOP: "SEAL_LOOP" };
/** netlist rows that touch a part */
const rowsOf = (name: string) => data.netlist.filter((r) => [r.from, r.to].some((e) => { const [ref, pin] = e.split("."); return ref === "HARNESS" ? wireOf[name] === pin : ref === "POD" ? /^POD/.test(name) : ref === name.replace(/^C1[ab]$/, "C1"); }));
const bomRef = (n: string, m: Model) => ({ L1: "U4", Q1: "Q1Q2", Q2: "Q1Q2", C1a: "MISC", C1b: "MISC", D1: "MISC", U6: "MISC", AE2: "U2", WIRE_SEAL_LOOP: "MISC" })[n] ?? (/^(POD|CLAMP|MIRROR)/.test(n) ? (m === "SANKET-4" ? "POD-L" : "POD-B") : /^(U\d|K1)$/.test(n) ? n : n === "PCB" || n === "J1" ? "" : m === "SANKET-4" ? "BOX-4" : "BOX-2");
const lineColour: Record<string, string> = { lampL: "#ffb81c", lampR: "#ffb81c", radio: "#4aa3ff", speaker: "#1fbf86" };

const Glow = ({ on, colour, text }: { on: boolean; colour: string; text: string }) => <span className="glow"><i className={"dot" + (on ? " on" : "")} style={{ color: colour }} />{text}: {on ? "on" : "off"}</span>;
export function Device({ go }: { go: Go }) {
  const s = useSession(), [model, setModel] = useState<Model>(() => vehicle(session.sim.cars[session.selected].type).model), [open, setOpen] = useState(55), [pick, setPick] = useState("U1");
  const [show, setShow] = useState({ lid: true, resin: false, wires: true, sizes: false, snapped: false, live: true }), [loading, setLoading] = useState(true);
  const box = useRef<HTMLDivElement>(null), tags = useRef<HTMLDivElement>(null), st = useRef({ open, pick, show, model }); st.current = { open, pick, show, model };
  const three = useRef<{ load: (m: Model) => void; near: (n: string) => void } | null>(null);
  const parts = useMemo(() => partsOf(model), [model]), bom = data.bom.filter((b) => (model === "SANKET-4" ? b.qty_sanket4 : b.qty_sanket2) === "1"), total = bom.reduce((a, b) => a + Number(b.price_inr_each), 0);

  useEffect(() => {
    const el = box.current!, r = new THREE.WebGLRenderer({ antialias: true, alpha: true }), scene = new THREE.Scene(), cam = new THREE.PerspectiveCamera(32, 1, 1, 4000), ctl = new OrbitControls(cam, r.domElement), ray = new THREE.Raycaster();
    r.domElement.tabIndex = 0; r.domElement.setAttribute("aria-label", "3D model. Drag to turn, scroll to zoom, click a part. The list on the right does the same by keyboard");
    el.prepend(r.domElement);
    cam.position.set(190, 150, 260); ctl.enableDamping = !matchMedia("(prefers-reduced-motion: reduce)").matches;
    scene.add(new THREE.HemisphereLight(0xffffff, 0x8a9a94, 2.2)); const sun = new THREE.DirectionalLight(0xffffff, 2.4); sun.position.set(150, 300, 200); scene.add(sun);
    let root: THREE.Object3D | null = null, dead = false, frame = 0, fitted = -1; const nodes = new Map<string, { o: THREE.Object3D; mesh: THREE.Mesh[]; home: THREE.Vector3; layer: string; p: P }>();
    const load = (m: Model) => { setLoading(true); new GLTFLoader().parse(bytes(m === "SANKET-4" ? glb4 : glb2).buffer, "", (g) => {
      if (dead || st.current.model !== m) return;
      if (root) scene.remove(root); nodes.clear(); root = g.scene; fitted = -1;
      for (const p of partsOf(m)) { const o = root.getObjectByName(p.name); if (!o) continue; const mesh: THREE.Mesh[] = []; o.traverse((x) => { if ((x as THREE.Mesh).isMesh) { const q = x as THREE.Mesh, old = q.material as THREE.MeshStandardMaterial; q.material = new THREE.MeshStandardMaterial({ color: old.color, roughness: 0.6, metalness: /BRACKET|BOLT|NUT|STRAP/.test(p.name) ? 0.55 : 0.05, transparent: old.transparent || p.name === "RESIN" || p.name === "POD_WINDOW", opacity: p.name === "RESIN" ? 0.35 : old.opacity, side: THREE.DoubleSide }); q.userData.part = p.name; mesh.push(q); } }); nodes.set(p.name, { o, mesh, home: o.position.clone(), layer: p.layer, p }); }
      scene.add(root); setLoading(false);
    }, (e) => console.error("3D model", e)); };
    three.current = { load, near: (n) => { const q = nodes.get(n); if (!q) return; const b = new THREE.Box3().expandByObject(q.o), c = b.getCenter(new THREE.Vector3()), d = cam.position.clone().sub(ctl.target).normalize(); ctl.target.copy(c); cam.position.copy(c).addScaledVector(d, Math.max(150, b.getSize(new THREE.Vector3()).length() * 2.6)); fitted = st.current.open; } }; load(st.current.model);
    let down = [0, 0];
    r.domElement.addEventListener("pointerdown", (e) => { down = [e.clientX, e.clientY]; });
    r.domElement.addEventListener("pointerup", (e) => {
      if (!root || Math.hypot(e.clientX - down[0], e.clientY - down[1]) > 5) return;
      const b = r.domElement.getBoundingClientRect(); ray.setFromCamera(new THREE.Vector2(((e.clientX - b.left) / b.width) * 2 - 1, 1 - ((e.clientY - b.top) / b.height) * 2), cam);
      const h = ray.intersectObject(root, true).find((x) => { let o: THREE.Object3D | null = x.object; while (o) { if (!o.visible) return false; o = o.parent; } return x.object.userData.part; });
      if (h) setPick(h.object.userData.part);
    });
    const v = new THREE.Vector3();
    const draw = () => {
      frame = requestAnimationFrame(draw);
      const w = el.clientWidth, h = el.clientHeight; if (r.domElement.width !== Math.round(w * r.getPixelRatio()) || r.domElement.height !== Math.round(h * r.getPixelRatio())) { r.setPixelRatio(Math.min(2, devicePixelRatio)); r.setSize(w, h); cam.aspect = w / h; cam.updateProjectionMatrix(); }
      const { open, pick, show } = st.current, d = session.detail, fw = show.live ? d?.fw : null, out = fw?.outputs ?? 0, lit = new Set(rowsOf(pick).flatMap((q) => [q.from, q.to]).flatMap((e) => { const [ref, pin] = e.split("."); return ref === "HARNESS" ? Object.keys(wireOf).filter((k) => wireOf[k] === pin) : ref === "C1" ? ["C1a", "C1b"] : ref === "POD" ? ["POD_CABLE"] : []; }));
      for (const [name, n] of nodes) {
        const k = layers.indexOf(n.layer), lift = ((layers.indexOf("base") - k) * 24 * open) / 100;                           // layers part in the order given in parts3d.json
        const side = n.layer === "harness" || n.layer === "pod" ? (n.layer === "pod" ? 45 : 14) * (open / 100) : 0;
        n.o.position.set(n.home.x + side, n.home.y, n.home.z + (n.layer === "harness" || n.layer === "pod" ? 0 : lift));
        n.o.visible = !((n.layer === "lid" && !show.lid) || (name === "RESIN" && !show.resin) || ((/^WIRE|GLAND|POD_CABLE/.test(name)) && !show.wires) || (/_HEX$/.test(name) && show.snapped));
        const tx = session.sim.frame()(session.selected, 10) > 0;
        const glow = name === "Q1" && out & 1 ? "#ffb81c" : name === "Q2" && out & 2 ? "#ffb81c" : name === "WIRE_YELLOW" && out & 1 ? "#ffb81c" : name === "WIRE_GREEN" && out & 2 ? "#6be36b" : name === "U3" && fw && tx ? "#4aa3ff" : (name === "U5" || name === "K1") && fw && fw.clip > 0 && out & 16 ? "#1fbf86" : name === "POD_BUZZER" && out & 8 ? "#ff5040" : (name === "POD_WINDOW" || name === "POD_LEDS") && fw && fw.triangle ? ["", "#30d070", "#ffb000", "#ff3020"][fw.triangle] : name === "POD_HEALTH" && fw && fw.health ? ["", "#30d070", "#ffb000", "#ff3020"][fw.health] : "";
        for (const m of n.mesh) { const mat = m.material as THREE.MeshStandardMaterial; if (glow) { mat.emissive.set(glow); mat.emissiveIntensity = 0.95; } else if (name === pick || lit.has(name)) { mat.emissive.set("#ff9d00"); mat.emissiveIntensity = name === pick ? 0.55 : 0.35; } else mat.emissiveIntensity = 0; }
      }
      if (root && Math.abs(fitted - open) > 0.5) {                                                                              // keep the whole model in view while it opens
        root.updateMatrixWorld(true); const b = new THREE.Box3(); for (const n of nodes.values()) if (n.o.visible) b.expandByObject(n.o);
        const c = b.getCenter(v).clone(), size = b.getSize(new THREE.Vector3()).length(), dir = cam.position.clone().sub(ctl.target).normalize(); ctl.target.copy(c); cam.position.copy(c).addScaledVector(dir, (size / 2 / Math.tan((cam.fov * Math.PI) / 360)) * 0.8); fitted = open;
      }
      ctl.update(); r.render(scene, cam);
      const t = tags.current!; let html = "";
      if (show.sizes) for (const name of ["LID", "PCB", "BRACKET", "POD_SHELL", pick]) { const n = nodes.get(name); if (!n || !n.o.visible || !n.mesh[0]) continue; new THREE.Box3().expandByObject(n.o).getCenter(v).project(cam); html += `<span class="tag" style="left:${((v.x + 1) / 2) * w}px;top:${((1 - v.y) / 2) * h}px">${name === "LID" ? "Box " + data.parts3d.boxes[st.current.model].outer.join(" x ") : name === "PCB" ? "Board " + data.parts3d.pcb.size.join(" x ") : n.p.size.map((x) => +x.toFixed(1)).join(" x ")} mm</span>`; }
      if (t.innerHTML !== html) t.innerHTML = html;
    };
    draw();
    return () => { dead = true; cancelAnimationFrame(frame); ctl.dispose(); r.dispose(); r.domElement.remove(); };
  }, []);
  const change = (m: Model) => { if (m === model) return; st.current.model = m; setModel(m); setPick("U1"); three.current?.load(m); };
  const part = parts.find((p) => p.name === pick) ?? parts[0], pins = rowsOf(part.name), cost = data.bom.find((b) => b.ref === bomRef(part.name, model)), fw = s.detail?.fw;
  const T = (k: keyof typeof show, children: string) => <label><input type="checkbox" checked={show[k]} onChange={(e) => setShow({ ...show, [k]: e.target.checked })} />{children}</label>;
  return <div className="device">
    <div className="stack">
      <div className="row"><h2 style={{ marginRight: 10 }}>Inside the box</h2>{(["SANKET-4", "SANKET-2"] as Model[]).map((m) => <button key={m} aria-pressed={model === m} onClick={() => change(m)}>{m === "SANKET-4" ? "SANKET-4, closed vehicles" : "SANKET-2, open vehicles"}</button>)}</div>
      <div className="viewer" ref={box}><div ref={tags} />{loading && <span className="tag" style={{ left: "50%", top: "50%" }}>Loading the 3D model</span>}</div>
      <div className="panel stack">
        <label style={{ display: "grid", gridTemplateColumns: "auto 1fr auto", gap: 12, alignItems: "center" }}>Closed <input type="range" min={0} max={100} value={open} onChange={(e) => setOpen(+e.target.value)} aria-label="Open the box: 0 is closed, 100 is fully apart" /> Fully apart</label>
        <div className="row" style={{ gap: 18 }}>{T("lid", "Lid")}{model === "SANKET-2" && T("resin", "Resin")}{T("wires", "Wires")}{T("sizes", "Sizes in mm")}{T("snapped", "Bolt heads snapped off")}{T("live", "Live from the road test")}</div>
        {show.live && <div>{fw ? <><p className="soft">Box in {session.sim.cars[s.selected].name}, {s.playing ? "road test running" : "road test paused"} at {fmt(s.time, 0)} s. <button onClick={() => (s.time >= s.length ? session.start() : session.play(!s.playing))}>{s.playing ? "Pause" : "Run"}</button> <button onClick={() => go("road")}>Open road test</button></p><p style={{ marginTop: 6 }}><Glow on={!!(fw.outputs & 1)} colour={lineColour.lampL} text="Left lamps" /><Glow on={!!(fw.outputs & 2)} colour={lineColour.lampR} text="Right lamps" /><Glow on={session.sim.frame()(s.selected, 10) > 0} colour={lineColour.radio} text="Radio sending" /><Glow on={!!(fw.outputs & 24)} colour={lineColour.speaker} text={model === "SANKET-4" ? "Speaker" : "Buzzer"} /><span>Triangle: {lightWord[fw.triangle]}. Health: {lightWord[fw.health]}</span></p></> : <p>This vehicle has no box. Pick another one in the road test.</p>}</div>}
      </div>
    </div>
    <div className="stack">
      <section className="panel stack" aria-live="polite"><h2>{part.label === "RESIN" ? "Resin filling" : part.label}</h2><p>{jobOf(part.name)}</p>
        <p className="num">Size: {part.size.map((x) => +x.toFixed(1)).join(" x ")} mm<br />{cost ? <>Price: {rupees(+cost.price_inr_each)} for "{cost.part}"<br /><span className="soft">{cost.price_basis === "listing" ? `Shop listing, ${cost.where_seen}` : "Our estimate, not a quote"}. Product part: {cost.product_part}</span></> : <span className="soft">No separate price in the parts list</span>}</p>
        <div><button onClick={() => three.current?.near(part.name)}>Look closer</button></div>{pins.length > 0 && <div style={{ maxHeight: 180, overflow: "auto" }}><table><thead><tr><th>Net</th><th>From</th><th>To</th></tr></thead><tbody>{pins.map((r) => <tr key={r.id}><td>{r.net}</td><td>{r.from}</td><td>{r.to}</td></tr>)}</tbody></table></div>}</section>
      <section className="panel stack"><h3>All parts</h3><div className="parts" data-testid="parts">{parts.map((p) => <button key={p.name} data-part={p.name} aria-pressed={p.name === part.name} onClick={() => setPick(p.name)}><span>{p.label === "RESIN" ? "Resin filling" : p.label}</span><span className="soft">{p.layer}</span></button>)}</div></section>
      <section className="panel stack"><h3>Parts cost for one {model}</h3><table><tbody>{bom.map((b) => <tr key={b.ref}><td>{b.part}</td><td className="num" style={{ textAlign: "right", whiteSpace: "nowrap" }}>{rupees(+b.price_inr_each)}</td></tr>)}<tr><td><b>Total</b></td><td className="num" style={{ textAlign: "right" }}><b>{rupees(total)}</b></td></tr></tbody></table><p className="soft">Single-piece prices from shop listings and estimates. Fitting work is not included.</p></section>
      <section className="panel stack"><h3>CAD files</h3><div className="row">{[["STEP", `${model}.step`], ["DXF drawing", `${model}-drawing.dxf`], ["PDF drawing", `${model}-drawing.pdf`], ...(model === "SANKET-4" ? [["Base STL", "base.stl"], ["Lid STL", "lid.stl"], ["Pod STL", "pod.stl"]] : [["Base STL", "sanket2-base.stl"], ["Lid STL", "sanket2-lid.stl"], ["Pod STL", "sanket2-pod.stl"], ["Clamp STL", "clamp.stl"], ["Clamp bottom STL", "clamp-bottom.stl"]])].map(([t, f]) => <a key={f} href={fileLink(`cad/${f}`)} download>{t}</a>)}</div></section>
    </div>
  </div>;
}
