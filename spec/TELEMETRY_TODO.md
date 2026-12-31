# Telemetry Expansion & UI Representation Status

Tracks verified Defender L663 (P400 3.0L I6 MHEV + ZF 8HP76) OBD-II / UDS modules from Ken's 46/47-hit live scan (2026-12-30), implemented surfaces, and remaining vehicle enum verification items.

---

## Confirmed & Active Live Gauges (`obd_poll_table` — Fast Cycle)
- **Coolant Temp** (`7E0` `0105`): Confirmed live (`120.2 °F` warmup).
- **Engine Oil Temp** (`7E0` `015C`): Confirmed live (`100.4 °F` warmup).
- **Engine Oil Pressure** (`7E0` `220415`): Confirmed live (`0x012C = 300 kPa = 43.5 PSI` at idle). Added as Slot #12 swappable analog dial (`0–100 PSI`, low-end watch `≤18 PSI`, alert `≤12 PSI`).
- **Intake Air Temp** (`7E0` `010F`): Confirmed live (`84.2 °F`).
- **Boost Pressure** (`7E0` `0133` + `010B`): Confirmed live (`-9.1 PSI` idle vacuum; dial `-12..24 PSI`).
- **Engine Load** (`7E0` `0104`): Confirmed live (`16.1%` idle).
- **12V System Voltage** (`7E0` `0142`): Confirmed live (`15.06–15.2 V` MHEV smart charging; dial `11–16 V`, caution `15.5 V`, alert `15.7 V`).
- **Trans Fluid Temp** (`7E1` `221E69`, `A - 40 °C`): Confirmed live (`102.2 °F`).
- **Torque Converter Temp** (`7E1` `221F12`, `2*A - 40 °C`): Confirmed live (`100.4 °F`; dial `100–340 °F`, cold `≤140 °F`, watch `260 °F`, alert `290 °F`).
- **48V MHEV SOC** (`7E4` `22F45B`, `A * 100 / 255` %): Confirmed live (`96.9%`).

---

## Implemented Extended Modules (`obd_ext_poll_t` — Tiered Polling)

### 1. New 4th Page: `CHASSIS` (Topbar Tab #3)
- **4-Corner TPMS (`751` → `759`, slow tier every 10th cycle — LIVE VERIFIED ON VEHICLE):**
  - `222076` (FL), `222077` (FR), `222078` (RR), `222079` (RL) — `(A*256+B) * 0.01373 * 14.503774` PSI (`46.8 / 47.0 / 41.0 / 40.8 PSI` live, confirmed accurate against Defender cluster). Note: spare tire (`22207A`) intentionally omitted because the tailgate spare TPMS sensor sleeps while stationary.
  - `222A0A`–`222A0D` (FL/FR/RL/RR Tire Temps) — `A - 50 °C` (`46.4 / 44.6 °F` live).
- **Air Suspension & Terrain Mode (`710` → `718`, medium tier every 4th cycle):**
  - `223B03` (FR), `223B04` (FL), `223B05` (RR), `223B06` (RL) Air Spring Pressures — `B / 5.0` PSI (`32.2 / 32.0 / 30.6 / 30.8 PSI` live).
  - `223B3C` Ride Height (`0x04` = `NORMAL` live) & `223B4D` Terrain Mode (`0x00` = `AUTO` live).
- **ZF 8HP Drivetrain & Engine Torque (`7E1` → `7E9`, `7E0` → `7E8`, medium tier):**
  - `7E1` `221E1F` Gear Engaged (`0x46` = `P`, `0x00` = `N`, `0x82` = `R`, `1..8` = `D1..D8`), `7E0` `221E00` Calculated Engine Torque (`57.8 Nm = 42.6 lb-ft` live).
  - **Transfer Case Range (`RANGE` tile):** `7E1` `22201C` was proven on-vehicle (and in OBDb 2023/2025 Defender captures) to be a **TCM Park/Neutral flag** (`00 01` in P/N, `00 00` in Drive/Reverse regardless of 4-HI/4-LO), NOT transfer case range. Removed from live polling so `RANGE` cleanly shows `--` until the real `TCCM` (`761` → `769`) High/Low range DID is identified via the built-in `SCAN TCCM (761)` + `DIFF 4-HI / 4-LO` prober.
- **4-Corner Wheel Speeds (`7E6` → `7EE`, medium tier):**
  - `222808` (ISO-TP multi-frame, 4× uint16 FL/FR/RL/RR × `16313 / 250000` km/h → mph).

### 2. 48V MHEV Battery Health (`7E4` → `7EC`, slow tier every 10th cycle)
- Surfaced on both **CHASSIS** (48V MHEV Health card) and **DIAGNOSTICS** (6th status row `48V MHEV`).
- `22490F` Pack Voltage (`45.52 V`), `224903`/`224904` Max/Min Cell Voltage (`3249 / 3245 mV`, `Δ4 mV`), `224905`/`224906` Max/Min Pack Temp (`A - 40 °C` → `75.2 / 71.6 °F`).

---

## Remaining Live Verification TODOs
- **Transfer Case High/Low Range (`TCCM` `761` → `769`):** Run `SCAN TCCM (761)` in 4-HI, then shift to 4-LO and tap `DIFF 4-HI / 4-LO` in the Android PID Prober modal to identify the exact TCCM DID/bit that toggles between High and Low range.
- **Ride Height Enum (`710` `223B3C`):** Capture live bytes in Access, Off-Road 1, and Off-Road 2 (currently `0x04` confirmed as `NORMAL`; non-mapped values safely display `LVL 0xNN`).
- **Terrain Mode Enum (`710` `223B4D`):** Capture live bytes across Comfort, Grass/Snow, Mud/Ruts, Sand, Rock Crawl, and Wade (currently `0x00` confirmed as `AUTO`; non-mapped values safely display `MODE 0xNN`).
- **Gear Enum (`7E1` `221E1F`):** Confirmed in OBDb L663 captures (`0x46`=P, `0x00`=N, `0x82`=R, `1..8`=D1..D8); unmapped bytes display `0xNN`.
- **Future Idea — Trail Air-Down Target PSI:** Optional configurable target PSI on Chassis/Off-Road so tires highlight green at target trail pressure.
