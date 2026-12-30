# Assembly, Wiring & 3D Printing Guide — Defender L663 Gauge

Complete step-by-step mechanical assembly, wiring, and 3D-printing guide for the **Waveshare `8-DSI-TOUCH-A`** (`8.0"` thin-bezel optical-bonded display) + **`Waveshare ESP32-P4-WIFI6-DB-M`** (`ESP32-C5` dual-band Wi-Fi 6 / BLE 5) inside the custom two-piece parametric enclosure (`cad/defender_enclosure.py`).

![Assembly & Wiring Blueprint](assembly_diagram.png)

---

## 1. Pre-Print Caliper Verification (When Hardware Arrives)

All critical display and sensor dimensions live as top-level named constants at the top of [`cad/defender_enclosure.py`](../cad/defender_enclosure.py). Before printing your final fit shell, take 60 seconds with calipers on the **Waveshare `8-DSI-TOUCH-A`** to confirm:

| Parameter in `defender_enclosure.py` | Prototype Default | What to Measure |
| :--- | :---: | :--- |
| `DISP_GLASS_W` / `DISP_GLASS_H` | `194.0` × `119.0 mm` | Outer cover glass width & height |
| `DISP_VA_W` / `DISP_VA_H` | `172.82` × `108.24 mm` | Active illuminated display area |
| `DISP_THICK` | `11.6 mm` | Total display module thickness (front glass to backplate) |
| `P4_W` / `P4_H` | `21.0` × `76.0 mm` | `ESP32-P4-WIFI6-DB-M` PCB width & length incl. PCB antenna |
| `PATCH_W` / `PATCH_H` / `PATCH_D` | `45.0` × `45.0` × `9.0 mm` | SparkFun `GPS-14987` active ceramic patch module |

*(Adafruit BNO085 `4754`, SparkFun VEML7700 `SEN-29211`, and SparkFun NEO-M9N `GPS-17285` outlines and mounting hole coordinates were extracted directly from the manufacturers' official `.brd` / `.kicad_pcb` files.)*

---

## 2. 3D Printing Guide (Prusa Core One+)

Both enclosure halves fit single-piece with generous margin on the **Prusa Core One+ (`250 × 220 mm` bed)**:

| File | Footprint (`mm`) | Print Orientation | Supports | Recommended Settings |
| :--- | :---: | :--- | :--- | :--- |
| [`cad/stl/rear_housing.stl`](../cad/stl/rear_housing.stl) | `211.6 × 136.6 × 35.3` *(32.3 mm body + 3.0 mm pins)* | **Flat on rear wall (`Z = -32.3` on bed)** | **None** *(41.3° loft + 45° conical M3 counterbores pass FDM DFM support-free)* | `0.20 mm` Structural, 4 perimeters, 20% Gyroid infill (~220–255 g PLA prototype; **ASA** for summer dash heat) |
| [`cad/stl/front_bezel.stl`](../cad/stl/front_bezel.stl) | `211.6 × 136.6 × 23.6` | **Flat on clamshell split plane (`Z = 0` on bed)** so the 10 mm top glare brow prints upward cleanly | **Organic supports on inner display lip only** *(hidden inside case)* | `0.20 mm` Structural, 4 perimeters, 20% Gyroid infill (~75–95 g PLA / ASA) |

> **Summer Cabin Heat Note:** Prototype in **PLA** for fast fit-testing; print the final in-vehicle shell in **ASA** (or CNC aluminum front bezel + ASA rear housing to keep the ESP32-C5 & GPS-14987 antennas RF-transparent).

---

## 3. Fasteners & Hardware Needed

- **Tackform AMPS Mount (`30 × 38 mm`):** `4× M4 × 16 mm` stainless bolts + `4× M4 hex nuts` (drop into internal captive hex pockets; clears typical 3.5–4.5 mm Tackform plate + 5.4 mm housing wall + 3.2 mm M4 nut with full thread engagement).
- **Clamshell Closure (`6×` perimeter holes):** `6× M3 × 12 mm` socket head cap screws *(do NOT use 16 mm — max blind depth is 14.6 mm)* + `6× M3 × 4 mm` brass heat-set inserts *(installed in Front Bezel; or print with `M3_INSERT_R = 1.45` to self-tap directly into plastic)*.
- **Internal Sensor Boards & Retention Straps:**
  - `4× M2.5 × 5 mm` screws for **Adafruit BNO085 (`4754`)**
  - `4× M3 × 5 mm` screws for **SparkFun NEO-M9N SMA (`GPS-17285`)**
  - `4× M3 × 5 mm` screws + small strap/EVA foam pad on the flanking retention bosses for **ESP32-P4-WIFI6-DB-M** & **`GPS-14987`** patch
- **Interconnects:**
  - `4×` Female-to-Female Dupont jumper wires (couple `SparkFun PRT-17912` male pins to `ESP32-P4-WIFI6-DB-M` male header)
  - `2×` `50 mm` Flexible Qwiic cables (`SparkFun PRT-17260`) — every board-to-board hop is `≤ 26 mm`!
  - Included **2-lane MIPI-DSI FPC ribbon** + **5V/GND jumper cable** from `8-DSI-TOUCH-A` box

---

## 4. Electrical Wiring & Pinout

### Shared I2C Bus (`ESP32-P4-WIFI6-DB-M` ↔ Qwiic Chain)

| Wire Color (Qwiic) | `ESP32-P4-WIFI6-DB-M` Header Pin | Signal | Notes |
| :---: | :--- | :--- | :--- |
| **Red** | `3.3V` | `+3.3V` Power | **NEVER connect to 5V!** |
| **Black** | `GND` | Ground | Common reference |
| **Blue** | `GPIO7` | `I2C_NUM_0 SDA` | Shared with GT911 touch & LCD backlight |
| **Yellow** | `GPIO8` | `I2C_NUM_0 SCL` | 400 kHz I2C bus |

**Daisy-Chain Order (zero soldering, zero address conflicts):**
1. **`ESP32-P4-WIFI6-DB-M`** (`3.3V / GND / GPIO7 / GPIO8`) → `4×` F-F Dupont jumpers → **`PRT-17912` (150 mm)** → **`Adafruit BNO085` (`0x4A`)**
2. **`BNO085`** → **`PRT-17260` (50 mm #1, ~20 mm hop)** → **`SparkFun VEML7700` (`0x10`)**
3. **`VEML7700`** → **`PRT-17260` (50 mm #2, ~26 mm hop)** → **`SparkFun NEO-M9N SMA` (`0x42`)**

```mermaid
flowchart LR
  USBC["Defender Cabin USB-C\n(3A 90° Cable)"] -->|5V Power| P4["Waveshare ESP32-P4-WIFI6-DB-M\n(ESP32-P4 + ESP32-C5)"]
  P4 -->|"2-Lane MIPI-DSI FPC\n+ 5V/GND Cable"| LCD["Waveshare 8-DSI-TOUCH-A\n(8.0\" IPS, 0x45 BK / 0x5D Touch)"]
  P4 -->|"3.3V/GND/G7/G8\n4x F-F Dupont + PRT-17912"| BNO["Adafruit BNO085\nIMU + Compass (0x4A)"]
  BNO -->|"50mm Qwiic #1"| VEML["SparkFun VEML7700\nUp-Facing Lux (0x10)"]
  VEML -->|"50mm Qwiic #2"| GPS["SparkFun NEO-M9N SMA\n4-Constellation GPS (0x42)"]
  GPS -->|"SMA 3.3V Active Bias"| PATCH["SparkFun GPS-14987\n45x45x9mm Internal Pocket"]
  P4 -.->|"BLE 5.1 Encrypted\n(Onboard ESP32-C5)"| OBD["OBDLink CX\n+ Switched OBD-II Ext"]
```

---

## 5. Step-by-Step Mechanical Assembly

1. **Install Captive M4 Nuts & AMPS Plate First:** Drop `4× M4` hex nuts into the recessed hexagonal pockets on the inside rear wall of `Rear_Housing`, and bolt your **20 mm Tackform AMPS ball plate** onto the outside back face with `4× M4` screws *(use a drop of blue Loctite on final build)*.
2. **Press Heat-Set Inserts (Front Bezel):** Press `6× M3 × 4 mm` brass heat-set inserts into the 6 perimeter holes along the flat `Z = 0` mating face of `Front_Bezel`.
3. **Seat & Retain the Internal GPS Antenna (`GPS-14987`):** Place the `45 × 45 × 9 mm` ceramic patch module into the lower-right recessed pocket with its **tan ceramic face pointing `-Z` (against the thin `2.0 mm` RF-transparent rear wall, facing forward toward the windshield)**. Secure it firmly in Z using a small printed/plastic bridge (or 3M VHB / closed-cell EVA foam pad) across the two flanking `M3` retention bosses so the 45 g patch cannot bounce on rough trails. Route the coax out the `-X` side notch; gently coil excess 1 m coax inside the open lower-center bay *(avoid tight bends < 15 mm radius)*.
   - *Heated Windshield Fallback:* If road testing shows windshield mesh attenuation, pop the patch out of the internal pocket and route the 1 m SMA coax straight out the **bottom-right optional SMA exit slot** up to the non-heated rearview mirror frit zone.
4. **Mount the 3 Sensor Boards:**
   - Bolt **`Adafruit BNO085`** squarely onto its `4× M2.5` standoffs (upper-left-center) so the board edges are dead-parallel with the case horizon.
   - Slide **`SparkFun VEML7700`** horizontally into the top-center open-side saddle cradle with the **optical sensor IC pointing UP (`+Y`)** directly underneath the `Ø6.4 mm` top skylight hole (front retention stops lock it in Z, and both left/right Qwiic ports stay wide open in the `15.4 mm` side bays).
   - Bolt **`SparkFun NEO-M9N SMA`** rotated 90° onto its `4× M3` standoffs (upper-right) with the **SMA Female jack pointing LEFT (`-X`)** into the `~47 mm` wide-open corridor above the AMPS mount, then finger-tighten the `GPS-14987` SMA Male plug onto it.
5. **Seat `ESP32-P4-WIFI6-DB-M` & Wire I2C:**
   - Press **`ESP32-P4-WIFI6-DB-M`** into its left-side cradle with the **USB-C port flush at the bottom `-Y` recessed exit** (so a 90° or straight USB-C cable plugs straight in from outside), the `+X` MIPI-DSI edge facing the open side cutout, and the **ESP32-C5 PCB antenna cantilevered UP (`+Y`)**. Retain with a small strap/bridge across the flanking `M3` clamp bosses.
   - Connect `4×` F-F Dupont jumpers (`3.3V`, `GND`, `GPIO7`, `GPIO8`) to `PRT-17912` (wrap the male-female join cleanly in heat-shrink or electrical tape so no pins can touch the display backplate), plug into **BNO085**, then daisy-chain **BNO085 → VEML7700 → NEO-M9N** with the two `50 mm` Qwiic cables (`PRT-17260`).
6. **Bench Power & Firmware Test (Before Closing Shell!):**
   - Plug the 90° USB-C cable through the bottom recessed port into `ESP32-P4-WIFI6-DB-M`.
   - Connect the **2-lane MIPI-DSI FPC ribbon** and **5V/GND power cable** between `ESP32-P4-WIFI6-DB-M` and **`Waveshare 8-DSI-TOUCH-A`**.
   - *(Optional)* Copy `firmware/main/secrets.h.example` → `firmware/main/secrets.h` if you want to customize `DEFENDER_UTC_OFFSET_HOURS` or the OTA hotspot SSID/password (default WPA2 SSID **`Defender-L663-OTA`**, password **`defender110`**, upload URL **`http://192.168.4.1/ota`**).
   - Flash firmware (`cd firmware && idf.py set-target esp32p4 && idf.py -p COMx flash monitor`) and verify: display lights up in landscape (`1280 × 800`), touch responds, I2C scan detects `0x10`, `0x42`, `0x45`, `0x4A`, and `0x5D`/`0x14`, backlight dims smoothly, pitch/roll moves live, and GPS NMEA sentences stream.
7. **Seat Display & Close Clamshell:**
   - Lay **`Waveshare 8-DSI-TOUCH-A`** face-down inside `Front_Bezel` (with a thin strip of 1 mm EVA foam tape on the 4 corners if you want extra trail vibration damping).
   - Align the `4×` left/right dowel pins on `Rear_Housing` into the matching sockets on `Front_Bezel`, verifying no wires are pinched over the display perimeter ledge.
   - Fasten the `6× M3 × 12 mm` socket head cap screws from the rear counterbores into the `Front_Bezel` inserts.
8. **In-Vehicle Final Calibration:**
   - Clamp onto your Defender's 20 mm Tackform rail, plug the 3A 90° USB-C cable into the cabin USB-C port, pair with **OBDLink CX** (automatic on first boot; use `RE-PAIR / FORGET BLE` in Diagnostics if needed), tap **ZERO LEVEL** on level pavement, and run **COMPASS CAL** (360° turn in an open lot).
