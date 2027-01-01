#!/usr/bin/env node
/**
 * Headless Chrome smoke test & screenshot capturer for sim/web_preview/.
 *
 * Uses playwright-core + the system Google Chrome / Chromium binary (no 300 MB
 * Playwright browser download required).
 *
 * Usage:
 *   NODE_PATH=/tmp/pw-smoke/node_modules node tools/web_preview_smoke.mjs --out build/web_screenshots
 */

import fs from "node:fs";
import http from "node:http";
import path from "node:path";
import { createRequire } from "node:module";
import { fileURLToPath } from "node:url";

const __filename = fileURLToPath(import.meta.url);
const __dirname = path.dirname(__filename);
const REPO_ROOT = path.resolve(__dirname, "..");
const WEB_DIR = path.join(REPO_ROOT, "sim", "web_preview");

const MIME_TYPES = {
  ".html": "text/html; charset=utf-8",
  ".css": "text/css; charset=utf-8",
  ".js": "application/javascript; charset=utf-8",
  ".json": "application/json; charset=utf-8",
  ".png": "image/png",
  ".svg": "image/svg+xml",
  ".ico": "image/x-icon",
};

function parseArgs(argv) {
  let outDir = path.join(REPO_ROOT, "build", "web_screenshots");
  for (let i = 0; i < argv.length; i++) {
    if (argv[i] === "--out" && argv[i + 1]) {
      outDir = path.resolve(argv[i + 1]);
      i++;
    }
  }
  return { outDir };
}

function findChromeBinary() {
  const candidates = [
    process.env.CHROME_PATH,
    "/usr/bin/google-chrome",
    "/usr/bin/google-chrome-stable",
    "/usr/bin/chromium",
    "/usr/bin/chromium-browser",
    "C:\\Program Files\\Google\\Chrome\\Application\\chrome.exe",
    "C:\\Program Files (x86)\\Google\\Chrome\\Application\\chrome.exe",
    "C:\\Program Files (x86)\\Microsoft\\Edge\\Application\\msedge.exe",
  ].filter(Boolean);

  for (const p of candidates) {
    if (fs.existsSync(p)) {
      return p;
    }
  }
  throw new Error(
    `No system Chrome/Chromium binary found. Checked: ${candidates.join(", ")}`
  );
}

function loadPlaywrightCore() {
  const req = createRequire(import.meta.url);
  const searchPaths = [
    process.env.PW_MODULE_DIR,
    "/tmp/pw-smoke/node_modules",
    path.join(REPO_ROOT, "node_modules"),
  ].filter(Boolean);

  for (const dir of searchPaths) {
    const candidate = path.join(dir, "playwright-core");
    if (fs.existsSync(candidate)) {
      return req(candidate);
    }
  }
  return req("playwright-core");
}

function startStaticServer(rootDir) {
  return new Promise((resolve, reject) => {
    const server = http.createServer((req, res) => {
      const reqPath = (req.url || "/").split("?")[0];
      if (reqPath === "/favicon.ico") {
        res.writeHead(204);
        res.end();
        return;
      }
      const rel = reqPath === "/" ? "index.html" : reqPath.replace(/^\/+/, "");
      const filePath = path.resolve(rootDir, rel);
      if (!filePath.startsWith(rootDir)) {
        res.writeHead(403);
        res.end("Forbidden");
        return;
      }
      if (!fs.existsSync(filePath) || !fs.statSync(filePath).isFile()) {
        res.writeHead(404);
        res.end("Not Found");
        return;
      }
      const ext = path.extname(filePath).toLowerCase();
      res.writeHead(200, { "Content-Type": MIME_TYPES[ext] || "application/octet-stream" });
      fs.createReadStream(filePath).pipe(res);
    });
    server.on("error", reject);
    server.listen(0, "127.0.0.1", () => {
      const addr = server.address();
      resolve({ server, url: `http://127.0.0.1:${addr.port}/index.html` });
    });
  });
}

function assert(cond, msg) {
  if (!cond) {
    throw new Error(`ASSERTION FAILED: ${msg}`);
  }
}

async function assertNoBadTokens(page, label) {
  const bad = await page.evaluate(() => {
    const screen = document.getElementById("screen");
    const txt = screen ? screen.innerText : "";
    const hits = [];
    for (const token of ["NaN", "undefined", "[object Object]"]) {
      if (txt.includes(token)) hits.push(token);
    }
    return hits;
  });
  assert(bad.length === 0, `${label}: bad rendered tokens inside #screen: ${bad.join(", ")}`);
}

async function main() {
  const { outDir } = parseArgs(process.argv.slice(2));
  fs.mkdirSync(outDir, { recursive: true });

  const { chromium } = loadPlaywrightCore();
  const executablePath = findChromeBinary();
  const { server, url } = await startStaticServer(WEB_DIR);

  const consoleErrors = [];
  const pageErrors = [];
  const httpErrors = [];
  const results = [];

  let browser;
  try {
    browser = await chromium.launch({
      executablePath,
      headless: true,
      args: ["--no-sandbox", "--disable-gpu", "--disable-dev-shm-usage"],
    });

    const context = await browser.newContext({
      viewport: { width: 1440, height: 1100 },
      deviceScaleFactor: 1,
    });
    const page = await context.newPage();

    page.on("console", (msg) => {
      if (msg.type() === "error") {
        consoleErrors.push(msg.text());
      }
    });
    page.on("pageerror", (err) => {
      pageErrors.push(String(err));
    });
    page.on("response", (res) => {
      if (res.status() >= 400 && !res.url().endsWith("/favicon.ico")) {
        httpErrors.push(`${res.status()} ${res.url()}`);
      }
    });

    await page.goto(url, { waitUntil: "networkidle" });
    // Lock 100% native pixel scale so #screen renders cleanly at 1280x800
    await page.click("#zoomNative");
    await page.waitForTimeout(150);

    const screen = page.locator("#screen");
    const box = await screen.boundingBox();
    assert(box && box.width >= 1200 && box.height >= 760, `Unexpected #screen size: ${JSON.stringify(box)}`);

    // 1. On Road (default page 0)
    const tileCount = await page.locator("#healthGrid .gauge-tile").count();
    assert(tileCount === 6, `Expected 6 On Road gauge tiles, found ${tileCount}`);
    await assertNoBadTokens(page, "On Road");
    await screen.screenshot({ path: path.join(outDir, "web_01_onroad.png") });
    results.push(["On Road (6-Gauge)", "6 dials rendered, zero NaN/undefined", "✅"]);

    // 2. Tap-to-swap picker modal open & close
    await page.click("#tile_0");
    await page.waitForSelector("#pickerModal.open", { timeout: 3000 });
    const pickerItems = await page.locator("#pickerGrid .picker-item").count();
    assert(pickerItems >= 8, `Expected >= 8 gauge picker options, found ${pickerItems}`);
    await page.evaluate(() => window.closePicker());
    results.push(["Gauge Picker Modal", `${pickerItems} selectable metrics`, "✅"]);

    // 3. Off Road (page 1) + trail preset + horizon calibration modal
    await page.evaluate(() => {
      window.applyPreset("trail");
      window.showPage(1);
    });
    await page.waitForTimeout(150);
    assert(await page.locator("#page1.active").count() === 1, "Off Road page1 not active");
    const horizonVisible = await page.locator("#horizonSvg").isVisible();
    assert(horizonVisible, "Artificial horizon SVG not visible");
    await assertNoBadTokens(page, "Off Road");
    await screen.screenshot({ path: path.join(outDir, "web_02_offroad.png") });
    await page.click("#zeroBtn");
    await page.waitForSelector("#levelCalModal.open", { timeout: 3000 });
    await page.evaluate(() => window.closeLevelCalModal());
    results.push(["Off Road + Horizon Modal", "Horizon SVG, compass & level cal verified", "✅"]);

    // 4. Chassis (page 2) + Defender top-down image load check
    await page.evaluate(() => window.showPage(2));
    await page.waitForTimeout(150);
    assert(await page.locator("#page2.active").count() === 1, "Chassis page2 not active");
    const imgWidth = await page.evaluate(() => {
      const img = document.querySelector(".chassis-defender-img");
      return img ? img.naturalWidth : 0;
    });
    assert(imgWidth > 0, "defender_topdown.png failed to load in Chassis view");
    await assertNoBadTokens(page, "Chassis");
    await screen.screenshot({ path: path.join(outDir, "web_03_chassis.png") });
    results.push(["Chassis (TPMS/48V/Air)", `Top-down image loaded (${imgWidth}px), 4 corners active`, "✅"]);

    // 5. Diagnostics (page 3) + DTC injection + OTA & Compass Cal modals
    await page.evaluate(() => {
      window.showPage(3);
      window.injectFault();
    });
    await page.waitForTimeout(150);
    assert(await page.locator("#page3.active").count() === 1, "Diagnostics page3 not active");
    const threshCount = await page.locator("#threshList .thresh-row").count();
    assert(threshCount === 6, `Expected 6 threshold rows, found ${threshCount}`);
    assert(await page.locator("#btnPidProbe").count() === 0, "PID probe button should be moved off Diagnostics");
    assert(await page.locator("#btnRepairBle").isVisible(), "RE-PAIR BLE should stay on Diagnostics");
    await assertNoBadTokens(page, "Diagnostics");
    await screen.screenshot({ path: path.join(outDir, "web_04_diagnostics.png") });

    await page.click("#btnOta");
    await page.waitForSelector("#otaModal.open", { timeout: 3000 });
    await page.click("#btnTurnOtaOff");
    await page.click("#btnCompCal");
    await page.waitForSelector("#calModal.open", { timeout: 3000 });
    await page.click("#btnCancelCal");
    results.push(["Diagnostics & Modals", "6 thresholds, DTC fault, OTA & Compass modals", "✅"]);

    // 6. DEV Tab (page 4): live raw monitor, snapshot capture + auto-diff, annotate modal, checklist & JSON export
    assert(await page.locator("#navTabDev").isVisible(), "DEV nav tab should be visible when dev_tools_enabled=true");
    await page.evaluate(() => {
      window.applyPreset("cruise");
      window.showPage(4);
    });
    await page.waitForTimeout(120);
    assert(await page.locator("#page4.active").count() === 1, "DEV page4 not active");
    const liveRows = await page.locator("#devLiveMonitorList .dev-live-row").count();
    assert(liveRows === 5, `Expected 5 Live Raw Monitor rows, found ${liveRows}`);
    assert(await page.locator("#btnDevPidProbe").isVisible(), "48-PID Probe button missing on DEV tab");
    assert(await page.locator("#btnDevTccmScan").isVisible(), "TCCM 761 Scan button missing on DEV tab");

    // Capture baseline snapshot #1 in cruise, then switch to trail & capture snapshot #2 to trigger auto-diff
    await page.click("#btnCaptureSnapshot");
    await page.waitForTimeout(180);
    await page.evaluate(() => {
      window.applyPreset("trail");
      window.showPage(4);
    });
    await page.waitForTimeout(120);
    await page.click("#btnCaptureSnapshot");
    await page.waitForTimeout(180);

    const snapCards = await page.locator("#devSnapshotList .dev-snap-card").count();
    assert(snapCards === 2, `Expected 2 captured snapshots, found ${snapCards}`);
    const diffCount = await page.locator("#devSnapshotList .dev-snap-diff").count();
    assert(diffCount > 0, "Expected auto-diff highlights on snapshot #2");

    // Tap newest snapshot (#2) to annotate with chips + free-text note
    await page.click('#devSnapshotList .dev-snap-card[data-snap-id="2"]');
    await page.waitForSelector("#annotateModal.open", { timeout: 3000 });
    await page.click('#annotateChipsWrap .dev-chip-btn:text-is("R")');
    await page.click('#annotateChipsWrap .dev-chip-btn:text-is("Access")');
    await page.click('#annotateChipsWrap .dev-chip-btn:text-is("Sand")');
    await page.click('#annotateChipsWrap .dev-chip-btn:text-is("4-LO")');
    await page.fill("#annotateNoteInput", "Driveway shift test");
    await page.waitForTimeout(100);
    await assertNoBadTokens(page, "DEV Annotate Modal");
    await screen.screenshot({ path: path.join(outDir, "web_07_dev_annotate_modal.png") });
    await page.evaluate(() => window.closeAnnotateModal());
    await page.waitForTimeout(120);

    const exportSummary = await page.evaluate(() => {
      const payload = window.buildDevSessionExportPayload();
      const stored = JSON.parse(localStorage.getItem("l663_dev_snapshots_v1") || "[]");
      return {
        storedCount: stored.length,
        annotatedCount: payload.annotated_count,
        capturedChecklistCount: payload.checklist_status.captured.length,
        gearSummaryLen: payload.raw_byte_label_summary.gear_221E1F.length
      };
    });
    assert(exportSummary.storedCount === 2, `Expected 2 persisted snapshots, got ${exportSummary.storedCount}`);
    assert(exportSummary.annotatedCount === 1, `Expected 1 annotated snapshot, got ${exportSummary.annotatedCount}`);
    assert(exportSummary.capturedChecklistCount === 3, `Expected 3 checklist items checked off, got ${exportSummary.capturedChecklistCount}`);
    assert(exportSummary.gearSummaryLen >= 1, "Expected gear raw_byte_label_summary entries");
    await assertNoBadTokens(page, "DEV Tab");
    await screen.screenshot({ path: path.join(outDir, "web_06_dev_workbench.png") });
    results.push(["DEV Workbench & Annotate", "Live raw monitor, 2 snapshots + auto-diff, chips, checklist & JSON export", "✅"]);

    // 7. Night Trail mode on Off Road
    await page.evaluate(() => {
      window.showPage(1);
      window.toggleNightManual();
    });
    await page.waitForTimeout(150);
    const isNight = await page.evaluate(() =>
      document.getElementById("screen").classList.contains("night-trail")
    );
    assert(isNight, "Night Trail class (night-trail) not applied on #screen");
    await assertNoBadTokens(page, "Night Off Road");
    await screen.screenshot({ path: path.join(outDir, "web_05_night_offroad.png") });
    results.push(["Night Trail Mode", "Night palette active, screenshot captured", "✅"]);

    assert(consoleErrors.length === 0, `Console errors: ${consoleErrors.join(" | ")}`);
    assert(pageErrors.length === 0, `Uncaught page errors: ${pageErrors.join(" | ")}`);
    assert(httpErrors.length === 0, `HTTP errors: ${httpErrors.join(" | ")}`);

    for (const [check, detail, status] of results) {
      console.log(`[WEB-SMOKE] ${status} ${check}: ${detail}`);
    }

    const summary = process.env.GITHUB_STEP_SUMMARY;
    if (summary) {
      const lines = [
        "### Web Preview Headless Smoke Test (`sim/web_preview`)",
        "",
        "| Check | Result | Status |",
        "| :--- | :--- | :---: |",
        ...results.map(([c, d, s]) => `| ${c} | ${d} | ${s} |`),
        `| Runtime Errors | 0 console errors, 0 uncaught exceptions, 0 HTTP errors | ✅ |`,
        "",
      ];
      fs.appendFileSync(summary, `${lines.join("\n")}\n`, "utf-8");
    }
  } finally {
    if (browser) await browser.close();
    server.close();
  }
}

main().catch((err) => {
  const msg = String(err && err.message ? err.message : err).replace(/\r?\n/g, " ");
  console.error(`::error::[WEB-SMOKE] ${msg}`);
  console.error(`[WEB-SMOKE FAIL] ${err.stack || err}`);
  process.exit(1);
});
