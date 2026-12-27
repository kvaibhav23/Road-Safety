import "@fontsource/overpass/latin-400.css"; import "@fontsource/overpass/latin-700.css"; import "@fontsource/overpass/latin-800.css"; import "@fontsource/overpass-mono/latin-400.css";
import "./style.css";
import { createRoot } from "react-dom/client";
import { App } from "./App";
import { loadEngine } from "./engine";
import { session } from "./session";
const root = createRoot(document.getElementById("root")!);
root.render(<p style={{ padding: 30 }}>Starting the firmware...</p>);
loadEngine().then(() => { session.start({}, { play: false }); root.render(<App />); }, (e) => root.render(<p style={{ padding: 30 }}>The firmware could not start: {String(e)}. Open this app from a web server (run "make studio"), not by double-clicking the file.</p>));
