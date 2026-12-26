import type { Track } from "./engine";
/** Reads a GPX file from a phone. Stays on this computer. */
export function readGpx(text: string): Track & { note: string } {
  const doc = new DOMParser().parseFromString(text, "application/xml");
  if (doc.querySelector("parsererror")) throw new Error("This file is not a readable GPX file.");
  const pts = [...doc.getElementsByTagNameNS("*", "trkpt")];
  const points: [number, number][] = [], seconds: number[] = [];
  let timed = true;
  for (const p of pts) {
    const lat = Number(p.getAttribute("lat")), lon = Number(p.getAttribute("lon")), t = Date.parse(p.getElementsByTagNameNS("*", "time")[0]?.textContent ?? "") / 1000;
    if (!Number.isFinite(lat) || !Number.isFinite(lon) || Math.abs(lat) > 90 || Math.abs(lon) > 180) continue;
    if (!Number.isFinite(t)) timed = false;
    if (timed && seconds.length && t <= seconds[seconds.length - 1]) continue;
    points.push([lat, lon]); seconds.push(t);
  }
  if (points.length < 10) throw new Error("This GPX file has fewer than 10 track points. Record a drive of at least 2 km.");
  const d = (a: [number, number], b: [number, number]) => Math.hypot((a[0] - b[0]) * 111319.49, (a[1] - b[1]) * 111319.49 * Math.cos((a[0] * Math.PI) / 180));
  let km = 0;
  for (let i = 1; i < points.length; i++) km += d(points[i - 1], points[i]) / 1000;
  if (km < 2) throw new Error(`This drive is ${km.toFixed(1)} km long. At least 2 km is needed, so the box has a trail.`);
  if (timed) return { points, seconds: seconds.map((s) => s - seconds[0]), note: `${km.toFixed(1)} km, with the recorded speeds` };
  let s = 0;
  return { points, seconds: points.map((p, i) => (s += i ? d(points[i - 1], p) / (80 / 3.6) : 0)), note: `${km.toFixed(1)} km. The file has no times, so a steady 80 km/h is used` };
}
