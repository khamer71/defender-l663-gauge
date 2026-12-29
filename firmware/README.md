# ESP-IDF Firmware (`firmware/`)

Target hardware: **Waveshare ESP32-P4-WIFI6-M** (SKU `31647`) + **Waveshare 6.25inch DSI LCD (Type B)** + **Adafruit BNO085** + **Adafruit VEML7700**.

## Planned Architecture
- **Display & Touch:** `waveshare/esp32_p4_platform` ESP-IDF BSP (6.25" DSI LCD selected in `menuconfig`, rotated to `1560 × 720` landscape) + LVGL sharing `../ui/` directly.
- **OBD-II BLE Client:** `esp-hosted` + NimBLE (247-byte MTU, one-time bonding to **OBDLink CX**), polling SAE Mode 01 & JLR Mode 22 PIDs.
- **IMU & Light Sensor:** I2C driver for BNO085 (SH-2 Rotation Vector -> Pitch/Roll + Magnetic Compass) and VEML7700 (ambient lux -> smooth PWM backlight + optional auto Night Trail mode).
- **Persistence & OTA:** NVS flash storage for warning thresholds, mount level zero offsets, and active tile assignments; Wi-Fi 6 OTA update endpoint.
