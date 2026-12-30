#pragma once

#include "telemetry.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Screen dimensions for 8.0" 1280x800 landscape panel */
#define DEFENDER_DISP_HOR_RES 1280
#define DEFENDER_DISP_VER_RES 800

/* Callbacks implemented by the host platform (ESP32-P4 NVS/BLE/IMU/Wi-Fi or PC Simulator/Tests) */
typedef struct {
    void (*on_save_thresholds)(const defender_thresholds_t *thresholds);
    void (*on_save_display_prefs)(const defender_display_prefs_t *prefs);
    void (*on_save_layout)(const defender_layout_config_t *layout);
    /* Receives RAW (un-zeroed) IMU pitch_deg and roll_deg to persist as mount tare offsets */
    void (*on_zero_level)(float raw_pitch_deg, float raw_roll_deg);
    void (*on_scan_dtcs)(void);
    void (*on_clear_dtcs)(void);
    void (*on_set_backlight_pct)(uint8_t pct);
    void (*on_set_wifi_ota)(bool enabled);
    void (*on_start_compass_cal)(void);
    void (*on_save_compass_cal)(void);
    void (*on_forget_ble_bonds)(void);
} defender_ui_callbacks_t;

void defender_ui_init(const defender_thresholds_t *initial_thresholds,
                      const defender_display_prefs_t *initial_prefs,
                      const defender_layout_config_t *initial_layout,
                      const defender_ui_callbacks_t *callbacks);

void defender_ui_update(const defender_telemetry_t *telemetry);

void defender_ui_deinit(void);

#ifdef __cplusplus
}
#endif
