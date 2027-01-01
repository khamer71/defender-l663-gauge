#!/usr/bin/env python3
"""
LVGL screenshot converter and visual regression checker (zero external dependencies).

Usage:
  python tools/visual_regression.py --update   # Convert build/shot_*.ppm -> tests/golden/shot_*.png
  python tools/visual_regression.py --check    # Convert to build/screenshots/*.png & diff vs tests/golden/
"""

from __future__ import annotations

import argparse
import glob
import os
import struct
import sys
import zlib
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[1]
DEFAULT_BUILD_DIR = REPO_ROOT / "build"
DEFAULT_OUT_DIR = REPO_ROOT / "build" / "screenshots"
DEFAULT_GOLDEN_DIR = REPO_ROOT / "tests" / "golden"

PNG_SIG = b"\x89PNG\r\n\x1a\n"


def _png_chunk(tag: bytes, data: bytes) -> bytes:
    crc = zlib.crc32(tag + data) & 0xFFFFFFFF
    return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", crc)


def read_ppm(path: Path) -> tuple[int, int, bytes]:
    with path.open("rb") as f:
        magic = f.readline().strip()
        if magic != b"P6":
            raise ValueError(f"Unsupported PPM format in {path}: {magic!r}")
        line = f.readline()
        while line.startswith(b"#"):
            line = f.readline()
        w, h = map(int, line.split())
        maxval = f.readline().strip()
        if maxval != b"255":
            raise ValueError(f"Unsupported PPM maxval in {path}: {maxval!r}")
        raw = f.read()
    expected = w * h * 3
    if len(raw) != expected:
        raise ValueError(f"Corrupt PPM {path}: expected {expected} bytes, got {len(raw)}")
    return w, h, raw


def write_png_rgb(path: Path, w: int, h: int, raw: bytes) -> None:
    stride = w * 3
    rows = b"".join(b"\x00" + raw[y * stride : (y + 1) * stride] for y in range(h))
    png = (
        PNG_SIG
        + _png_chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
        + _png_chunk(b"IDAT", zlib.compress(rows, 9))
        + _png_chunk(b"IEND", b"")
    )
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(png)


def _paeth(a: int, b: int, c: int) -> int:
    p = a + b - c
    pa = abs(p - a)
    pb = abs(p - b)
    pc = abs(p - c)
    if pa <= pb and pa <= pc:
        return a
    return b if pb <= pc else c


def read_png_rgb(path: Path) -> tuple[int, int, bytes]:
    data = path.read_bytes()
    if not data.startswith(PNG_SIG):
        raise ValueError(f"Invalid PNG signature: {path}")
    pos = len(PNG_SIG)
    w = h = 0
    idat_parts: list[bytes] = []
    while pos < len(data):
        length = struct.unpack(">I", data[pos : pos + 4])[0]
        tag = data[pos + 4 : pos + 8]
        payload = data[pos + 8 : pos + 8 + length]
        pos += 12 + length
        if tag == b"IHDR":
            w, h, bit_depth, color_type, comp, flt, interlace = struct.unpack(">IIBBBBB", payload)
            if (bit_depth, color_type, comp, flt, interlace) != (8, 2, 0, 0, 0):
                raise ValueError(
                    f"Unsupported PNG format in {path}: depth={bit_depth} color={color_type}"
                )
        elif tag == b"IDAT":
            idat_parts.append(payload)
        elif tag == b"IEND":
            break

    decompressed = zlib.decompress(b"".join(idat_parts))
    stride = w * 3
    row_len = stride + 1
    if len(decompressed) != h * row_len:
        raise ValueError(f"Unexpected PNG data size in {path}")

    # Fast path when all rows use filter type 0 (our writer always emits filter 0)
    if all(decompressed[y * row_len] == 0 for y in range(h)):
        raw = b"".join(
            decompressed[y * row_len + 1 : (y + 1) * row_len] for y in range(h)
        )
        return w, h, raw

    # General PNG unfilter (filters 0..4) for externally saved RGB PNGs
    out = bytearray(h * stride)
    prev = bytes(stride)
    for y in range(h):
        base = y * row_len
        ftype = decompressed[base]
        src = decompressed[base + 1 : base + row_len]
        cur = bytearray(stride)
        if ftype == 0:
            cur[:] = src
        elif ftype == 1:
            for i in range(stride):
                left = cur[i - 3] if i >= 3 else 0
                cur[i] = (src[i] + left) & 0xFF
        elif ftype == 2:
            for i in range(stride):
                cur[i] = (src[i] + prev[i]) & 0xFF
        elif ftype == 3:
            for i in range(stride):
                left = cur[i - 3] if i >= 3 else 0
                cur[i] = (src[i] + ((left + prev[i]) >> 1)) & 0xFF
        elif ftype == 4:
            for i in range(stride):
                left = cur[i - 3] if i >= 3 else 0
                up = prev[i]
                up_left = prev[i - 3] if i >= 3 else 0
                cur[i] = (src[i] + _paeth(left, up, up_left)) & 0xFF
        else:
            raise ValueError(f"Unsupported PNG filter {ftype} in {path}")
        out[y * stride : (y + 1) * stride] = cur
        prev = bytes(cur)
    return w, h, bytes(out)


def compare_rgb(
    w: int,
    h: int,
    cur_raw: bytes,
    ref_raw: bytes,
    channel_tol: int,
) -> tuple[int, int, bytes | None]:
    """Return (changed_pixels, max_channel_delta, diff_rgb_or_none)."""
    if cur_raw == ref_raw:
        return 0, 0, None

    stride = w * 3
    changed = 0
    max_delta = 0
    diff = bytearray(len(cur_raw))

    for y in range(h):
        r0 = y * stride
        r1 = r0 + stride
        cur_row = cur_raw[r0:r1]
        ref_row = ref_raw[r0:r1]
        if cur_row == ref_row:
            # Dim unchanged rows so changed pixels pop visually
            for i in range(r0, r1):
                diff[i] = cur_raw[i] // 3
            continue

        for x in range(0, stride, 3):
            idx = r0 + x
            dr = abs(cur_row[x] - ref_row[x])
            dg = abs(cur_row[x + 1] - ref_row[x + 1])
            db = abs(cur_row[x + 2] - ref_row[x + 2])
            d = dr if dr >= dg else dg
            if db > d:
                d = db
            if d > max_delta:
                max_delta = d
            if d > channel_tol:
                changed += 1
                diff[idx] = 255
                diff[idx + 1] = 0
                diff[idx + 2] = 255
            else:
                diff[idx] = cur_row[x] // 3
                diff[idx + 1] = cur_row[x + 1] // 3
                diff[idx + 2] = cur_row[x + 2] // 3

    return changed, max_delta, bytes(diff) if changed > 0 else None


def find_ppm_shots(build_dir: Path) -> list[Path]:
    shots = sorted(Path(p) for p in glob.glob(str(build_dir / "shot_*.ppm")))
    if len(shots) < 6:
        raise RuntimeError(
            f"Expected >= 6 rendered LVGL screenshots in {build_dir}, found {len(shots)}. "
            "Run defender_tests first."
        )
    return shots


def cmd_update(build_dir: Path, golden_dir: Path) -> int:
    shots = find_ppm_shots(build_dir)
    golden_dir.mkdir(parents=True, exist_ok=True)
    expected_names: set[str] = set()
    total_bytes = 0

    for ppm in shots:
        w, h, raw = read_ppm(ppm)
        dst = golden_dir / ppm.with_suffix(".png").name
        write_png_rgb(dst, w, h, raw)
        size = dst.stat().st_size
        total_bytes += size
        expected_names.add(dst.name)
        print(f"[GOLDEN] Updated {dst.relative_to(REPO_ROOT).as_posix()} ({w}x{h}, {size // 1024} KiB)")

    for old in sorted(golden_dir.glob("shot_*.png")):
        if old.name not in expected_names:
            old.unlink()
            print(f"[GOLDEN] Removed stale {old.name}")

    print(f"[GOLDEN] Total baseline size: {total_bytes // 1024} KiB ({len(shots)} images)")
    return 0


def cmd_check(
    build_dir: Path,
    out_dir: Path,
    golden_dir: Path,
    channel_tol: int,
    max_pct: float,
) -> int:
    shots = find_ppm_shots(build_dir)
    out_dir.mkdir(parents=True, exist_ok=True)

    # Clear stale diffs from previous local runs
    for old_diff in out_dir.glob("diff_*.png"):
        old_diff.unlink()

    rendered: dict[str, tuple[int, int, bytes]] = {}
    for ppm in shots:
        w, h, raw = read_ppm(ppm)
        png_name = ppm.with_suffix(".png").name
        dst = out_dir / png_name
        write_png_rgb(dst, w, h, raw)
        rendered[png_name] = (w, h, raw)
        print(f"[PNG] Converted {dst.relative_to(REPO_ROOT).as_posix()}")

    golden_files = {p.name: p for p in sorted(golden_dir.glob("shot_*.png"))}
    if not golden_files:
        print(f"[FAIL] No golden PNGs found in {golden_dir}. Run with --update to create baselines.")
        return 1

    all_names = sorted(set(rendered) | set(golden_files))
    rows: list[tuple[str, str, str, str]] = []
    failed = False

    for name in all_names:
        if name not in rendered:
            print(f"::error::Missing rendered LVGL screenshot: {name}")
            rows.append((name, "MISSING", "—", "❌"))
            failed = True
            continue
        if name not in golden_files:
            print(f"::error::Unbaselined LVGL screenshot: {name} (run visual_regression.py --update)")
            rows.append((name, "NEW (no golden)", "—", "❌"))
            failed = True
            continue

        w, h, cur_raw = rendered[name]
        rw, rh, ref_raw = read_png_rgb(golden_files[name])
        if (w, h) != (rw, rh):
            print(f"::error::{name}: dimension mismatch {w}x{h} vs golden {rw}x{rh}")
            rows.append((name, f"{w}x{h} != {rw}x{rh}", "—", "❌"))
            failed = True
            continue

        changed, max_delta, diff_rgb = compare_rgb(w, h, cur_raw, ref_raw, channel_tol)
        total_px = w * h
        pct = (changed / total_px) * 100.0
        ok = pct <= max_pct

        if diff_rgb is not None:
            diff_path = out_dir / f"diff_{name}"
            write_png_rgb(diff_path, w, h, diff_rgb)
            print(f"[DIFF] Wrote {diff_path.relative_to(REPO_ROOT).as_posix()}")

        status = "✅" if ok else "❌"
        delta_str = f"{changed} px ({pct:.4f}%)"
        print(f"[VISUAL] {name:34s}: {delta_str:20s} max_d={max_delta:3d} {status}")
        rows.append((name, delta_str, str(max_delta), status))

        if not ok:
            print(
                f"::error::{name} regressed: {changed} pixels ({pct:.4f}%) exceed "
                f"channel tol={channel_tol} (gate <= {max_pct:.4f}%). "
                "Inspect build/screenshots/diff_*.png or run `just update-golden` if intentional."
            )
            failed = True

    summary = os.environ.get("GITHUB_STEP_SUMMARY")
    if summary:
        with open(summary, "a", encoding="utf-8") as s:
            s.write(f"### LVGL Visual Regression Diff (tol <= {channel_tol}/255, gate <= {max_pct:.2f}%)\n\n")
            s.write("| Screenshot | Diff Pixels | Max Channel Δ | Status |\n")
            s.write("| :--- | ---: | ---: | :---: |\n")
            for name, delta_str, md, status in rows:
                s.write(f"| `{name}` | {delta_str} | {md} | {status} |\n")
            s.write("\n")

    return 1 if failed else 0


def main() -> int:
    ap = argparse.ArgumentParser(description="LVGL screenshot converter and visual regression diff tool.")
    mode = ap.add_mutually_exclusive_group(required=True)
    mode.add_argument("--update", action="store_true", help="Regenerate tests/golden/shot_*.png from build/shot_*.ppm")
    mode.add_argument("--check", action="store_true", help="Convert build/shot_*.ppm and diff against tests/golden/")
    ap.add_argument("--build-dir", type=Path, default=DEFAULT_BUILD_DIR)
    ap.add_argument("--out-dir", type=Path, default=DEFAULT_OUT_DIR)
    ap.add_argument("--golden-dir", type=Path, default=DEFAULT_GOLDEN_DIR)
    ap.add_argument("--channel-tol", type=int, default=2, help="Max per-channel RGB delta ignored as AA rounding")
    ap.add_argument("--max-pct", type=float, default=0.05, help="Max percentage of pixels allowed above channel-tol")
    ns = ap.parse_args()

    if ns.update:
        return cmd_update(ns.build_dir, ns.golden_dir)
    return cmd_check(ns.build_dir, ns.out_dir, ns.golden_dir, ns.channel_tol, ns.max_pct)


if __name__ == "__main__":
    sys.exit(main())
