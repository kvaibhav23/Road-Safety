import raw from "./generated/data.json";
export { C } from "./generated/constants";

export interface Vehicle { id: string; name: string; model: "SANKET-4" | "SANKET-2"; kit: string; vclass: string; voltage: number; fuse_a: number; minutes: number; kit_name: string; kit_extra: string; wire_mm2: number; lamp_count: number; lamp_watt: number; lamp_mode: "DIRECT" | "HAZ_PULSE"; lamps_assumed: boolean; sound: "SPEAKER" | "BUZZER"; power: string; lamp_tap: string | null; box_at: string; pod_at: string; voice: string; caution?: string }
export interface Net { id: number; net: string; from: string; to: string; note: string }
export interface Part { ref: string; name: string; side: string; at: number[]; size: number[]; color: string; note?: string; only?: string }
export interface Bom { ref: string; part: string; prototype_part: string; product_part: string; qty_sanket4: string; qty_sanket2: string; price_inr_each: string; price_basis: string; where_seen: string }
export const data = raw as unknown as { vehicles: Vehicle[]; kits: Record<string, { name: string; voltage: number; fuse_a: number; wire_mm2: number; extra: string; minutes: number }>; netlist: Net[]; bom: Bom[]; not_supported: string[]; wire_colours: Record<string, string>;
  parts3d: { parts: Part[]; layers_for_exploded_view: string[]; boxes: Record<string, { outer: number[]; wall: number; sealing: string }>; pcb: { size: number[] }; pods: Record<string, { outer: number[] }> };
  scenarios: { scenarios: { id: string; name: string; note?: string }[]; batch_runs: { message_heard_probability: Record<string, string>; known_weak_spot: string } } };
export const vehicle = (id: string) => data.vehicles.find((v) => v.id === id) ?? data.vehicles[0];
/** A short everyday name for a vehicle type */
export const shortName: Record<string, string> = { car_older: "Car", car_newer: "New car", car_electric: "Electric car", pickup_lcv: "Pickup", truck: "Truck", bus: "Bus", tractor: "Tractor", motorcycle: "Motorcycle", scooter: "Scooter", moped: "Moped", escooter: "Electric scooter", auto_rickshaw: "Auto-rickshaw", e_rickshaw: "E-rickshaw" };

export const stateWord = ["Driving", "Slow", "Stopped", "Possible breakdown", "In a safe place", "Asleep"];
export const msgStateWord = ["none", "slow", "stopped", "possible breakdown", "alerting"];
export const classWord = ["car", "heavy vehicle", "tractor", "two-wheeler", "three-wheeler"];
export const rejectWord = ["", "wrong security code", "unknown version", "too old", "my own message", "impossible position"];
export const logWord = ["", "START", "POWER_CUT", "SEAL_OPEN", "GPS_LOST", "LAMP_L_OPEN", "LAMP_R_OPEN", "LOW_BATTERY", "BAD_MESSAGE", "SELF_TEST_OK"];
export const lightWord = ["off", "green", "amber", "red"];
export interface ClipInfo { name: string; words: string; speak: string; beeps: string }
export const clips: ClipInfo[] = [
  { name: "", words: "", speak: "", beeps: "" },
  { name: "READY", words: "Sanket chalu hai", speak: "संकेत चालू है", beeps: "1 short beep" },
  { name: "STOPPED_AHEAD", words: "Aage gaadi khadi hai, dheere chalein", speak: "आगे गाड़ी खड़ी है, धीरे चलें", beeps: "3 beeps, pause, repeat" },
  { name: "SLOW_AHEAD", words: "Aage dheemi gaadi hai", speak: "आगे धीमी गाड़ी है", beeps: "2 beeps, pause, repeat" },
  { name: "BRAKE_NOW", words: "Dheere chalein!", speak: "धीरे चलें!", beeps: "Fast beeps" },
  { name: "BEHIND", words: "Peeche se tez gaadi aa rahi hai", speak: "पीछे से तेज़ गाड़ी आ रही है", beeps: "Long beeps" },
  { name: "LONG_STOP", words: "Madad ke liye 1033 par call karein", speak: "मदद के लिए 1033 पर कॉल करें", beeps: "none" },
  { name: "FAULT_GPS", words: "GPS nahi mil raha", speak: "जी पी एस नहीं मिल रहा", beeps: "4 slow beeps" },
  { name: "FAULT_LAMP", words: "Indicator kharab hai", speak: "इंडिकेटर ख़राब है", beeps: "4 slow beeps" },
];
const nf = [0, 1, 2, 3].map((d) => new Intl.NumberFormat("en-IN", { minimumFractionDigits: d, maximumFractionDigits: d }));
export const fmt = (v: number, d = 0) => { const t = nf[d].format(v); return /^-[0.]+$/.test(t) ? t.slice(1) : t; };
export const rupees = (v: number) => "Rs " + v.toLocaleString("en-IN");
export function download(name: string, text: string, type = "text/csv") {
  const a = document.createElement("a");
  a.href = URL.createObjectURL(new Blob([text], { type }));
  a.download = name; a.click();
  setTimeout(() => URL.revokeObjectURL(a.href), 1000);
}
