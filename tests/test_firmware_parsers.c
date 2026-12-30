#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "imu_math.h"
#include "nmea_parser.h"
#include "obd_protocol.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static int g_pass = 0;
static int g_fail = 0;

#define ASSERT_TRUE(cond, msg) do { \
    if (cond) { g_pass++; } \
    else { g_fail++; fprintf(stderr, "[FAIL] %s:%d: %s\n", __FILE__, __LINE__, (msg)); } \
} while (0)

#define ASSERT_NEAR(actual, expected, tol, msg) do { \
    double _a = (double)(actual), _e = (double)(expected), _t = (double)(tol); \
    if (fabs(_a - _e) <= _t) { g_pass++; } \
    else { g_fail++; fprintf(stderr, "[FAIL] %s:%d: %s (got %.4f, expected %.4f +- %.4f)\n", \
                             __FILE__, __LINE__, (msg), _a, _e, _t); } \
} while (0)

static void test_obd_mode01_and_mode22(void) {
    obd_parser_state_t st;
    defender_telemetry_t t;
    memset(&t, 0, sizeof(t));
    obd_parser_init(&st);

    /* Coolant: 0x88 = 136 -> 96 C -> 204.8 F */
    ASSERT_TRUE(obd_parse_poll_response(&st, OBD_POLL_COOLANT, "410588\r>", &t), "Coolant parse");
    ASSERT_TRUE(t.metric_valid[METRIC_COOLANT_F], "Coolant valid");
    ASSERT_NEAR(t.metrics[METRIC_COOLANT_F], 204.8f, 0.1f, "Coolant 204.8 F");

    /* Baro: 0x65 = 101 kPa */
    ASSERT_TRUE(obd_parse_poll_response(&st, OBD_POLL_BARO, "41 33 65\r>", &t), "Baro parse");
    ASSERT_TRUE(st.baro_valid, "Baro valid");
    ASSERT_NEAR(st.baro_kpa, 101.0f, 0.01f, "Baro 101 kPa");

    /* MAP: 0x96 = 150 kPa -> Boost = (150 - 101) * 0.14503774 = +7.107 PSI */
    ASSERT_TRUE(obd_parse_poll_response(&st, OBD_POLL_MAP, "410B96>", &t), "MAP->Boost parse");
    ASSERT_TRUE(t.metric_valid[METRIC_BOOST_PSI], "Boost valid");
    ASSERT_NEAR(t.metrics[METRIC_BOOST_PSI], 7.107f, 0.05f, "Boost +7.11 PSI");

    /* IAT: 0x46 = 70 -> 30 C -> 86.0 F */
    ASSERT_TRUE(obd_parse_poll_response(&st, OBD_POLL_IAT, "410F46>", &t), "IAT parse");
    ASSERT_NEAR(t.metrics[METRIC_IAT_F], 86.0f, 0.1f, "IAT 86.0 F");

    /* Engine Load: 0x80 = 128 -> 50.196% */
    ASSERT_TRUE(obd_parse_poll_response(&st, OBD_POLL_ENGINE_LOAD, "410480>", &t), "Load parse");
    ASSERT_NEAR(t.metrics[METRIC_ENGINE_LOAD_PCT], 50.196f, 0.1f, "Engine Load 50.2%");

    /* 12V Battery: 0x37DC = 14300 mV -> 14.30 V */
    ASSERT_TRUE(obd_parse_poll_response(&st, OBD_POLL_BATT_12V, "414237DC>", &t), "12V Batt parse");
    ASSERT_NEAR(t.metrics[METRIC_BATT_12V], 14.30f, 0.01f, "12V Batt 14.30 V");

    /* JLR Mode 22 Oil Temp (2-byte 0.1C - 40): 0x0596 = 1430 -> 103.0 C -> 217.4 F */
    ASSERT_TRUE(obd_parse_poll_response(&st, OBD_POLL_JLR_OIL_TEMP, "6203F40596>", &t), "Oil 2-byte parse");
    ASSERT_NEAR(t.metrics[METRIC_OIL_TEMP_F], 217.4f, 0.1f, "Oil 2-byte 217.4 F");

    /* JLR Mode 22 Oil Temp (1-byte fallback A - 40): 0x8C = 140 -> 100.0 C -> 212.0 F */
    ASSERT_TRUE(obd_parse_poll_response(&st, OBD_POLL_JLR_OIL_TEMP, "62 03 F4 8C>", &t), "Oil 1-byte parse");
    ASSERT_NEAR(t.metrics[METRIC_OIL_TEMP_F], 212.0f, 0.1f, "Oil 1-byte 212.0 F");

    /* JLR Mode 22 ZF 8HP Trans Temp: 0x82 = 130 -> 90.0 C -> 194.0 F */
    ASSERT_TRUE(obd_parse_poll_response(&st, OBD_POLL_JLR_TRANS_TEMP, "621E1C82>", &t), "Trans parse");
    ASSERT_NEAR(t.metrics[METRIC_TRANS_TEMP_F], 194.0f, 0.1f, "Trans 194.0 F");

    /* JLR Mode 22 48V MHEV SOC: 0xC8 = 200 -> 78.43% */
    ASSERT_TRUE(obd_parse_poll_response(&st, OBD_POLL_JLR_MHEV_SOC, "624903C8>", &t), "48V SOC parse");
    ASSERT_NEAR(t.metrics[METRIC_MHEV_SOC_PCT], 78.43f, 0.1f, "48V SOC 78.4%");

    /* Negative/error responses must be rejected cleanly */
    ASSERT_TRUE(!obd_parse_poll_response(&st, OBD_POLL_COOLANT, "NO DATA\r>", &t), "Reject NO DATA");
    ASSERT_TRUE(!obd_parse_poll_response(&st, OBD_POLL_JLR_OIL_TEMP, "7F2231\r>", &t), "Reject UDS 7F");
    ASSERT_TRUE(!obd_parse_poll_response(&st, OBD_POLL_COOLANT, "UNABLE TO CONNECT>", &t), "Reject UNABLE");
}

static void test_obd_dtcs(void) {
    defender_telemetry_t t;
    memset(&t, 0, sizeof(t));
    t.dtc_scan_in_progress = true;

    /* 3 DTCs with CAN count byte: 43 03 02 99 C1 00 42 18 -> P0299, U0100, C0218 */
    ASSERT_TRUE(obd_parse_dtc_response("43 03 02 99 C1 00 42 18\r>", &t), "Parse 3 DTCs");
    ASSERT_TRUE(!t.dtc_scan_in_progress, "Scan flag cleared");
    ASSERT_TRUE(t.dtc_count == 3, "DTC count == 3");
    ASSERT_TRUE(strcmp(t.dtc_codes[0], "P0299") == 0, "DTC[0] == P0299");
    ASSERT_TRUE(strstr(t.dtc_descs[0], "Underboost") != NULL, "DTC[0] description matched");
    ASSERT_TRUE(strcmp(t.dtc_codes[1], "U0100") == 0, "DTC[1] == U0100");
    ASSERT_TRUE(strcmp(t.dtc_codes[2], "C0218") == 0, "DTC[2] == C0218");

    /* Clean ECU reply: 0 DTCs */
    ASSERT_TRUE(obd_parse_dtc_response("43 00\r>", &t), "Parse 0 DTCs");
    ASSERT_TRUE(t.dtc_count == 0, "DTC count == 0");

    /* Padding 00 00 ignored */
    ASSERT_TRUE(obd_parse_dtc_response("43 02 17 00 00\r>", &t), "Parse padded DTC");
    ASSERT_TRUE(t.dtc_count == 1 && strcmp(t.dtc_codes[0], "P0217") == 0, "Padded P0217 decoded");
}

static void append_nmea_checksum(const char *body, char *out, size_t out_sz) {
    uint8_t x = 0;
    for (const char *p = body + 1; *p; p++) x ^= (uint8_t)(*p);
    snprintf(out, out_sz, "%s*%02X\r\n", body, x);
}

static void test_nmea_parser(void) {
    nmea_parser_t p;
    defender_telemetry_t t;
    memset(&t, 0, sizeof(t));
    nmea_parser_init(&p, -7); /* MDT */

    char gga[128];
    append_nmea_checksum("$GNGGA,201530.00,3834.3980,N,10933.0480,W,1,11,0.8,1227.0,M,-20.0,M,,", gga, sizeof(gga));
    ASSERT_TRUE(nmea_verify_checksum(gga), "Valid GGA checksum");
    ASSERT_TRUE(!nmea_verify_checksum("$GNGGA,201530.00*00"), "Invalid checksum rejected");

    ASSERT_TRUE(nmea_parse_sentence(&p, gga, &t), "Parse $GNGGA");
    ASSERT_TRUE(t.gps_fix_valid, "GPS fix valid");
    ASSERT_TRUE(t.gps_satellites == 11, "11 satellites");
    ASSERT_NEAR(t.latitude_deg, 38.5733, 0.0005, "Moab latitude +38.5733");
    ASSERT_NEAR(t.longitude_deg, -109.5508, 0.0005, "Moab longitude -109.5508");
    ASSERT_NEAR(t.elevation_ft, 4025.59f, 0.5f, "Elevation 1227m -> 4025.6ft");
    ASSERT_TRUE(t.time_valid && t.local_hour == 13 && t.local_minute == 15, "UTC 20:15 -7h -> 13:15");

    /* Streamed $GNRMC with u-blox 0xFF idle bytes and negative midnight wrap (02:30 - 8h -> 18:30) */
    nmea_parser_init(&p, -8);
    char rmc[128];
    append_nmea_checksum("$GNRMC,023000.00,A,3834.3980,N,10933.0480,W,56.48,274.5,291226,,,A", rmc, sizeof(rmc));

    uint8_t stream[160];
    size_t slen = 0;
    stream[slen++] = 0xFF;
    stream[slen++] = 0xFF;
    memcpy(&stream[slen], rmc, strlen(rmc));
    slen += strlen(rmc);
    stream[slen++] = 0xFF;

    int parsed = 0;
    parsed += nmea_feed_bytes(&p, stream, 18, &t);
    parsed += nmea_feed_bytes(&p, stream + 18, (uint16_t)(slen - 18), &t);
    ASSERT_TRUE(parsed == 1, "Streamed chunked RMC parsed");
    ASSERT_TRUE(t.metric_valid[METRIC_GPS_SPEED_MPH], "GPS speed valid");
    ASSERT_NEAR(t.metrics[METRIC_GPS_SPEED_MPH], 65.0f, 0.1f, "56.48 kn -> 65.0 mph");
    ASSERT_TRUE(t.metric_valid[METRIC_GPS_HEADING_DEG], "GPS heading valid");
    ASSERT_NEAR(t.metrics[METRIC_GPS_HEADING_DEG], 274.5f, 0.1f, "GPS COG 274.5 deg");
    ASSERT_TRUE(t.local_hour == 18 && t.local_minute == 30, "UTC 02:30 -8h wraps to 18:30");

    /* Void fix 'V' clears speed/heading validity */
    char rmc_void[128];
    append_nmea_checksum("$GNRMC,023005.00,V,,,,,,,291226,,,N", rmc_void, sizeof(rmc_void));
    ASSERT_TRUE(nmea_parse_sentence(&p, rmc_void, &t), "Parse void RMC");
    ASSERT_TRUE(!t.gps_fix_valid, "Fix invalid on V");
    ASSERT_TRUE(!t.metric_valid[METRIC_GPS_SPEED_MPH], "Speed cleared on V");
    ASSERT_TRUE(!t.metric_valid[METRIC_GPS_HEADING_DEG], "Heading cleared on V");
}

static void pack_rotvec_report(float qi, float qj, float qk, float qr, uint8_t acc, uint8_t out[14]) {
    memset(out, 0, 14);
    out[0] = 0x05;
    out[2] = acc & 0x03;
    int16_t vals[4] = {
        (int16_t)lroundf(qi * 16384.0f),
        (int16_t)lroundf(qj * 16384.0f),
        (int16_t)lroundf(qk * 16384.0f),
        (int16_t)lroundf(qr * 16384.0f)
    };
    for (int i = 0; i < 4; i++) {
        out[4 + i * 2]     = (uint8_t)(vals[i] & 0xFF);
        out[4 + i * 2 + 1] = (uint8_t)((vals[i] >> 8) & 0xFF);
    }
}

static void test_imu_math(void) {
    uint8_t rpt[14];
    imu_attitude_t att;

    /* Identity: North (0 deg), flat */
    pack_rotvec_report(0.0f, 0.0f, 0.0f, 1.0f, 3, rpt);
    ASSERT_TRUE(imu_parse_bno085_rotvec_report(rpt, sizeof(rpt), &att), "Parse identity report");
    ASSERT_NEAR(att.pitch_deg, 0.0f, 0.05f, "Identity pitch 0");
    ASSERT_NEAR(att.roll_deg, 0.0f, 0.05f, "Identity roll 0");
    ASSERT_NEAR(att.heading_deg, 0.0f, 0.05f, "Identity heading 0 (North)");
    ASSERT_TRUE(att.accuracy == 3, "Accuracy 3 extracted");

    /* Pure Pitch +20 deg around +X */
    float half_p = (20.0f * (float)M_PI / 180.0f) * 0.5f;
    pack_rotvec_report(sinf(half_p), 0.0f, 0.0f, cosf(half_p), 2, rpt);
    ASSERT_TRUE(imu_parse_bno085_rotvec_report(rpt, sizeof(rpt), &att), "Parse pitch +20 report");
    ASSERT_NEAR(att.pitch_deg, 20.0f, 0.1f, "Pitch +20 deg");
    ASSERT_NEAR(att.roll_deg, 0.0f, 0.1f, "Roll 0 deg");

    /* Pure Roll -25 deg around +Y */
    float half_r = (-25.0f * (float)M_PI / 180.0f) * 0.5f;
    pack_rotvec_report(0.0f, sinf(half_r), 0.0f, cosf(half_r), 3, rpt);
    ASSERT_TRUE(imu_parse_bno085_rotvec_report(rpt, sizeof(rpt), &att), "Parse roll -25 report");
    ASSERT_NEAR(att.roll_deg, -25.0f, 0.1f, "Roll -25 deg");
    ASSERT_NEAR(att.pitch_deg, 0.0f, 0.1f, "Pitch 0 deg");

    /* Compass East (90 deg CW = -90 deg CCW around +Z) */
    float half_east = (-90.0f * (float)M_PI / 180.0f) * 0.5f;
    pack_rotvec_report(0.0f, 0.0f, sinf(half_east), cosf(half_east), 3, rpt);
    ASSERT_TRUE(imu_parse_bno085_rotvec_report(rpt, sizeof(rpt), &att), "Parse East heading");
    ASSERT_NEAR(att.heading_deg, 90.0f, 0.1f, "Heading 90 deg (East)");

    /* Compass West (270 deg CW = +90 deg CCW around +Z) */
    float half_west = (90.0f * (float)M_PI / 180.0f) * 0.5f;
    pack_rotvec_report(0.0f, 0.0f, sinf(half_west), cosf(half_west), 3, rpt);
    ASSERT_TRUE(imu_parse_bno085_rotvec_report(rpt, sizeof(rpt), &att), "Parse West heading");
    ASSERT_NEAR(att.heading_deg, 270.0f, 0.1f, "Heading 270 deg (West)");

    /* Reject invalid report ID and short buffer */
    rpt[0] = 0x08;
    ASSERT_TRUE(!imu_parse_bno085_rotvec_report(rpt, sizeof(rpt), &att), "Reject non-0x05 report");
    rpt[0] = 0x05;
    ASSERT_TRUE(!imu_parse_bno085_rotvec_report(rpt, 10, &att), "Reject truncated report");
}

int main(void) {
    test_obd_mode01_and_mode22();
    test_obd_dtcs();
    test_nmea_parser();
    test_imu_math();

    printf("\n=== Firmware Parser Test Summary: %d passed, %d failed ===\n", g_pass, g_fail);
    return (g_fail == 0) ? 0 : 1;
}
