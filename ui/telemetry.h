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
    METRIC_TQ_CONV_TEMP_F,
    METRIC_OIL_PRESSURE_PSI,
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
    float batt_low_alert_v;    /* Danger: 12.2 V (derived Low Caution = alert + 0.4 V -> 12.6 V; High Caution 15.5 V; High Danger 15.7 V) */
    float roll_alert_deg;      /* Danger: 30.0 deg (derived Caution = alert - 6 deg -> 24 deg) */
    float pitch_alert_deg;     /* Danger: 30.0 deg (derived Caution = alert - 6 deg -> 24 deg) */
} defender_thresholds_t;

/* Immediate-save display preferences (persisted immediately on Diagnostics toggle tap) */
typedef struct {
    float lux_night_threshold; /* Default: 80.0 lx */
    bool  auto_dim_enabled;    /* false = OFF (default), true = ON (VEML7700) */
    bool  clock_24h;           /* false = 12-Hour (default), true = 24-Hour */
} defender_display_prefs_t;

/* Persisted On Road 6-gauge slot layout (persisted only on explicit SAVE DEFAULT / FACTORY 6) */
typedef struct {
    defender_metric_id_t slots[DEFENDER_ONROAD_SLOT_COUNT];
} defender_layout_config_t;

typedef struct {
    /* All 12 metrics in US Imperial units (single source of truth, including GPS Speed & GPS Heading) */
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

    /* u-blox NEO-M9N GPS (Qwiic I2C 0x42) — speed & heading live in metrics[METRIC_GPS_*] */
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

    /* Wi-Fi 6 OTA hotspot status */
    bool ota_active;
    char ota_ssid[33];         /* e.g. "Defender-L663-OTA" */
    char ota_url[48];          /* e.g. "http://192.168.4.1/ota" */

    /* Active Diagnostic Trouble Codes (Mode 03) */
    char    dtc_codes[DEFENDER_MAX_DTCS][8];
    char    dtc_descs[DEFENDER_MAX_DTCS][64];
    uint8_t dtc_count;
    bool    dtc_scan_in_progress;

    /* Chassis & 4x4i Telemetry (TPMS 751, Air Suspension 710, TCM 7E1, Wheel Speeds 7E6)
       Corner order: 0=FL, 1=FR, 2=RL, 3=RR */
    float   tire_psi[4];
    bool    tire_psi_valid[4];
    float   tire_temp_f[4];
    bool    tire_temp_valid[4];
    float   spare_tire_psi;
    bool    spare_tire_valid;

    float   air_spring_psi[4];
    bool    air_spring_valid[4];
    uint8_t susp_height_raw;       /* 710 223B3C (0x04 = Normal) */
    bool    susp_height_valid;
    uint8_t terrain_mode_raw;      /* 710 223B4D (0x00 = Auto) */
    bool    terrain_mode_valid;

    uint8_t gear_raw;              /* 7E1 221E1F (0x46 = Park, 1..8 = D1..D8) */
    bool    gear_valid;
    bool    tcase_high_range;      /* 7E1 22201C (true = 4-HI, false = 4-LO) */
    bool    tcase_valid;
    float   engine_torque_lbft;    /* 7E0 221E00 (Nm * 0.737562) */
    bool    engine_torque_valid;
    float   wheel_speed_mph[4];    /* 7E6 222808 (FL, FR, RL, RR) */
    bool    wheel_speed_valid;

    /* 48V MHEV Pack Health (BECM 7E4: 22490F, 224903, 224904, 224905, 224906) */
    float    mhev_pack_v;          /* Pack voltage, e.g. 45.52 V */
    bool     mhev_pack_v_valid;
    uint16_t mhev_cell_max_mv;     /* Max cell voltage in mV */
    uint16_t mhev_cell_min_mv;     /* Min cell voltage in mV */
    bool     mhev_cells_valid;
    float    mhev_temp_max_f;      /* Max pack temp in F */
    float    mhev_temp_min_f;      /* Min pack temp in F */
    bool     mhev_temp_valid;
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
