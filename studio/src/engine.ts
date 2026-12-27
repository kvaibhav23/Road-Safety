// The door to the firmware. Everything the app knows comes from here: the C++ core and virtual world, compiled to WebAssembly.
import createModule from "./wasm/sanket.js";
import wasmFile from "./wasm/sanket.wasm?inline";
import { bytes } from "./files";

export interface CarInfo { id: string; type: string; name: string; box: boolean; lane: string; vclass: number; attacker: boolean; role: "hazard" | "watch" | ""; volts: number; lamps: number; watt: number }
export interface Check { ok: boolean; value: number; limit: number }
export interface View { has: boolean; id: number; state: number; vclass: number; distance: number; lateral: number; headingDiff: number; closing: number; timeLeft: number; stopping: number; age: number; passed: boolean; level: number; checks: Check[] }
export interface Fw {
  state: number; hasFix: boolean; engine: boolean; is24v: boolean; queueQuiet: boolean; lat: number; lon: number; kmh: number; heading: number; trailM: number; utc: number; tempId: number; sats: number; peers: number; volts: number;
  alertActive: boolean; level: number; lastReject: number; clip: number; lastWarning: number; warnings: number; blinking: boolean; buzzer: boolean; lowBattery: boolean; faultGps: boolean; faultL: boolean; faultR: boolean; seal: boolean;
  powerCut: boolean; powerHistory: boolean; triangle: number; health: number; outputs: number; duty: number; n: Record<"sent" | "accepted" | "badCode" | "tooOld" | "impossible" | "busy" | "duty" | "quiet" | "behind", number>;
  lastTx: string; lastRx: string; selfTest: { running: boolean; passed: number }; view: View;
}
export interface Detail {
  id: string; kmh: number; x: number; volts: number; amp: number; blinkAh: number; soc: number; batteryAh: number; engine: boolean; wireCut: boolean; dead: boolean; gpsUnplugged: boolean; cutL: boolean; cutR: boolean; sealBroken: boolean;
  firstVoiceM: number; secondVoiceM: number; voices: number; sent: number; hit: boolean; hitKmh: number; ahead: number; gap: number; stopping: number; lampL: boolean; lampR: boolean; carFlasher: boolean;
  log: { utc: number; code: number; volts: number; pos: boolean }[]; fw: Fw | null;
}
export interface RadioMsg { t: number; from: number; hex: string; heard: string; lost: number; collided: number; attack: boolean }
export interface Decoded { genuine: boolean; version: number; state: number; vclass: number; id: number; lat: number; lon: number; heading: number; kmh: number; utc: number; trail: [number, number][] }
export type Ev = [t: number, vehicle: number, kind: number, code: number, a: number, b: number];
export const EV = { VOICE: 1, CLIP: 2, LAMPS_ON: 3, LAMPS_OFF: 4, LOG: 5, HIT: 6, STOPPED: 7, POWER_OFF: 8, POWER_ON: 9, BRAKE: 10 } as const;
export const FAULT = { POWER: 0, LAMP_L: 1, LAMP_R: 2, SEAL: 3, GPS: 4, BATTERY: 5, ENGINE: 6, RELEASE: 7, SELFTEST: 8 } as const;
/** Field numbers inside one vehicle's block of frame(). Same order as sk_frame in firmware/targets/wasm/exports.cpp */
export const F = { x: 0, left: 1, e: 2, n: 3, heading: 4, kmh: 5, state: 6, level: 7, lamp: 8, buzz: 9, tx: 10, hit: 11, triangle: 12, health: 13, clip: 14, hitKmh: 15, voices: 16, sent: 17, dead: 18, accel: 19 } as const;

export interface SimOptions { scenario: string; seed: number; trucks: boolean; sight: number; front: string; rear: string; rearKmh: number; frontBox: number; rearBox: number; ignore: boolean }
export const defaults: SimOptions = { scenario: "S01", seed: 1, trucks: false, sight: 80, front: "", rear: "", rearKmh: 0, frontBox: -1, rearBox: -1, ignore: false };
export interface ScenarioResult { id: string; name: string; pass: boolean; rows: { check: string; expected: string; measured: string; pass: boolean; recordOnly: boolean }[] }
export interface Track { points: [number, number][]; seconds: number[] }

type Arg = number | string;
let M: { ccall: (n: string, r: string | null, t: string[], a: Arg[]) => unknown; HEAPF64: Float64Array; _malloc: (n: number) => number; _free: (p: number) => void };
const call = <T,>(name: string, ret: "number" | "string" | null, ...args: Arg[]) => M.ccall(name, ret, args.map((a) => (typeof a === "string" ? "string" : "number")), args) as T;
const json = <T,>(name: string, ...args: Arg[]) => JSON.parse(call<string>(name, "string", ...args)) as T;
function withNumbers<T>(list: number[], f: (ptr: number) => T): T {
  const p = M._malloc(list.length * 8);
  M.HEAPF64.set(list, p / 8);
  try { return f(p); } finally { M._free(p); }
}

export async function loadEngine() { if (!M) M = (await createModule({ wasmBinary: bytes(wasmFile) })) as typeof M; }
export const version = () => call<string>("sk_version", "string");
export const vectorsOk = () => call<number>("sk_vectors", "number");
export const decode = (hex: string) => json<Decoded | null>("sk_decode", hex);
export const stoppingDistance = (kmh: number) => call<number>("sk_stopping", "number", kmh);
export const scenarioSeconds = (id: string) => call<number>("sk_length", "number", id);
export const runScenario = (id: string, seed: number) => json<ScenarioResult>("sk_scenario", id, seed);
export const approach = (kmh: number, trucks: boolean, seed: number) => call<number>("sk_approach", "number", kmh, trucks ? 1 : 0, seed);

export class Sim {
  cars: CarInfo[];
  private fields = call<number>("sk_fields", "number");
  private constructor(private p: number) { this.cars = json<CarInfo[]>("sk_info", p); }
  static create(o: SimOptions, road?: [number, number][]) {
    const p = call<number>("sk_create", "number", o.scenario, o.seed, o.trucks ? 1 : 0, o.sight, o.front, o.rear, o.rearKmh, o.frontBox, o.rearBox, o.ignore ? 1 : 0);
    if (road) withNumbers(road.flat(), (q) => call("sk_set_road", null, p, q, road.length, 0.5));
    return new Sim(p);
  }
  static replay(t: Track, where: number, seed: number, trucks: boolean) {
    const n = t.points.length, p = withNumbers([...t.points.flat(), ...t.seconds], (q) => call<number>("sk_replay", "number", q, q + n * 16, n, where, seed, trucks ? 1 : 0));
    if (!p) throw new Error("This track is too short to use.");
    return new Sim(p);
  }
  free() { if (this.p) call("sk_free", null, this.p); this.p = 0; }
  run(ms: number) { call("sk_run", null, this.p, ms); }
  get time() { return call<number>("sk_time", "number", this.p); }
  /** A copy, because the next call into the firmware reuses the same memory */
  frame() { const q = call<number>("sk_frame", "number", this.p) / 8, k = this.fields, h = M.HEAPF64.slice(q, q + this.cars.length * k); return (car: number, field: number) => h[car * k + field]; }
  detail(i: number) { return json<Detail>("sk_detail", this.p, i); }
  events(from: number) { return json<Ev[]>("sk_events", this.p, from); }
  radioCount() { return call<number>("sk_radio_count", "number", this.p); }
  radio(from: number) { return json<RadioMsg[]>("sk_radio", this.p, from); }
  fault(i: number, kind: number, v: number) { call("sk_fault", null, this.p, i, kind, v); }
  road(x0: number, x1: number, n: number) { const q = call<number>("sk_road", "number", this.p, x0, x1, n) / 8; return M.HEAPF64.slice(q, q + 2 * n); }
}
