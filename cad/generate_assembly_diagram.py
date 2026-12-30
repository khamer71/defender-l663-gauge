"""
Generates docs/assembly_diagram.png — a high-resolution, to-scale
internal layout, wiring schematic, and exploded Z-stackup blueprint
importing all dimensions directly from cad/defender_enclosure.py (Rev C Ultra-Slim).
"""

import math
import pathlib
import sys
import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import matplotlib.patches as patches
from matplotlib.patches import FancyBboxPatch

CAD_DIR = pathlib.Path(__file__).resolve().parent
REPO = CAD_DIR.parent
OUT_PNG = REPO / "docs" / "assembly_diagram.png"

# Import single-source-of-truth dimensions directly from defender_enclosure.py
sys.path.insert(0, str(CAD_DIR))
import defender_enclosure as de

OUTER_W, OUTER_H = de.OUTER_W, de.OUTER_H
BAY_W, BAY_H = de.REAR_BAY_W, de.REAR_BAY_H
P4 = (de.P4_CX, de.P4_CY, de.P4_W, de.P4_H)
BNO = (de.BNO_CX, de.BNO_CY, de.BNO_W, de.BNO_H)
VEML = (de.VEML_CX, de.VEML_CY, de.VEML_W, de.VEML_H * math.cos(math.radians(de.VEML_TILT_DEG)))
GPS = (de.GPS_CX, de.GPS_CY, de.GPS_W, de.GPS_H)
PATCH = (de.PATCH_CX, de.PATCH_CY, de.PATCH_W, de.PATCH_H)
AMPS_PTS = [
    (-de.AMPS_DX / 2.0, -de.AMPS_DY / 2.0),
    ( de.AMPS_DX / 2.0, -de.AMPS_DY / 2.0),
    (-de.AMPS_DX / 2.0,  de.AMPS_DY / 2.0),
    ( de.AMPS_DX / 2.0,  de.AMPS_DY / 2.0),
]
M3_PTS = [(x, y) for x in de.CLAMSHELL_SCREW_X for y in de.CLAMSHELL_SCREW_Y]
PIN_PTS = [(x, y) for x in de.ALIGN_PIN_X for y in de.ALIGN_PIN_Y]
HOOK_X = list(de.CLAMSHELL_HOOK_X)


def add_rounded(ax, cx, cy, w, h, r=2.0, fc="#222", ec="#888", lw=1.5, ls="-", alpha=1.0, zorder=3):
    p = FancyBboxPatch(
        (cx - w / 2.0, cy - h / 2.0),
        w,
        h,
        boxstyle=f"round,pad=0,rounding_size={r}",
        facecolor=fc,
        edgecolor=ec,
        linewidth=lw,
        linestyle=ls,
        alpha=alpha,
        zorder=zorder,
    )
    ax.add_patch(p)
    return p


def main():
    fig = plt.figure(figsize=(18, 10.5), dpi=180, facecolor="#0e1217")
    gs = fig.add_gridspec(2, 2, width_ratios=[1.35, 1.0], height_ratios=[1.22, 0.78],
                          left=0.04, right=0.97, top=0.865, bottom=0.05, wspace=0.14, hspace=0.22)

    fig.suptitle(
        "DEFENDER L663 (P400) — ULTRA-SLIM ENCLOSURE LAYOUT, WIRING & ASSEMBLY (REV C)",
        color="#f0f4f8", fontsize=15.5, fontweight="bold", y=0.962, family="DejaVu Sans"
    )
    fig.text(
        0.5, 0.922,
        "Waveshare 8-DSI-TOUCH-A (8.0\")  •  ESP32-P4-WIFI6-DB-M (6-Pin Low-Profile Wiring)  •  BNO085 (0x4A)  •  VEML7700 (18° Skyward Ramp)  •  NEO-M9N SMA + GPS-14987  •  Hook-and-Swing",
        color="#9fb0c4", fontsize=9.6, ha="center"
    )

    # =========================================================================
    # PANEL A (Left, spans both rows): To-Scale Rear Housing Interior & Wiring
    # =========================================================================
    ax = fig.add_subplot(gs[:, 0])
    ax.set_facecolor("#141a22")
    ax.set_aspect("equal")
    ax.set_xlim(-124, 124)
    ax.set_ylim(-89, 95)
    ax.set_title("A. REAR HOUSING INTERIOR & WIRING MAP (LOOKING INTO CASE FROM SCREEN SIDE, mm)",
                 color="#e2ebf5", fontsize=11, fontweight="bold", pad=10)
    ax.set_xlabel("X (mm)  —  Left (-X) to Right (+X)", color="#8fa1b5", fontsize=9)
    ax.set_ylabel("Y (mm)  —  Bottom (-Y) to Top (+Y)", color="#8fa1b5", fontsize=9)
    ax.tick_params(colors="#7c8ea3", labelsize=8)
    ax.grid(True, color="#1f2936", linewidth=0.6, zorder=0)
    for sp in ax.spines.values():
        sp.set_color("#2e3b4c")

    # Outer rear housing & inner electronics bay
    add_rounded(ax, 0, 0, OUTER_W, OUTER_H, r=de.OUTER_R, fc="#232c37", ec="#64778c", lw=2.0, zorder=1)
    add_rounded(ax, 0, 0, BAY_W, BAY_H, r=4.0, fc="#18202a", ec="#495a6e", lw=1.4, ls="--", zorder=2)

    # 3x Top Rigid L-Hooks + 2x Bottom Captive-Nut M3 Holes + 2x Lower Chamfered Dowel Pins
    for hx in HOOK_X:
        add_rounded(ax, hx, (de.HOOK_Y_INNER + de.HOOK_TOE_Y) / 2.0, de.HOOK_W,
                    de.HOOK_TOE_Y - de.HOOK_Y_INNER, r=0.8, fc="#38bdf8", ec="#e0f2fe", lw=1.1, zorder=5)
    for (sx, sy) in M3_PTS:
        ax.add_patch(patches.Circle((sx, sy), 2.8, fc="#0e1217", ec="#f8fafc", lw=1.2, zorder=4))
    for (px, py) in PIN_PTS:
        ax.add_patch(patches.Circle((px, py), 2.1, fc="#94a3b8", ec="#f8fafc", lw=0.9, zorder=4))
    ax.text(0, OUTER_H / 2.0 + 2.4,
            f"TOP: 3× Rigid L-Hooks (X = ±70, 0)  |  SIDES: 2× Chamfered Pins (Y = -28)  |  BOTTOM: 2× M3×12 → Captive M3 Nuts (X = ±84)",
            color="#a7b7c9", fontsize=7.3, ha="center", va="bottom")

    # AMPS 4-hole captive M4 hex nut mount (center)
    add_rounded(ax, 0, 0, 44, 52, r=3.0, fc="#1e2733", ec="#64748b", lw=1.0, ls=":", zorder=2)
    for (axp, ayp) in AMPS_PTS:
        ax.add_patch(patches.RegularPolygon((axp, ayp), numVertices=6, radius=4.6,
                                            fc="#475569", ec="#f59e0b", lw=1.2, zorder=4))
        ax.add_patch(patches.Circle((axp, ayp), 2.25, fc="#0e1217", ec="#f59e0b", lw=0.8, zorder=5))
    ax.text(0, 0, "AMPS MOUNT\n30 × 38 mm\n4× Captive M4\nHex Nuts\n(M4×16 Bolts)",
            color="#fbbf24", fontsize=7.6, fontweight="bold", ha="center", va="center", zorder=6)

    # 2x Floor Coax Zip-Tie Retainer Loops
    for (tx, ty) in [(-26.0, -30.0), (16.0, -34.0)]:
        add_rounded(ax, tx, ty, 10.0, 4.0, r=0.8, fc="#334155", ec="#94a3b8", lw=1.0, zorder=4)
    ax.text(-26.0, -36.0, "Coax Tie #1", color="#94a3b8", fontsize=6.2, ha="center")
    ax.text(16.0, -40.0, "Coax Tie #2", color="#94a3b8", fontsize=6.2, ha="center")

    # Passive cooling vents
    for vx in (-16.0, 0.0, 16.0):
        add_rounded(ax, vx, -44.0, 12.0, 2.6, r=1.2, fc="#0b0f14", ec="#475569", lw=0.9, zorder=3)
    ax.text(0, -49.5, "3× Rear Vent Slots", color="#7c8ea3", fontsize=7.0, ha="center")

    # Component 1: ESP32-P4-WIFI6-DB-M
    add_rounded(ax, P4[0], P4[1], P4[2], P4[3], r=1.5, fc="#164e8c", ec="#60a5fa", lw=1.8, zorder=5)
    add_rounded(ax, P4[0], P4[1] + 34.0, 16.0, 7.0, r=1.0, fc="#1e3a5f", ec="#93c5fd", lw=1.0, ls="--", zorder=6)
    ax.text(P4[0], P4[1] + 34.0, "C5 ANT", color="#bfdbfe", fontsize=6.2, ha="center", va="center", fontweight="bold", zorder=7)
    ax.text(P4[0], P4[1] - 2.0, "ESP32-P4-\nWIFI6-DB-M\n70×21 mm\n(Low-Profile\n6-Pin Wiring)\n\nGPIO7=SDA\nGPIO8=SCL",
            color="#f0f9ff", fontsize=6.7, ha="center", va="center", fontweight="bold", zorder=7)
    # Recessed bottom USB-C cutout
    add_rounded(ax, P4[0], -61.5, de.USBC_RECESS_W, 12.0, r=2.0, fc="#0b0f14", ec="#e2e8f0", lw=1.3, zorder=4)
    ax.annotate("Flush 90° 3A USB-C\nRecess Exit (-Y)", xy=(P4[0], -68.0), xytext=(P4[0], -82.5),
                color="#f8fafc", fontsize=7.8, fontweight="bold", ha="center",
                arrowprops=dict(arrowstyle="<-", color="#f8fafc", lw=1.6))

    # Component 2: Adafruit BNO085 (4754) — shifted to X=-46.0 mm
    add_rounded(ax, BNO[0], BNO[1], BNO[2], BNO[3], r=2.0, fc="#1f2937", ec="#38bdf8", lw=1.8, zorder=5)
    ax.text(BNO[0], BNO[1], "BNO085\nIMU (0x4A)\n4× M2.5", color="#e0f2fe",
            fontsize=7.3, ha="center", va="center", fontweight="bold", zorder=7)

    # Component 3: SparkFun VEML7700 on 18-deg Skyward Ramp (X=-4.0 mm) + Flared Rear Skylight
    add_rounded(ax, VEML[0], VEML[1] + 1.0, VEML[2] + 2.0, 26.5, r=1.5, fc="#2b1c22", ec="#f87171", lw=1.0, ls=":", zorder=3)
    add_rounded(ax, VEML[0], VEML[1], VEML[2], VEML[3], r=1.5, fc="#b91c1c", ec="#fca5a5", lw=1.8, zorder=5)
    ax.add_patch(patches.Circle((VEML[0], 43.9), 3.6, fc="#fef08a", ec="#facc15", lw=1.5, zorder=6))
    ax.text(VEML[0], VEML[1] - 4.0, "VEML7700\n18° Ramp", color="#fff1f2",
            fontsize=6.5, ha="center", va="center", fontweight="bold", zorder=7)
    ax.annotate("VEML7700 (0x10) on 18° Skyward Ramp\nØ7→Ø12 mm Flared Rear Optical Window (~72° FOV)",
                xy=(VEML[0], 47.0), xytext=(-14.0, 84.5),
                color="#fde047", fontsize=7.8, fontweight="bold", ha="center",
                arrowprops=dict(arrowstyle="->", color="#facc15", lw=1.5))

    # Component 4: SparkFun NEO-M9N SMA (X=+66.0 mm, SMA pointing -X at Y=+24.5 mm below VEML ramp!)
    add_rounded(ax, GPS[0], GPS[1], GPS[2], GPS[3], r=2.0, fc="#991b1b", ec="#f87171", lw=1.8, zorder=5)
    sma_tip_x = GPS[0] - GPS[2] / 2.0 - 9.5
    add_rounded(ax, GPS[0] - GPS[2] / 2.0 - 4.75, de.GPS_SMA_Y, 9.5, 6.0, r=0.8, fc="#d97706", ec="#fde68a", lw=1.3, zorder=6)
    ax.text(GPS[0], GPS[1] + 2.0, "NEO-M9N SMA\nGPS (0x42)\n4× M3 Standoffs\n(SMA → -X @ Y=24.5)", color="#fee2e2",
            fontsize=6.9, ha="center", va="center", fontweight="bold", zorder=7)

    # Component 5: SparkFun GPS-14987 Internal Patch Pocket (+ 2x M3 retention bosses)
    add_rounded(ax, PATCH[0], PATCH[1], PATCH[2] + 3.0, PATCH[3] + 3.0, r=2.5, fc="#2b261d", ec="#d4a359", lw=1.4, ls="--", zorder=4)
    add_rounded(ax, PATCH[0], PATCH[1], PATCH[2], PATCH[3], r=1.5, fc="#a17f47", ec="#fde68a", lw=1.8, zorder=5)
    for bx in (PATCH[0] - PATCH[2] / 2.0 - 5.2, PATCH[0] + PATCH[2] / 2.0 + 5.2):
        ax.add_patch(patches.Circle((bx, PATCH[1]), 2.6, fc="#475569", ec="#fde68a", lw=1.0, zorder=6))
    ax.text(PATCH[0], PATCH[1], "GPS-14987\nActive GNSS Patch\n45 × 45 × 9 mm\nInternal Pocket +\nM3 Retention Strap\n(Ceramic Face -Z)",
            color="#fffbeb", fontsize=7.2, ha="center", va="center", fontweight="bold", zorder=7)

    # Widened 10.5 x 10.0 mm fallback SMA exit slot
    add_rounded(ax, de.SMA_SLOT_X, -61.5, de.SMA_SLOT_W, 12.0, r=1.8, fc="#0b0f14", ec="#d97706", lw=1.2, ls="--", zorder=4)
    ax.annotate("Fallback SMA Exit\n(10.5×10 mm Nut Pass)", xy=(de.SMA_SLOT_X, -68.0), xytext=(de.SMA_SLOT_X + 6.0, -82.5),
                color="#fbbf24", fontsize=7.5, ha="center",
                arrowprops=dict(arrowstyle="<-", color="#d97706", lw=1.3, ls="--"))

    # --- WIRING ROUTES ---
    # 1. ESP32-P4 header -> low-profile 4-pin I2C -> BNO085 left Qwiic
    ax.plot([-54.5, -62.5, -62.5, -58.7], [10.0, 10.0, 40.5, 40.5], color="#38bdf8", lw=2.6, zorder=8)
    ax.annotate("Low-Profile 4-Pin I2C\n→ PRT-17912 (150mm)\n3.3V / GND / G7 / G8",
                xy=(-62.5, 25.0), xytext=(-91.0, 35.0),
                color="#7dd3fc", fontsize=6.5, ha="center", va="center",
                bbox=dict(boxstyle="round,pad=0.22", fc="#0e1726", ec="#38bdf8", lw=0.9),
                arrowprops=dict(arrowstyle="->", color="#38bdf8", lw=1.3), zorder=9)

    # 2. BNO085 (+X=-33.3) -> PRT-17260 (50mm #1, 16.6 mm clear gap!) -> VEML7700 (-X=-16.7)
    ax.plot([-33.3, -16.7], [40.5, 40.5], color="#22d3ee", lw=2.6, zorder=8)
    ax.annotate("50mm Qwiic #1\n(16.6mm clear)",
                xy=(-25.0, 40.5), xytext=(-32.0, 59.0),
                color="#67e8f9", fontsize=6.3, ha="center",
                bbox=dict(boxstyle="round,pad=0.18", fc="#0b1f29", ec="#22d3ee", lw=0.8),
                arrowprops=dict(arrowstyle="->", color="#22d3ee", lw=1.2), zorder=9)

    # 3. VEML7700 (+X=+8.7) -> PRT-17260 (50mm #2) -> NEO-M9N (-X=+47.6)
    ax.plot([8.7, 47.6], [42.0, 42.0], color="#22d3ee", lw=2.6, zorder=8)
    ax.annotate("50mm Qwiic #2",
                xy=(28.0, 42.0), xytext=(28.0, 52.0),
                color="#67e8f9", fontsize=6.5, ha="center",
                bbox=dict(boxstyle="round,pad=0.18", fc="#0b1f29", ec="#22d3ee", lw=0.8),
                arrowprops=dict(arrowstyle="->", color="#22d3ee", lw=1.2), zorder=9)

    # 4. NEO-M9N SMA (-X @ Y=24.5, below VEML ramp!) -> wide open run -> GPS-14987 -X coax notch
    ax.plot([sma_tip_x, 26.0, 22.0, 26.0, 34.0], [de.GPS_SMA_Y, de.GPS_SMA_Y, 12.0, -16.0, -16.0],
            color="#f59e0b", lw=2.3, ls="-.", zorder=8)
    ax.annotate("SMA Coax (38mm open run\nbelow VEML ramp; zip-tie\ncoil to floor loops)",
                xy=(24.0, 22.0), xytext=(32.0, 6.0),
                color="#fde68a", fontsize=6.1, ha="center",
                bbox=dict(boxstyle="round,pad=0.18", fc="#271c0c", ec="#f59e0b", lw=0.8),
                arrowprops=dict(arrowstyle="->", color="#f59e0b", lw=1.2), zorder=9)

    # 5. MIPI-DSI FPC + low-profile 5V/GND cable coming UP (+Z) out of ESP32-P4 toward Display
    ax.annotate("MIPI-DSI FPC +\nLow-Profile 5V/GND\n(+Z → Back of\n8-DSI-TOUCH-A)",
                xy=(-54.5, -20.0), xytext=(-36.0, -14.0),
                color="#fb923c", fontsize=6.8, fontweight="bold", ha="center",
                bbox=dict(boxstyle="round,pad=0.22", fc="#2a1608", ec="#fb923c", lw=1.0),
                arrowprops=dict(arrowstyle="<-", color="#fb923c", lw=2.0), zorder=9)

    # =========================================================================
    # PANEL B (Top Right): Exploded Z-Axis Mechanical Stackup (Side View)
    # =========================================================================
    ax2 = fig.add_subplot(gs[0, 1])
    ax2.set_facecolor("#141a22")
    ax2.set_xlim(0, 100)
    ax2.set_ylim(0, 62)
    ax2.axis("off")
    ax2.set_title("B. EXPLODED Z-AXIS ASSEMBLY STACKUP (33.6 mm ULTRA-SLIM BODY)",
                  color="#e2ebf5", fontsize=11, fontweight="bold", pad=8)

    # Layer 1: Tackform 20mm AMPS Plate (-Z Rear)
    add_rounded(ax2, 10, 31, 6, 20, r=1.0, fc="#475569", ec="#cbd5e1", lw=1.4)
    ax2.add_patch(patches.Circle((5.0, 31), 3.6, fc="#64748b", ec="#e2e8f0", lw=1.4))
    ax2.text(8, 56, "1. Tackform\n20mm AMPS", color="#cbd5e1", fontsize=8.0, ha="center", fontweight="bold")
    ax2.text(8, 12, "4× M4×16 Bolts\n(30×38 mm)", color="#fbbf24", fontsize=7.4, ha="center")

    # Layer 2: Ultra-Slim Rear Housing (20.0 mm body + 3x top L-hooks)
    add_rounded(ax2, 33, 31, 15, 44, r=2.0, fc="#334155", ec="#94a3b8", lw=1.8)
    # 3x Top L-hook profile on +Z face
    add_rounded(ax2, 42.5, 50.5, 5.0, 3.0, r=0.5, fc="#38bdf8", ec="#e0f2fe", lw=1.1)
    # 18-deg VEML7700 skyward ramp inside upper rear
    add_rounded(ax2, 32, 44, 7, 5.0, r=0.6, fc="#b91c1c", ec="#fca5a5", lw=1.1)
    ax2.annotate("18° VEML Ramp\nFlared Rear Window", xy=(25.5, 45), xytext=(28, 59.0),
                 color="#fde047", fontsize=7.2, fontweight="bold", ha="center",
                 arrowprops=dict(arrowstyle="->", color="#facc15", lw=1.3))
    add_rounded(ax2, 29, 22, 5.5, 14, r=0.8, fc="#a17f47", ec="#fde68a", lw=1.1)
    add_rounded(ax2, 35, 31, 3.5, 22, r=0.8, fc="#164e8c", ec="#60a5fa", lw=1.1)
    ax2.text(33, 3.0, f"2. Ultra-Slim Rear Housing\n(<=38.8° Loft, Zero Supports)\n{abs(de.REAR_OUTER_Z):.1f} mm Body + 3× Top Hooks", color="#cbd5e1",
             fontsize=7.3, ha="center", fontweight="bold")

    # Layer 3: Waveshare 8-DSI-TOUCH-A Display (11.6 mm thick)
    add_rounded(ax2, 59, 31, 10, 38, r=1.0, fc="#0f172a", ec="#38bdf8", lw=1.8)
    ax2.text(59, 31, "8-DSI-\nTOUCH-A\n11.6mm", color="#7dd3fc", fontsize=7.5, ha="center", va="center", fontweight="bold")
    ax2.text(59, 55, "3. 8.0\" Optical-Bonded\nDisplay Module", color="#7dd3fc", fontsize=7.8, ha="center", fontweight="bold")
    ax2.annotate("", xy=(53.5, 31), xytext=(41.5, 31),
                 arrowprops=dict(arrowstyle="<->", color="#fb923c", lw=2.0))
    ax2.text(47.5, 34.5, "DSI FPC\n+ 5V", color="#fb923c", fontsize=7.0, ha="center", fontweight="bold")

    # Layer 4: Front Bezel + 7 mm Slanted Brow + 45° Bevels + Bas-Relief
    add_rounded(ax2, 81, 31, 11, 44, r=2.0, fc="#1e293b", ec="#e2e8f0", lw=1.8)
    brow_poly = patches.Polygon([[86.5, 53], [94.5, 53], [94.5, 48], [86.5, 40]],
                                closed=True, facecolor="#1e293b", edgecolor="#e2e8f0", lw=1.8)
    ax2.add_patch(brow_poly)
    ax2.text(90, 56.5, "7mm Slanted\nGlare Brow", color="#f8fafc", fontsize=7.4, ha="center", fontweight="bold")
    ax2.text(83, 3.0, f"4. Beveled Front Bezel\n(Hook-and-Swing + 2× M3 Nuts)\n{de.FRONT_Z_FACE + de.BROW_DEPTH:.1f} mm w/ Brow + Bas-Relief", color="#e2e8f0",
             fontsize=7.3, ha="center", fontweight="bold")

    for x1, x2 in ((14, 24), (42, 53), (65, 74)):
        ax2.annotate("", xy=(x2, 16), xytext=(x1, 16),
                     arrowprops=dict(arrowstyle="->", color="#64748b", lw=1.5, ls="--"))
    ax2.text(10, 0.2, "← -Z (Windshield / Rail)", color="#7c8ea3", fontsize=7.5, ha="left")
    ax2.text(96, 0.2, "+Z (Driver Seat) →", color="#7c8ea3", fontsize=7.5, ha="right")

    # =========================================================================
    # PANEL C (Bottom Right): Pinout, I2C Map & Hardware Checklist
    # =========================================================================
    ax3 = fig.add_subplot(gs[1, 1])
    ax3.set_facecolor("#141a22")
    ax3.set_xlim(0, 100)
    ax3.set_ylim(0, 100)
    ax3.axis("off")
    ax3.set_title("C. ELECTRICAL PINOUT, I2C BUS MAP & FASTENERS",
                  color="#e2ebf5", fontsize=11, fontweight="bold", pad=6)

    # Box 1: Qwiic <-> ESP32-P4-WIFI6-DB-M Pinout
    add_rounded(ax3, 25, 52, 48, 88, r=3.0, fc="#182230", ec="#38bdf8", lw=1.3)
    ax3.text(25, 90, "ESP32-P4-WIFI6-DB-M ↔ QWIIC", color="#7dd3fc", fontsize=8.5, fontweight="bold", ha="center")
    rows = [
        ("RED",    "#f87171", "3.3V Pin   →  3.3V (NEVER 5V!)"),
        ("BLACK",  "#cbd5e1", "GND Pin    →  GND"),
        ("BLUE",   "#60a5fa", "GPIO 7     →  I2C_0 SDA"),
        ("YELLOW", "#facc15", "GPIO 8     →  I2C_0 SCL"),
    ]
    y = 75
    for wire, col, desc in rows:
        ax3.text(4.5, y, f"■ {wire}", color=col, fontsize=8.0, fontweight="bold", va="center")
        ax3.text(17.5, y, desc, color="#e2e8f0", fontsize=7.7, va="center", family="DejaVu Sans Mono")
        y -= 13
    ax3.text(25, 19, "Ultra-Slim: Low-profile side-exit on 6 pins\n(4× I2C + 2× Display 5V/GND; ≤9.5 mm stack)",
             color="#fb923c", fontsize=7.0, ha="center", va="center", fontweight="bold")

    # Box 2: I2C Addresses + Fastener Summary
    add_rounded(ax3, 75, 52, 48, 88, r=3.0, fc="#182230", ec="#fbbf24", lw=1.3)
    ax3.text(75, 90, "SHARED I2C BUS (ZERO CONFLICTS)", color="#fde047", fontsize=8.5, fontweight="bold", ha="center")
    i2c_lines = [
        "0x10  SparkFun VEML7700 (18° Lux)",
        "0x42  SparkFun NEO-M9N (GPS DDC)",
        "0x45  8-DSI-TOUCH-A Backlight (reg 0x86)",
        "0x4A  Adafruit BNO085 (Pitch/Roll/Mag)",
        "0x5D  GT911 Touch (0x14 backup)",
    ]
    y = 77
    for ln in i2c_lines:
        ax3.text(53.5, y, ln, color="#f1f5f9", fontsize=7.4, va="center", family="DejaVu Sans Mono")
        y -= 9.5
    ax3.text(75, 22, "FASTENERS (ZERO HEAT-SET INSERTS!):\n4× M4×16 + Nuts (AMPS) • 2× M3×12 + M3 Nuts\n4× M2.5×5 (BNO) • 12× M3×5 (VEML/GPS/Clamps)",
             color="#cbd5e1", fontsize=6.9, ha="center", va="center")

    OUT_PNG.parent.mkdir(parents=True, exist_ok=True)
    fig.savefig(OUT_PNG, dpi=180, facecolor=fig.get_facecolor())
    plt.close(fig)
    print("Saved", OUT_PNG)


if __name__ == "__main__":
    main()
