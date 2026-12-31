#!/usr/bin/env python3
"""
Cross-Language Specification Parity Tests for Defender L663 Gauge Cluster.

Enforces zero drift between the single source of truth `spec/cluster_config.json` and:
  1. Native LVGL C UI (`ui/defender_logic.c`, `ui/defender_logic.h`, `ui/telemetry.h`)
  2. Web Prototype & Pixel APK UI (`sim/web_preview/index.html`)
  3. ESP32-P4 Firmware OBD Protocol (`firmware/main/obd_protocol.c`)
  4. Pixel Android Kotlin OBD Protocol (`android/app/src/main/java/com/defenderl663/gauge/ObdProtocol.kt`)
  5. Bench Python PID Prober & ELM327 Mock (`tools/p400_pid_probe.py`, `tools/ble_elm327_mock.py`)

Discovered automatically by `python -m unittest discover -s tests -v` in CI.
"""

from __future__ import annotations

import json
import re
import sys
import unittest
from pathlib import Path
from typing import Any

REPO_ROOT = Path(__file__).resolve().parents[1]
SPEC_PATH = REPO_ROOT / "spec" / "cluster_config.json"

sys.path.insert(0, str(REPO_ROOT / "tools"))
import ble_elm327_mock as elm_mock  # noqa: E402
import p400_pid_probe as py_probe  # noqa: E402

_C_STRING_OR_COMMENT_RE = re.compile(
    r'"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'|//[^\n]*|/\*[\s\S]*?\*/'
)
_C_STRING_LITERAL_RE = r'"(?:[^"\\]|\\.)*"'


def _read(rel: str) -> str:
    return (REPO_ROOT / rel).read_text(encoding="utf-8")


def _strip_c_comments(text: str) -> str:
    """Strips // and /* ... */ comments while leaving quoted string literals untouched."""
    return _C_STRING_OR_COMMENT_RE.sub(
        lambda m: m.group(0) if m.group(0)[0] in ('"', "'") else "",
        text,
    )


def _extract_balanced(text: str, open_idx: int, open_ch: str, close_ch: str) -> str:
    """Extracts a balanced delimited block starting at open_idx, respecting strings & comments."""
    assert text[open_idx] == open_ch
    depth = 0
    i = open_idx
    n = len(text)
    in_str: str | None = None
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
            i += 1
            continue
        if text[i : i + 2] == "//":
            nl = text.find("\n", i)
            i = n if nl < 0 else nl + 1
            continue
        if text[i : i + 2] == "/*":
            end = text.find("*/", i + 2)
            i = n if end < 0 else end + 2
            continue
        if ch == open_ch:
            depth += 1
        elif ch == close_ch:
            depth -= 1
            if depth == 0:
                return text[open_idx : i + 1]
        i += 1
    raise ValueError(f"Unclosed {open_ch}...{close_ch} starting at {open_idx}")


_C_SIMPLE_ESCAPES = {
    "n": b"\n",
    "r": b"\r",
    "t": b"\t",
    "0": b"\x00",
    "\\": b"\\",
    '"': b'"',
    "'": b"'",
}


def _decode_c_string(expr: str) -> str:
    """Concatenates adjacent C string literals and decodes \\xHH and standard C escapes."""
    parts = re.findall(r'"((?:[^"\\]|\\.)*)"', expr)
    raw_bytes = bytearray()
    for p in parts:
        i = 0
        while i < len(p):
            if p[i] == "\\" and i + 1 < len(p):
                nxt = p[i + 1]
                if nxt == "x":
                    m_hex = re.match(r"([0-9A-Fa-f]{1,2})", p[i + 2 :])
                    if m_hex:
                        raw_bytes.append(int(m_hex.group(1), 16))
                        i += 2 + len(m_hex.group(1))
                        continue
                if nxt in _C_SIMPLE_ESCAPES:
                    raw_bytes.extend(_C_SIMPLE_ESCAPES[nxt])
                    i += 2
                    continue
                raw_bytes.extend(nxt.encode("utf-8"))
                i += 2
            else:
                raw_bytes.extend(p[i].encode("utf-8"))
                i += 1
    return raw_bytes.decode("utf-8")


_JS_TOKEN_RE = re.compile(
    r'"(?:\\.|[^"\\])*"|\'(?:\\.|[^\'\\])*\'|//[^\n]*|/\*[\s\S]*?\*/|([A-Za-z_][A-Za-z0-9_]*)\s*:'
)


def _parse_js_object_literal(js_literal: str) -> Any:
    """Parses a simple JS object/array literal safely without mutating string contents."""
    def _repl(m: re.Match[str]) -> str:
        tok = m.group(0)
        if tok.startswith("//") or tok.startswith("/*"):
            return ""
        if tok.startswith('"'):
            return tok
        if tok.startswith("'"):
            inner = tok[1:-1].replace("\\'", "'").replace('"', '\\"')
            return f'"{inner}"'
        # Unquoted property key outside strings
        return f'"{m.group(1)}":'

    transformed = _JS_TOKEN_RE.sub(_repl, js_literal)
    # Remove trailing commas outside strings
    transformed = re.sub(
        r'"(?:\\.|[^"\\])*"|(,\s*([}\]]))',
        lambda m: m.group(2) if m.group(1) else m.group(0),
        transformed,
    )
    return json.loads(transformed)


class TestClusterConfigParity(unittest.TestCase):
    @classmethod
    def setUpClass(cls) -> None:
        cls.spec = json.loads(SPEC_PATH.read_text(encoding="utf-8"))
        cls.c_logic = _read("ui/defender_logic.c")
        cls.c_logic_h = _read("ui/defender_logic.h")
        cls.c_telem = _read("ui/telemetry.h")
        cls.c_obd = _read("firmware/main/obd_protocol.c")
        web_dir = REPO_ROOT / "sim" / "web_preview"
        web_parts = [_read("sim/web_preview/index.html")]
        for js_path in sorted(web_dir.glob("*.js")):
            web_parts.append(js_path.read_text(encoding="utf-8"))
        cls.web_html = "\n".join(web_parts)
        cls.kt_obd = _read("android/app/src/main/java/com/defenderl663/gauge/ObdProtocol.kt")
        cls.android_gradle = _read("android/app/build.gradle.kts")
        cls.fw_cmake = _read("firmware/CMakeLists.txt")

    def test_app_version_parity_across_all_targets(self) -> None:
        app_ver = self.spec["app_version"]
        ver_code = self.spec["version_code"]
        self.assertRegex(app_ver, r"^\d+\.\d+$", "app_version must use major.minor format (e.g. 0.4 or 1.0)")
        self.assertIsInstance(ver_code, int)
        self.assertGreaterEqual(ver_code, 1)

        m_c = re.search(r'#define\s+DEFENDER_APP_VERSION\s+"([^"]+)"', self.c_telem)
        self.assertIsNotNone(m_c, "ui/telemetry.h missing DEFENDER_APP_VERSION")
        self.assertEqual(m_c.group(1), app_ver, "ui/telemetry.h DEFENDER_APP_VERSION drifted")

        m_js = re.search(r'const\s+APP_VERSION\s*=\s*"([^"]+)"', self.web_html)
        self.assertIsNotNone(m_js, "sim/web_preview/index.html missing APP_VERSION")
        self.assertEqual(m_js.group(1), app_ver, "Web APP_VERSION drifted")
        self.assertIn(
            f'id="appVersionStatus">v{app_ver}<',
            self.web_html,
            "Diagnostics Version row initial text drifted",
        )

        m_vn = re.search(r'versionName\s*=\s*"([^"]+)"', self.android_gradle)
        m_vc = re.search(r"versionCode\s*=\s*(\d+)", self.android_gradle)
        self.assertIsNotNone(m_vn, "android/app/build.gradle.kts missing versionName")
        self.assertIsNotNone(m_vc, "android/app/build.gradle.kts missing versionCode")
        self.assertEqual(m_vn.group(1), app_ver, "Android versionName drifted")
        self.assertEqual(int(m_vc.group(1)), ver_code, "Android versionCode drifted")

        m_fw = re.search(r'set\(\s*PROJECT_VER\s+"([^"]+)"\s*\)', self.fw_cmake)
        self.assertIsNotNone(m_fw, "firmware/CMakeLists.txt missing PROJECT_VER")
        self.assertEqual(m_fw.group(1), app_ver, "ESP-IDF firmware PROJECT_VER drifted")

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
            self.assertIn(slot, metrics_by_key, f"Factory slot {slot} missing from metrics")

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
                self.assertEqual(ticks, sorted(ticks), f"{m['key']} major_ticks not ascending")
                self.assertEqual(len(ticks), len(set(ticks)), f"{m['key']} duplicate major_ticks")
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
            # Every polled Mode 01/22 PID must be covered by p400_probe_list (stripping ELM327 '1' frame-count suffix)
            base_cmd = entry["command"][:4] if entry["command"].startswith("01") else entry["command"]
            self.assertIn((entry["can_header"], base_cmd), probe_pairs)

    def test_c_ui_logic_and_telemetry_match_spec(self) -> None:
        c_telem_clean = _strip_c_comments(self.c_telem)
        c_logic_clean = _strip_c_comments(self.c_logic)
        c_logic_h_clean = _strip_c_comments(self.c_logic_h)

        # 0. Exact ordered C enum definitions for metrics & thresholds
        m_met_enum = re.search(r"typedef\s+enum\s*\{([^}]+)\}\s*defender_metric_id_t", c_telem_clean)
        self.assertIsNotNone(m_met_enum)
        c_met_enums = [e for e in re.findall(r"METRIC_[A-Z0-9_]+", m_met_enum.group(1)) if e != "METRIC_COUNT"]
        self.assertEqual(c_met_enums, [m["c_enum"] for m in self.spec["metrics"]])

        m_thr_enum = re.search(r"typedef\s+enum\s*\{([^}]+)\}\s*defender_thresh_id_t", c_logic_h_clean)
        self.assertIsNotNone(m_thr_enum)
        c_thr_enums = [e for e in re.findall(r"THRESH_[A-Z0-9_]+", m_thr_enum.group(1)) if e != "THRESH_COUNT"]
        self.assertEqual(c_thr_enums, [t["c_enum"] for t in self.spec["thresholds"]])

        # 1. Factory default slots in ui/telemetry.h
        m_lay = re.search(r"defender_default_layout\(void\)\s*\{([\s\S]*?)\n\}", c_telem_clean)
        self.assertIsNotNone(m_lay)
        c_slots = re.findall(r"METRIC_[A-Z0-9_]+", m_lay.group(1))
        enum_by_key = {m["key"]: m["c_enum"] for m in self.spec["metrics"]}
        self.assertEqual(c_slots, [enum_by_key[k] for k in self.spec["factory_slots"]])

        # 2. Factory default thresholds in ui/telemetry.h
        m_def = re.search(r"defender_default_thresholds\(void\)\s*\{([\s\S]*?)\n\}", c_telem_clean)
        self.assertIsNotNone(m_def)
        c_def_fields = re.findall(r"\.([a-z0-9_]+)\s*=\s*(-?[0-9.]+)f?", m_def.group(1))
        self.assertEqual(len(c_def_fields), len(self.spec["thresholds"]))
        c_def_map = {k: float(v) for k, v in c_def_fields}
        for t in self.spec["thresholds"]:
            self.assertIn(t["c_field"], c_def_map)
            self.assertAlmostEqual(c_def_map[t["c_field"]], t["default"], places=4)

        # 3. kThreshMeta in ui/defender_logic.c (exact count, order, values)
        m_tm = re.search(r"kThreshMeta\[THRESH_COUNT\]\s*=\s*\{", c_logic_clean)
        self.assertIsNotNone(m_tm)
        tm_block = _extract_balanced(c_logic_clean, m_tm.end() - 1, "{", "}")
        self.assertEqual(
            re.findall(r"\[(THRESH_[A-Z0-9_]+)\]\s*=", tm_block),
            [t["c_enum"] for t in self.spec["thresholds"]],
        )
        for t in self.spec["thresholds"]:
            row = re.search(
                rf"\[{t['c_enum']}\]\s*=\s*\{{\s*{t['c_enum']},\s*({_C_STRING_LITERAL_RE}),\s*([^,]+),\s*"
                r"([0-9.]+)f?,\s*([0-9.]+)f?,\s*([0-9.]+)f?,\s*(\d+)\s*\}",
                tm_block,
            )
            self.assertIsNotNone(row, f"Missing kThreshMeta row for {t['c_enum']}")
            self.assertEqual(_decode_c_string(row.group(1)), t["label"])
            self.assertEqual(_decode_c_string(row.group(2)), t["unit"])
            self.assertAlmostEqual(float(row.group(3)), t["step"], places=4)
            self.assertAlmostEqual(float(row.group(4)), t["min_bound"], places=4)
            self.assertAlmostEqual(float(row.group(5)), t["max_bound"], places=4)
            self.assertEqual(int(row.group(6)), t["decimals"])

        # 4. kMetricMeta in ui/defender_logic.c (exact count, order, positive & negative field checks)
        m_mm = re.search(r"kMetricMeta\[METRIC_COUNT\]\s*=\s*\{", c_logic_clean)
        self.assertIsNotNone(m_mm)
        mm_block = _extract_balanced(c_logic_clean, m_mm.end() - 1, "{", "}")
        self.assertEqual(
            re.findall(r"\[(METRIC_[A-Z0-9_]+)\]\s*=", mm_block),
            [m["c_enum"] for m in self.spec["metrics"]],
        )
        thresh_enum_by_key = {t["key"]: t["c_enum"] for t in self.spec["thresholds"]}

        for m in self.spec["metrics"]:
            pos = mm_block.find(f"[{m['c_enum']}]")
            self.assertGreaterEqual(pos, 0)
            entry = _extract_balanced(mm_block, mm_block.find("{", pos), "{", "}")

            def _str(field: str) -> str:
                r = re.search(rf"\.{field}\s*=\s*((?:{_C_STRING_LITERAL_RE}\s*)+)", entry)
                self.assertIsNotNone(r, f"{m['c_enum']} missing .{field}")
                return _decode_c_string(r.group(1))

            def _num(field: str) -> float:
                r = re.search(rf"\.{field}\s*=\s*(-?[0-9.]+)f?", entry)
                self.assertIsNotNone(r, f"{m['c_enum']} missing .{field}")
                return float(r.group(1))

            def _assert_absent(field: str) -> None:
                self.assertIsNone(re.search(rf"\.{field}\s*=", entry), f"{m['c_enum']} unexpectedly sets .{field}")

            self.assertIsNotNone(re.search(rf"\.id\s*=\s*{m['c_enum']}\b", entry))
            self.assertEqual(_str("name"), m["name"])
            self.assertEqual(_str("short_label"), m["short"])
            self.assertEqual(_str("unit"), m["unit"])
            self.assertEqual(_str("src"), m["src"])
            self.assertEqual(int(_num("decimals")), m["decimals"])
            self.assertAlmostEqual(_num("min_val"), m["min"], places=4)
            self.assertAlmostEqual(_num("max_val"), m["max"], places=4)

            if "cold_max" in m:
                self.assertIn(".has_cold_zone = true", entry)
                self.assertAlmostEqual(_num("cold_max"), m["cold_max"], places=4)
            else:
                _assert_absent("has_cold_zone")
                _assert_absent("cold_max")

            if "mid_val" in m:
                self.assertIn(".has_mid_val = true", entry)
                self.assertAlmostEqual(_num("mid_val"), m["mid_val"], places=4)
            else:
                _assert_absent("has_mid_val")
                _assert_absent("mid_val")

            if "major_ticks" in m:
                rt = re.search(r"\.major_ticks\s*=\s*\{([^}]+)\}", entry)
                self.assertIsNotNone(rt)
                self.assertEqual([float(x.strip()) for x in rt.group(1).split(",")], [float(x) for x in m["major_ticks"]])
                self.assertEqual(int(_num("major_tick_count")), len(m["major_ticks"]))
            else:
                _assert_absent("major_ticks")
                _assert_absent("major_tick_count")

            if "red_major_ticks" in m:
                rr = re.search(r"\.red_major_ticks\s*=\s*\{([^}]+)\}", entry)
                self.assertIsNotNone(rr)
                self.assertEqual([float(x.strip()) for x in rr.group(1).split(",")], [float(x) for x in m["red_major_ticks"]])
                self.assertEqual(int(_num("red_major_tick_count")), len(m["red_major_ticks"]))
            else:
                _assert_absent("red_major_ticks")
                _assert_absent("red_major_tick_count")

            if "warn_key" in m:
                self.assertIn(".has_dynamic_warn = true", entry)
                self.assertIn(f".thresh_id = {thresh_enum_by_key[m['warn_key']]}", entry)
                self.assertAlmostEqual(_num("caution_offset"), m["caution_offset"], places=4)
            else:
                _assert_absent("has_dynamic_warn")
                _assert_absent("thresh_id")
                _assert_absent("caution_offset")

            if m.get("low_warn"):
                self.assertIn(".low_warn = true", entry)
            else:
                _assert_absent("low_warn")

            if "high_caution" in m:
                self.assertAlmostEqual(_num("high_caution"), m["high_caution"], places=4)
            else:
                _assert_absent("high_caution")
            if "high_alert" in m:
                self.assertAlmostEqual(_num("high_alert"), m["high_alert"], places=4)
            else:
                _assert_absent("high_alert")

            if "static_caution" in m:
                self.assertIn(".has_static_warn = true", entry)
                self.assertAlmostEqual(_num("static_caution"), m["static_caution"], places=4)
                self.assertAlmostEqual(_num("static_alert"), m["static_alert"], places=4)
            else:
                _assert_absent("has_static_warn")
                _assert_absent("static_caution")
                _assert_absent("static_alert")

            if m.get("is_oem_speed"):
                self.assertIn(".is_oem_speed = true", entry)
            else:
                _assert_absent("is_oem_speed")
            if m.get("is_compass_dial"):
                self.assertIn(".is_compass_dial = true", entry)
            else:
                _assert_absent("is_compass_dial")

    def test_web_and_android_html_match_spec(self) -> None:
        # 1. FACTORY_SLOTS
        m_slots = re.search(r"const\s+FACTORY_SLOTS\s*=\s*\[", self.web_html)
        self.assertIsNotNone(m_slots)
        self.assertEqual(
            _parse_js_object_literal(_extract_balanced(self.web_html, m_slots.end() - 1, "[", "]")),
            self.spec["factory_slots"],
        )

        # 2. FACTORY_THRESHOLDS (exact keys & values)
        m_ft = re.search(r"const\s+FACTORY_THRESHOLDS\s*=\s*\{", self.web_html)
        self.assertIsNotNone(m_ft)
        ft_obj = _parse_js_object_literal(_extract_balanced(self.web_html, m_ft.end() - 1, "{", "}"))
        self.assertEqual(set(ft_obj.keys()), {t["key"] for t in self.spec["thresholds"]})
        for t in self.spec["thresholds"]:
            self.assertAlmostEqual(float(ft_obj[t["key"]]), t["default"], places=4)

        # 3. THRESH_BOUNDS (exact keys & bounds)
        m_tb = re.search(r"const\s+THRESH_BOUNDS\s*=\s*\{", self.web_html)
        self.assertIsNotNone(m_tb)
        tb_obj = _parse_js_object_literal(_extract_balanced(self.web_html, m_tb.end() - 1, "{", "}"))
        self.assertEqual(set(tb_obj.keys()), {t["key"] for t in self.spec["thresholds"]})
        for t in self.spec["thresholds"]:
            self.assertAlmostEqual(float(tb_obj[t["key"]]["min"]), t["min_bound"], places=4)
            self.assertAlmostEqual(float(tb_obj[t["key"]]["max"]), t["max_bound"], places=4)

        # 4. Diagnostics stepper items list (key, label, step, unit, exact order)
        m_diag = re.search(r"function\s+renderDiagnostics\s*\(\s*\)\s*\{", self.web_html)
        self.assertIsNotNone(m_diag)
        diag_body = _extract_balanced(self.web_html, m_diag.end() - 1, "{", "}")
        m_items = re.search(r"const\s+items\s*=\s*\[", diag_body)
        self.assertIsNotNone(m_items)
        js_items = _parse_js_object_literal(_extract_balanced(diag_body, m_items.end() - 1, "[", "]"))
        self.assertEqual(len(js_items), len(self.spec["thresholds"]))
        for ji, t in zip(js_items, self.spec["thresholds"]):
            self.assertEqual(ji["key"], t["key"])
            self.assertEqual(ji["label"], t["label"])
            self.assertAlmostEqual(float(ji["step"]), t["step"], places=4)
            self.assertEqual(ji["unit"], t["unit"])

        # 5. METRICS catalog (exact order, positive & negative assertions)
        m_met = re.search(r"const\s+METRICS\s*=\s*\{", self.web_html)
        self.assertIsNotNone(m_met)
        js_metrics = _parse_js_object_literal(_extract_balanced(self.web_html, m_met.end() - 1, "{", "}"))
        self.assertEqual(list(js_metrics.keys()), [m["key"] for m in self.spec["metrics"]])

        for m in self.spec["metrics"]:
            jm = js_metrics[m["key"]]
            self.assertEqual(jm["name"], m["name"])
            self.assertEqual(jm["short"], m["short"])
            self.assertEqual(jm["unit"], m["unit"])
            self.assertEqual(jm["src"], m["src"])
            self.assertEqual(jm["decimals"], m["decimals"])
            self.assertAlmostEqual(float(jm["min"]), m["min"], places=4)
            self.assertAlmostEqual(float(jm["max"]), m["max"], places=4)

            if "cold_max" in m:
                self.assertAlmostEqual(float(jm["coldMax"]), m["cold_max"], places=4)
            else:
                self.assertNotIn("coldMax", jm)

            if "mid_val" in m:
                self.assertAlmostEqual(float(jm["midVal"]), m["mid_val"], places=4)
            else:
                self.assertNotIn("midVal", jm)

            if "major_ticks" in m:
                self.assertEqual(jm["majorTicks"], m["major_ticks"])
            else:
                self.assertNotIn("majorTicks", jm)

            if "red_major_ticks" in m:
                self.assertEqual(jm["redMajorTicks"], m["red_major_ticks"])
            else:
                self.assertNotIn("redMajorTicks", jm)

            if "warn_key" in m:
                self.assertEqual(jm["warnKey"], m["warn_key"])
                self.assertAlmostEqual(float(jm["cautionOffset"]), m["caution_offset"], places=4)
            else:
                self.assertIsNone(jm.get("warnKey"))
                self.assertNotIn("cautionOffset", jm)
            self.assertEqual(bool(jm.get("lowWarn", False)), bool(m.get("low_warn", False)))

            if "high_caution" in m:
                self.assertAlmostEqual(float(jm["highCaution"]), m["high_caution"], places=4)
            else:
                self.assertNotIn("highCaution", jm)

            if "high_alert" in m:
                self.assertAlmostEqual(float(jm["highAlert"]), m["high_alert"], places=4)
            else:
                self.assertNotIn("highAlert", jm)

            if "static_caution" in m:
                self.assertAlmostEqual(float(jm["staticCaution"]), m["static_caution"], places=4)
                self.assertAlmostEqual(float(jm["staticAlert"]), m["static_alert"], places=4)
            else:
                self.assertNotIn("staticCaution", jm)
                self.assertNotIn("staticAlert", jm)

            self.assertEqual(bool(jm.get("isOemSpeed", False)), bool(m.get("is_oem_speed", False)))
            self.assertEqual(bool(jm.get("isCompassDial", False)), bool(m.get("is_compass_dial", False)))

    def test_c_and_kotlin_obd_protocol_match_spec(self) -> None:
        c_obd_clean = _strip_c_comments(self.c_obd)
        kt_obd_clean = _strip_c_comments(self.kt_obd)

        # 1. Init commands (C & Kotlin)
        m_ci = re.search(r"DEFENDER_OBD_INIT_CMDS\[\]\s*=\s*\{", c_obd_clean)
        self.assertIsNotNone(m_ci)
        c_init = re.findall(r'"([^"]+)"', _extract_balanced(c_obd_clean, m_ci.end() - 1, "{", "}"))
        self.assertEqual(c_init, self.spec["obd_init_cmds"], "C OBD init cmds drifted")

        m_ki = re.search(r"val\s+INIT_CMDS\s*:\s*List<String>\s*=\s*listOf\(", kt_obd_clean)
        self.assertIsNotNone(m_ki)
        kt_init = re.findall(r'"([^"]+)"', _extract_balanced(kt_obd_clean, m_ki.end() - 1, "(", ")"))
        self.assertEqual(kt_init, self.spec["obd_init_cmds"], "Kotlin OBD init cmds drifted")

        # 2. Poll table (C & Kotlin)
        m_cp = re.search(r"kPollTable\[OBD_POLL_COUNT\]\s*=\s*\{", c_obd_clean)
        self.assertIsNotNone(m_cp)
        cp_block = _extract_balanced(c_obd_clean, m_cp.end() - 1, "{", "}")
        c_poll = re.findall(
            r"\[([A-Z0-9_]+)\]\s*=\s*\{\s*([A-Z0-9_]+),\s*\"([^\"]+)\",\s*\"([^\"]+)\",\s*([A-Z0-9_]+)\s*\}",
            cp_block,
        )
        self.assertEqual(len(c_poll), len(self.spec["obd_poll_table"]))
        for parsed, exp in zip(c_poll, self.spec["obd_poll_table"]):
            self.assertEqual(parsed[0], exp["c_slot"])
            self.assertEqual(parsed[1], exp["c_slot"])
            self.assertEqual(parsed[2], exp["can_header"])
            self.assertEqual(parsed[3], exp["command"])
            self.assertEqual(parsed[4], exp["c_metric_enum"])

        m_kp = re.search(r"enum\s+class\s+PollSlot\s*\([^)]*\)\s*\{", kt_obd_clean)
        self.assertIsNotNone(m_kp)
        kp_block = _extract_balanced(kt_obd_clean, m_kp.end() - 1, "{", "}")
        kt_poll = re.findall(r"([A-Z0-9_]+)\(\"([^\"]+)\",\s*\"([^\"]+)\",\s*\"([^\"]+)\"\)", kp_block)
        self.assertEqual(len(kt_poll), len(self.spec["obd_poll_table"]))
        for parsed, exp in zip(kt_poll, self.spec["obd_poll_table"]):
            self.assertEqual(parsed[0], exp["kt_slot"])
            self.assertEqual(parsed[1], exp["can_header"])
            self.assertEqual(parsed[2], exp["command"])
            self.assertEqual(parsed[3], exp["metric_key"])

        # 2b. Extended Chassis & 48V MHEV poll table parity (spec == C kExtPollTable == Kotlin ExtPollSlot)
        m_ce = re.search(r"kExtPollTable\[OBD_EXT_POLL_COUNT\]\s*=\s*\{", c_obd_clean)
        self.assertIsNotNone(m_ce)
        ce_block = _extract_balanced(c_obd_clean, m_ce.end() - 1, "{", "}")
        c_ext = re.findall(
            r"\[OBD_EXT_([A-Z0-9_]+)\]\s*=\s*\{\s*OBD_EXT_[A-Z0-9_]+,\s*\"([^\"]+)\",\s*\"([^\"]+)\",\s*(\d+)\s*\}",
            ce_block,
        )
        m_ke = re.search(r"enum\s+class\s+ExtPollSlot\s*\([^)]*\)\s*\{", kt_obd_clean)
        self.assertIsNotNone(m_ke)
        ke_block = _extract_balanced(kt_obd_clean, m_ke.end() - 1, "{", "}")
        kt_ext = re.findall(r"([A-Z0-9_]+)\(\"([^\"]+)\",\s*\"([^\"]+)\",\s*(\d+)\)", ke_block)
        spec_ext = [
            (e["kt_slot"], e["can_header"], e["command"], str(e["tier"]))
            for e in self.spec["obd_ext_poll_table"]
        ]
        self.assertEqual(
            [e["c_slot"] for e in self.spec["obd_ext_poll_table"]],
            [f"OBD_EXT_{e['kt_slot']}" for e in self.spec["obd_ext_poll_table"]],
            "spec obd_ext_poll_table c_slot/kt_slot naming drifted",
        )
        self.assertEqual(c_ext, spec_ext, "C kExtPollTable drifted from spec/cluster_config.json")
        self.assertEqual(kt_ext, spec_ext, "Kotlin ExtPollSlot drifted from spec/cluster_config.json")
        # Every extended DID must also be covered in p400_probe_list
        probe_pairs = {(p["header"], p["command"]) for p in self.spec["p400_probe_list"]}
        for name, hdr, cmd, _tier in c_ext:
            self.assertIn((hdr, cmd), probe_pairs, f"Extended slot {name} ({hdr} {cmd}) missing from p400_probe_list")

        # 2c. Signal enum parity (spec obd_signal_enums == C ui/defender_logic.c == JS sim/web_preview/index.html)
        c_logic_clean = _strip_c_comments(self.c_logic)
        enums = self.spec["obd_signal_enums"]

        # Suspension height labels + bar levels
        m_ch = re.search(r"defender_format_susp_height\([^)]*\)\s*\{", c_logic_clean)
        self.assertIsNotNone(m_ch)
        ch_body = _extract_balanced(c_logic_clean, m_ch.end() - 1, "{", "}")
        c_height_map = {
            int(hx, 16): lbl
            for hx, lbl in re.findall(r'case\s+(0x[0-9A-Fa-f]+)u?\s*:\s*snprintf\(buf,\s*sz,\s*"([^"]+)"\)', ch_body)
        }
        m_chl = re.search(r"defender_susp_height_level\([^)]*\)\s*\{", c_logic_clean)
        self.assertIsNotNone(m_chl)
        chl_body = _extract_balanced(c_logic_clean, m_chl.end() - 1, "{", "}")
        c_height_lvls = {
            int(hx, 16): int(lvl)
            for hx, lvl in re.findall(r"case\s+(0x[0-9A-Fa-f]+)u?\s*:\s*return\s+(\d+)\s*;", chl_body)
        }
        m_jh = re.search(r"function\s+formatSuspHeight\([^)]*\)\s*\{([\s\S]*?)\n\s*\}", self.web_html)
        self.assertIsNotNone(m_jh)
        js_height_map = {
            int(k, 0): v
            for k, v in re.findall(r'(0x[0-9A-Fa-f]+|\d+)\s*:\s*"([^"]+)"', m_jh.group(1))
        }
        m_jhl = re.search(r"function\s+suspHeightLevel\([^)]*\)\s*\{([\s\S]*?)\n\s*\}", self.web_html)
        self.assertIsNotNone(m_jhl)
        js_height_lvls = {
            int(k, 0): int(v)
            for k, v in re.findall(r"(0x[0-9A-Fa-f]+|\d+)\s*:\s*(\d+)", m_jhl.group(1))
        }
        exp_height_map = {int(v["raw_hex"], 16): v["label"] for v in enums["susp_height"]["values"]}
        exp_height_lvls = {int(v["raw_hex"], 16): int(v["bar_level"]) for v in enums["susp_height"]["values"]}
        self.assertEqual(c_height_map, exp_height_map, "C defender_format_susp_height drifted from spec")
        self.assertEqual(js_height_map, exp_height_map, "JS formatSuspHeight drifted from spec")
        self.assertEqual(c_height_lvls, exp_height_lvls, "C defender_susp_height_level drifted from spec")
        self.assertEqual(js_height_lvls, exp_height_lvls, "JS suspHeightLevel drifted from spec")

        # Terrain Response mode labels
        m_ct = re.search(r"defender_format_terrain_mode\([^)]*\)\s*\{", c_logic_clean)
        self.assertIsNotNone(m_ct)
        ct_body = _extract_balanced(c_logic_clean, m_ct.end() - 1, "{", "}")
        c_terrain_map = {
            int(hx, 16): lbl
            for hx, lbl in re.findall(r'case\s+(0x[0-9A-Fa-f]+)u?\s*:\s*snprintf\(buf,\s*sz,\s*"([^"]+)"\)', ct_body)
        }
        m_jt = re.search(r"function\s+formatTerrainMode\([^)]*\)\s*\{([\s\S]*?)\n\s*\}", self.web_html)
        self.assertIsNotNone(m_jt)
        js_terrain_map = {
            int(k, 0): v
            for k, v in re.findall(r'(0x[0-9A-Fa-f]+|\d+)\s*:\s*"([^"]+)"', m_jt.group(1))
        }
        exp_terrain_map = {int(v["raw_hex"], 16): v["label"] for v in enums["terrain_mode"]["values"]}
        self.assertEqual(c_terrain_map, exp_terrain_map, "C defender_format_terrain_mode drifted from spec")
        self.assertEqual(js_terrain_map, exp_terrain_map, "JS formatTerrainMode drifted from spec")

        # Gear raw enum checks (every raw_hex in spec present in both C & JS formatGear)
        m_cg = re.search(r"defender_format_gear\([^)]*\)\s*\{", c_logic_clean)
        self.assertIsNotNone(m_cg)
        cg_body = _extract_balanced(c_logic_clean, m_cg.end() - 1, "{", "}")
        m_jg = re.search(r"function\s+formatGear\([^)]*\)\s*\{([\s\S]*?)\n\s*\}", self.web_html)
        self.assertIsNotNone(m_jg)
        for g in enums["gear"]["values"]:
            hx = g["raw_hex"]
            self.assertIn(hx, cg_body, f"C defender_format_gear missing {hx}")
            self.assertIn(hx, m_jg.group(1), f"JS formatGear missing {hx}")

        # 3. Known DTC descriptions (C & Kotlin, including duplicate-key guard)
        m_cd = re.search(r"kKnown\[\]\s*=\s*\{", c_obd_clean)
        self.assertIsNotNone(m_cd)
        c_dtc_pairs = re.findall(
            r'\{\s*"([A-Z0-9]+)"\s*,\s*"([^"]+)"\s*\}',
            _extract_balanced(c_obd_clean, m_cd.end() - 1, "{", "}"),
        )
        self.assertEqual(len(c_dtc_pairs), len(dict(c_dtc_pairs)), "Duplicate DTC keys in C kKnown")
        self.assertEqual(dict(c_dtc_pairs), self.spec["known_dtcs"], "C known DTC table drifted")

        m_kd = re.search(r"KNOWN_DTCS\s*:\s*Map<String,\s*String>\s*=\s*mapOf\(", kt_obd_clean)
        self.assertIsNotNone(m_kd)
        kt_dtc_pairs = re.findall(
            r'"([A-Z0-9]+)"\s+to\s+"([^"]+)"',
            _extract_balanced(kt_obd_clean, m_kd.end() - 1, "(", ")"),
        )
        self.assertEqual(len(kt_dtc_pairs), len(dict(kt_dtc_pairs)), "Duplicate DTC keys in Kotlin KNOWN_DTCS")
        self.assertEqual(dict(kt_dtc_pairs), self.spec["known_dtcs"], "Kotlin known DTC table drifted")

    def test_python_and_kotlin_p400_probe_list_and_mock_match_spec(self) -> None:
        kt_obd_clean = _strip_c_comments(self.kt_obd)

        # 1. Probe init commands (Python & Kotlin)
        self.assertEqual(py_probe.INIT_CMDS, self.spec["probe_init_cmds"])
        m_kpi = re.search(r"val\s+PROBE_INIT_CMDS\s*:\s*List<String>\s*=\s*listOf\(", kt_obd_clean)
        self.assertIsNotNone(m_kpi)
        kt_probe_init = re.findall(r'"([^"]+)"', _extract_balanced(kt_obd_clean, m_kpi.end() - 1, "(", ")"))
        self.assertEqual(kt_probe_init, self.spec["probe_init_cmds"])

        # 2. P400 probe list (Python & Kotlin)
        exp_probes = [
            (p["module"], p["header"], p["command"], p["description"])
            for p in self.spec["p400_probe_list"]
        ]
        self.assertEqual(py_probe.PROBE_LIST, exp_probes, "tools/p400_pid_probe.py PROBE_LIST drifted")

        m_kt = re.search(r"P400_PROBE_LIST\s*:\s*List<ProbeSpec>\s*=\s*listOf\(", kt_obd_clean)
        self.assertIsNotNone(m_kt)
        kt_block = _extract_balanced(kt_obd_clean, m_kt.end() - 1, "(", ")")
        kt_probes = re.findall(
            r'ProbeSpec\(\s*"([^"]+)"\s*,\s*"([^"]+)"\s*,\s*"([^"]+)"\s*,\s*"([^"]+)"\s*\)',
            kt_block,
        )
        self.assertEqual(kt_probes, exp_probes, "Kotlin P400_PROBE_LIST drifted")

        # 3. Bench ELM327 mock serves every entry in spec["obd_poll_table"]
        mock_srv = elm_mock.DefenderELM327Mock(scenario="cruise", animate=False)
        mock_srv.handle_command("ATE0")
        mock_srv.handle_command("ATS1")
        for entry in self.spec["obd_poll_table"]:
            mock_srv.handle_command(f"ATSH{entry['can_header']}")
            resp = mock_srv.handle_command(entry["command"])
            base_cmd = entry["command"][:4] if entry["command"].startswith("01") else entry["command"]
            self.assertEqual(
                py_probe.classify_probe_response(base_cmd, resp),
                "HIT",
                f"ble_elm327_mock.py failed to serve {entry['can_header']} {entry['command']}: {resp!r}",
            )


if __name__ == "__main__":
    unittest.main()
