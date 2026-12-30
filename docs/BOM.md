# Purchase List (Bill of Materials)

**Preferred Vendor:** Amazon US (direct manufacturer/distributor links included where Waveshare/Adafruit/SparkFun stock is better or cheaper).
**Status:** Updated for thin-bezel optical-bonded **8.0" `Waveshare 8-DSI-TOUCH-A`** (`186.4 × 119.0 mm`, `6.8 × 5.4 mm` bezel) + **`Waveshare ESP32-P4-WIFI6-M`** (`71 × 21 mm`).
**Pre-Order Checks:**
1. Hold a **`7.3" × 4.7"`** cardboard cutout up to your Tackform rail to verify sightlines.
2. Verify existing **Tackform ball diameter** (20 mm or 1" recommended) before ordering the AMPS ball plate.
3. Measure exact **90° USB-C cable length** from Tackform rail to Defender cabin USB-C port.

---

## 1. Confirmed Order List

| Category | Item | Exact Model / Spec | Qty | Est. USD | Purchase Links |
| :--- | :--- | :--- | :---: | :---: | :--- |
| Thin-Bezel 8.0" Display | Waveshare `8-DSI-TOUCH-A` | 8.0" `1280 × 800` IPS 10-pt capacitive touch, **optical-bonded 6H toughened glass**, 400 nits, I2C backlight (`0x45`), `186.4 × 119.0 × 11.6 mm` (`6.8 × 5.4 mm` thin bezel). Includes DSI FPC & 5 V power cable. | 1 | ~60–75 | [Waveshare Direct](https://www.waveshare.com/8-dsi-touch-a.htm) / [Waveshare Wiki](https://www.waveshare.com/wiki/8-DSI-TOUCH-A) / [Amazon US Search](https://www.amazon.com/s?k=Waveshare+8-DSI-TOUCH-A) |
| Instant-Boot Compute Board | Waveshare `ESP32-P4-WIFI6-M` (SKU `31647`) | Compact `71 × 21 mm` board w/ pre-soldered 2×20 header: 400 MHz dual-core RISC-V ESP32-P4 (32 MB PSRAM / 32 MB Flash) + ESP32-C6 (Wi-Fi 6 / **BLE 5**), 2-lane MIPI-DSI connector, USB-C. | 1 | ~25–35 | [Waveshare Docs](https://docs.waveshare.com/en/ESP32-P4-WIFI6) / [PiShop US](https://www.pishop.us/) / [Amazon US Search](https://www.amazon.com/s?k=Waveshare+ESP32-P4-WIFI6-M) |
| Pitch / Roll / Compass IMU | Adafruit BNO085 9-DOF Orientation IMU (STEMMA QT) | Product ID 4754. Onboard Cortex-M0+ sensor fusion for pitch, roll, and built-in 3-axis magnetometer compass over I2C (`0x4A`). | 1 | ~25 | [Adafruit Direct (4754)](https://www.adafruit.com/product/4754) / [DigiKey](https://www.digikey.com/en/products/detail/adafruit-industries-llc/4754/13158225) / [Amazon US Search](https://www.amazon.com/s?k=Adafruit+BNO085+STEMMA+QT) |
| Ambient Light Sensor | Adafruit VEML7700 Lux Sensor (STEMMA QT) | Product ID 4162. High-precision I2C ambient light sensor (`0x10`) for smooth auto-dimming & Night Trail mode; daisy-chains off BNO085. | 1 | ~6 | [Adafruit Direct (4162)](https://www.adafruit.com/product/4162) / [Amazon US Search](https://www.amazon.com/s?k=Adafruit+VEML7700+STEMMA+QT) |
| GPS Module (Heated Windshield Ready) | SparkFun GPS Breakout — u-blox SAM-M10Q (Qwiic) *(or MAX-M10S w/ SMA ext. antenna)* | Multi-constellation GPS/Galileo/GLONASS/BeiDou, I2C `0x42` (zero conflict w/ BNO085 `0x4A`, VEML7700 `0x10`, or display `0x45`), ~1 s hot start. Test SAM-M10Q behind heated glass first; MAX-M10S adds external SMA puck option if attenuated. | 1 | ~40–45 | [SparkFun SAM-M10Q](https://www.sparkfun.com/products/21834) / [SparkFun MAX-M10S](https://www.sparkfun.com/products/18037) / [Amazon US Search](https://www.amazon.com/s?k=SparkFun+u-blox+M10+Qwiic+GPS) |
| BLE OBD-II Dongle | OBDLink CX (Bluetooth 5.1 BLE) | Official STN2120 chip, ~2 KB buffer, BatterySaver™ auto-sleep, enforced BLE bonding/encryption, 3-year warranty. | 1 | ~80 | [Amazon US (B08NFLL3NT)](https://www.amazon.com/dp/B08NFLL3NT) |
| OBD Safeguard | Low-Profile Right-Angle OBD-II Extension w/ Power Switch | Inline physical power switch tucked under lower dash to cleanly disconnect dongle during multi-day parking / camping. | 1 | ~12 | [Amazon US Search](https://www.amazon.com/s?k=OBD2+extension+cable+right+angle+power+switch) |
| I2C / Sensor Cables | STEMMA QT to Female Jumper (10–15 cm) + 2× STEMMA QT-to-QT Daisy-Chain (50 mm) | Connects `ESP32-P4-WIFI6-M` I2C header -> BNO085 -> VEML7700 -> u-blox M10 GPS with zero soldering (Adafruit IDs 4397 & 2× 4399). | 1 + 2 | ~5 | [Adafruit (4397)](https://www.adafruit.com/product/4397) / [Adafruit (4399)](https://www.adafruit.com/product/4399) / [Amazon US Search](https://www.amazon.com/s?k=STEMMA+QT+Qwiic+cable+kit) |
| Mount Interface | Tackform AMPS Ball Plate *(VERIFY BALL SIZE)* | 4-hole AMPS (30 × 38 mm) to Tackform ball — **To-Do: verify existing rail ball diameter** (20 mm or 1" recommended). | 1 | ~18–25 | [Amazon US Search (20mm)](https://www.amazon.com/s?k=Tackform+20mm+AMPS+plate) |
| Fasteners | M4 Screws & Hex Nuts + M3 Case Screws + M2.5 Mounting Screws | M4 captive hex nuts for AMPS mount; M3 clamshell screws; M2.5 screws for display/board/sensor standoffs. | 1 set | ~10 | [Amazon US Search](https://www.amazon.com/s?k=M2.5+M3+M4+stainless+screw+nut+assortment) |
| Power Cable | 3A-Rated 90-Degree Right-Angle USB-C Cable *(MEASURE LENGTH)* | Exits straight out bottom of enclosure behind Tackform arm to Defender USB-C port (use 3A/60W-rated cable for 8" backlight draw). | 1 | ~10 | [Amazon US Search](https://www.amazon.com/s?k=90+degree+right+angle+USB+C+60W+cable) |
| Optional Anti-Glare Film | 8" Matte Anti-Glare Screen Protector Film | Optional cut-to-fit matte film if extra glare diffusion is wanted beyond the optical-bonded 6H glass. | 1 | ~8 | [Amazon US Search](https://www.amazon.com/s?k=8+inch+matte+anti+glare+screen+protector) |
| 3D Printing (Prototype) | PLA Filament (Prototyping) | Fast fit-test prototypes on Prusa Core One+ (`~195 × 128 mm` fits single-piece on 250 × 220 mm bed); final material deferred (ASA or CNC aluminum). | ~150 g | On hand | — |

*Tip:* Order the **BNO085 (4754)**, **VEML7700 (4162)**, **STEMMA QT to female jumper (4397)**, and **2× 50 mm daisy-chain cables (4399)** in one Adafruit or DigiKey cart, and order **`8-DSI-TOUCH-A`** + **`ESP32-P4-WIFI6-M`** together from Waveshare Direct (or PiShop/RobotShop) to save shipping.

---

## 2. Running Budget Estimate

- **Confirmed Total (Thin-Bezel 8" Optical-Bonded Panel + `ESP32-P4-WIFI6-M` + Sensors + u-blox M10 GPS + OBDLink CX + Mount + Cables):** ~291–328 USD *(excluding optional 8 USD matte film or 12 USD external SMA GPS puck if heated windshield needs it)*
