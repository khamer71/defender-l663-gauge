#!/usr/bin/env python3
"""
Automated unit & integration tests for Defender L663 Python bench tools:
  - tools/ble_elm327_mock.py (AT/Mode 01/JLR Mode 22/Mode 03/04 math, TCP server, REPL)
  - tools/p400_pid_probe.py  (response classifier incl. 0x7F regression, mocked BLE run_probe)
"""

from __future__ import annotations

import asyncio
import io
import json
import os
import socket
import sys
import tempfile
import threading
import types
import unittest
from pathlib import Path
from unittest import mock as umock

REPO_ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(REPO_ROOT / "tools"))

import ble_elm327_mock as elm  # noqa: E402
import p400_pid_probe as probe  # noqa: E402


def _extract_hex_bytes(resp: str) -> list[int]:
    cleaned = resp.replace("\r", " ").replace("\n", " ").replace(">", " ").strip()
    parts = cleaned.split()
    out: list[int] = []
    for p in parts:
        if len(p) >= 2 and len(p) % 2 == 0 and all(c in "0123456789ABCDEFabcdef" for c in p):
            for i in range(0, len(p), 2):
                out.append(int(p[i : i + 2], 16))
    return out


class TestELM327MockProtocol(unittest.TestCase):
    def test_at_commands_and_formatting(self) -> None:
        m = elm.DefenderELM327Mock(scenario="cruise", animate=False)
        self.assertEqual(m.handle_command("   "), "\r>")

        # Default echo=True, spaces=True
        r_atz = m.handle_command("ATZ")
        self.assertTrue(r_atz.startswith("ATZ\rELM327"))
        self.assertTrue(r_atz.endswith("\r\r>"))

        # Disable echo & spaces
        self.assertEqual(m.handle_command("ATE0"), "OK\r\r>")
        self.assertEqual(m.handle_command("ATS0"), "OK\r\r>")
        self.assertNotIn(" ", m.handle_command("01051").strip("\r>"))

        # Re-enable echo & spaces
        self.assertEqual(m.handle_command("ATE1"), "ATE1\rOK\r\r>")
        self.assertEqual(m.handle_command("ATS1"), "ATS1\rOK\r\r>")
        self.assertIn(" ", m.handle_command("0105").split("\r")[1])

        # Generic AT commands & header switching
        self.assertIn("OK", m.handle_command("ATSP6"))
        self.assertIn("OK", m.handle_command("ATAT2"))
        self.assertIn("OK", m.handle_command("ATSH7E1"))
        self.assertEqual(m.header, "7E1")

    def test_all_nine_pids_roundtrip_math(self) -> None:
        m = elm.DefenderELM327Mock(scenario="trail", animate=False)
        m.handle_command("ATE0")
        m.handle_command("ATS1")
        st = m.state

        # Coolant (0105): (A - 40) C -> F
        b = _extract_hex_bytes(m.handle_command("01051"))
        self.assertEqual(b[:2], [0x41, 0x05])
        coolant_f = (b[2] - 40) * 9.0 / 5.0 + 32.0
        self.assertAlmostEqual(coolant_f, st.coolant_f, delta=1.5)

        # Baro (0133) + MAP (010B) -> Boost PSI
        b_baro = _extract_hex_bytes(m.handle_command("01331"))
        b_map = _extract_hex_bytes(m.handle_command("010B1"))
        self.assertEqual(b_baro[:2], [0x41, 0x33])
        self.assertEqual(b_map[:2], [0x41, 0x0B])
        boost_psi = (b_map[2] - b_baro[2]) * 0.14503774
        self.assertAlmostEqual(boost_psi, st.boost_psi, delta=0.25)

        # IAT (010F)
        b_iat = _extract_hex_bytes(m.handle_command("010F1"))
        self.assertEqual(b_iat[:2], [0x41, 0x0F])
        self.assertAlmostEqual((b_iat[2] - 40) * 9.0 / 5.0 + 32.0, st.iat_f, delta=1.5)

        # Engine Load (0104)
        b_load = _extract_hex_bytes(m.handle_command("01041"))
        self.assertEqual(b_load[:2], [0x41, 0x04])
        self.assertAlmostEqual(b_load[2] * 100.0 / 255.0, st.engine_load_pct, delta=0.5)

        # 12V Battery (0142)
        b_v = _extract_hex_bytes(m.handle_command("01421"))
        self.assertEqual(b_v[:2], [0x41, 0x42])
        mv = (b_v[2] << 8) | b_v[3]
        self.assertAlmostEqual(mv / 1000.0, st.batt_v, delta=0.01)

        # SAE Engine Oil Temp (7E0 -> 015C) & JLR Engine Oil Pressure (7E0 -> 220415)
        m.handle_command("ATSH7E0")
        b_oil = _extract_hex_bytes(m.handle_command("015C1"))
        self.assertEqual(b_oil[:2], [0x41, 0x5C])
        self.assertAlmostEqual((b_oil[2] - 40) * 9.0 / 5.0 + 32.0, st.oil_f, delta=1.5)
        b_op = _extract_hex_bytes(m.handle_command("220415"))
        self.assertEqual(b_op[:3], [0x62, 0x04, 0x15])
        kpa = (b_op[3] << 8) | b_op[4]
        self.assertAlmostEqual(kpa * 0.14503774, st.oil_press_psi, delta=0.25)

        # JLR Trans Temp (7E1 -> 221E69)
        m.handle_command("ATSH7E1")
        b_trans = _extract_hex_bytes(m.handle_command("221E69"))
        self.assertEqual(b_trans[:3], [0x62, 0x1E, 0x69])
        self.assertAlmostEqual((b_trans[3] - 40) * 9.0 / 5.0 + 32.0, st.trans_f, delta=1.5)

        # JLR Torque Converter Temp (7E1 -> 221F12)
        b_tqc = _extract_hex_bytes(m.handle_command("221F12"))
        self.assertEqual(b_tqc[:3], [0x62, 0x1F, 0x12])
        self.assertAlmostEqual((b_tqc[3] * 2 - 40) * 9.0 / 5.0 + 32.0, st.tq_conv_f, delta=2.5)

        # JLR 48V MHEV SOC (7E4 -> 22F45B)
        m.handle_command("ATSH7E4")
        b_soc = _extract_hex_bytes(m.handle_command("22F45B"))
        self.assertEqual(b_soc[:3], [0x62, 0xF4, 0x5B])
        self.assertAlmostEqual(b_soc[3] * 100.0 / 255.0, st.mhev_soc_pct, delta=0.5)

    def test_can_header_gating_and_unknown_pids(self) -> None:
        m = elm.DefenderELM327Mock(scenario="cruise", animate=False)
        m.handle_command("ATE0")

        m.handle_command("ATSH7E1")
        self.assertIn("NO DATA", m.handle_command("22F45B"))

        m.handle_command("ATSH7E0")
        self.assertIn("NO DATA", m.handle_command("221E69"))
        self.assertIn("NO DATA", m.handle_command("221F12"))
        self.assertIn("NO DATA", m.handle_command("22F45B"))
        self.assertIn("NO DATA", m.handle_command("0199"))

    def test_scenarios_clamping_and_animation(self) -> None:
        m = elm.DefenderELM327Mock(scenario="fault", animate=False)
        m.handle_command("ATE0")
        self.assertFalse(m.set_scenario("does_not_exist"))
        for name in ("cruise", "trail", "alert", "fault"):
            self.assertTrue(m.set_scenario(name))

        # Clearing DTCs must NOT mutate SCENARIOS["fault"] template
        m.handle_command("04")
        self.assertEqual(len(elm.SCENARIOS["fault"].dtcs), 2)

        # Extreme out-of-range state values clamp cleanly to 8/16-bit bounds
        m.state.coolant_f = -200.0
        m.state.batt_v = 99.9
        m.state.engine_load_pct = 150.0
        self.assertEqual(_extract_hex_bytes(m.handle_command("0105"))[2], 0x00)
        self.assertEqual(_extract_hex_bytes(m.handle_command("0142"))[2:4], [0xFF, 0xFF])
        self.assertEqual(_extract_hex_bytes(m.handle_command("0104"))[2], 0xFF)

        # Animated state keeps percentages bounded [0, 100]
        m_anim = elm.DefenderELM327Mock(scenario="alert", animate=True)
        live = m_anim._live_state()
        self.assertGreaterEqual(live.engine_load_pct, 0.0)
        self.assertLessEqual(live.engine_load_pct, 100.0)
        self.assertGreaterEqual(live.mhev_soc_pct, 0.0)
        self.assertLessEqual(live.mhev_soc_pct, 100.0)

    def test_tcp_server_fragmented_and_pipelined(self) -> None:
        m = elm.DefenderELM327Mock(scenario="fault", animate=False)
        stop_evt = threading.Event()
        ready_evt = threading.Event()
        port_box: list[int] = []

        def on_ready(port: int) -> None:
            port_box.append(port)
            ready_evt.set()

        srv_thread = threading.Thread(
            target=elm.run_tcp_server,
            args=(m, "127.0.0.1", 0, stop_evt, on_ready),
            daemon=True,
        )
        srv_thread.start()
        self.assertTrue(ready_evt.wait(timeout=3.0))
        port = port_box[0]

        try:
            with socket.create_connection(("127.0.0.1", port), timeout=3.0) as sock:
                sock.settimeout(2.0)
                # Pipelined AT commands + fragmented 0105
                sock.sendall(b"ATE0\rATS0\r\n")
                sock.sendall(b"01")
                sock.sendall(b"05\r")
                data = b""
                while data.count(b">") < 3:
                    chunk = sock.recv(256)
                    if not chunk:
                        break
                    data += chunk
                text = data.decode("ascii")
                self.assertIn("OK", text)
                self.assertIn("4105", text)
        finally:
            stop_evt.set()
            srv_thread.join(timeout=3.0)

    def test_stdio_repl(self) -> None:
        m = elm.DefenderELM327Mock(scenario="cruise", animate=False)
        fake_in = io.StringIO("ATE0\nscenario fault\nscenario badname\n03\n04\n\nquit\n")
        fake_out = io.StringIO()
        with umock.patch.object(sys, "stdin", fake_in), umock.patch.object(sys, "stdout", fake_out):
            elm.run_stdio_repl(m)
        out = fake_out.getvalue()
        self.assertIn("Scenario -> fault", out)
        self.assertIn("Unknown scenario: badname", out)
        self.assertIn("43 02 02 99 C1 00", out)
        self.assertIn("44", out)


class TestP400PidProbe(unittest.TestCase):
    def test_classify_probe_response_edge_cases(self) -> None:
        # Regression: legitimate 0x7F data byte (Coolant 87C / MAP 127 kPa / Load 50%) MUST be HIT!
        self.assertEqual(probe.classify_probe_response("0105", "7E8 03 41 05 7F"), "HIT")
        self.assertEqual(probe.classify_probe_response("010B", "41 0B 7F"), "HIT")
        self.assertEqual(probe.classify_probe_response("2203F4", "7E8 05 62 03 F4 05 7F"), "HIT")

        # UDS negative responses MUST be MISS, while 7F 22 78 ResponsePending + valid 62 reply MUST be HIT
        self.assertEqual(probe.classify_probe_response("2203F4", "7E8 03 7F 22 31"), "MISS")
        self.assertEqual(probe.classify_probe_response("2203F4", "7F 22 31"), "MISS")
        self.assertEqual(probe.classify_probe_response("221E1C", "7F 22 78"), "MISS")
        self.assertEqual(probe.classify_probe_response("2203F4", "62 03 F4 05 8E\r7F 22 31>"), "MISS")
        self.assertEqual(probe.classify_probe_response("2203F4", "7F 22 78\r7F 22 31>"), "MISS")
        self.assertEqual(probe.classify_probe_response("221E1C", "7E9 03 7F 22 78\n7E9 04 62 1E 1C 81"), "HIT")
        # No-space ISO-TP frame prefix must also classify cleanly as HIT
        self.assertEqual(probe.classify_probe_response("221E1C", "0:62 1E 1C 81"), "HIT")

        # Hard ELM327 errors MUST be MISS (previously false HIT!)
        for err in ("", "NO DATA", "TIMEOUT", "ERROR", "UNABLE TO CONNECT", "CAN ERROR", "STOPPED", "?"):
            self.assertEqual(probe.classify_probe_response("0105", err), "MISS", f"Expected MISS for {err!r}")

        # Wrong PID reply MUST be MISS
        self.assertEqual(probe.classify_probe_response("0105", "7E8 03 41 0F 46"), "MISS")

    def test_probe_list_covers_all_firmware_pids(self) -> None:
        pairs = {(hdr, pid) for _, hdr, pid, _ in probe.PROBE_LIST}
        required = {
            ("7E0", "0105"),
            ("7E0", "0133"),
            ("7E0", "010B"),
            ("7E0", "010F"),
            ("7E0", "0104"),
            ("7E0", "0142"),
            ("7E0", "015C"),
            ("7E0", "220415"),
            ("7E1", "221E69"),
            ("7E1", "221F12"),
            ("7E4", "22F45B"),
        }
        self.assertTrue(required.issubset(pairs))

    def test_run_probe_with_mocked_bleak(self) -> None:
        elm_mock = elm.DefenderELM327Mock(scenario="cruise", animate=False)
        atsh_calls: list[str] = []

        class FakeDevice:
            name = "OBDLink CX Mock"
            address = "AA:BB:CC:DD:EE:FF"

        class FakeBleakScanner:
            @staticmethod
            async def discover(timeout: float = 10.0):
                return [FakeDevice()]

        class FakeBleakClient:
            def __init__(self, target):
                self._cb = None

            async def __aenter__(self):
                return self

            async def __aexit__(self, exc_type, exc, tb):
                return False

            async def start_notify(self, uuid: str, cb) -> None:
                self._cb = cb

            async def stop_notify(self, uuid: str) -> None:
                self._cb = None

            async def write_gatt_char(self, uuid: str, data: bytes, response: bool = False) -> None:
                cmd = data.decode("ascii").strip()
                if cmd.startswith("ATSH"):
                    atsh_calls.append(cmd)
                reply = elm_mock.handle_command(cmd).encode("ascii")
                # Deliver in 2 chunks to exercise BLE notification reassembly
                mid = max(1, len(reply) // 2)
                self._cb(0, bytearray(reply[:mid]))
                self._cb(0, bytearray(reply[mid:]))

        fake_bleak = types.ModuleType("bleak")
        fake_bleak.BleakScanner = FakeBleakScanner
        fake_bleak.BleakClient = FakeBleakClient

        with tempfile.TemporaryDirectory() as tmpdir:
            out_path = os.path.join(tmpdir, "report.json")
            with umock.patch.dict(sys.modules, {"bleak": fake_bleak}):
                asyncio.run(probe.run_probe("OBDLink", out_path))

            with open(out_path, "r", encoding="utf-8") as f:
                report = json.load(f)

        self.assertEqual(report["device"]["name"], "OBDLink CX Mock")
        self.assertEqual(len(report["results"]), len(probe.PROBE_LIST))
        # Deduplicated header switches: 7E0 -> 7E1 -> 7E4 -> 751 -> 710 -> 753 -> 761 -> 7E6
        self.assertEqual(
            atsh_calls,
            ["ATSH7E0", "ATSH7E1", "ATSH7E4", "ATSH751", "ATSH710", "ATSH753", "ATSH761", "ATSH7E6"],
        )
        by_cmd = {r["command"]: r["status"] for r in report["results"]}
        for expected_hit in ("0105", "0133", "010B", "010F", "0104", "0142", "015C", "220415", "221E69", "221F12", "22F45B"):
            self.assertEqual(by_cmd[expected_hit], "HIT")
        self.assertEqual(by_cmd["2203F3"], "MISS")


if __name__ == "__main__":
    unittest.main()
