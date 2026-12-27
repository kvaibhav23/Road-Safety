import { execSync } from "node:child_process";
import fs from "node:fs";
import path from "node:path";
import react from "@vitejs/plugin-react";
import { defineConfig, type Plugin } from "vite";
const git = (a: string) => { try { return execSync("git " + a, { stdio: ["ignore", "pipe", "ignore"] }).toString().trim(); } catch { return ""; } };
const commit = (git("rev-parse --short HEAD") || "no git") + (git("status --porcelain -- ../firmware ../data") ? " with local changes" : "");
// Browsers do not load script files from disk, so everything goes into the page itself: one file that opens with a double-click.
const onePage = (): Plugin => ({
  name: "one-page", enforce: "post",
  generateBundle(_, bundle) {
    const page = bundle["index.html"];
    if (page?.type !== "asset") return;
    let html = String(page.source), code = "", css = "";
    for (const [name, f] of Object.entries(bundle)) {
      if (f.type === "chunk") { code += f.code; delete bundle[name]; }
      else if (name.endsWith(".css")) { css += String(f.source); delete bundle[name]; }
    }
    html = html.replace(/<script type="module"[^>]*><\/script>/g, "").replace(/<link rel="(stylesheet|modulepreload)"[^>]*>/g, "");
    html = html.replace("</head>", () => `<style>${css.replace(/<\/style/gi, "<\\/style")}</style></head>`).replace("</body>", () => `<script>${code.replace(/<\/script/gi, "<\\/script").replace(/<!--/g, "<\\!--")}</script></body>`);
    page.source = html;
  },
  closeBundle() { const f = path.join(__dirname, "dist/index.html"); if (fs.existsSync(f)) fs.copyFileSync(f, path.join(__dirname, "../SANKET-Studio.html")); },
});
export default defineConfig({
  base: "./", plugins: [react(), onePage()], define: { __COMMIT__: JSON.stringify(commit) }, worker: { format: "iife" }, assetsInclude: ["**/*.glb"],
  build: { chunkSizeWarningLimit: 9000, target: "es2022", assetsInlineLimit: 1e8, cssCodeSplit: false, modulePreload: false, rollupOptions: { output: { format: "iife", inlineDynamicImports: true } } },
});
