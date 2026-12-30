# Internal Wiring & Interconnect Reference

Using the thin-bezel optical-bonded **`Waveshare 8-DSI-TOUCH-A`** (`186.4 × 119.0 mm`, `6.8 × 5.4 mm` bezel) paired with the compact **`Waveshare ESP32-P4-WIFI6-M`** (`71 × 21 mm`) tucked behind it keeps internal wiring clean and solder-free: one short MIPI-DSI FPC + 5 V jumper to the display, plus a single STEMMA QT / Qwiic I2C sensor daisy-chain!

```text
Defender Cabin USB-C Port (3A / 15W capable)
   │ (3A-rated 90° USB-C cable exiting bottom of enclosure)
   ▼
Waveshare ESP32-P4-WIFI6-M (71 × 21 mm: ESP32-P4 + ESP32-C6 Wi-Fi 6 / BLE 5)
   ├── 2-Lane MIPI-DSI FPC + 5V/GND Cable ──► Waveshare 8-DSI-TOUCH-A (8.0" 1280×800 Optical-Bonded IPS, I2C Backlight 0x45)
   └── 2×20 GPIO Header (3.3V, GND, I2C_NUM_0 SDA=GPIO7 / SCL=GPIO8)
         │ [Adafruit 4397: STEMMA QT to 4-pin Female Jumper]
         ▼
       Adafruit BNO085 9-DOF IMU (I2C addr 0x4A)         [Pitch, Roll, Mag Compass]
         │ [Adafruit 4399: 50mm STEMMA QT-to-QT Daisy-Chain]
         ▼
       Adafruit VEML7700 Lux Sensor (I2C addr 0x10)      [Auto-Dimming]
         │ [Adafruit 4399: 50mm STEMMA QT-to-QT Daisy-Chain]
         ▼
       SparkFun u-blox SAM-M10Q / MAX-M10S (I2C 0x42)    [GPS Speed, Heading, Elev, Coords, Clock]

Wireless:
Onboard ESP32-C6 (BLE 5.1) ◄═══ Encrypted BLE ═══► OBDLink CX ──► Switched OBD-II Ext ──► L663 OBD-II Port
```

## Notes
- **I2C Address Check:** BNO085 (`0x4A`), VEML7700 (`0x10`), u-blox M10 GPS (`0x42`), display backlight controller (`0x45`), and capacitive touch controller (`0x14` / `0x5D`) have **zero address conflicts**. *(Do not use Adafruit PA1010D over I2C because it shares `0x10` with VEML7700.)*
- **Heated Windshield GPS Note:** Mount the u-blox M10 antenna facing upward under the plastic top shell (not under metal). If the Defender's heated windshield mesh weakens reception with the SAM-M10Q internal patch antenna, swap to the `MAX-M10S` (same `0x42` I2C) with a small external SMA active puck placed in the non-heated frit zone near the rearview mirror.
- **Power Budget:** 8.0" backlight + ESP32-P4/C6 + BNO085 + VEML7700 + u-blox M10 (~25 mW) ≈ **1.1–1.6 A @ 5V** (~5.5–8 W). Plug into a modern Defender USB-C port with a 3A-rated cable.
- **No LiPo Battery:** Do not install an internal 3.7V lithium battery inside a dash-mounted enclosure exposed to summer cabin heat.
