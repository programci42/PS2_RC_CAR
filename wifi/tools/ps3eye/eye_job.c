/* Native background job for Wifi.elf 0.4.37 (14.11.2026, #3805).
   Uses functions of the running 0.4.37 ELF by absolute address (symbol table of
   the released, deployed Release/Wifi.elf, commit 90dd978). Do NOT run it on
   any other Wifi.elf build. Mode is patched into job_cfg before each upload:
     0 = load ps3eye.irx (SifExecModuleBuffer)
     1 = print capture status
     2 = print frame bytes [offset, offset+3000) as base64
     3 = start a new capture */
#include <tamtypes.h>
#include <sifrpc.h>
#include "../../include/ps2_job_api.h"
#include "../../iop/ps3eye/ps3eye_rpc.h"
/* LEGACY (14.11.2026): this job matched the first single-frame driver used on
   0.4.37. From 0.4.40 the driver is a payload proxy with another protocol, so a
   rebuild of this tool does NOT work with the current iop/ps3eye source. Kept
   only as the record of the first capture (docs/en/PS3EYE_0437_TEST.md). */
#ifndef PS3E_RPC_READ
#define PS3E_RPC_READ 2
#define PS3E_RPC_CAPTURE 3
#endif

#define ADDR_SifExecModuleBuffer 0x0015b490u
#define ADDR_sceSifBindRpc       0x00159730u
#define ADDR_sceSifCallRpc       0x001598a8u

typedef int (*exec_fn)(void *, u32, u32, const char *, int *);
typedef int (*bind_fn)(SifRpcClientData_t *, int, int);
typedef int (*call_fn)(SifRpcClientData_t *, int, int, void *, int, void *, int, void *, void *);

struct job_cfg { unsigned magic, mode, offset, irx_size; };
volatile struct job_cfg job_cfg __attribute__((section(".data.cfg"))) = {0x4a4f4243, 1, 0, 0};
extern unsigned char eye_irx[];

static SifRpcClientData_t cd __attribute__((aligned(64)));
static unsigned char sbuf[64] __attribute__((aligned(64)));
static unsigned char rbuf[PS3E_CHUNK] __attribute__((aligned(64)));
static char out[4100];

static const char b64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

static int bind(const Ps2JobApi *api)
{
    int i;
    for (i = 0; i < 40; i++) {
        if (((bind_fn)ADDR_sceSifBindRpc)(&cd, PS3E_RPC_ID, 0) < 0) return -1;
        if (cd.server) return 0;
        api->yield_ms(20);
    }
    return -2;
}

static void num(const Ps2JobApi *api, const char *k, int v) { api->print(k); api->number(v); api->print(" "); }

int run(const Ps2JobApi *api)
{
    int r = 0, i;
    volatile unsigned char *src;
    if (job_cfg.mode == 0) {
        int res = 0;
        int id = ((exec_fn)ADDR_SifExecModuleBuffer)(eye_irx, job_cfg.irx_size, 0, 0, &res);
        num(api, "id=", id); num(api, "res=", res);
        return id;
    }
    if ((r = bind(api)) < 0) { num(api, "bind=", r); return r; }
    *(unsigned *)sbuf = job_cfg.offset;
    r = ((call_fn)ADDR_sceSifCallRpc)(&cd, job_cfg.mode == 2 ? PS3E_RPC_READ : job_cfg.mode == 3 ? PS3E_RPC_CAPTURE : PS3E_RPC_STATUS,
                                      0, sbuf, 16, rbuf, job_cfg.mode == 2 ? PS3E_CHUNK : 256, 0, 0);
    if (r < 0) { num(api, "call=", r); return r; }
    src = (volatile unsigned char *)((unsigned)rbuf | 0x20000000u);   /* uncached view of DMA data */
    if (job_cfg.mode == 2) {
        int n = 0;
        for (i = 0; i + 2 < 3000; i += 3) {
            unsigned v = (src[i] << 16) | (src[i + 1] << 8) | src[i + 2];
            out[n++] = b64[v >> 18]; out[n++] = b64[(v >> 12) & 63]; out[n++] = b64[(v >> 6) & 63]; out[n++] = b64[v & 63];
        }
        out[n] = 0;
        api->print(out);
        return 0;
    }
    {
        const int *s = (const int *)src;
        static const char *names[25] = {"magic", "state", "runs", "reg", "dev", "ctrl", "bulk", "cfg", "cfgres", "usberr",
                                        "failreg", "tmo", "sccbfail", "sensor", "w", "h", "frame", "payloads", "bytes",
                                        "badhdr", "errflag", "frames", "short", "lastshort", "zero"};
        for (i = 0; i < 25; i++) num(api, names[i], s[i]);
        api->print("hdr=");
        for (i = 0; i < 48; i++) {
            char h[3];
            h[0] = "0123456789abcdef"[src[100 + i] >> 4]; h[1] = "0123456789abcdef"[src[100 + i] & 15]; h[2] = 0;
            api->print(h);
        }
    }
    return 0;
}
