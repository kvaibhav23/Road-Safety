"""Makes the eight Hindi lines with an open computer voice, for the web app and for the box. The results are already in voices/, so you only need this to change them.

  pip install kokoro-onnx soundfile            (in a separate Python environment)
  python tools/speak_voices.py MODEL_FOLDER    MODEL_FOLDER has kokoro-v1.0.onnx and voices-v1.0.bin from
                                               https://github.com/thewh1teagle/kokoro-onnx/releases/tag/model-files-v1.0
  python tools/make_voices.py voices           then packs them for the box

Voice: Kokoro-82M v1.0, Hindi voice hf_alpha, Apache 2.0 licence. To use your own voice, replace voices/1.wav to 8.wav."""
import pathlib, sys, wave
R = pathlib.Path(__file__).resolve().parent.parent
RATE, MAX_S = 16000, 2.5
LINES = [("संकेत चालू है।", 1.0), ("आगे गाड़ी खड़ी है, धीरे चलें।", 1.0), ("आगे धीमी गाड़ी है।", 1.0), ("धीरे चलें!", 1.0), ("पीछे से तेज़ गाड़ी आ रही है।", 1.0),
         ("मदद के लिए, एक शून्य तीन तीन पर कॉल करें।", 1.35), ("जी पी एस नहीं मिल रहा।", 1.0), ("इंडिकेटर ख़राब है।", 1.0)]          # text and speed


def main():
    if len(sys.argv) != 2: sys.exit(__doc__)
    import numpy as np
    from kokoro_onnx import Kokoro
    m = pathlib.Path(sys.argv[1]); k = Kokoro(str(m / "kokoro-v1.0.onnx"), str(m / "voices-v1.0.bin"))
    for i, (text, speed) in enumerate(LINES, 1):
        a, sr = k.create(text, voice="hf_alpha", speed=speed, lang="hi")
        loud = np.flatnonzero(np.abs(a) > 0.01 * np.abs(a).max()); a = a[max(0, loud[0] - sr // 50):loud[-1] + sr // 20]
        n = np.fft.rfft(a); keep = int(len(a) * RATE / sr); b = np.fft.irfft(n[:keep // 2 + 1], keep) * keep / len(a)         # to 16 kHz, nothing above 8 kHz left
        fade = RATE // 100; b[:fade] *= np.linspace(0, 1, fade); b[-fade:] *= np.linspace(1, 0, fade)
        b = b / np.abs(b).max() * 0.9
        if len(b) > RATE * MAX_S: sys.exit(f"line {i} is {len(b) / RATE:.2f} s long, the limit is {MAX_S} s")
        with wave.open(str(R / "voices" / f"{i}.wav"), "wb") as w:
            w.setnchannels(1); w.setsampwidth(2); w.setframerate(RATE); w.writeframes((b * 32767).astype("<i2").tobytes())
        print(f"{i}.wav  {len(b) / RATE:.2f} s  {text}")


main()
