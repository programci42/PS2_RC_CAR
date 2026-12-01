"""Install Release/Wifi.elf on the PS2 with the app's staged, CRC-verified upload
API, then restart and wait until the new version answers (14.11.2026).
Same steps as tools/upload-release.cjs + restart-installed-release.cjs, but the
PS2 address is a parameter (ismail gave 192.168.1.35 on 14.11.2026) and the
installed ELF must already be archived on the PC (Backups/PS2-Wifi/<sha256>.elf).
Gate (docs/SORUNLAR_VE_COZUMLER.md): release_gate.py static + emulator must pass
before upload, `pre` checks the console, and `post` checks gamepad, TV drawing,
Wi-Fi, USB and the log after the restart. If `post` fails while the console is
still reachable, the previous ELF (INSTALLED_BACKUP) is installed again.
Usage: deploy_release.py IP INSTALLED_BACKUP.elf"""
import hashlib, json, sys, time, urllib.parse, urllib.request, zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
ip, backup = sys.argv[1], Path(sys.argv[2])
new = (ROOT / 'Release/Wifi.elf').read_bytes()
version = (ROOT / 'VERSION').read_text().strip()
old = backup.read_bytes()
assert hashlib.sha256(old).hexdigest() == backup.stem, 'backup file name must be its sha256'
base = 'http://%s' % ip


import subprocess


def gate(*args):
    r = subprocess.run([sys.executable, str(ROOT / 'tools/release_gate.py'), *args], cwd=ROOT)
    return r.returncode == 0


def req(path, body=None, method=None, timeout=20):
    r = urllib.request.Request(base + path, data=body, method=method or ('POST' if body is not None else 'GET'),
                               headers={'X-PS2-Files': '1', 'Content-Type': 'application/octet-stream'} if body is not None else {})
    with urllib.request.urlopen(r, timeout=timeout) as f:
        return f.status, f.headers, f.read()


for g in (('static',), ('emulator',), ('pre', ip, str(ROOT / 'Release/Wifi.elf'))):
    if not gate(*g):
        sys.exit('GATE %s failed: not installing' % g[0])
info = json.loads(req('/files/info')[2])
target = urllib.parse.unquote(info['running'])
assert target.lower() == 'mc0:/wifi/wifi.elf', target
assert not info.get('upload'), 'another upload is active'
assert info.get('pcBackupRequired'), 'unexpected legacy server'
status = json.loads(req('/status')[2])
assert not status['mask'] and not status['owner'], 'robot must be idle'
before = json.loads(req('/display')[2])
size = int(req('/?download=' + urllib.parse.quote(target), method='HEAD')[1]['Content-Length'])
assert size == len(old), 'installed size %d differs from PC backup %d' % (size, len(old))
print('installed %s, %d bytes = PC backup %s' % (before['version'], size, backup.name))


def install(blob, label, wait_version):
    print('uploading %s, %d bytes' % (label, len(blob)))
    req('/files/upload/begin?path=%s&size=%d' % (urllib.parse.quote(target), len(blob)), b'')
    for off in range(0, len(blob), 2048):
        for attempt in range(3):
            try:
                req('/files/upload/chunk?offset=%d' % off, blob[off:off + 2048]); break
            except Exception:
                if attempt == 2: raise
                time.sleep(0.3)
        if off % 131072 == 0: print('  sent', off + 2048)
    installed = int(req('/?download=' + urllib.parse.quote(target), method='HEAD')[1]['Content-Length'])
    prev = installed_blob[0]
    print(req('/files/upload/commit?crc32=%08x&pcbackup=%08x' % (zlib.crc32(blob) & 0xffffffff, zlib.crc32(prev) & 0xffffffff), b'')[2].decode())
    size = int(req('/?download=' + urllib.parse.quote(target), method='HEAD')[1]['Content-Length'])
    assert size == len(blob), 'installed byte count %d differs' % size
    installed_blob[0] = blob
    print('installed byte count OK; restarting')
    print(req('/?shutdown=-r')[2].decode())
    t0 = time.time()
    while time.time() - t0 < 360:
        time.sleep(2)
        try:
            d = json.loads(req('/display', timeout=5)[2])
            if d['version'] == wait_version:
                print('%s running after %.0f s' % (wait_version, time.time() - t0)); return True
        except Exception:
            pass
    return False


installed_blob = [old]
crc = zlib.crc32(new) & 0xffffffff
if not install(new, version, version):
    sys.exit('NEW VERSION DID NOT COME BACK ON THE NETWORK: check the TV; the previous ELF is ' + str(backup))
time.sleep(8)                                   # let the gamepad and TV start
if not gate('post', ip, version):
    print('POST GATE FAILED: putting the previous ELF back')
    if install(old, 'previous ' + before['version'], before['version']):
        sys.exit('ROLLED BACK to %s; %s is not installed' % (before['version'], version))
    sys.exit('ROLLBACK DID NOT COME BACK: check the TV')
rep = dict(utc=time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime()), ip=ip, version=version, target=target, bytes=len(new),
           sha256=hashlib.sha256(new).hexdigest(), crc32='%08x' % crc, previous=before['version'], previousBackup=str(backup))
(ROOT / 'reports').mkdir(exist_ok=True)
(ROOT / 'reports/remote-update.json').write_text(json.dumps(rep, indent=2) + '\n')
