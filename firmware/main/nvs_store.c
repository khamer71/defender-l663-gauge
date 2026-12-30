#include "nvs_store.h"

#include "esp_log.h"
#include "nvs.h"
#include "nvs_flash.h"

static const char *TAG = "nvs_store";
static const char *NVS_NS = "defender";

esp_err_t nvs_store_init(void) {
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGW(TAG, "Erasing NVS partition after version/space mismatch");
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    return err;
}

static bool read_blob(const char *key, void *dst, size_t expected_size) {
    nvs_handle_t h;
    if (nvs_open(NVS_NS, NVS_READONLY, &h) != ESP_OK) return false;
    size_t len = expected_size;
    esp_err_t err = nvs_get_blob(h, key, dst, &len);
    nvs_close(h);
    return (err == ESP_OK && len == expected_size);
}

static esp_err_t write_blob(const char *key, const void *src, size_t size) {
    nvs_handle_t h;
    esp_err_t err = nvs_open(NVS_NS, NVS_READWRITE, &h);
    if (err != ESP_OK) return err;
    err = nvs_set_blob(h, key, src, size);
    if (err == ESP_OK) err = nvs_commit(h);
    nvs_close(h);
    return err;
}

void nvs_store_load_thresholds(defender_thresholds_t *out) {
    if (!out) return;
    *out = defender_default_thresholds();
    defender_thresholds_t saved;
    if (read_blob("thresholds", &saved, sizeof(saved))) {
        *out = saved;
        ESP_LOGI(TAG, "Loaded thresholds from NVS (Coolant %.0fF, Oil %.0fF, Trans %.0fF)",
                 out->coolant_alert_f, out->oil_alert_f, out->trans_alert_f);
    }
}

esp_err_t nvs_store_save_thresholds(const defender_thresholds_t *in) {
    if (!in) return ESP_ERR_INVALID_ARG;
    return write_blob("thresholds", in, sizeof(*in));
}

void nvs_store_load_display_prefs(defender_display_prefs_t *out) {
    if (!out) return;
    *out = defender_default_display_prefs();
    defender_display_prefs_t saved;
    if (read_blob("disp_prefs", &saved, sizeof(saved))) {
        *out = saved;
        ESP_LOGI(TAG, "Loaded display prefs from NVS (cb=%d, auto_dim=%d, 24h=%d)",
                 out->colorblind_palette, out->auto_dim_enabled, out->clock_24h);
    }
}

esp_err_t nvs_store_save_display_prefs(const defender_display_prefs_t *in) {
    if (!in) return ESP_ERR_INVALID_ARG;
    return write_blob("disp_prefs", in, sizeof(*in));
}

void nvs_store_load_layout(defender_layout_config_t *out) {
    if (!out) return;
    *out = defender_default_layout();
    defender_layout_config_t saved;
    if (read_blob("layout", &saved, sizeof(saved))) {
        bool valid = true;
        for (int i = 0; i < DEFENDER_ONROAD_SLOT_COUNT; i++) {
            if (saved.slots[i] >= METRIC_COUNT) {
                valid = false;
                break;
            }
        }
        if (valid) {
            *out = saved;
            ESP_LOGI(TAG, "Loaded 6-slot On Road layout from NVS");
        }
    }
}

esp_err_t nvs_store_save_layout(const defender_layout_config_t *in) {
    if (!in) return ESP_ERR_INVALID_ARG;
    return write_blob("layout", in, sizeof(*in));
}

void nvs_store_load_imu_tare(defender_imu_tare_t *out) {
    if (!out) return;
    out->pitch_zero_offset = 0.0f;
    out->roll_zero_offset = 0.0f;
    defender_imu_tare_t saved;
    if (read_blob("imu_tare", &saved, sizeof(saved))) {
        *out = saved;
        ESP_LOGI(TAG, "Loaded IMU mount zero offsets: pitch=%.2f roll=%.2f",
                 out->pitch_zero_offset, out->roll_zero_offset);
    }
}

esp_err_t nvs_store_save_imu_tare(float pitch_zero_offset, float roll_zero_offset) {
    defender_imu_tare_t tare = {
        .pitch_zero_offset = pitch_zero_offset,
        .roll_zero_offset  = roll_zero_offset
    };
    return write_blob("imu_tare", &tare, sizeof(tare));
}
