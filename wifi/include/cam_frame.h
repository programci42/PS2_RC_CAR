/* SPDX-License-Identifier: MIT. Assembles OV534 bulk payloads (12-byte UVC-style
   header + data, 2048 bytes each) into complete YUYV frames on the EE. */
#ifndef CAM_FRAME_H
#define CAM_FRAME_H
#include <stdint.h>
#define CAM_PAYLOAD 2048
typedef struct {
    uint8_t *frame; uint32_t frame_bytes, pos;
    int started, last_fid; uint32_t last_pts;
    /* diagnostics */
    uint32_t payloads, bad_header, err_flag, short_frames, frames, resync;
} CamFrame;
void cam_frame_init(CamFrame *, uint8_t *frame, uint32_t frame_bytes);
/* Returns 1 when a complete frame is in f->frame, 0 otherwise.
   *resync is set to the number of bytes (multiple of 64) the caller should read
   and discard to regain payload alignment, or 0. */
int cam_frame_feed(CamFrame *, const uint8_t *p, int len, int *resync);
/* Flip a YUYV frame in place. mode bit 0 = vertical (upside down), bit 1 = horizontal (mirror);
   3 = rotate 180 degrees. w must be even. (ismail #3837/#3838) */
#define CAM_FLIP_V 1
#define CAM_FLIP_H 2
void cam_yuyv_flip(uint8_t *f, int w, int h, int mode);
/* Software white balance (ismail #3917: picture too yellow; measured on the
   real camera: white areas Cb ~104, Cr ~130 instead of 128). The brightest pixels
   are taken as white; their mean chroma is moved toward neutral. The correction
   (in 1/16 chroma steps) is smoothed across frames (cb16, cr16) and limited. */
void cam_yuyv_white_balance(uint8_t *f, int w, int h, int *cb16, int *cr16);
#endif
