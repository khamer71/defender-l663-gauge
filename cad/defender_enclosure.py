"""
Land Rover Defender L663 (P400) — Option 2 Ultra-Slim Enclosure (Rev C — QA Hardened)
Parametric Build123d CAD model — 33.6 mm main body / 40.6 mm incl. 7.0 mm slanted glare brow!

QA-Hardened Mechanical Design:
  - Main Body:   211.6 x 136.6 x 33.6 mm (40.6 mm incl. 7.0 mm 16.3-deg slanted snag-free glare brow)
  - Front Bezel: 45-deg FDM-friendly bevels (1.5 mm outer/brow, 1.0 mm VA lip, 0.8 mm inner brow),
                 centered forward-facing "Sledge Hamer Designs" bas-relief (+0.6 mm proud, 1.93 mm equal margins)
  - Closure:     OEM Hook-and-Swing (ZERO brass heat-set inserts!):
                 - Top (+Y): 3x stout 2.8 mm rigid L-hooks w/ 1.0 mm root gussets & 55-deg anti-cam-out catch
                 - Bottom (-Y): 2x M3 x 12 mm SHCS -> drop-in captive M3 hex nuts (7.6 mm stack -> 4.4 mm engagement;
                   flat SHCS bearing seats + 0.4 mm sacrificial print bridge membranes on both shells!)
                 - Sides: 2x lower chamfered dowel pins (R=1.70 mm, 1.0 mm lead-in cone -> chamfered R=2.0 mm sockets)
  - Rear Loft:   5.0 mm rim + 15.0 mm loft (<=38.8 deg everywhere, incl. all 4 rounded corners -> 100% ASA support-free!)
  - Internals:   - ESP32-P4-WIFI6-DB-M on 2.6 mm standoffs (assumes low-profile side-exit wiring on 6 pins:
                   4x I2C + 2x display 5V/GND; USB-C slot aligned flush to inner floor)
                 - Adafruit BNO085 shifted to X=-46.0 mm (16.6 mm clear Qwiic gap to VEML7700!)
                 - SparkFun VEML7700 at X=-4.0 mm on 18-deg skyward ramp (3.6 mm standoffs, >=2.5 mm upper screw
                   clearance, rear 45-deg countersink flare opening optical FOV to ~72 deg)
                 - SparkFun NEO-M9N SMA at X=+66.0 mm w/ SMA pointing -X at Y=+24.5 mm (below VEML ramp, 38+ mm run!)
                 - SparkFun GPS-14987 45x45x9 mm patch at X=+56.5 mm (2.0 mm RF window, 1.6 mm boss wall clearance)
                 - Fallback bottom SMA exit slot widened to 10.5 x 10.0 mm (passes 9.17 mm SMA hex coupling nut!)
                 - 2x floor zip-tie arches for 1 m RG-174 coax coil + 4x captive M4 AMPS pockets (30x38 mm)
"""

import math
from build123d import *

# =============================================================================
# 1. NAMED PARAMETRIC DIMENSIONS (mm) — REV C ULTRA-SLIM (QA HARDENED)
# =============================================================================

# Waveshare 8-DSI-TOUCH-A Display (caliper-verify on arrival)
DISP_GLASS_W = 194.0
DISP_GLASS_H = 119.0
DISP_VA_W = 172.82
DISP_VA_H = 108.24
DISP_THICK = 11.6
DISP_FIT_CLEARANCE = 0.4

# Front Bezel, Slanted Glare Brow & 45-deg Print-Friendly Bevels
BEZEL_FACE_T = 2.0
BEZEL_WALL_XY = 8.4
OUTER_W = DISP_GLASS_W + 2 * (DISP_FIT_CLEARANCE + BEZEL_WALL_XY)   # 211.6 mm
OUTER_H = DISP_GLASS_H + 2 * (DISP_FIT_CLEARANCE + BEZEL_WALL_XY)   # 136.6 mm
OUTER_R = 8.0
FRONT_Z_FACE = DISP_THICK + BEZEL_FACE_T                            # +13.6 mm
BROW_DEPTH = 7.0                  # Slim 7.0 mm brow (overall depth 40.6 mm)
BROW_WALL_T = 3.2
BROW_WRAP_H = 32.0                # Side wings slant smoothly at 16.3 deg down to flush at Y = +36.3 mm
BEZEL_OUTER_CHAMFER = 1.5         # 45-deg outer front & brow perimeter bevel
BEZEL_VA_CHAMFER = 1.0            # 45-deg inner viewing-window bevel
BROW_INNER_CHAMFER = 0.8          # 45-deg inner glare-brow crest bevel

# Forward-Facing Bas-Relief Branding (centered in flat landing Y in [-66.80, -55.62] -> Y = -61.21 mm!)
BEZEL_TEXT = "Sledge Hamer Designs"
BEZEL_TEXT_FONT = "Arial"
BEZEL_TEXT_SIZE = 7.8             # 83.87 x 7.32 mm -> 1.93 mm equal top & bottom flat margins!
BEZEL_TEXT_DEPTH = 0.6            # Crisp +0.6 mm raised bas-relief (3 layers @ 0.2 mm; zero supports)
BEZEL_TEXT_Y = -((OUTER_H / 2.0 - BEZEL_OUTER_CHAMFER) + ((DISP_VA_H + 1.0) / 2.0 + BEZEL_VA_CHAMFER)) / 2.0  # -61.21 mm

# Clamshell Hook-and-Swing Closure (OEM Style — ZERO Brass Heat-Set Inserts!)
CLAMSHELL_HOOK_X = [-70.0, 0.0, 70.0]
HOOK_W = 14.0                     # Rigid hook width on Rear_Housing (0.3 mm per-side clearance in 14.6 mm slot)
HOOK_SLOT_W = 14.6
HOOK_Y_INNER = 61.8               # 1.9 mm outside display glass pocket (+59.9); stout 2.8 mm neck!
HOOK_NECK_Y = 64.6                # 2.8 mm rigid non-flexing neck (+ 1.0 mm root gusset on inner face)
HOOK_TOE_Y = 66.0                 # 1.4 mm positive catch (leaves 2.0 mm solid outer top wall in Front_Bezel)
HOOK_NECK_Z = 3.2
HOOK_RAMP_Z = 4.2                 # 54.5-deg steep anti-cam-out catch underside (1.0 mm rise over 1.4 mm run!)
HOOK_TOP_Z = 7.0
HOOK_GUSSET = 1.0                 # 1.0 mm x 45-deg inner root fillet/gusset at Z=0 (eliminates Z-layer stress riser!)

# Bottom 2x M3 x 12 mm SHCS -> Drop-In Captive M3 Hex Nuts (7.6 mm stack -> 4.4 mm engagement / 2.0 mm protrusion!)
CLAMSHELL_SCREW_X = [-84.0, 84.0] # 5.1 mm clear of bottom-left USB-C recess
CLAMSHELL_SCREW_Y = [-63.3]       # 1.68 mm outer bottom wall behind hex nut; 2.1 mm at rear counterbore
M3_CLEAR_R = 1.7
M3_CBORE_R = 2.9
M3_FLANGE_UNDER_HEAD = 4.4        # Flat SHCS bearing seat at Z=-4.4 mm (+ 0.4 mm sacrificial print bridge!)
M3_HEX_AF = 5.75                  # DIN 934 M3 hex nut (5.5 + 0.25 mm clearance)
M3_HEX_THICK = 2.7                # 2.4 + 0.3 mm Z clearance
M3_NUT_Z_BOT = 3.2                # 3.2 mm solid Front_Bezel flange beneath nut (4.4 + 3.2 = 7.6 mm stack!)
M3_BOLT_TIP_Z = 9.5               # 1.9 mm tip margin beyond M3x12 bolt tip at Z=+7.6 mm (4.1 mm below front face)
PRINT_BRIDGE_T = 0.4              # 2-layer sacrificial print bridge membrane (zero supports, flat screw/nut roofs!)

# 2x Lower Side Alignment Dowel Pins (chamfered self-centering lead-in)
ALIGN_PIN_X = [-(DISP_GLASS_W / 2.0 + DISP_FIT_CLEARANCE + BEZEL_WALL_XY / 2.0),
                (DISP_GLASS_W / 2.0 + DISP_FIT_CLEARANCE + BEZEL_WALL_XY / 2.0)]        # +/- 101.6 mm
ALIGN_PIN_Y = [-28.0]
ALIGN_PIN_R = 1.70                # 0.30 mm radial swing clearance in R=2.0 mm socket
ALIGN_SOCKET_R = 2.0
ALIGN_PIN_H = 3.0

# Rear Housing Ultra-Slim Profile (5.0 mm rim + 15.0 mm loft -> <=38.8 deg everywhere incl. corners!)
REAR_FLANGE_D = 5.0
REAR_LOFT_DZ = 15.0               # X: 35.8 deg, Y: 29.0 deg, 4x corners (R8->R4): 38.8 deg -> 100% ASA support-free!
REAR_BAY_W = 181.0                # Outer flat back: 190.0 x 120.0 mm (R=4.0)
REAR_BAY_H = 111.0
REAR_BAY_WALL = 4.5
REAR_CAVITY_D = 16.5              # Ultra-slim 16.5 mm cavity -> REAR_OUTER_Z = -20.0 mm (33.6 mm total body!)
REAR_WALL_T = 3.5                 # 2.0 mm RF window + stout AMPS M4 captive nut backing
REAR_OUTER_Z = -(REAR_CAVITY_D + REAR_WALL_T)                       # -20.0 mm
INNER_FLOOR_Z = -REAR_CAVITY_D                                      # -16.5 mm
M3_SELF_TAP_R = 1.28              # Tightened Ø2.56 mm pilot for crisp M3 self-tap bite in PLA/ASA

# Standard 4-Hole AMPS Mount (30.0 x 38.0 mm, 4x M4x16 mm bolts)
AMPS_DX = 30.0
AMPS_DY = 38.0
M4_CLEAR_R = 2.25
M4_HEX_AF = 7.3
M4_HEX_DEPTH = 3.6
AMPS_BOSS_H = 5.5

# Waveshare ESP32-P4-WIFI6-DB-M (low-profile side-exit wiring on 6 pins: 4x I2C + 2x display 5V/GND)
P4_W = 21.0
P4_H = 76.0
P4_T = 1.6
P4_CX = -65.0
P4_CY = -16.0
P4_STANDOFF_H = 2.6               # Clears underside header tails; 2.8 mm clear above 9.5 mm pin+side-exit envelope!

# Adafruit BNO085 STEMMA QT (4754) — shifted left for 16.6 mm Qwiic gap to VEML7700!
BNO_W = 25.40
BNO_H = 22.86
BNO_T = 1.6
BNO_HOLE_DX = 20.32
BNO_HOLE_DY = 17.78
BNO_CX = -46.0                    # X in [-58.7, -33.3] (16.6 mm clear of VEML7700; 7.1 mm above ESP32-P4!)
BNO_CY = 40.5
BNO_STANDOFF_H = 4.5

# SparkFun VEML7700 Qwiic (SEN-29211) on 18-deg Skyward Ramp (centered above AMPS; >=2.5 mm screw clearance!)
VEML_W = 25.40
VEML_H = 25.40
VEML_T = 1.6
VEML_HOLE_DX = 20.32
VEML_HOLE_DY = 20.32
VEML_CX = -4.0                    # X in [-16.7, +8.7] (ramp X in [-17.7, +9.7]; 37.9 mm clear of NEO-M9N!)
VEML_CY = 41.5
VEML_TILT_DEG = 18.0
VEML_RAMP_Z = INNER_FLOOR_Z + 4.0 # -12.5 mm -> upper M3 button head @ -2.51 mm (2.51 mm clear of display!)
VEML_STANDOFF_H = 3.6             # Clears 3.2 mm JST-SH Qwiic plugs by 0.4 mm
VEML_APERTURE_R = 3.5             # Ø7.0 mm bore + rear 45-deg countersink flare to Ø12.0 mm (~72 deg FOV!)

# SparkFun NEO-M9N SMA Qwiic (GPS-17285, rotated 90 deg) — SMA points -X below VEML ramp into open corridor!
GPS_W = 36.80
GPS_H = 40.64
GPS_T = 1.6
GPS_HOLE_DX = 31.725
GPS_HOLE_DY = 35.56
GPS_CX = 66.0                     # X in [+47.6, +84.4] (4.6 mm inside right bay wall +90.5)
GPS_CY = 30.0                     # Y in [+9.68, +50.32]
GPS_SMA_Y = 24.5                  # Flipped 180-deg -> SMA exits -X below VEML ramp (Y>=29.2) w/ 38+ mm open run!
GPS_STANDOFF_H = 4.5

# SparkFun GPS-14987 Embedded GNSS Active Patch (45.0 x 45.0 x 9.0 mm)
PATCH_W = 45.0
PATCH_H = 45.0
PATCH_D = 9.0
PATCH_CLEAR = 0.6
PATCH_CX = 56.5                   # Right boss X_max = +87.4 mm (3.1 mm clear of inner right wall +90.5!)
PATCH_CY = -26.0
PATCH_RF_WALL_T = 2.0

# Cable Exit Channels (Bottom -Y edge)
USBC_SLOT_W = 14.0
USBC_RECESS_W = 22.0
USBC_SLOT_Z_H = 10.0              # Flush with INNER_FLOOR_Z (-16.5..-6.5 mm -> zero 0.2 mm floor sliver!)
SMA_SLOT_W = 10.5                 # Flush 0.8 mm knock-out pocket (pop out to pass 9.17 mm SMA hex nut if needed!)
SMA_SLOT_H = 10.0
SMA_SLOT_X = 26.0
SMA_KO_SKIN_T = 0.8               # Uniform 0.8 mm (2-perimeter) outer knock-out skin (100% flush outside!)


def _veml_plane() -> Plane:
    rad = math.radians(VEML_TILT_DEG)
    return Plane(
        origin=(VEML_CX, VEML_CY, VEML_RAMP_Z),
        x_dir=(1.0, 0.0, 0.0),
        z_dir=(0.0, -math.sin(rad), math.cos(rad)),
    )


# =============================================================================
# 2. PART 1: FRONT BEZEL (SLANTED BROW, 45-DEG BEVELS, BAS-RELIEF, HOOK & NUT)
# =============================================================================
def build_front_bezel() -> Part:
    with BuildPart() as front:
        with BuildSketch(Plane.XY) as outer_sk:
            RectangleRounded(OUTER_W, OUTER_H, OUTER_R)
        extrude(amount=FRONT_Z_FACE)

        with BuildSketch(Plane.XY.offset(FRONT_Z_FACE)) as brow_sk:
            RectangleRounded(OUTER_W, OUTER_H, OUTER_R)
            RectangleRounded(
                OUTER_W - 2.0 * BROW_WALL_T,
                OUTER_H - 2.0 * BROW_WALL_T,
                max(OUTER_R - BROW_WALL_T, 2.0),
                mode=Mode.SUBTRACT,
            )
            trim_y_top = (OUTER_H / 2.0) - BROW_WRAP_H
            trim_h = trim_y_top - (-OUTER_H / 2.0 - 2.0)
            with Locations((0.0, (-OUTER_H / 2.0 - 2.0) + trim_h / 2.0)):
                Rectangle(OUTER_W + 4.0, trim_h, mode=Mode.SUBTRACT)
        extrude(amount=BROW_DEPTH)

        # Slant the left & right brow wings smoothly down to merge dead-flush into FRONT_Z_FACE at Y = +36.3 mm
        y_taper_start = (OUTER_H / 2.0) - OUTER_R   # +60.3 mm
        y_taper_end = (OUTER_H / 2.0) - BROW_WRAP_H # +36.3 mm
        with BuildSketch(Plane.YZ.offset(-(OUTER_W / 2.0 + 2.0))) as brow_taper_sk:
            Polygon(
                [
                    (y_taper_start, FRONT_Z_FACE + BROW_DEPTH),
                    (y_taper_end, FRONT_Z_FACE),
                    (y_taper_end - 2.0, FRONT_Z_FACE),
                    (y_taper_end - 2.0, FRONT_Z_FACE + BROW_DEPTH + 2.0),
                    (y_taper_start, FRONT_Z_FACE + BROW_DEPTH + 2.0),
                ],
                align=None,
            )
        extrude(amount=OUTER_W + 4.0, mode=Mode.SUBTRACT)

        with BuildSketch(Plane.XY) as pocket_sk:
            RectangleRounded(
                DISP_GLASS_W + 2.0 * DISP_FIT_CLEARANCE,
                DISP_GLASS_H + 2.0 * DISP_FIT_CLEARANCE,
                3.0,
            )
        extrude(amount=DISP_THICK, mode=Mode.SUBTRACT)

        with BuildSketch(Plane.XY.offset(DISP_THICK - 0.1)) as va_sk:
            RectangleRounded(DISP_VA_W + 1.0, DISP_VA_H + 1.0, 2.5)
        extrude(amount=BEZEL_FACE_T + 0.5, mode=Mode.SUBTRACT)

        # 45-deg FDM-friendly bevels on all front-facing bezel edges (applied BEFORE bas-relief & internal pockets!)
        def _is_true_outer_wall_face(f) -> bool:
            if abs(f.normal_at().Z) >= 0.1:
                return False
            c = f.center()
            on_flat = (abs(abs(c.X) - OUTER_W / 2.0) < 0.2) or (abs(abs(c.Y) - OUTER_H / 2.0) < 0.2)
            dx = abs(c.X) - (OUTER_W / 2.0 - OUTER_R)
            dy = abs(c.Y) - (OUTER_H / 2.0 - OUTER_R)
            on_corner = (dx > 0.0 and dy > 0.0 and abs(math.hypot(dx, dy) - OUTER_R) < 0.5)
            return on_flat or on_corner

        up_faces = [f for f in front.faces() if f.normal_at().Z > 0.2 and f.center().Z >= FRONT_Z_FACE - 0.1]
        outer_wall_faces = [f for f in front.faces() if _is_true_outer_wall_face(f)]
        up_edge_set = set(e for f in up_faces for e in f.edges())
        outer_wall_edge_set = set(e for f in outer_wall_faces for e in f.edges())
        outer_front_edges = [e for e in up_edge_set if e in outer_wall_edge_set]
        if outer_front_edges and BEZEL_OUTER_CHAMFER > 0:
            chamfer(outer_front_edges, length=BEZEL_OUTER_CHAMFER)

        va_hw = (DISP_VA_W + 1.0) / 2.0
        va_hh = (DISP_VA_H + 1.0) / 2.0
        va_front_edges = [
            e for e in front.edges()
            if abs(e.center().Z - FRONT_Z_FACE) < 0.05
            and abs(e.center().X) <= va_hw + 0.3
            and abs(e.center().Y) <= va_hh + 0.3
        ]
        if va_front_edges and BEZEL_VA_CHAMFER > 0:
            chamfer(va_front_edges, length=BEZEL_VA_CHAMFER)

        brow_up_faces = [f for f in front.faces() if f.normal_at().Z > 0.2 and f.center().Z > FRONT_Z_FACE + 0.2]
        brow_inner_wall_faces = [
            f for f in front.faces()
            if abs(f.normal_at().Z) < 0.1
            and f.center().Z > FRONT_Z_FACE + 0.2
            and not _is_true_outer_wall_face(f)
        ]
        b_up_set = set(e for f in brow_up_faces for e in f.edges())
        b_in_set = set(e for f in brow_inner_wall_faces for e in f.edges())
        brow_inner_edges = [e for e in b_up_set if e in b_in_set]
        if brow_inner_edges and BROW_INNER_CHAMFER > 0:
            chamfer(brow_inner_edges, length=BROW_INNER_CHAMFER)

        # 3x Top Hook-and-Swing Catch Pockets (54.5-deg anti-cam-out ramp + 45-deg peaked roof -> zero supports!)
        hook_y_in = DISP_GLASS_H / 2.0 + DISP_FIT_CLEARANCE - 0.2  # +59.7 mm (opens cleanly to display pocket)
        hook_y_lip = HOOK_NECK_Y + 0.3                             # +64.9 mm (3.4 mm solid catch bar to +68.3!)
        hook_y_out = HOOK_TOE_Y + 0.3                              # +66.3 mm (2.0 mm solid outer top wall to +68.3!)
        hook_z_ceil = HOOK_TOP_Z + 0.5                             # +7.5 mm
        hook_y_mid = (hook_y_in + hook_y_out) / 2.0
        hook_z_peak = hook_z_ceil + (hook_y_out - hook_y_in) / 2.0 # +10.8 mm (2.8 mm solid wall below +13.6)
        for hx in CLAMSHELL_HOOK_X:
            with BuildSketch(Plane.YZ.offset(hx - HOOK_SLOT_W / 2.0)) as hp_sk:
                Polygon(
                    [
                        (hook_y_in,  -0.5),
                        (hook_y_lip, -0.5),
                        (hook_y_lip, HOOK_NECK_Z),
                        (hook_y_out, HOOK_RAMP_Z),
                        (hook_y_out, hook_z_ceil),
                        (hook_y_mid, hook_z_peak),
                        (hook_y_in,  hook_z_ceil),
                    ],
                    align=None,
                )
            extrude(amount=HOOK_SLOT_W, mode=Mode.SUBTRACT)

        # 2x Bottom Captive M3 Hex Nut Pockets w/ 0.4 mm Sacrificial Print Bridge (clean flat roof, zero sag!)
        screw_pts = [(x, y) for x in CLAMSHELL_SCREW_X for y in CLAMSHELL_SCREW_Y]
        # Lower clearance bore: Z = -0.2 .. M3_NUT_Z_BOT + 0.2
        with BuildSketch(Plane.XY.offset(-0.2)) as m3_low_sk:
            with Locations(screw_pts):
                Circle(M3_CLEAR_R)
        extrude(amount=M3_NUT_Z_BOT + 0.4, mode=Mode.SUBTRACT)

        # Upper bolt-tip relief bore starts +0.4 mm above nut roof (2-layer sacrificial bridge prints flat!)
        tip_start_z = M3_NUT_Z_BOT + M3_HEX_THICK + PRINT_BRIDGE_T  # +6.3 mm
        with BuildSketch(Plane.XY.offset(tip_start_z)) as m3_hi_sk:
            with Locations(screw_pts):
                Circle(M3_CLEAR_R + 0.1)
        extrude(amount=M3_BOLT_TIP_Z - tip_start_z, mode=Mode.SUBTRACT)

        m3_hex_r = M3_HEX_AF / (2.0 * 0.8660254)
        glass_bot_y = -(DISP_GLASS_H / 2.0 + DISP_FIT_CLEARANCE)    # -59.9 mm
        with BuildSketch(Plane.XY.offset(M3_NUT_Z_BOT)) as m3_nut_sk:
            for (sx, sy) in screw_pts:
                with Locations((sx, sy)):
                    RegularPolygon(radius=m3_hex_r, side_count=6, rotation=30.0)
                slot_len = (glass_bot_y + 0.5) - sy
                with Locations((sx, sy + slot_len / 2.0)):
                    Rectangle(M3_HEX_AF, slot_len)
        extrude(amount=M3_HEX_THICK, mode=Mode.SUBTRACT)

        # 2x Lower Alignment Sockets w/ 0.6 mm x 45-deg self-centering entry funnel
        pin_pts = [(x, y) for x in ALIGN_PIN_X for y in ALIGN_PIN_Y]
        with BuildSketch(Plane.XY) as sock_sk:
            with Locations(pin_pts):
                Circle(ALIGN_SOCKET_R)
        extrude(amount=ALIGN_PIN_H + 0.8, mode=Mode.SUBTRACT)

        with Locations([(px, py, 0.3) for (px, py) in pin_pts]):
            Cone(bottom_radius=ALIGN_SOCKET_R + 0.6, top_radius=ALIGN_SOCKET_R, height=0.6, mode=Mode.SUBTRACT)

        # Forward-facing raised bas-relief text centered in flat bottom bezel landing (Z = +13.6 -> +14.2 mm)
        if BEZEL_TEXT:
            with BuildSketch(Plane.XY.offset(FRONT_Z_FACE)) as txt_sk:
                with Locations((0.0, BEZEL_TEXT_Y)):
                    Text(
                        BEZEL_TEXT,
                        font_size=BEZEL_TEXT_SIZE,
                        font=BEZEL_TEXT_FONT,
                        font_style=FontStyle.BOLD,
                        align=(Align.CENTER, Align.CENTER),
                    )
            extrude(amount=BEZEL_TEXT_DEPTH)

    p = front.part
    p.label = "Front_Bezel"
    p.color = Color(0.32, 0.35, 0.39)
    return p


# =============================================================================
# 3. PART 2: ULTRA-SLIM REAR ELECTRONICS HOUSING (20.0 mm DEEP, <=38.8 DEG!)
# =============================================================================
def build_rear_housing() -> Part:
    with BuildPart() as rear:
        # Outer slim rim: Z = 0 down to -REAR_FLANGE_D (-5.0 mm)
        with BuildSketch(Plane.XY) as rim_sk:
            RectangleRounded(OUTER_W, OUTER_H, OUTER_R)
        extrude(amount=-REAR_FLANGE_D)

        # Single smooth support-free loft straight from -5.0 mm to flat rear face -20.0 mm (<=38.8 deg everywhere!)
        step_w = REAR_BAY_W + 2.0 * REAR_BAY_WALL    # 190.0 mm
        step_h = REAR_BAY_H + 2.0 * REAR_BAY_WALL    # 120.0 mm
        with BuildSketch(Plane.XY.offset(-REAR_FLANGE_D)) as loft_top:
            RectangleRounded(OUTER_W, OUTER_H, OUTER_R)
        with BuildSketch(Plane.XY.offset(REAR_OUTER_Z)) as loft_bot:
            RectangleRounded(step_w, step_h, 4.0)
        loft()

        # 2x Lower Integral Alignment Dowel Pins (R=1.70 mm w/ 1.0 mm x 45-deg self-centering cone tip!)
        pin_pts = [(x, y) for x in ALIGN_PIN_X for y in ALIGN_PIN_Y]
        with BuildSketch(Plane.XY) as pin_sk:
            with Locations(pin_pts):
                Circle(ALIGN_PIN_R)
        extrude(amount=ALIGN_PIN_H - 1.0)
        with Locations([(px, py, ALIGN_PIN_H - 0.5) for (px, py) in pin_pts]):
            Cone(bottom_radius=ALIGN_PIN_R, top_radius=ALIGN_PIN_R - 0.9, height=1.0)

        # 3x Top Rigid Hook-and-Swing L-Hooks (2.8 mm neck + 1.0 mm inner root gusset + 54.5-deg catch!)
        for hx in CLAMSHELL_HOOK_X:
            with BuildSketch(Plane.YZ.offset(hx - HOOK_W / 2.0)) as hk_sk:
                Polygon(
                    [
                        (HOOK_Y_INNER - HOOK_GUSSET, -0.5),
                        (HOOK_NECK_Y,                -0.5),
                        (HOOK_NECK_Y,                HOOK_NECK_Z),
                        (HOOK_TOE_Y,                 HOOK_RAMP_Z),
                        (HOOK_TOE_Y,                 HOOK_TOP_Z - 0.8),
                        (HOOK_TOE_Y - 0.8,           HOOK_TOP_Z),
                        (HOOK_Y_INNER,               HOOK_TOP_Z),
                        (HOOK_Y_INNER,               HOOK_GUSSET),
                        (HOOK_Y_INNER - HOOK_GUSSET, 0.0),
                    ],
                    align=None,
                )
            extrude(amount=HOOK_W)

        # Hollow out upper display-clearance recess (Z = 0 down to -REAR_FLANGE_D)
        with BuildSketch(Plane.XY.offset(0.1)) as cavity_upper_sk:
            RectangleRounded(DISP_GLASS_W - 4.8, DISP_GLASS_H - 4.8, 4.0)
        extrude(amount=-(REAR_FLANGE_D + 0.1), mode=Mode.SUBTRACT)

        # Hollow out rear electronics bay (Z = -REAR_FLANGE_D down to INNER_FLOOR_Z = -16.5 mm)
        with BuildSketch(Plane.XY.offset(-REAR_FLANGE_D + 0.2)) as cavity_deep_sk:
            RectangleRounded(REAR_BAY_W, REAR_BAY_H, 4.0)
        extrude(amount=INNER_FLOOR_Z - (-REAR_FLANGE_D + 0.2), mode=Mode.SUBTRACT)

        # Thin 2.0 mm RF window directly behind GPS-14987 patch pocket
        rf_recess = REAR_WALL_T - PATCH_RF_WALL_T  # 1.5 mm
        with BuildSketch(Plane.XY.offset(INNER_FLOOR_Z + 0.1)) as rf_win_sk:
            with Locations((PATCH_CX, PATCH_CY)):
                RectangleRounded(PATCH_W + PATCH_CLEAR, PATCH_H + PATCH_CLEAR, 2.0)
        extrude(amount=-(rf_recess + 0.1), mode=Mode.SUBTRACT)

        # A. 4x AMPS Mount Bosses (30.0 x 38.0 mm) w/ captive M4 hex nut pockets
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

        with BuildSketch(Plane.XY.offset(REAR_OUTER_Z - 0.2)) as amps_hole_sk:
            with Locations(amps_pts):
                Circle(M4_CLEAR_R)
        extrude(amount=REAR_WALL_T + AMPS_BOSS_H + 0.5, mode=Mode.SUBTRACT)

        with BuildSketch(Plane.XY.offset(INNER_FLOOR_Z + AMPS_BOSS_H + 0.1)) as amps_hex_sk:
            with Locations(amps_pts):
                RegularPolygon(radius=M4_HEX_AF / (2.0 * 0.8660254), side_count=6)
        extrude(amount=-(M4_HEX_DEPTH + 0.1), mode=Mode.SUBTRACT)

        # B. Waveshare ESP32-P4-WIFI6-DB-M Cradle (2.6 mm standoff clears underside pin tails!)
        p4_wall = 2.2
        p4_fit = 0.35
        with BuildSketch(Plane.XY.offset(INNER_FLOOR_Z)) as p4_base_sk:
            with Locations((P4_CX, P4_CY - 6.0)):
                Rectangle(P4_W + 2 * (p4_fit + p4_wall), P4_H - 12.0 + 2 * p4_fit)
                Rectangle(P4_W - 3.6, P4_H - 16.0, mode=Mode.SUBTRACT)
        extrude(amount=P4_STANDOFF_H)

        with BuildSketch(Plane.XY.offset(INNER_FLOOR_Z + P4_STANDOFF_H)) as p4_wall_sk:
            with Locations((P4_CX, P4_CY - 6.0)):
                Rectangle(P4_W + 2 * (p4_fit + p4_wall), P4_H - 12.0 + 2 * p4_fit)
                Rectangle(P4_W + 2 * p4_fit, P4_H - 12.0 + 2 * p4_fit + 4.0, mode=Mode.SUBTRACT)
                with Locations(((P4_W / 2.0 + p4_fit + p4_wall / 2.0), -2.0)):
                    Rectangle(p4_wall + 2.0, 42.0, mode=Mode.SUBTRACT)
        extrude(amount=4.0)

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
                Circle(M3_SELF_TAP_R)
        extrude(amount=-4.2, mode=Mode.SUBTRACT)

        # C. Adafruit BNO085 Standoffs (4x M2.5, shifted to X=-46.0 mm -> 16.6 mm Qwiic gap!)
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
                Circle(1.1)
        extrude(amount=-4.4, mode=Mode.SUBTRACT)

        # D. SparkFun NEO-M9N SMA Standoffs (4x M3, shifted to X=+66.0 mm -> 38+ mm open SMA corridor!)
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
                Circle(M3_SELF_TAP_R)
        extrude(amount=-4.4, mode=Mode.SUBTRACT)

        # E. SparkFun GPS-14987 Internal Patch Pocket + 2x M3 Retention Bosses (clean 3.1 mm right wall gap!)
        patch_wall = 2.4
        patch_wall_h = PATCH_D - rf_recess + 0.5  # 8.0 mm above floor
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
                with Locations((-(PATCH_W + PATCH_CLEAR + patch_wall) / 2.0, 10.0)):
                    Rectangle(patch_wall + 2.0, 12.0, mode=Mode.SUBTRACT)
        extrude(amount=patch_wall_h)

        patch_clamp_pts = [
            (PATCH_CX - PATCH_W / 2.0 - 5.2, PATCH_CY),
            (PATCH_CX + PATCH_W / 2.0 + 5.2, PATCH_CY),
        ]
        with BuildSketch(Plane.XY.offset(INNER_FLOOR_Z)) as pcl_sk:
            with Locations(patch_clamp_pts):
                Circle(3.2)
        extrude(amount=patch_wall_h)
        with BuildSketch(Plane.XY.offset(INNER_FLOOR_Z + patch_wall_h + 0.1)) as pclh_sk:
            with Locations(patch_clamp_pts):
                Circle(M3_SELF_TAP_R)
        extrude(amount=-5.5, mode=Mode.SUBTRACT)

        # E2. 2x Floor Zip-Tie Retainer Anchors for 1 m RG-174 Coax Coil (flat on floor, clear of all boards!)
        for (tx, ty) in [(-26.0, -30.0), (16.0, -34.0)]:
            with BuildSketch(Plane.XY.offset(INNER_FLOOR_Z)) as tie_sk:
                with Locations((tx, ty)):
                    Rectangle(10.0, 4.0)
            extrude(amount=4.2)
            with BuildSketch(Plane.XZ.offset(-ty + 2.5)) as tie_hole_sk:
                with Locations((tx, INNER_FLOOR_Z + 1.8)):
                    Rectangle(4.8, 2.2)
            extrude(amount=5.0, mode=Mode.SUBTRACT)

        # F. SparkFun VEML7700 18-deg Upward-Forward Skyward Ramp + 4x Normal Standoffs + Flared Optical Port
        tan_t = math.tan(math.radians(VEML_TILT_DEG))
        y_bot = VEML_CY - (VEML_RAMP_Z - INNER_FLOOR_Z) / tan_t  # ~+29.2 mm (clears NEO-M9N SMA at Y=+24.5!)
        y_top = REAR_BAY_H / 2.0 + 0.5                           # +56.0 mm
        z_top = VEML_RAMP_Z + (y_top - VEML_CY) * tan_t          # ~-7.79 mm
        ramp_w = VEML_W + 2.0                                    # 27.4 mm wide (X in [-17.7, +9.7])

        with BuildSketch(Plane.YZ.offset(VEML_CX - ramp_w / 2.0)) as ramp_sk:
            Polygon([(y_bot, INNER_FLOOR_Z), (y_top, INNER_FLOOR_Z), (y_top, z_top)], align=None)
        extrude(amount=ramp_w)

        vp = _veml_plane()
        veml_pts = [
            (-VEML_HOLE_DX / 2.0, -VEML_HOLE_DY / 2.0),
            ( VEML_HOLE_DX / 2.0, -VEML_HOLE_DY / 2.0),
            (-VEML_HOLE_DX / 2.0,  VEML_HOLE_DY / 2.0),
            ( VEML_HOLE_DX / 2.0,  VEML_HOLE_DY / 2.0),
        ]
        with BuildSketch(vp.offset(-1.0)) as vs_sk:
            with Locations(veml_pts):
                Circle(2.6)
        extrude(amount=VEML_STANDOFF_H + 1.0)
        with BuildSketch(vp.offset(VEML_STANDOFF_H + 0.1)) as vsh_sk:
            with Locations(veml_pts):
                Circle(M3_SELF_TAP_R)
        extrude(amount=-4.2, mode=Mode.SUBTRACT)

        # Ø7.0 mm optical tunnel normal to VEML7700 IC + external 45-deg rear flare (Ø7.0 -> Ø12.0 mm -> ~72 deg FOV!)
        with BuildSketch(vp.offset(1.0)) as lux_win_sk:
            Circle(VEML_APERTURE_R)
        extrude(amount=-18.0, mode=Mode.SUBTRACT)

        # Compute exact rear-face optical axis exit point & add 45-deg external countersink cone
        z_dir = vp.z_dir
        t_exit = (vp.origin.Z - REAR_OUTER_Z) / z_dir.Z
        exit_pt = vp.origin - z_dir * t_exit
        flare_h = 2.5
        with Locations((exit_pt.X, exit_pt.Y, REAR_OUTER_Z + flare_h / 2.0 - 0.1)):
            Cone(
                bottom_radius=VEML_APERTURE_R + flare_h,
                top_radius=VEML_APERTURE_R,
                height=flare_h + 0.2,
                mode=Mode.SUBTRACT,
            )

        # --- CABLE EXIT CUTOUTS (Bottom -Y Wall, flush w/ INNER_FLOOR_Z -> zero floor sliver!) ---
        usbc_cz = INNER_FLOOR_Z + USBC_SLOT_Z_H / 2.0  # -11.5 mm (Z in [-16.5, -6.5])
        with BuildSketch(Plane.XZ.offset(REAR_BAY_H / 2.0 - 2.0)) as usbc_thru_sk:
            with Locations((P4_CX, usbc_cz)):
                RectangleRounded(USBC_SLOT_W, USBC_SLOT_Z_H, 2.5)
        extrude(amount=20.0, mode=Mode.SUBTRACT)

        with BuildSketch(Plane.XZ.offset(REAR_BAY_H / 2.0 + 2.0)) as usbc_rec_sk:
            with Locations((P4_CX, usbc_cz)):
                RectangleRounded(USBC_RECESS_W, USBC_SLOT_Z_H + 1.2, 3.0)
        extrude(amount=16.0, mode=Mode.SUBTRACT)

        # Fallback SMA exit: flush-outside 0.8 mm knock-out pocket recessed from inside (10.5 x 10.0 mm)
        # Outside bevel stays 100% smooth & sealed; pop out from inside w/ knife only if heated windshield needs external routing!
        ko_y_in = -(REAR_BAY_H / 2.0 - 1.0)
        ko_z_bot = INNER_FLOOR_Z + 0.5
        ko_z_top = ko_z_bot + SMA_SLOT_H
        loft_dy = (OUTER_H - (REAR_BAY_H + 2.0 * REAR_BAY_WALL)) / 2.0   # 8.3 mm
        step_hy = (REAR_BAY_H + 2.0 * REAR_BAY_WALL) / 2.0               # 60.0 mm
        ko_wall_y_off = SMA_KO_SKIN_T / math.cos(math.atan(loft_dy / REAR_LOFT_DZ))
        y_ko_bot = -step_hy - loft_dy * (ko_z_bot - REAR_OUTER_Z) / REAR_LOFT_DZ + ko_wall_y_off
        y_ko_top = -step_hy - loft_dy * (ko_z_top - REAR_OUTER_Z) / REAR_LOFT_DZ + ko_wall_y_off
        with BuildSketch(Plane.YZ.offset(SMA_SLOT_X - SMA_SLOT_W / 2.0)) as sma_ko_sk:
            Polygon(
                [
                    (ko_y_in,  ko_z_bot),
                    (y_ko_bot, ko_z_bot),
                    (y_ko_top, ko_z_top),
                    (ko_y_in,  ko_z_top),
                ],
                align=None,
            )
        extrude(amount=SMA_SLOT_W, mode=Mode.SUBTRACT)

        # Passive convection ventilation slots along bottom rear wall (3 slots)
        with BuildSketch(Plane.XY.offset(REAR_OUTER_Z - 0.5)) as vent_sk:
            for vx in (-16.0, 0.0, 16.0):
                with Locations((vx, -44.0)):
                    SlotOverall(12.0, 2.6)
        extrude(amount=REAR_WALL_T + 1.0, mode=Mode.SUBTRACT)

        # 2x Bottom Clamshell M3 clearance holes + FLAT rear SHCS bearing seats w/ 0.4 mm sacrificial bridge!
        screw_pts = [(x, y) for x in CLAMSHELL_SCREW_X for y in CLAMSHELL_SCREW_Y]
        cbore_seat_z = -M3_FLANGE_UNDER_HEAD  # -4.4 mm (flat SHCS head seat!)
        # M3 clearance bore stops 0.4 mm above flat counterbore seat (2-layer sacrificial print bridge!)
        with BuildSketch(Plane.XY.offset(0.5)) as scr_thru_sk:
            with Locations(screw_pts):
                Circle(M3_CLEAR_R)
        extrude(amount=(cbore_seat_z + PRINT_BRIDGE_T) - 0.5, mode=Mode.SUBTRACT)

        cbore_start_z = REAR_OUTER_Z - 1.0    # -21.0 mm (breaks cleanly out the 29.0-deg rear bevel!)
        with BuildSketch(Plane.XY.offset(cbore_start_z)) as scr_cb_sk:
            with Locations(screw_pts):
                Circle(M3_CBORE_R)
        extrude(amount=cbore_seat_z - cbore_start_z, mode=Mode.SUBTRACT)

    p = rear.part
    p.label = "Rear_Housing"
    p.color = Color(0.50, 0.54, 0.58)
    return p


# =============================================================================
# 4. REFERENCE HARDWARE SOLIDS (REV C ULTRA-SLIM ENVELOPE)
# =============================================================================
def build_reference_hardware() -> list[Part]:
    hw = []

    # 1. Waveshare 8-DSI-TOUCH-A Display Module
    with BuildPart() as disp:
        with BuildSketch(Plane.XY) as d_sk:
            RectangleRounded(DISP_GLASS_W, DISP_GLASS_H, 2.5)
        extrude(amount=DISP_THICK)
    d = disp.part
    d.label = "Ref_Waveshare_8_DSI_TOUCH_A"
    d.color = Color(0.10, 0.14, 0.18)
    hw.append(d)

    # 2. Waveshare ESP32-P4-WIFI6-DB-M PCB + Low-Profile 9.5 mm Header/Side-Exit 6-Pin Envelope
    with BuildPart() as p4:
        with BuildSketch(Plane.XY.offset(INNER_FLOOR_Z + P4_STANDOFF_H)) as p4_sk:
            with Locations((P4_CX, P4_CY)):
                Rectangle(P4_W, P4_H)
        extrude(amount=P4_T)
        with BuildSketch(Plane.XY.offset(INNER_FLOOR_Z + P4_STANDOFF_H + P4_T)) as hdr_sk:
            for hx in (-7.62, 7.62):
                with Locations((P4_CX + hx, P4_CY - 4.0)):
                    Rectangle(2.6, 51.0)
        extrude(amount=9.5)  # 8.5 mm male pins + low-profile side-exit 6-pin wiring (2.8 mm clear of display!)
    p4_part = p4.part
    p4_part.label = "Ref_ESP32_P4_WIFI6_DB_M"
    p4_part.color = Color(0.12, 0.45, 0.85)
    hw.append(p4_part)

    # 3. Adafruit BNO085 IMU (X=-46.0 mm -> 16.6 mm Qwiic gap to VEML7700!)
    with BuildPart() as bno:
        with BuildSketch(Plane.XY.offset(INNER_FLOOR_Z + BNO_STANDOFF_H)) as bno_sk:
            with Locations((BNO_CX, BNO_CY)):
                RectangleRounded(BNO_W, BNO_H, 2.0)
        extrude(amount=BNO_T + 2.5)
    bno_part = bno.part
    bno_part.label = "Ref_Adafruit_BNO085_4754"
    bno_part.color = Color(0.18, 0.20, 0.24)
    hw.append(bno_part)

    # 4. SparkFun VEML7700 on 18-deg Skyward Ramp (face-down IC + 3.2 mm Qwiic plugs on -Z face)
    vp = _veml_plane()
    with BuildPart() as veml:
        with BuildSketch(vp.offset(VEML_STANDOFF_H)) as v_sk:
            RectangleRounded(VEML_W, VEML_H, 1.5)
        extrude(amount=VEML_T)
        with BuildSketch(vp.offset(VEML_STANDOFF_H)) as q_sk:
            for qx in (-VEML_W / 2.0 + 2.6, VEML_W / 2.0 - 2.6):
                with Locations((qx, 0.0)):
                    Rectangle(4.6, 6.2)
        extrude(amount=-3.2)
    veml_part = veml.part
    veml_part.label = "Ref_SparkFun_VEML7700"
    veml_part.color = Color(0.85, 0.16, 0.18)
    hw.append(veml_part)

    # 5. SparkFun NEO-M9N SMA GPS Board (rotated 90 deg, SMA pointing -X at Y=+24.5 mm below VEML ramp!)
    with BuildPart() as gps:
        with BuildSketch(Plane.XY.offset(INNER_FLOOR_Z + GPS_STANDOFF_H)) as gps_sk:
            with Locations((GPS_CX, GPS_CY)):
                RectangleRounded(GPS_W, GPS_H, 1.5)
        extrude(amount=GPS_T + 3.5)
        with BuildSketch(Plane.YZ.offset(GPS_CX - GPS_W / 2.0 + 0.5)) as sma_sk:
            with Locations((GPS_SMA_Y, INNER_FLOOR_Z + GPS_STANDOFF_H + GPS_T + 1.8)):
                Circle(3.2)
        extrude(amount=-10.0)
    gps_part = gps.part
    gps_part.label = "Ref_SparkFun_NEO_M9N_SMA"
    gps_part.color = Color(0.85, 0.16, 0.18)
    hw.append(gps_part)

    # 6. SparkFun GPS-14987 Active Ceramic Patch (45 x 45 x 9 mm, seated in 1.5 mm RF recess)
    with BuildPart() as patch:
        with BuildSketch(Plane.XY.offset(INNER_FLOOR_Z - (REAR_WALL_T - PATCH_RF_WALL_T))) as patch_sk:
            with Locations((PATCH_CX, PATCH_CY)):
                RectangleRounded(PATCH_W, PATCH_H, 1.5)
        extrude(amount=PATCH_D)
    patch_part = patch.part
    patch_part.label = "Ref_SparkFun_GPS_14987_Patch"
    patch_part.color = Color(0.88, 0.78, 0.56)
    hw.append(patch_part)

    return hw


def build_assembly(include_reference_hardware: bool = True) -> Compound:
    parts = [build_front_bezel(), build_rear_housing()]
    if include_reference_hardware:
        parts.extend(build_reference_hardware())
    return Compound(label="Defender_L663_Enclosure_RevC_UltraSlim", children=parts)


result = build_assembly(include_reference_hardware=True)
