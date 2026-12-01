"""Measure the PS3 Eye microphone's real channel layout (0.4.83, ismail #4084).

usage: python tools/audio_layout.py <ps2-ip>      (turns sound on, takes 1 KB raw)
       python tools/audio_layout.py probe.bin     (analyse a saved capture)

The camera sends 64 bytes per 1 ms USB frame. The driver used to guess the layout
from the packet size (64 / 32 = 2 channels). This takes the bytes before any
processing and tests 1, 2 and 4 interleaved 16-bit channels: in the true layout
each channel is a smooth signal (high correlation between neighbouring samples
of the same channel); a wrong layout mixes microphones and that drops.
"""
import json, struct, sys, time, urllib.request
from pathlib import Path


def fetch(ip):
    base = 'http://%s' % ip
    with urllib.request.urlopen(base + '/camera/status', timeout=5) as r:
        st = json.load(r)
    print('descriptor format:', json.dumps(st.get('audio', {}).get('format')))
    req = urllib.request.Request(base + '/camera/audio?on=1', method='POST', headers={'X-PS2-Control': '1'})
    urllib.request.urlopen(req, timeout=5).read()
    for _ in range(40):
        time.sleep(0.5)
        try:
            with urllib.request.urlopen(base + '/camera/audio-probe.bin', timeout=5) as r:
                data = r.read()
                if len(data) == 1024:
                    Path('audio-probe.bin').write_bytes(data)
                    print('saved audio-probe.bin')
                    return data
        except urllib.error.HTTPError as e:
            if e.code != 503:
                raise
    raise SystemExit('no raw capture (is the camera plugged in and sound working?)')


def corr(a, b):
    n = min(len(a), len(b))
    if n < 4:
        return 0.0
    ma, mb = sum(a[:n]) / n, sum(b[:n]) / n
    sab = sum((a[i] - ma) * (b[i] - mb) for i in range(n))
    saa = sum((a[i] - ma) ** 2 for i in range(n))
    sbb = sum((b[i] - mb) ** 2 for i in range(n))
    return sab / (saa * sbb) ** 0.5 if saa and sbb else 0.0


def analyse(data):
    s = list(struct.unpack('<%dh' % (len(data) // 2), data))
    print('samples %d  min %d  max %d  mean %.0f' % (len(s), min(s), max(s), sum(s) / len(s)))
    best = None
    for ch in (1, 2, 4):
        chans = [s[c::ch] for c in range(ch)]
        smooth = sum(corr(x[:-1], x[1:]) for x in chans) / ch
        cross = corr(chans[0], chans[1]) if ch > 1 else float('nan')
        rms = ['%.0f' % (sum(v * v for v in x) / len(x)) ** 0.5 for x in chans]
        print('%d channel(s): same-channel neighbour corr %.3f  ch0/ch1 corr %.3f  rms %s' % (ch, smooth, cross, rms))
        if best is None or smooth > best[1]:
            best = (ch, smooth)
    print('MOST LIKELY: %d interleaved channel(s) of 16-bit; that is %d samples per channel per 64-byte packet = %d Hz'
          % (best[0], 32 // best[0], 32 // best[0] * 1000))


if __name__ == '__main__':
    arg = sys.argv[1]
    analyse(Path(arg).read_bytes() if Path(arg).exists() else fetch(arg))
