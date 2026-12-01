/* Host test for src/cam_gif.c: writes synthetic and noisy frames, checks the
   committed/size rules and buffer-full handling, and saves out.gif for a decoder check
   (tests/cam_gif_check.py). Usage: cam_gif_test [full.gif [small.gif [indices.bin]]] */
#include "cam_gif.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define W 320
#define H 240
static uint8_t yuyv[W * H * 2], buf[4u << 20], small[60000];
static CamGif g, s;
static int fails, checks;
static FILE *idx;
#define CHECK(c) do { checks++; if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)
static void frame(int k) {
    int x, y; unsigned seed = 12345u + k;
    for (y = 0; y < H; y++) for (x = 0; x < W; x += 2) {
        uint8_t *p = yuyv + (y * W + x) * 2; seed = seed * 1103515245u + 12345u;
        int Y = (k & 1) ? (int)(seed >> 24) : (x + y + k * 8) & 255;   /* odd frames: noise (worst case) */
        p[0] = p[2] = (uint8_t)Y; p[1] = (uint8_t)(x * 255 / W); p[3] = (uint8_t)(y * 255 / H);
    }
}
int main(int argc, char **argv) {
    uint32_t t = 1000, before; int k, r; FILE *f;
    if (argc > 3) idx = fopen(argv[3], "wb");
    CHECK(cam_gif_begin(&g, buf, sizeof(buf)) == 0);
    CHECK(g.committed == g.size && g.size == 13 + 768 + 19);
    for (k = 0; k < 12; k++) {
        frame(k); before = g.size;
        CHECK(cam_gif_add_yuyv(&g, yuyv, W, H, t) == 0);
        if (idx) fwrite(g.px, 1, sizeof(g.px), idx);
        CHECK(g.size - before <= cam_gif_frame_max());
        CHECK(k == 0 ? g.committed == 13 + 768 + 19 : g.committed == before);   /* previous frame closed */
        t += 250 + k * 10;
    }
    CHECK(g.frames == 12);
    if (idx) fclose(idx);
    r = cam_gif_finish(&g, t);
    CHECK(r == (int)g.size && g.committed == g.size && buf[g.size - 1] == 0x3B);
    CHECK(cam_gif_finish(&g, t + 99) == r);   /* idempotent */
    CHECK(cam_gif_add_yuyv(&g, yuyv, W, H, t) == -1);
    /* buffer full: frames stop being added, nothing is half written, finish still works */
    CHECK(cam_gif_begin(&s, small, sizeof(small)) == 0);
    for (k = 0; k < 10; k++) { uint32_t sz = s.size; frame(1); r = cam_gif_add_yuyv(&s, yuyv, W, H, 100 * k); if (r) { CHECK(s.size == sz); break; } }
    CHECK(r == -1 && s.frames >= 1);
    CHECK(cam_gif_finish(&s, 5000) > 0 && small[s.size - 1] == 0x3B && s.size <= sizeof(small));
    if (argc > 2) { f = fopen(argv[2], "wb"); if (!f) return 2; fwrite(small, 1, s.size, f); fclose(f); }
    CHECK(cam_gif_begin(&s, small, 500) == -1);
    /* ChatGPT #4597: started after now (same pass), exact limit, wrap-around */
    CHECK(!cam_gif_time_up(1001, 1000, 60000) && !cam_gif_time_up(1000, 1000, 60000) && !cam_gif_time_up(1000, 60999, 60000));
    CHECK(cam_gif_time_up(1000, 61000, 60000) && cam_gif_time_up(0xFFFFFF00u, 0x0000EA00u, 60000) && !cam_gif_time_up(0xFFFFFF00u, 0x00000100u, 60000));
    /* ChatGPT #4581: stop before the first frame must not produce a "finished" GIF */
    CHECK(cam_gif_begin(&s, small, sizeof(small)) == 0);
    CHECK(cam_gif_finish(&s, 10) == -1 && !s.finished && s.frames == 0);
    if (argc > 1) { f = fopen(argv[1], "wb"); if (!f) return 2; fwrite(buf, 1, g.size, f); fclose(f); }
    printf("CAM_GIF_TEST %s %d checks, %u bytes, %u frames, frame_max %u\n", fails ? "FAIL" : "PASS", checks, (unsigned)g.size, (unsigned)g.frames, (unsigned)cam_gif_frame_max());
    return fails != 0;
}
