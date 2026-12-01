"""Measure camera frame rate per sensor clock divider on a live PS2 (14.11.2026, #3917).
Keeps the live view alive by fetching frames, measures camera frames/s, frame
capture time, JPEG size and HTTP fetch time. Restores divider 63 at the end.
Usage: camera_fps_probe.py IP [divider ...]"""
import json, sys, time, urllib.request

ip = sys.argv[1]
divs = [int(x) for x in sys.argv[2:]] or [63, 47, 39, 31]
base = 'http://%s' % ip


def status():
    with urllib.request.urlopen(base + '/camera/status', timeout=5) as f:
        return json.loads(f.read())


def post(path):
    r = urllib.request.Request(base + path, data=b'', method='POST', headers={'X-PS2-Control': '1'})
    with urllib.request.urlopen(r, timeout=10) as f:
        return f.status


for d in divs:
    post('/camera/divider?value=%d' % d)
    t_end = time.time() + 4
    while time.time() < t_end:                      # let the sensor settle
        urllib.request.urlopen(base + '/camera/frame.jpg?w=%f' % time.time(), timeout=5).read()
    s0, t0 = status(), time.time()
    fetch, sizes = [], []
    while time.time() - t0 < 15:
        a = time.time()
        b = urllib.request.urlopen(base + '/camera/frame.jpg?w=%f' % a, timeout=5).read()
        fetch.append(time.time() - a); sizes.append(len(b))
    s1, t1 = status(), time.time()
    fps = (s1['frames'] - s0['frames']) / (t1 - t0)
    print('divider %2d: camera %.2f fps, capture %d ms, divider now %d, jpeg %d B, http fetch %.0f ms avg, error "%s"' % (
        d, fps, s1['frameMs'], s1['divider'], sum(sizes) // len(sizes), 1000 * sum(fetch) / len(fetch), s1['error']), flush=True)
post('/camera/divider?value=63')
