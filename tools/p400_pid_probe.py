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
    ("ECM", "7E0", "015C", "SAE Standard Engine Oil Temp (if supported)"),
    ("ECM", "7E0", "2203F4", "JLR Candidate: Engine Oil Temp #1"),
    ("ECM", "7E0", "22F45C", "JLR Candidate: Engine Oil Temp #2 (UDS mirror of 015C)"),
    ("ECM", "7E0", "220523", "JLR Candidate: Engine Oil Temp #3"),
    ("TCM", "7E1", "221E1C", "JLR/ZF 8HP Candidate: Trans Fluid Temp #1"),
    ("TCM", "7E1", "221940", "JLR/ZF 8HP Candidate: Trans Fluid Temp #2"),
    ("TCM", "7E1", "223B01", "JLR/ZF 8HP Candidate: Trans Fluid Temp #3"),
    ("BECM", "7E4", "224903", "JLR MHEV Candidate: 48V Battery SOC #1"),
    ("BECM", "7E4", "224801", "JLR MHEV Candidate: 48V Battery SOC #2"),
    ("BECM", "7E4", "22DD01", "JLR MHEV Candidate: 48V Pack Voltage / Status"),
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

    # Parse space-separated tokens, skipping 3-char CAN headers (7E8/7E9/7EC) and frame indexes (0:)
    byte_vals: List[int] = []
    for raw_tok in upper.replace("\n", " ").replace("\r", " ").split():
        tok = raw_tok.strip(">")
        if not tok:
            continue
        if len(tok) == 2 and tok[1] == ":" and tok[0] in "0123456789ABCDEF":
            continue
        if len(tok) == 3 and all(c in "0123456789ABCDEF" for c in tok):
            continue  # 11-bit CAN ID (e.g. 7E8) or ISO-TP 3-nibble length
        if len(tok) >= 2 and len(tok) % 2 == 0 and all(c in "0123456789ABCDEF" for c in tok):
            for i in range(0, len(tok), 2):
                byte_vals.append(int(tok[i : i + 2], 16))

    if len(byte_vals) < 3:
        return "MISS"
    # Reject UDS/OBD Negative Response: [7F, sid, nrc] or [pci_len<=7, 7F, sid, nrc]
    if byte_vals[0] == 0x7F or (len(byte_vals) >= 4 and byte_vals[0] <= 0x07 and byte_vals[1] == 0x7F):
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
            return rx_buf.decode("ascii", errors="ignore").replace("\r", " ").strip(" >")

        print("Initializing STN2120 / ELM327...")
        for c in INIT_CMDS:
            r = await send_cmd(c, timeout=3.0 if c == "ATZ" else 1.5)
            print(f"  {c:8s} -> {r}")

        results: List[Dict[str, str]] = []
        active_hdr = ""
        for mod, hdr, pid, desc in PROBE_LIST:
            if hdr != active_hdr:
                await send_cmd(f"ATSH{hdr}")
                active_hdr = hdr
            resp = await send_cmd(pid, timeout=1.5)
            status = classify_probe_response(pid, resp)
            print(f"[{status:4s}] {mod:4s} ({hdr}) {pid:8s} | {desc:42s} | {resp}")
            results.append({
                "module": mod,
                "header": hdr,
                "command": pid,
                "description": desc,
                "status": status,
                "raw_response": resp,
            })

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
