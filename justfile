# Defender L663 Gauge Cluster — Local Task Runner
# Install once on Windows: winget install Casey.Just
# Run `just` with no arguments to see all available recipes.

set windows-shell := ["powershell.exe", "-NoProfile", "-Command"]
set shell := ["bash", "-euo", "pipefail", "-c"]

python := if os_family() == "windows" { env_var_or_default("PYTHON", "py -3") } else { "python3" }

# List available recipes
default:
    @just --list

# Regenerate C/JS/Kotlin/Python config files from spec/cluster_config.json
gen:
    {{python}} tools/gen_config.py

# Fast local pre-push checks (secrets, spec parity, Python tests, web JS syntax)
check:
    {{python}} tools/local_check.py

# Full local CI mirror (adds cppcheck + CMake/Ninja C test build + ctest)
check-full:
    {{python}} tools/local_check.py --full

# Configure & build native LVGL tests and Windows desktop simulator
build:
    cmake -S . -B build -G Ninja -DDEFENDER_WERROR=ON -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
    cmake --build build --target defender_tests defender_firmware_tests defender_sim -j

# Build and run native C unit & headless LVGL tests
test: build
    ctest --test-dir build --output-on-failure

# Run LVGL visual regression diff against tests/golden/shot_*.png
check-visual: test
    {{python}} tools/visual_regression.py --check

# Re-render and update LVGL golden baseline PNGs after intentional UI changes
update-golden: test
    {{python}} tools/visual_regression.py --update

# Run headless Chrome smoke test + screenshots on sim/web_preview/ (requires playwright-core)
web-smoke:
    node tools/web_preview_smoke.mjs --out build/web_screenshots

# Build and launch the native Windows LVGL simulator
sim: build
    ./build/defender_sim.exe

# Serve the 1:1 interactive web prototype locally on http://127.0.0.1:8080
web:
    {{python}} -m http.server 8080 --bind 127.0.0.1 --directory sim/web_preview

# Launch the bench ELM327 mock server (TCP + interactive REPL)
ble-mock scenario="cruise":
    {{python}} tools/ble_elm327_mock.py --scenario {{scenario}}

# Enable repo-managed git pre-commit hooks (.githooks/)
hooks:
    git config core.hooksPath .githooks
    @echo "Git hooks enabled (core.hooksPath = .githooks)"

# Install optional free Windows dev tools via winget (just, ruff, gitleaks, scrcpy, watchexec)
install-tools:
    winget install --id astral-sh.ruff -e
    winget install --id Gitleaks.Gitleaks -e
    winget install --id Genymobile.scrcpy -e
    winget install --id watchexec.watchexec -e
