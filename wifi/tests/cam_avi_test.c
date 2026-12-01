/* Host test for src/cam_avi.c (0.4.67): writes an MJPEG AVI with an 8 kHz
   mu-law audio track the same way the camera thread does (one frame, then the
   audio gathered since the previous frame). tools/check_avi.py decodes it.
   usage: cam_avi_test out.avi frame.jpg */
#include "cam_avi.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static unsigned char lin2ulaw(int s)
{
    int sign = 0, e = 7, m;
    if (s < 0) { s = -s; sign = 0x80; }
    if (s > 32635) s = 32635;
    s += 132;
    for (m = 0x4000; !(s & m) && e > 0; m >>= 1) e--;
    return (unsigned char)~(sign | (e << 4) | ((s >> (e + 3)) & 0x0f));
}

int main(int argc, char **argv)
{
    static unsigned char buf[4 << 20], jpeg[65536], audio[6400];
    static uint32_t index[4096];
    CamAvi a;
    FILE *f;
    long n;
    int i, j, t = 0;
    if (argc < 3 || !(f = fopen(argv[2], "rb"))) return 2;
    n = (long)fread(jpeg, 1, sizeof(jpeg), f); fclose(f);
    if (cam_avi_begin(&a, buf, sizeof(buf), index, 4096, 320, 240)) return 3;
    for (i = 0; i < 25; i++) {                       /* 25 frames, 400 ms each = 10 s */
        if (cam_avi_add(&a, jpeg, (uint32_t)n)) return 4;
        for (j = 0; j < 6400; j++, t++) audio[j] = lin2ulaw((int)(8000 * sin(2 * 3.14159265 * 440 * t / 16000.0)));
        if (cam_avi_add_audio(&a, audio, 6400)) return 5;
    }
    if (cam_avi_finish(&a, 10000) < 0) return 6;
    if (!(f = fopen(argv[1], "wb"))) return 7;
    fwrite(buf, 1, a.size, f); fclose(f);
    printf("CAM_AVI_TEST wrote %u bytes, %u frames, %u audio bytes\n", a.size, a.frames, a.audio_bytes);
    return 0;
}
