"""the keys' pitches in the last host run (tests/sound.txt), against equal temperament at 442 Hz; the levels"""
import wave, numpy as np
from pathlib import Path
w = wave.open(str(Path(__file__).parent / "../build/dinghy/build/host/dinghy.wav")); a = np.frombuffer(w.readframes(-1), np.int16).reshape(-1, 2).astype(float)
print("peak", abs(a).max(), "at", round(abs(a).max(1).argmax() / 44100, 2), "s; clipped", int((abs(a) > 32766).sum()))
for t0, t1, m in ((3.0, 3.8, 46), (4.5, 5.3, 58), (6.6, 6.98, 58)):
    x = a[int(t0 * 44100):int(t1 * 44100), 0]; x = x * np.hanning(len(x)); S = abs(np.fft.rfft(x, 1 << 19)); f = 442 * 2 ** ((m - 69) / 12)
    fr = np.fft.rfftfreq(1 << 19, 1 / 44100); b = (fr > f * .94) & (fr < f * 1.06); g = fr[b][S[b].argmax()]
    print(m, f"{f:.2f} Hz wanted, {g:.2f} heard, {1200*np.log2(g/f):+.1f} cents; harmonics", [round(20 * np.log10(S[(fr > f*n*.98) & (fr < f*n*1.02)].max() / S.max())) for n in range(1, 11)])
