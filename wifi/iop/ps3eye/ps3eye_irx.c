/* PS3 Eye (OV534 bridge + OV772x sensor, USB 1415:2000) IOP proxy for Wifi.elf.
   14.11.2026, ismail #3805/#3811/#3815.

   0.4.40: thin and cheap. No frame buffer and no capture thread: the EE asks
   for one bulk payload per RPC (PS3E_RPC_BULK) and assembles frames itself.
   IOP memory: one 2 KB payload buffer plus small stacks. The EE loads this
   module only from its main thread and only when the camera page is used.

   Register sequences: Linux drivers/media/usb/gspca/ov534.c (GPL-2.0+). */
#include <types.h>
#include <irx.h>
#include <loadcore.h>
#include <stdio.h>
#include <sysclib.h>
#include <sysmem.h>
#include <thbase.h>
#include <thsemap.h>
#include <sifcmd.h>
#include <sifrpc.h>
#include <usbd.h>
#include <usbd_macro.h>
#include "ps3eye_rpc.h"

IRX_ID("PS3 Eye proxy", 1, 2);

#define EYE_VID 0x1415
#define EYE_PID 0x2000
#define IDLE_STOP_MS 10000
#define DEFAULT_DIVIDER 0x3f        /* measured 14.11.2026: 0x1f overruns the shared USB 1.1 port */
#define AUD_IF 2                    /* microphone: USB audio streaming interface (ChatGPT #3959) */
#define AUD_ALT 1
#define AUD_EP 0x84
#define AUD_PKT 256                 /* 0.4.62: the descriptor says 40 bytes, but the camera sent more
                                       (every packet came back CC=8 data overrun, ChatGPT #3973).
                                       The pipe is opened with 256 and the real size is measured. */
#define AUD_RING 8192               /* 0.4.74: 512 ms of 16 kHz mu-law (P-012 limit raised to 8 KB: 1.27 MB IOP free, measured) */
#define AUD_IDLE_MS 5000            /* EE stopped reading: close the stream */
#define AUD_GAIN 8                  /* the built-in microphones are quiet; 8 since 0.4.87 (hum removed) */

static const u8 bridge_init[][2] = {
 {0x88,0xf8},{0x89,0xff},{0x76,0x03},{0x92,0x01},{0x93,0x18},{0x94,0x10},{0x95,0x10},{0xe2,0x00},{0xe7,0x3e},
 {0x96,0x00},{0x97,0x20},{0x97,0x20},{0x97,0x20},{0x97,0x0a},{0x97,0x3f},{0x97,0x4a},{0x97,0x20},{0x97,0x15},{0x97,0x0b},
 {0x8e,0x40},{0x1f,0x81},{0x34,0x05},{0xe3,0x04},{0x89,0x00},{0x76,0x00},{0xe7,0x2e},{0x31,0xf9},{0x25,0x42},{0x21,0xf0},
 {0x1c,0x0a},{0x1d,0x08},{0x1d,0x0e}};
static const u8 sensor_init[][2] = {
 {0x12,0x80},{0x11,0x01},{0x11,0x01},{0x11,0x01},{0x11,0x01},{0x11,0x01},{0x11,0x01},{0x11,0x01},{0x11,0x01},{0x11,0x01},{0x11,0x01},
 {0x3d,0x03},{0x17,0x26},{0x18,0xa0},{0x19,0x07},{0x1a,0xf0},{0x32,0x00},{0x29,0xa0},{0x2c,0xf0},{0x65,0x20},{0x11,0x01},{0x42,0x7f},
 {0x63,0xaa},{0x64,0xff},{0x66,0x00},{0x13,0xf0},{0x0d,0x41},{0x0f,0xc5},{0x14,0x11},
 {0x22,0x7f},{0x23,0x03},{0x24,0x40},{0x25,0x30},{0x26,0xa1},{0x2a,0x00},{0x2b,0x00},{0x6b,0xaa},{0x13,0xff},
 {0x90,0x05},{0x91,0x01},{0x92,0x03},{0x93,0x00},{0x94,0x60},{0x95,0x3c},{0x96,0x24},{0x97,0x1e},{0x98,0x62},{0x99,0x80},
 {0x9a,0x1e},{0x9b,0x08},{0x9c,0x20},{0x9e,0x81},
 {0xa6,0x07},{0x7e,0x0c},{0x7f,0x16},{0x80,0x2a},{0x81,0x4e},{0x82,0x61},{0x83,0x6f},{0x84,0x7b},{0x85,0x86},{0x86,0x8e},
 {0x87,0x97},{0x88,0xa4},{0x89,0xaf},{0x8a,0xc5},{0x8b,0xd7},{0x8c,0xe8},{0x8d,0x20},
 {0x2b,0x00},{0x22,0x7f},{0x23,0x03},{0x11,0x01},{0x64,0xff},{0x0d,0x41},
 {0x14,0x41},{0x0e,0xcd},{0xac,0xbf},{0x8e,0x00}};
static const u8 bridge_start_qvga[][2] = {
 {0x88,0x00},{0x1c,0x00},{0x1d,0x40},{0x1d,0x02},{0x1d,0x00},{0x1d,0x01},{0x1d,0x4b},{0x1d,0x00},
 {0x8d,0x1c},{0x8e,0x80},{0xc0,0x28},{0xc1,0x1e},{0xc2,0x0c},{0xc3,0x69}};
static const u8 sensor_start_qvga[][2] = {
 {0x12,0x40},{0x17,0x3f},{0x18,0x50},{0x19,0x03},{0x1a,0x78},{0x29,0x50},{0x2c,0x78},{0x65,0x2f},{0x67,0x00}};

static Ps3EyeStatus st;
static int ctrl_ep = -1, bulk_ep = -1, done_sema, usb_lock, initialised;
static volatile int xfer_res, xfer_len, xfer_gen;
static volatile unsigned last_request_ms;
static u8 cbuf[64] __attribute__((aligned(64)));
static Ps3EyeBulk bulk __attribute__((aligned(64)));
static Ps3EyeStatus out_st __attribute__((aligned(64)));
/* microphone: two multi-isochronous requests (8 frames each) are kept queued;
   the usbd callback thread converts and re-queues them. */
static UsbEndpointDescriptor *aud_desc, aud_desc_big;
static int aud_ep = -1, aud_error, aud_x1, aud_y1;
static volatile int aud_on, aud_gen, aud_packets, aud_bad, aud_dropped, aud_cbs, aud_last, aud_streak;
static volatile unsigned aud_head, aud_tail, last_audio_ms;
static u8 aud_buf[2][8 * AUD_PKT] __attribute__((aligned(64)));
static sceUsbdMultiIsochronousRequest aud_req[2];
static u8 aud_ring[AUD_RING];
static Ps3EyeAudio aud_out __attribute__((aligned(64)));
/* 0.4.83 (ismail #4084 noisy, too fast): raw microphone packets before any
   processing, so the real channel layout can be measured on the PC. */
#define AUD_RAW 1024
static u8 aud_raw[AUD_RAW];static volatile int aud_raw_len,aud_raw_want;

static unsigned now_ms(void)
{
    iop_sys_clock_t c;
    u32 s, us;
    GetSystemTime(&c);
    SysClock2USec(&c, &s, &us);
    return s * 1000 + us / 1000;
}

static void done_cb(int result, int count, void *arg)
{
    if ((int)arg != xfer_gen) return;
    xfer_res = result; xfer_len = count;
    SignalSema(done_sema);
}

static int wait_done(int ms)
{
    while (ms > 0) {
        if (PollSema(done_sema) == 0) return xfer_res;
        DelayThread(1000); ms--;
    }
    xfer_gen++;
    st.timeouts++;
    return -100;
}

static int next_transfer(void)
{
    PollSema(done_sema);
    return ++xfer_gen;
}

static int reg_w(int reg, int val)
{
    int r;
    if (st.usb_error || ctrl_ep < 0) return -1;
    cbuf[0] = (u8)val;
    r = sceUsbdControlTransfer(ctrl_ep, 0x40, 0x01, 0, reg, 1, cbuf, done_cb, (void *)next_transfer());
    if (r == USB_RC_OK) r = wait_done(500);
    if (r != USB_RC_OK) { st.usb_error = r; st.fail_reg = reg; }
    return r;
}

static int reg_r(int reg)
{
    int r;
    if (st.usb_error || ctrl_ep < 0) return 0;
    cbuf[0] = 0;
    r = sceUsbdControlTransfer(ctrl_ep, 0xc0, 0x01, 0, reg, 1, cbuf, done_cb, (void *)next_transfer());
    if (r == USB_RC_OK) r = wait_done(500);
    if (r != USB_RC_OK) { st.usb_error = r; st.fail_reg = 0x100 | reg; return 0; }
    return cbuf[0];
}

static int sccb_ok(void)
{
    int i, d;
    for (i = 0; i < 5; i++) {
        DelayThread(10000);
        d = reg_r(0xf6);
        if (d == 0x00) return 1;
        if (d == 0x04) return 0;
    }
    return 0;
}

static void sccb_w(int reg, int val)
{
    reg_w(0xf2, reg); reg_w(0xf3, val); reg_w(0xf5, 0x37);
    if (!sccb_ok()) st.sccb_fail++;
}

static int sccb_r(int reg)
{
    reg_w(0xf2, reg); reg_w(0xf5, 0x33);
    if (!sccb_ok()) st.sccb_fail++;
    reg_w(0xf5, 0xf9);
    if (!sccb_ok()) st.sccb_fail++;
    return reg_r(0xf4);
}

static void set_led(int on)
{
    reg_w(0x21, reg_r(0x21) | 0x80);
    reg_w(0x23, on ? (reg_r(0x23) | 0x80) : (reg_r(0x23) & 0x7f));
    if (!on) reg_w(0x21, reg_r(0x21) & 0x7f);
}

#define BRIDGE(t) do { unsigned i_; for (i_ = 0; i_ < sizeof(t) / 2; i_++) reg_w(t[i_][0], t[i_][1]); } while (0)
#define SENSOR(t) do { unsigned i_; for (i_ = 0; i_ < sizeof(t) / 2; i_++) sccb_w(t[i_][0], t[i_][1]); } while (0)

static void camera_init(void)
{
    st.state = PS3E_STATE_INIT;
    reg_w(0xe7, 0x3a); reg_w(0xe0, 0x08); DelayThread(100000);
    reg_w(0xf1, 0x42);
    sccb_w(0x12, 0x80); DelayThread(15000);
    sccb_r(0x0a); st.sensor_id = sccb_r(0x0a) << 8;
    sccb_r(0x0b); st.sensor_id |= sccb_r(0x0b);
    BRIDGE(bridge_init); SENSOR(sensor_init);
    reg_w(0xe0, 0x09);
    BRIDGE(bridge_start_qvga); SENSOR(sensor_start_qvga);
    sccb_w(0x0d, 0x41); reg_w(0xe5, 0x04);
    initialised = !st.usb_error;
    st.state = initialised ? PS3E_STATE_IDLE : PS3E_STATE_FAILED;
}

static void stream_off(void)
{
    if (!st.streaming) return;
    reg_w(0xe0, 0x09);
    set_led(0);
    st.streaming = 0;
    if (st.state == PS3E_STATE_STREAMING) st.state = PS3E_STATE_IDLE;
}

static void do_start(void)
{
    if (ctrl_ep < 0 || bulk_ep < 0 || !st.configured) return;
    if (st.streaming) stream_off();               /* restart cleanly (new divider, flushed FIFO) */
    st.usb_error = 0;
    if (!initialised) camera_init();
    if (!initialised) return;
    sccb_w(0x11, st.divider);
    set_led(1);
    reg_w(0xe0, 0x00);
    st.streaming = !st.usb_error;
    if (st.streaming) { st.state = PS3E_STATE_STREAMING; st.starts++; }
}

static void do_bulk(int len)
{
    int r;
    bulk.len = 0; bulk.result = -1;
    if (!st.streaming || bulk_ep < 0) return;
    if (len < 64 || len > PS3E_PAYLOAD || (len & 63)) len = PS3E_PAYLOAD;
    r = sceUsbdBulkTransfer(bulk_ep, bulk.data, len, done_cb, (void *)next_transfer());
    if (r == USB_RC_OK) r = wait_done(1000);
    bulk.result = r;
    if (r == USB_RC_OK) { bulk.len = xfer_len; st.bulk_reads++; }
    else { st.usb_error = r; st.fail_reg = 0x200; }
}

/* G.711 mu-law. */
static u8 lin2ulaw(int s)
{
    int sign = 0, e = 7, m;
    if (s < 0) { s = -s; sign = 0x80; }
    if (s > 32635) s = 32635;
    s += 132;
    for (m = 0x4000; !(s & m) && e > 0; m >>= 1) e--;
    return (u8)~(sign | (e << 4) | ((s >> (e + 3)) & 0x0f));
}

static void aud_submit(int k);

/* 0.4.84: one 16 kHz output sample: DC blocker (0.4.74), gain, soft limit, mu-law. */
static int aud_layout = 4, aud_pair, aud_have_pair, aud_prev;
static int aud_ac_if = -1, aud_fu_id;   /* 0.4.89: AudioControl interface and Feature Unit id */
/* 0.4.87 (physical 0.4.86 recordings, ChatGPT #4113): the loudest part was 50 Hz
   mains hum (17 dB above the speech band). Two one-pole high-pass stages at ~154 Hz
   (241/256) take it down 20 dB and leave 300-3000 Hz unchanged (measured on the
   recording); the freed headroom allows twice the gain. */
static int aud_x2, aud_y2;
static void aud_emit(int v)
{
    int y = v - aud_x1 + ((aud_y1 * 241) >> 8);
    aud_x1 = v; aud_y1 = y;
    v = y - aud_x2 + ((aud_y2 * 241) >> 8);
    aud_x2 = y; aud_y2 = v;
    v = v * AUD_GAIN;
    if (v > 16384) v = 16384 + ((v - 16384) >> 2); else if (v < -16384) v = -16384 + ((v + 16384) >> 2);
    aud_ring[aud_head % AUD_RING] = lin2ulaw(v); aud_head++;
}

/* usbd callback thread. Packet i holds Packets[i].bLength bytes at i*AUD_PKT. */
static void aud_cb(int result, sceUsbdMultiIsochronousRequest *req, void *arg)
{
    int k = (int)arg & 1, i, j, good = 0;
    if (((int)arg >> 1) != aud_gen || !aud_on) return;          /* stopped or restarted */
    aud_cbs++;
    for (i = 0; i < (int)req->bNumPackets && i < 8; i++) {
        const u8 *b = aud_buf[k] + i * AUD_PKT;
        int len = req->Packets[i].bLength, cc = req->Packets[i].PSW;
        aud_last = (cc << 16) | len | ((result & 0xff) << 24);
        if ((cc != 0 && cc != 9) || len > AUD_PKT) { aud_bad++; continue; }   /* 9 = short packet, normal */
        /* Empty short packets are valid USB completions, but contain no sound.
           Counting them as progress hid a stalled microphone indefinitely. */
        if (!len) continue;
        aud_packets++; good++;
        if (aud_raw_want && len > 0) { int n2 = AUD_RAW - aud_raw_len; if (n2 > len) n2 = len; memcpy(aud_raw + aud_raw_len, b, n2); aud_raw_len += n2; if (aud_raw_len >= AUD_RAW) aud_raw_want = 0; }
        /* 0.4.84 (ismail #4084 noisy/fast; raw capture ChatGPT #4108): the 64 bytes
           of a 1 ms packet are interleaved 16-bit channels. The raw data matches 4
           microphones x 8 frames (same channel every 4th sample, two mic pairs with
           different DC). The old size guess read it as 2 channels at 16 kHz and
           alternated between two microphone pairs every sample (8 kHz hiss).
           aud_layout (POST /camera/audio?layout=1|2|4 for listening tests):
             4 = 4 ch x 8 kHz -> mean of 4, linear x2 to 16 kHz (default)
             2 = 2 ch x 16 kHz -> mean of 2 (0.4.74-0.4.83 behaviour)
             1 = mono 32 kHz   -> mean of each pair to 16 kHz */
        {
            int ch = aud_layout, c;
            for (j = 0; j + 2 * ch <= len; j += 2 * ch) {
                int v = 0;
                for (c = 0; c < ch; c++) v += (short)(b[j + 2 * c] | (b[j + 2 * c + 1] << 8));
                v /= ch;
                if (ch == 1) { if (!aud_have_pair) { aud_pair = v; aud_have_pair = 1; continue; } v = (aud_pair + v) / 2; aud_have_pair = 0; aud_emit(v); }
                else if (ch == 4) { aud_emit((aud_prev + v) / 2); aud_emit(v); aud_prev = v; }
                else aud_emit(v);
            }
        }
    }
    /* 0.4.61: requests that keep coming back without data must not loop in the
       usbd callback thread (it also completes the camera's own transfers). */
    if (good) aud_streak = 0;
    else if (++aud_streak >= 256) { aud_on = 0; aud_error = -3; return; }
    aud_submit(k);
}

static void aud_submit(int k)
{
    int i, r;
    memset(&aud_req[k], 0, sizeof(aud_req[k]));
    aud_req[k].bBufStart = aud_buf[k];
    aud_req[k].bRelStartFrame = 0;                               /* right after the queued frames */
    aud_req[k].bNumPackets = 8;
    for (i = 0; i < 8; i++) aud_req[k].Packets[i].bLength = AUD_PKT;
    r = sceUsbdMultiIsochronousTransfer(aud_ep, &aud_req[k], aud_cb, (void *)((aud_gen << 1) | k));
    if (r != USB_RC_OK) { aud_error = r; aud_on = 0; }
}

/* RPC thread with usb_lock held. */
static void aud_stop(void)
{
    int r;
    if (!aud_on && aud_ep < 0) return;
    aud_on = 0; aud_gen++;
    if (aud_ep >= 0) { sceUsbdClosePipe(aud_ep); aud_ep = -1; }
    if (ctrl_ep >= 0) {
        r = sceUsbdSetInterface(ctrl_ep, AUD_IF, 0, done_cb, (void *)next_transfer());
        if (r == USB_RC_OK) wait_done(500);
    }
}

static void aud_start(void)
{
    int r;
    if (aud_on) return;
    if (aud_ep >= 0) aud_stop();                                 /* left open by a no-data stop */
    if (ctrl_ep < 0 || !st.configured || !aud_desc) { aud_error = -1; return; }
    aud_error = 0;
    r = sceUsbdSetInterface(ctrl_ep, AUD_IF, AUD_ALT, done_cb, (void *)next_transfer());
    if (r == USB_RC_OK) r = wait_done(500);
    if (r != USB_RC_OK) { aud_error = r; return; }
    /* No SET_CUR (0.4.61). 0.4.90: sending it again in 0.4.89 was never answered by
       the camera (USB timeout) and left its control pipe stuck: register writes and
       the video failed until restart. Never send class requests the camera does not
       advertise. st.aud_setrate stays 0 (not sent). */
    memcpy(&aud_desc_big, aud_desc, sizeof(aud_desc_big));
    aud_desc_big.wMaxPacketSizeLB = AUD_PKT & 0xff; aud_desc_big.wMaxPacketSizeHB = AUD_PKT >> 8;
    aud_ep = sceUsbdOpenPipe(st.dev_id, &aud_desc_big);
    if (aud_ep < 0) { aud_error = -2; aud_stop(); return; }
    aud_gen++; aud_head = aud_tail = 0; aud_x1 = aud_y1 = aud_x2 = aud_y2 = 0; aud_have_pair = aud_prev = 0; aud_streak = 0; aud_on = 1;
    aud_submit(0);
    if (aud_on) aud_submit(1);
    if (!aud_on) aud_stop();
}

static void aud_read(void)
{
    unsigned avail, n, i, t;
    aud_out.len = 0;
    avail = aud_head - aud_tail;
    if (avail > AUD_RING) { aud_dropped += avail - AUD_RING; aud_tail = aud_head - AUD_RING; avail = AUD_RING; }
    n = avail > PS3E_AUDIO_MAX ? PS3E_AUDIO_MAX : avail;
    for (i = 0, t = aud_tail; i < n; i++, t++) aud_out.data[i] = aud_ring[t % AUD_RING];
    aud_tail = t; aud_out.len = n;
}

static void *aud_rpc(int cmd)
{
    last_audio_ms = now_ms();
    if (cmd >= 0x100) { int l = cmd & 7; if (l == 1 || l == 2 || l == 4) { aud_layout = l; aud_have_pair = 0; } cmd = 2; }
    WaitSema(usb_lock);
    if (cmd == 1) aud_start();
    else if (cmd == 0 || (!aud_on && aud_ep >= 0)) aud_stop();
    SignalSema(usb_lock);
    if (cmd == 2 && aud_on) aud_read();
    else if (cmd == 3) {   /* raw capture: arm, then return it once full */
        aud_out.len = 0;
        if (aud_raw_len >= AUD_RAW) { memcpy(aud_out.data, aud_raw, AUD_RAW); aud_out.len = AUD_RAW; aud_raw_len = 0; }
        else if (!aud_raw_want) { aud_raw_len = 0; aud_raw_want = 1; }
    } else aud_out.len = 0;
    aud_out.on = aud_on; aud_out.error = aud_error; aud_out.dropped = aud_dropped;
    aud_out.packets = aud_packets; aud_out.bad_packets = aud_bad; aud_out.callbacks = aud_cbs; aud_out.last = aud_last; aud_out.layout = aud_layout; aud_out.setrate = st.aud_setrate; aud_out.unmute = st.aud_unmute;
    return &aud_out;
}

static void idle_thread(void *unused)
{
    (void)unused;
    for (;;) {
        DelayThread(500000);
        /* stop the camera when the EE stopped asking; done here only while no RPC
           runs: the RPC thread has higher priority and finishes its transfer first */
        if (st.streaming && now_ms() - last_request_ms > IDLE_STOP_MS) { WaitSema(usb_lock); stream_off(); SignalSema(usb_lock); }
        if ((aud_on || aud_ep >= 0) && now_ms() - last_audio_ms > AUD_IDLE_MS) { WaitSema(usb_lock); aud_stop(); SignalSema(usb_lock); }
    }
}

static void config_cb(int result, int count, void *arg)
{
    (void)count;
    if ((unsigned)arg != st.attach_generation || st.dev_id < 0) return;
    st.config_result = result;
    if (result == USB_RC_OK) { st.configured = 1; st.state = PS3E_STATE_CONNECTED; }
    else st.state = PS3E_STATE_FAILED;
}

static int eye_probe(int dev_id)
{
    UsbDeviceDescriptor *d = sceUsbdScanStaticDescriptor(dev_id, NULL, USB_DT_DEVICE);
    return d && d->idVendor == EYE_VID && d->idProduct == EYE_PID && ctrl_ep < 0;
}

static int eye_connect(int dev_id)
{
    UsbDeviceDescriptor *d = sceUsbdScanStaticDescriptor(dev_id, NULL, USB_DT_DEVICE);
    UsbConfigDescriptor *c;
    UsbEndpointDescriptor *e = NULL;
    void *p;
    if (!d) return 1;
    c = sceUsbdScanStaticDescriptor(dev_id, d, USB_DT_CONFIG);
    if (!c) return 1;
    p = c; aud_desc = NULL; aud_on = 0; aud_ep = -1; aud_gen++;
    /* 0.4.83: USB Audio class FORMAT_TYPE (CS_INTERFACE 0x24, subtype 2) of the
       microphone interface AUD_IF / alternate AUD_ALT. */
    {
        const u8 *q = (const u8 *)c, *end = q + (q[2] | (q[3] << 8));
        int in_aud = 0, in_ac = 0;
        aud_ac_if = -1; aud_fu_id = 0;
        st.aud_channels = st.aud_subframe = st.aud_bits = st.aud_rate = st.aud_maxpkt = 0;
        while (q + 2 <= end && q[0] >= 2 && q + q[0] <= end) {
            if (q[1] == 4 && q[0] >= 7) { in_aud = q[2] == AUD_IF && q[3] == AUD_ALT; in_ac = q[5] == 1 && q[6] == 1; if (in_ac) aud_ac_if = q[2]; }
            else if (in_ac && q[1] == 0x24 && q[0] >= 4 && q[2] == 6 && !aud_fu_id) aud_fu_id = q[3];   /* Feature Unit */
            else if (in_aud && q[1] == 0x24 && q[0] >= 8 && q[2] == 2 && q[3] == 1) {
                st.aud_channels = q[4]; st.aud_subframe = q[5]; st.aud_bits = q[6];
                if (q[7] >= 1 && q[0] >= 11) st.aud_rate = q[8] | (q[9] << 8) | (q[10] << 16);
            } else if (in_aud && q[1] == 5 && q[0] >= 7 && q[2] == AUD_EP) st.aud_maxpkt = q[4] | (q[5] << 8);
            q += q[0];
        }
    }
    while ((p = sceUsbdScanStaticDescriptor(dev_id, p, USB_DT_ENDPOINT)) != NULL) {
        UsbEndpointDescriptor *x = p;
        if (x->bEndpointAddress == 0x81 && (x->bmAttributes & 3) == 2) e = x;
        if (x->bEndpointAddress == AUD_EP && (x->bmAttributes & 3) == 1) aud_desc = x;
    }
    st.attach_generation++;
    st.dev_id = dev_id; st.configured = 0; st.usb_error = 0;
    st.fail_reg = 0; st.sensor_id = 0; initialised = 0; st.streaming = 0;
    ctrl_ep = sceUsbdOpenPipe(dev_id, NULL);
    bulk_ep = e ? sceUsbdOpenPipe(dev_id, e) : -1;
    if (ctrl_ep < 0 || bulk_ep < 0) { st.state = PS3E_STATE_FAILED; return 0; }
    sceUsbdSetPrivateData(dev_id, &st);
    st.config_result = sceUsbdSetConfiguration(ctrl_ep, c->bConfigurationValue, config_cb,
                                              (void *)st.attach_generation);
    if (st.config_result != USB_RC_OK) st.state = PS3E_STATE_FAILED;
    return 0;
}

static int eye_disconnect(int dev_id)
{
    if (dev_id != st.dev_id) return 0;
    ctrl_ep = bulk_ep = -1; st.configured = 0; st.dev_id = -1; st.streaming = 0; initialised = 0;
    aud_on = 0; aud_ep = -1; aud_gen++; aud_desc = NULL;        /* the device took its pipes with it */
    xfer_gen++;
    xfer_res = USB_RC_BADDEV; xfer_len = 0;
    SignalSema(done_sema);
    st.state = PS3E_STATE_NO_DEVICE;
    return 0;
}

static sceUsbdLddOps eye_driver = {NULL, NULL, "ps3eye", eye_probe, eye_connect, eye_disconnect, 0, 0, 0, 0, 0, NULL};

/* All USB work runs here, in the single RPC thread: no concurrent transfers. */
static void *rpc_handler(int fno, void *buf, int size)
{
    (void)size;
    if (fno != PS3E_RPC_AUDIO) last_request_ms = now_ms();
    if (fno == PS3E_RPC_AUDIO) return aud_rpc(*(int *)buf);
    if (fno == PS3E_RPC_BULK) { WaitSema(usb_lock); do_bulk(*(int *)buf); SignalSema(usb_lock); return &bulk; }
    if (fno == PS3E_RPC_START) { WaitSema(usb_lock); do_start(); SignalSema(usb_lock); }
    else if (fno == PS3E_RPC_STOP) { WaitSema(usb_lock); stream_off(); SignalSema(usb_lock); }
    else if (fno == PS3E_RPC_CONFIG) { int d = *(int *)buf; if (d >= 1 && d <= 63) st.divider = d; }
    st.iop_free_kb = QueryTotalFreeMemSize() >> 10; st.iop_largest_kb = QueryMaxFreeMemSize() >> 10;
    memcpy(&out_st, &st, sizeof(st));
    return &out_st;
}

static SifRpcDataQueue_t rpc_queue;
static SifRpcServerData_t rpc_server;
static u8 rpc_rx[64] __attribute__((aligned(64)));

static void rpc_thread(void *unused)
{
    (void)unused;
    sceSifInitRpc(0);
    sceSifSetRpcQueue(&rpc_queue, GetThreadId());
    sceSifRegisterRpc(&rpc_server, PS3E_RPC_ID, (SifRpcFunc_t)rpc_handler, rpc_rx, NULL, NULL, &rpc_queue);
    sceSifRpcLoop(&rpc_queue);
}

int _start(int argc, char *argv[])
{
    iop_thread_t t;
    iop_sema_t s;
    (void)argc; (void)argv;
    memset(&st, 0, sizeof(st));
    st.magic = PS3E_MAGIC; st.dev_id = -1; st.divider = DEFAULT_DIVIDER; st.state = PS3E_STATE_NO_DEVICE;
    s.attr = 0; s.option = 0; s.initial = 0; s.max = 1;
    done_sema = CreateSema(&s);
    s.initial = 1; usb_lock = CreateSema(&s);
    t.attr = TH_C; t.option = 0;
    t.thread = rpc_thread; t.priority = 42; t.stacksize = 0x1000;
    StartThread(CreateThread(&t), NULL);
    t.thread = idle_thread; t.priority = 71; t.stacksize = 0x800;
    StartThread(CreateThread(&t), NULL);
    st.register_result = sceUsbdRegisterLdd(&eye_driver);
    st.iop_free_kb = QueryTotalFreeMemSize() >> 10; st.iop_largest_kb = QueryMaxFreeMemSize() >> 10;
    printf("PS3EYE: proxy loaded, register %d, IOP free %d KB\n", st.register_result, st.iop_free_kb);
    return st.register_result == USB_RC_OK ? MODULE_RESIDENT_END : MODULE_NO_RESIDENT_END;
}
