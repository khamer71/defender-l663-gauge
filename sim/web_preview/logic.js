/* ==========================================================================
 * Defender L663 Gauge Cluster — Pure Config, Alert Logic, Enum Formatters & Math
 *
 * Parity-checked against `spec/cluster_config.json` by `tests/test_spec_parity.py`.
 * Loaded sequentially as a classic script (works under both file:// and
 * Android WebViewAssetLoader).
 * ========================================================================== */

const APP_VERSION = "0.8";

/* ================= DISPLAY HARDWARE PROFILES ================= */
const DISPLAYS = {
  "625": {
    label: 'Waveshare 6.25" DSI (Type B) — Optical-Bonded Bar',
    shortSpec: '6.25" DSI Bar (1560×720)',
    w: 1560, h: 720,
    outerInW: 6.27, outerInH: 2.94,
    activeInW: 5.75, activeInH: 2.65,
    modeClass: "mode-625",
    layout: "row4"
  },
  "79": {
    label: 'Waveshare 7.9" DSI Bar — Ultra-Wide Panoramic Strip',
    shortSpec: '7.9" DSI Bar (1280×400)',
    w: 1280, h: 400,
    outerInW: 8.18, outerInH: 2.75,
    activeInW: 7.52, activeInH: 2.38,
    modeClass: "mode-79",
    layout: "row4"
  },
  "70": {
    label: 'Waveshare 7.0" DSI (Type E) — Optical-Bonded 16:10 Cluster',
    shortSpec: '7.0" DSI (1280×800 • 2×2)',
    w: 1280, h: 800,
    outerInW: 6.70, outerInH: 4.10,
    activeInW: 5.90, activeInH: 3.70,
    modeClass: "mode-grid2x2",
    layout: "grid2x2"
  },
  "80": {
    label: 'Waveshare ESP32-P4-WIFI6-Touch-LCD-8 (All-in-One 8" Thick Bezel)',
    shortSpec: '8.0" Thick Bezel (1280×800)',
    w: 1280, h: 800,
    outerInW: 8.07, outerInH: 5.53,
    activeInW: 6.80, activeInH: 4.26,
    modeClass: "mode-grid2x2",
    layout: "grid2x2"
  },
  "80s": {
    label: 'Waveshare 8-DSI-TOUCH-A + ESP32-P4-WIFI6-DB-M (Thin-Bezel Optical-Bonded 8")',
    shortSpec: '8.0" Thin Bezel (1280×800 • 10.6×5.4mm)',
    w: 1280, h: 800,
    outerInW: 7.64, outerInH: 4.69,
    activeInW: 6.80, activeInH: 4.26,
    modeClass: "mode-grid2x2",
    layout: "grid2x2"
  }
};

/* ================= METRICS & FACTORY DEFAULTS (SPEC PARITY) ================= */
const METRICS = {
  coolant:    { name: "Coolant",     short: "COOLANT",     unit: "°F",  src: "MODE 01", min: 120, max: 270, decimals: 0, coldMax: 160, warnKey: "coolant", cautionOffset: -18, lowWarn: false, majorTicks: [120, 145, 170, 195, 220, 245, 270] },
  oil:        { name: "Oil",         short: "OIL",         unit: "°F",  src: "MODE 01", min: 120, max: 300, decimals: 0, coldMax: 160, warnKey: "oil",     cautionOffset: -35, lowWarn: false, majorTicks: [120, 150, 180, 210, 240, 270, 300] },
  trans:      { name: "Trans",       short: "TRANS",       unit: "°F",  src: "JLR M22", min: 100, max: 280, decimals: 0, coldMax: 140, warnKey: "trans",   cautionOffset: -25, lowWarn: false, majorTicks: [100, 130, 160, 190, 220, 250, 280] },
  volt:       { name: "12V",         short: "12V",         unit: "V",   src: "MODE 01", min: 11.0, max: 16.0, decimals: 1, warnKey: "voltLow", cautionOffset: 0.4, lowWarn: true, highCaution: 15.5, highAlert: 15.7, majorTicks: [11, 12, 13, 14, 15, 16] },
  boost:      { name: "Boost",       short: "BOOST",       unit: "PSI", src: "MODE 01", min: -12, max: 24, decimals: 1, warnKey: null, staticCaution: 18, staticAlert: 21, majorTicks: [-12, -6, 0, 6, 12, 18, 24] },
  iat:        { name: "Intake",      short: "INTAKE",      unit: "°F",  src: "MODE 01", min: 40, max: 180, decimals: 0, warnKey: null, staticCaution: 135, staticAlert: 155, majorTicks: [40, 75, 110, 145, 180] },
  load:       { name: "Engine Load", short: "ENGINE LOAD", unit: "%",   src: "MODE 01", min: 0, max: 100, decimals: 0, warnKey: null, staticCaution: 85, staticAlert: 95, majorTicks: [0, 25, 50, 75, 100] },
  mhev:       { name: "48V SOC",     short: "48V SOC",     unit: "%",   src: "JLR M22", min: 0, max: 100, decimals: 0, warnKey: null, majorTicks: [0, 25, 50, 75, 100] },
  speed:      { name: "GPS Speed",   short: "GPS SPEED",   unit: "mph", src: "GPS",     min: 0, max: 150, midVal: 70, decimals: 0, warnKey: null, majorTicks: [10, 30, 50, 70, 90, 110, 130, 150], redMajorTicks: [30, 70], isOemSpeed: true },
  gpsHeading: { name: "GPS Heading", short: "GPS HDG",     unit: "°",   src: "GPS",     min: 0, max: 360, decimals: 0, warnKey: null, isCompassDial: true },
  tqConv:     { name: "Torque Conv", short: "TQ CONV",     unit: "°F",  src: "JLR M22", min: 100, max: 340, decimals: 0, coldMax: 140, warnKey: null, staticCaution: 260, staticAlert: 290, majorTicks: [100, 140, 180, 220, 260, 300, 340] },
  oilPress:   { name: "Oil Press",   short: "OIL PRESS",   unit: "PSI", src: "JLR M22", min: 0, max: 100, decimals: 0, warnKey: null, lowWarn: true, staticCaution: 18, staticAlert: 12, majorTicks: [0, 20, 40, 60, 80, 100] }
};

const FACTORY_SLOTS = ["coolant", "oil", "trans", "volt", "boost", "load"];

const FACTORY_THRESHOLDS = {
  coolant: 248, oil: 275, trans: 250, voltLow: 12.2, roll: 30, pitch: 30
};

const THRESH_BOUNDS = {
  coolant: { min: 190, max: 270 },
  oil:     { min: 210, max: 300 },
  trans:   { min: 190, max: 280 },
  voltLow: { min: 11.0, max: 13.5 },
  roll:    { min: 10, max: 45 },
  pitch:   { min: 10, max: 45 }
};

/* ================= SAFE STORAGE & STRING HELPERS ================= */
function safeStorageGet(key) {
  try { return localStorage.getItem(key); } catch (_) { return null; }
}
function safeStorageSet(key, val) {
  try { localStorage.setItem(key, val); } catch (_) {}
}
function safeStorageRemove(key) {
  try { localStorage.removeItem(key); } catch (_) {}
}
function safeParseJson(str) {
  if (!str) return null;
  try { return JSON.parse(str); } catch (_) { return null; }
}
function escapeHtml(str) {
  return String(str == null ? "" : str)
    .replace(/&/g, "&amp;")
    .replace(/</g, "&lt;")
    .replace(/>/g, "&gt;")
    .replace(/"/g, "&quot;")
    .replace(/'/g, "&#39;");
}

/* ================= ALERT & STATUS EVALUATION ================= */
function evalMetricState(key, val) {
  if (!isMetricValid(key)) return "ok";
  const m = METRICS[key];
  if (m.warnKey) {
    const limit = state.thresholds[m.warnKey];
    if (m.lowWarn) {
      if (val <= limit || (m.highAlert !== undefined && val >= m.highAlert)) return "alert";
      if (val <= limit + m.cautionOffset || (m.highCaution !== undefined && val >= m.highCaution)) return "caution";
      return "ok";
    } else {
      if (val >= limit) return "alert";
      if (val >= limit + m.cautionOffset) return "caution";
      return "ok";
    }
  }
  if (m.staticAlert !== undefined && m.staticCaution !== undefined) {
    if (m.lowWarn) {
      if (val <= m.staticAlert) return "alert";
      if (val <= m.staticCaution) return "caution";
    } else {
      if (val >= m.staticAlert) return "alert";
      if (val >= m.staticCaution) return "caution";
    }
  }
  return "ok";
}

function evalTirePsi(psi, valid) {
  if (!valid || !Number.isFinite(psi)) return "ok";
  if (psi <= 24.0 || psi >= 58.0) return "alert";
  if (psi <= 30.0 || psi >= 54.0) return "caution";
  return "ok";
}

function evalMhevHealth(mh) {
  let st = "ok";
  if (mh.packVValid && Number.isFinite(mh.packV)) {
    if (mh.packV < 40.0 || mh.packV > 53.0) return "alert";
    if (mh.packV < 42.0 || mh.packV > 51.0) st = "caution";
  }
  if (mh.cellsValid && mh.cellMaxMv >= mh.cellMinMv) {
    const d = mh.cellMaxMv - mh.cellMinMv;
    if (d >= 100) return "alert";
    if (d >= 50) st = "caution";
  }
  if (mh.tempValid && Number.isFinite(mh.tempMaxF)) {
    if (mh.tempMaxF >= 135.0) return "alert";
    if (mh.tempMaxF >= 115.0) st = "caution";
  }
  return st;
}

function evalAngleState(absDeg, alertLim) {
  if (absDeg >= alertLim) return "alert";
  if (absDeg >= alertLim - 6) return "caution";
  return "ok";
}

/* ================= SIGNAL ENUM & VALUE FORMATTERS ================= */
function formatGear(raw, valid) {
  if (!valid) return "--";
  if (raw === 0x46) return "P";
  if (raw === 0x00 || raw === 0x80) return "N";
  if (raw === 0x82) return "R";
  if (raw >= 1 && raw <= 8) return `D${raw}`;
  return `0x${raw.toString(16).toUpperCase().padStart(2, "0")}`;
}

// Air Suspension Ride Height (AIRSUS 710 223B3C — see spec/cluster_config.json & spec/OBD_SIGNALS.md)
function formatSuspHeight(raw, valid) {
  if (!valid) return "--";
  const map = { 0x04: "NORMAL", 0x02: "OFF-ROAD" };
  return map[raw] || `LVL 0x${raw.toString(16).toUpperCase().padStart(2, "0")}`;
}

function suspHeightLevel(raw, valid) {
  if (!valid) return -1;
  const levels = { 0x04: 1, 0x02: 2 };
  return raw in levels ? levels[raw] : 0;
}

function formatTerrainMode(raw, valid) {
  if (!valid) return "--";
  const map = { 0: "AUTO", 1: "COMFORT", 2: "GRASS / SNOW", 3: "MUD / RUTS", 4: "SAND", 5: "ROCK CRAWL", 6: "WADE" };
  return map[raw] || `MODE 0x${raw.toString(16).toUpperCase().padStart(2, "0")}`;
}

function formatLevelCalAxis(val, posLbl, negLbl) {
  if (Math.abs(val) < 0.05) return "0.0° LEVEL";
  return val > 0 ? `+${val.toFixed(1)}° ${posLbl}` : `-${Math.abs(val).toFixed(1)}° ${negLbl}`;
}

/* ================= ANGLE & SVG DIAL GEOMETRY HELPERS ================= */
function normDeg(deg) {
  return ((Math.round(deg) % 360) + 360) % 360;
}

function headingToCardinal(deg) {
  const dirs = ["N", "NE", "E", "SE", "S", "SW", "W", "NW"];
  return dirs[Math.round(normDeg(deg) / 45) % 8];
}

function polarToXY(cx, cy, r, angleDeg) {
  const rad = (angleDeg - 90) * Math.PI / 180;
  return [cx + r * Math.cos(rad), cy + r * Math.sin(rad)];
}

function valToAngle(val, min, max, midVal) {
  const clamped = Math.max(min, Math.min(max, val));
  if (midVal !== undefined && midVal > min && midVal < max) {
    if (clamped <= midVal) {
      return -135 + ((clamped - min) / (midVal - min)) * 135;
    }
    return ((clamped - midVal) / (max - midVal)) * 135;
  }
  return -135 + ((clamped - min) / (max - min)) * 270;
}

function describeRingSector(cx, cy, rInner, rOuter, startAngle, endAngle) {
  if (Math.abs(endAngle - startAngle) < 0.3) return "";
  const a1 = Math.min(startAngle, endAngle);
  const a2 = Math.max(startAngle, endAngle);
  const [ox1, oy1] = polarToXY(cx, cy, rOuter, a1);
  const [ox2, oy2] = polarToXY(cx, cy, rOuter, a2);
  const [ix2, iy2] = polarToXY(cx, cy, rInner, a2);
  const [ix1, iy1] = polarToXY(cx, cy, rInner, a1);
  const largeArc = (a2 - a1) > 180 ? 1 : 0;
  return `M ${ox1.toFixed(2)} ${oy1.toFixed(2)} A ${rOuter} ${rOuter} 0 ${largeArc} 1 ${ox2.toFixed(2)} ${oy2.toFixed(2)} L ${ix2.toFixed(2)} ${iy2.toFixed(2)} A ${rInner} ${rInner} 0 ${largeArc} 0 ${ix1.toFixed(2)} ${iy1.toFixed(2)} Z`;
}

function describeOutlinedRingSector(cx, cy, rInner, rOuter, startAngle, endAngle, touchStart = false, touchEnd = false) {
  if (Math.abs(endAngle - startAngle) < 0.3) return "";
  const a1 = Math.min(startAngle, endAngle);
  const a2 = Math.max(startAngle, endAngle);
  const largeArc = (a2 - a1) > 180 ? 1 : 0;
  if (!touchStart && !touchEnd) {
    return describeRingSector(cx, cy, rInner, rOuter, a1, a2);
  }
  const [ox1, oy1] = polarToXY(cx, cy, rOuter, a1);
  const [ox2, oy2] = polarToXY(cx, cy, rOuter, a2);
  const [ix2, iy2] = polarToXY(cx, cy, rInner, a2);
  const [ix1, iy1] = polarToXY(cx, cy, rInner, a1);
  if (touchStart && !touchEnd) {
    // Open at a1 (flows directly out of adjacent solid sector), closed cap at a2
    return `M ${ox1.toFixed(2)} ${oy1.toFixed(2)} A ${rOuter} ${rOuter} 0 ${largeArc} 1 ${ox2.toFixed(2)} ${oy2.toFixed(2)} L ${ix2.toFixed(2)} ${iy2.toFixed(2)} A ${rInner} ${rInner} 0 ${largeArc} 0 ${ix1.toFixed(2)} ${iy1.toFixed(2)}`;
  }
  if (!touchStart && touchEnd) {
    // Closed cap at a1, open at a2 (flows directly into adjacent solid sector)
    return `M ${ox2.toFixed(2)} ${oy2.toFixed(2)} A ${rOuter} ${rOuter} 0 ${largeArc} 0 ${ox1.toFixed(2)} ${oy1.toFixed(2)} L ${ix1.toFixed(2)} ${iy1.toFixed(2)} A ${rInner} ${rInner} 0 ${largeArc} 1 ${ix2.toFixed(2)} ${iy2.toFixed(2)}`;
  }
  return `M ${ox1.toFixed(2)} ${oy1.toFixed(2)} A ${rOuter} ${rOuter} 0 ${largeArc} 1 ${ox2.toFixed(2)} ${oy2.toFixed(2)} M ${ix1.toFixed(2)} ${iy1.toFixed(2)} A ${rInner} ${rInner} 0 ${largeArc} 1 ${ix2.toFixed(2)} ${iy2.toFixed(2)}`;
}
