#!/usr/bin/env python3
"""
Cross-Language Specification Parity Tests for Defender L663 Gauge Cluster.

Enforces zero drift between `spec/cluster_config.json` and all software targets:
  1. Generated config targets emitted by `tools/gen_config.py`:
     - `ui/generated_config.h` (LVGL C + ESP32-P4 firmware)
     - `android/app/src/main/java/com/defenderl663/gauge/GeneratedClusterConfig.kt`
     - `sim/web_preview/generated_config.js`
     - `tools/generated_probe_config.py`
  2. Hand-authored C/Kotlin enum types & build version stamps (`build.gradle.kts`,
     `firmware/CMakeLists.txt`, `index.html`)
  3. Python bench tools (`tools/p400_pid_probe.py`, `tools/ble_elm327_mock.py`)

Discovered automatically by `python -m unittest discover -s tests -v` in CI.
"""

from __future__ import annotations

import json
import re
import sys
import unittest
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[1]
SPEC_PATH = REPO_ROOT / "spec" / "cluster_config.json"

sys.path.insert(0, str(REPO_ROOT / "tools"))
import ble_elm327_mock as elm_mock  # noqa: E402
import gen_config  # noqa: E402
import p400_pid_probe as py_probe  # noqa: E402

_C_STRING_OR_COMMENT_RE = re.compile(
    r'"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'|//[^\n]*|/\*[\s\S]*?\*/'
)


def _read(rel: str) -> str:
    return (REPO_ROOT / rel).read_text(encoding="utf-8")


def _strip_c_comments(text: str) -> str:
    return _C_STRING_OR_COMMENT_RE.sub(
        lambda m: m.group(0) if m.group(0)[0] in ('"', "'") else "",
        text,
    )


def _extract_balanced(text: str, open_idx: int, open_ch: str, close_ch: str) -> str:
    assert text[open_idx] == open_ch
    depth = 0
    in_str: str | None = None
    i = open_idx
    n = len(text)
    while i < n:
        ch = text[i]
        if in_str:
            if ch == "\\":
                i += 2
                continue
            if ch == in_str:
                in_str = None
            i += 1
            continue
        if ch in ('"', "'"):
            in_str = ch
        elif ch == open_ch:
            depth += 1
        elif ch == close_ch:
            depth -= 1
            if depth == 0:
                return text[open_idx : i + 1]
        i += 1
    raise ValueError(f"Unclosed {open_ch}...{close_ch} starting at {open_idx}")


class TestClusterConfigParity(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.spec = json.loads(SPEC_PATH.read_text(encoding="utf-8"))
        cls.c_telem = _read("ui/telemetry.h")
        cls.c_logic_h = _read("ui/defender_logic.h")
        cls.c_logic = _read("ui/defender_logic.c")
        cls.c_obd_h = _read("firmware/main/obd_protocol.h")
        cls.c_obd = _read("firmware/main/obd_protocol.c")
        cls.kt_obd = _read("android/app/src/main/java/com/defenderl663/gauge/ObdProtocol.kt")
        cls.web_html = _read("sim/web_preview/index.html")
        cls.android_gradle = _read("android/app/build.gradle.kts")
        cls.fw_cmake = _read("firmware/CMakeLists.txt")

    def test_generated_config_files_are_up_to_date(self) -> None:
        expected_outputs = gen_config.build_outputs(self.spec)
        self.assertEqual(len(expected_outputs), 4)
        for path, expected_content in expected_outputs.items():
            rel = path.relative_to(REPO_ROOT).as_posix()
            self.assertTrue(path.is_file(), f"Missing generated file: {rel}")
            actual_content = path.read_text(encoding="utf-8")
            self.assertEqual(
                actual_content,
                expected_content,
                f"{rel} is out of sync with spec/cluster_config.json — run `python tools/gen_config.py`",
            )

    def test_spec_self_invariants(self) -> None:
        metric_keys = [m["key"] for m in self.spec["metrics"]]
        metric_enums = [m["c_enum"] for m in self.spec["metrics"]]
        self.assertEqual(len(metric_keys), len(set(metric_keys)), "Duplicate metric keys")
        self.assertEqual(len(metric_enums), len(set(metric_enums)), "Duplicate metric c_enums")

        thresh_keys = [t["key"] for t in self.spec["thresholds"]]
        thresh_enums = [t["c_enum"] for t in self.spec["thresholds"]]
        self.assertEqual(len(thresh_keys), len(set(thresh_keys)), "Duplicate threshold keys")
        self.assertEqual(len(thresh_enums), len(set(thresh_enums)), "Duplicate threshold c_enums")

        metrics_by_key = {m["key"]: m for m in self.spec["metrics"]}
        thresh_by_key = {t["key"]: t for t in self.spec["thresholds"]}

        self.assertEqual(len(self.spec["factory_slots"]), 6)
        for slot in self.spec["factory_slots"]:
            self.assertIn(slot, metrics_by_key)

        for t in self.spec["thresholds"]:
            self.assertLessEqual(t["min_bound"], t["default"])
            self.assertLessEqual(t["default"], t["max_bound"])
            self.assertGreater(t["step"], 0)

        for m in self.spec["metrics"]:
            self.assertLess(m["min"], m["max"])
            if "cold_max" in m:
                self.assertGreater(m["cold_max"], m["min"])
                self.assertLess(m["cold_max"], m["max"])
            if "mid_val" in m:
                self.assertGreater(m["mid_val"], m["min"])
                self.assertLess(m["mid_val"], m["max"])
            if "major_ticks" in m:
                ticks = m["major_ticks"]
                self.assertEqual(ticks, sorted(ticks))
                self.assertEqual(len(ticks), len(set(ticks)))
                for tv in ticks:
                    self.assertGreaterEqual(tv, m["min"])
                    self.assertLessEqual(tv, m["max"])
            if "red_major_ticks" in m:
                self.assertTrue(set(m["red_major_ticks"]).issubset(set(m["major_ticks"])))
            if "warn_key" in m:
                self.assertIn(m["warn_key"], thresh_by_key)
            if "high_caution" in m and "high_alert" in m:
                self.assertLess(m["high_caution"], m["high_alert"])
            if "static_caution" in m and "static_alert" in m:
                if m.get("low_warn"):
                    self.assertGreater(m["static_caution"], m["static_alert"])
                else:
                    self.assertLess(m["static_caution"], m["static_alert"])

        probe_pairs = {(p["header"], p["command"]) for p in self.spec["p400_probe_list"]}
        for entry in self.spec["obd_poll_table"]:
            self.assertIn(entry["metric_key"], metrics_by_key)
            self.assertEqual(entry["c_metric_enum"], metrics_by_key[entry["metric_key"]]["c_enum"])
            self.assertEqual(len(entry["can_header"]), 3)
            base_cmd = entry["command"][:4] if entry["command"].startswith("01") else entry["command"]
            self.assertIn((entry["can_header"], base_cmd), probe_pairs)

        for entry in self.spec["obd_ext_poll_table"]:
            self.assertEqual(entry["c_slot"], f"OBD_EXT_{entry['kt_slot']}")
            self.assertEqual(len(entry["can_header"]), 3)
            self.assertIn(entry["tier"], (1, 2))
            self.assertIn((entry["can_header"], entry["command"]), probe_pairs)

        enums = self.spec["obd_signal_enums"]
        for name in ("gear", "susp_height", "terrain_mode"):
            raws = [int(v["raw_hex"], 16) for v in enums[name]["values"]]
            self.assertEqual(len(raws), len(set(raws)), f"Duplicate raw_hex in obd_signal_enums.{name}")

        self.assertIsInstance(self.spec.get("dev_tools_enabled"), bool)
        snaps = self.spec.get("signal_snapshot_list", [])
        self.assertGreaterEqual(len(snaps), 6)
        snap_pairs = [(s["header"], s["command"]) for s in snaps]
        self.assertEqual(len(snap_pairs), len(set(snap_pairs)), "Duplicate signal_snapshot_list entries")
        for s in snaps:
            self.assertEqual(len(s["header"]), 3)
            self.assertRegex(s["command"], r"^22[0-9A-Fa-f]{4}$")

    def test_app_version_parity_across_all_targets(self) -> None:
        app_ver = self.spec["app_version"]
        ver_code = self.spec["version_code"]
        self.assertRegex(app_ver, r"^\d+\.\d+(?:\.\d+)?$")
        self.assertIsInstance(ver_code, int)
        self.assertGreaterEqual(ver_code, 1)

        self.assertIn(f'id="appVersionStatus">v{app_ver}<', self.web_html)

        m_vn = re.search(r'versionName\s*=\s*"([^"]+)"', self.android_gradle)
        m_vc = re.search(r"versionCode\s*=\s*(\d+)", self.android_gradle)
        self.assertIsNotNone(m_vn)
        self.assertIsNotNone(m_vc)
        self.assertEqual(m_vn.group(1), app_ver)
        self.assertEqual(int(m_vc.group(1)), ver_code)

        m_fw = re.search(r'set\(\s*PROJECT_VER\s+"([^"]+)"\s*\)', self.fw_cmake)
        self.assertIsNotNone(m_fw)
        self.assertEqual(m_fw.group(1), app_ver)

    def test_c_and_kotlin_enums_and_wiring_match_spec(self) -> None:
        c_telem_clean = _strip_c_comments(self.c_telem)
        c_logic_h_clean = _strip_c_comments(self.c_logic_h)
        c_obd_h_clean = _strip_c_comments(self.c_obd_h)
        kt_obd_clean = _strip_c_comments(self.kt_obd)

        # C metric & threshold enums
        m_met = re.search(r"typedef\s+enum\s*\{([^}]+)\}\s*defender_metric_id_t", c_telem_clean)
        self.assertIsNotNone(m_met)
        self.assertEqual(
            [e for e in re.findall(r"METRIC_[A-Z0-9_]+", m_met.group(1)) if e != "METRIC_COUNT"],
            [m["c_enum"] for m in self.spec["metrics"]],
        )

        m_thr = re.search(r"typedef\s+enum\s*\{([^}]+)\}\s*defender_thresh_id_t", c_logic_h_clean)
        self.assertIsNotNone(m_thr)
        self.assertEqual(
            [e for e in re.findall(r"THRESH_[A-Z0-9_]+", m_thr.group(1)) if e != "THRESH_COUNT"],
            [t["c_enum"] for t in self.spec["thresholds"]],
        )

        # C OBD poll & extended poll enums
        m_cp = re.search(r"typedef\s+enum\s*\{([^}]+)\}\s*obd_poll_slot_t", c_obd_h_clean)
        self.assertIsNotNone(m_cp)
        self.assertEqual(
            [e for e in re.findall(r"OBD_POLL_[A-Z0-9_]+", m_cp.group(1)) if e != "OBD_POLL_COUNT"],
            [e["c_slot"] for e in self.spec["obd_poll_table"]],
        )

        m_ce = re.search(r"typedef\s+enum\s*\{([^}]+)\}\s*obd_ext_poll_slot_t", c_obd_h_clean)
        self.assertIsNotNone(m_ce)
        self.assertEqual(
            [e for e in re.findall(r"OBD_EXT_[A-Z0-9_]+", m_ce.group(1)) if e != "OBD_EXT_POLL_COUNT"],
            [e["c_slot"] for e in self.spec["obd_ext_poll_table"]],
        )

        # Kotlin PollSlot & ExtPollSlot enums match spec 1:1
        m_kp = re.search(r"enum\s+class\s+PollSlot\s*\([^)]*\)\s*\{", kt_obd_clean)
        self.assertIsNotNone(m_kp)
        kp_block = _extract_balanced(kt_obd_clean, m_kp.end() - 1, "{", "}")
        kt_poll = re.findall(r"([A-Z0-9_]+)\(\"([^\"]+)\",\s*\"([^\"]+)\",\s*\"([^\"]+)\"\)", kp_block)
        self.assertEqual(
            kt_poll,
            [(e["kt_slot"], e["can_header"], e["command"], e["metric_key"]) for e in self.spec["obd_poll_table"]],
        )

        m_ke = re.search(r"enum\s+class\s+ExtPollSlot\s*\([^)]*\)\s*\{", kt_obd_clean)
        self.assertIsNotNone(m_ke)
        ke_block = _extract_balanced(kt_obd_clean, m_ke.end() - 1, "{", "}")
        kt_ext = re.findall(r"([A-Z0-9_]+)\(\"([^\"]+)\",\s*\"([^\"]+)\",\s*(\d+)\)", ke_block)
        self.assertEqual(
            kt_ext,
            [(e["kt_slot"], e["can_header"], e["command"], str(e["tier"])) for e in self.spec["obd_ext_poll_table"]],
        )

        # Verify every target wires into the generated config files
        self.assertIn('#include "generated_config.h"', self.c_telem)
        self.assertIn("DEFENDER_METRIC_META_INIT", self.c_logic)
        self.assertIn("DEFENDER_OBD_POLL_TABLE_INIT", self.c_obd)
        self.assertIn("GeneratedClusterConfig.P400_PROBE_LIST", self.kt_obd)
        self.assertIn("GeneratedClusterConfig.SIGNAL_SNAPSHOT_LIST", self.kt_obd)
        self.assertIn('<script src="generated_config.js"></script>', self.web_html)
        self.assertIn('<script src="dev_tools.js"></script>', self.web_html)

    def test_python_tools_and_mock_match_spec(self) -> None:
        self.assertEqual(py_probe.INIT_CMDS, self.spec["probe_init_cmds"])
        exp_probes = [
            (p["module"], p["header"], p["command"], p["description"])
            for p in self.spec["p400_probe_list"]
        ]
        self.assertEqual(py_probe.PROBE_LIST, exp_probes)

        mock_srv = elm_mock.DefenderELM327Mock(scenario="cruise", animate=False)
        for entry in self.spec["obd_poll_table"]:
            hdr_resp = mock_srv.handle_command(f"ATSH{entry['can_header']}")
            self.assertIn("OK", hdr_resp)
            resp = mock_srv.handle_command(entry["command"])
            self.assertNotIn("NO DATA", resp, f"Mock missing {entry['can_header']} {entry['command']}")


if __name__ == "__main__":
    unittest.main()
