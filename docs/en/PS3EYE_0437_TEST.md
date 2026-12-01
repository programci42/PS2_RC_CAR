# PS3 Eye camera on the running 0.4.37 (no ELF update) — 14.11.2026

The owner plugged a PS3 Eye camera into the PS2 USB port 2 (port 1 is the Wi-Fi
adapter). Wifi.elf 0.4.37 listed it at once: `1415:2000`, "OmniVision
Technologies, Inc." / "USB Camera-B4.09.24.1", full speed. Interface 0 is vendor
class with bulk IN 0x81, bulk OUT 0x02 (64 bytes) and interrupt 0x83; interfaces
1–2 are the 4-channel microphone.

0.4.37 has no camera driver, and the native job API only offers print, millis
and yield. The job therefore calls functions of the deployed 0.4.37 ELF by
absolute address (`SifExecModuleBuffer`, `sceSifBindRpc`, `sceSifCallRpc`). The
deployed `mc0:/Wifi/WIFI.ELF` was downloaded and is byte-identical (SHA-256) to
`Release/Wifi.elf` of commit 90dd978, whose symbol table gave the addresses.
**`tools/ps3eye/eye_job.elf` must not be run on any other build.**

| File | Role |
|---|---|
| `iop/ps3eye/ps3eye_irx.c` | IOP USBD driver: OV534 bridge + OV772x init (Linux gspca `ov534.c` tables), one 320×240 YUYV frame, then streaming off; SIF RPC `PS3E` |
| `tools/ps3eye/eye_job.c`, `eye_job.ld`, `build.ps1` | Native job linked at the 0.4.37 job arena 0x001EBB80; modes load / status / read / capture |
| `tools/ps3eye/eye_run.py IP load\|status\|capture\|fetch OUT.png` | PC side: upload, run, poll, rebuild the frame from base64 chunks |

Result on the console:

- The IRX loaded as module 32.
- The sensor ID was 0x7721 (OV7721).
- One complete frame arrived: 153,600 bytes in 76 payloads, with no header, USB or SCCB errors.
- Fetching took 52 jobs of 3,000 bytes.
- The console stayed online, and Wi-Fi and HTTP kept working.
- The image is `images/ps3eye_ilk_kare.png`.

The camera runs with the slowest sensor clock (`0x11=0x3f`) so that the shared
full-speed bus can keep up. The first image is over-exposed because of the long
exposure this gives. The driver stays resident until the console restarts.
`eye_run.py IP capture` takes a new frame.

**LEGACY:** from 0.4.40 the driver in `iop/ps3eye` is a payload proxy with a different RPC protocol and camera support is built into Wifi.elf. The job tool above works only with the driver source of 14.11.2026 morning (git history), not with the current one.
