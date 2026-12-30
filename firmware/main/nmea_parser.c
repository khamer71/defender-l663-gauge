#include "nmea_parser.h"

#include <ctype.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

void nmea_parser_init(nmea_parser_t *p, int8_t utc_offset_hours) {
    if (!p) return;
    memset(p, 0, sizeof(*p));
    p->utc_offset_hours = utc_offset_hours;
}

static int hex_val(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

bool nmea_verify_checksum(const char *sentence) {
    if (!sentence || sentence[0] != '$') return false;
    uint8_t xor_sum = 0;
    const char *s = sentence + 1;
    while (*s && *s != '*') {
        xor_sum ^= (uint8_t)(*s++);
    }
    if (*s != '*' || !s[1] || !s[2]) return false;
    int hi = hex_val(s[1]);
    int lo = hex_val(s[2]);
    if (hi < 0 || lo < 0) return false;
    return xor_sum == (uint8_t)((hi << 4) | lo);
}

static bool parse_nmea_coord(const char *field, char hemi, double *out_dd) {
    if (!field || !field[0] || !out_dd) return false;
    char *endp = NULL;
    double raw = strtod(field, &endp);
    if (endp == field || !isfinite(raw)) return false;
    int deg = (int)(raw / 100.0);
    double mins = raw - (double)deg * 100.0;
    double dd = (double)deg + mins / 60.0;
    if (hemi == 'S' || hemi == 'W') dd = -dd;
    *out_dd = dd;
    return true;
}

static int split_fields(char *buf, char *fields[], int max_fields) {
    int count = 0;
    char *p = buf;
    while (count < max_fields) {
        fields[count++] = p;
        char *comma = strchr(p, ',');
        if (!comma) break;
        *comma = '\0';
        p = comma + 1;
    }
    return count;
}

static void parse_utc_hhmm(const char *field, int8_t offset_h, defender_telemetry_t *telem) {
    if (!field || strlen(field) < 4) return;
    for (int i = 0; i < 4; i++) {
        if (!isdigit((unsigned char)field[i])) return;
    }
    int hh = (field[0] - '0') * 10 + (field[1] - '0');
    int mm = (field[2] - '0') * 10 + (field[3] - '0');
    if (hh < 0 || hh > 23 || mm < 0 || mm > 59) return;
    int local_h = (hh + (int)offset_h) % 24;
    if (local_h < 0) local_h += 24;
    telem->local_hour   = (uint8_t)local_h;
    telem->local_minute = (uint8_t)mm;
    telem->time_valid   = true;
}

bool nmea_parse_sentence(const nmea_parser_t *p, const char *sentence, defender_telemetry_t *telem) {
    if (!p || !sentence || !telem) return false;
    if (!nmea_verify_checksum(sentence)) return false;

    char copy[128];
    size_t len = strlen(sentence);
    if (len >= sizeof(copy)) return false;
    memcpy(copy, sentence, len + 1);

    char *star = strchr(copy, '*');
    if (star) *star = '\0';

    char *f[20];
    int nf = split_fields(copy, f, 20);
    if (nf < 6 || strlen(f[0]) < 6) return false;

    const char *type = f[0] + 3; /* Skip "$GN" / "$GP" / "$GA" */
    if (strcmp(type, "GGA") == 0 && nf >= 10) {
        /* $GNGGA,hhmmss.ss,lat,N,lon,W,fix,sats,hdop,alt,M,... */
        parse_utc_hhmm(f[1], p->utc_offset_hours, telem);
        int fix = atoi(f[6]);
        int sats = atoi(f[7]);
        telem->gps_satellites = (sats < 0) ? 0 : (sats > 255 ? 255 : (uint8_t)sats);
        telem->gps_fix_valid = (fix >= 1);
        if (telem->gps_fix_valid) {
            double lat = 0.0, lon = 0.0;
            if (parse_nmea_coord(f[2], f[3][0], &lat) && parse_nmea_coord(f[4], f[5][0], &lon)) {
                telem->latitude_deg  = lat;
                telem->longitude_deg = lon;
            }
            if (f[9][0]) {
                char *endp = NULL;
                float alt_m = strtof(f[9], &endp);
                if (endp != f[9] && isfinite(alt_m)) {
                    telem->elevation_ft = alt_m * 3.2808399f;
                }
            }
        } else {
            telem->metric_valid[METRIC_GPS_SPEED_MPH] = false;
            telem->metric_valid[METRIC_GPS_HEADING_DEG] = false;
        }
        return true;
    }

    if (strcmp(type, "RMC") == 0 && nf >= 9) {
        /* $GNRMC,hhmmss.ss,A/V,lat,N,lon,W,knots,cog,ddmmyy,... */
        parse_utc_hhmm(f[1], p->utc_offset_hours, telem);
        bool valid = (f[2][0] == 'A');
        telem->gps_fix_valid = valid;
        if (valid) {
            double lat = 0.0, lon = 0.0;
            if (parse_nmea_coord(f[3], f[4][0], &lat) && parse_nmea_coord(f[5], f[6][0], &lon)) {
                telem->latitude_deg  = lat;
                telem->longitude_deg = lon;
            }
            if (f[7][0]) {
                char *endp = NULL;
                float knots = strtof(f[7], &endp);
                if (endp != f[7] && isfinite(knots)) {
                    telem->metrics[METRIC_GPS_SPEED_MPH] = knots * 1.15077945f;
                    telem->metric_valid[METRIC_GPS_SPEED_MPH] = true;
                }
            }
            if (f[8][0]) {
                char *endp = NULL;
                float cog = strtof(f[8], &endp);
                if (endp != f[8] && isfinite(cog)) {
                    telem->metrics[METRIC_GPS_HEADING_DEG] = cog;
                    telem->metric_valid[METRIC_GPS_HEADING_DEG] = true;
                }
            }
        } else {
            telem->metric_valid[METRIC_GPS_SPEED_MPH] = false;
            telem->metric_valid[METRIC_GPS_HEADING_DEG] = false;
        }
        return true;
    }

    return false;
}

int nmea_feed_bytes(nmea_parser_t *p, const uint8_t *data, uint16_t len, defender_telemetry_t *telem) {
    if (!p || !data || !telem) return 0;
    int parsed = 0;
    for (uint16_t i = 0; i < len; i++) {
        uint8_t b = data[i];
        if (b == 0xFF || b == 0x00) continue; /* u-blox I2C idle fill bytes */
        if (b == '$') {
            p->line_len = 0;
            p->line_buf[p->line_len++] = '$';
        } else if (b == '\r' || b == '\n') {
            if (p->line_len > 6) {
                p->line_buf[p->line_len] = '\0';
                if (nmea_parse_sentence(p, p->line_buf, telem)) parsed++;
            }
            p->line_len = 0;
        } else if (p->line_len > 0) {
            if ((size_t)p->line_len + 1 < sizeof(p->line_buf)) {
                p->line_buf[p->line_len++] = (char)b;
            } else {
                p->line_len = 0; /* Discard overlong/corrupt frame until next '$' */
            }
        }
    }
    return parsed;
}
