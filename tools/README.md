# Bench Tools (`tools/`)

Planned utilities for desk testing without sitting in the Defender:
- `ble_elm327_mock.py` — Lightweight Python BLE GATT server simulating an OBDLink CX / ELM327 adapter responding to `AT` commands, Mode 01 PIDs, and JLR Mode 22 PIDs.
- `p400_pid_probe.py` — One-shot probe script to log supported Mode 01 and candidate JLR Mode 22 PIDs on the US-spec Defender 110 P400.
