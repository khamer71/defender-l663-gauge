#include <stdio.h>
#include <string.h>

#include "ble_obd.h"
#include "board_config.h"
#include "defender_ui.h"
#include "display_dsi.h"
#include "esp_log.h"
#include "esp_lvgl_port.h"
#include "esp_ota_ops.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "nvs_store.h"
#include "sensors_i2c.h"
#include "wifi_ota.h"

static const char *TAG = "defender_main";

static defender_telemetry_t s_telem;
static SemaphoreHandle_t s_telem_mtx = NULL;

/* ---- Defender UI Platform Callbacks ---- */

static void cb_save_thresholds(const defender_thresholds_t *thresholds) {
    nvs_store_save_thresholds(thresholds);
}

static void cb_save_display_prefs(const defender_display_prefs_t *prefs) {
    nvs_store_save_display_prefs(prefs);
}

static void cb_save_layout(const defender_layout_config_t *layout) {
    nvs_store_save_layout(layout);
}

static void cb_zero_level(float raw_pitch_deg, float raw_roll_deg) {
    nvs_store_save_imu_tare(raw_pitch_deg, raw_roll_deg);
    if (xSemaphoreTake(s_telem_mtx, pdMS_TO_TICKS(50)) == pdTRUE) {
        s_telem.pitch_zero_offset = raw_pitch_deg;
        s_telem.roll_zero_offset  = raw_roll_deg;
        xSemaphoreGive(s_telem_mtx);
    }
    ESP_LOGI(TAG, "Saved IMU mount level zero: pitch=%.2f roll=%.2f", raw_pitch_deg, raw_roll_deg);
}

static void cb_scan_dtcs(void) {
    ble_obd_request_dtc_scan();
}

static void cb_clear_dtcs(void) {
    ble_obd_request_dtc_clear();
}

static void cb_set_backlight_pct(uint8_t pct) {
    sensors_set_backlight_pct(pct);
}

static void cb_set_wifi_ota(bool enabled) {
    wifi_ota_set_enabled(enabled);
}

static void cb_start_compass_cal(void) {
    sensors_imu_start_compass_cal();
}

static void cb_save_compass_cal(void) {
    sensors_imu_save_compass_cal();
}

static void cb_forget_ble_bonds(void) {
    ble_obd_forget_bonds_and_repair();
}

/* ---- Background Sensor & UI Refresh Tasks ---- */

static void sensors_task(void *arg) {
    (void)arg;
    uint32_t tick = 0;
    defender_telemetry_t local;
    memset(&local, 0, sizeof(local));
    local.ambient_lux = 500.0f;

    while (1) {
        /* Poll all I2C devices into local struct WITHOUT holding s_telem_mtx,
           preventing 250 ms mutex contention with BLE disconnect or Zero Level callbacks. */
        bool imu_ok = sensors_poll_imu(&local);

        bool lux_ok = false;
        if ((tick % 5) == 0) {
            lux_ok = sensors_poll_lux(&local);
        }

        bool gps_ran = false;
        if ((tick % 10) == 0) {
            gps_ran = true;
            sensors_poll_gps(&local);
        }

        bool ota_active = wifi_ota_is_active();
        char ota_ssid[33];
        char ota_url[48];
        wifi_ota_get_ssid(ota_ssid, sizeof(ota_ssid));
        wifi_ota_get_url(ota_url, sizeof(ota_url));

        if (xSemaphoreTake(s_telem_mtx, pdMS_TO_TICKS(50)) == pdTRUE) {
            if (imu_ok || !local.imu_valid) {
                s_telem.pitch_deg        = local.pitch_deg;
                s_telem.roll_deg         = local.roll_deg;
                s_telem.heading_deg      = local.heading_deg;
                s_telem.mag_cal_accuracy = local.mag_cal_accuracy;
                s_telem.imu_valid        = local.imu_valid;
            }
            if (lux_ok) {
                s_telem.ambient_lux = local.ambient_lux;
            }
            if (gps_ran) {
                s_telem.gps_fix_valid  = local.gps_fix_valid;
                s_telem.gps_satellites = local.gps_satellites;
                s_telem.latitude_deg   = local.latitude_deg;
                s_telem.longitude_deg  = local.longitude_deg;
                s_telem.elevation_ft   = local.elevation_ft;
                s_telem.local_hour     = local.local_hour;
                s_telem.local_minute   = local.local_minute;
                s_telem.time_valid     = local.time_valid;
                s_telem.metrics[METRIC_GPS_SPEED_MPH]        = local.metrics[METRIC_GPS_SPEED_MPH];
                s_telem.metric_valid[METRIC_GPS_SPEED_MPH]   = local.metric_valid[METRIC_GPS_SPEED_MPH];
                s_telem.metrics[METRIC_GPS_HEADING_DEG]      = local.metrics[METRIC_GPS_HEADING_DEG];
                s_telem.metric_valid[METRIC_GPS_HEADING_DEG] = local.metric_valid[METRIC_GPS_HEADING_DEG];
            }
            s_telem.ota_active = ota_active;
            snprintf(s_telem.ota_ssid, sizeof(s_telem.ota_ssid), "%s", ota_ssid);
            snprintf(s_telem.ota_url, sizeof(s_telem.ota_url), "%s", ota_url);
            xSemaphoreGive(s_telem_mtx);
        }
        tick++;
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}

static void ui_update_task(void *arg) {
    (void)arg;
    static defender_telemetry_t snap; /* Static keeps ~740 B off task stack */

    while (1) {
        if (xSemaphoreTake(s_telem_mtx, pdMS_TO_TICKS(20)) == pdTRUE) {
            snap = s_telem;
            xSemaphoreGive(s_telem_mtx);

            if (lvgl_port_lock(50)) {
                defender_ui_update(&snap);
                lvgl_port_unlock();
            }
        }
        vTaskDelay(pdMS_TO_TICKS(50)); /* 20 Hz UI telemetry refresh */
    }
}

void app_main(void) {
    ESP_LOGI(TAG, "Booting Defender L663 Touch Gauge (ESP32-P4-WIFI6-DB-M + 8-DSI-TOUCH-A)");

    memset(&s_telem, 0, sizeof(s_telem));
    s_telem.ambient_lux = 500.0f; /* Safe daylight fallback if VEML7700 not attached */
    s_telem_mtx = xSemaphoreCreateMutex();
    ESP_ERROR_CHECK(s_telem_mtx ? ESP_OK : ESP_ERR_NO_MEM);

    /* 1. NVS persistence */
    ESP_ERROR_CHECK(nvs_store_init());
    defender_thresholds_t thresholds;
    defender_display_prefs_t prefs;
    defender_layout_config_t layout;
    defender_imu_tare_t imu_tare;
    nvs_store_load_thresholds(&thresholds);
    nvs_store_load_display_prefs(&prefs);
    nvs_store_load_layout(&layout);
    nvs_store_load_imu_tare(&imu_tare);
    s_telem.pitch_zero_offset = imu_tare.pitch_zero_offset;
    s_telem.roll_zero_offset  = imu_tare.roll_zero_offset;

    /* 2. Shared I2C bus (backlight 0x45, VEML7700 0x10, BNO085 0x4A, u-blox NEO-M9N 0x42) */
    ESP_ERROR_CHECK(sensors_i2c_init());

    /* 3. Waveshare 8-DSI-TOUCH-A (JD9365 1280x800 landscape + GT911 touch + LVGL v9) */
    lv_display_t *disp = NULL;
    ESP_ERROR_CHECK(display_dsi_init(sensors_get_i2c_bus(), &disp));

    /* 4. Mount shared ../ui/ Defender LVGL interface */
    const defender_ui_callbacks_t cbs = {
        .on_save_thresholds    = cb_save_thresholds,
        .on_save_display_prefs = cb_save_display_prefs,
        .on_save_layout        = cb_save_layout,
        .on_zero_level         = cb_zero_level,
        .on_scan_dtcs          = cb_scan_dtcs,
        .on_clear_dtcs         = cb_clear_dtcs,
        .on_set_backlight_pct  = cb_set_backlight_pct,
        .on_set_wifi_ota       = cb_set_wifi_ota,
        .on_start_compass_cal  = cb_start_compass_cal,
        .on_save_compass_cal   = cb_save_compass_cal,
        .on_forget_ble_bonds   = cb_forget_ble_bonds,
    };

    if (lvgl_port_lock(0)) {
        defender_ui_init(&thresholds, &prefs, &layout, &cbs);
        defender_ui_update(&s_telem);
        lvgl_port_unlock();
    }

    /* 5. Start NimBLE OBDLink CX client + sensor & UI refresh tasks */
    ESP_ERROR_CHECK(ble_obd_start(&s_telem, s_telem_mtx));
    ESP_ERROR_CHECK(xTaskCreate(sensors_task,   "sensors",   6144, NULL, 5, NULL) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
    ESP_ERROR_CHECK(xTaskCreate(ui_update_task, "ui_update", 8192, NULL, 4, NULL) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);

    /* 6. Confirm boot succeeded to cancel OTA rollback protection */
    esp_ota_mark_app_valid_cancel_rollback();

    ESP_LOGI(TAG, "Defender L663 Gauge ready (Wi-Fi OTA OFF at boot)");
}
