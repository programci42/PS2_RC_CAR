"""Microphone probe for the PS2 camera (0.4.61, ismail #3960/#3968).

Turns sound on for a few seconds while sampling /camera/status and
/camera/audio.raw, then turns it off and checks that camera frames still
arrive. Writes nothing to the PS2 memory cards.

usage: python tools/audio_probe.py 192.168.1.36 [seconds]
"""
import json
import sys
import time
import urllib.error
import urllib.request

ip = sys.argv[1]
secs = float(sys.argv[2]) if len(sys.argv) > 2 else 4
base = 'http://%s' % ip


def get(path, timeout=4):
    with urllib.request.urlopen(base + path, timeout=timeout) as f:
        return f.status, dict(f.headers), f.read()


def status():
    return json.loads(get('/camera/status')[2])


def post(path):
    r = urllib.request.Request(base + path, data=b'', method='POST', headers={'X-PS2-Control': '1'})
    try:
        with urllib.request.urlopen(r, timeout=6) as f:
            return f.status
    except urllib.error.HTTPError as e:
        return e.code


def frames(n=3):
    """Fetch n live frames; return how many differed from the previous one."""
    last, new = None, 0
    for i in range(n):
        try:
            b = get('/camera/frame.jpg?p=%f' % time.time(), timeout=5)[2]
            if b != last:
                new += 1
            last = b
        except Exception:
            pass
        time.sleep(0.5)
    return new


def line(tag, s):
    a = s.get('audio', {})
    last = a.get('last', 0)
    print('%-8s frames=%s usbError=%s failReg=%s audio on=%s err=%s cb=%s pkt=%s bad=%s last(res=%d cc=%d len=%d) bytes=%s' % (
        tag, s['frames'], s['usbError'], hex(s['failReg']), a.get('on'), a.get('error'), a.get('callbacks'),
        a.get('packets'), a.get('bad'), (last >> 24) & 255, (last >> 16) & 15, last & 0xffff, a.get('bytes')), flush=True)


ok = True
s = status()
line('before', s)
print('live frames before:', frames(), '/ 3')
print('audio on ->', post('/camera/audio?on=1'))
t0, pos, got = time.time(), -1, 0
while time.time() - t0 < secs:
    try:
        code, h, body = get('/camera/audio.raw?from=%d' % pos)
        pos = int(h.get('X-Audio-End', pos))
        got += len(body)
    except urllib.error.HTTPError:
        pass
    except Exception as e:
        print('audio fetch error', e)
    line('%.1fs' % (time.time() - t0), status())
    time.sleep(0.5)
print('audio bytes received by the PC: %d (16 kHz expects ~%d)' % (got, int(secs * 16000)))
print('audio off ->', post('/camera/audio?on=0'))
time.sleep(1.5)
s = status()
line('after', s)
n = frames()
print('live frames after:', n, '/ 3')
if n < 2 or s['usbError']:
    ok = False
print('AUDIO_PROBE', 'PASS' if ok and got > secs * 4000 else 'FAIL')
