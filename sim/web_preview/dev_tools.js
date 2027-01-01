/* ==========================================================================
 * Defender L663 Gauge Cluster — DEV Tab Guided Signal-Resolution Workflow
 *
 * Web & Android WebView only (controlled by DEV_TOOLS_ENABLED from
 * spec/cluster_config.json -> generated_config.js).
 *
 * Provides:
 *   1. Live Raw Signal Monitor (Gear, Air Susp Height, Terrain, T-Case, Torque)
 *   2. One-Tap CAPTURE SNAPSHOT (~1s fast raw Mode 22 burst + live values,
 *      auto-diffing changed raw bytes vs. previous snapshot, persisted in localStorage)
 *   3. Tap-to-Annotate Modal with one-tap chips (Gear P/R/N/D/S, Height
 *      Access/Normal/OR1/OR2, Terrain modes, 4-HI/4-LO) + free-text note
 *   4. Unconfirmed-Signals Checklist (auto-checks off items as snapshots are tagged)
 *   5. Single-file JSON session export (Downloads/ + clipboard) with raw-byte -> label summary
 *   6. Direct launch controls for 48-PID Probe, TCCM 761 Scan, and 4-HI/4-LO Diff
 * ========================================================================== */

const DEV_SNAPSHOT_STORAGE_KEY = "l663_dev_snapshots_v1";
const DEV_MAX_SNAPSHOTS = 100;

const DEV_CHIP_GROUPS = [
  {
    key: "gear",
    label: "GEAR (7E1 221E1F)",
    options: ["P", "R", "N", "D", "S"]
  },
  {
    key: "height",
    label: "HEIGHT (710 223B3C)",
    options: ["Access", "Normal", "OR1", "OR2"]
  },
  {
    key: "terrain",
    label: "TERRAIN (710 223B4D)",
    options: ["Auto", "Comfort", "Eco", "Grass/Snow", "Mud/Ruts", "Sand", "Rock Crawl", "Wade"]
  },
  {
    key: "tcase",
    label: "T-CASE (761 22D125)",
    options: ["4-HI", "4-LO"]
  }
];

const DEV_CHECKLIST_GROUPS = [
  {
    title: "GEAR (7E1 221E1F)",
    category: "gear",
    command: "221E1F",
    confirmedText: "Confirmed: P (0x46), N (0x80)",
    targets: [
      { label: "R", hint: "0x82?" },
      { label: "D", hint: "D1..D8?" },
      { label: "S", hint: "Sport?" }
    ]
  },
  {
    title: "RIDE HEIGHT (710 223B3C)",
    category: "height",
    command: "223B3C",
    confirmedText: "Confirmed: Normal (0x04), OR1 (0x02)",
    targets: [
      { label: "Access", hint: "TBD" },
      { label: "OR2", hint: "TBD" }
    ]
  },
  {
    title: "TERRAIN (710 223B4D)",
    category: "terrain",
    command: "223B4D",
    confirmedText: "Confirmed: Auto (0x00)",
    targets: [
      { label: "Comfort", hint: "0x01?" },
      { label: "Eco", hint: "TBD" },
      { label: "Grass/Snow", hint: "0x02?" },
      { label: "Mud/Ruts", hint: "0x03?" },
      { label: "Sand", hint: "0x04?" },
      { label: "Rock Crawl", hint: "0x05?" },
      { label: "Wade", hint: "0x06?" }
    ]
  }
];

const devState = {
  snapshots: [],
  capturing: false,
  lastCaptureBanner: "Ready — shift vehicle state & tap CAPTURE SNAPSHOT (~1s).",
  lastCaptureError: false,
  exportStatus: "",
  annotateId: null,
  clearConfirmUntil: 0,
  clearConfirmTimer: null,
  hasTccmBaseline: false
};

function loadDevSnapshots() {
  const raw = safeParseJson(safeStorageGet(DEV_SNAPSHOT_STORAGE_KEY));
  if (!Array.isArray(raw)) return [];
  return raw.filter(item => item && typeof item === "object" && Number.isFinite(Number(item.id)));
}

function persistDevSnapshots() {
  if (devState.snapshots.length > DEV_MAX_SNAPSHOTS) {
    devState.snapshots = devState.snapshots.slice(devState.snapshots.length - DEV_MAX_SNAPSHOTS);
  }
  safeStorageSet(DEV_SNAPSHOT_STORAGE_KEY, JSON.stringify(devState.snapshots));
}

function formatHexByte(val) {
  return `0x${(Number(val) & 0xFF).toString(16).toUpperCase().padStart(2, "0")}`;
}

function formatHexInt16(val) {
  const u16 = Number(val) & 0xFFFF;
  return `0x${u16.toString(16).toUpperCase().padStart(4, "0")}`;
}

function formatPayloadDisplay(payloadHex) {
  if (!payloadHex) return "--";
  const clean = String(payloadHex).trim().toUpperCase();
  if (!clean) return "--";
  if (clean.indexOf(" ") < 0 && clean.length === 2) return `0x${clean}`;
  return clean;
}

function formatSnapLocalTime(isoUtc) {
  const d = new Date(isoUtc);
  if (Number.isNaN(d.getTime())) return "--:--:--";
  const hh = String(d.getHours()).padStart(2, "0");
  const mm = String(d.getMinutes()).padStart(2, "0");
  const ss = String(d.getSeconds()).padStart(2, "0");
  return `${hh}:${mm}:${ss}`;
}

function isEnumRawVerified(enumName, rawVal) {
  if (typeof SIGNAL_ENUM_SPECS === "undefined" || !SIGNAL_ENUM_SPECS[enumName]) return false;
  const vals = SIGNAL_ENUM_SPECS[enumName].values || [];
  for (let i = 0; i < vals.length; i++) {
    if (Number.parseInt(vals[i].raw_hex, 16) === Number(rawVal)) {
      return Boolean(vals[i].verified_live);
    }
  }
  return false;
}

function captureCurrentLiveValues() {
  const ch = state.chassis;
  return {
    obdConnected: Boolean(state.obdConnected),
    gearLabel: formatGear(ch.gearRaw, ch.gearValid),
    gearRawHex: ch.gearValid ? formatHexByte(ch.gearRaw) : null,
    suspHeightLabel: formatSuspHeight(ch.suspHeightRaw, ch.suspHeightValid),
    suspHeightRawHex: ch.suspHeightValid ? formatHexByte(ch.suspHeightRaw) : null,
    terrainLabel: formatTerrainMode(ch.terrainModeRaw, ch.terrainModeValid),
    terrainRawHex: ch.terrainModeValid ? formatHexByte(ch.terrainModeRaw) : null,
    tcaseLabel: ch.tcaseValid ? (ch.tcaseHighRange ? "4-HI" : "4-LO") : "--",
    tcaseRawPos: ch.tcaseValid ? Number(ch.tcaseRawPos || (ch.tcaseHighRange ? 867 : -804)) : null,
    engineTorqueLbFt: ch.engineTorqueValid ? Math.round(ch.engineTorqueLbFt * 10) / 10 : null,
    speedMph: isMetricValid("speed") ? Math.round(state.speed * 10) / 10 : null,
    coolantF: isMetricValid("coolant") ? Math.round(state.values.coolant * 10) / 10 : null,
    oilF: isMetricValid("oil") ? Math.round(state.values.oil * 10) / 10 : null,
    transF: isMetricValid("trans") ? Math.round(state.values.trans * 10) / 10 : null,
    battV: isMetricValid("volt") ? Math.round(state.values.volt * 100) / 100 : null,
    airSpringPsi: ch.airSpringValid.map((ok, i) => (ok ? Math.round(ch.airSpringPsi[i] * 10) / 10 : null))
  };
}

function computeSnapshotDiffs(prevSnap, dids) {
  if (!prevSnap || !Array.isArray(prevSnap.dids)) return [];
  const prevByKey = {};
  prevSnap.dids.forEach(item => {
    prevByKey[`${item.header}:${item.command}`] = item;
  });
  const diffs = [];
  dids.forEach(cur => {
    const key = `${cur.header}:${cur.command}`;
    const prev = prevByKey[key];
    if (!prev) return;
    const before = (prev.payload_hex || prev.raw_response || "").trim();
    const after = (cur.payload_hex || cur.raw_response || "").trim();
    if (before !== after) {
      diffs.push({
        key,
        module: cur.module,
        header: cur.header,
        command: cur.command,
        description: cur.description,
        before: before || "MISS",
        after: after || "MISS"
      });
    }
  });
  return diffs;
}

function buildSimulatedSnapshotDids() {
  const ch = state.chassis;
  const gearByte = (Number(ch.gearRaw) & 0xFF).toString(16).toUpperCase().padStart(2, "0");
  const isParkOrNeutral = ch.gearRaw === 0x46 || ch.gearRaw === 0x80 || ch.gearRaw === 0x00;
  const pnPayload = isParkOrNeutral ? "00 01" : "00 00";
  const heightByte = (Number(ch.suspHeightRaw) & 0xFF).toString(16).toUpperCase().padStart(2, "0");
  const terrainByte = (Number(ch.terrainModeRaw) & 0xFF).toString(16).toUpperCase().padStart(2, "0");
  const frontHeightByte = ch.suspHeightRaw === 0x02 ? "6F" : ch.suspHeightRaw === 0x04 ? "44" : "2E";
  const rearHeightByte = ch.suspHeightRaw === 0x02 ? "6F" : ch.suspHeightRaw === 0x04 ? "8F" : "A2";
  const tcasePos = Number.isFinite(Number(ch.tcaseRawPos))
    ? Number(ch.tcaseRawPos)
    : (ch.tcaseHighRange ? 867 : -804);
  const tcaseU16 = tcasePos & 0xFFFF;
  const tcaseHi = ((tcaseU16 >> 8) & 0xFF).toString(16).toUpperCase().padStart(2, "0");
  const tcaseLo = (tcaseU16 & 0xFF).toString(16).toUpperCase().padStart(2, "0");
  const torqueNm10 = Math.round((Number(ch.engineTorqueLbFt) / 0.737562) * 10) & 0xFFFF;
  const tqHi = ((torqueNm10 >> 8) & 0xFF).toString(16).toUpperCase().padStart(2, "0");
  const tqLo = (torqueNm10 & 0xFF).toString(16).toUpperCase().padStart(2, "0");

  const payloadMap = {
    "7E1:221E1F": { rx: "7E9", payload: gearByte },
    "7E1:221E12": { rx: "7E9", payload: gearByte },
    "7E1:22201C": { rx: "7E9", payload: pnPayload },
    "710:223B3C": { rx: "718", payload: heightByte },
    "710:223B4D": { rx: "718", payload: terrainByte },
    "710:223B71": { rx: "718", payload: frontHeightByte },
    "710:223B72": { rx: "718", payload: rearHeightByte },
    "761:22D125": { rx: "769", payload: `${tcaseHi} ${tcaseLo}` },
    "761:22D11C": { rx: "769", payload: "3E" },
    "7E0:221E00": { rx: "7E8", payload: `${tqHi} ${tqLo}` }
  };

  const specs = (typeof SIGNAL_SNAPSHOT_SPECS !== "undefined" && Array.isArray(SIGNAL_SNAPSHOT_SPECS))
    ? SIGNAL_SNAPSHOT_SPECS
    : [];
  return specs.map(spec => {
    const key = `${spec.header}:${spec.command}`;
    const sim = payloadMap[key] || { rx: "7E8", payload: "00" };
    const didHi = spec.command.slice(2, 4);
    const didLo = spec.command.slice(4, 6);
    const byteCount = 3 + sim.payload.split(" ").length;
    const lenHex = byteCount.toString(16).toUpperCase().padStart(2, "0");
    return {
      module: spec.module,
      header: spec.header,
      command: spec.command,
      description: spec.description,
      status: "HIT",
      payload_hex: sim.payload,
      raw_response: `${sim.rx} ${lenHex} 62 ${didHi} ${didLo} ${sim.payload}`
    };
  });
}

function recordSignalSnapshot(dids, timestampUtc, durationMs, sourceName) {
  const prevSnap = devState.snapshots.length > 0 ? devState.snapshots[devState.snapshots.length - 1] : null;
  const nextId = prevSnap ? Number(prevSnap.id) + 1 : 1;
  const diffs = computeSnapshotDiffs(prevSnap, dids);
  const snap = {
    id: nextId,
    timestamp_utc: timestampUtc || new Date().toISOString(),
    duration_ms: Number.isFinite(Number(durationMs)) ? Math.round(Number(durationMs)) : 0,
    source: sourceName || (IS_ANDROID_LIVE ? "android_ble" : "pc_simulator"),
    annotations: { gear: "", height: "", terrain: "", tcase: "", note: "" },
    diffs_vs_prev: diffs,
    dids,
    live_values: captureCurrentLiveValues()
  };
  devState.snapshots.push(snap);
  persistDevSnapshots();

  if (diffs.length > 0) {
    const preview = diffs.slice(0, 3).map(d => `${d.command} ${d.before}→${d.after}`).join(" • ");
    devState.lastCaptureBanner = `Snap #${snap.id} (${snap.duration_ms}ms) — ${diffs.length} changed: ${preview}`;
  } else if (prevSnap) {
    devState.lastCaptureBanner = `Snap #${snap.id} (${snap.duration_ms}ms) — 0 bytes changed vs #${prevSnap.id}`;
  } else {
    const hits = dids.filter(d => d.status === "HIT").length;
    devState.lastCaptureBanner = `Snap #${snap.id} baseline (${hits}/${dids.length} HIT in ${snap.duration_ms}ms)`;
  }
  devState.lastCaptureError = false;
  renderDevTab();
}

function captureDevSnapshot() {
  if (devState.capturing) return;
  devState.capturing = true;
  devState.lastCaptureError = false;
  devState.lastCaptureBanner = IS_ANDROID_LIVE
    ? "Capturing fast Mode 22 snapshot over BLE (~1s)..."
    : "Capturing simulator Mode 22 snapshot...";
  renderDevCaptureControls();

  if (IS_ANDROID_LIVE && window.DefenderAndroid && typeof window.DefenderAndroid.captureSignalSnapshot === "function") {
    try {
      window.DefenderAndroid.captureSignalSnapshot();
      return;
    } catch (err) {
      devState.capturing = false;
      devState.lastCaptureError = true;
      devState.lastCaptureBanner = `Capture bridge error: ${err?.message || "unknown"}`;
      renderDevCaptureControls();
      return;
    }
  }

  // PC Simulator mode: synthesize realistic Mode 22 frames from current telemetry
  const startTs = Date.now();
  setTimeout(() => {
    devState.capturing = false;
    const dids = buildSimulatedSnapshotDids();
    recordSignalSnapshot(dids, new Date().toISOString(), Math.max(45, Date.now() - startTs), "pc_simulator");
  }, 60);
}

window.onAndroidSignalSnapshot = (jsonStr) => {
  devState.capturing = false;
  const data = safeParseJson(jsonStr);
  if (!data?.ok) {
    devState.lastCaptureError = true;
    devState.lastCaptureBanner = data?.error ? String(data.error) : "Snapshot capture failed.";
    renderDevCaptureControls();
    return;
  }
  const dids = Array.isArray(data.dids) ? data.dids : [];
  recordSignalSnapshot(dids, data.timestamp_utc, data.duration_ms, data.device_name || "OBDLink CX");
};

window.onAndroidDevExportResult = (jsonStr) => {
  const data = safeParseJson(jsonStr);
  if (!data?.ok) {
    devState.exportStatus = data?.error ? `Export failed: ${data.error}` : "Export failed.";
  } else if (data.savedPath) {
    devState.exportStatus = `Saved ${data.savedPath} + copied to clipboard`;
  } else {
    devState.exportStatus = "Copied JSON session to clipboard";
  }
  const el = document.getElementById("devExportStatus");
  if (el) el.textContent = devState.exportStatus;
};

function getDidFromSnapshot(snap, command) {
  if (!snap || !Array.isArray(snap.dids)) return null;
  for (let i = 0; i < snap.dids.length; i++) {
    if (snap.dids[i].command === command) return snap.dids[i];
  }
  return null;
}

function getChecklistCapturedMap() {
  const captured = {};
  DEV_CHECKLIST_GROUPS.forEach(grp => {
    grp.targets.forEach(t => {
      const key = `${grp.category}:${t.label}`;
      for (let i = devState.snapshots.length - 1; i >= 0; i--) {
        const snap = devState.snapshots[i];
        const ann = snap.annotations || {};
        if (ann[grp.category] === t.label) {
          const did = getDidFromSnapshot(snap, grp.command);
          const hex = did?.payload_hex ? formatPayloadDisplay(did.payload_hex) : "TAGGED";
          captured[key] = { hex, snapId: snap.id };
          break;
        }
      }
    });
  });
  return captured;
}

function hasAnyAnnotation(ann) {
  if (!ann) return false;
  return Boolean(ann.gear || ann.height || ann.terrain || ann.tcase || ann.note?.trim());
}

function buildRawByteLabelSummary() {
  const tracked = [
    { key: "gear_221E1F", header: "7E1", command: "221E1F", annField: "gear" },
    { key: "gear_cmd_221E12", header: "7E1", command: "221E12", annField: "gear" },
    { key: "tcm_pn_22201C", header: "7E1", command: "22201C", annField: "gear" },
    { key: "susp_height_223B3C", header: "710", command: "223B3C", annField: "height" },
    { key: "terrain_mode_223B4D", header: "710", command: "223B4D", annField: "terrain" },
    { key: "susp_front_223B71", header: "710", command: "223B71", annField: "height" },
    { key: "susp_rear_223B72", header: "710", command: "223B72", annField: "height" },
    { key: "tcase_range_22D125", header: "761", command: "22D125", annField: "tcase" }
  ];

  const bySignal = {};
  const flatTable = [];

  tracked.forEach(tr => {
    const groups = {};
    devState.snapshots.forEach(snap => {
      const did = getDidFromSnapshot(snap, tr.command);
      if (!did || did.status !== "HIT" || !did.payload_hex) return;
      const rawKey = formatPayloadDisplay(did.payload_hex);
      if (!groups[rawKey]) {
        groups[rawKey] = { raw_hex: rawKey, labels: [], notes: [], count: 0, snapshot_ids: [] };
      }
      const g = groups[rawKey];
      g.count += 1;
      g.snapshot_ids.push(snap.id);
      const ann = snap.annotations || {};
      const lbl = ann[tr.annField];
      if (lbl && g.labels.indexOf(lbl) < 0) g.labels.push(lbl);
      const note = ann.note ? ann.note.trim() : "";
      if (note && g.notes.indexOf(note) < 0) g.notes.push(note);
    });
    const rows = Object.values(groups).sort((a, b) => a.raw_hex.localeCompare(b.raw_hex));
    bySignal[tr.key] = rows;
    rows.forEach(r => {
      flatTable.push({
        signal: tr.key,
        header: tr.header,
        command: tr.command,
        raw_hex: r.raw_hex,
        labels: r.labels,
        notes: r.notes,
        count: r.count,
        snapshot_ids: r.snapshot_ids
      });
    });
  });

  return { bySignal, flatTable };
}

function buildDevSessionExportPayload() {
  const summary = buildRawByteLabelSummary();
  const capturedMap = getChecklistCapturedMap();
  const checklistCaptured = [];
  const checklistRemaining = [];
  DEV_CHECKLIST_GROUPS.forEach(grp => {
    grp.targets.forEach(t => {
      const hit = capturedMap[`${grp.category}:${t.label}`];
      if (hit) {
        checklistCaptured.push({
          category: grp.category,
          command: grp.command,
          label: t.label,
          observed_raw: hit.hex,
          snapshot_id: hit.snapId
        });
      } else {
        checklistRemaining.push({ category: grp.category, command: grp.command, label: t.label });
      }
    });
  });

  return {
    schema: "defender_l663_dev_signal_session_v1",
    app_version: APP_VERSION,
    exported_utc: new Date().toISOString(),
    source: IS_ANDROID_LIVE ? "android_live" : "pc_simulator",
    snapshot_count: devState.snapshots.length,
    annotated_count: devState.snapshots.filter(s => hasAnyAnnotation(s.annotations)).length,
    raw_byte_label_summary: summary.bySignal,
    raw_byte_to_label_table: summary.flatTable,
    checklist_status: {
      captured: checklistCaptured,
      remaining: checklistRemaining
    },
    snapshots: devState.snapshots
  };
}

function exportDevSessionJson() {
  if (devState.snapshots.length === 0) return;
  const payload = buildDevSessionExportPayload();
  const pretty = JSON.stringify(payload, null, 2);
  const now = new Date();
  const pad = n => String(n).padStart(2, "0");
  const stamp = `${now.getFullYear()}${pad(now.getMonth() + 1)}${pad(now.getDate())}_${pad(now.getHours())}${pad(now.getMinutes())}${pad(now.getSeconds())}`;
  const fileName = `DefenderL663_dev_session_${stamp}.json`;

  if (IS_ANDROID_LIVE && window.DefenderAndroid && typeof window.DefenderAndroid.exportDevSession === "function") {
    try {
      window.DefenderAndroid.exportDevSession(fileName, pretty);
      return;
    } catch (_) {}
  }

  // Desktop / Web browser export: trigger Downloads file + clipboard copy
  try {
    const blob = new Blob([pretty], { type: "application/json" });
    const url = URL.createObjectURL(blob);
    const a = document.createElement("a");
    a.href = url;
    a.download = fileName;
    document.body.appendChild(a);
    a.click();
    document.body.removeChild(a);
    setTimeout(() => URL.revokeObjectURL(url), 1000);
  } catch (_) {}

  if (navigator.clipboard && typeof navigator.clipboard.writeText === "function") {
    navigator.clipboard.writeText(pretty).catch(() => {});
  }
  devState.exportStatus = `Exported ${fileName} (${devState.snapshots.length} snaps) + clipboard`;
  const el = document.getElementById("devExportStatus");
  if (el) el.textContent = devState.exportStatus;
}

function clearDevSession() {
  if (devState.snapshots.length === 0) return;
  const now = Date.now();
  if (now > devState.clearConfirmUntil) {
    devState.clearConfirmUntil = now + 4000;
    clearTimeout(devState.clearConfirmTimer);
    renderDevCaptureControls();
    devState.clearConfirmTimer = setTimeout(() => {
      devState.clearConfirmUntil = 0;
      renderDevCaptureControls();
    }, 4100);
    return;
  }
  clearTimeout(devState.clearConfirmTimer);
  devState.clearConfirmUntil = 0;
  devState.snapshots = [];
  devState.annotateId = null;
  devState.exportStatus = "";
  devState.lastCaptureError = false;
  devState.lastCaptureBanner = "Session cleared — ready for fresh captures.";
  safeStorageRemove(DEV_SNAPSHOT_STORAGE_KEY);
  closeAnnotateModal();
  renderDevTab();
}

/* ================= TAP-TO-ANNOTATE MODAL ================= */
function findSnapshotById(snapId) {
  for (let i = 0; i < devState.snapshots.length; i++) {
    if (devState.snapshots[i].id === snapId) return devState.snapshots[i];
  }
  return null;
}

function openAnnotateModal(snapId) {
  const snap = findSnapshotById(snapId);
  if (!snap) return;
  devState.annotateId = snap.id;
  renderAnnotateModal();
  const modal = document.getElementById("annotateModal");
  if (modal) modal.classList.add("open");
}

function closeAnnotateModal(ev) {
  if (ev && ev.target && ev.target.id !== "annotateModal") return;
  const modal = document.getElementById("annotateModal");
  if (modal) modal.classList.remove("open");
  devState.annotateId = null;
  renderDevTab();
}

function stepAnnotateSnapshot(delta) {
  if (devState.annotateId === null) return;
  const idx = devState.snapshots.findIndex(s => s.id === devState.annotateId);
  if (idx < 0) return;
  const nextIdx = idx + delta;
  if (nextIdx >= 0 && nextIdx < devState.snapshots.length) {
    devState.annotateId = devState.snapshots[nextIdx].id;
    renderAnnotateModal();
  }
}

function toggleAnnotateChip(groupKey, value) {
  const snap = findSnapshotById(devState.annotateId);
  if (!snap) return;
  if (!snap.annotations) snap.annotations = { gear: "", height: "", terrain: "", tcase: "", note: "" };
  snap.annotations[groupKey] = snap.annotations[groupKey] === value ? "" : value;
  persistDevSnapshots();
  renderAnnotateModal();
  renderDevChecklist();
  renderDevSnapshotList();
}

function updateAnnotateNote(val) {
  const snap = findSnapshotById(devState.annotateId);
  if (!snap) return;
  if (!snap.annotations) snap.annotations = { gear: "", height: "", terrain: "", tcase: "", note: "" };
  snap.annotations.note = String(val || "");
  persistDevSnapshots();
  renderDevSnapshotList();
}

function clearAnnotateNote() {
  const input = document.getElementById("annotateNoteInput");
  if (input) input.value = "";
  updateAnnotateNote("");
}

function deleteAnnotateSnapshot() {
  if (devState.annotateId === null) return;
  const idx = devState.snapshots.findIndex(s => s.id === devState.annotateId);
  if (idx < 0) return;
  devState.snapshots.splice(idx, 1);
  persistDevSnapshots();
  if (devState.snapshots.length === 0) {
    closeAnnotateModal();
  } else {
    const nextIdx = Math.min(idx, devState.snapshots.length - 1);
    devState.annotateId = devState.snapshots[nextIdx].id;
    renderAnnotateModal();
    renderDevTab();
  }
}

function renderAnnotateModal() {
  const snap = findSnapshotById(devState.annotateId);
  if (!snap) return;
  const idx = devState.snapshots.findIndex(s => s.id === snap.id);
  const ann = snap.annotations || {};

  const titleEl = document.getElementById("annotateModalTitle");
  if (titleEl) titleEl.textContent = `ANNOTATE SNAPSHOT #${snap.id} • ${formatSnapLocalTime(snap.timestamp_utc)}`;
  const prevBtn = document.getElementById("btnAnnotatePrev");
  const nextBtn = document.getElementById("btnAnnotateNext");
  if (prevBtn) prevBtn.disabled = idx <= 0;
  if (nextBtn) nextBtn.disabled = idx < 0 || idx >= devState.snapshots.length - 1;

  const diffBar = document.getElementById("annotateDiffBar");
  if (diffBar) {
    if (Array.isArray(snap.diffs_vs_prev) && snap.diffs_vs_prev.length > 0) {
      diffBar.innerHTML = `<span class="dev-diff-lbl">CHANGED VS PREV:</span> ` +
        snap.diffs_vs_prev.map(d =>
          `<span class="dev-diff-chip">${escapeHtml(d.command)}: ${escapeHtml(d.before)} &rarr; ${escapeHtml(d.after)}</span>`
        ).join("");
    } else {
      const keyDids = ["221E1F", "223B3C", "223B4D", "22D125"];
      const summaryChips = keyDids.map(cmd => {
        const d = getDidFromSnapshot(snap, cmd);
        return `<span class="dev-raw-pill">${cmd}: ${escapeHtml(formatPayloadDisplay(d?.payload_hex))}</span>`;
      }).join("");
      diffBar.innerHTML = `<span class="dev-diff-lbl">CAPTURED RAW:</span> ${summaryChips}`;
    }
  }

  const chipsWrap = document.getElementById("annotateChipsWrap");
  if (chipsWrap) {
    chipsWrap.innerHTML = DEV_CHIP_GROUPS.map(grp => `
      <div class="dev-chip-group">
        <div class="dev-chip-group-lbl">${escapeHtml(grp.label)}</div>
        <div class="dev-chip-row">
          ${grp.options.map(opt => {
            const active = ann[grp.key] === opt;
            const safeOpt = escapeHtml(opt).replace(/'/g, "\\'");
            return `<button class="dev-chip-btn${active ? " active" : ""}" onclick="toggleAnnotateChip('${grp.key}','${safeOpt}')">${escapeHtml(opt)}</button>`;
          }).join("")}
        </div>
      </div>`).join("");
  }

  const noteInput = document.getElementById("annotateNoteInput");
  if (noteInput && noteInput.value !== (ann.note || "")) {
    noteInput.value = ann.note || "";
  }

  const didBox = document.getElementById("annotateDidList");
  if (didBox) {
    const dids = Array.isArray(snap.dids) ? snap.dids : [];
    const diffCmds = {};
    (snap.diffs_vs_prev || []).forEach(d => { diffCmds[d.command] = true; });
    didBox.innerHTML = dids.map(d => {
      const isChg = Boolean(diffCmds[d.command]);
      const cls = isChg ? "dev-did-row changed" : "dev-did-row";
      return `
        <div class="${cls}">
          <span class="dev-did-id">${escapeHtml(d.module)} ${escapeHtml(d.header)} ${escapeHtml(d.command)}</span>
          <span class="dev-did-desc">${escapeHtml(d.description)}</span>
          <span class="dev-did-hex">${d.status === "HIT" ? escapeHtml(formatPayloadDisplay(d.payload_hex)) : "MISS"}</span>
        </div>`;
    }).join("");
  }
}

/* ================= PROBE LAUNCHERS ON DEV TAB ================= */
function openProbeModalWithSimNotice(title) {
  startPidProbe();
  if (!IS_ANDROID_LIVE) {
    const prog = document.getElementById("probeProgressText");
    const box = document.getElementById("probeLogBox");
    if (prog) prog.textContent = "SIMULATOR MODE";
    if (box) {
      box.innerHTML = `
        <div style="color:var(--amber);font-weight:700;margin-bottom:6px;">${escapeHtml(title)} requires live Android BLE</div>
        <div style="color:var(--muted);">Install the Debug APK or Play Internal Testing build on your Android tablet/phone with OBDLink CX connected to run live 48-PID and 1,321-DID TCCM scans.</div>`;
    }
  }
}

function runPidProbeFromDev() {
  if (!IS_ANDROID_LIVE) {
    openProbeModalWithSimNotice("48-PID Probe");
    return;
  }
  startPidProbe();
  runPidProbeNow();
}

function runTccmScanFromDev() {
  if (!IS_ANDROID_LIVE) {
    openProbeModalWithSimNotice("TCCM 761 Scan");
    return;
  }
  startPidProbe();
  runTccmScanNow();
}

function runTccmDiffFromDev() {
  if (!IS_ANDROID_LIVE) {
    openProbeModalWithSimNotice("4-HI / 4-LO Diff");
    return;
  }
  startPidProbe();
  runTccmRecheckNow();
}

/* ================= DEV TAB RENDERERS ================= */
function updateDevLiveMonitor() {
  const badge = document.getElementById("devLiveBadge");
  if (badge) {
    badge.textContent = IS_ANDROID_LIVE
      ? (state.obdInfoLine || state.obdStatusText || "NO OBD")
      : "SIMULATOR LIVE";
    badge.style.color = state.obdConnected ? "var(--accent)" : "var(--amber)";
  }

  const ch = state.chassis;
  const rows = [
    {
      name: "GEAR",
      did: "7E1 221E1F",
      val: formatGear(ch.gearRaw, ch.gearValid),
      raw: ch.gearValid ? formatHexByte(ch.gearRaw) : "--",
      verified: ch.gearValid && isEnumRawVerified("gear", ch.gearRaw)
    },
    {
      name: "RIDE HEIGHT",
      did: "710 223B3C",
      val: formatSuspHeight(ch.suspHeightRaw, ch.suspHeightValid),
      raw: ch.suspHeightValid ? formatHexByte(ch.suspHeightRaw) : "--",
      verified: ch.suspHeightValid && isEnumRawVerified("susp_height", ch.suspHeightRaw)
    },
    {
      name: "TERRAIN",
      did: "710 223B4D",
      val: formatTerrainMode(ch.terrainModeRaw, ch.terrainModeValid),
      raw: ch.terrainModeValid ? formatHexByte(ch.terrainModeRaw) : "--",
      verified: ch.terrainModeValid && isEnumRawVerified("terrain_mode", ch.terrainModeRaw)
    },
    {
      name: "T-CASE RANGE",
      did: "761 22D125",
      val: ch.tcaseValid ? (ch.tcaseHighRange ? "4-HI" : "4-LO") : "--",
      raw: ch.tcaseValid
        ? `${ch.tcaseRawPos >= 0 ? "+" : ""}${ch.tcaseRawPos} (${formatHexInt16(ch.tcaseRawPos)})`
        : "--",
      verified: ch.tcaseValid
    },
    {
      name: "ENGINE TORQUE",
      did: "7E0 221E00",
      val: ch.engineTorqueValid ? `${Math.round(ch.engineTorqueLbFt)} LB-FT` : "--",
      raw: isMetricValid("speed") ? `${Math.round(state.speed)} MPH` : "--",
      verified: ch.engineTorqueValid
    }
  ];

  const listEl = document.getElementById("devLiveMonitorList");
  if (!listEl) return;
  listEl.innerHTML = rows.map(r => `
    <div class="dev-live-row">
      <div class="dev-live-left">
        <span class="dev-live-name">${r.name}</span>
        <span class="dev-live-did">${r.did}</span>
      </div>
      <div class="dev-live-right">
        <span class="dev-live-val">${escapeHtml(r.val)}</span>
        <span class="dev-live-raw${r.verified ? " verified" : ""}">${escapeHtml(r.raw)}</span>
      </div>
    </div>`).join("");
}

function renderDevCaptureControls() {
  const capBtn = document.getElementById("btnCaptureSnapshot");
  if (capBtn) {
    capBtn.disabled = devState.capturing;
    capBtn.textContent = devState.capturing ? "CAPTURING (~1s)..." : "CAPTURE SNAPSHOT (~1s)";
  }
  const statusEl = document.getElementById("devCaptureStatus");
  if (statusEl) {
    statusEl.textContent = devState.lastCaptureBanner;
    statusEl.className = `dev-capture-status${devState.lastCaptureError ? " error" : ""}`;
  }
  const expBtn = document.getElementById("btnExportDevSession");
  if (expBtn) expBtn.disabled = devState.snapshots.length === 0;
  const clrBtn = document.getElementById("btnClearDevSession");
  if (clrBtn) {
    const confirming = Date.now() <= devState.clearConfirmUntil;
    clrBtn.disabled = devState.snapshots.length === 0;
    clrBtn.textContent = confirming ? "CONFIRM CLEAR?" : "CLEAR";
    clrBtn.classList.toggle("danger", confirming);
  }
  const expTxt = document.getElementById("devExportStatus");
  if (expTxt) expTxt.textContent = devState.exportStatus;
  const cntBadge = document.getElementById("devSnapCountBadge");
  if (cntBadge) cntBadge.textContent = `${devState.snapshots.length} SAVED`;
  const diffBtn = document.getElementById("btnDevDiffTccm");
  if (diffBtn) diffBtn.disabled = IS_ANDROID_LIVE && !devState.hasTccmBaseline;
}

function renderDevSnapshotList() {
  const listEl = document.getElementById("devSnapshotList");
  if (!listEl) return;
  if (devState.snapshots.length === 0) {
    listEl.innerHTML = `
      <div class="dev-empty-state">
        <div class="dev-empty-title">NO SNAPSHOTS CAPTURED YET</div>
        <div class="dev-empty-steps">
          1. Shift gear, ride height, or terrain dial.<br>
          2. Tap <b>CAPTURE SNAPSHOT (~1s)</b> for fast raw Mode 22 bytes.<br>
          3. Tap any capture later to tag chips &amp; <b>EXPORT JSON</b>.
        </div>
      </div>`;
    return;
  }

  const ordered = [...devState.snapshots].reverse();
  listEl.innerHTML = ordered.map(snap => {
    const ann = snap.annotations || {};
    const tagged = hasAnyAnnotation(ann);
    const diffs = Array.isArray(snap.diffs_vs_prev) ? snap.diffs_vs_prev : [];

    let diffHtml = "";
    if (diffs.length > 0) {
      diffHtml = diffs.slice(0, 3).map(d =>
        `<span class="dev-snap-diff">${escapeHtml(d.command)} ${escapeHtml(d.before)}&rarr;${escapeHtml(d.after)}</span>`
      ).join("");
      if (diffs.length > 3) diffHtml += `<span class="dev-snap-diff">+${diffs.length - 3} more</span>`;
    } else {
      const gDid = getDidFromSnapshot(snap, "221E1F");
      const hDid = getDidFromSnapshot(snap, "223B3C");
      const tDid = getDidFromSnapshot(snap, "223B4D");
      const tcDid = getDidFromSnapshot(snap, "22D125");
      diffHtml = `<span class="dev-snap-base">G:${escapeHtml(formatPayloadDisplay(gDid?.payload_hex))} &bull; H:${escapeHtml(formatPayloadDisplay(hDid?.payload_hex))} &bull; T:${escapeHtml(formatPayloadDisplay(tDid?.payload_hex))} &bull; TC:${escapeHtml(formatPayloadDisplay(tcDid?.payload_hex))}</span>`;
    }

    const tags = [];
    if (ann.gear) tags.push(`GEAR ${ann.gear}`);
    if (ann.height) tags.push(`HGT ${ann.height}`);
    if (ann.terrain) tags.push(ann.terrain);
    if (ann.tcase) tags.push(ann.tcase);
    const notePreview = ann.note?.trim() || "";

    const tagRowHtml = tagged
      ? `<div class="dev-snap-tags">${tags.map(t => `<span class="dev-tag-pill">${escapeHtml(t)}</span>`).join("")}${notePreview ? `<span class="dev-note-preview">${escapeHtml(notePreview)}</span>` : ""}</div>`
      : "";

    return `
      <div class="dev-snap-card${diffs.length > 0 ? " has-diff" : ""}${tagged ? " tagged" : ""}" data-snap-id="${snap.id}" onclick="openAnnotateModal(${snap.id})">
        <div class="dev-snap-top">
          <span class="dev-snap-id">#${snap.id} &bull; ${formatSnapLocalTime(snap.timestamp_utc)}</span>
          <span class="dev-snap-badge ${tagged ? "tagged" : "untagged"}">${tagged ? "TAGGED" : "TAP TO TAG"}</span>
        </div>
        <div class="dev-snap-mid">${diffHtml}</div>
        ${tagRowHtml}
      </div>`;
  }).join("");
}

function renderDevChecklist() {
  const wrap = document.getElementById("devChecklistBody");
  const countEl = document.getElementById("devChecklistProgress");
  if (!wrap) return;

  const capturedMap = getChecklistCapturedMap();
  let totalTargets = 0;
  let capturedTargets = 0;

  const html = DEV_CHECKLIST_GROUPS.map(grp => {
    const chipsHtml = grp.targets.map(t => {
      totalTargets += 1;
      const hit = capturedMap[`${grp.category}:${t.label}`];
      if (hit) capturedTargets += 1;
      return `
        <div class="dev-check-pill${hit ? " done" : ""}">
          <span>${hit ? "&#10003;" : "&#9675;"} ${escapeHtml(t.label)}</span>
          <b>${hit ? escapeHtml(hit.hex) : escapeHtml(t.hint)}</b>
        </div>`;
    }).join("");
    return `
      <div class="dev-check-group">
        <div class="dev-check-hdr">${escapeHtml(grp.title)}</div>
        <div class="dev-check-sub">${escapeHtml(grp.confirmedText)}</div>
        <div class="dev-check-grid">${chipsHtml}</div>
      </div>`;
  }).join("");

  wrap.innerHTML = html + `
    <div class="dev-check-group">
      <div class="dev-check-hdr">T-CASE (761 22D125)</div>
      <div class="dev-check-sub" style="color:var(--accent);">&#10003; Confirmed live: 4-HI (+867 / 0x0363) &amp; 4-LO (-804 / 0xFCDC)</div>
    </div>`;

  if (countEl) {
    countEl.textContent = `${capturedTargets} / ${totalTargets} CAPTURED`;
    countEl.className = `dev-check-counter${capturedTargets === totalTargets ? " complete" : ""}`;
  }
}

function renderDevTab() {
  if (typeof DEV_TOOLS_ENABLED === "undefined" || !DEV_TOOLS_ENABLED) return;
  updateDevLiveMonitor();
  renderDevCaptureControls();
  renderDevSnapshotList();
  renderDevChecklist();
}

function initDevTab() {
  const enabled = typeof DEV_TOOLS_ENABLED !== "undefined" && Boolean(DEV_TOOLS_ENABLED);
  const navTab = document.getElementById("navTabDev");
  const pageEl = document.getElementById("page4");
  if (!enabled) {
    if (navTab) navTab.style.display = "none";
    if (pageEl) pageEl.style.display = "none";
    return;
  }
  devState.snapshots = loadDevSnapshots();
  renderDevTab();
}
