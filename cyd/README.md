# PlexMonitor CYD 1.0.2

**Personalized firmware 1.0.2 is now available**, with a 180-degree screen/touch rotation and green/red rear status LED. Use [DEVICE-BUILD.md](DEVICE-BUILD.md) for the embedded Wi-Fi/bridge build. The generic 1.0.2 setup instructions below apply to firmware without embedded settings.

A dedicated 320 × 240 landscape companion for the **ESP32-2432S028R**, with an ILI9341 screen and XPT2046 resistive touch. This is ESP32 firmware plus a Windows x64 bridge, using PlexMonitor's existing telemetry and recovery code.

The display shows the Plex server name and online state, Now Playing with user/playback state/progress, LAN and WAN bandwidth, and a one-minute total bandwidth trend. Sessions rotate every eight seconds; tap the center card or **Next** to advance. The bridge refreshes every five seconds. Up to eight sessions are included, with the full session count shown. Bandwidth numbers are 60-second averages in decimal Mbps; the trend contains twelve five-second buckets.

## Quick setup

1. On the Plex server PC, configure the existing PlexMonitor desktop app with the executable/service, owner token, and desired automatic recovery setting. Save, then use **Exit** from its tray menu. Run the bridge under that same Windows user so it can read the existing encrypted token and settings. The CYD edition does not require the desktop GUI to stay open.
2. Double-click **Start Bridge.cmd**. The console shows a pairing key and listens on TCP **8787**. If Windows Firewall asks, allow it on your private home network. For a manual firewall rule, allow inbound TCP 8787 for the bridge executable on the Private profile and local subnet only. No rule is installed automatically. Keep the bridge running; minimize its console if desired.
3. Connect the CYD by USB with a data cable. Flash **bin/PlexMonitor-CYD-1.0.2-full.bin** at address **0x0** using [Espressif's Flash Download Tool](https://www.espressif.com/en/support/download/other-tools), selecting ESP32, SPI download mode, DIO, 40 MHz, 4 MB. Alternatively install Python and `pip install esptool==4.8.1`, then run `./Flash.ps1 -Port COM5` with your board's COM port. The full image includes bootloader and partitions; the `app.bin` is for updates at 0x10000 only, not first installation.
4. Tap the two calibration targets. Join the **PlexMonitor-CYD** Wi-Fi access point (password **plexmonitor**), open **http://192.168.4.1**, and choose **Configure WiFi**. Enter your 2.4 GHz Wi-Fi credentials, the server PC's LAN IPv4 address and port (for example `192.168.1.10:8787`, without `http://` or a trailing slash), and the bridge pairing key. Save. The CYD joins Wi-Fi and displays telemetry. A DHCP reservation for the PC prevents its address changing.

Hold **BOOT for three seconds** while running to reopen setup. To recalibrate touch, press BOOT immediately after releasing RESET and hold it until calibration appears. Holding BOOT before/during reset enters the ESP32 flash loader instead; reset again without holding BOOT to leave it. Saved Wi-Fi/pairing/calibration survive restarts. The setup portal times out after three minutes; hold BOOT again to reopen it.

When Plex is offline, tap **Start Plex**, then **Confirm?** within five seconds. The bridge only starts a confirmed stopped process/service and retains the 120-second recovery cooldown. Automatic recovery follows the desktop app's saved `AutoRecover` setting. Use one recovery controller at a time: the desktop app and bridge have independent cooldowns. A Windows service may require running the bridge elevated, matching your existing service permissions.

The CYD never receives your Plex owner token. It uses a separate random pairing key stored on the PC at `%LOCALAPPDATA%\PlexMonitor\CYD\bridge-key.txt`. The connection uses HTTP on your trusted LAN; the key authorizes access to telemetry and Start Plex. Keep this port on your private LAN. Delete the key file while the bridge is stopped to generate a new key, then update CYD setup.

If the PC is unavailable, the display marks itself offline after missed updates and retains the last frame. **Retry** requests fresh data. A stopped server and a disconnected display have separate labels. Check token errors on the PC; service/executable settings and tokens are reloaded when the bridge restarts. Wi-Fi reconnects automatically. The built-in bitmap font substitutes `?` for unsupported Unicode characters in titles.

## Build from source

Install .NET 10 SDK, Python 3.12, and `pip install platformio==6.2.0 esptool==4.8.1`. Run `./Build.ps1` from PowerShell. Pass `-DotNetPath` and `-PythonPath` for portable tool locations. Successful subsequent builds increment the CYD patch version automatically; `-Version` overrides it. File names include that version. The desktop app's independent 1.1.x version is preserved. PlatformIO pins the ESP32 platform and display/touch/network/JSON libraries in `firmware/platformio.ini`.

`bin/` contains the self-contained Windows bridge executable and ESP32 firmware images. No .NET runtime installation is needed on the server PC. Source is in `bridge/` and `firmware/`; the bridge's `PlexService.cs` and `Models.cs` are copied from desktop PlexMonitor 1.1.4.

Test the bridge without contacting Plex or starting services:

```powershell
./bin/PlexMonitor-CYD-Bridge-1.0.2.exe --demo --bind 127.0.0.1 --port 8787
./Tests/Smoke.ps1
dotnet run --project Tests/TelemetryTests.csproj
```

The demo's key is separate, in the Windows temporary folder under `PlexMonitor-CYD-Demo`. For testing a physical CYD with sample data, omit `--bind 127.0.0.1` and pair using the demo console's key. Normal operation defaults to all interfaces on port 8787; use `--bind`/`--port` to override.

Hardware pinout references: [CYD community pin map](https://github.com/witnessmenow/ESP32-Cheap-Yellow-Display/blob/main/PINS.md). Configuration portal: [WiFiManager](https://github.com/tzapu/WiFiManager). Display library: [TFT_eSPI](https://github.com/Bodmer/TFT_eSPI). The standard CYD display uses HSPI (12/13/14/15/2) and touch uses its separate VSPI bus (25/39/32/33, IRQ 36). Backlight is GPIO21. A different CYD revision or replacement panel may require a different display driver; this build targets the specified resistive 2432S028R.

This package has software build and fixture/API checks. Physical screen color, orientation, touch accuracy, and Wi-Fi behavior require verification on your board; no board was attached during development.
