#include <stdio.h>
#include <string.h>

#include "ble_obd.h"
#include "board_config.h"
#include "defender_ui.h"
#include "display_dsi.h"
#include "esp_log.h"
#include "esp_lvgl_port.h"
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

/* ---- Background Sensor & UI Refresh Tasks ---- */

static void sensors_task(void *arg) {
    (void)arg;
    uint32_t tick = 0;

    while (1) {
        if (xSemaphoreTake(s_telem_mtx, pdMS_TO_TICKS(20)) == pdTRUE) {
            /* 20 Hz BNO085 9-DOF Pitch / Roll / Compass */
            sensors_poll_imu(&s_telem);

            /* 4 Hz VEML7700 Ambient Lux */
            if ((tick % 5) == 0) {
                sensors_poll_lux(&s_telem);
            }

            /* 2 Hz u-blox M10 GPS DDC NMEA stream */
            if ((tick % 10) == 0) {
                sensors_poll_gps(&s_telem);
            }

            /* Sync Wi-Fi 6 OTA status/URL */
            s_telem.ota_active = wifi_ota_is_active();
            wifi_ota_get_url(s_telem.ota_url, sizeof(s_telem.ota_url));

            xSemaphoreGive(s_telem_mtx);
        }
        tick++;
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}

static void ui_update_task(void *arg) {
    (void)arg;
    defender_telemetry_t snap;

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
    ESP_LOGI(TAG, "Booting Defender L663 Touch Gauge (ESP32-P4-WIFI6-M + 8-DSI-TOUCH-A)");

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

    /* 2. Shared I2C bus (backlight 0x45, VEML7700 0x10, BNO085 0x4A, u-blox M10 0x42) */
    ESP_ERROR_CHECK(sensors_i2c_init());

    /* 3. Waveshare 8-DSI-TOUCH-A (JD9365 1280x800 landscape + GT911 touch + LVGL v9) */
    lv_display_t *disp = NULL;
    ESP_ERROR_CHECK(display_dsi_init(sensors_get_i2c_bus(), &disp));

    /* 4. Mount shared ../ui/ Defender LVGL interface */
    const defender_ui_callbacks_t cbs = {
        .on_save_thresholds   = cb_save_thresholds,
        .on_save_display_prefs = cb_save_display_prefs,
        .on_save_layout       = cb_save_layout,
        .on_zero_level        = cb_zero_level,
        .on_scan_dtcs         = cb_scan_dtcs,
        .on_clear_dtcs        = cb_clear_dtcs,
        .on_set_backlight_pct = cb_set_backlight_pct,
        .on_set_wifi_ota      = cb_set_wifi_ota,
        .on_start_compass_cal = cb_start_compass_cal,
        .on_save_compass_cal  = cb_save_compass_cal,
    };

    if (lvgl_port_lock(0)) {
        defender_ui_init(&thresholds, &prefs, &layout, &cbs);
        defender_ui_update(&s_telem);
        lvgl_port_unlock();
    }

    /* 5. Start NimBLE OBDLink CX client + sensor & UI refresh tasks */
    ESP_ERROR_CHECK(ble_obd_start(&s_telem, s_telem_mtx));
    xTaskCreate(sensors_task,   "sensors",   4096, NULL, 5, NULL);
    xTaskCreate(ui_update_task, "ui_update", 4096, NULL, 4, NULL);

    ESP_LOGI(TAG, "Defender L663 Gauge ready (Wi-Fi OTA OFF at boot)");
}
