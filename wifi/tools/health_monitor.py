"""Record PS2 health once a second (gamepad, Wi-Fi, USB devices, camera) to find
what happens around a USB hot-plug (14.11.2026, #3834). Read-only requests.
Usage: health_monitor.py IP SECONDS OUT.csv"""
import json, sys, time, urllib.request

ip, secs, out = sys.argv[1], float(sys.argv[2]), sys.argv[3]


def get(path):
    try:
        with urllib.request.urlopen('http://%s%s' % (ip, path), timeout=3) as f:
            return json.loads(f.read())
    except Exception as e:
        return {'_err': type(e).__name__}


with open(out, 'w', encoding='utf-8') as f:
    f.write('time,ok,padConnected,padTicks,padMaxGapMs,linked,usbPorts,devices,camPresent,camLoaded,camStreaming,camFrames,camError\n')
    t0 = time.time(); last = None
    while time.time() - t0 < secs:
        d, n, c = get('/display'), get('/network'), get('/camera/status')
        dev = get('/?ls=devices') if int(time.time() - t0) % 5 == 0 else last
        last = dev or last
        ports = ';'.join('%s:%s/%s' % (p.get('port'), p.get('connected'), p.get('enabled')) for p in (last or {}).get('usbRoot', []))
        names = ';'.join(x.get('vid', '') + ':' + x.get('pid', '') for x in (last or {}).get('devices', []))
        row = [time.strftime('%H:%M:%S'), '_err' not in d, d.get('padConnected'), d.get('padTicks'), d.get('padMaxGapMs'), n.get('linked'),
               ports, names, c.get('present'), c.get('loaded'), c.get('streaming'), c.get('frames'), (c.get('error') or '').replace(',', ';')]
        f.write(','.join(str(x) for x in row) + '\n'); f.flush()
        time.sleep(1)
