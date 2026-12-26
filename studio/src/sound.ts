// Plays what the firmware asks for: the browser's Hindi voice for SANKET-4, a buzzer tone for SANKET-2.
import { clips } from "./words";
let ctx: AudioContext | null = null, osc: OscillatorNode | null = null, gain: GainNode | null = null, on = true;
export const soundOn = () => on;
export function setSound(v: boolean) { on = v; if (!v) { buzz(false); window.speechSynthesis?.cancel(); } }
function audio() { ctx ??= new AudioContext(); if (ctx.state === "suspended") void ctx.resume(); return ctx; }
export function buzz(active: boolean) {
  if (!active || !on) { if (gain && ctx) gain.gain.setTargetAtTime(0, ctx.currentTime, 0.005); return; }
  const a = audio();
  if (!osc) { osc = a.createOscillator(); osc.type = "square"; osc.frequency.value = 2700; gain = a.createGain(); gain.gain.value = 0; osc.connect(gain).connect(a.destination); osc.start(); }
  gain!.gain.setTargetAtTime(0.05, a.currentTime, 0.005);
}
export function hindiVoice() { return window.speechSynthesis?.getVoices().find((v) => v.lang.replace("_", "-").toLowerCase().startsWith("hi")); }
export function speak(clip: number, volume: number) {
  if (!on || !clips[clip]) return;
  const v = hindiVoice();
  if (!v) { buzz(true); setTimeout(() => buzz(false), clip === 4 ? 700 : 300); return; }      // no Hindi voice on this computer: a tone, the words stay on screen
  speechSynthesis.cancel();
  const u = new SpeechSynthesisUtterance(clips[clip].speak);
  u.voice = v; u.lang = "hi-IN"; u.volume = volume / 100; u.rate = clip === 4 ? 1.15 : 1;
  speechSynthesis.speak(u);
}
