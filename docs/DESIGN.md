# Finalized Design & Decisions

**Project:** Custom Touch Panel Gauge Cluster for Land Rover Defender L663
**Vehicle:** Land Rover Defender 110 X-Dynamic SE (P400 3.0L I6 MHEV, US Spec, Heated Windshield)
**Reference Inspiration:** [GhostGaragePL](https://ghostgaragepl.com/) custom touch gauge pods
**Status:** Design Locked, Software & **Rev C Ultra-Slim** Prototype Enclosure CAD Complete (`8-DSI-TOUCH-A` + `ESP32-P4-WIFI6-DB-M`; L663 OEM LVGL v9 UI, ESP-IDF Firmware, Hotspot-Only OTA, Hook-and-Swing Build123d STL/STEP & Automated Tests Passing) — Ready for Hardware Arrival & Bench Bring-Up

---

## 1. Confirmed Architecture & Decisions

### Baseline Constraints
- **Vehicle:** US-spec Land Rover Defender 110 X-Dynamic SE (P400 3.0L I6 MHEV, heated windshield).
- **Zero Custom Vehicle Wiring:** Powered via an existing cabin USB-C port; vehicle telemetry over **Bluetooth Low Energy (BLE)** via an L663-compatible OBD-II dongle.
- **Mounting System:** Mounted to Ken's existing **20 mm Tackform rail** via our custom enclosure using the standard **4-hole AMPS pattern (30 × 38 mm)** with captive M4 hex nuts bolted to a **20 mm Tackform AMPS metal ball plate** (confirmed 20 mm ball from Ken's Tackform rail).

### Locked Hardware & Subsystem Decisions
- **Issue #1 — Display & Compute (DECIDED — Thin-Bezel Optical-Bonded 8.0"):**
  - **Display Panel:** **Waveshare `8-DSI-TOUCH-A`** — **8.0" `1280 × 800` IPS 10-point capacitive touchscreen** with **optical-bonded 6H toughened glass** (400 cd/m², software I2C backlight dimming at `0x45`, official `esp_lcd_jd9365_8` ESP-IDF driver).
  - **Thin-Bezel Footprint:** `194.0 × 119.0 × 11.6 mm` (`7.64" × 4.69"` cover glass; `6.80" × 4.26"` / `172.82 × 108.24 mm` active area) — only **`10.6 mm` left/right** and **`5.4 mm` top/bottom** bezel (optical-bonded glass; cuts `11.0 mm` width and `21.5 mm` height vs. the chunky `205 × 140.5 mm` all-in-one).
  - **Compute Board:** **Waveshare `ESP32-P4-WIFI6-DB-M`** (compact `70 × 21 mm` stick, `~76 mm` w/ PCB antenna, pre-soldered 2×20 header, **400 MHz dual-core RISC-V ESP32-P4**, 32 MB PSRAM / 32 MB Flash, onboard **ESP32-C5** for Dual-Band 2.4/5 GHz Wi-Fi 6 & **BLE 5**, native 2-lane MIPI-DSI connector, USB-C, ~2–3 s instant boot, safe hard USB power-off). Tucks cleanly behind the panel inside our custom case via a short internal MIPI-DSI FPC + 5 V jumper.
- **Issue #2 — Pitch, Roll & Compass IMU (DECIDED):**
  - **Sensor:** **Adafruit BNO085 9-DOF Orientation IMU (STEMMA QT, Product ID `4754`)** wired over **I2C** (`0x4A`, no-solder STEMMA QT-to-female-jumper cable onto the `ESP32-P4-WIFI6-DB-M` GPIO header).
  - **Capabilities:** Onboard Cortex-M0+ hardware sensor fusion delivers vibration-resistant **pitch, roll, AND magnetic compass heading** (3-axis magnetometer built into BNO085 — no separate compass module required). Wired over **I2C** to keep full magnetometer/compass access enabled.
  - **Calibration:** One-tap **"ZERO LEVEL"** touch button on Off Road page + dedicated **Compass Calibration Mode** modal on Diagnostics (360° open-lot turn with live `0/3 → 3/3` accuracy indicator).
- **GPS Module (ADDED — Heated Windshield Ready):**
  - **Sensor:** **SparkFun GPS Breakout — u-blox NEO-M9N, SMA (Qwiic, `GPS-17285`, I2C `0x42`)** — 92-channel concurrent 4-constellation GPS/Galileo/GLONASS/BeiDou with onboard rechargeable backup battery (~2 s hot start), daisy-chained directly on the Qwiic/STEMMA QT I2C chain (zero soldering, zero I2C conflict with BNO085 `0x4A`, VEML7700 `0x10`, or display backlight `0x45`).
  - **Active Antenna (`GPS-14987`):** Paired with **SparkFun GPS/GNSS Embedded Antenna — 1m SMA (`GPS-14987`, `45 × 45 × 9 mm`, 3.3–15 V active 38 dB LNA)** powered directly from the NEO-M9N SMA bias; seats inside a dedicated **internal rear-wall pocket (`46.0 × 46.0 mm`)** with its ceramic face pointing `-Z` through the RF-transparent rear wall toward the windshield (secured by flanking M3 retention-strap bosses), with a bottom-edge exit option to route its 1 m coax to the non-heated frit zone beside the rearview mirror if heated windshield mesh attenuates reception.
  - **Features Unlocked:** Header clock (12H/24H toggle on Diagnostics), selectable **GPS Speed (0–150 mph, 70 mph at 12 o'clock)** & **GPS Heading (360° Compass Rose)** dials on On Road, **GPS Heading** stacked directly under **Mag Compass**, **Elevation (FT)**, and a bottom **GPS Coordinates, Fix & GPS Speed** strip on Off Road.
- **Issue #3 — BLE OBD-II Dongle & L663 Sleep Safeguard (DECIDED):**
  - **Dongle:** **OBDLink CX** (`B08NFLL3NT`, BLE 5.1, official STN2120 chip, ~2 KB internal buffer, BatterySaver™ auto-sleep, enforced BLE bonding/encryption, 3-year warranty). NimBLE firmware negotiates max 247-byte BLE MTU, handles automatic Just Works bonding (+ `123456` passkey fallback), and exposes a **`RE-PAIR / FORGET BLE`** button in Diagnostics.
  - **Battery Safeguard:** **Low-profile right-angle OBD-II extension cable with inline physical power switch** tucked under the lower dash — leave ON for daily driving, flick OFF for multi-day parking or camping.
- **Issue #4 — P400 Telemetry, Pages & Warnings (DECIDED — Full Spec in `docs/UI_SPEC.md`):**
  - **Units:** **US Imperial everywhere** (°F, PSI, mph, FT, V, %, °).
  - **Alerts & Save Flow:** L663 OEM warning visuals (cyan Cold / hollow outlined-red Watch / solid-red Danger ring sectors behind crisp white numerals; `▲ CAUTION` / `⚠ ALERT` only shown when triggered; no "NORMAL" clutter). Threshold changes apply immediately for the current drive and reveal **`MAKE DEFAULT`** / **`REVERT`** buttons (persisting to NVS flash only on explicit save, plus `RESTORE FACTORY DEFAULTS`).
  - **Settings & Defaults (Diagnostics):** **`AUTO-DIM`** toggle (default unselected = **OFF**; selected = **ON**), **`24H`** clock toggle (default **12-Hour**), **`COMPASS CAL`** modal, **`OTA`** toggle (default **OFF**; opens a centered ~30% screen `"DO NOT FLASH WHILE DRIVING"` safety modal with `DISMISS` & `TURN OTA OFF`), and **`RE-PAIR / FORGET BLE`** button.
  - **Default P400 / ZF 8HP Thermal & Attitude Thresholds:**
    - **Engine Oil:** Normal ~195–230°F | Watch/Warning **240°F+** | Danger/Stop **275°F+**
    - **Coolant:** Normal ~195–225°F | Watch/Warning **230°F+** | Danger/Stop **248°F+**
    - **Transmission (ZF 8HP):** Normal ~175–215°F | Watch/Warning **225°F+** | Danger/Stop **250°F+**
    - **12V System:** Low Caution **12.6 V** / Low Danger **12.2 V** | High Caution **14.8 V** / High Danger **15.0 V**
    - **Off Road Pitch & Roll:** Caution **24°+** | Alert **30°+** (both user-adjustable on Diagnostics tab)
  - **Swipeable 3-Page Layout (`1280 × 800`, Header Clock on Every Screen) + Tap-to-Swap Gauges:**
    1. **Page 1 — ON ROAD (`3 × 2` 6-Gauge Pure Analog Cluster):** 6 circular 270° L663 OEM analog dials (flat-black outer tick ring, open-ended half-oval major ticks, cyan Cold / hollow outlined-red Watch / solid-red Danger ring sectors behind crisp white numerals, empty bottom 6 o'clock cutout, centered unit inside thin inner circle, bottom-right source tags) — **`Coolant` (°F)**, **`Oil` (°F)**, **`Trans` (°F)**, **`12V` (V)**, **`Boost` (PSI)**, and **`Engine Load` (%)** (tap any gauge to swap with **`48V SOC` (%)**, **`Intake` (°F)**, **`GPS Speed` (0–150 mph, 70 mph at 12 o'clock)**, or **`GPS Heading` (360° Compass Rose)**). Rearranging any number of gauges enters an unobtrusive unsaved state showing **`SAVE DEFAULT`** / **`REVERT`** right in the top bar (zero obstruction of the dials), plus a `FACTORY 6` reset inside the gauge picker.
    2. **Page 2 — OFF ROAD:** Large **Artificial Horizon** (L663 flat-black roll ring w/ red `0°` half-oval marker, hollow outlined-red Watch & solid-red Danger roll/pitch bands out to `±45°` behind all-white ticks & numerals) + `PITCH`/`ROLL`/`ZERO LEVEL` (persisted to NVS), right column stacking **Mag Compass** + **GPS Heading** + **Elevation (FT)** above **Trail Thermal & Stress Markers**, plus a full-width bottom **GPS Coordinates, Fix & GPS Speed** bar.
    3. **Page 3 — DIAGNOSTICS:** Read/Clear Trouble Codes (DTCs), editable warning thresholds w/ `MAKE DEFAULT` & `REVERT`, `AUTO-DIM` / `24H` / `COMPASS CAL` / `OTA` / `RE-PAIR / FORGET BLE` controls.
- **Issue #5 — Software Stack, Repo & Visual Theme (DECIDED):**
  - **Visual Theme:** **OEM Defender L663 Interactive Driver Display** (single unified Day palette with shape-distinct hollow Watch vs. solid Danger) + **Night Trail** override.
  - **Private GitHub Repository (Public-Ready Structure):** Hosted in Ken's GitHub account (`docs/`, `cad/`, `ui/`, `tests/`, `sim/`, `firmware/`, `tools/`):
    - `sim/web_preview/` — Zero-install calibrated 1:1 physical-scale interactive browser prototype.
    - `ui/` — Pure **LVGL v9** C screens shared identically between **Headless Automated C Test Suite (`tests/`)**, **Native Windows Win32 LVGL v9 Simulator (`sim/lvgl_sdl/`)**, and **ESP-IDF ESP32-P4 firmware (`firmware/`)**.
    - `tools/` — Python **ELM327 / OBDLink CX mock server** & **P400 PID prober** for bench testing.
- **Issue #6 — Power Delivery, Cable Routing & Auto-Dimming (DECIDED):**
  - **Cable & Power:** **3A-rated 90° right-angle USB-C cable exiting straight out the bottom** of the enclosure, tucked cleanly behind the Tackform arm to a **Defender cabin USB-C port** (8" draw ~1.1–1.6 A at 5 V; avoid 1 A USB-A ports).
  - **Ambient Light Auto-Dimming:** **SparkFun Ambient Light Sensor — VEML7700 (Qwiic, I2C `0x10`)** daisy-chained directly off the BNO085 via a 50 mm Qwiic cable (`16.6 mm` clear board gap), mounted face-down on an **`18°` skyward ramp** looking up and forward through a **`Ø7 → Ø12 mm` 45°-flared rear optical window (`~72°` FOV)** well above the Tackform AMPS plate. Smoothly auto-dims backlight at dusk/tunnels/garages and auto-switches to Night Trail mode, with single-tap manual Day/Night override.
- **Issue #7 — Enclosure Prototyping & CNC-Ready Manufacturing Path (DECIDED — Rev C Ultra-Slim):**
  - **Prototyping:** Fast fit-test iterations printed in **PLA** on the **Prusa Core One+** (`211.6 × 136.6 × 33.6 mm` ultra-slim main body, `40.6 mm` overall incl. `7.0 mm` `16.3°` snag-free slanted glare brow, 45° FDM-friendly front bezel bevels, and centered forward-facing **`"Sledge Hamer Designs"`** bas-relief — fits single-piece on the `250 × 220 mm` bed). Uses **OEM Hook-and-Swing closure (zero brass heat-set inserts!)**: `3×` rigid top L-hooks (`2.8 mm` neck + `1.0 mm` root gusset, `54.5°` anti-cam-out catch) + `2×` chamfered lower alignment pins + **`2×` bottom `M3 × 12 mm` SHCS** into drop-in captive M3 hex nuts (`4.4 mm` full engagement), plus `4× M4 × 16 mm` captive hex nut pockets (`30 × 38 mm` AMPS). Rear housing prints **100% support-free** (`≤ 38.8°` loft incl. all 4 corners + `0.4 mm` sacrificial screw-seat bridges) and houses `ESP32-P4-WIFI6-DB-M` (low-profile side-exit 6-pin wiring), `BNO085`, `18°` `VEML7700` ramp, `NEO-M9N SMA` (`37.9 mm` open `-X` SMA run), internal `GPS-14987` pocket + 2 floor coax zip-tie loops, and a flush `0.8 mm` (`10.5 × 10.0 mm`) SMA knock-out pocket.
  - **Glare Brow & Anti-Glare:** Integrated **`7.0 mm` `16.3°` slanted top sun-visor / glare brow** (`3.2 mm` wall, 45° beveled crest) on the front bezel (paired with the optical-bonded 6H glass of the `8-DSI-TOUCH-A`, plus optional matte film if desired).
  - **Final Material (Deferred):** Keep CAD **3-axis CNC-friendly** (≥2 mm internal radii, planar split) in parametric **Build123d (`cad/defender_enclosure.py`)** exporting watertight **`.stl`** deliverables for PrusaSlicer and **`.step`** if outsourced later to CNC anodized aluminum (retaining an RF-transparent rear shell over the ESP32-C5 & GPS-14987 antennas).

---

## 2. Decision Tracker

| # | Decision Topic | Status | Final Decision |
| :---: | :--- | :---: | :--- |
| 1 | Display Form Factor & Compute Platform | **Decided** | **Waveshare `8-DSI-TOUCH-A`** (8.0" `1280×800` optical-bonded thin bezel `194.0×119.0 mm` cover glass, `10.6×5.4 mm` border, 400 nits) + **`ESP32-P4-WIFI6-DB-M`** (`70×21 mm`, ~2–3 s instant boot, ESP32-C5 BLE 5 / Dual-Band Wi-Fi 6) |
| 2 | Pitch, Roll & Compass IMU (+ GPS) | **Decided** | Adafruit BNO085 9-DOF IMU (`4754`, I2C `0x4A`) + SparkFun u-blox NEO-M9N SMA GPS (`GPS-17285`, Qwiic `0x42`) + `GPS-14987` 1m active SMA patch antenna |
| 3 | BLE OBD-II Dongle & L663 Sleep Safeguard | **Decided** | OBDLink CX (`B08NFLL3NT`) + low-profile right-angle OBD-II extension cable with inline physical power switch |
| 4 | Target P400 Telemetry, PIDs & Screen Pages | **Decided** | US units; `1280×800` 3 swipeable pages (**ON ROAD** 3×2 6-Gauge L663 OEM Pure Analog w/ non-intrusive Save Default flow; **OFF ROAD** Artificial Horizon Pitch/Roll + Compass/GPS Heading + Elevation + Coords + Stress/Temps; **DIAGNOSTICS** w/ Re-Pair BLE); full spec in `docs/UI_SPEC.md` |
| 5 | Firmware / Software Stack & Visual Theme | **Decided** | OEM Defender L663 (+ Night Trail); private GitHub repo (`docs/`, `cad/`, shared LVGL `ui/`, `tests/` C & Python suites, native Windows Win32 + browser simulators, ESP-IDF firmware, ELM327 mock & PID prober, Wi-Fi OTA) |
| 6 | Cabin USB Power, Cable Routing & Dimming | **Decided** | 3A 90° USB-C cable exiting straight out the bottom to Defender USB-C port (~1.1–1.6 A); daisy-chained SparkFun VEML7700 Qwiic lux sensor (`0x10`) for auto-dimming |
| 7 | Enclosure Prototyping & Manufacturing | **Decided** | Prototype in PLA on Core One+ (**Rev C Ultra-Slim:** `211.6×136.6×33.6 mm` body, `40.6 mm` w/ `7 mm` `16.3°` slanted brow, 45° bevels, `"Sledge Hamer Designs"` bas-relief; Hook-and-Swing w/ `3×` top hooks + `2×` bottom M3 captive nuts, zero heat-set inserts; `≤38.8°` support-free rear; `18°` VEML7700 ramp w/ flared optical port; captive M4 AMPS; internal `GPS-14987` pocket) |

---

## 3. Ken's Pre-Order & Build To-Do List

- [ ] **Cardboard Dash Sightline Check (`8.3" × 5.4"` outer case / `7.6" × 4.7"` glass):** Hold a template on the Defender's Tackform rail to verify windshield sightline and Pivi Pro clearance.
- [x] **Verify Tackform Rail Ball Diameter:** Confirmed **20 mm** Tackform rail ball from Ken's order (`20 mm` AMPS metal ball plate ordered).
- [ ] **Verify Target Cabin USB-C Port & Cable Length:** Confirm your chosen Defender USB-C port (3 A capable) powers down ~10–15 min after locking, and measure cable length from the Tackform rail.
- [x] **Build Native LVGL C UI + Automated Test Suite + Desktop Simulator:** Translate `docs/UI_SPEC.md` into `ui/`, run headless C & parser tests until 100% pass, verify screenshots & interactive Win32 simulator, and push to Ken's private GitHub repo.
- [x] **Order Confirmed Hardware** from `docs/BOM.md` (`8-DSI-TOUCH-A` + `ESP32-P4-WIFI6-DB-M` + sensors + OBDLink CX).
- [x] **Prototype Enclosure CAD & Assembly Blueprint (`cad/`, `docs/ASSEMBLY.md`):** Modeled **Rev C Ultra-Slim** two-piece Hook-and-Swing clamshell in Build123d (`211.6 × 136.6 × 33.6 mm` body / `40.6 mm` w/ `7 mm` slanted brow, 45° bevels, `"Sledge Hamer Designs"` bas-relief, `3×` top rigid hooks + `2×` bottom captive M3 nuts, `18°` VEML7700 ramp, re-spaced boards), passed adversarial QA (`0.0 mm³` interference, `0` FDM DFM findings on rear housing, `2/2` bottom fasteners `passed = True`), and exported printable `.stl` + `.step` files.
- [ ] **Caliper-Verify & PLA Test-Print on Prusa Core One+:** Spot-check delivered `8-DSI-TOUCH-A` cover glass & rear PCB dimensions against `cad/defender_enclosure.py`, regenerate if needed, and test-print in PLA.
- [ ] **Bench Hardware Bring-Up:** Connect `8-DSI-TOUCH-A` to `ESP32-P4-WIFI6-DB-M` via MIPI-DSI FPC + 5 V cable, plug BNO085 + SparkFun VEML7700 + NEO-M9N SMA into I2C header via `PRT-17912` + F-F Dupont jumpers, flash ESP-IDF/LVGL over USB-C, and verify touch, I2C backlight dimming (`0x45`), auto-dimming, standalone Wi-Fi 6 OTA hotspot (`Defender-L663-OTA`), and desk BLE mock ELM327 pairing.
- [ ] **Live P400 PID & Heated Windshield GPS Check:** Bond ESP32-P4 with OBDLink CX in the Defender, verify Mode 01 + JLR Mode 22 PIDs (Oil Temp, ZF 8HP Trans Temp, 48V MHEV), and verify NEO-M9N + `GPS-14987` lock speed behind the heated windshield.
- [ ] **Compass Calibration Test:** Run the in-cabin 360° compass calibration routine mounted on the Defender's Tackform rail and verify heading accuracy near the dash beam.
- [ ] **Final Enclosure & Road/Trail Test:** Decide final material (ASA/PETG-CF vs. CNC aluminum front + RF-transparent rear), mount on Tackform rail, calibrate pitch/roll level on flat ground, and verify readability & trail stability.
