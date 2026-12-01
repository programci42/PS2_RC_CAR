/* SPDX-License-Identifier: MIT. OV534 payload -> frame assembly (14.11.2026, #3815).
   Moved from the IOP to the EE so the IOP driver needs no frame buffer.
   Rules (Linux gspca ov534.c sd_pkt_scan): header length 12, PTS present, ERR
   clear; a new frame starts when PTS or FID changes; EOF ends it and the frame
   is valid only with exactly frame_bytes of data. */
#include "cam_frame.h"
#include <string.h>

/* A payload header: length 12, PTS present, STI/RES clear. ERR is judged separately
   (an error payload is still aligned and must not trigger a resync). */
static int header_ok(const uint8_t *p) { return p[0] == 12 && (p[1] & 0x34) == 0x04; }

void cam_frame_init(CamFrame *f, uint8_t *frame, uint32_t frame_bytes)
{
    memset(f, 0, sizeof(*f));
    f->frame = frame; f->frame_bytes = frame_bytes; f->last_fid = -1;
}

int cam_frame_feed(CamFrame *f, const uint8_t *p, int len, int *resync)
{
    int flags, fid, i;
    uint32_t pts, n;
    *resync = 0;
    if (len <= 0) return 0;
    f->payloads++;
    if (len < 12 || !header_ok(p)) {
        /* Data was dropped while nobody read the pipe: look for a header on a
           64-byte packet boundary; the caller reads `i` bytes to finish that payload. */
        f->bad_header++; f->started = 0;
        for (i = 64; i + 12 <= len; i += 64)
            if (header_ok(p + i)) { *resync = i; f->resync++; break; }
        return 0;
    }
    flags = p[1];
    if (flags & 0x40) { f->err_flag++; f->started = 0; return 0; }
    pts = p[2] | (p[3] << 8) | (p[4] << 16) | ((uint32_t)p[5] << 24);
    fid = flags & 1;
    if (pts != f->last_pts || fid != f->last_fid) {
        if (f->started && f->pos) f->short_frames++;
        f->last_pts = pts; f->last_fid = fid; f->started = 1; f->pos = 0;
    }
    if (!f->started) return 0;
    n = (uint32_t)(len - 12);
    if (f->pos + n > f->frame_bytes) { f->started = 0; f->short_frames++; return 0; }
    memcpy(f->frame + f->pos, p + 12, n); f->pos += n;
    if (flags & 0x02) {
        f->last_pts = 0; f->started = 0;
        if (f->pos == f->frame_bytes) { f->frames++; return 1; }
        f->short_frames++;
    }
    return 0;
}

void cam_yuyv_flip(uint8_t *f, int w, int h, int mode)
{
    int x, y, row = w * 2;
    if (mode & CAM_FLIP_V)
        for (y = 0; y < h / 2; y++) {
            uint8_t *a = f + y * row, *b = f + (h - 1 - y) * row;
            for (x = 0; x < row; x++) { uint8_t t = a[x]; a[x] = b[x]; b[x] = t; }
        }
    if (mode & CAM_FLIP_H)
        for (y = 0; y < h; y++) {
            uint8_t *r = f + y * row;
            for (x = 0; x < w / 4; x++) {        /* swap pixel pairs x and (w/2-1-x), Y0/Y1 exchanged */
                uint8_t *a = r + x * 4, *b = r + (w / 2 - 1 - x) * 4, t[4];
                memcpy(t, a, 4);
                a[0] = b[2]; a[1] = b[1]; a[2] = b[0]; a[3] = b[3];
                b[0] = t[2]; b[1] = t[1]; b[2] = t[0]; b[3] = t[3];
            }
            if ((w / 2) & 1) { uint8_t *m = r + (w / 4) * 4, t = m[0]; m[0] = m[2]; m[2] = t; }
        }
}

void cam_yuyv_white_balance(uint8_t *f, int w, int h, int *cb16, int *cr16)
{
    unsigned hist[256], need, acc = 0;
    long sum_cb = 0, sum_cr = 0, n = 0;
    int i, y_cut = 255, pairs = w * h / 2, tcb, tcr, dcb, dcr;
    memset(hist, 0, sizeof(hist));
    for (i = 0; i < pairs; i++) hist[(f[i * 4] + f[i * 4 + 2]) >> 1]++;
    need = (unsigned)pairs / 5;                      /* brightest 20 % = reference white */
    while (y_cut > 0 && acc + hist[y_cut] < need) acc += hist[y_cut--];
    for (i = 0; i < pairs; i++) {
        const uint8_t *q = f + i * 4;
        int yv = (q[0] + q[2]) >> 1;
        if (yv >= y_cut && yv < 250) { sum_cb += q[1]; sum_cr += q[3]; n++; }   /* skip clipped highlights */
    }
    if (n < 32) return;
    /* target correction, limited to +-40 levels so a coloured scene is not neutralised */
    tcb = (int)(128 * 16 - (sum_cb * 16) / n); tcr = (int)(128 * 16 - (sum_cr * 16) / n);
    if (tcb > 640) tcb = 640;
    if (tcb < -640) tcb = -640;
    if (tcr > 640) tcr = 640;
    if (tcr < -640) tcr = -640;
    *cb16 += (tcb - *cb16) / 4; *cr16 += (tcr - *cr16) / 4;  /* smooth: ~4 frames */
    dcb = *cb16 / 16; dcr = *cr16 / 16;
    if (!dcb && !dcr) return;
    for (i = 0; i < pairs; i++) {
        uint8_t *q = f + i * 4;
        int u = q[1] + dcb, v = q[3] + dcr;
        q[1] = (uint8_t)(u < 0 ? 0 : u > 255 ? 255 : u);
        q[3] = (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v);
    }
}
