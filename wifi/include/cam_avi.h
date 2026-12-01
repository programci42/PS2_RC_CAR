/* SPDX-License-Identifier: MIT. Motion-JPEG AVI built in memory, with an
   optional 8 kHz mu-law audio stream (0.4.67). */
#ifndef CAM_AVI_H
#define CAM_AVI_H
#include <stdint.h>
#define CAM_AVI_HEADER 328
#define CAM_AVI_AUDIO_RATE 16000   /* 0.4.74: = PS3E_AUDIO_RATE */
typedef struct {
    uint8_t *buf; uint32_t cap, size;        /* file bytes so far */
    uint32_t *index; uint32_t index_cap;     /* 2 words per chunk: offset from 'movi', size (bit 31 = audio) */
    uint32_t frames, chunks, max_frame, max_audio, audio_bytes; int w, h, finished;
} CamAvi;
int cam_avi_begin(CamAvi *, uint8_t *buf, uint32_t cap, uint32_t *index, uint32_t index_cap, int w, int h);
/* -1: no space (buffer or index). */
int cam_avi_add(CamAvi *, const uint8_t *jpeg, uint32_t n);
int cam_avi_add_audio(CamAvi *, const uint8_t *ulaw, uint32_t n);
/* Appends idx1 and fills every size/count field. Returns final size or -1. */
int cam_avi_finish(CamAvi *, uint32_t duration_ms);
#endif
