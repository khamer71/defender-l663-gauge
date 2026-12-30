# Discussion & Open Issues

Working notes for each design issue. All 7 core design issues are now **DECIDED** (locked on the thin-bezel optical-bonded **8.0" `Waveshare 8-DSI-TOUCH-A`** + **`ESP32-P4-WIFI6-DB-M`** after 1:1 physical-scale bezel comparison).

---

## Issue #1: Display & Compute Platform — **DECIDED (Thin-Bezel Optical-Bonded 8.0")**

- **Evolution of Display Choice:**
  1. Started with Waveshare 6.25" DSI bar (`1560 × 720`); ruler-calibrated 1:1 physical-scale testing showed 4 side-by-side dials were only ~1.35" wide — too small for effortless reading at arm's length.
  2. Evaluated Waveshare's all-in-one `ESP32-P4-WIFI6-Touch-LCD-8` (`1280 × 800`, 8.0"), which nailed the 6-gauge pure analog dial size (`6.80" × 4.26"` active), but had a chunky `16.1 mm` wall-mount bezel on all 4 sides (`205.0 × 140.5 mm` / `8.07" × 5.53"`, 64.9% screen-to-body, air-gap glass).
  3. **Final Selection — `Waveshare 8-DSI-TOUCH-A` + `ESP32-P4-WIFI6-DB-M`:** Keeps the **exact same 8.0" `1280 × 800` (`6.80" × 4.26"`) active screen** while slashing the outer cover glass down to **`194.0 × 119.0 mm` (`7.64" × 4.69"`)** — **`10.6 mm` L/R × `5.4 mm` T/B bezel** — AND upgrades to **optical-bonded 6H toughened glass** (major daytime glare reduction).
- **Compute Board (`ESP32-P4-WIFI6-DB-M`):** Tiny `70 × 21 mm` (`~76 mm` w/ PCB antenna) stick with 400 MHz dual-core RISC-V ESP32-P4 (32 MB PSRAM / 32 MB Flash), onboard **ESP32-C5** (Dual-Band 2.4/5 GHz Wi-Fi 6 & BLE 5), 2-lane MIPI-DSI connector, USB-C, and pre-soldered 2×20 header. Connects behind the display via short internal MIPI-DSI FPC + 5 V cable inside our custom enclosure.
- **8.0" Tradeoffs Noted:**
  - **Sightline Check:** Hold a `8.3" × 5.4"` outer-case (`7.6" × 4.7"` glass) template on the Tackform rail to confirm forward visibility and Pivi Pro clearance.
  - **Enclosure Depth:** `33.6 mm` ultra-slim body depth (`40.6 mm` w/ `7.0 mm` `16.3°` slanted top glare brow) gives a `16.5 mm` internal cavity behind the `11.6 mm` display for the `ESP32-P4-WIFI6-DB-M` (low-profile side-exit wiring on 6 pins), BNO085, `18°` VEML7700 ramp, NEO-M9N SMA, and internal `GPS-14987` rear-wall pocket.
  - **Power (~1.1–1.6 A @ 5 V):** Plug into a modern Defender USB-C port (3 A / 15 W) with a 3 A-rated 90° rear-exit (up/down-angle) USB-C cable.
  - **Glare (400 nits + optical bonding):** Mitigated by optical bonding + our `7.0 mm` `16.3°` slanted top glare brow + optional matte film.

---

## Issue #2: Pitch, Roll & Compass IMU (+ GPS) — **DECIDED**

- **Chosen IMU:** **Adafruit BNO085 9-DOF Orientation IMU (`4754`)** wired over **I2C (`0x4A`)** via a no-solder STEMMA QT-to-female-jumper cable onto the `ESP32-P4-WIFI6-DB-M` header. Built-in 3-axis magnetometer provides magnetic compass heading alongside hardware-fused pitch & roll.
- **Chosen GPS:** **SparkFun GPS Breakout — u-blox NEO-M9N, SMA (Qwiic, `GPS-17285`, I2C `0x42`)** + **SparkFun Embedded GNSS Active Antenna — 1m SMA (`GPS-14987`, `45 × 45 × 9 mm`, 38 dB LNA)** daisy-chained on the same I2C bus (zero conflict with BNO085 `0x4A`, VEML7700 `0x10`, or `8-DSI-TOUCH-A` backlight `0x45`). Heated-windshield ready: seats inside our internal rear-wall pocket (ceramic face `-Z` toward windshield with M3 strap bosses), or pop out the flush `0.8 mm` bottom-right SMA knock-out to route its 1 m coax to the non-heated rearview frit zone.
- **Calibration:** One-tap **"ZERO LEVEL"** button on Off Road + dedicated **Compass Calibration Mode** modal on Diagnostics (360° open-lot turn).

---

## Issue #3: BLE OBD-II Dongle & L663 Battery-Drain Mitigation — **DECIDED**

- **Chosen Dongle:** **OBDLink CX** (`B08NFLL3NT`, ~80 USD) — BLE 5.1, official STN2120 chip (~2 KB buffer), BatterySaver™ auto-sleep, enforced BLE bonding/encryption, 3-year warranty.
- **Chosen Safeguard:** **Low-profile right-angle OBD-II extension cable with inline physical power switch** (~12 USD) tucked under the lower dash for multi-day parking / camping.
- **Firmware Note:** NimBLE negotiates 247-byte BLE MTU and handles one-time BLE bonding.

---

## Issue #4: Defender L663 P400 Telemetry, PIDs & Screen Pages — **DECIDED (Full Spec in `docs/UI_SPEC.md`)**

- **Units:** **US Imperial everywhere** (°F, PSI, mph, FT, V, %, °).
- **3-Page Swipeable Layout (`1280 × 800`, Header Clock on Every Screen):**
  1. **Page 1 — ON ROAD (`3 × 2` 6-Gauge L663 OEM Pure Analog):** `Coolant`, `Oil`, `Trans`, `12V`, `Boost`, `Engine Load` default slots; tap any card to swap from 10 metrics (adding `Intake`, `48V SOC`, `GPS Speed 0–150 mph` with `70 mph` at 12 o'clock and red `30`/`70` half-oval ticks, `GPS Heading 360° Compass Rose`) with unobtrusive topbar `SAVE DEFAULT` / `REVERT` + `FACTORY 6`.
  2. **Page 2 — OFF ROAD:** Large **Artificial Horizon** (L663 flat-black roll ring w/ red `0°` half-oval marker, hollow outlined-red Watch & solid-red Danger roll/pitch bands out to `±45°` behind white ticks & numerals) + `PITCH`/`ROLL`/NVS-persisted `ZERO LEVEL`, stacked **Mag Compass** + **GPS Heading** (`STOPPED` < 3 MPH) + **Elevation (FT)**, `2 × 2` **Trail Thermal & Stress Markers**, and full-width bottom **GPS Coordinates, Fix & GPS Speed** bar.
  3. **Page 3 — DIAGNOSTICS:** OBD-II DTC scan/clear, 6 editable warning thresholds w/ `MAKE DEFAULT` / `REVERT` / `RESTORE FACTORY DEFAULTS`, and `AUTO-DIM` (OFF default) / `24H` (12H default) / `COMPASS CAL` / `OTA` (OFF default, centered safety modal) / `RE-PAIR / FORGET BLE`.

---

## Issue #5: Software Stack, Visual Theme & Repo Architecture — **DECIDED**

- **Private GitHub Repo (Public-Ready Structure):** Hosted in Ken's GitHub account (`docs/`, `cad/`, `ui/`, `tests/`, `sim/`, `firmware/`, `tools/`):
  - `sim/web_preview/` — Ruler-calibrated 1:1 physical-scale interactive browser prototype.
  - `ui/` — Pure **LVGL v9** C screens shared identically between headless automated C test suite (`tests/`), native Windows Win32 LVGL v9 simulator (`sim/lvgl_sdl/`), and ESP-IDF firmware (`firmware/`).
  - `firmware/` — **ESP-IDF v5.4+** for `ESP32-P4-WIFI6-DB-M` + `8-DSI-TOUCH-A` (`esp_lcd_jd9365_8` + I2C backlight `0x45` + `esp_hosted` ESP32-C5 NimBLE w/ bonding & `123456` fallback + BNO085 + SparkFun VEML7700 + u-blox NEO-M9N + versioned NVS flash settings + **Dual-Band Wi-Fi 6 OTA** w/ rollback protection).
  - `tools/` — Python **ELM327 / OBDLink CX mock server** & **P400 PID prober** for bench testing.

---

## Issue #6: Power Delivery, Cable Routing & Auto-Dimming — **DECIDED**

- **Cable Routing:** **3A-rated 90° right-angle USB-C cable exiting straight out the bottom** of the enclosure, tucked behind the Tackform arm to a Defender cabin **USB-C port** (~1.1–1.6 A at 5 V).
- **Auto-Dimming Sensor:** **SparkFun VEML7700 Lux Sensor (Qwiic, I2C `0x10`)** daisy-chained via a 50 mm Qwiic cable off the BNO085. Mounts face-down on an `18°` skyward ramp looking up and forward through a `Ø7 → Ø12 mm` `45°`-flared rear optical window (`~72°` FOV) well above the Tackform AMPS plate for smooth dusk/tunnel dimming + auto Night Trail mode with single-tap Day/Night override.

---

## Issue #7: Enclosure Prototyping & CNC-Ready Design — **DECIDED**

- **Fast Prototyping:** Print fit-test iterations in **PLA** on the **Prusa Core One+** (`211.6 × 136.6 × 33.6 mm` Rev C Ultra-Slim outer body, `40.6 mm` w/ `7.0 mm` `16.3°` slanted glare brow, `45°` bevels, and centered `"Sledge Hamer Designs"` bas-relief — fits single-piece on the `250 × 220 mm` bed; OEM Hook-and-Swing closure with `3×` top hooks + `2×` bottom `M3 × 12 mm` SHCS into drop-in captive M3 hex nuts, zero brass inserts, + `4× M4 × 16 mm` captive AMPS nuts, `≤ 38.8°` support-free rear loft, and flush `0.8 mm` bottom-right SMA knock-out).
- **Glare Brow (Confirmed):** Integrated **`7.0 mm` `16.3°` snag-free slanted top sun-visor / glare brow** (`3.2 mm` wall, `45°` beveled crest) on the front bezel.
- **Final Production Material (Deferred):** Decide after PLA fit & dash testing (ASA/PETG-CF or outsourced CNC anodized aluminum front + RF-transparent rear).
- **CAD Deliverables (`cad/`):** Export watertight **`.stl`** deliverables for PrusaSlicer and **`.step`** files from 3-axis CNC-friendly parametric **Build123d (Python)** source (`cad/defender_enclosure.py`, Rev C Ultra-Slim — `0.0 mm³` interference, `0` FDM DFM findings on rear housing, `2/2` bottom fasteners passed).

---

## Remaining Field-Verification Items (Upon Hardware Arrival)
1. **Caliper Check & PLA Fit Test:** Spot-check delivered `8-DSI-TOUCH-A` cover glass and rear PCB envelope against `cad/defender_enclosure.py` before printing the PLA prototype on Core One+.
2. **Target Cabin USB-C Port:** Verify auto-shutoff (~10–15 min after lock) and confirm 90° cable routing from the confirmed **20 mm Tackform rail**.
3. **Live P400 Mode 22 PIDs & Heated Windshield GPS Test:** Confirm exact JLR Mode 22 PIDs (Oil Temp, ZF 8HP Trans Temp, 48V MHEV) and verify NEO-M9N + `GPS-14987` GPS lock speed behind the heated windshield.
4. **In-Cabin Compass Calibration:** Test BNO085 magnetometer accuracy on the Tackform rail near the dash beam.
