# Native Windows LVGL v9 Desktop Simulator (`sim/lvgl_sdl/`)

This target compiles the **exact same `ui/` LVGL v9 C code** that flashes onto the `Waveshare ESP32-P4-WIFI6-DB-M` + `8-DSI-TOUCH-A`, rendering it into a standalone native `1280 × 800` Windows window using LVGL v9's built-in Win32 display & pointer driver (zero external SDL2 DLLs required).

## Build & Run (Windows + WinLibs MinGW-w64)
1. Install WinLibs GCC/CMake/Ninja:
   ```powershell
   winget install --exact --id BrechtSanders.WinLibs.POSIX.UCRT
   ```
2. Clone LVGL v9.2.2 into `third_party/lvgl`:
   ```powershell
   git clone --depth 1 --branch v9.2.2 https://github.com/lvgl/lvgl.git third_party/lvgl
   ```
3. Configure, build, and launch from the repository root:
   ```powershell
   cmake -S . -B build -G Ninja
   cmake --build build --target defender_sim -j
   .\build\defender_sim.exe
   ```

The standalone `build\defender_sim.exe` prints live firmware callback events (`on_save_layout`, `on_save_thresholds`, `on_save_display_prefs`, `on_zero_level`, `on_set_backlight_pct`, `on_set_wifi_ota`, etc.) to stdout while animating simulated P400 & BNO085 telemetry.
