"""Release gate for Wifi.elf (14.11.2026, ismail #3815-#3817).
Every rule comes from docs/SORUNLAR_VE_COZUMLER.md (P-xxx). A release may be
installed only after `static` and `emulator` pass; after installing, `post`
must pass or the previous ELF is put back (tools/deploy_release.py).

Usage:
  release_gate.py static [candidate] source and build checks
  release_gate.py emulator          Play! native EE/IOP run incl. gamepad (P-002)
  release_gate.py pre IP ELF        console idle, card space, no .part (P-003)
  release_gate.py post IP VERSION   gamepad, TV drawing, Wi-Fi, USB devices, log (P-004)
Exit code 0 = pass."""
import json, re, struct, subprocess, sys, time, urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
NODE = r'C:\Users\prgrm\AppData\Local\OpenAI\Codex\runtimes\cua_node\9c26d707817e90a7\bin\node.exe'
EMU = r'C:\ps2dev\projeler\rtl8192cu-test\emulator-bin\play-rtl8192cu-nettest.exe'
ok = fail = 0


def check(rule, name, cond, info=''):
    global ok, fail
    ok += bool(cond); fail += not cond
    print('%s %-6s %s %s' % ('OK  ' if cond else 'FAIL', rule, name, info), flush=True)


# ------------------------------------------------------------------ static
LOADERS = re.compile(r'\b(SifExecModuleBuffer|SifLoadModule|SifLoadModuleBuffer|SifLoadElf|SifIopReset)\s*\(')
THREADS = ['control_thread', 'video_thread', 'pad_service_thread', 'cam_thread', 'job_worker']


def functions(text):
    """name -> body for every top-level C function definition."""
    out, i = {}, 0
    head = re.compile(r'(?:^|[;}\n])\s*(?:static\s+)?(?:inline\s+)?[A-Za-z_][\w\s\*]*?\b([A-Za-z_]\w*)\s*\(([^;{()]|\([^()]*\))*\)\s*\{')
    while True:
        m = head.search(text, i)
        if not m: break
        name, depth, j = m.group(1), 1, m.end()
        while j < len(text) and depth:
            depth += {'{': 1, '}': -1}.get(text[j], 0); j += 1
        if name not in ('if', 'for', 'while', 'switch', 'return', 'sizeof'):
            out.setdefault(name, '')
            out[name] += text[m.end():j]
        i = j
    return out


def static(candidate=False):
    src = ''
    for f in list((ROOT / 'ee').glob('*.c')) + list((ROOT / 'ee').glob('*.h')) + list((ROOT / 'src').glob('*.c')):
        if f.name in ('probe.c', 'bringup.c', 'selftest_main.c', 'usbnet_test.c', 'wifi_ui_tour.c') or 'test' in f.name:
            continue
        src += f.read_text(encoding='utf-8', errors='replace') + '\n'
    fns = functions(src)
    names = set(fns)
    calls = {n: {c for c in re.findall(r'\b([A-Za-z_]\w*)\s*\(', b) if c in names and c != n} for n, b in fns.items()}
    # P-001: no module loading reachable from a background thread
    for t in THREADS:
        if t not in fns:
            check('P-001', 'thread %s found' % t, False); continue
        seen, todo, bad = set(), [t], []
        while todo:
            n = todo.pop()
            if n in seen: continue
            seen.add(n)
            if LOADERS.search(fns[n]): bad.append(n)
            todo += list(calls.get(n, ()))
        check('P-001', 'no IRX/module load reachable from %s' % t, not bad, bad)
    # P-001: the camera is dormant at boot
    cam = (ROOT / 'ee/camera.h').read_text(encoding='utf-8')
    start = re.search(r'static void cam_start\(void\)\{(.*?)\}\n', cam, re.S)
    check('P-001', 'cam_start() does no load/thread/RPC at boot', start and not re.search(r'CreateThread|SifExec|SifBind|SifCall', start.group(1)))
    # P-022: every web page / translation header is regenerated and every WIFI_TR text is translated
    r = subprocess.run([NODE, str(ROOT / 'tools/build-web-assets.cjs')], cwd=ROOT, capture_output=True, text=True)
    check('P-022', 'web assets + translations regenerate (no missing WIFI_TR text)', r.returncode == 0, (r.stderr or '').strip()[-200:])
    # P-024: the relay driver never rebinds its LDD while no relay device exists
    relay = (ROOT / 'iop/relay/seda_relay_irx.c').read_text(encoding='utf-8')
    check('P-024', 'relay: no automatic LDD rebind without a relay device', 'else if(relay_dev.dev_id<0)missing_polls=0;' in relay)
    import os, tempfile
    gcc_env = dict(os.environ, PATH=r'C:\msys64\mingw32\bin;C:\msys64\usr\bin;' + os.environ.get('PATH', ''))
    for t in ('relay_lifecycle', 'relay_dct'):
        exe = Path(tempfile.gettempdir()) / ('gate_%s.exe' % t)
        b = subprocess.run([r'C:\msys64\mingw32\bin\gcc.exe','-O1', '-DSEDA_DRIVER_HOST_TEST', '-Iinclude', '-Itests', '-o', str(exe), 'tests/%s.c' % t],
                           cwd=ROOT, capture_output=True, text=True, env=gcc_env)
        r = subprocess.run([str(exe)], capture_output=True, text=True, env=gcc_env) if b.returncode == 0 else b
        check('P-024', 'host test %s' % t, b.returncode == 0 and r.returncode == 0 and 'PASS' in r.stdout, (r.stdout + r.stderr)[-160:])
    # P-025: Wi-Fi firmware download keeps an early checksum (MCUFWDL bit 2 is write-one-to-clear)
    r = subprocess.run([NODE, str(ROOT / 'tests/bringup.cjs')], cwd=ROOT, capture_output=True, text=True)
    check('P-025', 'firmware bringup model (late + early checksum) and IOP boot lifecycle', r.returncode == 0 and 'failures=0' in r.stdout,
          (r.stdout + r.stderr)[-200:])
    # P-026: USB unplug must not crash the IOP (deferred endpoint retirement reads no freed device)
    exe = Path(tempfile.gettempdir()) / 'gate_usbd_retire.exe'
    b = subprocess.run([r'C:\msys64\mingw32\bin\gcc.exe', '-O0', '-D_IOP', '-I', 'third_party/ps2sdk-usbd', '-I', r'C:\ps2dev\ps2sdk\iop\include',
                        '-I', r'C:\ps2dev\ps2sdk\common\include', '-Iinclude', '-o', str(exe), 'tests/usbd_endpoint_retire.c'],
                       cwd=ROOT, capture_output=True, text=True, env=gcc_env)
    r = subprocess.run([str(exe)], capture_output=True, text=True, env=gcc_env) if b.returncode == 0 else b
    check('P-026', 'USB unplug retirement test (no use-after-free)', b.returncode == 0 and r.returncode == 0 and 'PASS' in r.stdout, (r.stdout + r.stderr)[-160:])
    # P-027: web server TCP window (go-back-N) - in-flight limit, loss recovery, exact page reassembly
    exe = Path(tempfile.gettempdir()) / 'gate_http.exe'
    (ROOT / 'reports').mkdir(exist_ok=True)
    b = subprocess.run([r'C:\msys64\mingw32\bin\gcc.exe', '-O1', '-Iinclude', '-o', str(exe), 'tests/http_host.c', 'tests/http.c',
                        'src/rtl_http.c', 'src/robot_control.c', 'src/wifi_files.c', 'src/rtl_core.c'],
                       cwd=ROOT, capture_output=True, text=True, env=gcc_env)
    r = subprocess.run([str(exe)], cwd=ROOT, capture_output=True, text=True, env=gcc_env) if b.returncode == 0 else b
    check('P-027', 'HTTP/TCP window test (in flight, loss, reassembly)', b.returncode == 0 and r.returncode == 0 and 'HTTP_WINDOW_TEST PASS' in r.stdout and 'HTTP_TEST PASS' in r.stdout, (r.stdout + r.stderr)[-160:])
    # P-021: worker threads (gamepad/video) start only after every boot IOP module load
    wsrc = (ROOT / 'ee/wifi.c').read_text(encoding='utf-8')
    mainb = wsrc[wsrc.index('int main(int argc'):]
    mainb = mainb[:mainb.index('while(1){')]
    cs = mainb.find('control_start();')
    late = [f for f in ('init_usb()', 'init_pad();', 'init_store();', 'robot_usb_init(1);', 'wifi_seed_read_known(')
            if f in mainb and mainb.find(f) > cs]
    check('P-021', 'gamepad/video threads start after all boot module loads', cs > 0 and not late, late)
    check('P-021', 'TV output on from boot (#3869)', 'wifi_video_pmode(1);controls.display=1;' in mainb)
    # P-036: a late memory card never disables card access for the session (ismail #4070)
    native = (ROOT / 'ee/wifi_files_native.c').read_text(encoding='utf-8')
    seed = (ROOT / 'ee/wifi_seed.c').read_text(encoding='utf-8')
    check('P-036', 'one libmc owner: late card recovers, pending close owned, static GetInfo targets, no 5 s waits',
          'wifi_mc_idle' in native and 'mc_info_type' in native and 'fault' not in native.replace('default', '')
          and 'i<5000' not in native + seed and 'MCP_CLOSE' in seed and 'mc_fault' not in seed)
    r = subprocess.run([sys.executable, str(ROOT / 'tools/mc_state_test.py')], capture_output=True, text=True)
    check('P-036', 'card state machine host test (late open, owned close, busy library)', r.returncode == 0 and 'PASS' in r.stdout, r.stdout.strip()[-120:])
    # P-037: a controller opened earlier is not rejected as stale for good (ismail #4076)
    robot = (ROOT / 'src/robot_control.c').read_text(encoding='utf-8')
    page = (ROOT / 'web/controls.html').read_text(encoding='utf-8')
    check('P-037', 'controller id: strict sequence per page, retired pages refused, panel sends &c=',
          'retired_ctl' in robot and "'&c='+ps2C" in page and 'ps2C++' in page)
    # P-012: no large IOP allocations in the camera proxy
    irx = (ROOT / 'iop/ps3eye/ps3eye_irx.c').read_text(encoding='utf-8')
    check('P-012', 'camera IRX allocates no IOP heap', 'AllocSysMemory' not in irx)
    big = [m for m in re.findall(r'\[(\d+)\]', irx) if int(m) > 4096]
    check('P-012', 'camera IRX has no static buffer > 4 KB', not big, big)
    # P-031: recordings carry video + 8 kHz mu-law sound and decode in a real demuxer (PyAV)
    exe = Path(tempfile.gettempdir()) / 'gate_cam_avi.exe'
    avi = Path(tempfile.gettempdir()) / 'gate_cam_avi.avi'
    jpg = Path(tempfile.gettempdir()) / 'gate_cam_avi.jpg'
    try:
        import cv2, numpy
        cv2.imwrite(str(jpg), numpy.full((240, 320, 3), 128, numpy.uint8))
    except Exception:
        pass
    b = subprocess.run([r'C:\msys64\mingw32\bin\gcc.exe', '-O1', '-Iinclude', '-o', str(exe), 'tests/cam_avi_test.c', 'src/cam_avi.c', '-lm'],
                       cwd=ROOT, capture_output=True, text=True, env=gcc_env)
    r = subprocess.run([str(exe), str(avi), str(jpg)], capture_output=True, text=True, env=gcc_env) if b.returncode == 0 else b
    d = subprocess.run([sys.executable, str(ROOT / 'tools/check_avi.py'), str(avi), '10'], capture_output=True, text=True) if r.returncode == 0 else r
    check('P-031', 'AVI with sound decodes (video + mu-law audio, same length)', 'CHECK_AVI PASS' in d.stdout, (d.stdout + d.stderr)[-200:])
    # P-030: the camera IRX is loaded only once the USB inventory lists an enumerated 1415:2000
    svc = re.search(r'static void cam_service\(uint32_t now\)\{(.*?)\n/\*', (ROOT / 'ee/camera.h').read_text(encoding='utf-8'), re.S)
    body = svc.group(1) if svc else ''
    check('P-030', 'camera IRX load waits for an enumerated camera', 'cam_usb_seen()' in body and body.find('cam_usb_seen()') < body.find('SifExecModuleBuffer'))
    # P-029: microphone is off by default, stops itself, and cannot flood the usbd callback thread
    cam = (ROOT / 'ee/camera.h').read_text(encoding='utf-8')
    check('P-029', 'microphone guard (no-data stop, idle stop, off by default)',
          'aud_streak' in irx and 'AUD_IDLE_MS' in irx and 'AUD_PKT 256' in irx and 'cam_aud_wanted=0' in cam and 'static volatile int cam_aud_wanted' in cam)
    # P-005: card writes only from the main loop (cam_tick), never from cam_thread
    body = fns.get('cam_thread', '')
    check('P-005', 'cam_thread does no file I/O', not re.search(r'io\.write|io\.rename|fileXio|mcWrite|fioWrite', body))
    # P-044: R1 GIF recording. The encoder output decodes frame by frame (Pillow when present),
    # the gamepad thread only counts R1, and R1 is masked out of the relay path while unbound.
    gx = Path(tempfile.gettempdir()) / 'gate_cam_gif.exe'
    gf = [Path(tempfile.gettempdir()) / n for n in ('gate_cam_gif.gif', 'gate_cam_gif_small.gif', 'gate_cam_gif.idx')]
    b = subprocess.run([r'C:\msys64\mingw32\bin\gcc.exe', '-O1', '-Iinclude', '-o', str(gx), 'tests/cam_gif_test.c', 'src/cam_gif.c'],
                       cwd=ROOT, capture_output=True, text=True, env=gcc_env)
    r = subprocess.run([str(gx)] + [str(p) for p in gf], capture_output=True, text=True, env=gcc_env) if b.returncode == 0 else b
    check('P-044', 'GIF encoder host test', 'CAM_GIF_TEST PASS' in r.stdout, (r.stdout + r.stderr)[-200:])
    try:
        import PIL  # noqa: F401
        d = subprocess.run([sys.executable, str(ROOT / 'tests/cam_gif_check.py')] + [str(p) for p in gf], capture_output=True, text=True)
        check('P-044', 'GIF decodes: every frame equals the encoder indices, delays kept', 'CAM_GIF_CHECK PASS' in d.stdout, (d.stdout + d.stderr)[-200:])
    except ImportError:
        print('  (P-044 decoder check skipped: Pillow not installed)')
    wsrc = (ROOT / 'ee/wifi.c').read_text(encoding='utf-8')
    di = re.search(r'static void drive_input\(.*?\n\}', wsrc, re.S)
    di = di.group(0) if di else ''
    check('P-044', 'R1 GIF: gamepad thread only counts presses; R1 kept out of relays while unbound',
          'pad_r1_presses++' in di and 'key[9].count' in di and '&=~(uint32_t)PAD_R1' in di and 'cam_gif' not in di and 'cam_gif_request();' in cam)
    check('P-044', 'GIF kept in RAM; card written once after the recording; 60 s auto stop',
          'cam_avi.finished&&!cam_gif_state){cam_w.kind=2' in cam and 'cam_avi_add(&cam_avi,cam_slot[slot]' in cam and 'cam_gif_add_yuyv' not in cam and 'CAM_GIF_MAX_MS' in cam and 'cam_gif_time_up(cam_gif_started,millis(),CAM_GIF_MAX_MS)' in cam and '(now-cam_gif_started)' not in cam)
    check('P-044', 'R1 video never served as the web recording (ChatGPT #4616)',
          'cam_avi_r1=1;cam_rec.ready=0;cam_rec.path[0]=0;' in cam and 'cam_avi_r1=0;if(cam_avi_begin(&cam_avi,cam_video,CAM_VIDEO_BYTES' in cam
          and '!cam_avi.finished||cam_avi_r1||cam_gif_state||cam_gif_saving)return -1;' in cam
          and cam.index('cam_avi_r1=1;cam_rec.ready=0;') < cam.index('if(cam_avi_begin(&cam_avi,cam_video,cam_gif_limit'))
    check('P-005', 'GIF card writes stay in the main loop', 'cam_gif_request' not in fns.get('cam_thread', '') and 'card_info' not in fns.get('cam_thread', ''))
    # P-009: one version everywhere
    v = (ROOT / 'VERSION').read_text().strip()
    hv = re.search(r'WIFI_VERSION "([^"]+)"', (ROOT / 'include/wifi_version.h').read_text())
    sv = (ROOT / 'Release/Surum.txt').read_text().strip() if (ROOT / 'Release/Surum.txt').exists() else ''
    check('P-009', 'VERSION = wifi_version.h = Release/Surum.txt', hv and hv.group(1) == v == sv, (v, hv and hv.group(1), sv))
    check('P-009', 'no stray VERSION in the shared DB folder', not Path(r'C:\Projeler\Ortak_Veritabani\VERSION').exists())
    # P-014: features of the other source tree (rtl8192cu-test 0.4.38, 1.11.2026) must not be lost
    http = (ROOT / 'src/rtl_http.c').read_text(encoding='utf-8')
    check('P-014', 'file transfer UI (web/files.js, /files-ui.js) present', (ROOT / 'web/files.js').exists() and '/files-ui.js' in http)
    check('P-014', 'camera page present', '/camera HTTP/1.' in http)
    # P-015: the delivered build is rtl8192cu-test\Release\Wifi.elf, every version kept in Derlemeler
    # P-016: keep the startup footprint close to the known-working ELF.
    built = (ROOT / 'Release/Wifi.elf').read_bytes()
    phoff = struct.unpack_from('<I', built, 28)[0]
    entsize, count = struct.unpack_from('<HH', built, 42)
    load_bytes = sum(memsz for typ, _, _, _, _, memsz, _, _ in
                     (struct.unpack_from('<8I', built, phoff + i * entsize) for i in range(count))
                     if typ == 1)
    check('P-016', 'ELF boot load budget <= 4 MiB', 0 < load_bytes <= 4 * 1024 * 1024, load_bytes)
    import hashlib
    dl = Path(r'C:\ps2dev\projeler\rtl8192cu-test')
    own = hashlib.sha256((ROOT / 'Release/Wifi.elf').read_bytes()).hexdigest()
    delivered = dl / 'Release/Wifi.elf'
    if not candidate:
        check('P-015', r'rtl8192cu-test\Release\Wifi.elf is this build', delivered.exists() and hashlib.sha256(delivered.read_bytes()).hexdigest() == own)
    named = dl / 'Derlemeler' / ('Wifi-' + v.replace('.', '-') + '.elf')
    check('P-015', r'Derlemeler\%s kept' % named.name, named.exists() and hashlib.sha256(named.read_bytes()).hexdigest() == own)


def emulator():
    r = subprocess.run([NODE, str(ROOT / 'tools/test-native-headless.cjs')], cwd=ROOT, capture_output=True, text=True,
                       timeout=900, env={**__import__('os').environ, 'PS2_TEST_EMULATOR': EMU})
    log = (ROOT / 'reports/native-headless-pad.log').read_text(errors='replace') if (ROOT / 'reports/native-headless-pad.log').exists() else ''
    check('P-002', 'emulator run finished', r.returncode == 0, (r.stderr or '')[-300:])
    for need in ['NATIVE_JOB_TEST PASS', 'NATIVE_CAMERA_LOAD_TEST PASS', 'NATIVE_PAD_PRIORITY_TEST PASS',
                 'NATIVE_VIDEO_PRIORITY_TEST PASS', 'NATIVE_USB_RECOVERY_TEST PASS', 'NATIVE_VIDEO_TEST PASS',
                 'NATIVE_HEADLESS_PAD_TEST PASS']:
        check('P-002', need, need in log)
    check('P-001', 'camera not loaded before it is asked for', log.find('PS3EYE:') > log.find('NATIVE_JOB_TEST'))


# ------------------------------------------------------------------ console
def get(ip, path, timeout=10):
    with urllib.request.urlopen('http://%s%s' % (ip, path), timeout=timeout) as f:
        return f.read().decode('utf-8', 'replace')


def card_free_kb(ip):
    get(ip, '/devices/refresh'); time.sleep(4)
    d = json.loads(get(ip, '/?ls=devices'))
    return {c['port']: c for c in d['memoryCards']}, d


def pre(ip, elf):
    size_kb = (Path(elf).stat().st_size + 1023) // 1024
    st = json.loads(get(ip, '/status'))
    check('P-003', 'robot idle (no relay output)', not st['mask'] and not st['owner'])
    info = json.loads(get(ip, '/files/info'))
    check('P-003', 'no upload in progress', not info.get('upload'))
    cards, _ = card_free_kb(ip)
    free = cards.get(0, {}).get('freeKb', 0)
    check('P-003', 'MC0 free >= new ELF + 16 KB', free >= size_kb + 16, '%d KB free, ELF %d KB' % (free, size_kb))
    tree = get(ip, '/?ls=mc0', 30)
    check('P-003', 'no leftover .part on MC0', '.part' not in tree)


def post(ip, version):
    d1 = json.loads(get(ip, '/display'))
    check('P-004', 'running version', d1['version'] == version, d1['version'])
    check('P-004', 'gamepad thread running', d1['padThread'] == 1)
    check('P-004', 'gamepad port open (padInitStage 4)', d1['padPortOpen'] == 1 and d1['padInitStage'] == 4, (d1['padPortOpen'], d1['padInitStage']))
    check('P-004', 'gamepad connected and answering', d1['padConnected'] == 1, 'padState=%s' % d1['padState'])
    time.sleep(2)
    d2 = json.loads(get(ip, '/display'))
    check('P-004', 'gamepad ticks advance', d2['padTicks'] - d1['padTicks'] >= 100, d2['padTicks'] - d1['padTicks'])
    check('P-004', 'gamepad max gap < 100 ms', d2['padMaxGapMs'] < 100, d2['padMaxGapMs'])
    check('P-004', 'TV video thread running', d2.get('videoThread') == 1, d2.get('videoThread'))
    was = d2['displayEnabled']
    if not was:
        get(ip, '/?display=1'); time.sleep(1.5)
    d3 = json.loads(get(ip, '/display')); time.sleep(1.5)
    d4 = json.loads(get(ip, '/display'))
    check('P-004', 'TV drawing works (display on, draws counted)', d4['displayEnabled'] == 1 and d4.get('videoDraws', 0) > d1.get('videoDraws', 0),
          (d1.get('videoDraws'), d4.get('videoDraws')))
    if not was:
        get(ip, '/?display=0')
    n = json.loads(get(ip, '/network'))
    check('P-004', 'Wi-Fi linked', n['linked'] == 1)
    cards, dev = card_free_kb(ip)
    names = ['%s:%s %s' % (x['vid'], x['pid'], x['product']) for x in dev['devices']]
    check('P-004', 'USB: Wi-Fi adapter enumerated', any(x['vid'] == '0BDA' for x in dev['devices']), names)
    check('P-004', 'USB: every connected root port enumerated', all(p['connected'] == 0 or p.get('id') for p in dev['usbRoot']), dev['usbRoot'])
    t = json.loads(get(ip, '/telemetry'))
    check('P-003', 'log writes OK (card not full)', t['logWriteError'] == 0 and t['logWarning'] == 0, (t['logWriteError'], t['logWarning']))
    check('P-003', 'MC0 free space reported', cards.get(0, {}).get('freeKb', 0) > 100, cards.get(0, {}).get('freeKb'))


if __name__ == '__main__':
    mode = sys.argv[1]
    if mode == 'static': static(sys.argv[2:] == ['candidate'])
    elif mode == 'emulator': emulator()
    elif mode == 'pre': pre(sys.argv[2], sys.argv[3])
    elif mode == 'post': post(sys.argv[2], sys.argv[3])
    print('GATE %s: %d OK, %d FAIL' % (mode, ok, fail))
    sys.exit(1 if fail else 0)
