"""Turns your own recordings into the sound file of the box.

  python tools/make_voices.py FOLDER          FOLDER has 1.wav to 8.wav (any phone recording works if ffmpeg is installed)
  python tools/make_voices.py --check         tests the packing with made-up tones

Say these lines: 1 Sanket chalu hai   2 Aage gaadi khadi hai, dheere chalein   3 Aage dheemi gaadi hai   4 Dheere chalein!
5 Peeche se tez gaadi aa rahi hai   6 Madad ke liye 1033 par call karein   7 GPS nahi mil raha   8 Indicator kharab hai
Writes firmware/bin/voices.bin. Load it with: esptool.py write_flash 0x2D0000 firmware/bin/voices.bin"""
import array, math, pathlib, shutil, struct, subprocess, sys, wave

R = pathlib.Path(__file__).resolve().parent.parent
RATE, MAX_S, ROOM = 16000, 2.5, 0xA0000
STEP = [7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767]
IDX = [-1, -1, -1, -1, 2, 4, 6, 8]
clamp = lambda v, a, b: max(a, min(b, v))


def undo(nib, pred, idx):                                  # same steps as firmware/targets/esp32c3/src/audio.cpp
    st = STEP[idx]; d = (st >> 3) + (st >> 2 if nib & 1 else 0) + (st >> 1 if nib & 2 else 0) + (st if nib & 4 else 0)
    return clamp(pred + (-d if nib & 8 else d), -32768, 32767), clamp(idx + IDX[nib & 7], 0, 88)
def encode(s):
    pred = idx = 0; out = bytearray((len(s) + 1) // 2)
    for i, v in enumerate(s):
        d = v - pred; nib = min(7, abs(d) * 4 // STEP[idx]) | (8 if d < 0 else 0)
        pred, idx = undo(nib, pred, idx); out[i // 2] |= nib << (4 * (i & 1))
    return bytes(out)
def decode(b, n):
    pred = idx = 0; out = []
    for i in range(n): pred, idx = undo((b[i // 2] >> (4 * (i & 1))) & 15, pred, idx); out.append(pred)
    return out
def pack(clips):                                           # clip 0 is empty: numbers as in types.h
    head = 8 + 12 * (len(clips) + 1); table, body = struct.pack("<III", 0, 0, 0), b""
    for s in clips: e = encode(s); e += bytes(-len(e) % 4); table += struct.pack("<III", head + len(body), len(e), len(s)); body += e
    return b"SKV1" + struct.pack("<I", len(clips) + 1) + table + body
def read(f):
    if shutil.which("ffmpeg"):
        raw = subprocess.run(["ffmpeg", "-v", "error", "-i", str(f), "-af", "silenceremove=1:0:-45dB,loudnorm=I=-14", "-ac", "1", "-ar", str(RATE), "-f", "s16le", "-"], capture_output=True, check=True).stdout
    else:
        with wave.open(str(f)) as w:
            if (w.getframerate(), w.getnchannels(), w.getsampwidth()) != (RATE, 1, 2): sys.exit(f"{f.name}: without ffmpeg the file must be a 16 kHz, mono, 16-bit WAV")
            raw = w.readframes(w.getnframes())
    s = array.array("h", raw[:len(raw) // 2 * 2]).tolist()
    if len(s) > RATE * MAX_S: sys.exit(f"{f.name} is {len(s) / RATE:.1f} s long. The limit is {MAX_S} s. Say it a little faster")
    return s


if len(sys.argv) != 2: sys.exit(__doc__)
if sys.argv[1] == "--check":
    clips = [[int(12000 * math.sin(2 * math.pi * (300 + 60 * k) * i / RATE)) for i in range(RATE // 2 + k)] for k in range(8)]; b = pack(clips); worst = 0
    for k, s in enumerate(clips, 1):
        off, size, n = struct.unpack_from("<III", b, 8 + 12 * k); d = decode(b[off:off + size], n)
        worst = max(worst, math.sqrt(sum((x - y) ** 2 for x, y in zip(s, d)) / n) / (12000 / math.sqrt(2)))
    print(f"8 test tones packed and unpacked. Largest error {100 * worst:.1f} % of the sound. {'ok' if worst < 0.05 else 'FAIL'}"); sys.exit(worst >= 0.05)
files = [pathlib.Path(sys.argv[1]) / f"{k}.wav" for k in range(1, 9)]; missing = [f.name for f in files if not f.exists()]
if missing: sys.exit("Missing: " + ", ".join(missing) + "\n\n" + __doc__)
b = pack([read(f) for f in files])
if len(b) > ROOM: sys.exit(f"{len(b)} bytes do not fit in {ROOM}")
out = R / "firmware/bin/voices.bin"; out.write_bytes(b); print(f"{out.relative_to(R)}: {len(b) / 1024:.0f} KB of {ROOM // 1024} KB")
