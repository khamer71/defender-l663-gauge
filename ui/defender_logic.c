#include "defender_logic.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static const defender_metric_meta_t kMetricMeta[METRIC_COUNT] = {
    [METRIC_COOLANT_F] = {
        .id = METRIC_COOLANT_F, .name = "Coolant", .short_label = "COOLANT",
        .unit = "\xC2\xB0" "F", .src = "MODE 01", .decimals = 0,
        .min_val = 120.0f, .max_val = 270.0f,
        .has_cold_zone = true, .cold_max = 160.0f,
        .major_ticks = {120, 145, 170, 195, 220, 245, 270}, .major_tick_count = 7,
        .has_dynamic_warn = true, .thresh_id = THRESH_COOLANT, .caution_offset = -18.0f
    },
    [METRIC_OIL_TEMP_F] = {
        .id = METRIC_OIL_TEMP_F, .name = "Oil", .short_label = "OIL",
        .unit = "\xC2\xB0" "F", .src = "MODE 01", .decimals = 0,
        .min_val = 120.0f, .max_val = 300.0f,
        .has_cold_zone = true, .cold_max = 160.0f,
        .major_ticks = {120, 150, 180, 210, 240, 270, 300}, .major_tick_count = 7,
        .has_dynamic_warn = true, .thresh_id = THRESH_OIL, .caution_offset = -35.0f
    },
    [METRIC_TRANS_TEMP_F] = {
        .id = METRIC_TRANS_TEMP_F, .name = "Trans", .short_label = "TRANS",
        .unit = "\xC2\xB0" "F", .src = "JLR M22", .decimals = 0,
        .min_val = 100.0f, .max_val = 280.0f,
        .has_cold_zone = true, .cold_max = 140.0f,
        .major_ticks = {100, 130, 160, 190, 220, 250, 280}, .major_tick_count = 7,
        .has_dynamic_warn = true, .thresh_id = THRESH_TRANS, .caution_offset = -25.0f
    },
    [METRIC_BATT_12V] = {
        .id = METRIC_BATT_12V, .name = "12V", .short_label = "12V",
        .unit = "V", .src = "MODE 01", .decimals = 1,
        .min_val = 11.0f, .max_val = 16.0f,
        .major_ticks = {11, 12, 13, 14, 15, 16}, .major_tick_count = 6,
        .has_dynamic_warn = true, .thresh_id = THRESH_VOLT_LOW, .caution_offset = 0.4f,
        .low_warn = true, .high_caution = 15.5f, .high_alert = 15.7f
    },
    [METRIC_BOOST_PSI] = {
        .id = METRIC_BOOST_PSI, .name = "Boost", .short_label = "BOOST",
        .unit = "PSI", .src = "MODE 01", .decimals = 1,
        .min_val = -12.0f, .max_val = 24.0f,
        .major_ticks = {-12, -6, 0, 6, 12, 18, 24}, .major_tick_count = 7,
        .has_static_warn = true, .static_caution = 18.0f, .static_alert = 21.0f
    },
    [METRIC_IAT_F] = {
        .id = METRIC_IAT_F, .name = "Intake", .short_label = "INTAKE",
        .unit = "\xC2\xB0" "F", .src = "MODE 01", .decimals = 0,
        .min_val = 40.0f, .max_val = 180.0f,
        .major_ticks = {40, 75, 110, 145, 180}, .major_tick_count = 5,
        .has_static_warn = true, .static_caution = 135.0f, .static_alert = 155.0f
    },
    [METRIC_ENGINE_LOAD_PCT] = {
        .id = METRIC_ENGINE_LOAD_PCT, .name = "Engine Load", .short_label = "ENGINE LOAD",
        .unit = "%", .src = "MODE 01", .decimals = 0,
        .min_val = 0.0f, .max_val = 100.0f,
        .major_ticks = {0, 25, 50, 75, 100}, .major_tick_count = 5,
        .has_static_warn = true, .static_caution = 85.0f, .static_alert = 95.0f
    },
    [METRIC_MHEV_SOC_PCT] = {
        .id = METRIC_MHEV_SOC_PCT, .name = "48V SOC", .short_label = "48V SOC",
        .unit = "%", .src = "JLR M22", .decimals = 0,
        .min_val = 0.0f, .max_val = 100.0f,
        .major_ticks = {0, 25, 50, 75, 100}, .major_tick_count = 5
    },
    [METRIC_GPS_SPEED_MPH] = {
        .id = METRIC_GPS_SPEED_MPH, .name = "GPS Speed", .short_label = "GPS SPEED",
        .unit = "mph", .src = "GPS", .decimals = 0,
        .min_val = 0.0f, .max_val = 150.0f,
        .has_mid_val = true, .mid_val = 70.0f,
        .major_ticks = {10, 30, 50, 70, 90, 110, 130, 150}, .major_tick_count = 8,
        .red_major_ticks = {30, 70}, .red_major_tick_count = 2,
        .is_oem_speed = true
    },
    [METRIC_GPS_HEADING_DEG] = {
        .id = METRIC_GPS_HEADING_DEG, .name = "GPS Heading", .short_label = "GPS HDG",
        .unit = "\xC2\xB0", .src = "GPS", .decimals = 0,
        .min_val = 0.0f, .max_val = 360.0f,
        .is_compass_dial = true
    },
    [METRIC_TQ_CONV_TEMP_F] = {
        .id = METRIC_TQ_CONV_TEMP_F, .name = "Torque Conv", .short_label = "TQ CONV",
        .unit = "\xC2\xB0" "F", .src = "JLR M22", .decimals = 0,
        .min_val = 100.0f, .max_val = 340.0f,
        .has_cold_zone = true, .cold_max = 140.0f,
        .major_ticks = {100, 140, 180, 220, 260, 300, 340}, .major_tick_count = 7,
        .has_static_warn = true, .static_caution = 260.0f, .static_alert = 290.0f
    },
    [METRIC_OIL_PRESSURE_PSI] = {
        .id = METRIC_OIL_PRESSURE_PSI, .name = "Oil Press", .short_label = "OIL PRESS",
        .unit = "PSI", .src = "JLR M22", .decimals = 0,
        .min_val = 0.0f, .max_val = 100.0f,
        .major_ticks = {0, 20, 40, 60, 80, 100}, .major_tick_count = 6,
        .low_warn = true,
        .has_static_warn = true, .static_caution = 18.0f, .static_alert = 12.0f
    }
};

static const defender_thresh_meta_t kThreshMeta[THRESH_COUNT] = {
    [THRESH_COOLANT]  = { THRESH_COOLANT,  "Coolant Alert",    "\xC2\xB0" "F", 5.0f,  190.0f, 270.0f, 0 },
    [THRESH_OIL]      = { THRESH_OIL,      "Oil Temp Alert",   "\xC2\xB0" "F", 5.0f,  210.0f, 300.0f, 0 },
    [THRESH_TRANS]    = { THRESH_TRANS,    "Trans Temp Alert", "\xC2\xB0" "F", 5.0f,  190.0f, 280.0f, 0 },
    [THRESH_VOLT_LOW] = { THRESH_VOLT_LOW, "Low 12V Alert",    "V",            0.1f,   11.0f,  13.5f, 1 },
    [THRESH_ROLL]     = { THRESH_ROLL,     "Roll Angle Alert", "\xC2\xB0",     1.0f,   10.0f,  45.0f, 0 },
    [THRESH_PITCH]    = { THRESH_PITCH,    "Pitch Angle Alert","\xC2\xB0",     1.0f,   10.0f,  45.0f, 0 }
};

const defender_metric_meta_t *defender_get_metric_meta(defender_metric_id_t id) {
    if ((unsigned)id >= METRIC_COUNT) return &kMetricMeta[METRIC_COOLANT_F];
    return &kMetricMeta[id];
}

const defender_thresh_meta_t *defender_get_thresh_meta(defender_thresh_id_t id) {
    if ((unsigned)id >= THRESH_COUNT) return &kThreshMeta[THRESH_COOLANT];
    return &kThreshMeta[id];
}

float defender_get_thresh_value(const defender_thresholds_t *t, defender_thresh_id_t id) {
    if (!t) return 0.0f;
    switch (id) {
        case THRESH_COOLANT:  return t->coolant_alert_f;
        case THRESH_OIL:      return t->oil_alert_f;
        case THRESH_TRANS:    return t->trans_alert_f;
        case THRESH_VOLT_LOW: return t->batt_low_alert_v;
        case THRESH_ROLL:     return t->roll_alert_deg;
        case THRESH_PITCH:    return t->pitch_alert_deg;
        default:              return 0.0f;
    }
}

void defender_set_thresh_value(defender_thresholds_t *t, defender_thresh_id_t id, float val) {
    if (!t || !isfinite(val)) return;
    const defender_thresh_meta_t *m = defender_get_thresh_meta(id);
    if (val < m->min_bound) val = m->min_bound;
    if (val > m->max_bound) val = m->max_bound;
    val = roundf(val * 10.0f) / 10.0f;
    switch (id) {
        case THRESH_COOLANT:  t->coolant_alert_f  = val; break;
        case THRESH_OIL:      t->oil_alert_f      = val; break;
        case THRESH_TRANS:    t->trans_alert_f    = val; break;
        case THRESH_VOLT_LOW: t->batt_low_alert_v = val; break;
        case THRESH_ROLL:     t->roll_alert_deg   = val; break;
        case THRESH_PITCH:    t->pitch_alert_deg  = val; break;
        default: break;
    }
}

void defender_step_thresh_value(defender_thresholds_t *t, defender_thresh_id_t id, int dir) {
    if (!t || dir == 0) return;
    const defender_thresh_meta_t *m = defender_get_thresh_meta(id);
    float cur = defender_get_thresh_value(t, id);
    defender_set_thresh_value(t, id, cur + (dir > 0 ? m->step : -m->step));
}

bool defender_thresholds_equal(const defender_thresholds_t *a, const defender_thresholds_t *b) {
    if (!a || !b) return false;
    return fabsf(a->coolant_alert_f - b->coolant_alert_f) < 0.01f &&
           fabsf(a->oil_alert_f - b->oil_alert_f) < 0.01f &&
           fabsf(a->trans_alert_f - b->trans_alert_f) < 0.01f &&
           fabsf(a->batt_low_alert_v - b->batt_low_alert_v) < 0.01f &&
           fabsf(a->roll_alert_deg - b->roll_alert_deg) < 0.01f &&
           fabsf(a->pitch_alert_deg - b->pitch_alert_deg) < 0.01f;
}

bool defender_layouts_equal(const defender_layout_config_t *a, const defender_layout_config_t *b) {
    if (!a || !b) return false;
    for (int i = 0; i < DEFENDER_ONROAD_SLOT_COUNT; i++) {
        if (a->slots[i] != b->slots[i]) return false;
    }
    return true;
}

defender_alert_level_t defender_eval_metric(defender_metric_id_t id,
                                            float val,
                                            bool valid,
                                            const defender_thresholds_t *t) {
    if (!valid || !isfinite(val)) return ALERT_NORMAL;
    const defender_metric_meta_t *m = defender_get_metric_meta(id);
    if (m->has_dynamic_warn && t) {
        float lim = defender_get_thresh_value(t, m->thresh_id);
        if (m->low_warn) {
            if (val <= lim + 1e-4f || (m->high_alert > 0.0f && val >= m->high_alert - 1e-4f)) {
                return ALERT_CRITICAL;
            }
            if (val <= lim + m->caution_offset + 1e-4f ||
                (m->high_caution > 0.0f && val >= m->high_caution - 1e-4f)) {
                return ALERT_CAUTION;
            }
            return ALERT_NORMAL;
        } else {
            if (val >= lim - 1e-4f) return ALERT_CRITICAL;
            if (val >= lim + m->caution_offset - 1e-4f) return ALERT_CAUTION;
            return ALERT_NORMAL;
        }
    }
    if (m->has_static_warn) {
        if (m->low_warn) {
            if (val <= m->static_alert + 1e-4f) return ALERT_CRITICAL;
            if (val <= m->static_caution + 1e-4f) return ALERT_CAUTION;
        } else {
            if (val >= m->static_alert - 1e-4f) return ALERT_CRITICAL;
            if (val >= m->static_caution - 1e-4f) return ALERT_CAUTION;
        }
    }
    return ALERT_NORMAL;
}

defender_alert_level_t defender_eval_angle(float abs_deg, float alert_limit, bool imu_valid) {
    if (!imu_valid || !isfinite(abs_deg) || !isfinite(alert_limit)) return ALERT_NORMAL;
    if (abs_deg >= alert_limit - 1e-4f) return ALERT_CRITICAL;
    if (abs_deg >= (alert_limit - 6.0f) - 1e-4f) return ALERT_CAUTION;
    return ALERT_NORMAL;
}

float defender_val_to_dial_angle(float val, float min_val, float max_val) {
    if (max_val <= min_val || !isfinite(val)) return -135.0f;
    float clamped = val;
    if (clamped < min_val) clamped = min_val;
    if (clamped > max_val) clamped = max_val;
    return -135.0f + ((clamped - min_val) / (max_val - min_val)) * 270.0f;
}

float defender_metric_to_dial_angle(const defender_metric_meta_t *m, float val) {
    if (!m || m->max_val <= m->min_val || !isfinite(val)) return -135.0f;
    float clamped = val;
    if (clamped < m->min_val) clamped = m->min_val;
    if (clamped > m->max_val) clamped = m->max_val;
    if (m->has_mid_val && m->mid_val > m->min_val && m->mid_val < m->max_val) {
        if (clamped <= m->mid_val) {
            return -135.0f + ((clamped - m->min_val) / (m->mid_val - m->min_val)) * 135.0f;
        }
        return ((clamped - m->mid_val) / (m->max_val - m->mid_val)) * 135.0f;
    }
    return defender_val_to_dial_angle(clamped, m->min_val, m->max_val);
}

bool defender_metric_is_cold(defender_metric_id_t id, float val, bool valid) {
    if (!valid || !isfinite(val)) return false;
    const defender_metric_meta_t *m = defender_get_metric_meta(id);
    return m->has_cold_zone && (val <= m->cold_max + 1e-4f);
}

bool defender_metric_is_red_tick(const defender_metric_meta_t *m, float tick_val) {
    if (!m) return false;
    for (uint8_t i = 0; i < m->red_major_tick_count && i < 2; i++) {
        if (fabsf(m->red_major_ticks[i] - tick_val) < 0.05f) return true;
    }
    return false;
}

int defender_normalize_heading(float deg) {
    if (!isfinite(deg)) return 0;
    float wrapped = fmodf(deg, 360.0f);
    int n = (int)lroundf(wrapped) % 360;
    if (n < 0) n += 360;
    return n;
}

const char *defender_heading_cardinal(float deg) {
    static const char *kDirs[8] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
    int h = defender_normalize_heading(deg);
    return kDirs[((h + 22) / 45) % 8];
}

bool defender_compute_is_night(bool auto_dim, bool night_manual, float lux, float lux_threshold) {
    if (!isfinite(lux) || !isfinite(lux_threshold)) return night_manual;
    return auto_dim ? (lux < lux_threshold || night_manual) : night_manual;
}

uint8_t defender_compute_brightness_pct(bool auto_dim, bool is_night, float lux) {
    if (auto_dim) {
        if (!isfinite(lux)) return is_night ? 55 : 100;
        float ratio = lux / 400.0f;
        if (ratio < 0.0f) ratio = 0.0f;
        if (ratio > 1.0f) ratio = 1.0f;
        return (uint8_t)lroundf((0.45f + 0.55f * ratio) * 100.0f);
    }
    return is_night ? 55 : 100;
}

void defender_toggle_night_single_tap(bool *auto_dim, bool *night_manual, float lux, float lux_threshold) {
    if (!auto_dim || !night_manual) return;
    bool currently_night = defender_compute_is_night(*auto_dim, *night_manual, lux, lux_threshold);
    if (currently_night) {
        *night_manual = false;
        if (*auto_dim && lux < lux_threshold) {
            *auto_dim = false; /* Session-only override */
        }
    } else {
        *night_manual = true;
    }
}

void defender_format_clock(uint8_t hour, uint8_t minute, bool time_valid, bool clock_24h, char *buf, size_t sz) {
    if (!buf || sz == 0) return;
    if (!time_valid) {
        snprintf(buf, sz, "--:--");
        return;
    }
    uint8_t h = hour % 24;
    uint8_t m = minute % 60;
    if (clock_24h) {
        snprintf(buf, sz, "%02u:%02u", (unsigned)h, (unsigned)m);
    } else {
        const char *ap = (h >= 12) ? "PM" : "AM";
        unsigned h12 = (h % 12 == 0) ? 12 : (h % 12);
        snprintf(buf, sz, "%u:%02u %s", h12, (unsigned)m, ap);
    }
}

void defender_format_coords(double lat, double lon, bool gps_fix_valid, char *buf, size_t sz) {
    if (!buf || sz == 0) return;
    if (!gps_fix_valid || !isfinite(lat) || !isfinite(lon)) {
        snprintf(buf, sz, "NO GPS FIX");
        return;
    }
    snprintf(buf, sz, "%.4f\xC2\xB0 %c,   %.4f\xC2\xB0 %c",
             fabs(lat), (lat >= 0.0) ? 'N' : 'S',
             fabs(lon), (lon >= 0.0) ? 'E' : 'W');
}

void defender_format_elevation(float elev_ft, bool gps_fix_valid, char *buf, size_t sz) {
    if (!buf || sz == 0) return;
    if (!gps_fix_valid || !isfinite(elev_ft)) {
        snprintf(buf, sz, "---");
        return;
    }
    if (elev_ft < -999999.0f) elev_ft = -999999.0f;
    if (elev_ft >  999999.0f) elev_ft =  999999.0f;
    long v = lroundf(elev_ft);
    bool neg = (v < 0);
    unsigned long av = neg ? (0UL - (unsigned long)v) : (unsigned long)v;
    if (av >= 1000UL) {
        snprintf(buf, sz, "%s%lu,%03lu", neg ? "-" : "", av / 1000UL, av % 1000UL);
    } else {
        snprintf(buf, sz, "%s%lu", neg ? "-" : "", av);
    }
}

void defender_format_metric_value(defender_metric_id_t id, float val, bool valid, char *buf, size_t sz) {
    if (!buf || sz == 0) return;
    if (!valid || !isfinite(val)) {
        snprintf(buf, sz, "--");
        return;
    }
    const defender_metric_meta_t *m = defender_get_metric_meta(id);
    if (m->decimals == 1) {
        snprintf(buf, sz, "%.1f", val);
    } else {
        snprintf(buf, sz, "%.0f", val);
    }
}

defender_alert_level_t defender_eval_tire_psi(float psi, bool valid) {
    if (!valid || !isfinite(psi)) return ALERT_NORMAL;
    if (psi <= 24.0f || psi >= 58.0f) return ALERT_CRITICAL;
    if (psi <= 30.0f || psi >= 54.0f) return ALERT_CAUTION;
    return ALERT_NORMAL;
}

defender_alert_level_t defender_eval_mhev_health(float pack_v, bool v_ok,
                                                 uint16_t max_mv, uint16_t min_mv, bool cells_ok,
                                                 float temp_max_f, bool temp_ok) {
    defender_alert_level_t lvl = ALERT_NORMAL;
    if (v_ok && isfinite(pack_v)) {
        if (pack_v < 40.0f || pack_v > 53.0f) return ALERT_CRITICAL;
        if (pack_v < 42.0f || pack_v > 51.0f) lvl = ALERT_CAUTION;
    }
    if (cells_ok && max_mv >= min_mv) {
        uint16_t delta_mv = (uint16_t)(max_mv - min_mv);
        if (delta_mv >= 100u) return ALERT_CRITICAL;
        if (delta_mv >= 50u) lvl = ALERT_CAUTION;
    }
    if (temp_ok && isfinite(temp_max_f)) {
        if (temp_max_f >= 135.0f) return ALERT_CRITICAL;
        if (temp_max_f >= 115.0f) lvl = ALERT_CAUTION;
    }
    return lvl;
}

void defender_format_gear(uint8_t gear_raw, bool valid, char *buf, size_t sz) {
    if (!buf || sz == 0) return;
    if (!valid) {
        snprintf(buf, sz, "--");
        return;
    }
    if (gear_raw == 0x46u) {
        snprintf(buf, sz, "P");
    } else if (gear_raw == 0x00u || gear_raw == 0x80u) {
        snprintf(buf, sz, "N");
    } else if (gear_raw == 0x82u) {
        snprintf(buf, sz, "R");
    } else if (gear_raw <= 8u) {
        snprintf(buf, sz, "D%u", (unsigned)gear_raw);
    } else {
        snprintf(buf, sz, "0x%02X", (unsigned)gear_raw);
    }
}

/* Air Suspension Ride Height (AIRSUS 710 223B3C — see spec/cluster_config.json & spec/OBD_SIGNALS.md) */
void defender_format_susp_height(uint8_t raw, bool valid, char *buf, size_t sz) {
    if (!buf || sz == 0) return;
    if (!valid) {
        snprintf(buf, sz, "--");
        return;
    }
    switch (raw) {
        case 0x04u: snprintf(buf, sz, "NORMAL"); break;   /* Verified live (4-HI normal height) */
        case 0x02u: snprintf(buf, sz, "OFF-ROAD"); break; /* Verified live (auto-raised in 4-LO) */
        default:    snprintf(buf, sz, "LVL 0x%02X", (unsigned)raw); break;
    }
}

int defender_susp_height_level(uint8_t raw, bool valid) {
    if (!valid) return -1;
    switch (raw) {
        case 0x04u: return 1; /* NORMAL (2 of 3 bars) */
        case 0x02u: return 2; /* OFF-ROAD (3 of 3 bars) */
        default:    return 0; /* Unconfirmed / Access height fallback (1 of 3 bars) */
    }
}

void defender_format_terrain_mode(uint8_t raw, bool valid, char *buf, size_t sz) {
    if (!buf || sz == 0) return;
    if (!valid) {
        snprintf(buf, sz, "--");
        return;
    }
    switch (raw) {
        case 0x00u: snprintf(buf, sz, "AUTO"); break;
        case 0x01u: snprintf(buf, sz, "COMFORT"); break;
        case 0x02u: snprintf(buf, sz, "GRASS / SNOW"); break;
        case 0x03u: snprintf(buf, sz, "MUD / RUTS"); break;
        case 0x04u: snprintf(buf, sz, "SAND"); break;
        case 0x05u: snprintf(buf, sz, "ROCK CRAWL"); break;
        case 0x06u: snprintf(buf, sz, "WADE"); break;
        default:    snprintf(buf, sz, "MODE 0x%02X", (unsigned)raw); break;
    }
}
