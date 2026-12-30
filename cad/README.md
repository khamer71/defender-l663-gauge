# CAD & 3D-Printable Enclosure (`cad/`)

Parametric enclosure design (**Build123d** Python source + exported `.stl` & `.step` deliverables, **Rev B — QA Hardened**) for the **Waveshare `8-DSI-TOUCH-A`** (`194.0 × 119.0 × 11.6 mm` cover glass, `172.82 × 108.24 mm` VA), **Waveshare `ESP32-P4-WIFI6-DB-M`** (`70 × 21 mm`, `~76 mm` w/ ESP32-C5 PCB antenna), **Adafruit BNO085** (`4754`, `0x4A`), **SparkFun VEML7700 (Qwiic)** (`SEN-29211`, `0x10`), **SparkFun NEO-M9N SMA (Qwiic, `GPS-17285`)** (`0x42`), and **SparkFun Embedded GNSS Active Antenna (`GPS-14987`, `45 × 45 × 9 mm`, 1 m SMA)**.

## Generated Files
- [`defender_enclosure.py`](defender_enclosure.py) — Full parametric Build123d model (named top-level variables for fast caliper tweaks when hardware arrives)
- [`generate_assembly_diagram.py`](generate_assembly_diagram.py) — Imports exact coordinates directly from `defender_enclosure.py` and regenerates [`docs/assembly_diagram.png`](../docs/assembly_diagram.png)
- **Printable `.stl` files (100% watertight & manifold, single-piece fit on Prusa Core One+ `250 × 220 mm` bed):**
  - [`stl/front_bezel.stl`](stl/front_bezel.stl) (`211.6 × 136.6 × 23.6 mm`, `91.7 cm³`) — Front bezel w/ uniform `3.2 mm`-wall `10 mm` integrated top glare brow, `6× M3 × 4 mm` heat-set insert bosses, and `4×` alignment sockets
  - [`stl/rear_housing.stl`](stl/rear_housing.stl) (`211.6 × 136.6 × 35.3 mm` incl. `3.0 mm` alignment pins / `32.3 mm` body, `250.1 cm³`) — True support-free (`41.3°` loft + `45°` conical M3 counterbores) rear housing w/ captive M4 AMPS hex pockets (`30 × 38 mm`, `M4 × 16` bolts), flush bottom USB-C cradle + MIPI-DSI relief for `ESP32-P4-WIFI6-DB-M`, stout `BNO085` & rotated `NEO-M9N` standoffs (`~47 mm` straight `-X` SMA run), internal `45 × 45 × 9 mm` `GPS-14987` pocket w/ `2.0 mm` RF window + flanking M3 retention bosses, upward-facing (`+Y`) `VEML7700` open-side saddle cradle (`15.4 mm` open Qwiic bays + `Ø6.4 mm` top skylight), optional bottom SMA exit slot, and 3 rear vent slots
- **CNC / CAD `.step` files (verified zero-interference, zero floating parts, 100% enclosed):**
  - [`step/defender_enclosure_assembly.step`](step/defender_enclosure_assembly.step) — Complete 8-solid color-coded assembly including all reference hardware modules (`211.6 × 136.6 × 55.9 mm` overall incl. `10 mm` glare brow)
  - [`step/front_bezel.step`](step/front_bezel.step) & [`step/rear_housing.step`](step/rear_housing.step) — Individual CNC-ready shells
  - [`step/rear_interior_with_boards.step`](step/rear_interior_with_boards.step) — Open-interior view with all 5 internal modules seated

## Verified CAD Audit Results
- **B-Rep Validity:** 8/8 valid solids, 0 open shells; both standalone STLs `is_watertight = True` and `is_manifold = True` (`0` boundary half-edges)
- **Interference & Connectivity:** `interference_free = True` (`0.0 mm³` max overlap), `mechanically_connected = True` (`0` floating parts), `enclosure_contained = True`
- **FDM DFM:** `Rear_Housing` passes 100% with **zero supports** (`41.3°` loft + `45°` conical counterbores); `Front_Bezel` requires interior organic supports only on the hidden `2.0 mm` display viewing lip (when printed split-plane-down so the glare brow prints upward cleanly)

See [`docs/ASSEMBLY.md`](../docs/ASSEMBLY.md) for the complete wiring pinout, PrusaSlicer settings, fastener lengths, and step-by-step assembly instructions.
