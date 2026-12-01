/* SPDX-License-Identifier: MIT. Baseline JPEG encoder for YUYV (4:2:2) camera
   frames (14.11.2026, #3811). YUYV is already Y'CbCr 4:2:2, so each 16x8 MCU
   is two Y blocks plus one Cb and one Cr block with no colour conversion.
   Standard ITU T.81 Annex K quantisation and Huffman tables, float AAN DCT. */
#include "cam_jpeg.h"
#include <string.h>

static const uint8_t zz[64] = {0,1,8,16,9,2,3,10,17,24,32,25,18,11,4,5,12,19,26,33,40,48,41,34,27,20,13,6,7,14,21,28,
    35,42,49,56,57,50,43,36,29,22,15,23,30,37,44,51,58,59,52,45,38,31,39,46,53,60,61,54,47,55,62,63};
static const uint8_t q_lum[64] = {16,11,10,16,24,40,51,61,12,12,14,19,26,58,60,55,14,13,16,24,40,57,69,56,14,17,22,29,51,87,80,62,
    18,22,37,56,68,109,103,77,24,35,55,64,81,104,113,92,49,64,78,87,103,121,120,101,72,92,95,98,112,100,103,99};
static const uint8_t q_chr[64] = {17,18,24,47,99,99,99,99,18,21,26,66,99,99,99,99,24,26,56,99,99,99,99,99,47,66,99,99,99,99,99,99,
    99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99,99};
static const uint8_t dc_lum_bits[16] = {0,1,5,1,1,1,1,1,1,0,0,0,0,0,0,0};
static const uint8_t dc_chr_bits[16] = {0,3,1,1,1,1,1,1,1,1,1,0,0,0,0,0};
static const uint8_t dc_vals[12] = {0,1,2,3,4,5,6,7,8,9,10,11};
static const uint8_t ac_lum_bits[16] = {0,2,1,3,3,2,4,3,5,5,4,4,0,0,1,0x7d};
static const uint8_t ac_lum_vals[162] = {
 0x01,0x02,0x03,0x00,0x04,0x11,0x05,0x12,0x21,0x31,0x41,0x06,0x13,0x51,0x61,0x07,0x22,0x71,0x14,0x32,0x81,0x91,0xa1,0x08,
 0x23,0x42,0xb1,0xc1,0x15,0x52,0xd1,0xf0,0x24,0x33,0x62,0x72,0x82,0x09,0x0a,0x16,0x17,0x18,0x19,0x1a,0x25,0x26,0x27,0x28,
 0x29,0x2a,0x34,0x35,0x36,0x37,0x38,0x39,0x3a,0x43,0x44,0x45,0x46,0x47,0x48,0x49,0x4a,0x53,0x54,0x55,0x56,0x57,0x58,0x59,
 0x5a,0x63,0x64,0x65,0x66,0x67,0x68,0x69,0x6a,0x73,0x74,0x75,0x76,0x77,0x78,0x79,0x7a,0x83,0x84,0x85,0x86,0x87,0x88,0x89,
 0x8a,0x92,0x93,0x94,0x95,0x96,0x97,0x98,0x99,0x9a,0xa2,0xa3,0xa4,0xa5,0xa6,0xa7,0xa8,0xa9,0xaa,0xb2,0xb3,0xb4,0xb5,0xb6,
 0xb7,0xb8,0xb9,0xba,0xc2,0xc3,0xc4,0xc5,0xc6,0xc7,0xc8,0xc9,0xca,0xd2,0xd3,0xd4,0xd5,0xd6,0xd7,0xd8,0xd9,0xda,0xe1,0xe2,
 0xe3,0xe4,0xe5,0xe6,0xe7,0xe8,0xe9,0xea,0xf1,0xf2,0xf3,0xf4,0xf5,0xf6,0xf7,0xf8,0xf9,0xfa};
static const uint8_t ac_chr_bits[16] = {0,2,1,2,4,4,3,4,7,5,4,4,0,1,2,0x77};
static const uint8_t ac_chr_vals[162] = {
 0x00,0x01,0x02,0x03,0x11,0x04,0x05,0x21,0x31,0x06,0x12,0x41,0x51,0x07,0x61,0x71,0x13,0x22,0x32,0x81,0x08,0x14,0x42,0x91,
 0xa1,0xb1,0xc1,0x09,0x23,0x33,0x52,0xf0,0x15,0x62,0x72,0xd1,0x0a,0x16,0x24,0x34,0xe1,0x25,0xf1,0x17,0x18,0x19,0x1a,0x26,
 0x27,0x28,0x29,0x2a,0x35,0x36,0x37,0x38,0x39,0x3a,0x43,0x44,0x45,0x46,0x47,0x48,0x49,0x4a,0x53,0x54,0x55,0x56,0x57,0x58,
 0x59,0x5a,0x63,0x64,0x65,0x66,0x67,0x68,0x69,0x6a,0x73,0x74,0x75,0x76,0x77,0x78,0x79,0x7a,0x82,0x83,0x84,0x85,0x86,0x87,
 0x88,0x89,0x8a,0x92,0x93,0x94,0x95,0x96,0x97,0x98,0x99,0x9a,0xa2,0xa3,0xa4,0xa5,0xa6,0xa7,0xa8,0xa9,0xaa,0xb2,0xb3,0xb4,
 0xb5,0xb6,0xb7,0xb8,0xb9,0xba,0xc2,0xc3,0xc4,0xc5,0xc6,0xc7,0xc8,0xc9,0xca,0xd2,0xd3,0xd4,0xd5,0xd6,0xd7,0xd8,0xd9,0xda,
 0xe2,0xe3,0xe4,0xe5,0xe6,0xe7,0xe8,0xe9,0xea,0xf2,0xf3,0xf4,0xf5,0xf6,0xf7,0xf8,0xf9,0xfa};
static const float aan[8] = {1.0f, 1.387039845f, 1.306562965f, 1.175875602f, 1.0f, 0.785694958f, 0.541196100f, 0.275899379f};

typedef struct { uint16_t code[256]; uint8_t len[256]; } Huff;
typedef struct { uint8_t *p; int n, cap, err; uint32_t acc; int bits; } Out;

static void build(Huff *h, const uint8_t *bits, const uint8_t *vals)
{
    int i, j, k = 0, code = 0;
    memset(h, 0, sizeof(*h));
    for (i = 0; i < 16; i++) {
        for (j = 0; j < bits[i]; j++) { h->code[vals[k]] = (uint16_t)code; h->len[vals[k]] = (uint8_t)(i + 1); k++; code++; }
        code <<= 1;
    }
}

static void byte(Out *o, int b) { if (o->n < o->cap) o->p[o->n++] = (uint8_t)b; else o->err = 1; }
static void word(Out *o, int w) { byte(o, w >> 8); byte(o, w & 255); }

static void put(Out *o, uint32_t code, int len)
{
    o->acc = (o->acc << len) | (code & ((1u << len) - 1)); o->bits += len;
    while (o->bits >= 8) {
        int b = (int)((o->acc >> (o->bits - 8)) & 255);
        byte(o, b); if (b == 0xff) byte(o, 0);
        o->bits -= 8;
    }
}

static void flush(Out *o) { if (o->bits) put(o, 0x7f, 8 - o->bits); }

static void fdct(float *d)
{
    int i;
    float *p;
    for (i = 0; i < 2; i++) {
        int k, step = i ? 8 : 1, stride = i ? 1 : 8;
        for (k = 0; k < 8; k++) {
            float t0, t1, t2, t3, t4, t5, t6, t7, t10, t11, t12, t13, z1, z2, z3, z4, z5, z11, z13;
            p = d + k * stride;
            t0 = p[0] + p[7 * step]; t7 = p[0] - p[7 * step]; t1 = p[step] + p[6 * step]; t6 = p[step] - p[6 * step];
            t2 = p[2 * step] + p[5 * step]; t5 = p[2 * step] - p[5 * step]; t3 = p[3 * step] + p[4 * step]; t4 = p[3 * step] - p[4 * step];
            t10 = t0 + t3; t13 = t0 - t3; t11 = t1 + t2; t12 = t1 - t2;
            p[0] = t10 + t11; p[4 * step] = t10 - t11;
            z1 = (t12 + t13) * 0.707106781f; p[2 * step] = t13 + z1; p[6 * step] = t13 - z1;
            t10 = t4 + t5; t11 = t5 + t6; t12 = t6 + t7;
            z5 = (t10 - t12) * 0.382683433f; z2 = 0.541196100f * t10 + z5; z4 = 1.306562965f * t12 + z5; z3 = t11 * 0.707106781f;
            z11 = t7 + z3; z13 = t7 - z3;
            p[5 * step] = z13 + z2; p[3 * step] = z13 - z2; p[step] = z11 + z4; p[7 * step] = z11 - z4;
        }
    }
}

static void bits_of(int v, uint32_t *code, int *len)
{
    int a = v < 0 ? -v : v, n = 0;
    while (a) { n++; a >>= 1; }
    *len = n; *code = (uint32_t)(v < 0 ? v - 1 : v);
}

static int block(Out *o, float *d, const float *div, int dc, const Huff *hdc, const Huff *hac)
{
    int q[64], i, run = 0, last = 0, diff, len;
    uint32_t code;
    fdct(d);
    for (i = 0; i < 64; i++) {
        float v = d[zz[i]] * div[zz[i]];
        q[i] = (int)(v < 0 ? v - 0.5f : v + 0.5f);
    }
    diff = q[0] - dc;
    bits_of(diff, &code, &len);
    put(o, hdc->code[len], hdc->len[len]);
    if (len) put(o, code, len);
    for (i = 63; i > 0 && !q[i]; i--);
    last = i;
    for (i = 1; i <= last; i++) {
        if (!q[i]) { run++; continue; }
        while (run > 15) { put(o, hac->code[0xf0], hac->len[0xf0]); run -= 16; }
        bits_of(q[i], &code, &len);
        put(o, hac->code[(run << 4) | len], hac->len[(run << 4) | len]);
        put(o, code, len);
        run = 0;
    }
    if (last < 63) put(o, hac->code[0], hac->len[0]);
    return q[0];
}

static void dht(Out *o, int cls, const uint8_t *bits, const uint8_t *vals, int nvals)
{
    int i;
    word(o, 0xffc4); word(o, 3 + 16 + nvals); byte(o, cls);
    for (i = 0; i < 16; i++) byte(o, bits[i]);
    for (i = 0; i < nvals; i++) byte(o, vals[i]);
}

int cam_jpeg_yuyv(const uint8_t *yuyv, int w, int h, int quality, uint8_t *out, int cap)
{
    static Huff hdl, hdc, hal, hac;
    static int built;
    float dl[64], dc[64];
    uint8_t ql[64], qc[64];
    Out o;
    int i, x, y, scale, py = 0, pcb = 0, pcr = 0;
    if (!yuyv || !out || w <= 0 || h <= 0 || (w & 15) || (h & 7) || w > 65535 || h > 65535) return -1;
    if (!built) { build(&hdl, dc_lum_bits, dc_vals); build(&hdc, dc_chr_bits, dc_vals); build(&hal, ac_lum_bits, ac_lum_vals);
                  build(&hac, ac_chr_bits, ac_chr_vals); built = 1; }
    if (quality < 1) quality = 1;
    if (quality > 100) quality = 100;
    scale = quality < 50 ? 5000 / quality : 200 - quality * 2;
    for (i = 0; i < 64; i++) {
        int a = (q_lum[i] * scale + 50) / 100, b = (q_chr[i] * scale + 50) / 100;
        ql[i] = (uint8_t)(a < 1 ? 1 : a > 255 ? 255 : a); qc[i] = (uint8_t)(b < 1 ? 1 : b > 255 ? 255 : b);
    }
    for (y = 0; y < 8; y++)
        for (x = 0; x < 8; x++) {
            dl[y * 8 + x] = 1.0f / (ql[y * 8 + x] * aan[y] * aan[x] * 8.0f);
            dc[y * 8 + x] = 1.0f / (qc[y * 8 + x] * aan[y] * aan[x] * 8.0f);
        }
    memset(&o, 0, sizeof(o)); o.p = out; o.cap = cap;
    word(&o, 0xffd8);
    word(&o, 0xffe0); word(&o, 16); byte(&o, 'J'); byte(&o, 'F'); byte(&o, 'I'); byte(&o, 'F'); byte(&o, 0);
    word(&o, 0x0101); byte(&o, 0); word(&o, 1); word(&o, 1); byte(&o, 0); byte(&o, 0);
    word(&o, 0xffdb); word(&o, 132);
    byte(&o, 0); for (i = 0; i < 64; i++) byte(&o, ql[zz[i]]);
    byte(&o, 1); for (i = 0; i < 64; i++) byte(&o, qc[zz[i]]);
    word(&o, 0xffc0); word(&o, 17); byte(&o, 8); word(&o, h); word(&o, w); byte(&o, 3);
    byte(&o, 1); byte(&o, 0x21); byte(&o, 0);
    byte(&o, 2); byte(&o, 0x11); byte(&o, 1);
    byte(&o, 3); byte(&o, 0x11); byte(&o, 1);
    dht(&o, 0x00, dc_lum_bits, dc_vals, 12); dht(&o, 0x10, ac_lum_bits, ac_lum_vals, 162);
    dht(&o, 0x01, dc_chr_bits, dc_vals, 12); dht(&o, 0x11, ac_chr_bits, ac_chr_vals, 162);
    word(&o, 0xffda); word(&o, 12); byte(&o, 3);
    byte(&o, 1); byte(&o, 0x00); byte(&o, 2); byte(&o, 0x11); byte(&o, 3); byte(&o, 0x11);
    byte(&o, 0); byte(&o, 63); byte(&o, 0);
    for (y = 0; y < h; y += 8)
        for (x = 0; x < w; x += 16) {
            float b0[64], b1[64], cb[64], cr[64];
            int r, c;
            for (r = 0; r < 8; r++) {
                const uint8_t *row = yuyv + ((y + r) * w + x) * 2;
                for (c = 0; c < 8; c++) {
                    b0[r * 8 + c] = row[c * 2] - 128.0f;
                    b1[r * 8 + c] = row[16 + c * 2] - 128.0f;
                    cb[r * 8 + c] = row[c * 4 + 1] - 128.0f;
                    cr[r * 8 + c] = row[c * 4 + 3] - 128.0f;
                }
            }
            py = block(&o, b0, dl, py, &hdl, &hal);
            py = block(&o, b1, dl, py, &hdl, &hal);
            pcb = block(&o, cb, dc, pcb, &hdc, &hac);
            pcr = block(&o, cr, dc, pcr, &hdc, &hac);
            if (o.err) return -1;
        }
    flush(&o);
    word(&o, 0xffd9);
    return o.err ? -1 : o.n;
}
