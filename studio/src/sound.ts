// Plays what the firmware asks for: the recorded Hindi lines for SANKET-4, a buzzer tone for SANKET-2.
import { bytes } from "./files";
import { clips } from "./words";
let ctx: AudioContext | null = null, osc: OscillatorNode | null = null, gain: GainNode | null = null, on = true;
export const soundOn = () => on;
export function setSound(v: boolean) { on = v; if (!v) { buzz(false); stopVoice(); } }
function audio() { ctx ??= new AudioContext(); if (ctx.state === "suspended") void ctx.resume(); return ctx; }
export function buzz(active: boolean) {
  if (!active || !on) { if (gain && ctx) gain.gain.setTargetAtTime(0, ctx.currentTime, 0.005); return; }
  const a = audio();
  if (!osc) { osc = a.createOscillator(); osc.type = "square"; osc.frequency.value = 2700; gain = a.createGain(); gain.gain.value = 0; osc.connect(gain).connect(a.destination); osc.start(); }
  gain!.gain.setTargetAtTime(0.05, a.currentTime, 0.005);
}
/** The same recordings as in the box: voices/1.wav to 8.wav, an open computer voice (tools/speak_voices.py) */
const files = import.meta.glob("./generated/voices/*.wav", { query: "?inline", import: "default", eager: true }) as Record<string, string>;
const ready = new Map<number, Promise<AudioBuffer>>();
let playing: AudioBufferSourceNode | null = null;
/** What was really played, for the tests */
export const played: { clip: number; seconds: number }[] = [];
function stopVoice() { try { playing?.stop(); } catch { /* it had ended already */ } playing = null; }
export async function speak(clip: number, volume: number) {
  if (!on || !clips[clip]?.words) return;
  const a = audio(), f = files[`./generated/voices/${clip}.wav`];
  if (!ready.has(clip)) ready.set(clip, a.decodeAudioData(bytes(f).buffer));
  const sound = await ready.get(clip)!;
  if (!on) return;
  stopVoice();
  const src = a.createBufferSource(), g = a.createGain();
  src.buffer = sound; g.gain.value = volume / 100; src.connect(g).connect(a.destination); src.start(); playing = src;
  played.push({ clip, seconds: sound.duration }); if (played.length > 50) played.shift();
}
