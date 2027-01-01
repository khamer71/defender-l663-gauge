#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "lvgl.h"
#include "defender_ui.h"
#include "defender_logic.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Read-only inspection & widget-handle hooks for automated LVGL simulation tests */
typedef struct {
    int active_page;
    bool picker_open;
    bool ota_modal_open;
    bool cal_modal_open;
    bool level_modal_open;
    bool ota_enabled;
    bool is_night;
    bool auto_dim_session;
    bool clock_24h;
    bool layout_dirty;
    bool layout_saved_flash;
    bool thresholds_dirty;
    bool thresholds_saved_flash;
    bool ble_repair_flash;
    uint8_t last_backlight_pct;
    defender_layout_config_t active_layout;
    defender_layout_config_t saved_layout;
    defender_thresholds_t active_thresholds;
    defender_thresholds_t saved_thresholds;
} defender_ui_snapshot_t;

void defender_ui_test_get_snapshot(defender_ui_snapshot_t *out);

/* Key widget getters so tests can send real LVGL clicks/events or inspect rendered labels */
lv_obj_t *defender_ui_test_get_nav_tab(int page_idx);
lv_obj_t *defender_ui_test_get_clock_label(void);
lv_obj_t *defender_ui_test_get_obd_label(void);
lv_obj_t *defender_ui_test_get_night_btn(void);
lv_obj_t *defender_ui_test_get_night_label(void);
lv_obj_t *defender_ui_test_get_save_layout_btn(void);
lv_obj_t *defender_ui_test_get_save_layout_label(void);
lv_obj_t *defender_ui_test_get_revert_layout_btn(void);

/* On Road */
lv_obj_t *defender_ui_test_get_gauge_tile(int slot_idx);
lv_obj_t *defender_ui_test_get_gauge_badge_label(int slot_idx);
lv_obj_t *defender_ui_test_get_gauge_dirty_dot(int slot_idx);
lv_obj_t *defender_ui_test_get_picker_backdrop(void);
lv_obj_t *defender_ui_test_get_picker_item(defender_metric_id_t metric_id);
lv_obj_t *defender_ui_test_get_picker_factory_btn(void);
lv_obj_t *defender_ui_test_get_picker_close_btn(void);

/* Off Road */
lv_obj_t *defender_ui_test_get_pitch_val_label(void);
lv_obj_t *defender_ui_test_get_pitch_dir_label(void);
lv_obj_t *defender_ui_test_get_roll_val_label(void);
lv_obj_t *defender_ui_test_get_roll_dir_label(void);
lv_obj_t *defender_ui_test_get_zero_btn(void);
lv_obj_t *defender_ui_test_get_zero_btn_label(void);
lv_obj_t *defender_ui_test_get_compass_title_label(void);
lv_obj_t *defender_ui_test_get_compass_val_label(void);
lv_obj_t *defender_ui_test_get_gps_hdg_val_label(void);
lv_obj_t *defender_ui_test_get_gps_hdg_sub_label(void);
lv_obj_t *defender_ui_test_get_elev_val_label(void);
lv_obj_t *defender_ui_test_get_gps_fix_label(void);
lv_obj_t *defender_ui_test_get_gps_coords_label(void);
lv_obj_t *defender_ui_test_get_gps_speed_label(void);
lv_obj_t *defender_ui_test_get_stress_val_label(int idx); /* 0=coolant,1=trans,2=oil,3=12v */

/* Chassis */
lv_obj_t *defender_ui_test_get_chassis_tire_psi_label(int corner); /* 0=FL,1=FR,2=RL,3=RR */
lv_obj_t *defender_ui_test_get_chassis_air_label(int corner);
lv_obj_t *defender_ui_test_get_chassis_height_label(void);
lv_obj_t *defender_ui_test_get_chassis_terrain_label(void);
lv_obj_t *defender_ui_test_get_chassis_gear_label(void);
lv_obj_t *defender_ui_test_get_chassis_tcase_label(void);
lv_obj_t *defender_ui_test_get_chassis_torque_label(void);
lv_obj_t *defender_ui_test_get_chassis_mhev_v_label(void);
lv_obj_t *defender_ui_test_get_chassis_mhev_delta_label(void);

/* Diagnostics */
lv_obj_t *defender_ui_test_get_dtc_status_label(void);
lv_obj_t *defender_ui_test_get_dtc_scan_btn(void);
lv_obj_t *defender_ui_test_get_dtc_clear_btn(void);
lv_obj_t *defender_ui_test_get_thresh_minus_btn(defender_thresh_id_t id);
lv_obj_t *defender_ui_test_get_thresh_plus_btn(defender_thresh_id_t id);
lv_obj_t *defender_ui_test_get_thresh_name_label(defender_thresh_id_t id);
lv_obj_t *defender_ui_test_get_thresh_val_label(defender_thresh_id_t id);
lv_obj_t *defender_ui_test_get_thresh_save_btn(void);
lv_obj_t *defender_ui_test_get_thresh_revert_btn(void);
lv_obj_t *defender_ui_test_get_thresh_factory_btn(void);
lv_obj_t *defender_ui_test_get_sys_autodim_label(void);
lv_obj_t *defender_ui_test_get_sys_clock_label(void);
lv_obj_t *defender_ui_test_get_sys_gps_label(void);
lv_obj_t *defender_ui_test_get_sys_cal_label(void);
lv_obj_t *defender_ui_test_get_sys_mhev_label(void);
lv_obj_t *defender_ui_test_get_sys_ota_label(void);
lv_obj_t *defender_ui_test_get_sys_version_label(void);
lv_obj_t *defender_ui_test_get_btn_autodim(void);
lv_obj_t *defender_ui_test_get_btn_clock24(void);
lv_obj_t *defender_ui_test_get_btn_compcal(void);
lv_obj_t *defender_ui_test_get_btn_ota(void);
lv_obj_t *defender_ui_test_get_btn_repair_ble(void);
lv_obj_t *defender_ui_test_get_btn_repair_ble_label(void);
lv_obj_t *defender_ui_test_get_ota_backdrop(void);
lv_obj_t *defender_ui_test_get_ota_addr_label(void);
lv_obj_t *defender_ui_test_get_ota_dismiss_btn(void);
lv_obj_t *defender_ui_test_get_ota_off_btn(void);
lv_obj_t *defender_ui_test_get_cal_backdrop(void);
lv_obj_t *defender_ui_test_get_cal_save_btn(void);
lv_obj_t *defender_ui_test_get_cal_cancel_btn(void);
lv_obj_t *defender_ui_test_get_cal_quality_label(void);
lv_obj_t *defender_ui_test_get_level_backdrop(void);
lv_obj_t *defender_ui_test_get_level_minus_btn(int axis); /* 0=pitch, 1=roll */
lv_obj_t *defender_ui_test_get_level_plus_btn(int axis);
lv_obj_t *defender_ui_test_get_level_val_label(int axis);
lv_obj_t *defender_ui_test_get_level_apply_btn(void);
lv_obj_t *defender_ui_test_get_level_clear_btn(void);
lv_obj_t *defender_ui_test_get_level_cancel_btn(void);

/* Simulate a horizontal/arbitrary pointer swipe on the root screen */
void defender_ui_test_simulate_swipe(int32_t start_x, int32_t start_y, int32_t end_x, int32_t end_y);

#ifdef __cplusplus
}
#endif
