# CAD & 3D-Printable Enclosure (`cad/`)

Parametric enclosure design (CadQuery Python source + exported `.stl` deliverables) for the **Waveshare `8-DSI-TOUCH-A`** (`186.4 × 119.0 × 11.6 mm`, `6.8 × 5.4 mm` thin bezel, `~195 × 128 × 20 mm` clamshell), **Waveshare `ESP32-P4-WIFI6-DB-M`** (`70 × 21 mm`, `~76 mm` w/ PCB antenna), **Adafruit BNO085** (`4754`, `0x4A`), **SparkFun VEML7700 (Qwiic)** (`0x10`), **SparkFun NEO-M9N SMA (Qwiic, `GPS-17285`)** (`0x42`), and **SparkFun Embedded GNSS Active Antenna (`GPS-14987`, `45 × 45 × 9 mm`, 1 m SMA)**.

## Design Features
- Two-piece planar clamshell (`~195 × 128 × 20 mm`, single-piece fit on Prusa Core One+ `250 × 220 mm` bed) with ~10 mm integrated top sun-visor / glare brow
- 4× internal recessed captive M4 hex nut pockets in standard AMPS (`30 × 38 mm`) pattern (switchable to tapped M4 holes for CNC aluminum)
- Bottom recessed channel for 3A 90° USB-C power cable exit + adjacent SMA coax exit slot for `GPS-14987`
- 4 mm top aperture for SparkFun VEML7700 ambient light sensor
- 3-axis CNC-friendly geometry (≥2 mm internal radii; RF-transparent top/rear clearance over the ESP32-C5 antenna and optional internal `45 × 45 × 9 mm` pocket for `GPS-14987` if mounted inside the shell)

*Model files will be added once physical board measurements / STEP drawings are verified.*
