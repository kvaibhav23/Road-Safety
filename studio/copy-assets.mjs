// Copies the CAD, drawing, SOP and evidence files into the app, so the built app works without internet.
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";
const here = path.dirname(fileURLToPath(import.meta.url)), root = path.join(here, "..");
const copy = (from, to, ok = () => true) => {
  const f = path.join(root, from), t = path.join(here, to);
  if (!fs.existsSync(f)) return;
  fs.mkdirSync(t, { recursive: true });
  for (const n of fs.readdirSync(f)) if (ok(n) && fs.statSync(path.join(f, n)).isFile()) fs.copyFileSync(path.join(f, n), path.join(t, n));
};
copy("cad/out", "public/cad", (n) => !n.endsWith("-parts.json"));
copy("cad/out", "src/generated/cad", (n) => /-parts\.json$|\.glb$/.test(n));
copy("voices", "src/generated/voices", (n) => /^\d\.wav$/.test(n));
copy("drawings", "public/drawings", (n) => /\.(svg|pdf)$/.test(n));
copy("docs", "public/docs", (n) => /^SANKET-SOP\.(html|pdf)$/.test(n));
copy("evidence", "src/generated/evidence", (n) => /\.(csv|txt)$/.test(n));
