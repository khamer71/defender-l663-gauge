# Telemetry Expansion & UI Representation TODO

Tracks verified and newly discovered Defender L663 (P400 MHEV + ZF 8HP76) OBD-II / UDS modules from `spec/cluster_config.json` (`discovered_modules_todo` + `p400_probe_list`) and open UX design decisions for how to surface them without cluttering the 6-gauge On Road cluster.

---

## Confirmed & Active Live Gauges (`obd_poll_table`)
- **Coolant Temp** (`7E0` `0105`): Confirmed live (`120.2 °F` warmup).
- **Engine Oil Temp** (`7E0` `015C`): Confirmed live (`100.4 °F` warmup, switched from unsupported `2203F4`).
- **Intake Air Temp** (`7E0` `010F`): Confirmed live (`84.2 °F`).
- **Boost Pressure** (`7E0` `0133` + `010B`): Confirmed live (`-9.1 PSI` idle vacuum → dial widened to `-12..24 PSI`).
- **Engine Load** (`7E0` `0104`): Confirmed live (`16.1%` idle).
- **12V System Voltage** (`7E0` `0142`): Confirmed live (`15.06–15.2 V` MHEV smart charging → dial widened to `11–16 V`, caution `15.5 V`, alert `15.7 V`).
- **Trans Fluid Temp** (`7E1` `221E69`, `A - 40 °C`): Updated to verified L663 ZF 8HP DID (re-probe on vehicle to confirm).
- **Torque Converter Temp** (`7E1` `221F12`, `2*A - 40 °C`): Added as swappable On Road analog dial (`100–340 °F`, cold `≤140 °F`, watch `260 °F`, alert `290 °F`).
- **48V MHEV SOC** (`7E4` `22F45B`, `A * 100 / 255` %): Updated from `224903` (which turned out to be Max Cell Voltage `3.206 V`) to L663 MHEV SOC DID (re-probe on vehicle to confirm).

---

## TODO — How to Represent Newly Added Modules

### 1. TPMS — 4-Corner + Spare Tire Pressures & Temps (`751` → `759`)
- **DIDs:** `222076` (FL), `222077` (FR), `222078` (RR), `222079` (RL), `22207A` (Spare), `222A0A`–`222A0D` (Tire Temps).
- **Open UI Questions:**
  - Add a compact 4-corner (+ spare) top-down vehicle schematic card on **Off Road** (or a 4th swipeable **Chassis / 4x4i** page)?
  - Allow setting a trail **target air-down PSI** (e.g., `22 PSI`) so tires turn green when aired down to target and alert on rapid puncture drop?
  - Poll at low cadence (~0.2–0.5 Hz) so TPMS doesn't slow down high-rate engine/trans polling.

### 2. Air Suspension & Terrain Mode (`710` → `718`)
- **DIDs:** `223B03`–`223B06` (FR/FL/RR/RL air spring pressures), `223B3C` (height), `223B4D` (driving/terrain mode).
- **Open UI Questions:**
  - Pair directly with TPMS on a unified **4-Corner Chassis Card** (showing PSI + air-spring pressure + height level per corner)?
  - Show current **Ride Height** (`ACCESS` / `NORMAL` / `OFF-ROAD`) and **Terrain Mode** as a compact status pill on the **Off Road** page?
  - Need one live capture while cycling Access → Normal → Off-Road height and Terrain modes to map exact enum values for `223B3C` and `223B4D`.

### 3. ZF 8HP Gear Engaged & Transfer Case Range (`7E1` → `7E9`)
- **DIDs:** `221E1F` (Gear Engaged), `221E12` (Gear Commanded), `22201C` (Transfer Case High=1 / Low=0), `22D9E0` (Engine Torque).
- **Open UI Questions:**
  - Display live **Gear (`P`/`R`/`N`/`D1`–`D8`) + Range (`4-HI`/`4-LO`)** as a subtle OEM badge in the topbar next to `P400`, or on the **Off Road** horizon panel?
  - Need live capture in `P`, `R`, `N`, `D1..D3`, and `4-LO` to confirm non-numeric gear enum bytes (`0x46`, `0x82`, etc.).

### 4. 48V MHEV Battery Health (`7E4` → `7EC`) & DC-DC (`753` → `75B`)
- **DIDs:** `22490F` (48V Pack Voltage), `224903`/`224904` (Max/Min Cell Voltage mV), `224905`/`224906` (Max/Min Pack Temp), `224801` (Pack Current — observed `0x7530 = 30000` at idle, likely offset `30000` = `0.0 A`), `753` `224837`/`22DD02`.
- **Open UI Questions:**
  - Surface a **48V MHEV Pack Health** summary (Pack V, Cell Balance ΔmV, Pack Temp) on **Diagnostics**, or make **48V Pack Voltage** / **48V Pack Temp** swappable On Road dials?

### 5. Extra Engine Telemetry (`7E0` → `7E8`) & 4-Corner Wheel Speeds (`7E6` → `7EE`)
- **DIDs:** `7E0` `220415` (Engine Oil Pressure, kPa → PSI), `7E0` `221E00` (Calculated Engine Torque, Nm → lb-ft), `7E6` `222808` (4-corner wheel speeds).
- **Open UI Questions:**
  - If `220415` (Engine Oil Pressure) hits on Ken's P400, promote it to a swappable **Oil Pressure (`0–100 PSI`)** analog dial (Slot #12 in the 4×3 gauge picker!).
  - Use `7E6` `222808` wheel speed differential to highlight individual spinning wheels on a future **Off Road / 4x4i** card?
