#pragma once

#include "esp_err.h"
#include "telemetry.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    float pitch_zero_offset;
    float roll_zero_offset;
} defender_imu_tare_t;

esp_err_t nvs_store_init(void);

void nvs_store_load_thresholds(defender_thresholds_t *out);
esp_err_t nvs_store_save_thresholds(const defender_thresholds_t *in);

void nvs_store_load_display_prefs(defender_display_prefs_t *out);
esp_err_t nvs_store_save_display_prefs(const defender_display_prefs_t *in);

void nvs_store_load_layout(defender_layout_config_t *out);
esp_err_t nvs_store_save_layout(const defender_layout_config_t *in);

void nvs_store_load_imu_tare(defender_imu_tare_t *out);
esp_err_t nvs_store_save_imu_tare(float pitch_zero_offset, float roll_zero_offset);

#ifdef __cplusplus
}
#endif
