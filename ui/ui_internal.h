#pragma once

#include "defender_ui.h"
#include "defender_ui_test.h"
#include "defender_logic.h"
#include "defender_topdown_img.h"

#include "lvgl.h"

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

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

/* =========================================================================
 * Shared Internal UI Context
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

extern ui_ctx_t g_ui;

/* Orchestrator helpers (defender_ui.c) */
void ui_cancel_timer(lv_timer_t **t);
void ui_refresh_topbar(void);
void ui_refresh_all(void);
void ui_show_page(int idx);

/* Theme & widget builder helpers (ui_theme.c) */
defender_palette_t ui_get_palette(bool is_night);
lv_obj_t *ui_make_box(lv_obj_t *parent, int32_t w, int32_t h);
lv_obj_t *ui_make_card(lv_obj_t *parent, int32_t w, int32_t h, int32_t radius, int32_t border_w);
lv_obj_t *ui_make_page(lv_obj_t *parent, bool hidden);
lv_obj_t *ui_make_label(lv_obj_t *parent, const char *text, const lv_font_t *font);
lv_obj_t *ui_make_btn(lv_obj_t *parent, const char *text, const lv_font_t *font,
                      lv_event_cb_t cb, void *ud, lv_obj_t **out_lbl);
lv_obj_t *ui_make_toggle_btn(lv_obj_t *parent, const char *text, lv_event_cb_t cb,
                             lv_obj_t **out_dot, lv_obj_t **out_lbl);
void ui_set_flex(lv_obj_t *obj, lv_flex_flow_t flow,
                 lv_flex_align_t main_a, lv_flex_align_t cross_a, lv_flex_align_t track_a);
void ui_style_surface(lv_obj_t *obj, lv_color_t bg, lv_color_t border);
void ui_style_btn(lv_obj_t *btn, lv_obj_t *lbl, lv_color_t bg, lv_color_t border, lv_color_t text_col);
void ui_style_toggle_button(lv_obj_t *btn, lv_obj_t *dot, lv_obj_t *lbl,
                            bool selected, bool amber_mode, const defender_palette_t *pal);
void ui_apply_theme_styles(void);

/* Custom LVGL draw callbacks (ui_widgets.c) */
void ui_dial_draw_post_cb(lv_event_t *e);
void ui_horizon_clip_draw_cb(lv_event_t *e);
void ui_horizon_outer_main_cb(lv_event_t *e);
void ui_horizon_outer_draw_cb(lv_event_t *e);
void ui_compass_tape_draw_cb(lv_event_t *e);
void ui_chassis_diagram_draw_cb(lv_event_t *e);

/* Page 0: On Road (ui_page_onroad.c) */
void ui_build_page_onroad(void);
void ui_refresh_onroad(void);
void ui_save_layout_cb(lv_event_t *e);
void ui_revert_layout_cb(lv_event_t *e);
void ui_picker_factory_cb(lv_event_t *e);

/* Page 1: Off Road (ui_page_offroad.c) */
void ui_build_page_offroad(void);
void ui_refresh_offroad(void);
void ui_start_zero_flash(void);

/* Page 2: Chassis (ui_page_chassis.c) */
void ui_build_page_chassis(void);
void ui_refresh_chassis(void);

/* Page 3: Diagnostics (ui_page_diagnostics.c) */
void ui_build_page_diagnostics(void);
void ui_refresh_diagnostics(void);

/* Modals (ui_modals.c) */
void ui_build_modals(void);
void ui_open_picker(int slot_idx);
void ui_close_picker(void);
void ui_open_level_modal(void);
void ui_refresh_level_modal(void);
void ui_open_cal_modal(void);
void ui_set_ota_modal_open(bool open);
