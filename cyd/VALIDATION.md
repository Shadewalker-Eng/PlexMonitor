# CYD 1.0.0 validation

## Rotation and rear LED update 1.0.2

The credential-free firmware template compiled and merged successfully in [GitHub Actions run 47262270301](https://github.com/Shadewalker-Eng/PlexMonitor/actions/runs/47262270301), commit `7de3dedb2e7bd4f0478b56793b65492f1ad80ef3`. Its downloaded artifact digest matched GitHub's SHA-256. Existing device credentials were applied locally; esptool independently verified the resulting application checksum and validation hash. The merged full image contains that exact application at 0x10000.

Display and touch rotation both changed from 1 to 3 (180 degrees). Saved touch calibration now records its rotation and is invalidated when the orientation changes. The rear RGB LED uses active-low red GPIO4 and green GPIO16 with blue GPIO17 off. Green requires fresh telemetry, Wi-Fi connectivity, and Plex online; startup, offline, or stale/disconnected telemetry produces red. Pin assignments/polarity were checked against the board's linked pin map in DEVICE-BUILD.md.

Image-personalization fixture checks and bridge 1.0.2 HTTP smoke checks passed. The COM4 launcher now checks and writes the 1.0.2 image. Physical display orientation, recalibration, and rear LED colors still require verification after flashing the device.

## Personalized 1.0.1 update

The empty-slot template compiled successfully in [GitHub Actions run 47261614792](https://github.com/Shadewalker-Eng/PlexMonitor/actions/runs/47261614792), commit `be701ebd9409352178d2b1d20c3c2ffcaba9f9f1`. Device secrets were absent from uploaded source. The downloaded template ZIP SHA-256 matched `980adb0cbe7ba98074bfa4833ec09385a29cb1e789cca4dfcd953973d2a3b25d`.

Wi-Fi and bridge settings were applied locally. Fixture checks covered slot population, unchanged image length, checksum/digest repair, repeated personalization, field overflow rejection, and corrupt image rejection. The parser was also checked against the prior production firmware. Esptool independently reported the personalized application's checksum and validation hash as valid. The full image contains this exact app at 0x10000. Current file hashes are in `bin/SHA256SUMS.txt`.

The Windows bridge was rebuilt as 1.0.1 and passed the HTTP demo smoke checks. No hardware flash or physical Wi-Fi connection was verified for this update.

## Original 1.0.0

Target: ESP32-2432S028R, standard 2.8-inch ILI9341/XPT2046, 4 MB flash, landscape 320 × 240.

- Firmware compiled and linked on GitHub's Linux runner with the pinned PlatformIO environment: **PASS**. Static RAM 47,788 / 327,680 bytes (14.6%); flash 962,609 / 1,966,080 bytes (49.0%). Runtime sprite/JSON/network allocations are additional.
- Full first-flash image generated with esptool 4.8.1: bootloader 0x1000, partition table 0x8000, boot_app0 0xe000, application 0x10000. Flash the merged `full.bin` at **0x0**.
- Firmware artifact ZIP digest checked against GitHub's SHA-256 before extraction: **PASS**. Individual file hashes are in `bin/SHA256SUMS.txt`.
- Windows x64 bridge published as a self-contained compressed .NET 10 executable: **PASS**.
- Live HTTP demo checks: missing key rejected, wrong key rejected, camel-case telemetry contract, sessions and bandwidth history, credentials excluded, no-store cache header, GET cannot start Plex, POST demo start returns a simulation: **PASS**.
- 13 fixture telemetry checks: server identity, bounded session list/title size, full session count, paused/user metadata, Mbps conversion, trend buckets, bandwidth failure clears stale values, auth failure clears sessions, offline clears telemetry, online idle, isolated demo, simulated start: **PASS**.

Firmware build branch: [build/cyd-1.0.0](https://github.com/Shadewalker-Eng/PlexMonitor/tree/build/cyd-1.0.0).
Firmware commit: `3832a988e060ac7608065b8972cff1cfdfb249f9`.
Build: [GitHub Actions run](https://github.com/Shadewalker-Eng/PlexMonitor/actions/runs/47259152367).

The build branch contains the firmware and its CI workflow; the complete bridge, firmware, and setup source are included in this local package. Desktop main/release remain at 1.1.4. The local Windows environment could not load the ESP32 compiler, so the firmware binary was produced on GitHub rather than locally.

No physical board was connected. Screen appearance/orientation, touch calibration, real Wi-Fi reconnection, and real Plex service recovery remain hardware/integration checks. Demo and fixture checks did not start or stop the actual Plex server or change its settings.
