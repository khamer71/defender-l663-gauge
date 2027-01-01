/* ==========================================================================
 * Defender L663 Gauge Cluster — Application State, Page Renderers & Bridge
 *
 * Manages persisted preferences, live telemetry state, all 4 cluster pages
 * (On Road, Off Road, Chassis, Diagnostics), interactive modals, day/night
 * lighting, touch swipe navigation, and Android WebView bridge hooks.
 * ========================================================================== */

/* ================= PERSISTED DEFAULTS & ANDROID LIVE DETECTION ================= */
const _rawSlots = safeParseJson(safeStorageGet("l663_slots_v1"));
const LOADED_SAVED_SLOTS = (Array.isArray(_rawSlots) && _rawSlots.length === 6 && _rawSlots.every(k => k in METRICS))
  ? _rawSlots : [...FACTORY_SLOTS];

const _rawThresh = safeParseJson(safeStorageGet("l663_thresholds_v3"));
const LOADED_SAVED_THRESHOLDS = { ...FACTORY_THRESHOLDS };
if (_rawThresh && typeof _rawThresh === "object") {
  for (const k of Object.keys(FACTORY_THRESHOLDS)) {
    const v = Number(_rawThresh[k]);
    if (Number.isFinite(v)) {
      LOADED_SAVED_THRESHOLDS[k] = Math.max(THRESH_BOUNDS[k].min, Math.min(THRESH_BOUNDS[k].max, v));
    }
  }
}

const _rawZero = safeParseJson(safeStorageGet("l663_imu_zero_v1"));
const LOADED_SAVED_ZERO = {
  pitch: (_rawZero && Number.isFinite(Number(_rawZero.pitch))) ? Number(_rawZero.pitch) : 0,
  roll:  (_rawZero && Number.isFinite(Number(_rawZero.roll)))  ? Number(_rawZero.roll)  : 0
};

const IS_ANDROID_LIVE = (typeof window.DefenderAndroid !== "undefined") ||
  (typeof URLSearchParams !== "undefined" && new URLSearchParams(window.location.search).get("mode") === "android");
if (IS_ANDROID_LIVE) {
  document.body.classList.add("android-live");
  const lblOta = document.getElementById("lblOtaDiag");
  const btnOta = document.getElementById("btnOta");
  if (lblOta) lblOta.textContent = "OBD-II";
  if (btnOta) btnOta.textContent = "APP INFO";
  const calDesc = document.getElementById("calModalDesc");
  const btnSaveCal = document.getElementById("btnSaveCal");
  const btnCancelCal = document.getElementById("btnCancelCal");
  if (calDesc) calDesc.textContent = "Move the device in a slow figure-8 or drive a 360° circle away from steel structures until accuracy reaches 3 / 3.";
  if (btnSaveCal) btnSaveCal.style.display = "none";
  if (btnCancelCal) btnCancelCal.textContent = "CLOSE";
}

/* ================= SHARED APPLICATION STATE ================= */
let state = {
  displayKey: "80s",
  gaugeLayout: "grid3x2_dig", /* Locked to 6-Gauge + Small Digits (3x2) */
  zoomMode: "real",
  pxPerIn: 89.6, /* Calibrated directly from ruler check: 605px = 6.75" -> 89.63 px/in */
  page: 0,
  savedSlots: [...LOADED_SAVED_SLOTS],
  slots: [...LOADED_SAVED_SLOTS],
  slotsSavedFlash: false,
  values: { coolant: 204, oil: 215, trans: 192, volt: 14.2, boost: 6.4, iat: 92, load: 34, mhev: 72, speed: 24, gpsHeading: 318, tqConv: 208, oilPress: 44 },
  metricValid: {
    coolant: !IS_ANDROID_LIVE, oil: !IS_ANDROID_LIVE, trans: !IS_ANDROID_LIVE, volt: !IS_ANDROID_LIVE,
    boost: !IS_ANDROID_LIVE, iat: !IS_ANDROID_LIVE, load: !IS_ANDROID_LIVE, mhev: !IS_ANDROID_LIVE,
    speed: !IS_ANDROID_LIVE, gpsHeading: !IS_ANDROID_LIVE, tqConv: !IS_ANDROID_LIVE, oilPress: !IS_ANDROID_LIVE
  },
  chassis: {
    tirePsi: [46.8, 47.0, 40.8, 41.0],
    tirePsiValid: [!IS_ANDROID_LIVE, !IS_ANDROID_LIVE, !IS_ANDROID_LIVE, !IS_ANDROID_LIVE],
    tireTempF: [68, 68, 65, 66],
    tireTempValid: [!IS_ANDROID_LIVE, !IS_ANDROID_LIVE, !IS_ANDROID_LIVE, !IS_ANDROID_LIVE],
    airSpringPsi: [32.0, 32.2, 30.8, 30.6],
    airSpringValid: [!IS_ANDROID_LIVE, !IS_ANDROID_LIVE, !IS_ANDROID_LIVE, !IS_ANDROID_LIVE],
    suspHeightRaw: 0x04,
    suspHeightValid: !IS_ANDROID_LIVE,
    terrainModeRaw: 0x00,
    terrainModeValid: !IS_ANDROID_LIVE,
    gearRaw: 4,
    gearValid: !IS_ANDROID_LIVE,
    tcaseHighRange: true,
    tcaseRawPos: 867,
    tcaseValid: !IS_ANDROID_LIVE,
    engineTorqueLbFt: 185,
    engineTorqueValid: !IS_ANDROID_LIVE,
    wheelSpeedMph: [24, 24, 24, 24],
    wheelSpeedValid: !IS_ANDROID_LIVE
  },
  mhevHealth: {
    packV: 45.52,
    packVValid: !IS_ANDROID_LIVE,
    cellMaxMv: 3249,
    cellMinMv: 3245,
    cellsValid: !IS_ANDROID_LIVE,
    tempMaxF: 75.2,
    tempMinF: 71.6,
    tempValid: !IS_ANDROID_LIVE
  },
  imuValid: !IS_ANDROID_LIVE,
  gpsFixValid: !IS_ANDROID_LIVE,
  gpsSatellites: IS_ANDROID_LIVE ? 0 : 11,
  pitchRaw: IS_ANDROID_LIVE ? 0 : 4, rollRaw: IS_ANDROID_LIVE ? 0 : -3, heading: IS_ANDROID_LIVE ? 0 : 315, gpsHeading: IS_ANDROID_LIVE ? 0 : 318, speed: IS_ANDROID_LIVE ? 0 : 24, elevFt: IS_ANDROID_LIVE ? 0 : 4820, lat: 37.7749, lon: -122.4194, lux: 450,
  pitchZero: LOADED_SAVED_ZERO.pitch, rollZero: LOADED_SAVED_ZERO.roll,
  autoDim: safeStorageGet("l663_autodim_v2") === "true",  /* Default OFF; selected = ON */
  nightManual: false,
  clock24: safeStorageGet("l663_clock24") === "true",   /* Default 12H; selected = 24H */
  compCalLevel: IS_ANDROID_LIVE ? 0 : 3,                /* 0..3 magnetometer accuracy */
  otaEnabled: false,                                    /* Default OFF */
  obdConnected: !IS_ANDROID_LIVE,
  obdStatusText: IS_ANDROID_LIVE ? "SCANNING..." : "OBD-II",
  obdInfoLine: "",
  bleRepairFlash: false,
  dtcs: [],
  dtcNotice: "",
  dtcScanInProgress: false,
  lastProbeJson: "",
  animating: false,
  pickerSlot: null,
  savedFlashMsg: false,
  /* Default P400 / ZF 8HP Danger (Alert) levels; Watch/Caution starts at (alert + cautionOffset):
     Coolant: Watch 230°F, Danger 248°F | Oil: Watch 240°F, Danger 275°F | Trans: Watch 225°F, Danger 250°F
     Off Road Attitude: Watch 24°, Alert 30° for both Pitch and Roll */
  savedThresholds: { ...LOADED_SAVED_THRESHOLDS },
  thresholds: { ...LOADED_SAVED_THRESHOLDS }
};

function isMetricValid(key) {
  return !IS_ANDROID_LIVE || Boolean(state.metricValid[key]);
}

/* ================= PAGE NAVIGATION & SWIPE GESTURES ================= */
function getPageCount() {
  return (typeof DEV_TOOLS_ENABLED !== "undefined" && DEV_TOOLS_ENABLED) ? 5 : 4;
}

function showPage(idx) {
  const maxPages = getPageCount();
  const safeIdx = (idx >= 0 && idx < maxPages) ? idx : 0;
  state.page = safeIdx;
  document.querySelectorAll(".page").forEach((p, i) => p.classList.toggle("active", i === safeIdx));
  document.querySelectorAll(".nav-tab").forEach((t, i) => t.classList.toggle("active", i === safeIdx));
  if (safeIdx === 0) renderHealthTiles();
  else if (safeIdx === 1) renderOffroad();
  else if (safeIdx === 2) renderChassis();
  else if (safeIdx === 3) renderDiagnostics();
  else if (safeIdx === 4 && typeof renderDevTab === "function") renderDevTab();
}

let swipeStartX = null, swipeStartY = null, swipePointerId = null;
document.getElementById("screen").addEventListener("pointerdown", e => {
  if (document.querySelector(".modal-backdrop.open") || swipePointerId !== null) return;
  swipePointerId = e.pointerId;
  swipeStartX = e.clientX;
  swipeStartY = e.clientY;
});
document.getElementById("screen").addEventListener("pointercancel", e => {
  if (e.pointerId === swipePointerId) {
    swipePointerId = null; swipeStartX = null; swipeStartY = null;
  }
});
document.getElementById("screen").addEventListener("pointerup", e => {
  if (e.pointerId !== swipePointerId || swipeStartX === null || document.querySelector(".modal-backdrop.open")) {
    if (e.pointerId === swipePointerId) { swipePointerId = null; swipeStartX = null; swipeStartY = null; }
    return;
  }
  const dx = e.clientX - swipeStartX;
  const dy = e.clientY - swipeStartY;
  swipePointerId = null;
  swipeStartX = null;
  swipeStartY = null;
  if (Math.abs(dx) > 90 && Math.abs(dx) > Math.abs(dy)) {
    const count = getPageCount();
    const next = (state.page + (dx < 0 ? 1 : -1) + count) % count;
    showPage(next);
  }
});

/* ================= PAGE 1: ENGINE HEALTH (ON ROAD) & SLOT PICKER ================= */
function areSlotsDirty() {
  for (let i = 0; i < 6; i++) {
    if (state.slots[i] !== state.savedSlots[i]) return true;
  }
  return false;
}

let slotsFlashTimer = null;
let threshFlashTimer = null;

function updateLayoutSaveBar() {
  const dirty = areSlotsDirty();
  const grp = document.getElementById("layoutSaveGroup");
  const obd = document.getElementById("obdStatusBadge");
  const dayBtn = document.getElementById("nightToggleBtn");
  const saveBtn = document.getElementById("btnSaveLayout");
  const revBtn = document.getElementById("btnRevertLayout");

  if (dirty || state.slotsSavedFlash) {
    grp.classList.add("visible");
    obd.style.display = "none";
    dayBtn.style.display = "none";
    if (state.slotsSavedFlash) {
      saveBtn.textContent = "SAVED ✓";
      saveBtn.disabled = true;
      saveBtn.style.opacity = "0.9";
      revBtn.style.display = "none";
    } else {
      saveBtn.textContent = "SAVE DEFAULT";
      saveBtn.disabled = false;
      saveBtn.style.opacity = "";
      revBtn.style.display = "";
    }
  } else {
    grp.classList.remove("visible");
    saveBtn.disabled = false;
    saveBtn.style.opacity = "";
    obd.style.display = "";
    dayBtn.style.display = "";
  }
}

function saveSlotsAsDefault() {
  clearTimeout(slotsFlashTimer);
  state.savedSlots = [...state.slots];
  safeStorageSet("l663_slots_v1", JSON.stringify(state.savedSlots));
  state.slotsSavedFlash = true;
  renderAll();
  slotsFlashTimer = setTimeout(() => { state.slotsSavedFlash = false; updateLayoutSaveBar(); }, 1400);
}

function revertSlots() {
  clearTimeout(slotsFlashTimer);
  state.slots = [...state.savedSlots];
  state.slotsSavedFlash = false;
  renderAll();
}

function resetFactorySlots() {
  clearTimeout(slotsFlashTimer);
  state.slots = [...FACTORY_SLOTS];
  state.savedSlots = [...FACTORY_SLOTS];
  safeStorageSet("l663_slots_v1", JSON.stringify(state.savedSlots));
  closePicker();
  state.slotsSavedFlash = true;
  renderAll();
  slotsFlashTimer = setTimeout(() => { state.slotsSavedFlash = false; updateLayoutSaveBar(); }, 1400);
}

let _healthStructureKey = "";
function computeHealthStructureKey() {
  const t = state.thresholds;
  return `${state.displayKey}|${state.gaugeLayout}|${state.slots.join(",")}|${state.savedSlots.join(",")}|${t.coolant}|${t.oil}|${t.trans}|${t.voltLow}`;
}

function renderHealthTiles() {
  const disp = DISPLAYS[state.displayKey];
  const grid = document.getElementById("healthGrid");
  const is6 = (disp.layout === "grid2x2" && state.gaugeLayout.startsWith("grid3x2"));
  const activeSlots = is6 ? state.slots.slice(0, 6) : state.slots.slice(0, 4);
  _healthStructureKey = computeHealthStructureKey();

  grid.innerHTML = activeSlots.map((key, idx) => {
    const m = METRICS[key];
    const valid = isMetricValid(key);
    const val = state.values[key];
    const st = evalMetricState(key, val);
    const isSlotDirty = state.slots[idx] !== state.savedSlots[idx];
    const badgeHtml = st === "alert"
      ? `<div class="status-pill" id="tileBadge_${idx}">&#9888; ALERT</div>`
      : st === "caution"
      ? `<div class="status-pill" id="tileBadge_${idx}">&#9650; CAUTION</div>`
      : `<span id="tileBadge_${idx}"></span>`;

    if (disp.layout === "grid2x2" && state.gaugeLayout === "grid2x2") {
      return `
          <div class="gauge-tile state-${st}${isSlotDirty ? " slot-dirty" : ""}" id="tile_${idx}" data-key="${key}" onclick="openPicker(${idx})" title="Tap to swap gauge">
            <div class="tile-left-dial">
              ${buildAnalogDialSvg(key, val, st, false, idx)}
            </div>
            <div class="tile-right-info">
              <div class="tile-top"><div class="tile-title">${m.name}</div></div>
              <div style="text-align:center;">
                <div class="big-side-val" id="sideVal_${idx}">${valid ? val.toFixed(m.decimals) : "--"}</div>
                <div class="big-side-unit">${m.unit}</div>
              </div>
              <div class="tile-status-row">
                ${badgeHtml}
                <div class="tile-src">${m.src}</div>
              </div>
            </div>
          </div>`;
    } else {
      const showDigits = is6 ? (state.gaugeLayout === "grid3x2_dig") : true;
      return `
          <div class="gauge-tile state-${st}${isSlotDirty ? " slot-dirty" : ""}" id="tile_${idx}" data-key="${key}" onclick="openPicker(${idx})" title="Tap to swap gauge">
            <div class="tile-top">
              <div class="tile-title">${m.name}</div>
            </div>
            <div class="dial-wrap">
              ${buildAnalogDialSvg(key, val, st, showDigits, idx)}
            </div>
            <div class="tile-status-row">
              ${badgeHtml}
              <div class="tile-src">${m.src}</div>
            </div>
          </div>`;
    }
  }).join("");
  updateLayoutSaveBar();
}

function updateHealthTilesInPlace() {
  if (_healthStructureKey !== computeHealthStructureKey() || !document.getElementById("tile_0")) {
    renderHealthTiles();
    return;
  }
  const disp = DISPLAYS[state.displayKey];
  const is6 = (disp.layout === "grid2x2" && state.gaugeLayout.startsWith("grid3x2"));
  const showDigits = (disp.layout === "grid2x2" && state.gaugeLayout === "grid2x2") ? false : (is6 ? (state.gaugeLayout === "grid3x2_dig") : true);
  const activeSlots = is6 ? state.slots.slice(0, 6) : state.slots.slice(0, 4);
  const cx = 162, cy = 162;

  activeSlots.forEach((key, idx) => {
    const m = METRICS[key];
    const valid = isMetricValid(key);
    const val = state.values[key];
    const st = evalMetricState(key, val);
    const isSlotDirty = state.slots[idx] !== state.savedSlots[idx];

    const tile = document.getElementById(`tile_${idx}`);
    if (tile) {
      const cls = `gauge-tile state-${st}${isSlotDirty ? " slot-dirty" : ""}`;
      if (tile.className !== cls) tile.className = cls;
    }

    const badge = document.getElementById(`tileBadge_${idx}`);
    if (badge) {
      if (st === "alert") {
        badge.className = "status-pill";
        badge.textContent = "\u26A0 ALERT";
      } else if (st === "caution") {
        badge.className = "status-pill";
        badge.textContent = "\u25B2 CAUTION";
      } else {
        badge.className = "";
        badge.textContent = "";
      }
    }

    const sideVal = document.getElementById(`sideVal_${idx}`);
    if (sideVal) sideVal.textContent = valid ? val.toFixed(m.decimals) : "--";

    const ptr = document.getElementById(`ptr_${idx}`);
    const ptrGlow = document.getElementById(`ptrGlow_${idx}`);
    const ptrPoly = document.getElementById(`ptrPoly_${idx}`);
    const cVal = document.getElementById(`centerVal_${idx}`);
    const cUnit = document.getElementById(`centerUnit_${idx}`);

    if (m.isCompassDial) {
      if (ptr) {
        ptr.setAttribute("transform", `rotate(${valid ? val.toFixed(1) : "0.0"} ${cx} ${cy})`);
        ptr.setAttribute("opacity", valid ? "1" : "0.35");
      }
      if (ptrGlow) ptrGlow.setAttribute("opacity", valid ? "0.18" : "0");
      if (cVal && cUnit) {
        if (!valid) {
          cVal.setAttribute("y", String(cy + 6));
          cVal.setAttribute("fill", "var(--muted)");
          cVal.setAttribute("font-size", "34");
          cVal.textContent = "--";
          cUnit.setAttribute("y", String(cy + 32));
          cUnit.setAttribute("fill", "var(--muted)");
          cUnit.textContent = m.unit;
        } else if (showDigits) {
          cVal.setAttribute("y", String(cy + 14));
          cVal.setAttribute("fill", "var(--text)");
          cVal.setAttribute("font-size", "48");
          cVal.textContent = `${String(normDeg(val)).padStart(3, "0")}°`;
          cUnit.setAttribute("y", String(cy + 38));
          cUnit.setAttribute("fill", "var(--accent)");
          cUnit.textContent = headingToCardinal(val);
        } else {
          cVal.setAttribute("y", String(cy + 8));
          cVal.setAttribute("fill", "var(--muted)");
          cVal.setAttribute("font-size", "22");
          cVal.textContent = headingToCardinal(val);
          cUnit.textContent = "";
        }
      }
    } else {
      const isCold = (valid && m.coldMax !== undefined && val <= m.coldMax);
      const angle = valid ? valToAngle(val, m.min, m.max, m.midVal) : -135;
      const solidPtrCol = st === "alert" ? "var(--red)" : isCold ? "var(--cold)" : "#ffffff";
      if (ptr) {
        ptr.setAttribute("transform", `rotate(${angle.toFixed(2)} ${cx} ${cy})`);
        ptr.setAttribute("opacity", valid ? "1" : "0.35");
      }
      if (ptrGlow) {
        ptrGlow.setAttribute("stroke", solidPtrCol);
        ptrGlow.setAttribute("opacity", (!valid || st === "caution") ? "0" : (st === "alert" ? "0.30" : "0.18"));
      }
      if (ptrPoly) {
        if (!valid) {
          ptrPoly.setAttribute("fill", "#ffffff");
          ptrPoly.removeAttribute("stroke");
          ptrPoly.removeAttribute("stroke-width");
        } else if (st === "caution") {
          ptrPoly.setAttribute("fill", "var(--bg)");
          ptrPoly.setAttribute("stroke", "var(--red)");
          ptrPoly.setAttribute("stroke-width", "2.0");
        } else {
          ptrPoly.setAttribute("fill", solidPtrCol);
          ptrPoly.removeAttribute("stroke");
          ptrPoly.removeAttribute("stroke-width");
        }
      }
      if (cVal && cUnit) {
        const valCol = (st === "alert" || st === "caution") ? "var(--red)" : isCold ? "var(--cold)" : "var(--text)";
        if (!valid) {
          cVal.setAttribute("y", String(cy + 6));
          cVal.setAttribute("fill", "var(--muted)");
          cVal.setAttribute("font-size", "34");
          cVal.textContent = "--";
          cUnit.setAttribute("y", String(cy + 32));
          cUnit.textContent = m.unit;
        } else if (showDigits) {
          cVal.setAttribute("y", String(cy + 14));
          cVal.setAttribute("fill", valCol);
          cVal.setAttribute("font-size", "52");
          cVal.textContent = val.toFixed(m.decimals);
          cUnit.setAttribute("y", String(cy + 38));
          cUnit.textContent = m.unit;
        } else {
          cVal.setAttribute("y", String(cy + 9));
          cVal.setAttribute("fill", "var(--muted)");
          cVal.setAttribute("font-size", "24");
          cVal.textContent = m.unit;
          cUnit.textContent = "";
        }
      }
    }
  });
}

function openPicker(slotIdx) {
  state.pickerSlot = slotIdx;
  document.getElementById("pickerHeading").textContent = `SELECT GAUGE FOR SLOT ${slotIdx + 1}`;
  const differsFactory = FACTORY_SLOTS.some((k, i) => state.savedSlots[i] !== k || state.slots[i] !== k);
  document.getElementById("btnResetFactorySlots").style.display = differsFactory ? "" : "none";
  document.getElementById("pickerGrid").innerHTML = Object.entries(METRICS).map(([k, m]) => `
      <button class="picker-item ${state.slots[slotIdx] === k ? "selected" : ""}" onclick="assignSlot('${k}')">
        <strong>${m.name}</strong>
        <span>${m.src} &bull; ${m.unit}</span>
      </button>`).join("");
  document.getElementById("pickerModal").classList.add("open");
}

function assignSlot(metricKey) {
  if (state.pickerSlot !== null) {
    clearTimeout(slotsFlashTimer);
    state.slots[state.pickerSlot] = metricKey;
    state.slotsSavedFlash = false;
  }
  closePicker();
  renderAll();
}

function closePicker() {
  document.getElementById("pickerModal").classList.remove("open");
}

/* ================= PAGE 2: OFF ROAD / TRAIL ================= */
let _lastHorizonThreshKey = "";
let _stressGridBuilt = false;

function renderOffroad() {
  const imuOk = !IS_ANDROID_LIVE || state.imuValid;
  const rawPitch = state.pitchRaw - state.pitchZero;
  const rawRoll = state.rollRaw - state.rollZero;
  const pitch = imuOk ? Math.max(-45, Math.min(45, rawPitch)) : 0;
  const roll = imuOk ? Math.max(-45, Math.min(45, rawRoll)) : 0;
  const pState = imuOk ? evalAngleState(Math.abs(pitch), state.thresholds.pitch) : "ok";
  const rState = imuOk ? evalAngleState(Math.abs(roll), state.thresholds.roll) : "ok";
  const worst = (pState === "alert" || rState === "alert") ? "alert" :
                (pState === "caution" || rState === "caution") ? "caution" : "ok";

  document.getElementById("horizonPanel").className = `horizon-panel state-${worst}`;
  document.getElementById("pitchBox").className = `angle-box state-${pState}`;
  document.getElementById("rollBox").className = `angle-box state-${rState}`;
  const hSvg = document.getElementById("horizonSvg");
  if (hSvg) hSvg.style.opacity = imuOk ? "1" : "0.45";

  const pxPerDeg = 3.5;
  document.getElementById("horizonGroup").setAttribute(
    "transform", `rotate(${-roll} 230 230) translate(0 ${pitch * pxPerDeg})`
  );
  document.getElementById("rollPointerGroup").setAttribute(
    "transform", `rotate(${Math.max(-45, Math.min(45, roll))} 230 230)`
  );
  const tri = document.getElementById("rollPointerTri");
  const glow = document.getElementById("rollPointerGlow");
  if (!imuOk) {
    tri.setAttribute("fill", "#ffffff");
    tri.removeAttribute("stroke");
    tri.removeAttribute("stroke-width");
    glow.setAttribute("opacity", "0");
  } else if (rState === "caution") {
    tri.setAttribute("fill", "var(--bg)");
    tri.setAttribute("stroke", "var(--red)");
    tri.setAttribute("stroke-width", "2.0");
    glow.setAttribute("opacity", "0");
  } else {
    const col = rState === "alert" ? "var(--red)" : "#ffffff";
    tri.setAttribute("fill", col);
    tri.removeAttribute("stroke");
    tri.removeAttribute("stroke-width");
    glow.setAttribute("stroke", col);
    glow.setAttribute("opacity", rState === "alert" ? "0.30" : "0.18");
  }
  const threshKey = `${state.thresholds.pitch}|${state.thresholds.roll}`;
  if (_lastHorizonThreshKey !== threshKey) {
    _lastHorizonThreshKey = threshKey;
    renderPitchLadder();
    renderRollZones();
  }
  document.getElementById("horizonBorder").setAttribute(
    "stroke", (worst === "alert" || worst === "caution") ? "var(--red)" : "url(#horizonRimGrad)"
  );

  const zeroBtn = document.getElementById("zeroBtn");
  if (zeroBtn) zeroBtn.disabled = !imuOk;
  if (!imuOk) {
    document.getElementById("pitchVal").textContent = "--";
    document.getElementById("pitchDir").textContent = "NO IMU";
    document.getElementById("rollVal").textContent = "--";
    document.getElementById("rollDir").textContent = "NO IMU";
    document.getElementById("compassCard").textContent = "";
    document.getElementById("compassDeg").textContent = "---°";
    const cSub = document.getElementById("compassSub");
    if (cSub) cSub.textContent = "NO IMU";
  } else {
    document.getElementById("pitchVal").textContent = `${Math.abs(pitch).toFixed(0)}°`;
    document.getElementById("pitchDir").textContent = pitch > 0.5 ? "NOSE UP" : pitch < -0.5 ? "NOSE DOWN" : "LEVEL";
    document.getElementById("rollVal").textContent = `${Math.abs(roll).toFixed(0)}°`;
    document.getElementById("rollDir").textContent = roll > 0.5 ? "RIGHT" : roll < -0.5 ? "LEFT" : "LEVEL";
    document.getElementById("compassCard").textContent = headingToCardinal(state.heading);
    document.getElementById("compassDeg").textContent = `${String(normDeg(state.heading)).padStart(3, "0")}°`;
    const cSub = document.getElementById("compassSub");
    if (cSub) cSub.textContent = "MAGNETIC";
  }
  if (document.getElementById("levelCalModal").classList.contains("open")) {
    updateLevelCalModalUi();
  }
  const tickW = 46;
  const pxPerDegCompass = tickW / 15;
  const wrapPx = 24 * tickW;
  const tapeWrapWidth = document.getElementById("compassTapeWrap").clientWidth || 480;
  const tapeHdg = imuOk ? state.heading : 0;
  const offset = (tapeWrapWidth / 2) - (wrapPx + tapeHdg * pxPerDegCompass + tickW / 2);
  document.getElementById("compassTape").style.transform = `translateX(${offset}px)`;

  // GPS Heading (stacked under Compass) + Elevation + Bottom Coordinates Bar
  const gpsFixDot = document.getElementById("gpsFixDot");
  const gpsFixText = document.getElementById("gpsFixText");
  if (IS_ANDROID_LIVE && !state.gpsFixValid) {
    document.getElementById("gpsHeadingVal").innerHTML = `<span style="font-size:26px;color:var(--muted);">NO FIX</span>`;
    document.getElementById("gpsHeadingSub").textContent = "SEARCHING FOR SATELLITES";
    document.getElementById("elevVal").textContent = "---";
    document.getElementById("gpsCoordsText").textContent = "NO GPS FIX";
    document.getElementById("gpsFooterSpeed").textContent = "-- MPH";
    if (gpsFixDot) { gpsFixDot.style.background = "var(--amber)"; gpsFixDot.style.boxShadow = "none"; }
    if (gpsFixText) gpsFixText.textContent = `GPS SEARCHING (${state.gpsSatellites} SAT)`;
  } else {
    if (state.speed < 3) {
      document.getElementById("gpsHeadingVal").innerHTML = `<span style="font-size:26px;color:var(--muted);">STOPPED</span>`;
      document.getElementById("gpsHeadingSub").textContent = "MOVE >3 MPH FOR GPS COURSE";
    } else {
      document.getElementById("gpsHeadingVal").innerHTML = `<span>${headingToCardinal(state.gpsHeading)}</span><b>${String(normDeg(state.gpsHeading)).padStart(3, "0")}&deg;</b>`;
      document.getElementById("gpsHeadingSub").textContent = "GPS COURSE";
    }
    document.getElementById("elevVal").textContent = Math.round(state.elevFt).toLocaleString();
    const latStr = `${Math.abs(state.lat).toFixed(4)}° ${state.lat >= 0 ? "N" : "S"}`;
    const lonStr = `${Math.abs(state.lon).toFixed(4)}° ${state.lon >= 0 ? "E" : "W"}`;
    document.getElementById("gpsCoordsText").textContent = `${latStr},   ${lonStr}`;
    document.getElementById("gpsFooterSpeed").textContent = `${Math.round(state.speed)} MPH`;
    if (gpsFixDot) { gpsFixDot.style.background = ""; gpsFixDot.style.boxShadow = ""; }
    if (gpsFixText) gpsFixText.textContent = `GPS 3D FIX (${state.gpsSatellites} SAT)`;
  }

  const stressKeys = ["coolant", "trans", "oil", "volt"];
  if (!_stressGridBuilt) {
    document.getElementById("stressGrid").innerHTML = stressKeys.map(k => {
      const m = METRICS[k];
      return `
          <div class="mini-tile state-ok" id="stressTile_${k}">
            <div class="mini-label">${m.short}</div>
            <div class="mini-val"><span id="stressVal_${k}">--</span><span style="font-size:21px;color:var(--muted);margin-left:4px">${m.unit}</span></div>
          </div>`;
    }).join("");
    _stressGridBuilt = true;
  }
  stressKeys.forEach(k => {
    const m = METRICS[k];
    const valid = isMetricValid(k);
    const v = state.values[k];
    const st = evalMetricState(k, v);
    const tile = document.getElementById(`stressTile_${k}`);
    const valEl = document.getElementById(`stressVal_${k}`);
    if (tile) tile.className = `mini-tile state-${st}`;
    if (valEl) {
      valEl.textContent = valid ? v.toFixed(m.decimals) : "--";
      valEl.style.color = valid ? "" : "var(--muted)";
    }
  });
}

/* ================= PAGE 3: CHASSIS (TPMS, AIR SUSP, DRIVETRAIN, 48V) ================= */
function renderChassis() {
  const ch = state.chassis;
  const mh = state.mhevHealth;
  for (let i = 0; i < 4; i++) {
    const psiOk = Boolean(ch.tirePsiValid[i]) && Number.isFinite(ch.tirePsi[i]);
    const st = evalTirePsi(ch.tirePsi[i], psiOk);
    const card = document.getElementById(`chCorner_${i}`);
    if (card) card.className = `corner-card state-${st}`;
    const whl = document.getElementById(`chWhl_${i}`);
    if (whl) whl.className = `chassis-whl-bar state-${st}`;
    const psiEl = document.getElementById(`chPsi_${i}`);
    if (psiEl) {
      psiEl.textContent = psiOk ? `${ch.tirePsi[i].toFixed(1)} PSI` : "-- PSI";
      psiEl.style.color = psiOk ? "" : "var(--muted)";
    }
    const tmpEl = document.getElementById(`chTmp_${i}`);
    if (tmpEl) {
      const ok = Boolean(ch.tireTempValid[i]) && Number.isFinite(ch.tireTempF[i]);
      tmpEl.textContent = ok ? `${Math.round(ch.tireTempF[i])}°F` : "--";
      tmpEl.style.color = ok ? "" : "var(--muted)";
    }
    const airEl = document.getElementById(`chAir_${i}`);
    if (airEl) {
      const ok = Boolean(ch.airSpringValid[i]) && Number.isFinite(ch.airSpringPsi[i]);
      airEl.textContent = ok ? `${ch.airSpringPsi[i].toFixed(1)} PSI` : "-- PSI";
      airEl.style.color = ok ? "" : "var(--muted)";
    }
    const spdEl = document.getElementById(`chSpd_${i}`);
    if (spdEl) {
      const ok = Boolean(ch.wheelSpeedValid) && Number.isFinite(ch.wheelSpeedMph[i]);
      spdEl.textContent = ok ? `${Math.round(ch.wheelSpeedMph[i])} MPH` : "-- MPH";
      spdEl.style.color = ok ? "var(--text)" : "var(--muted)";
    }
  }

  const hEl = document.getElementById("chHeightVal");
  if (hEl) {
    hEl.textContent = formatSuspHeight(ch.suspHeightRaw, ch.suspHeightValid);
    hEl.style.color = ch.suspHeightValid ? "" : "var(--muted)";
  }
  const hLvl = suspHeightLevel(ch.suspHeightRaw, ch.suspHeightValid);
  for (let b = 0; b < 3; b++) {
    const bar = document.getElementById(`chHBar_${b}`);
    if (bar) bar.classList.toggle("on", hLvl >= 0 && b <= hLvl);
  }

  const tEl = document.getElementById("chTerrainVal");
  if (tEl) {
    tEl.textContent = formatTerrainMode(ch.terrainModeRaw, ch.terrainModeValid);
    tEl.style.color = ch.terrainModeValid ? "" : "var(--muted)";
  }

  const gEl = document.getElementById("chGearVal");
  if (gEl) {
    gEl.textContent = formatGear(ch.gearRaw, ch.gearValid);
    gEl.style.color = ch.gearValid ? "" : "var(--muted)";
  }
  const tcEl = document.getElementById("chTcaseVal");
  if (tcEl) {
    tcEl.textContent = ch.tcaseValid ? (ch.tcaseHighRange ? "4-HI" : "4-LO") : "--";
    tcEl.style.color = !ch.tcaseValid ? "var(--muted)" : ch.tcaseHighRange ? "var(--accent)" : "var(--amber)";
  }
  const tqEl = document.getElementById("chTorqueVal");
  if (tqEl) {
    tqEl.textContent = ch.engineTorqueValid ? `${Math.round(ch.engineTorqueLbFt)} LB-FT` : "-- LB-FT";
    tqEl.style.color = ch.engineTorqueValid ? "" : "var(--muted)";
  }

  const mhSt = evalMhevHealth(mh);
  const anyMh = isMetricValid("mhev") || mh.packVValid || mh.cellsValid || mh.tempValid;
  const mhCard = document.getElementById("chMhevCard");
  if (mhCard) mhCard.className = `chassis-card state-${mhSt}`;
  const mhBadge = document.getElementById("chMhevBadge");
  if (mhBadge) {
    if (!anyMh) { mhBadge.className = "mhev-badge"; mhBadge.textContent = "NO DATA"; }
    else if (mhSt === "alert") { mhBadge.className = "mhev-badge alert"; mhBadge.textContent = "ALERT"; }
    else if (mhSt === "caution") { mhBadge.className = "mhev-badge caution"; mhBadge.textContent = "WATCH"; }
    else { mhBadge.className = "mhev-badge ok"; mhBadge.textContent = "HEALTHY"; }
  }
  const socEl = document.getElementById("chMhevSoc");
  if (socEl) {
    const ok = isMetricValid("mhev");
    socEl.textContent = ok ? `${Math.round(state.values.mhev)}%` : "--";
    socEl.style.color = ok ? "" : "var(--muted)";
  }
  const vEl = document.getElementById("chMhevVolt");
  if (vEl) {
    vEl.textContent = mh.packVValid ? `${mh.packV.toFixed(2)} V` : "-- V";
    vEl.style.color = mh.packVValid ? "" : "var(--muted)";
  }
  const dEl = document.getElementById("chMhevDelta");
  const cEl = document.getElementById("chMhevCells");
  if (dEl && cEl) {
    if (mh.cellsValid && mh.cellMaxMv >= mh.cellMinMv) {
      const dmv = mh.cellMaxMv - mh.cellMinMv;
      dEl.textContent = `Δ${dmv} mV`;
      dEl.style.color = dmv >= 100 ? "var(--red)" : dmv >= 50 ? "var(--amber)" : "var(--accent)";
      cEl.textContent = `${mh.cellMinMv}–${mh.cellMaxMv} mV`;
    } else {
      dEl.textContent = "-- mV";
      dEl.style.color = "var(--muted)";
      cEl.textContent = "--";
    }
  }
  const mtEl = document.getElementById("chMhevTemp");
  if (mtEl) {
    mtEl.textContent = mh.tempValid ? `${Math.round(mh.tempMinF)}–${Math.round(mh.tempMaxF)}°F` : "--°F";
    mtEl.style.color = mh.tempValid ? "" : "var(--muted)";
  }
}

/* ================= PAGE 4: DIAGNOSTICS & SETTINGS ================= */
function renderDiagnostics() {
  const list = document.getElementById("dtcList");
  if (state.dtcScanInProgress) {
    list.innerHTML = `<div class="dtc-ok" style="color:var(--muted)">SCANNING ECU VIA OBD-II...</div>`;
  } else if (state.dtcNotice) {
    list.innerHTML = `<div class="dtc-ok" style="color:var(--amber)">${escapeHtml(state.dtcNotice)}</div>`;
  } else if (state.dtcs.length === 0) {
    list.innerHTML = `<div class="dtc-ok">NO ACTIVE FAULT CODES<br><span style="font-size:13px;color:var(--muted)">OBD-II Mode 03 Clean</span></div>`;
  } else {
    list.innerHTML = state.dtcs.map(d => `<div class="dtc-item"><strong>${escapeHtml(d.code)}</strong><span>${escapeHtml(d.desc)}</span></div>`).join("");
  }

  const items = [
    { key: "coolant", label: "Coolant Alert", step: 5, unit: "°F" },
    { key: "oil",     label: "Oil Temp Alert", step: 5, unit: "°F" },
    { key: "trans",   label: "Trans Temp Alert", step: 5, unit: "°F" },
    { key: "voltLow", label: "Low 12V Alert", step: 0.1, unit: "V" },
    { key: "roll",    label: "Roll Angle Alert", step: 1, unit: "°" },
    { key: "pitch",   label: "Pitch Angle Alert", step: 1, unit: "°" }
  ];
  let anyDirty = false;
  let differsFromFactory = false;
  document.getElementById("threshList").innerHTML = items.map(it => {
    const dirty = state.thresholds[it.key] !== state.savedThresholds[it.key];
    if (dirty) anyDirty = true;
    if (state.savedThresholds[it.key] !== FACTORY_THRESHOLDS[it.key]) differsFromFactory = true;
    return `
      <div class="thresh-row ${dirty ? "dirty" : ""}">
        <span class="thresh-name">${it.label}${dirty ? " *" : ""}</span>
        <div class="thresh-ctrl">
          <button class="step-btn" onclick="stepThresh('${it.key}', ${-it.step})">&minus;</button>
          <span class="thresh-val">${it.step < 1 ? state.thresholds[it.key].toFixed(1) : state.thresholds[it.key]}${it.unit}</span>
          <button class="step-btn" onclick="stepThresh('${it.key}', ${it.step})">+</button>
        </div>
      </div>`;
  }).join("");

  const actions = document.getElementById("threshActions");
  if (anyDirty) {
    actions.innerHTML = `
        <button class="touch-btn primary" onclick="saveThresholdsAsDefault()">MAKE DEFAULT</button>
        <button class="touch-btn" onclick="revertThresholds()">REVERT</button>`;
  } else if (state.savedFlashMsg) {
    actions.innerHTML = `<button class="touch-btn primary" disabled style="opacity:0.9;">SAVED AS DEFAULT &#10003;</button>`;
  } else if (differsFromFactory) {
    actions.innerHTML = `<button class="touch-btn" onclick="resetFactoryThresholds()">RESTORE FACTORY DEFAULTS</button>`;
  } else {
    actions.innerHTML = "";
  }

  updateDiagnosticsLiveStatus();
}

function updateDiagnosticsLiveStatus() {
  document.getElementById("autoDimStatus").textContent = state.autoDim ? "ON" : "OFF";
  document.getElementById("clockFmtStatus").textContent = state.clock24 ? "24-Hour" : "12-Hour";
  const gpsDiag = document.getElementById("gpsDiagStatus");
  if (gpsDiag) {
    if (IS_ANDROID_LIVE && !state.gpsFixValid) {
      gpsDiag.textContent = `Searching • ${state.gpsSatellites} Sat`;
      gpsDiag.style.color = "var(--amber)";
    } else {
      gpsDiag.textContent = `3D Fix • ${state.gpsSatellites} Sat`;
      gpsDiag.style.color = "var(--accent)";
    }
  }
  document.getElementById("compCalStatus").textContent = state.compCalLevel >= 3 ? "Calibrated (3/3)" : `In Progress (${state.compCalLevel}/3)`;
  const mhDiag = document.getElementById("mhevHealthDiagStatus");
  if (mhDiag) {
    const mh = state.mhevHealth;
    if (mh.packVValid) {
      const mhSt = evalMhevHealth(mh);
      if (mh.cellsValid && mh.cellMaxMv >= mh.cellMinMv) {
        const dmv = mh.cellMaxMv - mh.cellMinMv;
        const tStr = mh.tempValid ? ` • ${Math.round(mh.tempMaxF)}°F` : "";
        mhDiag.textContent = `${mh.packV.toFixed(1)}V • Δ${dmv}mV${tStr}`;
      } else {
        mhDiag.textContent = `${mh.packV.toFixed(1)}V`;
      }
      mhDiag.style.color = mhSt === "alert" ? "var(--red)" : mhSt === "caution" ? "var(--amber)" : "var(--accent)";
    } else {
      mhDiag.textContent = "--";
      mhDiag.style.color = "var(--muted)";
    }
  }
  const otaEl = document.getElementById("otaStatus");
  otaEl.textContent = IS_ANDROID_LIVE ? (state.obdInfoLine || "Android App Mode") : (state.otaEnabled ? "ON — 192.168.4.1" : "OFF");
  otaEl.style.color = IS_ANDROID_LIVE ? (state.obdConnected ? "var(--accent)" : "var(--amber)") : (state.otaEnabled ? "var(--amber)" : "var(--muted)");
  const verEl = document.getElementById("appVersionStatus");
  if (verEl) verEl.textContent = `v${APP_VERSION}`;

  // Sync selected / unselected visual state on toggle buttons
  document.getElementById("btnAutoDim").classList.toggle("selected", state.autoDim);
  document.getElementById("btnClock24").classList.toggle("selected", state.clock24);
  document.getElementById("btnOta").classList.toggle("ota-on", !IS_ANDROID_LIVE && state.otaEnabled);
  const repairBtn = document.getElementById("btnRepairBle");
  if (repairBtn) {
    repairBtn.textContent = state.bleRepairFlash ? "SCANNING..." : "RE-PAIR BLE";
    repairBtn.style.borderColor = state.bleRepairFlash ? "var(--amber)" : "";
    repairBtn.style.color = state.bleRepairFlash ? "var(--amber)" : "";
  }
}

let zeroBtnTimer = null, scanDtcTimer = null, repairBleTimer = null;

function stepThresh(key, delta) {
  clearTimeout(threshFlashTimer);
  state.savedFlashMsg = false;
  const b = THRESH_BOUNDS[key];
  const next = Math.round((state.thresholds[key] + delta) * 10) / 10;
  state.thresholds[key] = b ? Math.max(b.min, Math.min(b.max, next)) : next;
  renderAll();
}
function saveThresholdsAsDefault() {
  clearTimeout(threshFlashTimer);
  state.savedThresholds = { ...state.thresholds };
  safeStorageSet("l663_thresholds_v3", JSON.stringify(state.savedThresholds));
  state.savedFlashMsg = true;
  renderAll();
  threshFlashTimer = setTimeout(() => { state.savedFlashMsg = false; renderDiagnostics(); }, 1600);
}
function revertThresholds() {
  clearTimeout(threshFlashTimer);
  state.thresholds = { ...state.savedThresholds };
  renderAll();
}
function resetFactoryThresholds() {
  clearTimeout(threshFlashTimer);
  state.thresholds = { ...FACTORY_THRESHOLDS };
  state.savedThresholds = { ...FACTORY_THRESHOLDS };
  safeStorageSet("l663_thresholds_v3", JSON.stringify(state.savedThresholds));
  state.savedFlashMsg = true;
  renderAll();
  threshFlashTimer = setTimeout(() => { state.savedFlashMsg = false; renderDiagnostics(); }, 1600);
}

/* ================= HEADER CLOCK & DAY/NIGHT LIGHTING ================= */
function updateHeaderClock() {
  const now = new Date();
  let h = now.getHours();
  const m = String(now.getMinutes()).padStart(2, "0");
  if (state.clock24) {
    document.getElementById("headerClock").textContent = `${String(h).padStart(2, "0")}:${m}`;
  } else {
    const ampm = h >= 12 ? "PM" : "AM";
    h = h % 12 || 12;
    document.getElementById("headerClock").textContent = `${h}:${m} ${ampm}`;
  }
}

let _lastSentAndroidBright = null;
function applyLighting() {
  const screen = document.getElementById("screen");
  const disp = DISPLAYS[state.displayKey];
  const isNight = state.autoDim ? (state.lux < 80 || state.nightManual) : state.nightManual;
  const is6 = (disp.layout === "grid2x2" && state.gaugeLayout.startsWith("grid3x2"));
  screen.className = `screen ${disp.modeClass}${is6 ? " layout-grid3x2" : ""}${isNight ? " night-trail" : ""}`;
  if (IS_ANDROID_LIVE) {
    // Avoid double-dimming & full-screen GPU filter overhead on Pixel OLED; drive hardware brightness directly
    screen.style.setProperty("--brightness", "1");
    const hwBright = state.autoDim
      ? (0.15 + 0.85 * Math.min(1, state.lux / 400))
      : (isNight ? 0.25 : -1.0);
    if (window.DefenderAndroid && typeof window.DefenderAndroid.setScreenBrightness === "function") {
      if (_lastSentAndroidBright === null || Math.abs(hwBright - _lastSentAndroidBright) > 0.02) {
        _lastSentAndroidBright = hwBright;
        try { window.DefenderAndroid.setScreenBrightness(hwBright); } catch (_) {}
      }
    }
  } else {
    const bright = state.autoDim ? (0.45 + 0.55 * Math.min(1, state.lux / 400)) : (isNight ? 0.55 : 1.0);
    screen.style.setProperty("--brightness", bright.toFixed(2));
  }
  document.getElementById("nightToggleBtn").textContent = `${isNight ? "NIGHT" : "DAY"}${state.autoDim ? " • A" : ""}`;
  updateHeaderClock();
}

function toggleClock24() {
  state.clock24 = !state.clock24;
  safeStorageSet("l663_clock24", String(state.clock24));
  renderAll();
}
function toggleNightManual() {
  const currentlyNight = state.autoDim ? (state.lux < 80 || state.nightManual) : state.nightManual;
  if (currentlyNight) {
    state.nightManual = false;
    if (state.autoDim && state.lux < 80) state.autoDim = false;
  } else {
    state.nightManual = true;
  }
  renderAll();
}
function toggleAutoDim() {
  state.autoDim = !state.autoDim;
  safeStorageSet("l663_autodim_v2", String(state.autoDim));
  renderAll();
}

/* ================= CALIBRATION, OTA, BLE & DTC MODALS ================= */
function openCompassCal() {
  if (!IS_ANDROID_LIVE) {
    state.compCalLevel = 1;
    document.getElementById("calQualityText").textContent = "MAGNETOMETER ACCURACY: 1 / 3 (TURN 360°)";
  } else {
    document.getElementById("calQualityText").textContent =
      `MAGNETOMETER ACCURACY: ${state.compCalLevel} / 3 ${state.compCalLevel >= 3 ? "(CALIBRATED)" : "(FIGURE-8 / 360°)"}`;
  }
  document.getElementById("calModal").classList.add("open");
  renderDiagnostics();
}
function finishCompassCal() {
  state.compCalLevel = 3;
  document.getElementById("calModal").classList.remove("open");
  renderAll();
}
function closeCompassCal() {
  document.getElementById("calModal").classList.remove("open");
  renderAll();
}

function toggleOta() {
  if (IS_ANDROID_LIVE) {
    document.getElementById("otaModalTitle").textContent = "ANDROID APP INFO";
    document.getElementById("otaModalWarn").innerHTML =
      "Running in Android App Mode.<br>Wi-Fi OTA updates are managed on the dedicated display unit; update this app via APK.";
    document.getElementById("otaModalAddr").textContent = state.obdInfoLine || "OBD-II BLE • Phone GPS / IMU / Light";
    const offBtn = document.getElementById("btnTurnOtaOff");
    if (offBtn) offBtn.style.display = "none";
    document.getElementById("otaModal").classList.add("open");
    return;
  }
  state.otaEnabled = !state.otaEnabled;
  document.getElementById("otaModal").classList.toggle("open", state.otaEnabled);
  renderAll();
}
function dismissOtaModal() {
  document.getElementById("otaModal").classList.remove("open");
}
function turnOtaOff() {
  state.otaEnabled = false;
  document.getElementById("otaModal").classList.remove("open");
  renderAll();
}

function forgetAndRepairBle() {
  clearTimeout(repairBleTimer);
  state.obdConnected = false;
  state.obdStatusText = "SCANNING...";
  state.bleRepairFlash = true;
  updateObdBadge();
  renderDiagnostics();
  if (IS_ANDROID_LIVE && window.DefenderAndroid && typeof window.DefenderAndroid.forgetBleBonds === "function") {
    try { window.DefenderAndroid.forgetBleBonds(); } catch (_) {}
    repairBleTimer = setTimeout(() => { state.bleRepairFlash = false; renderDiagnostics(); }, 2500);
    return;
  }
  repairBleTimer = setTimeout(() => {
    state.obdConnected = true;
    state.obdStatusText = "OBD-II";
    state.bleRepairFlash = false;
    updateObdBadge();
    renderDiagnostics();
  }, 2000);
}

function updateObdBadge() {
  const obd = document.getElementById("obdStatusBadge");
  if (!obd) return;
  if (state.obdConnected && state.obdStatusText === "OBD-II") {
    obd.innerHTML = `<span class="dot"></span> OBD-II`;
    obd.style.color = "";
  } else {
    obd.innerHTML = `<span class="dot" style="background:var(--amber);box-shadow:none;"></span> ${escapeHtml(state.obdStatusText || "NO OBD")}`;
    obd.style.color = "var(--muted)";
  }
}

let levelCalTarget = { pitch: 0.0, roll: 0.0 };
function updateLevelCalModalUi() {
  const pEl = document.getElementById("levelCalPitchVal");
  const rEl = document.getElementById("levelCalRollVal");
  const sEl = document.getElementById("levelCalSensorText");
  if (pEl) pEl.textContent = formatLevelCalAxis(levelCalTarget.pitch, "UP", "DN");
  if (rEl) rEl.textContent = formatLevelCalAxis(levelCalTarget.roll, "R", "L");
  if (sEl) {
    if (IS_ANDROID_LIVE && !state.imuValid) {
      sEl.textContent = "Live sensor: NO IMU";
    } else {
      const ps = (state.pitchRaw >= 0 ? "+" : "") + state.pitchRaw.toFixed(1);
      const rs = (state.rollRaw >= 0 ? "+" : "") + state.rollRaw.toFixed(1);
      sEl.textContent = `Live sensor: ${ps}° P  /  ${rs}° R`;
    }
  }
}
function openLevelCalModal() {
  if (IS_ANDROID_LIVE && !state.imuValid) return;
  levelCalTarget = { pitch: 0.0, roll: 0.0 };
  updateLevelCalModalUi();
  document.getElementById("levelCalModal").classList.add("open");
}
function closeLevelCalModal(ev) {
  if (ev && ev.target && ev.target.id !== "levelCalModal") return;
  document.getElementById("levelCalModal").classList.remove("open");
}
function stepLevelCal(axis, delta) {
  const next = Math.round((levelCalTarget[axis] + delta) * 2) / 2;
  const clamped = Math.max(-30.0, Math.min(30.0, next));
  levelCalTarget[axis] = Math.abs(clamped) < 0.05 ? 0.0 : clamped;
  updateLevelCalModalUi();
}
function commitLevelOffsets(pitchOff, rollOff) {
  clearTimeout(zeroBtnTimer);
  state.pitchZero = pitchOff;
  state.rollZero = rollOff;
  safeStorageSet("l663_imu_zero_v1", JSON.stringify({ pitch: state.pitchZero, roll: state.rollZero }));
  document.getElementById("levelCalModal").classList.remove("open");
  const btn = document.getElementById("zeroBtn");
  if (btn) {
    btn.textContent = "LEVEL SAVED ✓";
    zeroBtnTimer = setTimeout(() => { btn.textContent = "SET LEVEL"; }, 1400);
  }
  renderAll();
}
function applyLevelCal() {
  if (IS_ANDROID_LIVE && !state.imuValid) return;
  commitLevelOffsets(state.pitchRaw - levelCalTarget.pitch, state.rollRaw - levelCalTarget.roll);
}
function clearLevelCal() {
  commitLevelOffsets(0.0, 0.0);
}
function resetZero() {
  clearTimeout(zeroBtnTimer);
  state.pitchZero = 0;
  state.rollZero = 0;
  safeStorageRemove("l663_imu_zero_v1");
  renderAll();
}

function scanDtcs() {
  clearTimeout(scanDtcTimer);
  const list = document.getElementById("dtcList");
  if (IS_ANDROID_LIVE && window.DefenderAndroid && typeof window.DefenderAndroid.scanDtcs === "function") {
    if (!state.obdConnected) {
      state.dtcNotice = "OBD-II NOT CONNECTED";
      renderDiagnostics();
      return;
    }
    state.dtcNotice = "";
    state.dtcScanInProgress = true;
    renderDiagnostics();
    try { window.DefenderAndroid.scanDtcs(); } catch (_) {}
    return;
  }
  state.dtcNotice = "";
  list.innerHTML = `<div class="dtc-ok" style="color:var(--muted)">SCANNING ECU VIA OBD-II...</div>`;
  scanDtcTimer = setTimeout(renderDiagnostics, 550);
}
function clearDtcs() {
  if (IS_ANDROID_LIVE && window.DefenderAndroid && typeof window.DefenderAndroid.clearDtcs === "function") {
    if (!state.obdConnected) {
      state.dtcNotice = "OBD-II NOT CONNECTED";
      renderDiagnostics();
      return;
    }
    state.dtcNotice = "";
    state.dtcScanInProgress = true;
    renderDiagnostics();
    try { window.DefenderAndroid.clearDtcs(); } catch (_) {}
    return;
  }
  state.dtcNotice = "";
  state.dtcs = [];
  renderDiagnostics();
}

/* ================= ANDROID PID / TCCM PROBE MODAL ================= */
function startPidProbe() {
  document.getElementById("pidProbeModal").classList.add("open");
}
function setProbeButtonsBusy(busy, hasTccmBaseline) {
  const b1 = document.getElementById("btnRunProbeAgain");
  const b2 = document.getElementById("btnScanTccm");
  const b3 = document.getElementById("btnDiffTccm");
  const b4 = document.getElementById("btnCopyProbeReport");
  if (b1) b1.disabled = busy;
  if (b2) b2.disabled = busy;
  if (b3) b3.disabled = busy || !hasTccmBaseline;
  if (b4 && busy) b4.disabled = true;
}
function runPidProbeNow() {
  if (!IS_ANDROID_LIVE || !window.DefenderAndroid || typeof window.DefenderAndroid.runPidProbe !== "function") return;
  document.getElementById("probeProgressText").textContent = "PROBING...";
  document.getElementById("probeLogBox").innerHTML = `<div style="color:var(--muted);">Querying SAE Mode 01 &amp; JLR Mode 22 across ECM, TCM, BECM, TPMS, Air Susp, TCCM...</div>`;
  document.getElementById("probeSavePathText").textContent = "";
  setProbeButtonsBusy(true, false);
  try { window.DefenderAndroid.runPidProbe(); } catch (_) {}
}
function runTccmScanNow() {
  if (!IS_ANDROID_LIVE || !window.DefenderAndroid || typeof window.DefenderAndroid.startTccmScan !== "function") return;
  document.getElementById("probeProgressText").textContent = "SCANNING TCCM (761)...";
  document.getElementById("probeLogBox").innerHTML = `<div style="color:var(--muted);">Scanning read-only TCCM (761) Mode 22 DID blocks in 4-HI (~40s). Keep vehicle parked; only HITs are listed below...</div>`;
  document.getElementById("probeSavePathText").textContent = "";
  setProbeButtonsBusy(true, false);
  try { window.DefenderAndroid.startTccmScan(); } catch (_) {}
}
function runTccmRecheckNow() {
  if (!IS_ANDROID_LIVE || !window.DefenderAndroid || typeof window.DefenderAndroid.startTccmRecheck !== "function") return;
  document.getElementById("probeProgressText").textContent = "DIFFING 4-HI / 4-LO...";
  document.getElementById("probeLogBox").innerHTML = `<div style="color:var(--muted);">Re-reading discovered TCCM (761) HITs (~1s) and highlighting bytes that changed...</div>`;
  document.getElementById("probeSavePathText").textContent = "";
  setProbeButtonsBusy(true, true);
  try { window.DefenderAndroid.startTccmRecheck(); } catch (_) {}
}
function closePidProbeModal() {
  if (IS_ANDROID_LIVE && window.DefenderAndroid && typeof window.DefenderAndroid.cancelPidProbe === "function") {
    try { window.DefenderAndroid.cancelPidProbe(); } catch (_) {}
  }
  document.getElementById("pidProbeModal").classList.remove("open");
}
function copyPidProbeReport() {
  if (!state.lastProbeJson) return;
  if (window.DefenderAndroid && typeof window.DefenderAndroid.copyToClipboard === "function") {
    try { window.DefenderAndroid.copyToClipboard(state.lastProbeJson); } catch (_) {}
    const btn = document.getElementById("btnCopyProbeReport");
    btn.textContent = "COPIED ✓";
    setTimeout(() => { btn.textContent = "COPY JSON REPORT"; }, 1600);
  }
}

/* ================= ANDROID WEBVIEW BRIDGE CALLBACKS ================= */
window.onAndroidPidProbeUpdate = function(jsonStr) {
  const data = safeParseJson(jsonStr);
  if (!data) return;
  const prog = document.getElementById("probeProgressText");
  const box = document.getElementById("probeLogBox");
  const saveTxt = document.getElementById("probeSavePathText");
  if (prog) prog.textContent = data.statusText || "";
  if (Array.isArray(data.results)) {
    if (data.results.length === 0 && data.error) {
      box.innerHTML = `<div style="color:var(--red);font-weight:700;">${escapeHtml(data.error)}</div>`;
    } else {
      const rowsHtml = data.results.map(r => {
        const cls = r.status === "CHANGED" ? "st-chg" : (r.status === "HIT" ? "st-hit" : "st-miss");
        return `
          <div class="probe-row">
            <span class="${cls}">[${escapeHtml(r.status)}]</span>
            <span class="st-cmd">${escapeHtml(r.module)} ${escapeHtml(r.header)} ${escapeHtml(r.command)}</span>
            <span class="st-desc">${escapeHtml(r.description)}</span>
            <span class="st-raw">${escapeHtml(r.raw_response || "")}</span>
          </div>`;
      }).join("");
      const errHtml = data.error ? `<div style="color:var(--red);font-weight:700;margin-top:8px;">${escapeHtml(data.error)}</div>` : "";
      box.innerHTML = rowsHtml + errHtml;
      const hasChanges = Boolean(data.done) && data.results.some(r => r.status === "CHANGED");
      box.scrollTop = hasChanges ? 0 : box.scrollHeight;
    }
  }
  if (data.done) {
    setProbeButtonsBusy(false, Boolean(data.hasTccmBaseline));
    if (typeof devState !== "undefined") {
      devState.hasTccmBaseline = Boolean(data.hasTccmBaseline);
      if (typeof renderDevCaptureControls === "function") renderDevCaptureControls();
    }
    if (data.reportJson) {
      state.lastProbeJson = data.reportJson;
      document.getElementById("btnCopyProbeReport").disabled = false;
    }
    if (saveTxt && data.savedPath) {
      saveTxt.textContent = `Saved JSON report: ${data.savedPath}`;
    }
  }
};

window.onAndroidDtcs = function(jsonStr) {
  const data = safeParseJson(jsonStr);
  state.dtcScanInProgress = false;
  if (data && data.error) {
    state.dtcNotice = String(data.error);
  } else if (data && Array.isArray(data.dtcs)) {
    state.dtcNotice = "";
    state.dtcs = data.dtcs;
  }
  renderDiagnostics();
};

window.onAndroidTelemetry = function(jsonStr) {
  const d = safeParseJson(jsonStr);
  if (!d) return;
  if (typeof d.obdConnected === "boolean") state.obdConnected = d.obdConnected;
  if (typeof d.obdStatusText === "string") state.obdStatusText = d.obdStatusText;
  if (typeof d.obdInfoLine === "string") state.obdInfoLine = d.obdInfoLine;
  if (d.values && typeof d.values === "object") {
    Object.keys(d.values).forEach(k => {
      if (k in state.values && Number.isFinite(Number(d.values[k]))) {
        state.values[k] = Number(d.values[k]);
      }
    });
  }
  if (d.valid && typeof d.valid === "object") {
    Object.keys(d.valid).forEach(k => {
      if (k in state.metricValid) state.metricValid[k] = Boolean(d.valid[k]);
    });
  }
  if (d.chassis && typeof d.chassis === "object") {
    const c = d.chassis;
    if (Array.isArray(c.tirePsi) && c.tirePsi.length === 4) state.chassis.tirePsi = c.tirePsi.map(Number);
    if (Array.isArray(c.tirePsiValid) && c.tirePsiValid.length === 4) state.chassis.tirePsiValid = c.tirePsiValid.map(Boolean);
    if (Array.isArray(c.tireTempF) && c.tireTempF.length === 4) state.chassis.tireTempF = c.tireTempF.map(Number);
    if (Array.isArray(c.tireTempValid) && c.tireTempValid.length === 4) state.chassis.tireTempValid = c.tireTempValid.map(Boolean);
    if (Array.isArray(c.airSpringPsi) && c.airSpringPsi.length === 4) state.chassis.airSpringPsi = c.airSpringPsi.map(Number);
    if (Array.isArray(c.airSpringValid) && c.airSpringValid.length === 4) state.chassis.airSpringValid = c.airSpringValid.map(Boolean);
    if (Number.isFinite(Number(c.suspHeightRaw))) state.chassis.suspHeightRaw = Number(c.suspHeightRaw);
    if (typeof c.suspHeightValid === "boolean") state.chassis.suspHeightValid = c.suspHeightValid;
    if (Number.isFinite(Number(c.terrainModeRaw))) state.chassis.terrainModeRaw = Number(c.terrainModeRaw);
    if (typeof c.terrainModeValid === "boolean") state.chassis.terrainModeValid = c.terrainModeValid;
    if (Number.isFinite(Number(c.gearRaw))) state.chassis.gearRaw = Number(c.gearRaw);
    if (typeof c.gearValid === "boolean") state.chassis.gearValid = c.gearValid;
    if (typeof c.tcaseHighRange === "boolean") state.chassis.tcaseHighRange = c.tcaseHighRange;
    if (Number.isFinite(Number(c.tcaseRawPos))) state.chassis.tcaseRawPos = Number(c.tcaseRawPos);
    if (typeof c.tcaseValid === "boolean") state.chassis.tcaseValid = c.tcaseValid;
    if (Number.isFinite(Number(c.engineTorqueLbFt))) state.chassis.engineTorqueLbFt = Number(c.engineTorqueLbFt);
    if (typeof c.engineTorqueValid === "boolean") state.chassis.engineTorqueValid = c.engineTorqueValid;
    if (Array.isArray(c.wheelSpeedMph) && c.wheelSpeedMph.length === 4) state.chassis.wheelSpeedMph = c.wheelSpeedMph.map(Number);
    if (typeof c.wheelSpeedValid === "boolean") state.chassis.wheelSpeedValid = c.wheelSpeedValid;
  }
  if (d.mhevHealth && typeof d.mhevHealth === "object") {
    const m = d.mhevHealth;
    if (Number.isFinite(Number(m.packV))) state.mhevHealth.packV = Number(m.packV);
    if (typeof m.packVValid === "boolean") state.mhevHealth.packVValid = m.packVValid;
    if (Number.isFinite(Number(m.cellMaxMv))) state.mhevHealth.cellMaxMv = Number(m.cellMaxMv);
    if (Number.isFinite(Number(m.cellMinMv))) state.mhevHealth.cellMinMv = Number(m.cellMinMv);
    if (typeof m.cellsValid === "boolean") state.mhevHealth.cellsValid = m.cellsValid;
    if (Number.isFinite(Number(m.tempMaxF))) state.mhevHealth.tempMaxF = Number(m.tempMaxF);
    if (Number.isFinite(Number(m.tempMinF))) state.mhevHealth.tempMinF = Number(m.tempMinF);
    if (typeof m.tempValid === "boolean") state.mhevHealth.tempValid = m.tempValid;
  }
  if (typeof d.imuValid === "boolean") state.imuValid = d.imuValid;
  if (Number.isFinite(Number(d.pitchRaw))) state.pitchRaw = Number(d.pitchRaw);
  if (Number.isFinite(Number(d.rollRaw))) state.rollRaw = Number(d.rollRaw);
  if (Number.isFinite(Number(d.heading))) state.heading = Number(d.heading);
  if (Number.isFinite(Number(d.compCalLevel))) {
    state.compCalLevel = Number(d.compCalLevel);
    const q = document.getElementById("calQualityText");
    if (q && document.getElementById("calModal").classList.contains("open")) {
      q.textContent = `MAGNETOMETER ACCURACY: ${state.compCalLevel} / 3 ${state.compCalLevel >= 3 ? "(CALIBRATED)" : "(FIGURE-8 / 360°)"}`;
    }
  }
  if (typeof d.gpsFixValid === "boolean") state.gpsFixValid = d.gpsFixValid;
  if (Number.isFinite(Number(d.gpsSatellites))) state.gpsSatellites = Number(d.gpsSatellites);
  if (Number.isFinite(Number(d.speed))) { state.speed = Number(d.speed); state.values.speed = state.speed; }
  if (Number.isFinite(Number(d.gpsHeading))) { state.gpsHeading = Number(d.gpsHeading); state.values.gpsHeading = state.gpsHeading; }
  if (Number.isFinite(Number(d.elevFt))) state.elevFt = Number(d.elevFt);
  if (Number.isFinite(Number(d.lat))) state.lat = Number(d.lat);
  if (Number.isFinite(Number(d.lon))) state.lon = Number(d.lon);
  if (Number.isFinite(Number(d.lux))) state.lux = Number(d.lux);
  updateObdBadge();
  applyLighting();
  if (state.page === 0) updateHealthTilesInPlace();
  else if (state.page === 1) renderOffroad();
  else if (state.page === 2) renderChassis();
  else if (state.page === 3) updateDiagnosticsLiveStatus();
  else if (state.page === 4 && typeof updateDevLiveMonitor === "function") updateDevLiveMonitor();
};

/* ================= RENDER LOOP & BOOT INITIALIZATION ================= */
function renderAll() {
  applyLighting();
  if (state.animating) {
    if (state.page === 0) renderHealthTiles();
    else if (state.page === 1) renderOffroad();
    else if (state.page === 2) renderChassis();
    else if (state.page === 4 && typeof updateDevLiveMonitor === "function") updateDevLiveMonitor();
    return;
  }
  renderHealthTiles();
  renderOffroad();
  renderChassis();
  renderDiagnostics();
  if (typeof renderDevTab === "function") renderDevTab();
}

function bootClusterApp() {
  initHorizonTicks();
  initCompassTape();
  if (typeof initDevTab === "function") initDevTab();
  if (typeof updateSliderLabels === "function") updateSliderLabels();
  if (typeof setDisplaySize === "function") {
    setDisplaySize("80s");
  } else {
    renderAll();
  }
  updateObdBadge();
  setInterval(updateHeaderClock, 15000);
}

if (document.readyState === "loading") {
  document.addEventListener("DOMContentLoaded", bootClusterApp);
} else {
  bootClusterApp();
}
