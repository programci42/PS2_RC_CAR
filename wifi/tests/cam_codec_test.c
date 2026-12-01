/* Host test: cam_jpeg + cam_avi. Writes OUTDIR/frame.yuyv, frame.jpg, clip.avi
   for tests/cam_codec_check.py (decodes them with PIL / OpenCV). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cam_jpeg.h"
#include "cam_avi.h"

#define W 320
#define H 240

static unsigned char yuyv[W * H * 2], jpg[200000], avi[4 << 20];
static uint32_t idx[2 * 64];

static void frame(int t)
{
    int x, y;
    for (y = 0; y < H; y++)
        for (x = 0; x < W; x += 2) {
            unsigned char *p = yuyv + (y * W + x) * 2;
            int yv = (x + y + t * 7) & 255, sq = ((x / 40 + y / 40 + t) & 1);
            p[0] = (unsigned char)(sq ? yv : 255 - yv); p[2] = (unsigned char)(sq ? yv : 255 - yv);
            p[1] = (unsigned char)(64 + (x * 128) / W); p[3] = (unsigned char)(192 - (y * 128) / H);
        }
}

static int save(const char *dir, const char *name, const void *b, size_t n)
{
    char path[512];
    FILE *f;
    snprintf(path, sizeof(path), "%s/%s", dir, name);
    f = fopen(path, "wb");
    if (!f || fwrite(b, 1, n, f) != n) return -1;
    fclose(f);
    return 0;
}

int main(int argc, char **argv)
{
    const char *dir = argc > 1 ? argv[1] : ".";
    CamAvi a;
    int n, i, fail = 0;
    frame(0);
    if (argc > 2) {                            /* in-gamut photo-like input from the checker */
        FILE *f = fopen(argv[2], "rb");
        if (!f || fread(yuyv, 1, sizeof(yuyv), f) != sizeof(yuyv)) { printf("FAIL input\n"); return 1; }
        fclose(f);
    }
    n = cam_jpeg_yuyv(yuyv, W, H, 80, jpg, sizeof(jpg));
    printf("jpeg q80 %d bytes\n", n);
    if (n < 1000 || save(dir, "frame.jpg", jpg, n) || save(dir, "frame.yuyv", yuyv, sizeof(yuyv))) fail++;
    if (cam_jpeg_yuyv(yuyv, W, H, 80, jpg, 500) != -1) { printf("FAIL small buffer not refused\n"); fail++; }
    if (cam_jpeg_yuyv(yuyv, 100, 240, 80, jpg, sizeof(jpg)) != -1) { printf("FAIL bad width not refused\n"); fail++; }
    if (cam_avi_begin(&a, avi, sizeof(avi), idx, 2 * 64, W, H)) fail++;
    for (i = 0; i < 20; i++) {
        frame(i);
        n = cam_jpeg_yuyv(yuyv, W, H, 70, jpg, sizeof(jpg));
        if (n < 0 || cam_avi_add(&a, jpg, n)) { printf("FAIL add %d\n", i); fail++; }
    }
    n = cam_avi_finish(&a, 4000);              /* 20 frames in 4 s = 5 fps */
    printf("avi %d bytes, %u frames\n", n, (unsigned)a.frames);
    if (n <= 0 || save(dir, "clip.avi", avi, n)) fail++;
    {   /* index limit: 64 slots */
        CamAvi b; int k, refused = 0;
        cam_avi_begin(&b, avi, sizeof(avi), idx, 2 * 4, W, H);
        for (k = 0; k < 6; k++) if (cam_avi_add(&b, jpg, 100)) refused++;
        if (refused != 2) { printf("FAIL index limit %d\n", refused); fail++; }
    }
    printf(fail ? "CAM_CODEC FAIL %d\n" : "CAM_CODEC OK\n", fail);
    return fail;
}
