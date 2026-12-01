# PS2 Wi-Fi Robot

![PS2 Wi-Fi Robot](images/ps2-robot-banner.png)

A real **PlayStation 2 Slim** controls a four-motor robot over **USB Wi-Fi**, serves its own browser interface and accepts a DualShock gamepad. A custom RTL8192CU driver takes the console from USB attachment to real WPA2 networking, DHCP, ping and HTTP. No PC is required during normal driving.

**[Download Wifi.elf 0.4.107](wifi/Release/Wifi.elf)** · [Quick start](wifi/RELEASE_README_EN.txt) · [Architecture](docs/en/WIFI_ARCHITECTURE.md) · [HTTP API](docs/en/WIFI_API.md) · [Validation](docs/en/WIFI_VALIDATION.md) · [Screenshots](docs/screenshots/wifi/README.md)

The integrated application lives in **[`wifi/`](wifi/)**. Root-level `role.elf` and its source preserve the earlier wired robot project. Its older controls, wiring and screenshots are not the current Wi-Fi release.

Version 0.4.31 adds saved Turkish / English selection for both TV and web UI, corrects relay-action remapping and hardens failed-OFF handling. [Changes and validation](docs/en/WIFI_0431.md)

Version 0.4.32 hardens hub status monitoring and relay recovery after runtime USB errors. [Changes and validation limits](docs/en/WIFI_0432.md)

Version 0.4.37 adds targeted relay USB recovery, all-OFF synchronization after reconnection, lifecycle logging and a one-time R1 startup signal. **R1 must be physically unused for this build.** [Changes and validation limits](docs/en/WIFI_0437.md)

## New since 0.4.37 (current release 0.4.107)

The robot now has eyes. A **PS3 Eye USB camera** runs behind the same USB hub as the Wi-Fi adapter and relay board, driven by a new IOP camera driver written for this project.

- **Camera on the PS2:** PS3 Eye (1415:2000) support through the USB hub, with 180° rotation by default and software white balance.
- **Live video in the browser:** a new **Camera** page streams 320×240 JPEG frames from the console. A stalled frame request is retried automatically, so the view recovers after a Wi-Fi drop without reloading.
- **Photo capture:** take a still picture from the live view and download it to the phone or PC.
- **Video recording to the memory card:** start, pause, resume and stop from the web panel. The PS2 writes an **AVI (MJPEG video + 8 kHz audio from the PS3 Eye microphone)** to the memory card (MC1, or MC0 when MC1 is absent) or USB storage. Free space is checked first, and a clear message appears when the card is full.
- **One-button GIF recording:** when R1 has no relay action assigned, pressing **R1** on the gamepad starts a GIF recording and pressing it again saves it to the memory card with a date-time file name. It works while driving, without a PC.
- **Download as AVI, MP4 or GIF:** the browser can convert a recording to MP4 (H.264 + Opus) or GIF before download. AVI is always available as a fallback.
- **Live audio:** the camera microphone can be heard in the browser. Audio is sent without slowing down video or relay commands.
- **HTML web control panel:** a redesigned panel with a side menu: **Robot Control**, **Camera**, **File Explorer**, **Relay Test**, **Tools** and **Settings**, in Turkish and English.
- **File Explorer:** browse `mc0:`, `mc1:` and `mass:` with back/forward/up navigation; view, download and delete files (protected files cannot be deleted, and deletion asks for confirmation).
- **Second relay board type:** USBRelay1/2/4/8 boards (16C0:05DF) are detected automatically next to the Seda board.
- **Preferred network:** a known phone hotspot is chosen before other saved networks, and L2 rescans.
- **Faster, safer driving:** quicker gamepad-to-relay response while the camera is streaming, a 50 ms dead time only when a motor reverses direction, and faster recovery of Wi-Fi, camera and relays after USB resets.

Known limits: the PS3 Eye runs over the PS2's USB 1.1 bus, so live view and recordings run at about 2–4.5 frames per second. Heavy motor switching can still reset the USB hub on the physical vehicle; the software recovers, but it cannot fix the power supply. MP4/GIF conversion runs in the browser and needs internet access to load its libraries.

## Features

| Feature | What runs on the PS2 |
|---|---|
| Physical USB Wi-Fi | RTL8192CU discovery, firmware loading, radio setup, SSID scan, 802.11 authentication/association, WPA2, DHCP, ARP and ICMP |
| Browser driving | Turkish (default) / English **Robot Control**, **File Upload & Download**, **Run Command** and **Settings** tabs |
| Gamepad priority | Independent control thread, release-to-stop, emergency stop, relay interlocks and configurable dead time |
| Programmable buttons | Multiple ordered actions per button: stop, wait 100 ms, individual relay on/off; JSON persistence |
| USB hub support | Correct port routing, startup discovery, reset recovery and complete hub status bitmaps |
| Offline recovery | Every 30 seconds, cached USB descriptors are checked for Wi-Fi and known-network recovery is requested; connected sessions and active WPA/DHCP exchanges are preserved |
| File manager | Trees, upload/update, download and text/hex/media views across `mc0:`, `mc1:` and `mass:` |
| On-console compilation | C++ **statement subset** and MIPS assembler generate and execute native EE code **on the console**, with browser output |
| Diagnostics | USB IDs/descriptors/endpoints, hub ports, packet counters, transfer speed, available signal data and timestamped logs |
| Headless operation | Boots into drive mode with TV drawing off; L2+R2 or web Settings toggles the display |

## The driver work

### RTL8192CU Wi-Fi

This is a purpose-built PS2 USB Wi-Fi driver and network integration, **not a PC Ethernet client pretending to be Wi-Fi**. The IOP handles the physical adapter and radio; the EE handles the connection workflow and network services.

The project uses separately licensed **Realtek firmware**, **Mbed TLS cryptography** and attributed **NetBSD/FreeBSD radio/TKIP references**. “Custom driver” does not imply that the radio firmware or every underlying algorithm was invented here. [Source map and credits](docs/en/WIFI_ARCHITECTURE.md)

### USB host and hub

We extended the open-source **PS2SDK USBD hub driver**. A one-based lookup error applied a port's status to the next child; the corrected driver matches each child's real attached port number. It also scans pre-connected devices, includes port eight in the interrupt bitmap and releases a stuck global reset lock after a bounded timeout.

The relay is **not tied to one hub socket or USB device ID**. Tests cover eight port numbers with eight reordered child lists. The owner has also confirmed that the relay board works through the four-port hub on the physical PS2. This validates that setup, not every hub or electrical power arrangement. [Local driver changes](wifi/third_party/ps2sdk-usbd/LOCAL_CHANGES.md)

## Hardware used

| Component | Current vehicle |
|---|---|
| Console | PS2 Slim with homebrew ELF boot support |
| Wi-Fi | RTL8192CU, tested **0BDA:8178** |
| Camera | Sony PS3 Eye, **1415:2000** (video + microphone) |
| Relays | Seda Elektronik eight-channel USB HID, **178E:07D9**, or USBRelay1/2/4/8, **16C0:05DF** |
| Hub | Wazlo seven-port USB hub (internal hubs **0A05:7211**); four-port 0A05:7211 hub also tested |
| Motors | Four RS-540 DC motors, two per side |
| Battery | 3S 3300 mAh LiPo |
| Regulator | **XL4016**, current PS2 supply output **8.6 V** |

The relay board has separate data and power cables. A power-only cable does not enumerate as a USB device. Software cannot measure USB supply capacity or fix insufficient power. Battery percentage is a configurable consumption **estimate**, not a sensor measurement.

Motor groups can use R1/R2, R3/R4, R5/R6 or R7/R8; left/right conflicts are prevented. The current vehicle uses R7/R8 on the left and R3/R4 on the right. **Never energize every motor relay together.** Startup does not energize any relay. Changing groups remaps existing gamepad actions as well as web controls. USB transfer faults keep outputs marked uncertain, block fresh ON commands and trigger independent OFF retries. Software cannot diagnose or repair burned/welded relay contacts.

## Install

1. Download [`wifi/Release/Wifi.elf`](wifi/Release/Wifi.elf), or build it below.
2. On an existing installation replace **only** `mc0:/Wifi/WIFI.ELF`. Preserve `SEED.DAT`, saved profiles, `bilinenaglar.csv` and `ayarlar.json`. Keep backups on the PC, not the memory card.
3. For first-time setup follow [the release instructions](wifi/RELEASE_README_EN.txt). The build generates a private random `Wifi.seed` only if none exists; seeds and passwords are deliberately absent from GitHub.
4. Create UTF-8 `bilinenaglar.csv` beside the ELF using `SSID;Password` rows. [Example](wifi/bilinenaglar.example.csv). Manual password entry is also available.
5. Launch the ELF. It starts in **drive mode with the TV display off**. L2+R2 reveals status and the assigned IP.
6. Open `http://<PS2-IP>/` on the same LAN, or ping that address.

| Input | Current application |
|---|---|
| Cross / Triangle / Square / Circle | Default forward / reverse / left / right; configurable actions |
| Release movement button | Stop |
| SELECT | Emergency stop / leave drive screen; Wi-Fi and HTTP remain active |
| START | Switch drive/network screens |
| L2 + R2 | Toggle TV drawing |
| R2 while offline in drive mode | Retry a known network |
| R2 in network list | Connect with saved password; known SSIDs have `*` |
| Triangle in network list | Edit IP settings |
| SELECT + START for one second | Request PS2 system restart |

## Build and test

The Windows setup uses PS2DEV/PS2SDK in `C:\ps2dev`, MSYS2 in `C:\msys64`, PowerShell and Node.js 18+. Adjust script paths for other layouts.

```powershell
cd wifi
powershell -ExecutionPolicy Bypass -File build.ps1
node tests/physical_protocol.cjs
```

The stable output is **`wifi/Release/Wifi.elf`**. Test ELFs and intermediates stay outside Release. `web/` contains the English UI; `tools/build-web-assets.cjs` validates scripts and rebuilds the embedded headers. Modules and firmware are embedded into the production ELF.

Additional host tests (MSYS2 GCC):

```powershell
gcc -std=c99 -Wall -Wextra -Werror -Itests tests/usbd_reset_watchdog.c -o reports/usbd-test.exe
reports/usbd-test.exe
gcc -std=c99 -Wall -Wextra -Werror -Iinclude tests/usb_inventory.c -o reports/inventory-test.exe
reports/inventory-test.exe
```

[Validation details](docs/en/WIFI_VALIDATION.md) distinguish host tests, native EE/IOP emulator tests and physical hardware observations.

## Screens and artwork

| Console renderer in Play! | Browser interface preview |
|---|---|
| ![Drive preview](docs/screenshots/wifi/console-drive-preview.jpg) | ![Robot Control preview](docs/screenshots/wifi/web-robot-preview.png) |

[English screenshot gallery](docs/screenshots/wifi/README.md) · [New poster](images/ps2-robot-poster.png) · [Real vehicle photo](images/vehicle.png)

Screenshots explicitly identify emulator or UI-fixture data. The banner and poster are AI-generated promotional illustrations based on the vehicle, not wiring diagrams or hardware screenshots.

## Current limits

- Implemented security: WPA2-Personal with CCMP pairwise encryption and supported CCMP/TKIP group handling. No WPA3/SAE, enterprise authentication or mandatory PMF.
- The PS2 USB host is full-speed. The current transmit path uses CCK 1 Mbps; PC adapter benchmarks do not describe PS2 throughput. Protocol and memory-card overhead reduce file speeds further.
- The on-console language is a documented statement subset, **not full C++**: no classes, templates, STL or includes. Native code has no memory isolation; a timeout is not a security sandbox.
- HTTP file and code tools are for a **trusted LAN**, without TLS or full authentication. Do not expose them to the Internet.
- CPU utilization and temperature remain unavailable without implemented measurements. Application heap allocation is not whole-system RAM utilization.
- A tested hub/relay setup does not prove every hub, socket permutation or repeated power cycle. See the validation record for the actual evidence.

## Earlier project

Root `main.c`, `role.elf`, disc builds, Windows relay tester and bilingual documents preserve the wired version. [Legacy overview](docs/en/LEGACY_README.md) · [Earlier lessons](docs/en/LESSONS_LEARNED.md)

Current application code uses the [MIT license](wifi/LICENSE). Third-party components retain their own licenses. This independent homebrew project is not an official Sony product.

Individual relay diagnostics: [0.4.33 notes](docs/en/WIFI_0433.md).

USB enumeration investigation: [0.4.35 findings](docs/en/WIFI_0435.md). The two-relay board remains unresponsive before HID identification.
