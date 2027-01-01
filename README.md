# Land Rover Defender L663 — Custom Touch Gauge Cluster

[![CI](https://github.com/khamer71/defender-l663-gauge/actions/workflows/ci.yml/badge.svg)](https://github.com/khamer71/defender-l663-gauge/actions/workflows/ci.yml)
[![Live Demo](https://img.shields.io/badge/Live_Demo-Web_Simulator-2ea44f?logo=githubpages)](https://khamer71.github.io/defender-l663-gauge/)
[![Releases](https://img.shields.io/github/v/release/khamer71/defender-l663-gauge?display_name=tag)](https://github.com/khamer71/defender-l663-gauge/releases)
[![License: Apache-2.0](https://img.shields.io/badge/License-Apache_2.0-blue.svg)](LICENSE)

A custom, zero-vehicle-wiring touch gauge cluster for the **US-spec Land Rover Defender 110 X-Dynamic SE (P400 3.0L I6 MHEV, heated windshield)** — available both as a dedicated **instant-boot 8" ESP32-P4 hardware pod** mounted on a Tackform dash rail and as a **native Android app** for dash-mounted tablets and phones.

Try the interactive 1:1 physical-scale cluster right in your browser: **[Live Web Simulator](https://khamer71.github.io/defender-l663-gauge/)**

> [!NOTE]
> **Project Status — Android Live-Tested; ESP32-P4 Hardware Pod Not Yet Built**
> - **Android App & Web Simulator (`android/`, `sim/web_preview/`):** Built and live-tested on a US-spec Defender 110 P400 with an OBDLink CX BLE dongle.
> - **Dedicated ESP32-P4 Hardware Pod (`firmware/`, `cad/`):** **Not yet physically assembled or bench-tested.** The ESP-IDF firmware compiles cleanly in CI, the shared LVGL v9 UI is verified via headless tests and the Windows simulator, and the Rev C Build123d enclosure passed automated CAD/DFM checks — physical hardware bring-up, 3D-print fit testing, and in-vehicle validation are still in progress.

## Key Features
- **Instant Boot (~2–3 sec) & Thin-Bezel 8.0" Optical-Bonded Display:** **Waveshare `8-DSI-TOUCH-A`** (`1280 × 800` IPS 10-pt touch, 6H optical-bonded glass, `194.0 × 119.0 mm` cover glass, `10.6 × 5.4 mm` thin bezel) paired with **`Waveshare ESP32-P4-WIFI6-DB-M`** (`70 × 21 mm`, ESP32-P4 + ESP32-C5 Dual-Band Wi-Fi 6 / BLE 5).
- **Zero Custom Vehicle Wiring:** Single 3A 90° USB-C cable exiting the bottom to a cabin USB-C port + encrypted **BLE 5.1** telemetry via **OBDLink CX** (with an inline physical OBD cutoff switch for L663 battery hygiene).
- **On Road (`3 × 2` 6-Gauge + Small Digits, US Units, OEM L663 Dial Style):** Coolant Temp (`°F`), Engine Oil Temp (`°F`), ZF 8HP Transmission Temp (`°F`), 12V Voltage (`V`), Boost (`PSI`), and Engine Load (`%`), with tap-to-swap customization (`Intake`, `48V SOC`, `Oil Press`, `Torque Conv`, `GPS Speed 0–150 mph` with `70 mph` at 12 o'clock and red `30`/`70` half-oval ticks, `360° GPS Heading`), cyan Cold / hollow outlined-red Watch / solid-red Danger ring sectors behind crisp white numerals, batch unobtrusive topbar `SAVE DEFAULT` / `REVERT`, and Night Trail mode.
- **Off Road Mode:** Circular-clipped **Artificial Horizon (Pitch & Roll)** with L663 flat-black roll ring, red `0°` half-oval marker, hollow outlined-red Watch & solid-red Danger roll/pitch bands (`-45°..+45°`) behind all-white ticks & numerals, NVS-persisted **Horizon Calibration** (`SET LEVEL`), stacked **Magnetic Compass** (BNO085) + **GPS Heading** (u-blox NEO-M9N) + **Elevation (FT)**, `2 × 2` **Trail Thermal & Stress Markers**, and full-width bottom **GPS Coordinates, Fix & GPS Speed** bar.
- **Chassis Mode (JLR Mode 22 Live):** 4-corner **TPMS** tire pressures & temperatures, 4-corner **Air Spring** pressures & wheel speeds around a top-down Defender view, **Air Suspension Ride Height**, **Terrain Response** mode, **ZF 8HP Gear** + **TCCM 4-HI / 4-LO Transfer Case**, **Engine Torque**, and **48V MHEV Battery Health** (pack voltage, cell min/max balance, pack temp).
- **Diagnostics & Settings:** OBD-II DTC scan/clear, 6 editable warning thresholds with explicit `MAKE DEFAULT` / `REVERT` / `RESTORE FACTORY DEFAULTS`, `AUTO-DIM` / `24H` toggles, `COMPASS CAL` 360° modal, centered `"DO NOT FLASH WHILE DRIVING"` **Wi-Fi 6 OTA** safety modal, and **`RE-PAIR / FORGET BLE`** bond reset.
- **Native Android Companion App (`android/`):** Fullscreen landscape kiosk app for **Android 12–16+ (API 31–36)** tablets and phones (tested on **Samsung Galaxy Tab Active3** and **Google Pixel**) that bundles the exact same Defender L663 UI offline via `WebViewAssetLoader` and backs it with a native Kotlin **OBDLink CX BLE 5.1 GATT** client, onboard **GPS**, **IMU/Compass** (remapped for upright dash mounting), **Ambient Light** auto-dimming, and a built-in **P400 PID & TCCM 4-HI/4-LO Prober**.
- **Single-Source-of-Truth Spec & Multi-Target Parity:** `spec/cluster_config.json` generates matching configuration across the shared native **LVGL v9 C UI** (`ui/`), **ESP-IDF firmware** (`firmware/`), **Android companion app** (`android/`), **web simulator** (`sim/web_preview/`), and **Python bench tools** (`tools/`), enforced automatically in CI with `cppcheck`, `clang-tidy`, ASan/UBSan, `>= 95%` C line coverage, LVGL visual regression baselines, Detekt, Android Lint, Biome, and headless Chrome smoke tests.

## Repository Layout
```text
defender-l663-gauge/
├── CMakeLists.txt         # Builds LVGL v9, defender_ui, defender_tests, defender_firmware_tests, & defender_sim
├── justfile               # One-command local dev tasks (just check, just test, just sim, just web, just ble-mock)
├── spec/                  # Authoritative cluster_config.json & live-verified OBD_SIGNALS.md
├── docs/                  # DESIGN.md, BOM.md, DECISION_LOG.md, WIRING.md, UI_SPEC.md, ASSEMBLY.md, assembly_diagram.png
├── cad/                   # Parametric Build123d source (defender_enclosure.py) + printable stl/ & step/ deliverables
├── ui/                    # Shared LVGL v9 C UI (telemetry.h, defender_logic.*, defender_ui.*, ui_page_*.c, lv_conf.h)
├── tests/                 # Headless LVGL UI tests, golden PNG baselines, firmware parser unit tests, & Python tool tests
├── sim/
│   ├── web_preview/       # Zero-install 1:1 physical-scale interactive browser prototype
│   └── lvgl_sdl/          # Native Windows LVGL v9 desktop simulator (built-in Win32 driver)
├── firmware/              # ESP-IDF v5.4 project for Waveshare ESP32-P4-WIFI6-DB-M + 8-DSI-TOUCH-A
├── android/               # Native Android app for tablets & phones (Kotlin BLE OBDLink CX + GPS/IMU/Lux + offline WebView UI)
└── tools/                 # Config generator, visual regression differ, local check runner, BLE mock ELM327 & PID prober
```

## Quick Start

### 1. Zero-Install Web Simulator
Open the **[Live Web Simulator](https://khamer71.github.io/defender-l663-gauge/)** directly in your browser — or open `sim/web_preview/index.html` locally (or run `just web` and visit `http://127.0.0.1:8080`) — to preview the `1280 × 800` UI at calibrated 1:1 physical scale (`8.0" Thin Bezel` vs. `8.0" Thick Bezel`) with live telemetry sliders.

### 2. Android App (Tablet & Phone — Zero Custom Hardware Needed)
Run the full live cluster today on any **Android 12–16+ (API 31–36)** tablet or phone (e.g., **Galaxy Tab Active3** or **Pixel**) paired with an **OBDLink CX** BLE dongle — no ESP32 or custom enclosure required:
- **Live Vehicle Telemetry:** Auto-connects over BLE 5.1 (247-byte MTU) and polls all fast On Road dials, Chassis signals (TPMS, air springs, ride height, terrain mode, ZF 8HP gear, TCCM 4-HI/4-LO, wheel speeds), and 48V MHEV battery health, plus Mode 03/04 DTC scan & clear.
- **Built-in Sensors & Prober:** Uses the device's native GPS, rotation-vector IMU/compass, and ambient light sensor for Off Road attitude, heading, coordinates, and auto-dimming — plus a 1-tap **P400 PID & TCCM Prober** in Diagnostics that exports JSON logs to `Downloads/`.
- **Install or Build:** Grab a prebuilt APK from [GitHub Actions](https://github.com/khamer71/defender-l663-gauge/actions/workflows/ci.yml) / [Releases](https://github.com/khamer71/defender-l663-gauge/releases) (or build locally with `gradle assembleDebug` inside `android/`). Signed `.aab` release bundles are also supported for Google Play distribution. See [`android/README.md`](android/README.md) for setup details.

### 3. Native LVGL v9 C Build, Automated Tests & Windows Simulator
1. Clone LVGL v9.2.2 into `third_party/lvgl`:
   ```bash
   git clone --depth 1 --branch v9.2.2 https://github.com/lvgl/lvgl.git third_party/lvgl
   ```
2. Configure, build, and run the automated headless UI test suite (requires GCC/Clang, CMake, and Ninja — e.g. `winget install BrechtSanders.WinLibs.POSIX.UCRT` on Windows):
   ```bash
   cmake -S . -B build -G Ninja -DDEFENDER_WERROR=ON
   cmake --build build --target defender_tests defender_firmware_tests defender_sim -j
   ctest --test-dir build --output-on-failure
   python3 tools/local_check.py
   ```
   *(If you have [`just`](https://github.com/casey/just) installed, run `just check-full` to mirror CI locally, `just check-visual` to diff rendered LVGL screenshots against `tests/golden/`, or `just sim` to launch the desktop simulator.)*
3. Launch the standalone native Windows simulator:
   ```powershell
   .\build\defender_sim.exe
   ```

## Hardware Summary *(Planned — Not Yet Physically Built/Tested)*
| Subsystem | Part |
| :--- | :--- |
| Thin-Bezel 8.0" Display | Waveshare `8-DSI-TOUCH-A` (8.0" `1280 × 800` IPS 10-pt touch, optical-bonded 6H glass, `194.0 × 119.0 mm` cover glass, `10.6 × 5.4 mm` bezel, I2C backlight `0x45`) |
| Compute & Wireless | Waveshare `ESP32-P4-WIFI6-DB-M` (`70 × 21 mm`, ESP32-P4 + ESP32-C5 BLE 5 / Dual-Band Wi-Fi 6, 32 MB PSRAM/Flash, 2-lane MIPI-DSI) |
| IMU & Compass | Adafruit BNO085 9-DOF STEMMA QT (`4754`) over I2C (`0x4A`) |
| Ambient Light | SparkFun VEML7700 Lux Sensor (Qwiic) daisy-chained (`0x10`, on `18°` skyward ramp behind `Ø7→Ø12 mm` flared rear window) |
| GPS (Heated Windshield Ready) | SparkFun u-blox NEO-M9N SMA (Qwiic `GPS-17285`, `0x42`) + `GPS-14987` 1m active SMA patch (38 dB LNA, internal rear pocket) |
| OBD-II Adapter | OBDLink CX (BLE 5.1, STN2120) + right-angle switched OBD-II extension cable |
| Enclosure | 2-piece **Rev C Ultra-Slim** Build123d Hook-and-Swing clamshell (`211.6 × 136.6 × 33.6 mm` body, `40.6 mm` w/ `7 mm` slanted brow, 45° bevels, `"Sledge Hamer Designs"` bas-relief; single-piece on Core One+) w/ `3×` top rigid hooks, `2×` bottom `M3 × 12` captive-nut bolts (zero inserts), `4×` captive M4 AMPS pockets, `18°` flared VEML7700 skylight, internal `GPS-14987` pocket + coax loops, bottom 90° USB-C exit & flush `0.8 mm` SMA knock-out |

## License
Licensed under the **Apache License, Version 2.0** — see [LICENSE](LICENSE) for details.
