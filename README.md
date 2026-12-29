# Land Rover Defender L663 — Custom Touch Gauge Cluster

A custom, zero-vehicle-wiring, instant-boot touch panel gauge cluster designed for the **US-spec Land Rover Defender 110 X-Dynamic SE (P400 3.0L I6 MHEV, heated windshield)**, mounted on a Tackform dash rail.

## Coded with Antigravity

## Key Features
- **Instant Boot (~2–3 sec) & Thin-Bezel 8.0" Optical-Bonded Display:** **Waveshare `8-DSI-TOUCH-A`** (`1280 × 800` IPS 10-pt touch, 6H optical-bonded glass, `186.4 × 119.0 mm`, `6.8 × 5.4 mm` thin bezel) paired with **`Waveshare ESP32-P4-WIFI6-M`** (`71 × 21 mm`, ESP32-P4 + ESP32-C6 Wi-Fi 6 / BLE 5).
- **Zero Custom Vehicle Wiring:** Single 3A 90° USB-C cable exiting the bottom to a cabin USB-C port + encrypted **BLE 5.1** telemetry via **OBDLink CX** (with an inline physical OBD cutoff switch for L663 battery hygiene).
- **On Road (`3 × 2` 6-Gauge Pure Analog Cluster, US Units):** Coolant Temp (`°F`), Engine Oil Temp (`°F`), ZF 8HP Transmission Temp (`°F`), 12V Voltage (`V`), Boost (`PSI`), and Engine Load (`%`), with tap-to-swap customization (`Intake`, `48V SOC`, `0–160 MPH Speed`, `360° GPS Heading`), batch unobtrusive topbar `SAVE DEFAULT` / `REVERT`, Defender Green default + Color-Blind Safe (dashed caution arcs) toggle, and Night Trail mode.
- **Off Road Mode:** Circular-clipped **Artificial Horizon (Pitch & Roll)** with `-45°..+45°` color-coded pitch ladder + dynamic limit brackets, outer `-45°..+45°` roll degree scale + warning arcs, one-tap `ZERO LEVEL`, stacked **Magnetic Compass** (BNO085) + **GPS Heading** (u-blox M10) + **Elevation (FT)**, `2 × 2` **Trail Thermal & Stress Markers**, and full-width bottom **GPS Coordinates & Fix** bar.
- **Diagnostics & Settings:** OBD-II DTC scan/clear, 6 editable warning thresholds with explicit `MAKE DEFAULT` / `REVERT` / `RESTORE FACTORY DEFAULTS`, `PALETTE` / `AUTO-DIM` / `24H` toggles, `COMPASS CAL` 360° modal, and centered `"DO NOT FLASH WHILE DRIVING"` **Wi-Fi 6 OTA** safety modal.
- **Shared Native LVGL v9 C UI + Automated Headless Tests:** Identical C source in `ui/` runs in the headless automated test suite (`defender_tests`), the native Windows desktop simulator (`defender_sim`), and ESP-IDF firmware (`firmware/`).

## Repository Layout
```text
defender-l663-gauge/
├── CMakeLists.txt         # Builds LVGL v9, defender_ui, defender_tests (CTest), & defender_sim
├── docs/                  # DESIGN.md, BOM.md, DECISION_LOG.md, WIRING.md, UI_SPEC.md
├── cad/                   # Parametric CadQuery source + printable .stl enclosure files
├── ui/                    # Shared LVGL v9 C UI (telemetry.h, defender_logic.*, defender_ui.*, lv_conf.h)
├── tests/                 # Headless LVGL automated UI spec test suite + framebuffer screenshot dumper
├── sim/
│   ├── web_preview/       # Zero-install 1:1 physical-scale interactive browser prototype
│   └── lvgl_sdl/          # Native Windows LVGL v9 desktop simulator (built-in Win32 driver)
├── firmware/              # ESP-IDF project for Waveshare ESP32-P4-WIFI6-M + 8-DSI-TOUCH-A
└── tools/                 # Desk Python BLE mock ELM327 server & PID discovery helpers
```

## Quick Start

### 1. Zero-Install Web Prototype
Open `sim/web_preview/index.html` in any desktop browser to preview the `1280 × 800` UI at calibrated 1:1 physical scale (`8.0" Thin Bezel` vs. `8.0" Thick Bezel`) with live telemetry sliders.

### 2. Native LVGL v9 C Build, Automated Tests & Windows Simulator
1. Clone LVGL v9.2.2 into `third_party/lvgl`:
   ```bash
   git clone --depth 1 --branch v9.2.2 https://github.com/lvgl/lvgl.git third_party/lvgl
   ```
2. Configure, build, and run the automated headless UI test suite (requires GCC/Clang, CMake, and Ninja — e.g. `winget install BrechtSanders.WinLibs.POSIX.UCRT` on Windows):
   ```bash
   cmake -S . -B build -G Ninja
   cmake --build build --target defender_tests defender_sim -j
   ctest --test-dir build --output-on-failure
   ```
3. Launch the standalone native Windows simulator:
   ```powershell
   .\build\defender_sim.exe
   ```

## Hardware Summary
| Subsystem | Part |
| :--- | :--- |
| Thin-Bezel 8.0" Display | Waveshare `8-DSI-TOUCH-A` (8.0" `1280 × 800` IPS 10-pt touch, optical-bonded 6H glass, `186.4 × 119.0 mm`, `6.8 × 5.4 mm` bezel, I2C backlight `0x45`) |
| Compute & Wireless | Waveshare `ESP32-P4-WIFI6-M` (`71 × 21 mm`, ESP32-P4 + ESP32-C6 BLE 5 / Wi-Fi 6, 32 MB PSRAM/Flash, 2-lane MIPI-DSI) |
| IMU & Compass | Adafruit BNO085 9-DOF STEMMA QT (`4754`) over I2C (`0x4A`) |
| Ambient Light | Adafruit VEML7700 Lux Sensor STEMMA QT (`4162`) daisy-chained (`0x10`) |
| GPS (Heated Windshield Ready) | SparkFun u-blox SAM-M10Q (or MAX-M10S w/ SMA) Qwiic daisy-chained (`0x42`) |
| OBD-II Adapter | OBDLink CX (BLE 5.1, STN2120) + right-angle switched OBD-II extension cable |
| Enclosure | 2-piece CNC-friendly clamshell (`~195 × 128 × 20 mm`, single-piece on Core One+) w/ ~10 mm glare brow, 4× captive M4 AMPS pockets, bottom 90° USB-C exit |
