/* SPDX-License-Identifier: MIT. Animated GIF built in memory from YUYV camera
   frames (0.4.98, ismail #4575: R1 starts/stops a GIF recording).
   Frames are halved to 160x120 and mapped to a fixed 6x7x6 colour cube, so no
   per-frame palette search is needed. A frame's delay is known only when the
   next frame (or the stop) arrives, so bytes become "committed" one frame late:
   a writer may copy [0, committed) while recording; the rest can still change. */
#ifndef CAM_GIF_INCLUDED
#define CAM_GIF_INCLUDED
#include <stdint.h>
#define CAM_GIF_W 160
#define CAM_GIF_H 120
typedef struct {
    uint8_t *buf; uint32_t cap, size, committed;
    uint32_t delay_at;          /* offset of the pending frame's 2-byte delay, 0 = none */
    uint32_t pending_ms;        /* capture time of the pending frame */
    uint32_t frames, started_ms; int finished;
    uint8_t px[CAM_GIF_W * CAM_GIF_H];
} CamGif;
int cam_gif_begin(CamGif *, uint8_t *buf, uint32_t cap);
/* yuyv: w x h (both even, w >= 2*CAM_GIF_W, h >= 2*CAM_GIF_H), now_ms: capture time.
   Returns 0, or -1 when the buffer cannot hold another frame (nothing is added). */
int cam_gif_add_yuyv(CamGif *, const uint8_t *yuyv, int w, int h, uint32_t now_ms);
/* Closes the last frame with now_ms and appends the trailer. Returns size, or -1 when
   no frame was added (such a file would not open) or the buffer is full. */
int cam_gif_finish(CamGif *, uint32_t now_ms);
/* Recording time limit: 1 once now is at least max_ms after started. The signed
   difference keeps a start stamped after `now` (same loop pass) from counting as expired. */
static inline int cam_gif_time_up(uint32_t started, uint32_t now, uint32_t max_ms) { return (int32_t)(now - started) >= (int32_t)max_ms; }
/* Worst case bytes one frame can take (used to stop before the buffer is full). */
uint32_t cam_gif_frame_max(void);
#endif
