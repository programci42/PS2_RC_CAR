/* Host test of the real IOP relay driver with a simulated "USBRelayN" V-USB
   HID board (16C0:05DF, Windows usb_relay_device.dll protocol).
   gcc -std=gnu99 -Iinclude -Itests tests/relay_dct.c */
#define SEDA_DRIVER_HOST_TEST
#define _start relay_module_start
#include "../iop/relay/seda_relay_irx.c"
#include <assert.h>

static UsbDeviceDescriptor dev = {0x16c0, 0x05df, 2};
/* config 9 + interface 9 (HID, 1 endpoint) + HID 9 + interrupt IN endpoint 7 */
static unsigned char config[] = {9,2,34,0,1,1,0,128,50, 9,4,0,0,1,3,0,0,0, 9,0x21,0x01,0x01,0,1,0x22,22,0,
                                 7,5,0x81,3,8,0,20};
static const char *product = "USBRelay8";
static int attached = 1, stuck, fail_get, set_reports, get_reports, string_reads, last_reset_vid, last_reset_pid;
static unsigned state;

static void *sceUsbdScanStaticDescriptor(int id, void *p, int type)
{
    (void)p;
    if (!attached || id != 1) return 0;
    return type == 1 ? (void *)&dev : config;
}
static int sceUsbdOpenPipe(int id, void *p) { (void)p; return id; }
static int sceUsbdClosePipe(int id) { (void)id; return 0; }
static int sceUsbdRegisterLdd(sceUsbdLddOps *d) { if (attached && d->probe(1)) d->connect(1); return 0; }
static int sceUsbdUnregisterLdd(sceUsbdLddOps *d) { (void)d; return 0; }
static int sceUsbdResetMatchedDevice(int id, unsigned vid, unsigned pid)
{
    (void)id; last_reset_vid = vid; last_reset_pid = pid; seda_disconnect(id); return 0;
}
static int sceUsbdInterruptTransfer(int ep, void *p, int n, void (*cb)(int, int, void *), void *a)
{
    (void)ep; (void)p; (void)n; (void)cb; (void)a;
    assert(!"USBRelay board has no interrupt OUT; driver must not use it");
    return -1;
}
static int sceUsbdControlTransfer(int ep, int type, int req, int value, int index, int n, void *p,
                                  void (*cb)(int, int, void *), void *a)
{
    u8 *b = p;
    int len = n, i;
    (void)ep; (void)index;
    if (req == 9 && n == 0) { cb(0, 0, a); return 0; }                 /* SET_CONFIGURATION */
    if (req == USB_REQ_GET_DESCRIPTOR) {
        assert(type == USB_DIR_IN && (value >> 8) == USB_DT_STRING && (value & 255) == 2);
        string_reads++;
        len = 2 + 2 * (int)strlen(product);
        b[0] = (u8)len; b[1] = USB_DT_STRING;
        for (i = 0; product[i]; i++) { b[2 + 2 * i] = (u8)product[i]; b[3 + 2 * i] = 0; }
        cb(0, len < n ? len : n, a); return 0;
    }
    assert(type & USB_TYPE_CLASS);
    assert((value >> 8) == 3 && n == 8);                               /* feature report, 8 bytes */
    if (req == USB_REQ_GET_REPORT) {
        get_reports++;
        if (fail_get) { cb(-5, 0, a); return 0; }
        memcpy(b, "AFED5", 5); b[5] = b[6] = 0; b[7] = (u8)state;
        cb(0, 8, a); return 0;
    }
    assert(req == USB_REQ_SET_REPORT);
    set_reports++;
    if (!stuck) {
        if (b[0] == 0xff) state |= 1u << (b[1] - 1);
        else if (b[0] == 0xfd) state &= ~(1u << (b[1] - 1));
        else if (b[0] == 0xfc) state = 0;
        else if (b[0] == 0xfe) state = 0xff;
        else assert(!"unknown USBRelay command");
    }
    cb(0, 8, a); return 0;
}

static SedaRelayRpcPacket p;
static void rpc(int cmd, int command) { memset(&p, 0, sizeof(p)); p.command = command; p.mode = 9; rpc_handler(cmd, &p, sizeof(p)); }

int main(void)
{
    unsigned tests = 0;
    int before;

    state = 0x05;                                  /* board left with relays ON */
    assert(relay_module_start(0, 0) == 0);
    assert(relay_dev.board == SEDA_RELAY_BOARD_DCT && relay_dev.dev_id == 1);
    rpc(2, 0);
    assert(p.status == SEDA_RELAY_STATUS_CONNECTED && p.board == SEDA_RELAY_BOARD_DCT); tests++;   /* not READY before identity */
    rpc(1, 1);
    assert(p.result != 0 && set_reports == 0); tests++;                                           /* no command before identity */
    watchdog_step();
    rpc(2, 0);
    assert(p.status == SEDA_RELAY_STATUS_READY && p.channels == 8 && !strcmp(p.serial, "AFED5") && p.relay_state == 0);
    assert(state == 0 && string_reads == 1); tests++;                                             /* auto-found, all OFF */

    rpc(1, 1);
    assert(p.result == 0 && state == 1 && live_mask == 1 && p.interrupt_result == 1); tests++;    /* R1 ON read back */
    before = set_reports;
    rpc(1, 2);
    assert(p.result != 0 && set_reports == before && state == 1); tests++;                        /* R1/R2 interlock */
    rpc(1, 17);
    assert(p.result == 0 && state == 0 && live_mask == 0); tests++;                               /* R1 OFF */
    rpc(1, 8); rpc(1, 24);
    assert(p.result == 0 && state == 0); tests++;                                                 /* R8 */

    stuck = 1;
    rpc(1, 3);
    assert(p.result == SEDA_RELAY_ERR_USB && relay_fault); tests++;                               /* board ignored ON -> fault */
    stuck = 0;
    watchdog_step();
    assert(!live_mask && !relay_fault && state == 0); tests++;                                    /* watchdog OFF clears it */

    fail_get = 1;
    rpc(1, 5);
    assert(p.result == SEDA_RELAY_ERR_USB && relay_fault); fail_get = 0; watchdog_step();
    assert(!live_mask && !relay_fault && state == 0); tests++;                                    /* unreadable state = fault */

    rpc(1, 7);
    assert(p.result == 0 && state == 64);
    for (int i = 0; i < 20; i++) watchdog_step();                                                 /* EE silent 1 s */
    assert(!live_mask && state == 0); tests++;

    /* #4267: two motor relays released together in one transfer, read back. */
    rpc(1, 1); rpc(1, 7); assert(state == 65);
    before = set_reports;
    rpc(1, SEDA_RELAY_CMD_ALL_OFF);
    assert(p.result == 0 && state == 0 && live_mask == 0 && set_reports == before + 1); tests++;
    rpc(1, 1); stuck = 1;
    rpc(1, SEDA_RELAY_CMD_ALL_OFF);
    assert(p.result == SEDA_RELAY_ERR_USB && relay_fault); stuck = 0; watchdog_step();
    assert(!live_mask && !relay_fault && state == 0); tests++;                                    /* ignored all-OFF = fault */

    relay_fault = 1; rpc(4, 0);
    assert(last_reset_vid == 0x16c0 && last_reset_pid == 0x05df && relay_dev.dev_id < 0); tests++; /* recovery resets this board */
    rpc(2, 0);
    assert(p.board == SEDA_RELAY_BOARD_NONE && p.relay_state == -1); tests++;
    relay_fault = 0;
    assert(seda_probe(1)); seda_connect(1); watchdog_step(); rpc(2, 0);
    assert(p.status == SEDA_RELAY_STATUS_READY && string_reads == 2); tests++;                    /* re-plug: found again */

    /* USBRelay2: channels from the name; missing relays are refused/no-op. */
    seda_disconnect(1); product = "USBRelay2";
    assert(seda_probe(1)); seda_connect(1); watchdog_step(); rpc(2, 0);
    assert(p.status == SEDA_RELAY_STATUS_READY && p.channels == 2);
    before = set_reports;
    rpc(1, 3); assert(p.result == SEDA_RELAY_ERR_BAD_COMMAND && set_reports == before);
    rpc(1, 19); assert(p.result == 0 && set_reports == before); tests++;
    watchdog_step(); rpc(1, 1); assert(state == 1);                           /* BAD_COMMAND above left a fault */
    rpc(1, SEDA_RELAY_CMD_ALL_OFF); assert(p.result == 0 && state == 0); tests++;                 /* USBRelay2 all-OFF */

    /* Another V-USB gadget with the shared ID is never driven. */
    seda_disconnect(1); product = "LedStrip"; before = set_reports;
    assert(seda_probe(1)); seda_connect(1); watchdog_step(); watchdog_step(); rpc(2, 0);
    assert(p.status != SEDA_RELAY_STATUS_READY && p.board == SEDA_RELAY_BOARD_NONE && set_reports == before);
    rpc(1, 1); assert(p.result != 0 && set_reports == before); tests++;
    rpc(1, SEDA_RELAY_CMD_ALL_OFF); assert(p.result == SEDA_RELAY_ERR_BAD_COMMAND && set_reports == before); tests++;
    last_reset_vid = 0;
    for (int i = 0; i < 60; i++) rpc(2, 0);                                                       /* 15 s of EE polls */
    assert(!last_reset_vid && relay_dev.dev_id == 1 && string_reads == 4); tests++;               /* never reset/re-read */

    /* No product string at all: not even probed. */
    seda_disconnect(1); dev.iProduct = 0;
    assert(!seda_probe(1)); tests++;

    printf("RELAY_DCT_TEST PASS %u cases auto-detect USBRelayN identity-before-drive all-off-at-start read-back-verify "
           "interlock all-off-one-transfer fault-watchdog recovery-vid-pid channel-limits foreign-vusb-ignored\n", tests);
    return 0;
}
