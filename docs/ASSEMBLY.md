# Assembly, Wiring & 3D Printing Guide — Defender L663 Gauge

Complete step-by-step mechanical assembly, wiring, and 3D-printing guide for the **Waveshare `8-DSI-TOUCH-A`** (`8.0"` thin-bezel optical-bonded display) + **`Waveshare ESP32-P4-WIFI6-DB-M`** (`ESP32-C5` dual-band Wi-Fi 6 / BLE 5) inside the custom two-piece **Rev C Ultra-Slim** parametric enclosure (`cad/defender_enclosure.py`, **`33.6 mm` main body / `40.6 mm` incl. `7.0 mm` slanted glare brow**).

![Assembly & Wiring Blueprint](assembly_diagram.png)

---

## 1. Pre-Print Caliper Verification (When Hardware Arrives)

All critical display and sensor dimensions live as top-level named constants at the top of [`cad/defender_enclosure.py`](../cad/defender_enclosure.py). Before printing your final fit shell, take 60 seconds with calipers on the **Waveshare `8-DSI-TOUCH-A`** and **`ESP32-P4-WIFI6-DB-M`** to confirm:

| Parameter in `defender_enclosure.py` | Prototype Default | What to Measure |
| :--- | :---: | :--- |
| `DISP_GLASS_W` / `DISP_GLASS_H` | `194.0` × `119.0 mm` | Outer cover glass width & height |
| `DISP_VA_W` / `DISP_VA_H` | `172.82` × `108.24 mm` | Active illuminated display area |
| `DISP_THICK` | `11.6 mm` | Total display module thickness (front glass to backplate) |
| `P4_W` / `P4_H` / `P4_STANDOFF_H` | `21.0` × `76.0 mm` (`2.6 mm` standoff) | `ESP32-P4-WIFI6-DB-M` PCB outline & underside `2×20` pin-tail length |
| `PATCH_W` / `PATCH_H` / `PATCH_D` | `45.0` × `45.0` × `9.0 mm` | SparkFun `GPS-14987` active ceramic patch module |

*(Adafruit BNO085 `4754`, SparkFun VEML7700 `SEN-29211`, and SparkFun NEO-M9N `GPS-17285` outlines and mounting hole coordinates were extracted directly from the manufacturers' official `.brd` / `.kicad_pcb` files.)*

---

## 2. 3D Printing Guide (Prusa Core One+)

Both enclosure halves fit single-piece with generous margin on the **Prusa Core One+ (`250 × 220 mm` bed)**:

| File | Footprint (`mm`) | Print Orientation | Supports | Recommended Settings |
| :--- | :---: | :--- | :--- | :--- |
| [`cad/stl/rear_housing.stl`](../cad/stl/rear_housing.stl) | `211.6 × 136.6 × 27.0` *(20.0 mm body + 7.0 mm top hooks)* | **Flat on rear wall (`Z = -20.0` on bed)** | **None** *(≤ 38.8° loft incl. corners + 0.4 mm sacrificial screw-seat bridges pass FDM DFM 100% support-free)* | `0.20 mm` Structural, 4 perimeters, 20% Gyroid infill (~195–220 g PLA prototype; **ASA** for summer dash heat) |
| [`cad/stl/front_bezel.stl`](../cad/stl/front_bezel.stl) | `211.6 × 136.6 × 20.6` | **Flat on clamshell split plane (`Z = 0` on bed)** so the 7 mm slanted brow, 45° bevels, and `"Sledge Hamer Designs"` bas-relief print face-up cleanly | **Organic supports on hidden inner display lip only** *(45° peaked top hook pockets & 0.4 mm nut-roof bridges print support-free)* | `0.20 mm` Structural, **Arachne** perimeter generator, 4 perimeters, 20% Gyroid; enable **Variable Layer Height (`0.08–0.10 mm`)** above `Z = 13.6 mm` for ultra-smooth slanted brow wings (~75–90 g PLA / ASA) |

> **Post-Print Quick Prep:** Poke or drill through the `0.4 mm` (2-layer) sacrificial print bridge membranes inside the 2 bottom rear screw seats and 2 Front Bezel nut-pocket ceilings with a `3.0 mm` bit or M3 screw — these bridges let both shells print flat, crisp, and support-free!
>
> **Summer Cabin Heat Note:** Prototype in **PLA** for fast fit-testing; print the final in-vehicle shell in **ASA** (or CNC aluminum front bezel + ASA rear housing to keep the ESP32-C5 & GPS-14987 antennas RF-transparent).

---

## 3. Fasteners & Hardware Needed (Zero Brass Heat-Set Inserts!)

- **Tackform AMPS Mount (`30 × 38 mm`):** `4× M4 × 16 mm` stainless bolts + `4× M4 hex nuts` (drop into internal captive hex pockets; clears 3.5–6.0 mm Tackform plate + 5.4 mm housing wall with full engagement and ≥7.5 mm display clearance).
- **Hook-and-Swing Clamshell Closure (2 Bottom Bolts Only):** `2× M3 × 12 mm` socket head cap screws + `2× DIN 934 M3 hex nuts` (drop into internal side-entry anti-rotation pockets in `Front_Bezel` — permanently trapped once the display seats! `7.6 mm` clamped stack gives `4.4 mm` thread engagement / `+2.0 mm` full protrusion past the nut with `1.9 mm` tip margin).
- **Internal Sensor Boards & Retention Straps:**
  - `4× M2.5 × 5 mm` screws for **Adafruit BNO085 (`4754`)**
  - `4× M3 × 5 mm` **low-profile button-head** (or nylon) screws for **SparkFun VEML7700 (`SEN-29211`)** *(keeps ≥2.5 mm display clearance on the 18° skyward ramp)*
  - `4× M3 × 5 mm` screws for **SparkFun NEO-M9N SMA (`GPS-17285`)**
  - `4× M3 × 5 mm` screws + small strap/EVA foam pad on the flanking retention bosses for **ESP32-P4-WIFI6-DB-M** & **`GPS-14987`** patch
  - `2×` small `2.5 mm` nylon zip-ties for the floor coax coil retention loops
- **Interconnects:**
  - **Ultra-Slim 6-Pin Low-Profile Wiring on `ESP32-P4-WIFI6-DB-M`:** Because the ultra-slim rear cavity is `16.5 mm` deep (`12.3 mm` above the P4 PCB), do **not** stack tall straight `14 mm` female Dupont housings vertically on the pre-soldered `2×20` header. Use **low-profile right-angle side-exit sockets** (or solder directly at the base of the 6 pins with heat-shrink) for the **4× I2C pins** (`3.3V / GND / GPIO7 / GPIO8` → `SparkFun PRT-17912`) and the **2× display `5V / GND` power pins**, keeping the header stack `≤ 9.5 mm` (`2.8 mm` clear of the display backplate).
  - `2×` `50 mm` Flexible Qwiic cables (`SparkFun PRT-17260`)
  - Included **2-lane MIPI-DSI FPC ribbon** from the `8-DSI-TOUCH-A` box

---

## 4. Electrical Wiring & Pinout

### Shared I2C Bus (`ESP32-P4-WIFI6-DB-M` ↔ Qwiic Chain)

| Wire Color (Qwiic) | `ESP32-P4-WIFI6-DB-M` Header Pin | Signal | Notes |
| :---: | :--- | :--- | :--- |
| **Red** | `3.3V` | `+3.3V` Power | **NEVER connect to 5V!** |
| **Black** | `GND` | Ground | Common reference |
| **Blue** | `GPIO7` | `I2C_NUM_0 SDA` | Shared with GT911 touch & LCD backlight |
| **Yellow** | `GPIO8` | `I2C_NUM_0 SCL` | 400 kHz I2C bus |

**Daisy-Chain Order (zero address conflicts):**
1. **`ESP32-P4-WIFI6-DB-M`** (`3.3V / GND / GPIO7 / GPIO8`, low-profile side-exit) → **`PRT-17912` (150 mm)** → **`Adafruit BNO085` (`0x4A`)**
2. **`BNO085`** → **`PRT-17260` (50 mm #1, `16.6 mm` clear gap)** → **`SparkFun VEML7700` (`0x10`)**
3. **`VEML7700`** → **`PRT-17260` (50 mm #2)** → **`SparkFun NEO-M9N SMA` (`0x42`)**

```mermaid
flowchart LR
  USBC["Defender Cabin USB-C\n(3A 90° Cable)"] -->|5V Power| P4["Waveshare ESP32-P4-WIFI6-DB-M\n(ESP32-P4 + ESP32-C5)"]
  P4 -->|"2-Lane MIPI-DSI FPC\n+ Low-Profile 5V/GND"| LCD["Waveshare 8-DSI-TOUCH-A\n(8.0\" IPS, 0x45 BK / 0x5D Touch)"]
  P4 -->|"Low-Profile 4-Pin I2C\n3.3V/GND/G7/G8 + PRT-17912"| BNO["Adafruit BNO085\nIMU + Compass (0x4A)"]
  BNO -->|"50mm Qwiic #1\n(16.6mm clear)"| VEML["SparkFun VEML7700\n18° Skyward Lux (0x10)"]
  VEML -->|"50mm Qwiic #2"| GPS["SparkFun NEO-M9N SMA\n4-Constellation GPS (0x42)"]
  GPS -->|"SMA 3.3V Active Bias\n(38mm open -X run)"| PATCH["SparkFun GPS-14987\n45x45x9mm Internal Pocket"]
  P4 -.->|"BLE 5.1 Encrypted\n(Onboard ESP32-C5)"| OBD["OBDLink CX\n+ Switched OBD-II Ext"]
```

---

## 5. Step-by-Step Mechanical Assembly

1. **Install Captive M4 Nuts & AMPS Plate First:** Clear the 2 bottom sacrificial print bridges in `Rear_Housing`, drop `4× M4` hex nuts into the recessed hexagonal pockets on the inside rear wall, and bolt your **20 mm Tackform AMPS ball plate** onto the outside back face with `4× M4 × 16 mm` screws *(use a drop of blue Loctite on final build)*.
2. **Load Captive M3 Hex Nuts into `Front_Bezel`:** Clear the 2 sacrificial print bridges in `Front_Bezel`'s nut-pocket ceilings, then slide `2× DIN 934 M3 hex nuts` into the bottom side-entry slots from inside the display bay (`X = ±84.0 mm`). Once the display seats in Step 7, both nuts are permanently trapped.
3. **Seat & Retain the Internal GPS Antenna (`GPS-14987`):** Place the `45 × 45 × 9 mm` ceramic patch module into the lower-right recessed pocket with its **tan ceramic face pointing `-Z` (against the thin `2.0 mm` RF-transparent rear wall, facing forward toward the windshield)**. Retain with a strap/EVA foam pad across the two flanking `M3` bosses (`Ø2.56 mm` self-tap pilots). Route the coax out the `-X` notch, gently coil excess 1 m RG-174 coax flat around the AMPS bay (`≥ 15 mm` bend radius), and secure it with zip-ties to the **2 floor coax tie-down loops**.
   - *Heated Windshield Fallback:* If road testing shows windshield mesh attenuation, pop the patch out and cut open the flush **`0.8 mm` knock-out pocket (`10.5 × 10.0 mm`)** on the bottom-right interior wall with a hobby knife to pass the SMA Male plug (`9.17 mm` hex nut) up to the non-heated rearview mirror frit zone.
4. **Mount the 3 Sensor Boards:**
   - Bolt **`Adafruit BNO085`** squarely onto its `4× M2.5` standoffs (upper-left, `X = -46.0 mm`) so the board edges are dead-parallel with the case horizon.
   - **Pre-plug both `50 mm` Qwiic cables (`PRT-17260`) into `SparkFun VEML7700` first**, then bolt **`VEML7700`** **face-down** (optical IC & Qwiic ports facing the `18°` ramp and the flared `Ø7 → Ø12 mm` rear optical window) using `4× M3 × 5 mm` low-profile button-head screws.
   - Bolt **`SparkFun NEO-M9N SMA`** rotated 90° onto its `4× M3` standoffs (upper-right, `X = +66.0 mm`) with the **SMA Female jack pointing LEFT (`-X`) at `Y = +24.5 mm`** (cleanly below the VEML ramp into the `38 mm` open corridor), plug in Qwiic #2, and finger-tighten the `GPS-14987` SMA Male plug onto it.
5. **Seat `ESP32-P4-WIFI6-DB-M` & Connect Low-Profile 6-Pin Wiring:**
   - Press **`ESP32-P4-WIFI6-DB-M`** into its left-side cradle (`2.6 mm` standoffs) with the **USB-C port flush at the bottom `-Y` recessed exit** (use a rear-exit up/down-angle 90° USB-C plug), the `+X` MIPI-DSI edge facing the open cutout, and the **ESP32-C5 PCB antenna cantilevered UP (`+Y`)**. Retain across the flanking `M3` clamp bosses.
   - Attach low-profile side-exit wiring on the **4 I2C pins** (`3.3V / GND / GPIO7 / GPIO8` → `PRT-17912` → `BNO085`) and **2 display `5V / GND` pins** (`≤ 9.5 mm` total header height, well clear of the display backplate).
6. **Bench Power & Firmware Test (Before Closing Shell!):**
   - Plug the 3A 90° USB-C cable through the bottom recessed port into `ESP32-P4-WIFI6-DB-M`.
   - Connect the **2-lane MIPI-DSI FPC ribbon** and low-profile **`5V / GND` power leads** between `ESP32-P4-WIFI6-DB-M` and **`Waveshare 8-DSI-TOUCH-A`**.
   - *(Optional)* Copy `firmware/main/secrets.h.example` → `firmware/main/secrets.h` if you want to customize `DEFENDER_UTC_OFFSET_HOURS` or the OTA hotspot SSID/password (default WPA2 SSID **`Defender-L663-OTA`**, password **`defender110`**, upload URL **`http://192.168.4.1/ota`**).
   - Flash firmware (`cd firmware && idf.py set-target esp32p4 && idf.py -p COMx flash monitor`) and verify: display lights up in landscape (`1280 × 800`), touch responds, I2C scan detects `0x10`, `0x42`, `0x45`, `0x4A`, and `0x5D`/`0x14`, backlight dims smoothly, pitch/roll moves live, and GPS NMEA sentences stream.
7. **Seat Display & Close Hook-and-Swing Clamshell:**
   - Lay **`Waveshare 8-DSI-TOUCH-A`** face-down inside `Front_Bezel` (trapping both bottom M3 hex nuts inside their pockets; add thin 0.5–1.0 mm EVA foam pads at the corners if desired).
   - Hold `Front_Bezel` tilted `~15°` (bottom tilted slightly forward) and slip the **3 top hook catch pockets** cleanly onto the **3 rigid `Rear_Housing` top L-hooks**, verify no cables cross the mating flange, and **swing the bottom shut** smoothly over the 2 chamfered lower alignment dowel pins.
   - Fasten the **2 bottom `M3 × 12 mm` SHCS** from the rear bevel tunnels into the captive M3 hex nuts (`4.4 mm` full engagement).
8. **In-Vehicle Final Calibration:**
   - Clamp onto your Defender's 20 mm Tackform rail, plug the 3A 90° USB-C cable into the cabin USB-C port, pair with **OBDLink CX** (automatic on first boot; use `RE-PAIR / FORGET BLE` in Diagnostics if needed), tap **ZERO LEVEL** on level pavement, and run **COMPASS CAL** (360° turn in an open lot).
