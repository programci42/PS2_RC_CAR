# Integrated PS2 Wi-Fi application

See the [project overview](../README.md), [quick start](RELEASE_README_EN.txt), [architecture](../docs/en/WIFI_ARCHITECTURE.md), [HTTP API](../docs/en/WIFI_API.md) and [validation record](../docs/en/WIFI_VALIDATION.md).

Production executable: **[Release/Wifi.elf](Release/Wifi.elf)**. TV and web UI support Turkish (default) and English in 0.4.37. Select the language in Settings; the shared choice is saved in dil.json. Tests, emulator tours, private seed/profile/CSV files and logs do not belong in the public release.

Build from this directory with `powershell -ExecutionPolicy Bypass -File build.ps1`. The build preserves existing private seeds and creates a fresh random source only when one is absent. Never commit a generated seed or real network password.

Individual relay diagnostics: [0.4.33 notes](../docs/en/WIFI_0433.md).

USB enumeration investigation: [0.4.35 findings](../docs/en/WIFI_0435.md). The two-relay board remains unresponsive before HID identification.

Relay USB recovery and R1 startup signal: [0.4.37 notes](../docs/en/WIFI_0437.md). R1 must be physically unused.

Automatic second relay board (USBRelay1/2/4/8, 16C0:05DF) next to Seda: [0.4.38 notes](../docs/en/WIFI_0438.md).
