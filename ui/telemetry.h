#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define DEFENDER_ONROAD_SLOT_COUNT 6
#define DEFENDER_MAX_DTCS          8

typedef enum {
    METRIC_COOLANT_F = 0,
    METRIC_OIL_TEMP_F,
    METRIC_TRANS_TEMP_F,
    METRIC_BATT_12V,
    METRIC_BOOST_PSI,
    METRIC_IAT_F,
    METRIC_ENGINE_LOAD_PCT,
    METRIC_MHEV_SOC_PCT,
    METRIC_GPS_SPEED_MPH,
    METRIC_GPS_HEADING_DEG,
    METRIC_COUNT
} defender_metric_id_t;

typedef enum {
    ALERT_NORMAL = 0,
    ALERT_CAUTION,
    ALERT_CRITICAL
} defender_alert_level_t;

/* Deferred-save warning alert thresholds (persisted only on explicit MAKE DEFAULT / RESTORE FACTORY) */
typedef struct {
    float coolant_alert_f;     /* Danger: 248 F (derived Caution = alert - 18 F -> 230 F) */
    float oil_alert_f;         /* Danger: 275 F (derived Caution = alert - 35 F -> 240 F) */
    float trans_alert_f;       /* Danger: 250 F (derived Caution = alert - 25 F -> 225 F) */
    float batt_low_alert_v;    /* Danger: 12.2 V (derived Low Caution = alert + 0.4 V -> 12.6 V; High Caution 14.8 V; High Danger 15.0 V) */
    float roll_alert_deg;      /* Danger: 30.0 deg (derived Caution = alert - 6 deg -> 24 deg) */
    float pitch_alert_deg;     /* Danger: 30.0 deg (derived Caution = alert - 6 deg -> 24 deg) */
} defender_thresholds_t;

/* Immediate-save display preferences (persisted immediately on Diagnostics toggle tap) */
typedef struct {
    float lux_night_threshold; /* Default: 80.0 lx */
    bool  colorblind_palette;  /* false = Defender Green (default), true = Color-Blind Safe */
    bool  auto_dim_enabled;    /* false = OFF (default), true = ON (VEML7700) */
    bool  clock_24h;           /* false = 12-Hour (default), true = 24-Hour */
} defender_display_prefs_t;

/* Persisted On Road 6-gauge slot layout (persisted only on explicit SAVE DEFAULT / FACTORY 6) */
typedef struct {
    defender_metric_id_t slots[DEFENDER_ONROAD_SLOT_COUNT];
} defender_layout_config_t;

typedef struct {
    /* All 10 metrics in US Imperial units (single source of truth, including GPS Speed & GPS Heading) */
    float metrics[METRIC_COUNT];
    bool  metric_valid[METRIC_COUNT];
    bool  obd_connected;

    /* BNO085 9-DOF IMU (Pitch, Roll, Magnetic Compass) */
    float pitch_deg;           /* Raw pitch in degrees (+ nose up) */
    float roll_deg;            /* Raw roll in degrees (+ right tilt) */
    float heading_deg;         /* 0..359.99 deg magnetic heading */
    float pitch_zero_offset;   /* Saved Tackform mount calibration offset (raw pitch at zero) */
    float roll_zero_offset;    /* Saved Tackform mount calibration offset (raw roll at zero) */
    uint8_t mag_cal_accuracy;  /* 0..3 BNO085 magnetometer calibration quality */
    bool  imu_valid;

    /* u-blox M10 GPS (Qwiic I2C 0x42) — speed & heading live in metrics[METRIC_GPS_*] */
    double  latitude_deg;
    double  longitude_deg;
    float   elevation_ft;
    uint8_t gps_satellites;
    bool    gps_fix_valid;

    /* Local / GPS-synced wall clock for topbar */
    uint8_t local_hour;        /* 0..23 */
    uint8_t local_minute;      /* 0..59 */
    bool    time_valid;

    /* VEML7700 Ambient Light Sensor (UI owns autoDim session override & nightManual) */
    float ambient_lux;

    /* Wi-Fi 6 OTA host status */
    bool ota_active;
    char ota_url[48];          /* e.g. "http://192.168.1.42/ota" */

    /* Active Diagnostic Trouble Codes (Mode 03) */
    char    dtc_codes[DEFENDER_MAX_DTCS][8];
    char    dtc_descs[DEFENDER_MAX_DTCS][64];
    uint8_t dtc_count;
    bool    dtc_scan_in_progress;
} defender_telemetry_t;

static inline defender_thresholds_t defender_default_thresholds(void) {
    defender_thresholds_t t = {
        .coolant_alert_f = 248.0f,
        .oil_alert_f = 275.0f,
        .trans_alert_f = 250.0f,
        .batt_low_alert_v = 12.2f,
        .roll_alert_deg = 30.0f,
        .pitch_alert_deg = 30.0f
    };
    return t;
}

static inline defender_display_prefs_t defender_default_display_prefs(void) {
    defender_display_prefs_t p = {
        .lux_night_threshold = 80.0f,
        .colorblind_palette = false,
        .auto_dim_enabled = false,
        .clock_24h = false
    };
    return p;
}

static inline defender_layout_config_t defender_default_layout(void) {
    defender_layout_config_t l = {
        .slots = {
            METRIC_COOLANT_F,
            METRIC_OIL_TEMP_F,
            METRIC_TRANS_TEMP_F,
            METRIC_BATT_12V,
            METRIC_BOOST_PSI,
            METRIC_ENGINE_LOAD_PCT
        }
    };
    return l;
}

#ifdef __cplusplus
}
#endif
