"""Dominant audio frequency of a PS2 camera AVI (0.4.84, ismail #4084 "sound plays fast").

usage: python tools/avi_tone.py video.avi [expected_hz]
Play a steady tone (e.g. 1000 Hz from a phone) next to the camera while recording.
A correct recording shows that frequency; 2000 Hz for a 1000 Hz tone means the
sound runs twice too fast, 500 Hz twice too slow.
"""
import sys

import av
import numpy as np

path = sys.argv[1]
expect = float(sys.argv[2]) if len(sys.argv) > 2 else None
c = av.open(path)
a = next(s for s in c.streams if s.type == 'audio')
rate = a.codec_context.sample_rate
pcm = np.concatenate([f.to_ndarray().reshape(-1).astype(np.float64) for f in c.decode(audio=0)])
pcm -= pcm.mean()
n = 1 << int(np.log2(min(len(pcm), rate * 4)))
best = []
for start in range(0, len(pcm) - n + 1, max(n // 2, 1)):
    w = pcm[start:start + n] * np.hanning(n)
    spec = np.abs(np.fft.rfft(w))
    spec[: int(50 * n / rate)] = 0            # ignore rumble below 50 Hz
    k = int(spec.argmax())
    best.append(k * rate / n)
f = float(np.median(best))
print('audio %d Hz, %.2f s, dominant frequency %.1f Hz (median of %d windows)' % (rate, len(pcm) / rate, f, len(best)))
if expect:
    print('ratio to expected %.3f -> %s' % (f / expect, 'OK' if abs(f / expect - 1) < 0.05 else 'WRONG SPEED'))
