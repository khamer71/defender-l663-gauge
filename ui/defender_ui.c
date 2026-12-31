#include "defender_ui.h"
#include "defender_ui_test.h"
#include "defender_logic.h"
#include "defender_topdown_img.h"

#include "lvgl.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

/* =========================================================================
 * L663 OEM Color System (Section 3.1 of UI_SPEC.md)
 * Single built-in L663 OEM Day palette + Night Trail override
 * ========================================================================= */
typedef struct {
    lv_color_t bg;
    lv_color_t surface;
    lv_color_t surface2;
    lv_color_t border;
    lv_color_t text;
    lv_color_t muted;
    lv_color_t cold;
    lv_color_t dial_rim;
    lv_color_t dial_face_hi;
    lv_color_t dial_face_lo;
    lv_color_t accent;
    lv_color_t accent_dim;
    lv_color_t amber;
    lv_color_t amber_bg;
    lv_color_t red;
    lv_color_t red_bg;
    lv_color_t sky;
    lv_color_t ground;
    lv_color_t horizon_line;
} defender_palette_t;

static defender_palette_t get_palette(bool is_night) {
    defender_palette_t p;
    if (is_night) {
        p.bg           = lv_color_hex(0x070302);
        p.surface      = lv_color_hex(0x110805);
        p.surface2     = lv_color_hex(0x1a0c07);
        p.border       = lv_color_hex(0x3a1c12);
        p.text         = lv_color_hex(0xff9c59);
        p.muted        = lv_color_hex(0xa65d35);
        p.cold         = lv_color_hex(0xc27848);
        p.dial_rim     = lv_color_hex(0x6c3a20);
        p.dial_face_hi = lv_color_hex(0x200f08);
        p.dial_face_lo = lv_color_hex(0x0a0402);
        p.accent       = lv_color_hex(0xd97838);
        p.accent_dim   = lv_color_hex(0x2a160c);
        p.amber        = lv_color_hex(0xffd000);
        p.amber_bg     = lv_color_hex(0x332406);
        p.red          = lv_color_hex(0xff2a55);
        p.red_bg       = lv_color_hex(0x3d0d16);
        p.sky          = lv_color_hex(0x1a0b07);
        p.ground       = lv_color_hex(0x29120a);
        p.horizon_line = lv_color_hex(0xff9c59);
        return p;
    }
    /* Authentic Land Rover Defender L663 OEM Interactive Driver Display palette */
    p.bg           = lv_color_hex(0x06080a);
    p.surface      = lv_color_hex(0x0d1014);
    p.surface2     = lv_color_hex(0x14191f);
    p.border       = lv_color_hex(0x232a33);
    p.text         = lv_color_hex(0xf0f3f6);
    p.muted        = lv_color_hex(0x8b95a1);
    p.cold         = lv_color_hex(0x38b6d9);
    p.dial_rim     = lv_color_hex(0x6a737e);
    p.dial_face_hi = lv_color_hex(0x2c323a);
    p.dial_face_lo = lv_color_hex(0x0d1014);
    p.accent       = lv_color_hex(0x62d84e);
    p.accent_dim   = lv_color_hex(0x142614);
    p.amber        = lv_color_hex(0xf5a623);
    p.amber_bg     = lv_color_hex(0x2a1f0b);
    p.red          = lv_color_hex(0xe5222d);
    p.red_bg       = lv_color_hex(0x321015);
    p.sky          = lv_color_hex(0x16212c);
    p.ground       = lv_color_hex(0x241e17);
    p.horizon_line = lv_color_hex(0xe8edf2);
    return p;
}

/* =========================================================================
 * UI Internal State
 * ========================================================================= */
typedef struct {
    bool initialized;
    defender_ui_callbacks_t cb;

    defender_thresholds_t saved_thresholds;
    defender_thresholds_t thresholds;
    defender_display_prefs_t prefs;      /* persisted display prefs */
    bool auto_dim_session;               /* may be overridden OFF in dark without mutating prefs */
    bool night_manual;
    bool is_night;
    uint8_t last_backlight_pct;

    defender_layout_config_t saved_layout;
    defender_layout_config_t layout;

    defender_telemetry_t telem;
    bool ota_enabled;
    bool dtc_disconnected_msg;

    int active_page;                     /* 0=ON ROAD, 1=OFF ROAD, 2=CHASSIS, 3=DIAGNOSTICS */
    int picker_slot;
    bool picker_open;
    bool ota_modal_open;
    bool cal_modal_open;
    bool level_modal_open;
    float level_target_pitch;
    float level_target_roll;
    bool layout_saved_flash;
    bool thresh_saved_flash;
    bool zero_flash;
    bool ble_repair_flash;
    bool theme_applied;
    bool last_applied_night;

    lv_timer_t *layout_flash_timer;
    lv_timer_t *thresh_flash_timer;
    lv_timer_t *zero_flash_timer;
    lv_timer_t *ble_repair_flash_timer;

    /* Swipe tracking */
    bool swipe_tracking;
    bool swipe_consumed;
    lv_point_t swipe_start;

    /* Root & Topbar widgets */
    lv_obj_t *root;
    lv_obj_t *topbar;
    lv_obj_t *brand_label;
    lv_obj_t *brand_pill;
    lv_obj_t *brand_pill_lbl;
    lv_obj_t *nav_box;
    lv_obj_t *nav_tabs[4];
    lv_obj_t *nav_tab_lbls[4];
    lv_obj_t *clock_box;
    lv_obj_t *clock_lbl;
    lv_obj_t *obd_box;
    lv_obj_t *obd_dot;
    lv_obj_t *obd_lbl;
    lv_obj_t *night_btn;
    lv_obj_t *night_lbl;
    lv_obj_t *save_layout_group;
    lv_obj_t *save_layout_btn;
    lv_obj_t *save_layout_lbl;
    lv_obj_t *revert_layout_btn;
    lv_obj_t *revert_layout_lbl;

    /* Pages */
    lv_obj_t *pages[4];

    /* Page 0: On Road */
    lv_obj_t *gauge_tiles[DEFENDER_ONROAD_SLOT_COUNT];
    lv_obj_t *gauge_titles[DEFENDER_ONROAD_SLOT_COUNT];
    lv_obj_t *gauge_dials[DEFENDER_ONROAD_SLOT_COUNT];
    lv_obj_t *gauge_footers[DEFENDER_ONROAD_SLOT_COUNT];
    lv_obj_t *gauge_badges[DEFENDER_ONROAD_SLOT_COUNT];
    lv_obj_t *gauge_badge_lbls[DEFENDER_ONROAD_SLOT_COUNT];
    lv_obj_t *gauge_srcs[DEFENDER_ONROAD_SLOT_COUNT];
    lv_obj_t *gauge_src_lbls[DEFENDER_ONROAD_SLOT_COUNT];
    lv_obj_t *gauge_dirty_dots[DEFENDER_ONROAD_SLOT_COUNT];

    /* Page 1: Off Road */
    lv_obj_t *horizon_panel;
    lv_obj_t *horizon_outer;
    lv_obj_t *horizon_clip;
    lv_obj_t *pitch_box;
    lv_obj_t *pitch_hdr_lbl;
    lv_obj_t *pitch_dir_lbl;
    lv_obj_t *pitch_val_lbl;
    lv_obj_t *roll_box;
    lv_obj_t *roll_hdr_lbl;
    lv_obj_t *roll_dir_lbl;
    lv_obj_t *roll_val_lbl;
    lv_obj_t *zero_btn;
    lv_obj_t *zero_btn_lbl;

    lv_obj_t *compass_card;
    lv_obj_t *compass_row;
    lv_obj_t *compass_title_lbl;
    lv_obj_t *compass_val_lbl;
    lv_obj_t *compass_tape;
    lv_obj_t *gps_hdg_row;
    lv_obj_t *gps_hdg_title_lbl;
    lv_obj_t *gps_hdg_sub_lbl;
    lv_obj_t *gps_hdg_val_lbl;
    lv_obj_t *elev_row;
    lv_obj_t *elev_title_lbl;
    lv_obj_t *elev_val_lbl;

    lv_obj_t *stress_card;
    lv_obj_t *stress_title_lbl;
    lv_obj_t *stress_tiles[4];
    lv_obj_t *stress_name_lbls[4];
    lv_obj_t *stress_val_lbls[4];

    lv_obj_t *gps_footer;
    lv_obj_t *gps_fix_dot;
    lv_obj_t *gps_fix_lbl;
    lv_obj_t *gps_coords_lbl;
    lv_obj_t *gps_speed_lbl;

    /* Page 2: Chassis (TPMS, Air Suspension, Terrain, Drivetrain, 48V Health) */
    uint8_t *topdown_buf;
    lv_image_dsc_t topdown_dsc;
    lv_obj_t *chassis_veh_card;
    lv_obj_t *chassis_veh_hdr;
    lv_obj_t *chassis_veh_sub;
    lv_obj_t *chassis_diagram;
    lv_obj_t *chassis_veh_img;
    lv_obj_t *chassis_corner_cards[4];
    lv_obj_t *chassis_corner_titles[4];
    lv_obj_t *chassis_wheel_spd_lbls[4];
    lv_obj_t *chassis_tire_psi_lbls[4];
    lv_obj_t *chassis_tire_dividers[4];
    lv_obj_t *chassis_tire_tmp_keys[4];
    lv_obj_t *chassis_tire_tmp_lbls[4];
    lv_obj_t *chassis_air_keys[4];
    lv_obj_t *chassis_air_lbls[4];

    lv_obj_t *chassis_susp_card;
    lv_obj_t *chassis_susp_hdr;
    lv_obj_t *chassis_height_box;
    lv_obj_t *chassis_height_key;
    lv_obj_t *chassis_height_val;
    lv_obj_t *chassis_height_bars[3];
    lv_obj_t *chassis_terrain_box;
    lv_obj_t *chassis_terrain_key;
    lv_obj_t *chassis_terrain_val;

    lv_obj_t *chassis_drive_card;
    lv_obj_t *chassis_drive_hdr;
    lv_obj_t *chassis_gear_box;
    lv_obj_t *chassis_gear_key;
    lv_obj_t *chassis_gear_val;
    lv_obj_t *chassis_tcase_box;
    lv_obj_t *chassis_tcase_key;
    lv_obj_t *chassis_tcase_val;
    lv_obj_t *chassis_torque_box;
    lv_obj_t *chassis_torque_key;
    lv_obj_t *chassis_torque_val;

    lv_obj_t *chassis_mhev_card;
    lv_obj_t *chassis_mhev_hdr;
    lv_obj_t *chassis_mhev_badge;
    lv_obj_t *chassis_mhev_badge_lbl;
    lv_obj_t *chassis_mhev_boxes[4];
    lv_obj_t *chassis_mhev_keys[4];
    lv_obj_t *chassis_mhev_vals[4];
    lv_obj_t *chassis_mhev_cell_sub;

    /* Page 3: Diagnostics */
    lv_obj_t *diag_cards[3];
    lv_obj_t *diag_hdrs[3];
    lv_obj_t *dtc_list_box;
    lv_obj_t *dtc_status_lbl;
    lv_obj_t *dtc_scan_btn;
    lv_obj_t *dtc_clear_btn;

    lv_obj_t *thresh_rows[THRESH_COUNT];
    lv_obj_t *thresh_name_lbls[THRESH_COUNT];
    lv_obj_t *thresh_minus_btns[THRESH_COUNT];
    lv_obj_t *thresh_val_lbls[THRESH_COUNT];
    lv_obj_t *thresh_plus_btns[THRESH_COUNT];
    lv_obj_t *thresh_save_btn;
    lv_obj_t *thresh_save_lbl;
    lv_obj_t *thresh_revert_btn;
    lv_obj_t *thresh_factory_btn;

    lv_obj_t *sys_rows[7];
    lv_obj_t *sys_key_lbls[7];
    lv_obj_t *sys_val_lbls[7];
    lv_obj_t *btn_autodim;
    lv_obj_t *btn_autodim_dot;
    lv_obj_t *btn_autodim_lbl;
    lv_obj_t *btn_clock24;
    lv_obj_t *btn_clock24_dot;
    lv_obj_t *btn_clock24_lbl;
    lv_obj_t *btn_compcal;
    lv_obj_t *btn_compcal_dot;
    lv_obj_t *btn_compcal_lbl;
    lv_obj_t *btn_ota;
    lv_obj_t *btn_ota_dot;
    lv_obj_t *btn_ota_lbl;
    lv_obj_t *btn_repair_ble;
    lv_obj_t *btn_repair_ble_lbl;

    /* Modals */
    lv_obj_t *picker_backdrop;
    lv_obj_t *picker_card;
    lv_obj_t *picker_heading;
    lv_obj_t *picker_factory_btn;
    lv_obj_t *picker_close_btn;
    lv_obj_t *picker_items[METRIC_COUNT];
    lv_obj_t *picker_item_names[METRIC_COUNT];
    lv_obj_t *picker_item_subs[METRIC_COUNT];

    lv_obj_t *ota_backdrop;
    lv_obj_t *ota_card;
    lv_obj_t *ota_title_lbl;
    lv_obj_t *ota_warn_box;
    lv_obj_t *ota_warn_lbl;
    lv_obj_t *ota_addr_box;
    lv_obj_t *ota_addr_lbl;
    lv_obj_t *ota_dismiss_btn;
    lv_obj_t *ota_off_btn;

    lv_obj_t *cal_backdrop;
    lv_obj_t *cal_card;
    lv_obj_t *cal_title_lbl;
    lv_obj_t *cal_body_box;
    lv_obj_t *cal_guide_lbl;
    lv_obj_t *cal_quality_lbl;
    lv_obj_t *cal_save_btn;
    lv_obj_t *cal_cancel_btn;

    lv_obj_t *level_backdrop;
    lv_obj_t *level_card;
    lv_obj_t *level_title_lbl;
    lv_obj_t *level_desc_lbl;
    lv_obj_t *level_rows[2];
    lv_obj_t *level_key_lbls[2];
    lv_obj_t *level_minus_btns[2];
    lv_obj_t *level_val_lbls[2];
    lv_obj_t *level_plus_btns[2];
    lv_obj_t *level_sensor_lbl;
    lv_obj_t *level_apply_btn;
    lv_obj_t *level_clear_btn;
    lv_obj_t *level_cancel_btn;
} ui_ctx_t;

static ui_ctx_t g_ui;

static const defender_metric_id_t kStressMetrics[4] = {
    METRIC_COOLANT_F, METRIC_TRANS_TEMP_F, METRIC_OIL_TEMP_F, METRIC_BATT_12V
};

/* Forward declarations */
static void refresh_all(void);
static void refresh_topbar(void);
static void refresh_onroad(void);
static void refresh_offroad(void);
static void refresh_chassis(void);
static void refresh_diagnostics(void);
static void show_page(int idx);
static void apply_theme_styles(void);

/* =========================================================================
 * Vector Drawing Helpers (LVGL v9 native draw descriptors)
 * ========================================================================= */
static void polar_xy(float cx, float cy, float r, float deg_from_12, float *ox, float *oy) {
    float rad = (deg_from_12 - 90.0f) * (float)(M_PI / 180.0);
    *ox = cx + r * cosf(rad);
    *oy = cy + r * sinf(rad);
}

static float to_lv_angle(float deg_from_12) {
    if (!isfinite(deg_from_12)) return 0.0f;
    float a = fmodf(deg_from_12 + 270.0f, 360.0f);
    if (a < 0.0f) a += 360.0f;
    /* Round to nearest degree before LVGL's (int32_t) cast in lv_draw_sw_arc so
       values like 206.99999f (12.2V) never truncate down to 206 deg. */
    a = roundf(a);
    if (a >= 360.0f) a -= 360.0f;
    return a;
}

static float snap_angle_12(float deg_from_12) {
    return isfinite(deg_from_12) ? roundf(deg_from_12) : 0.0f;
}

static void draw_arc_segment(lv_layer_t *layer, int32_t cx, int32_t cy, uint16_t radius,
                             float start_12, float end_12, lv_color_t color,
                             int32_t width, lv_opa_t opa) {
    if (end_12 <= start_12 + 0.25f) return;
    lv_draw_arc_dsc_t dsc;
    lv_draw_arc_dsc_init(&dsc);
    dsc.center.x = cx;
    dsc.center.y = cy;
    dsc.radius   = radius;
    dsc.color    = color;
    dsc.width    = width;
    dsc.opa      = opa;
    dsc.rounded  = 0;
    dsc.start_angle = to_lv_angle(start_12);
    dsc.end_angle   = to_lv_angle(end_12);
    lv_draw_arc(layer, &dsc);
}

static void draw_centered_text(lv_layer_t *layer, float cx, float cy, const char *txt,
                               const lv_font_t *font, lv_color_t color, lv_opa_t opa) {
    lv_draw_label_dsc_t ld;
    lv_draw_label_dsc_init(&ld);
    ld.color      = color;
    ld.font       = font;
    ld.opa        = opa;
    ld.align      = LV_TEXT_ALIGN_CENTER;
    ld.text       = txt;
    ld.text_local = 1;

    lv_area_t area;
    int32_t hw = 48;
    int32_t hh = (int32_t)(font->line_height / 2) + 2;
    area.x1 = (int32_t)lroundf(cx) - hw;
    area.x2 = (int32_t)lroundf(cx) + hw;
    area.y1 = (int32_t)lroundf(cy) - hh;
    area.y2 = (int32_t)lroundf(cy) + hh;
    lv_draw_label(layer, &ld, &area);
}

static void draw_circle_filled(lv_layer_t *layer, int32_t cx, int32_t cy, int32_t r,
                               lv_color_t bg, lv_opa_t bg_opa,
                               lv_color_t border, int32_t border_w, lv_opa_t border_opa) {
    lv_draw_rect_dsc_t rd;
    lv_draw_rect_dsc_init(&rd);
    rd.radius       = LV_RADIUS_CIRCLE;
    rd.bg_color     = bg;
    rd.bg_opa       = bg_opa;
    rd.border_color = border;
    rd.border_width = border_w;
    rd.border_opa   = border_opa;

    lv_area_t a = { cx - r, cy - r, cx + r, cy + r };
    lv_draw_rect(layer, &rd, &a);
}

static void draw_circle_grad(lv_layer_t *layer, int32_t cx, int32_t cy, int32_t r,
                             lv_color_t top_col, lv_color_t bot_col) {
    lv_draw_rect_dsc_t rd;
    lv_draw_rect_dsc_init(&rd);
    rd.radius       = LV_RADIUS_CIRCLE;
    rd.bg_color     = top_col;
    rd.bg_opa       = LV_OPA_COVER;
    rd.bg_grad.dir  = LV_GRAD_DIR_VER;
    rd.bg_grad.stops_count = 2;
    rd.bg_grad.stops[0].color = top_col;
    rd.bg_grad.stops[0].opa   = LV_OPA_COVER;
    rd.bg_grad.stops[0].frac  = 0;
    rd.bg_grad.stops[1].color = bot_col;
    rd.bg_grad.stops[1].opa   = LV_OPA_COVER;
    rd.bg_grad.stops[1].frac  = 255;

    lv_area_t a = { cx - r, cy - r, cx + r, cy + r };
    lv_draw_rect(layer, &rd, &a);
}

/* Solid annular ring sector covering exact radii [r_in, r_out] from start_12 to end_12 */
static void draw_ring_sector_solid(lv_layer_t *layer, float cx, float cy,
                                   float r_in, float r_out,
                                   float start_12, float end_12,
                                   lv_color_t col, lv_opa_t opa) {
    float s12 = snap_angle_12(start_12);
    float e12 = snap_angle_12(end_12);
    if (e12 <= s12 + 0.35f || r_out <= r_in + 0.5f) return;
    int32_t w = (int32_t)lroundf(r_out - r_in);
    if (w < 1) w = 1;
    draw_arc_segment(layer, (int32_t)lroundf(cx), (int32_t)lroundf(cy),
                     (uint16_t)lroundf(r_out), s12, e12,
                     col, w, opa);
}

/* Hollow outlined annular ring sector whose outer & inner stroke edges align strictly to [r_in, r_out].
   Uses native LVGL anti-aliased circular arc masks snapped to the exact same integer degrees as
   draw_ring_sector_solid so curves are razor-smooth and solid transitions directly into outlined red.
   When touch_start/touch_end is true (adjoining a solid sector), that radial end cap is omitted. */
static void draw_ring_sector_outlined(lv_layer_t *layer, float cx, float cy,
                                      float r_in, float r_out,
                                      float start_12, float end_12,
                                      lv_color_t col, int32_t sw, lv_opa_t opa,
                                      bool touch_start, bool touch_end) {
    float s12 = snap_angle_12(start_12);
    float e12 = snap_angle_12(end_12);
    if (e12 <= s12 + 0.35f || r_out <= r_in + (float)(sw * 2)) return;

    int32_t icx = (int32_t)lroundf(cx);
    int32_t icy = (int32_t)lroundf(cy);
    int32_t ir_out = (int32_t)lroundf(r_out);
    int32_t ir_in  = (int32_t)lroundf(r_in);

    /* Outer smooth anti-aliased arc covers [ir_out - sw, ir_out];
       inner smooth anti-aliased arc covers [ir_in, ir_in + sw]. */
    draw_arc_segment(layer, icx, icy, (uint16_t)ir_out, s12, e12, col, sw, opa);
    draw_arc_segment(layer, icx, icy, (uint16_t)(ir_in + sw), s12, e12, col, sw, opa);

    /* Radial end caps only on free ends not directly adjoining a solid sector.
       Inset tangentially by sw/2 into the sector so the outer edge sits flush with the arc cut
       with zero corner overhang. */
    lv_draw_line_dsc_t ld;
    lv_draw_line_dsc_init(&ld);
    ld.color = col;
    ld.width = sw;
    ld.opa   = opa;
    ld.round_start = 0;
    ld.round_end   = 0;

    float fcx = (float)icx;
    float fcy = (float)icy;
    float r0 = (float)ir_in + (float)sw * 0.5f;
    float r1 = (float)ir_out - (float)sw * 0.5f;
    float half_sw = (float)sw * 0.5f;

    const float cap_angs[2] = { s12, e12 };
    const bool  cap_draw[2] = { !touch_start, !touch_end };
    const float cap_dir[2]  = { +1.0f, -1.0f }; /* inward tangent direction */
    for (int k = 0; k < 2; k++) {
        if (!cap_draw[k]) continue;
        float rad = (cap_angs[k] - 90.0f) * (float)(M_PI / 180.0);
        float rx_dir = cosf(rad), ry_dir = sinf(rad);
        float tx_off = (-ry_dir) * half_sw * cap_dir[k];
        float ty_off = ( rx_dir) * half_sw * cap_dir[k];
        ld.p1.x = fcx + r0 * rx_dir + tx_off;
        ld.p1.y = fcy + r0 * ry_dir + ty_off;
        ld.p2.x = fcx + r1 * rx_dir + tx_off;
        ld.p2.y = fcy + r1 * ry_dir + ty_off;
        lv_draw_line(layer, &ld);
    }
}

/* Signature L663 Open-Ended Half-Oval Major Tick:
   flat open outer edge merged into bezel (NO closing outer line), rounded inward nose, black center, U-outline. */
static void draw_half_oval_tick(lv_layer_t *layer, float cx, float cy,
                                float r_outer_edge, float r_mid, float hw, float ry,
                                float ang_12, lv_color_t bg_col, lv_color_t stroke_col, int32_t sw) {
    float rad = (ang_12 - 90.0f) * (float)(M_PI / 180.0);
    float rx_dir = cosf(rad), ry_dir = sinf(rad);   /* outward radial unit vector */
    float tx_dir = -ry_dir,   ty_dir = rx_dir;      /* tangential unit vector */

    /* Black interior fill along tick axis */
    lv_draw_line_dsc_t fld;
    lv_draw_line_dsc_init(&fld);
    fld.color = bg_col;
    fld.width = (int32_t)fmaxf(2.0f, roundf(hw * 2.0f));
    fld.opa   = LV_OPA_COVER;
    fld.round_start = 0;
    fld.round_end   = 1;
    fld.p1.x = cx + r_outer_edge * rx_dir;
    fld.p1.y = cy + r_outer_edge * ry_dir;
    fld.p2.x = cx + r_mid * rx_dir;
    fld.p2.y = cy + r_mid * ry_dir;
    lv_draw_line(layer, &fld);

    /* Open U-shaped outline (two straight sides + 6-segment inward rounded half-oval nose; NO outer cap) */
    lv_draw_line_dsc_t ld;
    lv_draw_line_dsc_init(&ld);
    ld.color = stroke_col;
    ld.width = sw;
    ld.opa   = LV_OPA_COVER;
    ld.round_start = 0;
    ld.round_end   = 1;

    /* Straight left & right sides from r_outer_edge inward to r_mid */
    for (int sgn = -1; sgn <= 1; sgn += 2) {
        float off = (float)sgn * hw;
        ld.p1.x = cx + r_outer_edge * rx_dir + off * tx_dir;
        ld.p1.y = cy + r_outer_edge * ry_dir + off * ty_dir;
        ld.p2.x = cx + r_mid * rx_dir + off * tx_dir;
        ld.p2.y = cy + r_mid * ry_dir + off * ty_dir;
        lv_draw_line(layer, &ld);
    }

    /* Rounded half-oval nose bulging inward (from +hw through r_mid - ry to -hw) */
    ld.round_start = 1;
    ld.round_end   = 1;
    const int segs = 6;
    float prev_x = cx + r_mid * rx_dir + hw * tx_dir;
    float prev_y = cy + r_mid * ry_dir + hw * ty_dir;
    for (int i = 1; i <= segs; i++) {
        float th = ((float)i / (float)segs) * (float)M_PI;
        float t_off = cosf(th) * hw;
        float r_cur = r_mid - sinf(th) * ry;
        float nx = cx + r_cur * rx_dir + t_off * tx_dir;
        float ny = cy + r_cur * ry_dir + t_off * ty_dir;
        ld.p1.x = prev_x; ld.p1.y = prev_y;
        ld.p2.x = nx;     ld.p2.y = ny;
        lv_draw_line(layer, &ld);
        prev_x = nx; prev_y = ny;
    }
}

/* Signature L663 Open-Center Floating Rim-Only Pointer (NO center hub!):
   extends from r_outer_tip inward to dock on r_inner_base.
   Solid white (normal), cyan (cold), hollow red-outlined (warn), solid crimson (danger). */
static void draw_floating_pointer(lv_layer_t *layer, float cx, float cy,
                                  float r_outer_tip, float r_inner_base, float scale,
                                  float angle_12, lv_color_t col, lv_color_t bg_col,
                                  bool hollow_outlined, bool strong_glow, lv_opa_t opa) {
    float rad = (angle_12 - 90.0f) * (float)(M_PI / 180.0);
    float rx_dir = cosf(rad), ry_dir = sinf(rad);
    float tx_dir = -ry_dir,   ty_dir = rx_dir;

    lv_draw_line_dsc_t ld;
    lv_draw_line_dsc_init(&ld);

    if (hollow_outlined) {
        /* Dark interior blade + crisp red perimeter outline */
        float hw_base = 3.0f * scale;
        float hw_tip  = 1.2f * scale;
        ld.color = bg_col;
        ld.width = (int32_t)fmaxf(3.0f, roundf(5.0f * scale));
        ld.opa   = opa;
        ld.round_start = 1;
        ld.round_end   = 1;
        ld.p1.x = cx + r_outer_tip * rx_dir;
        ld.p1.y = cy + r_outer_tip * ry_dir;
        ld.p2.x = cx + r_inner_base * rx_dir;
        ld.p2.y = cy + r_inner_base * ry_dir;
        lv_draw_line(layer, &ld);

        ld.color = col;
        ld.width = (int32_t)fmaxf(2.0f, roundf(2.0f * scale));
        float ox_l = cx + r_outer_tip * rx_dir - hw_tip * tx_dir;
        float oy_l = cy + r_outer_tip * ry_dir - hw_tip * ty_dir;
        float ox_r = cx + r_outer_tip * rx_dir + hw_tip * tx_dir;
        float oy_r = cy + r_outer_tip * ry_dir + hw_tip * ty_dir;
        float ix_l = cx + r_inner_base * rx_dir - hw_base * tx_dir;
        float iy_l = cy + r_inner_base * ry_dir - hw_base * ty_dir;
        float ix_r = cx + r_inner_base * rx_dir + hw_base * tx_dir;
        float iy_r = cy + r_inner_base * ry_dir + hw_base * ty_dir;

        ld.p1.x = ox_l; ld.p1.y = oy_l; ld.p2.x = ix_l; ld.p2.y = iy_l; lv_draw_line(layer, &ld);
        ld.p1.x = ox_r; ld.p1.y = oy_r; ld.p2.x = ix_r; ld.p2.y = iy_r; lv_draw_line(layer, &ld);
        ld.p1.x = ix_l; ld.p1.y = iy_l; ld.p2.x = ix_r; ld.p2.y = iy_r; lv_draw_line(layer, &ld);
        ld.p1.x = ox_l; ld.p1.y = oy_l; ld.p2.x = ox_r; ld.p2.y = oy_r; lv_draw_line(layer, &ld);
        return;
    }

    /* Soft glow behind solid floating blade */
    ld.color = col;
    ld.width = (int32_t)fmaxf(4.0f, roundf(6.0f * scale));
    ld.opa   = (opa < LV_OPA_50) ? LV_OPA_10 : (strong_glow ? LV_OPA_30 : LV_OPA_20);
    ld.round_start = 1;
    ld.round_end   = 1;
    ld.p1.x = cx + r_outer_tip * rx_dir;
    ld.p1.y = cy + r_outer_tip * ry_dir;
    ld.p2.x = cx + r_inner_base * rx_dir;
    ld.p2.y = cy + r_inner_base * ry_dir;
    lv_draw_line(layer, &ld);

    /* Tapered 2-segment crisp blade (wider at inner circle, razor-sharp at outer tick ring) */
    float r_mid = (r_outer_tip + r_inner_base) * 0.5f;
    ld.opa = opa;
    ld.width = (int32_t)fmaxf(3.0f, roundf(4.8f * scale));
    ld.p1.x = cx + r_inner_base * rx_dir;
    ld.p1.y = cy + r_inner_base * ry_dir;
    ld.p2.x = cx + r_mid * rx_dir;
    ld.p2.y = cy + r_mid * ry_dir;
    lv_draw_line(layer, &ld);

    ld.width = (int32_t)fmaxf(2.0f, roundf(2.8f * scale));
    ld.p1.x = cx + r_mid * rx_dir;
    ld.p1.y = cy + r_mid * ry_dir;
    ld.p2.x = cx + r_outer_tip * rx_dir;
    ld.p2.y = cy + r_outer_tip * ry_dir;
    lv_draw_line(layer, &ld);
}

/* =========================================================================
 * Custom Draw Callback: Page 0 On Road L663 OEM Analog Dial
 * ========================================================================= */
static void dial_draw_post_cb(lv_event_t *e) {
    lv_obj_t *obj = lv_event_get_target(e);
    int slot_idx = (int)(intptr_t)lv_event_get_user_data(e);
    if (slot_idx < 0 || slot_idx >= DEFENDER_ONROAD_SLOT_COUNT) return;

    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t coords;
    lv_obj_get_coords(obj, &coords);
    int32_t w = lv_area_get_width(&coords);
    int32_t h = lv_area_get_height(&coords);
    float cx = coords.x1 + w * 0.5f;
    float cy = coords.y1 + h * 0.5f;
    float scale = (float)(w < h ? w : h) / 292.0f;

    float r_outer    = 140.0f * scale;
    float r_face     = 119.0f * scale;
    float r_arc      = 132.0f * scale;
    float r_zone_in  =  83.0f * scale;
    float r_zone_out = 117.0f * scale;
    float r_inner    =  74.0f * scale;

    defender_palette_t pal = get_palette(g_ui.is_night);
    defender_metric_id_t mid = g_ui.layout.slots[slot_idx];
    const defender_metric_meta_t *m = defender_get_metric_meta(mid);
    bool valid = g_ui.telem.metric_valid[mid];
    float val  = g_ui.telem.metrics[mid];
    defender_alert_level_t st = defender_eval_metric(mid, val, valid, &g_ui.thresholds);
    bool is_cold = defender_metric_is_cold(mid, val, valid);

    int32_t icx = (int32_t)lroundf(cx);
    int32_t icy = (int32_t)lroundf(cy);

    /* 1. Pure flat-black outer tick ring (zero shading) + brushed metallic bezel + shaded inner face */
    draw_circle_filled(layer, icx, icy, (int32_t)lroundf(r_outer),
                       pal.bg, LV_OPA_COVER, pal.dial_rim, 2, LV_OPA_COVER);
    draw_circle_grad(layer, icx, icy, (int32_t)lroundf(r_face),
                     pal.dial_face_hi, pal.dial_face_lo);

    if (m->is_compass_dial) {
        /* 360-degree L663 Open-Center Compass Dial for GPS Heading */
        draw_ring_sector_solid(layer, cx, cy, r_zone_in, r_zone_out, -14.0f, 14.0f, pal.red, LV_OPA_90);

        /* Thin inner circle + partial horizontal framing line (NO vertical crosshair) */
        draw_circle_filled(layer, icx, icy, (int32_t)lroundf(r_inner),
                           pal.bg, LV_OPA_TRANSP, pal.text, 1, LV_OPA_20);
        lv_draw_line_dsc_t hld;
        lv_draw_line_dsc_init(&hld);
        hld.color = pal.text; hld.width = 1; hld.opa = LV_OPA_20;
        hld.p1.x = cx - r_inner + 3.0f * scale; hld.p1.y = cy;
        hld.p2.x = cx - 34.0f * scale;          hld.p2.y = cy;
        lv_draw_line(layer, &hld);
        hld.p1.x = cx + 34.0f * scale;          hld.p1.y = cy;
        hld.p2.x = cx + r_inner - 3.0f * scale; hld.p2.y = cy;
        lv_draw_line(layer, &hld);

        /* All-white tick ring (open-ended half-ovals at N/E/S/W, medium at 45 deg, minor at 15/5 deg) */
        lv_draw_line_dsc_t tld;
        lv_draw_line_dsc_init(&tld);
        tld.color = pal.text;
        for (int a = 0; a < 360; a += 5) {
            bool is_maj = (a % 90 == 0);
            bool is_med = (!is_maj && a % 45 == 0);
            bool is_sub = (!is_maj && !is_med && a % 15 == 0);
            if (is_maj) {
                draw_half_oval_tick(layer, cx, cy, r_outer - 1.0f * scale, r_arc - 4.0f * scale,
                                    3.2f * scale, 4.2f * scale, (float)a, pal.bg, pal.text,
                                    (int32_t)fmaxf(2.0f, roundf(1.8f * scale)));
            } else {
                float x1, y1, x2, y2;
                polar_xy(cx, cy, r_arc + (is_med ? 4.0f : 2.5f) * scale, (float)a, &x1, &y1);
                polar_xy(cx, cy, r_arc - (is_med ? 6.5f : (is_sub ? 3.5f : 1.8f)) * scale, (float)a, &x2, &y2);
                tld.p1.x = x1; tld.p1.y = y1; tld.p2.x = x2; tld.p2.y = y2;
                tld.width = is_med ? 2 : 1;
                tld.opa   = is_med ? LV_OPA_90 : (is_sub ? LV_OPA_50 : LV_OPA_30);
                lv_draw_line(layer, &tld);
            }
        }

        static const char *kDirs[8] = {"N","NE","E","SE","S","SW","W","NW"};
        for (int i = 0; i < 8; i++) {
            float a = (float)(i * 45);
            bool card = (i % 2 == 0);
            float tx, ty;
            polar_xy(cx, cy, 100.0f * scale, a, &tx, &ty);
            draw_centered_text(layer, tx, ty, kDirs[i],
                               card ? &lv_font_montserrat_16 : &lv_font_montserrat_12,
                               pal.text, card ? LV_OPA_COVER : LV_OPA_70);
        }

        if (valid) {
            draw_centered_text(layer, cx, cy, defender_heading_cardinal(val),
                               &lv_font_montserrat_20, pal.muted, LV_OPA_90);
        } else {
            draw_centered_text(layer, cx, cy, "--",
                               &lv_font_montserrat_20, pal.muted, LV_OPA_COVER);
        }

        float needle_deg = valid ? val : 0.0f;
        draw_floating_pointer(layer, cx, cy, r_arc + 4.0f * scale, r_inner, scale,
                              needle_deg, pal.text, pal.bg, false, false,
                              valid ? LV_OPA_COVER : LV_OPA_30);
        return;
    }

    /* 2. Colored Zones strictly BEHIND the Number Ring [r_zone_in .. r_zone_out] (zero radial overhang) */
    float mn = m->min_val, mx = m->max_val;
    int32_t zone_sw = (int32_t)fmaxf(2.0f, roundf(2.0f * scale));

    if (m->has_cold_zone && m->cold_max > mn) {
        float ca1 = defender_metric_to_dial_angle(m, mn);
        float ca2 = defender_metric_to_dial_angle(m, m->cold_max);
        draw_ring_sector_solid(layer, cx, cy, r_zone_in, r_zone_out, ca1, ca2, pal.cold, LV_OPA_70);
    }

    typedef struct { float from, to; bool is_alert; bool touch_start; bool touch_end; } zone_t;
    zone_t zones[4];
    int zc = 0;

    if (m->has_dynamic_warn) {
        float lim = defender_get_thresh_value(&g_ui.thresholds, m->thresh_id);
        if (m->low_warn) {
            float alert_hi = fmaxf(mn, lim);
            float caut_hi  = fminf(mx, lim + m->caution_offset);
            bool has_low_solid = (alert_hi > mn + 1e-3f);
            zones[zc++] = (zone_t){ mn, alert_hi, true, false, false };
            zones[zc++] = (zone_t){ alert_hi, caut_hi, false, has_low_solid, false };
            if (m->high_alert > 0.0f) {
                float hi_al   = fminf(mx, m->high_alert);
                float norm_hi = (m->high_caution > 0.0f) ? fminf(mx, m->high_caution) : fminf(mx, m->high_alert - 0.2f);
                bool has_hi_solid = (mx > hi_al + 1e-3f);
                zones[zc++] = (zone_t){ norm_hi, hi_al, false, false, has_hi_solid };
                zones[zc++] = (zone_t){ hi_al, mx, true, false, false };
            }
        } else {
            float caut_lo  = fmaxf(mn, lim + m->caution_offset);
            float alert_lo = fmaxf(caut_lo, fminf(mx, lim));
            bool has_hi_solid = (mx > alert_lo + 1e-3f);
            zones[zc++] = (zone_t){ caut_lo, alert_lo, false, false, has_hi_solid };
            zones[zc++] = (zone_t){ alert_lo, mx, true, false, false };
        }
    } else if (m->has_static_warn) {
        if (m->low_warn) {
            bool has_low_solid = (m->static_alert > mn + 1e-3f);
            zones[zc++] = (zone_t){ mn, m->static_alert, true, false, false };
            zones[zc++] = (zone_t){ m->static_alert, m->static_caution, false, has_low_solid, false };
        } else {
            bool has_hi_solid = (mx > m->static_alert + 1e-3f);
            zones[zc++] = (zone_t){ m->static_caution, m->static_alert, false, false, has_hi_solid };
            zones[zc++] = (zone_t){ m->static_alert, mx, true, false, false };
        }
    }

    /* Draw outlined caution zones FIRST, then solid alert zones SECOND so solid flows directly
       into outlined with zero gap and zero double-blended seam. */
    for (int pass = 0; pass < 2; pass++) {
        bool want_alert = (pass == 1);
        for (int i = 0; i < zc; i++) {
            if (zones[i].is_alert != want_alert) continue;
            float a1 = defender_metric_to_dial_angle(m, zones[i].from);
            float a2 = defender_metric_to_dial_angle(m, zones[i].to);
            if (want_alert) {
                draw_ring_sector_solid(layer, cx, cy, r_zone_in, r_zone_out, a1, a2, pal.red, LV_OPA_90);
            } else {
                draw_ring_sector_outlined(layer, cx, cy, r_zone_in, r_zone_out, a1, a2,
                                          pal.red, zone_sw, LV_OPA_90,
                                          zones[i].touch_start, zones[i].touch_end);
            }
        }
    }

    /* 3. Thin inner circle & partial horizontal framing lines (NO vertical crosshair; empty 6 o'clock cutout) */
    draw_circle_filled(layer, icx, icy, (int32_t)lroundf(r_inner),
                       pal.bg, LV_OPA_TRANSP, pal.text, 1, LV_OPA_20);
    lv_draw_line_dsc_t hld;
    lv_draw_line_dsc_init(&hld);
    hld.color = pal.text; hld.width = 1; hld.opa = LV_OPA_20;
    hld.p1.x = cx - r_inner + 3.0f * scale; hld.p1.y = cy;
    hld.p2.x = cx - 30.0f * scale;          hld.p2.y = cy;
    lv_draw_line(layer, &hld);
    hld.p1.x = cx + 30.0f * scale;          hld.p1.y = cy;
    hld.p2.x = cx + r_inner - 3.0f * scale; hld.p2.y = cy;
    lv_draw_line(layer, &hld);

    /* 4. All-White L663 Major / Medium / Minor tick ring (r = 124..139) */
    float anchors[DEFENDER_MAX_MAJOR_TICKS + 2];
    int ac = 0;
    if (m->major_tick_count == 0 || m->major_ticks[0] > mn + 1e-4f) anchors[ac++] = mn;
    for (uint8_t i = 0; i < m->major_tick_count; i++) anchors[ac++] = m->major_ticks[i];
    if (anchors[ac - 1] < mx - 1e-4f) anchors[ac++] = mx;

    lv_draw_line_dsc_t tld;
    lv_draw_line_dsc_init(&tld);
    tld.color = pal.text;
    for (int seg = 0; seg < ac - 1; seg++) {
        float v0 = anchors[seg], v1 = anchors[seg + 1];
        float span_ratio = (v1 - v0) / (mx - mn);
        int sub_steps = (span_ratio < 0.08f) ? 2 : (m->is_oem_speed ? 4 : 6);
        for (int k = 1; k < sub_steps; k++) {
            float tv = v0 + ((float)k / (float)sub_steps) * (v1 - v0);
            float ang = defender_metric_to_dial_angle(m, tv);
            bool is_med = (sub_steps >= 4 && k == sub_steps / 2);
            float x1, y1, x2, y2;
            polar_xy(cx, cy, r_arc + (is_med ? 4.2f : 2.8f) * scale, ang, &x1, &y1);
            polar_xy(cx, cy, r_arc - (is_med ? 6.5f : 2.6f) * scale, ang, &x2, &y2);
            tld.p1.x = x1; tld.p1.y = y1; tld.p2.x = x2; tld.p2.y = y2;
            tld.width = is_med ? 2 : 1;
            tld.opa   = is_med ? LV_OPA_90 : LV_OPA_40;
            lv_draw_line(layer, &tld);
        }
    }
    /* End-of-scale medium white ticks when min or max is not a numbered major tick (e.g. 0 on GPS Speed) */
    const float ends[2] = { mn, mx };
    for (int e_i = 0; e_i < 2; e_i++) {
        bool in_maj = false;
        for (uint8_t j = 0; j < m->major_tick_count; j++) {
            if (fabsf(m->major_ticks[j] - ends[e_i]) < 1e-3f) { in_maj = true; break; }
        }
        if (!in_maj) {
            float ang = defender_metric_to_dial_angle(m, ends[e_i]);
            float x1, y1, x2, y2;
            polar_xy(cx, cy, r_arc + 4.2f * scale, ang, &x1, &y1);
            polar_xy(cx, cy, r_arc - 7.0f * scale, ang, &x2, &y2);
            tld.p1.x = x1; tld.p1.y = y1; tld.p2.x = x2; tld.p2.y = y2;
            tld.width = 2;
            tld.opa   = LV_OPA_90;
            lv_draw_line(layer, &tld);
        }
    }

    /* Major numbered open-ended half-oval ticks (white; crimson at 30 & 70 on GPS Speed) + crisp WHITE numerals */
    for (uint8_t i = 0; i < m->major_tick_count; i++) {
        float tv = m->major_ticks[i];
        float ang = defender_metric_to_dial_angle(m, tv);
        lv_color_t tick_col = defender_metric_is_red_tick(m, tv) ? pal.red : pal.text;
        draw_half_oval_tick(layer, cx, cy, r_outer - 1.0f * scale, r_arc - 4.0f * scale,
                            3.2f * scale, 4.2f * scale, ang, pal.bg, tick_col,
                            (int32_t)fmaxf(2.0f, roundf(1.8f * scale)));

        float tx, ty;
        polar_xy(cx, cy, 100.0f * scale, ang, &tx, &ty);
        char tbuf[16];
        snprintf(tbuf, sizeof(tbuf), "%.0f", tv);
        draw_centered_text(layer, tx, ty, tbuf, &lv_font_montserrat_14, pal.text, LV_OPA_COVER);
    }

    /* 5. Open Center Unit Label (plus "--" when metric invalid) */
    if (!valid) {
        draw_centered_text(layer, cx, cy - 12.0f * scale, "--",
                           &lv_font_montserrat_20, pal.muted, LV_OPA_COVER);
        draw_centered_text(layer, cx, cy + 16.0f * scale, m->unit,
                           &lv_font_montserrat_18, pal.muted, LV_OPA_90);
    } else {
        draw_centered_text(layer, cx, cy, m->unit,
                           &lv_font_montserrat_20, pal.muted, LV_OPA_90);
    }

    /* 6. L663 Open-Center Floating Rim-Only Pointer */
    float needle_angle = valid ? defender_metric_to_dial_angle(m, val) : -135.0f;
    bool hollow_warn = (valid && st == ALERT_CAUTION);
    lv_color_t ptr_col = (st == ALERT_CRITICAL || hollow_warn) ? pal.red :
                         is_cold ? pal.cold : pal.text;
    draw_floating_pointer(layer, cx, cy, r_arc + 4.0f * scale, r_inner, scale,
                          needle_angle, ptr_col, pal.bg, hollow_warn,
                          (st == ALERT_CRITICAL), valid ? LV_OPA_COVER : LV_OPA_30);
}

/* =========================================================================
 * Custom Draw Callbacks: Page 1 Off Road L663 Artificial Horizon & Compass Tape
 * ========================================================================= */
static void horizon_clip_draw_cb(lv_event_t *e) {
    lv_obj_t *obj = lv_event_get_target(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t coords;
    lv_obj_get_coords(obj, &coords);
    float cx = (coords.x1 + coords.x2) * 0.5f;
    float cy = (coords.y1 + coords.y2) * 0.5f;
    const float R = 173.0f;

    defender_palette_t pal = get_palette(g_ui.is_night);
    bool valid = g_ui.telem.imu_valid;
    float pitch = valid ? (g_ui.telem.pitch_deg - g_ui.telem.pitch_zero_offset) : 0.0f;
    float roll  = valid ? (g_ui.telem.roll_deg - g_ui.telem.roll_zero_offset) : 0.0f;
    float roll_rad = roll * (float)(M_PI / 180.0);
    float sr = sinf(roll_rad), cr = cosf(roll_rad);
    const float px_per_deg = 3.5f;
    float dy_pitch = pitch * px_per_deg;

    /* Ground half-plane clipped exactly to circle R */
    lv_draw_line_dsc_t gld;
    lv_draw_line_dsc_init(&gld);
    gld.color = pal.ground;
    gld.width = 2;
    gld.opa   = valid ? LV_OPA_COVER : LV_OPA_50;

    for (int iy = -(int)R; iy <= (int)R; iy += 2) {
        float y_rel = (float)iy;
        float rem = R * R - y_rel * y_rel;
        if (rem <= 0.0f) continue;
        float half_c = sqrtf(rem);
        float x0 = -half_c, x1 = half_c;
        float rhs = dy_pitch - y_rel * cr;

        if (fabsf(sr) < 1e-4f) {
            if (rhs > 0.0f) continue;
        } else if (sr > 0.0f) {
            float x_cut = rhs / sr;
            if (x_cut > x1) continue;
            if (x_cut > x0) x0 = x_cut;
        } else {
            float x_cut = rhs / sr;
            if (x_cut < x0) continue;
            if (x_cut < x1) x1 = x_cut;
        }

        if (x1 > x0 + 0.5f) {
            gld.p1.x = cx + x0; gld.p1.y = cy + y_rel;
            gld.p2.x = cx + x1; gld.p2.y = cy + y_rel;
            lv_draw_line(layer, &gld);
        }
    }

    /* Helper macro to map local horizon point (lx, ly) into rotated/pitched screen coords */
    float rad = -roll_rad;
    float c = cosf(rad), s = sinf(rad);
    #define HMAP(LX, LY, OX, OY) do { \
        float _x = (LX); \
        float _y = (LY) + dy_pitch; \
        (OX) = cx + (_x * c - _y * s); \
        (OY) = cy + (_x * s + _y * c); \
    } while (0)

    lv_draw_line_dsc_t ld;
    lv_draw_line_dsc_init(&ld);

    /* Clipped horizon line */
    if (fabsf(dy_pitch) < R - 2.0f) {
        float h_chord = sqrtf(R * R - dy_pitch * dy_pitch);
        float hx1, hy1, hx2, hy2;
        HMAP(-h_chord, 0.0f, hx1, hy1);
        HMAP( h_chord, 0.0f, hx2, hy2);
        ld.p1.x = hx1; ld.p1.y = hy1;
        ld.p2.x = hx2; ld.p2.y = hy2;
        ld.color = pal.horizon_line;
        ld.width = 2;
        ld.opa   = valid ? LV_OPA_COVER : LV_OPA_40;
        lv_draw_line(layer, &ld);
    }

    /* 1. Colored Pitch Zones BEHIND crisp white pitch bars & numerals:
          Hollow outlined red Warn band (+-caut..+-lim) & Solid crimson Danger band (+-lim..+-45 deg) */
    float p_lim = g_ui.thresholds.pitch_alert_deg;
    if (p_lim < 8.0f) p_lim = 8.0f;
    if (p_lim > 45.0f) p_lim = 45.0f;
    float p_caut = fmaxf(0.0f, p_lim - 6.0f);
    const float band_hw = 94.0f;

    for (int sgn = -1; sgn <= 1; sgn += 2) {
        /* Solid crimson Danger band (lim..45) clipped to circle R (1px step, 3px width for smooth gap-free fill at any roll) */
        if (p_lim < 45.0f) {
            float ly_lo = fminf(-(float)sgn * p_lim * px_per_deg, -(float)sgn * 45.0f * px_per_deg);
            float ly_hi = fmaxf(-(float)sgn * p_lim * px_per_deg, -(float)sgn * 45.0f * px_per_deg);
            ld.color = pal.red;
            ld.width = 3;
            ld.opa   = valid ? LV_OPA_80 : LV_OPA_20;
            for (float ly = ly_lo; ly <= ly_hi; ly += 1.0f) {
                float eff_y = ly + dy_pitch;
                if (fabsf(eff_y) >= R - 3.0f) continue;
                float max_x = sqrtf((R - 3.0f) * (R - 3.0f) - eff_y * eff_y);
                float hw = fminf(band_hw, max_x - 2.0f);
                if (hw <= 4.0f) continue;
                float x1, y1, x2, y2;
                HMAP(-hw, ly, x1, y1);
                HMAP( hw, ly, x2, y2);
                ld.p1.x = x1; ld.p1.y = y1; ld.p2.x = x2; ld.p2.y = y2;
                lv_draw_line(layer, &ld);
            }
        }

        /* Hollow outlined red Warn band (caut..lim), inset by 1px to match exact outer width */
        if (p_lim > p_caut && p_caut >= 1.0f) {
            float ly_lo = fminf(-(float)sgn * p_caut * px_per_deg, -(float)sgn * p_lim * px_per_deg) + 1.0f;
            float ly_hi = fmaxf(-(float)sgn * p_caut * px_per_deg, -(float)sgn * p_lim * px_per_deg) - 1.0f;
            if (ly_hi > ly_lo + 1.0f) {
                float hw_in = band_hw - 1.0f;
                ld.color = pal.red;
                ld.width = 2;
                ld.opa   = valid ? LV_OPA_90 : LV_OPA_20;
                /* Top & bottom horizontal edges clipped to circle R */
                const float ys[2] = { ly_lo, ly_hi };
                float eff_hws[2] = { 0.0f, 0.0f };
                for (int k = 0; k < 2; k++) {
                    float eff_y = ys[k] + dy_pitch;
                    if (fabsf(eff_y) < R - 3.0f) {
                        float max_x = sqrtf((R - 3.0f) * (R - 3.0f) - eff_y * eff_y);
                        float hw = fminf(hw_in, max_x - 2.0f);
                        eff_hws[k] = hw;
                        if (hw > 4.0f) {
                            float x1, y1, x2, y2;
                            HMAP(-hw, ys[k], x1, y1);
                            HMAP( hw, ys[k], x2, y2);
                            ld.p1.x = x1; ld.p1.y = y1; ld.p2.x = x2; ld.p2.y = y2;
                            lv_draw_line(layer, &ld);
                        }
                    }
                }
                /* Side vertical edges if both endpoints inside circle */
                float side_hw = fminf(eff_hws[0], eff_hws[1]);
                if (side_hw >= hw_in - 1.0f) {
                    for (int xs = -1; xs <= 1; xs += 2) {
                        float x1, y1, x2, y2;
                        HMAP((float)xs * hw_in, ly_lo, x1, y1);
                        HMAP((float)xs * hw_in, ly_hi, x2, y2);
                        ld.p1.x = x1; ld.p1.y = y1; ld.p2.x = x2; ld.p2.y = y2;
                        lv_draw_line(layer, &ld);
                    }
                }
            }
        }
    }

    /* 2. All-WHITE pitch ladder ticks & crisp white numerals on top of colored zones */
    for (int deg = -45; deg <= 45; deg += 5) {
        if (deg == 0) continue;
        int adeg = abs(deg);
        bool is_major = (adeg % 10 == 0 || adeg == 45);
        float ly = -(float)deg * px_per_deg;
        float eff_y = ly + dy_pitch;
        if (fabsf(eff_y) >= R - 6.0f) continue;

        float max_x = sqrtf((R - 6.0f) * (R - 6.0f) - eff_y * eff_y);
        float hw = fminf(is_major ? 52.0f : 24.0f, max_x - 4.0f);
        if (hw > 8.0f) {
            float x1, y1, x2, y2;
            HMAP(-hw, ly, x1, y1);
            HMAP( hw, ly, x2, y2);
            ld.p1.x = x1; ld.p1.y = y1;
            ld.p2.x = x2; ld.p2.y = y2;
            ld.color = pal.text;
            ld.width = is_major ? 2 : 1;
            ld.opa = valid ? (is_major ? LV_OPA_90 : LV_OPA_60) : LV_OPA_30;
            lv_draw_line(layer, &ld);
        }

        if (is_major) {
            float lbl_x = 74.0f;
            if (lbl_x < max_x - 8.0f) {
                char lbuf[8];
                snprintf(lbuf, sizeof(lbuf), "%d", adeg);
                float lx1, ly1, lx2, ly2;
                HMAP(-lbl_x, ly, lx1, ly1);
                HMAP( lbl_x, ly, lx2, ly2);
                draw_centered_text(layer, lx1, ly1, lbuf, &lv_font_montserrat_14,
                                   pal.text, valid ? LV_OPA_COVER : LV_OPA_30);
                draw_centered_text(layer, lx2, ly2, lbuf, &lv_font_montserrat_14,
                                   pal.text, valid ? LV_OPA_COVER : LV_OPA_30);
            }
        }
    }
    #undef HMAP
}

/* Draws the outer pure flat-black roll tick ring, shaded number ring, roll zones, and ticks BEFORE horizon_clip */
static void horizon_outer_main_cb(lv_event_t *e) {
    lv_obj_t *obj = lv_event_get_target(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t coords;
    lv_obj_get_coords(obj, &coords);
    float cx = (coords.x1 + coords.x2) * 0.5f;
    float cy = (coords.y1 + coords.y2) * 0.5f;
    int32_t icx = (int32_t)lroundf(cx);
    int32_t icy = (int32_t)lroundf(cy);

    defender_palette_t pal = get_palette(g_ui.is_night);

    /* Pure flat-black outer roll tick ring (r = 208..234, zero shading) + brushed bezel + shaded number ring (r = 208) */
    draw_circle_filled(layer, icx, icy, 234, pal.bg, LV_OPA_COVER, pal.dial_rim, 2, LV_OPA_COVER);
    draw_circle_grad(layer, icx, icy, 208, pal.dial_face_hi, pal.dial_face_lo);

    /* Dynamic Roll Warning Sectors strictly BEHIND Roll Number Ring (r = 176..205) */
    float lim = g_ui.thresholds.roll_alert_deg;
    if (lim < 8.0f) lim = 8.0f;
    if (lim > 45.0f) lim = 45.0f;
    float caut = fmaxf(0.0f, lim - 6.0f);

    bool has_roll_solid = (lim < 44.5f);
    draw_ring_sector_outlined(layer, cx, cy, 176.0f, 205.0f, -lim, -caut, pal.red, 2, LV_OPA_90, has_roll_solid, false);
    draw_ring_sector_outlined(layer, cx, cy, 176.0f, 205.0f,  caut, lim,  pal.red, 2, LV_OPA_90, false, has_roll_solid);
    draw_ring_sector_solid(layer, cx, cy, 176.0f, 205.0f, -45.0f, -lim, pal.red, LV_OPA_90);
    draw_ring_sector_solid(layer, cx, cy, 176.0f, 205.0f,  lim,  45.0f, pal.red, LV_OPA_90);

    /* Roll Ticks (-45..+45 in 2.5 deg steps): open-ended half-oval majors (0 deg RED!), medium 5 deg, minor 2.5 deg */
    lv_draw_line_dsc_t ld;
    lv_draw_line_dsc_init(&ld);
    ld.color = pal.text;
    for (int step = -18; step <= 18; step++) {
        float a = (float)step * 2.5f;
        bool is_maj = (step % 6 == 0);
        bool is_med = (!is_maj && step % 2 == 0);
        if (is_maj) {
            lv_color_t tcol = (step == 0) ? pal.red : pal.text;
            draw_half_oval_tick(layer, cx, cy, 232.8f, 219.0f, 4.2f, 5.4f, a, pal.bg, tcol, 2);
            float lx, ly;
            polar_xy(cx, cy, 191.0f, a, &lx, &ly);
            char lbuf[16];
            int deg_int = abs((step / 6) * 15);
            snprintf(lbuf, sizeof(lbuf), "%d\xC2\xB0", deg_int);
            draw_centered_text(layer, lx, ly, lbuf, &lv_font_montserrat_16, pal.text, LV_OPA_COVER);
        } else {
            float x1, y1, x2, y2;
            polar_xy(cx, cy, is_med ? 231.0f : 229.0f, a, &x1, &y1);
            polar_xy(cx, cy, is_med ? 217.0f : 222.0f, a, &x2, &y2);
            ld.p1.x = x1; ld.p1.y = y1; ld.p2.x = x2; ld.p2.y = y2;
            ld.width = is_med ? 2 : 1;
            ld.opa   = is_med ? LV_OPA_90 : LV_OPA_40;
            lv_draw_line(layer, &ld);
        }
    }
}

/* Draws the inner sphere rim, L663 floating roll pointer, thin inner circle & partial horizontal reticle ON TOP of horizon_clip */
static void horizon_outer_draw_cb(lv_event_t *e) {
    lv_obj_t *obj = lv_event_get_target(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t coords;
    lv_obj_get_coords(obj, &coords);
    float cx = (coords.x1 + coords.x2) * 0.5f;
    float cy = (coords.y1 + coords.y2) * 0.5f;
    int32_t icx = (int32_t)lroundf(cx);
    int32_t icy = (int32_t)lroundf(cy);

    defender_palette_t pal = get_palette(g_ui.is_night);
    bool valid = g_ui.telem.imu_valid;
    float pitch = valid ? (g_ui.telem.pitch_deg - g_ui.telem.pitch_zero_offset) : 0.0f;
    float roll  = valid ? (g_ui.telem.roll_deg - g_ui.telem.roll_zero_offset) : 0.0f;

    defender_alert_level_t p_st = defender_eval_angle(fabsf(pitch), g_ui.thresholds.pitch_alert_deg, valid);
    defender_alert_level_t r_st = defender_eval_angle(fabsf(roll),  g_ui.thresholds.roll_alert_deg,  valid);
    defender_alert_level_t worst = (p_st == ALERT_CRITICAL || r_st == ALERT_CRITICAL) ? ALERT_CRITICAL :
                                   (p_st == ALERT_CAUTION  || r_st == ALERT_CAUTION)  ? ALERT_CAUTION  : ALERT_NORMAL;

    /* Inner horizon sphere border ring (r = 174) */
    lv_color_t bcol = (worst != ALERT_NORMAL) ? pal.red : pal.dial_rim;
    draw_circle_filled(layer, icx, icy, 174, pal.bg, LV_OPA_TRANSP, bcol, 2, LV_OPA_COVER);

    /* L663 Floating Roll Pointer extending from outer tick ring (r = 229) to inner sphere border (r = 174) */
    float clamped_roll = valid ? roll : 0.0f;
    if (clamped_roll < -45.0f) clamped_roll = -45.0f;
    if (clamped_roll >  45.0f) clamped_roll =  45.0f;
    bool hollow_warn = (valid && r_st == ALERT_CAUTION);
    lv_color_t ptr_col = (r_st == ALERT_CRITICAL || hollow_warn) ? pal.red : pal.text;
    draw_floating_pointer(layer, cx, cy, 229.0f, 174.0f, 1.25f,
                          clamped_roll, ptr_col, pal.bg, hollow_warn,
                          (r_st == ALERT_CRITICAL), valid ? LV_OPA_COVER : LV_OPA_30);

    /* Fixed Center Vehicle Reticle: thin inner circle (r = 64) + partial horizontal wings + open center ring */
    draw_circle_filled(layer, icx, icy, 64, pal.bg, LV_OPA_TRANSP, pal.text, 1, LV_OPA_20);

    lv_draw_line_dsc_t ld;
    lv_draw_line_dsc_init(&ld);
    ld.color = pal.text;
    ld.width = 3;
    ld.opa   = LV_OPA_COVER;
    ld.round_start = 1;
    ld.round_end   = 1;
    ld.p1.x = cx - 80.0f; ld.p1.y = cy; ld.p2.x = cx - 18.0f; ld.p2.y = cy;
    lv_draw_line(layer, &ld);
    ld.p1.x = cx + 18.0f; ld.p1.y = cy; ld.p2.x = cx + 80.0f; ld.p2.y = cy;
    lv_draw_line(layer, &ld);
    draw_circle_filled(layer, icx, icy, 5, pal.bg, LV_OPA_COVER, pal.text, 2, LV_OPA_COVER);
}

static void compass_tape_draw_cb(lv_event_t *e) {
    lv_obj_t *obj = lv_event_get_target(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t coords;
    lv_obj_get_coords(obj, &coords);
    float cx = (coords.x1 + coords.x2) * 0.5f;
    float cy = (coords.y1 + coords.y2) * 0.5f;

    defender_palette_t pal = get_palette(g_ui.is_night);
    bool valid = g_ui.telem.imu_valid;
    float hdg = (valid && isfinite(g_ui.telem.heading_deg)) ? fmodf(g_ui.telem.heading_deg, 360.0f) : 0.0f;
    if (hdg < 0.0f) hdg += 360.0f;

    /* 46 px per 15 deg tick -> 3.0667 px/deg */
    const float px_per_deg = 46.0f / 15.0f;
    int center_tick = (int)floorf(hdg / 15.0f) * 15;
    static const char *kCards[8] = {"N","NE","E","SE","S","SW","W","NW"};

    lv_draw_line_dsc_t tld;
    lv_draw_line_dsc_init(&tld);
    tld.color = pal.muted;
    tld.width = 2;
    tld.opa   = valid ? LV_OPA_70 : LV_OPA_30;

    for (int step = -8; step <= 8; step++) {
        int raw_deg = center_tick + step * 15;
        float x = cx + ((float)raw_deg - hdg) * px_per_deg;
        if (x < coords.x1 + 22 || x > coords.x2 - 22) continue;
        int norm = ((raw_deg % 360) + 360) % 360;
        bool is_card = (norm % 45 == 0);
        char buf[12];
        if (is_card) {
            snprintf(buf, sizeof(buf), "%s", kCards[(norm / 45) % 8]);
            draw_centered_text(layer, x, cy, buf, &lv_font_montserrat_22,
                               pal.text, valid ? LV_OPA_COVER : LV_OPA_40);
        } else if (norm % 30 == 0) {
            snprintf(buf, sizeof(buf), "%d", norm);
            draw_centered_text(layer, x, cy, buf, &lv_font_montserrat_16,
                               pal.muted, valid ? LV_OPA_COVER : LV_OPA_40);
        } else {
            tld.p1.x = x; tld.p1.y = cy - 6.0f;
            tld.p2.x = x; tld.p2.y = cy + 6.0f;
            lv_draw_line(layer, &tld);
        }
    }

    /* Fixed center vertical indicator line + top downward pointer triangle */
    lv_draw_line_dsc_t ld;
    lv_draw_line_dsc_init(&ld);
    ld.p1.x = cx; ld.p1.y = (float)coords.y1;
    ld.p2.x = cx; ld.p2.y = (float)coords.y2;
    ld.color = pal.accent;
    ld.width = 3;
    ld.opa   = LV_OPA_COVER;
    lv_draw_line(layer, &ld);

    lv_draw_triangle_dsc_t td;
    lv_draw_triangle_dsc_init(&td);
    td.bg_color = pal.accent;
    td.bg_opa   = LV_OPA_COVER;
    td.p[0].x = cx - 7.0f; td.p[0].y = (float)coords.y1;
    td.p[1].x = cx + 7.0f; td.p[1].y = (float)coords.y1;
    td.p[2].x = cx;        td.p[2].y = (float)(coords.y1 + 9);
    lv_draw_triangle(layer, &td);
}

/* Custom Draw Callback: Page 2 Chassis Connector Lines & 4-Corner Tire Alert Halos */
static void chassis_diagram_draw_cb(lv_event_t *e) {
    lv_obj_t *obj = lv_event_get_target(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t c;
    lv_obj_get_coords(obj, &c);
    int32_t cx = (c.x1 + c.x2) / 2;
    int32_t front_y = c.y1 + 124;
    int32_t rear_y  = c.y1 + 382;

    defender_palette_t pal = get_palette(g_ui.is_night);

    draw_centered_text(layer, (float)cx, (float)(c.y1 + 12), "FRONT",
                       &lv_font_montserrat_12, pal.muted, LV_OPA_90);

    /* Subtle horizontal leader lines from corner cards to the 4 wheel arches + alert status bars */
    const int32_t ys[4] = { front_y, front_y, rear_y, rear_y };
    const bool is_left[4] = { true, false, true, false };
    for (int i = 0; i < 4; i++) {
        defender_alert_level_t st = defender_eval_tire_psi(g_ui.telem.tire_psi[i], g_ui.telem.tire_psi_valid[i]);
        lv_color_t col = (st == ALERT_CRITICAL) ? pal.red :
                         (st == ALERT_CAUTION)  ? pal.amber : pal.border;
        lv_draw_line_dsc_t ld;
        lv_draw_line_dsc_init(&ld);
        ld.color = col;
        ld.width = (st != ALERT_NORMAL) ? 3 : 2;
        ld.opa = (st != ALERT_NORMAL) ? LV_OPA_COVER : LV_OPA_70;
        if (is_left[i]) {
            ld.p1.x = (float)(c.x1 + 2);
            ld.p2.x = (float)(c.x1 + 24);
        } else {
            ld.p1.x = (float)(c.x2 - 24);
            ld.p2.x = (float)(c.x2 - 2);
        }
        ld.p1.y = (float)ys[i];
        ld.p2.y = (float)ys[i];
        lv_draw_line(layer, &ld);

        /* Subtle vertical wheel-arch accent bar beside each tire */
        lv_draw_rect_dsc_t wd;
        lv_draw_rect_dsc_init(&wd);
        wd.radius = 3;
        wd.bg_color = (st == ALERT_CRITICAL) ? pal.red :
                      (st == ALERT_CAUTION)  ? pal.amber : pal.accent;
        wd.bg_opa = (st != ALERT_NORMAL) ? LV_OPA_COVER : LV_OPA_50;
        int32_t bx = is_left[i] ? (c.x1 + 12) : (c.x2 - 18);
        lv_area_t ba = { bx, ys[i] - 28, bx + 6, ys[i] + 28 };
        lv_draw_rect(layer, &wd, &ba);
    }
}

/* =========================================================================
 * Timers
 * ========================================================================= */
static void cancel_timer(lv_timer_t **t) {
    if (t && *t) {
        lv_timer_delete(*t);
        *t = NULL;
    }
}

static void layout_flash_timer_cb(lv_timer_t *t) {
    (void)t;
    g_ui.layout_flash_timer = NULL;
    g_ui.layout_saved_flash = false;
    refresh_topbar();
}

static void thresh_flash_timer_cb(lv_timer_t *t) {
    (void)t;
    g_ui.thresh_flash_timer = NULL;
    g_ui.thresh_saved_flash = false;
    refresh_diagnostics();
}

static void zero_flash_timer_cb(lv_timer_t *t) {
    (void)t;
    g_ui.zero_flash_timer = NULL;
    g_ui.zero_flash = false;
    refresh_offroad();
}

static void ble_repair_flash_timer_cb(lv_timer_t *t) {
    (void)t;
    g_ui.ble_repair_flash_timer = NULL;
    g_ui.ble_repair_flash = false;
    refresh_topbar();
    refresh_diagnostics();
}

/* =========================================================================
 * Event Handlers
 * ========================================================================= */
static bool any_modal_open(void) {
    return g_ui.picker_open || g_ui.ota_modal_open || g_ui.cal_modal_open || g_ui.level_modal_open;
}

static bool handle_swipe_delta(int32_t dx, int32_t dy) {
    if (any_modal_open()) return false;
    if (abs(dx) > 90 && abs(dx) > abs(dy)) {
        int next = (g_ui.active_page + (dx < 0 ? 1 : -1) + 4) % 4;
        show_page(next);
        return true;
    }
    return false;
}

static void root_pointer_cb(lv_event_t *e) {
    lv_event_code_t code = lv_event_get_code(e);
    lv_indev_t *indev = lv_indev_active();
    if (!indev) return;
    lv_point_t pt;
    lv_indev_get_point(indev, &pt);

    if (code == LV_EVENT_PRESSED) {
        g_ui.swipe_consumed = false;
        if (any_modal_open()) {
            g_ui.swipe_tracking = false;
            return;
        }
        g_ui.swipe_tracking = true;
        g_ui.swipe_start = pt;
    } else if (code == LV_EVENT_RELEASED) {
        if (!g_ui.swipe_tracking) return;
        g_ui.swipe_tracking = false;
        if (handle_swipe_delta(pt.x - g_ui.swipe_start.x, pt.y - g_ui.swipe_start.y)) {
            g_ui.swipe_consumed = true;
        }
    }
}

static void nav_tab_cb(lv_event_t *e) {
    int idx = (int)(intptr_t)lv_event_get_user_data(e);
    show_page(idx);
}

static void night_btn_cb(lv_event_t *e) {
    (void)e;
    defender_toggle_night_single_tap(&g_ui.auto_dim_session, &g_ui.night_manual,
                                     g_ui.telem.ambient_lux, g_ui.prefs.lux_night_threshold);
    refresh_all();
}

static void save_layout_cb(lv_event_t *e) {
    (void)e;
    if (g_ui.layout_saved_flash) return; /* Disabled during 1400ms flash */
    cancel_timer(&g_ui.layout_flash_timer);
    g_ui.saved_layout = g_ui.layout;
    g_ui.layout_saved_flash = true;
    if (g_ui.cb.on_save_layout) g_ui.cb.on_save_layout(&g_ui.saved_layout);
    g_ui.layout_flash_timer = lv_timer_create(layout_flash_timer_cb, 1400, NULL);
    if (g_ui.layout_flash_timer) lv_timer_set_repeat_count(g_ui.layout_flash_timer, 1);
    refresh_all();
}

static void revert_layout_cb(lv_event_t *e) {
    (void)e;
    cancel_timer(&g_ui.layout_flash_timer);
    g_ui.layout = g_ui.saved_layout;
    g_ui.layout_saved_flash = false;
    refresh_all();
}

static void close_picker(void) {
    g_ui.picker_open = false;
    lv_obj_add_flag(g_ui.picker_backdrop, LV_OBJ_FLAG_HIDDEN);
}

static void open_picker(int slot_idx) {
    g_ui.picker_slot = slot_idx;
    g_ui.picker_open = true;

    char hbuf[40];
    snprintf(hbuf, sizeof(hbuf), "SELECT GAUGE FOR SLOT %d", slot_idx + 1);
    lv_label_set_text(g_ui.picker_heading, hbuf);

    defender_layout_config_t fac = defender_default_layout();
    bool differs = !defender_layouts_equal(&g_ui.layout, &fac) ||
                   !defender_layouts_equal(&g_ui.saved_layout, &fac);
    if (differs) lv_obj_remove_flag(g_ui.picker_factory_btn, LV_OBJ_FLAG_HIDDEN);
    else         lv_obj_add_flag(g_ui.picker_factory_btn, LV_OBJ_FLAG_HIDDEN);

    defender_palette_t pal = get_palette(g_ui.is_night);
    for (int i = 0; i < METRIC_COUNT; i++) {
        bool sel = (g_ui.layout.slots[slot_idx] == (defender_metric_id_t)i);
        lv_obj_set_style_border_color(g_ui.picker_items[i], sel ? pal.accent : pal.border, 0);
        lv_obj_set_style_bg_color(g_ui.picker_items[i], sel ? pal.accent_dim : pal.surface2, 0);
    }
    lv_obj_remove_flag(g_ui.picker_backdrop, LV_OBJ_FLAG_HIDDEN);
}

static void gauge_tile_cb(lv_event_t *e) {
    if (g_ui.swipe_consumed || g_ui.active_page != 0) {
        g_ui.swipe_consumed = false;
        return;
    }
    int slot_idx = (int)(intptr_t)lv_event_get_user_data(e);
    open_picker(slot_idx);
}

static void picker_backdrop_cb(lv_event_t *e) {
    if (lv_event_get_target(e) == g_ui.picker_backdrop) {
        close_picker();
    }
}

static void picker_close_cb(lv_event_t *e) {
    (void)e;
    close_picker();
}

static void picker_item_cb(lv_event_t *e) {
    int mid = (int)(intptr_t)lv_event_get_user_data(e);
    if (g_ui.picker_slot >= 0 && g_ui.picker_slot < DEFENDER_ONROAD_SLOT_COUNT) {
        cancel_timer(&g_ui.layout_flash_timer);
        g_ui.layout.slots[g_ui.picker_slot] = (defender_metric_id_t)mid;
        g_ui.layout_saved_flash = false;
    }
    close_picker();
    refresh_all();
}

static void picker_factory_cb(lv_event_t *e) {
    (void)e;
    cancel_timer(&g_ui.layout_flash_timer);
    g_ui.layout = defender_default_layout();
    g_ui.saved_layout = g_ui.layout;
    g_ui.layout_saved_flash = true;
    close_picker();
    if (g_ui.cb.on_save_layout) g_ui.cb.on_save_layout(&g_ui.saved_layout);
    g_ui.layout_flash_timer = lv_timer_create(layout_flash_timer_cb, 1400, NULL);
    if (g_ui.layout_flash_timer) lv_timer_set_repeat_count(g_ui.layout_flash_timer, 1);
    refresh_all();
}

static void refresh_level_modal(void) {
    char pbuf[24], rbuf[24], sbuf[64];
    float p = g_ui.level_target_pitch;
    float r = g_ui.level_target_roll;
    if (fabsf(p) < 0.05f)      snprintf(pbuf, sizeof(pbuf), "0.0\xC2\xB0 LEVEL");
    else if (p > 0.0f)         snprintf(pbuf, sizeof(pbuf), "+%.1f\xC2\xB0 UP", p);
    else                       snprintf(pbuf, sizeof(pbuf), "-%.1f\xC2\xB0 DN", fabsf(p));

    if (fabsf(r) < 0.05f)      snprintf(rbuf, sizeof(rbuf), "0.0\xC2\xB0 LEVEL");
    else if (r > 0.0f)         snprintf(rbuf, sizeof(rbuf), "+%.1f\xC2\xB0 R", r);
    else                       snprintf(rbuf, sizeof(rbuf), "-%.1f\xC2\xB0 L", fabsf(r));

    lv_label_set_text(g_ui.level_val_lbls[0], pbuf);
    lv_label_set_text(g_ui.level_val_lbls[1], rbuf);

    if (g_ui.telem.imu_valid) {
        snprintf(sbuf, sizeof(sbuf), "Live sensor: %+.1f\xC2\xB0 P  /  %+.1f\xC2\xB0 R",
                 g_ui.telem.pitch_deg, g_ui.telem.roll_deg);
    } else {
        snprintf(sbuf, sizeof(sbuf), "Live sensor: NO IMU");
    }
    lv_label_set_text(g_ui.level_sensor_lbl, sbuf);
}

static void zero_level_cb(lv_event_t *e) {
    (void)e;
    if (!g_ui.telem.imu_valid) return;
    g_ui.level_target_pitch = 0.0f;
    g_ui.level_target_roll  = 0.0f;
    g_ui.level_modal_open   = true;
    refresh_level_modal();
    lv_obj_remove_flag(g_ui.level_backdrop, LV_OBJ_FLAG_HIDDEN);
}

static void level_step_cb(lv_event_t *e) {
    int packed = (int)(intptr_t)lv_event_get_user_data(e);
    int axis = packed & 0x01; /* 0 = pitch, 1 = roll */
    float delta = (packed & 0x100) ? 0.5f : -0.5f;
    float *target = (axis == 0) ? &g_ui.level_target_pitch : &g_ui.level_target_roll;
    float next = roundf((*target + delta) * 2.0f) / 2.0f;
    if (next < -30.0f) next = -30.0f;
    if (next >  30.0f) next =  30.0f;
    if (fabsf(next) < 0.05f) next = 0.0f;
    *target = next;
    refresh_level_modal();
}

static void level_commit_offsets(float pitch_off, float roll_off) {
    cancel_timer(&g_ui.zero_flash_timer);
    g_ui.telem.pitch_zero_offset = pitch_off;
    g_ui.telem.roll_zero_offset  = roll_off;
    g_ui.level_modal_open = false;
    lv_obj_add_flag(g_ui.level_backdrop, LV_OBJ_FLAG_HIDDEN);
    g_ui.zero_flash = true;
    if (g_ui.cb.on_zero_level) {
        g_ui.cb.on_zero_level(pitch_off, roll_off);
    }
    g_ui.zero_flash_timer = lv_timer_create(zero_flash_timer_cb, 1400, NULL);
    if (g_ui.zero_flash_timer) lv_timer_set_repeat_count(g_ui.zero_flash_timer, 1);
    refresh_offroad();
}

static void level_apply_cb(lv_event_t *e) {
    (void)e;
    if (!g_ui.telem.imu_valid) return;
    level_commit_offsets(g_ui.telem.pitch_deg - g_ui.level_target_pitch,
                         g_ui.telem.roll_deg  - g_ui.level_target_roll);
}

static void level_clear_cb(lv_event_t *e) {
    (void)e;
    level_commit_offsets(0.0f, 0.0f);
}

static void level_cancel_cb(lv_event_t *e) {
    (void)e;
    g_ui.level_modal_open = false;
    lv_obj_add_flag(g_ui.level_backdrop, LV_OBJ_FLAG_HIDDEN);
}

static void level_backdrop_cb(lv_event_t *e) {
    if (lv_event_get_target(e) == g_ui.level_backdrop) {
        g_ui.level_modal_open = false;
        lv_obj_add_flag(g_ui.level_backdrop, LV_OBJ_FLAG_HIDDEN);
    }
}

static void dtc_scan_cb(lv_event_t *e) {
    (void)e;
    if (!g_ui.telem.obd_connected) {
        g_ui.dtc_disconnected_msg = true;
        refresh_diagnostics();
        return;
    }
    g_ui.dtc_disconnected_msg = false;
    g_ui.telem.dtc_scan_in_progress = true;
    if (g_ui.cb.on_scan_dtcs) g_ui.cb.on_scan_dtcs();
    refresh_diagnostics();
}

static void dtc_clear_cb(lv_event_t *e) {
    (void)e;
    if (!g_ui.telem.obd_connected) {
        g_ui.dtc_disconnected_msg = true;
        refresh_diagnostics();
        return;
    }
    g_ui.dtc_disconnected_msg = false;
    g_ui.telem.dtc_count = 0;
    g_ui.telem.dtc_scan_in_progress = false;
    if (g_ui.cb.on_clear_dtcs) g_ui.cb.on_clear_dtcs();
    refresh_diagnostics();
}

static void thresh_step_cb(lv_event_t *e) {
    int packed = (int)(intptr_t)lv_event_get_user_data(e);
    defender_thresh_id_t id = (defender_thresh_id_t)(packed & 0xFF);
    int dir = (packed & 0x100) ? 1 : -1;
    cancel_timer(&g_ui.thresh_flash_timer);
    g_ui.thresh_saved_flash = false;
    defender_step_thresh_value(&g_ui.thresholds, id, dir);
    refresh_all();
}

static void thresh_save_cb(lv_event_t *e) {
    (void)e;
    if (g_ui.thresh_saved_flash) return;
    cancel_timer(&g_ui.thresh_flash_timer);
    g_ui.saved_thresholds = g_ui.thresholds;
    g_ui.thresh_saved_flash = true;
    if (g_ui.cb.on_save_thresholds) g_ui.cb.on_save_thresholds(&g_ui.saved_thresholds);
    g_ui.thresh_flash_timer = lv_timer_create(thresh_flash_timer_cb, 1600, NULL);
    if (g_ui.thresh_flash_timer) lv_timer_set_repeat_count(g_ui.thresh_flash_timer, 1);
    refresh_all();
}

static void thresh_revert_cb(lv_event_t *e) {
    (void)e;
    cancel_timer(&g_ui.thresh_flash_timer);
    g_ui.thresholds = g_ui.saved_thresholds;
    g_ui.thresh_saved_flash = false;
    refresh_all();
}

static void thresh_factory_cb(lv_event_t *e) {
    (void)e;
    cancel_timer(&g_ui.thresh_flash_timer);
    g_ui.thresholds = defender_default_thresholds();
    g_ui.saved_thresholds = g_ui.thresholds;
    g_ui.thresh_saved_flash = true;
    if (g_ui.cb.on_save_thresholds) g_ui.cb.on_save_thresholds(&g_ui.saved_thresholds);
    g_ui.thresh_flash_timer = lv_timer_create(thresh_flash_timer_cb, 1600, NULL);
    if (g_ui.thresh_flash_timer) lv_timer_set_repeat_count(g_ui.thresh_flash_timer, 1);
    refresh_all();
}

static void autodim_toggle_cb(lv_event_t *e) {
    (void)e;
    g_ui.auto_dim_session = !g_ui.auto_dim_session;
    g_ui.prefs.auto_dim_enabled = g_ui.auto_dim_session;
    if (g_ui.cb.on_save_display_prefs) g_ui.cb.on_save_display_prefs(&g_ui.prefs);
    refresh_all();
}

static void clock24_toggle_cb(lv_event_t *e) {
    (void)e;
    g_ui.prefs.clock_24h = !g_ui.prefs.clock_24h;
    if (g_ui.cb.on_save_display_prefs) g_ui.cb.on_save_display_prefs(&g_ui.prefs);
    refresh_all();
}

static void compcal_open_cb(lv_event_t *e) {
    (void)e;
    g_ui.telem.mag_cal_accuracy = 1;
    g_ui.cal_modal_open = true;
    lv_obj_remove_flag(g_ui.cal_backdrop, LV_OBJ_FLAG_HIDDEN);
    if (g_ui.cb.on_start_compass_cal) g_ui.cb.on_start_compass_cal();
    refresh_diagnostics();
}

static void compcal_save_cb(lv_event_t *e) {
    (void)e;
    g_ui.telem.mag_cal_accuracy = 3;
    g_ui.cal_modal_open = false;
    lv_obj_add_flag(g_ui.cal_backdrop, LV_OBJ_FLAG_HIDDEN);
    if (g_ui.cb.on_save_compass_cal) g_ui.cb.on_save_compass_cal();
    refresh_diagnostics();
}

static void compcal_cancel_cb(lv_event_t *e) {
    (void)e;
    g_ui.cal_modal_open = false;
    lv_obj_add_flag(g_ui.cal_backdrop, LV_OBJ_FLAG_HIDDEN);
    refresh_diagnostics();
}

static void ota_toggle_cb(lv_event_t *e) {
    (void)e;
    g_ui.ota_enabled = !g_ui.ota_enabled;
    g_ui.ota_modal_open = g_ui.ota_enabled;
    if (g_ui.ota_modal_open) lv_obj_remove_flag(g_ui.ota_backdrop, LV_OBJ_FLAG_HIDDEN);
    else                     lv_obj_add_flag(g_ui.ota_backdrop, LV_OBJ_FLAG_HIDDEN);
    if (g_ui.cb.on_set_wifi_ota) g_ui.cb.on_set_wifi_ota(g_ui.ota_enabled);
    refresh_diagnostics();
}

static void ota_dismiss_cb(lv_event_t *e) {
    (void)e;
    g_ui.ota_modal_open = false;
    lv_obj_add_flag(g_ui.ota_backdrop, LV_OBJ_FLAG_HIDDEN);
}

static void ota_off_cb(lv_event_t *e) {
    (void)e;
    g_ui.ota_enabled = false;
    g_ui.ota_modal_open = false;
    lv_obj_add_flag(g_ui.ota_backdrop, LV_OBJ_FLAG_HIDDEN);
    if (g_ui.cb.on_set_wifi_ota) g_ui.cb.on_set_wifi_ota(false);
    refresh_diagnostics();
}

static void ble_repair_cb(lv_event_t *e) {
    (void)e;
    cancel_timer(&g_ui.ble_repair_flash_timer);
    g_ui.ble_repair_flash = true;
    g_ui.telem.obd_connected = false;
    g_ui.telem.dtc_scan_in_progress = false;
    if (g_ui.cb.on_forget_ble_bonds) g_ui.cb.on_forget_ble_bonds();
    g_ui.ble_repair_flash_timer = lv_timer_create(ble_repair_flash_timer_cb, 2000, NULL);
    if (g_ui.ble_repair_flash_timer) lv_timer_set_repeat_count(g_ui.ble_repair_flash_timer, 1);
    refresh_topbar();
    refresh_diagnostics();
}

/* =========================================================================
 * Widget Helpers
 * ========================================================================= */
static lv_obj_t *make_box(lv_obj_t *parent, int32_t w, int32_t h) {
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_size(o, w, h);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_add_flag(o, LV_OBJ_FLAG_EVENT_BUBBLE);
    return o;
}

static lv_obj_t *make_btn(lv_obj_t *parent, const char *text, const lv_font_t *font,
                          lv_event_cb_t cb, void *ud, lv_obj_t **out_lbl) {
    lv_obj_t *b = lv_button_create(parent);
    lv_obj_remove_style_all(b);
    lv_obj_set_style_radius(b, 10, 0);
    lv_obj_set_style_border_width(b, 2, 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_set_layout(b, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(b, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(b, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    if (cb) lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, ud);

    lv_obj_t *l = lv_label_create(b);
    lv_label_set_text(l, text);
    lv_obj_set_style_text_font(l, font, 0);
    if (out_lbl) *out_lbl = l;
    return b;
}

static lv_obj_t *make_toggle_btn(lv_obj_t *parent, const char *text, lv_event_cb_t cb,
                                 lv_obj_t **out_dot, lv_obj_t **out_lbl) {
    lv_obj_t *b = lv_button_create(parent);
    lv_obj_remove_style_all(b);
    lv_obj_set_style_radius(b, 10, 0);
    lv_obj_set_style_border_width(b, 2, 0);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_ver(b, 12, 0);
    lv_obj_set_style_pad_hor(b, 6, 0);
    lv_obj_set_style_pad_column(b, 7, 0);
    lv_obj_set_layout(b, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(b, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(b, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_flex_grow(b, 1);
    if (cb) lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, NULL);

    lv_obj_t *dot = make_box(b, 10, 10);
    lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_border_width(dot, 2, 0);

    lv_obj_t *l = lv_label_create(b);
    lv_label_set_text(l, text);
    lv_obj_set_style_text_font(l, &lv_font_montserrat_14, 0);
    if (out_dot) *out_dot = dot;
    if (out_lbl) *out_lbl = l;
    return b;
}

/* =========================================================================
 * UI Construction (1280 x 800 Landscape)
 * ========================================================================= */
static void build_topbar(void) {
    g_ui.topbar = make_box(g_ui.root, DEFENDER_DISP_HOR_RES, 108);
    lv_obj_set_pos(g_ui.topbar, 0, 0);
    lv_obj_set_style_bg_opa(g_ui.topbar, LV_OPA_COVER, 0);
    lv_obj_set_style_border_side(g_ui.topbar, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_border_width(g_ui.topbar, 1, 0);
    lv_obj_set_style_pad_hor(g_ui.topbar, 16, 0);
    lv_obj_set_layout(g_ui.topbar, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(g_ui.topbar, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(g_ui.topbar, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    /* Left: Brand */
    lv_obj_t *brand = make_box(g_ui.topbar, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_layout(brand, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(brand, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(brand, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(brand, 10, 0);

    g_ui.brand_label = lv_label_create(brand);
    lv_label_set_text(g_ui.brand_label, "DEFENDER");
    lv_obj_set_style_text_font(g_ui.brand_label, &lv_font_montserrat_22, 0);
    lv_obj_set_style_text_letter_space(g_ui.brand_label, 2, 0);

    g_ui.brand_pill = make_box(brand, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_radius(g_ui.brand_pill, 5, 0);
    lv_obj_set_style_border_width(g_ui.brand_pill, 1, 0);
    lv_obj_set_style_bg_opa(g_ui.brand_pill, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_ver(g_ui.brand_pill, 4, 0);
    lv_obj_set_style_pad_hor(g_ui.brand_pill, 9, 0);
    g_ui.brand_pill_lbl = lv_label_create(g_ui.brand_pill);
    lv_label_set_text(g_ui.brand_pill_lbl, "P400");
    lv_obj_set_style_text_font(g_ui.brand_pill_lbl, &lv_font_montserrat_14, 0);

    /* Center: 4 Nav Tabs */
    g_ui.nav_box = make_box(g_ui.topbar, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_radius(g_ui.nav_box, 12, 0);
    lv_obj_set_style_border_width(g_ui.nav_box, 1, 0);
    lv_obj_set_style_bg_opa(g_ui.nav_box, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(g_ui.nav_box, 6, 0);
    lv_obj_set_style_pad_column(g_ui.nav_box, 4, 0);
    lv_obj_set_layout(g_ui.nav_box, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(g_ui.nav_box, LV_FLEX_FLOW_ROW);

    static const char *kTabNames[4] = {"ON ROAD", "OFF ROAD", "CHASSIS", "DIAGNOSTICS"};
    for (int i = 0; i < 4; i++) {
        g_ui.nav_tabs[i] = make_btn(g_ui.nav_box, kTabNames[i], &lv_font_montserrat_16,
                                    nav_tab_cb, (void *)(intptr_t)i, &g_ui.nav_tab_lbls[i]);
        lv_obj_set_style_radius(g_ui.nav_tabs[i], 9, 0);
        lv_obj_set_style_border_width(g_ui.nav_tabs[i], 0, 0);
        lv_obj_set_style_pad_ver(g_ui.nav_tabs[i], 19, 0);
        lv_obj_set_style_pad_hor(g_ui.nav_tabs[i], 13, 0);
    }

    /* Right: Clock + Contextual Save Bar OR (OBDLink + Day/Night) */
    lv_obj_t *right = make_box(g_ui.topbar, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_layout(right, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(right, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(right, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(right, 10, 0);

    g_ui.clock_box = make_box(right, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_radius(g_ui.clock_box, 8, 0);
    lv_obj_set_style_border_width(g_ui.clock_box, 0, 0);
    lv_obj_set_style_bg_opa(g_ui.clock_box, LV_OPA_TRANSP, 0);
    lv_obj_set_style_pad_ver(g_ui.clock_box, 15, 0);
    lv_obj_set_style_pad_hor(g_ui.clock_box, 14, 0);
    g_ui.clock_lbl = lv_label_create(g_ui.clock_box);
    lv_label_set_text(g_ui.clock_lbl, "--:--");
    lv_obj_set_style_text_font(g_ui.clock_lbl, &lv_font_montserrat_20, 0);

    /* Contextual Save Group (hidden by default) */
    g_ui.save_layout_group = make_box(right, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_layout(g_ui.save_layout_group, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(g_ui.save_layout_group, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(g_ui.save_layout_group, 8, 0);
    lv_obj_add_flag(g_ui.save_layout_group, LV_OBJ_FLAG_HIDDEN);

    g_ui.save_layout_btn = make_btn(g_ui.save_layout_group, "SAVE DEFAULT", &lv_font_montserrat_16,
                                    save_layout_cb, NULL, &g_ui.save_layout_lbl);
    lv_obj_set_style_pad_ver(g_ui.save_layout_btn, 15, 0);
    lv_obj_set_style_pad_hor(g_ui.save_layout_btn, 15, 0);

    g_ui.revert_layout_btn = make_btn(g_ui.save_layout_group, "REVERT", &lv_font_montserrat_16,
                                      revert_layout_cb, NULL, &g_ui.revert_layout_lbl);
    lv_obj_set_style_pad_ver(g_ui.revert_layout_btn, 15, 0);
    lv_obj_set_style_pad_hor(g_ui.revert_layout_btn, 15, 0);

    /* Normal BLE Status Pill */
    g_ui.obd_box = make_box(right, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_radius(g_ui.obd_box, 10, 0);
    lv_obj_set_style_border_width(g_ui.obd_box, 1, 0);
    lv_obj_set_style_bg_opa(g_ui.obd_box, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_ver(g_ui.obd_box, 17, 0);
    lv_obj_set_style_pad_hor(g_ui.obd_box, 12, 0);
    lv_obj_set_style_pad_column(g_ui.obd_box, 7, 0);
    lv_obj_set_layout(g_ui.obd_box, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(g_ui.obd_box, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(g_ui.obd_box, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    g_ui.obd_dot = make_box(g_ui.obd_box, 10, 10);
    lv_obj_set_style_radius(g_ui.obd_dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(g_ui.obd_dot, LV_OPA_COVER, 0);

    g_ui.obd_lbl = lv_label_create(g_ui.obd_box);
    lv_label_set_text(g_ui.obd_lbl, "OBD-II");
    lv_obj_set_style_text_font(g_ui.obd_lbl, &lv_font_montserrat_16, 0);

    /* Day/Night Button */
    g_ui.night_btn = make_btn(right, "DAY", &lv_font_montserrat_16,
                              night_btn_cb, NULL, &g_ui.night_lbl);
    lv_obj_set_style_border_width(g_ui.night_btn, 1, 0);
    lv_obj_set_style_pad_ver(g_ui.night_btn, 18, 0);
    lv_obj_set_style_pad_hor(g_ui.night_btn, 16, 0);
}

static void build_page_onroad(void) {
    lv_obj_t *p = make_box(g_ui.root, DEFENDER_DISP_HOR_RES, DEFENDER_DISP_VER_RES - 108);
    lv_obj_set_pos(p, 0, 108);
    lv_obj_set_style_pad_ver(p, 10, 0);
    lv_obj_set_style_pad_hor(p, 12, 0);
    g_ui.pages[0] = p;

    /* 3x2 grid: 1256 x 672 inner -> tile 412 x 331, gap 10 */
    const int32_t tw = 412, th = 331, gap = 10;
    for (int i = 0; i < DEFENDER_ONROAD_SLOT_COUNT; i++) {
        int col = i % 3;
        int row = i / 3;
        lv_obj_t *tile = make_box(p, tw, th);
        lv_obj_set_pos(tile, col * (tw + gap), row * (th + gap));
        lv_obj_set_style_radius(tile, 14, 0);
        lv_obj_set_style_border_width(tile, 1, 0);
        lv_obj_set_style_bg_opa(tile, LV_OPA_COVER, 0);
        lv_obj_set_style_pad_top(tile, 8, 0);
        lv_obj_set_style_pad_bottom(tile, 6, 0);
        lv_obj_set_style_pad_hor(tile, 12, 0);
        lv_obj_add_flag(tile, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(tile, gauge_tile_cb, LV_EVENT_CLICKED, (void *)(intptr_t)i);
        g_ui.gauge_tiles[i] = tile;

        /* Top-right unsaved dirty dot */
        lv_obj_t *dot = make_box(tile, 9, 9);
        lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
        lv_obj_align(dot, LV_ALIGN_TOP_RIGHT, 2, 2);
        lv_obj_add_flag(dot, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(dot, LV_OBJ_FLAG_IGNORE_LAYOUT);
        g_ui.gauge_dirty_dots[i] = dot;

        /* Centered Title */
        lv_obj_t *title = lv_label_create(tile);
        lv_obj_set_style_text_font(title, &lv_font_montserrat_24, 0);
        lv_obj_set_style_text_letter_space(title, 1, 0);
        lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 0);
        g_ui.gauge_titles[i] = title;

        /* Analog Dial Vector Surface (246 x 246) */
        lv_obj_t *dial = make_box(tile, 246, 246);
        lv_obj_align(dial, LV_ALIGN_CENTER, 0, -2);
        lv_obj_remove_flag(dial, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(dial, dial_draw_post_cb, LV_EVENT_DRAW_POST, (void *)(intptr_t)i);
        g_ui.gauge_dials[i] = dial;

        /* Bottom Status Row */
        lv_obj_t *ftr = make_box(tile, tw - 28, 30);
        lv_obj_align(ftr, LV_ALIGN_BOTTOM_MID, 0, 0);
        lv_obj_set_style_border_side(ftr, LV_BORDER_SIDE_TOP, 0);
        lv_obj_set_style_border_width(ftr, 1, 0);
        lv_obj_set_style_pad_top(ftr, 4, 0);
        lv_obj_set_layout(ftr, LV_LAYOUT_FLEX);
        lv_obj_set_flex_flow(ftr, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(ftr, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        g_ui.gauge_footers[i] = ftr;

        lv_obj_t *badge = make_box(ftr, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
        lv_obj_set_style_radius(badge, 5, 0);
        lv_obj_set_style_border_width(badge, 0, 0);
        lv_obj_set_style_bg_opa(badge, LV_OPA_TRANSP, 0);
        lv_obj_set_style_pad_ver(badge, 3, 0);
        lv_obj_set_style_pad_hor(badge, 9, 0);
        lv_obj_t *bl = lv_label_create(badge);
        lv_obj_set_style_text_font(bl, &lv_font_montserrat_14, 0);
        g_ui.gauge_badges[i] = badge;
        g_ui.gauge_badge_lbls[i] = bl;

        lv_obj_t *src = make_box(ftr, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
        lv_obj_set_style_radius(src, 4, 0);
        lv_obj_set_style_border_width(src, 1, 0);
        lv_obj_set_style_bg_opa(src, LV_OPA_TRANSP, 0);
        lv_obj_set_style_pad_ver(src, 3, 0);
        lv_obj_set_style_pad_hor(src, 7, 0);
        lv_obj_t *sl = lv_label_create(src);
        lv_obj_set_style_text_font(sl, &lv_font_montserrat_12, 0);
        g_ui.gauge_srcs[i] = src;
        g_ui.gauge_src_lbls[i] = sl;
    }
}

static void build_page_offroad(void) {
    lv_obj_t *p = make_box(g_ui.root, DEFENDER_DISP_HOR_RES, DEFENDER_DISP_VER_RES - 108);
    lv_obj_set_pos(p, 0, 108);
    lv_obj_set_style_pad_ver(p, 10, 0);
    lv_obj_set_style_pad_hor(p, 12, 0);
    lv_obj_add_flag(p, LV_OBJ_FLAG_HIDDEN);
    g_ui.pages[1] = p;

    /* Upper area: 1256 x 616 (Left 646px horizon panel, gap 12px, Right 598px) */
    g_ui.horizon_panel = make_box(p, 646, 616);
    lv_obj_set_pos(g_ui.horizon_panel, 0, 0);
    lv_obj_set_style_radius(g_ui.horizon_panel, 14, 0);
    lv_obj_set_style_border_width(g_ui.horizon_panel, 1, 0);
    lv_obj_set_style_bg_opa(g_ui.horizon_panel, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_top(g_ui.horizon_panel, 8, 0);
    lv_obj_set_style_pad_bottom(g_ui.horizon_panel, 10, 0);
    lv_obj_set_style_pad_hor(g_ui.horizon_panel, 14, 0);

    /* Artificial Horizon Container (488 x 488 centered at top) */
    g_ui.horizon_outer = make_box(g_ui.horizon_panel, 488, 488);
    lv_obj_align(g_ui.horizon_outer, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_add_event_cb(g_ui.horizon_outer, horizon_outer_main_cb, LV_EVENT_DRAW_MAIN, NULL);
    lv_obj_add_event_cb(g_ui.horizon_outer, horizon_outer_draw_cb, LV_EVENT_DRAW_POST, NULL);

    /* Circular Clipped Inner Sky/Ground Sphere (348 x 348, r = 174) */
    g_ui.horizon_clip = make_box(g_ui.horizon_outer, 348, 348);
    lv_obj_align(g_ui.horizon_clip, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_style_radius(g_ui.horizon_clip, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_clip_corner(g_ui.horizon_clip, true, 0);
    lv_obj_set_style_bg_opa(g_ui.horizon_clip, LV_OPA_COVER, 0);
    lv_obj_add_event_cb(g_ui.horizon_clip, horizon_clip_draw_cb, LV_EVENT_DRAW_POST, NULL);

    /* Bottom Attitude Readouts Row (PITCH | ROLL | ZERO LEVEL) */
    lv_obj_t *att_row = make_box(g_ui.horizon_panel, 614, 96);
    lv_obj_align(att_row, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_set_layout(att_row, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(att_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(att_row, 10, 0);

    /* PITCH Box */
    g_ui.pitch_box = make_box(att_row, 0, 96);
    lv_obj_set_flex_grow(g_ui.pitch_box, 10);
    lv_obj_set_style_radius(g_ui.pitch_box, 12, 0);
    lv_obj_set_style_border_width(g_ui.pitch_box, 2, 0);
    lv_obj_set_style_bg_opa(g_ui.pitch_box, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_ver(g_ui.pitch_box, 8, 0);
    lv_obj_set_style_pad_hor(g_ui.pitch_box, 12, 0);

    g_ui.pitch_hdr_lbl = lv_label_create(g_ui.pitch_box);
    lv_label_set_text(g_ui.pitch_hdr_lbl, "PITCH");
    lv_obj_set_style_text_font(g_ui.pitch_hdr_lbl, &lv_font_montserrat_14, 0);
    lv_obj_align(g_ui.pitch_hdr_lbl, LV_ALIGN_TOP_LEFT, 0, 0);

    g_ui.pitch_dir_lbl = lv_label_create(g_ui.pitch_box);
    lv_label_set_text(g_ui.pitch_dir_lbl, "LEVEL");
    lv_obj_set_style_text_font(g_ui.pitch_dir_lbl, &lv_font_montserrat_14, 0);
    lv_obj_align(g_ui.pitch_dir_lbl, LV_ALIGN_TOP_RIGHT, 0, 0);

    g_ui.pitch_val_lbl = lv_label_create(g_ui.pitch_box);
    lv_label_set_text(g_ui.pitch_val_lbl, "0\xC2\xB0");
    lv_obj_set_style_text_font(g_ui.pitch_val_lbl, &lv_font_montserrat_46, 0);
    lv_obj_align(g_ui.pitch_val_lbl, LV_ALIGN_BOTTOM_LEFT, 0, 2);

    /* ROLL Box */
    g_ui.roll_box = make_box(att_row, 0, 96);
    lv_obj_set_flex_grow(g_ui.roll_box, 10);
    lv_obj_set_style_radius(g_ui.roll_box, 12, 0);
    lv_obj_set_style_border_width(g_ui.roll_box, 2, 0);
    lv_obj_set_style_bg_opa(g_ui.roll_box, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_ver(g_ui.roll_box, 8, 0);
    lv_obj_set_style_pad_hor(g_ui.roll_box, 12, 0);

    g_ui.roll_hdr_lbl = lv_label_create(g_ui.roll_box);
    lv_label_set_text(g_ui.roll_hdr_lbl, "ROLL");
    lv_obj_set_style_text_font(g_ui.roll_hdr_lbl, &lv_font_montserrat_14, 0);
    lv_obj_align(g_ui.roll_hdr_lbl, LV_ALIGN_TOP_LEFT, 0, 0);

    g_ui.roll_dir_lbl = lv_label_create(g_ui.roll_box);
    lv_label_set_text(g_ui.roll_dir_lbl, "LEVEL");
    lv_obj_set_style_text_font(g_ui.roll_dir_lbl, &lv_font_montserrat_14, 0);
    lv_obj_align(g_ui.roll_dir_lbl, LV_ALIGN_TOP_RIGHT, 0, 0);

    g_ui.roll_val_lbl = lv_label_create(g_ui.roll_box);
    lv_label_set_text(g_ui.roll_val_lbl, "0\xC2\xB0");
    lv_obj_set_style_text_font(g_ui.roll_val_lbl, &lv_font_montserrat_46, 0);
    lv_obj_align(g_ui.roll_val_lbl, LV_ALIGN_BOTTOM_LEFT, 0, 2);

    /* SET LEVEL Button (opens Horizon Calibration modal) */
    g_ui.zero_btn = make_btn(att_row, "SET LEVEL", &lv_font_montserrat_18,
                             zero_level_cb, NULL, &g_ui.zero_btn_lbl);
    lv_obj_set_height(g_ui.zero_btn, 96);
    lv_obj_set_flex_grow(g_ui.zero_btn, 7);
    lv_obj_set_style_radius(g_ui.zero_btn, 10, 0);
    lv_obj_set_style_border_width(g_ui.zero_btn, 1, 0);
    lv_obj_set_style_text_align(g_ui.zero_btn_lbl, LV_TEXT_ALIGN_CENTER, 0);

    /* Right Column (598 x 616): Top 346px Compass/GPS/Elev, gap 12, Bottom 258px Stress Markers */
    g_ui.compass_card = make_box(p, 598, 346);
    lv_obj_set_pos(g_ui.compass_card, 658, 0);
    lv_obj_set_style_radius(g_ui.compass_card, 14, 0);
    lv_obj_set_style_border_width(g_ui.compass_card, 1, 0);
    lv_obj_set_style_bg_opa(g_ui.compass_card, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_ver(g_ui.compass_card, 12, 0);
    lv_obj_set_style_pad_hor(g_ui.compass_card, 16, 0);
    lv_obj_set_layout(g_ui.compass_card, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(g_ui.compass_card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(g_ui.compass_card, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);

    /* Row 1: COMPASS */
    g_ui.compass_row = make_box(g_ui.compass_card, 562, 68);
    lv_obj_set_style_radius(g_ui.compass_row, 10, 0);
    lv_obj_set_style_border_width(g_ui.compass_row, 1, 0);
    lv_obj_set_style_bg_opa(g_ui.compass_row, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_hor(g_ui.compass_row, 14, 0);

    g_ui.compass_title_lbl = lv_label_create(g_ui.compass_row);
    lv_label_set_text(g_ui.compass_title_lbl, "COMPASS\nMAGNETIC");
    lv_obj_set_style_text_font(g_ui.compass_title_lbl, &lv_font_montserrat_14, 0);
    lv_obj_align(g_ui.compass_title_lbl, LV_ALIGN_LEFT_MID, 0, 0);

    g_ui.compass_val_lbl = lv_label_create(g_ui.compass_row);
    lv_label_set_text(g_ui.compass_val_lbl, "NW 315\xC2\xB0");
    lv_obj_set_style_text_font(g_ui.compass_val_lbl, &lv_font_montserrat_42, 0);
    lv_obj_align(g_ui.compass_val_lbl, LV_ALIGN_RIGHT_MID, 0, 0);

    /* Row 2: Sliding Compass Tape (54 px) */
    g_ui.compass_tape = make_box(g_ui.compass_card, 562, 54);
    lv_obj_set_style_radius(g_ui.compass_tape, 10, 0);
    lv_obj_set_style_border_width(g_ui.compass_tape, 1, 0);
    lv_obj_set_style_bg_opa(g_ui.compass_tape, LV_OPA_COVER, 0);
    lv_obj_set_style_clip_corner(g_ui.compass_tape, true, 0);
    lv_obj_add_event_cb(g_ui.compass_tape, compass_tape_draw_cb, LV_EVENT_DRAW_POST, NULL);

    /* Row 3: GPS HEADING */
    g_ui.gps_hdg_row = make_box(g_ui.compass_card, 562, 68);
    lv_obj_set_style_radius(g_ui.gps_hdg_row, 10, 0);
    lv_obj_set_style_border_width(g_ui.gps_hdg_row, 1, 0);
    lv_obj_set_style_bg_opa(g_ui.gps_hdg_row, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_hor(g_ui.gps_hdg_row, 14, 0);

    g_ui.gps_hdg_title_lbl = lv_label_create(g_ui.gps_hdg_row);
    lv_label_set_text(g_ui.gps_hdg_title_lbl, "GPS HEADING");
    lv_obj_set_style_text_font(g_ui.gps_hdg_title_lbl, &lv_font_montserrat_16, 0);
    lv_obj_align(g_ui.gps_hdg_title_lbl, LV_ALIGN_TOP_LEFT, 0, 12);

    g_ui.gps_hdg_sub_lbl = lv_label_create(g_ui.gps_hdg_row);
    lv_label_set_text(g_ui.gps_hdg_sub_lbl, "GPS COURSE");
    lv_obj_set_style_text_font(g_ui.gps_hdg_sub_lbl, &lv_font_montserrat_12, 0);
    lv_obj_align(g_ui.gps_hdg_sub_lbl, LV_ALIGN_BOTTOM_LEFT, 0, -12);

    g_ui.gps_hdg_val_lbl = lv_label_create(g_ui.gps_hdg_row);
    lv_label_set_text(g_ui.gps_hdg_val_lbl, "NW 318\xC2\xB0");
    lv_obj_set_style_text_font(g_ui.gps_hdg_val_lbl, &lv_font_montserrat_42, 0);
    lv_obj_align(g_ui.gps_hdg_val_lbl, LV_ALIGN_RIGHT_MID, 0, 0);

    /* Row 4: ELEVATION */
    g_ui.elev_row = make_box(g_ui.compass_card, 562, 68);
    lv_obj_set_style_radius(g_ui.elev_row, 10, 0);
    lv_obj_set_style_border_width(g_ui.elev_row, 1, 0);
    lv_obj_set_style_bg_opa(g_ui.elev_row, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_hor(g_ui.elev_row, 14, 0);

    g_ui.elev_title_lbl = lv_label_create(g_ui.elev_row);
    lv_label_set_text(g_ui.elev_title_lbl, "ELEVATION\nGPS ALTITUDE");
    lv_obj_set_style_text_font(g_ui.elev_title_lbl, &lv_font_montserrat_14, 0);
    lv_obj_align(g_ui.elev_title_lbl, LV_ALIGN_LEFT_MID, 0, 0);

    g_ui.elev_val_lbl = lv_label_create(g_ui.elev_row);
    lv_label_set_text(g_ui.elev_val_lbl, "4,820 FT");
    lv_obj_set_style_text_font(g_ui.elev_val_lbl, &lv_font_montserrat_42, 0);
    lv_obj_align(g_ui.elev_val_lbl, LV_ALIGN_RIGHT_MID, 0, 0);

    /* Bottom Right Card: Trail Thermal & Stress Markers (598 x 258) */
    g_ui.stress_card = make_box(p, 598, 258);
    lv_obj_set_pos(g_ui.stress_card, 658, 358);
    lv_obj_set_style_radius(g_ui.stress_card, 14, 0);
    lv_obj_set_style_border_width(g_ui.stress_card, 1, 0);
    lv_obj_set_style_bg_opa(g_ui.stress_card, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_ver(g_ui.stress_card, 12, 0);
    lv_obj_set_style_pad_hor(g_ui.stress_card, 16, 0);

    g_ui.stress_title_lbl = lv_label_create(g_ui.stress_card);
    lv_label_set_text(g_ui.stress_title_lbl, "TRAIL THERMAL & STRESS MARKERS");
    lv_obj_set_style_text_font(g_ui.stress_title_lbl, &lv_font_montserrat_16, 0);
    lv_obj_align(g_ui.stress_title_lbl, LV_ALIGN_TOP_LEFT, 0, 0);

    for (int i = 0; i < 4; i++) {
        int c = i % 2, r = i / 2;
        lv_obj_t *mt = make_box(g_ui.stress_card, 277, 94);
        lv_obj_set_pos(mt, c * 285, 28 + r * 102);
        lv_obj_set_style_radius(mt, 10, 0);
        lv_obj_set_style_border_width(mt, 2, 0);
        lv_obj_set_style_bg_opa(mt, LV_OPA_COVER, 0);
        lv_obj_set_style_pad_ver(mt, 8, 0);
        lv_obj_set_style_pad_hor(mt, 14, 0);

        lv_obj_t *nl = lv_label_create(mt);
        lv_label_set_text(nl, defender_get_metric_meta(kStressMetrics[i])->short_label);
        lv_obj_set_style_text_font(nl, &lv_font_montserrat_14, 0);
        lv_obj_align(nl, LV_ALIGN_TOP_LEFT, 0, 0);

        lv_obj_t *vl = lv_label_create(mt);
        lv_obj_set_style_text_font(vl, &lv_font_montserrat_36, 0);
        lv_obj_align(vl, LV_ALIGN_BOTTOM_LEFT, 0, 0);

        g_ui.stress_tiles[i]     = mt;
        g_ui.stress_name_lbls[i] = nl;
        g_ui.stress_val_lbls[i]  = vl;
    }

    /* Full-width bottom GPS footer bar (1256 x 46) */
    g_ui.gps_footer = make_box(p, 1256, 46);
    lv_obj_set_pos(g_ui.gps_footer, 0, 626);
    lv_obj_set_style_radius(g_ui.gps_footer, 10, 0);
    lv_obj_set_style_border_width(g_ui.gps_footer, 1, 0);
    lv_obj_set_style_bg_opa(g_ui.gps_footer, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_hor(g_ui.gps_footer, 20, 0);

    lv_obj_t *fix_grp = make_box(g_ui.gps_footer, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_align(fix_grp, LV_ALIGN_LEFT_MID, 0, 0);
    lv_obj_set_layout(fix_grp, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(fix_grp, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(fix_grp, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(fix_grp, 8, 0);

    g_ui.gps_fix_dot = make_box(fix_grp, 10, 10);
    lv_obj_set_style_radius(g_ui.gps_fix_dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(g_ui.gps_fix_dot, LV_OPA_COVER, 0);

    g_ui.gps_fix_lbl = lv_label_create(fix_grp);
    lv_obj_set_style_text_font(g_ui.gps_fix_lbl, &lv_font_montserrat_16, 0);

    g_ui.gps_coords_lbl = lv_label_create(g_ui.gps_footer);
    lv_obj_set_style_text_font(g_ui.gps_coords_lbl, &lv_font_montserrat_20, 0);
    lv_obj_align(g_ui.gps_coords_lbl, LV_ALIGN_CENTER, 0, 0);

    g_ui.gps_speed_lbl = lv_label_create(g_ui.gps_footer);
    lv_obj_set_style_text_font(g_ui.gps_speed_lbl, &lv_font_montserrat_16, 0);
    lv_obj_align(g_ui.gps_speed_lbl, LV_ALIGN_RIGHT_MID, 0, 0);
}

static void build_page_chassis(void) {
    lv_obj_t *p = make_box(g_ui.root, DEFENDER_DISP_HOR_RES, DEFENDER_DISP_VER_RES - 108);
    lv_obj_set_pos(p, 0, 108);
    lv_obj_set_style_pad_ver(p, 10, 0);
    lv_obj_set_style_pad_hor(p, 12, 0);
    lv_obj_add_flag(p, LV_OBJ_FLAG_HIDDEN);
    g_ui.pages[2] = p;

    /* Left Card: 4-Corner TPMS + Air Springs + Top-Down Defender Wireframe (764 x 672) */
    g_ui.chassis_veh_card = make_box(p, 764, 672);
    lv_obj_set_pos(g_ui.chassis_veh_card, 0, 0);
    lv_obj_set_style_radius(g_ui.chassis_veh_card, 14, 0);
    lv_obj_set_style_border_width(g_ui.chassis_veh_card, 1, 0);
    lv_obj_set_style_bg_opa(g_ui.chassis_veh_card, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(g_ui.chassis_veh_card, 16, 0);

    g_ui.chassis_veh_hdr = lv_label_create(g_ui.chassis_veh_card);
    lv_label_set_text(g_ui.chassis_veh_hdr, "4-CORNER TPMS, AIR SPRINGS & WHEEL SPEEDS");
    lv_obj_set_style_text_font(g_ui.chassis_veh_hdr, &lv_font_montserrat_16, 0);
    lv_obj_align(g_ui.chassis_veh_hdr, LV_ALIGN_TOP_LEFT, 0, 0);

    g_ui.chassis_veh_sub = lv_label_create(g_ui.chassis_veh_card);
    lv_label_set_text(g_ui.chassis_veh_sub, "JLR M22 LIVE");
    lv_obj_set_style_text_font(g_ui.chassis_veh_sub, &lv_font_montserrat_12, 0);
    lv_obj_align(g_ui.chassis_veh_sub, LV_ALIGN_TOP_RIGHT, 0, 3);

    /* Center Top-Down Tasman Blue + Fuji White Roof L663 Defender 110 (252 x 510 canvas centered inside 732 x 640) */
    g_ui.chassis_diagram = make_box(g_ui.chassis_veh_card, 252, 510);
    lv_obj_set_pos(g_ui.chassis_diagram, 240, 74);
    lv_obj_add_event_cb(g_ui.chassis_diagram, chassis_diagram_draw_cb, LV_EVENT_DRAW_MAIN, NULL);

    g_ui.chassis_veh_img = lv_image_create(g_ui.chassis_diagram);
    if (g_ui.topdown_buf != NULL) {
        lv_image_set_src(g_ui.chassis_veh_img, &g_ui.topdown_dsc);
    }
    lv_obj_align(g_ui.chassis_veh_img, LV_ALIGN_CENTER, 0, 12);

    static const char *kCornerNames[4] = { "FRONT LEFT", "FRONT RIGHT", "REAR LEFT", "REAR RIGHT" };
    const int32_t cx_pos[4] = { 0, 492, 0, 492 };
    const int32_t cy_pos[4] = { 76, 76, 354, 354 };
    for (int i = 0; i < 4; i++) {
        lv_obj_t *cc = make_box(g_ui.chassis_veh_card, 240, 232);
        lv_obj_set_pos(cc, cx_pos[i], cy_pos[i]);
        lv_obj_set_style_radius(cc, 12, 0);
        lv_obj_set_style_border_width(cc, 1, 0);
        lv_obj_set_style_bg_opa(cc, LV_OPA_COVER, 0);
        lv_obj_set_style_pad_all(cc, 14, 0);
        g_ui.chassis_corner_cards[i] = cc;

        lv_obj_t *ct = lv_label_create(cc);
        lv_label_set_text(ct, kCornerNames[i]);
        lv_obj_set_style_text_font(ct, &lv_font_montserrat_14, 0);
        lv_obj_align(ct, LV_ALIGN_TOP_LEFT, 0, 0);
        g_ui.chassis_corner_titles[i] = ct;

        lv_obj_t *ws = lv_label_create(cc);
        lv_label_set_text(ws, "-- MPH");
        lv_obj_set_style_text_font(ws, &lv_font_montserrat_14, 0);
        lv_obj_align(ws, LV_ALIGN_TOP_RIGHT, 0, 0);
        g_ui.chassis_wheel_spd_lbls[i] = ws;

        lv_obj_t *psi = lv_label_create(cc);
        lv_label_set_text(psi, "-- PSI");
        lv_obj_set_style_text_font(psi, &lv_font_montserrat_36, 0);
        lv_obj_align(psi, LV_ALIGN_TOP_LEFT, 0, 38);
        g_ui.chassis_tire_psi_lbls[i] = psi;

        lv_obj_t *div = make_box(cc, 212, 1);
        lv_obj_set_pos(div, 0, 102);
        lv_obj_set_style_bg_opa(div, LV_OPA_COVER, 0);
        g_ui.chassis_tire_dividers[i] = div;

        lv_obj_t *tk = lv_label_create(cc);
        lv_label_set_text(tk, "TIRE TEMP");
        lv_obj_set_style_text_font(tk, &lv_font_montserrat_14, 0);
        lv_obj_align(tk, LV_ALIGN_TOP_LEFT, 0, 122);
        g_ui.chassis_tire_tmp_keys[i] = tk;

        lv_obj_t *tv = lv_label_create(cc);
        lv_label_set_text(tv, "--");
        lv_obj_set_style_text_font(tv, &lv_font_montserrat_20, 0);
        lv_obj_align(tv, LV_ALIGN_TOP_RIGHT, 0, 118);
        g_ui.chassis_tire_tmp_lbls[i] = tv;

        lv_obj_t *ak = lv_label_create(cc);
        lv_label_set_text(ak, "AIR SPRING");
        lv_obj_set_style_text_font(ak, &lv_font_montserrat_14, 0);
        lv_obj_align(ak, LV_ALIGN_BOTTOM_LEFT, 0, -6);
        g_ui.chassis_air_keys[i] = ak;

        lv_obj_t *av = lv_label_create(cc);
        lv_label_set_text(av, "-- PSI");
        lv_obj_set_style_text_font(av, &lv_font_montserrat_20, 0);
        lv_obj_align(av, LV_ALIGN_BOTTOM_RIGHT, 0, -2);
        g_ui.chassis_air_lbls[i] = av;
    }

    /* Right Card 1: Air Suspension & Terrain Response (480 x 204) */
    g_ui.chassis_susp_card = make_box(p, 480, 204);
    lv_obj_set_pos(g_ui.chassis_susp_card, 776, 0);
    lv_obj_set_style_radius(g_ui.chassis_susp_card, 14, 0);
    lv_obj_set_style_border_width(g_ui.chassis_susp_card, 1, 0);
    lv_obj_set_style_bg_opa(g_ui.chassis_susp_card, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(g_ui.chassis_susp_card, 16, 0);

    g_ui.chassis_susp_hdr = lv_label_create(g_ui.chassis_susp_card);
    lv_label_set_text(g_ui.chassis_susp_hdr, "AIR SUSPENSION & TERRAIN");
    lv_obj_set_style_text_font(g_ui.chassis_susp_hdr, &lv_font_montserrat_16, 0);
    lv_obj_align(g_ui.chassis_susp_hdr, LV_ALIGN_TOP_LEFT, 0, 0);

    g_ui.chassis_height_box = make_box(g_ui.chassis_susp_card, 448, 66);
    lv_obj_set_pos(g_ui.chassis_height_box, 0, 32);
    lv_obj_set_style_radius(g_ui.chassis_height_box, 10, 0);
    lv_obj_set_style_border_width(g_ui.chassis_height_box, 1, 0);
    lv_obj_set_style_bg_opa(g_ui.chassis_height_box, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_hor(g_ui.chassis_height_box, 14, 0);

    g_ui.chassis_height_key = lv_label_create(g_ui.chassis_height_box);
    lv_label_set_text(g_ui.chassis_height_key, "RIDE HEIGHT");
    lv_obj_set_style_text_font(g_ui.chassis_height_key, &lv_font_montserrat_14, 0);
    lv_obj_align(g_ui.chassis_height_key, LV_ALIGN_LEFT_MID, 0, 0);

    g_ui.chassis_height_val = lv_label_create(g_ui.chassis_height_box);
    lv_label_set_text(g_ui.chassis_height_val, "--");
    lv_obj_set_style_text_font(g_ui.chassis_height_val, &lv_font_montserrat_24, 0);
    lv_obj_align(g_ui.chassis_height_val, LV_ALIGN_RIGHT_MID, -44, 0);

    for (int b = 0; b < 3; b++) {
        lv_obj_t *bar = make_box(g_ui.chassis_height_box, 26, 8);
        lv_obj_set_style_radius(bar, 3, 0);
        lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
        /* b=0 bottom (Access), b=1 middle (Normal), b=2 top (Off-Road) */
        lv_obj_align(bar, LV_ALIGN_RIGHT_MID, 0, 14 - b * 14);
        g_ui.chassis_height_bars[b] = bar;
    }

    g_ui.chassis_terrain_box = make_box(g_ui.chassis_susp_card, 448, 62);
    lv_obj_set_pos(g_ui.chassis_terrain_box, 0, 108);
    lv_obj_set_style_radius(g_ui.chassis_terrain_box, 10, 0);
    lv_obj_set_style_border_width(g_ui.chassis_terrain_box, 1, 0);
    lv_obj_set_style_bg_opa(g_ui.chassis_terrain_box, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_hor(g_ui.chassis_terrain_box, 14, 0);

    g_ui.chassis_terrain_key = lv_label_create(g_ui.chassis_terrain_box);
    lv_label_set_text(g_ui.chassis_terrain_key, "TERRAIN RESPONSE");
    lv_obj_set_style_text_font(g_ui.chassis_terrain_key, &lv_font_montserrat_14, 0);
    lv_obj_align(g_ui.chassis_terrain_key, LV_ALIGN_LEFT_MID, 0, 0);

    g_ui.chassis_terrain_val = lv_label_create(g_ui.chassis_terrain_box);
    lv_label_set_text(g_ui.chassis_terrain_val, "--");
    lv_obj_set_style_text_font(g_ui.chassis_terrain_val, &lv_font_montserrat_22, 0);
    lv_obj_align(g_ui.chassis_terrain_val, LV_ALIGN_RIGHT_MID, 0, 0);

    /* Right Card 2: Drivetrain & Engine Torque (480 x 204) */
    g_ui.chassis_drive_card = make_box(p, 480, 204);
    lv_obj_set_pos(g_ui.chassis_drive_card, 776, 216);
    lv_obj_set_style_radius(g_ui.chassis_drive_card, 14, 0);
    lv_obj_set_style_border_width(g_ui.chassis_drive_card, 1, 0);
    lv_obj_set_style_bg_opa(g_ui.chassis_drive_card, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(g_ui.chassis_drive_card, 16, 0);

    g_ui.chassis_drive_hdr = lv_label_create(g_ui.chassis_drive_card);
    lv_label_set_text(g_ui.chassis_drive_hdr, "DRIVETRAIN & TORQUE");
    lv_obj_set_style_text_font(g_ui.chassis_drive_hdr, &lv_font_montserrat_16, 0);
    lv_obj_align(g_ui.chassis_drive_hdr, LV_ALIGN_TOP_LEFT, 0, 0);

    g_ui.chassis_gear_box = make_box(g_ui.chassis_drive_card, 218, 66);
    lv_obj_set_pos(g_ui.chassis_gear_box, 0, 32);
    lv_obj_set_style_radius(g_ui.chassis_gear_box, 10, 0);
    lv_obj_set_style_border_width(g_ui.chassis_gear_box, 1, 0);
    lv_obj_set_style_bg_opa(g_ui.chassis_gear_box, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_hor(g_ui.chassis_gear_box, 14, 0);

    g_ui.chassis_gear_key = lv_label_create(g_ui.chassis_gear_box);
    lv_label_set_text(g_ui.chassis_gear_key, "GEAR");
    lv_obj_set_style_text_font(g_ui.chassis_gear_key, &lv_font_montserrat_14, 0);
    lv_obj_align(g_ui.chassis_gear_key, LV_ALIGN_LEFT_MID, 0, 0);

    g_ui.chassis_gear_val = lv_label_create(g_ui.chassis_gear_box);
    lv_label_set_text(g_ui.chassis_gear_val, "--");
    lv_obj_set_style_text_font(g_ui.chassis_gear_val, &lv_font_montserrat_36, 0);
    lv_obj_align(g_ui.chassis_gear_val, LV_ALIGN_RIGHT_MID, 0, 0);

    g_ui.chassis_tcase_box = make_box(g_ui.chassis_drive_card, 218, 66);
    lv_obj_set_pos(g_ui.chassis_tcase_box, 230, 32);
    lv_obj_set_style_radius(g_ui.chassis_tcase_box, 10, 0);
    lv_obj_set_style_border_width(g_ui.chassis_tcase_box, 1, 0);
    lv_obj_set_style_bg_opa(g_ui.chassis_tcase_box, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_hor(g_ui.chassis_tcase_box, 14, 0);

    g_ui.chassis_tcase_key = lv_label_create(g_ui.chassis_tcase_box);
    lv_label_set_text(g_ui.chassis_tcase_key, "RANGE");
    lv_obj_set_style_text_font(g_ui.chassis_tcase_key, &lv_font_montserrat_14, 0);
    lv_obj_align(g_ui.chassis_tcase_key, LV_ALIGN_LEFT_MID, 0, 0);

    g_ui.chassis_tcase_val = lv_label_create(g_ui.chassis_tcase_box);
    lv_label_set_text(g_ui.chassis_tcase_val, "--");
    lv_obj_set_style_text_font(g_ui.chassis_tcase_val, &lv_font_montserrat_24, 0);
    lv_obj_align(g_ui.chassis_tcase_val, LV_ALIGN_RIGHT_MID, 0, 0);

    g_ui.chassis_torque_box = make_box(g_ui.chassis_drive_card, 448, 62);
    lv_obj_set_pos(g_ui.chassis_torque_box, 0, 108);
    lv_obj_set_style_radius(g_ui.chassis_torque_box, 10, 0);
    lv_obj_set_style_border_width(g_ui.chassis_torque_box, 1, 0);
    lv_obj_set_style_bg_opa(g_ui.chassis_torque_box, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_hor(g_ui.chassis_torque_box, 14, 0);

    g_ui.chassis_torque_key = lv_label_create(g_ui.chassis_torque_box);
    lv_label_set_text(g_ui.chassis_torque_key, "ENGINE TORQUE");
    lv_obj_set_style_text_font(g_ui.chassis_torque_key, &lv_font_montserrat_14, 0);
    lv_obj_align(g_ui.chassis_torque_key, LV_ALIGN_LEFT_MID, 0, 0);

    g_ui.chassis_torque_val = lv_label_create(g_ui.chassis_torque_box);
    lv_label_set_text(g_ui.chassis_torque_val, "-- LB-FT");
    lv_obj_set_style_text_font(g_ui.chassis_torque_val, &lv_font_montserrat_24, 0);
    lv_obj_align(g_ui.chassis_torque_val, LV_ALIGN_RIGHT_MID, 0, 0);

    /* Right Card 3: 48V MHEV Battery Health (480 x 240) */
    g_ui.chassis_mhev_card = make_box(p, 480, 240);
    lv_obj_set_pos(g_ui.chassis_mhev_card, 776, 432);
    lv_obj_set_style_radius(g_ui.chassis_mhev_card, 14, 0);
    lv_obj_set_style_border_width(g_ui.chassis_mhev_card, 1, 0);
    lv_obj_set_style_bg_opa(g_ui.chassis_mhev_card, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(g_ui.chassis_mhev_card, 16, 0);

    g_ui.chassis_mhev_hdr = lv_label_create(g_ui.chassis_mhev_card);
    lv_label_set_text(g_ui.chassis_mhev_hdr, "48V MHEV BATTERY HEALTH");
    lv_obj_set_style_text_font(g_ui.chassis_mhev_hdr, &lv_font_montserrat_16, 0);
    lv_obj_align(g_ui.chassis_mhev_hdr, LV_ALIGN_TOP_LEFT, 0, 2);

    g_ui.chassis_mhev_badge = make_box(g_ui.chassis_mhev_card, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_align(g_ui.chassis_mhev_badge, LV_ALIGN_TOP_RIGHT, 0, 0);
    lv_obj_set_style_radius(g_ui.chassis_mhev_badge, 5, 0);
    lv_obj_set_style_border_width(g_ui.chassis_mhev_badge, 1, 0);
    lv_obj_set_style_bg_opa(g_ui.chassis_mhev_badge, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_ver(g_ui.chassis_mhev_badge, 3, 0);
    lv_obj_set_style_pad_hor(g_ui.chassis_mhev_badge, 8, 0);
    g_ui.chassis_mhev_badge_lbl = lv_label_create(g_ui.chassis_mhev_badge);
    lv_label_set_text(g_ui.chassis_mhev_badge_lbl, "OK");
    lv_obj_set_style_text_font(g_ui.chassis_mhev_badge_lbl, &lv_font_montserrat_12, 0);

    static const char *kMhevKeys[4] = { "PACK SOC", "PACK VOLTAGE", "CELL BALANCE", "PACK TEMP" };
    for (int i = 0; i < 4; i++) {
        int col = i % 2, row = i / 2;
        lv_obj_t *mb = make_box(g_ui.chassis_mhev_card, 218, 82);
        lv_obj_set_pos(mb, col * 230, 34 + row * 92);
        lv_obj_set_style_radius(mb, 10, 0);
        lv_obj_set_style_border_width(mb, 1, 0);
        lv_obj_set_style_bg_opa(mb, LV_OPA_COVER, 0);
        lv_obj_set_style_pad_ver(mb, 8, 0);
        lv_obj_set_style_pad_hor(mb, 12, 0);

        lv_obj_t *mk = lv_label_create(mb);
        lv_label_set_text(mk, kMhevKeys[i]);
        lv_obj_set_style_text_font(mk, &lv_font_montserrat_12, 0);
        lv_obj_align(mk, LV_ALIGN_TOP_LEFT, 0, 0);

        lv_obj_t *mv = lv_label_create(mb);
        lv_label_set_text(mv, "--");
        lv_obj_set_style_text_font(mv, (i == 2) ? &lv_font_montserrat_20 : &lv_font_montserrat_24, 0);
        lv_obj_align(mv, (i == 2) ? LV_ALIGN_LEFT_MID : LV_ALIGN_BOTTOM_LEFT, 0, (i == 2) ? 2 : 0);

        g_ui.chassis_mhev_boxes[i] = mb;
        g_ui.chassis_mhev_keys[i]  = mk;
        g_ui.chassis_mhev_vals[i]  = mv;
    }

    g_ui.chassis_mhev_cell_sub = lv_label_create(g_ui.chassis_mhev_boxes[2]);
    lv_label_set_text(g_ui.chassis_mhev_cell_sub, "-- mV");
    lv_obj_set_style_text_font(g_ui.chassis_mhev_cell_sub, &lv_font_montserrat_12, 0);
    lv_obj_align(g_ui.chassis_mhev_cell_sub, LV_ALIGN_BOTTOM_LEFT, 0, 0);
}

static void build_page_diagnostics(void) {
    lv_obj_t *p = make_box(g_ui.root, DEFENDER_DISP_HOR_RES, DEFENDER_DISP_VER_RES - 108);
    lv_obj_set_pos(p, 0, 108);
    lv_obj_set_style_pad_ver(p, 10, 0);
    lv_obj_set_style_pad_hor(p, 12, 0);
    lv_obj_add_flag(p, LV_OBJ_FLAG_HIDDEN);
    g_ui.pages[3] = p;

    /* 3 columns (0.95fr, 1.25fr, 1.05fr) -> 360, 474, 390 + 2*16 = 1256 */
    const int32_t col_w[3] = { 360, 474, 390 };
    const int32_t col_x[3] = { 0, 376, 866 };
    static const char *kHdrs[3] = {
        "OBD-II TROUBLE CODES",
        "WARNING THRESHOLDS (ALERT)",
        "DISPLAY, SENSORS & OTA"
    };

    for (int i = 0; i < 3; i++) {
        lv_obj_t *c = make_box(p, col_w[i], 672);
        lv_obj_set_pos(c, col_x[i], 0);
        lv_obj_set_style_radius(c, 14, 0);
        lv_obj_set_style_border_width(c, 1, 0);
        lv_obj_set_style_bg_opa(c, LV_OPA_COVER, 0);
        lv_obj_set_style_pad_all(c, 18, 0);
        lv_obj_set_style_pad_row(c, 12, 0);
        lv_obj_set_layout(c, LV_LAYOUT_FLEX);
        lv_obj_set_flex_flow(c, LV_FLEX_FLOW_COLUMN);
        g_ui.diag_cards[i] = c;

        lv_obj_t *h = lv_label_create(c);
        lv_label_set_text(h, kHdrs[i]);
        lv_obj_set_style_text_font(h, &lv_font_montserrat_20, 0);
        lv_obj_set_width(h, LV_PCT(100));
        lv_obj_set_style_border_side(h, LV_BORDER_SIDE_BOTTOM, 0);
        lv_obj_set_style_border_width(h, 1, 0);
        lv_obj_set_style_pad_bottom(h, 10, 0);
        g_ui.diag_hdrs[i] = h;
    }

    /* Column 1: OBD-II Trouble Codes (vertically scrollable for up to DEFENDER_MAX_DTCS) */
    g_ui.dtc_list_box = make_box(g_ui.diag_cards[0], LV_PCT(100), 100);
    lv_obj_set_flex_grow(g_ui.dtc_list_box, 1);
    lv_obj_add_flag(g_ui.dtc_list_box, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(g_ui.dtc_list_box, LV_DIR_VER);
    lv_obj_set_style_radius(g_ui.dtc_list_box, 10, 0);
    lv_obj_set_style_border_width(g_ui.dtc_list_box, 1, 0);
    lv_obj_set_style_bg_opa(g_ui.dtc_list_box, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_all(g_ui.dtc_list_box, 14, 0);
    lv_obj_set_layout(g_ui.dtc_list_box, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(g_ui.dtc_list_box, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(g_ui.dtc_list_box, 10, 0);

    g_ui.dtc_status_lbl = lv_label_create(g_ui.dtc_list_box);
    lv_obj_set_width(g_ui.dtc_status_lbl, LV_PCT(100));
    lv_obj_set_style_text_align(g_ui.dtc_status_lbl, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(g_ui.dtc_status_lbl, &lv_font_montserrat_20, 0);

    lv_obj_t *dtc_btns = make_box(g_ui.diag_cards[0], LV_PCT(100), 50);
    lv_obj_set_layout(dtc_btns, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(dtc_btns, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(dtc_btns, 8, 0);

    g_ui.dtc_scan_btn = make_btn(dtc_btns, "SCAN DTCs", &lv_font_montserrat_16, dtc_scan_cb, NULL, NULL);
    lv_obj_set_flex_grow(g_ui.dtc_scan_btn, 1);
    lv_obj_set_height(g_ui.dtc_scan_btn, 48);

    g_ui.dtc_clear_btn = make_btn(dtc_btns, "CLEAR DTCs", &lv_font_montserrat_16, dtc_clear_cb, NULL, NULL);
    lv_obj_set_flex_grow(g_ui.dtc_clear_btn, 1);
    lv_obj_set_height(g_ui.dtc_clear_btn, 48);

    /* Column 2: 6 Threshold Steppers */
    lv_obj_t *tlist = make_box(g_ui.diag_cards[1], LV_PCT(100), 100);
    lv_obj_set_flex_grow(tlist, 1);
    lv_obj_set_layout(tlist, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(tlist, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(tlist, 8, 0);

    for (int i = 0; i < THRESH_COUNT; i++) {
        const defender_thresh_meta_t *tm = defender_get_thresh_meta((defender_thresh_id_t)i);
        lv_obj_t *row = make_box(tlist, LV_PCT(100), 62);
        lv_obj_set_style_radius(row, 10, 0);
        lv_obj_set_style_border_width(row, 1, 0);
        lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
        lv_obj_set_style_pad_hor(row, 12, 0);
        lv_obj_set_layout(row, LV_LAYOUT_FLEX);
        lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

        lv_obj_t *nl = lv_label_create(row);
        lv_label_set_text(nl, tm->label);
        lv_obj_set_style_text_font(nl, &lv_font_montserrat_18, 0);

        lv_obj_t *ctrl = make_box(row, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
        lv_obj_set_layout(ctrl, LV_LAYOUT_FLEX);
        lv_obj_set_flex_flow(ctrl, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(ctrl, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_column(ctrl, 10, 0);

        lv_obj_t *mbtn = make_btn(ctrl, "-", &lv_font_montserrat_24,
                                  thresh_step_cb, (void *)(intptr_t)(i), NULL);
        lv_obj_set_size(mbtn, 44, 42);
        lv_obj_set_style_radius(mbtn, 8, 0);
        lv_obj_set_style_border_width(mbtn, 1, 0);

        lv_obj_t *vl = lv_label_create(ctrl);
        lv_obj_set_width(vl, 88);
        lv_obj_set_style_text_align(vl, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_style_text_font(vl, &lv_font_montserrat_22, 0);

        lv_obj_t *pbtn = make_btn(ctrl, "+", &lv_font_montserrat_24,
                                  thresh_step_cb, (void *)(intptr_t)(0x100 | i), NULL);
        lv_obj_set_size(pbtn, 44, 42);
        lv_obj_set_style_radius(pbtn, 8, 0);
        lv_obj_set_style_border_width(pbtn, 1, 0);

        g_ui.thresh_rows[i]       = row;
        g_ui.thresh_name_lbls[i]  = nl;
        g_ui.thresh_minus_btns[i] = mbtn;
        g_ui.thresh_val_lbls[i]   = vl;
        g_ui.thresh_plus_btns[i]  = pbtn;
    }

    lv_obj_t *tact = make_box(g_ui.diag_cards[1], LV_PCT(100), 50);
    lv_obj_set_layout(tact, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(tact, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(tact, 8, 0);

    g_ui.thresh_save_btn = make_btn(tact, "MAKE DEFAULT", &lv_font_montserrat_16,
                                    thresh_save_cb, NULL, &g_ui.thresh_save_lbl);
    lv_obj_set_flex_grow(g_ui.thresh_save_btn, 1);
    lv_obj_set_height(g_ui.thresh_save_btn, 48);

    g_ui.thresh_revert_btn = make_btn(tact, "REVERT", &lv_font_montserrat_16,
                                      thresh_revert_cb, NULL, NULL);
    lv_obj_set_flex_grow(g_ui.thresh_revert_btn, 1);
    lv_obj_set_height(g_ui.thresh_revert_btn, 48);

    g_ui.thresh_factory_btn = make_btn(tact, "RESTORE FACTORY DEFAULTS", &lv_font_montserrat_16,
                                       thresh_factory_cb, NULL, NULL);
    lv_obj_set_flex_grow(g_ui.thresh_factory_btn, 1);
    lv_obj_set_height(g_ui.thresh_factory_btn, 48);

    /* Column 3: Display, Sensors & OTA (7 status rows incl. 48V MHEV Health & Version + 2x2 toggles) */
    lv_obj_t *slist = make_box(g_ui.diag_cards[2], LV_PCT(100), 100);
    lv_obj_set_flex_grow(slist, 1);
    lv_obj_set_layout(slist, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(slist, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(slist, 5, 0);

    static const char *kSysKeys[7] = {
        "Auto-Dim", "Clock Format",
        "GPS", "Compass Cal", "48V MHEV", "Wi-Fi OTA", "Version"
    };
    for (int i = 0; i < 7; i++) {
        lv_obj_t *r = make_box(slist, LV_PCT(100), 37);
        lv_obj_set_style_radius(r, 9, 0);
        lv_obj_set_style_border_width(r, 1, 0);
        lv_obj_set_style_bg_opa(r, LV_OPA_COVER, 0);
        lv_obj_set_style_pad_hor(r, 12, 0);
        lv_obj_set_layout(r, LV_LAYOUT_FLEX);
        lv_obj_set_flex_flow(r, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(r, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

        lv_obj_t *kl = lv_label_create(r);
        lv_label_set_text(kl, kSysKeys[i]);
        lv_obj_set_style_text_font(kl, &lv_font_montserrat_14, 0);

        lv_obj_t *vl = lv_label_create(r);
        lv_obj_set_style_text_font(vl, &lv_font_montserrat_14, 0);

        g_ui.sys_rows[i]     = r;
        g_ui.sys_key_lbls[i] = kl;
        g_ui.sys_val_lbls[i] = vl;
    }

    lv_obj_t *row1 = make_box(g_ui.diag_cards[2], LV_PCT(100), 48);
    lv_obj_set_layout(row1, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(row1, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(row1, 8, 0);
    g_ui.btn_autodim = make_toggle_btn(row1, "AUTO-DIM", autodim_toggle_cb, &g_ui.btn_autodim_dot, &g_ui.btn_autodim_lbl);
    g_ui.btn_clock24 = make_toggle_btn(row1, "24H",      clock24_toggle_cb, &g_ui.btn_clock24_dot, &g_ui.btn_clock24_lbl);

    lv_obj_t *row2 = make_box(g_ui.diag_cards[2], LV_PCT(100), 48);
    lv_obj_set_layout(row2, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(row2, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(row2, 8, 0);
    g_ui.btn_compcal = make_toggle_btn(row2, "COMPASS CAL", compcal_open_cb, &g_ui.btn_compcal_dot, &g_ui.btn_compcal_lbl);
    g_ui.btn_ota     = make_toggle_btn(row2, "OTA",         ota_toggle_cb,   &g_ui.btn_ota_dot,     &g_ui.btn_ota_lbl);

    g_ui.btn_repair_ble = make_btn(g_ui.diag_cards[2], "RE-PAIR / FORGET BLE", &lv_font_montserrat_14,
                                   ble_repair_cb, NULL, &g_ui.btn_repair_ble_lbl);
    lv_obj_set_size(g_ui.btn_repair_ble, LV_PCT(100), 46);
    lv_obj_set_style_border_width(g_ui.btn_repair_ble, 1, 0);
}

static void build_modals(void) {
    /* 1. Gauge Picker Modal (backdrop click dismisses) */
    g_ui.picker_backdrop = make_box(g_ui.root, DEFENDER_DISP_HOR_RES, DEFENDER_DISP_VER_RES);
    lv_obj_set_pos(g_ui.picker_backdrop, 0, 0);
    lv_obj_set_style_bg_color(g_ui.picker_backdrop, lv_color_hex(0x06090c), 0);
    lv_obj_set_style_bg_opa(g_ui.picker_backdrop, LV_OPA_80, 0);
    lv_obj_add_flag(g_ui.picker_backdrop, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(g_ui.picker_backdrop, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(g_ui.picker_backdrop, picker_backdrop_cb, LV_EVENT_CLICKED, NULL);

    g_ui.picker_card = make_box(g_ui.picker_backdrop, 930, 386);
    lv_obj_center(g_ui.picker_card);
    lv_obj_set_style_radius(g_ui.picker_card, 16, 0);
    lv_obj_set_style_border_width(g_ui.picker_card, 2, 0);
    lv_obj_set_style_bg_opa(g_ui.picker_card, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_ver(g_ui.picker_card, 22, 0);
    lv_obj_set_style_pad_hor(g_ui.picker_card, 26, 0);
    lv_obj_add_flag(g_ui.picker_card, LV_OBJ_FLAG_CLICKABLE);

    g_ui.picker_heading = lv_label_create(g_ui.picker_card);
    lv_label_set_text(g_ui.picker_heading, "SELECT GAUGE FOR SLOT 1");
    lv_obj_set_style_text_font(g_ui.picker_heading, &lv_font_montserrat_22, 0);
    lv_obj_align(g_ui.picker_heading, LV_ALIGN_TOP_LEFT, 0, 4);

    lv_obj_t *ph_btns = make_box(g_ui.picker_card, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_align(ph_btns, LV_ALIGN_TOP_RIGHT, 0, 0);
    lv_obj_set_layout(ph_btns, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(ph_btns, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(ph_btns, 10, 0);

    g_ui.picker_factory_btn = make_btn(ph_btns, "FACTORY 6", &lv_font_montserrat_14, picker_factory_cb, NULL, NULL);
    lv_obj_set_style_pad_ver(g_ui.picker_factory_btn, 10, 0);
    lv_obj_set_style_pad_hor(g_ui.picker_factory_btn, 14, 0);
    g_ui.picker_close_btn = make_btn(ph_btns, "CLOSE", &lv_font_montserrat_14, picker_close_cb, NULL, NULL);
    lv_obj_set_style_pad_ver(g_ui.picker_close_btn, 10, 0);
    lv_obj_set_style_pad_hor(g_ui.picker_close_btn, 14, 0);

    /* 4x3 Picker Grid (11 metrics, room for 12) */
    const int32_t pw = 212, ph = 84, pgap = 10;
    for (int i = 0; i < METRIC_COUNT; i++) {
        int col = i % 4, row = i / 4;
        const defender_metric_meta_t *m = defender_get_metric_meta((defender_metric_id_t)i);
        lv_obj_t *item = make_box(g_ui.picker_card, pw, ph);
        lv_obj_set_pos(item, col * (pw + pgap), 56 + row * (ph + pgap));
        lv_obj_set_style_radius(item, 12, 0);
        lv_obj_set_style_border_width(item, 2, 0);
        lv_obj_set_style_bg_opa(item, LV_OPA_COVER, 0);
        lv_obj_set_style_pad_ver(item, 14, 0);
        lv_obj_set_style_pad_hor(item, 12, 0);
        lv_obj_add_flag(item, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(item, picker_item_cb, LV_EVENT_CLICKED, (void *)(intptr_t)i);

        lv_obj_t *nm = lv_label_create(item);
        lv_label_set_text(nm, m->name);
        lv_obj_set_style_text_font(nm, &lv_font_montserrat_18, 0);
        lv_obj_align(nm, LV_ALIGN_TOP_LEFT, 0, 0);

        char sbuf[32];
        snprintf(sbuf, sizeof(sbuf), "%s \xE2\x80\xA2 %s", m->src, m->unit);
        lv_obj_t *sb = lv_label_create(item);
        lv_label_set_text(sb, sbuf);
        lv_obj_set_style_text_font(sb, &lv_font_montserrat_14, 0);
        lv_obj_align(sb, LV_ALIGN_BOTTOM_LEFT, 0, 0);

        g_ui.picker_items[i]      = item;
        g_ui.picker_item_names[i] = nm;
        g_ui.picker_item_subs[i]  = sb;
    }

    /* 2. Centered Wi-Fi 6 OTA Safety Modal (~30% screen, NO backdrop dismiss) */
    g_ui.ota_backdrop = make_box(g_ui.root, DEFENDER_DISP_HOR_RES, DEFENDER_DISP_VER_RES);
    lv_obj_set_pos(g_ui.ota_backdrop, 0, 0);
    lv_obj_set_style_bg_color(g_ui.ota_backdrop, lv_color_hex(0x06090c), 0);
    lv_obj_set_style_bg_opa(g_ui.ota_backdrop, LV_OPA_80, 0);
    lv_obj_add_flag(g_ui.ota_backdrop, LV_OBJ_FLAG_CLICKABLE); /* blocks clicks through, no dismiss cb */
    lv_obj_add_flag(g_ui.ota_backdrop, LV_OBJ_FLAG_HIDDEN);

    g_ui.ota_card = make_box(g_ui.ota_backdrop, 540, LV_SIZE_CONTENT);
    lv_obj_center(g_ui.ota_card);
    lv_obj_set_style_radius(g_ui.ota_card, 18, 0);
    lv_obj_set_style_border_width(g_ui.ota_card, 3, 0);
    lv_obj_set_style_bg_opa(g_ui.ota_card, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_ver(g_ui.ota_card, 26, 0);
    lv_obj_set_style_pad_hor(g_ui.ota_card, 28, 0);
    lv_obj_set_style_pad_row(g_ui.ota_card, 16, 0);
    lv_obj_set_layout(g_ui.ota_card, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(g_ui.ota_card, LV_FLEX_FLOW_COLUMN);

    g_ui.ota_title_lbl = lv_label_create(g_ui.ota_card);
    lv_label_set_text(g_ui.ota_title_lbl, LV_SYMBOL_WARNING " WI-FI OTA ACTIVE");
    lv_obj_set_width(g_ui.ota_title_lbl, LV_PCT(100));
    lv_obj_set_style_text_align(g_ui.ota_title_lbl, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(g_ui.ota_title_lbl, &lv_font_montserrat_24, 0);

    g_ui.ota_warn_box = make_box(g_ui.ota_card, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_style_radius(g_ui.ota_warn_box, 10, 0);
    lv_obj_set_style_border_width(g_ui.ota_warn_box, 1, 0);
    lv_obj_set_style_bg_opa(g_ui.ota_warn_box, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_ver(g_ui.ota_warn_box, 14, 0);
    lv_obj_set_style_pad_hor(g_ui.ota_warn_box, 16, 0);
    g_ui.ota_warn_lbl = lv_label_create(g_ui.ota_warn_box);
    lv_label_set_text(g_ui.ota_warn_lbl,
                      "DO NOT FLASH WHILE DRIVING.\n"
                      "Ensure the Defender is safely parked before uploading firmware.");
    lv_obj_set_width(g_ui.ota_warn_lbl, LV_PCT(100));
    lv_obj_set_style_text_align(g_ui.ota_warn_lbl, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(g_ui.ota_warn_lbl, &lv_font_montserrat_18, 0);

    g_ui.ota_addr_box = make_box(g_ui.ota_card, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_style_radius(g_ui.ota_addr_box, 8, 0);
    lv_obj_set_style_border_width(g_ui.ota_addr_box, 1, 0);
    lv_obj_set_style_bg_opa(g_ui.ota_addr_box, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_ver(g_ui.ota_addr_box, 10, 0);
    lv_obj_set_style_pad_hor(g_ui.ota_addr_box, 14, 0);
    g_ui.ota_addr_lbl = lv_label_create(g_ui.ota_addr_box);
    lv_obj_set_width(g_ui.ota_addr_lbl, LV_PCT(100));
    lv_obj_set_style_text_align(g_ui.ota_addr_lbl, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(g_ui.ota_addr_lbl, &lv_font_montserrat_16, 0);

    lv_obj_t *ob_row = make_box(g_ui.ota_card, LV_PCT(100), 48);
    lv_obj_set_layout(ob_row, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(ob_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(ob_row, 10, 0);
    g_ui.ota_dismiss_btn = make_btn(ob_row, "DISMISS", &lv_font_montserrat_16, ota_dismiss_cb, NULL, NULL);
    lv_obj_set_flex_grow(g_ui.ota_dismiss_btn, 1);
    lv_obj_set_height(g_ui.ota_dismiss_btn, 48);
    g_ui.ota_off_btn = make_btn(ob_row, "TURN OTA OFF", &lv_font_montserrat_16, ota_off_cb, NULL, NULL);
    lv_obj_set_flex_grow(g_ui.ota_off_btn, 1);
    lv_obj_set_height(g_ui.ota_off_btn, 48);

    /* 3. Centered BNO085 Compass Calibration Modal (NO backdrop dismiss) */
    g_ui.cal_backdrop = make_box(g_ui.root, DEFENDER_DISP_HOR_RES, DEFENDER_DISP_VER_RES);
    lv_obj_set_pos(g_ui.cal_backdrop, 0, 0);
    lv_obj_set_style_bg_color(g_ui.cal_backdrop, lv_color_hex(0x06090c), 0);
    lv_obj_set_style_bg_opa(g_ui.cal_backdrop, LV_OPA_80, 0);
    lv_obj_add_flag(g_ui.cal_backdrop, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(g_ui.cal_backdrop, LV_OBJ_FLAG_HIDDEN);

    g_ui.cal_card = make_box(g_ui.cal_backdrop, 540, LV_SIZE_CONTENT);
    lv_obj_center(g_ui.cal_card);
    lv_obj_set_style_radius(g_ui.cal_card, 18, 0);
    lv_obj_set_style_border_width(g_ui.cal_card, 3, 0);
    lv_obj_set_style_bg_opa(g_ui.cal_card, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_ver(g_ui.cal_card, 26, 0);
    lv_obj_set_style_pad_hor(g_ui.cal_card, 28, 0);
    lv_obj_set_style_pad_row(g_ui.cal_card, 16, 0);
    lv_obj_set_layout(g_ui.cal_card, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(g_ui.cal_card, LV_FLEX_FLOW_COLUMN);

    g_ui.cal_title_lbl = lv_label_create(g_ui.cal_card);
    lv_label_set_text(g_ui.cal_title_lbl, "COMPASS CALIBRATION");
    lv_obj_set_width(g_ui.cal_title_lbl, LV_PCT(100));
    lv_obj_set_style_text_align(g_ui.cal_title_lbl, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(g_ui.cal_title_lbl, &lv_font_montserrat_24, 0);

    g_ui.cal_body_box = make_box(g_ui.cal_card, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_style_radius(g_ui.cal_body_box, 10, 0);
    lv_obj_set_style_border_width(g_ui.cal_body_box, 1, 0);
    lv_obj_set_style_bg_opa(g_ui.cal_body_box, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_ver(g_ui.cal_body_box, 14, 0);
    lv_obj_set_style_pad_hor(g_ui.cal_body_box, 16, 0);
    lv_obj_set_style_pad_row(g_ui.cal_body_box, 14, 0);
    lv_obj_set_layout(g_ui.cal_body_box, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(g_ui.cal_body_box, LV_FLEX_FLOW_COLUMN);

    g_ui.cal_guide_lbl = lv_label_create(g_ui.cal_body_box);
    lv_label_set_text(g_ui.cal_guide_lbl,
                      "Drive one slow 360\xC2\xB0 circle in an open lot away from steel structures "
                      "to compensate for Defender dash iron.");
    lv_obj_set_width(g_ui.cal_guide_lbl, LV_PCT(100));
    lv_obj_set_style_text_align(g_ui.cal_guide_lbl, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(g_ui.cal_guide_lbl, &lv_font_montserrat_16, 0);

    g_ui.cal_quality_lbl = lv_label_create(g_ui.cal_body_box);
    lv_obj_set_width(g_ui.cal_quality_lbl, LV_PCT(100));
    lv_obj_set_style_text_align(g_ui.cal_quality_lbl, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(g_ui.cal_quality_lbl, &lv_font_montserrat_20, 0);

    lv_obj_t *cb_row = make_box(g_ui.cal_card, LV_PCT(100), 48);
    lv_obj_set_layout(cb_row, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(cb_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(cb_row, 10, 0);
    g_ui.cal_save_btn = make_btn(cb_row, "SAVE CALIBRATION (3/3)", &lv_font_montserrat_16, compcal_save_cb, NULL, NULL);
    lv_obj_set_flex_grow(g_ui.cal_save_btn, 1);
    lv_obj_set_height(g_ui.cal_save_btn, 48);
    g_ui.cal_cancel_btn = make_btn(cb_row, "CANCEL", &lv_font_montserrat_16, compcal_cancel_cb, NULL, NULL);
    lv_obj_set_flex_grow(g_ui.cal_cancel_btn, 1);
    lv_obj_set_height(g_ui.cal_cancel_btn, 48);

    /* 4. Centered Artificial Horizon Calibration Modal (Pitch & Roll target, defaults 0/0) */
    g_ui.level_backdrop = make_box(g_ui.root, DEFENDER_DISP_HOR_RES, DEFENDER_DISP_VER_RES);
    lv_obj_set_pos(g_ui.level_backdrop, 0, 0);
    lv_obj_set_style_bg_color(g_ui.level_backdrop, lv_color_hex(0x06090c), 0);
    lv_obj_set_style_bg_opa(g_ui.level_backdrop, LV_OPA_80, 0);
    lv_obj_add_flag(g_ui.level_backdrop, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_flag(g_ui.level_backdrop, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_event_cb(g_ui.level_backdrop, level_backdrop_cb, LV_EVENT_CLICKED, NULL);

    g_ui.level_card = make_box(g_ui.level_backdrop, 560, LV_SIZE_CONTENT);
    lv_obj_center(g_ui.level_card);
    lv_obj_set_style_radius(g_ui.level_card, 18, 0);
    lv_obj_set_style_border_width(g_ui.level_card, 3, 0);
    lv_obj_set_style_bg_opa(g_ui.level_card, LV_OPA_COVER, 0);
    lv_obj_set_style_pad_ver(g_ui.level_card, 24, 0);
    lv_obj_set_style_pad_hor(g_ui.level_card, 26, 0);
    lv_obj_set_style_pad_row(g_ui.level_card, 14, 0);
    lv_obj_set_layout(g_ui.level_card, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(g_ui.level_card, LV_FLEX_FLOW_COLUMN);
    lv_obj_add_flag(g_ui.level_card, LV_OBJ_FLAG_CLICKABLE);

    g_ui.level_title_lbl = lv_label_create(g_ui.level_card);
    lv_label_set_text(g_ui.level_title_lbl, "CALIBRATE HORIZON");
    lv_obj_set_width(g_ui.level_title_lbl, LV_PCT(100));
    lv_obj_set_style_text_align(g_ui.level_title_lbl, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(g_ui.level_title_lbl, &lv_font_montserrat_24, 0);

    g_ui.level_desc_lbl = lv_label_create(g_ui.level_card);
    lv_label_set_text(g_ui.level_desc_lbl,
                      "Set the actual pitch & roll where parked (0\xC2\xB0 / 0\xC2\xB0 if flat), then tap APPLY.");
    lv_obj_set_width(g_ui.level_desc_lbl, LV_PCT(100));
    lv_obj_set_style_text_align(g_ui.level_desc_lbl, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(g_ui.level_desc_lbl, &lv_font_montserrat_16, 0);

    static const char *kLevelAxes[2] = { "Ground Pitch", "Ground Roll" };
    for (int i = 0; i < 2; i++) {
        lv_obj_t *row = make_box(g_ui.level_card, LV_PCT(100), 62);
        lv_obj_set_style_radius(row, 10, 0);
        lv_obj_set_style_border_width(row, 1, 0);
        lv_obj_set_style_bg_opa(row, LV_OPA_COVER, 0);
        lv_obj_set_style_pad_hor(row, 14, 0);
        lv_obj_set_layout(row, LV_LAYOUT_FLEX);
        lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

        lv_obj_t *kl = lv_label_create(row);
        lv_label_set_text(kl, kLevelAxes[i]);
        lv_obj_set_style_text_font(kl, &lv_font_montserrat_18, 0);

        lv_obj_t *ctrl = make_box(row, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
        lv_obj_set_layout(ctrl, LV_LAYOUT_FLEX);
        lv_obj_set_flex_flow(ctrl, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(ctrl, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_column(ctrl, 10, 0);

        lv_obj_t *mbtn = make_btn(ctrl, "-", &lv_font_montserrat_24,
                                  level_step_cb, (void *)(intptr_t)(i), NULL);
        lv_obj_set_size(mbtn, 48, 44);
        lv_obj_set_style_radius(mbtn, 8, 0);
        lv_obj_set_style_border_width(mbtn, 1, 0);

        lv_obj_t *vl = lv_label_create(ctrl);
        lv_obj_set_width(vl, 144);
        lv_obj_set_style_text_align(vl, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_style_text_font(vl, &lv_font_montserrat_20, 0);

        lv_obj_t *pbtn = make_btn(ctrl, "+", &lv_font_montserrat_24,
                                  level_step_cb, (void *)(intptr_t)(0x100 | i), NULL);
        lv_obj_set_size(pbtn, 48, 44);
        lv_obj_set_style_radius(pbtn, 8, 0);
        lv_obj_set_style_border_width(pbtn, 1, 0);

        g_ui.level_rows[i]       = row;
        g_ui.level_key_lbls[i]   = kl;
        g_ui.level_minus_btns[i] = mbtn;
        g_ui.level_val_lbls[i]   = vl;
        g_ui.level_plus_btns[i]  = pbtn;
    }

    g_ui.level_sensor_lbl = lv_label_create(g_ui.level_card);
    lv_obj_set_width(g_ui.level_sensor_lbl, LV_PCT(100));
    lv_obj_set_style_text_align(g_ui.level_sensor_lbl, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_style_text_font(g_ui.level_sensor_lbl, &lv_font_montserrat_14, 0);

    lv_obj_t *lb_row = make_box(g_ui.level_card, LV_PCT(100), 48);
    lv_obj_set_layout(lb_row, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(lb_row, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(lb_row, 10, 0);

    g_ui.level_apply_btn = make_btn(lb_row, "APPLY", &lv_font_montserrat_16, level_apply_cb, NULL, NULL);
    lv_obj_set_flex_grow(g_ui.level_apply_btn, 1);
    lv_obj_set_height(g_ui.level_apply_btn, 48);

    g_ui.level_clear_btn = make_btn(lb_row, "CLEAR", &lv_font_montserrat_16, level_clear_cb, NULL, NULL);
    lv_obj_set_flex_grow(g_ui.level_clear_btn, 1);
    lv_obj_set_height(g_ui.level_clear_btn, 48);

    g_ui.level_cancel_btn = make_btn(lb_row, "CANCEL", &lv_font_montserrat_16, level_cancel_cb, NULL, NULL);
    lv_obj_set_flex_grow(g_ui.level_cancel_btn, 1);
    lv_obj_set_height(g_ui.level_cancel_btn, 48);
}

/* =========================================================================
 * Refresh / Render Pipeline
 * ========================================================================= */
static void apply_theme_styles(void) {
    g_ui.is_night = defender_compute_is_night(g_ui.auto_dim_session, g_ui.night_manual,
                                              g_ui.telem.ambient_lux, g_ui.prefs.lux_night_threshold);
    uint8_t bright = defender_compute_brightness_pct(g_ui.auto_dim_session, g_ui.is_night,
                                                     g_ui.telem.ambient_lux);
    if (bright != g_ui.last_backlight_pct) {
        g_ui.last_backlight_pct = bright;
        if (g_ui.cb.on_set_backlight_pct) g_ui.cb.on_set_backlight_pct(bright);
    }

    if (g_ui.theme_applied && g_ui.is_night == g_ui.last_applied_night) {
        return;
    }
    g_ui.theme_applied = true;
    g_ui.last_applied_night = g_ui.is_night;

    defender_palette_t pal = get_palette(g_ui.is_night);

    lv_obj_set_style_bg_color(g_ui.root, pal.bg, 0);
    lv_obj_set_style_bg_color(g_ui.topbar, pal.bg, 0);
    lv_obj_set_style_border_color(g_ui.topbar, pal.border, 0);
    lv_obj_set_style_text_color(g_ui.brand_label, pal.text, 0);
    lv_obj_set_style_bg_color(g_ui.brand_pill, pal.surface2, 0);
    lv_obj_set_style_border_color(g_ui.brand_pill, pal.border, 0);
    lv_obj_set_style_text_color(g_ui.brand_pill_lbl, pal.muted, 0);

    lv_obj_set_style_bg_color(g_ui.nav_box, pal.surface, 0);
    lv_obj_set_style_border_color(g_ui.nav_box, pal.border, 0);
    lv_obj_set_style_text_color(g_ui.clock_lbl, pal.text, 0);
    lv_obj_set_style_bg_color(g_ui.obd_box, pal.surface, 0);
    lv_obj_set_style_border_color(g_ui.obd_box, pal.border, 0);
    lv_obj_set_style_bg_color(g_ui.night_btn, pal.surface, 0);
    lv_obj_set_style_border_color(g_ui.night_btn, pal.border, 0);
    lv_obj_set_style_text_color(g_ui.night_lbl, pal.text, 0);

    lv_obj_set_style_bg_color(g_ui.save_layout_btn, pal.accent_dim, 0);
    lv_obj_set_style_border_color(g_ui.save_layout_btn, pal.accent, 0);
    lv_obj_set_style_text_color(g_ui.save_layout_lbl, pal.text, 0);
    lv_obj_set_style_bg_color(g_ui.revert_layout_btn, pal.surface2, 0);
    lv_obj_set_style_border_color(g_ui.revert_layout_btn, pal.border, 0);
    lv_obj_set_style_text_color(g_ui.revert_layout_lbl, pal.muted, 0);

    /* Modals base styling */
    lv_obj_set_style_bg_color(g_ui.picker_card, pal.surface, 0);
    lv_obj_set_style_border_color(g_ui.picker_card, pal.accent, 0);
    lv_obj_set_style_text_color(g_ui.picker_heading, pal.text, 0);
    lv_obj_set_style_bg_color(g_ui.picker_factory_btn, pal.surface2, 0);
    lv_obj_set_style_border_color(g_ui.picker_factory_btn, pal.border, 0);
    lv_obj_set_style_text_color(g_ui.picker_factory_btn, pal.text, 0);
    lv_obj_set_style_bg_color(g_ui.picker_close_btn, pal.surface2, 0);
    lv_obj_set_style_border_color(g_ui.picker_close_btn, pal.border, 0);
    lv_obj_set_style_text_color(g_ui.picker_close_btn, pal.text, 0);
    for (int i = 0; i < METRIC_COUNT; i++) {
        lv_obj_set_style_text_color(g_ui.picker_item_names[i], pal.text, 0);
        lv_obj_set_style_text_color(g_ui.picker_item_subs[i], pal.muted, 0);
    }

    lv_obj_set_style_bg_color(g_ui.ota_card, pal.surface, 0);
    lv_obj_set_style_border_color(g_ui.ota_card, pal.amber, 0);
    lv_obj_set_style_text_color(g_ui.ota_title_lbl, pal.amber, 0);
    lv_obj_set_style_bg_color(g_ui.ota_warn_box, pal.amber_bg, 0);
    lv_obj_set_style_border_color(g_ui.ota_warn_box, pal.amber, 0);
    lv_obj_set_style_text_color(g_ui.ota_warn_lbl, pal.text, 0);
    lv_obj_set_style_bg_color(g_ui.ota_addr_box, pal.bg, 0);
    lv_obj_set_style_border_color(g_ui.ota_addr_box, pal.border, 0);
    lv_obj_set_style_text_color(g_ui.ota_addr_lbl, pal.accent, 0);
    lv_obj_set_style_bg_color(g_ui.ota_dismiss_btn, pal.accent_dim, 0);
    lv_obj_set_style_border_color(g_ui.ota_dismiss_btn, pal.accent, 0);
    lv_obj_set_style_text_color(g_ui.ota_dismiss_btn, pal.text, 0);
    lv_obj_set_style_bg_color(g_ui.ota_off_btn, pal.red_bg, 0);
    lv_obj_set_style_border_color(g_ui.ota_off_btn, pal.red, 0);
    lv_obj_set_style_text_color(g_ui.ota_off_btn, pal.text, 0);

    lv_obj_set_style_bg_color(g_ui.cal_card, pal.surface, 0);
    lv_obj_set_style_border_color(g_ui.cal_card, pal.accent, 0);
    lv_obj_set_style_text_color(g_ui.cal_title_lbl, pal.accent, 0);
    lv_obj_set_style_bg_color(g_ui.cal_body_box, pal.bg, 0);
    lv_obj_set_style_border_color(g_ui.cal_body_box, pal.border, 0);
    lv_obj_set_style_text_color(g_ui.cal_guide_lbl, pal.text, 0);
    lv_obj_set_style_text_color(g_ui.cal_quality_lbl, pal.accent, 0);
    lv_obj_set_style_bg_color(g_ui.cal_save_btn, pal.accent_dim, 0);
    lv_obj_set_style_border_color(g_ui.cal_save_btn, pal.accent, 0);
    lv_obj_set_style_text_color(g_ui.cal_save_btn, pal.text, 0);
    lv_obj_set_style_bg_color(g_ui.cal_cancel_btn, pal.bg, 0);
    lv_obj_set_style_border_color(g_ui.cal_cancel_btn, pal.border, 0);
    lv_obj_set_style_text_color(g_ui.cal_cancel_btn, pal.muted, 0);

    lv_obj_set_style_bg_color(g_ui.level_card, pal.surface, 0);
    lv_obj_set_style_border_color(g_ui.level_card, pal.accent, 0);
    lv_obj_set_style_text_color(g_ui.level_title_lbl, pal.accent, 0);
    lv_obj_set_style_text_color(g_ui.level_desc_lbl, pal.muted, 0);
    lv_obj_set_style_text_color(g_ui.level_sensor_lbl, pal.muted, 0);
    for (int i = 0; i < 2; i++) {
        lv_obj_set_style_bg_color(g_ui.level_rows[i], pal.bg, 0);
        lv_obj_set_style_border_color(g_ui.level_rows[i], pal.border, 0);
        lv_obj_set_style_text_color(g_ui.level_key_lbls[i], pal.text, 0);
        lv_obj_set_style_text_color(g_ui.level_val_lbls[i], pal.amber, 0);
        lv_obj_set_style_bg_color(g_ui.level_minus_btns[i], pal.surface2, 0);
        lv_obj_set_style_border_color(g_ui.level_minus_btns[i], pal.border, 0);
        lv_obj_set_style_text_color(g_ui.level_minus_btns[i], pal.text, 0);
        lv_obj_set_style_bg_color(g_ui.level_plus_btns[i], pal.surface2, 0);
        lv_obj_set_style_border_color(g_ui.level_plus_btns[i], pal.border, 0);
        lv_obj_set_style_text_color(g_ui.level_plus_btns[i], pal.text, 0);
    }
    lv_obj_set_style_bg_color(g_ui.level_apply_btn, pal.accent_dim, 0);
    lv_obj_set_style_border_color(g_ui.level_apply_btn, pal.accent, 0);
    lv_obj_set_style_text_color(g_ui.level_apply_btn, pal.text, 0);
    lv_obj_set_style_bg_color(g_ui.level_clear_btn, pal.bg, 0);
    lv_obj_set_style_border_color(g_ui.level_clear_btn, pal.border, 0);
    lv_obj_set_style_text_color(g_ui.level_clear_btn, pal.text, 0);
    lv_obj_set_style_bg_color(g_ui.level_cancel_btn, pal.bg, 0);
    lv_obj_set_style_border_color(g_ui.level_cancel_btn, pal.border, 0);
    lv_obj_set_style_text_color(g_ui.level_cancel_btn, pal.muted, 0);
}

static void refresh_topbar(void) {
    defender_palette_t pal = get_palette(g_ui.is_night);

    for (int i = 0; i < 4; i++) {
        bool act = (i == g_ui.active_page);
        lv_obj_set_style_bg_color(g_ui.nav_tabs[i], act ? pal.surface2 : pal.bg, 0);
        lv_obj_set_style_bg_opa(g_ui.nav_tabs[i], act ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_side(g_ui.nav_tabs[i], LV_BORDER_SIDE_BOTTOM, 0);
        lv_obj_set_style_border_width(g_ui.nav_tabs[i], act ? 2 : 0, 0);
        lv_obj_set_style_border_color(g_ui.nav_tabs[i], pal.text, 0);
        lv_obj_set_style_text_color(g_ui.nav_tab_lbls[i], act ? pal.text : pal.muted, 0);
    }

    char cbuf[16];
    defender_format_clock(g_ui.telem.local_hour, g_ui.telem.local_minute,
                          g_ui.telem.time_valid, g_ui.prefs.clock_24h, cbuf, sizeof(cbuf));
    lv_label_set_text(g_ui.clock_lbl, cbuf);

    /* OBD-II status pill */
    if (g_ui.telem.obd_connected) {
        lv_obj_set_style_bg_color(g_ui.obd_dot, pal.accent, 0);
        lv_label_set_text(g_ui.obd_lbl, "OBD-II");
        lv_obj_set_style_text_color(g_ui.obd_lbl, pal.text, 0);
    } else if (g_ui.ble_repair_flash) {
        lv_obj_set_style_bg_color(g_ui.obd_dot, pal.amber, 0);
        lv_label_set_text(g_ui.obd_lbl, "SCANNING...");
        lv_obj_set_style_text_color(g_ui.obd_lbl, pal.amber, 0);
    } else {
        lv_obj_set_style_bg_color(g_ui.obd_dot, pal.amber, 0);
        lv_label_set_text(g_ui.obd_lbl, "NO OBD");
        lv_obj_set_style_text_color(g_ui.obd_lbl, pal.muted, 0);
    }

    /* Day/Night label */
    char nbuf[20];
    snprintf(nbuf, sizeof(nbuf), "%s%s",
             g_ui.is_night ? "NIGHT" : "DAY",
             g_ui.auto_dim_session ? " \xE2\x80\xA2 A" : "");
    lv_label_set_text(g_ui.night_lbl, nbuf);

    /* Contextual Layout Save Bar */
    bool dirty = !defender_layouts_equal(&g_ui.layout, &g_ui.saved_layout);
    if (dirty || g_ui.layout_saved_flash) {
        lv_obj_remove_flag(g_ui.save_layout_group, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(g_ui.obd_box, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(g_ui.night_btn, LV_OBJ_FLAG_HIDDEN);

        if (g_ui.layout_saved_flash) {
            lv_label_set_text(g_ui.save_layout_lbl, "SAVED " LV_SYMBOL_OK);
            lv_obj_add_state(g_ui.save_layout_btn, LV_STATE_DISABLED);
            lv_obj_set_style_opa(g_ui.save_layout_btn, LV_OPA_90, 0);
            lv_obj_add_flag(g_ui.revert_layout_btn, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_label_set_text(g_ui.save_layout_lbl, "SAVE DEFAULT");
            lv_obj_remove_state(g_ui.save_layout_btn, LV_STATE_DISABLED);
            lv_obj_set_style_opa(g_ui.save_layout_btn, LV_OPA_COVER, 0);
            lv_obj_remove_flag(g_ui.revert_layout_btn, LV_OBJ_FLAG_HIDDEN);
        }
    } else {
        lv_obj_add_flag(g_ui.save_layout_group, LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_state(g_ui.save_layout_btn, LV_STATE_DISABLED);
        lv_obj_remove_flag(g_ui.obd_box, LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(g_ui.night_btn, LV_OBJ_FLAG_HIDDEN);
    }
}

static void refresh_onroad(void) {
    defender_palette_t pal = get_palette(g_ui.is_night);

    for (int i = 0; i < DEFENDER_ONROAD_SLOT_COUNT; i++) {
        defender_metric_id_t mid = g_ui.layout.slots[i];
        const defender_metric_meta_t *m = defender_get_metric_meta(mid);
        bool valid = g_ui.telem.metric_valid[mid];
        float val  = g_ui.telem.metrics[mid];
        defender_alert_level_t st = defender_eval_metric(mid, val, valid, &g_ui.thresholds);
        bool slot_dirty = (g_ui.layout.slots[i] != g_ui.saved_layout.slots[i]);

        /* L663 Tile escalation: 1px normal; outlined red (dark interior) Caution; solid crimson wash Alert */
        lv_color_t border_c = (st != ALERT_NORMAL) ? pal.red : pal.border;
        lv_color_t bg_c     = (st == ALERT_CRITICAL) ? pal.red_bg : pal.surface;
        lv_obj_set_style_border_width(g_ui.gauge_tiles[i], (st != ALERT_NORMAL) ? 2 : 1, 0);
        lv_obj_set_style_border_color(g_ui.gauge_tiles[i], border_c, 0);
        lv_obj_set_style_bg_color(g_ui.gauge_tiles[i], bg_c, 0);
        lv_obj_set_style_border_color(g_ui.gauge_footers[i], pal.border, 0);

        /* Uppercase short title */
        char up[24];
        size_t n = strlen(m->name);
        if (n >= sizeof(up)) n = sizeof(up) - 1;
        for (size_t k = 0; k < n; k++) {
            char ch = m->name[k];
            up[k] = (ch >= 'a' && ch <= 'z') ? (char)(ch - 32) : ch;
        }
        up[n] = '\0';
        lv_label_set_text(g_ui.gauge_titles[i], up);
        lv_obj_set_style_text_color(g_ui.gauge_titles[i], pal.text, 0);

        /* Dirty indicator dot */
        lv_obj_set_style_bg_color(g_ui.gauge_dirty_dots[i], pal.accent, 0);
        if (slot_dirty) lv_obj_remove_flag(g_ui.gauge_dirty_dots[i], LV_OBJ_FLAG_HIDDEN);
        else            lv_obj_add_flag(g_ui.gauge_dirty_dots[i], LV_OBJ_FLAG_HIDDEN);

        /* L663 Warning Pill: hollow outlined red CAUTION vs. solid crimson-filled ALERT with white text */
        if (st == ALERT_CRITICAL) {
            lv_obj_set_style_bg_opa(g_ui.gauge_badges[i], LV_OPA_COVER, 0);
            lv_obj_set_style_bg_color(g_ui.gauge_badges[i], pal.red, 0);
            lv_obj_set_style_border_width(g_ui.gauge_badges[i], 2, 0);
            lv_obj_set_style_border_color(g_ui.gauge_badges[i], pal.red, 0);
            lv_obj_set_style_text_color(g_ui.gauge_badge_lbls[i], lv_color_hex(0xffffff), 0);
            lv_label_set_text(g_ui.gauge_badge_lbls[i], LV_SYMBOL_WARNING " ALERT");
        } else if (st == ALERT_CAUTION) {
            lv_obj_set_style_bg_opa(g_ui.gauge_badges[i], LV_OPA_TRANSP, 0);
            lv_obj_set_style_border_width(g_ui.gauge_badges[i], 2, 0);
            lv_obj_set_style_border_color(g_ui.gauge_badges[i], pal.red, 0);
            lv_obj_set_style_text_color(g_ui.gauge_badge_lbls[i], pal.red, 0);
            lv_label_set_text(g_ui.gauge_badge_lbls[i], LV_SYMBOL_UP " CAUTION");
        } else {
            lv_obj_set_style_bg_opa(g_ui.gauge_badges[i], LV_OPA_TRANSP, 0);
            lv_obj_set_style_border_width(g_ui.gauge_badges[i], 0, 0);
            lv_label_set_text(g_ui.gauge_badge_lbls[i], "");
        }

        /* Source badge */
        lv_obj_set_style_bg_color(g_ui.gauge_srcs[i], pal.bg, 0);
        lv_obj_set_style_border_color(g_ui.gauge_srcs[i], pal.border, 0);
        lv_obj_set_style_text_color(g_ui.gauge_src_lbls[i], pal.muted, 0);
        lv_label_set_text(g_ui.gauge_src_lbls[i], m->src);

        lv_obj_invalidate(g_ui.gauge_dials[i]);
    }
}

static void refresh_offroad(void) {
    defender_palette_t pal = get_palette(g_ui.is_night);
    bool imu_ok = g_ui.telem.imu_valid;
    bool gps_ok = g_ui.telem.gps_fix_valid;

    float pitch = imu_ok ? (g_ui.telem.pitch_deg - g_ui.telem.pitch_zero_offset) : 0.0f;
    float roll  = imu_ok ? (g_ui.telem.roll_deg - g_ui.telem.roll_zero_offset) : 0.0f;
    defender_alert_level_t p_st = defender_eval_angle(fabsf(pitch), g_ui.thresholds.pitch_alert_deg, imu_ok);
    defender_alert_level_t r_st = defender_eval_angle(fabsf(roll),  g_ui.thresholds.roll_alert_deg,  imu_ok);
    defender_alert_level_t worst = (p_st == ALERT_CRITICAL || r_st == ALERT_CRITICAL) ? ALERT_CRITICAL :
                                   (p_st == ALERT_CAUTION  || r_st == ALERT_CAUTION)  ? ALERT_CAUTION  : ALERT_NORMAL;

    /* Horizon panel & inner sky */
    lv_obj_set_style_bg_color(g_ui.horizon_panel, pal.surface, 0);
    lv_obj_set_style_border_width(g_ui.horizon_panel, (worst != ALERT_NORMAL) ? 2 : 1, 0);
    lv_obj_set_style_border_color(g_ui.horizon_panel,
                                  (worst != ALERT_NORMAL) ? pal.red : pal.border, 0);
    lv_obj_set_style_bg_color(g_ui.horizon_clip, pal.sky, 0);
    lv_obj_invalidate(g_ui.horizon_clip);
    lv_obj_invalidate(g_ui.horizon_outer);

    /* Pitch box (L663: outlined red dark box in Warn, red-tinted box + white text in Alert) */
    lv_obj_set_style_border_width(g_ui.pitch_box, (p_st != ALERT_NORMAL) ? 2 : 1, 0);
    lv_obj_set_style_border_color(g_ui.pitch_box, (p_st != ALERT_NORMAL) ? pal.red : pal.border, 0);
    lv_obj_set_style_bg_color(g_ui.pitch_box, (p_st == ALERT_CRITICAL) ? pal.red_bg : pal.bg, 0);
    lv_obj_set_style_text_color(g_ui.pitch_hdr_lbl, pal.muted, 0);
    lv_obj_set_style_text_color(g_ui.pitch_dir_lbl, pal.muted, 0);
    lv_obj_set_style_text_color(g_ui.pitch_val_lbl,
                                (p_st == ALERT_CRITICAL) ? lv_color_hex(0xffffff) :
                                (p_st == ALERT_CAUTION)  ? pal.red : (imu_ok ? pal.text : pal.muted), 0);
    if (!imu_ok) {
        lv_label_set_text(g_ui.pitch_dir_lbl, "NO IMU");
        lv_label_set_text(g_ui.pitch_val_lbl, "--");
    } else {
        lv_label_set_text(g_ui.pitch_dir_lbl, pitch > 0.5f ? "NOSE UP" : pitch < -0.5f ? "NOSE DOWN" : "LEVEL");
        char pbuf[16];
        snprintf(pbuf, sizeof(pbuf), "%.0f\xC2\xB0", fabsf(pitch));
        lv_label_set_text(g_ui.pitch_val_lbl, pbuf);
    }

    /* Roll box (L663: outlined red dark box in Warn, red-tinted box + white text in Alert) */
    lv_obj_set_style_border_width(g_ui.roll_box, (r_st != ALERT_NORMAL) ? 2 : 1, 0);
    lv_obj_set_style_border_color(g_ui.roll_box, (r_st != ALERT_NORMAL) ? pal.red : pal.border, 0);
    lv_obj_set_style_bg_color(g_ui.roll_box, (r_st == ALERT_CRITICAL) ? pal.red_bg : pal.bg, 0);
    lv_obj_set_style_text_color(g_ui.roll_hdr_lbl, pal.muted, 0);
    lv_obj_set_style_text_color(g_ui.roll_dir_lbl, pal.muted, 0);
    lv_obj_set_style_text_color(g_ui.roll_val_lbl,
                                (r_st == ALERT_CRITICAL) ? lv_color_hex(0xffffff) :
                                (r_st == ALERT_CAUTION)  ? pal.red : (imu_ok ? pal.text : pal.muted), 0);
    if (!imu_ok) {
        lv_label_set_text(g_ui.roll_dir_lbl, "NO IMU");
        lv_label_set_text(g_ui.roll_val_lbl, "--");
    } else {
        lv_label_set_text(g_ui.roll_dir_lbl, roll > 0.5f ? "RIGHT" : roll < -0.5f ? "LEFT" : "LEVEL");
        char rbuf[16];
        snprintf(rbuf, sizeof(rbuf), "%.0f\xC2\xB0", fabsf(roll));
        lv_label_set_text(g_ui.roll_val_lbl, rbuf);
    }

    /* SET LEVEL button (1px neutral border + surface2 fill) */
    lv_obj_set_style_border_width(g_ui.zero_btn, 1, 0);
    lv_obj_set_style_border_color(g_ui.zero_btn, pal.border, 0);
    lv_obj_set_style_bg_color(g_ui.zero_btn, pal.surface2, 0);
    lv_obj_set_style_text_color(g_ui.zero_btn_lbl, imu_ok ? pal.text : pal.muted, 0);
    if (imu_ok) lv_obj_remove_state(g_ui.zero_btn, LV_STATE_DISABLED);
    else        lv_obj_add_state(g_ui.zero_btn, LV_STATE_DISABLED);
    lv_label_set_text(g_ui.zero_btn_lbl, g_ui.zero_flash ? ("LEVEL SAVED " LV_SYMBOL_OK) : "SET LEVEL");
    if (g_ui.level_modal_open) {
        refresh_level_modal();
    }

    /* Right Top Card: Compass / GPS Heading / Elevation */
    lv_obj_set_style_bg_color(g_ui.compass_card, pal.surface, 0);
    lv_obj_set_style_border_color(g_ui.compass_card, pal.border, 0);
    lv_obj_set_style_text_color(g_ui.compass_title_lbl, pal.muted, 0);
    lv_obj_set_style_text_color(g_ui.gps_hdg_title_lbl, pal.muted, 0);
    lv_obj_set_style_text_color(g_ui.elev_title_lbl, pal.muted, 0);
    lv_obj_t *rows[4] = { g_ui.compass_row, g_ui.compass_tape, g_ui.gps_hdg_row, g_ui.elev_row };
    for (int i = 0; i < 4; i++) {
        lv_obj_set_style_bg_color(rows[i], pal.bg, 0);
        lv_obj_set_style_border_color(rows[i], pal.border, 0);
    }

    if (!imu_ok) {
        lv_label_set_text(g_ui.compass_title_lbl, "COMPASS\nNO IMU");
        lv_label_set_text(g_ui.compass_val_lbl, "---\xC2\xB0");
        lv_obj_set_style_text_color(g_ui.compass_val_lbl, pal.muted, 0);
    } else {
        lv_label_set_text(g_ui.compass_title_lbl, "COMPASS\nMAGNETIC");
        int h = defender_normalize_heading(g_ui.telem.heading_deg);
        char hbuf[24];
        snprintf(hbuf, sizeof(hbuf), "%s %03d\xC2\xB0", defender_heading_cardinal(g_ui.telem.heading_deg), h);
        lv_label_set_text(g_ui.compass_val_lbl, hbuf);
        lv_obj_set_style_text_color(g_ui.compass_val_lbl, pal.text, 0);
    }
    lv_obj_invalidate(g_ui.compass_tape);

    /* GPS Heading */
    float speed = g_ui.telem.metrics[METRIC_GPS_SPEED_MPH];
    float gps_hdg = g_ui.telem.metrics[METRIC_GPS_HEADING_DEG];
    lv_obj_set_style_text_color(g_ui.gps_hdg_sub_lbl, pal.muted, 0);
    if (!gps_ok) {
        lv_label_set_text(g_ui.gps_hdg_sub_lbl, "SEARCHING FOR SATELLITES");
        lv_label_set_text(g_ui.gps_hdg_val_lbl, "NO FIX");
        lv_obj_set_style_text_font(g_ui.gps_hdg_val_lbl, &lv_font_montserrat_24, 0);
        lv_obj_set_style_text_color(g_ui.gps_hdg_val_lbl, pal.muted, 0);
    } else if (speed < 3.0f) {
        lv_label_set_text(g_ui.gps_hdg_sub_lbl, "MOVE >3 MPH FOR GPS COURSE");
        lv_label_set_text(g_ui.gps_hdg_val_lbl, "STOPPED");
        lv_obj_set_style_text_font(g_ui.gps_hdg_val_lbl, &lv_font_montserrat_24, 0);
        lv_obj_set_style_text_color(g_ui.gps_hdg_val_lbl, pal.muted, 0);
    } else {
        int gh = defender_normalize_heading(gps_hdg);
        char gbuf[24];
        snprintf(gbuf, sizeof(gbuf), "%s %03d\xC2\xB0", defender_heading_cardinal(gps_hdg), gh);
        lv_label_set_text(g_ui.gps_hdg_sub_lbl, "GPS COURSE");
        lv_label_set_text(g_ui.gps_hdg_val_lbl, gbuf);
        lv_obj_set_style_text_font(g_ui.gps_hdg_val_lbl, &lv_font_montserrat_42, 0);
        lv_obj_set_style_text_color(g_ui.gps_hdg_val_lbl, pal.text, 0);
    }

    /* Elevation */
    char ebuf[24], efull[32];
    defender_format_elevation(g_ui.telem.elevation_ft, gps_ok, ebuf, sizeof(ebuf));
    snprintf(efull, sizeof(efull), "%s FT", ebuf);
    lv_label_set_text(g_ui.elev_val_lbl, efull);
    lv_obj_set_style_text_color(g_ui.elev_val_lbl, gps_ok ? pal.text : pal.muted, 0);

    /* Right Bottom Card: 2x2 Trail Thermal & Stress Markers */
    lv_obj_set_style_bg_color(g_ui.stress_card, pal.surface, 0);
    lv_obj_set_style_border_color(g_ui.stress_card, pal.border, 0);
    lv_obj_set_style_text_color(g_ui.stress_title_lbl, pal.muted, 0);

    for (int i = 0; i < 4; i++) {
        defender_metric_id_t mid = kStressMetrics[i];
        const defender_metric_meta_t *m = defender_get_metric_meta(mid);
        bool valid = g_ui.telem.metric_valid[mid];
        float val  = g_ui.telem.metrics[mid];
        defender_alert_level_t st = defender_eval_metric(mid, val, valid, &g_ui.thresholds);

        lv_obj_set_style_border_width(g_ui.stress_tiles[i], (st != ALERT_NORMAL) ? 2 : 1, 0);
        lv_obj_set_style_border_color(g_ui.stress_tiles[i], (st != ALERT_NORMAL) ? pal.red : pal.border, 0);
        lv_obj_set_style_bg_color(g_ui.stress_tiles[i], (st == ALERT_CRITICAL) ? pal.red_bg : pal.bg, 0);
        lv_obj_set_style_text_color(g_ui.stress_name_lbls[i], pal.muted, 0);
        lv_obj_set_style_text_color(g_ui.stress_val_lbls[i],
                                    (st == ALERT_CRITICAL) ? lv_color_hex(0xffffff) :
                                    (st == ALERT_CAUTION)  ? pal.red : (valid ? pal.text : pal.muted), 0);

        char vbuf[16], full[28];
        defender_format_metric_value(mid, val, valid, vbuf, sizeof(vbuf));
        snprintf(full, sizeof(full), "%s %s", vbuf, m->unit);
        lv_label_set_text(g_ui.stress_val_lbls[i], full);
    }

    /* GPS Footer Bar */
    lv_obj_set_style_bg_color(g_ui.gps_footer, pal.surface, 0);
    lv_obj_set_style_border_width(g_ui.gps_footer, 1, 0);
    lv_obj_set_style_border_color(g_ui.gps_footer, pal.border, 0);

    char fixbuf[40], cbuf[48], sbuf[32];
    if (gps_ok) {
        lv_obj_set_style_bg_color(g_ui.gps_fix_dot, pal.accent, 0);
        lv_obj_set_style_text_color(g_ui.gps_fix_lbl, pal.accent, 0);
        snprintf(fixbuf, sizeof(fixbuf), "GPS 3D FIX (%u SAT)", (unsigned)g_ui.telem.gps_satellites);
        snprintf(sbuf, sizeof(sbuf), "GPS SPEED  %.0f MPH", speed);
        lv_obj_set_style_text_color(g_ui.gps_coords_lbl, pal.text, 0);
        lv_obj_set_style_text_color(g_ui.gps_speed_lbl, pal.text, 0);
    } else {
        lv_obj_set_style_bg_color(g_ui.gps_fix_dot, pal.amber, 0);
        lv_obj_set_style_text_color(g_ui.gps_fix_lbl, pal.amber, 0);
        snprintf(fixbuf, sizeof(fixbuf), "GPS SEARCHING (%u SAT)", (unsigned)g_ui.telem.gps_satellites);
        snprintf(sbuf, sizeof(sbuf), "GPS SPEED  -- MPH");
        lv_obj_set_style_text_color(g_ui.gps_coords_lbl, pal.muted, 0);
        lv_obj_set_style_text_color(g_ui.gps_speed_lbl, pal.muted, 0);
    }
    defender_format_coords(g_ui.telem.latitude_deg, g_ui.telem.longitude_deg, gps_ok, cbuf, sizeof(cbuf));
    lv_label_set_text(g_ui.gps_fix_lbl, fixbuf);
    lv_label_set_text(g_ui.gps_coords_lbl, cbuf);
    lv_label_set_text(g_ui.gps_speed_lbl, sbuf);
}

static void refresh_chassis(void) {
    defender_palette_t pal = get_palette(g_ui.is_night);
    const defender_telemetry_t *t = &g_ui.telem;

    /* Left vehicle panel */
    lv_obj_set_style_bg_color(g_ui.chassis_veh_card, pal.surface, 0);
    lv_obj_set_style_border_color(g_ui.chassis_veh_card, pal.border, 0);
    lv_obj_set_style_text_color(g_ui.chassis_veh_hdr, pal.muted, 0);
    lv_obj_set_style_text_color(g_ui.chassis_veh_sub, pal.muted, 0);
    lv_obj_set_style_image_recolor(g_ui.chassis_veh_img, lv_color_hex(0xff7838), 0);
    lv_obj_set_style_image_recolor_opa(g_ui.chassis_veh_img, g_ui.is_night ? LV_OPA_50 : LV_OPA_TRANSP, 0);
    lv_obj_invalidate(g_ui.chassis_diagram);

    for (int i = 0; i < 4; i++) {
        bool psi_ok = t->tire_psi_valid[i] && isfinite(t->tire_psi[i]);
        defender_alert_level_t st = defender_eval_tire_psi(t->tire_psi[i], psi_ok);
        lv_obj_set_style_border_width(g_ui.chassis_corner_cards[i], (st != ALERT_NORMAL) ? 2 : 1, 0);
        lv_obj_set_style_border_color(g_ui.chassis_corner_cards[i],
                                      (st == ALERT_CRITICAL) ? pal.red :
                                      (st == ALERT_CAUTION)  ? pal.amber : pal.border, 0);
        lv_obj_set_style_bg_color(g_ui.chassis_corner_cards[i],
                                  (st == ALERT_CRITICAL) ? pal.red_bg : pal.bg, 0);
        lv_obj_set_style_text_color(g_ui.chassis_corner_titles[i], pal.muted, 0);
        lv_obj_set_style_text_color(g_ui.chassis_wheel_spd_lbls[i], t->wheel_speed_valid ? pal.text : pal.muted, 0);
        lv_obj_set_style_text_color(g_ui.chassis_tire_psi_lbls[i],
                                    (st == ALERT_CRITICAL) ? lv_color_hex(0xffffff) :
                                    (st == ALERT_CAUTION)  ? pal.amber : (psi_ok ? pal.text : pal.muted), 0);
        lv_obj_set_style_bg_color(g_ui.chassis_tire_dividers[i], pal.border, 0);
        lv_obj_set_style_text_color(g_ui.chassis_tire_tmp_keys[i], pal.muted, 0);
        lv_obj_set_style_text_color(g_ui.chassis_tire_tmp_lbls[i], t->tire_temp_valid[i] ? pal.text : pal.muted, 0);
        lv_obj_set_style_text_color(g_ui.chassis_air_keys[i], pal.muted, 0);
        lv_obj_set_style_text_color(g_ui.chassis_air_lbls[i], t->air_spring_valid[i] ? pal.text : pal.muted, 0);

        char buf[32];
        if (psi_ok) snprintf(buf, sizeof(buf), "%.1f PSI", t->tire_psi[i]);
        else        snprintf(buf, sizeof(buf), "-- PSI");
        lv_label_set_text(g_ui.chassis_tire_psi_lbls[i], buf);

        if (t->tire_temp_valid[i] && isfinite(t->tire_temp_f[i]))
            snprintf(buf, sizeof(buf), "%.0f\xC2\xB0" "F", t->tire_temp_f[i]);
        else
            snprintf(buf, sizeof(buf), "--");
        lv_label_set_text(g_ui.chassis_tire_tmp_lbls[i], buf);

        if (t->air_spring_valid[i] && isfinite(t->air_spring_psi[i]))
            snprintf(buf, sizeof(buf), "%.1f PSI", t->air_spring_psi[i]);
        else
            snprintf(buf, sizeof(buf), "-- PSI");
        lv_label_set_text(g_ui.chassis_air_lbls[i], buf);

        if (t->wheel_speed_valid && isfinite(t->wheel_speed_mph[i]))
            snprintf(buf, sizeof(buf), "%.0f MPH", t->wheel_speed_mph[i]);
        else
            snprintf(buf, sizeof(buf), "-- MPH");
        lv_label_set_text(g_ui.chassis_wheel_spd_lbls[i], buf);
    }

    /* Right Card 1: Air Suspension & Terrain */
    lv_obj_set_style_bg_color(g_ui.chassis_susp_card, pal.surface, 0);
    lv_obj_set_style_border_color(g_ui.chassis_susp_card, pal.border, 0);
    lv_obj_set_style_text_color(g_ui.chassis_susp_hdr, pal.muted, 0);
    lv_obj_set_style_bg_color(g_ui.chassis_height_box, pal.bg, 0);
    lv_obj_set_style_border_color(g_ui.chassis_height_box, pal.border, 0);
    lv_obj_set_style_text_color(g_ui.chassis_height_key, pal.muted, 0);
    lv_obj_set_style_text_color(g_ui.chassis_height_val, t->susp_height_valid ? pal.text : pal.muted, 0);
    lv_obj_set_style_bg_color(g_ui.chassis_terrain_box, pal.bg, 0);
    lv_obj_set_style_border_color(g_ui.chassis_terrain_box, pal.border, 0);
    lv_obj_set_style_text_color(g_ui.chassis_terrain_key, pal.muted, 0);
    lv_obj_set_style_text_color(g_ui.chassis_terrain_val, t->terrain_mode_valid ? pal.text : pal.muted, 0);

    char hbuf[24], tbuf[24];
    defender_format_susp_height(t->susp_height_raw, t->susp_height_valid, hbuf, sizeof(hbuf));
    defender_format_terrain_mode(t->terrain_mode_raw, t->terrain_mode_valid, tbuf, sizeof(tbuf));
    lv_label_set_text(g_ui.chassis_height_val, hbuf);
    lv_label_set_text(g_ui.chassis_terrain_val, tbuf);

    int h_lvl = !t->susp_height_valid ? -1 :
                (t->susp_height_raw <= 0x02u) ? 0 :
                (t->susp_height_raw <= 0x04u) ? 1 : 2;
    for (int b = 0; b < 3; b++) {
        lv_obj_set_style_bg_color(g_ui.chassis_height_bars[b],
                                  (h_lvl >= 0 && b <= h_lvl) ? pal.accent : pal.surface2, 0);
    }

    /* Right Card 2: Drivetrain & Torque */
    lv_obj_set_style_bg_color(g_ui.chassis_drive_card, pal.surface, 0);
    lv_obj_set_style_border_color(g_ui.chassis_drive_card, pal.border, 0);
    lv_obj_set_style_text_color(g_ui.chassis_drive_hdr, pal.muted, 0);
    lv_obj_t *dboxes[3] = { g_ui.chassis_gear_box, g_ui.chassis_tcase_box, g_ui.chassis_torque_box };
    lv_obj_t *dkeys[3]  = { g_ui.chassis_gear_key, g_ui.chassis_tcase_key, g_ui.chassis_torque_key };
    for (int i = 0; i < 3; i++) {
        lv_obj_set_style_bg_color(dboxes[i], pal.bg, 0);
        lv_obj_set_style_border_color(dboxes[i], pal.border, 0);
        lv_obj_set_style_text_color(dkeys[i], pal.muted, 0);
    }
    char gbuf[16];
    defender_format_gear(t->gear_raw, t->gear_valid, gbuf, sizeof(gbuf));
    lv_label_set_text(g_ui.chassis_gear_val, gbuf);
    lv_obj_set_style_text_color(g_ui.chassis_gear_val, t->gear_valid ? pal.text : pal.muted, 0);

    if (t->tcase_valid) {
        lv_label_set_text(g_ui.chassis_tcase_val, t->tcase_high_range ? "4-HI" : "4-LO");
        lv_obj_set_style_text_color(g_ui.chassis_tcase_val, t->tcase_high_range ? pal.accent : pal.amber, 0);
    } else {
        lv_label_set_text(g_ui.chassis_tcase_val, "--");
        lv_obj_set_style_text_color(g_ui.chassis_tcase_val, pal.muted, 0);
    }

    if (t->engine_torque_valid && isfinite(t->engine_torque_lbft)) {
        char qbuf[24];
        snprintf(qbuf, sizeof(qbuf), "%.0f LB-FT", t->engine_torque_lbft);
        lv_label_set_text(g_ui.chassis_torque_val, qbuf);
        lv_obj_set_style_text_color(g_ui.chassis_torque_val, pal.text, 0);
    } else {
        lv_label_set_text(g_ui.chassis_torque_val, "-- LB-FT");
        lv_obj_set_style_text_color(g_ui.chassis_torque_val, pal.muted, 0);
    }

    /* Right Card 3: 48V MHEV Battery Health */
    defender_alert_level_t mh_st = defender_eval_mhev_health(
        t->mhev_pack_v, t->mhev_pack_v_valid,
        t->mhev_cell_max_mv, t->mhev_cell_min_mv, t->mhev_cells_valid,
        t->mhev_temp_max_f, t->mhev_temp_valid);

    lv_obj_set_style_bg_color(g_ui.chassis_mhev_card, pal.surface, 0);
    lv_obj_set_style_border_color(g_ui.chassis_mhev_card,
                                  (mh_st == ALERT_CRITICAL) ? pal.red :
                                  (mh_st == ALERT_CAUTION)  ? pal.amber : pal.border, 0);
    lv_obj_set_style_text_color(g_ui.chassis_mhev_hdr, pal.muted, 0);

    bool any_mhev = t->metric_valid[METRIC_MHEV_SOC_PCT] || t->mhev_pack_v_valid ||
                    t->mhev_cells_valid || t->mhev_temp_valid;
    if (!any_mhev) {
        lv_label_set_text(g_ui.chassis_mhev_badge_lbl, "NO DATA");
        lv_obj_set_style_bg_color(g_ui.chassis_mhev_badge, pal.bg, 0);
        lv_obj_set_style_border_color(g_ui.chassis_mhev_badge, pal.border, 0);
        lv_obj_set_style_text_color(g_ui.chassis_mhev_badge_lbl, pal.muted, 0);
    } else if (mh_st == ALERT_CRITICAL) {
        lv_label_set_text(g_ui.chassis_mhev_badge_lbl, "ALERT");
        lv_obj_set_style_bg_color(g_ui.chassis_mhev_badge, pal.red_bg, 0);
        lv_obj_set_style_border_color(g_ui.chassis_mhev_badge, pal.red, 0);
        lv_obj_set_style_text_color(g_ui.chassis_mhev_badge_lbl, pal.red, 0);
    } else if (mh_st == ALERT_CAUTION) {
        lv_label_set_text(g_ui.chassis_mhev_badge_lbl, "WATCH");
        lv_obj_set_style_bg_color(g_ui.chassis_mhev_badge, pal.amber_bg, 0);
        lv_obj_set_style_border_color(g_ui.chassis_mhev_badge, pal.amber, 0);
        lv_obj_set_style_text_color(g_ui.chassis_mhev_badge_lbl, pal.amber, 0);
    } else {
        lv_label_set_text(g_ui.chassis_mhev_badge_lbl, "HEALTHY");
        lv_obj_set_style_bg_color(g_ui.chassis_mhev_badge, pal.accent_dim, 0);
        lv_obj_set_style_border_color(g_ui.chassis_mhev_badge, pal.accent, 0);
        lv_obj_set_style_text_color(g_ui.chassis_mhev_badge_lbl, pal.accent, 0);
    }

    for (int i = 0; i < 4; i++) {
        lv_obj_set_style_bg_color(g_ui.chassis_mhev_boxes[i], pal.bg, 0);
        lv_obj_set_style_border_color(g_ui.chassis_mhev_boxes[i], pal.border, 0);
        lv_obj_set_style_text_color(g_ui.chassis_mhev_keys[i], pal.muted, 0);
    }

    char mbuf[32];
    if (t->metric_valid[METRIC_MHEV_SOC_PCT]) {
        snprintf(mbuf, sizeof(mbuf), "%.0f%%", t->metrics[METRIC_MHEV_SOC_PCT]);
        lv_obj_set_style_text_color(g_ui.chassis_mhev_vals[0], pal.text, 0);
    } else {
        snprintf(mbuf, sizeof(mbuf), "--");
        lv_obj_set_style_text_color(g_ui.chassis_mhev_vals[0], pal.muted, 0);
    }
    lv_label_set_text(g_ui.chassis_mhev_vals[0], mbuf);

    if (t->mhev_pack_v_valid && isfinite(t->mhev_pack_v)) {
        snprintf(mbuf, sizeof(mbuf), "%.2f V", t->mhev_pack_v);
        lv_obj_set_style_text_color(g_ui.chassis_mhev_vals[1], pal.text, 0);
    } else {
        snprintf(mbuf, sizeof(mbuf), "-- V");
        lv_obj_set_style_text_color(g_ui.chassis_mhev_vals[1], pal.muted, 0);
    }
    lv_label_set_text(g_ui.chassis_mhev_vals[1], mbuf);

    if (t->mhev_cells_valid && t->mhev_cell_max_mv >= t->mhev_cell_min_mv) {
        unsigned dmv = (unsigned)(t->mhev_cell_max_mv - t->mhev_cell_min_mv);
        snprintf(mbuf, sizeof(mbuf), "d%u mV", dmv);
        lv_obj_set_style_text_color(g_ui.chassis_mhev_vals[2],
                                    dmv >= 100u ? pal.red : dmv >= 50u ? pal.amber : pal.accent, 0);
        char csub[32];
        snprintf(csub, sizeof(csub), "%u-%u mV", (unsigned)t->mhev_cell_min_mv, (unsigned)t->mhev_cell_max_mv);
        lv_label_set_text(g_ui.chassis_mhev_cell_sub, csub);
    } else {
        snprintf(mbuf, sizeof(mbuf), "-- mV");
        lv_obj_set_style_text_color(g_ui.chassis_mhev_vals[2], pal.muted, 0);
        lv_label_set_text(g_ui.chassis_mhev_cell_sub, "--");
    }
    lv_label_set_text(g_ui.chassis_mhev_vals[2], mbuf);
    lv_obj_set_style_text_color(g_ui.chassis_mhev_cell_sub, pal.muted, 0);

    if (t->mhev_temp_valid && isfinite(t->mhev_temp_max_f) && isfinite(t->mhev_temp_min_f)) {
        snprintf(mbuf, sizeof(mbuf), "%.0f-%.0f\xC2\xB0" "F", t->mhev_temp_min_f, t->mhev_temp_max_f);
        lv_obj_set_style_text_color(g_ui.chassis_mhev_vals[3], pal.text, 0);
    } else {
        snprintf(mbuf, sizeof(mbuf), "--\xC2\xB0" "F");
        lv_obj_set_style_text_color(g_ui.chassis_mhev_vals[3], pal.muted, 0);
    }
    lv_label_set_text(g_ui.chassis_mhev_vals[3], mbuf);
}

static void style_toggle_button(lv_obj_t *btn, lv_obj_t *dot, lv_obj_t *lbl,
                                bool selected, bool amber_mode, const defender_palette_t *pal) {
    if (selected) {
        lv_color_t c  = amber_mode ? pal->amber    : pal->accent;
        lv_color_t bg = amber_mode ? pal->amber_bg : pal->accent_dim;
        lv_obj_set_style_border_color(btn, c, 0);
        lv_obj_set_style_bg_color(btn, bg, 0);
        lv_obj_set_style_text_color(lbl, pal->text, 0);
        lv_obj_set_style_border_color(dot, c, 0);
        lv_obj_set_style_bg_color(dot, c, 0);
        lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
    } else {
        lv_obj_set_style_border_color(btn, pal->border, 0);
        lv_obj_set_style_bg_color(btn, pal->bg, 0);
        lv_obj_set_style_text_color(lbl, pal->muted, 0);
        lv_obj_set_style_border_color(dot, pal->muted, 0);
        lv_obj_set_style_bg_opa(dot, LV_OPA_TRANSP, 0);
    }
}

static void refresh_diagnostics(void) {
    defender_palette_t pal = get_palette(g_ui.is_night);

    for (int i = 0; i < 3; i++) {
        lv_obj_set_style_bg_color(g_ui.diag_cards[i], pal.surface, 0);
        lv_obj_set_style_border_color(g_ui.diag_cards[i], pal.border, 0);
        lv_obj_set_style_text_color(g_ui.diag_hdrs[i], pal.muted, 0);
        lv_obj_set_style_border_color(g_ui.diag_hdrs[i], pal.border, 0);
    }

    /* Column 1: DTCs */
    lv_obj_set_style_bg_color(g_ui.dtc_list_box, pal.bg, 0);
    lv_obj_set_style_border_color(g_ui.dtc_list_box, pal.border, 0);
    lv_obj_set_style_bg_color(g_ui.dtc_scan_btn, pal.accent_dim, 0);
    lv_obj_set_style_border_color(g_ui.dtc_scan_btn, pal.accent, 0);
    lv_obj_set_style_text_color(g_ui.dtc_scan_btn, pal.text, 0);
    lv_obj_set_style_bg_color(g_ui.dtc_clear_btn, pal.red_bg, 0);
    lv_obj_set_style_border_color(g_ui.dtc_clear_btn, pal.red, 0);
    lv_obj_set_style_text_color(g_ui.dtc_clear_btn, pal.text, 0);

    if (g_ui.dtc_disconnected_msg && !g_ui.telem.obd_connected) {
        lv_label_set_text(g_ui.dtc_status_lbl, "OBD-II NOT CONNECTED");
        lv_obj_set_style_text_color(g_ui.dtc_status_lbl, pal.amber, 0);
    } else if (g_ui.telem.dtc_scan_in_progress) {
        lv_label_set_text(g_ui.dtc_status_lbl, "SCANNING ECU VIA OBD-II...");
        lv_obj_set_style_text_color(g_ui.dtc_status_lbl, pal.muted, 0);
    } else if (g_ui.telem.dtc_count == 0) {
        lv_label_set_text(g_ui.dtc_status_lbl, "NO ACTIVE FAULT CODES\nOBD-II Mode 03 Clean");
        lv_obj_set_style_text_color(g_ui.dtc_status_lbl, pal.accent, 0);
    } else {
        char dbuf[700];
        dbuf[0] = '\0';
        size_t pos = 0;
        uint8_t cnt = g_ui.telem.dtc_count;
        if (cnt > DEFENDER_MAX_DTCS) cnt = DEFENDER_MAX_DTCS;
        for (uint8_t i = 0; i < cnt && pos < sizeof(dbuf) - 1; i++) {
            size_t rem = sizeof(dbuf) - pos;
            int w = snprintf(dbuf + pos, rem, "%s%s: %s",
                             i > 0 ? "\n\n" : "",
                             g_ui.telem.dtc_codes[i],
                             g_ui.telem.dtc_descs[i][0] ? g_ui.telem.dtc_descs[i] : "Active Fault");
            if (w > 0) {
                pos += ((size_t)w < rem) ? (size_t)w : (rem - 1);
            }
        }
        lv_label_set_text(g_ui.dtc_status_lbl, dbuf);
        lv_obj_set_style_text_color(g_ui.dtc_status_lbl, pal.red, 0);
    }

    /* Column 2: Warning Thresholds */
    bool any_dirty = false;
    defender_thresholds_t fac = defender_default_thresholds();
    bool differs_factory = !defender_thresholds_equal(&g_ui.saved_thresholds, &fac);

    for (int i = 0; i < THRESH_COUNT; i++) {
        const defender_thresh_meta_t *tm = defender_get_thresh_meta((defender_thresh_id_t)i);
        float cur = defender_get_thresh_value(&g_ui.thresholds, (defender_thresh_id_t)i);
        float sav = defender_get_thresh_value(&g_ui.saved_thresholds, (defender_thresh_id_t)i);
        bool dirty = fabsf(cur - sav) > 0.01f;
        if (dirty) any_dirty = true;

        lv_obj_set_style_bg_color(g_ui.thresh_rows[i], dirty ? pal.accent_dim : pal.bg, 0);
        lv_obj_set_style_border_color(g_ui.thresh_rows[i], dirty ? pal.accent : pal.border, 0);
        lv_obj_set_style_text_color(g_ui.thresh_name_lbls[i], pal.text, 0);
        lv_obj_set_style_text_color(g_ui.thresh_val_lbls[i], pal.amber, 0);

        lv_obj_set_style_bg_color(g_ui.thresh_minus_btns[i], pal.surface2, 0);
        lv_obj_set_style_border_color(g_ui.thresh_minus_btns[i], pal.border, 0);
        lv_obj_set_style_text_color(g_ui.thresh_minus_btns[i], pal.text, 0);
        lv_obj_set_style_bg_color(g_ui.thresh_plus_btns[i], pal.surface2, 0);
        lv_obj_set_style_border_color(g_ui.thresh_plus_btns[i], pal.border, 0);
        lv_obj_set_style_text_color(g_ui.thresh_plus_btns[i], pal.text, 0);

        char nbuf[40], vbuf[20];
        snprintf(nbuf, sizeof(nbuf), "%s%s", tm->label, dirty ? " *" : "");
        lv_label_set_text(g_ui.thresh_name_lbls[i], nbuf);
        if (tm->decimals == 1) snprintf(vbuf, sizeof(vbuf), "%.1f%s", cur, tm->unit);
        else                   snprintf(vbuf, sizeof(vbuf), "%.0f%s", cur, tm->unit);
        lv_label_set_text(g_ui.thresh_val_lbls[i], vbuf);
    }

    /* 4 mutually exclusive states for threshold action bar */
    lv_obj_set_style_bg_color(g_ui.thresh_save_btn, pal.accent_dim, 0);
    lv_obj_set_style_border_color(g_ui.thresh_save_btn, pal.accent, 0);
    lv_obj_set_style_text_color(g_ui.thresh_save_lbl, pal.text, 0);
    lv_obj_set_style_bg_color(g_ui.thresh_revert_btn, pal.bg, 0);
    lv_obj_set_style_border_color(g_ui.thresh_revert_btn, pal.border, 0);
    lv_obj_set_style_text_color(g_ui.thresh_revert_btn, pal.muted, 0);
    lv_obj_set_style_bg_color(g_ui.thresh_factory_btn, pal.bg, 0);
    lv_obj_set_style_border_color(g_ui.thresh_factory_btn, pal.border, 0);
    lv_obj_set_style_text_color(g_ui.thresh_factory_btn, pal.muted, 0);

    if (any_dirty) {
        lv_label_set_text(g_ui.thresh_save_lbl, "MAKE DEFAULT");
        lv_obj_remove_state(g_ui.thresh_save_btn, LV_STATE_DISABLED);
        lv_obj_set_style_opa(g_ui.thresh_save_btn, LV_OPA_COVER, 0);
        lv_obj_remove_flag(g_ui.thresh_save_btn, LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(g_ui.thresh_revert_btn, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(g_ui.thresh_factory_btn, LV_OBJ_FLAG_HIDDEN);
    } else if (g_ui.thresh_saved_flash) {
        lv_label_set_text(g_ui.thresh_save_lbl, "SAVED AS DEFAULT " LV_SYMBOL_OK);
        lv_obj_add_state(g_ui.thresh_save_btn, LV_STATE_DISABLED);
        lv_obj_set_style_opa(g_ui.thresh_save_btn, LV_OPA_90, 0);
        lv_obj_remove_flag(g_ui.thresh_save_btn, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(g_ui.thresh_revert_btn, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(g_ui.thresh_factory_btn, LV_OBJ_FLAG_HIDDEN);
    } else if (differs_factory) {
        lv_obj_add_flag(g_ui.thresh_save_btn, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(g_ui.thresh_revert_btn, LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(g_ui.thresh_factory_btn, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(g_ui.thresh_save_btn, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(g_ui.thresh_revert_btn, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(g_ui.thresh_factory_btn, LV_OBJ_FLAG_HIDDEN);
    }

    /* Column 3: System status rows (7 rows incl. 48V MHEV Health & Version) */
    for (int i = 0; i < 7; i++) {
        lv_obj_set_style_bg_color(g_ui.sys_rows[i], pal.bg, 0);
        lv_obj_set_style_border_color(g_ui.sys_rows[i], pal.border, 0);
        lv_obj_set_style_text_color(g_ui.sys_key_lbls[i], pal.muted, 0);
        lv_obj_set_style_text_color(g_ui.sys_val_lbls[i], pal.text, 0);
    }

    lv_label_set_text(g_ui.sys_val_lbls[0], g_ui.auto_dim_session ? "ON" : "OFF");
    lv_label_set_text(g_ui.sys_val_lbls[1], g_ui.prefs.clock_24h ? "24-Hour" : "12-Hour");

    char gbuf[36];
    if (g_ui.telem.gps_fix_valid) {
        snprintf(gbuf, sizeof(gbuf), "3D Fix \xE2\x80\xA2 %u Sat", (unsigned)g_ui.telem.gps_satellites);
        lv_obj_set_style_text_color(g_ui.sys_val_lbls[2], pal.accent, 0);
    } else {
        snprintf(gbuf, sizeof(gbuf), "Searching \xE2\x80\xA2 %u Sat", (unsigned)g_ui.telem.gps_satellites);
        lv_obj_set_style_text_color(g_ui.sys_val_lbls[2], pal.amber, 0);
    }
    lv_label_set_text(g_ui.sys_val_lbls[2], gbuf);

    char calbuf[32], calqbuf[64];
    if (g_ui.telem.mag_cal_accuracy >= 3) snprintf(calbuf, sizeof(calbuf), "Calibrated (3/3)");
    else snprintf(calbuf, sizeof(calbuf), "In Progress (%u/3)", (unsigned)g_ui.telem.mag_cal_accuracy);
    lv_label_set_text(g_ui.sys_val_lbls[3], calbuf);
    lv_obj_set_style_text_color(g_ui.sys_val_lbls[3], pal.accent, 0);

    /* Row 4: 48V MHEV Health summary */
    if (g_ui.telem.mhev_pack_v_valid) {
        defender_alert_level_t mh = defender_eval_mhev_health(
            g_ui.telem.mhev_pack_v, g_ui.telem.mhev_pack_v_valid,
            g_ui.telem.mhev_cell_max_mv, g_ui.telem.mhev_cell_min_mv, g_ui.telem.mhev_cells_valid,
            g_ui.telem.mhev_temp_max_f, g_ui.telem.mhev_temp_valid);
        char mhbuf[48];
        if (g_ui.telem.mhev_cells_valid && g_ui.telem.mhev_cell_max_mv >= g_ui.telem.mhev_cell_min_mv) {
            unsigned dmv = (unsigned)(g_ui.telem.mhev_cell_max_mv - g_ui.telem.mhev_cell_min_mv);
            if (g_ui.telem.mhev_temp_valid && isfinite(g_ui.telem.mhev_temp_max_f)) {
                snprintf(mhbuf, sizeof(mhbuf), "%.1fV \xE2\x80\xA2 d%umV \xE2\x80\xA2 %.0f\xC2\xB0" "F",
                         g_ui.telem.mhev_pack_v, dmv, g_ui.telem.mhev_temp_max_f);
            } else {
                snprintf(mhbuf, sizeof(mhbuf), "%.1fV \xE2\x80\xA2 d%umV",
                         g_ui.telem.mhev_pack_v, dmv);
            }
        } else {
            snprintf(mhbuf, sizeof(mhbuf), "%.1fV", g_ui.telem.mhev_pack_v);
        }
        lv_label_set_text(g_ui.sys_val_lbls[4], mhbuf);
        lv_obj_set_style_text_color(g_ui.sys_val_lbls[4],
                                    (mh == ALERT_CRITICAL) ? pal.red :
                                    (mh == ALERT_CAUTION)  ? pal.amber : pal.accent, 0);
    } else {
        lv_label_set_text(g_ui.sys_val_lbls[4], "--");
        lv_obj_set_style_text_color(g_ui.sys_val_lbls[4], pal.muted, 0);
    }

    snprintf(calqbuf, sizeof(calqbuf), "MAGNETOMETER ACCURACY: %u / 3 (TURN 360\xC2\xB0)",
             (unsigned)g_ui.telem.mag_cal_accuracy);
    lv_label_set_text(g_ui.cal_quality_lbl, calqbuf);

    const char *ssid = g_ui.telem.ota_ssid[0] ? g_ui.telem.ota_ssid : "Defender-L663-OTA";
    const char *url  = g_ui.telem.ota_url[0]  ? g_ui.telem.ota_url  : "http://192.168.4.1/ota";
    bool ota_err = (!g_ui.telem.ota_active && strstr(g_ui.telem.ota_url, "Error") != NULL);
    char ota_addr[112];
    if (ota_err) {
        snprintf(ota_addr, sizeof(ota_addr), "Hotspot Error\n%s", g_ui.telem.ota_url);
    } else {
        snprintf(ota_addr, sizeof(ota_addr), "SSID: %s\nURL: %s", ssid, url);
    }
    lv_label_set_text(g_ui.ota_addr_lbl, ota_addr);

    if (g_ui.ota_enabled) {
        if (ota_err) {
            lv_label_set_text(g_ui.sys_val_lbls[5], "ERROR - Wi-Fi Init");
            lv_obj_set_style_text_color(g_ui.sys_val_lbls[5], pal.red, 0);
        } else {
            /* Parse dynamic host segment from ota_url (between "://" and "/" or end) */
            const char *host_start = strstr(url, "://");
            host_start = host_start ? (host_start + 3) : url;
            const char *host_end = strchr(host_start, '/');
            size_t host_len = host_end ? (size_t)(host_end - host_start) : strlen(host_start);
            char host_buf[32];
            if (host_len == 0) {
                snprintf(host_buf, sizeof(host_buf), "192.168.4.1");
            } else {
                if (host_len >= sizeof(host_buf)) host_len = sizeof(host_buf) - 1;
                memcpy(host_buf, host_start, host_len);
                host_buf[host_len] = '\0';
            }
            char ota_status[48];
            snprintf(ota_status, sizeof(ota_status), "ON - %s", host_buf);
            lv_label_set_text(g_ui.sys_val_lbls[5], ota_status);
            lv_obj_set_style_text_color(g_ui.sys_val_lbls[5], pal.amber, 0);
        }
    } else {
        lv_label_set_text(g_ui.sys_val_lbls[5], "OFF");
        lv_obj_set_style_text_color(g_ui.sys_val_lbls[5], pal.muted, 0);
    }

    lv_label_set_text(g_ui.sys_val_lbls[6], "v" DEFENDER_APP_VERSION);
    lv_obj_set_style_text_color(g_ui.sys_val_lbls[6], pal.text, 0);

    style_toggle_button(g_ui.btn_autodim, g_ui.btn_autodim_dot, g_ui.btn_autodim_lbl, g_ui.auto_dim_session, false, &pal);
    style_toggle_button(g_ui.btn_clock24, g_ui.btn_clock24_dot, g_ui.btn_clock24_lbl, g_ui.prefs.clock_24h, false, &pal);
    style_toggle_button(g_ui.btn_compcal, g_ui.btn_compcal_dot, g_ui.btn_compcal_lbl, false, false, &pal);
    style_toggle_button(g_ui.btn_ota,     g_ui.btn_ota_dot,     g_ui.btn_ota_lbl,     g_ui.ota_enabled, true, &pal);

    if (g_ui.ble_repair_flash) {
        lv_label_set_text(g_ui.btn_repair_ble_lbl, "FORGOT BONDS - SCANNING...");
        lv_obj_set_style_bg_color(g_ui.btn_repair_ble, pal.amber_bg, 0);
        lv_obj_set_style_border_color(g_ui.btn_repair_ble, pal.amber, 0);
        lv_obj_set_style_text_color(g_ui.btn_repair_ble_lbl, pal.amber, 0);
    } else {
        lv_label_set_text(g_ui.btn_repair_ble_lbl, "RE-PAIR / FORGET BLE");
        lv_obj_set_style_bg_color(g_ui.btn_repair_ble, pal.bg, 0);
        lv_obj_set_style_border_color(g_ui.btn_repair_ble, pal.border, 0);
        lv_obj_set_style_text_color(g_ui.btn_repair_ble_lbl, pal.muted, 0);
    }
}

static void show_page(int idx) {
    if (idx < 0 || idx > 3) return;
    g_ui.active_page = idx;
    for (int i = 0; i < 4; i++) {
        if (i == idx) lv_obj_remove_flag(g_ui.pages[i], LV_OBJ_FLAG_HIDDEN);
        else          lv_obj_add_flag(g_ui.pages[i], LV_OBJ_FLAG_HIDDEN);
    }
    refresh_topbar();
    if (idx == 0) refresh_onroad();
    if (idx == 1) refresh_offroad();
    if (idx == 2) refresh_chassis();
    if (idx == 3) refresh_diagnostics();
}

static void refresh_all(void) {
    if (!g_ui.initialized) return;
    apply_theme_styles();
    refresh_topbar();
    refresh_onroad();
    refresh_offroad();
    refresh_chassis();
    refresh_diagnostics();
}

/* =========================================================================
 * Public API
 * ========================================================================= */
void defender_ui_init(const defender_thresholds_t *initial_thresholds,
                      const defender_display_prefs_t *initial_prefs,
                      const defender_layout_config_t *initial_layout,
                      const defender_ui_callbacks_t *callbacks) {
    if (g_ui.initialized) defender_ui_deinit();
    memset(&g_ui, 0, sizeof(g_ui));

    g_ui.saved_thresholds = initial_thresholds ? *initial_thresholds : defender_default_thresholds();
    g_ui.thresholds       = g_ui.saved_thresholds;
    g_ui.prefs            = initial_prefs ? *initial_prefs : defender_default_display_prefs();
    g_ui.auto_dim_session = g_ui.prefs.auto_dim_enabled;
    g_ui.saved_layout     = initial_layout ? *initial_layout : defender_default_layout();
    g_ui.layout           = g_ui.saved_layout;
    if (callbacks) g_ui.cb = *callbacks;

    /* Always boot safe defaults */
    g_ui.ota_enabled  = false;
    g_ui.night_manual = false;
    g_ui.active_page  = 0;
    g_ui.last_backlight_pct = 255;

    lv_obj_t *scr = lv_screen_active();
    lv_obj_clean(scr);
    lv_obj_remove_style_all(scr);
    lv_obj_set_size(scr, DEFENDER_DISP_HOR_RES, DEFENDER_DISP_VER_RES);
    lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

    g_ui.root = make_box(scr, DEFENDER_DISP_HOR_RES, DEFENDER_DISP_VER_RES);
    lv_obj_set_style_bg_opa(g_ui.root, LV_OPA_COVER, 0);
    lv_obj_add_flag(g_ui.root, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(g_ui.root, root_pointer_cb, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(g_ui.root, root_pointer_cb, LV_EVENT_RELEASED, NULL);

    g_ui.topdown_buf = defender_topdown_decode_argb8888();
    if (g_ui.topdown_buf != NULL) {
        g_ui.topdown_dsc.header.magic  = LV_IMAGE_HEADER_MAGIC;
        g_ui.topdown_dsc.header.cf     = LV_COLOR_FORMAT_ARGB8888;
        g_ui.topdown_dsc.header.flags  = 0;
        g_ui.topdown_dsc.header.w      = DEFENDER_TOPDOWN_W;
        g_ui.topdown_dsc.header.h      = DEFENDER_TOPDOWN_H;
        g_ui.topdown_dsc.header.stride = DEFENDER_TOPDOWN_W * 4u;
        g_ui.topdown_dsc.data_size     = (uint32_t)(DEFENDER_TOPDOWN_W * DEFENDER_TOPDOWN_H * 4u);
        g_ui.topdown_dsc.data          = g_ui.topdown_buf;
    }

    build_topbar();
    build_page_onroad();
    build_page_offroad();
    build_page_chassis();
    build_page_diagnostics();
    build_modals();

    g_ui.initialized = true;
    show_page(0);
    refresh_all();
}

void defender_ui_update(const defender_telemetry_t *telemetry) {
    if (!g_ui.initialized || !telemetry) return;
    g_ui.telem = *telemetry;
    if (g_ui.telem.obd_connected) {
        g_ui.dtc_disconnected_msg = false;
        if (g_ui.ble_repair_flash) {
            cancel_timer(&g_ui.ble_repair_flash_timer);
            g_ui.ble_repair_flash = false;
        }
    }
    refresh_all();
}

void defender_ui_deinit(void) {
    if (!g_ui.initialized) return;
    cancel_timer(&g_ui.layout_flash_timer);
    cancel_timer(&g_ui.thresh_flash_timer);
    cancel_timer(&g_ui.zero_flash_timer);
    cancel_timer(&g_ui.ble_repair_flash_timer);
    if (g_ui.root) {
        lv_obj_delete(g_ui.root);
        g_ui.root = NULL;
    }
    if (g_ui.topdown_buf) {
        free(g_ui.topdown_buf);
        g_ui.topdown_buf = NULL;
    }
    memset(&g_ui, 0, sizeof(g_ui));
}

/* =========================================================================
 * Test Inspection & Synthetic Input Hooks (defender_ui_test.h)
 * ========================================================================= */
void defender_ui_test_get_snapshot(defender_ui_snapshot_t *out) {
    if (!out) return;
    out->active_page            = g_ui.active_page;
    out->picker_open            = g_ui.picker_open;
    out->ota_modal_open         = g_ui.ota_modal_open;
    out->cal_modal_open         = g_ui.cal_modal_open;
    out->level_modal_open       = g_ui.level_modal_open;
    out->ota_enabled            = g_ui.ota_enabled;
    out->is_night               = g_ui.is_night;
    out->auto_dim_session       = g_ui.auto_dim_session;
    out->clock_24h              = g_ui.prefs.clock_24h;
    out->layout_dirty           = !defender_layouts_equal(&g_ui.layout, &g_ui.saved_layout);
    out->layout_saved_flash     = g_ui.layout_saved_flash;
    out->thresholds_dirty       = !defender_thresholds_equal(&g_ui.thresholds, &g_ui.saved_thresholds);
    out->thresholds_saved_flash = g_ui.thresh_saved_flash;
    out->ble_repair_flash       = g_ui.ble_repair_flash;
    out->last_backlight_pct     = g_ui.last_backlight_pct;
    out->active_layout          = g_ui.layout;
    out->saved_layout           = g_ui.saved_layout;
    out->active_thresholds      = g_ui.thresholds;
    out->saved_thresholds       = g_ui.saved_thresholds;
}

void defender_ui_test_simulate_swipe(int32_t start_x, int32_t start_y, int32_t end_x, int32_t end_y) {
    handle_swipe_delta(end_x - start_x, end_y - start_y);
}

lv_obj_t *defender_ui_test_get_nav_tab(int page_idx) { return (page_idx >= 0 && page_idx < 4) ? g_ui.nav_tabs[page_idx] : NULL; }
lv_obj_t *defender_ui_test_get_clock_label(void) { return g_ui.clock_lbl; }
lv_obj_t *defender_ui_test_get_obd_label(void) { return g_ui.obd_lbl; }
lv_obj_t *defender_ui_test_get_night_btn(void) { return g_ui.night_btn; }
lv_obj_t *defender_ui_test_get_night_label(void) { return g_ui.night_lbl; }
lv_obj_t *defender_ui_test_get_save_layout_btn(void) { return g_ui.save_layout_btn; }
lv_obj_t *defender_ui_test_get_save_layout_label(void) { return g_ui.save_layout_lbl; }
lv_obj_t *defender_ui_test_get_revert_layout_btn(void) { return g_ui.revert_layout_btn; }

lv_obj_t *defender_ui_test_get_gauge_tile(int slot_idx) { return (slot_idx >= 0 && slot_idx < 6) ? g_ui.gauge_tiles[slot_idx] : NULL; }
lv_obj_t *defender_ui_test_get_gauge_badge_label(int slot_idx) { return (slot_idx >= 0 && slot_idx < 6) ? g_ui.gauge_badge_lbls[slot_idx] : NULL; }
lv_obj_t *defender_ui_test_get_gauge_dirty_dot(int slot_idx) { return (slot_idx >= 0 && slot_idx < 6) ? g_ui.gauge_dirty_dots[slot_idx] : NULL; }
lv_obj_t *defender_ui_test_get_picker_backdrop(void) { return g_ui.picker_backdrop; }
lv_obj_t *defender_ui_test_get_picker_item(defender_metric_id_t m) { return (m >= 0 && m < METRIC_COUNT) ? g_ui.picker_items[m] : NULL; }
lv_obj_t *defender_ui_test_get_picker_factory_btn(void) { return g_ui.picker_factory_btn; }
lv_obj_t *defender_ui_test_get_picker_close_btn(void) { return g_ui.picker_close_btn; }

lv_obj_t *defender_ui_test_get_pitch_val_label(void) { return g_ui.pitch_val_lbl; }
lv_obj_t *defender_ui_test_get_pitch_dir_label(void) { return g_ui.pitch_dir_lbl; }
lv_obj_t *defender_ui_test_get_roll_val_label(void) { return g_ui.roll_val_lbl; }
lv_obj_t *defender_ui_test_get_roll_dir_label(void) { return g_ui.roll_dir_lbl; }
lv_obj_t *defender_ui_test_get_zero_btn(void) { return g_ui.zero_btn; }
lv_obj_t *defender_ui_test_get_zero_btn_label(void) { return g_ui.zero_btn_lbl; }
lv_obj_t *defender_ui_test_get_compass_title_label(void) { return g_ui.compass_title_lbl; }
lv_obj_t *defender_ui_test_get_compass_val_label(void) { return g_ui.compass_val_lbl; }
lv_obj_t *defender_ui_test_get_gps_hdg_val_label(void) { return g_ui.gps_hdg_val_lbl; }
lv_obj_t *defender_ui_test_get_gps_hdg_sub_label(void) { return g_ui.gps_hdg_sub_lbl; }
lv_obj_t *defender_ui_test_get_elev_val_label(void) { return g_ui.elev_val_lbl; }
lv_obj_t *defender_ui_test_get_gps_fix_label(void) { return g_ui.gps_fix_lbl; }
lv_obj_t *defender_ui_test_get_gps_coords_label(void) { return g_ui.gps_coords_lbl; }
lv_obj_t *defender_ui_test_get_gps_speed_label(void) { return g_ui.gps_speed_lbl; }
lv_obj_t *defender_ui_test_get_stress_val_label(int idx) { return (idx >= 0 && idx < 4) ? g_ui.stress_val_lbls[idx] : NULL; }

lv_obj_t *defender_ui_test_get_chassis_tire_psi_label(int corner) { return (corner >= 0 && corner < 4) ? g_ui.chassis_tire_psi_lbls[corner] : NULL; }
lv_obj_t *defender_ui_test_get_chassis_air_label(int corner) { return (corner >= 0 && corner < 4) ? g_ui.chassis_air_lbls[corner] : NULL; }
lv_obj_t *defender_ui_test_get_chassis_height_label(void) { return g_ui.chassis_height_val; }
lv_obj_t *defender_ui_test_get_chassis_terrain_label(void) { return g_ui.chassis_terrain_val; }
lv_obj_t *defender_ui_test_get_chassis_gear_label(void) { return g_ui.chassis_gear_val; }
lv_obj_t *defender_ui_test_get_chassis_tcase_label(void) { return g_ui.chassis_tcase_val; }
lv_obj_t *defender_ui_test_get_chassis_torque_label(void) { return g_ui.chassis_torque_val; }
lv_obj_t *defender_ui_test_get_chassis_mhev_v_label(void) { return g_ui.chassis_mhev_vals[1]; }
lv_obj_t *defender_ui_test_get_chassis_mhev_delta_label(void) { return g_ui.chassis_mhev_vals[2]; }

lv_obj_t *defender_ui_test_get_dtc_status_label(void) { return g_ui.dtc_status_lbl; }
lv_obj_t *defender_ui_test_get_dtc_scan_btn(void) { return g_ui.dtc_scan_btn; }
lv_obj_t *defender_ui_test_get_dtc_clear_btn(void) { return g_ui.dtc_clear_btn; }
lv_obj_t *defender_ui_test_get_thresh_minus_btn(defender_thresh_id_t id) { return (id >= 0 && id < THRESH_COUNT) ? g_ui.thresh_minus_btns[id] : NULL; }
lv_obj_t *defender_ui_test_get_thresh_plus_btn(defender_thresh_id_t id) { return (id >= 0 && id < THRESH_COUNT) ? g_ui.thresh_plus_btns[id] : NULL; }
lv_obj_t *defender_ui_test_get_thresh_name_label(defender_thresh_id_t id) { return (id >= 0 && id < THRESH_COUNT) ? g_ui.thresh_name_lbls[id] : NULL; }
lv_obj_t *defender_ui_test_get_thresh_val_label(defender_thresh_id_t id) { return (id >= 0 && id < THRESH_COUNT) ? g_ui.thresh_val_lbls[id] : NULL; }
lv_obj_t *defender_ui_test_get_thresh_save_btn(void) { return g_ui.thresh_save_btn; }
lv_obj_t *defender_ui_test_get_thresh_revert_btn(void) { return g_ui.thresh_revert_btn; }
lv_obj_t *defender_ui_test_get_thresh_factory_btn(void) { return g_ui.thresh_factory_btn; }
lv_obj_t *defender_ui_test_get_sys_autodim_label(void) { return g_ui.sys_val_lbls[0]; }
lv_obj_t *defender_ui_test_get_sys_clock_label(void) { return g_ui.sys_val_lbls[1]; }
lv_obj_t *defender_ui_test_get_sys_gps_label(void) { return g_ui.sys_val_lbls[2]; }
lv_obj_t *defender_ui_test_get_sys_cal_label(void) { return g_ui.sys_val_lbls[3]; }
lv_obj_t *defender_ui_test_get_sys_mhev_label(void) { return g_ui.sys_val_lbls[4]; }
lv_obj_t *defender_ui_test_get_sys_ota_label(void) { return g_ui.sys_val_lbls[5]; }
lv_obj_t *defender_ui_test_get_sys_version_label(void) { return g_ui.sys_val_lbls[6]; }
lv_obj_t *defender_ui_test_get_btn_autodim(void) { return g_ui.btn_autodim; }
lv_obj_t *defender_ui_test_get_btn_clock24(void) { return g_ui.btn_clock24; }
lv_obj_t *defender_ui_test_get_btn_compcal(void) { return g_ui.btn_compcal; }
lv_obj_t *defender_ui_test_get_btn_ota(void) { return g_ui.btn_ota; }
lv_obj_t *defender_ui_test_get_btn_repair_ble(void) { return g_ui.btn_repair_ble; }
lv_obj_t *defender_ui_test_get_btn_repair_ble_label(void) { return g_ui.btn_repair_ble_lbl; }
lv_obj_t *defender_ui_test_get_ota_backdrop(void) { return g_ui.ota_backdrop; }
lv_obj_t *defender_ui_test_get_ota_addr_label(void) { return g_ui.ota_addr_lbl; }
lv_obj_t *defender_ui_test_get_ota_dismiss_btn(void) { return g_ui.ota_dismiss_btn; }
lv_obj_t *defender_ui_test_get_ota_off_btn(void) { return g_ui.ota_off_btn; }
lv_obj_t *defender_ui_test_get_cal_backdrop(void) { return g_ui.cal_backdrop; }
lv_obj_t *defender_ui_test_get_cal_save_btn(void) { return g_ui.cal_save_btn; }
lv_obj_t *defender_ui_test_get_cal_cancel_btn(void) { return g_ui.cal_cancel_btn; }
lv_obj_t *defender_ui_test_get_cal_quality_label(void) { return g_ui.cal_quality_lbl; }
lv_obj_t *defender_ui_test_get_level_backdrop(void) { return g_ui.level_backdrop; }
lv_obj_t *defender_ui_test_get_level_minus_btn(int axis) { return (axis >= 0 && axis < 2) ? g_ui.level_minus_btns[axis] : NULL; }
lv_obj_t *defender_ui_test_get_level_plus_btn(int axis) { return (axis >= 0 && axis < 2) ? g_ui.level_plus_btns[axis] : NULL; }
lv_obj_t *defender_ui_test_get_level_val_label(int axis) { return (axis >= 0 && axis < 2) ? g_ui.level_val_lbls[axis] : NULL; }
lv_obj_t *defender_ui_test_get_level_apply_btn(void) { return g_ui.level_apply_btn; }
lv_obj_t *defender_ui_test_get_level_clear_btn(void) { return g_ui.level_clear_btn; }
lv_obj_t *defender_ui_test_get_level_cancel_btn(void) { return g_ui.level_cancel_btn; }
