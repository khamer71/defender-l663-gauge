#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "telemetry.h"

#ifdef __cplusplus
extern "C" {
#endif

#define DEFENDER_MAX_MAJOR_TICKS 9

typedef enum {
    THRESH_COOLANT = 0,
    THRESH_OIL,
    THRESH_TRANS,
    THRESH_VOLT_LOW,
    THRESH_ROLL,
    THRESH_PITCH,
    THRESH_COUNT
} defender_thresh_id_t;

typedef struct {
    defender_metric_id_t id;
    const char *name;         /* On Road card title & picker name */
    const char *short_label;  /* Off Road mini-tile label */
    const char *unit;
    const char *src;          /* MODE 01 / JLR M22 / GPS M9 */
    uint8_t decimals;
    float min_val;
    float max_val;
    bool  has_mid_val;        /* Piecewise-linear midpoint at 0 deg (12 o'clock), e.g. 70 mph on GPS Speed */
    float mid_val;
    bool  has_cold_zone;      /* OEM cyan-blue cold warm-up zone [min_val .. cold_max] */
    float cold_max;
    float major_ticks[DEFENDER_MAX_MAJOR_TICKS];
    uint8_t major_tick_count;
    float red_major_ticks[2]; /* OEM red major half-oval accents (e.g. 30 & 70 mph on GPS Speed) */
    uint8_t red_major_tick_count;
    bool  is_oem_speed;
    bool has_dynamic_warn;
    defender_thresh_id_t thresh_id;
    float caution_offset;
    bool low_warn;
    float high_caution;       /* >0 if dual-ended high caution exists (12V: 14.8V) */
    float high_alert;         /* >0 if dual-ended high alert exists (12V: 15.0V) */
    bool has_static_warn;
    float static_caution;
    float static_alert;
    bool is_compass_dial;
} defender_metric_meta_t;

typedef struct {
    defender_thresh_id_t id;
    const char *label;
    const char *unit;
    float step;
    float min_bound;
    float max_bound;
    uint8_t decimals;
} defender_thresh_meta_t;

const defender_metric_meta_t *defender_get_metric_meta(defender_metric_id_t id);
const defender_thresh_meta_t *defender_get_thresh_meta(defender_thresh_id_t id);

float defender_get_thresh_value(const defender_thresholds_t *t, defender_thresh_id_t id);
void  defender_set_thresh_value(defender_thresholds_t *t, defender_thresh_id_t id, float val);
void  defender_step_thresh_value(defender_thresholds_t *t, defender_thresh_id_t id, int dir);

bool  defender_thresholds_equal(const defender_thresholds_t *a, const defender_thresholds_t *b);
bool  defender_layouts_equal(const defender_layout_config_t *a, const defender_layout_config_t *b);

defender_alert_level_t defender_eval_metric(defender_metric_id_t id,
                                            float val,
                                            bool valid,
                                            const defender_thresholds_t *t);

defender_alert_level_t defender_eval_angle(float abs_deg,
                                           float alert_limit,
                                           bool imu_valid);

/* Maps value onto [-135, +135] deg sweep (0 deg = 12 o'clock) */
float defender_val_to_dial_angle(float val, float min_val, float max_val);

/* Metric-aware sweep supporting piecewise-linear midpoint (e.g. GPS Speed 70 mph at 12 o'clock) */
float defender_metric_to_dial_angle(const defender_metric_meta_t *m, float val);

/* Returns true if metric has a defined cold warm-up zone and valid value <= cold_max */
bool defender_metric_is_cold(defender_metric_id_t id, float val, bool valid);

/* Returns true if tick_val is one of the metric's OEM red major tick markers (e.g. 30/70 mph) */
bool defender_metric_is_red_tick(const defender_metric_meta_t *m, float tick_val);

/* Normalizes continuous float heading into integer [0..359] */
int defender_normalize_heading(float deg);

/* Returns 8-point cardinal string ("N", "NE", ..., "NW") */
const char *defender_heading_cardinal(float deg);

/* Lighting & dimming rules */
bool    defender_compute_is_night(bool auto_dim, bool night_manual, float lux, float lux_threshold);
uint8_t defender_compute_brightness_pct(bool auto_dim, bool is_night, float lux);
void    defender_toggle_night_single_tap(bool *auto_dim, bool *night_manual, float lux, float lux_threshold);

/* Formatting helpers */
void defender_format_clock(uint8_t hour, uint8_t minute, bool time_valid, bool clock_24h, char *buf, size_t sz);
void defender_format_coords(double lat, double lon, bool gps_fix_valid, char *buf, size_t sz);
void defender_format_elevation(float elev_ft, bool gps_fix_valid, char *buf, size_t sz);
void defender_format_metric_value(defender_metric_id_t id, float val, bool valid, char *buf, size_t sz);

/* Chassis & 48V MHEV helpers */
defender_alert_level_t defender_eval_tire_psi(float psi, bool valid);
defender_alert_level_t defender_eval_mhev_health(float pack_v, bool v_ok,
                                                 uint16_t max_mv, uint16_t min_mv, bool cells_ok,
                                                 float temp_max_f, bool temp_ok);
void defender_format_gear(uint8_t gear_raw, bool valid, char *buf, size_t sz);
void defender_format_susp_height(uint8_t raw, bool valid, char *buf, size_t sz);
int  defender_susp_height_level(uint8_t raw, bool valid);
void defender_format_terrain_mode(uint8_t raw, bool valid, char *buf, size_t sz);

#ifdef __cplusplus
}
#endif
