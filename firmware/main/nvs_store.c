#include "nvs_store.h"

#include <math.h>

#include "defender_logic.h"
#include "esp_log.h"
#include "nvs.h"
#include "nvs_flash.h"

static const char *TAG = "nvs_store";
static const char *NVS_NS = "defender";

#define NVS_BLOB_MAGIC   0x44454631UL /* "DEF1" */
#define NVS_BLOB_VERSION 1U

typedef struct {
    uint32_t magic;
    uint32_t version;
    defender_thresholds_t payload;
} nvs_thresholds_blob_t;

typedef struct {
    uint32_t magic;
    uint32_t version;
    defender_display_prefs_t payload;
} nvs_prefs_blob_t;

typedef struct {
    uint32_t magic;
    uint32_t version;
    defender_layout_config_t payload;
} nvs_layout_blob_t;

typedef struct {
    uint32_t magic;
    uint32_t version;
    defender_imu_tare_t payload;
} nvs_tare_blob_t;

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

static bool thresh_in_range(defender_thresh_id_t id, float v) {
    if (!isfinite(v)) return false;
    const defender_thresh_meta_t *m = defender_get_thresh_meta(id);
    return v >= m->min_bound && v <= m->max_bound;
}

void nvs_store_load_thresholds(defender_thresholds_t *out) {
    if (!out) return;
    *out = defender_default_thresholds();
    nvs_thresholds_blob_t blob;
    if (read_blob("thresholds", &blob, sizeof(blob)) &&
        blob.magic == NVS_BLOB_MAGIC && blob.version == NVS_BLOB_VERSION) {
        const defender_thresholds_t *s = &blob.payload;
        if (thresh_in_range(THRESH_COOLANT,  s->coolant_alert_f) &&
            thresh_in_range(THRESH_OIL,      s->oil_alert_f) &&
            thresh_in_range(THRESH_TRANS,    s->trans_alert_f) &&
            thresh_in_range(THRESH_VOLT_LOW, s->batt_low_alert_v) &&
            thresh_in_range(THRESH_ROLL,     s->roll_alert_deg) &&
            thresh_in_range(THRESH_PITCH,    s->pitch_alert_deg)) {
            *out = *s;
            ESP_LOGI(TAG, "Loaded thresholds from NVS (Coolant %.0fF, Oil %.0fF, Trans %.0fF)",
                     out->coolant_alert_f, out->oil_alert_f, out->trans_alert_f);
        } else {
            ESP_LOGW(TAG, "Discarding out-of-range thresholds blob in NVS; using defaults");
        }
    }
}

esp_err_t nvs_store_save_thresholds(const defender_thresholds_t *in) {
    if (!in) return ESP_ERR_INVALID_ARG;
    nvs_thresholds_blob_t blob = {
        .magic   = NVS_BLOB_MAGIC,
        .version = NVS_BLOB_VERSION,
        .payload = *in,
    };
    return write_blob("thresholds", &blob, sizeof(blob));
}

void nvs_store_load_display_prefs(defender_display_prefs_t *out) {
    if (!out) return;
    *out = defender_default_display_prefs();
    nvs_prefs_blob_t blob;
    if (read_blob("disp_prefs", &blob, sizeof(blob)) &&
        blob.magic == NVS_BLOB_MAGIC && blob.version == NVS_BLOB_VERSION) {
        const defender_display_prefs_t *s = &blob.payload;
        if (isfinite(s->lux_night_threshold) &&
            s->lux_night_threshold >= 1.0f && s->lux_night_threshold <= 10000.0f) {
            *out = *s;
            ESP_LOGI(TAG, "Loaded display prefs from NVS (auto_dim=%d, 24h=%d)",
                     out->auto_dim_enabled, out->clock_24h);
        } else {
            ESP_LOGW(TAG, "Discarding invalid display prefs blob in NVS; using defaults");
        }
    }
}

esp_err_t nvs_store_save_display_prefs(const defender_display_prefs_t *in) {
    if (!in) return ESP_ERR_INVALID_ARG;
    nvs_prefs_blob_t blob = {
        .magic   = NVS_BLOB_MAGIC,
        .version = NVS_BLOB_VERSION,
        .payload = *in,
    };
    return write_blob("disp_prefs", &blob, sizeof(blob));
}

void nvs_store_load_layout(defender_layout_config_t *out) {
    if (!out) return;
    *out = defender_default_layout();
    nvs_layout_blob_t blob;
    if (read_blob("layout", &blob, sizeof(blob)) &&
        blob.magic == NVS_BLOB_MAGIC && blob.version == NVS_BLOB_VERSION) {
        bool valid = true;
        for (int i = 0; i < DEFENDER_ONROAD_SLOT_COUNT; i++) {
            if ((unsigned)blob.payload.slots[i] >= METRIC_COUNT) {
                valid = false;
                break;
            }
        }
        if (valid) {
            *out = blob.payload;
            ESP_LOGI(TAG, "Loaded 6-slot On Road layout from NVS");
        } else {
            ESP_LOGW(TAG, "Discarding invalid layout blob in NVS; using defaults");
        }
    }
}

esp_err_t nvs_store_save_layout(const defender_layout_config_t *in) {
    if (!in) return ESP_ERR_INVALID_ARG;
    nvs_layout_blob_t blob = {
        .magic   = NVS_BLOB_MAGIC,
        .version = NVS_BLOB_VERSION,
        .payload = *in,
    };
    return write_blob("layout", &blob, sizeof(blob));
}

void nvs_store_load_imu_tare(defender_imu_tare_t *out) {
    if (!out) return;
    out->pitch_zero_offset = 0.0f;
    out->roll_zero_offset = 0.0f;
    nvs_tare_blob_t blob;
    if (read_blob("imu_tare", &blob, sizeof(blob)) &&
        blob.magic == NVS_BLOB_MAGIC && blob.version == NVS_BLOB_VERSION) {
        const defender_imu_tare_t *s = &blob.payload;
        if (isfinite(s->pitch_zero_offset) && isfinite(s->roll_zero_offset) &&
            fabsf(s->pitch_zero_offset) <= 45.0f && fabsf(s->roll_zero_offset) <= 45.0f) {
            *out = *s;
            ESP_LOGI(TAG, "Loaded IMU mount zero offsets: pitch=%.2f roll=%.2f",
                     out->pitch_zero_offset, out->roll_zero_offset);
        } else {
            ESP_LOGW(TAG, "Discarding out-of-range IMU tare blob in NVS; using 0/0");
        }
    }
}

esp_err_t nvs_store_save_imu_tare(float pitch_zero_offset, float roll_zero_offset) {
    if (!isfinite(pitch_zero_offset) || !isfinite(roll_zero_offset) ||
        fabsf(pitch_zero_offset) > 45.0f || fabsf(roll_zero_offset) > 45.0f) {
        return ESP_ERR_INVALID_ARG;
    }
    nvs_tare_blob_t blob = {
        .magic   = NVS_BLOB_MAGIC,
        .version = NVS_BLOB_VERSION,
        .payload = {
            .pitch_zero_offset = pitch_zero_offset,
            .roll_zero_offset  = roll_zero_offset,
        },
    };
    return write_blob("imu_tare", &blob, sizeof(blob));
}
