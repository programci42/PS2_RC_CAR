"""Decode an AVI from the PS2 camera and check video + audio streams (0.4.67).

usage: python tools/check_avi.py file.avi [expect_seconds]
Prints stream info; exit code 0 when both streams decode and durations agree.
"""
import sys

import av

path = sys.argv[1]
expect = float(sys.argv[2]) if len(sys.argv) > 2 else None
c = av.open(path)
v = next(s for s in c.streams if s.type == 'video')
a = next((s for s in c.streams if s.type == 'audio'), None)
vframes = 0
for f in c.decode(video=0):
    vframes += 1
vdur = float(v.duration * v.time_base) if v.duration else vframes / float(v.average_rate)
print('video', v.codec_context.name, v.codec_context.width, 'x', v.codec_context.height, 'frames', vframes,
      'rate', float(v.average_rate), 'seconds %.2f' % vdur)
ok = vframes > 0
if a is None:
    print('audio: none')
    ok = False
else:
    c2 = av.open(path)
    samples, peak = 0, 0.0
    for f in c2.decode(audio=0):
        arr = f.to_ndarray()
        samples += f.samples
        peak = max(peak, float(abs(arr).max()))
    adur = samples / float(a.codec_context.sample_rate)
    print('audio', a.codec_context.name, a.codec_context.sample_rate, 'Hz', a.codec_context.channels if hasattr(a.codec_context, 'channels') else '',
          'samples', samples, 'seconds %.2f' % adur, 'peak', round(peak, 3))
    ok = ok and samples > 0 and abs(adur - vdur) < max(1.0, 0.15 * vdur)
if expect is not None:
    ok = ok and abs(vdur - expect) < 0.5
print('CHECK_AVI', 'PASS' if ok else 'FAIL')
sys.exit(0 if ok else 1)
