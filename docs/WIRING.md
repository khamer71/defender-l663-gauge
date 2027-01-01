# Internal Wiring & Interconnect Reference

Using the thin-bezel optical-bonded **`Waveshare 8-DSI-TOUCH-A`** (`194.0 × 119.0 mm` cover glass) paired with the compact **`Waveshare ESP32-P4-WIFI6-DB-M`** (`70 × 21 mm`, ESP32-C5 Dual-Band Wi-Fi 6 / BLE 5) tucked behind it inside the **Rev C Ultra-Slim (`33.6 mm` body)** enclosure keeps internal wiring tight and clean: one short MIPI-DSI FPC, low-profile side-exit wiring on 6 header pins (`4×` I2C + `2×` display `5V/GND` to keep header height `≤ 9.5 mm`), and a single STEMMA QT / Qwiic sensor daisy-chain!

```text
Defender Cabin USB-C Port (3A / 15W capable)
   │ (3A-rated 90° USB-C cable exiting bottom of enclosure)
   ▼
Waveshare ESP32-P4-WIFI6-DB-M (70 × 21 mm: ESP32-P4 + ESP32-C5 Dual-Band Wi-Fi 6 / BLE 5)
   ├── 2-Lane MIPI-DSI FPC + Low-Profile 5V/GND ──► Waveshare 8-DSI-TOUCH-A (8.0" 1280×800 Optical-Bonded IPS, I2C Backlight 0x45)
   └── 2×20 GPIO Header (Low-Profile Side-Exit on 3.3V, GND, I2C_NUM_0 SDA=GPIO7 / SCL=GPIO8)
         │ [Low-Profile Side-Exit Sockets or Soldered Base + SparkFun PRT-17912 (150 mm)]
         ▼
       Adafruit BNO085 9-DOF IMU (I2C addr 0x4A)             [Pitch, Roll, Mag Compass]
         │ [SparkFun PRT-17260: 50mm Qwiic Daisy-Chain — 16.6mm clear gap]
         ▼
       SparkFun VEML7700 Lux Sensor (I2C addr 0x10)          [18° Skyward Auto-Dimming]
         │ [SparkFun PRT-17260: 50mm Qwiic Daisy-Chain]
         ▼
       SparkFun u-blox NEO-M9N SMA (I2C addr 0x42, GPS-17285) [GPS Speed, Heading, Elev, Coords, Clock]
         └── SMA Active 3.3V (38mm open -X run) ──► SparkFun GPS-14987 Embedded GNSS Patch (1m, 38 dB LNA)

Wireless:
Onboard ESP32-C5 (BLE 5.1) ◄═══ Encrypted BLE ═══► OBDLink CX ──► Switched OBD-II Ext ──► L663 OBD-II Port
```

## Notes
- **I2C Address Check:** BNO085 (`0x4A`), VEML7700 (`0x10`), u-blox NEO-M9N (`0x42`), display backlight controller (`0x45`), and capacitive touch controller (`0x14` / `0x5D`) have **zero address conflicts**. *(Qwiic and STEMMA QT use identical 4-pin JST-SH 1.0 mm connectors and pinouts; strictly 3.3V power.)*
- **Heated Windshield GPS Note:** The `GPS-14987` active ceramic patch (`45 × 45 × 9 mm`, 38 dB LNA, non-weatherproof indoor-only) connects directly to the NEO-M9N's 3.3 V SMA jack. It seats inside the lower-right internal rear-wall pocket with its ceramic face pointing `-Z` forward through the `2.0 mm` RF-transparent plastic rear wall toward the windshield (secured by flanking M3 retention bosses + 2 floor coax zip-tie loops); if the Defender's heated windshield mesh attenuates lock, pop it out and cut open the flush `0.8 mm` knock-out pocket (`10.5 × 10.0 mm`) on the bottom-right interior wall to pass the SMA Male plug up to the non-heated frit zone beside the rearview mirror.
- **Power Budget:** 8.0" backlight + ESP32-P4/C5 + BNO085 + VEML7700 + NEO-M9N + active GNSS LNA (~35 mA) ≈ **1.1–1.6 A @ 5V** (~5.5–8 W). Plug into a modern Defender USB-C port with a 3A-rated cable.
- **No LiPo Battery:** Do not install an internal 3.7V lithium battery inside a dash-mounted enclosure exposed to summer cabin heat.
