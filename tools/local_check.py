#!/usr/bin/env python3
"""
Fast local & CI verification runner for Defender L663 Gauge Cluster.

Modes:
  default   Run fast checks (secret scan, spec parity, Python tests, web JS syntax)
  --ci      Run CI subset (secret scan, spec parity, Python compile/tests, web JS syntax)
  --staged  Ultra-fast git pre-commit check on staged files (<2s)
  --full    Full local CI mirror (adds cppcheck + CMake/Ninja C test build + ctest)
"""

from __future__ import annotations

import argparse
import glob
import json
import os
import py_compile
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

REPO_ROOT = Path(__file__).resolve().parents[1]

# Forbidden secret files (exact relative path or suffix)
FORBIDDEN_FILES = {
    "firmware/main/secrets.h",
    ".env",
    ".env.local",
}
FORBIDDEN_SUFFIXES = (".jks", ".pem", ".p12", ".pfx", ".key")
ALLOWED_KEYSTORE_FILES = {"android/debug.keystore"}

# High-confidence secret patterns
SECRET_PATTERNS: list[tuple[str, re.Pattern[str]]] = [
    ("Private Key Block", re.compile(r"-----BEGIN [A-Z0-9 ]*PRIVATE KEY-----")),
    ("GitHub Classic Token", re.compile(r"\bgh[pousr]_[A-Za-z0-9_]{36,}\b")),
    ("GitHub Fine-Grained Token", re.compile(r"\bgithub_pat_[A-Za-z0-9_]{40,}\b")),
    ("AWS Access Key ID", re.compile(r"\bAKIA[0-9A-Z]{16}\b")),
    ("Google API Key", re.compile(r"\bAIza[0-9A-Za-z_-]{35}\b")),
]

TEXT_EXTS = {
    ".c", ".h", ".cpp", ".hpp", ".py", ".js", ".ts", ".kt", ".kts",
    ".java", ".json", ".yml", ".yaml", ".md", ".txt", ".html", ".css",
    ".xml", ".cmake", ".properties", ".sh", ".ps1", ".cfg", ".ini",
}


def run_cmd(cmd: list[str], cwd: Path = REPO_ROOT) -> None:
    print(f"  $ {' '.join(cmd)}")
    subprocess.run(cmd, cwd=str(cwd), check=True)


def get_staged_files() -> list[str]:
    out = subprocess.check_output(
        ["git", "diff", "--cached", "--name-only", "--diff-filter=ACMR"],
        cwd=str(REPO_ROOT),
        text=True,
    )
    return [line.strip().replace("\\", "/") for line in out.splitlines() if line.strip()]


def iter_repo_files() -> list[str]:
    """Return tracked software/config files (or fallback walk if git unavailable)."""
    try:
        out = subprocess.check_output(["git", "ls-files"], cwd=str(REPO_ROOT), text=True)
        files = [line.strip().replace("\\", "/") for line in out.splitlines() if line.strip()]
        # Also include untracked files in software directories so local checks catch them early
        untracked = subprocess.check_output(
            ["git", "ls-files", "--others", "--exclude-standard"],
            cwd=str(REPO_ROOT),
            text=True,
        )
        files.extend(
            line.strip().replace("\\", "/") for line in untracked.splitlines() if line.strip()
        )
        return sorted(set(files))
    except (OSError, subprocess.CalledProcessError):
        found: list[str] = []
        skip_dirs = {".git", "build", "build_asan", "third_party", "__pycache__", ".venv", ".ccache-host"}
        for root, dirs, filenames in os.walk(REPO_ROOT):
            dirs[:] = [d for d in dirs if d not in skip_dirs]
            for fn in filenames:
                rel = (Path(root) / fn).relative_to(REPO_ROOT).as_posix()
                found.append(rel)
        return sorted(found)


def check_secrets(paths: list[str], is_staged: bool, is_ci: bool) -> list[str]:
    errors: list[str] = []
    for rel in paths:
        low = rel.lower()
        if rel in ALLOWED_KEYSTORE_FILES:
            continue
        if low in FORBIDDEN_FILES or low.endswith(FORBIDDEN_SUFFIXES) or (
            low.endswith(".keystore") and rel not in ALLOWED_KEYSTORE_FILES
        ):
            errors.append(f"Forbidden secret/keystore file detected: {rel}")
            continue

        full = REPO_ROOT / rel
        if not full.is_file():
            continue
        if full.suffix.lower() not in TEXT_EXTS and full.name not in {"CMakeLists.txt", "justfile"}:
            continue
        if full.stat().st_size > 1_000_000:
            continue
        try:
            content = full.read_text(encoding="utf-8", errors="ignore")
        except OSError:
            continue
        # Skip self-matching regex definitions in this script
        if rel == "tools/local_check.py":
            continue
        for label, pattern in SECRET_PATTERNS:
            if pattern.search(content):
                errors.append(f"Potential {label} found in {rel}")

    if not is_ci:
        gitleaks = shutil.which("gitleaks")
        if gitleaks:
            cmd = (
                [gitleaks, "protect", "--staged", "--no-banner", "--redact"]
                if is_staged
                else [gitleaks, "detect", "--no-git", "--no-banner", "--redact"]
            )
            res = subprocess.run(cmd, cwd=str(REPO_ROOT))
            if res.returncode != 0:
                errors.append("gitleaks reported potential secrets.")
    return errors


def check_thread_boundary(staged_files: list[str]) -> None:
    hw = [p for p in staged_files if p.startswith("cad/") or p.startswith("docs/")]
    sw = [p for p in staged_files if not (p.startswith("cad/") or p.startswith("docs/"))]
    if hw and sw:
        print(
            "[WARN] Staged commit mixes software paths and hardware/docs paths "
            f"(hw={len(hw)}, sw={len(sw)}). See AGENTS.md thread boundaries."
        )


def check_spec_and_codegen() -> None:
    spec_path = REPO_ROOT / "spec" / "cluster_config.json"
    with spec_path.open("r", encoding="utf-8") as f:
        json.load(f)
    print("[OK] spec/cluster_config.json is valid JSON")
    run_cmd([sys.executable, "tools/gen_config.py", "--check"])


def check_python_syntax_and_lint(is_ci: bool) -> None:
    py_files = sorted(
        p.relative_to(REPO_ROOT).as_posix()
        for folder in ("tools", "tests")
        for p in (REPO_ROOT / folder).glob("*.py")
    )
    for rel in py_files:
        py_compile.compile(str(REPO_ROOT / rel), doraise=True)
    print(f"[OK] Python syntax valid ({len(py_files)} files)")

    if not is_ci:
        ruff = shutil.which("ruff")
        if ruff:
            run_cmd([ruff, "check", "tools", "tests"])


def check_python_tests() -> None:
    run_cmd([sys.executable, "-m", "unittest", "discover", "-s", "tests", "-v"])
    run_cmd([sys.executable, "tools/ble_elm327_mock.py", "--self-test"])


def check_web_js(is_ci: bool = False) -> None:
    node = shutil.which("node")
    if not node:
        print("[SKIP] node not found; skipping sim/web_preview JS syntax check")
        return
    js_files = sorted(glob.glob(str(REPO_ROOT / "sim" / "web_preview" / "*.js")))
    if not js_files:
        raise RuntimeError("No JavaScript modules found under sim/web_preview/*.js")
    for path in js_files:
        subprocess.run([node, "--check", path], check=True)
        rel = Path(path).relative_to(REPO_ROOT).as_posix()
        print(f"[JS] {rel} syntax OK")

    html_path = REPO_ROOT / "sim" / "web_preview" / "index.html"
    html = html_path.read_text(encoding="utf-8")
    scripts = [
        s
        for s in re.findall(r"<script\b[^>]*>(.*?)</script>", html, flags=re.S | re.I)
        if s.strip()
    ]
    for idx, js in enumerate(scripts, start=1):
        with tempfile.NamedTemporaryFile("w", suffix=".js", encoding="utf-8", delete=False) as tf:
            tf.write(js)
            tmp_path = tf.name
        try:
            subprocess.run([node, "--check", tmp_path], check=True)
            print(f"[JS] Inline script block #{idx} syntax OK ({len(js)} chars)")
        finally:
            try:
                os.unlink(tmp_path)
            except OSError:
                pass


    if not is_ci:
        biome = shutil.which("biome")
        if biome:
            run_cmd([biome, "lint"])


def check_native_c_full() -> None:
    cppcheck = shutil.which("cppcheck")
    if cppcheck:
        run_cmd(
            [
                cppcheck,
                "--enable=warning,style,performance,portability",
                "--inline-suppr",
                "--suppress=missingIncludeSystem",
                "--suppress=missingInclude",
                "--suppress=unusedFunction",
                "--suppress=constParameterCallback",
                "--std=c11",
                "-I",
                "ui",
                "-I",
                "firmware/main",
                "ui",
                "firmware/main",
                "sim/lvgl_sdl",
                "tests",
                "--error-exitcode=1",
            ]
        )
    else:
        print("[SKIP] cppcheck not found")

    if not (REPO_ROOT / "third_party" / "lvgl").is_dir():
        print("[SKIP] third_party/lvgl not cloned; skipping native C test build")
        return

    cmake = shutil.which("cmake")
    ctest = shutil.which("ctest")
    if not cmake or not ctest:
        print("[SKIP] cmake/ctest not found; skipping native C test build")
        return

    run_cmd([cmake, "-S", ".", "-B", "build", "-G", "Ninja", "-DDEFENDER_WERROR=ON"])
    run_cmd([cmake, "--build", "build", "--target", "defender_tests", "defender_firmware_tests", "-j"])
    run_cmd([ctest, "--test-dir", "build", "--output-on-failure"])
    run_cmd([sys.executable, "tools/visual_regression.py", "--check"])

    clang_tidy = shutil.which("clang-tidy")
    if clang_tidy:
        tidy_files = [
            "ui/defender_logic.c",
            "ui/defender_ui.c",
            "ui/ui_theme.c",
            "ui/ui_widgets.c",
            "ui/ui_page_onroad.c",
            "ui/ui_page_offroad.c",
            "ui/ui_page_chassis.c",
            "ui/ui_page_diagnostics.c",
            "ui/ui_modals.c",
            "firmware/main/obd_protocol.c",
            "firmware/main/nmea_parser.c",
            "firmware/main/imu_math.c",
            "tests/test_defender_ui.c",
            "tests/test_firmware_parsers.c",
        ]
        run_cmd([clang_tidy, "-p", "build", "--quiet", *tidy_files])


def main() -> int:
    ap = argparse.ArgumentParser(description="Defender L663 local & CI verification runner.")
    ap.add_argument("--ci", action="store_true", help="Run deterministic CI checks.")
    ap.add_argument("--staged", action="store_true", help="Fast pre-commit check on staged files.")
    ap.add_argument("--full", action="store_true", help="Run full local CI mirror (adds cppcheck + C tests).")
    ns = ap.parse_args()

    print("=== Defender L663 Verification ===")
    if ns.staged:
        staged = get_staged_files()
        if not staged:
            print("[OK] No staged files to check.")
            return 0
        check_thread_boundary(staged)
        secret_errors = check_secrets(staged, is_staged=True, is_ci=False)
        if secret_errors:
            for err in secret_errors:
                print(f"[FAIL] {err}")
            return 1
        print(f"[OK] Secret scan clean ({len(staged)} staged files)")
        check_spec_and_codegen()
        check_python_syntax_and_lint(is_ci=False)
        if any(p.startswith("sim/web_preview/") for p in staged):
            check_web_js(is_ci=False)
        print("=== Pre-commit checks passed ===")
        return 0

    all_files = iter_repo_files()
    secret_errors = check_secrets(all_files, is_staged=False, is_ci=ns.ci)
    if secret_errors:
        for err in secret_errors:
            print(f"[FAIL] {err}")
        return 1
    print(f"[OK] Secret scan clean ({len(all_files)} files)")

    check_spec_and_codegen()
    check_python_syntax_and_lint(is_ci=ns.ci)
    check_python_tests()
    check_web_js(is_ci=ns.ci)

    if ns.full:
        check_native_c_full()

    print("=== All verification checks passed ===")
    return 0


if __name__ == "__main__":
    sys.exit(main())
