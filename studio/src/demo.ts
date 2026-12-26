// The guided demo: S01, S03, S10, then the compare view. About 90 seconds, for the demo video.
import { EV } from "./engine";
import { session } from "./session";
let run = 0;
const wait = (s: number) => new Promise((r) => setTimeout(r, s * 1000));
export function stopDemo() { run++; session.caption = ""; session.play(false); }
/** Runs quietly until just before something happens, so the demo has no dead time */
function skipTo(kind: number, before: number, scenario: string, compare = false) {
  session.start({ scenario, seed: 1, trucks: false, sight: 80 }, { road: "scenario", compare, play: false });
  const probe = () => session.log.find((l) => l.ev[2] === kind && l.t > 0 && l.world === session.worlds.length - 1 && (kind !== EV.CLIP || l.ev[1] === session.watch))?.t;
  while (probe() === undefined && session.sim.time < session.length) session.advance(200, false);
  const t = Math.max(0, (probe() ?? before) - before);
  session.start({}, { play: false });
  session.skip(t - session.sim.time);
}
export async function runDemo() {
  const me = ++run, alive = () => me === run;
  const show = async (caption: string, seconds: number) => { if (!alive()) return; session.caption = caption; session.play(true); await wait(seconds); };
  session.speed = 1;
  skipTo(EV.CLIP, 7, "S01");
  await show("S01: a truck has broken down. Its box blinks the hazards and sends a radio message.", 7);
  await show("The car behind hears it and warns its driver about 400 m before the truck.", 8);
  await show("The driver slows down. Look at the five checks on the right.", 12);
  if (!alive()) return;
  skipTo(EV.LAMPS_ON, -2, "S03");
  await show("S03: this car comes from the other side. It hears the same message and stays silent.", 16);
  if (!alive()) return;
  skipTo(EV.BRAKE, 9, "S10");
  await show("S10: only the truck has a box. In this model, a driver without one sees the blinking hazards earlier and stops.", 16);
  if (!alive()) return;
  skipTo(EV.CLIP, 4, "S01", true);
  await show("The same event twice, at night. Left: no SANKET. Right: with SANKET.", 27);
  if (alive()) { session.caption = ""; session.play(false); }
}
