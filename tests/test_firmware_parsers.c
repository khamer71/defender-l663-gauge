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

    /* SAE Mode 01 Engine Oil Temp (015C): 0x4E = 78 -> 38.0 C -> 100.4 F (live L663 vector) */
    ASSERT_TRUE(obd_parse_poll_response(&st, OBD_POLL_JLR_OIL_TEMP, "7E8 03 41 5C 4E>", &t), "Oil 015C live parse");
    ASSERT_NEAR(t.metrics[METRIC_OIL_TEMP_F], 100.4f, 0.1f, "Oil 015C 100.4 F");

    /* SAE Mode 01 Engine Oil Temp warm: 0x8C = 140 -> 100.0 C -> 212.0 F */
    ASSERT_TRUE(obd_parse_poll_response(&st, OBD_POLL_JLR_OIL_TEMP, "41 5C 8C>", &t), "Oil 015C warm parse");
    ASSERT_NEAR(t.metrics[METRIC_OIL_TEMP_F], 212.0f, 0.1f, "Oil 015C 212.0 F");

    /* JLR Mode 22 Engine Oil Pressure (7E0 220415): live L663 vector 0x012C = 300 kPa = 43.51 PSI */
    ASSERT_TRUE(obd_parse_poll_response(&st, OBD_POLL_JLR_OIL_PRESSURE, "7E8 05 62 04 15 01 2C>", &t), "OilPress 220415 parse");
    ASSERT_TRUE(t.metric_valid[METRIC_OIL_PRESSURE_PSI], "OilPress valid");
    ASSERT_NEAR(t.metrics[METRIC_OIL_PRESSURE_PSI], 43.51f, 0.1f, "OilPress 43.5 PSI");

    /* JLR Mode 22 ZF 8HP Trans Temp (7E1 221E69): 0x86 = 134 -> 94.0 C -> 201.2 F */
    ASSERT_TRUE(obd_parse_poll_response(&st, OBD_POLL_JLR_TRANS_TEMP, "621E6986>", &t), "Trans 221E69 parse");
    ASSERT_NEAR(t.metrics[METRIC_TRANS_TEMP_F], 201.2f, 0.1f, "Trans 201.2 F");

    /* JLR Mode 22 ZF 8HP Torque Converter Temp (7E1 221F12): 0x40 = 64 -> 64*2-40 = 88.0 C -> 190.4 F */
    ASSERT_TRUE(obd_parse_poll_response(&st, OBD_POLL_JLR_TQ_CONV_TEMP, "7E9 04 62 1F 12 40>", &t), "TqConv 221F12 parse");
    ASSERT_NEAR(t.metrics[METRIC_TQ_CONV_TEMP_F], 190.4f, 0.1f, "TqConv 190.4 F");

    /* JLR Mode 22 48V MHEV SOC (7E4 22F45B): 0xC8 = 200 -> 78.43% */
    ASSERT_TRUE(obd_parse_poll_response(&st, OBD_POLL_JLR_MHEV_SOC, "62F45BC8>", &t), "48V SOC 22F45B parse");
    ASSERT_NEAR(t.metrics[METRIC_MHEV_SOC_PCT], 78.43f, 0.1f, "48V SOC 78.4%");

    /* UDS 7F 22 78 (ResponsePending) followed by valid JLR Mode 22 Trans Temp */
    ASSERT_TRUE(obd_parse_poll_response(&st, OBD_POLL_JLR_TRANS_TEMP, "7F 22 78\r62 1E 69 86>", &t),
                "Unframed UDS 7F 22 78 ResponsePending skipped before valid 62 reply");
    ASSERT_NEAR(t.metrics[METRIC_TRANS_TEMP_F], 201.2f, 0.1f, "Trans after unframed 7F 22 78 == 201.2 F");
    ASSERT_TRUE(obd_parse_poll_response(&st, OBD_POLL_JLR_TRANS_TEMP, "7E9 03 7F 22 78\r7E9 04 62 1E 69 86>", &t),
                "Framed UDS 7F 22 78 ResponsePending skipped before valid 62 reply");
    ASSERT_TRUE(!obd_parse_poll_response(&st, OBD_POLL_JLR_TRANS_TEMP, "7F 22 78\r>", &t),
                "Standalone 7F 22 78 without positive reply rejected");
    ASSERT_TRUE(!obd_parse_poll_response(&st, OBD_POLL_JLR_TRANS_TEMP, "62 1E 69 86\r7F 22 31>", &t),
                "Terminal UDS 7F 22 31 aborts reply even if stale 62 line present");
    ASSERT_TRUE(!obd_parse_poll_response(&st, OBD_POLL_JLR_TRANS_TEMP, "7F 22 78\r7F 22 31>", &t),
                "ResponsePending followed by terminal 7F 22 31 rejected");

    /* Negative/error responses must be rejected cleanly */
    ASSERT_TRUE(!obd_parse_poll_response(&st, OBD_POLL_COOLANT, "NO DATA\r>", &t), "Reject NO DATA");
    ASSERT_TRUE(!obd_parse_poll_response(&st, OBD_POLL_JLR_OIL_TEMP, "7F2231\r>", &t), "Reject UDS 7F");
    ASSERT_TRUE(!obd_parse_poll_response(&st, OBD_POLL_JLR_OIL_TEMP, "7E8 03 7F 22 31\r>", &t), "Reject framed UDS 7F");
    ASSERT_TRUE(!obd_parse_poll_response(&st, OBD_POLL_COOLANT, "UNABLE TO CONNECT>", &t), "Reject UNABLE");
    ASSERT_TRUE(!obd_parse_poll_response(&st, OBD_POLL_COOLANT, "ERROR\r>", &t), "Reject ERROR");
    ASSERT_TRUE(!obd_parse_poll_response(&st, OBD_POLL_COOLANT, "STOPPED\r>", &t), "Reject STOPPED");
    ASSERT_TRUE(!obd_parse_poll_response(&st, OBD_POLL_COOLANT, "", &t), "Reject empty");
    ASSERT_TRUE(!obd_parse_poll_response(&st, OBD_POLL_COOLANT, "?\r>", &t), "Reject garbage");
    ASSERT_TRUE(!obd_parse_poll_response(NULL, OBD_POLL_COOLANT, "410588>", &t), "Reject NULL state");
    ASSERT_TRUE(!obd_parse_poll_response(&st, OBD_POLL_COOLANT, NULL, &t), "Reject NULL raw");
    ASSERT_TRUE(!obd_parse_poll_response(&st, OBD_POLL_COOLANT, "410588>", NULL), "Reject NULL telem");

    /* Real adapter status lines ("SEARCHING...", "BUS INIT"), lowercase hex, and 11-bit CAN ID prefixes */
    ASSERT_TRUE(obd_parse_poll_response(&st, OBD_POLL_COOLANT, "SEARCHING...\r41 05 88\n\t>", &t),
                "SEARCHING prefix does not shift nibbles");
    ASSERT_NEAR(t.metrics[METRIC_COOLANT_F], 204.8f, 0.1f, "Coolant after SEARCHING == 204.8 F");
    ASSERT_TRUE(obd_parse_poll_response(&st, OBD_POLL_COOLANT, "BUS INIT: ...OK\r7E8 03 41 05 7f>", &t),
                "Legitimate 0x7F data byte with CAN ID + lowercase hex accepted");
    ASSERT_NEAR(t.metrics[METRIC_COOLANT_F], 188.6f, 0.1f, "Coolant 0x7F = 87C = 188.6 F");
    ASSERT_TRUE(obd_parse_poll_response(&st, OBD_POLL_JLR_TRANS_TEMP, "62 1e 69 86>", &t), "Lowercase hex Mode 22");
    ASSERT_NEAR(t.metrics[METRIC_TRANS_TEMP_F], 201.2f, 0.1f, "Lowercase trans 201.2 F");

    /* Extremes: 0x00 / 0xFF coolant, vacuum MAP < Baro, 0V / 65.535V, 0% / 100% SOC */
    ASSERT_TRUE(obd_parse_poll_response(&st, OBD_POLL_COOLANT, "410500>", &t), "Coolant 0x00");
    ASSERT_NEAR(t.metrics[METRIC_COOLANT_F], -40.0f, 0.1f, "Coolant min -40 F");
    ASSERT_TRUE(obd_parse_poll_response(&st, OBD_POLL_COOLANT, "4105FF>", &t), "Coolant 0xFF");
    ASSERT_NEAR(t.metrics[METRIC_COOLANT_F], 419.0f, 0.1f, "Coolant max 419 F");
    ASSERT_TRUE(obd_parse_poll_response(&st, OBD_POLL_MAP, "410B32>", &t), "MAP 50 kPa vacuum");
    ASSERT_TRUE(t.metrics[METRIC_BOOST_PSI] < -7.0f, "Vacuum gives negative boost PSI");
    ASSERT_TRUE(obd_parse_poll_response(&st, OBD_POLL_BATT_12V, "41420000>", &t), "12V 0x0000");
    ASSERT_NEAR(t.metrics[METRIC_BATT_12V], 0.0f, 0.01f, "12V 0.00V");
    ASSERT_TRUE(obd_parse_poll_response(&st, OBD_POLL_JLR_MHEV_SOC, "62F45BFF>", &t), "MHEV 0xFF");
    ASSERT_NEAR(t.metrics[METRIC_MHEV_SOC_PCT], 100.0f, 0.01f, "MHEV 100%");

    /* Wrong-PID & truncated payloads rejected for every single poll slot */
    ASSERT_TRUE(!obd_parse_poll_response(&st, OBD_POLL_COOLANT, "41 0C 1A F8>", &t), "Wrong PID coolant");
    ASSERT_TRUE(!obd_parse_poll_response(&st, OBD_POLL_BARO, "41 05 88>", &t), "Wrong PID baro");
    ASSERT_TRUE(!obd_parse_poll_response(&st, OBD_POLL_MAP, "41 05 88>", &t), "Wrong PID map");
    ASSERT_TRUE(!obd_parse_poll_response(&st, OBD_POLL_IAT, "41 05 88>", &t), "Wrong PID iat");
    ASSERT_TRUE(!obd_parse_poll_response(&st, OBD_POLL_ENGINE_LOAD, "41 05 88>", &t), "Wrong PID load");
    ASSERT_TRUE(!obd_parse_poll_response(&st, OBD_POLL_BATT_12V, "41 42 37>", &t), "Truncated 12V");
    ASSERT_TRUE(!obd_parse_poll_response(&st, OBD_POLL_JLR_OIL_TEMP, "41 05 88>", &t), "Wrong PID oil");
    ASSERT_TRUE(!obd_parse_poll_response(&st, OBD_POLL_JLR_OIL_PRESSURE, "62 04 15 01>", &t), "Truncated oilPress");
    ASSERT_TRUE(!obd_parse_poll_response(&st, OBD_POLL_JLR_TRANS_TEMP, "62 1E 69>", &t), "Truncated trans");
    ASSERT_TRUE(!obd_parse_poll_response(&st, OBD_POLL_JLR_TQ_CONV_TEMP, "62 1F 12>", &t), "Truncated tqConv");
    ASSERT_TRUE(!obd_parse_poll_response(&st, OBD_POLL_JLR_MHEV_SOC, "62 F4 5B>", &t), "Truncated mhev");
    ASSERT_TRUE(!obd_parse_poll_response(&st, OBD_POLL_COUNT, "41 05 88>", &t), "Invalid slot enum");

    /* Poll table & init command contract */
    obd_parser_init(NULL); /* NULL safe */
    ASSERT_TRUE(DEFENDER_OBD_INIT_CMD_COUNT == 8, "8 OBD init commands");
    for (int s = 0; s < OBD_POLL_COUNT; s++) {
        const obd_poll_entry_t *e = obd_get_poll_entry((obd_poll_slot_t)s);
        ASSERT_TRUE(e != NULL, "Poll table entry non-NULL");
        if (!e) continue;
        ASSERT_TRUE(e->slot == (obd_poll_slot_t)s, "Poll table slot matches index");
        ASSERT_TRUE(e->can_header && strlen(e->can_header) == 3, "Poll table 3-char CAN header");
        ASSERT_TRUE(e->command && strlen(e->command) >= 4, "Poll table command non-empty");
    }
    ASSERT_TRUE(obd_get_poll_entry((obd_poll_slot_t)-1)->slot == OBD_POLL_COOLANT, "Out-of-range -1 fallback");
    ASSERT_TRUE(obd_get_poll_entry(OBD_POLL_COUNT)->slot == OBD_POLL_COOLANT, "Out-of-range COUNT fallback");
}

static void test_obd_ext_chassis_and_mhev(void) {
    defender_telemetry_t t;
    memset(&t, 0, sizeof(t));

    /* Ext poll table contract & bounds */
    for (int i = 0; i < OBD_EXT_POLL_COUNT; i++) {
        const obd_ext_poll_entry_t *e = obd_get_ext_poll_entry((obd_ext_poll_slot_t)i);
        ASSERT_TRUE(e != NULL && e->slot == (obd_ext_poll_slot_t)i, "Ext poll entry matches index");
        if (!e) continue;
        ASSERT_TRUE(e->can_header && strlen(e->can_header) == 3, "Ext poll 3-char header");
        ASSERT_TRUE(e->tier == 1 || e->tier == 2, "Ext poll tier 1 or 2");
    }
    ASSERT_TRUE(obd_get_ext_poll_entry(OBD_EXT_POLL_COUNT)->slot == OBD_EXT_ENGINE_TORQUE, "Ext fallback");

    /* Live Defender L663 scan vectors */
    ASSERT_TRUE(obd_parse_ext_poll_response(OBD_EXT_ENGINE_TORQUE, "7E8 05 62 1E 00 02 42>", &t), "Torque parse");
    ASSERT_TRUE(t.engine_torque_valid, "Torque valid");
    ASSERT_NEAR(t.engine_torque_lbft, 42.63f, 0.1f, "Torque 57.8 Nm -> 42.6 lb-ft");

    ASSERT_TRUE(obd_parse_ext_poll_response(OBD_EXT_GEAR_ENGAGED, "7E9 04 62 1E 1F 46>", &t), "Gear P parse");
    ASSERT_TRUE(t.gear_valid && t.gear_raw == 0x46, "Gear raw 0x46");

    /* Live Defender L663 TCCM (761 -> 769) 22D125 Transfer Case Range Actuator Position */
    ASSERT_TRUE(obd_parse_ext_poll_response(OBD_EXT_TCASE_RANGE, "769 05 62 D1 25 00 00>", &t), "T-Case deadband cold");
    ASSERT_TRUE(!t.tcase_valid, "T-Case deadband stays invalid before first latch");
    ASSERT_TRUE(obd_parse_ext_poll_response(OBD_EXT_TCASE_RANGE, "769 05 62 D1 25 03 63>", &t), "T-Case 4-HI (+867)");
    ASSERT_TRUE(t.tcase_valid && t.tcase_high_range, "T-Case latched 4-HI");
    ASSERT_TRUE(obd_parse_ext_poll_response(OBD_EXT_TCASE_RANGE, "769 05 62 D1 25 00 10>", &t), "T-Case mid-shift hold");
    ASSERT_TRUE(t.tcase_valid && t.tcase_high_range, "T-Case mid-shift holds 4-HI");
    ASSERT_TRUE(obd_parse_ext_poll_response(OBD_EXT_TCASE_RANGE, "769 05 62 D1 25 FC DC>", &t), "T-Case 4-LO (-804)");
    ASSERT_TRUE(t.tcase_valid && !t.tcase_high_range, "T-Case latched 4-LO");

    /* Air Springs (FR=3B03->1, FL=3B04->0, RR=3B05->3, RL=3B06->2) */
    ASSERT_TRUE(obd_parse_ext_poll_response(OBD_EXT_AIR_SPRING_FR, "718 05 62 3B 03 00 A1>", &t), "Air FR");
    ASSERT_TRUE(obd_parse_ext_poll_response(OBD_EXT_AIR_SPRING_FL, "718 05 62 3B 04 00 A0>", &t), "Air FL");
    ASSERT_TRUE(obd_parse_ext_poll_response(OBD_EXT_AIR_SPRING_RR, "718 05 62 3B 05 00 99>", &t), "Air RR");
    ASSERT_TRUE(obd_parse_ext_poll_response(OBD_EXT_AIR_SPRING_RL, "718 05 62 3B 06 00 9A>", &t), "Air RL");
    ASSERT_NEAR(t.air_spring_psi[0], 32.0f, 0.05f, "Air FL 32.0 PSI");
    ASSERT_NEAR(t.air_spring_psi[1], 32.2f, 0.05f, "Air FR 32.2 PSI");
    ASSERT_NEAR(t.air_spring_psi[2], 30.8f, 0.05f, "Air RL 30.8 PSI");
    ASSERT_NEAR(t.air_spring_psi[3], 30.6f, 0.05f, "Air RR 30.6 PSI");

    ASSERT_TRUE(obd_parse_ext_poll_response(OBD_EXT_SUSP_HEIGHT, "718 04 62 3B 3C 04>", &t), "Susp height");
    ASSERT_TRUE(t.susp_height_valid && t.susp_height_raw == 0x04, "Height Normal 0x04");
    ASSERT_TRUE(obd_parse_ext_poll_response(OBD_EXT_TERRAIN_MODE, "718 04 62 3B 4D 00>", &t), "Terrain mode");
    ASSERT_TRUE(t.terrain_mode_valid && t.terrain_mode_raw == 0x00, "Terrain Auto 0x00");

    /* ISO-TP multi-frame 4-corner wheel speeds (7E6 222808) */
    const char *whl_iso = "00B\r0: 62 28 08 02 00 02 00\r1: 01 FF 02 01 00 00\r>";
    ASSERT_TRUE(obd_parse_ext_poll_response(OBD_EXT_WHEEL_SPEEDS, whl_iso, &t), "Wheel speeds ISO-TP");
    ASSERT_TRUE(t.wheel_speed_valid, "Wheel speeds valid");
    ASSERT_NEAR(t.wheel_speed_mph[0], 512.0f * (16313.0f / 250000.0f) * 0.621371f, 0.1f, "FL wheel speed");

    /* TPMS Pressures (FL=2076->0, FR=2077->1, RR=2078->3, RL=2079->2, Spare=207A) */
    ASSERT_TRUE(obd_parse_ext_poll_response(OBD_EXT_TPMS_FL, "759 05 62 20 76 00 EB>", &t), "TPMS FL");
    ASSERT_TRUE(obd_parse_ext_poll_response(OBD_EXT_TPMS_FR, "759 05 62 20 77 00 EC>", &t), "TPMS FR");
    ASSERT_TRUE(obd_parse_ext_poll_response(OBD_EXT_TPMS_RR, "759 05 62 20 78 00 CE>", &t), "TPMS RR");
    ASSERT_TRUE(obd_parse_ext_poll_response(OBD_EXT_TPMS_RL, "759 05 62 20 79 00 CD>", &t), "TPMS RL");
    ASSERT_NEAR(t.tire_psi[0], 46.8f, 0.15f, "TPMS FL 46.8 PSI");
    ASSERT_NEAR(t.tire_psi[1], 47.0f, 0.15f, "TPMS FR 47.0 PSI");
    ASSERT_NEAR(t.tire_psi[2], 40.8f, 0.15f, "TPMS RL 40.8 PSI");
    ASSERT_NEAR(t.tire_psi[3], 41.0f, 0.15f, "TPMS RR 41.0 PSI");

    /* TPMS Temps */
    ASSERT_TRUE(obd_parse_ext_poll_response(OBD_EXT_TIRE_TEMP_FL, "759 04 62 2A 0A 3A>", &t), "Tire temp FL");
    ASSERT_TRUE(obd_parse_ext_poll_response(OBD_EXT_TIRE_TEMP_FR, "759 04 62 2A 0B 3A>", &t), "Tire temp FR");
    ASSERT_TRUE(obd_parse_ext_poll_response(OBD_EXT_TIRE_TEMP_RL, "759 04 62 2A 0C 39>", &t), "Tire temp RL");
    ASSERT_TRUE(obd_parse_ext_poll_response(OBD_EXT_TIRE_TEMP_RR, "759 04 62 2A 0D 39>", &t), "Tire temp RR");
    ASSERT_NEAR(t.tire_temp_f[0], 46.4f, 0.1f, "Tire temp FL 46.4 F");
    ASSERT_NEAR(t.tire_temp_f[2], 44.6f, 0.1f, "Tire temp RL 44.6 F");

    /* 48V MHEV Health (Pack V, Cell Max/Min, Temp Max/Min) */
    ASSERT_TRUE(obd_parse_ext_poll_response(OBD_EXT_MHEV_PACK_V, "7EC 05 62 49 0F 11 C8>", &t), "48V Pack V");
    ASSERT_NEAR(t.mhev_pack_v, 45.52f, 0.01f, "48V Pack V 45.52V");
    ASSERT_TRUE(obd_parse_ext_poll_response(OBD_EXT_MHEV_CELL_MAX, "7EC 05 62 49 03 0C B1>", &t), "48V Cell Max");
    ASSERT_TRUE(!t.mhev_cells_valid, "Cells valid only after both max & min");
    ASSERT_TRUE(obd_parse_ext_poll_response(OBD_EXT_MHEV_CELL_MIN, "7EC 05 62 49 04 0C AD>", &t), "48V Cell Min");
    ASSERT_TRUE(t.mhev_cells_valid && t.mhev_cell_max_mv == 3249 && t.mhev_cell_min_mv == 3245, "Cells 3249/3245mV");
    ASSERT_TRUE(obd_parse_ext_poll_response(OBD_EXT_MHEV_TEMP_MAX, "7EC 04 62 49 05 40>", &t), "48V Temp Max");
    ASSERT_TRUE(obd_parse_ext_poll_response(OBD_EXT_MHEV_TEMP_MIN, "7EC 04 62 49 06 3E>", &t), "48V Temp Min");
    ASSERT_NEAR(t.mhev_temp_max_f, 75.2f, 0.1f, "48V Temp Max 75.2F");
    ASSERT_NEAR(t.mhev_temp_min_f, 71.6f, 0.1f, "48V Temp Min 71.6F");

    /* Reverse temp arrival order (MIN before MAX) */
    defender_telemetry_t t2;
    memset(&t2, 0, sizeof(t2));
    ASSERT_TRUE(obd_parse_ext_poll_response(OBD_EXT_MHEV_TEMP_MIN, "62 49 06 3E>", &t2), "48V Temp Min first");
    ASSERT_TRUE(t2.mhev_temp_valid && fabsf(t2.mhev_temp_max_f - 71.6f) < 0.1f, "Temp max initialized to min");

    /* Error / NULL / truncated / wrong-DID rejections across all ext slots */
    ASSERT_TRUE(!obd_parse_ext_poll_response(OBD_EXT_ENGINE_TORQUE, NULL, &t), "Ext NULL raw");
    ASSERT_TRUE(!obd_parse_ext_poll_response(OBD_EXT_ENGINE_TORQUE, "62 1E 00 02 42>", NULL), "Ext NULL telem");
    ASSERT_TRUE(!obd_parse_ext_poll_response(OBD_EXT_ENGINE_TORQUE, "NO DATA>", &t), "Ext NO DATA");
    ASSERT_TRUE(!obd_parse_ext_poll_response(OBD_EXT_ENGINE_TORQUE, "62 1E 00>", &t), "Ext short");
    ASSERT_TRUE(!obd_parse_ext_poll_response(OBD_EXT_POLL_COUNT, "62 1E 00 02 42>", &t), "Ext invalid slot");
    for (int i = 0; i < OBD_EXT_POLL_COUNT; i++) {
        ASSERT_TRUE(!obd_parse_ext_poll_response((obd_ext_poll_slot_t)i, "62 FF FF 00 00>", &t),
                    "Ext wrong DID rejected");
    }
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

    /* ISO-TP multi-frame with 3-char byte-count header "00E" + 0:/1:/2: frame indexes */
    const char *isotp_dtcs =
        "00E\r"
        "0: 43 06 02 99 C1 00\r"
        "1: 02 17 02 18 05 62\r"
        "2: 03 00 00 00\r>";
    ASSERT_TRUE(obd_parse_dtc_response(isotp_dtcs, &t), "Parse ISO-TP multi-frame DTCs");
    ASSERT_TRUE(t.dtc_count == 6, "ISO-TP decoded all 6 DTCs");
    ASSERT_TRUE(strcmp(t.dtc_codes[0], "P0299") == 0 && strcmp(t.dtc_codes[5], "P0300") == 0,
                "ISO-TP first & last DTC match");

    /* Multi-ECU reply (ECM clean 43 00 + TCM fault 43 01 07 11) */
    ASSERT_TRUE(obd_parse_dtc_response("43 00\r43 01 07 11\r>", &t), "Parse multi-ECU DTCs");
    ASSERT_TRUE(t.dtc_count == 1 && strcmp(t.dtc_codes[0], "P0711") == 0, "Multi-ECU decoded TCM P0711");

    /* BUS INIT: OK colon must NOT trigger ISO-TP branch; multi-ECU duplicates deduplicated */
    ASSERT_TRUE(obd_parse_dtc_response(
        "BUS INIT: OK\r7E8 04 43 02 02 99 41 23\r7E9 04 43 02 82 45 02 99\r>", &t),
        "BUS INIT colon + multi-ECU DTC dedup");
    ASSERT_TRUE(t.dtc_count == 3 &&
                strcmp(t.dtc_codes[0], "P0299") == 0 &&
                strcmp(t.dtc_codes[1], "C0123") == 0 &&
                strcmp(t.dtc_codes[2], "B0245") == 0,
                "Multi-ECU deduped P0299/C0123/B0245 cleanly");

    /* ResponsePending before Mode 03 DTC reply */
    ASSERT_TRUE(obd_parse_dtc_response("7F 03 78\r43 01 02 99\r>", &t), "7F 03 78 before 43 DTC");
    ASSERT_TRUE(t.dtc_count == 1 && strcmp(t.dtc_codes[0], "P0299") == 0, "Decoded P0299 after 7F 03 78");

    /* 10-DTC multi-frame overflow must cap safely at DEFENDER_MAX_DTCS (8) */
    const char *ten_dtcs =
        "016\r"
        "0: 43 0A 01 18 01 28\r"
        "1: 01 71 01 74 02 17 02 18\r"
        "2: 02 99 03 00 05 62 05 63\r"
        "3: 07 11 0A 7F\r>";
    ASSERT_TRUE(obd_parse_dtc_response(ten_dtcs, &t), "Parse 10-DTC overflow frame");
    ASSERT_TRUE(t.dtc_count == DEFENDER_MAX_DTCS, "DTC count capped at DEFENDER_MAX_DTCS (8)");

    /* B-prefix, P0001, unknown fallback description, NULL guards, and UDS 7F rejection */
    char code[8];
    ASSERT_TRUE(obd_decode_dtc_bytes(0x81, 0x23, code) && strcmp(code, "B0123") == 0, "B-prefix DTC");
    ASSERT_TRUE(obd_decode_dtc_bytes(0x00, 0x01, code) && strcmp(code, "P0001") == 0, "P0001 DTC");
    ASSERT_TRUE(!obd_decode_dtc_bytes(0x00, 0x00, code), "00 00 empty DTC rejected");
    ASSERT_TRUE(!obd_decode_dtc_bytes(0x02, 0x99, NULL), "NULL out_code rejected");
    ASSERT_TRUE(strcmp(obd_lookup_dtc_description("B0123"), "Active ECU Fault Code") == 0, "Unknown DTC fallback");
    ASSERT_TRUE(strcmp(obd_lookup_dtc_description(NULL), "Diagnostic Trouble Code") == 0, "NULL DTC desc");
    ASSERT_TRUE(!obd_parse_dtc_response("7F 03 43\r>", &t), "UDS 7F 03 43 rejected");
    ASSERT_TRUE(!obd_parse_dtc_response("NO DATA\r>", &t), "NO DATA DTC rejected");
    ASSERT_TRUE(!obd_parse_dtc_response("41 05 88\r>", &t), "Non-0x43 reply rejected");
    ASSERT_TRUE(!obd_parse_dtc_response(NULL, &t) && !obd_parse_dtc_response("43 00>", NULL), "NULL DTC guards");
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
    size_t rmc_len = strlen(rmc);
    for (size_t i = 0; i < rmc_len; i++) {
        stream[slen++] = (uint8_t)rmc[i];
    }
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

    /* Adversarial checksum & sentence guards */
    nmea_parser_init(NULL, 0);
    ASSERT_TRUE(!nmea_verify_checksum(NULL), "Checksum NULL rejected");
    ASSERT_TRUE(!nmea_verify_checksum(""), "Checksum empty rejected");
    ASSERT_TRUE(!nmea_verify_checksum("GNGGA,1,2*00"), "Checksum missing $ rejected");
    ASSERT_TRUE(!nmea_verify_checksum("$GNGGA,1,2"), "Checksum missing * rejected");
    ASSERT_TRUE(!nmea_verify_checksum("$GNGGA*"), "Checksum truncated after *");
    ASSERT_TRUE(!nmea_verify_checksum("$GNGGA*5"), "Checksum 1 hex char rejected");
    ASSERT_TRUE(!nmea_verify_checksum("$GNGGA*ZZ"), "Checksum non-hex rejected");

    /* Lowercase hex checksum + Southern/Eastern hemisphere (Sydney) + positive UTC offset wrap */
    nmea_parser_init(&p, +3);
    char sydney[128];
    append_nmea_checksum("$GNGGA,231500.00,3352.1280,S,15112.5580,E,1,09,0.9,10.0,M,0.0,M,,", sydney, sizeof(sydney));
    /* Force checksum hex to lowercase to exercise 'a'..'f' branch */
    for (char *q = strchr(sydney, '*'); q && *q; q++) {
        if (*q >= 'A' && *q <= 'F') *q = (char)(*q - 'A' + 'a');
    }
    ASSERT_TRUE(nmea_parse_sentence(&p, sydney, &t), "Parse Sydney S/E GGA lowercase checksum");
    ASSERT_NEAR(t.latitude_deg, -33.8688, 0.001, "Sydney S latitude");
    ASSERT_NEAR(t.longitude_deg, 151.2093, 0.001, "Sydney E longitude");
    ASSERT_TRUE(t.local_hour == 2 && t.local_minute == 15, "UTC 23:15 +3h wraps to 02:15");

    /* Short talker OOB regression test ("$,1,2,3,4,5,6*HH") + unsupported GSV + short GGA/RMC */
    char short_talk[64], gsv[128], short_gga[64], bad_utc[128];
    append_nmea_checksum("$,1,2,3,4,5,6", short_talk, sizeof(short_talk));
    ASSERT_TRUE(!nmea_parse_sentence(&p, short_talk, &t), "Short talker rejected without OOB read");
    append_nmea_checksum("$GNGSV,3,1,11,01,45,120,40,02,30,210,38,03,20,300,35", gsv, sizeof(gsv));
    ASSERT_TRUE(!nmea_parse_sentence(&p, gsv, &t), "Unsupported $GNGSV returns false");
    append_nmea_checksum("$GNGGA,120000,1,N,2,W,1,5", short_gga, sizeof(short_gga));
    ASSERT_TRUE(!nmea_parse_sentence(&p, short_gga, &t), "Truncated GGA (<10 fields) rejected");

    /* Non-digit UTC ("1/00") and out-of-range ("256000") must NOT set time_valid */
    t.time_valid = false;
    append_nmea_checksum("$GNRMC,1/0000.00,A,,,,,0.0,,291226,,,A", bad_utc, sizeof(bad_utc));
    ASSERT_TRUE(nmea_parse_sentence(&p, bad_utc, &t), "RMC with empty lat/lon/cog parses");
    ASSERT_TRUE(!t.time_valid, "Non-digit UTC 1/00 rejected");
    append_nmea_checksum("$GNGGA,256000.00,,,,,0,0,99.9,,M,,M,,", bad_utc, sizeof(bad_utc));
    ASSERT_TRUE(nmea_parse_sentence(&p, bad_utc, &t), "GGA fix=0 parsed");
    ASSERT_TRUE(!t.time_valid && !t.gps_fix_valid && !t.metric_valid[METRIC_GPS_SPEED_MPH],
                "GGA fix=0 clears GPS metrics & rejects 256000 UTC");

    /* Overlong sentence (>=128 chars) & byte-stream overflow recovery */
    char huge[200];
    memset(huge, '1', 160);
    huge[0] = '$'; huge[1] = 'G'; huge[2] = 'N'; huge[3] = 'G'; huge[4] = 'G'; huge[5] = 'A'; huge[6] = ',';
    huge[160] = '\0';
    char huge_cs[220];
    append_nmea_checksum(huge, huge_cs, sizeof(huge_cs));
    ASSERT_TRUE(!nmea_parse_sentence(&p, huge_cs, &t), "Sentence >= 128 bytes rejected");
    ASSERT_TRUE(nmea_feed_bytes(&p, (const uint8_t *)huge_cs, (uint16_t)strlen(huge_cs), &t) == 0,
                "Overflowing line discarded cleanly");
    uint8_t noise_then_valid[200];
    size_t nl = 0;
    noise_then_valid[nl++] = 0x00;
    noise_then_valid[nl++] = 'X';
    noise_then_valid[nl++] = '$';
    noise_then_valid[nl++] = 'B';
    memcpy(&noise_then_valid[nl], gga, strlen(gga));
    nl += strlen(gga);
    int p_cnt = 0;
    for (size_t i = 0; i < nl; i++) {
        p_cnt += nmea_feed_bytes(&p, &noise_then_valid[i], 1, &t);
    }
    ASSERT_TRUE(p_cnt == 1, "1-byte-at-a-time streaming recovers after overflow & mid-frame $");
    ASSERT_TRUE(nmea_feed_bytes(NULL, noise_then_valid, 4, &t) == 0, "NULL feed guard");
}

static void pack_rotvec_report(float qi, float qj, float qk, float qr, uint8_t acc, uint8_t out[14]) {
    memset(out, 0, 14);
    out[0] = 0x05;
    out[2] = acc & 0x03;
    const int16_t vals[4] = {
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

static void quat_mul(float ax, float ay, float az, float aw,
                     float bx, float by, float bz, float bw,
                     float *ox, float *oy, float *oz, float *ow) {
    *ow = aw * bw - ax * bx - ay * by - az * bz;
    *ox = aw * bx + ax * bw + ay * bz - az * by;
    *oy = aw * by - ax * bz + ay * bw + az * bx;
    *oz = aw * bz + ax * by - ay * bx + az * bw;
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

    /* Compass South (180 deg) & West (270 deg) */
    pack_rotvec_report(0.0f, 0.0f, 1.0f, 0.0f, 3, rpt);
    ASSERT_TRUE(imu_parse_bno085_rotvec_report(rpt, sizeof(rpt), &att), "Parse South heading");
    ASSERT_NEAR(att.heading_deg, 180.0f, 0.1f, "Heading 180 deg (South)");
    float half_west = (90.0f * (float)M_PI / 180.0f) * 0.5f;
    pack_rotvec_report(0.0f, 0.0f, sinf(half_west), cosf(half_west), 3, rpt);
    ASSERT_TRUE(imu_parse_bno085_rotvec_report(rpt, sizeof(rpt), &att), "Parse West heading");
    ASSERT_NEAR(att.heading_deg, 270.0f, 0.1f, "Heading 270 deg (West)");

    /* Combined 30 deg Pitch + 30 deg Roll facing North (H1 heading sign regression test!) */
    float hp30 = (30.0f * (float)M_PI / 180.0f) * 0.5f;
    float qx, qy, qz, qw;
    quat_mul(sinf(hp30), 0.0f, 0.0f, cosf(hp30),
             0.0f, sinf(hp30), 0.0f, cosf(hp30),
             &qx, &qy, &qz, &qw);
    imu_quat_to_attitude(qx, qy, qz, qw, 3, &att);
    ASSERT_NEAR(att.pitch_deg, 30.0f, 0.1f, "Combined slope pitch == +30 deg");
    ASSERT_NEAR(att.roll_deg,  30.0f, 0.1f, "Combined slope roll == +30 deg");
    ASSERT_NEAR(att.heading_deg, 0.0f, 0.1f, "Combined slope heading == 0 deg (no 16 deg sign error)");

    /* Combined 3-axis rotation: heading=135 deg (yaw=-135 deg), pitch=+15 deg, roll=-10 deg */
    float hz = (-135.0f * (float)M_PI / 180.0f) * 0.5f;
    float hp15 = (15.0f * (float)M_PI / 180.0f) * 0.5f;
    float hr10 = (-10.0f * (float)M_PI / 180.0f) * 0.5f;
    float tx, ty, tz, tw;
    quat_mul(0.0f, 0.0f, sinf(hz), cosf(hz), sinf(hp15), 0.0f, 0.0f, cosf(hp15), &tx, &ty, &tz, &tw);
    quat_mul(tx, ty, tz, tw, 0.0f, sinf(hr10), 0.0f, cosf(hr10), &qx, &qy, &qz, &qw);
    imu_quat_to_attitude(qx, qy, qz, qw, 3, &att);
    ASSERT_NEAR(att.pitch_deg,   15.0f, 0.1f, "3-axis pitch == +15 deg");
    ASSERT_NEAR(att.roll_deg,   -10.0f, 0.1f, "3-axis roll == -10 deg");
    ASSERT_NEAR(att.heading_deg, 135.0f, 0.1f, "3-axis heading == 135 deg");

    /* Degenerate / NaN / Inf quaternions -> safe zeroed finite attitude */
    imu_quat_to_attitude(0.0f, 0.0f, 0.0f, 0.0f, 3, &att);
    ASSERT_TRUE(att.pitch_deg == 0.0f && att.roll_deg == 0.0f && att.heading_deg == 0.0f && att.accuracy == 0,
                "Zero quaternion safely zeroed");
    imu_quat_to_attitude(NAN, 0.0f, 0.0f, 1.0f, 3, &att);
    ASSERT_TRUE(isfinite(att.pitch_deg) && isfinite(att.roll_deg) && isfinite(att.heading_deg) && att.accuracy == 0,
                "NaN quaternion safely zeroed");
    imu_quat_to_attitude(INFINITY, 0.0f, 0.0f, 1.0f, 3, &att);
    ASSERT_TRUE(isfinite(att.pitch_deg) && att.accuracy == 0, "Inf quaternion safely zeroed");

    /* Gimbal lock (+90 / -90 pitch) + non-unit scaling + tiny yaw wrap to 0.0 */
    imu_quat_to_attitude(0.70710678f, 0.0f, 0.0f, 0.70710678f, 3, &att);
    ASSERT_NEAR(att.pitch_deg, 90.0f, 0.2f, "Gimbal +90 pitch");
    imu_quat_to_attitude(-0.70710678f, 0.0f, 0.0f, 0.70710678f, 3, &att);
    ASSERT_NEAR(att.pitch_deg, -90.0f, 0.2f, "Gimbal -90 pitch");
    imu_quat_to_attitude(0.0f, 0.0f, 1e-8f, 1.0f, 3, &att);
    ASSERT_TRUE(att.heading_deg >= 0.0f && att.heading_deg < 360.0f, "Tiny positive yaw wraps to [0, 360)");
    imu_quat_to_attitude(0.0f, 0.0f, 0.0f, 3.0f, 0xFE, &att);
    ASSERT_NEAR(att.heading_deg, 0.0f, 0.05f, "Non-unit scaling invariance");
    ASSERT_TRUE(att.accuracy == 2, "Accuracy masked to lower 2 bits");
    imu_quat_to_attitude(0.0f, 0.0f, 0.0f, 1.0f, 3, NULL); /* NULL safe */

    /* Reject invalid report ID, short buffer (11 bytes), NULL args, and accept exact 12 bytes */
    pack_rotvec_report(0.0f, 0.0f, 0.0f, 1.0f, 3, rpt);
    ASSERT_TRUE(imu_parse_bno085_rotvec_report(rpt, 12, &att), "Accept exact 12-byte report");
    ASSERT_TRUE(!imu_parse_bno085_rotvec_report(rpt, 11, &att), "Reject 11-byte report");
    ASSERT_TRUE(!imu_parse_bno085_rotvec_report(NULL, 12, &att), "Reject NULL report");
    ASSERT_TRUE(!imu_parse_bno085_rotvec_report(rpt, 12, NULL), "Reject NULL out");
    rpt[0] = 0x08;
    ASSERT_TRUE(!imu_parse_bno085_rotvec_report(rpt, sizeof(rpt), &att), "Reject non-0x05 report");
}

int main(void) {
    test_obd_mode01_and_mode22();
    test_obd_ext_chassis_and_mhev();
    test_obd_dtcs();
    test_nmea_parser();
    test_imu_math();

    printf("\n=== Firmware Parser Test Summary: %d passed, %d failed ===\n", g_pass, g_fail);
    return (g_fail == 0) ? 0 : 1;
}
