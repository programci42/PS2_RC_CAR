/* Host test: software white balance on a real PS3 Eye frame (#3917).
   Usage: cam_wb_test IN.yuyv OUT.yuyv  (320x240 YUYV; applies 8 frames of smoothing) */
#include <stdio.h>
#include "cam_frame.h"
static unsigned char f[320 * 240 * 2], g[320 * 240 * 2];
int main(int argc, char **argv)
{
    FILE *in, *out;
    int cb = 0, cr = 0, k;
    if (argc != 3 || !(in = fopen(argv[1], "rb")) || fread(f, 1, sizeof(f), in) != sizeof(f)) return 2;
    fclose(in);
    for (k = 0; k < 8; k++) {                 /* the same scene for 8 frames: correction converges */
        unsigned i; for (i = 0; i < sizeof(f); i++) g[i] = f[i];
        cam_yuyv_white_balance(g, 320, 240, &cb, &cr);
    }
    if (!(out = fopen(argv[2], "wb")) || fwrite(g, 1, sizeof(g), out) != sizeof(g)) return 3;
    fclose(out);
    printf("CAM_WB correction Cb %+d Cr %+d (1/16 levels)\n", cb, cr);
    return 0;
}
