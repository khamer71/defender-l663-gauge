# Purchase List (Bill of Materials)

**Preferred Vendor:** Amazon US (direct manufacturer/distributor links included where Waveshare/Adafruit/SparkFun stock is better or cheaper).
**Status:** Hardware ordered; prototype enclosure CAD (`Build123d` Rev B, `211.6 × 136.6 mm`) & assembly blueprint complete for **8.0" `Waveshare 8-DSI-TOUCH-A`** (`194.0 × 119.0 mm` cover glass) + **`Waveshare ESP32-P4-WIFI6-DB-M`** (`70 × 21 mm`, ESP32-C5 Dual-Band Wi-Fi 6 / BLE 5).
**Pre-Print / Bring-Up Checks:**
1. Hold an **`8.3" × 5.4"` (`212 × 137 mm`)** cardboard cutout up to your Tackform rail to verify sightlines.
2. **Tackform ball diameter confirmed:** `20 mm` (from existing `Tackform 5" Long 20mm Ball` rail).
3. Caliper-verify the `8-DSI-TOUCH-A` glass/VA dimensions on arrival before printing final ASA shells.

---

## 1. Confirmed Order List

| Category | Item | Exact Model / Spec | Qty | Est. USD | Purchase Links |
| :--- | :--- | :--- | :---: | :---: | :--- |
| Thin-Bezel 8.0" Display | Waveshare `8-DSI-TOUCH-A` | 8.0" `1280 × 800` IPS 10-pt capacitive touch, **optical-bonded 6H toughened glass**, 400 nits, I2C backlight (`0x45`), `194.0 × 119.0 × 11.6 mm` cover glass (`172.82 × 108.24 mm` VA). Includes DSI FPC & 5 V power cable. | 1 | ~60–85 | [Waveshare Direct](https://www.waveshare.com/8-dsi-touch-a.htm) / [Waveshare Wiki](https://www.waveshare.com/wiki/8-DSI-TOUCH-A) / [Amazon US Search](https://www.amazon.com/s?k=Waveshare+8-DSI-TOUCH-A) |
| Instant-Boot Compute Board | Waveshare `ESP32-P4-WIFI6-DB-M` | Compact `70 × 21 mm` (`~76 mm` w/ PCB antenna) board w/ pre-soldered 2×20 header: 400 MHz dual-core RISC-V ESP32-P4 (32 MB PSRAM / 32 MB Flash) + **ESP32-C5** (Dual-Band 2.4/5 GHz Wi-Fi 6 / **BLE 5**), 2-lane MIPI-DSI connector, USB-C. | 1 | ~25–35 | [Waveshare Docs](https://docs.waveshare.com/en/ESP32-P4-WIFI6-DB) / [Amazon US Search](https://www.amazon.com/s?k=Waveshare+ESP32-P4-WIFI6-DB-M) |
| Pitch / Roll / Compass IMU | Adafruit BNO085 9-DOF Orientation IMU (STEMMA QT) | Product ID `4754`. Onboard Cortex-M0+ sensor fusion for pitch, roll, and built-in 3-axis magnetometer compass over I2C (`0x4A`). Plug-compatible with SparkFun Qwiic cables. | 1 | ~25–30 | [Adafruit Direct (4754)](https://www.adafruit.com/product/4754) / [DigiKey](https://www.digikey.com/en/products/detail/adafruit-industries-llc/4754/13158225) |
| Ambient Light Sensor | SparkFun Ambient Light Sensor — VEML7700 (Qwiic) | Fixed I2C (`0x10`) ambient light sensor for smooth auto-dimming & Night Trail mode; daisy-chains directly over Qwiic. | 1 | ~6–8 | [SparkFun VEML7700 (Qwiic)](https://www.sparkfun.com/sparkfun-ambient-light-sensor-veml7700-qwiic.html) |
| GPS Module (Heated Windshield Ready) | SparkFun GPS Breakout — NEO-M9N, SMA (Qwiic, `GPS-17285`) | 92-channel u-blox M9 concurrent 4-constellation (GPS/Galileo/GLONASS/BeiDou), I2C `0x42` (zero conflict w/ BNO085 `0x4A`, VEML7700 `0x10`, or display `0x45`), ~2 s hot start w/ backup battery, SMA Female jack w/ 3.3 V active bias. | 1 | ~70–75 | [SparkFun NEO-M9N SMA](https://www.sparkfun.com/sparkfun-gps-breakout-neo-m9n-sma-qwiic.html) / [Amazon US (B09YX6QZFQ)](https://www.amazon.com/SparkFun-Breakout-Configuration-Time-First-Fix/dp/B09YX6QZFQ) |
| GPS Antenna | SparkFun GPS/GNSS Embedded Antenna — 1m SMA (`GPS-14987`) | 3.3–15 V active ceramic patch (`45 × 45 × 9 mm`, 38 dB LNA, 1558–1615 MHz GPS/Galileo/GLONASS/BeiDou), 1 m coax, SMA Male. Seats in internal rear-wall pocket (or routes to non-heated windshield frit zone). | 1 | ~96 | [SparkFun GPS-14987](https://www.sparkfun.com/gps-gnss-embedded-antenna-1m-sma.html) |
| BLE OBD-II Dongle | OBDLink CX (Bluetooth 5.1 BLE) | Official STN2120 chip, ~2 KB buffer, BatterySaver™ auto-sleep, enforced BLE bonding/encryption, 3-year warranty. | 1 | ~80 | [Amazon US (B08NFLL3NT)](https://www.amazon.com/dp/B08NFLL3NT) |
| OBD Safeguard | Low-Profile Right-Angle OBD-II Extension w/ Power Switch | Inline physical power switch tucked under lower dash to cleanly disconnect dongle during multi-day parking / camping. | 1 | ~12 | [Amazon US Search](https://www.amazon.com/s?k=OBD2+extension+cable+right+angle+power+switch) |
| I2C / Sensor Cables | SparkFun Flexible Qwiic Breadboard Jumper (`PRT-17912`, 150 mm, w/ 4× F-F Dupont on hand) + 2× Qwiic 50 mm (`PRT-17260`) | Connects `ESP32-P4-WIFI6-DB-M` I2C header (`3.3V`, `GND`, `GPIO7` SDA, `GPIO8` SCL) → BNO085 → VEML7700 → NEO-M9N (100% compatible with Adafruit STEMMA QT; female-jumper direct alternative is SparkFun `CAB-17261`). | 1 + 2 | ~5 | [SparkFun PRT-17912](https://www.sparkfun.com/qwiic-cable-breadboard-jumper-4-pin.html) / [SparkFun PRT-17260](https://www.sparkfun.com/flexible-qwiic-cable-50mm.html) |
| Mount Interface | Tackform 20 mm AMPS Ball Plate | 4-hole AMPS (30 × 38 mm) to **20 mm** Tackform ball (confirmed against existing rail). | 1 | ~25–30 | [Amazon US Search (20mm)](https://www.amazon.com/s?k=Tackform+20mm+AMPS+plate) |
| Fasteners & Inserts | `4× M4 × 16` Bolts & Hex Nuts + `6× M3 × 12` SHCS & `6× M3 × 4` Heat-Set Inserts + `4× M2.5 × 5` + `8× M3 × 5` | Captive M4 hex nuts for AMPS mount; M3 × 12 clamshell screws + brass heat-set inserts; M2.5 × 5 for BNO085; M3 × 5 for NEO-M9N & retention straps. | 1 set | ~12 | [Amazon US Search](https://www.amazon.com/s?k=M2.5+M3+M4+stainless+screw+nut+assortment) |
| Power Cable | 3A-Rated 90-Degree Right-Angle USB-C Cable | Exits straight out bottom recessed slot behind Tackform arm to Defender USB-C port (use 3A/60W-rated cable for 8" backlight draw). | 1 | ~10 | [Amazon US Search](https://www.amazon.com/s?k=90+degree+right+angle+USB+C+60W+cable) |
| Optional Anti-Glare Film | 8" Matte Anti-Glare Screen Protector Film | Optional cut-to-fit matte film if extra glare diffusion is wanted beyond the optical-bonded 6H glass. | 1 | ~8 | [Amazon US Search](https://www.amazon.com/s?k=8+inch+matte+anti+glare+screen+protector) |
| 3D Printing (Prototype) | PLA Filament (Prototyping; ASA for Final) | Single-piece fit on Prusa Core One+ (`211.6 × 136.6 mm` on `250 × 220 mm` bed, ~300–350 g total for both halves at 4 perimeters / 20% Gyroid); ASA recommended for summer dash heat. | ~330 g | On hand | — |

*Tip:* Order the **SparkFun NEO-M9N SMA (`GPS-17285`)**, **Embedded GNSS Antenna (`GPS-14987`)**, **VEML7700 (`SEN-29211`)**, and **Qwiic cables (`CAB-17261` or `PRT-17912`, `PRT-17260`)** in one SparkFun cart; order **Adafruit BNO085 (`4754`)** from DigiKey or Adafruit; and order **`8-DSI-TOUCH-A`** + **`ESP32-P4-WIFI6-DB-M`** together from Waveshare Direct (or Amazon US).

---

## 2. Running Budget Estimate

- **Confirmed Total (Thin-Bezel 8" Optical-Bonded Panel + `ESP32-P4-WIFI6-DB-M` + BNO085 + SparkFun VEML7700 + NEO-M9N SMA + `GPS-14987` Antenna + OBDLink CX + 20 mm AMPS Mount + Fasteners & Cables):** ~417–475 USD *(excluding optional 8 USD matte film)*
