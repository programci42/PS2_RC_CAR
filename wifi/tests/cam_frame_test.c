/* Host test: cam_frame payload assembly (clean stream, misaligned start/resync,
   dropped payload, error flag, oversize). */
#include <stdio.h>
#include <string.h>
#include "cam_frame.h"

#define FB 153600
#define DATA (CAM_PAYLOAD - 12)
static unsigned char frame[FB], stream[200 * CAM_PAYLOAD], expect[FB];
static int fail;
/* end offsets of short payloads (a USB read stops there) */
static int shorts[16], nshorts;
static void check(const char *n, int c) { printf("%s %s\n", c ? "OK  " : "FAIL", n); if (!c) fail++; }

/* Build one frame worth of payloads at `at`; returns bytes written. */
static int make(unsigned char *at, unsigned pts, int fid, int seed, int err_payload)
{
    int off = 0, n = 0, k = 0;
    while (off < FB) {
        int d = FB - off < DATA ? FB - off : DATA, last = off + d == FB, i;
        unsigned char *p = at + n;
        memset(p, 0, 12);
        p[0] = 12; p[1] = 0x0c | (fid & 1) | (last ? 2 : 0) | (k == err_payload ? 0x40 : 0);
        p[2] = pts; p[3] = pts >> 8; p[4] = pts >> 16; p[5] = pts >> 24;
        for (i = 0; i < d; i++) { p[12 + i] = (unsigned char)(off + i + seed); if (seed == 7) expect[off + i] = p[12 + i]; }
        n += last ? 12 + d : CAM_PAYLOAD;   /* the last payload is short (ends with a short packet) */
        if (last) shorts[nshorts++] = (int)(at - stream) + n;
        off += d; k++;
    }
    return n;
}

/* Feed like the EE does: 2048-byte reads, a short read ends at a payload end. */
static int run(CamFrame *f, const unsigned char *s, int total)
{
    int pos = 0, got = 0, base = (int)(s - stream);
    while (pos < total) {
        int n = total - pos < CAM_PAYLOAD ? total - pos : CAM_PAYLOAD, rs, k;
        for (k = 0; k < nshorts; k++)          /* a short packet ends the transfer */
            if (shorts[k] > base + pos && shorts[k] < base + pos + n) n = shorts[k] - base - pos;
        if (cam_frame_feed(f, s + pos, n, &rs)) got++;
        pos += n;
        if (rs) pos += rs;                      /* caller reads rs bytes to finish that payload */
    }
    return got;
}

int main(void)
{
    CamFrame f;
    int n, a;
    nshorts = 0; n = make(stream, 100, 0, 7, -1);
    cam_frame_init(&f, frame, FB);
    check("clean frame assembled", run(&f, stream, n) == 1 && !memcmp(frame, expect, FB));
    check("76 payloads", f.payloads == 76);

    /* stream starts in the middle of a payload (data dropped while not reading) */
    nshorts = 0; a = make(stream, 100, 0, 1, -1);
    n = a + make(stream + a, 200, 1, 7, -1);
    cam_frame_init(&f, frame, FB);
    check("misaligned start: resync, next frame complete", run(&f, stream + 1280, n - 1280) == 1 && f.resync == 1 &&
          !memcmp(frame, expect, FB));

    /* a payload lost in the middle of frame 1: frame 1 short, frame 2 complete */
    nshorts = 0; a = make(stream, 300, 0, 1, -1);
    memmove(stream + 10 * CAM_PAYLOAD, stream + 11 * CAM_PAYLOAD, a - 11 * CAM_PAYLOAD);
    a -= CAM_PAYLOAD; shorts[0] -= CAM_PAYLOAD;
    n = a + make(stream + a, 400, 1, 7, -1);
    cam_frame_init(&f, frame, FB);
    check("lost payload: short frame counted, next frame ok", run(&f, stream, n) == 1 && f.short_frames == 1 &&
          !memcmp(frame, expect, FB));

    /* error flag in frame 1 */
    nshorts = 0; a = make(stream, 500, 0, 1, 5);
    n = a + make(stream + a, 600, 1, 7, -1);
    cam_frame_init(&f, frame, FB);
    check("error flag: frame dropped, next ok", run(&f, stream, n) == 1 && f.err_flag == 1 && !memcmp(frame, expect, FB));

    /* buffer smaller than the frame never overflows */
    nshorts = 0; n = make(stream, 700, 0, 7, -1);
    cam_frame_init(&f, frame, FB - 4096);
    check("oversize frame refused", run(&f, stream, n) == 0 && f.short_frames >= 1);
    {   /* flips: 6x2 test image, Y = 10*y + x, chroma per pixel pair */
        static unsigned char img[2 * 6 * 2], ref[2 * 6 * 2];
        int x, y, okv = 1, okh = 1;
        for (y = 0; y < 2; y++) for (x = 0; x < 6; x += 2) {
            unsigned char *q = img + (y * 6 + x) * 2;
            q[0] = 10 * y + x; q[1] = 100 + 10 * y + x; q[2] = 10 * y + x + 1; q[3] = 200 + 10 * y + x;
        }
        memcpy(ref, img, sizeof(img));
        cam_yuyv_flip(img, 6, 2, CAM_FLIP_V);
        for (y = 0; y < 2; y++) for (x = 0; x < 12; x++) if (img[y * 12 + x] != ref[(1 - y) * 12 + x]) okv = 0;
        check("vertical flip moves rows", okv);
        memcpy(img, ref, sizeof(img));
        cam_yuyv_flip(img, 6, 2, CAM_FLIP_H);
        for (y = 0; y < 2; y++) for (x = 0; x < 6; x++) if (img[(y * 6 + x) * 2] != ref[(y * 6 + (5 - x)) * 2]) okh = 0;
        check("horizontal mirror reverses Y per row", okh);
        check("mirror keeps chroma of the pair", img[1] == ref[4 * 2 + 1] && img[3] == ref[4 * 2 + 3]);
        cam_yuyv_flip(img, 6, 2, CAM_FLIP_H);
        check("mirror twice = original", !memcmp(img, ref, sizeof(img)));
    }
    printf(fail ? "CAM_FRAME FAIL %d\n" : "CAM_FRAME OK\n", fail);
    return fail;
}
