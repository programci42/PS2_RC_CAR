/* SPDX-License-Identifier: MIT. In-memory animated GIF writer, see cam_gif.h.
   LZW follows the classic compress/GIFEncoder scheme (5003-entry hash, 12-bit codes). */
#include "cam_gif.h"
#include <string.h>

#define HSIZE 5003
static int32_t htab[HSIZE];
static uint16_t codetab[HSIZE];

typedef struct {CamGif *g; uint32_t accum; int bits, n_bits, maxcode, free_ent, clear_flg; uint8_t pkt[256]; int pkt_n;} Lzw;

static void put(CamGif *g, uint8_t b) { g->buf[g->size++] = b; }
static void put16(CamGif *g, unsigned v) { put(g, v & 255); put(g, v >> 8); }
static void flush_pkt(Lzw *z) { if (z->pkt_n) { put(z->g, (uint8_t)z->pkt_n); memcpy(z->g->buf + z->g->size, z->pkt, z->pkt_n); z->g->size += z->pkt_n; z->pkt_n = 0; } }
static void emit_byte(Lzw *z, uint8_t b) { z->pkt[z->pkt_n++] = b; if (z->pkt_n == 255) flush_pkt(z); }
static void output(Lzw *z, int code) {
    z->accum |= (uint32_t)code << z->bits; z->bits += z->n_bits;
    while (z->bits >= 8) { emit_byte(z, (uint8_t)z->accum); z->accum >>= 8; z->bits -= 8; }
    if (z->free_ent > z->maxcode || z->clear_flg) {
        if (z->clear_flg) { z->n_bits = 9; z->maxcode = 511; z->clear_flg = 0; }
        else { z->n_bits++; z->maxcode = z->n_bits == 12 ? 4096 : (1 << z->n_bits) - 1; }
    }
}
static void lzw(CamGif *g, const uint8_t *px, unsigned n) {
    Lzw z; unsigned k; int ent, i, disp, c; int32_t fcode;
    memset(&z, 0, sizeof(z)); z.g = g; z.n_bits = 9; z.maxcode = 511; z.free_ent = 258;
    for (i = 0; i < HSIZE; i++) htab[i] = -1;
    put(g, 8);                                 /* LZW minimum code size */
    output(&z, 256);
    ent = px[0];
    for (k = 1; k < n; k++) {
        c = px[k]; fcode = ((int32_t)c << 12) + ent; i = (c << 4) ^ ent;
        if (htab[i] == fcode) { ent = codetab[i]; continue; }
        if (htab[i] >= 0) {
            disp = i == 0 ? 1 : HSIZE - i;
            for (;;) { i -= disp; if (i < 0) i += HSIZE; if (htab[i] == fcode) break; if (htab[i] < 0) break; }
            if (htab[i] == fcode) { ent = codetab[i]; continue; }
        }
        output(&z, ent); ent = c;
        if (z.free_ent < 4096) { codetab[i] = (uint16_t)z.free_ent++; htab[i] = fcode; }
        else { for (i = 0; i < HSIZE; i++) htab[i] = -1; z.free_ent = 258; z.clear_flg = 1; output(&z, 256); }
    }
    output(&z, ent); output(&z, 257);
    if (z.bits > 0) emit_byte(&z, (uint8_t)z.accum);
    flush_pkt(&z); put(g, 0);                  /* block terminator */
}

uint32_t cam_gif_frame_max(void) { uint32_t data = CAM_GIF_W * CAM_GIF_H * 12u / 8u + 16u; return data + data / 255u + 64u; }

int cam_gif_begin(CamGif *g, uint8_t *buf, uint32_t cap) {
    static const uint8_t loop[19] = {0x21,0xFF,0x0B,'N','E','T','S','C','A','P','E','2','.','0',0x03,0x01,0x00,0x00,0x00};
    unsigned i;
    memset(g, 0, sizeof(*g)); g->buf = buf; g->cap = cap;
    if (!buf || cap < 13 + 768 + 19 + cam_gif_frame_max() + 1) return -1;
    memcpy(buf, "GIF89a", 6); g->size = 6;
    put16(g, CAM_GIF_W); put16(g, CAM_GIF_H); put(g, 0xF7); put(g, 0); put(g, 0);
    for (i = 0; i < 256; i++) {                /* 6x7x6 cube, the last 4 entries black */
        unsigned r = i < 252 ? i / 42 : 0, gr = i < 252 ? (i / 6) % 7 : 0, b = i < 252 ? i % 6 : 0;
        put(g, (uint8_t)(r * 255 / 5)); put(g, (uint8_t)(gr * 255 / 6)); put(g, (uint8_t)(b * 255 / 5));
    }
    memcpy(buf + g->size, loop, sizeof(loop)); g->size += sizeof(loop);
    g->committed = g->size;
    return 0;
}

static uint8_t clamp(int v) { return (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v); }
static void close_pending(CamGif *g, uint32_t now_ms) {
    uint32_t cs;
    if (!g->delay_at) return;
    cs = (uint32_t)(now_ms - g->pending_ms + 5) / 10u;
    if (cs < 2) cs = 2;
    if (cs > 65535) cs = 65535;
    g->buf[g->delay_at] = (uint8_t)cs; g->buf[g->delay_at + 1] = (uint8_t)(cs >> 8);
    g->delay_at = 0; g->committed = g->size;
}

int cam_gif_add_yuyv(CamGif *g, const uint8_t *yuyv, int w, int h, uint32_t now_ms) {
    int x, y;
    if (g->finished || w < 2 * CAM_GIF_W || h < 2 * CAM_GIF_H) return -1;
    if (g->size + cam_gif_frame_max() + 1 > g->cap) return -1;   /* +1: trailer */
    for (y = 0; y < CAM_GIF_H; y++) {
        const uint8_t *a = yuyv + (uint32_t)(2 * y) * w * 2, *b = a + w * 2;
        uint8_t *o = g->px + y * CAM_GIF_W;
        for (x = 0; x < CAM_GIF_W; x++, a += 4, b += 4) {
            /* one macropixel (Y0 U Y1 V) from each of the two rows; full-range like the live JPEG */
            int Y = (a[0] + a[2] + b[0] + b[2] + 2) >> 2, d = ((a[1] + b[1] + 1) >> 1) - 128, e = ((a[3] + b[3] + 1) >> 1) - 128;
            int R = clamp(Y + ((359 * e + 128) >> 8)), G = clamp(Y - ((88 * d + 183 * e + 128) >> 8)), B = clamp(Y + ((454 * d + 128) >> 8));
            o[x] = (uint8_t)(((R * 5 + 127) / 255) * 42 + ((G * 6 + 127) / 255) * 6 + (B * 5 + 127) / 255);
        }
    }
    close_pending(g, now_ms);
    if (!g->frames) g->started_ms = now_ms;
    put(g, 0x21); put(g, 0xF9); put(g, 4); put(g, 0); g->delay_at = g->size; put16(g, 10); put(g, 0); put(g, 0);
    put(g, 0x2C); put16(g, 0); put16(g, 0); put16(g, CAM_GIF_W); put16(g, CAM_GIF_H); put(g, 0);
    lzw(g, g->px, CAM_GIF_W * CAM_GIF_H);
    g->pending_ms = now_ms; g->frames++;
    return 0;
}

int cam_gif_finish(CamGif *g, uint32_t now_ms) {
    if (g->finished) return (int)g->size;
    if (!g->frames || g->size + 1 > g->cap) return -1;   /* a GIF without a frame is not a valid image */
    close_pending(g, now_ms);
    put(g, 0x3B); g->committed = g->size; g->finished = 1;
    return (int)g->size;
}
