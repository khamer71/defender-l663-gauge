#!/usr/bin/env python3
"""
Defender L663 P400 — ELM327 / OBDLink CX Mock Server

Simulates an OBDLink CX (STN2120) responding to AT setup commands, SAE Mode 01,
JLR Mode 22 (ECM 7E0 Oil, ZF 8HP TCM 7E1 Trans, BECM 7E4 48V SOC), Mode 03 DTC
scan, and Mode 04 DTC clear.

Modes:
  --mode tcp        (default) Standard-library TCP ELM327 server on 127.0.0.1:35000
  --mode stdio      Interactive terminal REPL (type ATZ, 0105, 2203F4, 03, scenario trail)
  --mode ble        BLE GATT peripheral advertising 0xFFF0/0xFFF1/0xFFF2 (requires `bless`)
  --self-test       Run built-in protocol assertions and exit 0 on pass
"""

from __future__ import annotations

import argparse
import asyncio
import math
import socket
import sys
import threading
import time
from dataclasses import dataclass, field
from typing import Callable, List, Optional


OBD_SVC_UUID = "0000fff0-0000-1000-8000-00805f9b34fb"
OBD_NOTIFY_UUID = "0000fff1-0000-1000-8000-00805f9b34fb"
OBD_WRITE_UUID = "0000fff2-0000-1000-8000-00805f9b34fb"


@dataclass
class VehicleState:
    coolant_f: float = 204.0
    oil_f: float = 216.0
    oil_press_psi: float = 43.5
    trans_f: float = 192.0
    tq_conv_f: float = 208.0
    batt_v: float = 14.3
    baro_kpa: float = 101.0
    boost_psi: float = 6.2
    iat_f: float = 86.0
    engine_load_pct: float = 42.0
    mhev_soc_pct: float = 78.0
    dtcs: List[bytes] = field(default_factory=list)


SCENARIOS = {
    "cruise": VehicleState(
        coolant_f=204.0,
        oil_f=216.0,
        oil_press_psi=43.5,
        trans_f=192.0,
        tq_conv_f=208.0,
        batt_v=14.3,
        boost_psi=6.2,
        iat_f=86.0,
        engine_load_pct=42.0,
        mhev_soc_pct=78.0,
        dtcs=[],
    ),
    "trail": VehicleState(
        coolant_f=222.0,
        oil_f=244.0,
        oil_press_psi=36.0,
        trans_f=228.0,
        tq_conv_f=264.0,
        batt_v=13.9,
        boost_psi=11.8,
        iat_f=112.0,
        engine_load_pct=68.0,
        mhev_soc_pct=62.0,
        dtcs=[],
    ),
    "alert": VehicleState(
        coolant_f=251.0,
        oil_f=278.0,
        oil_press_psi=11.0,
        trans_f=254.0,
        tq_conv_f=296.0,
        batt_v=12.0,
        boost_psi=16.5,
        iat_f=134.0,
        engine_load_pct=91.0,
        mhev_soc_pct=28.0,
        dtcs=[bytes([0x02, 0x17]), bytes([0x02, 0x18])],  # P0217, P0218
    ),
    "fault": VehicleState(
        coolant_f=212.0,
        oil_f=224.0,
        oil_press_psi=41.0,
        trans_f=205.0,
        tq_conv_f=220.0,
        batt_v=14.1,
        boost_psi=2.1,
        iat_f=92.0,
        engine_load_pct=55.0,
        mhev_soc_pct=70.0,
        dtcs=[bytes([0x02, 0x99]), bytes([0xC1, 0x00])],  # P0299, U0100
    ),
}


def f_to_c(deg_f: float) -> float:
    return (deg_f - 32.0) * 5.0 / 9.0


class DefenderELM327Mock:
    def __init__(self, scenario: str = "cruise", animate: bool = False) -> None:
        self._lock = threading.Lock()
        self.animate = animate
        self.start_time = time.monotonic()
        self.echo = True
        self.spaces = True
        self.header = "7DF"
        self.state = VehicleState()
        self.set_scenario(scenario)

    def set_scenario(self, name: str) -> bool:
        if name not in SCENARIOS:
            return False
        src = SCENARIOS[name]
        with self._lock:
            self.state = VehicleState(
                coolant_f=src.coolant_f,
                oil_f=src.oil_f,
                oil_press_psi=src.oil_press_psi,
                trans_f=src.trans_f,
                tq_conv_f=src.tq_conv_f,
                batt_v=src.batt_v,
                baro_kpa=src.baro_kpa,
                boost_psi=src.boost_psi,
                iat_f=src.iat_f,
                engine_load_pct=src.engine_load_pct,
                mhev_soc_pct=src.mhev_soc_pct,
                dtcs=list(src.dtcs),
            )
        return True

    def _fmt(self, data: List[int]) -> str:
        sep = " " if self.spaces else ""
        return sep.join(f"{b & 0xFF:02X}" for b in data)

    def _live_state(self) -> VehicleState:
        if not self.animate:
            return self.state
        t = time.monotonic() - self.start_time
        w = math.sin(t * 0.4)
        return VehicleState(
            coolant_f=self.state.coolant_f + 2.0 * w,
            oil_f=self.state.oil_f + 3.0 * w,
            oil_press_psi=max(5.0, self.state.oil_press_psi + 4.0 * math.sin(t * 0.6)),
            trans_f=self.state.trans_f + 2.5 * math.cos(t * 0.3),
            tq_conv_f=self.state.tq_conv_f + 4.0 * math.cos(t * 0.35),
            batt_v=self.state.batt_v + 0.1 * w,
            baro_kpa=self.state.baro_kpa,
            boost_psi=self.state.boost_psi + 3.5 * math.sin(t * 0.9),
            iat_f=self.state.iat_f + 1.5 * w,
            engine_load_pct=max(0.0, min(100.0, self.state.engine_load_pct + 12.0 * math.sin(t * 0.7))),
            mhev_soc_pct=max(0.0, min(100.0, self.state.mhev_soc_pct + 2.0 * w)),
            dtcs=self.state.dtcs,
        )

    def handle_command(self, raw_cmd: str) -> str:
        with self._lock:
            return self._handle_command_locked(raw_cmd)

    def _handle_command_locked(self, raw_cmd: str) -> str:
        cmd = raw_cmd.strip().upper().replace(" ", "")
        if not cmd:
            return "\r>"

        st = self._live_state()
        reply = "NO DATA"

        # AT / STN configuration commands
        if cmd == "ATZ":
            self.echo = True
            self.spaces = True
            self.header = "7DF"
            reply = "ELM327 v2.3 (OBDLink CX Mock)"
        elif cmd == "ATE0":
            self.echo = False
            reply = "OK"
        elif cmd == "ATE1":
            self.echo = True
            reply = "OK"
        elif cmd == "ATS0":
            self.spaces = False
            reply = "OK"
        elif cmd == "ATS1":
            self.spaces = True
            reply = "OK"
        elif cmd.startswith("ATSH") and len(cmd) >= 7:
            self.header = cmd[4:7]
            reply = "OK"
        elif cmd.startswith("AT"):
            reply = "OK"

        # SAE Mode 01 (accept optional trailing expected-frame digit like "01051")
        elif cmd.startswith("0105"):
            val = max(0, min(255, int(round(f_to_c(st.coolant_f) + 40.0))))
            reply = self._fmt([0x41, 0x05, val])
        elif cmd.startswith("0133"):
            val = max(0, min(255, int(round(st.baro_kpa))))
            reply = self._fmt([0x41, 0x33, val])
        elif cmd.startswith("010B"):
            map_kpa = st.baro_kpa + st.boost_psi / 0.14503774
            val = max(0, min(255, int(round(map_kpa))))
            reply = self._fmt([0x41, 0x0B, val])
        elif cmd.startswith("010F"):
            val = max(0, min(255, int(round(f_to_c(st.iat_f) + 40.0))))
            reply = self._fmt([0x41, 0x0F, val])
        elif cmd.startswith("0104"):
            val = max(0, min(255, int(round(st.engine_load_pct * 255.0 / 100.0))))
            reply = self._fmt([0x41, 0x04, val])
        elif cmd.startswith("0142"):
            mv = max(0, min(65535, int(round(st.batt_v * 1000.0))))
            reply = self._fmt([0x41, 0x42, (mv >> 8) & 0xFF, mv & 0xFF])
        elif cmd.startswith("015C"):
            val = max(0, min(255, int(round(f_to_c(st.oil_f) + 40.0))))
            reply = self._fmt([0x41, 0x5C, val])

        # JLR Mode 22 (ECM 7E0, TCM 7E1, BECM 7E4)
        elif cmd == "220415" and self.header in ("7E0", "7DF"):
            kpa = max(0, min(65535, int(round(st.oil_press_psi / 0.14503774))))
            reply = self._fmt([0x62, 0x04, 0x15, (kpa >> 8) & 0xFF, kpa & 0xFF])
        elif cmd == "221E69" and self.header in ("7E1", "7DF"):
            val = max(0, min(255, int(round(f_to_c(st.trans_f) + 40.0))))
            reply = self._fmt([0x62, 0x1E, 0x69, val])
        elif cmd == "221F12" and self.header in ("7E1", "7DF"):
            val = max(0, min(255, int(round((f_to_c(st.tq_conv_f) + 40.0) / 2.0))))
            reply = self._fmt([0x62, 0x1F, 0x12, val])
        elif cmd == "22F45B" and self.header in ("7E4", "7DF"):
            val = max(0, min(255, int(round(st.mhev_soc_pct * 255.0 / 100.0))))
            reply = self._fmt([0x62, 0xF4, 0x5B, val])

        # Mode 03 DTC scan
        elif cmd == "03":
            payload = [0x43, len(st.dtcs)]
            for code in st.dtcs:
                payload.extend(code)
            reply = self._fmt(payload)

        # Mode 04 DTC clear
        elif cmd == "04":
            self.state.dtcs.clear()
            reply = self._fmt([0x44])

        prefix = f"{cmd}\r" if self.echo else ""
        return f"{prefix}{reply}\r\r>"


def run_tcp_server(
    mock: DefenderELM327Mock,
    host: str,
    port: int,
    stop_event: Optional[threading.Event] = None,
    on_ready: Optional[Callable[[int], None]] = None,
) -> None:
    srv = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
    srv.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
    srv.bind((host, port))
    srv.listen(4)
    bound_port = srv.getsockname()[1]
    if stop_event is not None:
        srv.settimeout(0.2)
    if on_ready is not None:
        on_ready(bound_port)
    print(f"[ELM327 Mock] Listening on tcp://{host}:{bound_port} (Ctrl+C to stop)")

    def handle_client(conn: socket.socket, addr: tuple) -> None:
        print(f"[ELM327 Mock] Client connected: {addr}")
        buf = ""
        try:
            while True:
                chunk = conn.recv(256)
                if not chunk:
                    break
                buf += chunk.decode("ascii", errors="ignore")
                while "\r" in buf or "\n" in buf:
                    sep_idx = min(
                        [i for i in (buf.find("\r"), buf.find("\n")) if i != -1]
                    )
                    line = buf[:sep_idx]
                    buf = buf[sep_idx + 1 :]
                    if not line.strip():
                        continue
                    resp = mock.handle_command(line)
                    conn.sendall(resp.encode("ascii"))
        finally:
            conn.close()
            print(f"[ELM327 Mock] Client disconnected: {addr}")

    try:
        while stop_event is None or not stop_event.is_set():
            try:
                conn, addr = srv.accept()
            except socket.timeout:
                continue
            t = threading.Thread(target=handle_client, args=(conn, addr), daemon=True)
            t.start()
    except KeyboardInterrupt:
        print("\n[ELM327 Mock] Shutting down.")
    finally:
        srv.close()


def run_stdio_repl(mock: DefenderELM327Mock) -> None:
    print("Defender L663 ELM327 Mock REPL. Type AT/OBD commands, 'scenario <cruise|trail|alert|fault>', or 'quit'.")
    for raw in sys.stdin:
        line = raw.strip()
        if not line:
            continue
        if line.lower() in ("quit", "exit"):
            break
        if line.lower().startswith("scenario "):
            name = line.split(None, 1)[1].strip().lower()
            print(f"Scenario -> {name}" if mock.set_scenario(name) else f"Unknown scenario: {name}")
            continue
        print(mock.handle_command(line).replace("\r", "\n"), end="")


async def run_ble_server(mock: DefenderELM327Mock) -> None:
    try:
        from bless import BlessServer, GATTAttributePermissions, GATTCharacteristicProperties
    except ImportError:
        print(
            "BLE mode requires `bless` (`pip install bless`). Use `--mode tcp` or `--mode stdio` without extra packages.",
            file=sys.stderr,
        )
        sys.exit(2)

    server = BlessServer(name="OBDLink CX Mock")
    rx_acc = ""

    def on_write(char, value: bytearray, **kwargs) -> None:
        nonlocal rx_acc
        rx_acc += bytes(value).decode("ascii", errors="ignore")
        while "\r" in rx_acc or "\n" in rx_acc:
            sep_idx = min([i for i in (rx_acc.find("\r"), rx_acc.find("\n")) if i != -1])
            cmd = rx_acc[:sep_idx]
            rx_acc = rx_acc[sep_idx + 1 :]
            if not cmd.strip():
                continue
            resp = mock.handle_command(cmd).encode("ascii")
            server.get_characteristic(OBD_NOTIFY_UUID).value = bytearray(resp)
            server.update_value(OBD_SVC_UUID, OBD_NOTIFY_UUID)

    server.write_request_func = on_write
    await server.add_new_service(OBD_SVC_UUID)
    await server.add_new_characteristic(
        OBD_SVC_UUID,
        OBD_NOTIFY_UUID,
        GATTCharacteristicProperties.notify | GATTCharacteristicProperties.read,
        bytearray(b">"),
        GATTAttributePermissions.readable,
    )
    await server.add_new_characteristic(
        OBD_SVC_UUID,
        OBD_WRITE_UUID,
        GATTCharacteristicProperties.write | GATTCharacteristicProperties.write_without_response,
        None,
        GATTAttributePermissions.writeable,
    )
    await server.start()
    print("[ELM327 Mock] BLE GATT peripheral advertising as 'OBDLink CX Mock' (0xFFF0). Press Ctrl+C to stop.")
    try:
        while True:
            await asyncio.sleep(1.0)
    except KeyboardInterrupt:
        await server.stop()


def run_self_test() -> None:
    m = DefenderELM327Mock(scenario="fault", animate=False)
    assert "ELM327" in m.handle_command("ATZ")
    assert "OK" in m.handle_command("ATE0")
    assert "OK" in m.handle_command("ATS0")
    assert m.handle_command("01051").startswith("4105")
    assert m.handle_command("01331").startswith("4133")
    assert m.handle_command("010B1").startswith("410B")
    assert m.handle_command("01421").startswith("4142")
    assert "OK" in m.handle_command("ATSH7E0")
    assert m.handle_command("015C1").startswith("415C")
    assert m.handle_command("220415").startswith("620415")
    assert "OK" in m.handle_command("ATSH7E1")
    assert m.handle_command("221E69").startswith("621E69")
    assert m.handle_command("221F12").startswith("621F12")
    assert "OK" in m.handle_command("ATSH7E4")
    assert m.handle_command("22F45B").startswith("62F45B")
    dtc_resp = m.handle_command("03")
    assert dtc_resp.startswith("43020299C100"), f"Unexpected DTC reply: {dtc_resp!r}"
    assert m.handle_command("04").startswith("44")
    assert m.handle_command("03").startswith("4300")
    print("[PASS] ble_elm327_mock self-test passed (AT + Mode 01 + JLR Mode 22 + Mode 03/04)")


def main() -> None:
    ap = argparse.ArgumentParser(description="Defender L663 ELM327 / OBDLink CX Mock Server")
    ap.add_argument("--mode", choices=("tcp", "stdio", "ble"), default="tcp")
    ap.add_argument("--host", default="127.0.0.1")
    ap.add_argument("--port", type=int, default=35000)
    ap.add_argument("--scenario", choices=tuple(SCENARIOS.keys()), default="cruise")
    ap.add_argument("--animate", action="store_true", help="Add gentle sinusoidal motion to sensor values")
    ap.add_argument("--self-test", action="store_true", help="Run protocol self-test and exit")
    args = ap.parse_args()

    if args.self_test:
        run_self_test()
        return

    mock = DefenderELM327Mock(scenario=args.scenario, animate=args.animate)
    if args.mode == "tcp":
        run_tcp_server(mock, args.host, args.port)
    elif args.mode == "stdio":
        run_stdio_repl(mock)
    elif args.mode == "ble":
        asyncio.run(run_ble_server(mock))


if __name__ == "__main__":
    main()
