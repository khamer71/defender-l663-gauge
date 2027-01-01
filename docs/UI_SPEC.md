# UI Specification & Requirements — Defender L663 P400 Gauge Cluster

**Document Purpose:** Authoritative functional, visual, and behavioral specification for the Land Rover Defender 110 (L663, US-spec P400 MHEV) custom touch gauge cluster UI. This specification captures every design choice and behavior implemented in the interactive web prototype (`sim/web_preview/index.html`) and aligned with the shared C interface headers (`ui/telemetry.h`, `ui/defender_ui.h`) for native LVGL C implementation and automated simulation testing.

**Baseline Implementation Audited:** `sim/web_preview/index.html` (default target mode: `8.0" Thin Bezel 1280x800`, `6-Gauge Pure Analog 3x2`), `ui/telemetry.h`, and `ui/defender_ui.h`.

---

## 1. Target Hardware Canvas & Display Geometry

| Parameter | Requirement / Specification |
|---|---|
| Target Display Module | Waveshare `8-DSI-TOUCH-A` (8.0" `1280 x 800` IPS optical-bonded thin-bezel 10-pt touch, `194.0 x 119.0 mm` / `7.64" x 4.69"` cover glass, `10.6 x 5.4 mm` bezel) + `ESP32-P4-WIFI6-DB-M` |
| Logical Resolution | `1280 x 800` px (`DEFENDER_DISP_HOR_RES = 1280`, `DEFENDER_DISP_VER_RES = 800`) |
| Physical Active Area | `6.80" x 4.26"` (`172.8 x 108.2 mm`, ~8.03" diagonal) |
| Unit System | US Imperial everywhere (`°F`, `PSI`, `mph` / `MPH`, `FT`, `V`, `%`, `°`) |
| Typography | Clean humanist/geometric sans-serif (`Segoe UI Variable` / `Segoe UI` / `Inter` / `Roboto` fallback), `tabular-nums` for numeric readouts, refined light-to-regular weights (`300–500`) on numerals and dial labels matching the L663 OEM Interactive Driver Display, uppercase headers/labels with wide letter-spacing |
| Screen Backdrop | Matte obsidian with subtle top graphite sheen: `radial-gradient(ellipse at 50% 0%, #10141a 0%, var(--bg) 58%)` |
| Touch Ergonomics | Large gloved-finger-friendly hit targets; all interactive elements disable text selection (`user-select: none`); gauge tiles provide `:active` press feedback (`scale(0.985)`) and `ZERO LEVEL` provides `:active` press feedback (`scale(0.98)`) |

---

## 2. Global Navigation & Top Header Bar

### 2.1 Pages & Navigation Gestures
The UI consists of three top-level pages:
- **Page 0 (`ON ROAD`):** Default boot screen. 6-gauge pure analog L663 OEM instrument cluster (`3 x 2` grid) with tap-to-swap customization and batch Save-to-Default workflow.
- **Page 1 (`OFF ROAD`):** L663-styled Artificial Horizon (Pitch & Roll) with flat-black tick ring, half-oval roll markers (red `0°` top marker), outlined-red Warn / solid-red Danger roll and pitch bands behind white numerals, stacked Magnetic Compass + GPS Heading + Elevation card, `2 x 2` Trail Thermal & Stress Markers, and full-width bottom GPS coordinates/fix/speed bar.
- **Page 2 (`DIAGNOSTICS`):** 3-column layout with OBD-II Trouble Codes (DTC scan/clear), configurable Warning Thresholds with explicit Make Default / Revert / Restore Factory workflow, and Display/Sensors/OTA controls and modals.

**Navigation Methods:**
1. **Topbar Navigation Tabs:** Tapping `ON ROAD`, `OFF ROAD`, or `DIAGNOSTICS` switches immediately to that page.
2. **Horizontal Swipe Gesture:** A pointer/touch swipe anywhere on `#screen` with predominantly horizontal displacement (`|dx| > 90 px` AND `|dx| > |dy|`) cycles pages with wrap-around:
   - Swipe left (`dx < -90 px`): `(page + 1) % 3`
   - Swipe right (`dx > +90 px`): `(page - 1 + 3) % 3`
   - **Modal Safety Guard:** Horizontal swipe page switching MUST be suppressed whenever any modal (`#pickerModal`, `#otaModal`, or `#calModal`) is open.
3. Switching to Page 1 (`OFF ROAD`) triggers an immediate re-render of the Off Road view so the sliding compass tape aligns accurately against the visible container width.

### 2.2 Top Header Bar (`.topbar`)
- **Geometry:** Fixed height `108 px`, horizontal padding `16 px`, matte obsidian vertical sheen (`linear-gradient(180deg, rgba(255,255,255,0.025) 0%, var(--bg) 100%)`), `1 px` bottom border (`var(--border)`).
- **Left — Brand Identity:** `DEFENDER` (`21 px`, weight `500`, `0.18em` tracking) followed by a subtle graphite `P400` pill (`13 px`, weight `600`, `0.12em` tracking, `var(--surface-2)` background, `1 px solid var(--border)` border, `var(--muted)` text).
- **Center — Navigation Tabs:** Rounded container (`rgba(255,255,255,0.02)`, `1 px solid var(--border)`, `6 px` padding, `10 px` radius, `6 px` gap) containing `ON ROAD`, `OFF ROAD`, and `DIAGNOSTICS` (`19 px` vertical / `16 px` horizontal padding, `18 px`, weight `500`, `0.12em` tracking). The active tab uses `var(--surface-2)` fill, `var(--text)` foreground, weight `600`, and a `2 px` bottom inset bar in `var(--text)`.
- **Right — Status & Contextual Controls (`10 px` gap):**
  1. **Live Clock (`#headerClock`):** Always visible on all pages and in all states (including during On Road layout editing). `21 px`, weight `400`, `tabular-nums`, `15 px x 14 px` padding, transparent background and border. Refreshes on lighting updates and on a `15-second` interval. Formats according to `clock24`:
     - `12-Hour` (default): `H:MM AM` / `H:MM PM` (`h = hours % 12 || 12`, zero-padded minutes).
     - `24-Hour`: `HH:MM` (zero-padded hours and minutes).
     - When `time_valid == false` on hardware (before GPS/RTC sync): displays `--:--`.
  2. **Normal State (when On Road layout matches saved default and no save flash is active):**
     - **BLE Status Pill (`#obdStatusBadge`):** Glowing `9 px` `var(--accent)` (`#62d84e` L663 active green) dot + `OBDLink` (`15 px`, weight `500`, `16 px x 12 px` padding, `var(--surface)` fill, `1 px solid var(--border)`). When `obd_connected == false` on hardware, dot switches to `var(--amber)` (no glow) and label reads `NO OBD` in `var(--muted)`.
     - **Day/Night Toggle (`#nightToggleBtn`):** `16 px`, weight `500` button (`17 px x 15 px` padding, `var(--surface)` fill, `1 px solid var(--border)`). Label displays `DAY` or `NIGHT`, appending ` • A` whenever Auto-Dim is enabled (`DAY • A` or `NIGHT • A`).
     - **Day/Night Tap Behavior (`toggleNightManual`, Single-Tap Override):**
       - Computes `currentlyNight = autoDim ? (lux < 80 || nightManual) : nightManual`.
       - If `currentlyNight` is `true`: sets `nightManual = false`, and if `autoDim && lux < 80`, disables `autoDim` for the current session (`autoDim = false` without overwriting persisted NVS/`localStorage`, reflected on Diagnostics until reboot) so `DAY` takes effect immediately in **1 tap**.
       - If `currentlyNight` is `false`: sets `nightManual = true`, switching immediately to `NIGHT` (or `NIGHT • A` if `autoDim` is ON and `lux >= 80`).
  3. **Contextual On Road Layout Save Bar (`#layoutSaveGroup`):** Whenever `slots` differs from `savedSlots` OR `slotsSavedFlash` is active, `#obdStatusBadge` and `#nightToggleBtn` are temporarily hidden and replaced in the header by:
     - **Dirty state:** `SAVE DEFAULT` (`2 px solid var(--accent)`, `var(--accent-dim)` fill, `var(--text)`) and `REVERT` (`2 px solid var(--border)`, `var(--surface-2)` fill, `var(--muted)`). Both are `16 px`, weight `800`, `15 px x 15 px` padding.
     - **Post-save confirmation (`1400 ms`):** `SAVE DEFAULT` text changes to `SAVED ✓`, button is disabled (`opacity: 0.9`, non-interactive), and `REVERT` hides. After `1400 ms`, `slotsSavedFlash` clears and `updateLayoutSaveBar()` restores `OBDLink` + `DAY/NIGHT` (if slots are clean). Any new slot edit or revert cancels an active flash timer immediately.
     - Because this control lives in the shared topbar, it does not obscure any gauge tiles while rearranging multiple gauges, and remains accessible even if the user navigates to another page before saving or reverting.

---

## 3. L663 OEM Color System, Visual Escalation & Ambient Lighting

### 3.1 Color Tokens (Single Built-in L663 OEM Day Palette + Night Trail Override)
There is **no separate Color-Blind palette toggle** — the L663 OEM visual system inherently distinguishes every operational state by **shape and fill** (hollow outlined red = Warn vs. solid filled crimson = Danger) in addition to hue.

| Token | L663 OEM Day (`:root`) | Night Trail Override (`.night-trail`) | Usage |
|---|---|---|---|
| `--bg` | `#06080a` | `#070302` | Pure flat-black outer tick rings, deep canvas background |
| `--surface` | `#0d1014` | `#110805` | Card base surface |
| `--surface-2` | `#14191f` | `#1a0c07` | Active tab / secondary buttons |
| `--border` | `#232a33` | `#3a1c12` | `1 px` hairline card & divider borders |
| `--border-hi` | `rgba(255, 255, 255, 0.08)` | `rgba(255, 156, 89, 0.10)` | Top inset metallic hairline highlight |
| `--text` | `#f0f3f6` | `#ff9c59` | Primary numerals, dial ticks, crisp white readouts |
| `--muted` | `#8b95a1` | `#a65d35` | Secondary labels, units, source badges |
| `--cold` | `#38b6d9` | `#c27848` | OEM cyan-blue cold warm-up zone & cold pointer |
| `--dial-rim-hi` | `#8c96a3` | `#8a4c2a` | Brushed metallic bezel highlight stop |
| `--dial-rim-lo` | `#394049` | `#36190d` | Brushed metallic bezel shadow stop |
| `--dial-face-hi` | `#343b44` | `#241109` | Inner dial radial sheen highlight (strictly inside tick ring) |
| `--dial-face-mid` | `#191e24` | `#140905` | Inner dial radial mid-tone |
| `--dial-face-lo` | `#090b0e` | `#080302` | Inner dial radial outer edge |
| `--accent` | `#62d84e` | `#d97838` | L663 OEM active status green (`OBDLink`, `GPS 3D FIX`, selected Diagnostics toggles) |
| `--accent-dim` | `rgba(98, 216, 78, 0.14)` | `rgba(217, 120, 56, 0.16)` | Active toggle / save pill tint |
| `--amber` | `#f5a623` | `#ffd000` | Diagnostics threshold readouts, Wi-Fi 6 OTA safety banner/modal, hardware disconnected/searching state |
| `--amber-bg` | `rgba(245, 166, 35, 0.13)` | `rgba(255, 208, 0, 0.16)` | Wi-Fi 6 OTA active button & warning box tint |
| `--red` | `#e5222d` | `#ff2a55` | OEM crimson red — Warn (outlined), Danger (solid), Speed `30`/`70` ticks, Horizon `0°` roll marker, Compass `N` |
| `--red-bg` | `rgba(229, 34, 45, 0.18)` | `rgba(255, 42, 85, 0.24)` | Danger tile/box fill tint, active DTC cards |
| `--sky` | `#16212c` | `#1a0b07` | Artificial horizon upper sky hemisphere |
| `--ground` | `#241e17` | `#29120a` | Artificial horizon lower earth hemisphere |
| `--horizon-line` | `#e8edf2` | `#ff9c59` | Artificial horizon level line |

### 3.2 L663 Shape-Distinct Operational Escalation
- **Cold Warm-Up (`val <= coldMax` on Coolant, Oil, Trans):** Solid cyan (`var(--cold)`) sector behind the number ring; cyan floating pointer; neutral tile border (no warning pill).
- **Normal (`ok`):** Uncolored graphite inner dial face; crisp white floating pointer; `1 px solid var(--border)` card border; no bottom-left status pill.
- **Warn / Watch (`caution`):**
  - **Dial / Horizon Zone:** **Hollow outlined red** sector behind the white number ring (inset by `sw / 2` so its outer and inner stroke edges sit at the exact same radii as solid sectors, with zero radial overhang).
  - **Pointer:** **Hollow red-outlined floating pointer** (`fill="var(--bg)"`, `stroke="var(--red)"`, `stroke-width: 2.0`).
  - **Tile / Box / Pill:** `1.5 px solid var(--red)` card outline on dark interior (no red background wash) + hollow red-outlined `▲ CAUTION` pill (`background: transparent; color: var(--red); border: 1.5px solid var(--red)`). Off Road Pitch/Roll boxes and Trail Stress mini-tiles use `1.5 px solid var(--red)` outline, `var(--bg)` fill, and `var(--red)` value text.
- **Danger / Alert (`alert`):**
  - **Dial / Horizon Zone:** **Solid filled crimson red** sector behind the white number ring.
  - **Pointer:** **Solid crimson floating pointer** (`fill="var(--red)"`) with soft crimson glow (`opacity: 0.30`).
  - **Tile / Box / Pill:** `2 px solid var(--red)` pulsing border (`pulse-alert`, `1.2 s`), `var(--red-bg)` top wash, and **solid crimson-filled `⚠ ALERT` pill** (`background: var(--red); color: #ffffff; border: 1.5px solid var(--red)`). Off Road Pitch/Roll boxes and Trail Stress mini-tiles use `1.5 px solid var(--red)`, `var(--red-bg)` fill, and `#ffffff` value text.

### 3.3 Night Trail Activation & Brightness Curve
- **Night Trail activation:** `isNight = autoDim ? (lux < 80 || nightManual) : nightManual`. When active, `.night-trail` overrides all color tokens with warm amber-red night-vision tones while preserving every L663 geometric and outlined-vs-solid shape rule.
- **Screen Brightness (`--brightness` CSS filter; maps to I2C backlight `0x45` reg `0x86` `45%..100%` via `on_set_backlight_pct` on ESP32-P4):**
  - When `autoDim` is ON: `brightness = 0.45 + 0.55 * min(1, lux / 400)` (ranges smoothly from `0.45` at `0 lx` to `1.00` at `>= 400 lx`, rounded to 2 decimal places).
  - When `autoDim` is OFF: `0.55` in Night Trail mode, `1.00` in Day mode.

---

## 4. Page 1: ON ROAD (6-Gauge Pure Analog L663 Cluster)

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
  - Padding `8 px 12 px 6 px`, `2 px` gap, `14 px` border radius, `1 px solid var(--border)` border, subtle top highlight sheen (`linear-gradient(180deg, rgba(255,255,255,0.025) 0%, var(--surface) 24%, var(--bg) 100%)`, `inset 0 1px 0 var(--border-hi)`).
  - **Top:** Centered short metric title (`24 px`, weight `500`, `0.07em` tracking, uppercase, `var(--text)`).
  - **Middle:** Pure analog L663 dial SVG (`259 x 259 px` at default 120% sizing, `max-width: 100%`, `max-height: 266 px`, `viewBox="16 16 292 292"`). No live numeric value is printed on the dial face in Pure Analog mode; only the unit string (`°F`, `V`, `PSI`, `%`, `mph`) sits centered inside the open inner circle.
  - **Bottom Row (`.tile-status-row`):** `min-height: 28 px`, `4 px` top padding, `1 px solid rgba(255,255,255,0.05)` top divider:
    - **Bottom-Left (Warning Badge):** Rendered ONLY in Caution (hollow outlined red `▲ CAUTION`, `14 px`, weight `700`) or Alert (solid filled red `⚠ ALERT` with white text). When Normal (`ok`) or Cold, nothing is displayed on the bottom-left (no `"NORMAL"` text).
    - **Bottom-Right (Source Badge):** Always shown (`12 px`, weight `500`, `3 px x 7 px` padding, transparent fill, `1 px solid rgba(255,255,255,0.08)`, `opacity: 0.8`, `var(--muted)`): `MODE 01`, `JLR M22`, or `GPS M9`.
  - **Modified Unsaved Slot Marker (`.slot-dirty`):** Any tile whose assigned metric differs from `savedSlots[idx]` shows a `9 px` glowing `var(--accent)` dot at `top: 10 px; right: 10 px`.

### 4.2 L663 OEM Analog Dial Geometry & Rendering Rules

#### Standard 270-Degree L663 Analog Dial (9 of 10 metrics)
- **Coordinate Frame:** `viewBox="16 16 292 292"`, center `(162, 162)`, outer bezel `rOuter = 140`, tick reference radius `rArc = 132`.
- **Layered Concentric Dial Face (strictly zero shading in tick ring):**
  1. **Outer Flat-Black Tick Ring (`r = 119..140`):** Solid `var(--bg)` circle (`r = 140`) with **zero radial shading**, framed by a `2.0 px` brushed metallic `linearGradient` outer bezel ring (`--dial-rim-hi` -> `--dial-rim-lo` -> `--dial-rim-hi`).
  2. **Shaded Inner Dial Face (`r <= 119`):** `radialGradient` (`cx=50%, cy=38%, r=64%`) transitioning from `--dial-face-hi` through `--dial-face-mid` to `--dial-face-lo`, confined strictly inside the tick ring.
  3. **Empty Bottom 6 O'Clock Cutout (`+135°..+225°`):** Left completely clean and empty (no curved sub-gauges).
- **Sweep & Piecewise Scaling (`valToAngle`):**
  - Default linear sweep: `270°` from `-135°` (lower-left, `min`) to `+135°` (lower-right, `max`), where `0°` is 12 o'clock. Input values are clamped to `[min, max]`.
  - **Dual-Slope OEM Speedometer Scaling (`midVal = 70` on `GPS Speed`):** `0 mph` maps to `-135°`, **`70 mph` maps to exact `0°` (12 o'clock)**, and **`150 mph` maps to `+135°`** (exact mirror angle of `0 mph`):
    - `0..70 mph`: linearly across `-135°..0°` (`135° / 70 mph`)
    - `70..150 mph`: linearly across `0°..+135°` (`135° / 80 mph`)
- **Colored Zones Behind the Number Ring (`r = 83..117`, strictly inside tick ring, zero radial overhang):**
  - **Cold Warm-Up Zone** (when `coldMax` is defined: Coolant `160°F`, Oil `160°F`, Trans `140°F`): Solid sector `r = 83..117` from `min` to `coldMax` (`fill="var(--cold)"`, `opacity: 0.72`).
  - **Warn / Caution Zone:** Hollow outlined red sector inset by half stroke width (`sw = 2.0`, drawn at `r = 84..116`, `fill="none"`, `stroke="var(--red)"`, `stroke-width: 2.0`, `opacity: 0.95`) so its outer and inner stroke edges sit at exact `[83, 117]` radii matching the solid sectors, with radial end lines terminating strictly on those circumferences.
  - **Danger / Alert Zone:** Solid filled crimson sector `r = 83..117` (`fill="var(--red)"`, `opacity: 0.90`).
- **All-White Tick Ring (`r = 124..139`, never tinted by zone colors):**
  - **Major Ticks (`majorTicks[]`):** Open-ended **half-oval U-arches** (`hw = 3.2`, `ry = 4.2`, flat open outer edge merged into `r = 139` with **NO closing outer line**, rounded nose facing inward to `r = 123.8`, `var(--bg)` black interior, `1.75 px` `var(--text)` white U-outline). **Exception:** On `GPS Speed`, major half-oval ticks at **`30`** and **`70`** are outlined in crimson `var(--red)` matching the OEM Defender speedometer.
  - **Medium Ticks:** Placed at the midpoint between consecutive scale anchors (`r = 125.5..136.2`, `1.65 px` white, `opacity: 0.88`), plus a `1.8 px` white end-of-scale medium tick whenever `min` or `max` is not in `majorTicks` (e.g., `0` on `GPS Speed`).
  - **Minor Ticks:** Subdivided cleanly between consecutive anchors (`6` subdivisions per major interval on standard dials; `4` per `20 mph` interval and `2` on `0–10 mph` on `GPS Speed` so every speed tick aligns to exact `5 mph`), `r = 129.4..134.8`, `0.95 px` white, `opacity: 0.42`.
- **Crisp White Numerals:** Centered at `r = 100` (exact vertical midpoint of the `[83, 117]` number ring), `18.5 px`, weight `400`, `var(--text)` white (`opacity: 0.98`) rendered cleanly **over** the Cold, Warn, and Danger sectors.
- **Thin Inner Circle & Partial Horizontal Line:** Concentric ring at `rInnerRing = 74` (`rgba(255,255,255,0.14)`, `1.0 px`) with subtle partial horizontal framing lines on left and right (`cx - 71` to `cx - 30`, and `cx + 30` to `cx + 71` in pure analog; `±44 px` gap when digital digits are shown) — **no vertical crosshair lines**.
- **Open-Center Floating Rim-Only Pointer (NO center hub):** Tapered pointer blade extending from the outer tick ring (`r = 137`) inward to dock on the thin inner circle (`r = 74`), with `0.14 s ease-out` rotation:
  - Normal: solid `#ffffff` with `0.18` soft halo
  - Cold: solid `var(--cold)` with `0.18` soft halo
  - Warn (`caution`): **hollow red-outlined** (`fill="var(--bg)"`, `stroke="var(--red)"`, `stroke-width: 2.0`)
  - Danger (`alert`): solid `var(--red)` with `0.30` crimson glow
- **Open Center Unit Label (Pure Analog):** Centered at `(162, 171)` (`y = cy + 9`), `24 px`, weight `400`, `letter-spacing: 2.5`, `var(--muted)`, `opacity: 0.88`.

#### Special 360-Degree L663 Compass Dial (`GPS Heading`)
- **Geometry:** Same `viewBox="16 16 292 292"`, flat-black outer tick ring (`r = 119..140`), shaded inner face (`r <= 119`), `2.0 px` brushed metallic bezel.
- **North Highlight:** Solid crimson sector behind `N` (`-14°..+14°`, `r = 83..117`, `fill="var(--red)"`, `opacity: 0.88`).
- **All-White Tick Ring (`0°..355°` in `5°` steps):** Open-ended white half-oval majors at `90°` cardinals (`N, E, S, W`), medium white ticks at `45°` intercardinals (`1.65 px`, `0.85` opacity), fine minor white ticks at `15°` (`0.48` opacity) and `5°` (`0.28` opacity).
- **Labels:** 8 crisp white compass labels at `r = 100`: cardinals (`N, E, S, W`) `19 px` weight `500` (`0.98` opacity), intercardinals (`NE, SE, SW, NW`) `14 px` weight `400` (`0.72` opacity).
- **Inner Guide & Floating Pointer:** Thin inner circle (`r = 74`) + partial horizontal line (`±38 px` gap), centered cardinal text in Pure Analog (`22 px`, weight `400`, `var(--muted)`), and floating white rim pointer (`r = 137..74`) rotated clockwise by `gpsHeading` (`0°` = North). Never enters Caution or Alert states; always renders the pointer at `gpsHeading` when valid regardless of speed.

### 4.3 Complete 10-Metric Catalog & Threshold Evaluation Rules

| Metric Key | Title (`name`) | Off Road Short | Unit | Decimals | Source | Scale Range | Cold Zone (`coldMax`) | Major Ticks | Caution (Watch — Outlined Red) | Alert (Danger — Solid Red) |
|---|---|---|---|---|---|---|---|---|---|---|
| `coolant` | Coolant | `COOLANT` | `°F` | `0` | `MODE 01` | `120–270` | `<= 160°F` | `120, 145, 170, 195, 220, 245, 270` | `>= thresholds.coolant - 18` (default `230°F`) | `>= thresholds.coolant` (default `248°F`) |
| `oil` | Oil | `OIL` | `°F` | `0` | `JLR M22` | `120–300` | `<= 160°F` | `120, 150, 180, 210, 240, 270, 300` | `>= thresholds.oil - 35` (default `240°F`) | `>= thresholds.oil` (default `275°F`) |
| `trans` | Trans | `TRANS` | `°F` | `0` | `JLR M22` | `100–280` | `<= 140°F` | `100, 130, 160, 190, 220, 250, 280` | `>= thresholds.trans - 25` (default `225°F`) | `>= thresholds.trans` (default `250°F`) |
| `volt` | 12V | `12V` | `V` | `1` | `MODE 01` | `11.0–15.5` | None | `11, 12, 13, 14, 15` | `<= thresholds.voltLow + 0.4` (default `12.6V`) OR `>= 14.8V` | `<= thresholds.voltLow` (default `12.2V`) OR `>= 15.0V` |
| `boost` | Boost | `BOOST` | `PSI` | `1` | `MODE 01` | `-8–24` | None | `-8, 0, 8, 16, 24` | Static `>= 18` | Static `>= 21` |
| `iat` | Intake | `INTAKE` | `°F` | `0` | `MODE 01` | `40–180` | None | `40, 75, 110, 145, 180` | Static `>= 135` | Static `>= 155` |
| `load` | Engine Load | `ENGINE LOAD` | `%` | `0` | `MODE 01` | `0–100` | None | `0, 25, 50, 75, 100` | Static `>= 85` | Static `>= 95` |
| `mhev` | 48V SOC | `48V SOC` | `%` | `0` | `JLR M22` | `0–100` | None | `0, 25, 50, 75, 100` | None | None |
| `speed` | GPS Speed | `GPS SPEED` | `mph` | `0` | `GPS M9` | `0–150` (`midVal=70`) | None | `10, 30*, 50, 70*, 90, 110, 130, 150` (*red ticks) | None | None |
| `gpsHeading` | GPS Heading | `GPS HDG` | `°` | `0` | `GPS M9` | `0–360` | None | 360° Compass Rose (half-oval `N/E/S/W`) | None | None |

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
  - **Bottom Row (`.gps-footer-bar`):** Full-width `46 px` tall GPS Coordinates, Fix, and GPS Speed bar.

### 5.2 Left Panel — L663 Artificial Horizon & Attitude Readouts (`.horizon-panel`)
- **Layout:** Vertical stack (`1fr` SVG area above `auto` attitude readout row), `padding: 8 px 14 px 10 px`, `6 px` gap, `1 px solid var(--border)` (normal), `1.5 px solid var(--red)` (caution), `2 px solid var(--red)` + `inset 0 0 24px var(--red-bg)` (alert).
- **Calibrated Angles:** `pitch = pitchRaw - pitchZero`, `roll = rollRaw - rollZero`.
- **Angle Warning Logic (`evalAngleState`):**
  - Alert: `|angle| >= threshold` (default `30°` for both Pitch and Roll)
  - Caution: `|angle| >= threshold - 6` (default `24°` for both Pitch and Roll)
  - Normal: `< threshold - 6`
  - Panel outer border and inner horizon sphere border (`#horizonBorder`, `1.8 px` at `r = 174`) switch to `var(--red)` whenever worst state between Pitch and Roll is Caution or Alert (else brushed metallic gradient `url(#horizonRimGrad)`).
- **Artificial Horizon SVG (`#horizonSvg`, `470 x 470 px`, `viewBox="-14 -14 488 488"`, center `(230, 230)`):**
  - **Outer Pure Flat-Black Roll Tick Ring (`r = 208..234`):** Solid `var(--bg)` circle (`r = 234`, zero shading in tick ring) framed by `2.4 px` brushed metallic `linearGradient` outer bezel ring.
  - **All-White Roll Ticks (with Red `0°` Marker) across `-45°..+45°`:**
    - **Major Ticks (`0°, ±15°, ±30°, ±45°`):** Open-ended half-oval U-arches (`hw = 4.2, ry = 5.4`, flat open outer edge merged into `r = 232.8`, rounded nose inward to `r = 213.6`, `var(--bg)` black interior, `2.0 px` U-outline). The **`0°` top marker is outlined in crimson `var(--red)`**; all other major ticks are white (`var(--text)`).
    - **Medium Ticks (every `5°` non-major: `±5°, ±10°, ±20°, ±25°, ±35°, ±40°`):** `r = 217..231`, `1.8 px` white (`opacity: 0.88`).
    - **Minor Ticks (every `2.5°`):** `r = 222..229`, `1.0 px` white (`opacity: 0.42`).
  - **Shaded Roll Number Ring (`r = 174..208`) & Colored Roll Zones Behind Numerals (`r = 176..205`):**
    - Inner ring (`r = 208`) uses the same graphite `radialGradient` dial sheen (`url(#horizonRingFace)`).
    - Dynamic Roll Warning Sectors (`#rollZones`, `lim = clamp(thresholds.roll, 8, 45)`, `caut = max(0, lim - 6)`):
      - **Warn (`-lim..-caut` and `+caut..+lim`):** Hollow outlined red sectors inset by `sw/2` (`r = 177..204`, `stroke="var(--red)"`, `stroke-width: 2.0`, `opacity: 0.95`), matching the exact `[176, 205]` radii of the solid sectors with zero overhang.
      - **Danger (`-45..-lim` and `+lim..+45`):** Solid filled crimson sectors (`r = 176..205`, `fill="var(--red)"`, `opacity: 0.90`).
    - Crisp **white** roll numerals (`0°, 15°, 30°, 45°`, `18 px`, weight `400`, `var(--text)`, `opacity: 0.98`) centered at `r = 191` cleanly on top of the colored sectors.
  - **Inner Clipped Horizon Sphere (`r = 174`):** Sky (`var(--sky)`) above horizon line (`y = 230`), ground (`var(--ground)`) below, `2.4 px` horizon line (`var(--horizon-line)`).
  - **Pitch Ladder (`-45°` to `+45°`, `3.5 px/deg` sensitivity):**
    - **Colored Pitch Zones behind white bars & numerals (`bandHalfW = 94`, `x = cx ± 94`):**
      - **Warn (`±caut..±lim`):** Hollow outlined red rectangles inset by `sw/2` (`stroke="var(--red)"`, `stroke-width: 2.0`) matching exact outer band width.
      - **Danger (`±lim..±45°`):** Solid filled crimson rectangles (`fill="var(--red)"`, `opacity: 0.82`).
    - **All-White Pitch Ticks & Numerals on top:** Spans `-45°..+45°` in `5°` steps (skipping `0°`): major ticks (`±10°, ±20°, ±30°, ±40°, ±45°`) `±52 px` half-width (`2.0 px` white, `0.95` opacity), minor ticks `±24 px` (`1.3 px` white, `0.62` opacity), with dual crisp white numerals (`10, 20, 30, 40, 45`, `15.5 px`, weight `400`) at `cx ± 74`.
    - Transform applied to `#horizonGroup`: `rotate(-roll 230 230) translate(0, pitch * 3.5)` (clipped to `r = 174` in both SVG and LVGL).
  - **L663 Floating Roll Pointer (`#rollPointerGroup`):** Tapered blade extending from outer tick ring (`y = 1`, `r = 229`) inward to dock on the inner horizon sphere border (`y = 56`, `r = 174`), rotated by `clamp(roll, -45, 45)` with `0.14 s ease-out` transition: solid `#ffffff` (normal), **hollow red-outlined** (`fill="var(--bg)" stroke="var(--red)"`) in roll Warn, solid `var(--red)` with `0.30` glow in roll Danger.
  - **Fixed Center Vehicle Reticle:** Thin inner circle (`r = 64`, `rgba(255,255,255,0.20)`, `1.1 px`) + partial horizontal wings (`x = 150..212` and `248..310` at `y = 230`, `2.6 px` `var(--text)`) + center ring (`r = 5`, `var(--bg)` fill, `2.2 px` `var(--text)` stroke).
- **Bottom Attitude Row (`.attitude-readouts`):** Horizontal flex row (`10 px` gap):
  - **PITCH Box (`flex: 1`):** `1 px solid var(--border)` (normal), `1.5 px solid var(--red)` + `var(--bg)` + red value (caution), `1.5 px solid var(--red)` + `var(--red-bg)` + white value (alert). Header `PITCH` + direction (`15 px`, weight `500`; `NOSE UP` if `pitch > 0.5`, `NOSE DOWN` if `pitch < -0.5`, else `LEVEL`); value `|pitch|` rounded to integer + `°` (`46 px`, weight `300`, `tabular-nums`).
  - **ROLL Box (`flex: 1`):** Same styling; header `ROLL` + direction (`RIGHT` if `roll > 0.5`, `LEFT` if `roll < -0.5`, else `LEVEL`); value `|roll|` rounded to integer + `°` (`46 px`, weight `300`, `tabular-nums`).
  - **ZERO LEVEL Button (`flex: 0.72`):** `18 px`, weight `500` (`1 px solid var(--border)`, `var(--surface-2)` fill, `:active` press feedback `scale(0.98)`). Tapping captures current **raw** `pitchRaw`/`rollRaw` as `pitchZero`/`rollZero`, persists immediately (`l663_imu_zero_v1` in web prototype / `on_zero_level(raw_pitch, raw_roll)` -> NVS `"imu_tare"` on ESP32-P4), displays `LEVEL ZEROED ✓` for `1400 ms`, then restores `ZERO LEVEL`.

### 5.3 Right Column — Navigation & Trail Thermal Markers (`.offroad-right`)
2-row grid: Top card `minmax(0, 1.15fr)`, Bottom card `minmax(0, 0.85fr)`, `12 px` gap.

#### Top Card — Compass, GPS Heading & Elevation (`.compass-card`)
1. **COMPASS Row:** Label `COMPASS` (`15 px`, weight `500`) / sublabel `BNO085 MAGNETIC` (`11 px`, weight `500`). Right (`46 px`, weight `300`/`400`, `tabular-nums`): 8-point cardinal (`N, NE, E, SE, S, SW, W, NW` via `Math.round(deg / 45) % 8`, colored `var(--accent)`) + 3-digit zero-padded magnetic heading (`000°..359°`).
2. **Sliding Compass Tape (`.compass-tape-wrap`):** `54 px` tall, fixed center `3 px` `var(--accent)` indicator line with top downward arrow. Contains 3 continuous `360°` wraps of `15°` ticks (`46 px` per tick; 8 cardinals/intercardinals `24 px`, weight `800`, `var(--text)`; `30°` multiples numeric `18 px`, weight `700`, `var(--muted)`; intermediate `15°` steps `·`). Translated horizontally so `state.heading` aligns precisely under the center indicator.
3. **GPS HEADING Row:** Stacked directly under the magnetic compass tape. Label `GPS HEADING` + dynamic sublabel:
   - When `gps_fix_valid` and `speed >= 3 mph`: sublabel `u-blox NEO-M9N COURSE`, right displays `46 px` cardinal (`var(--accent)`) + 3-digit zero-padded GPS course degrees (`000°..359°`).
   - When `gps_fix_valid` and `speed < 3 mph`: sublabel `MOVE >3 MPH FOR GPS COURSE`, right displays muted `26 px` `STOPPED` (since GPS course-over-ground is undefined while stationary).
   - **Float Heading Wrap-Around Normalization:** In LVGL firmware receiving continuous `float` headings (`0.0..359.99°`), both `COMPASS` and `GPS HEADING` MUST normalize after rounding via `((round(deg) % 360) + 360) % 360` so values in `[359.5, 360.0)` wrap cleanly to `000°` rather than displaying `360°`.
4. **ELEVATION Row:** Label `ELEVATION` / sublabel `GPS ALTITUDE`. Right: comma-formatted integer altitude (`46 px`, weight `400`, `tabular-nums`) + `FT` (`18 px`, weight `500` muted).

#### Bottom Card — Trail Thermal & Stress Markers (`.stress-card`)
- Title: `TRAIL THERMAL & STRESS MARKERS` (`16 px`).
- Fixed `2 x 2` grid (`8 px` gap) of 4 mini-tiles in order: `COOLANT` (`°F`), `TRANS` (`°F`), `OIL` (`°F`), `12V` (`V`).
- Each mini-tile displays uppercase short label (`14 px`, weight `500`, muted), live numeric value (`42 px`, weight `300`, `tabular-nums`, formatted to the `Decimals` column in Section 4.3) + unit (`21 px` muted), and dynamic Warn (outlined red border, dark fill, red text) / Danger (red border, `var(--red-bg)` fill, white text) styling via `evalMetricState()`.

### 5.4 Bottom Full-Width GPS Footer Bar (`.gps-footer-bar`)
- Height `46 px`, subtle obsidian sheen (`linear-gradient(180deg, rgba(255,255,255,0.02) 0%, var(--surface) 100%)`), `1 px solid var(--border)`, `10 px` radius, `0 20 px` padding, `15 px`, weight `500`.
- **Left:** Glowing `var(--accent)` dot + `GPS 3D FIX ({N} SAT)` (mock `11 SAT` in web prototype; driven by `gps_fix_valid` and `gps_satellites` on hardware).
- **Center:** `18 px`, weight `400` coordinates formatted to 4 decimal places: `XX.XXXX° N/S,   XXX.XXXX° E/W` (default `37.7749° N,   122.4194° W`).
- **Right:** Muted `15 px` **`GPS SPEED`** label + integer `{speed} MPH` (`tabular-nums`).

---

## 6. Page 3: DIAGNOSTICS & SETTINGS

3-column grid (`0.95fr 1.25fr 1.05fr`, `16 px` gap), `1 px solid var(--border)` obsidian cards (`14 px` radius, subtle top highlight sheen).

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
- **5 Status Rows (`.sys-info`, `17 px`, labels weight `600` muted, values weight `700` `tabular-nums`):**
  1. `Auto-Dim (VEML7700)`: `OFF` or `ON (VEML7700)` (`var(--text)`)
  2. `Clock Format`: `12-Hour` or `24-Hour` (`var(--text)`)
  3. `GPS (NEO-M9N)`: `3D Fix • {N} Sat` (`var(--accent)`) when `gps_fix_valid == true`, or `Searching • {N} Sat` (`var(--amber)`) when `gps_fix_valid == false`
  4. `Compass Cal`: `Calibrated (3/3)` when `compCalLevel >= 3`, else `In Progress (X/3)` (`var(--accent)` in both states)
  5. `Wi-Fi 6 OTA`: `OFF` (`var(--muted)`), `ON - {hotspot IP}` (`var(--amber)`, default `ON - 192.168.4.1`), or `ERROR - Wi-Fi Init` (`var(--red)`) if hotspot startup failed (`!ota_active && strstr(ota_url, "Error")`)
- **4 Touch Buttons (2 x 2 grid, `.toggle-btn` `16 px`, weight `700`, with leading `10 px` indicator dot):**
  - Unselected state: hollow `2 px` `var(--muted)` ring, `var(--border)` border, `var(--bg)` fill, `var(--muted)` text.
  - Selected state (`.selected`): solid glowing `var(--accent)` dot, `var(--accent)` border + inset ring, `var(--accent-dim)` fill, `var(--text)`.
  - OTA Active state (`.ota-on`): solid glowing `var(--amber)` dot, `var(--amber)` border + inset ring, `var(--amber-bg)` fill, `var(--text)`.
  - **Row 1 (Immediate Display Preference Toggles — persist via `on_save_display_prefs` without touching unsaved Warning Thresholds):**
    - `AUTO-DIM`: Unselected = `OFF` (default); Selected = `ON`. Persists immediately (`l663_autodim_v2`).
    - `24H`: Unselected = `12-Hour` (default); Selected = `24-Hour`. Persists immediately (`l663_clock24`).
  - **Row 2:**
    - `COMPASS CAL`: Calls `on_start_compass_cal()` and opens centered BNO085 Compass Calibration modal (`#calModal`). Does not maintain a `.selected` toggle state.
    - `OTA`: Unselected = `OFF` (default); Selected (`.ota-on`) = `ON`. Toggling ON calls `on_set_wifi_ota(true)` and opens centered OTA safety modal (`#otaModal`); toggling OFF directly from the button calls `on_set_wifi_ota(false)` without opening the modal.
  - **Row 3 (Full-Width BLE Maintenance Action, `46 px` tall, neutral 1 px border):**
    - `RE-PAIR / FORGET BLE`: Disconnects any active OBDLink CX session, invokes `on_forget_ble_bonds()` (clearing NimBLE's stored NVS bond keys via `ble_store_clear()` and restarting active BLE scanning for `OBDLink` / `0xFFF0` with Just Works + fixed `123456` fallback passkey), immediately marks local `obd_connected = false`, updates the button to amber `FORGOT BONDS - SCANNING...` and the topbar pill to `SCANNING...` for `2000 ms` (or until `obd_connected` becomes `true`).

### 6.4 Diagnostics Modals
Both modals are centered overlays (`540 px` wide, `max-width: 85%`, occupying ~30% of the `1280 x 800` screen) with `rgba(6, 9, 12, 0.86)` backdrop and `.ota-modal-title` styling (`24 px`, weight `800`, `0.08em` tracking, uppercase). Unlike the gauge picker modal, tapping the backdrop does NOT close either modal — the user must tap an explicit modal button.

- **Wi-Fi 6 OTA Safety Modal (`#otaModal`, `3 px solid var(--amber)` border):**
  - Title: `⚠ WI-FI 6 OTA ACTIVE` (rendered uppercase, `var(--amber)`).
  - Safety Warning Box (`var(--amber-bg)`, `1 px solid var(--amber)`, `18 px`, weight `700`): `"DO NOT FLASH WHILE DRIVING."` followed by a line break and `"Ensure the Defender is safely parked before uploading firmware."`
  - Endpoint Pill (monospace `17 px`, weight `700`, `var(--accent)`): Displays both hotspot SSID and upload URL (`SSID: {ota_ssid}` / `URL: {ota_url}`, defaults `SSID: Defender-L663-OTA` with WPA2 password `defender110` configurable in `secrets.h`, and `URL: http://192.168.4.1/ota`). If hotspot startup fails (`!ota_active` with `"Error"` in `ota_url`), displays `Hotspot Error` / `{ota_url}` in `var(--red)`.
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
| `metric_valid[i] == false` | On Road analog dial; Off Road Trail Thermal mini-tile | On Road dial floating pointer parks at `min` (`-135°`, or `0°` on GPS Heading) dimmed (`opacity: 0.35`), tile stays neutral (`ok` — never triggers false Caution/Alert), center displays `--` (`var(--muted)`) with unit. Off Road mini-tile shows `--` + unit in `var(--muted)` with neutral border. |
| `imu_valid == false` | Off Road Artificial Horizon, Pitch/Roll boxes, `ZERO LEVEL`, Magnetic Compass | Horizon locks level (`0°/0°`) dimmed; `PITCH` and `ROLL` show `--` with direction `NO IMU` and neutral border; `ZERO LEVEL` is disabled; `COMPASS` shows `---°` with `NO IMU` sublabel. |
| `gps_fix_valid == false` | Off Road GPS Heading, Elevation, GPS footer bar; Diagnostics GPS row | Footer dot turns `var(--amber)`, left text reads `GPS SEARCHING ({N} SAT)`, coordinates read `NO GPS FIX`, `GPS SPEED` reads `-- MPH`. Elevation shows `--- FT`. GPS Heading row shows `NO FIX` with sublabel `SEARCHING FOR SATELLITES`. Diagnostics row shows `Searching • {N} Sat` (`var(--amber)`). |
| `time_valid == false` | Topbar Clock (`#headerClock`) | Displays `--:--` until GPS/RTC time syncs. |

---

## 8. Persistence & Boot State Specification

| Setting / State | Factory Default | Web Prototype Storage (`localStorage`) | Save Trigger | Target ESP32-P4 NVS Behavior |
|---|---|---|---|---|
| On Road 6 Gauge Slots | `coolant, oil, trans, volt, boost, load` | `l663_slots_v1` (JSON array) | Explicit `SAVE DEFAULT` or `FACTORY 6` | Persist via `on_save_layout` (NVS `"layout"`) |
| 6 Warning Thresholds | `248°F, 275°F, 250°F, 12.2V, 30°, 30°` | `l663_thresholds_v3` (JSON object) | Explicit `MAKE DEFAULT` or `RESTORE FACTORY DEFAULTS` | Persist via `on_save_thresholds` (NVS `"thresholds"`) |
| Auto-Dim Enabled | `false` (OFF) | `l663_autodim_v2` | Immediate on `AUTO-DIM` tap (note: dark Day override is session-only) | Persist via `on_save_display_prefs` (NVS `"disp_prefs"`) |
| 24-Hour Clock | `false` (12-Hour) | `l663_clock24` | Immediate on `24H` tap | Persist via `on_save_display_prefs` (NVS `"disp_prefs"`) |
| Mount Level Tare (`pitchZero`, `rollZero`) | `0°`, `0°` | `l663_imu_zero_v1` (JSON object) | Immediate on `ZERO LEVEL` tap | Persist via `on_zero_level(raw_pitch, raw_roll)` (NVS `"imu_tare"`) |
| Wi-Fi 6 OTA Enabled | `false` (OFF) | Not persisted | Session only | Always boot OFF for driving safety |
| Manual Night Mode | `false` (DAY) | Not persisted | Session only | Boot from Auto-Dim / DAY |
| Active Page | `0` (`ON ROAD`) | Not persisted | Session only | Always boot to `ON ROAD` |
| Magnetometer Calibration (`compCalLevel`) | `3` (Calibrated) | In-memory only in web prototype | `SAVE CALIBRATION (3/3)` | Stored in BNO085 flash via SH-2 Save DCD (`on_save_compass_cal`) |
| OBDLink CX BLE Bonds | Unbonded (auto-pairs on first boot) | In-memory mock reconnect (`2000 ms`) | Automatic Just Works bonding; cleared on `RE-PAIR / FORGET BLE` | Stored by NimBLE (`ble_store_config_init`) in NVS; cleared via `ble_store_clear()` on `on_forget_ble_bonds` |

---

## 9. Simulator-Only Controls (Web Prototype Chrome)

The following elements exist only outside `#screen` in `sim/web_preview/index.html` for desktop design and testing, and are NOT part of the embedded device UI:
- **Screen Size Switcher (`.sim-header`):** Compares `6.25" Bar (1560x720)`, `7.9" Bar (1280x400)`, `7.0" Thin (1280x800)`, `8.0" Thick Bezel (1280x800, 8.07" x 5.53")`, and `8.0" Thin Bezel (1280x800, 7.64" x 4.69", 8-DSI-TOUCH-A)` (initialized to `"80s"` via `setDisplaySize("80s")`).
- **Gauge Layout Switcher (`.sim-header`):** Compares `4-Gauge (2x2)` (left analog dial + right giant digital readout), `6-Gauge Pure Analog (3x2)` (default target), and `6-Gauge + Small Digits` (`3x2` grid with inner center digits).
- **Zoom Mode (`.sim-header`) & Physical Scale Calibration (`.size-meta`):** `.sim-header` provides `1:1 Physical Size` (default, scaling strictly to `activeInW * pxPerIn / w` with dynamic physical bezel padding), `Fit Window`, and `100% Pixels`; `.size-meta` displays `#sizeMetaText`, the `3.37"` credit-card calibration bar (`#calBar`), and the `Monitor px/in` input (`#pxPerInInput`, defaulted to `89.6`).
- **Telemetry Control Deck (`.sim-deck`):**
  - 4 Scenario Presets: `Highway Cruise`, `Steep Trail Climb`, `Thermal / 12V Alert`, `Dark Night Trail` (sets sliders, switches target page, and sets `nightManual`).
  - `Auto-Animate` toggle (`60 ms` timer animating Pitch, Roll, Heading, and Boost), `Inject Mock DTC` (loads mock `P0299` & `U0100` and navigates to `DIAGNOSTICS`), and `Reset Mount Zero` (clears `l663_imu_zero_v1`).
  - 13 Telemetry Sliders: Coolant, Oil, Trans, 12V, Boost, Engine Load, Pitch, Roll, Compass Heading, GPS Heading, GPS Ground Speed (`0–150 mph`), GPS Elevation, Ambient Light. *(Note: `Intake` defaults to `92°F` and `48V SOC` defaults to `72%` with no sliders in the deck.)*
  - 2 UI Sizing Sliders: `UI: Gauge Dial Size` (`80–130%`, default `120%` -> `259 px` on `3x2`, `295 px` on `2x2`) and `UI: Side Readout Size` (`80–130%`, default `120%` -> `--text-scale: 1.200`, used in `2x2` mode).

---

## 10. C Interface Contract (`ui/telemetry.h` & `ui/defender_ui.h`)

Both C headers stay aligned with this specification for LVGL implementation and headless simulation testing:
- **Separated Persistence Structs & Callbacks:** `defender_thresholds_t` (`on_save_thresholds`), `defender_display_prefs_t` (`on_save_display_prefs` — `lux_night_threshold`, `auto_dim_enabled`, `clock_24h`, with `colorblind_palette` removed), and `defender_layout_config_t` (`on_save_layout`) ensure immediate display toggles never accidentally commit unsaved warning thresholds or unsaved gauge rearrangements.
- **Single Source of Truth in `defender_telemetry_t`:** All 10 metrics (including `METRIC_GPS_SPEED_MPH` and `METRIC_GPS_HEADING_DEG`) live in `metrics[METRIC_COUNT]` with parallel `metric_valid[METRIC_COUNT]`. The UI owns `autoDim` session overrides and `nightManual` (driving backlight via `on_set_backlight_pct`), eliminating duplicated telemetry ownership.
- **Complete Hardware Callbacks:** `on_zero_level(raw_pitch_deg, raw_roll_deg)` takes raw IMU angles and commits immediately to NVS; `on_set_wifi_ota(bool enabled)` supports reversible ON/OFF; `on_start_compass_cal()` / `on_save_compass_cal()` cover BNO085 calibration; `on_forget_ble_bonds()` clears stored NimBLE BLE bonds and restarts OBDLink CX scanning; `dtc_scan_in_progress`, `dtc_descs[8][64]`, `local_hour`/`local_minute`/`time_valid`, and `ota_active`/`ota_ssid`/`ota_url` cover asynchronous firmware state.
