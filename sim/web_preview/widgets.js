/* ==========================================================================
 * Defender L663 Gauge Cluster — Reusable SVG & Visual Widget Builders
 *
 * Builds the OEM-style open-center analog dials, 360-deg compass dial,
 * artificial horizon roll ticks/zones, pitch ladder, and sliding compass tape.
 * ========================================================================== */

let _dialUidCounter = 0;

/* ================= L663 OPEN-CENTER ANALOG & COMPASS DIALS ================= */
function buildAnalogDialSvg(key, val, st, showDigitalInside, slotIdx = -1) {
  const idAttr = (prefix) => slotIdx >= 0 ? ` id="${prefix}_${slotIdx}"` : "";
  const m = METRICS[key];
  const cx = 162, cy = 162, rOuter = 140, rArc = 132;
  const min = m.min, max = m.max;
  const uid = `d_${++_dialUidCounter}`;

  const defsHtml = `
      <defs>
        <radialGradient id="${uid}_face" cx="50%" cy="38%" r="64%">
          <stop offset="0%" stop-color="var(--dial-face-hi)" />
          <stop offset="56%" stop-color="var(--dial-face-mid)" />
          <stop offset="100%" stop-color="var(--dial-face-lo)" />
        </radialGradient>
        <linearGradient id="${uid}_rim" x1="15%" y1="0%" x2="85%" y2="100%">
          <stop offset="0%" stop-color="var(--dial-rim-hi)" />
          <stop offset="48%" stop-color="var(--dial-rim-lo)" />
          <stop offset="100%" stop-color="var(--dial-rim-hi)" />
        </linearGradient>
      </defs>`;

  const rFace = 119;
  const dialBaseHtml = `
      <circle cx="${cx}" cy="${cy}" r="${rOuter}" fill="var(--bg)" />
      <circle cx="${cx}" cy="${cy}" r="${rFace}" fill="url(#${uid}_face)" />
      <circle cx="${cx}" cy="${cy}" r="${rOuter}" fill="none" stroke="url(#${uid}_rim)" stroke-width="2.0" />`;

  // Helper: L663 Major Tick Half-Oval (open flat outer end merged into bezel, rounded inward nose, black center, U-outline)
  const makeHalfOvalTick = (angDeg, strokeCol = "var(--text)") => {
    const yTop = cy - (rOuter - 1.0);
    const yMid = cy - (rArc - 4.0);
    const hw = 3.2;
    const ry = 4.2;
    const dFill = `M ${(cx - hw).toFixed(1)} ${yTop.toFixed(1)} L ${(cx + hw).toFixed(1)} ${yTop.toFixed(1)} L ${(cx + hw).toFixed(1)} ${yMid.toFixed(1)} A ${hw} ${ry} 0 0 1 ${(cx - hw).toFixed(1)} ${yMid.toFixed(1)} Z`;
    const dStroke = `M ${(cx + hw).toFixed(1)} ${yTop.toFixed(1)} L ${(cx + hw).toFixed(1)} ${yMid.toFixed(1)} A ${hw} ${ry} 0 0 1 ${(cx - hw).toFixed(1)} ${yMid.toFixed(1)} L ${(cx - hw).toFixed(1)} ${yTop.toFixed(1)}`;
    return `<g transform="rotate(${angDeg.toFixed(2)} ${cx} ${cy})"><path d="${dFill}" fill="var(--bg)" /><path d="${dStroke}" fill="none" stroke="${strokeCol}" stroke-width="1.75" stroke-linecap="butt" /></g>`;
  };

  // Special 360-degree L663 Open-Center Compass Dial for GPS Heading
  if (m.isCompassDial) {
    const dirs = [
      { a: 0, l: "N", c: true }, { a: 45, l: "NE", c: false },
      { a: 90, l: "E", c: true }, { a: 135, l: "SE", c: false },
      { a: 180, l: "S", c: true }, { a: 225, l: "SW", c: false },
      { a: 270, l: "W", c: true }, { a: 315, l: "NW", c: false }
    ];
    let ticks = "";
    for (let a = 0; a < 360; a += 5) {
      const isMaj = (a % 90 === 0);
      const isMed = (!isMaj && a % 45 === 0);
      const isSub = (!isMaj && !isMed && a % 15 === 0);
      if (isMaj) {
        ticks += makeHalfOvalTick(a);
      } else {
        const [x1, y1] = polarToXY(cx, cy, rArc + (isMed ? 4.0 : 2.5), a);
        const [x2, y2] = polarToXY(cx, cy, rArc - (isMed ? 6.5 : isSub ? 3.5 : 1.8), a);
        ticks += `<line x1="${x1.toFixed(1)}" y1="${y1.toFixed(1)}" x2="${x2.toFixed(1)}" y2="${y2.toFixed(1)}" stroke="var(--text)" stroke-width="${isMed ? 1.65 : 0.95}" opacity="${isMed ? 0.85 : isSub ? 0.48 : 0.28}" />`;
      }
    }
    const northHighlight = `<path d="${describeRingSector(cx, cy, 83, 117, -14, 14)}" fill="var(--red)" opacity="0.88" />`;
    const labels = dirs.map(d => {
      const [tx, ty] = polarToXY(cx, cy, 100, d.a);
      return `<text x="${tx.toFixed(1)}" y="${(ty + 6.5).toFixed(1)}" fill="var(--text)" font-size="${d.c ? 19 : 14}" font-weight="${d.c ? 500 : 400}" text-anchor="middle" opacity="${d.c ? 0.98 : 0.72}">${d.l}</text>`;
    }).join("");
    const rInnerRing = 74;
    const innerGuideHtml = `
        <circle cx="${cx}" cy="${cy}" r="${rInnerRing}" fill="none" stroke="rgba(255,255,255,0.14)" stroke-width="1.0" />
        <line x1="${cx - rInnerRing + 3}" y1="${cy}" x2="${cx - 38}" y2="${cy}" stroke="rgba(255,255,255,0.14)" stroke-width="0.9" />
        <line x1="${cx + 38}" y1="${cy}" x2="${cx + rInnerRing - 3}" y2="${cy}" stroke="rgba(255,255,255,0.14)" stroke-width="0.9" />`;
    const valid = isMetricValid(key);
    const centerHtml = !valid ? `
        <text${idAttr("centerVal")} x="${cx}" y="${cy + 6}" fill="var(--muted)" font-size="34" font-weight="300" text-anchor="middle">--</text>
        <text${idAttr("centerUnit")} x="${cx}" y="${cy + 32}" fill="var(--muted)" font-size="16" font-weight="500" letter-spacing="2" text-anchor="middle">${m.unit}</text>
      ` : showDigitalInside ? `
        <text${idAttr("centerVal")} x="${cx}" y="${cy + 14}" fill="var(--text)" font-size="48" font-weight="300" text-anchor="middle" style="font-variant-numeric:tabular-nums;">${String(normDeg(val)).padStart(3, "0")}&deg;</text>
        <text${idAttr("centerUnit")} x="${cx}" y="${cy + 38}" fill="var(--accent)" font-size="16" font-weight="500" letter-spacing="2" text-anchor="middle">${headingToCardinal(val)}</text>
      ` : `
        <text${idAttr("centerVal")} x="${cx}" y="${cy + 8}" fill="var(--muted)" font-size="22" font-weight="400" letter-spacing="3" text-anchor="middle">${headingToCardinal(val)}</text>
        <text${idAttr("centerUnit")} x="${cx}" y="${cy + 32}" fill="var(--muted)" font-size="16" font-weight="500" letter-spacing="2" text-anchor="middle"></text>
      `;
    const ptrRot = valid ? val.toFixed(1) : "0.0";
    return `
        <svg viewBox="16 16 292 292" class="dial-svg">
          ${defsHtml}
          ${dialBaseHtml}
          ${northHighlight}
          ${innerGuideHtml}
          ${ticks}
          ${labels}
          ${centerHtml}
          <g${idAttr("ptr")} transform="rotate(${ptrRot} ${cx} ${cy})" style="transition: transform 0.14s ease-out;" opacity="${valid ? 1 : 0.35}">
            <line${idAttr("ptrGlow")} x1="${cx}" y1="${cy - (rArc + 4)}" x2="${cx}" y2="${cy - rInnerRing}" stroke="#ffffff" stroke-width="6" stroke-linecap="round" opacity="${valid ? 0.18 : 0}" />
            <polygon${idAttr("ptrPoly")} points="${cx - 1.1},${cy - (rArc + 5)} ${cx + 1.1},${cy - (rArc + 5)} ${cx + 2.8},${cy - rInnerRing} ${cx - 2.8},${cy - rInnerRing}" fill="#ffffff" />
          </g>
        </svg>`;
  }

  // Build Caution & Danger zones (L663 style: restrained perimeter redline/watch bands)
  const zones = [];
  if (m.warnKey) {
    const lim = state.thresholds[m.warnKey];
    if (m.lowWarn) {
      const alertHi = Math.max(min, lim);
      const cautHi = Math.min(max, lim + m.cautionOffset);
      const hasLowSolid = alertHi > min + 1e-3;
      zones.push({ from: min, to: alertHi, kind: "alert" });
      zones.push({ from: alertHi, to: cautHi, kind: "caution", touchStart: hasLowSolid, touchEnd: false });
      if (m.highAlert !== undefined) {
        const hiAl = Math.min(max, m.highAlert);
        const normHi = Math.min(max, m.highCaution !== undefined ? m.highCaution : m.highAlert - 0.2);
        const hasHiSolid = max > hiAl + 1e-3;
        zones.push({ from: normHi, to: hiAl, kind: "caution", touchStart: false, touchEnd: hasHiSolid });
        zones.push({ from: hiAl, to: max, kind: "alert" });
      }
    } else {
      const cautLo = Math.max(min, lim + m.cautionOffset);
      const alertLo = Math.max(cautLo, Math.min(max, lim));
      const hasHiSolid = max > alertLo + 1e-3;
      zones.push({ from: cautLo, to: alertLo, kind: "caution", touchStart: false, touchEnd: hasHiSolid });
      zones.push({ from: alertLo, to: max, kind: "alert" });
    }
  } else if (m.staticCaution !== undefined && m.staticAlert !== undefined) {
    if (m.lowWarn) {
      const hasLowSolid = m.staticAlert > min + 1e-3;
      zones.push({ from: min, to: m.staticAlert, kind: "alert" });
      zones.push({ from: m.staticAlert, to: m.staticCaution, kind: "caution", touchStart: hasLowSolid, touchEnd: false });
    } else {
      const hasHiSolid = max > m.staticAlert + 1e-3;
      zones.push({ from: m.staticCaution, to: m.staticAlert, kind: "caution", touchStart: false, touchEnd: hasHiSolid });
      zones.push({ from: m.staticAlert, to: max, kind: "alert" });
    }
  }

  // Colored zones strictly BEHIND the NUMBER RING (r = 83..117), cleanly inside the all-white tick ring (r = 123..138).
  // Draw outlined caution sectors FIRST (open on any edge touching a solid sector), then solid alert sectors SECOND.
  const rZoneIn = 83;
  const rZoneOut = 117;
  let zonePaths = "";
  if (m.coldMax !== undefined && m.coldMax > min) {
    const cA1 = valToAngle(min, min, max, m.midVal);
    const cA2 = valToAngle(m.coldMax, min, max, m.midVal);
    zonePaths += `<path d="${describeRingSector(cx, cy, rZoneIn, rZoneOut, cA1, cA2)}" fill="var(--cold)" opacity="0.72" />`;
  }
  ["caution", "alert"].forEach(passKind => {
    zones.forEach(z => {
      if (z.kind !== passKind) return;
      const a1 = valToAngle(z.from, min, max, m.midVal);
      const a2 = valToAngle(z.to, min, max, m.midVal);
      if (Math.abs(a2 - a1) < 0.4) return;
      if (z.kind === "alert") {
        // L663 SOLID filled crimson sector behind the redline numerals (exact inner/outer radii [83..117])
        const sectorPath = describeRingSector(cx, cy, rZoneIn, rZoneOut, a1, a2);
        zonePaths += `<path d="${sectorPath}" fill="var(--red)" opacity="0.90" />`;
      } else {
        // L663 HOLLOW OUTLINED red sector inset by half stroke-width so its outer/inner edges sit at the EXACT same radii [83..117] as the solid sector
        const sw = 2.0;
        const halfSw = sw / 2;
        const sectorPath = describeOutlinedRingSector(cx, cy, rZoneIn + halfSw, rZoneOut - halfSw, a1, a2, !!z.touchStart, !!z.touchEnd);
        zonePaths += `<path d="${sectorPath}" fill="none" stroke="var(--red)" stroke-width="${sw}" stroke-linejoin="miter" stroke-miterlimit="3" opacity="0.95" />`;
      }
    });
  });

  const valid = isMetricValid(key);
  const isCold = (valid && m.coldMax !== undefined && val <= m.coldMax);

  // All-WHITE L663 Major / Medium / Minor tick ring (r = 124..138)
  const majorVals = m.majorTicks || [];
  const anchorVals = [];
  if (majorVals.length === 0 || majorVals[0] > min + 1e-4) anchorVals.push(min);
  majorVals.forEach(v => anchorVals.push(v));
  if (anchorVals[anchorVals.length - 1] < max - 1e-4) anchorVals.push(max);

  let ticksHtml = "";
  // Subdivide each interval between consecutive anchors into medium (midpoint) + fine minor ticks — all crisp white
  for (let seg = 0; seg < anchorVals.length - 1; seg++) {
    const v0 = anchorVals[seg];
    const v1 = anchorVals[seg + 1];
    const spanRatio = (v1 - v0) / (max - min);
    const subSteps = spanRatio < 0.08 ? 2 : (m.isOemSpeed ? 4 : 6);
    for (let k = 1; k < subSteps; k++) {
      const tv = v0 + (k / subSteps) * (v1 - v0);
      const ang = valToAngle(tv, min, max, m.midVal);
      const isMed = (subSteps >= 4 && k === subSteps / 2);
      const [x1, y1] = polarToXY(cx, cy, rArc + (isMed ? 4.2 : 2.8), ang);
      const [x2, y2] = polarToXY(cx, cy, rArc - (isMed ? 6.5 : 2.6), ang);
      ticksHtml += `<line x1="${x1.toFixed(1)}" y1="${y1.toFixed(1)}" x2="${x2.toFixed(1)}" y2="${y2.toFixed(1)}" stroke="var(--text)" stroke-width="${isMed ? 1.65 : 0.95}" opacity="${isMed ? 0.88 : 0.42}" />`;
    }
  }
  // Clean white end-of-scale medium ticks when min/max aren't numbered major ticks (e.g. 0 on OEM Speed)
  [min, max].forEach(ev => {
    if (!majorVals.includes(ev)) {
      const ang = valToAngle(ev, min, max, m.midVal);
      const [x1, y1] = polarToXY(cx, cy, rArc + 4.2, ang);
      const [x2, y2] = polarToXY(cx, cy, rArc - 7.0, ang);
      ticksHtml += `<line x1="${x1.toFixed(1)}" y1="${y1.toFixed(1)}" x2="${x2.toFixed(1)}" y2="${y2.toFixed(1)}" stroke="var(--text)" stroke-width="1.8" opacity="0.90" />`;
    }
  });

  // Major numbered ticks: half-oval (white, or red at OEM speed accents 30 & 70) + crisp WHITE numerals over colored ring
  const labelsHtml = majorVals.map(tv => {
    const ang = valToAngle(tv, min, max, m.midVal);
    const [tx, ty] = polarToXY(cx, cy, 100, ang);
    const tickStroke = (m.redMajorTicks && m.redMajorTicks.includes(tv)) ? "var(--red)" : "var(--text)";
    return `
        ${makeHalfOvalTick(ang, tickStroke)}
        <text x="${tx.toFixed(1)}" y="${(ty + 6.5).toFixed(1)}" fill="var(--text)" font-size="18.5" font-weight="400" text-anchor="middle" opacity="0.98">${tv}</text>`;
  }).join("");

  // Signature L663 thin inner circle with partial horizontal framing line (bottom cutout left clean & empty)
  const rInnerRing = 74;
  const hGap = showDigitalInside ? 44 : 30;
  const innerGuideHtml = `
      <circle cx="${cx}" cy="${cy}" r="${rInnerRing}" fill="none" stroke="rgba(255,255,255,0.14)" stroke-width="1.0" />
      <line x1="${cx - rInnerRing + 3}" y1="${cy}" x2="${cx - hGap}" y2="${cy}" stroke="rgba(255,255,255,0.14)" stroke-width="0.9" />
      <line x1="${cx + hGap}" y1="${cy}" x2="${cx + rInnerRing - 3}" y2="${cy}" stroke="rgba(255,255,255,0.14)" stroke-width="0.9" />`;

  // Signature L663 Open-Center Floating Rim-Only Pointer (cyan cold, white normal, hollow red-outlined warn, solid red danger)
  const needleAngle = valid ? valToAngle(val, min, max, m.midVal) : -135;
  const pointerInner = rInnerRing;
  const ptrPts = `${cx - 1.2},${cy - (rArc + 5)} ${cx + 1.2},${cy - (rArc + 5)} ${cx + 3.0},${cy - pointerInner} ${cx - 3.0},${cy - pointerInner}`;
  const solidPtrCol = st === "alert" ? "var(--red)" : isCold ? "var(--cold)" : "#ffffff";
  const glowOp = (!valid || st === "caution") ? 0 : (st === "alert" ? 0.30 : 0.18);
  const polyFill = (!valid) ? "#ffffff" : (st === "caution" ? "var(--bg)" : solidPtrCol);
  const polyStroke = (valid && st === "caution") ? ` stroke="var(--red)" stroke-width="2.0" stroke-linejoin="round"` : "";
  const pointerHtml = `
      <g${idAttr("ptr")} transform="rotate(${needleAngle.toFixed(2)} ${cx} ${cy})" style="transition: transform 0.14s ease-out;" opacity="${valid ? 1 : 0.35}">
        <line${idAttr("ptrGlow")} x1="${cx}" y1="${cy - (rArc + 4)}" x2="${cx}" y2="${cy - pointerInner}" stroke="${solidPtrCol}" stroke-width="6" stroke-linecap="round" opacity="${glowOp}" />
        <polygon${idAttr("ptrPoly")} points="${ptrPts}" fill="${polyFill}"${polyStroke} />
      </g>`;

  // Open-center content: pure unit in Pure Analog mode, OR sleek thin-stroke L663 digital readout in + Digits mode
  const valueColor = (st === "alert" || st === "caution") ? "var(--red)" : isCold ? "var(--cold)" : "var(--text)";
  const centerHtml = !valid ? `
      <text${idAttr("centerVal")} x="${cx}" y="${cy + 6}" fill="var(--muted)" font-size="34" font-weight="300" text-anchor="middle">--</text>
      <text${idAttr("centerUnit")} x="${cx}" y="${cy + 32}" fill="var(--muted)" font-size="17" font-weight="500" letter-spacing="2" text-anchor="middle">${m.unit}</text>
    ` : showDigitalInside ? `
      <text${idAttr("centerVal")} x="${cx}" y="${cy + 14}" fill="${valueColor}" font-size="52" font-weight="300" text-anchor="middle" style="font-variant-numeric:tabular-nums;">${val.toFixed(m.decimals)}</text>
      <text${idAttr("centerUnit")} x="${cx}" y="${cy + 38}" fill="var(--muted)" font-size="17" font-weight="500" letter-spacing="2" text-anchor="middle">${m.unit}</text>
    ` : `
      <text${idAttr("centerVal")} x="${cx}" y="${cy + 9}" fill="var(--muted)" font-size="24" font-weight="400" letter-spacing="2.5" text-anchor="middle" opacity="0.88">${m.unit}</text>
      <text${idAttr("centerUnit")} x="${cx}" y="${cy + 32}" fill="var(--muted)" font-size="17" font-weight="500" letter-spacing="2" text-anchor="middle"></text>
    `;

  return `
      <svg viewBox="16 16 292 292" class="dial-svg">
        ${defsHtml}
        ${dialBaseHtml}
        ${innerGuideHtml}
        ${zonePaths}
        ${ticksHtml}
        ${labelsHtml}
        ${centerHtml}
        ${pointerHtml}
      </svg>`;
}

/* ================= ARTIFICIAL HORIZON & COMPASS TAPE WIDGETS ================= */
function initHorizonTicks() {
  const g = document.getElementById("rollTicks");
  const cx = 230, cy = 230, rOuter = 234;
  let html = "";

  // Open-ended half-oval major tick (flat outer end merged into bezel, rounded inward nose, black interior, U-outline)
  const makeHorizonHalfOval = (angDeg, strokeCol = "var(--text)") => {
    const yTop = cy - (rOuter - 1.2);
    const yMid = cy - 219.0;
    const hw = 4.2;
    const ry = 5.4;
    const dFill = `M ${(cx - hw).toFixed(1)} ${yTop.toFixed(1)} L ${(cx + hw).toFixed(1)} ${yTop.toFixed(1)} L ${(cx + hw).toFixed(1)} ${yMid.toFixed(1)} A ${hw} ${ry} 0 0 1 ${(cx - hw).toFixed(1)} ${yMid.toFixed(1)} Z`;
    const dStroke = `M ${(cx + hw).toFixed(1)} ${yTop.toFixed(1)} L ${(cx + hw).toFixed(1)} ${yMid.toFixed(1)} A ${hw} ${ry} 0 0 1 ${(cx - hw).toFixed(1)} ${yMid.toFixed(1)} L ${(cx - hw).toFixed(1)} ${yTop.toFixed(1)}`;
    return `<g transform="rotate(${angDeg.toFixed(2)} ${cx} ${cy})"><path d="${dFill}" fill="var(--bg)" /><path d="${dStroke}" fill="none" stroke="${strokeCol}" stroke-width="2.0" stroke-linecap="butt" /></g>`;
  };

  // Major (15 deg half-oval, with red 0 deg top marker), Medium (5 deg), and Minor (2.5 deg) ticks inside the pure-black outer ring
  for (let step = -18; step <= 18; step++) {
    const a = step * 2.5;
    const isMajor = (step % 6 === 0);         // 0, ±15, ±30, ±45
    const isMed   = (!isMajor && step % 2 === 0); // ±5, ±10, ±20, ±25, ±35, ±40
    if (isMajor) {
      html += makeHorizonHalfOval(a, a === 0 ? "var(--red)" : "var(--text)");
      const [lx, ly] = polarToXY(cx, cy, 191, a);
      const lbl = a === 0 ? "0°" : `${Math.abs(a)}°`;
      html += `<text x="${lx.toFixed(1)}" y="${(ly + 6.5).toFixed(1)}" fill="var(--text)" font-size="18" font-weight="400" text-anchor="middle" opacity="0.98">${lbl}</text>`;
    } else {
      const [x1, y1] = polarToXY(cx, cy, isMed ? 231 : 229, a);
      const [x2, y2] = polarToXY(cx, cy, isMed ? 217 : 222, a);
      html += `<line x1="${x1.toFixed(1)}" y1="${y1.toFixed(1)}" x2="${x2.toFixed(1)}" y2="${y2.toFixed(1)}" stroke="var(--text)" stroke-width="${isMed ? 1.8 : 1.0}" opacity="${isMed ? 0.88 : 0.42}" />`;
    }
  }
  g.innerHTML = html;
}

function renderPitchLadder() {
  const g = document.getElementById("pitchLadder");
  const cx = 230, cy = 230, pxPerDeg = 3.5;
  const lim = Math.min(45, Math.max(8, state.thresholds.pitch));
  const caut = Math.max(0, lim - 6);
  const bandHalfW = 94;
  let html = "";

  // 1. Colored Pitch Zones BEHIND crisp white pitch bars & numerals:
  //    Outlined red Warn band (inset by sw/2) + Solid crimson Danger band at exact same outer width
  [-1, 1].forEach(sgn => {
    if (lim > caut && caut >= 1) {
      const sw = 2.0, h = sw / 2;
      const yA = cy - sgn * caut * pxPerDeg;
      const yB = cy - sgn * lim * pxPerDeg;
      const yTop = Math.min(yA, yB) + h;
      const rectH = Math.max(0, Math.abs(yB - yA) - sw);
      if (rectH > 0.5) {
        html += `<rect x="${cx - bandHalfW + h}" y="${yTop.toFixed(1)}" width="${(bandHalfW * 2 - sw).toFixed(1)}" height="${rectH.toFixed(1)}" fill="none" stroke="var(--red)" stroke-width="${sw}" />`;
      }
    }
    if (lim < 45) {
      const yA = cy - sgn * lim * pxPerDeg;
      const yB = cy - sgn * 45 * pxPerDeg;
      const yTop = Math.min(yA, yB);
      const rectH = Math.abs(yB - yA);
      html += `<rect x="${cx - bandHalfW}" y="${yTop.toFixed(1)}" width="${bandHalfW * 2}" height="${rectH.toFixed(1)}" fill="var(--red)" opacity="0.82" />`;
    }
  });

  // 2. All-WHITE pitch ladder ticks & crisp white numerals on top of the colored zones
  for (let deg = -45; deg <= 45; deg += 5) {
    if (deg === 0) continue;
    const adeg = Math.abs(deg);
    const isMajor = (adeg % 10 === 0 || adeg === 45);
    const y = cy - deg * pxPerDeg;
    const hw = isMajor ? 52 : 24;
    const sw = isMajor ? 2.0 : 1.3;
    const op = isMajor ? 0.95 : 0.62;
    html += `<line x1="${cx - hw}" y1="${y.toFixed(1)}" x2="${cx + hw}" y2="${y.toFixed(1)}" stroke="var(--text)" stroke-width="${sw}" stroke-opacity="${op}" />`;
    if (isMajor) {
      const lx = 74;
      html += `<text x="${cx - lx}" y="${(y + 5.5).toFixed(1)}" fill="var(--text)" font-size="15.5" font-weight="400" text-anchor="middle" opacity="0.98">${adeg}</text>`;
      html += `<text x="${cx + lx}" y="${(y + 5.5).toFixed(1)}" fill="var(--text)" font-size="15.5" font-weight="400" text-anchor="middle" opacity="0.98">${adeg}</text>`;
    }
  }
  g.innerHTML = html;
}

function renderRollZones() {
  const g = document.getElementById("rollZones");
  const cx = 230, cy = 230;
  // Strictly BEHIND the Roll Number Ring (r = 176..205), cleanly inside the pure-black tick ring (r = 208..234)
  const rIn = 176, rOut = 205, sw = 2.0, h = sw / 2;
  const lim = Math.min(45, Math.max(8, state.thresholds.roll));
  const caut = Math.max(0, lim - 6);
  const hasRollSolid = lim < 44.5;
  g.innerHTML = `
      <path d="${describeOutlinedRingSector(cx, cy, rIn + h, rOut - h, -lim, -caut, hasRollSolid, false)}" fill="none" stroke="var(--red)" stroke-width="${sw}" stroke-linejoin="miter" stroke-miterlimit="3" opacity="0.95" />
      <path d="${describeOutlinedRingSector(cx, cy, rIn + h, rOut - h, caut, lim, false, hasRollSolid)}" fill="none" stroke="var(--red)" stroke-width="${sw}" stroke-linejoin="miter" stroke-miterlimit="3" opacity="0.95" />
      <path d="${describeRingSector(cx, cy, rIn, rOut, -45, -lim)}" fill="var(--red)" opacity="0.90" />
      <path d="${describeRingSector(cx, cy, rIn, rOut, lim, 45)}" fill="var(--red)" opacity="0.90" />
    `;
}

function initCompassTape() {
  const labels = { 0: "N", 45: "NE", 90: "E", 135: "SE", 180: "S", 225: "SW", 270: "W", 315: "NW" };
  let html = "";
  for (let wrap = 0; wrap < 3; wrap++) {
    for (let d = 0; d < 360; d += 15) {
      const lbl = labels[d] || (d % 30 === 0 ? d : "·");
      const isCard = !!labels[d];
      html += `<span class="compass-tick ${isCard ? "cardinal" : ""}">${lbl}</span>`;
    }
  }
  document.getElementById("compassTape").innerHTML = html;
}
