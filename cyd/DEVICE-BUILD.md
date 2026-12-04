# Personalized CYD firmware 1.0.2

The firmware supports embedded Wi-Fi and bridge settings. Device-specific credentials and personalized binaries are excluded from this repository.

Copy `device-settings.example.json` to `device-settings.json`. Replace every example value with your own Wi-Fi SSID/password, bridge address including port 8787, and the pairing key shown by the Windows bridge. The pairing key must contain 24–64 ASCII letters/digits. Keep this file local; `.gitignore` excludes it.

Run `./Build.ps1 -Version 1.0.2` to reproduce this version, or omit `-Version` to increment the next patch version. Install .NET 10 SDK and Python with `platformio==6.2.0` and `esptool==4.8.1` first. The build compiles an empty settings slot and then applies your local settings, repairing the ESP32 checksum and appended SHA-256 digest. Without `device-settings.json`, the firmware uses its Wi-Fi/bridge setup portal.

To personalize the generic firmware artifacts from GitHub Actions without compiling again:

```powershell
python Personalize.py --template-dir path/to/extracted/artifact --settings device-settings.json --output-dir bin --version 1.0.2
```

Flash `bin/PlexMonitor-CYD-1.0.2-full.bin` at **0x0** using `./Flash.ps1 -Port COM4`. The `app.bin` is for an application update at 0x10000 only. Close any serial monitor using the selected port. The full image contains the bootloader, partitions, and application.

Embedded settings override saved portal values on every boot. No Wi-Fi/bridge portal setup is needed for a personalized image. Hold BOOT for three seconds to retry connecting. Changing the embedded network settings requires a new personalized image.

The screen and touch input are rotated **180 degrees** from 1.0.1. The device requests new touch calibration on the first boot after this orientation change. Follow the calibration targets.

The rear RGB LED is **green** when fresh telemetry reports Plex online. It is **red** during startup/calibration, when Plex is offline, or when Wi-Fi, bridge access, or fresh telemetry is lost. Blue stays off. Pin assignments and active-low polarity follow the [CYD pin map](https://github.com/witnessmenow/ESP32-Cheap-Yellow-Display/blob/main/PINS.md).

Personalized firmware contains your embedded settings; keep it private. GitHub Actions builds only the credential-free template. The local Windows bridge reads PlexMonitor's existing encrypted token and settings under the same Windows user.
