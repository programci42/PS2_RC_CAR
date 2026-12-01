/* SPDX-License-Identifier: MIT. Motion-JPEG AVI (RIFF AVI 1.0 with idx1)
   built in memory (14.11.2026, #3811). The header is written first with
   placeholder sizes; cam_avi_finish fills them, so a writer that streams the
   buffer to a card only has to rewrite the first CAM_AVI_HEADER bytes at the end.
   0.4.67 (ismail #4005): second stream with the camera microphone, 8 kHz mono
   G.711 mu-law (WAVE_FORMAT_MULAW), interleaved as '01wb' chunks after frames. */
#include "cam_avi.h"
#include <string.h>

static void le32(uint8_t *p, uint32_t v) { p[0] = v; p[1] = v >> 8; p[2] = v >> 16; p[3] = v >> 24; }
static void le16(uint8_t *p, uint32_t v) { p[0] = v; p[1] = v >> 8; }
static void cc(uint8_t *p, const char *s) { memcpy(p, s, 4); }

/* Layout (offsets):
     0 RIFF size AVI
    12 LIST size hdrl
    24   avih(56)                          ->  88
    88   LIST size strl (video)
   100     strh(56) 108..164, strf(40) 172..212
   212   LIST size strl (audio)
   224     strh(56) 232..288, strf(18+2 pad) 296..316
   316 LIST size movi                      -> 328 = CAM_AVI_HEADER */
#define V_STRH 108
#define A_STRH 232
#define A_STRF 296
#define MOVI_LIST 316

int cam_avi_begin(CamAvi *a, uint8_t *buf, uint32_t cap, uint32_t *index, uint32_t index_cap, int w, int h)
{
    uint8_t *p = buf;
    if (!a || !buf || cap < CAM_AVI_HEADER + 16 || !index || index_cap < 2) return -1;
    memset(a, 0, sizeof(*a));
    a->buf = buf; a->cap = cap; a->index = index; a->index_cap = index_cap / 2; a->w = w; a->h = h;
    memset(p, 0, CAM_AVI_HEADER);
    cc(p, "RIFF"); cc(p + 8, "AVI ");
    cc(p + 12, "LIST"); le32(p + 16, MOVI_LIST - 20); cc(p + 20, "hdrl");
    cc(p + 24, "avih"); le32(p + 28, 56);
    /* avih at 32: usPerFrame, maxBytesPerSec, padding, flags, totalFrames, initialFrames, streams, bufferSize, w, h */
    le32(p + 32 + 12, 0x10 | 0x100);         /* AVIF_HASINDEX | AVIF_ISINTERLEAVED */
    le32(p + 32 + 24, 2);
    le32(p + 32 + 32, (uint32_t)w); le32(p + 32 + 36, (uint32_t)h);
    /* video stream */
    cc(p + 88, "LIST"); le32(p + 92, 116); cc(p + 96, "strl");
    cc(p + 100, "strh"); le32(p + 104, 56);
    cc(p + V_STRH, "vids"); cc(p + V_STRH + 4, "MJPG");
    le32(p + V_STRH + 20, 1);                /* scale; rate (fps) is filled at the end */
    le32(p + V_STRH + 40, 0xffffffffu);
    le16(p + V_STRH + 52, (uint32_t)w); le16(p + V_STRH + 54, (uint32_t)h);
    cc(p + 164, "strf"); le32(p + 168, 40);
    le32(p + 172, 40); le32(p + 176, (uint32_t)w); le32(p + 180, (uint32_t)h); le16(p + 184, 1); le16(p + 186, 24);
    cc(p + 188, "MJPG"); le32(p + 192, (uint32_t)(w * h * 3));
    /* audio stream: 16000 Hz (0.4.74), 1 channel, 8-bit mu-law */
    cc(p + 212, "LIST"); le32(p + 216, 4 + 64 + 28); cc(p + 220, "strl");
    cc(p + 224, "strh"); le32(p + 228, 56);
    cc(p + A_STRH, "auds");
    le32(p + A_STRH + 20, 1);                /* scale */
    le32(p + A_STRH + 24, CAM_AVI_AUDIO_RATE);
    le32(p + A_STRH + 40, 0xffffffffu);      /* quality */
    le32(p + A_STRH + 44, 1);                /* sample size */
    cc(p + 288, "strf"); le32(p + 292, 20);
    le16(p + A_STRF, 7);                     /* WAVE_FORMAT_MULAW */
    le16(p + A_STRF + 2, 1);
    le32(p + A_STRF + 4, CAM_AVI_AUDIO_RATE);
    le32(p + A_STRF + 8, CAM_AVI_AUDIO_RATE);
    le16(p + A_STRF + 12, 1);                /* block align */
    le16(p + A_STRF + 14, 8);                /* bits */
    le16(p + A_STRF + 16, 0);                /* cbSize */
    cc(p + MOVI_LIST, "LIST"); cc(p + MOVI_LIST + 8, "movi");
    a->size = CAM_AVI_HEADER;
    return 0;
}

static int add_chunk(CamAvi *a, const char *id, const uint8_t *data, uint32_t n, uint32_t audio)
{
    uint32_t need = 8 + n + (n & 1);
    if (!a || a->finished || !data || !n) return -1;
    /* keep room for the index of every chunk plus this one */
    if (a->chunks >= a->index_cap || a->size + need + 8 + 16 * (a->chunks + 1) > a->cap) return -1;
    cc(a->buf + a->size, id); le32(a->buf + a->size + 4, n);
    memcpy(a->buf + a->size + 8, data, n);
    if (n & 1) a->buf[a->size + 8 + n] = 0;
    a->index[a->chunks * 2] = a->size - (MOVI_LIST + 8);   /* offset from the 'movi' fourcc */
    a->index[a->chunks * 2 + 1] = n | (audio ? 0x80000000u : 0);
    a->chunks++; a->size += need;
    return 0;
}

int cam_avi_add(CamAvi *a, const uint8_t *jpeg, uint32_t n)
{
    if (add_chunk(a, "00dc", jpeg, n, 0)) return -1;
    a->frames++;
    if (n > a->max_frame) a->max_frame = n;
    return 0;
}

int cam_avi_add_audio(CamAvi *a, const uint8_t *ulaw, uint32_t n)
{
    if (add_chunk(a, "01wb", ulaw, n, 1)) return -1;
    a->audio_bytes += n;
    if (n > a->max_audio) a->max_audio = n;
    return 0;
}

int cam_avi_finish(CamAvi *a, uint32_t duration_ms)
{
    uint8_t *p;
    uint32_t i, movi, us, fps;
    if (!a || a->finished) return -1;
    p = a->buf;
    movi = a->size - (MOVI_LIST + 8);        /* 'movi' + chunks */
    cc(p + a->size, "idx1"); le32(p + a->size + 4, 16 * a->chunks);
    for (i = 0; i < a->chunks; i++) {
        uint8_t *e = p + a->size + 8 + 16 * i;
        uint32_t audio = a->index[i * 2 + 1] >> 31;
        cc(e, audio ? "01wb" : "00dc"); le32(e + 4, audio ? 0 : 0x10);
        le32(e + 8, a->index[i * 2]); le32(e + 12, a->index[i * 2 + 1] & 0x7fffffffu);
    }
    a->size += 8 + 16 * a->chunks;
    us = a->frames ? (uint32_t)((uint64_t)duration_ms * 1000 / a->frames) : 1000000;
    if (us < 1000) us = 1000;
    fps = (1000000 + us / 2) / us; if (!fps) fps = 1;
    le32(p + 4, a->size - 8);
    le32(p + 32, us);
    le32(p + 32 + 4, a->max_frame * fps + CAM_AVI_AUDIO_RATE);
    le32(p + 32 + 16, a->frames);
    le32(p + 32 + 28, (a->max_frame > a->max_audio ? a->max_frame : a->max_audio) + 8);
    /* video rate/scale = fps with microsecond precision */
    le32(p + V_STRH + 20, us);
    le32(p + V_STRH + 24, 1000000);
    le32(p + V_STRH + 32, a->frames);
    le32(p + V_STRH + 36, a->max_frame + 8);
    /* audio length in samples (= bytes for 8-bit mono) */
    le32(p + A_STRH + 32, a->audio_bytes);
    le32(p + A_STRH + 36, a->max_audio ? a->max_audio : 1024);
    le32(p + MOVI_LIST + 4, movi);
    /* ismail #4623: an R1 video has no sound. An audio stream of length 0 made the Windows
       player end the file at once; without sound the audio 'strl' becomes JUNK and avih
       lists one stream. Offsets stay the same, so CAM_AVI_HEADER is unchanged. */
    if (!a->audio_bytes) {
        memset(p + 212, 0, MOVI_LIST - 212);
        cc(p + 212, "JUNK"); le32(p + 216, MOVI_LIST - 212 - 8);
        le32(p + 32 + 24, 1);
    }
    a->finished = 1;
    return (int)a->size;
}
