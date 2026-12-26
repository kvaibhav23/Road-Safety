// Writes the schematic from data/netlist.csv.  node tools/schematic.mjs OUT.svg
import fs from "node:fs"; import { svg } from "../studio/shared/schematic.mjs";
fs.writeFileSync(process.argv[2], svg(JSON.parse(fs.readFileSync(new URL("../studio/src/generated/data.json", import.meta.url))).netlist));
