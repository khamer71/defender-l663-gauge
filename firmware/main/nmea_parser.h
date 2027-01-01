#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "telemetry.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    int8_t utc_offset_hours;  /* e.g. -8 for PST, -7 for PDT */
    char   line_buf[128];
    uint8_t line_len;
} nmea_parser_t;

void nmea_parser_init(nmea_parser_t *p, int8_t utc_offset_hours);

/* Validates an NMEA-0183 sentence's *HH XOR checksum */
bool nmea_verify_checksum(const char *sentence);

/* Parses a complete NMEA sentence ($GNGGA, $GPGGA, $GNRMC, $GPRMC) into telemetry.
   Returns true if the sentence was recognized and had a valid checksum. */
bool nmea_parse_sentence(const nmea_parser_t *p, const char *sentence, defender_telemetry_t *telem);

/* Feeds a raw byte stream (e.g. from u-blox NEO-M9N I2C 0x42 DDC register) one chunk at a time.
   Returns number of valid sentences parsed. */
int nmea_feed_bytes(nmea_parser_t *p, const uint8_t *data, uint16_t len, defender_telemetry_t *telem);

#ifdef __cplusplus
}
#endif
