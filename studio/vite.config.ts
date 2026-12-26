import { execSync } from "node:child_process";
import react from "@vitejs/plugin-react";
import { defineConfig } from "vite";
const git = (a: string) => { try { return execSync("git " + a, { stdio: ["ignore", "pipe", "ignore"] }).toString().trim(); } catch { return ""; } };
const commit = (git("rev-parse --short HEAD") || "no git") + (git("status --porcelain -- ../firmware ../data") ? " with local changes" : "");
export default defineConfig({ base: "./", plugins: [react()], define: { __COMMIT__: JSON.stringify(commit) }, build: { chunkSizeWarningLimit: 1200, target: "es2022" }, worker: { format: "es" } });
