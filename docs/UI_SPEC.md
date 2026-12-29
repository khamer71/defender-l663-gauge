# UI Specification & Requirements — Defender L663 P400 Gauge Cluster

**Document Purpose:** Authoritative functional, visual, and behavioral specification for the Land Rover Defender 110 (L663, US-spec P400 MHEV) custom touch gauge cluster UI. This specification captures every design choice and behavior implemented in the interactive web prototype (`sim/web_preview/index.html`) and aligned with the shared C interface headers (`ui/telemetry.h`, `ui/defender_ui.h`) for LVGL C implementation and automated simulation testing.

**Baseline Implementation Audited:** `sim/web_preview/index.html` (default target mode: `8.0" All-in-One 1280x800`, `6-Gauge Pure Analog 3x2`), `ui/telemetry.h`, and `ui/defender_ui.h`.

---

## 1. Target Hardware Canvas & Display Geometry

| Parameter | Requirement / Specification |
|---|---|
| Target Display Module | Waveshare `8-DSI-TOUCH-A` (8.0" `1280 x 800` IPS optical-bonded thin-bezel 10-pt touch, `186.4 x 119.0 mm` / `7.34" x 4.69"`, `6.8 x 5.4 mm` bezel) + `ESP32-P4-WIFI6-M` |
| Logical Resolution | `1280 x 800` px (`DEFENDER_DISP_HOR_RES = 1280`, `DEFENDER_DISP_VER_RES = 800`) |
| Physical Active Area | `6.80" x 4.26"` (`172.8 x 108.2 mm`, ~8.03" diagonal) |
| Unit System | US Imperial everywhere (`°F`, `PSI`, `MPH`, `FT`, `V`, `%`, `°`) |
| Typography | Clean geometric sans-serif (`Segoe UI` / `Inter` / `Roboto` fallback), `tabular-nums` for numeric readouts, uppercase headers/labels with wide letter-spacing; explicit weights (`600`, `700`, `800`) specified per component below |
| Touch Ergonomics | Large gloved-finger-friendly hit targets; all interactive elements disable text selection (`user-select: none`); gauge tiles provide `:active` press feedback (`scale(0.985)`) and `ZERO LEVEL` provides `:active` press feedback (`scale(0.98)`) |

---

## 2. Global Navigation & Top Header Bar

### 2.1 Pages & Navigation Gestures
The UI consists of three top-level pages:
- **Page 0 (`ON ROAD`):** Default boot screen. 6-gauge pure analog instrument cluster (`3 x 2` grid) with tap-to-swap customization and batch Save-to-Default workflow.
- **Page 1 (`OFF ROAD`):** Artificial horizon (Pitch & Roll) with degree scale and warning arcs, stacked Magnetic Compass + GPS Heading + Elevation card, `2 x 2` Trail Thermal & Stress Markers, and full-width bottom GPS coordinates/fix/speed bar.
- **Page 2 (`DIAGNOSTICS`):** 3-column layout with OBD-II Trouble Codes (DTC scan/clear), configurable Warning Thresholds with explicit Make Default / Revert / Restore Factory workflow, and Display/Sensors/OTA controls and modals.

**Navigation Methods:**
1. **Topbar Navigation Tabs:** Tapping `ON ROAD`, `OFF ROAD`, or `DIAGNOSTICS` switches immediately to that page.
2. **Horizontal Swipe Gesture:** A pointer/touch swipe anywhere on `#screen` with predominantly horizontal displacement (`|dx| > 90 px` AND `|dx| > |dy|`) cycles pages with wrap-around:
   - Swipe left (`dx < -90 px`): `(page + 1) % 3`
   - Swipe right (`dx > +90 px`): `(page - 1 + 3) % 3`
   - **Modal Safety Guard:** Horizontal swipe page switching MUST be suppressed whenever any modal (`#pickerModal`, `#otaModal`, or `#calModal`) is open.
3. Switching to Page 1 (`OFF ROAD`) triggers an immediate re-render of the Off Road view so the sliding compass tape aligns accurately against the visible container width.

### 2.2 Top Header Bar (`.topbar`)
- **Geometry:** Fixed height `108 px`, horizontal padding `16 px`, `var(--surface)` background, `1 px` bottom border (`var(--border)`).
- **Left — Brand Identity:** `DEFENDER` (`21 px`, weight `700`, `0.11em` tracking) followed by an accented `P400` pill (`14 px`, weight `700`, `0.09em` tracking, `var(--accent-dim)` background, `1 px solid var(--accent)` border, `var(--accent)` text).
- **Center — Navigation Tabs:** Rounded container (`var(--bg)`, `1 px solid var(--border)`, `7 px` padding, `12 px` radius, `6 px` gap) containing `ON ROAD`, `OFF ROAD`, and `DIAGNOSTICS` (`19 px` vertical / `16 px` horizontal padding, `18 px`, weight `700`, `0.08em` tracking). The active tab uses `var(--surface-2)` fill, `var(--text)` foreground, and a `3 px` bottom inset bar in `var(--accent)`.
- **Right — Status & Contextual Controls (`10 px` gap):**
  1. **Live Clock (`#headerClock`):** Always visible on all pages and in all states (including during On Road layout editing). `20 px`, weight `800`, `tabular-nums`, `15 px x 14 px` padding, `var(--bg)` fill with `1 px solid var(--border)`. Refreshes on lighting updates and on a `15-second` interval. Formats according to `clock24`:
     - `12-Hour` (default): `H:MM AM` / `H:MM PM` (`h = hours % 12 || 12`, zero-padded minutes).
     - `24-Hour`: `HH:MM` (zero-padded hours and minutes).
     - When `time_valid == false` on hardware (before GPS/RTC sync): displays `--:--`.
  2. **Normal State (when On Road layout matches saved default and no save flash is active):**
     - **BLE Status Pill (`#obdStatusBadge`):** Glowing `10 px` `var(--accent)` dot + `OBDLink` (`16 px`, weight `600`, `17 px x 12 px` padding). When `obd_connected == false` on hardware, dot switches to `var(--amber)` (no glow) and label reads `NO OBD` in `var(--muted)`.
     - **Day/Night Toggle (`#nightToggleBtn`):** `17 px`, weight `700` button (`18 px x 16 px` padding, `var(--surface-2)` fill). Label displays `DAY` or `NIGHT`, appending ` • A` whenever Auto-Dim is enabled (`DAY • A` or `NIGHT • A`).
     - **Day/Night Tap Behavior (`toggleNightManual`, Single-Tap Override):**
       - Computes `currentlyNight = autoDim ? (lux < 80 || nightManual) : nightManual`.
       - If `currentlyNight` is `true`: sets `nightManual = false`, and if `autoDim && lux < 80`, disables `autoDim` for the current session (`autoDim = false` without overwriting persisted NVS/`localStorage`, reflected on Diagnostics until reboot) so `DAY` takes effect immediately in **1 tap**.
       - If `currentlyNight` is `false`: sets `nightManual = true`, switching immediately to `NIGHT` (or `NIGHT • A` if `autoDim` is ON and `lux >= 80`).
  3. **Contextual On Road Layout Save Bar (`#layoutSaveGroup`):** Whenever `slots` differs from `savedSlots` OR `slotsSavedFlash` is active, `#obdStatusBadge` and `#nightToggleBtn` are temporarily hidden and replaced in the header by:
     - **Dirty state:** `SAVE DEFAULT` (`2 px solid var(--accent)`, `var(--accent-dim)` fill, `var(--text)`) and `REVERT` (`2 px solid var(--border)`, `var(--surface-2)` fill, `var(--muted)`). Both are `16 px`, weight `800`, `15 px x 15 px` padding.
     - **Post-save confirmation (`1400 ms`):** `SAVE DEFAULT` text changes to `SAVED ✓`, button is disabled (`opacity: 0.9`, non-interactive), and `REVERT` hides. After `1400 ms`, `slotsSavedFlash` clears and `updateLayoutSaveBar()` restores `OBDLink` + `DAY/NIGHT` (if slots are clean). Any new slot edit or revert cancels an active flash timer immediately.
     - Because this control lives in the shared topbar, it does not obscure any gauge tiles while rearranging multiple gauges, and remains accessible even if the user navigates to another page before saving or reverting.

---

## 3. Color Palettes, Visual States & Ambient Lighting

### 3.1 Color Tokens

| Token | Defender Green (Default, `.palette-oem`) | Color-Blind Safe (Selected, `:root`) | Night Trail Override (`.night-trail`) |
|---|---|---|---|
| `--bg` | `#0b0e11` | `#0b0e11` | `#080403` |
| `--surface` | `#13181e` | `#13181e` | `#120906` |
| `--surface-2` | `#192028` | `#192028` | `#1a0d08` |
| `--border` | `#25303b` | `#25303b` | `#3a1c12` |
| `--text` | `#f3f6f8` | `#f3f6f8` | `#ff9c59` |
| `--muted` | `#8b9aa8` | `#8b9aa8` | `#a65d35` |
| `--accent` (Normal) | `#32b88a` | `#38bdf8` | `#d97838` |
| `--accent-dim` | `rgba(50, 184, 138, 0.16)` | `rgba(56, 189, 248, 0.16)` | `rgba(217, 120, 56, 0.16)` |
| `--amber` (Watch / Caution) | `#f5a623` | `#f5c400` | `#ffd000` |
| `--amber-bg` | `rgba(245, 166, 35, 0.14)` | `rgba(245, 196, 0, 0.14)` | `rgba(255, 208, 0, 0.16)` |
| `--red` (Danger / Alert) | `#ff4757` | `#ff3366` | `#ff2a55` |
| `--red-bg` | `rgba(255, 71, 87, 0.18)` | `rgba(255, 51, 102, 0.20)` | `rgba(255, 42, 85, 0.24)` |
| `--sky` | `#1a2d3d` | `#162a3d` | `#1a0b07` |
| `--ground` | `#2c241b` | `#2d2219` | `#29120a` |
| `--horizon-line` | `#32b88a` | `#38bdf8` | `#ff9c59` |

### 3.2 Redundant Shape Encoding (Color-Blind Accessibility)
When the Color-Blind Safe palette (`palette === "cb"`) is selected, Watch/Caution arcs use dashed strokes in addition to high-contrast yellow (`#f5c400` or `#ffd000` in Night Trail):
- On Road analog gauge Caution arcs: `stroke-dasharray="10 4"`
- Off Road artificial horizon Roll Caution arcs: `stroke-dasharray="7 3"`
- Off Road artificial horizon Pitch Caution ladder bars and Caution limit brackets: `stroke-dasharray="8 4"`
- Alert states also pair distinct badges (`▲ CAUTION` vs `⚠ ALERT`), thicker arc strokes (`13 px` Normal, `15 px` Caution, `17 px` Alert), and a pulsing border inset glow on Alert tiles.

### 3.3 Night Trail Activation & Brightness Curve
- **Night Trail activation:** `isNight = autoDim ? (lux < 80 || nightManual) : nightManual`. When active, `.night-trail` overrides both Defender Green and Color-Blind color tokens (while retaining dashed Caution arcs if `palette === "cb"`).
- **Screen Brightness (`--brightness` CSS filter; maps to backlight PWM `45%..100%` via `on_set_backlight_pct` on ESP32-P4):**
  - When `autoDim` is ON: `brightness = 0.45 + 0.55 * min(1, lux / 400)` (ranges smoothly from `0.45` at `0 lx` to `1.00` at `>= 400 lx`, rounded to 2 decimal places).
  - When `autoDim` is OFF: `0.55` in Night Trail mode, `1.00` in Day mode.

---

## 4. Page 1: ON ROAD (6-Gauge Pure Analog Cluster)

### 4.1 Layout & Card Anatomy (Default 8.0" `3 x 2` Pure Analog)
- **Viewport Padding:** `10 px` top/bottom, `12 px` left/right.
- **Grid:** `3 columns x 2 rows` (`repeat(3, minmax(0, 1fr))` by `repeat(2, minmax(0, 1fr))`), `10 px` gap.
- **Factory Default 6 Slots (`FACTORY_SLOTS`):**
  1. Slot 1: `Coolant` (`coolant`)
  2. Slot 2: `Oil` (`oil`)
  3. Slot 3: `Trans` (`trans`)
  4. Slot 4: `12V` (`volt`)
  5. Slot 5: `Boost` (`boost`)
  6. Slot 6: `Engine Load` (`load`)
- **Card Structure (`.gauge-tile`):**
  - Padding `8 px 12 px 6 px`, `2 px` gap, `16 px` border radius, `2 px solid var(--border)` border, `var(--surface)` fill.
  - **Top:** Centered short metric title (`24 px`, weight `700`, `0.07em` tracking, uppercase, `var(--text)`).
  - **Middle:** Pure analog dial SVG (`259 x 259 px` at default 120% sizing, `max-width: 100%`, `max-height: 266 px`, `viewBox="18 18 288 288"`). No live numeric value is printed on the dial face in Pure Analog mode; only the unit string (`°F`, `V`, `PSI`, `%`, `MPH`) sits centered in the lower opening.
  - **Bottom Row (`.tile-status-row`):** `min-height: 28 px`, `4 px` top padding, `1 px solid var(--border)` top divider:
    - **Bottom-Left (Warning Badge):** Rendered ONLY in Caution (`▲ CAUTION`, `14 px`, weight `800`, `var(--amber)` on `var(--amber-bg)`) or Alert (`⚠ ALERT`, `var(--red)` on `var(--red-bg)`). When Normal (`ok`), nothing is displayed on the bottom-left (no `"NORMAL"` text).
    - **Bottom-Right (Source Badge):** Always shown (`12 px`, weight `700`, `3 px x 7 px` padding, `var(--bg)` fill, `1 px solid var(--border)`): `MODE 01`, `JLR M22`, or `GPS M10`.
  - **Alert Visual Escalation:**
    - `state-caution`: `var(--amber)` border, vertical top gradient `var(--amber-bg)` to `var(--surface)` (60% stop).
    - `state-alert`: `var(--red)` border, vertical top gradient `var(--red-bg)` to `var(--surface)` (65% stop), continuous `1.2 s` pulsing inset glow (`pulse-alert`, `rgba(255, 51, 102, 0.35)` peak).
  - **Modified Unsaved Slot Marker (`.slot-dirty`):** Any tile whose assigned metric differs from `savedSlots[idx]` shows a `9 px` glowing `var(--accent)` dot at `top: 10 px; right: 10 px`.

### 4.2 Analog Dial Geometry & Rendering Rules

#### Standard 270-Degree Analog Dial (9 of 10 metrics)
- **Coordinate Frame:** Center `(162, 162)` (`cy = 152` if digital readout is enabled in alternate simulator modes), arc radius `rArc = 128`, outer dial housing circle `r = 140` (`var(--bg)` fill, `2 px` `var(--border)` stroke).
- **Sweep:** `270°` total sweep from `-135°` (lower-left, `min`) to `+135°` (lower-right, `max`), where `0°` is 12 o'clock. Input values are clamped to `[min, max]`.
- **Track & Zone Arcs (`r = 128`, `butt` linecap):**
  - Background track: `-135°..+135°`, `var(--surface-2)`, `stroke-width: 15`.
  - Normal zone (`var(--accent)`): `stroke-width: 13`, `opacity: 0.48`.
  - Caution zone (`var(--amber)`): `stroke-width: 15`, `opacity: 0.95` (`stroke-dasharray="10 4"` when `palette === "cb"`).
  - Alert zone (`var(--red)`): `stroke-width: 17`, `opacity: 0.95`.
- **Active Progress Sweep:** For all non-`lowWarn` metrics, an inner progress arc at `r = 116` (`stroke-width: 4`, `opacity: 0.85`) sweeps from `-135°` to the current needle angle in the current state's active color (`--accent`, `--amber`, or `--red`). Intentionally omitted for `12V` (`lowWarn: true`) since danger exists at both low and high ends.
- **Ticks & Labels:**
  - `31` minor scale ticks evenly spaced across `270°` (`i = 0..30`, every `9°`), from `r = 108` inward to `r = 95` (every 5th step, `2.4 px`, `0.9` opacity) or `r = 101` (`1.3 px`, `0.45` opacity) in `var(--muted)`.
  - Major labeled ticks from `majorTicks[]`: `3 px` tick from `r = 109` to `r = 95` and `18 px`, weight `700` numeric label at `r = 78` (`y + 6`, `0.95` opacity). Each major tick and label is dynamically colored according to `evalMetricState(key, tickValue)` (`var(--red)`, `var(--amber)`, or `var(--text)`).
- **Pure Analog Unit Label:** Centered at `(162, 260)` (`x = cx`, `y = cy + 98`), `28 px`, weight `700`, `letter-spacing: 2`, `text-anchor: middle`, `var(--muted)`.
- **Needle:** Tapered polygon from base `(cx ± 4.5, cy + 16)` to tip `(cx ± 1.6, cy - 116)` with smooth `0.14 s ease-out` rotation transition. Needle body and hub ring stroke use `var(--text)` when Normal, `var(--amber)` when Caution, and `var(--red)` when Alert. Center hub: `r = 13` (`var(--surface-2)` fill, `3 px` stroke) with `r = 5` inner pin in active state color.

#### Special 360-Degree Compass Rose Dial (`GPS Heading`)
- **Coordinate Frame:** Same `viewBox="18 18 288 288"`, `cx = 162`, `cy = 162` (`152` if digital-inside mode), `rArc = 128`.
- **Rings:** Outer housing `r = 140` (`var(--bg)`, `2 px` `var(--border)`), inner accent ring `r = 128` (`var(--accent)`, `6 px`, `opacity: 0.35`).
- **Ticks & Labels:** `24` radial ticks every `15°` (`0°..345°`) from `r = 122` inward (`r = 104` / `2.8 px` at `45°` multiples; `r = 112` / `1.4 px` otherwise); `0°` (North) tick is `var(--red)`, all others `var(--muted)`. Eight compass labels at `r = 86` (`y + 6`, weight `800`): cardinals (`N, E, S, W`) `20 px` (`N` in `var(--red)`, `E/S/W` in `var(--text)`), intercardinals (`NE, SE, SW, NW`) `15 px` (`var(--muted)`).
- **Needle & Speed Behavior:** Matches the exact tapered OEM needle geometry and center hub of the other 9 gauges (`var(--text)` fill, `r = 13` hub, `r = 5` `var(--accent)` pin), rotated clockwise by `gpsHeading` degrees (`0°` = North / straight up). Never enters Caution or Alert states; displays no unit label or inner digits. Unlike the Off Road `GPS HEADING` row, the On Road `GPS Heading` dial always renders the needle at `gpsHeading` when valid regardless of vehicle speed (it does NOT display `STOPPED` when `speed < 3 mph`).

### 4.3 Complete 10-Metric Catalog & Threshold Evaluation Rules

| Metric Key | Title (`name`) | Off Road Short | Unit | Decimals | Source | Scale Range | Major Ticks | Caution (Watch) Rule | Alert (Danger) Rule |
|---|---|---|---|---|---|---|---|---|---|
| `coolant` | Coolant | `COOLANT` | `°F` | `0` | `MODE 01` | `120–270` | `120, 145, 170, 195, 220, 245, 270` | `>= thresholds.coolant - 18` (default `230°F`) | `>= thresholds.coolant` (default `248°F`) |
| `oil` | Oil | `OIL` | `°F` | `0` | `JLR M22` | `120–300` | `120, 150, 180, 210, 240, 270, 300` | `>= thresholds.oil - 35` (default `240°F`) | `>= thresholds.oil` (default `275°F`) |
| `trans` | Trans | `TRANS` | `°F` | `0` | `JLR M22` | `100–280` | `100, 130, 160, 190, 220, 250, 280` | `>= thresholds.trans - 25` (default `225°F`) | `>= thresholds.trans` (default `250°F`) |
| `volt` | 12V | `12V` | `V` | `1` | `MODE 01` | `11.0–15.5` | `11, 12, 13, 14, 15` | `<= thresholds.voltLow + 0.4` (default `12.6V`) OR `>= 14.8V` | `<= thresholds.voltLow` (default `12.2V`) OR `>= 15.0V` |
| `boost` | Boost | `BOOST` | `PSI` | `1` | `MODE 01` | `-8–24` | `-8, 0, 8, 16, 24` | Static `>= 18` | Static `>= 21` |
| `iat` | Intake | `INTAKE` | `°F` | `0` | `MODE 01` | `40–180` | `40, 75, 110, 145, 180` | Static `>= 135` | Static `>= 155` |
| `load` | Engine Load | `ENGINE LOAD` | `%` | `0` | `MODE 01` | `0–100` | `0, 25, 50, 75, 100` | Static `>= 85` | Static `>= 95` |
| `mhev` | 48V SOC | `48V SOC` | `%` | `0` | `JLR M22` | `0–100` | `0, 25, 50, 75, 100` | None | None |
| `speed` | Speed | `SPEED` | `MPH` | `0` | `GPS M10` | `0–160` | `0, 20, 40, 60, 80, 100, 120, 140, 160` | None | None |
| `gpsHeading` | GPS Heading | `GPS HDG` | `°` | `0` | `GPS M10` | `0–360` | 360° Compass Rose (`15°` ticks, 8 labels) | None | None |

### 4.4 Tap-to-Swap Picker Modal & Batch Save-to-Default Workflow
- Tapping any gauge card opens `#pickerModal` (full-screen translucent backdrop `rgba(6, 9, 12, 0.86)`; tapping outside the card dismisses it).
- **Modal Card:** `min(920 px, 92%)` wide, `2 px solid var(--accent)` border, `16 px` radius, `22 px 26 px` padding.
- **Header:** `SELECT GAUGE FOR SLOT {1..6}` (`23 px`, weight `700`, `0.09em` tracking, uppercase) on the left; `CLOSE` button on the right; `FACTORY 6` button also shown to the left of `CLOSE` whenever either `slots` or `savedSlots` differs from `FACTORY_SLOTS`.
- **Picker Grid:** `5 columns x 2 rows` listing all 10 metrics in catalog order, showing bold `name` (`19 px`) and `{src} • {unit}` (`14 px` muted). The slot's currently assigned metric is highlighted with `.selected`. Assigning the same metric to multiple slots is permitted.
- **Batch Rearrangement Lifecycle:**
  1. Selecting a metric cancels any active flash timer, updates `slots[slotIdx]` immediately in memory, clears `slotsSavedFlash`, closes the modal, and marks the changed slot(s) with the top-right `.slot-dirty` dot.
  2. The topbar automatically transitions to show `SAVE DEFAULT` + `REVERT` (hiding `OBDLink` and `DAY/NIGHT` while keeping the clock visible) so the user can tap and rearrange multiple slots without being interrupted after each change.
  3. Tapping `SAVE DEFAULT` copies `slots` to `savedSlots`, persists `l663_slots_v1` (calls `on_save_layout` on firmware), clears all `.slot-dirty` dots, and shows a disabled `SAVED ✓` confirmation in the topbar for `1400 ms`.
  4. Tapping `REVERT` restores `slots` from `savedSlots` and exits the unsaved state.
  5. Tapping `FACTORY 6` inside the picker resets both `slots` and `savedSlots` to `FACTORY_SLOTS`, persists `l663_slots_v1` (calls `on_save_layout` on firmware), closes the picker, and shows disabled `SAVED ✓` for `1400 ms`.

---

## 5. Page 2: OFF ROAD (Attitude, Navigation & Trail Stress)

### 5.1 Overall Grid Structure (8.0" `1280 x 800`)
- Outer vertical flex container (`.offroad-wrap`, `10 px` gap):
  - **Upper Row (`.offroad-layout`, `flex: 1`):** 2 columns — Left `646 px` fixed width (Artificial Horizon panel), Right `minmax(0, 1fr)` (Compass/GPS/Elevation + Trail Thermal & Stress Markers), `12 px` gap.
  - **Bottom Row (`.gps-footer-bar`):** Full-width `46 px` tall GPS Coordinates, Fix, and Speed bar.

### 5.2 Left Panel — Artificial Horizon & Attitude Readouts (`.horizon-panel`)
- **Layout:** Vertical stack (`1fr` SVG area above `auto` attitude readout row), `padding: 8 px 14 px 10 px`, `6 px` gap.
- **Calibrated Angles:** `pitch = pitchRaw - pitchZero`, `roll = rollRaw - rollZero`.
- **Angle Warning Logic (`evalAngleState`):**
  - Alert: `|angle| >= threshold` (default `30°` for both Pitch and Roll)
  - Caution: `|angle| >= threshold - 6` (default `24°` for both Pitch and Roll)
  - Normal: `< threshold - 6`
  - Panel outer border (`2 px`) and horizon circle border (`#horizonBorder`, `5 px` stroke width at `r = 192`) track the worst state between Pitch and Roll (`alert` > `caution` > `ok`).
- **Artificial Horizon SVG (`#horizonSvg`, `470 x 470 px`, `viewBox="-16 -24 492 484"`, center `(230, 230)`):**
  - **Circular Clipped Viewport (`r = 192`):** Sky (`var(--sky)`) above horizon line (`y = 230`), ground (`var(--ground)`) below, `4 px` horizon line (`var(--horizon-line)`).
  - **Pitch Ladder (`-45°` to `+45°`, `4.0 px/deg` sensitivity, dynamically color-coded & showing dynamic Pitch limits):**
    - Spans `-45°` to `+45°` in `5°` steps (skipping `0°` horizon line): minor ticks at `±5°, ±15°, ±25°, ±35°` (`±24 px` half-width, `0.65` opacity), major ticks at `±10°, ±20°, ±30°, ±40°, ±45°` (`±50 px` at `10/20°`, `±58 px` at `30/40°`, `±42 px` at `45°`) with dual left/right numeric labels (`10, 20, 30, 40, 45`) at `hw + 22 px`.
    - Every pitch bar and label is dynamically colored via `evalAngleState(|deg|, thresholds.pitch)`: Normal (`var(--text)`), Caution (`var(--amber)`, dashed `8 4` in Color-Blind Safe palette), Alert (`var(--red)`, `3 px` stroke).
    - **Dynamic Pitch Limit Brackets:** Draws explicit bracketed limit lines with vertical end-ticks pointing into the warning/danger zone at `±(pitchAlert - 6°)` (`var(--amber)`, `±62 px` half-width, `3 px` stroke, dashed `8 4` in Color-Blind Safe palette) and `±pitchAlert` (`var(--red)`, `±68 px` half-width, `4 px` stroke), shifting dynamically whenever `Pitch Angle Alert` is adjusted on Diagnostics (clamped to `[8°, 45°]`).
    - Transform applied to `#horizonGroup`: `rotate(-roll 230 230) translate(0, pitch * 4.0)` (clipped to circular viewport in both SVG and LVGL).
  - **Outer Roll Scale (`-45°` to `+45°`):**
    - Base ring at `r = 208` (`2 px` `var(--border)`).
    - Dynamic Roll Warning Arcs (`#rollZones`, `r = 205`), with `lim = clamp(thresholds.roll, 8, 45)` and `caut = max(0, lim - 6)`:
      - Normal: `-caut..+caut` (`var(--accent)`, `7 px`, `opacity: 0.45`)
      - Caution: `-lim..-caut` and `+caut..+lim` (`var(--amber)`, `8 px`, `opacity: 0.92`, `stroke-dasharray="7 3"` in `cb` palette)
      - Alert: `-45..-lim` and `+lim..+45` (`var(--red)`, `9 px`, `opacity: 0.95`)
    - Radial Roll Ticks (`#rollTicks`, every `5°` from `-45°` to `+45°`): minor ticks `r = 197..206` (`1.5 px`, `0.6` opacity, `var(--muted)`); major ticks every `15°` (`-45, -30, -15, 0, 15, 30, 45`) `r = 197..215` (`2.6 px`, `0.95` opacity, `var(--text)`) with `16 px`, weight `700` degree labels at `r = 232` (`45°`, `30°`, `15°`, `0°`, `15°`, `30°`, `45°`).
  - **Moving Roll Pointer Triangle (`#rollPointerGroup`):** Upward-pointing triangle (`points="230,41 220,59 240,59"` — apex at `(230, 41)` pointing radially outward toward the outer roll scale, base from `(220, 59)` to `(240, 59)`) rotated by `clamp(roll, -45, 45)` around `(230, 230)`; fill tracks Roll state (`--accent` / `--amber` / `--red`).
  - **Fixed Vehicle Reticle:** Left wing `x = 142..198`, right wing `x = 262..318` at `y = 230` (`4 px` `var(--text)`), center dot `r = 6` (`var(--accent)` fill, `2 px` `var(--text)` stroke).
- **Bottom Attitude Row (`.attitude-readouts`):** Horizontal flex row (`10 px` gap):
  - **PITCH Box (`flex: 1`):** Header `PITCH` + direction (`15 px`, weight `700`; `NOSE UP` if `pitch > 0.5`, `NOSE DOWN` if `pitch < -0.5`, else `LEVEL`); value `|pitch|` rounded to integer + `°` (`46 px`, weight `700`, `tabular-nums`). Border, background tint, and value color track Pitch state.
  - **ROLL Box (`flex: 1`):** Header `ROLL` + direction (`15 px`, weight `700`; `RIGHT` if `roll > 0.5`, `LEFT` if `roll < -0.5`, else `LEVEL`); value `|roll|` rounded to integer + `°` (`46 px`, weight `700`, `tabular-nums`). Styling tracks Roll state.
  - **ZERO LEVEL Button (`flex: 0.72`):** `18 px`, weight `800` (`var(--accent)` border, `var(--accent-dim)` fill, `:active` press feedback `scale(0.98)`). Tapping captures current **raw** `pitchRaw`/`rollRaw` as `pitchZero`/`rollZero` (calling `on_zero_level(raw_pitch, raw_roll)` on firmware), displays `LEVEL ZEROED ✓` for `1400 ms`, then restores `ZERO LEVEL`.

### 5.3 Right Column — Navigation & Trail Thermal Markers (`.offroad-right`)
2-row grid: Top card `minmax(0, 1.15fr)`, Bottom card `minmax(0, 0.85fr)`, `12 px` gap.

#### Top Card — Compass, GPS Heading & Elevation (`.compass-card`)
1. **COMPASS Row:** Label `COMPASS` (`16 px`, weight `700`) / sublabel `BNO085 MAGNETIC` (`12 px`, weight `700`). Right (`46 px`, weight `800`, `tabular-nums`): 8-point cardinal (`N, NE, E, SE, S, SW, W, NW` via `Math.round(deg / 45) % 8`, colored `var(--accent)`) + 3-digit zero-padded magnetic heading (`000°..359°`).
2. **Sliding Compass Tape (`.compass-tape-wrap`):** `54 px` tall, fixed center `3 px` `var(--accent)` indicator line with top downward arrow. Contains 3 continuous `360°` wraps of `15°` ticks (`46 px` per tick; 8 cardinals/intercardinals `24 px`, weight `800`, `var(--text)`; `30°` multiples numeric `18 px`, weight `700`, `var(--muted)`; intermediate `15°` steps `·`). Translated horizontally so `state.heading` aligns precisely under the center indicator.
3. **GPS HEADING Row:** Stacked directly under the magnetic compass tape. Label `GPS HEADING` + dynamic sublabel:
   - When `gps_fix_valid` and `speed >= 3 mph`: sublabel `u-blox M10 COURSE`, right displays `46 px`, weight `800` cardinal (`var(--accent)`) + 3-digit zero-padded GPS course degrees (`000°..359°`).
   - When `gps_fix_valid` and `speed < 3 mph`: sublabel `MOVE >3 MPH FOR GPS COURSE`, right displays muted `26 px`, weight `800` `STOPPED` (since GPS course-over-ground is undefined while stationary).
   - **Float Heading Wrap-Around Normalization:** In LVGL firmware receiving continuous `float` headings (`0.0..359.99°`), both `COMPASS` and `GPS HEADING` MUST normalize after rounding via `((round(deg) % 360) + 360) % 360` so values in `[359.5, 360.0)` wrap cleanly to `000°` rather than displaying `360°`.
4. **ELEVATION Row:** Label `ELEVATION` / sublabel `GPS ALTITUDE`. Right: comma-formatted integer altitude (`46 px`, weight `800`, `tabular-nums`) + `FT` (`20 px` muted).

#### Bottom Card — Trail Thermal & Stress Markers (`.stress-card`)
- Title: `TRAIL THERMAL & STRESS MARKERS` (`16 px`).
- Fixed `2 x 2` grid (`8 px` gap) of 4 mini-tiles in order: `COOLANT` (`°F`), `TRANS` (`°F`), `OIL` (`°F`), `12V` (`V`).
- Each mini-tile displays uppercase short label (`15 px`, weight `700`, muted), live numeric value (`42 px`, weight `800`, `tabular-nums`, formatted to the `Decimals` column in Section 4.3) + unit (`21 px` muted), and dynamic Caution/Alert border, background, and value color via `evalMetricState()`.

### 5.4 Bottom Full-Width GPS Footer Bar (`.gps-footer-bar`)
- Height `46 px`, `var(--surface)` fill, `2 px solid var(--border)`, `12 px` radius, `0 20 px` padding, `17 px`, weight `700`.
- **Left:** Glowing `var(--accent)` dot + `GPS 3D FIX ({N} SAT)` (mock `11 SAT` in web prototype; driven by `gps_fix_valid` and `gps_satellites` on hardware).
- **Center:** Monospace `20 px`, weight `800` coordinates formatted to 4 decimal places: `XX.XXXX° N/S,   XXX.XXXX° E/W` (default `37.7749° N,   122.4194° W`).
- **Right:** Muted `15 px` `SPEED` label + integer `{speed} MPH` (`17 px`, weight `700`, `tabular-nums`).

---

## 6. Page 3: DIAGNOSTICS & SETTINGS

3-column grid (`0.95fr 1.25fr 1.05fr`, `16 px` gap).

### 6.1 Column 1 — OBD-II Trouble Codes
- **List Area (`.dtc-list`):** Scrollable `var(--bg)` box.
  - When `dtc_scan_in_progress == true`: centered `SCANNING ECU VIA OBDLink CX...` in `var(--muted)`.
  - When empty: centered `NO ACTIVE FAULT CODES` (`23 px`, weight `700`, `var(--accent)`) + `OBD-II Mode 03 Clean` (`13 px` muted).
  - When populated: stacked `.dtc-item` cards (`var(--red-bg)`, `1 px solid var(--red)`) displaying code (`21 px`, bold `var(--red)`) and description (`16 px` `var(--text)`).
- **Action Buttons:**
  - `SCAN DTCs` (primary): Calls `on_scan_dtcs()` (web prototype displays `SCANNING ECU VIA OBDLink CX...` for `550 ms` then re-renders).
  - `CLEAR DTCs` (danger): Calls `on_clear_dtcs()` (web prototype empties `state.dtcs` and immediately refreshes).

### 6.2 Column 2 — Warning Thresholds (Alert)
- **6 Stepper Rows** (`.thresh-name` `19 px` weight `700`; `−` and `+` buttons `44 x 42 px`, `25 px` weight `700`; `.thresh-val` `23 px`, weight `800`, `tabular-nums`, `var(--amber)`):

| Row Label | Key | Step | Factory Default | Derived Caution (Watch) | LVGL Firmware Bounds |
|---|---|---|---|---|---|
| Coolant Alert | `coolant` | `5 °F` | `248°F` | `alert - 18°F` (`230°F`) | `190–270 °F` |
| Oil Temp Alert | `oil` | `5 °F` | `275°F` | `alert - 35°F` (`240°F`) | `210–300 °F` |
| Trans Temp Alert | `trans` | `5 °F` | `250°F` | `alert - 25°F` (`225°F`) | `190–280 °F` |
| Low 12V Alert | `voltLow` | `0.1 V` | `12.2V` | `alert + 0.4V` (`12.6V`) | `11.0–13.5 V` |
| Roll Angle Alert | `roll` | `1 °` | `30°` | `alert - 6°` (`24°`) | `10–45 °` |
| Pitch Angle Alert | `pitch` | `1 °` | `30°` | `alert - 6°` (`24°`) | `10–45 °` |

- **Explicit Save-to-Default Lifecycle (`.thresh-actions`):**
  - Stepping any threshold cancels any active flash timer and applies immediately to live gauges/alerts in memory without overwriting stored defaults.
  - Any modified row (`thresholds[k] !== savedThresholds[k]`) receives `.dirty` highlight (`var(--accent)` border, `var(--accent-dim)` fill) and appends ` *` to its label.
  - Bottom action bar shows one of four mutually exclusive states:
    1. **Any row dirty:** `MAKE DEFAULT` (primary — saves to `savedThresholds` & `l663_thresholds_v3` / calls `on_save_thresholds`, triggers `1600 ms` `SAVED AS DEFAULT ✓` flash) + `REVERT` (restores `savedThresholds`).
    2. **Clean & save flash active (`1600 ms`):** Disabled `SAVED AS DEFAULT ✓` button (`opacity: 0.9`).
    3. **Clean & saved differs from factory:** `RESTORE FACTORY DEFAULTS` (resets both `thresholds` and `savedThresholds` to `FACTORY_THRESHOLDS`, persists via `l663_thresholds_v3` / `on_save_thresholds`, triggers `1600 ms` flash).
    4. **Clean & equals factory:** Empty (no action buttons).

### 6.3 Column 3 — Display, Sensors & OTA
- **6 Status Rows (`.sys-info`, `17 px`, labels weight `600` muted, values weight `700` `tabular-nums`):**
  1. `Palette`: `Defender Green` or `Color-Blind Safe` (`var(--accent)`)
  2. `Auto-Dim (VEML7700)`: `OFF` or `ON (VEML7700)` (`var(--text)`)
  3. `Clock Format`: `12-Hour` or `24-Hour` (`var(--text)`)
  4. `GPS (u-blox M10)`: `3D Fix • {N} Sat` (`var(--accent)`) when `gps_fix_valid == true`, or `Searching • {N} Sat` (`var(--amber)`) when `gps_fix_valid == false`
  5. `Compass Cal`: `Calibrated (3/3)` when `compCalLevel >= 3`, else `In Progress (X/3)` (`var(--accent)` in both states)
  6. `Wi-Fi 6 OTA`: `OFF` (`var(--muted)`) or `ON — {host IP}` (`var(--amber)`, e.g. `ON — 192.168.1.42`)
- **5 Touch Buttons (2 rows, `.toggle-btn` `16 px`, weight `700`, with leading `10 px` indicator dot):**
  - Unselected state: hollow `2 px` `var(--muted)` ring, `var(--border)` border, `var(--bg)` fill, `var(--muted)` text.
  - Selected state (`.selected`): solid glowing `var(--accent)` dot, `var(--accent)` border + inset ring, `var(--accent-dim)` fill, `var(--text)`.
  - OTA Active state (`.ota-on`): solid glowing `var(--amber)` dot, `var(--amber)` border + inset ring, `var(--amber-bg)` fill, `var(--text)`.
  - **Row 1 (Immediate Display Preference Toggles — persist via `on_save_display_prefs` without touching unsaved Warning Thresholds):**
    - `PALETTE`: Unselected = `Defender Green` (default); Selected = `Color-Blind Safe`. Persists immediately (`l663_palette_v2`).
    - `AUTO-DIM`: Unselected = `OFF` (default); Selected = `ON`. Persists immediately (`l663_autodim_v2`).
    - `24H`: Unselected = `12-Hour` (default); Selected = `24-Hour`. Persists immediately (`l663_clock24`).
  - **Row 2:**
    - `COMPASS CAL`: Calls `on_start_compass_cal()` and opens centered BNO085 Compass Calibration modal (`#calModal`). Does not maintain a `.selected` toggle state.
    - `OTA`: Unselected = `OFF` (default); Selected (`.ota-on`) = `ON`. Toggling ON calls `on_set_wifi_ota(true)` and opens centered OTA safety modal (`#otaModal`); toggling OFF directly from the button calls `on_set_wifi_ota(false)` without opening the modal.

### 6.4 Diagnostics Modals
Both modals are centered overlays (`540 px` wide, `max-width: 85%`, occupying ~30% of the `1280 x 800` screen) with `rgba(6, 9, 12, 0.86)` backdrop and `.ota-modal-title` styling (`24 px`, weight `800`, `0.08em` tracking, uppercase). Unlike the gauge picker modal, tapping the backdrop does NOT close either modal — the user must tap an explicit modal button.

- **Wi-Fi 6 OTA Safety Modal (`#otaModal`, `3 px solid var(--amber)` border):**
  - Title: `⚠ WI-FI 6 OTA ACTIVE` (rendered uppercase, `var(--amber)`).
  - Safety Warning Box (`var(--amber-bg)`, `1 px solid var(--amber)`, `18 px`, weight `700`): `"DO NOT FLASH WHILE DRIVING."` followed by a line break and `"Ensure the Defender is safely parked before uploading firmware."`
  - Endpoint Pill (monospace `17 px`, weight `700`, `var(--accent)`): `{ota_url} • Listening` (mock `http://192.168.1.42/ota • Listening`).
  - Actions: `DISMISS` (primary — closes modal while keeping OTA ON) and `TURN OTA OFF` (danger — calls `on_set_wifi_ota(false)`, turns `otaEnabled` OFF, and closes modal).
- **BNO085 Compass Calibration Modal (`#calModal`, `3 px solid var(--accent)` border):**
  - Title: `BNO085 COMPASS CALIBRATION` (rendered uppercase, `var(--accent)`).
  - Guidance & Status Container (`var(--bg)` fill, `1 px solid var(--border)`, `17 px`, weight `600`): `"Drive one slow 360° circle in an open lot away from steel structures to compensate for Defender dash iron."`, followed by a double line break and `#calQualityText` (`20 px`, weight `800`, `var(--accent)`).
  - Opening sets `compCalLevel = 1` (live `mag_cal_accuracy` on hardware) and updates `#calQualityText` to `MAGNETOMETER ACCURACY: {level} / 3 (TURN 360°)`.
  - Actions: `SAVE CALIBRATION (3/3)` (primary — calls `on_save_compass_cal()`, sets `compCalLevel = 3`, and closes modal) and `CANCEL` (closes modal without saving).

---

## 7. Disconnected & Invalid Sensor Fallback States (LVGL Firmware Requirements)

The web prototype uses always-valid mock sliders; the native LVGL UI and automated test suite MUST enforce the following clean fallback visuals whenever hardware validity flags in `defender_telemetry_t` are `false`:

| Condition | Affected UI Elements | Required Fallback Behavior |
|---|---|---|
| `obd_connected == false` | Topbar BLE pill; Diagnostics DTC actions | Topbar pill dot switches to `var(--amber)` (no glow) and label reads `NO OBD` in `var(--muted)`. Tapping `SCAN DTCs` / `CLEAR DTCs` while disconnected displays `OBDLink NOT CONNECTED` in `.dtc-list` instead of firing BLE commands. |
| `metric_valid[i] == false` | On Road analog dial; Off Road Trail Thermal mini-tile | On Road dial needle parks at `min` (`-135°`, or `0°` on GPS Heading) dimmed (`opacity: 0.35`), active progress sweep hidden, tile stays neutral (`ok` — never triggers false Caution/Alert), lower opening shows `--` (`var(--muted)`) above unit. Off Road mini-tile shows `--` + unit in `var(--muted)` with neutral border. |
| `imu_valid == false` | Off Road Artificial Horizon, Pitch/Roll boxes, `ZERO LEVEL`, Magnetic Compass | Horizon locks level (`0°/0°`) dimmed; `PITCH` and `ROLL` show `--` with direction `NO IMU` and neutral border; `ZERO LEVEL` is disabled; `COMPASS` shows `---°` with `NO IMU` sublabel. |
| `gps_fix_valid == false` | Off Road GPS Heading, Elevation, GPS footer bar; Diagnostics GPS row | Footer dot turns `var(--amber)`, left text reads `GPS SEARCHING ({N} SAT)`, coordinates read `NO GPS FIX`, speed reads `-- MPH`. Elevation shows `--- FT`. GPS Heading row shows `NO FIX` with sublabel `SEARCHING FOR SATELLITES`. Diagnostics row shows `Searching • {N} Sat` (`var(--amber)`). |
| `time_valid == false` | Topbar Clock (`#headerClock`) | Displays `--:--` until GPS/RTC time syncs. |

---

## 8. Persistence & Boot State Specification

| Setting / State | Factory Default | Web Prototype Storage (`localStorage`) | Save Trigger | Target ESP32-P4 NVS Behavior |
|---|---|---|---|---|
| On Road 6 Gauge Slots | `coolant, oil, trans, volt, boost, load` | `l663_slots_v1` (JSON array) | Explicit `SAVE DEFAULT` or `FACTORY 6` | Persist via `on_save_layout` |
| 6 Warning Thresholds | `248°F, 275°F, 250°F, 12.2V, 30°, 30°` | `l663_thresholds_v3` (JSON object) | Explicit `MAKE DEFAULT` or `RESTORE FACTORY DEFAULTS` | Persist via `on_save_thresholds` |
| Color Palette | `"oem"` (Defender Green) | `l663_palette_v2` | Immediate on `PALETTE` tap | Persist via `on_save_display_prefs` |
| Auto-Dim Enabled | `false` (OFF) | `l663_autodim_v2` | Immediate on `AUTO-DIM` tap (note: dark Day override is session-only) | Persist via `on_save_display_prefs` |
| 24-Hour Clock | `false` (12-Hour) | `l663_clock24` | Immediate on `24H` tap | Persist via `on_save_display_prefs` |
| Wi-Fi 6 OTA Enabled | `false` (OFF) | Not persisted | Session only | Always boot OFF for driving safety |
| Manual Night Mode | `false` (DAY) | Not persisted | Session only | Boot from Auto-Dim / DAY |
| Active Page | `0` (`ON ROAD`) | Not persisted | Session only | Always boot to `ON ROAD` |
| Mount Level Tare (`pitchZero`, `rollZero`) | `0°`, `0°` | In-memory only in web prototype | `ZERO LEVEL` tap | Persist via `on_zero_level(raw_pitch, raw_roll)` |
| Magnetometer Calibration (`compCalLevel`) | `3` (Calibrated) | In-memory only in web prototype | `SAVE CALIBRATION (3/3)` | Stored in BNO085 flash / NVS via `on_save_compass_cal` |

---

## 9. Simulator-Only Controls (Web Prototype Chrome)

The following elements exist only outside `#screen` in `sim/web_preview/index.html` for desktop design and testing, and are NOT part of the embedded device UI:
- **Screen Size Switcher (`.sim-header`):** Compares `6.25" Bar (1560x720)`, `7.9" Bar (1280x400)`, `7.0" Thin (1280x800)`, `8.0" Thick Bezel (1280x800, 8.07" x 5.53")`, and `8.0" Thin Bezel (1280x800, 7.34" x 4.69", 8-DSI-TOUCH-A)` (initialized to `"80s"` via `setDisplaySize("80s")`).
- **Gauge Layout Switcher:** Compares `4-Gauge (2x2)` (left analog dial + right giant digital readout), `6-Gauge Pure Analog (3x2)` (default target), and `6-Gauge + Small Digits (3x2)`.
- **Zoom & Physical Scale Calibration (`.size-meta`):** `1:1 Physical Size` (default, scaling strictly to `activeInW * pxPerIn / w` with dynamic physical bezel padding and a `3.37"` credit-card calibration bar defaulted to `89.6 px/in`), `Fit Window`, and `100% Pixels`.
- **Telemetry Control Deck (`.sim-deck`):**
  - 4 Scenario Presets: `Highway Cruise`, `Steep Trail Climb`, `Thermal / 12V Alert`, `Dark Night Trail` (sets sliders, switches target page, and sets `nightManual`).
  - `Auto-Animate` toggle (`60 ms` timer animating Pitch, Roll, Heading, and Boost), `Inject Mock DTC` (loads mock `P0299` & `U0100` and navigates to `DIAGNOSTICS`), and `Reset Mount Zero`.
  - 13 Telemetry Sliders: Coolant, Oil, Trans, 12V, Boost, Engine Load, Pitch, Roll, Compass Heading, GPS Heading, GPS Ground Speed, GPS Elevation, Ambient Light. *(Note: `Intake` defaults to `92°F` and `48V SOC` defaults to `72%` with no sliders in the deck.)*
  - 2 UI Sizing Sliders: `UI: Gauge Dial Size` (`80–130%`, default `120%` -> `259 px` on `3x2`, `295 px` on `2x2`) and `UI: Side Readout Size` (`80–130%`, default `120%` -> `--text-scale: 1.200`, used in `2x2` mode).

---

## 10. C Interface Contract (`ui/telemetry.h` & `ui/defender_ui.h`)

Both C headers are fully aligned with this specification for LVGL implementation and headless simulation testing:
- **Separated Persistence Structs & Callbacks:** `defender_thresholds_t` (`on_save_thresholds`), `defender_display_prefs_t` (`on_save_display_prefs`), and `defender_layout_config_t` (`on_save_layout`) ensure immediate display toggles never accidentally commit unsaved warning thresholds or unsaved gauge rearrangements.
- **Single Source of Truth in `defender_telemetry_t`:** All 10 metrics (including `METRIC_GPS_SPEED_MPH` and `METRIC_GPS_HEADING_DEG`) live in `metrics[METRIC_COUNT]` with parallel `metric_valid[METRIC_COUNT]`. The UI owns `autoDim` session overrides and `nightManual` (driving backlight via `on_set_backlight_pct`), eliminating duplicated telemetry ownership.
- **Complete Hardware Callbacks:** `on_zero_level(raw_pitch_deg, raw_roll_deg)` takes raw IMU angles; `on_set_wifi_ota(bool enabled)` supports reversible ON/OFF; `on_start_compass_cal()` / `on_save_compass_cal()` cover BNO085 calibration; `dtc_scan_in_progress`, `dtc_descs[8][64]`, `local_hour`/`local_minute`/`time_valid`, and `ota_active`/`ota_url` cover asynchronous firmware state.
