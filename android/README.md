# Defender L663 Pixel Prototype App (`android/`)

A lightweight native **Android 12–16+ (API 31–35)** road-test APK for your spare **Pixel 8 / 9** that renders the exact Defender L663 UI (`sim/web_preview/index.html`) fullscreen in landscape while talking live to your **OBDLink CX** and the Pixel's native **GPS**, **IMU/Compass**, and **Ambient Light (lux)** sensors.

## Features
- **Zero UI Duplication:** Gradle copies `../sim/web_preview/index.html` into `app/src/main/assets/index.html` at build time and boots it in `?mode=android` fullscreen kiosk mode.
- **Native OBDLink CX BLE GATT Client (`ObdBleManager.kt`):**
  - Auto-connects to bonded or advertising `OBDLink` (`0xFFF0` / `0xFFF1` / `0xFFF2`), negotiates 247-byte MTU, and polls the exact same 9 SAE Mode 01 + JLR Mode 22 PIDs as the ESP32-P4 firmware (`firmware/main/obd_protocol.c`).
  - Supports live Mode 03 DTC scan, Mode 04 DTC clear, and `RE-PAIR / FORGET BLE`.
- **Built-in Defender P400 PID Prober:**
  - On the **DIAGNOSTICS** tab, tap **`PROBE P400 PIDs`** (with ignition ON / engine running) to run all 19 ECM (`7E0`), TCM (`7E1`), and BECM (`7E4`) Mode 01 & JLR Mode 22 probes right from the Pixel.
  - Streams live `[HIT]` / `[MISS]` rows on screen, saves `Downloads/DefenderL663_p400_probe_<timestamp>.json`, and provides a 1-tap **`COPY JSON REPORT`** button.
- **Native Pixel Sensors (`VehicleSensorsManager.kt`):**
  - **GPS:** Real speed (mph), GPS course, elevation (ft), coordinates, and used-in-fix satellite count.
  - **IMU & Compass:** `TYPE_ROTATION_VECTOR` dynamically remapped for upright landscape dash mounting (pitch, roll, magnetic heading + live `0/3 → 3/3` accuracy).
  - **Auto-Dim:** Real Pixel `TYPE_LIGHT` lux sensor driving both Night Trail mode and actual OLED screen brightness.

## Installing on Your Pixel 8 / 9
1. Download the **`defender-l663-gauge-pixel-apk`** artifact from the latest green **GitHub Actions** run on `khamer71/defender-l663-gauge` (either directly in Chrome on the Pixel, or on your PC and transfer over USB).
2. Unzip the artifact to get `defender-l663-gauge-pixel.apk`, tap it on the Pixel, allow **"Install unknown apps"** when prompted, and open **Defender L663**.
3. Grant **Nearby devices (Bluetooth)** and **Location (Precise GPS)** permissions on first launch.
4. Plug the **OBDLink CX** into your Defender's OBD-II port (ignition ON / engine running) — the top-right badge will switch from amber `SCANNING...` to green **`OBDLink`**, and all valid gauges will come alive!
5. Open **DIAGNOSTICS → `PROBE P400 PIDs`** once while idling to capture your Defender's exact working JLR Mode 22 Oil, ZF 8HP Trans, and 48V MHEV PIDs.
