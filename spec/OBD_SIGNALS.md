# Defender L663 P400 — OBD-II & JLR UDS Signal Reference

This document explains every CAN / OBD-II / Mode 22 UDS signal decoded by the Defender L663 P400 Gauge Cluster, where its interpretation lives in code, which signals have been verified live on the vehicle, and which enum states still need live capture.

## Where Signal Interpretations Live

| Layer | File(s) | Role |
| :--- | :--- | :--- |
| **Authoritative Spec (Single Source of Truth)** | [`spec/cluster_config.json`](./cluster_config.json) | Defines `obd_poll_table` (fast dials), `obd_ext_poll_table` (Chassis & 48V health), `obd_signal_enums` (`gear`, `susp_height`, `terrain_mode`), `p400_probe_list`, and `known_dtcs`. |
| **Cross-Target Parity Gate** | [`tests/test_spec_parity.py`](../tests/test_spec_parity.py) | Mechanically verifies that C, Kotlin, JavaScript, and Python all stay in 1:1 sync with `spec/cluster_config.json` (fails CI on any drift). |
| **Raw Byte → Value Decoders** | [`firmware/main/obd_protocol.c`](../firmware/main/obd_protocol.c) (ESP32-P4 C) & [`ObdProtocol.kt`](../android/app/src/main/java/com/defenderl663/gauge/ObdProtocol.kt) (Android Kotlin) | Parse raw ELM327 / STN2120 ASCII hex responses (including ISO-TP multi-frame and UDS `7F <sid> 78` ResponsePending) into engineering units. |
| **Raw Enum → UI Label Formatters** | [`ui/defender_logic.c`](../ui/defender_logic.c) (LVGL C) & [`sim/web_preview/index.html`](../sim/web_preview/index.html) (Android/Web JS) | Convert raw enum bytes (`gear_raw`, `susp_height_raw`, `terrain_mode_raw`) into human-readable labels and Chassis height-bar levels. Unknown values print raw hex (`0xXX` / `LVL 0xXX` / `MODE 0xXX`) so new states can be spotted on-screen. |

---

## 1. Fast-Tier Gauge Signals (`obd_poll_table`)

Polled continuously every cycle (ISO 15765-4 CAN 11-bit 500 kbps, `ATSP6`).

| Metric | Module | TX / RX | Command | Formula | Live Capture Example | Status |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| Coolant Temp | ECM | `7E0` / `7E8` | `01051` | `(A - 40) °C → °F` | `41 05 65` → `61 °C` (`141.8 °F`) | Verified live |
| Barometric Pressure | ECM | `7E0` / `7E8` | `01331` | `A kPa` (cached for Boost) | `41 33 62` → `98 kPa` | Verified live |
| Intake MAP (Boost) | ECM | `7E0` / `7E8` | `010B1` | `(MAP - Baro) × 0.14503774 PSI` | `41 0B 2B` → `43 kPa` (`-8.0 PSI` vac) | Verified live |
| Intake Air Temp | ECM | `7E0` / `7E8` | `010F1` | `(A - 40) °C → °F` | `41 0F 4E` → `38 °C` (`100.4 °F`) | Verified live |
| Engine Load | ECM | `7E0` / `7E8` | `01041` | `A × 100 / 255 %` | `41 04 33` → `20%` | Verified live |
| 12V Battery Voltage | ECM | `7E0` / `7E8` | `01421` | `uint16(A,B) / 1000 V` | `41 42 3A C0` → `15.04 V` (normal smart-charge idle is `15.1–15.2 V`) | Verified live |
| Engine Oil Temp | ECM | `7E0` / `7E8` | `015C1` | `(A - 40) °C → °F` | `41 5C 5A` → `50 °C` (`122 °F`, matches `2203F3`) | Verified live |
| Engine Oil Pressure | ECM | `7E0` / `7E8` | `220415` | `uint16(A,B) kPa × 0.14503774 PSI` | `62 04 15 01 2C` → `300 kPa` (`43.5 PSI`) | Verified live |
| Trans Fluid Temp | TCM | `7E1` / `7E9` | `221E69` | `(A - 40) °C → °F` | `62 1E 69 4F` → `39 °C` (`102.2 °F`) | Verified live |
| Torque Converter Temp | TCM | `7E1` / `7E9` | `221F12` | `(A × 2 - 40) °C → °F` | `62 1F 12 27` → `38 °C` (`100.4 °F`) | Verified live |
| 48V MHEV SOC | BECM | `7E4` / `7EC` | `22F45B` | `A × 100 / 255 %` | `62 F4 5B F7` → `96.9%` | Verified live |

---

## 2. Extended Chassis & 48V MHEV Signals (`obd_ext_poll_table`)

Polled on a tiered lower cadence (Tier 1 = medium, Tier 2 = slow) so fast gauge dials stay responsive.

### Drivetrain & Transfer Case
| Signal | Module | TX / RX | Command | Tier | Formula / Interpretation | Live Capture Example | Status |
| :--- | :--- | :--- | :--- | :---: | :--- | :--- | :--- |
| Calculated Engine Torque | ECM | `7E0` / `7E8` | `221E00` | 1 | `(int16(A,B) / 10) Nm × 0.737562 → lb-ft` | `02 42` → `57.8 Nm` (`42.6 lb-ft`) | Verified live |
| ZF 8HP Gear Engaged | TCM | `7E1` / `7E9` | `221E1F` | 1 | See `gear` enum below | `0x46` (P), `0x80` (N) | Partially verified |
| **Transfer Case Range (4-HI / 4-LO)** | **TCCM** | **`761` / `769`** | **`22D125`** | **1** | **Signed `int16(A,B)` shift actuator position: `>= +100` → `4-HI`, `<= -100` → `4-LO` (`±100` deadband holds prior state mid-shift)** | **`03 63` (`+867`) = 4-HI; `FC DC` (`-804`) = 4-LO** | **Verified live** |

### Air Suspension, Terrain & Wheel Speeds
| Signal | Module | TX / RX | Command | Tier | Formula / Interpretation | Live Capture Example | Status |
| :--- | :--- | :--- | :--- | :---: | :--- | :--- | :--- |
| Air Spring Pressure (FR / FL / RR / RL) | AIRSUS | `710` / `718` | `223B03`..`06` | 1 | `B / 5.0 PSI` (byte 2 of 2-byte payload) | `00 A1 / A0 / 99 / 9A` → `32.2 / 32.0 / 30.6 / 30.8 PSI` | Verified live |
| Air Suspension Ride Height | AIRSUS | `710` / `718` | `223B3C` | 1 | See `susp_height` enum below | `0x04` (NORMAL), `0x02` (OFF-ROAD) | Partially verified |
| Terrain Response Mode | AIRSUS | `710` / `718` | `223B4D` | 1 | See `terrain_mode` enum below | `0x00` (AUTO) | Partially verified |
| 4-Corner Wheel Speeds | ABS/DSC | `7E6` / `7EE` | `222808` | 1 | 4× `uint16 × (16313 / 250000) km/h × 0.621371 → mph` (ISO-TP multi-frame) | `00 00 ...` parked | Verified live |

### TPMS (4 Running Corners — Spare Omitted)
| Signal | Module | TX / RX | Command | Tier | Formula / Interpretation | Live Capture Example | Status |
| :--- | :--- | :--- | :--- | :---: | :--- | :--- | :--- |
| Tire Pressure (FL / FR / RR / RL) | TPMS | `751` / `759` | `222076`..`79` | 2 | `uint16(A,B) × 0.01373 bar × 14.503774 → PSI` | `00 EB / EC / CE / CD` → `46.8 / 47.0 / 41.0 / 40.8 PSI` | Verified live (matches dash) |
| Tire Temp (FL / FR / RL / RR) | TPMS | `751` / `759` | `222A0A`..`0D` | 2 | `(A - 50) °C → °F` | `3A / 3A / 39 / 39` → `46.4 / 46.4 / 44.6 / 44.6 °F` | Verified live |

### 48V MHEV Battery Health
| Signal | Module | TX / RX | Command | Tier | Formula / Interpretation | Live Capture Example | Status |
| :--- | :--- | :--- | :--- | :---: | :--- | :--- | :--- |
| 48V Pack Voltage | BECM | `7E4` / `7EC` | `22490F` | 2 | `uint16(A,B) / 100.0 V` | `11 C8` → `45.52 V` | Verified live |
| 48V Cell Voltage Max / Min | BECM | `7E4` / `7EC` | `224903` / `04` | 2 | `uint16(A,B) mV` (UI displays spread `Δ = max - min`) | `0C B1` / `0C AD` → `3249 / 3245 mV` (`Δ4 mV`) | Verified live |
| 48V Pack Temp Max / Min | BECM | `7E4` / `7EC` | `224905` / `06` | 2 | `(A - 40) °C → °F` | `40` / `3E` → `75.2 / 71.6 °F` | Verified live |

---

## 3. Enum Lookup Tables (`obd_signal_enums`)

### Gear Engaged (`TCM 7E1 221E1F`)
| Raw Byte | UI Label | Status | Notes |
| :---: | :---: | :--- | :--- |
| `0x46` | `P` | **Verified live** | Observed parked (2026-12-30) |
| `0x80` | `N` | **Verified live** | Observed Neutral during 4-HI/4-LO shift (2026-12-31) |
| `0x00` | `N` | Fallback | Generic ZF 8HP Neutral value |
| `0x82` | `R` | Provisional (TBD) | Needs live Reverse check |
| `0x01`..`0x08` | `D1`..`D8` | Provisional (TBD) | Needs live Drive check (other values display raw `0xXX`) |

### Air Suspension Ride Height (`AIRSUS 710 223B3C`)
| Raw Byte | UI Label | Height Bars Lit | Status | Notes |
| :---: | :---: | :---: | :--- | :--- |
| `0x04` | `NORMAL` | 2 of 3 (`level 1`) | **Verified live** | Observed parked and in 4-HI |
| `0x02` | `OFF-ROAD` | 3 of 3 (`level 2`) | **Verified live** | Observed automatically when shifting to 4-LO (air suspension auto-raises) |
| *Other* | `LVL 0xXX` | 1 of 3 (`level 0`) | **TBD on vehicle** | Lower to **Access** height (or raise to **Off-Road 2**) and read the hex code directly from the Chassis page to add here |

### Terrain Response Mode (`AIRSUS 710 223B4D`)
| Raw Byte | UI Label | Status | Notes |
| :---: | :---: | :--- | :--- |
| `0x00` | `AUTO` | **Verified live** | Default observed state |
| `0x01`..`0x06` | `COMFORT`, `GRASS / SNOW`, `MUD / RUTS`, `SAND`, `ROCK CRAWL`, `WADE` | Provisional (TBD) | Cycle Terrain Response selector on vehicle to confirm exact mapping |

---

## 4. Observed-But-Excluded Signals & Known Gotchas

- **`7E1 22201C` (Mislabeled in OBDb):** Upstream `OBDb/Land-Rover-Defender` labeled this "Transfer Case Range", but live testing proved it is actually **TCM Park/Neutral status** (`00 01` in Park/Neutral, `00 00` in Drive/Reverse regardless of 4-HI or 4-LO). Replaced by `761 22D125`.
- **`751 22207A` (Spare Tire Pressure):** Returns `00 00` when parked because the rear-door spare tire sensor does not wake unless rolling. Intentionally excluded from live UI.
- **Other responding TCCM (`761`) DIDs observed during 4-HI/4-LO scan (not currently polled):**
  - `22D117` (`0x3E → 0x3F`, likely shift motor/clutch temp `22 → 23 °C`), `22D11C` (`0x3E`, `22 °C`), `221946` (`0x0557 → 0x053D`, TCCM supply voltage `13.67 → 13.41 V`), plus static DIDs `22D111`, `22D11D`, `22D13D`, `22D13E`, `22D144`, `22D14D`, `221969`, `22196C`, `22198A`.
- **AIRSUS (`710`) height sensor raw channels:** `223B71` (front) and `223B72` (rear) changed during the 4-HI → 4-LO lift (`44 → 6F`, `8F → 6F`); not polled since `223B3C` gives the discrete ride-height state cleanly.

---

## 5. Future Ideas

- **Trail Air-Down Target PSI:** Optional configurable target PSI on the Chassis / Off-Road pages so individual TPMS tire readouts highlight green once aired down to the target trail pressure.
