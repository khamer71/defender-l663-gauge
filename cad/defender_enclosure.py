"""
Land Rover Defender L663 (P400) — Custom 8.0" Touch Gauge Enclosure (Rev B — QA Hardened)
Parametric Build123d CAD model (3-axis CNC-friendly & Prusa Core One+ 3D-printable).

Target Hardware (caliper-verify Waveshare 8-DSI-TOUCH-A on arrival and tweak parameters below):
  - Display:    Waveshare 8-DSI-TOUCH-A (194.0 x 119.0 mm cover glass, 172.82 x 108.24 mm VA, 11.6 mm thick)
  - Compute:    Waveshare ESP32-P4-WIFI6-DB-M (70.0 x 21.0 mm PCB, ~76.0 mm w/ ESP32-C5 antenna)
  - IMU:        Adafruit BNO085 STEMMA QT (4754): 25.40 x 22.86 mm, 4x M2.5 @ 20.32 x 17.78 mm
  - Lux Sensor: SparkFun VEML7700 Qwiic (SEN-29211): 25.40 x 25.40 mm, pointing UP (+Y), open Qwiic side bays
  - GPS Board:  SparkFun NEO-M9N SMA Qwiic (GPS-17285): rotated 90 deg (36.80 x 40.64 mm), SMA pointing -X (>=45 mm run)
  - GPS Patch:  SparkFun GPS-14987 Embedded GNSS 1m SMA: 45.0 x 45.0 x 9.0 mm (internal pocket + M3 retention bosses)
  - Mount:      4-hole AMPS pattern (30.0 x 38.0 mm) with internal captive M4 hex nut pockets (20 mm Tackform ball)

Coordinate System (viewed from driver's seat):
  - X: Left (-X) to Right (+X), centered at 0
  - Y: Bottom (-Y) to Top (+Y), centered at 0
  - Z: Rear (-Z, toward windshield/Tackform mount) to Front (+Z, toward driver/screen)
  - Clamshell split plane: Z = 0.0 mm
"""

from build123d import *

# =============================================================================
# 1. NAMED PARAMETRIC DIMENSIONS (mm)
# =============================================================================

# Waveshare 8-DSI-TOUCH-A Display (verify glass OD, VA symmetry & thickness with calipers on arrival)
DISP_GLASS_W = 194.0
DISP_GLASS_H = 119.0
DISP_VA_W = 172.82
DISP_VA_H = 108.24
DISP_THICK = 11.6
DISP_FIT_CLEARANCE = 0.4          # Per-side slip clearance for cover glass

# Front Bezel & Integrated Glare Brow
BEZEL_FACE_T = 2.0                # Front retention lip thickness in front of glass
BEZEL_WALL_XY = 8.4               # Stout solid perimeter flange (>=1.3 mm wall outside rear M3 counterbores)
OUTER_W = DISP_GLASS_W + 2 * (DISP_FIT_CLEARANCE + BEZEL_WALL_XY)   # 211.6 mm (fits Core One+ 250x220 bed)
OUTER_H = DISP_GLASS_H + 2 * (DISP_FIT_CLEARANCE + BEZEL_WALL_XY)   # 136.6 mm
OUTER_R = 8.0                     # Outer corner fillet radius (CNC-friendly)
FRONT_Z_FACE = DISP_THICK + BEZEL_FACE_T                            # +13.6 mm from split plane Z=0
BROW_DEPTH = 10.0                 # Top sun-visor / glare brow projection forward (+Z)
BROW_WALL_T = 3.2                 # Uniform 3.2 mm brow wall thickness (top & side wings)
BROW_WRAP_H = 36.0                # Side wing wrap distance down from top outer edge

# Clamshell Perimeter Fasteners (6x M3 x 12 mm SHCS entering from rear -> Front Bezel M3x4 brass inserts)
CLAMSHELL_SCREW_X = [-80.0, 0.0, 80.0]
CLAMSHELL_SCREW_Y = [-(DISP_GLASS_H / 2.0 + DISP_FIT_CLEARANCE + BEZEL_WALL_XY / 2.0),
                      (DISP_GLASS_H / 2.0 + DISP_FIT_CLEARANCE + BEZEL_WALL_XY / 2.0)]  # +/- 64.1 mm
M3_CLEAR_R = 1.7                  # 3.4 mm clearance hole in rear housing
M3_CBORE_R = 2.9                  # 5.8 mm counterbore for M3 SHCS head (5.5 mm dia; 1.3 mm outer wall)
M3_CBORE_DEPTH = 3.4              # Leaves 6.6 mm flange + 8.0 mm insert hole = 14.6 mm max (M3x12 has 2.6 mm margin)
M3_INSERT_R = 2.0                 # 4.0 mm hole for M3x4 brass heat-set insert

# 4x Integral Alignment Dowel Pins on left/right straight flanges
ALIGN_PIN_X = [-(DISP_GLASS_W / 2.0 + DISP_FIT_CLEARANCE + BEZEL_WALL_XY / 2.0),
                (DISP_GLASS_W / 2.0 + DISP_FIT_CLEARANCE + BEZEL_WALL_XY / 2.0)]        # +/- 101.6 mm
ALIGN_PIN_Y = [-32.0, 32.0]
ALIGN_PIN_R = 1.8                 # 3.6 mm stout printed dowel pin
ALIGN_SOCKET_R = 2.0              # 4.0 mm mating socket in front bezel (0.2 mm radial slip fit)
ALIGN_PIN_H = 3.0

# Rear Housing Stepped Profile (slim perimeter + true <=42 deg support-free loft to central bay)
REAR_FLANGE_D = 10.0              # Slim outer rim depth behind Z=0
REAR_LOFT_DZ = 14.0               # 12.3 mm X-run over 14.0 mm Z-rise = 41.3 deg (< 45 deg, support-free!)
REAR_BAY_W = 178.0                # Inner electronics bay width (X in [-89, +89])
REAR_BAY_H = 110.0                # Inner electronics bay height (Y in [-55, +55])
REAR_BAY_WALL = 4.5               # Side wall thickness of rear electronics bay
REAR_CAVITY_D = 28.8              # Internal Z depth behind Z=0 (24.7 mm headroom above P4 PCB for Dupont jumpers!)
REAR_WALL_T = 3.5                 # Rear wall thickness (hosts captive M4 AMPS hex nuts)
REAR_OUTER_Z = -(REAR_CAVITY_D + REAR_WALL_T)                       # -32.3 mm
INNER_FLOOR_Z = -REAR_CAVITY_D                                      # -28.8 mm

# Standard 4-Hole AMPS Mount (30.0 x 38.0 mm, Tackform 20 mm Ball Plate, 4x M4x16 mm bolts)
AMPS_DX = 30.0
AMPS_DY = 38.0
M4_CLEAR_R = 2.25                 # 4.5 mm M4 through-hole
M4_HEX_AF = 7.3                   # Captive M4 hex nut across flats (7.0 mm nom + 0.3 mm print fit)
M4_HEX_DEPTH = 3.6                # Recessed hex nut pocket depth inside rear boss
AMPS_BOSS_H = 5.5                 # Raised internal boss (5.4 mm solid backing under nut -> use M4x16 mm bolts)

# Waveshare ESP32-P4-WIFI6-DB-M (70.0 x 21.0 mm PCB, ~76.0 mm w/ ESP32-C5 PCB antenna)
# Positioned right at the bottom bay wall (Y=-54) so 90-deg USB-C plugs directly through outer recess
P4_W = 21.0
P4_H = 76.0
P4_T = 1.6
P4_CX = -65.0
P4_CY = -16.0                     # Y in [-54.0, +22.0] (1.0 mm from inner -Y wall; USB-C accessible externally!)
P4_STANDOFF_H = 2.5               # Solder-pin clearance below 2x20 header (PCB top @ -24.7 -> 24.7 mm Z headroom)

# Adafruit BNO085 STEMMA QT (4754): 25.40 x 22.86 mm, 4x M2.5 @ 20.32 x 17.78 mm
BNO_W = 25.40
BNO_H = 22.86
BNO_T = 1.6
BNO_HOLE_DX = 20.32
BNO_HOLE_DY = 17.78
BNO_CX = -26.0
BNO_CY = 40.5
BNO_STANDOFF_H = 4.5              # 4.5 mm standoff (4.3 mm pilot depth for M2.5x5 mm screws, R=3.0 mm boss)

# SparkFun VEML7700 Qwiic (SEN-29211): 25.40 x 25.40 mm, pointing UP (+Y) with open Qwiic side bays
VEML_W = 25.40
VEML_D = 25.40                    # Depth along Z axis (horizontal!)
VEML_T = 1.6
VEML_CX = 10.0                    # X in [-2.7, +22.7]
VEML_TOP_GAP = 4.5                # 4.5 mm clearance above PCB top for ~3.2 mm JST-SH Qwiic receptacles!
VEML_CY = (REAR_BAY_H / 2.0) - VEML_TOP_GAP - (VEML_T / 2.0)        # +49.7 mm
VEML_CZ = INNER_FLOOR_Z + (VEML_D / 2.0) + 1.0                      # -15.1 mm (Z in [-27.8, -2.4])
VEML_APERTURE_R = 3.2             # 6.4 mm optical skylight window centered directly above VEML7700 IC

# SparkFun NEO-M9N SMA Qwiic (GPS-17285): rotated 90 deg -> 36.80 (X) x 40.64 (Y) mm
# SMA Female jack faces -X into the open upper-center corridor (>=45 mm clear axial run for straight SMA plug!)
GPS_W = 36.80
GPS_H = 40.64
GPS_T = 1.6
GPS_HOLE_DX = 31.725
GPS_HOLE_DY = 35.56
GPS_CX = 62.0                     # X in [+43.6, +80.4]
GPS_CY = 30.0                     # Y in [+9.68, +50.32]
GPS_SMA_Y = 35.0                  # SMA centerline Y (clear above AMPS Y<=25.5 & below VEML Y>=46.5!)
GPS_STANDOFF_H = 4.5              # 4.5 mm standoff (4.3 mm pilot depth for M3x5 mm screws)

# SparkFun GPS-14987 Embedded GNSS Active Patch (45.0 x 45.0 x 9.0 mm) — Internal Pocket + M3 Retention Bosses
PATCH_W = 45.0
PATCH_H = 45.0
PATCH_D = 9.0
PATCH_CLEAR = 0.6
PATCH_CX = 58.0                   # X in [+35.5, +80.5]
PATCH_CY = -26.0                  # Y in [-48.5, -3.5] (13.2 mm clear below NEO-M9N!)
PATCH_RF_WALL_T = 2.0             # Thinned RF-transparent rear wall behind ceramic patch

# Cable Exit Channels (Bottom -Y edge)
USBC_SLOT_W = 14.0                # Inner pass-through slot for USB-C plug barrel
USBC_RECESS_W = 22.0              # Outer recessed pocket so 90-degree USB-C plug seats fully into ESP32-P4
USBC_SLOT_Z_H = 11.0
SMA_SLOT_W = 7.0                  # Optional coax exit notch if patch moved to windshield frit zone
SMA_SLOT_X = 28.0


# =============================================================================
# 2. PART 1: FRONT BEZEL (WITH UNIFORM 3.2 mm GLARE BROW)
# =============================================================================
def build_front_bezel() -> Part:
    with BuildPart() as front:
        # Main front bezel body: Z = 0 to FRONT_Z_FACE (+13.6 mm)
        with BuildSketch(Plane.XY) as outer_sk:
            RectangleRounded(OUTER_W, OUTER_H, OUTER_R)
        extrude(amount=FRONT_Z_FACE)

        # Integrated 10 mm top sun-visor / glare brow projecting +Z from top face
        # Uniform BROW_WALL_T (3.2 mm) on BOTH top edge and side wings, wrapping BROW_WRAP_H (36 mm) down
        with BuildSketch(Plane.XY.offset(FRONT_Z_FACE)) as brow_sk:
            RectangleRounded(OUTER_W, OUTER_H, OUTER_R)
            RectangleRounded(
                OUTER_W - 2.0 * BROW_WALL_T,
                OUTER_H - 2.0 * BROW_WALL_T,
                max(OUTER_R - BROW_WALL_T, 2.0),
                mode=Mode.SUBTRACT,
            )
            # Trim everything below Y = (OUTER_H / 2.0 - BROW_WRAP_H) = +32.3 mm
            trim_y_top = (OUTER_H / 2.0) - BROW_WRAP_H
            trim_h = trim_y_top - (-OUTER_H / 2.0 - 2.0)
            with Locations((0.0, (-OUTER_H / 2.0 - 2.0) + trim_h / 2.0)):
                Rectangle(OUTER_W + 4.0, trim_h, mode=Mode.SUBTRACT)
        extrude(amount=BROW_DEPTH)

        # Cut display pocket from Z = 0 up to Z = DISP_THICK (+11.6 mm)
        with BuildSketch(Plane.XY) as pocket_sk:
            RectangleRounded(
                DISP_GLASS_W + 2.0 * DISP_FIT_CLEARANCE,
                DISP_GLASS_H + 2.0 * DISP_FIT_CLEARANCE,
                3.0,
            )
        extrude(amount=DISP_THICK, mode=Mode.SUBTRACT)

        # Cut viewing window through the 2.0 mm front lip (Z = DISP_THICK to FRONT_Z_FACE)
        with BuildSketch(Plane.XY.offset(DISP_THICK - 0.1)) as va_sk:
            RectangleRounded(DISP_VA_W + 1.0, DISP_VA_H + 1.0, 2.5)
        extrude(amount=BEZEL_FACE_T + 0.5, mode=Mode.SUBTRACT)

        # 6x M3 heat-set insert blind holes on the Z=0 mating flange (8.0 mm deep -> pairs with M3x12 mm SHCS)
        screw_pts = [(x, y) for x in CLAMSHELL_SCREW_X for y in CLAMSHELL_SCREW_Y]
        with BuildSketch(Plane.XY) as m3_sk:
            with Locations(screw_pts):
                Circle(M3_INSERT_R)
        extrude(amount=8.0, mode=Mode.SUBTRACT)

        # 4x Alignment dowel sockets on left/right straight flanges
        pin_pts = [(x, y) for x in ALIGN_PIN_X for y in ALIGN_PIN_Y]
        with BuildSketch(Plane.XY) as sock_sk:
            with Locations(pin_pts):
                Circle(ALIGN_SOCKET_R)
        extrude(amount=ALIGN_PIN_H + 0.6, mode=Mode.SUBTRACT)

    p = front.part
    p.label = "Front_Bezel"
    p.color = Color(0.32, 0.35, 0.39)  # Tactical Defender slate charcoal
    return p


# =============================================================================
# 3. PART 2: REAR ELECTRONICS HOUSING (SUPPORT-FREE <=42 DEG LOFT, OPEN QWIIC, FLUSH USB-C)
# =============================================================================
def build_rear_housing() -> Part:
    with BuildPart() as rear:
        # Outer slim rim: Z = 0 down to -REAR_FLANGE_D (-10.0 mm)
        with BuildSketch(Plane.XY) as rim_sk:
            RectangleRounded(OUTER_W, OUTER_H, OUTER_R)
        extrude(amount=-REAR_FLANGE_D)

        # Stepped electronics bay: flush-start <=41.3 deg printable loft (ZERO step, ZERO supports!)
        step_w = REAR_BAY_W + 2.0 * REAR_BAY_WALL    # 187.0 mm outer bay
        step_h = REAR_BAY_H + 2.0 * REAR_BAY_WALL    # 119.0 mm outer bay
        loft_end_z = -(REAR_FLANGE_D + REAR_LOFT_DZ) # -24.0 mm
        with BuildSketch(Plane.XY.offset(-REAR_FLANGE_D)) as loft_top:
            RectangleRounded(OUTER_W, OUTER_H, OUTER_R)
        with BuildSketch(Plane.XY.offset(loft_end_z)) as loft_mid:
            RectangleRounded(step_w, step_h, 6.0)
        loft()

        # Straight rear electronics bay section from -24.0 mm to REAR_OUTER_Z (-32.3 mm)
        with BuildSketch(Plane.XY.offset(loft_end_z)) as bay_ext_sk:
            RectangleRounded(step_w, step_h, 6.0)
        extrude(amount=REAR_OUTER_Z - loft_end_z)

        # 4x Integral Alignment Dowel Pins projecting +3.0 mm into Front Bezel sockets
        pin_pts = [(x, y) for x in ALIGN_PIN_X for y in ALIGN_PIN_Y]
        with BuildSketch(Plane.XY) as pin_sk:
            with Locations(pin_pts):
                Circle(ALIGN_PIN_R)
        extrude(amount=ALIGN_PIN_H)

        # Hollow out upper display-clearance recess (Z = 0 down to -REAR_FLANGE_D)
        with BuildSketch(Plane.XY.offset(0.1)) as cavity_upper_sk:
            RectangleRounded(DISP_GLASS_W - 4.8, DISP_GLASS_H - 4.8, 4.0)
        extrude(amount=-(REAR_FLANGE_D + 0.1), mode=Mode.SUBTRACT)

        # Hollow out deep rear electronics bay (Z = -REAR_FLANGE_D down to INNER_FLOOR_Z = -28.8 mm)
        with BuildSketch(Plane.XY.offset(-REAR_FLANGE_D + 0.2)) as cavity_deep_sk:
            RectangleRounded(REAR_BAY_W, REAR_BAY_H, 4.0)
        extrude(amount=INNER_FLOOR_Z - (-REAR_FLANGE_D + 0.2), mode=Mode.SUBTRACT)

        # Thin RF window directly behind GPS-14987 patch pocket (leave 2.0 mm plastic wall)
        rf_recess = REAR_WALL_T - PATCH_RF_WALL_T  # 1.5 mm pocket deeper into floor
        with BuildSketch(Plane.XY.offset(INNER_FLOOR_Z + 0.1)) as rf_win_sk:
            with Locations((PATCH_CX, PATCH_CY)):
                RectangleRounded(PATCH_W + PATCH_CLEAR, PATCH_H + PATCH_CLEAR, 2.0)
        extrude(amount=-(rf_recess + 0.1), mode=Mode.SUBTRACT)

        # --- INTERNAL BOSSES & CRADLES (built upward +Z from INNER_FLOOR_Z) ---

        # A. 4x Standard AMPS Mount Bosses (30.0 x 38.0 mm) w/ captive M4 hex nut pockets
        amps_pts = [
            (-AMPS_DX / 2.0, -AMPS_DY / 2.0),
            ( AMPS_DX / 2.0, -AMPS_DY / 2.0),
            (-AMPS_DX / 2.0,  AMPS_DY / 2.0),
            ( AMPS_DX / 2.0,  AMPS_DY / 2.0),
        ]
        with BuildSketch(Plane.XY.offset(INNER_FLOOR_Z)) as amps_boss_sk:
            with Locations(amps_pts):
                Circle(6.5)
        extrude(amount=AMPS_BOSS_H)

        # AMPS M4 through-holes (all the way out the rear face)
        with BuildSketch(Plane.XY.offset(REAR_OUTER_Z - 0.2)) as amps_hole_sk:
            with Locations(amps_pts):
                Circle(M4_CLEAR_R)
        extrude(amount=REAR_WALL_T + AMPS_BOSS_H + 0.5, mode=Mode.SUBTRACT)

        # AMPS Captive M4 Hex Nut Pockets on the inside top of each AMPS boss
        with BuildSketch(Plane.XY.offset(INNER_FLOOR_Z + AMPS_BOSS_H + 0.1)) as amps_hex_sk:
            with Locations(amps_pts):
                RegularPolygon(radius=M4_HEX_AF / (2.0 * 0.8660254), side_count=6)
        extrude(amount=-(M4_HEX_DEPTH + 0.1), mode=Mode.SUBTRACT)

        # B. Waveshare ESP32-P4-WIFI6-DB-M Cradle (flush bottom USB-C, open DSI + antenna, M3 clamp bosses)
        p4_wall = 2.2
        p4_fit = 0.35
        # Base seating rails (leaves open solder-pin trough down middle & leaves top 12 mm antenna open)
        with BuildSketch(Plane.XY.offset(INNER_FLOOR_Z)) as p4_base_sk:
            with Locations((P4_CX, P4_CY - 6.0)):
                Rectangle(P4_W + 2 * (p4_fit + p4_wall), P4_H - 12.0 + 2 * p4_fit)
                Rectangle(P4_W - 3.6, P4_H - 16.0, mode=Mode.SUBTRACT)
        extrude(amount=P4_STANDOFF_H)

        # Side retention walls with wide +X cutout for MIPI-DSI FPC / 5V cable / buttons & open +Y antenna
        with BuildSketch(Plane.XY.offset(INNER_FLOOR_Z + P4_STANDOFF_H)) as p4_wall_sk:
            with Locations((P4_CX, P4_CY - 6.0)):
                Rectangle(P4_W + 2 * (p4_fit + p4_wall), P4_H - 12.0 + 2 * p4_fit)
                Rectangle(P4_W + 2 * p4_fit, P4_H - 12.0 + 2 * p4_fit + 4.0, mode=Mode.SUBTRACT)
                # Open +X side mid-span (42 mm wide) for MIPI-DSI FPC ribbon, 5V jumper & BOOT/RST buttons
                with Locations(((P4_W / 2.0 + p4_fit + p4_wall / 2.0), -2.0)):
                    Rectangle(p4_wall + 2.0, 42.0, mode=Mode.SUBTRACT)
        extrude(amount=4.2)

        # 2x Flanking M3 hold-down clamp bosses for a printed retention bridge over ESP32-P4 PCB edges
        p4_clamp_pts = [
            (P4_CX - P4_W / 2.0 - 4.2, P4_CY - 12.0),
            (P4_CX + P4_W / 2.0 + 4.2, P4_CY - 12.0),
        ]
        with BuildSketch(Plane.XY.offset(INNER_FLOOR_Z)) as p4_cl_sk:
            with Locations(p4_clamp_pts):
                Circle(3.0)
        extrude(amount=P4_STANDOFF_H + P4_T + 1.0)
        with BuildSketch(Plane.XY.offset(INNER_FLOOR_Z + P4_STANDOFF_H + P4_T + 1.1)) as p4_clh_sk:
            with Locations(p4_clamp_pts):
                Circle(1.35)
        extrude(amount=-4.5, mode=Mode.SUBTRACT)

        # C. Adafruit BNO085 Standoffs (4x M2.5 @ 20.32 x 17.78 mm, stout R=3.0 mm bosses, 4.5 mm tall)
        bno_pts = [
            (BNO_CX - BNO_HOLE_DX / 2.0, BNO_CY - BNO_HOLE_DY / 2.0),
            (BNO_CX + BNO_HOLE_DX / 2.0, BNO_CY - BNO_HOLE_DY / 2.0),
            (BNO_CX - BNO_HOLE_DX / 2.0, BNO_CY + BNO_HOLE_DY / 2.0),
            (BNO_CX + BNO_HOLE_DX / 2.0, BNO_CY + BNO_HOLE_DY / 2.0),
        ]
        with BuildSketch(Plane.XY.offset(INNER_FLOOR_Z)) as bno_boss_sk:
            with Locations(bno_pts):
                Circle(3.0)
        extrude(amount=BNO_STANDOFF_H)
        with BuildSketch(Plane.XY.offset(INNER_FLOOR_Z + BNO_STANDOFF_H + 0.1)) as bno_hole_sk:
            with Locations(bno_pts):
                Circle(1.1)  # M2.5 self-tap pilot (4.3 mm deep -> clean fit for M2.5x5 mm)
        extrude(amount=-4.4, mode=Mode.SUBTRACT)

        # D. SparkFun NEO-M9N SMA Standoffs (rotated 90 deg: 4x M3 @ 31.725 x 35.56 mm, 4.5 mm tall)
        gps_pts = [
            (GPS_CX - GPS_HOLE_DX / 2.0, GPS_CY - GPS_HOLE_DY / 2.0),
            (GPS_CX + GPS_HOLE_DX / 2.0, GPS_CY - GPS_HOLE_DY / 2.0),
            (GPS_CX - GPS_HOLE_DX / 2.0, GPS_CY + GPS_HOLE_DY / 2.0),
            (GPS_CX + GPS_HOLE_DX / 2.0, GPS_CY + GPS_HOLE_DY / 2.0),
        ]
        with BuildSketch(Plane.XY.offset(INNER_FLOOR_Z)) as gps_boss_sk:
            with Locations(gps_pts):
                Circle(3.2)
        extrude(amount=GPS_STANDOFF_H)
        with BuildSketch(Plane.XY.offset(INNER_FLOOR_Z + GPS_STANDOFF_H + 0.1)) as gps_hole_sk:
            with Locations(gps_pts):
                Circle(1.35)  # M3 self-tap pilot (4.3 mm deep -> clean fit for M3x5 mm)
        extrude(amount=-4.4, mode=Mode.SUBTRACT)

        # E. SparkFun GPS-14987 Internal Patch Pocket Walls (45 x 45 x 9 mm) + 2x M3 Retention Strap Bosses
        patch_wall = 2.4
        with BuildSketch(Plane.XY.offset(INNER_FLOOR_Z)) as patch_sk:
            with Locations((PATCH_CX, PATCH_CY)):
                Rectangle(
                    PATCH_W + PATCH_CLEAR + 2 * patch_wall,
                    PATCH_H + PATCH_CLEAR + 2 * patch_wall,
                )
                Rectangle(
                    PATCH_W + PATCH_CLEAR,
                    PATCH_H + PATCH_CLEAR,
                    mode=Mode.SUBTRACT,
                )
                # Coax exit notch on the -X left edge toward lower-center coax loop & NEO-M9N -X SMA jack
                with Locations((-(PATCH_W + PATCH_CLEAR + patch_wall) / 2.0, 10.0)):
                    Rectangle(patch_wall + 2.0, 12.0, mode=Mode.SUBTRACT)
        extrude(amount=PATCH_D + 0.5)

        # 2x M3 retention-bridge bosses flanking GPS-14987 pocket (holds 45 g patch securely against RF wall)
        patch_clamp_pts = [
            (PATCH_CX - PATCH_W / 2.0 - 5.2, PATCH_CY),
            (PATCH_CX + PATCH_W / 2.0 + 5.2, PATCH_CY),
        ]
        with BuildSketch(Plane.XY.offset(INNER_FLOOR_Z)) as pcl_sk:
            with Locations(patch_clamp_pts):
                Circle(3.2)
        extrude(amount=PATCH_D + 0.5)
        with BuildSketch(Plane.XY.offset(INNER_FLOOR_Z + PATCH_D + 0.6)) as pclh_sk:
            with Locations(patch_clamp_pts):
                Circle(1.35)
        extrude(amount=-5.5, mode=Mode.SUBTRACT)

        # F. SparkFun VEML7700 Upward-Facing (+Y) Open-Side Saddle Cradle & Skylight Window
        # Rear saddle attaches to INNER_FLOOR_Z (-28.8) and ceiling (+55.0); front saddle attaches to upper wall (+57.1)
        # leaving a 15.4 mm WIDE OPEN QWIIC BAY on BOTH left & right edges (Z = -22.8..-7.4) for 50 mm Qwiic plugs!
        shelf_y_top_rear  = REAR_BAY_H / 2.0 + 1.5       # Anchors solidly into bay ceiling (+55.0)
        shelf_y_top_front = (DISP_GLASS_H - 4.8) / 2.0 + 1.5  # Anchors solidly into upper wall (+57.1)
        shelf_y_bot = VEML_CY - (VEML_T / 2.0) - 2.2     # +46.7 mm (2.2 mm shelf lip below PCB)
        # Rear saddle (Z = -28.8 to -22.8 mm) and Front saddle (Z = -7.4 to -2.0 mm)
        for z_start, z_len, y_top in (
            (INNER_FLOOR_Z, 6.0, shelf_y_top_rear),
            (INNER_FLOOR_Z + 21.4, 5.4, shelf_y_top_front),
        ):
            with BuildSketch(Plane.XY.offset(z_start)) as veml_saddle_sk:
                for sx in (-1.0, 1.0):
                    with Locations((VEML_CX + sx * (VEML_W / 2.0 + 1.6), (y_top + shelf_y_bot) / 2.0)):
                        Rectangle(2.6, y_top - shelf_y_bot)
                    with Locations((VEML_CX + sx * (VEML_W / 2.0 - 1.5), shelf_y_bot + 1.1)):
                        Rectangle(4.0, 2.2)
            extrude(amount=z_len)

        # Front +Z retention stop tab anchored directly to the front saddle ledges
        with BuildSketch(Plane.XY.offset(INNER_FLOOR_Z + 26.8)) as veml_ret_sk:
            for sx in (-1.0, 1.0):
                with Locations((VEML_CX + sx * (VEML_W / 2.0 - 1.5), shelf_y_bot + 2.2)):
                    Rectangle(4.0, 4.4)
        extrude(amount=1.2)

        # Upward-facing (+Y) optical skylight aperture centered on VEML7700 IC
        with BuildSketch(Plane.XZ.offset(-(REAR_BAY_H / 2.0) + 1.0)) as lux_win_sk:
            with Locations((VEML_CX, VEML_CZ)):
                Circle(VEML_APERTURE_R)
        extrude(amount=-20.0, mode=Mode.SUBTRACT)  # Cuts straight UP (+Y) through top wall

        # --- CABLE EXIT CUTOUTS (Bottom -Y Wall) ---

        # Bottom USB-C pass-through slot + exterior chamfered recess so 90-deg USB-C plugs flush into P4!
        usbc_cz = INNER_FLOOR_Z + P4_STANDOFF_H + 3.0
        with BuildSketch(Plane.XZ.offset(REAR_BAY_H / 2.0 - 2.0)) as usbc_thru_sk:
            with Locations((P4_CX, usbc_cz)):
                RectangleRounded(USBC_SLOT_W, USBC_SLOT_Z_H, 2.5)
        extrude(amount=20.0, mode=Mode.SUBTRACT)  # Full through-cut out bottom wall

        with BuildSketch(Plane.XZ.offset(REAR_BAY_H / 2.0 + 2.0)) as usbc_rec_sk:
            with Locations((P4_CX, usbc_cz)):
                RectangleRounded(USBC_RECESS_W, USBC_SLOT_Z_H + 3.0, 3.0)
        extrude(amount=16.0, mode=Mode.SUBTRACT)  # Wider outer plug-head recess in the outer 2.5 mm wall

        # Optional SMA coax exit notch (if user ever moves GPS-14987 externally to windshield frit)
        with BuildSketch(Plane.XZ.offset(REAR_BAY_H / 2.0 - 2.0)) as sma_exit_sk:
            with Locations((SMA_SLOT_X, INNER_FLOOR_Z + 5.5)):
                RectangleRounded(SMA_SLOT_W, 7.5, 2.0)
        extrude(amount=20.0, mode=Mode.SUBTRACT)

        # Passive convection ventilation slots along bottom rear wall (3 slots)
        with BuildSketch(Plane.XY.offset(REAR_OUTER_Z - 0.5)) as vent_sk:
            for vx in (-16.0, 0.0, 16.0):
                with Locations((vx, -44.0)):
                    SlotOverall(12.0, 2.6)
        extrude(amount=REAR_WALL_T + 1.0, mode=Mode.SUBTRACT)

        # 6x Clamshell M3 clearance holes + 45-deg self-supporting rear counterbores (M3x12 mm SHCS)
        screw_pts = [(x, y) for x in CLAMSHELL_SCREW_X for y in CLAMSHELL_SCREW_Y]
        with BuildSketch(Plane.XY.offset(0.5)) as scr_thru_sk:
            with Locations(screw_pts):
                Circle(M3_CLEAR_R)
        extrude(amount=-(REAR_FLANGE_D + 2.0), mode=Mode.SUBTRACT)

        # Counterbore with analytic 45-deg conical ceiling transition (zero flat overhang, zero multi-wire loft!)
        with BuildSketch(Plane.XY.offset(-REAR_FLANGE_D - 0.5)) as scr_cb_sk:
            with Locations(screw_pts):
                Circle(M3_CBORE_R)
        extrude(amount=M3_CBORE_DEPTH + 0.5, mode=Mode.SUBTRACT)

        cone_h = M3_CBORE_R - M3_CLEAR_R
        cone_cz = -REAR_FLANGE_D + M3_CBORE_DEPTH + cone_h / 2.0
        with Locations([(sx, sy, cone_cz) for (sx, sy) in screw_pts]):
            Cone(bottom_radius=M3_CBORE_R, top_radius=M3_CLEAR_R, height=cone_h, mode=Mode.SUBTRACT)

    p = rear.part
    p.label = "Rear_Housing"
    p.color = Color(0.50, 0.54, 0.58)  # Light Defender slate gray
    return p


# =============================================================================
# 4. REFERENCE HARDWARE SOLIDS (FOR CLEARANCE AUDIT & 3D VIEWER INSPECTION)
# =============================================================================
def build_reference_hardware() -> list[Part]:
    hw = []

    # 1. Waveshare 8-DSI-TOUCH-A Display Module (seated cleanly at Z = 0..+11.6 mm)
    with BuildPart() as disp:
        with BuildSketch(Plane.XY) as d_sk:
            RectangleRounded(DISP_GLASS_W, DISP_GLASS_H, 2.5)
        extrude(amount=DISP_THICK)
    d = disp.part
    d.label = "Ref_Waveshare_8_DSI_TOUCH_A"
    d.color = Color(0.10, 0.14, 0.18)
    hw.append(d)

    # 2. Waveshare ESP32-P4-WIFI6-DB-M PCB + Realistic 16.5 mm 2x20 Header / Female Dupont Envelope
    with BuildPart() as p4:
        with BuildSketch(Plane.XY.offset(INNER_FLOOR_Z + P4_STANDOFF_H)) as p4_sk:
            with Locations((P4_CX, P4_CY)):
                Rectangle(P4_W, P4_H)
        extrude(amount=P4_T)
        with BuildSketch(Plane.XY.offset(INNER_FLOOR_Z + P4_STANDOFF_H + P4_T)) as hdr_sk:
            for hx in (-7.62, 7.62):
                with Locations((P4_CX + hx, P4_CY - 4.0)):
                    Rectangle(2.6, 51.0)
        extrude(amount=16.5)  # Honest full male-pin + female Dupont housing envelope (8.2 mm still clear to display!)
    p4_part = p4.part
    p4_part.label = "Ref_ESP32_P4_WIFI6_DB_M"
    p4_part.color = Color(0.12, 0.45, 0.85)  # Waveshare blue
    hw.append(p4_part)

    # 3. Adafruit BNO085 IMU (seated on 4x M2.5 standoffs)
    with BuildPart() as bno:
        with BuildSketch(Plane.XY.offset(INNER_FLOOR_Z + BNO_STANDOFF_H)) as bno_sk:
            with Locations((BNO_CX, BNO_CY)):
                RectangleRounded(BNO_W, BNO_H, 2.0)
        extrude(amount=BNO_T + 2.5)
    bno_part = bno.part
    bno_part.label = "Ref_Adafruit_BNO085_4754"
    bno_part.color = Color(0.18, 0.20, 0.24)  # Adafruit matte black
    hw.append(bno_part)

    # 4. SparkFun VEML7700 Lux Sensor (horizontal, pointing UP +Y, incl. 3.2 mm top JST-SH Qwiic plugs)
    with BuildPart() as veml:
        with BuildSketch(Plane.XZ.offset(-(VEML_CY - VEML_T / 2.0))) as veml_sk:
            with Locations((VEML_CX, VEML_CZ)):
                RectangleRounded(VEML_W, VEML_D, 1.5)
        extrude(amount=-VEML_T)
        # Model left & right top-mounted 3.2 mm JST-SH Qwiic receptacles to audit ceiling & side clearance!
        with BuildSketch(Plane.XZ.offset(-(VEML_CY + VEML_T / 2.0))) as qwiic_sk:
            for qx in (VEML_CX - VEML_W / 2.0 + 2.2, VEML_CX + VEML_W / 2.0 - 2.2):
                with Locations((qx, VEML_CZ)):
                    Rectangle(4.4, 6.2)
        extrude(amount=-3.2)  # Projects +3.2 mm upward toward ceiling (still 1.3 mm clear of +55.0 ceiling!)
    veml_part = veml.part
    veml_part.label = "Ref_SparkFun_VEML7700"
    veml_part.color = Color(0.85, 0.16, 0.18)  # SparkFun red
    hw.append(veml_part)

    # 5. SparkFun NEO-M9N SMA GPS Board (rotated 90 deg) + Edge SMA Female Jack pointing -X
    with BuildPart() as gps:
        with BuildSketch(Plane.XY.offset(INNER_FLOOR_Z + GPS_STANDOFF_H)) as gps_sk:
            with Locations((GPS_CX, GPS_CY)):
                RectangleRounded(GPS_W, GPS_H, 1.5)
        extrude(amount=GPS_T + 3.5)
        # Plane.YZ normal is +X; offset(GPS_CX - GPS_W/2 + 0.5) places sketch on -X edge; extrude -9.5 along -X
        with BuildSketch(Plane.YZ.offset(GPS_CX - GPS_W / 2.0 + 0.5)) as sma_sk:
            with Locations((GPS_SMA_Y, INNER_FLOOR_Z + GPS_STANDOFF_H + GPS_T + 1.8)):
                Circle(3.2)
        extrude(amount=-10.0)  # Projects -X to X = +34.1 mm (47.4 mm open run to BNO085!)
    gps_part = gps.part
    gps_part.label = "Ref_SparkFun_NEO_M9N_SMA"
    gps_part.color = Color(0.85, 0.16, 0.18)  # SparkFun red
    hw.append(gps_part)

    # 6. SparkFun GPS-14987 Embedded GNSS Active Ceramic Patch (45 x 45 x 9 mm, seated in pocket)
    with BuildPart() as patch:
        with BuildSketch(Plane.XY.offset(INNER_FLOOR_Z - (REAR_WALL_T - PATCH_RF_WALL_T))) as patch_sk:
            with Locations((PATCH_CX, PATCH_CY)):
                RectangleRounded(PATCH_W, PATCH_H, 1.5)
        extrude(amount=PATCH_D)
    patch_part = patch.part
    patch_part.label = "Ref_SparkFun_GPS_14987_Patch"
    patch_part.color = Color(0.88, 0.78, 0.56)  # Ceramic beige
    hw.append(patch_part)

    return hw


def build_assembly(include_reference_hardware: bool = True) -> Compound:
    parts = [build_front_bezel(), build_rear_housing()]
    if include_reference_hardware:
        parts.extend(build_reference_hardware())
    asm = Compound(label="Defender_L663_Enclosure_Assembly", children=parts)
    return asm


# Default entry point for GemCAD cadquery_or_build123d_execute
result = build_assembly(include_reference_hardware=True)
