"""Drive eye_job.elf on a PS2 running Wifi.elf 0.4.37 (14.11.2026, #3805).
Usage: eye_run.py IP load|status|capture|fetch OUT.png"""
import base64, struct, sys, time, json, urllib.request
from pathlib import Path

HERE = Path(__file__).resolve().parent
ELF = (HERE / 'eye_job.elf').read_bytes()
IRX_SIZE = (HERE.parents[1] / 'iop/ps3eye/ps3eye.irx').stat().st_size
CFG = ELF.index(struct.pack('<I', 0x4a4f4243))
HDR = {'X-PS2-Exec': '1', 'Content-Type': 'application/octet-stream'}


def req(ip, path, body=None, timeout=15):
    r = urllib.request.Request('http://%s%s' % (ip, path), data=body, headers=HDR if body is not None else {},
                               method='POST' if body is not None else 'GET')
    with urllib.request.urlopen(r, timeout=timeout) as f:
        return json.loads(f.read().decode('utf-8', 'replace'))


def job(ip, mode, offset=0):
    elf = bytearray(ELF)
    elf[CFG:CFG + 16] = struct.pack('<4I', 0x4a4f4243, mode, offset, IRX_SIZE)
    req(ip, '/exec/begin?size=%d' % len(elf), b'')
    for o in range(0, len(elf), 2048):
        req(ip, '/exec/chunk?offset=%d' % o, bytes(elf[o:o + 2048]))
    req(ip, '/exec/run', b'')
    for _ in range(60):
        s = req(ip, '/exec/status')
        if s['state'] != 2:
            return s
        time.sleep(0.1)
    return s


def status(ip):
    s = job(ip, 1)
    import re
    kv = dict(re.findall(r'([a-z]+)=?(-?\d+)\b', s['output'].split('hdr=')[0]))
    return s, kv


if __name__ == '__main__':
    ip, cmd = sys.argv[1], sys.argv[2]
    if cmd == 'load':
        print(job(ip, 0))
    elif cmd == 'status':
        print(status(ip)[0])
    elif cmd == 'capture':
        print(job(ip, 3))
    elif cmd == 'fetch':
        s, kv = status(ip)
        assert kv.get('state') == '4', s['output']
        w, h, n = int(kv['w']), int(kv['h']), int(kv['frame'])
        data = bytearray()
        while len(data) < n:
            r = job(ip, 2, len(data))
            assert r['state'] == 3, r
            data += base64.b64decode(r['output'])[:min(3000, n - len(data))]
            print('\r%d/%d' % (len(data), n), end='', flush=True)
        print()
        raw = Path(sys.argv[3]).with_suffix('.yuyv')
        raw.write_bytes(bytes(data))
        from PIL import Image
        import numpy as np
        a = np.frombuffer(bytes(data), np.uint8).reshape(h, w // 2, 4).astype(np.float32)
        y = np.stack([a[:, :, 0], a[:, :, 2]], 2).reshape(h, w)
        u = np.repeat(a[:, :, 1], 2, 1) - 128
        v = np.repeat(a[:, :, 3], 2, 1) - 128
        rgb = np.stack([y + 1.402 * v, y - 0.344 * u - 0.714 * v, y + 1.772 * u], 2)
        Image.fromarray(np.clip(rgb, 0, 255).astype(np.uint8)).save(sys.argv[3])
        print('saved', sys.argv[3])
