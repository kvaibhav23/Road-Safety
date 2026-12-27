// One running road test, shared by the Device, Wiring and Road test tabs.
import { useSyncExternalStore } from "react";
import { EV, F, Sim, approach, defaults, scenarioSeconds, type Detail, type Ev, type SimOptions, type Track } from "./engine";
import nh19 from "./roads/nh19.json";
import { buzz, speak, played } from "./sound";

export type RoadChoice = "scenario" | "nh19" | "gpx";
export interface LogLine { t: number; world: number; ev: Ev; id: string }
class Session {
  options: SimOptions = { ...defaults };
  road: RoadChoice = "scenario";
  track: (Track & { name: string; note: string }) | null = null;
  compare = false;
  worlds: Sim[] = [];
  playing = false;
  speed = 1;
  selected = 0;
  time = 0;
  length = 90;
  detail: Detail | null = null;
  others: (Detail | null)[] = [];       // the watched vehicle in each world, for the results
  log: LogLine[] = [];
  error = "";
  fps = 60;
  caption = "";
  private seen: number[] = [];
  private subs = new Set<() => void>();
  private rev = 0;
  private last = 0;
  private told = 0;
  private started = false;

  subscribe = (f: () => void) => { this.subs.add(f); return () => { this.subs.delete(f); }; };
  snapshot = () => this.rev;
  touch() { this.rev++; this.subs.forEach((f) => f()); }
  get sim() { return this.worlds[this.worlds.length - 1]; }          // with SANKET, when comparing
  get watch() { const s = this.sim; if (!s) return 0; const i = s.cars.findIndex((c) => c.role === "watch"); return i < 0 ? 0 : i; }

  start(change: Partial<SimOptions> = {}, extra: { compare?: boolean; road?: RoadChoice; play?: boolean } = {}) {
    if (change.scenario && change.scenario !== this.options.scenario) Object.assign(this.options, { front: "", rear: "", rearKmh: 0, frontBox: -1, rearBox: -1 });
    Object.assign(this.options, change);
    if (extra.compare !== undefined) this.compare = extra.compare;
    if (extra.road) this.road = extra.road;
    this.worlds.forEach((w) => w.free());
    this.error = "";
    const make = (o: SimOptions) => this.road === "gpx" && this.track ? Sim.replay(this.track, 0.6, o.seed, o.trucks) : Sim.create(o, this.road === "nh19" ? (nh19.points as [number, number][]) : undefined);
    try {
      this.worlds = this.compare && this.road !== "gpx" ? [make({ ...this.options, frontBox: 0, rearBox: 0 }), make({ ...this.options, frontBox: 1, rearBox: 1 })] : [make(this.options)];
    } catch (e) { this.error = (e as Error).message; this.road = "scenario"; this.worlds = [make(this.options)]; }
    this.log = []; this.seen = this.worlds.map(() => 0);
    this.length = this.road === "gpx" && this.track ? this.track.seconds[this.track.seconds.length - 1] : scenarioSeconds(this.options.scenario);
    for (const w of this.worlds) { w.run(-w.time * 1000); }                                       // warm-up: everyone drives 1 km first, so trails are real
    this.collect(false);
    this.selected = Math.min(this.watch, this.sim.cars.length - 1);
    this.playing = extra.play ?? true;
    buzz(false);
    this.refresh();
    if (!this.started) { this.started = true; requestAnimationFrame(this.loop); }
  }
  private collect(loud: boolean) {
    this.worlds.forEach((w, k) => {
      for (const ev of w.events(this.seen[k])) {
        this.seen[k]++;
        this.log.push({ t: ev[0], world: k, ev, id: w.cars[ev[1]].id });
        if (loud && ev[2] === EV.CLIP && w === this.sim && (ev[1] === this.selected || ev[1] === this.watch)) speak(ev[3], ev[4]);
      }
    });
    if (this.log.length > 600) this.log.splice(0, this.log.length - 600);
  }
  refresh() {
    if (!this.worlds.length) return;
    this.time = this.sim.time;
    this.detail = this.sim.detail(this.selected);
    this.others = this.worlds.map((w) => (w.cars.some((c) => c.role === "watch") ? w.detail(w.cars.findIndex((c) => c.role === "watch")) : null));
    this.touch();
  }
  advance(ms: number, loud = true) { for (const w of this.worlds) w.run(ms); this.collect(loud); }
  skip(seconds: number) { this.advance(seconds * 1000, false); buzz(false); this.refresh(); }
  private loop = (now: number) => {
    requestAnimationFrame(this.loop);
    const real = Math.min(100, now - this.last);
    this.last = now;
    if (!this.worlds.length) return;
    if (real > 0) this.fps = this.fps * 0.95 + (1000 / real) * 0.05;
    if (this.playing && !document.hidden) {
      const target = real * this.speed + this.carry, step = Math.floor(target / 20) * 20;
      this.carry = target - step;
      if (step) { this.advance(step); buzz(this.sim.frame()(this.selected, F.buzz) > 0 && this.speed <= 4); }
      if (this.sim.time >= this.length && this.length < 7200) { this.playing = false; buzz(false); }
    }
    if (now - this.told > 120) { this.told = now; this.refresh(); }
  };
  private carry = 0;
  play(v: boolean) { this.playing = v; if (!v) buzz(false); this.touch(); }
  select(i: number) { this.selected = i; this.refresh(); }
  fault(kind: number, v: number) { this.sim.fault(this.selected, kind, v); this.refresh(); }
}
export const session = new Session();
if (typeof window !== "undefined") Object.assign(window, { sanket: session, sanketApproach: approach, sanketPlayed: played });      // for the automatic app test
export function useSession() { useSyncExternalStore(session.subscribe, session.snapshot); return session; }
