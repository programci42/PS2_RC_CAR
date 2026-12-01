"""Decodes cam_codec_test output with independent decoders (PIL, OpenCV)."""
import sys
from pathlib import Path
import numpy as np
from PIL import Image
import cv2

import subprocess
d = Path(sys.argv[1])
fail = 0
# in-gamut test picture: smooth colour field + shapes, converted RGB -> YCbCr 4:2:2 (YUYV)
yy, xx = np.mgrid[0:240, 0:320].astype(np.float32)
rgb = np.stack([128 + 100 * np.sin(xx / 37), 128 + 90 * np.cos(yy / 29), 128 + 80 * np.sin((xx + yy) / 51)], 2)
rgb[60:140, 80:200] = [200, 40, 40]
rgb[150:220, 220:300] = [30, 160, 220]
src = Image.fromarray(np.clip(rgb, 0, 255).astype(np.uint8))
yc = np.asarray(src.convert('YCbCr')).astype(np.float32)
yuyv = np.zeros((240, 160, 4), np.uint8)
yuyv[:, :, 0] = yc[:, 0::2, 0]; yuyv[:, :, 2] = yc[:, 1::2, 0]
yuyv[:, :, 1] = (yc[:, 0::2, 1] + yc[:, 1::2, 1] + 1) // 2
yuyv[:, :, 3] = (yc[:, 0::2, 2] + yc[:, 1::2, 2] + 1) // 2
(d / 'input.yuyv').write_bytes(yuyv.tobytes())
subprocess.run([sys.argv[2], str(d), str(d / 'input.yuyv')], check=True)
raw = np.frombuffer((d / 'frame.yuyv').read_bytes(), np.uint8).reshape(240, 160, 4).astype(np.float32)
y = np.stack([raw[:, :, 0], raw[:, :, 2]], 2).reshape(240, 320)
im = Image.open(d / 'frame.jpg')
im.load()
ycc = np.asarray(im.convert('YCbCr')).astype(np.float32)
print('jpeg', im.size, im.mode, 'subsampling', getattr(im, 'layer', None))
mse = float(np.mean((ycc[:, :, 0] - y) ** 2))
psnr = 10 * np.log10(255 ** 2 / mse) if mse else 99
cb = np.repeat(raw[:, :, 1], 2, 1)
cbe = float(np.mean(np.abs(ycc[:, :, 1] - cb)))
print('luma PSNR %.1f dB, Cb mean abs error %.2f' % (psnr, cbe))
if im.size != (320, 240) or psnr < 30 or cbe > 4:
    fail += 1
cap = cv2.VideoCapture(str(d / 'clip.avi'))
n, fps = int(cap.get(cv2.CAP_PROP_FRAME_COUNT)), cap.get(cv2.CAP_PROP_FPS)
got = 0
while True:
    ok, fr = cap.read()
    if not ok:
        break
    got += 1
    shape = fr.shape
print('avi frames %d decoded %d fps %.2f shape %s' % (n, got, fps, shape if got else None))
if n != 20 or got != 20 or abs(fps - 5) > 0.01:
    fail += 1
print('CAM_CODEC_CHECK', 'OK' if not fail else 'FAIL')
sys.exit(fail)
