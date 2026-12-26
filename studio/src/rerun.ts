import { approach, loadEngine, runScenario, stoppingDistance } from "./engine";
// Runs the headless tests again in the background, so the page stays smooth.
self.onmessage = async (e: MessageEvent<{ seed: number; ids: string[]; runs: number }>) => {
  await loadEngine();
  const { seed, ids, runs } = e.data;
  for (const id of ids) self.postMessage({ scenario: runScenario(id, seed) });
  for (const trucks of [false, true]) for (const kmh of [60, 80, 100, 120]) {
    const first: number[] = []; for (let i = 0; i < runs; i++) first.push(approach(kmh, trucks, seed * 100000 + i));
    const stop = stoppingDistance(kmh), heard = first.filter((x) => x >= 0);
    self.postMessage({ batch: { trucks, kmh, runs, stop, intime: (100 * first.filter((x) => x >= stop).length) / runs, mean: heard.reduce((a, b) => a + b, 0) / Math.max(1, heard.length) } });
  }
  self.postMessage({ done: true });
};
