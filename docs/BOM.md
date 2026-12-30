# Purchase List (Bill of Materials)

**Preferred Vendor:** Amazon US (direct manufacturer/distributor links included where Waveshare/Adafruit/SparkFun stock is better or cheaper).
**Status:** Updated for thin-bezel optical-bonded **8.0" `Waveshare 8-DSI-TOUCH-A`** (`186.4 × 119.0 mm`, `6.8 × 5.4 mm` bezel) + **`Waveshare ESP32-P4-WIFI6-DB-M`** (`70 × 21 mm`, ESP32-C5 Dual-Band Wi-Fi 6 / BLE 5).
**Pre-Order Checks:**
1. Hold a **`7.3" × 4.7"`** cardboard cutout up to your Tackform rail to verify sightlines.
2. Verify existing **Tackform ball diameter** (20 mm or 1" recommended) before ordering the AMPS ball plate.
3. Measure exact **90° USB-C cable length** from Tackform rail to Defender cabin USB-C port.

---

## 1. Confirmed Order List

| Category | Item | Exact Model / Spec | Qty | Est. USD | Purchase Links |
| :--- | :--- | :--- | :---: | :---: | :--- |
| Thin-Bezel 8.0" Display | Waveshare `8-DSI-TOUCH-A` | 8.0" `1280 × 800` IPS 10-pt capacitive touch, **optical-bonded 6H toughened glass**, 400 nits, I2C backlight (`0x45`), `186.4 × 119.0 × 11.6 mm` (`6.8 × 5.4 mm` thin bezel). Includes DSI FPC & 5 V power cable. | 1 | ~60–75 | [Waveshare Direct](https://www.waveshare.com/8-dsi-touch-a.htm) / [Waveshare Wiki](https://www.waveshare.com/wiki/8-DSI-TOUCH-A) / [Amazon US Search](https://www.amazon.com/s?k=Waveshare+8-DSI-TOUCH-A) |
| Instant-Boot Compute Board | Waveshare `ESP32-P4-WIFI6-DB-M` | Compact `70 × 21 mm` (`~76 mm` w/ PCB antenna) board w/ pre-soldered 2×20 header: 400 MHz dual-core RISC-V ESP32-P4 (32 MB PSRAM / 32 MB Flash) + **ESP32-C5** (Dual-Band 2.4/5 GHz Wi-Fi 6 / **BLE 5**), 2-lane MIPI-DSI connector, USB-C. | 1 | ~25–35 | [Waveshare Docs](https://docs.waveshare.com/en/ESP32-P4-WIFI6-DB) / [Amazon US Search](https://www.amazon.com/s?k=Waveshare+ESP32-P4-WIFI6-DB-M) |
| Pitch / Roll / Compass IMU | Adafruit BNO085 9-DOF Orientation IMU (STEMMA QT) | Product ID `4754`. Onboard Cortex-M0+ sensor fusion for pitch, roll, and built-in 3-axis magnetometer compass over I2C (`0x4A`). Plug-compatible with SparkFun Qwiic cables. | 1 | ~25–30 | [Adafruit Direct (4754)](https://www.adafruit.com/product/4754) / [DigiKey](https://www.digikey.com/en/products/detail/adafruit-industries-llc/4754/13158225) |
| Ambient Light Sensor | SparkFun Ambient Light Sensor — VEML7700 (Qwiic) | Fixed I2C (`0x10`) ambient light sensor for smooth auto-dimming & Night Trail mode; daisy-chains directly over Qwiic. | 1 | ~6–8 | [SparkFun VEML7700 (Qwiic)](https://www.sparkfun.com/sparkfun-ambient-light-sensor-veml7700-qwiic.html) |
| GPS Module (Heated Windshield Ready) | SparkFun GPS Breakout — NEO-M9N, SMA (Qwiic, `GPS-17285`) | 92-channel u-blox M9 concurrent 4-constellation (GPS/Galileo/GLONASS/BeiDou), I2C `0x42` (zero conflict w/ BNO085 `0x4A`, VEML7700 `0x10`, or display `0x45`), ~2 s hot start w/ backup battery, SMA Female jack w/ 3.3 V active bias. | 1 | ~70–75 | [SparkFun NEO-M9N SMA](https://www.sparkfun.com/sparkfun-gps-breakout-neo-m9n-sma-qwiic.html) / [Amazon US (B09YX6QZFQ)](https://www.amazon.com/SparkFun-Breakout-Configuration-Time-First-Fix/dp/B09YX6QZFQ) |
| GPS Antenna | SparkFun GPS/GNSS Embedded Antenna — 1m SMA (`GPS-14987`) | 3.3–15 V active ceramic patch (`45 × 45 × 9 mm`, 38 dB LNA, 1558–1615 MHz GPS/Galileo/GLONASS/BeiDou), 1 m coax, SMA Male. Mounts inside cabin (case top or non-heated windshield frit zone). | 1 | ~15–20 | [SparkFun GPS-14987](https://www.sparkfun.com/gps-gnss-embedded-antenna-1m-sma.html) |
| BLE OBD-II Dongle | OBDLink CX (Bluetooth 5.1 BLE) | Official STN2120 chip, ~2 KB buffer, BatterySaver™ auto-sleep, enforced BLE bonding/encryption, 3-year warranty. | 1 | ~80 | [Amazon US (B08NFLL3NT)](https://www.amazon.com/dp/B08NFLL3NT) |
| OBD Safeguard | Low-Profile Right-Angle OBD-II Extension w/ Power Switch | Inline physical power switch tucked under lower dash to cleanly disconnect dongle during multi-day parking / camping. | 1 | ~12 | [Amazon US Search](https://www.amazon.com/s?k=OBD2+extension+cable+right+angle+power+switch) |
| I2C / Sensor Cables | SparkFun Qwiic Breadboard Jumper Female (`PRT-17261`, 150 mm) + 2× Qwiic 50 mm (`PRT-17260`) | Connects `ESP32-P4-WIFI6-DB-M` I2C header (`3.3V`, `GND`, `GPIO7` SDA, `GPIO8` SCL) → BNO085 → VEML7700 → NEO-M9N with zero soldering (100% compatible with Adafruit STEMMA QT). Optional extra 100 mm Qwiic (`PRT-14427`) for case routing slack. | 1 + 2 | ~6 | [SparkFun PRT-17261](https://www.sparkfun.com/qwiic-cable-breadboard-jumper-4-pin.html) / [SparkFun PRT-17260](https://www.sparkfun.com/flexible-qwiic-cable-50mm.html) |
| Mount Interface | Tackform AMPS Ball Plate *(VERIFY BALL SIZE)* | 4-hole AMPS (30 × 38 mm) to Tackform ball — **To-Do: verify existing rail ball diameter** (20 mm or 1" recommended). | 1 | ~18–25 | [Amazon US Search (20mm)](https://www.amazon.com/s?k=Tackform+20mm+AMPS+plate) |
| Fasteners | M4 Screws & Hex Nuts + M3 Case Screws + M2.5 Mounting Screws | M4 captive hex nuts for AMPS mount; M3 clamshell screws; M2.5 screws for display/board/sensor standoffs. | 1 set | ~10 | [Amazon US Search](https://www.amazon.com/s?k=M2.5+M3+M4+stainless+screw+nut+assortment) |
| Power Cable | 3A-Rated 90-Degree Right-Angle USB-C Cable *(MEASURE LENGTH)* | Exits straight out bottom of enclosure behind Tackform arm to Defender USB-C port (use 3A/60W-rated cable for 8" backlight draw). | 1 | ~10 | [Amazon US Search](https://www.amazon.com/s?k=90+degree+right+angle+USB+C+60W+cable) |
| Optional Anti-Glare Film | 8" Matte Anti-Glare Screen Protector Film | Optional cut-to-fit matte film if extra glare diffusion is wanted beyond the optical-bonded 6H glass. | 1 | ~8 | [Amazon US Search](https://www.amazon.com/s?k=8+inch+matte+anti+glare+screen+protector) |
| 3D Printing (Prototype) | PLA Filament (Prototyping) | Fast fit-test prototypes on Prusa Core One+ (`~195 × 128 mm` fits single-piece on 250 × 220 mm bed); final material deferred (ASA or CNC aluminum). | ~150 g | On hand | — |

*Tip:* Order the **SparkFun NEO-M9N SMA (`GPS-17285`)**, **Embedded GNSS Antenna (`GPS-14987`)**, **VEML7700 (Qwiic)**, and **Qwiic cables (`PRT-17261`, `PRT-17260`)** in one SparkFun cart; order **Adafruit BNO085 (`4754`)** from DigiKey or Adafruit; and order **`8-DSI-TOUCH-A`** + **`ESP32-P4-WIFI6-DB-M`** together from Waveshare Direct (or PiShop/RobotShop) to save shipping.

---

## 2. Running Budget Estimate

- **Confirmed Total (Thin-Bezel 8" Optical-Bonded Panel + `ESP32-P4-WIFI6-DB-M` + BNO085 + SparkFun VEML7700 + NEO-M9N SMA + `GPS-14987` Antenna + OBDLink CX + Mount + Cables):** ~337–386 USD *(excluding optional 8 USD matte film)*
