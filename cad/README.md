# CAD & 3D-Printable Enclosure (`cad/`)

Parametric enclosure design (CadQuery Python source + exported `.stl` deliverables) for the **Waveshare `8-DSI-TOUCH-A`** (`186.4 × 119.0 × 11.6 mm`, `6.8 × 5.4 mm` thin bezel, `~195 × 128 × 20 mm` clamshell), **Waveshare `ESP32-P4-WIFI6-M`** (`71 × 21 mm`), **Adafruit BNO085** (`0x4A`), **Adafruit VEML7700** (`0x10`), and **SparkFun u-blox SAM-M10Q / MAX-M10S Qwiic GPS** (`0x42`).

## Design Features
- Two-piece planar clamshell (`~195 × 128 × 20 mm`, single-piece fit on Prusa Core One+ `250 × 220 mm` bed) with ~10 mm integrated top sun-visor / glare brow
- 4× internal recessed captive M4 hex nut pockets in standard AMPS (`30 × 38 mm`) pattern (switchable to tapped M4 holes for CNC aluminum)
- Bottom recessed channel for 3A 90° USB-C power cable exit
- 4 mm top aperture for VEML7700 ambient light sensor
- 3-axis CNC-friendly geometry (≥2 mm internal radii; RF-transparent top/rear clearance over both the ESP32-C6 antenna and u-blox M10 GPS patch antenna, plus optional SMA knockout if MAX-M10S external puck is used behind the heated windshield)

*Model files will be added once physical board measurements / STEP drawings are verified.*
