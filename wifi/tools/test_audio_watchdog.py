"""Run the actual IOP audio callback against empty/valid USB completions."""
from pathlib import Path
import subprocess
import tempfile
import os

os.environ['PATH'] = r'C:\msys64\mingw32\bin;C:\msys64\usr\bin;' + os.environ['PATH']

root = Path(__file__).resolve().parents[1]
src = (root / 'iop/ps3eye/ps3eye_irx.c').read_text()
start = src.index('static void aud_cb(')
end = src.index('\nstatic void aud_submit(int k)\n{', start)
callback = src[start:end]
harness = r'''
#include <assert.h>
#include <string.h>
#include <stdio.h>
typedef unsigned char u8;
#define AUD_PKT 256
#define AUD_RAW 1024
typedef struct { int bNumPackets; struct { int bLength, PSW; } Packets[8]; } sceUsbdMultiIsochronousRequest;
static int aud_gen, aud_on, aud_cbs, aud_last, aud_bad, aud_packets, aud_streak, aud_error;
static int aud_raw_want, aud_raw_len, aud_layout=4, aud_have_pair, aud_pair, aud_prev, emits, submissions;
static u8 aud_buf[2][8*AUD_PKT], aud_raw[AUD_RAW];
static void aud_submit(int k){(void)k;submissions++;}
static void aud_emit(int v){(void)v;emits++;}
'''
main = r'''
int main(void){
 sceUsbdMultiIsochronousRequest r={0}; int i;
 r.bNumPackets=8; for(i=0;i<8;i++)r.Packets[i].PSW=9;
 aud_on=1;
 for(i=0;i<255;i++)aud_cb(0,&r,0);
 assert(aud_on && aud_packets==0 && emits==0);
 aud_cb(0,&r,0); assert(!aud_on && aud_error==-3 && submissions==255);
 /* New generation, a nonempty packet breaks the empty streak. */
 aud_on=1;aud_streak=255;aud_error=0;r.Packets[0].bLength=64;
 aud_cb(0,&r,0);assert(aud_on && aud_streak==0 && aud_packets==1 && emits==16);
 /* Old callbacks must not change the new stream. */
 aud_gen=1;i=submissions;aud_cb(0,&r,0);assert(submissions==i);
 puts("audio watchdog: empty stop, nonempty recovery and stale callback PASS");
}
'''
with tempfile.TemporaryDirectory() as td:
    c, exe = Path(td) / 'probe.c', Path(td) / 'probe.exe'
    c.write_text(harness + callback + main)
    subprocess.run([r'C:\msys64\mingw32\bin\gcc.exe', '-Wno-pointer-to-int-cast', str(c), '-o', str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
