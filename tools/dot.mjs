#!/usr/bin/env node
// Stands in for Graphviz "dot", so WireViz works without installing Graphviz. Uses Graphviz compiled to WebAssembly (@viz-js/viz, MIT).
import fs from "node:fs"; import path from "node:path"; import { pathToFileURL, fileURLToPath } from "node:url";
const root = path.join(path.dirname(fileURLToPath(import.meta.url)), ".."), a = process.argv.slice(2);
const { instance } = await import(pathToFileURL(path.join(root, "studio/node_modules/@viz-js/viz/dist/viz.js")).href).catch(() => { console.error("run tools/setup.sh studio first"); process.exit(1); });
const viz = await instance();
if (a.includes("-V")) { console.error(`dot - graphviz version ${viz.graphvizVersion} (0)`); process.exit(0); }
const get = (k) => a.find((x) => x.startsWith(k))?.slice(2), format = get("-T") || "svg", engine = get("-K") || "dot", file = a.find((x) => !x.startsWith("-"));
const out = viz.renderString(fs.readFileSync(file ?? 0, "utf8"), { format: format.split(":")[0], engine });
if (a.includes("-O")) fs.writeFileSync(`${file}.${format.split(":")[0]}`, out); else process.stdout.write(out);
