// Simple side views of the 13 vehicle types: generic shapes, no brands. The front of every vehicle is on the right.
// Marks: 1 box, 2 light pod, 3 battery, 4 fuse, and the wire route. Used by the Vehicle fit tab and the SOP.
const wheel = (x, y, r) => `<circle cx="${x}" cy="${y}" r="${r}" fill="#23282b"/><circle cx="${x}" cy="${y}" r="${r * 0.45}" fill="#c9d1ce"/>`;
const body = (d, f = "#dfe6e3") => `<path d="${d}" fill="${f}" stroke="#4b5a54" stroke-width="2.5" stroke-linejoin="round"/>`;
const glass = (d) => `<path d="${d}" fill="#bfe0ea" stroke="#4b5a54" stroke-width="1.8"/>`;
const line = (d, w = 5, c = "#4b5a54") => `<path d="${d}" fill="none" stroke="${c}" stroke-width="${w}" stroke-linecap="round" stroke-linejoin="round"/>`;
const lamp = (x, y) => `<rect x="${x - 5}" y="${y - 4}" width="10" height="8" rx="2" fill="#f5a300"/>`;
const car = body("M22 142V112Q26 100 52 97L92 64Q98 58 110 58H190Q200 58 208 65L246 97L300 106Q318 111 318 128V142Z") + glass("M72 96L100 68H144V96Z") + glass("M152 96V68H188L222 96Z") + lamp(27, 116) + lamp(312, 120) + wheel(80, 142, 21) + wheel(262, 142, 21);
const seat = (d) => `<path d="${d}" fill="#3a4442"/>`;
const bikeWheels = wheel(82, 138, 27) + wheel(248, 138, 27);
const scooter = (electric) => body("M58 118Q58 88 92 84H168Q176 100 172 122H222L232 62L246 60L258 122Q236 128 226 138H122Q112 112 84 112Q66 112 58 118Z") + seat("M76 84Q80 72 100 72H168Q176 74 174 84Z") + line("M236 62L224 46M212 48L232 44", 5) + line("M226 44L220 24", 3) + `<circle cx="219" cy="20" r="8" fill="#8fa39b"/>` + lamp(64, 100) + lamp(248, 82) + wheel(88, 142, 20) + wheel(250, 142, 20) + (electric ? `<path d="M196 100L186 114H196L190 128L206 110H196L202 100Z" fill="#0e8a4f"/>` : "");
const three = (e) => body(e ? "M30 142V56Q30 46 42 46H232Q242 46 246 58L268 104V142Z" : "M30 142V70Q34 44 66 44H214Q232 44 240 60L262 104Q268 112 268 142Z", e ? "#cfe3d8" : "#e7dfb0") + glass("M214 58H228L248 100H214Z") + `<path d="M60 62H196V112H60Z" fill="#f3f5f4" stroke="#4b5a54" stroke-width="1.8"/>` + seat("M74 112V92H84V102H122V112ZM150 112V92H160V102H194V112Z") + lamp(35, 118) + lamp(262, 118) + wheel(72, 144, 18) + wheel(256, 146, 18);

const ART = {
  car_older: { art: car, box: [214, 100], pod: [222, 88], bat: [282, 116], fuse: [262, 113], voice: [196, 118] },
  car_newer: { art: car, box: [214, 100], pod: [222, 88], bat: [282, 116], fuse: [262, 113], voice: [196, 118] },
  car_electric: { art: car + `<rect x="106" y="134" width="130" height="12" rx="3" fill="#f07a1a"/><text x="171" y="161" font-size="14" text-anchor="middle" fill="#9a4a00">main battery, do not touch</text>`, box: [214, 100], pod: [222, 88], bat: [282, 116], fuse: [262, 113], voice: [196, 118] },
  pickup_lcv: { art: body("M18 128V88H178V128Z") + body("M182 142V62Q184 56 192 56H238Q246 56 252 64L276 98L312 106Q320 110 320 124V142H18V126H182Z") + glass("M196 94V66H236L258 94Z") + lamp(23, 122) + lamp(314, 118) + wheel(76, 144, 20) + wheel(272, 144, 20), box: [250, 104], pod: [256, 90], bat: [160, 134], fuse: [186, 132], voice: [214, 116] },
  truck: { art: body("M12 126V34H214V126Z", "#e9ded0") + body("M224 142V52Q226 44 236 44H296Q306 44 308 54L314 96V142Z") + glass("M262 88V56H294L302 88Z") + body("M12 128H314V142H12Z", "#aab7b1") + lamp(17, 134) + lamp(308, 122) + wheel(58, 146, 19) + wheel(102, 146, 19) + wheel(272, 146, 19), box: [284, 102], pod: [292, 88], bat: [168, 138], fuse: [250, 112], voice: [244, 100] },
  bus: { art: body("M12 142V46Q14 34 28 34H304Q316 34 318 48V142Z", "#f0dcb4") + [28, 74, 120, 166, 212].map((x) => glass(`M${x} 84V50H${x + 38}V84Z`)).join("") + glass("M266 96V48H308L311 96Z") + lamp(17, 120) + lamp(312, 120) + wheel(72, 144, 20) + wheel(262, 144, 20), box: [288, 110], pod: [296, 98], bat: [226, 128], fuse: [252, 114], voice: [270, 78] },
  tractor: { art: body("M10 128V92H92V128Z", "#e9ded0") + line("M92 124H116", 4) + body("M176 112V78H292Q304 78 306 90V120H176Z", "#c96a4a") + body("M120 112Q120 74 162 74H180V112Z", "#c96a4a") + seat("M128 74V52H136V66H156V74Z") + line("M196 78L184 56M176 60L194 52", 4) + line("M262 78V50", 4) + lamp(14, 104) + lamp(300, 92) + wheel(46, 140, 16) + wheel(152, 126, 37) + wheel(280, 142, 21), box: [206, 88], pod: [204, 66], bat: [248, 98], fuse: [230, 94], voice: null },
  motorcycle: { art: line("M82 138L128 104L190 118L228 70L248 138M128 104L212 84", 7) + body("M168 86Q176 66 204 68L222 78Q212 100 176 102Z", "#b8c9d6") + seat("M94 90Q100 80 126 82L172 88L170 98H112Q96 98 94 90Z") + body("M150 108H200V136H156Z", "#aab7b1") + line("M228 70L220 54M206 58L226 50", 5) + `<circle cx="236" cy="72" r="9" fill="#f3f5f4" stroke="#4b5a54" stroke-width="2.5"/>` + lamp(92, 104) + lamp(246, 84) + bikeWheels, box: [134, 98], pod: [214, 50], bat: [140, 118], fuse: [152, 110], voice: null },
  scooter: { art: scooter(false), box: [240, 100], pod: [222, 34], bat: [196, 128], fuse: [212, 122], voice: null },
  moped: { art: line("M82 138L126 112H196L230 66L248 138M126 112L118 80", 7) + body("M130 106H196V130H140Z", "#aab7b1") + seat("M90 80Q94 70 120 70H146Q150 76 146 82H92Z") + line("M230 66L220 48M206 52L228 46", 5) + lamp(88, 96) + lamp(246, 82) + bikeWheels, box: [120, 90], pod: [214, 44], bat: [134, 100], fuse: [150, 98], voice: null },
  escooter: { art: scooter(true), box: [240, 100], pod: [222, 34], bat: [142, 102], fuse: [160, 112], voice: null, batName: "12 V converter output" },
  auto_rickshaw: { art: three(false), box: [240, 108], pod: [230, 92], bat: [170, 122], fuse: [190, 124], voice: null },
  e_rickshaw: { art: three(true) + `<rect x="84" y="120" width="56" height="16" rx="3" fill="#f07a1a"/><text x="112" y="161" font-size="14" text-anchor="middle" fill="#9a4a00">48 V, do not touch</text>`, box: [242, 108], pod: [232, 92], bat: [164, 122], fuse: [186, 124], voice: null, batName: "48 V to 12 V converter output" },
};
const mark = (n, [x, y], c) => `<circle cx="${x}" cy="${y}" r="9.5" fill="${c}" stroke="#fff" stroke-width="2"/><text x="${x}" y="${y + 5}" font-size="14" font-weight="bold" text-anchor="middle" fill="#fff">${n}</text>`;
/** SVG text for one vehicle type */
export function vehicleArt(id, name = id) {
  const v = ART[id];
  if (!v) throw new Error("no drawing for " + id);
  const w = (a, b, c) => `<path d="M${a[0]} ${a[1]}L${b[0]} ${a[1]}L${b[0]} ${b[1]}" fill="none" stroke="#fff" stroke-width="6" stroke-linejoin="round"/><path d="M${a[0]} ${a[1]}L${b[0]} ${a[1]}L${b[0]} ${b[1]}" fill="none" stroke="${c}" stroke-width="3" stroke-linejoin="round"/>`;
  return `<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 330 174" role="img" aria-label="Side view of ${name}: where the box, light pod, battery, fuse and wires go" font-family="Overpass, Helvetica, sans-serif"><path d="M4 167H326" stroke="#9aa8a2" stroke-width="2"/>${v.art}` +
    w(v.bat, v.fuse, "#d62828") + w(v.fuse, v.box, "#d62828") + w(v.box, v.pod, "#23282b") + (v.voice ? w(v.box, v.voice, "#64748b") + mark(5, v.voice, "#64748b") : "") +
    mark(3, v.bat, "#9a3412") + mark(4, v.fuse, "#b91c1c") + mark(2, v.pod, "#a16207") + mark(1, v.box, "#006b3c") + "</svg>";
}
export const artLegend = (id) => [["1", "Box"], ["2", "Light pod"], ["3", ART[id].batName ?? "12 V or 24 V battery".replace("12 V or 24 V battery", "Battery")], ["4", "Fuse"], ...(ART[id].voice ? [["5", "Speaker"]] : [])];
export const artIds = Object.keys(ART);
