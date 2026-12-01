"""Decoder check for tests/cam_gif_test.c output (needs Pillow): every frame's palette
indices must equal what the encoder produced, delays must match the test timing."""
import sys
from PIL import Image, GifImagePlugin
GifImagePlugin.LOADING_STRATEGY = GifImagePlugin.LoadingStrategy.RGB_AFTER_DIFFERENT_PALETTE_ONLY
full, small, idx = sys.argv[1:4]
raw = open(idx, 'rb').read(); n = 160 * 120; ok = True
im = Image.open(full); frames = 0; delays = []
try:
    while True:
        if im.mode != 'P' or im.size != (160, 120): ok = False; print('mode', im.mode, im.size)
        if im.tobytes() != raw[frames * n:(frames + 1) * n]: ok = False; print('pixel mismatch frame', frames)
        delays.append(im.info.get('duration')); frames += 1; im.seek(im.tell() + 1)
except EOFError: pass
want = [250 + k * 10 for k in range(12)]
if frames != 12 or delays != want: ok = False; print('frames', frames, delays)
if im.info.get('loop') != 0: ok = False; print('loop', im.info.get('loop'))
s = Image.open(small); sf = 0
try:
    while True: s.load(); sf += 1; s.seek(s.tell() + 1)
except EOFError: pass
if sf < 1: ok = False
print('small', sf, 'frames')
print('CAM_GIF_CHECK', 'PASS' if ok else 'FAIL', frames, 'frames, delays ms', delays[:3], '...')
sys.exit(0 if ok else 1)
