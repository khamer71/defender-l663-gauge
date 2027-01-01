#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lvgl.h"
#include "defender_ui.h"
#include "defender_ui_test.h"
#include "defender_logic.h"
#include "defender_topdown_img.h"

/* =========================================================================
 * Minimal Headless LVGL Framebuffer Driver (1280 x 800 XRGB8888)
 * ========================================================================= */
static uint32_t g_fb[DEFENDER_DISP_HOR_RES * DEFENDER_DISP_VER_RES];
static uint32_t g_draw_buf[DEFENDER_DISP_HOR_RES * 80];
static lv_display_t *g_disp = NULL;
static lv_indev_t *g_indev = NULL;
static lv_point_t g_ptr_pt = { 0, 0 };
static lv_indev_state_t g_ptr_state = LV_INDEV_STATE_RELEASED;

static void headless_indev_read_cb(lv_indev_t *indev, lv_indev_data_t *data) {
    (void)indev;
    data->point = g_ptr_pt;
    data->state = g_ptr_state;
}

static void sim_indev_swipe(int32_t x0, int32_t y0, int32_t x1, int32_t y1) {
    g_ptr_pt.x = x0;
    g_ptr_pt.y = y0;
    g_ptr_state = LV_INDEV_STATE_PRESSED;
    lv_indev_read(g_indev);
    lv_tick_inc(20);
    lv_timer_handler();

    g_ptr_pt.x = (x0 + x1) / 2;
    g_ptr_pt.y = (y0 + y1) / 2;
    lv_indev_read(g_indev);
    lv_tick_inc(20);
    lv_timer_handler();

    g_ptr_pt.x = x1;
    g_ptr_pt.y = y1;
    lv_indev_read(g_indev);
    lv_tick_inc(20);
    lv_timer_handler();

    g_ptr_state = LV_INDEV_STATE_RELEASED;
    lv_indev_read(g_indev);
    lv_tick_inc(20);
    lv_timer_handler();
}

static void headless_flush_cb(lv_display_t *disp, const lv_area_t *area, uint8_t *px_map) {
    const uint32_t *src = (const uint32_t *)px_map;
    int32_t w = lv_area_get_width(area);
    for (int32_t y = area->y1; y <= area->y2; y++) {
        if (y < 0 || y >= DEFENDER_DISP_VER_RES) { src += w; continue; }
        memcpy(&g_fb[y * DEFENDER_DISP_HOR_RES + area->x1], src, (size_t)w * sizeof(uint32_t));
        src += w;
    }
    lv_display_flush_ready(disp);
}

static void tick_and_render(uint32_t ms) {
    lv_tick_inc(ms);
    lv_timer_handler();
}

static void save_ppm(const char *path) {
    FILE *f = fopen(path, "wb");
    if (!f) {
        fprintf(stderr, "WARN: could not write screenshot %s\n", path);
        return;
    }
    fprintf(f, "P6\n%d %d\n255\n", DEFENDER_DISP_HOR_RES, DEFENDER_DISP_VER_RES);
    for (int i = 0; i < DEFENDER_DISP_HOR_RES * DEFENDER_DISP_VER_RES; i++) {
        uint32_t p = g_fb[i];
        const uint8_t rgb[3] = {
            (uint8_t)((p >> 16) & 0xFF),
            (uint8_t)((p >> 8) & 0xFF),
            (uint8_t)(p & 0xFF)
        };
        fwrite(rgb, 1, 3, f);
    }
    fclose(f);
}

/* =========================================================================
 * Mock Host Callbacks Recorder
 * ========================================================================= */
typedef struct {
    int save_thresholds_cnt;
    defender_thresholds_t last_thresholds;
    int save_prefs_cnt;
    defender_display_prefs_t last_prefs;
    int save_layout_cnt;
    defender_layout_config_t last_layout;
    int zero_level_cnt;
    float last_zero_pitch;
    float last_zero_roll;
    int scan_dtcs_cnt;
    int clear_dtcs_cnt;
    int backlight_cnt;
    uint8_t last_backlight;
    int wifi_ota_cnt;
    bool last_ota_enabled;
    int start_cal_cnt;
    int save_cal_cnt;
    int forget_ble_cnt;
} mock_host_t;

static mock_host_t g_host;

static void cb_save_thresh(const defender_thresholds_t *t) { g_host.save_thresholds_cnt++; g_host.last_thresholds = *t; }
static void cb_save_prefs(const defender_display_prefs_t *p) { g_host.save_prefs_cnt++; g_host.last_prefs = *p; }
static void cb_save_layout(const defender_layout_config_t *l) { g_host.save_layout_cnt++; g_host.last_layout = *l; }
static void cb_zero_level(float p, float r) { g_host.zero_level_cnt++; g_host.last_zero_pitch = p; g_host.last_zero_roll = r; }
static void cb_scan_dtcs(void) { g_host.scan_dtcs_cnt++; }
static void cb_clear_dtcs(void) { g_host.clear_dtcs_cnt++; }
static void cb_backlight(uint8_t pct) { g_host.backlight_cnt++; g_host.last_backlight = pct; }
static void cb_wifi_ota(bool en) { g_host.wifi_ota_cnt++; g_host.last_ota_enabled = en; }
static void cb_start_cal(void) { g_host.start_cal_cnt++; }
static void cb_save_cal(void) { g_host.save_cal_cnt++; }
static void cb_forget_ble(void) { g_host.forget_ble_cnt++; }

static defender_ui_callbacks_t make_callbacks(void) {
    defender_ui_callbacks_t c = {
        .on_save_thresholds    = cb_save_thresh,
        .on_save_display_prefs = cb_save_prefs,
        .on_save_layout        = cb_save_layout,
        .on_zero_level         = cb_zero_level,
        .on_scan_dtcs          = cb_scan_dtcs,
        .on_clear_dtcs         = cb_clear_dtcs,
        .on_set_backlight_pct  = cb_backlight,
        .on_set_wifi_ota       = cb_wifi_ota,
        .on_start_compass_cal  = cb_start_cal,
        .on_save_compass_cal   = cb_save_cal,
        .on_forget_ble_bonds   = cb_forget_ble
    };
    return c;
}

static defender_telemetry_t make_nominal_telemetry(void) {
    defender_telemetry_t t;
    memset(&t, 0, sizeof(t));
    for (int i = 0; i < METRIC_COUNT; i++) t.metric_valid[i] = true;
    t.metrics[METRIC_COOLANT_F]       = 204.0f;
    t.metrics[METRIC_OIL_TEMP_F]      = 215.0f;
    t.metrics[METRIC_TRANS_TEMP_F]    = 192.0f;
    t.metrics[METRIC_BATT_12V]        = 14.2f;
    t.metrics[METRIC_BOOST_PSI]       = 6.4f;
    t.metrics[METRIC_IAT_F]           = 92.0f;
    t.metrics[METRIC_ENGINE_LOAD_PCT] = 34.0f;
    t.metrics[METRIC_MHEV_SOC_PCT]    = 72.0f;
    t.metrics[METRIC_GPS_SPEED_MPH]   = 24.0f;
    t.metrics[METRIC_GPS_HEADING_DEG] = 318.0f;
    t.metrics[METRIC_TQ_CONV_TEMP_F]  = 208.0f;
    t.metrics[METRIC_OIL_PRESSURE_PSI]= 43.5f;
    t.obd_connected = true;

    const float kTirePsi[4] = { 46.8f, 47.0f, 40.8f, 41.0f };
    const float kTireTmp[4] = { 46.4f, 46.4f, 44.6f, 44.6f };
    const float kAirPsi[4]  = { 32.0f, 32.2f, 30.8f, 30.6f };
    for (int i = 0; i < 4; i++) {
        t.tire_psi[i] = kTirePsi[i];
        t.tire_psi_valid[i] = true;
        t.tire_temp_f[i] = kTireTmp[i];
        t.tire_temp_valid[i] = true;
        t.air_spring_psi[i] = kAirPsi[i];
        t.air_spring_valid[i] = true;
        t.wheel_speed_mph[i] = 24.0f;
    }
    t.wheel_speed_valid = true;
    t.susp_height_raw = 0x04;
    t.susp_height_valid = true;
    t.terrain_mode_raw = 0x00;
    t.terrain_mode_valid = true;
    t.gear_raw = 0x46;
    t.gear_valid = true;
    t.tcase_high_range = true;
    t.tcase_valid = true;
    t.engine_torque_lbft = 42.6f;
    t.engine_torque_valid = true;
    t.mhev_pack_v = 45.52f;
    t.mhev_pack_v_valid = true;
    t.mhev_cell_max_mv = 3249;
    t.mhev_cell_min_mv = 3245;
    t.mhev_cells_valid = true;
    t.mhev_temp_max_f = 75.2f;
    t.mhev_temp_min_f = 71.6f;
    t.mhev_temp_valid = true;

    t.pitch_deg = 4.0f;
    t.roll_deg  = -3.0f;
    t.heading_deg = 315.0f;
    t.mag_cal_accuracy = 3;
    t.imu_valid = true;

    t.latitude_deg  = 37.7749;
    t.longitude_deg = -122.4194;
    t.elevation_ft  = 4820.0f;
    t.gps_satellites = 11;
    t.gps_fix_valid  = true;

    t.local_hour   = 11;
    t.local_minute = 55;
    t.time_valid   = true;

    t.ambient_lux  = 450.0f;
    snprintf(t.ota_ssid, sizeof(t.ota_ssid), "Defender-L663-OTA");
    snprintf(t.ota_url, sizeof(t.ota_url), "http://192.168.4.1/ota");
    return t;
}

static void click_obj(lv_obj_t *obj) {
    if (!obj) return;
    if (lv_obj_has_state(obj, LV_STATE_DISABLED)) return;
    if (lv_obj_has_flag(obj, LV_OBJ_FLAG_HIDDEN)) return;
    lv_obj_send_event(obj, LV_EVENT_CLICKED, NULL);
    tick_and_render(16);
}

static void send_click_raw(lv_obj_t *obj) {
    if (!obj) return;
    lv_obj_send_event(obj, LV_EVENT_CLICKED, NULL);
    tick_and_render(16);
}

static void reset_ui(void) {
    memset(&g_host, 0, sizeof(g_host));
    defender_ui_callbacks_t cb = make_callbacks();
    defender_ui_init(NULL, NULL, NULL, &cb);
    defender_telemetry_t t = make_nominal_telemetry();
    defender_ui_update(&t);
    tick_and_render(16);
}

/* =========================================================================
 * Lightweight Assertion Harness
 * ========================================================================= */
static int g_pass = 0;
static int g_fail = 0;

#define ASSERT_TRUE(cond, msg) do { \
    if (!(cond)) { \
        fprintf(stderr, "  [FAIL] %s:%d: %s\n", __FILE__, __LINE__, (msg)); \
        g_fail++; \
        return; \
    } \
} while (0)

#define ASSERT_STR_EQ(actual, expected, msg) do { \
    const char *_p = (actual); \
    const char *_a = _p ? _p : "(null)"; \
    if (strcmp(_a, (expected)) != 0) { \
        fprintf(stderr, "  [FAIL] %s:%d: %s (got \"%s\", expected \"%s\")\n", \
                __FILE__, __LINE__, (msg), _a, (expected)); \
        g_fail++; \
        return; \
    } \
} while (0)

#define ASSERT_STR_CONTAINS(actual, substr, msg) do { \
    const char *_p = (actual); \
    const char *_a = _p ? _p : "(null)"; \
    if (strstr(_a, (substr)) == NULL) { \
        fprintf(stderr, "  [FAIL] %s:%d: %s (got \"%s\", missing \"%s\")\n", \
                __FILE__, __LINE__, (msg), _a, (substr)); \
        g_fail++; \
        return; \
    } \
} while (0)

#define RUN_TEST(fn) do { \
    int _before = g_fail; \
    printf("RUN  %s...\n", #fn); \
    fn(); \
    if (g_fail == _before) { printf("PASS %s\n", #fn); g_pass++; } \
} while (0)

/* =========================================================================
 * Spec Test Cases (Mapped to UI_SPEC.md Sections 1–10)
 * ========================================================================= */

static void test_boot_defaults(void) {
    reset_ui();
    defender_ui_snapshot_t s;
    defender_ui_test_get_snapshot(&s);

    ASSERT_TRUE(s.active_page == 0, "Should boot on Page 0 (ON ROAD)");
    ASSERT_TRUE(!s.auto_dim_session, "Default Auto-Dim should be OFF");
    ASSERT_TRUE(!s.clock_24h, "Default Clock should be 12-Hour");
    ASSERT_TRUE(!s.ota_enabled, "Default OTA should be OFF");
    ASSERT_TRUE(!s.is_night, "Default mode should be DAY");
    ASSERT_TRUE(s.last_backlight_pct == 100, "Day backlight should be 100%");
    ASSERT_TRUE(!s.layout_dirty, "Factory layout should be clean");
    ASSERT_TRUE(!s.thresholds_dirty, "Factory thresholds should be clean");

    ASSERT_TRUE(s.active_layout.slots[0] == METRIC_COOLANT_F, "Slot 1 Coolant");
    ASSERT_TRUE(s.active_layout.slots[1] == METRIC_OIL_TEMP_F, "Slot 2 Oil");
    ASSERT_TRUE(s.active_layout.slots[2] == METRIC_TRANS_TEMP_F, "Slot 3 Trans");
    ASSERT_TRUE(s.active_layout.slots[3] == METRIC_BATT_12V, "Slot 4 12V");
    ASSERT_TRUE(s.active_layout.slots[4] == METRIC_BOOST_PSI, "Slot 5 Boost");
    ASSERT_TRUE(s.active_layout.slots[5] == METRIC_ENGINE_LOAD_PCT, "Slot 6 Engine Load");

    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_clock_label()), "11:55 AM", "Default 12H clock");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_obd_label()), "OBD-II", "Connected OBD badge");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_night_label()), "DAY", "DAY button");
}

static void test_metric_threshold_boundaries(void) {
    defender_thresholds_t t = defender_default_thresholds();

    /* Coolant: Watch 230, Danger 248 */
    ASSERT_TRUE(defender_eval_metric(METRIC_COOLANT_F, 229.0f, true, &t) == ALERT_NORMAL, "Coolant 229 ok");
    ASSERT_TRUE(defender_eval_metric(METRIC_COOLANT_F, 230.0f, true, &t) == ALERT_CAUTION, "Coolant 230 caution");
    ASSERT_TRUE(defender_eval_metric(METRIC_COOLANT_F, 248.0f, true, &t) == ALERT_CRITICAL, "Coolant 248 alert");

    /* Oil: Watch 240, Danger 275 */
    ASSERT_TRUE(defender_eval_metric(METRIC_OIL_TEMP_F, 239.0f, true, &t) == ALERT_NORMAL, "Oil 239 ok");
    ASSERT_TRUE(defender_eval_metric(METRIC_OIL_TEMP_F, 240.0f, true, &t) == ALERT_CAUTION, "Oil 240 caution");
    ASSERT_TRUE(defender_eval_metric(METRIC_OIL_TEMP_F, 275.0f, true, &t) == ALERT_CRITICAL, "Oil 275 alert");

    /* Trans: Watch 225, Danger 250 */
    ASSERT_TRUE(defender_eval_metric(METRIC_TRANS_TEMP_F, 224.0f, true, &t) == ALERT_NORMAL, "Trans 224 ok");
    ASSERT_TRUE(defender_eval_metric(METRIC_TRANS_TEMP_F, 225.0f, true, &t) == ALERT_CAUTION, "Trans 225 caution");
    ASSERT_TRUE(defender_eval_metric(METRIC_TRANS_TEMP_F, 250.0f, true, &t) == ALERT_CRITICAL, "Trans 250 alert");

    /* 12V dual-ended: Low Alert <=12.2, Low Caution <=12.6, High Caution >=15.5, High Alert >=15.7 */
    ASSERT_TRUE(defender_eval_metric(METRIC_BATT_12V, 12.2f, true, &t) == ALERT_CRITICAL, "12V 12.2 low alert");
    ASSERT_TRUE(defender_eval_metric(METRIC_BATT_12V, 12.6f, true, &t) == ALERT_CAUTION, "12V 12.6 low caution");
    ASSERT_TRUE(defender_eval_metric(METRIC_BATT_12V, 12.7f, true, &t) == ALERT_NORMAL, "12V 12.7 ok");
    ASSERT_TRUE(defender_eval_metric(METRIC_BATT_12V, 15.2f, true, &t) == ALERT_NORMAL, "12V 15.2 MHEV idle ok");
    ASSERT_TRUE(defender_eval_metric(METRIC_BATT_12V, 15.5f, true, &t) == ALERT_CAUTION, "12V 15.5 high caution");
    ASSERT_TRUE(defender_eval_metric(METRIC_BATT_12V, 15.65f, true, &t) == ALERT_CAUTION, "12V 15.65 high caution");
    ASSERT_TRUE(defender_eval_metric(METRIC_BATT_12V, 15.7f, true, &t) == ALERT_CRITICAL, "12V 15.7 high alert");

    /* Static zones */
    ASSERT_TRUE(defender_eval_metric(METRIC_BOOST_PSI, -9.1f, true, &t) == ALERT_NORMAL, "Boost -9.1 idle vacuum ok");
    ASSERT_TRUE(defender_eval_metric(METRIC_BOOST_PSI, 17.9f, true, &t) == ALERT_NORMAL, "Boost 17.9 ok");
    ASSERT_TRUE(defender_eval_metric(METRIC_BOOST_PSI, 18.0f, true, &t) == ALERT_CAUTION, "Boost 18 caution");
    ASSERT_TRUE(defender_eval_metric(METRIC_BOOST_PSI, 21.0f, true, &t) == ALERT_CRITICAL, "Boost 21 alert");
    ASSERT_TRUE(defender_eval_metric(METRIC_TQ_CONV_TEMP_F, 259.0f, true, &t) == ALERT_NORMAL, "TqConv 259 ok");
    ASSERT_TRUE(defender_eval_metric(METRIC_TQ_CONV_TEMP_F, 260.0f, true, &t) == ALERT_CAUTION, "TqConv 260 caution");
    ASSERT_TRUE(defender_eval_metric(METRIC_TQ_CONV_TEMP_F, 290.0f, true, &t) == ALERT_CRITICAL, "TqConv 290 alert");
    ASSERT_TRUE(defender_eval_metric(METRIC_OIL_PRESSURE_PSI, 43.5f, true, &t) == ALERT_NORMAL, "OilPress 43.5 ok");
    ASSERT_TRUE(defender_eval_metric(METRIC_OIL_PRESSURE_PSI, 18.0f, true, &t) == ALERT_CAUTION, "OilPress 18 caution");
    ASSERT_TRUE(defender_eval_metric(METRIC_OIL_PRESSURE_PSI, 12.0f, true, &t) == ALERT_CRITICAL, "OilPress 12 alert");
    ASSERT_TRUE(defender_eval_metric(METRIC_IAT_F, 135.0f, true, &t) == ALERT_CAUTION, "IAT 135 caution");
    ASSERT_TRUE(defender_eval_metric(METRIC_IAT_F, 155.0f, true, &t) == ALERT_CRITICAL, "IAT 155 alert");
    ASSERT_TRUE(defender_eval_metric(METRIC_ENGINE_LOAD_PCT, 85.0f, true, &t) == ALERT_CAUTION, "Load 85 caution");
    ASSERT_TRUE(defender_eval_metric(METRIC_ENGINE_LOAD_PCT, 95.0f, true, &t) == ALERT_CRITICAL, "Load 95 alert");

    /* No-alert metrics */
    ASSERT_TRUE(defender_eval_metric(METRIC_MHEV_SOC_PCT, 100.0f, true, &t) == ALERT_NORMAL, "MHEV always normal");
    ASSERT_TRUE(defender_eval_metric(METRIC_GPS_SPEED_MPH, 150.0f, true, &t) == ALERT_NORMAL, "GPS Speed always normal");
    ASSERT_TRUE(defender_eval_metric(METRIC_GPS_HEADING_DEG, 359.0f, true, &t) == ALERT_NORMAL, "GPS Hdg always normal");

    /* P400 / ZF 8HP cold warm-up zones (Coolant <=160, Oil <=160, Trans <=140, Intake none) */
    ASSERT_TRUE(defender_metric_is_cold(METRIC_COOLANT_F, 160.0f, true), "Coolant 160F is cold");
    ASSERT_TRUE(!defender_metric_is_cold(METRIC_COOLANT_F, 161.0f, true), "Coolant 161F is warm");
    ASSERT_TRUE(defender_metric_is_cold(METRIC_OIL_TEMP_F, 158.0f, true), "Oil 158F is cold");
    ASSERT_TRUE(!defender_metric_is_cold(METRIC_OIL_TEMP_F, 165.0f, true), "Oil 165F is warm");
    ASSERT_TRUE(defender_metric_is_cold(METRIC_TRANS_TEMP_F, 140.0f, true), "Trans 140F is cold");
    ASSERT_TRUE(!defender_metric_is_cold(METRIC_TRANS_TEMP_F, 141.0f, true), "Trans 141F is warm");
    ASSERT_TRUE(!defender_metric_is_cold(METRIC_IAT_F, 45.0f, true), "IAT has no cold zone");
    ASSERT_TRUE(!defender_metric_is_cold(METRIC_COOLANT_F, 120.0f, false), "Invalid coolant never cold");

    /* OEM Dual-Slope GPS Speed (0..150, 70 mph at exact 12 o'clock 0 deg, red ticks 30 & 70, title GPS Speed) */
    const defender_metric_meta_t *sm = defender_get_metric_meta(METRIC_GPS_SPEED_MPH);
    ASSERT_STR_EQ(sm->name, "GPS Speed", "GPS Speed title");
    ASSERT_TRUE(fabsf(defender_metric_to_dial_angle(sm, 0.0f) - (-135.0f)) < 0.05f, "0 mph at -135 deg");
    ASSERT_TRUE(fabsf(defender_metric_to_dial_angle(sm, 70.0f) - 0.0f) < 0.05f, "70 mph at 0 deg (12 o'clock)");
    ASSERT_TRUE(fabsf(defender_metric_to_dial_angle(sm, 150.0f) - 135.0f) < 0.05f, "150 mph at +135 deg");
    ASSERT_TRUE(defender_metric_is_red_tick(sm, 30.0f) && defender_metric_is_red_tick(sm, 70.0f), "Red ticks at 30 & 70");
    ASSERT_TRUE(!defender_metric_is_red_tick(sm, 50.0f), "50 mph tick is white");

    /* Pitch & Roll: Caution 24, Alert 30 */
    ASSERT_TRUE(defender_eval_angle(23.9f, t.roll_alert_deg, true) == ALERT_NORMAL, "Angle 23.9 ok");
    ASSERT_TRUE(defender_eval_angle(24.0f, t.roll_alert_deg, true) == ALERT_CAUTION, "Angle 24 caution");
    ASSERT_TRUE(defender_eval_angle(30.0f, t.roll_alert_deg, true) == ALERT_CRITICAL, "Angle 30 alert");
    ASSERT_TRUE(defender_eval_angle(42.0f, t.roll_alert_deg, false) == ALERT_NORMAL, "Invalid IMU never alerts");
}

static void test_onroad_badges_no_normal_clutter(void) {
    reset_ui();
    for (int i = 0; i < 6; i++) {
        ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_gauge_badge_label(i)), "",
                      "Normal gauge must not show NORMAL badge");
    }

    defender_telemetry_t t = make_nominal_telemetry();
    t.metrics[METRIC_COOLANT_F] = 232.0f; /* Caution */
    t.metrics[METRIC_OIL_TEMP_F] = 278.0f; /* Alert */
    t.metrics[METRIC_BATT_12V] = 15.6f;   /* High-side Caution */
    defender_ui_update(&t);

    ASSERT_STR_CONTAINS(lv_label_get_text(defender_ui_test_get_gauge_badge_label(0)), "CAUTION", "Coolant caution");
    ASSERT_STR_CONTAINS(lv_label_get_text(defender_ui_test_get_gauge_badge_label(1)), "ALERT", "Oil alert");
    ASSERT_STR_CONTAINS(lv_label_get_text(defender_ui_test_get_gauge_badge_label(3)), "CAUTION", "12V high caution");
}

static void test_navigation_tabs_swipe_and_modal_guard(void) {
    reset_ui();
    defender_ui_snapshot_t s;

    /* Tab clicks */
    click_obj(defender_ui_test_get_nav_tab(1));
    defender_ui_test_get_snapshot(&s);
    ASSERT_TRUE(s.active_page == 1, "Tab click -> Off Road");

    click_obj(defender_ui_test_get_nav_tab(2));
    defender_ui_test_get_snapshot(&s);
    ASSERT_TRUE(s.active_page == 2, "Tab click -> Chassis");

    click_obj(defender_ui_test_get_nav_tab(3));
    defender_ui_test_get_snapshot(&s);
    ASSERT_TRUE(s.active_page == 3, "Tab click -> Diagnostics");

    /* Left swipe wraps 3 -> 0 -> 1 -> 2 -> 3 */
    defender_ui_test_simulate_swipe(600, 400, 450, 400);
    defender_ui_test_get_snapshot(&s);
    ASSERT_TRUE(s.active_page == 0, "Left swipe wraps 3 -> 0");

    /* Right swipe wraps 0 -> 3 */
    defender_ui_test_simulate_swipe(400, 400, 560, 410);
    defender_ui_test_get_snapshot(&s);
    ASSERT_TRUE(s.active_page == 3, "Right swipe wraps 0 -> 3");

    /* Short swipe (<=90px) and vertical swipe (|dy| >= |dx|) ignored */
    defender_ui_test_simulate_swipe(400, 400, 480, 400);
    defender_ui_test_get_snapshot(&s);
    ASSERT_TRUE(s.active_page == 3, "Short swipe ignored");

    defender_ui_test_simulate_swipe(400, 200, 520, 400);
    defender_ui_test_get_snapshot(&s);
    ASSERT_TRUE(s.active_page == 3, "Mostly vertical swipe ignored");

    /* Modal swipe suppression */
    click_obj(defender_ui_test_get_nav_tab(0));
    click_obj(defender_ui_test_get_gauge_tile(0));
    defender_ui_test_get_snapshot(&s);
    ASSERT_TRUE(s.picker_open, "Picker opened");

    defender_ui_test_simulate_swipe(700, 400, 400, 400);
    defender_ui_test_get_snapshot(&s);
    ASSERT_TRUE(s.active_page == 0, "Swipe MUST be suppressed while Picker modal is open");

    /* Backdrop click dismisses picker */
    click_obj(defender_ui_test_get_picker_backdrop());
    defender_ui_test_get_snapshot(&s);
    ASSERT_TRUE(!s.picker_open, "Picker backdrop click closes modal");
}

static void test_clock_formats_and_single_tap_dark_override(void) {
    reset_ui();
    defender_telemetry_t t = make_nominal_telemetry();

    /* Invalid time fallback */
    t.time_valid = false;
    defender_ui_update(&t);
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_clock_label()), "--:--", "Invalid time -> --:--");

    /* 12H afternoon & midnight */
    t.time_valid = true;
    t.local_hour = 14; t.local_minute = 5;
    defender_ui_update(&t);
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_clock_label()), "2:05 PM", "12H afternoon");

    t.local_hour = 0; t.local_minute = 7;
    defender_ui_update(&t);
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_clock_label()), "12:07 AM", "12H midnight");

    /* Toggle 24H on Diagnostics */
    click_obj(defender_ui_test_get_nav_tab(3));
    click_obj(defender_ui_test_get_btn_clock24());
    ASSERT_TRUE(g_host.save_prefs_cnt == 1 && g_host.last_prefs.clock_24h, "24H persists immediately");
    t.local_hour = 14; t.local_minute = 5;
    defender_ui_update(&t);
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_clock_label()), "14:05", "24H format");

    /* Auto-Dim + Dark -> Single-tap DAY override */
    click_obj(defender_ui_test_get_btn_autodim());
    ASSERT_TRUE(g_host.save_prefs_cnt == 2 && g_host.last_prefs.auto_dim_enabled, "Auto-Dim persists ON");

    t.ambient_lux = 18.0f;
    defender_ui_update(&t);
    defender_ui_snapshot_t s;
    defender_ui_test_get_snapshot(&s);
    ASSERT_TRUE(s.is_night, "Dark lux < 80 triggers Night Trail");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_night_label()), "NIGHT \xE2\x80\xA2 A", "NIGHT • A label");
    ASSERT_TRUE(s.last_backlight_pct == 47, "Brightness curve at 18 lx -> 47%");

    int prefs_before = g_host.save_prefs_cnt;
    click_obj(defender_ui_test_get_night_btn()); /* SINGLE TAP! */
    defender_ui_test_get_snapshot(&s);
    ASSERT_TRUE(!s.is_night, "Single tap switches immediately to DAY");
    ASSERT_TRUE(!s.auto_dim_session, "Session Auto-Dim disabled by dark override");
    ASSERT_TRUE(s.last_backlight_pct == 100, "Day brightness 100%");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_night_label()), "DAY", "DAY label without • A");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_sys_autodim_label()), "OFF", "Diagnostics reflects session OFF");
    ASSERT_TRUE(g_host.save_prefs_cnt == prefs_before, "Dark Day override must be session-only (no NVS write)");

    /* Brightness curve boundary checks */
    ASSERT_TRUE(defender_compute_brightness_pct(true, true, 0.0f) == 45, "0 lx -> 45%");
    ASSERT_TRUE(defender_compute_brightness_pct(true, false, 400.0f) == 100, "400 lx -> 100%");
    ASSERT_TRUE(defender_compute_brightness_pct(true, false, 900.0f) == 100, "900 lx -> 100%");
    ASSERT_TRUE(defender_compute_brightness_pct(false, true, 400.0f) == 55, "Manual Night -> 55%");
}

static void test_onroad_batch_layout_save_revert_and_factory6(void) {
    reset_ui();
    defender_ui_snapshot_t s;

    /* Open picker on Slot 5 (index 4): FACTORY 6 must be hidden initially */
    click_obj(defender_ui_test_get_gauge_tile(4));
    ASSERT_TRUE(lv_obj_has_flag(defender_ui_test_get_picker_factory_btn(), LV_OBJ_FLAG_HIDDEN),
                "FACTORY 6 hidden when matching factory");
    click_obj(defender_ui_test_get_picker_item(METRIC_GPS_SPEED_MPH));

    /* Edit second slot without saving yet (batch rearrangement) */
    click_obj(defender_ui_test_get_gauge_tile(5));
    ASSERT_TRUE(!lv_obj_has_flag(defender_ui_test_get_picker_factory_btn(), LV_OBJ_FLAG_HIDDEN),
                "FACTORY 6 visible once modified");
    click_obj(defender_ui_test_get_picker_item(METRIC_GPS_HEADING_DEG));

    defender_ui_test_get_snapshot(&s);
    ASSERT_TRUE(s.layout_dirty, "Layout should be dirty");
    ASSERT_TRUE(g_host.save_layout_cnt == 0, "No save callback before SAVE DEFAULT");
    ASSERT_TRUE(!lv_obj_has_flag(defender_ui_test_get_gauge_dirty_dot(4), LV_OBJ_FLAG_HIDDEN), "Slot 5 dirty dot");
    ASSERT_TRUE(!lv_obj_has_flag(defender_ui_test_get_gauge_dirty_dot(5), LV_OBJ_FLAG_HIDDEN), "Slot 6 dirty dot");
    ASSERT_TRUE(lv_obj_has_flag(defender_ui_test_get_gauge_dirty_dot(0), LV_OBJ_FLAG_HIDDEN), "Slot 1 clean");

    /* REVERT restores saved layout */
    click_obj(defender_ui_test_get_revert_layout_btn());
    defender_ui_test_get_snapshot(&s);
    ASSERT_TRUE(!s.layout_dirty, "Revert clears dirty");
    ASSERT_TRUE(s.active_layout.slots[4] == METRIC_BOOST_PSI, "Slot 5 reverted to Boost");

    /* Swap Slot 5 -> Speed and SAVE DEFAULT */
    click_obj(defender_ui_test_get_gauge_tile(4));
    click_obj(defender_ui_test_get_picker_item(METRIC_GPS_SPEED_MPH));
    click_obj(defender_ui_test_get_save_layout_btn());

    defender_ui_test_get_snapshot(&s);
    ASSERT_TRUE(g_host.save_layout_cnt == 1, "SAVE DEFAULT fires on_save_layout");
    ASSERT_TRUE(g_host.last_layout.slots[4] == METRIC_GPS_SPEED_MPH, "Saved layout has Speed in slot 5");
    ASSERT_TRUE(s.layout_saved_flash, "SAVED flash active");
    ASSERT_TRUE(lv_obj_has_state(defender_ui_test_get_save_layout_btn(), LV_STATE_DISABLED),
                "SAVED button must be disabled during flash");
    click_obj(defender_ui_test_get_save_layout_btn());
    ASSERT_TRUE(g_host.save_layout_cnt == 1, "Disabled SAVED button must not double-fire");

    /* Mid-flash edit cancels old timer cleanly */
    tick_and_render(500);
    click_obj(defender_ui_test_get_gauge_tile(5));
    click_obj(defender_ui_test_get_picker_item(METRIC_MHEV_SOC_PCT));
    defender_ui_test_get_snapshot(&s);
    ASSERT_TRUE(!s.layout_saved_flash && s.layout_dirty, "Mid-flash edit exits flash into dirty state");
    tick_and_render(1200);
    defender_ui_test_get_snapshot(&s);
    ASSERT_TRUE(s.layout_dirty, "Cancelled timer must not clear new dirty bar");

    /* FACTORY 6 resets both active & saved and persists */
    click_obj(defender_ui_test_get_gauge_tile(4));
    click_obj(defender_ui_test_get_picker_factory_btn());
    defender_ui_test_get_snapshot(&s);
    ASSERT_TRUE(!s.picker_open, "FACTORY 6 closes picker");
    ASSERT_TRUE(g_host.save_layout_cnt == 2, "FACTORY 6 fires on_save_layout");
    ASSERT_TRUE(s.saved_layout.slots[4] == METRIC_BOOST_PSI && s.saved_layout.slots[5] == METRIC_ENGINE_LOAD_PCT,
                "FACTORY 6 restored defaults");
    ASSERT_TRUE(s.layout_saved_flash, "FACTORY 6 flashes SAVED");
    tick_and_render(1450);
    defender_ui_test_get_snapshot(&s);
    ASSERT_TRUE(!s.layout_saved_flash, "SAVED flash expires after 1400ms");
}

static void test_offroad_horizon_zero_level_and_gps_rules(void) {
    reset_ui();
    click_obj(defender_ui_test_get_nav_tab(1));

    defender_telemetry_t t = make_nominal_telemetry();
    t.pitch_deg = 25.0f;
    t.roll_deg  = -31.0f;
    t.heading_deg = 359.7f; /* Wrap-around edge case! */
    t.metrics[METRIC_GPS_SPEED_MPH] = 2.0f; /* Below 3 mph -> STOPPED */
    t.metrics[METRIC_GPS_HEADING_DEG] = 359.8f;
    defender_ui_update(&t);

    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_pitch_val_label()), "25\xC2\xB0", "Pitch 25 deg");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_pitch_dir_label()), "NOSE UP", "Pitch NOSE UP");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_roll_val_label()), "31\xC2\xB0", "Roll 31 deg");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_roll_dir_label()), "LEFT", "Roll LEFT");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_compass_val_label()), "N 000\xC2\xB0",
                  "359.7 deg wraps cleanly to N 000 deg");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_gps_hdg_val_label()), "STOPPED", "<3 mph -> STOPPED");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_gps_hdg_sub_label()), "MOVE >3 MPH FOR GPS COURSE",
                  "Stopped sublabel");

    /* Moving >= 3 mph shows GPS course & wraps 359.8 -> N 000 */
    t.metrics[METRIC_GPS_SPEED_MPH] = 24.0f;
    defender_ui_update(&t);
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_gps_hdg_val_label()), "N 000\xC2\xB0",
                  "GPS heading 359.8 wraps to N 000");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_elev_val_label()), "4,820 FT", "Comma-formatted elevation");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_gps_fix_label()), "GPS 3D FIX (11 SAT)", "GPS fix");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_gps_coords_label()),
                  "37.7749\xC2\xB0 N,   122.4194\xC2\xB0 W", "GPS coords");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_gps_speed_label()), "GPS SPEED  24 MPH", "GPS footer speed");

    /* SET LEVEL opens Horizon Calibration modal defaulting to 0.0/0.0, blocks swipe, allows custom Pitch/Roll */
    defender_ui_snapshot_t s;
    click_obj(defender_ui_test_get_zero_btn());
    defender_ui_test_get_snapshot(&s);
    ASSERT_TRUE(s.level_modal_open && g_host.zero_level_cnt == 0, "SET LEVEL opens calibration modal without firing");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_level_val_label(0)), "0.0\xC2\xB0 LEVEL", "Pitch defaults 0.0");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_level_val_label(1)), "0.0\xC2\xB0 LEVEL", "Roll defaults 0.0");
    defender_ui_test_simulate_swipe(1000, 400, 400, 400);
    defender_ui_test_get_snapshot(&s);
    ASSERT_TRUE(s.active_page == 1 && s.level_modal_open, "Horizon Cal modal blocks swipe");

    /* Step pitch +2.5 UP, roll -1.5 L, then CANCEL -> no change */
    for (int k = 0; k < 5; k++) click_obj(defender_ui_test_get_level_plus_btn(0));
    for (int k = 0; k < 3; k++) click_obj(defender_ui_test_get_level_minus_btn(1));
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_level_val_label(0)), "+2.5\xC2\xB0 UP", "Pitch stepped +2.5 UP");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_level_val_label(1)), "-1.5\xC2\xB0 L", "Roll stepped -1.5 L");
    click_obj(defender_ui_test_get_level_cancel_btn());
    defender_ui_test_get_snapshot(&s);
    ASSERT_TRUE(!s.level_modal_open && g_host.zero_level_cnt == 0, "CANCEL closes without saving");

    /* Re-open resets to 0.0/0.0, test clamping + negative pitch + positive roll + backdrop dismiss */
    click_obj(defender_ui_test_get_zero_btn());
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_level_val_label(0)), "0.0\xC2\xB0 LEVEL", "Re-open resets pitch 0");
    for (int k = 0; k < 65; k++) click_obj(defender_ui_test_get_level_minus_btn(0));
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_level_val_label(0)), "-30.0\xC2\xB0 DN", "Pitch clamped at -30");
    for (int k = 0; k < 65; k++) click_obj(defender_ui_test_get_level_plus_btn(1));
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_level_val_label(1)), "+30.0\xC2\xB0 R", "Roll clamped at +30");
    click_obj(defender_ui_test_get_level_backdrop());
    defender_ui_test_get_snapshot(&s);
    ASSERT_TRUE(!s.level_modal_open && g_host.zero_level_cnt == 0, "Backdrop click dismisses without saving");

    /* Open, set known ground slope +3.0 UP / -2.0 L, tap APPLY -> offset = raw - target */
    click_obj(defender_ui_test_get_zero_btn());
    for (int k = 0; k < 6; k++) click_obj(defender_ui_test_get_level_plus_btn(0));
    for (int k = 0; k < 4; k++) click_obj(defender_ui_test_get_level_minus_btn(1));
    click_obj(defender_ui_test_get_level_apply_btn());
    defender_ui_test_get_snapshot(&s);
    ASSERT_TRUE(!s.level_modal_open && g_host.zero_level_cnt == 1, "APPLY saves custom pitch/roll offset");
    ASSERT_TRUE(fabsf(g_host.last_zero_pitch - 22.0f) < 0.01f && fabsf(g_host.last_zero_roll - (-29.0f)) < 0.01f,
                "Offset = raw - target (25-3=22, -31-(-2)=-29)");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_pitch_val_label()), "3\xC2\xB0", "Displayed pitch = 3");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_roll_val_label()), "2\xC2\xB0", "Displayed roll = 2");
    ASSERT_STR_CONTAINS(lv_label_get_text(defender_ui_test_get_zero_btn_label()), "LEVEL SAVED", "Saved flash");
    tick_and_render(1450);
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_zero_btn_label()), "SET LEVEL", "Set Level label restored");

    /* Re-open at default 0/0 and APPLY -> pure zero tare; then CLEAR resets offsets to 0/0 */
    click_obj(defender_ui_test_get_zero_btn());
    click_obj(defender_ui_test_get_level_apply_btn());
    ASSERT_TRUE(fabsf(g_host.last_zero_pitch - 25.0f) < 0.01f && fabsf(g_host.last_zero_roll - (-31.0f)) < 0.01f,
                "Default 0/0 APPLY receives raw pitch & roll");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_pitch_val_label()), "0\xC2\xB0", "Zeroed pitch 0");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_roll_val_label()), "0\xC2\xB0", "Zeroed roll 0");

    click_obj(defender_ui_test_get_zero_btn());
    click_obj(defender_ui_test_get_level_clear_btn());
    ASSERT_TRUE(fabsf(g_host.last_zero_pitch) < 0.01f && fabsf(g_host.last_zero_roll) < 0.01f,
                "CLEAR resets offsets to 0/0");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_pitch_val_label()), "25\xC2\xB0", "Raw pitch restored");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_roll_val_label()), "31\xC2\xB0", "Raw roll restored");
}

static void test_diagnostics_thresholds_and_prefs_isolation(void) {
    reset_ui();
    click_obj(defender_ui_test_get_nav_tab(3));
    defender_ui_snapshot_t s;

    /* Initially clean & factory -> all 3 action buttons hidden */
    ASSERT_TRUE(lv_obj_has_flag(defender_ui_test_get_thresh_save_btn(), LV_OBJ_FLAG_HIDDEN), "Save hidden");
    ASSERT_TRUE(lv_obj_has_flag(defender_ui_test_get_thresh_revert_btn(), LV_OBJ_FLAG_HIDDEN), "Revert hidden");
    ASSERT_TRUE(lv_obj_has_flag(defender_ui_test_get_thresh_factory_btn(), LV_OBJ_FLAG_HIDDEN), "Factory hidden");

    /* Step Coolant -5 -> 243 F */
    click_obj(defender_ui_test_get_thresh_minus_btn(THRESH_COOLANT));
    defender_ui_test_get_snapshot(&s);
    ASSERT_TRUE(s.thresholds_dirty, "Thresholds dirty");
    ASSERT_TRUE(fabsf(s.active_thresholds.coolant_alert_f - 243.0f) < 0.01f, "Coolant stepped to 243");
    ASSERT_STR_CONTAINS(lv_label_get_text(defender_ui_test_get_thresh_name_label(THRESH_COOLANT)), " *",
                        "Dirty row gets asterisk");
    ASSERT_TRUE(!lv_obj_has_flag(defender_ui_test_get_thresh_save_btn(), LV_OBJ_FLAG_HIDDEN), "MAKE DEFAULT shown");
    ASSERT_TRUE(!lv_obj_has_flag(defender_ui_test_get_thresh_revert_btn(), LV_OBJ_FLAG_HIDDEN), "REVERT shown");

    /* Immediate display toggle MUST NOT commit dirty thresholds! */
    click_obj(defender_ui_test_get_btn_clock24());
    ASSERT_TRUE(g_host.save_prefs_cnt == 1 && g_host.last_prefs.clock_24h, "24H clock saved immediately");
    ASSERT_TRUE(g_host.save_thresholds_cnt == 0, "Dirty thresholds NOT committed by 24H toggle");
    defender_ui_test_get_snapshot(&s);
    ASSERT_TRUE(s.thresholds_dirty, "Thresholds remain dirty");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_sys_clock_label()), "24-Hour", "Clock status 24-Hour");

    /* Bounds clamping on Roll (max 45) */
    for (int i = 0; i < 25; i++) click_obj(defender_ui_test_get_thresh_plus_btn(THRESH_ROLL));
    defender_ui_test_get_snapshot(&s);
    ASSERT_TRUE(fabsf(s.active_thresholds.roll_alert_deg - 45.0f) < 0.01f, "Roll clamped at 45 deg");

    /* MAKE DEFAULT persists, flashes 1600ms, then exposes RESTORE FACTORY DEFAULTS */
    click_obj(defender_ui_test_get_thresh_save_btn());
    ASSERT_TRUE(g_host.save_thresholds_cnt == 1, "MAKE DEFAULT calls on_save_thresholds");
    ASSERT_TRUE(lv_obj_has_state(defender_ui_test_get_thresh_save_btn(), LV_STATE_DISABLED),
                "SAVED AS DEFAULT disabled during flash");
    tick_and_render(1650);
    ASSERT_TRUE(!lv_obj_has_flag(defender_ui_test_get_thresh_factory_btn(), LV_OBJ_FLAG_HIDDEN),
                "RESTORE FACTORY DEFAULTS shown after flash");

    /* RESTORE FACTORY DEFAULTS */
    click_obj(defender_ui_test_get_thresh_factory_btn());
    defender_ui_test_get_snapshot(&s);
    ASSERT_TRUE(g_host.save_thresholds_cnt == 2, "Restore factory persists");
    ASSERT_TRUE(fabsf(s.saved_thresholds.coolant_alert_f - 248.0f) < 0.01f, "Coolant restored to 248");
    ASSERT_TRUE(fabsf(s.saved_thresholds.roll_alert_deg - 30.0f) < 0.01f, "Roll restored to 30");
    tick_and_render(1650);
    ASSERT_TRUE(lv_obj_has_flag(defender_ui_test_get_thresh_factory_btn(), LV_OBJ_FLAG_HIDDEN),
                "Factory button hidden again once matching factory");
}

static void test_diagnostics_ota_and_compass_cal_modals(void) {
    reset_ui();
    click_obj(defender_ui_test_get_nav_tab(3));
    defender_ui_snapshot_t s;

    /* Turn OTA ON with SoftAP hotspot SSID & URL -> opens centered safety modal and displays both */
    defender_telemetry_t ot = make_nominal_telemetry();
    snprintf(ot.ota_ssid, sizeof(ot.ota_ssid), "Defender-L663-OTA");
    snprintf(ot.ota_url, sizeof(ot.ota_url), "http://192.168.4.1/ota");
    defender_ui_update(&ot);
    click_obj(defender_ui_test_get_btn_ota());
    defender_ui_test_get_snapshot(&s);
    ASSERT_TRUE(s.ota_enabled && s.ota_modal_open, "OTA ON opens modal");
    ASSERT_TRUE(g_host.wifi_ota_cnt == 1 && g_host.last_ota_enabled, "on_set_wifi_ota(true)");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_sys_ota_label()), "ON - 192.168.4.1",
                  "OTA status row reflects hotspot IP from ota_url");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_ota_addr_label()),
                  "SSID: Defender-L663-OTA\nURL: http://192.168.4.1/ota",
                  "OTA modal displays hotspot SSID and URL");

    /* Clicking OTA backdrop MUST NOT close modal; swiping MUST NOT change page */
    click_obj(defender_ui_test_get_ota_backdrop());
    defender_ui_test_simulate_swipe(700, 400, 300, 400);
    defender_ui_test_get_snapshot(&s);
    ASSERT_TRUE(s.ota_modal_open && s.active_page == 3, "OTA modal blocks backdrop dismiss & swipe");

    /* DISMISS closes modal but keeps OTA ON */
    click_obj(defender_ui_test_get_ota_dismiss_btn());
    defender_ui_test_get_snapshot(&s);
    ASSERT_TRUE(!s.ota_modal_open && s.ota_enabled, "DISMISS keeps OTA ON");

    /* Tapping OTA button while ON turns OFF directly without opening modal */
    click_obj(defender_ui_test_get_btn_ota());
    defender_ui_test_get_snapshot(&s);
    ASSERT_TRUE(!s.ota_enabled && !s.ota_modal_open, "OTA toggle OFF directly");
    ASSERT_TRUE(g_host.wifi_ota_cnt == 2 && !g_host.last_ota_enabled, "on_set_wifi_ota(false)");

    /* Turn ON again (ON -> OFF -> ON) -> modal re-opens cleanly; then TURN OTA OFF inside modal */
    click_obj(defender_ui_test_get_btn_ota());
    defender_ui_test_get_snapshot(&s);
    ASSERT_TRUE(s.ota_enabled && s.ota_modal_open, "Re-enabling OTA re-opens modal");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_sys_ota_label()), "ON - 192.168.4.1",
                  "Re-enabled OTA status row shows hotspot IP");
    click_obj(defender_ui_test_get_ota_off_btn());
    defender_ui_test_get_snapshot(&s);
    ASSERT_TRUE(!s.ota_enabled && !s.ota_modal_open, "TURN OTA OFF disables & closes");
    ASSERT_TRUE(g_host.wifi_ota_cnt == 4 && !g_host.last_ota_enabled, "on_set_wifi_ota(false)");

    /* Compass Calibration Modal */
    click_obj(defender_ui_test_get_btn_compcal());
    defender_ui_test_get_snapshot(&s);
    ASSERT_TRUE(s.cal_modal_open && g_host.start_cal_cnt == 1, "Compass Cal modal opens & fires start");
    ASSERT_STR_CONTAINS(lv_label_get_text(defender_ui_test_get_cal_quality_label()), "1 / 3", "Cal quality 1/3");

    /* Backdrop click must not close Cal modal */
    click_obj(defender_ui_test_get_cal_backdrop());
    defender_ui_test_get_snapshot(&s);
    ASSERT_TRUE(s.cal_modal_open, "Cal modal blocks backdrop dismiss");

    click_obj(defender_ui_test_get_cal_cancel_btn());
    defender_ui_test_get_snapshot(&s);
    ASSERT_TRUE(!s.cal_modal_open && g_host.save_cal_cnt == 0, "CANCEL closes without saving");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_sys_cal_label()), "In Progress (1/3)", "Status reflects 1/3");

    click_obj(defender_ui_test_get_btn_compcal());
    click_obj(defender_ui_test_get_cal_save_btn());
    defender_ui_test_get_snapshot(&s);
    ASSERT_TRUE(!s.cal_modal_open && g_host.save_cal_cnt == 1, "SAVE CALIBRATION fires callback");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_sys_cal_label()), "Calibrated (3/3)", "Status 3/3");
}

static void test_disconnected_and_invalid_sensor_fallbacks(void) {
    reset_ui();
    defender_telemetry_t t = make_nominal_telemetry();
    t.obd_connected = false;
    t.metric_valid[METRIC_COOLANT_F] = false;
    t.metrics[METRIC_COOLANT_F] = 265.0f; /* Would alert if valid! */
    t.imu_valid = false;
    t.gps_fix_valid = false;
    t.gps_satellites = 2;
    defender_ui_update(&t);

    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_obd_label()), "NO OBD", "Disconnected OBD pill");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_gauge_badge_label(0)), "",
                  "Invalid coolant must NOT trigger false alert");

    /* Off Road fallbacks */
    click_obj(defender_ui_test_get_nav_tab(1));
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_pitch_val_label()), "--", "Invalid IMU pitch --");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_pitch_dir_label()), "NO IMU", "Invalid IMU dir");
    ASSERT_TRUE(lv_obj_has_state(defender_ui_test_get_zero_btn(), LV_STATE_DISABLED), "ZERO LEVEL disabled");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_compass_title_label()), "COMPASS\nNO IMU", "Invalid compass NO IMU sublabel");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_compass_val_label()), "---\xC2\xB0", "Invalid compass");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_gps_hdg_val_label()), "NO FIX", "No GPS fix heading");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_elev_val_label()), "--- FT", "No GPS fix elev");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_gps_fix_label()), "GPS SEARCHING (2 SAT)", "GPS searching");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_gps_coords_label()), "NO GPS FIX", "No GPS coords");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_gps_speed_label()), "GPS SPEED  -- MPH", "No GPS speed");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_stress_val_label(0)), "-- \xC2\xB0" "F", "Invalid stress tile");

    /* Diagnostics disconnected DTC guard */
    click_obj(defender_ui_test_get_nav_tab(3));
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_sys_gps_label()), "Searching \xE2\x80\xA2 2 Sat", "Diag GPS searching");
    click_obj(defender_ui_test_get_dtc_scan_btn());
    ASSERT_TRUE(g_host.scan_dtcs_cnt == 0, "SCAN DTCs blocked while disconnected");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_dtc_status_label()), "OBD-II NOT CONNECTED",
                  "Disconnected DTC message");
}

static void test_logic_edge_cases_and_bounds(void) {
    /* Exercise all 6 thresholds min/max clamping, dir=0, out-of-range, and NaN safety */
    defender_thresholds_t a = defender_default_thresholds();
    defender_thresholds_t b = a;
    ASSERT_TRUE(defender_thresholds_equal(&a, &b), "Default thresholds equal");
    ASSERT_TRUE(!defender_thresholds_equal(NULL, &b) && !defender_thresholds_equal(&a, NULL), "NULL thresholds_equal");

    for (int i = 0; i < THRESH_COUNT; i++) {
        defender_thresh_id_t id = (defender_thresh_id_t)i;
        const defender_thresh_meta_t *m = defender_get_thresh_meta(id);
        defender_set_thresh_value(&a, id, m->min_bound - 50.0f);
        ASSERT_TRUE(fabsf(defender_get_thresh_value(&a, id) - m->min_bound) < 0.01f, "Min bound clamped");
        ASSERT_TRUE(!defender_thresholds_equal(&a, &b), "Threshold diff detected per field");
        defender_set_thresh_value(&a, id, m->max_bound + 50.0f);
        ASSERT_TRUE(fabsf(defender_get_thresh_value(&a, id) - m->max_bound) < 0.01f, "Max bound clamped");
        defender_set_thresh_value(&a, id, NAN);
        ASSERT_TRUE(fabsf(defender_get_thresh_value(&a, id) - m->max_bound) < 0.01f, "NaN ignored by set_thresh");
        defender_step_thresh_value(&a, id, 0);
        a = b;
    }
    ASSERT_TRUE(defender_get_thresh_value(NULL, THRESH_COOLANT) == 0.0f, "NULL get_thresh");
    ASSERT_TRUE(defender_get_thresh_value(&a, THRESH_COUNT) == 0.0f, "Invalid get_thresh");
    defender_set_thresh_value(&a, THRESH_COUNT, 100.0f);
    ASSERT_TRUE(defender_get_metric_meta(METRIC_COUNT)->id == METRIC_COOLANT_F, "Invalid metric meta fallback");
    ASSERT_TRUE(defender_get_thresh_meta(THRESH_COUNT)->id == THRESH_COOLANT, "Invalid thresh meta fallback");
    ASSERT_TRUE(!defender_layouts_equal(NULL, NULL), "NULL layouts_equal");

    /* Dial angle bounds, NaN, and degenerate ranges */
    ASSERT_TRUE(fabsf(defender_val_to_dial_angle(0.0f, 10.0f, 10.0f) - (-135.0f)) < 0.01f, "Degenerate range");
    ASSERT_TRUE(fabsf(defender_val_to_dial_angle(-999.0f, 0.0f, 100.0f) - (-135.0f)) < 0.01f, "Underflow clamp");
    ASSERT_TRUE(fabsf(defender_val_to_dial_angle(999.0f, 0.0f, 100.0f) - 135.0f) < 0.01f, "Overflow clamp");
    ASSERT_TRUE(fabsf(defender_val_to_dial_angle(NAN, 0.0f, 100.0f) - (-135.0f)) < 0.01f, "NaN dial angle");
    const defender_metric_meta_t *spd = defender_get_metric_meta(METRIC_GPS_SPEED_MPH);
    ASSERT_TRUE(fabsf(defender_metric_to_dial_angle(spd, -5.0f) - (-135.0f)) < 0.01f, "Speed <0 clamped");
    ASSERT_TRUE(fabsf(defender_metric_to_dial_angle(spd, 200.0f) - 135.0f) < 0.01f, "Speed >150 clamped");
    ASSERT_TRUE(fabsf(defender_metric_to_dial_angle(NULL, 50.0f) - (-135.0f)) < 0.01f, "NULL metric angle");
    ASSERT_TRUE(defender_eval_metric(METRIC_COOLANT_F, 260.0f, true, NULL) == ALERT_NORMAL, "NULL thresh eval");
    ASSERT_TRUE(defender_eval_metric(METRIC_COOLANT_F, NAN, true, &a) == ALERT_NORMAL, "NaN metric eval");
    ASSERT_TRUE(defender_eval_angle(NAN, 30.0f, true) == ALERT_NORMAL, "NaN angle eval");
    ASSERT_TRUE(!defender_metric_is_cold(METRIC_COOLANT_F, NAN, true), "NaN cold check");
    ASSERT_TRUE(!defender_metric_is_red_tick(NULL, 70.0f), "NULL red tick");

    /* Heading wrap-around & cardinal boundaries */
    ASSERT_TRUE(defender_normalize_heading(-0.4f) == 0, "Heading -0.4 -> 0");
    ASSERT_TRUE(defender_normalize_heading(-1.0f) == 359, "Heading -1 -> 359");
    ASSERT_TRUE(defender_normalize_heading(-725.0f) == 355, "Heading -725 -> 355");
    ASSERT_TRUE(defender_normalize_heading(359.6f) == 0, "Heading 359.6 -> 0");
    ASSERT_TRUE(defender_normalize_heading(NAN) == 0 && defender_normalize_heading(INFINITY) == 0, "NaN/Inf heading");
    ASSERT_STR_EQ(defender_heading_cardinal(22.0f), "N", "22 deg == N");
    ASSERT_STR_EQ(defender_heading_cardinal(23.0f), "NE", "23 deg == NE");
    ASSERT_STR_EQ(defender_heading_cardinal(337.0f), "NW", "337 deg == NW");
    ASSERT_STR_EQ(defender_heading_cardinal(338.0f), "N", "338 deg == N");

    /* Lighting & single-tap override edges */
    ASSERT_TRUE(defender_compute_brightness_pct(true, false, -50.0f) == 45, "Negative lux clamps to 45%");
    ASSERT_TRUE(defender_compute_brightness_pct(true, true, NAN) == 55, "NaN lux brightness fallback");
    ASSERT_TRUE(defender_compute_is_night(true, true, 500.0f, 80.0f), "Manual night overrides bright auto_dim");
    bool ad = true, nm = true;
    defender_toggle_night_single_tap(&ad, &nm, 500.0f, 80.0f);
    ASSERT_TRUE(ad && !nm, "Leaving manual night in bright light preserves auto_dim");
    ad = false; nm = true;
    defender_toggle_night_single_tap(&ad, &nm, 500.0f, 80.0f);
    ASSERT_TRUE(!ad && !nm, "Manual night toggle off with auto_dim=false");

    /* Clock, Coords (S/E), Elevation (<1000 & negative & extreme) formatting */
    char buf[64];
    defender_format_clock(0, 0, true, false, buf, sizeof(buf));
    ASSERT_STR_EQ(buf, "12:00 AM", "Midnight 12H");
    defender_format_clock(12, 0, true, false, buf, sizeof(buf));
    ASSERT_STR_EQ(buf, "12:00 PM", "Noon 12H");
    defender_format_clock(23, 59, true, true, buf, sizeof(buf));
    ASSERT_STR_EQ(buf, "23:59", "23:59 24H");
    defender_format_coords(-33.8688, 151.2093, true, buf, sizeof(buf));
    ASSERT_STR_CONTAINS(buf, "33.8688\xC2\xB0 S", "South coord");
    ASSERT_STR_CONTAINS(buf, "151.2093\xC2\xB0 E", "East coord");
    defender_format_coords(NAN, 0.0, true, buf, sizeof(buf));
    ASSERT_STR_EQ(buf, "NO GPS FIX", "NaN coords fallback");
    defender_format_elevation(420.0f, true, buf, sizeof(buf));
    ASSERT_STR_EQ(buf, "420", "Elevation < 1000");
    defender_format_elevation(-282.0f, true, buf, sizeof(buf));
    ASSERT_STR_EQ(buf, "-282", "Negative elevation (Death Valley)");
    defender_format_elevation(-1250.0f, true, buf, sizeof(buf));
    ASSERT_STR_EQ(buf, "-1,250", "Negative elevation >= 1000");
    defender_format_elevation(NAN, true, buf, sizeof(buf));
    ASSERT_STR_EQ(buf, "---", "NaN elevation fallback");
    defender_format_metric_value(METRIC_COOLANT_F, NAN, true, buf, sizeof(buf));
    ASSERT_STR_EQ(buf, "--", "NaN metric value fallback");
}

static void test_nvs_boot_null_callbacks_and_lifecycle(void) {
    /* Boot from persisted NVS structs with NULL callbacks */
    defender_thresholds_t ct = defender_default_thresholds();
    ct.coolant_alert_f = 240.0f;
    defender_display_prefs_t cp = defender_default_display_prefs();
    cp.auto_dim_enabled = true;
    cp.clock_24h = true;
    defender_layout_config_t cl = defender_default_layout();
    cl.slots[0] = METRIC_GPS_SPEED_MPH;

    defender_ui_init(&ct, &cp, &cl, NULL);
    defender_telemetry_t t = make_nominal_telemetry();
    defender_ui_update(&t);
    defender_ui_update(NULL); /* NULL safe */
    tick_and_render(16);

    defender_ui_snapshot_t s;
    defender_ui_test_get_snapshot(&s);
    ASSERT_TRUE(fabsf(s.saved_thresholds.coolant_alert_f - 240.0f) < 0.01f, "Restored NVS thresholds");
    ASSERT_TRUE(s.auto_dim_session && s.clock_24h, "Restored NVS display prefs");
    ASSERT_TRUE(s.saved_layout.slots[0] == METRIC_GPS_SPEED_MPH, "Restored NVS layout");

    /* Start flash timers then deinit cleanly while timers are active + test double deinit */
    click_obj(defender_ui_test_get_gauge_tile(0));
    click_obj(defender_ui_test_get_picker_item(METRIC_COOLANT_F));
    /* Now active == factory, saved != factory -> FACTORY 6 must still be visible in picker */
    click_obj(defender_ui_test_get_gauge_tile(0));
    ASSERT_TRUE(!lv_obj_has_flag(defender_ui_test_get_picker_factory_btn(), LV_OBJ_FLAG_HIDDEN),
                "FACTORY 6 stays visible when saved_layout differs from factory");
    click_obj(defender_ui_test_get_picker_close_btn());
    defender_ui_test_get_snapshot(&s);
    ASSERT_TRUE(!s.picker_open, "Picker CLOSE button dismisses modal");

    click_obj(defender_ui_test_get_save_layout_btn());
    send_click_raw(defender_ui_test_get_save_layout_btn()); /* Guarded during flash */
    click_obj(defender_ui_test_get_nav_tab(3));
    click_obj(defender_ui_test_get_btn_repair_ble());

    defender_ui_deinit();
    defender_ui_deinit(); /* Double deinit safe */
    defender_ui_update(&t); /* Update after deinit safe */
}

static void test_real_pointer_swipe_and_offroad_extremes(void) {
    reset_ui();
    defender_ui_snapshot_t s;

    /* Real LVGL pointer swipe left: Page 0 -> Page 1 -> Page 2 */
    sim_indev_swipe(900, 400, 300, 400);
    defender_ui_test_get_snapshot(&s);
    if (s.active_page != 1 || s.picker_open) {
        fprintf(stderr, "  [DEBUG] after swipe1: page=%d picker=%d\n", s.active_page, s.picker_open);
    }
    ASSERT_TRUE(s.active_page == 1 && !s.picker_open, "Real pointer swipe left -> Off Road without opening picker");

    sim_indev_swipe(900, 400, 300, 400);
    defender_ui_test_get_snapshot(&s);
    ASSERT_TRUE(s.active_page == 2, "Real pointer swipe left -> Chassis");

    sim_indev_swipe(900, 400, 300, 400);
    defender_ui_test_get_snapshot(&s);
    ASSERT_TRUE(s.active_page == 3, "Real pointer swipe left -> Diagnostics");

    /* Compass Cal modal must block real pointer swipes */
    click_obj(defender_ui_test_get_btn_compcal());
    sim_indev_swipe(300, 400, 900, 400);
    defender_ui_test_get_snapshot(&s);
    ASSERT_TRUE(s.active_page == 3 && s.cal_modal_open, "Compass Cal modal blocks real pointer swipe");
    click_obj(defender_ui_test_get_cal_cancel_btn());

    /* Render On Road with invalid metrics (both analog dial and compass dial) */
    click_obj(defender_ui_test_get_nav_tab(0));
    click_obj(defender_ui_test_get_gauge_tile(5));
    click_obj(defender_ui_test_get_picker_item(METRIC_GPS_HEADING_DEG));
    defender_telemetry_t t = make_nominal_telemetry();
    t.metric_valid[METRIC_COOLANT_F] = false;
    t.metric_valid[METRIC_GPS_HEADING_DEG] = false;
    defender_ui_update(&t);
    tick_and_render(32);

    /* Render Off Road with positive roll (RIGHT), nose down, critical pitch/roll, extreme angles, & wrapped heading */
    click_obj(defender_ui_test_get_nav_tab(1));
    t = make_nominal_telemetry();
    t.pitch_deg = -35.0f;
    t.roll_deg  = +35.0f;
    t.heading_deg = -15.0f;
    defender_ui_update(&t);
    tick_and_render(32);
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_pitch_dir_label()), "NOSE DOWN", "Negative pitch -> NOSE DOWN");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_roll_dir_label()), "RIGHT", "Positive roll -> RIGHT");

    /* Extreme off-sphere pitch (+55) & clamped roll (+50) & wrapped >360 heading */
    t.pitch_deg = +55.0f;
    t.roll_deg  = +50.0f;
    t.heading_deg = 375.0f;
    defender_ui_update(&t);
    tick_and_render(32);
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_pitch_dir_label()), "NOSE UP", "Extreme positive pitch");
}

static void test_diagnostics_dtc_revert_ota_urls_and_repair_ble(void) {
    reset_ui();
    click_obj(defender_ui_test_get_nav_tab(3));
    defender_ui_snapshot_t s;

    /* Connected SCAN DTCs -> scanning text -> 12-DTC overflow clamp -> CLEAR DTCs */
    click_obj(defender_ui_test_get_dtc_scan_btn());
    ASSERT_TRUE(g_host.scan_dtcs_cnt == 1, "Connected SCAN DTCs fires callback");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_dtc_status_label()),
                  "SCANNING ECU VIA OBD-II...", "Scanning ECU status shown");

    defender_telemetry_t t = make_nominal_telemetry();
    t.dtc_count = 12; /* Exceeds DEFENDER_MAX_DTCS (8); must clamp safely */
    for (int i = 0; i < DEFENDER_MAX_DTCS; i++) {
        snprintf(t.dtc_codes[i], sizeof(t.dtc_codes[i]), "P020%d", i);
        t.dtc_descs[i][0] = '\0'; /* Exercise "Active Fault" fallback */
    }
    defender_ui_update(&t);
    tick_and_render(16);
    ASSERT_STR_CONTAINS(lv_label_get_text(defender_ui_test_get_dtc_status_label()), "P0207: Active Fault",
                        "8th DTC rendered with fallback desc");

    click_obj(defender_ui_test_get_dtc_clear_btn());
    ASSERT_TRUE(g_host.clear_dtcs_cnt == 1, "Connected CLEAR DTCs fires callback");
    ASSERT_STR_CONTAINS(lv_label_get_text(defender_ui_test_get_dtc_status_label()), "NO ACTIVE FAULT CODES",
                        "DTC list cleared");

    /* Disconnected CLEAR DTCs blocked */
    t.obd_connected = false;
    defender_ui_update(&t);
    click_obj(defender_ui_test_get_dtc_clear_btn());
    ASSERT_TRUE(g_host.clear_dtcs_cnt == 1, "Disconnected CLEAR DTCs blocked");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_dtc_status_label()), "OBD-II NOT CONNECTED",
                  "Disconnected CLEAR shows notice");

    /* Threshold REVERT restores saved_thresholds without calling on_save_thresholds */
    click_obj(defender_ui_test_get_thresh_minus_btn(THRESH_OIL));
    defender_ui_test_get_snapshot(&s);
    ASSERT_TRUE(s.thresholds_dirty && fabsf(s.active_thresholds.oil_alert_f - 270.0f) < 0.01f, "Oil stepped to 270");
    click_obj(defender_ui_test_get_thresh_revert_btn());
    defender_ui_test_get_snapshot(&s);
    ASSERT_TRUE(!s.thresholds_dirty && fabsf(s.active_thresholds.oil_alert_f - 275.0f) < 0.01f, "REVERT restored 275");
    ASSERT_TRUE(g_host.save_thresholds_cnt == 0, "REVERT does not persist");

    /* OTA SSID/URL fallbacks (truly empty strings, custom SSID/URL, empty host, no scheme, long host, init error) */
    click_obj(defender_ui_test_get_btn_ota());
    click_obj(defender_ui_test_get_ota_dismiss_btn());
    t = make_nominal_telemetry();
    t.ota_ssid[0] = '\0';
    t.ota_url[0]  = '\0';
    defender_ui_update(&t);
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_ota_addr_label()),
                  "SSID: Defender-L663-OTA\nURL: http://192.168.4.1/ota",
                  "Empty ota_ssid & ota_url fall back to default hotspot SSID & URL");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_sys_ota_label()), "ON - 192.168.4.1", "Empty ota_url host fallback");

    snprintf(t.ota_ssid, sizeof(t.ota_ssid), "Custom-Defender-AP");
    snprintf(t.ota_url, sizeof(t.ota_url), "http://192.168.4.2/ota");
    defender_ui_update(&t);
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_ota_addr_label()),
                  "SSID: Custom-Defender-AP\nURL: http://192.168.4.2/ota",
                  "Custom non-default SSID and URL rendered in modal");

    snprintf(t.ota_url, sizeof(t.ota_url), "http:///ota");
    defender_ui_update(&t);
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_sys_ota_label()), "ON - 192.168.4.1", "Empty host fallback");

    snprintf(t.ota_url, sizeof(t.ota_url), "10.0.0.5");
    defender_ui_update(&t);
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_sys_ota_label()), "ON - 10.0.0.5", "No-scheme/no-slash host");

    snprintf(t.ota_url, sizeof(t.ota_url), "http://very-long-defender-ota-host-12345.local");
    defender_ui_update(&t);
    ASSERT_STR_CONTAINS(lv_label_get_text(defender_ui_test_get_sys_ota_label()), "ON - very-long-defender", "Long host clamped");

    t.ota_active = false;
    t.ota_ssid[0] = '\0';
    snprintf(t.ota_url, sizeof(t.ota_url), "Wi-Fi Init Error");
    defender_ui_update(&t);
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_ota_addr_label()),
                  "Hotspot Error\nWi-Fi Init Error", "Init error shown in OTA modal");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_sys_ota_label()),
                  "ERROR - Wi-Fi Init", "Init error shown in Diagnostics row");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_sys_version_label()),
                  "v" DEFENDER_APP_VERSION, "Build version shown in Diagnostics row");

    /* RE-PAIR / FORGET BLE full lifecycle */
    t = make_nominal_telemetry();
    t.obd_connected = true;
    defender_ui_update(&t);
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_btn_repair_ble_label()),
                  "RE-PAIR / FORGET BLE", "Initial Re-Pair BLE label");
    click_obj(defender_ui_test_get_btn_repair_ble());
    defender_ui_test_get_snapshot(&s);
    ASSERT_TRUE(g_host.forget_ble_cnt == 1 && s.ble_repair_flash, "Re-Pair BLE fires callback & enters flash");
    ASSERT_STR_CONTAINS(lv_label_get_text(defender_ui_test_get_btn_repair_ble_label()),
                        "SCANNING...", "Re-Pair BLE button shows SCANNING");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_obd_label()),
                  "SCANNING...", "Topbar OBD pill shows SCANNING during Re-Pair");

    /* Timer expiry after 2000ms clears flash back to idle button label */
    tick_and_render(2050);
    defender_ui_test_get_snapshot(&s);
    ASSERT_TRUE(!s.ble_repair_flash, "Re-Pair flash expires after 2000ms");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_btn_repair_ble_label()),
                  "RE-PAIR / FORGET BLE", "Button restored after 2000ms");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_obd_label()), "NO OBD", "Topbar shows NO OBD until reconnect");

    /* Reconnecting OBD mid-flash immediately clears flash and restores OBD-II pill */
    click_obj(defender_ui_test_get_btn_repair_ble());
    ASSERT_TRUE(g_host.forget_ble_cnt == 2, "Second Re-Pair BLE fires callback");
    t.obd_connected = true;
    defender_ui_update(&t);
    defender_ui_test_get_snapshot(&s);
    ASSERT_TRUE(!s.ble_repair_flash, "OBD reconnect immediately clears Re-Pair flash");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_obd_label()), "OBD-II", "Topbar restored to OBD-II");
}

static void test_chassis_and_mhev_health(void) {
    /* Pure logic checks for Tire PSI, 48V MHEV Health, Gear, Ride Height, and Terrain Mode */
    ASSERT_TRUE(defender_eval_tire_psi(46.8f, true) == ALERT_NORMAL, "Tire 46.8 PSI ok");
    ASSERT_TRUE(defender_eval_tire_psi(30.0f, true) == ALERT_CAUTION, "Tire 30 PSI caution");
    ASSERT_TRUE(defender_eval_tire_psi(54.0f, true) == ALERT_CAUTION, "Tire 54 PSI high caution");
    ASSERT_TRUE(defender_eval_tire_psi(24.0f, true) == ALERT_CRITICAL, "Tire 24 PSI alert");
    ASSERT_TRUE(defender_eval_tire_psi(58.0f, true) == ALERT_CRITICAL, "Tire 58 PSI high alert");
    ASSERT_TRUE(defender_eval_tire_psi(15.0f, false) == ALERT_NORMAL, "Invalid tire PSI normal");
    ASSERT_TRUE(defender_eval_tire_psi(NAN, true) == ALERT_NORMAL, "NaN tire PSI normal");

    ASSERT_TRUE(defender_eval_mhev_health(45.5f, true, 3249, 3245, true, 75.0f, true) == ALERT_NORMAL, "48V healthy");
    ASSERT_TRUE(defender_eval_mhev_health(41.5f, true, 3249, 3245, true, 75.0f, true) == ALERT_CAUTION, "48V low V caution");
    ASSERT_TRUE(defender_eval_mhev_health(51.5f, true, 3249, 3245, true, 75.0f, true) == ALERT_CAUTION, "48V high V caution");
    ASSERT_TRUE(defender_eval_mhev_health(39.5f, true, 3249, 3245, true, 75.0f, true) == ALERT_CRITICAL, "48V low V alert");
    ASSERT_TRUE(defender_eval_mhev_health(53.5f, true, 3249, 3245, true, 75.0f, true) == ALERT_CRITICAL, "48V high V alert");
    ASSERT_TRUE(defender_eval_mhev_health(45.5f, true, 3260, 3200, true, 75.0f, true) == ALERT_CAUTION, "48V 60mV delta caution");
    ASSERT_TRUE(defender_eval_mhev_health(45.5f, true, 3310, 3200, true, 75.0f, true) == ALERT_CRITICAL, "48V 110mV delta alert");
    ASSERT_TRUE(defender_eval_mhev_health(45.5f, true, 3249, 3245, true, 120.0f, true) == ALERT_CAUTION, "48V 120F temp caution");
    ASSERT_TRUE(defender_eval_mhev_health(45.5f, true, 3249, 3245, true, 140.0f, true) == ALERT_CRITICAL, "48V 140F temp alert");

    char buf[32];
    defender_format_gear(0x46, false, buf, sizeof(buf)); ASSERT_STR_EQ(buf, "--", "Invalid gear");
    defender_format_gear(0x46, true, buf, sizeof(buf));  ASSERT_STR_EQ(buf, "P", "Park gear");
    defender_format_gear(0x00, true, buf, sizeof(buf));  ASSERT_STR_EQ(buf, "N", "Neutral gear");
    defender_format_gear(0x80, true, buf, sizeof(buf));  ASSERT_STR_EQ(buf, "N", "Neutral gear 0x80");
    defender_format_gear(0x82, true, buf, sizeof(buf));  ASSERT_STR_EQ(buf, "R", "Reverse gear");
    defender_format_gear(4,    true, buf, sizeof(buf));  ASSERT_STR_EQ(buf, "D4", "Drive D4 gear");
    defender_format_gear(0xAB, true, buf, sizeof(buf));  ASSERT_STR_EQ(buf, "0xAB", "Fallback hex gear");
    defender_format_gear(0x46, true, NULL, 0);

    defender_format_susp_height(0x04, false, buf, sizeof(buf)); ASSERT_STR_EQ(buf, "--", "Invalid height");
    defender_format_susp_height(0x04, true, buf, sizeof(buf));  ASSERT_STR_EQ(buf, "NORMAL", "Normal height");
    defender_format_susp_height(0x02, true, buf, sizeof(buf));  ASSERT_STR_EQ(buf, "OFF-ROAD", "Off-Road height");
    defender_format_susp_height(0x09, true, buf, sizeof(buf));  ASSERT_STR_EQ(buf, "LVL 0x09", "Fallback height");
    defender_format_susp_height(0x04, true, NULL, 0);
    ASSERT_TRUE(defender_susp_height_level(0x04, false) == -1, "Invalid height bar level");
    ASSERT_TRUE(defender_susp_height_level(0x04, true)  ==  1, "Normal height bar level 1");
    ASSERT_TRUE(defender_susp_height_level(0x02, true)  ==  2, "Off-Road height bar level 2");
    ASSERT_TRUE(defender_susp_height_level(0x09, true)  ==  0, "Fallback height bar level 0");

    defender_format_terrain_mode(0x00, false, buf, sizeof(buf)); ASSERT_STR_EQ(buf, "--", "Invalid terrain");
    defender_format_terrain_mode(0x00, true, buf, sizeof(buf));  ASSERT_STR_EQ(buf, "AUTO", "Auto terrain");
    defender_format_terrain_mode(0x01, true, buf, sizeof(buf));  ASSERT_STR_EQ(buf, "COMFORT", "Comfort terrain");
    defender_format_terrain_mode(0x02, true, buf, sizeof(buf));  ASSERT_STR_EQ(buf, "GRASS / SNOW", "Grass/Snow terrain");
    defender_format_terrain_mode(0x03, true, buf, sizeof(buf));  ASSERT_STR_EQ(buf, "MUD / RUTS", "Mud/Ruts terrain");
    defender_format_terrain_mode(0x04, true, buf, sizeof(buf));  ASSERT_STR_EQ(buf, "SAND", "Sand terrain");
    defender_format_terrain_mode(0x05, true, buf, sizeof(buf));  ASSERT_STR_EQ(buf, "ROCK CRAWL", "Rock Crawl terrain");
    defender_format_terrain_mode(0x06, true, buf, sizeof(buf));  ASSERT_STR_EQ(buf, "WADE", "Wade terrain");
    defender_format_terrain_mode(0x0F, true, buf, sizeof(buf));  ASSERT_STR_EQ(buf, "MODE 0x0F", "Fallback terrain");
    defender_format_terrain_mode(0x00, true, NULL, 0);

    /* UI rendering on Page 2 (CHASSIS) + Page 3 (DIAGNOSTICS 48V MHEV row) */
    reset_ui();
    click_obj(defender_ui_test_get_nav_tab(2));
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_chassis_tire_psi_label(0)), "46.8 PSI", "FL TPMS");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_chassis_air_label(1)), "32.2 PSI", "FR Air Spring");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_chassis_height_label()), "NORMAL", "Ride Height");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_chassis_terrain_label()), "AUTO", "Terrain Mode");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_chassis_gear_label()), "P", "Gear P");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_chassis_tcase_label()), "4-HI", "Transfer Case 4-HI");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_chassis_torque_label()), "43 LB-FT", "Engine Torque");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_chassis_mhev_v_label()), "45.52 V", "48V Pack V");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_chassis_mhev_delta_label()), "d4 mV", "48V Cell Delta");
    ASSERT_STR_CONTAINS(lv_label_get_text(defender_ui_test_get_sys_mhev_label()), "45.5V", "Diag 48V MHEV row");

    /* Caution & Alert Chassis states (low tire, 4-LO, Off-Road, MHEV watch & alert) */
    defender_telemetry_t t = make_nominal_telemetry();
    t.tire_psi[0] = 28.0f; /* Caution */
    t.tire_psi[2] = 22.0f; /* Critical */
    t.susp_height_raw = 0x02;
    t.terrain_mode_raw = 0x05;
    t.tcase_high_range = false;
    t.mhev_cell_max_mv = 3305;
    t.mhev_cell_min_mv = 3245; /* 60mV caution */
    defender_ui_update(&t);
    tick_and_render(32);
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_chassis_tcase_label()), "4-LO", "Transfer Case 4-LO");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_chassis_height_label()), "OFF-ROAD", "Off-Road");

    t.susp_height_raw = 0x01; /* Unconfirmed / fallback height */
    t.mhev_pack_v = 39.2f;    /* Critical */
    t.mhev_temp_valid = false;
    defender_ui_update(&t);
    tick_and_render(32);
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_sys_mhev_label()),
                  "39.2V \xE2\x80\xA2 d60mV", "Diag 48V without temp omits 0F");

    t.mhev_cells_valid = false;
    defender_ui_update(&t);
    tick_and_render(32);
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_sys_mhev_label()), "39.2V", "Diag 48V pack V only");

    /* Verify Tasman Blue Defender 110 top-down decoder (transparent border, opaque center, clean free) */
    uint8_t *td = defender_topdown_decode_argb8888();
    ASSERT_TRUE(td != NULL, "Topdown ARGB8888 decoded");
    if (td != NULL) {
        ASSERT_TRUE(td[3] == 0u, "Top-left background pixel is transparent");
        size_t mid = ((size_t)(DEFENDER_TOPDOWN_H / 2u) * DEFENDER_TOPDOWN_W + (DEFENDER_TOPDOWN_W / 2u)) * 4u;
        ASSERT_TRUE(td[mid + 3u] == 255u, "Center roof pixel is opaque");
        free(td);
    }

    /* All Chassis & 48V invalid fallbacks */
    memset(&t, 0, sizeof(t));
    defender_ui_update(&t);
    tick_and_render(32);
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_chassis_tire_psi_label(0)), "-- PSI", "Invalid FL TPMS");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_chassis_tcase_label()), "--", "Invalid tcase");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_chassis_torque_label()), "-- LB-FT", "Invalid torque");
    ASSERT_STR_EQ(lv_label_get_text(defender_ui_test_get_sys_mhev_label()), "--", "Invalid Diag 48V");
    ASSERT_TRUE(defender_ui_test_get_chassis_tire_psi_label(9) == NULL, "Out-of-range corner getter");
    ASSERT_TRUE(defender_ui_test_get_chassis_air_label(-1) == NULL, "Out-of-range air getter");

    /* Exercise Oil Pressure static low-warn dial rendering on Page 0 */
    reset_ui();
    click_obj(defender_ui_test_get_gauge_tile(5));
    click_obj(defender_ui_test_get_picker_item(METRIC_OIL_PRESSURE_PSI));
    t = make_nominal_telemetry();
    t.metrics[METRIC_OIL_PRESSURE_PSI] = 15.0f; /* Caution */
    defender_ui_update(&t);
    tick_and_render(32);
    ASSERT_STR_CONTAINS(lv_label_get_text(defender_ui_test_get_gauge_badge_label(5)), "CAUTION", "Oil Press 15 caution");
    t.metrics[METRIC_OIL_PRESSURE_PSI] = 10.0f; /* Critical */
    defender_ui_update(&t);
    tick_and_render(32);
    ASSERT_STR_CONTAINS(lv_label_get_text(defender_ui_test_get_gauge_badge_label(5)), "ALERT", "Oil Press 10 alert");
}

static void test_render_visual_snapshots(void) {
    /* 1. On Road — L663 OEM Nominal */
    reset_ui();
    tick_and_render(32);
    save_ppm("shot_01_onroad_oem.ppm");

    /* Regression check: 12V low-end solid-red -> outlined-red transition (12.2V on 11-16V = 199.8->200 deg LVGL)
       must transition monotonically from solid red straight into hollow dark interior with ZERO
       dark gap + stray red radial line caused by integer-degree truncation. */
    {
        const lv_obj_t *tile_12v = defender_ui_test_get_gauge_tile(3);
        const lv_obj_t *dial_12v = NULL;
        uint32_t cc = lv_obj_get_child_count(tile_12v);
        for (uint32_t ci = 0; ci < cc; ci++) {
            const lv_obj_t *ch = lv_obj_get_child(tile_12v, (int32_t)ci);
            if (lv_obj_get_width(ch) == 246 && lv_obj_get_height(ch) == 246) {
                dial_12v = ch;
                break;
            }
        }
        ASSERT_TRUE(dial_12v != NULL, "Found 246x246 12V dial widget");
        if (dial_12v != NULL) {
            lv_area_t dc;
            lv_obj_get_coords(dial_12v, &dc);
            float dcx = (dc.x1 + dc.x2) * 0.5f;
            float dcy = (dc.y1 + dc.y2) * 0.5f;
            int32_t dw = lv_area_get_width(&dc);
            int32_t dh = lv_area_get_height(&dc);
            float r_mid = 100.0f * ((float)(dw < dh ? dw : dh) / 292.0f);
            bool saw_dark = false;
            bool gap_then_red = false;
            bool saw_solid = false;
            for (int a10 = 1950; a10 <= 2070; a10 += 5) {
                float rad = ((float)a10 / 10.0f) * (3.14159265f / 180.0f);
                int px = (int)lroundf(dcx + r_mid * cosf(rad));
                int py = (int)lroundf(dcy + r_mid * sinf(rad));
                uint32_t rgb = g_fb[py * DEFENDER_DISP_HOR_RES + px];
                int r = (int)((rgb >> 16) & 0xFF);
                int g = (int)((rgb >> 8) & 0xFF);
                bool is_red = (r > 150 && g < 70);
                bool is_dark = (r < 60 && g < 60);
                if (is_red && !saw_dark) saw_solid = true;
                if (saw_solid && is_dark) saw_dark = true;
                if (saw_dark && is_red) gap_then_red = true;
            }
            ASSERT_TRUE(saw_solid && saw_dark && !gap_then_red,
                        "12V low transition must go directly from solid red to hollow outlined red (no gap/line)");
        }
    }

    /* 2. On Road — L663 Cold + Outlined-Red Warn + Solid-Red Alert + GPS Speed/GPS Heading + Unsaved Topbar */
    click_obj(defender_ui_test_get_gauge_tile(4));
    click_obj(defender_ui_test_get_picker_item(METRIC_GPS_SPEED_MPH));
    click_obj(defender_ui_test_get_gauge_tile(5));
    click_obj(defender_ui_test_get_picker_item(METRIC_GPS_HEADING_DEG));
    defender_telemetry_t t = make_nominal_telemetry();
    t.metrics[METRIC_COOLANT_F] = 148.0f; /* Cold cyan zone */
    t.metrics[METRIC_OIL_TEMP_F] = 279.0f; /* Solid red Alert */
    t.metrics[METRIC_TRANS_TEMP_F] = 232.0f; /* Outlined red Caution */
    t.metrics[METRIC_BATT_12V] = 12.1f; /* Solid red Alert */
    t.metrics[METRIC_GPS_SPEED_MPH] = 70.0f; /* Exact 12 o'clock on dual-slope dial */
    t.metrics[METRIC_GPS_HEADING_DEG] = 45.0f;
    defender_ui_update(&t);
    tick_and_render(32);
    save_ppm("shot_02_onroad_l663_states.ppm");

    /* 3. Off Road — Steep Trail Climb */
    reset_ui();
    click_obj(defender_ui_test_get_nav_tab(1));
    t = make_nominal_telemetry();
    t.pitch_deg = 25.0f;
    t.roll_deg  = -27.0f;
    t.heading_deg = 38.0f;
    t.metrics[METRIC_COOLANT_F] = 234.0f;
    t.metrics[METRIC_TRANS_TEMP_F] = 252.0f;
    t.metrics[METRIC_OIL_TEMP_F] = 248.0f;
    t.metrics[METRIC_GPS_SPEED_MPH] = 14.0f;
    t.metrics[METRIC_GPS_HEADING_DEG] = 41.0f;
    defender_ui_update(&t);
    tick_and_render(32);
    save_ppm("shot_03_offroad_trail.ppm");

    /* 4. Diagnostics — Dirty threshold + DTC + 48V MHEV row + OTA Safety Modal */
    reset_ui();
    click_obj(defender_ui_test_get_nav_tab(3));
    t = make_nominal_telemetry();
    t.dtc_count = 2;
    snprintf(t.dtc_codes[0], sizeof(t.dtc_codes[0]), "P0299");
    snprintf(t.dtc_descs[0], sizeof(t.dtc_descs[0]), "Turbo/Supercharger Underboost");
    snprintf(t.dtc_codes[1], sizeof(t.dtc_codes[1]), "U0100");
    snprintf(t.dtc_descs[1], sizeof(t.dtc_descs[1]), "Lost Comm With ECM/PCM");
    defender_ui_update(&t);
    click_obj(defender_ui_test_get_thresh_minus_btn(THRESH_COOLANT));
    tick_and_render(32);
    save_ppm("shot_04_diagnostics_clean.ppm");
    click_obj(defender_ui_test_get_btn_ota());
    tick_and_render(32);
    save_ppm("shot_05_diagnostics_ota.ppm");

    /* 6. Night Trail — Off Road */
    reset_ui();
    click_obj(defender_ui_test_get_night_btn());
    click_obj(defender_ui_test_get_nav_tab(1));
    t = make_nominal_telemetry();
    t.pitch_deg = 12.0f;
    t.roll_deg = -11.0f;
    t.heading_deg = 315.0f;
    defender_ui_update(&t);
    tick_and_render(32);
    save_ppm("shot_06_night_trail_offroad.ppm");

    /* 7. Chassis — Live 4-Corner TPMS, Air Springs, Ride Height, Drivetrain & 48V Health */
    reset_ui();
    click_obj(defender_ui_test_get_nav_tab(2));
    t = make_nominal_telemetry();
    t.gear_raw = 4; /* D4 */
    t.engine_torque_lbft = 185.0f;
    defender_ui_update(&t);
    tick_and_render(32);
    save_ppm("shot_07_chassis.ppm");

    /* 8. Chassis — Night Trail + Tire Caution/Alert + 4-LO + Off-Road + MHEV Watch */
    click_obj(defender_ui_test_get_night_btn());
    t.tire_psi[0] = 28.0f; /* FL Caution */
    t.tire_psi[2] = 21.5f; /* RL Critical */
    t.susp_height_raw = 0x02;
    t.terrain_mode_raw = 0x05;
    t.tcase_high_range = false;
    t.mhev_cell_max_mv = 3305;
    t.mhev_cell_min_mv = 3245;
    defender_ui_update(&t);
    tick_and_render(32);
    save_ppm("shot_09_chassis_night_alert.ppm");

    /* 9. On Road — Oil Pressure & Torque Converter dials active */
    reset_ui();
    click_obj(defender_ui_test_get_gauge_tile(4));
    click_obj(defender_ui_test_get_picker_item(METRIC_OIL_PRESSURE_PSI));
    click_obj(defender_ui_test_get_gauge_tile(5));
    click_obj(defender_ui_test_get_picker_item(METRIC_TQ_CONV_TEMP_F));
    t = make_nominal_telemetry();
    t.metrics[METRIC_OIL_PRESSURE_PSI] = 43.5f;
    t.metrics[METRIC_TQ_CONV_TEMP_F] = 208.0f;
    defender_ui_update(&t);
    tick_and_render(32);
    save_ppm("shot_08_oil_press_tqconv.ppm");

    /* 10. Off Road — Horizon Calibration Modal open (+2.5 UP / -1.5 L) */
    click_obj(defender_ui_test_get_nav_tab(1));
    t = make_nominal_telemetry();
    t.pitch_deg = 4.2f;
    t.roll_deg  = -1.8f;
    defender_ui_update(&t);
    click_obj(defender_ui_test_get_zero_btn());
    for (int k = 0; k < 5; k++) click_obj(defender_ui_test_get_level_plus_btn(0));
    for (int k = 0; k < 3; k++) click_obj(defender_ui_test_get_level_minus_btn(1));
    tick_and_render(32);
    save_ppm("shot_10_horizon_cal_modal.ppm");

    /* Verify non-blank framebuffer rendered */
    int non_zero = 0;
    for (int i = 0; i < DEFENDER_DISP_HOR_RES * DEFENDER_DISP_VER_RES; i += 97) {
        if ((g_fb[i] & 0x00FFFFFF) != 0) non_zero++;
    }
    ASSERT_TRUE(non_zero > 1000, "Framebuffer should contain rendered UI pixels");
}

int main(void) {
    lv_init();
    g_disp = lv_display_create(DEFENDER_DISP_HOR_RES, DEFENDER_DISP_VER_RES);
    lv_display_set_flush_cb(g_disp, headless_flush_cb);
    lv_display_set_buffers(g_disp, g_draw_buf, NULL, sizeof(g_draw_buf), LV_DISPLAY_RENDER_MODE_PARTIAL);

    g_indev = lv_indev_create();
    lv_indev_set_type(g_indev, LV_INDEV_TYPE_POINTER);
    lv_indev_set_display(g_indev, g_disp);
    lv_indev_set_read_cb(g_indev, headless_indev_read_cb);

    RUN_TEST(test_boot_defaults);
    RUN_TEST(test_metric_threshold_boundaries);
    RUN_TEST(test_onroad_badges_no_normal_clutter);
    RUN_TEST(test_navigation_tabs_swipe_and_modal_guard);
    RUN_TEST(test_clock_formats_and_single_tap_dark_override);
    RUN_TEST(test_onroad_batch_layout_save_revert_and_factory6);
    RUN_TEST(test_offroad_horizon_zero_level_and_gps_rules);
    RUN_TEST(test_diagnostics_thresholds_and_prefs_isolation);
    RUN_TEST(test_diagnostics_ota_and_compass_cal_modals);
    RUN_TEST(test_disconnected_and_invalid_sensor_fallbacks);
    RUN_TEST(test_logic_edge_cases_and_bounds);
    RUN_TEST(test_nvs_boot_null_callbacks_and_lifecycle);
    RUN_TEST(test_real_pointer_swipe_and_offroad_extremes);
    RUN_TEST(test_diagnostics_dtc_revert_ota_urls_and_repair_ble);
    RUN_TEST(test_chassis_and_mhev_health);
    RUN_TEST(test_render_visual_snapshots);

    defender_ui_deinit();
    printf("\n============================================\n");
    printf("DEFENDER LVGL UI TEST SUITE: %d passed, %d failed\n", g_pass, g_fail);
    printf("============================================\n");
    return (g_fail == 0) ? 0 : 1;
}
