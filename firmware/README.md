# ESP-IDF Firmware (`firmware/`)

Target hardware: **Waveshare ESP32-P4-WIFI6-DB-M** (32 MB Flash / 32 MB PSRAM / onboard ESP32-C5 Dual-Band 2.4/5 GHz Wi-Fi 6 + BLE 5) paired with **Waveshare `8-DSI-TOUCH-A`** (`8.0"` thin-bezel `1280 × 800` IPS capacitive touch display), **Adafruit BNO085** 9-DOF IMU (`4754`), **SparkFun VEML7700** Qwiic Lux sensor (`SEN-29211`), **SparkFun u-blox NEO-M9N SMA** Qwiic GPS (`GPS-17285` + `GPS-14987`), and **OBDLink CX** BLE OBD-II dongle.

## Architecture
- **Shared UI (Single Source of Truth):** `firmware/main/CMakeLists.txt` compiles `../../ui/defender_logic.c` and `../../ui/defender_ui.c` directly — zero UI duplication between the ESP32-P4 firmware, headless CTest suite, and native Windows simulator.
- **Display & Touch (`display_dsi.c`):** `waveshare/esp_lcd_jd9365_8` over 2-lane MIPI-DSI (`800 × 1280` native portrait rotated `90°` to `1280 × 800` landscape in `esp_lvgl_port` with PSRAM double-buffering) + `GT911` capacitive touch on shared `I2C_NUM_0`.
- **Shared I2C Bus (`sensors_i2c.c` — `GPIO_NUM_7` SDA, `GPIO_NUM_8` SCL @ 400 kHz):**
  - `0x45` (reg `0x86`) — `8-DSI-TOUCH-A` smooth software backlight (`5..100%`)
  - `0x10` — VEML7700 ambient lux sensor (Auto-Dim & Night Trail trigger)
  - `0x4A` — BNO085 SHTP Rotation Vector `0x05` (20 Hz Pitch/Roll/Magnetic Compass + `0xF2` dynamic calibration)
  - `0x42` — u-blox NEO-M9N DDC NMEA stream (`$GNGGA` / `$GNRMC` -> GPS Speed, Heading, Elevation, Lat/Lon, Clock)
- **OBDLink CX BLE Client (`ble_obd.c` + `obd_protocol.c`):** NimBLE GATT central (`0xFFF0` / `0xFFF1` / `0xFFF2`, 247-byte MTU, bonding) polling SAE Mode 01 + JLR Mode 22 PIDs (`7E0` ECM, `7E1` ZF 8HP TCM, `7E4` 48V BECM) plus async Mode 03 DTC scan and Mode 04 DTC clear.
- **NVS Persistence (`nvs_store.c`):** Persists deferred-save warning thresholds, immediate-save display preferences, 6-slot On Road gauge layout, and Tackform IMU mount level zero offsets.
- **Reversible Wi-Fi 6 OTA Hotspot (`wifi_ota.c`):** Always boots **OFF** for driving safety. Toggling **Wi-Fi 6 OTA** ON in Diagnostics starts a standalone WPA2 hotspot (`Defender-L663-OTA`, default password `defender110` configurable in `secrets.h`, upload page at `http://192.168.4.1/ota` — SSID and URL both shown in the on-screen modal) and hosts a single-file `.bin` firmware uploader using dual `ota_0`/`ota_1` partitions with automatic rollback protection.

## First-Time Setup & Build (ESP-IDF v5.4+)
1. Install **ESP-IDF v5.4+** (or newer) and open an ESP-IDF terminal.
2. *(Optional)* Copy [secrets.h.example](main/secrets.h.example) to `firmware/main/secrets.h` (gitignored) if you want to customize the OTA hotspot SSID/password or local UTC timezone offset.
3. Build and flash over USB-C:
   ```bash
   cd firmware
   idf.py set-target esp32p4
   idf.py build
   idf.py -p COMx flash monitor
   ```

## Verifying JLR Mode 22 PIDs on Vehicle
Candidate P400 Mode 22 PIDs live in `kPollTable` inside [main/obd_protocol.c](main/obd_protocol.c):
- Oil Temp (`7E0`): `22 03 F4`
- ZF 8HP Trans Temp (`7E1`): `22 1E 1C`
- 48V MHEV SOC (`7E4`): `22 49 03`

Once your **OBDLink CX** arrives, run `python tools/p400_pid_probe.py` in the Defender (ignition ON / engine running) to confirm exact JLR PIDs and byte scaling for your US-spec 110 P400.
