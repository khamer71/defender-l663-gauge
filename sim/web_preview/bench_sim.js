/* ==========================================================================
 * Defender L663 Gauge Cluster — Desktop Bench Simulator Controls
 *
 * Drives the PC simulator toolbar (display size switcher, 4/6-gauge layout
 * toggle, 1:1 physical-scale zoom & DPI calibration) and telemetry deck
 * (interactive sliders, scenario presets, auto-animate demo, and mock DTCs).
 * ========================================================================== */

/* ================= DISPLAY SIZE, LAYOUT & PHYSICAL-SCALE ZOOM ================= */
function setDisplaySize(key) {
  state.displayKey = key;
  Object.keys(DISPLAYS).forEach(k => document.getElementById(`sz_${k}`).classList.toggle("active", k === key));
  const disp = DISPLAYS[key];
  const screen = document.getElementById("screen");
  screen.style.width = `${disp.w}px`;
  screen.style.height = `${disp.h}px`;
  document.getElementById("headerSpec").textContent = disp.shortSpec;
  document.getElementById("sizeMetaText").innerHTML =
    `<b>${disp.label}</b> &nbsp;|&nbsp; Outer Bezel: <b>${disp.outerInW.toFixed(2)}" &times; ${disp.outerInH.toFixed(2)}"</b> &nbsp;|&nbsp; Active Screen: <b>${disp.activeInW.toFixed(2)}" &times; ${disp.activeInH.toFixed(2)}"</b> &nbsp;|&nbsp; Resolution: <b>${disp.w}&times;${disp.h}</b>`;
  renderAll();
  applyZoom();
}

function setGaugeLayout(mode) {
  state.gaugeLayout = mode;
  document.getElementById("gl_4").classList.toggle("active", mode === "grid2x2");
  document.getElementById("gl_6pure").classList.toggle("active", mode === "grid3x2_pure");
  document.getElementById("gl_6dig").classList.toggle("active", mode === "grid3x2_dig");
  renderAll();
  syncLayoutSliders();
}

function setZoom(mode) {
  state.zoomMode = mode;
  ["zoomReal", "zoomFit", "zoomNative"].forEach(id => document.getElementById(id).classList.remove("active"));
  document.getElementById(mode === "real" ? "zoomReal" : mode === "fit" ? "zoomFit" : "zoomNative").classList.add("active");
  applyZoom();
}

function syncLayoutSliders() {
  const dialPct = +document.getElementById("sl_dialPct").value;
  const textPct = +document.getElementById("sl_textPct").value;
  document.getElementById("lbl_dialPct").textContent = `${dialPct} %`;
  document.getElementById("lbl_textPct").textContent = `${textPct} %`;
  const screen = document.getElementById("screen");
  // 100% = 246px (2x2); 120% = 295px; for 6-gauge 3x2: 100% = 216px, 120% = 259px
  const dialPx = Math.round(246 * (dialPct / 100));
  const dialPx6 = Math.round(216 * (dialPct / 100));
  screen.style.setProperty("--dial-box", `${dialPx}px`);
  screen.style.setProperty("--dial-box-6", `${dialPx6}px`);
  screen.style.setProperty("--text-scale", (textPct / 100).toFixed(3));
}

function updateCalibration() {
  const el = document.getElementById("pxPerInInput");
  const val = parseFloat(el.value);
  if (!isNaN(val) && val >= 50 && val <= 200) {
    state.pxPerIn = val;
    applyZoom();
  } else {
    el.value = state.pxPerIn;
  }
}

function applyZoom() {
  const disp = DISPLAYS[state.displayKey];
  const bezel = document.getElementById("bezel");
  const stage = document.getElementById("bezelStage");

  if (IS_ANDROID_LIVE) {
    const scale = Math.min(window.innerWidth / disp.w, window.innerHeight / disp.h);
    bezel.style.padding = "0px";
    bezel.style.transform = `scale(${scale.toFixed(4)})`;
    stage.style.height = `${window.innerHeight}px`;
    return;
  }

  // Match real physical bezel proportions around the active screen pixels
  const padX = Math.max(14, Math.round(((disp.outerInW - disp.activeInW) / 2) / disp.activeInW * disp.w));
  const padY = Math.max(14, Math.round(((disp.outerInH - disp.activeInH) / 2) / disp.activeInH * disp.h));
  bezel.style.padding = `${padY}px ${padX}px`;

  const bezelW = disp.w + padX * 2 + 2;
  const bezelH = disp.h + padY * 2 + 2;
  const availW = Math.min(window.innerWidth - 48, 1600);

  // Update 3.37" (credit card width) visual calibration bar
  const calBar = document.getElementById("calBar");
  if (calBar) calBar.style.width = `${(3.37 * state.pxPerIn).toFixed(1)}px`;

  let scale = 1;
  if (state.zoomMode === "real") {
    // Scale strictly to exact spec ACTIVE display area width (so 8.0" active area = 6.80" x 4.26" = 8.03" diag)
    const targetActiveCssPx = disp.activeInW * state.pxPerIn;
    scale = targetActiveCssPx / disp.w;
  } else if (state.zoomMode === "fit") {
    scale = Math.min(1, availW / bezelW);
  } else {
    scale = 1;
  }
  bezel.style.transform = `scale(${scale})`;
  stage.style.height = `${Math.ceil(bezelH * scale)}px`;
}
window.addEventListener("resize", applyZoom);

/* ================= TELEMETRY SLIDERS, PRESETS & DEMO ANIMATION ================= */
function syncFromSliders() {
  state.values.coolant = +document.getElementById("sl_coolant").value;
  state.values.oil     = +document.getElementById("sl_oil").value;
  state.values.oilPress= +document.getElementById("sl_oilPress").value;
  state.values.trans   = +document.getElementById("sl_trans").value;
  state.values.tqConv  = +document.getElementById("sl_tqConv").value;
  state.values.volt    = +document.getElementById("sl_volt").value;
  state.values.boost   = +document.getElementById("sl_boost").value;
  state.values.load    = +document.getElementById("sl_load").value;
  state.pitchRaw       = +document.getElementById("sl_pitch").value;
  state.rollRaw        = +document.getElementById("sl_roll").value;
  state.heading        = +document.getElementById("sl_heading").value;
  state.gpsHeading     = +document.getElementById("sl_gpsHeading").value;
  state.speed          = +document.getElementById("sl_speed").value;
  state.elevFt         = +document.getElementById("sl_elev").value;
  state.values.speed   = state.speed;
  state.values.gpsHeading = state.gpsHeading;
  state.lux            = +document.getElementById("sl_lux").value;
  updateSliderLabels();
  renderAll();
}

function updateSliderLabels() {
  document.getElementById("lbl_coolant").textContent = `${state.values.coolant} °F`;
  document.getElementById("lbl_oil").textContent = `${state.values.oil} °F`;
  document.getElementById("lbl_oilPress").textContent = `${state.values.oilPress} PSI`;
  document.getElementById("lbl_trans").textContent = `${state.values.trans} °F`;
  document.getElementById("lbl_tqConv").textContent = `${state.values.tqConv} °F`;
  document.getElementById("lbl_volt").textContent = `${state.values.volt.toFixed(1)} V`;
  document.getElementById("lbl_boost").textContent = `${state.values.boost.toFixed(1)} PSI`;
  document.getElementById("lbl_load").textContent = `${state.values.load} %`;
  document.getElementById("lbl_pitch").textContent = `${state.pitchRaw} °`;
  document.getElementById("lbl_roll").textContent = `${state.rollRaw} °`;
  document.getElementById("lbl_heading").textContent = `${state.heading} °`;
  document.getElementById("lbl_gpsHeading").textContent = `${state.gpsHeading} °`;
  document.getElementById("lbl_speed").textContent = `${state.speed} mph`;
  document.getElementById("lbl_elev").textContent = `${state.elevFt} ft`;
  document.getElementById("lbl_lux").textContent = `${state.lux} lx`;
}

function applyPreset(name) {
  const sets = {
    cruise: { coolant:204, oil:214, oilPress:44, trans:192, tqConv:208, volt:15.1, boost:4.2, load:28, pitch:1, roll:0, heading:270, gpsHeading:272, speed:65, elev:420, lux:620, page:0, night:false,
              tirePsi:[46.8,47.0,40.8,41.0], airPsi:[32.0,32.2,30.8,30.6], height:0x04, terrain:0x00, gear:6, tcaseHi:true, torque:165, cellMax:3249, cellMin:3245, packV:45.52, mhevTmp:75 },
    trail:  { coolant:234, oil:248, oilPress:36, trans:232, tqConv:264, volt:13.9, boost:11.8, load:74, pitch:25, roll:-25, heading:38, gpsHeading:41, speed:12, elev:6420, lux:480, page:1, night:false,
              tirePsi:[26.5,26.8,26.2,26.4], airPsi:[44.5,44.8,42.0,42.2], height:0x02, terrain:0x05, gear:2, tcaseHi:false, torque:310, cellMax:3258, cellMin:3244, packV:45.10, mhevTmp:92 },
    alert:  { coolant:252, oil:279, oilPress:11, trans:254, tqConv:296, volt:11.9, boost:18.4, load:92, pitch:32, roll:31, heading:142, gpsHeading:145, speed:48, elev:3150, lux:500, page:0, night:false,
              tirePsi:[21.0,46.8,40.5,40.8], airPsi:[32.0,32.2,30.8,30.6], height:0x04, terrain:0x00, gear:4, tcaseHi:true, torque:385, cellMax:3310, cellMin:3245, packV:41.20, mhevTmp:122 },
    night:  { coolant:206, oil:218, oilPress:42, trans:196, tqConv:212, volt:14.1, boost:6.0, load:40, pitch:12, roll:-9, heading:315, gpsHeading:318, speed:24, elev:4820, lux:18, page:1, night:true,
              tirePsi:[36.0,36.2,34.8,35.0], airPsi:[38.4,38.6,36.8,37.0], height:0x02, terrain:0x03, gear:3, tcaseHi:false, torque:220, cellMax:3252, cellMin:3246, packV:45.40, mhevTmp:78 }
  };
  const p = sets[name];
  state.nightManual = p.night;
  state.chassis.tirePsi = [...p.tirePsi];
  state.chassis.airSpringPsi = [...p.airPsi];
  state.chassis.suspHeightRaw = p.height;
  state.chassis.terrainModeRaw = p.terrain;
  state.chassis.gearRaw = p.gear;
  state.chassis.tcaseHighRange = p.tcaseHi;
  state.chassis.engineTorqueLbFt = p.torque;
  state.chassis.wheelSpeedMph = [p.speed, p.speed, p.speed, p.speed];
  state.mhevHealth.packV = p.packV;
  state.mhevHealth.cellMaxMv = p.cellMax;
  state.mhevHealth.cellMinMv = p.cellMin;
  state.mhevHealth.tempMaxF = p.mhevTmp;
  state.mhevHealth.tempMinF = p.mhevTmp - 4;
  document.getElementById("sl_coolant").value = p.coolant;
  document.getElementById("sl_oil").value = p.oil;
  document.getElementById("sl_oilPress").value = p.oilPress;
  document.getElementById("sl_trans").value = p.trans;
  document.getElementById("sl_tqConv").value = p.tqConv;
  document.getElementById("sl_volt").value = p.volt;
  document.getElementById("sl_boost").value = p.boost;
  document.getElementById("sl_load").value = p.load;
  document.getElementById("sl_pitch").value = p.pitch;
  document.getElementById("sl_roll").value = p.roll;
  document.getElementById("sl_heading").value = p.heading;
  document.getElementById("sl_gpsHeading").value = p.gpsHeading;
  document.getElementById("sl_speed").value = p.speed;
  document.getElementById("sl_elev").value = p.elev;
  document.getElementById("sl_lux").value = p.lux;
  showPage(p.page);
  syncFromSliders();
}

let animTimer = null, t = 0;
function toggleAnimate() {
  state.animating = !state.animating;
  document.getElementById("animBtn").textContent = `Auto-Animate: ${state.animating ? "ON" : "OFF"}`;
  document.getElementById("animBtn").classList.toggle("active", state.animating);
  if (state.animating) {
    animTimer = setInterval(() => {
      t += 0.08;
      document.getElementById("sl_pitch").value = Math.round(Math.sin(t * 0.7) * 19);
      document.getElementById("sl_roll").value = Math.round(Math.cos(t * 0.5) * 18);
      document.getElementById("sl_heading").value = Math.round(state.heading + 2) % 360;
      document.getElementById("sl_boost").value = (6 + Math.sin(t * 1.4) * 9).toFixed(1);
      syncFromSliders();
    }, 60);
  } else {
    clearInterval(animTimer);
  }
}

function injectFault() {
  state.dtcs = [
    { code: "P0299", desc: "Turbo/Supercharger Underboost Condition (Mock)" },
    { code: "U0100", desc: "Lost Comm With ECM/PCM (Mock Test)" }
  ];
  showPage(3);
  renderAll();
}
