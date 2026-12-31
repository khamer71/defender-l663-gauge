#!/usr/bin/env python3
"""
Land Rover Defender L663 P400 — One-Shot OBDLink CX PID Prober

Connects to an OBDLink CX over BLE (using `bleak`), runs standard ELM327/STN2120
setup for L663 HS-CAN (ISO 15765-4 11-bit 500 kbps), queries supported SAE Mode 01
bitmasks, and probes candidate JLR Mode 22 PIDs across:
  - 7E0 (ECM): Engine Oil Temp candidates
  - 7E1 (TCM): ZF 8HP76 Transmission Fluid Temp candidates
  - 7E4 (BECM): 48V MHEV Battery SOC candidates

Usage:
  pip install bleak
  python tools/p400_pid_probe.py --out p400_probe_report.json
"""

from __future__ import annotations

import argparse
import asyncio
import json
import sys
from datetime import datetime, timezone
from typing import Dict, List, Tuple


OBD_SVC_UUID = "0000fff0-0000-1000-8000-00805f9b34fb"
OBD_NOTIFY_UUID = "0000fff1-0000-1000-8000-00805f9b34fb"
OBD_WRITE_UUID = "0000fff2-0000-1000-8000-00805f9b34fb"

INIT_CMDS = ["ATZ", "ATE0", "ATL0", "ATS1", "ATH1", "ATCAF1", "ATSP6"]

# (module_name, can_header, pid_cmd, description)
PROBE_LIST: List[Tuple[str, str, str, str]] = [
    ("ECM", "7E0", "0100", "Mode 01 Supported PIDs 01-20"),
    ("ECM", "7E0", "0120", "Mode 01 Supported PIDs 21-40"),
    ("ECM", "7E0", "0140", "Mode 01 Supported PIDs 41-60"),
    ("ECM", "7E0", "0105", "Coolant Temp"),
    ("ECM", "7E0", "0133", "Barometric Pressure"),
    ("ECM", "7E0", "010B", "Intake Manifold Absolute Pressure"),
    ("ECM", "7E0", "010F", "Intake Air Temp"),
    ("ECM", "7E0", "0104", "Calculated Engine Load"),
    ("ECM", "7E0", "0142", "Control Module 12V Voltage"),
    ("ECM", "7E0", "015C", "Engine Oil Temp (SAE Mode 01 confirmed)"),
    ("ECM", "7E0", "2203F3", "L663 Sump Oil Temp (alt)"),
    ("ECM", "7E0", "220415", "L663 Engine Oil Pressure (kPa)"),
    ("ECM", "7E0", "221E00", "L663 Calculated Engine Torque (Nm)"),
    ("TCM", "7E1", "221E69", "L663 ZF 8HP Trans Fluid Temp"),
    ("TCM", "7E1", "221F12", "L663 ZF 8HP Torque Converter Temp"),
    ("TCM", "7E1", "221E1F", "L663 ZF 8HP Gear Engaged"),
    ("TCM", "7E1", "221E12", "L663 ZF 8HP Gear Commanded"),
    ("TCM", "7E1", "22201C", "L663 TCM Park/Neutral Status (not T-Case range)"),
    ("TCM", "7E1", "22D9E0", "L663 Engine Torque at TCM (Nm)"),
    ("BECM", "7E4", "22F45B", "L663 48V MHEV Battery SOC %"),
    ("BECM", "7E4", "015B", "SAE Hybrid Battery Pack SOC % (alt)"),
    ("BECM", "7E4", "22490F", "L663 48V Pack Voltage (V)"),
    ("BECM", "7E4", "224903", "L663 48V Max Cell Voltage (mV)"),
    ("BECM", "7E4", "224904", "L663 48V Min Cell Voltage (mV)"),
    ("BECM", "7E4", "224905", "L663 48V Battery Max Temp"),
    ("BECM", "7E4", "224906", "L663 48V Battery Min Temp"),
    ("BECM", "7E4", "224801", "L663 48V BECM Raw / Pack Current"),
    ("TPMS", "751", "222076", "L663 Front-Left Tire Pressure"),
    ("TPMS", "751", "222077", "L663 Front-Right Tire Pressure"),
    ("TPMS", "751", "222078", "L663 Rear-Right Tire Pressure"),
    ("TPMS", "751", "222079", "L663 Rear-Left Tire Pressure"),
    ("TPMS", "751", "22207A", "L663 Spare Tire Pressure"),
    ("TPMS", "751", "222A0A", "L663 Front-Left Tire Temp"),
    ("TPMS", "751", "222A0B", "L663 Front-Right Tire Temp"),
    ("TPMS", "751", "222A0C", "L663 Rear-Left Tire Temp"),
    ("TPMS", "751", "222A0D", "L663 Rear-Right Tire Temp"),
    ("AIRSUS", "710", "223B03", "L663 Front-Right Air Spring Pressure"),
    ("AIRSUS", "710", "223B04", "L663 Front-Left Air Spring Pressure"),
    ("AIRSUS", "710", "223B05", "L663 Rear-Right Air Spring Pressure"),
    ("AIRSUS", "710", "223B06", "L663 Rear-Left Air Spring Pressure"),
    ("AIRSUS", "710", "223B3C", "L663 Air Suspension Height"),
    ("AIRSUS", "710", "223B4D", "L663 Terrain / Driving Mode"),
    ("DCDC", "753", "224837", "L663 DC-DC Converter HV Input Voltage"),
    ("DCDC", "753", "22DD02", "L663 DC-DC 12V Battery Voltage"),
    ("TCCM", "761", "22F188", "TCCM (Center Diff) ECU SW ID"),
    ("TCCM", "761", "22D11C", "L663 TCCM Status DID (OBDb)"),
    ("TCCM", "761", "22D125", "L663 TCCM Range Actuator Pos (+=4-HI / -=4-LO)"),
    ("WHL", "7E6", "222808", "L663 4-Corner Wheel Speeds"),
]


HARD_ERRORS = ("NO DATA", "ERROR", "UNABLE", "STOPPED", "TIMEOUT", "?")


def classify_probe_response(pid: str, resp: str) -> str:
    """Classify an ELM327 probe response as HIT or MISS without false 0x7F positives."""
    if not resp:
        return "MISS"
    upper = resp.upper()
    if any(err in upper for err in HARD_ERRORS):
        return "MISS"

    cmd = pid.strip().upper().replace(" ", "")
    expected_prefix: List[int] = []
    if cmd.startswith("01") and len(cmd) >= 4:
        expected_prefix = [0x41, int(cmd[2:4], 16)]
    elif cmd.startswith("22") and len(cmd) >= 6:
        expected_prefix = [0x62, int(cmd[2:4], 16), int(cmd[4:6], 16)]

    # Parse line-by-line so UDS 7F <sid> 78 (ResponsePending) is skipped while terminal 7F rejects immediately
    byte_vals: List[int] = []
    for raw_line in upper.replace("\r\n", "\n").replace("\r", "\n").splitlines():
        s = raw_line.lstrip(" \t>")
        # Strip leading ISO-TP frame index prefix even without space (e.g. "0:62 1E 1C 81")
        if len(s) >= 2 and s[0] in "0123456789ABCDEF" and s[1] == ":":
            s = s[2:].lstrip(" \t")
        line_bytes: List[int] = []
        valid_hex_line = True
        for raw_tok in s.split():
            tok = raw_tok.strip(">")
            if not tok:
                continue
            if len(tok) == 3 and all(c in "0123456789ABCDEF" for c in tok):
                continue  # 11-bit CAN ID (e.g. 7E8) or ISO-TP 3-nibble length
            if len(tok) >= 2 and len(tok) % 2 == 0 and all(c in "0123456789ABCDEF" for c in tok):
                for i in range(0, len(tok), 2):
                    line_bytes.append(int(tok[i : i + 2], 16))
            else:
                valid_hex_line = False
                break
        if not valid_hex_line or not line_bytes:
            continue
        is_pending = (
            (len(line_bytes) >= 3 and line_bytes[0] == 0x7F and line_bytes[2] == 0x78)
            or (len(line_bytes) >= 4 and line_bytes[0] <= 0x07 and line_bytes[1] == 0x7F and line_bytes[3] == 0x78)
        )
        if is_pending:
            continue
        is_hard_neg = (
            (len(line_bytes) >= 3 and line_bytes[0] == 0x7F)
            or (len(line_bytes) >= 4 and line_bytes[0] <= 0x07 and line_bytes[1] == 0x7F)
        )
        if is_hard_neg:
            return "MISS"
        byte_vals.extend(line_bytes)

    if len(byte_vals) < 3:
        return "MISS"

    if expected_prefix:
        plen = len(expected_prefix)
        for i in range(len(byte_vals) - plen + 1):
            if byte_vals[i : i + plen] == expected_prefix and i + plen < len(byte_vals):
                return "HIT"
        return "MISS"

    return "HIT"


async def run_probe(device_filter: str, out_path: str) -> None:
    try:
        from bleak import BleakClient, BleakScanner
    except ImportError:
        print("This script requires `bleak`. Install with: pip install bleak", file=sys.stderr)
        sys.exit(2)

    print(f"Scanning for BLE OBD adapter matching '{device_filter}' (10s)...")
    devices = await BleakScanner.discover(timeout=10.0)
    target = None
    for d in devices:
        name = d.name or ""
        if device_filter.lower() in name.lower():
            target = d
            break

    if not target:
        print(f"No BLE device matching '{device_filter}' found. Make sure ignition is ON and OBDLink CX LED is blue.")
        sys.exit(1)

    print(f"Connecting to {target.name} ({target.address})...")
    rx_buf = bytearray()
    prompt_evt = asyncio.Event()

    def on_notify(_handle: int, data: bytearray) -> None:
        rx_buf.extend(data)
        if b">" in data:
            prompt_evt.set()

    async with BleakClient(target) as client:
        await client.start_notify(OBD_NOTIFY_UUID, on_notify)

        async def send_cmd(cmd: str, timeout: float = 2.0) -> str:
            rx_buf.clear()
            prompt_evt.clear()
            await client.write_gatt_char(OBD_WRITE_UUID, f"{cmd}\r".encode("ascii"), response=False)
            try:
                await asyncio.wait_for(prompt_evt.wait(), timeout=timeout)
            except asyncio.TimeoutError:
                return "TIMEOUT"
            return rx_buf.decode("ascii", errors="ignore").replace("\r\n", "\n").replace("\r", "\n").strip(" >\n")

        print("Initializing STN2120 / ELM327...")
        for c in INIT_CMDS:
            r = await send_cmd(c, timeout=3.0 if c == "ATZ" else 1.5)
            display_r = " ".join(r.split())
            print(f"  {c:8s} -> {display_r}")

        results: List[Dict[str, str]] = []
        active_hdr = ""
        for mod, hdr, pid, desc in PROBE_LIST:
            if hdr != active_hdr:
                await send_cmd(f"ATSH{hdr}")
                rx_hdr = f"{int(hdr, 16) + 8:03X}"
                await send_cmd(f"ATCRA{rx_hdr}")
                active_hdr = hdr
            resp = await send_cmd(pid, timeout=1.5)
            status = classify_probe_response(pid, resp)
            display_resp = " ".join(resp.split())
            print(f"[{status:4s}] {mod:4s} ({hdr}) {pid:8s} | {desc:42s} | {display_resp}")
            results.append({
                "module": mod,
                "header": hdr,
                "command": pid,
                "description": desc,
                "status": status,
                "raw_response": display_resp,
            })

        await send_cmd("ATCRA")
        await client.stop_notify(OBD_NOTIFY_UUID)

    report = {
        "timestamp_utc": datetime.now(timezone.utc).isoformat(),
        "device": {"name": target.name, "address": target.address},
        "results": results,
    }
    with open(out_path, "w", encoding="utf-8") as f:
        json.dump(report, f, indent=2)
    print(f"\nSaved probe report to {out_path}")


def main() -> None:
    ap = argparse.ArgumentParser(description="Defender L663 P400 OBDLink CX BLE PID Prober")
    ap.add_argument("--device", default="OBDLink", help="BLE device name substring (default: OBDLink)")
    ap.add_argument("--out", default="p400_probe_report.json", help="Output JSON report path")
    args = ap.parse_args()
    asyncio.run(run_probe(args.device, args.out))


if __name__ == "__main__":
    main()
