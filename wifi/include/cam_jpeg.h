/* SPDX-License-Identifier: MIT. Baseline JPEG encoder for YUYV (4:2:2) frames. */
#ifndef CAM_JPEG_H
#define CAM_JPEG_H
#include <stdint.h>
/* w multiple of 16, h multiple of 8. quality 1..100. Returns bytes written or -1. */
int cam_jpeg_yuyv(const uint8_t *yuyv, int w, int h, int quality, uint8_t *out, int cap);
#endif
