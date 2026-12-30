# Bench Tools (`tools/`)

Utilities for desk testing and vehicle PID discovery without needing to flash every iteration in the driveway:

## 1. `ble_elm327_mock.py` — Defender L663 P400 ELM327 / OBDLink CX Simulator
Simulates an **OBDLink CX** (`STN2120`) responding to `AT` init commands, SAE Mode 01 PIDs, JLR Mode 22 PIDs (`7E0` Oil, `7E1` ZF 8HP Trans, `7E4` 48V SOC), Mode 03 DTC scan, and Mode 04 DTC clear across 4 scenarios (`cruise`, `trail`, `alert`, `fault`).

```bash
# Quick protocol self-test (no extra dependencies)
python tools/ble_elm327_mock.py --self-test

# Interactive command REPL
python tools/ble_elm327_mock.py --mode stdio --scenario fault

# Local TCP ELM327 server (default 127.0.0.1:35000) with gentle live motion
python tools/ble_elm327_mock.py --mode tcp --scenario trail --animate

# Optional BLE GATT peripheral advertising 0xFFF0/0xFFF1/0xFFF2 to ESP32-P4 (requires `pip install bless`)
python tools/ble_elm327_mock.py --mode ble --scenario cruise --animate
```

## 2. `p400_pid_probe.py` — One-Shot US-Spec Defender 110 P400 PID Prober
Connects directly to your real **OBDLink CX** over BLE (`pip install bleak`), logs supported Mode 01 bitmasks, and probes candidate JLR Mode 22 PIDs across `7E0` (ECM), `7E1` (ZF 8HP TCM), and `7E4` (48V BECM) into a JSON report.

```bash
pip install bleak
python tools/p400_pid_probe.py --out p400_probe_report.json
```
