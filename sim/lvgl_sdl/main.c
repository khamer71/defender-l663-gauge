#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "lvgl.h"
#include "src/drivers/windows/lv_windows_display.h"
#include "src/drivers/windows/lv_windows_input.h"

#include "defender_ui.h"
#include "defender_logic.h"

static defender_telemetry_t g_telem;
static const bool g_animate = true;
static float g_sim_t = 0.0f;
static int g_ble_repair_ticks = 0;

static void on_save_thresholds(const defender_thresholds_t *t) {
    printf("[SIM] Saved thresholds: coolant=%.0f oil=%.0f trans=%.0f 12v=%.1f roll=%.0f pitch=%.0f\n",
           t->coolant_alert_f, t->oil_alert_f, t->trans_alert_f,
           t->batt_low_alert_v, t->roll_alert_deg, t->pitch_alert_deg);
}
static void on_save_display_prefs(const defender_display_prefs_t *p) {
    printf("[SIM] Saved display prefs: autodim=%d 24h=%d\n",
           p->auto_dim_enabled, p->clock_24h);
}
static void on_save_layout(const defender_layout_config_t *l) {
    printf("[SIM] Saved On Road layout: [%d %d %d %d %d %d]\n",
           l->slots[0], l->slots[1], l->slots[2], l->slots[3], l->slots[4], l->slots[5]);
}
static void on_zero_level(float rp, float rr) {
    g_telem.pitch_zero_offset = rp;
    g_telem.roll_zero_offset  = rr;
    printf("[SIM] Zeroed IMU level at raw pitch=%.1f roll=%.1f\n", rp, rr);
}
static void on_scan_dtcs(void) {
    printf("[SIM] Scanning DTCs...\n");
    g_telem.dtc_scan_in_progress = false;
    g_telem.dtc_count = 1;
    snprintf(g_telem.dtc_codes[0], sizeof(g_telem.dtc_codes[0]), "P0299");
    snprintf(g_telem.dtc_descs[0], sizeof(g_telem.dtc_descs[0]), "Turbo/Supercharger Underboost (Sim)");
}
static void on_clear_dtcs(void) {
    printf("[SIM] Cleared DTCs\n");
    g_telem.dtc_count = 0;
}
static void on_set_backlight_pct(uint8_t pct) {
    printf("[SIM] Backlight PWM -> %u%%\n", (unsigned)pct);
}
static void on_set_wifi_ota(bool en) {
    g_telem.ota_active = en;
    if (en) {
        snprintf(g_telem.ota_ssid, sizeof(g_telem.ota_ssid), "Defender-L663-OTA");
        snprintf(g_telem.ota_url, sizeof(g_telem.ota_url), "http://192.168.4.1/ota");
    } else {
        g_telem.ota_ssid[0] = '\0';
        g_telem.ota_url[0]  = '\0';
    }
    printf("[SIM] Wi-Fi 6 OTA -> %s\n", en ? "ON" : "OFF");
}
static void on_start_compass_cal(void) { printf("[SIM] BNO085 Compass calibration started\n"); }
static void on_save_compass_cal(void)  { printf("[SIM] BNO085 Compass calibration saved (3/3)\n"); }
static void on_forget_ble_bonds(void) {
    printf("[SIM] Cleared BLE bond store; scanning for OBDLink CX...\n");
    g_telem.obd_connected = false;
    g_telem.dtc_scan_in_progress = false;
    g_ble_repair_ticks = 36; /* Reconnect after ~1.8s at 20 Hz */
}

static void init_sim_telemetry(void) {
    memset(&g_telem, 0, sizeof(g_telem));
    for (int i = 0; i < METRIC_COUNT; i++) g_telem.metric_valid[i] = true;
    g_telem.metrics[METRIC_COOLANT_F]       = 204.0f;
    g_telem.metrics[METRIC_OIL_TEMP_F]      = 215.0f;
    g_telem.metrics[METRIC_TRANS_TEMP_F]    = 192.0f;
    g_telem.metrics[METRIC_BATT_12V]        = 14.2f;
    g_telem.metrics[METRIC_BOOST_PSI]       = 6.4f;
    g_telem.metrics[METRIC_IAT_F]           = 92.0f;
    g_telem.metrics[METRIC_ENGINE_LOAD_PCT] = 34.0f;
    g_telem.metrics[METRIC_MHEV_SOC_PCT]    = 72.0f;
    g_telem.metrics[METRIC_GPS_SPEED_MPH]   = 42.0f;
    g_telem.metrics[METRIC_GPS_HEADING_DEG] = 318.0f;
    g_telem.metrics[METRIC_TQ_CONV_TEMP_F]  = 208.0f;
    g_telem.metrics[METRIC_OIL_PRESSURE_PSI]= 44.0f;
    g_telem.obd_connected = true;

    /* Realistic Defender L663 P400 Chassis & 48V MHEV telemetry */
    const float kTirePsi[4] = { 46.8f, 47.0f, 40.8f, 41.0f };
    const float kTireTmp[4] = { 68.0f, 68.0f, 65.0f, 66.0f };
    const float kAirPsi[4]  = { 32.0f, 32.2f, 30.8f, 30.6f };
    for (int i = 0; i < 4; i++) {
        g_telem.tire_psi[i] = kTirePsi[i];
        g_telem.tire_psi_valid[i] = true;
        g_telem.tire_temp_f[i] = kTireTmp[i];
        g_telem.tire_temp_valid[i] = true;
        g_telem.air_spring_psi[i] = kAirPsi[i];
        g_telem.air_spring_valid[i] = true;
        g_telem.wheel_speed_mph[i] = 42.0f;
    }
    g_telem.wheel_speed_valid = true;
    g_telem.spare_tire_psi = 45.0f;
    g_telem.spare_tire_valid = true;
    g_telem.susp_height_raw = 0x04;
    g_telem.susp_height_valid = true;
    g_telem.terrain_mode_raw = 0x00;
    g_telem.terrain_mode_valid = true;
    g_telem.gear_raw = 4;
    g_telem.gear_valid = true;
    g_telem.tcase_high_range = true;
    g_telem.tcase_valid = true;
    g_telem.engine_torque_lbft = 185.0f;
    g_telem.engine_torque_valid = true;
    g_telem.mhev_pack_v = 45.52f;
    g_telem.mhev_pack_v_valid = true;
    g_telem.mhev_cell_max_mv = 3249;
    g_telem.mhev_cell_min_mv = 3245;
    g_telem.mhev_cells_valid = true;
    g_telem.mhev_temp_max_f = 75.2f;
    g_telem.mhev_temp_min_f = 71.6f;
    g_telem.mhev_temp_valid = true;

    g_telem.pitch_deg = 4.0f;
    g_telem.roll_deg  = -3.0f;
    g_telem.heading_deg = 315.0f;
    g_telem.mag_cal_accuracy = 3;
    g_telem.imu_valid = true;

    g_telem.latitude_deg  = 37.7749;
    g_telem.longitude_deg = -122.4194;
    g_telem.elevation_ft  = 4820.0f;
    g_telem.gps_satellites = 11;
    g_telem.gps_fix_valid  = true;

    g_telem.ambient_lux = 450.0f;
    g_telem.time_valid  = true;
    g_telem.ota_active  = false;
    g_telem.ota_ssid[0] = '\0';
    g_telem.ota_url[0]  = '\0';
}

static void sim_timer_cb(lv_timer_t *timer) {
    (void)timer;
    time_t now = time(NULL);
    const struct tm *lt = localtime(&now);
    if (lt) {
        g_telem.local_hour   = (uint8_t)lt->tm_hour;
        g_telem.local_minute = (uint8_t)lt->tm_min;
        g_telem.time_valid   = true;
    }
    if (g_ble_repair_ticks > 0) {
        g_ble_repair_ticks--;
        if (g_ble_repair_ticks == 0) {
            g_telem.obd_connected = true;
            printf("[SIM] OBDLink CX re-paired and connected\n");
        }
    }
    if (g_animate) {
        g_sim_t += 0.05f;
        g_telem.metrics[METRIC_BOOST_PSI]       = 7.0f + sinf(g_sim_t * 1.3f) * 8.5f;
        g_telem.metrics[METRIC_ENGINE_LOAD_PCT] = 42.0f + sinf(g_sim_t * 0.9f) * 28.0f;
        g_telem.metrics[METRIC_COOLANT_F]       = 208.0f + sinf(g_sim_t * 0.3f) * 18.0f;
        g_telem.metrics[METRIC_OIL_TEMP_F]      = 222.0f + sinf(g_sim_t * 0.25f) * 20.0f;
        g_telem.pitch_deg                       = sinf(g_sim_t * 0.6f) * 18.0f;
        g_telem.roll_deg                        = cosf(g_sim_t * 0.45f) * 16.0f;
        g_telem.heading_deg                     = fmodf(g_telem.heading_deg + 0.6f, 360.0f);
        g_telem.metrics[METRIC_GPS_HEADING_DEG] = fmodf(g_telem.heading_deg + 3.0f, 360.0f);
        g_telem.metrics[METRIC_GPS_SPEED_MPH]   = 35.0f + sinf(g_sim_t * 0.4f) * 25.0f;
        g_telem.metrics[METRIC_OIL_PRESSURE_PSI]= 42.0f + sinf(g_sim_t * 0.7f) * 14.0f;
        for (int i = 0; i < 4; i++) {
            g_telem.wheel_speed_mph[i] = g_telem.metrics[METRIC_GPS_SPEED_MPH];
        }
    }
    defender_ui_update(&g_telem);
}

int main(void) {
    lv_init();
    lv_display_t *disp = lv_windows_create_display(
        L"Defender L663 P400 Native LVGL Simulator (1280x800)",
        DEFENDER_DISP_HOR_RES, DEFENDER_DISP_VER_RES,
        100, false, true);
    if (!disp) {
        fprintf(stderr, "Failed to create LVGL Windows display\n");
        return 1;
    }
    lv_windows_acquire_pointer_indev(disp);

    init_sim_telemetry();
    defender_ui_callbacks_t cb = {
        .on_save_thresholds    = on_save_thresholds,
        .on_save_display_prefs = on_save_display_prefs,
        .on_save_layout        = on_save_layout,
        .on_zero_level         = on_zero_level,
        .on_scan_dtcs          = on_scan_dtcs,
        .on_clear_dtcs         = on_clear_dtcs,
        .on_set_backlight_pct  = on_set_backlight_pct,
        .on_set_wifi_ota       = on_set_wifi_ota,
        .on_start_compass_cal  = on_start_compass_cal,
        .on_save_compass_cal   = on_save_compass_cal,
        .on_forget_ble_bonds   = on_forget_ble_bonds
    };
    defender_ui_init(NULL, NULL, NULL, &cb);
    defender_ui_update(&g_telem);

    lv_timer_create(sim_timer_cb, 50, NULL);

    HWND hwnd = lv_windows_get_display_window_handle(disp);
    while (IsWindow(hwnd)) {
        uint32_t delay = lv_timer_handler();
        if (delay > 16) delay = 16;
        Sleep(delay > 0 ? delay : 1);
    }
    defender_ui_deinit();
    return 0;
}
