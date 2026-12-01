"""Live camera test against a PS2 running 0.4.39 (14.11.2026, #3811).
Usage: camera_live_test.py IP OUTDIR [mass]   (mass: also save one photo and a 3 s video on the USB stick).
Never writes to the memory cards (docs/SORUNLAR_VE_COZUMLER.md P-003)."""
import json, sys, time, urllib.request
from pathlib import Path
import cv2

ip, out = sys.argv[1], Path(sys.argv[2]); out.mkdir(parents=True, exist_ok=True)
base = 'http://%s' % ip
ok = fail = 0


def check(name, cond, info=''):
    global ok, fail
    ok += bool(cond); fail += not cond
    print('OK  ' if cond else 'FAIL', name, info, flush=True)


def get(path, timeout=30):
    with urllib.request.urlopen(base + path, timeout=timeout) as f:
        return f.status, f.headers, f.read()


def post(path):
    r = urllib.request.Request(base + path, data=b'', method='POST', headers={'X-PS2-Control': '1'})
    try:
        with urllib.request.urlopen(r, timeout=20) as f:
            return f.status, json.loads(f.read())
    except urllib.error.HTTPError as e:
        return e.code, e.read().decode('utf-8', 'replace')


def status():
    return json.loads(get('/camera/status')[2])


def wait(cond, secs, keepalive=True):
    t = time.time()
    while time.time() - t < secs:
        if keepalive:
            try: get('/camera/frame.jpg')
            except Exception: pass
        s = status()
        if cond(s): return s
        time.sleep(0.5)
    return status()


s = wait(lambda s: s['frames'] > 2, 40)
check('live frames arrive', s['frames'] > 2, 'frames=%d frameMs=%d divider=%d' % (s['frames'], s['frameMs'], s['divider']))
st, h, b = get('/camera/frame.jpg')
check('frame.jpg is a JPEG', st == 200 and h['Content-Type'] == 'image/jpeg' and b[:2] == b'\xff\xd8' and b[-2:] == b'\xff\xd9', len(b))
(out / 'live.jpg').write_bytes(b)
r = urllib.request.Request(base + '/camera/photo?dest=download', data=b'', method='POST')
try:
    urllib.request.urlopen(r, timeout=10); refused = False
except urllib.error.HTTPError as e:
    refused = e.code == 403
check('photo POST without X-PS2-Control refused (403)', refused)

seq = status()['photo']['seq']
code, _ = post('/camera/photo?dest=download')
s = wait(lambda s: s['photo']['seq'] > seq and s['photo']['ready'], 20)
st, h, b = get('/camera/photo.jpg?n=%d' % s['photo']['seq'])
check('photo to download', code == 200 and st == 200 and b[:2] == b'\xff\xd8' and 'attachment' in h.get('Content-Disposition', ''),
      '%d bytes %s' % (len(b), h.get('Content-Disposition')))
(out / 'photo.jpg').write_bytes(b)

code, s = post('/camera/record?dest=download')
check('record start', code == 200 and s['recording']['state'] == 1, code)
check('second record start refused (409)', post('/camera/record?dest=download')[0] == 409)
wait(lambda s: False, 4)
code, s = post('/camera/pause'); check('pause', code == 200 and s['recording']['state'] == 2)
f_paused = s['recording']['frames']
wait(lambda s: False, 3)
s = status(); check('no frames added while paused', s['recording']['frames'] == f_paused, '%d -> %d' % (f_paused, s['recording']['frames']))
code, s = post('/camera/resume'); check('resume', code == 200 and s['recording']['state'] == 1)
wait(lambda s: False, 4)
code, s = post('/camera/stop'); check('stop', code == 200)
s = wait(lambda s: s['recording']['ready'], 20)
rec = s['recording']
check('video ready for download', rec['ready'] and rec['state'] == 0, rec)
st, h, b = get('/camera/video.avi?n=%d' % rec['seq'], timeout=120)
(out / 'video.avi').write_bytes(b)
cap = cv2.VideoCapture(str(out / 'video.avi'))
n, fps, got = int(cap.get(cv2.CAP_PROP_FRAME_COUNT)), cap.get(cv2.CAP_PROP_FPS), 0
while cap.read()[0]: got += 1
cap.release()
check('AVI decodes with OpenCV', st == 200 and got == rec['frames'] and got >= 5, 'frames=%d decoded=%d fps=%.2f ms=%d bytes=%d' % (n, got, fps, rec['ms'], len(b)))
check('AVI duration matches recorded time (pause excluded)', abs(got / fps * 1000 - rec['ms']) < 1500 and rec['ms'] < 10500, '%.1f s vs %d ms' % (got / fps, rec['ms']))

code, body = post('/camera/photo?dest=mc1')
s = wait(lambda s: not s['photo']['pending'] and (s['photo']['path'] or s['error']), 20)
check('mc1 empty slot reports an error, no crash', s['photo']['path'] in ('-', '') and s['error'], s['error'])

if len(sys.argv) > 3 and sys.argv[3] == 'mass':
    post('/camera/photo?dest=mass')
    s = wait(lambda s: s['photo']['path'].startswith('mass:/') or s['error'], 30)
    p = s['photo']['path']
    if p.startswith('mass:/'):
        st, h, b = get('/?download=' + p)
        check('photo saved on USB and readable', st == 200 and b[:2] == b'\xff\xd8', '%s %d bytes' % (p, len(b)))
    else:
        check('photo saved on USB', False, s['error'])
    code, s = post('/camera/record?dest=mass'); wait(lambda s: False, 3); post('/camera/stop')
    s = wait(lambda s: s['recording']['ready'] and s['recording']['path'], 60)
    p = s['recording']['path']
    if p.startswith('mass:/'):
        st, h, b = get('/?download=' + p, timeout=120)
        (out / 'usb.avi').write_bytes(b)
        cap = cv2.VideoCapture(str(out / 'usb.avi')); got = 0
        while cap.read()[0]: got += 1
        check('video saved on USB and decodes', got == s['recording']['frames'] and got > 0, '%s %d frames %d bytes' % (p, got, len(b)))
    else:
        check('video saved on USB', False, s['error'])
print('%d OK, %d FAIL' % (ok, fail))
sys.exit(1 if fail else 0)
