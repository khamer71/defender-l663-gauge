#include "obd_protocol.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

const char * const DEFENDER_OBD_INIT_CMDS[] = {
    "ATZ",    /* Reset STN2120 */
    "ATE0",   /* Echo off */
    "ATL0",   /* Linefeeds off */
    "ATS0",   /* Spaces off for compact parsing */
    "ATH0",   /* Headers off for Mode 01/22 data replies */
    "ATCAF1", /* CAN Auto Formatting ON */
    "ATSP6",  /* ISO 15765-4 CAN 11-bit 500 kbps (L663 HS-CAN) */
    "ATAT2"   /* Aggressive adaptive timing */
};
const size_t DEFENDER_OBD_INIT_CMD_COUNT = sizeof(DEFENDER_OBD_INIT_CMDS) / sizeof(DEFENDER_OBD_INIT_CMDS[0]);

/* Verified L663 P400 (Ingenium 3.0L I6 MHEV + ZF 8HP76) Mode 01 + JLR Mode 22 PIDs */
static const obd_poll_entry_t kPollTable[OBD_POLL_COUNT] = {
    [OBD_POLL_COOLANT]          = { OBD_POLL_COOLANT,          "7E0", "01051",  METRIC_COOLANT_F },
    [OBD_POLL_BARO]             = { OBD_POLL_BARO,             "7E0", "01331",  METRIC_BOOST_PSI },
    [OBD_POLL_MAP]              = { OBD_POLL_MAP,              "7E0", "010B1",  METRIC_BOOST_PSI },
    [OBD_POLL_IAT]              = { OBD_POLL_IAT,              "7E0", "010F1",  METRIC_IAT_F },
    [OBD_POLL_ENGINE_LOAD]      = { OBD_POLL_ENGINE_LOAD,      "7E0", "01041",  METRIC_ENGINE_LOAD_PCT },
    [OBD_POLL_BATT_12V]         = { OBD_POLL_BATT_12V,         "7E0", "01421",  METRIC_BATT_12V },
    [OBD_POLL_JLR_OIL_TEMP]     = { OBD_POLL_JLR_OIL_TEMP,     "7E0", "015C1",  METRIC_OIL_TEMP_F },
    [OBD_POLL_JLR_OIL_PRESSURE] = { OBD_POLL_JLR_OIL_PRESSURE, "7E0", "220415", METRIC_OIL_PRESSURE_PSI },
    [OBD_POLL_JLR_TRANS_TEMP]   = { OBD_POLL_JLR_TRANS_TEMP,   "7E1", "221E69", METRIC_TRANS_TEMP_F },
    [OBD_POLL_JLR_TQ_CONV_TEMP] = { OBD_POLL_JLR_TQ_CONV_TEMP, "7E1", "221F12", METRIC_TQ_CONV_TEMP_F },
    [OBD_POLL_JLR_MHEV_SOC]     = { OBD_POLL_JLR_MHEV_SOC,     "7E4", "22F45B", METRIC_MHEV_SOC_PCT }
};

static const obd_ext_poll_entry_t kExtPollTable[OBD_EXT_POLL_COUNT] = {
    [OBD_EXT_ENGINE_TORQUE] = { OBD_EXT_ENGINE_TORQUE, "7E0", "221E00", 1 },
    [OBD_EXT_GEAR_ENGAGED]  = { OBD_EXT_GEAR_ENGAGED,  "7E1", "221E1F", 1 },
    [OBD_EXT_TCASE_RANGE]   = { OBD_EXT_TCASE_RANGE,   "7E1", "22201C", 1 },
    [OBD_EXT_AIR_SPRING_FR] = { OBD_EXT_AIR_SPRING_FR, "710", "223B03", 1 },
    [OBD_EXT_AIR_SPRING_FL] = { OBD_EXT_AIR_SPRING_FL, "710", "223B04", 1 },
    [OBD_EXT_AIR_SPRING_RR] = { OBD_EXT_AIR_SPRING_RR, "710", "223B05", 1 },
    [OBD_EXT_AIR_SPRING_RL] = { OBD_EXT_AIR_SPRING_RL, "710", "223B06", 1 },
    [OBD_EXT_SUSP_HEIGHT]   = { OBD_EXT_SUSP_HEIGHT,   "710", "223B3C", 1 },
    [OBD_EXT_TERRAIN_MODE]  = { OBD_EXT_TERRAIN_MODE,  "710", "223B4D", 1 },
    [OBD_EXT_WHEEL_SPEEDS]  = { OBD_EXT_WHEEL_SPEEDS,  "7E6", "222808", 1 },
    [OBD_EXT_TPMS_FL]       = { OBD_EXT_TPMS_FL,       "751", "222076", 2 },
    [OBD_EXT_TPMS_FR]       = { OBD_EXT_TPMS_FR,       "751", "222077", 2 },
    [OBD_EXT_TPMS_RR]       = { OBD_EXT_TPMS_RR,       "751", "222078", 2 },
    [OBD_EXT_TPMS_RL]       = { OBD_EXT_TPMS_RL,       "751", "222079", 2 },
    [OBD_EXT_TPMS_SPARE]    = { OBD_EXT_TPMS_SPARE,    "751", "22207A", 2 },
    [OBD_EXT_TIRE_TEMP_FL]  = { OBD_EXT_TIRE_TEMP_FL,  "751", "222A0A", 2 },
    [OBD_EXT_TIRE_TEMP_FR]  = { OBD_EXT_TIRE_TEMP_FR,  "751", "222A0B", 2 },
    [OBD_EXT_TIRE_TEMP_RL]  = { OBD_EXT_TIRE_TEMP_RL,  "751", "222A0C", 2 },
    [OBD_EXT_TIRE_TEMP_RR]  = { OBD_EXT_TIRE_TEMP_RR,  "751", "222A0D", 2 },
    [OBD_EXT_MHEV_PACK_V]   = { OBD_EXT_MHEV_PACK_V,   "7E4", "22490F", 2 },
    [OBD_EXT_MHEV_CELL_MAX] = { OBD_EXT_MHEV_CELL_MAX, "7E4", "224903", 2 },
    [OBD_EXT_MHEV_CELL_MIN] = { OBD_EXT_MHEV_CELL_MIN, "7E4", "224904", 2 },
    [OBD_EXT_MHEV_TEMP_MAX] = { OBD_EXT_MHEV_TEMP_MAX, "7E4", "224905", 2 },
    [OBD_EXT_MHEV_TEMP_MIN] = { OBD_EXT_MHEV_TEMP_MIN, "7E4", "224906", 2 }
};

void obd_parser_init(obd_parser_state_t *st) {
    if (!st) return;
    st->baro_kpa = 101.325f; /* Sea-level fallback until PID 0133 replies */
    st->baro_valid = false;
    st->active_header[0] = '\0';
}

const obd_poll_entry_t *obd_get_poll_entry(obd_poll_slot_t slot) {
    if ((unsigned)slot >= OBD_POLL_COUNT) return &kPollTable[OBD_POLL_COOLANT];
    return &kPollTable[slot];
}

const obd_ext_poll_entry_t *obd_get_ext_poll_entry(obd_ext_poll_slot_t slot) {
    if ((unsigned)slot >= OBD_EXT_POLL_COUNT) return &kExtPollTable[OBD_EXT_ENGINE_TORQUE];
    return &kExtPollTable[slot];
}

static int hex_nibble(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

/* Extracts hex bytes from a single cleaned ELM327 line.
   Skips non-hex status lines ("SEARCHING...", "BUS INIT", "OK"), skips standalone
   3-hex-char ISO-TP byte-count lines ("00E"), strips "<hex>:" frame index prefixes,
   and strips optional leading 3-hex-char CAN header tokens ("7E8 "). */
static size_t extract_line_hex_bytes(const char *start, size_t len, uint8_t *out, size_t max_bytes) {
    while (len > 0 && (*start == ' ' || *start == '\t' || *start == '>')) {
        start++;
        len--;
    }
    while (len > 0 && (start[len - 1] == ' ' || start[len - 1] == '\t' || start[len - 1] == '>')) {
        len--;
    }
    if (len == 0) return 0;

    /* Strip ISO-TP frame index prefix like "0:" / "1:" */
    if (len >= 2 && hex_nibble(start[0]) >= 0 && start[1] == ':') {
        start += 2;
        len -= 2;
        while (len > 0 && (*start == ' ' || *start == '\t')) {
            start++;
            len--;
        }
        if (len == 0) return 0;
    }

    /* Strip optional spaced 11-bit CAN ID prefix like "7E8 03 41 05 88" */
    if (len >= 4 &&
        hex_nibble(start[0]) >= 0 && hex_nibble(start[1]) >= 0 && hex_nibble(start[2]) >= 0 &&
        (start[3] == ' ' || start[3] == '\t')) {
        start += 4;
        len -= 4;
        while (len > 0 && (*start == ' ' || *start == '\t')) {
            start++;
            len--;
        }
    }

    /* Validate that all remaining non-space characters on this line are hex digits.
       This cleanly rejects status lines like "SEARCHING...", "BUS INIT", "OK", "?". */
    char clean[256];
    size_t clen = 0;
    for (size_t i = 0; i < len; i++) {
        char ch = start[i];
        if (ch == ' ' || ch == '\t' || ch == '>') continue;
        if (hex_nibble(ch) < 0) return 0;
        if (clen + 1 < sizeof(clean)) {
            clean[clen++] = ch;
        }
    }

    /* Reject standalone odd-nibble lines such as 3-hex-char ISO-TP length headers ("00E") */
    if (clen < 2 || (clen % 2) != 0) return 0;

    size_t count = 0;
    for (size_t i = 0; i + 1 < clen && count < max_bytes; i += 2) {
        int hi = hex_nibble(clean[i]);
        int lo = hex_nibble(clean[i + 1]);
        out[count++] = (uint8_t)((hi << 4) | lo);
    }
    return count;
}

/* Detects UDS 0x7F <sid> 0x78 (ResponsePending) which JLR ECUs emit before the real 0x62 reply */
static bool is_uds_response_pending(const uint8_t *bytes, size_t n) {
    if (n >= 3 && bytes[0] == 0x7F && bytes[2] == 0x78) return true;
    if (n >= 4 && bytes[0] <= 0x07 && bytes[1] == 0x7F && bytes[3] == 0x78) return true;
    return false;
}

/* Detects terminal UDS/OBD Negative Response frames (NRC != 0x78):
   7F <sid> <nrc> or <pci_len> 7F <sid> <nrc> */
static bool is_uds_negative_response(const uint8_t *bytes, size_t n) {
    if (n >= 3 && bytes[0] == 0x7F && bytes[2] != 0x78) return true;
    if (n >= 4 && bytes[0] <= 0x07 && bytes[1] == 0x7F && bytes[3] != 0x78) return true;
    return false;
}

/* Returns true if any line (ignoring leading spaces/tabs) begins with an ISO-TP "<hex>:" prefix */
static bool has_isotp_frame_prefix(const char *raw) {
    const char *p = raw;
    while (*p != '\0') {
        while (*p == ' ' || *p == '\t') p++;
        if (hex_nibble(p[0]) >= 0 && p[1] == ':') return true;
        while (*p != '\0' && *p != '\r' && *p != '\n') p++;
        while (*p == '\r' || *p == '\n') p++;
    }
    return false;
}

/* Extracts hex bytes across all valid hex lines of an ASCII ELM327 reply.
   Skips UDS 7F <sid> 78 ResponsePending frames; if abort_on_neg is true, any terminal
   UDS 7F negative frame immediately rejects the whole reply (returns 0). */
static size_t extract_hex_bytes(const char *raw, uint8_t *out, size_t max_bytes, bool abort_on_neg) {
    if (!raw || !out || max_bytes == 0) return 0;
    if (strstr(raw, "NO DATA") || strstr(raw, "ERROR") || strstr(raw, "UNABLE") || strstr(raw, "STOPPED")) {
        return 0;
    }

    size_t total = 0;
    const char *p = raw;
    while (*p != '\0' && total < max_bytes) {
        const char *eol = p;
        while (*eol != '\0' && *eol != '\r' && *eol != '\n') eol++;
        uint8_t line_bytes[64];
        size_t ln = extract_line_hex_bytes(p, (size_t)(eol - p), line_bytes, sizeof(line_bytes));
        if (ln > 0 && !is_uds_response_pending(line_bytes, ln)) {
            if (is_uds_negative_response(line_bytes, ln)) {
                if (abort_on_neg) return 0;
            } else {
                size_t avail = max_bytes - total;
                size_t copy_n = (ln < avail) ? ln : avail;
                memcpy(out + total, line_bytes, copy_n);
                total += copy_n;
            }
        }
        p = (*eol != '\0') ? (eol + 1) : eol;
    }
    return total;
}

static float c_to_f(float c) {
    return c * 9.0f / 5.0f + 32.0f;
}

/* Finds a sequence of header bytes (e.g. 0x41 0x05 or 0x62 0x03 0xF4) inside buf */
static int find_seq(const uint8_t *buf, size_t len, const uint8_t *pat, size_t pat_len) {
    if (len < pat_len) return -1;
    for (size_t i = 0; i + pat_len <= len; i++) {
        if (memcmp(buf + i, pat, pat_len) == 0) return (int)i;
    }
    return -1;
}

bool obd_parse_poll_response(obd_parser_state_t *st,
                             obd_poll_slot_t slot,
                             const char *raw_resp,
                             defender_telemetry_t *telem) {
    if (!st || !raw_resp || !telem) return false;
    uint8_t bytes[64];
    size_t n = extract_hex_bytes(raw_resp, bytes, sizeof(bytes), true);
    if (n < 3) return false;

    switch (slot) {
        case OBD_POLL_COOLANT: {
            const uint8_t pat[2] = {0x41, 0x05};
            int idx = find_seq(bytes, n, pat, 2);
            if (idx < 0 || (size_t)idx + 3 > n) return false;
            float deg_c = (float)bytes[idx + 2] - 40.0f;
            telem->metrics[METRIC_COOLANT_F] = c_to_f(deg_c);
            telem->metric_valid[METRIC_COOLANT_F] = true;
            return true;
        }
        case OBD_POLL_BARO: {
            const uint8_t pat[2] = {0x41, 0x33};
            int idx = find_seq(bytes, n, pat, 2);
            if (idx < 0 || (size_t)idx + 3 > n) return false;
            st->baro_kpa = (float)bytes[idx + 2];
            st->baro_valid = true;
            return true;
        }
        case OBD_POLL_MAP: {
            const uint8_t pat[2] = {0x41, 0x0B};
            int idx = find_seq(bytes, n, pat, 2);
            if (idx < 0 || (size_t)idx + 3 > n) return false;
            float map_kpa = (float)bytes[idx + 2];
            float boost_psi = (map_kpa - st->baro_kpa) * 0.14503774f;
            telem->metrics[METRIC_BOOST_PSI] = boost_psi;
            telem->metric_valid[METRIC_BOOST_PSI] = true;
            return true;
        }
        case OBD_POLL_IAT: {
            const uint8_t pat[2] = {0x41, 0x0F};
            int idx = find_seq(bytes, n, pat, 2);
            if (idx < 0 || (size_t)idx + 3 > n) return false;
            float deg_c = (float)bytes[idx + 2] - 40.0f;
            telem->metrics[METRIC_IAT_F] = c_to_f(deg_c);
            telem->metric_valid[METRIC_IAT_F] = true;
            return true;
        }
        case OBD_POLL_ENGINE_LOAD: {
            const uint8_t pat[2] = {0x41, 0x04};
            int idx = find_seq(bytes, n, pat, 2);
            if (idx < 0 || (size_t)idx + 3 > n) return false;
            telem->metrics[METRIC_ENGINE_LOAD_PCT] = ((float)bytes[idx + 2] * 100.0f) / 255.0f;
            telem->metric_valid[METRIC_ENGINE_LOAD_PCT] = true;
            return true;
        }
        case OBD_POLL_BATT_12V: {
            const uint8_t pat[2] = {0x41, 0x42};
            int idx = find_seq(bytes, n, pat, 2);
            if (idx < 0 || (size_t)idx + 4 > n) return false;
            uint16_t mv = (uint16_t)(((uint16_t)bytes[idx + 2] << 8) | bytes[idx + 3]);
            telem->metrics[METRIC_BATT_12V] = (float)mv / 1000.0f;
            telem->metric_valid[METRIC_BATT_12V] = true;
            return true;
        }
        case OBD_POLL_JLR_OIL_TEMP: {
            const uint8_t pat[2] = {0x41, 0x5C};
            int idx = find_seq(bytes, n, pat, 2);
            if (idx < 0 || (size_t)idx + 3 > n) return false;
            float deg_c = (float)bytes[idx + 2] - 40.0f;
            telem->metrics[METRIC_OIL_TEMP_F] = c_to_f(deg_c);
            telem->metric_valid[METRIC_OIL_TEMP_F] = true;
            return true;
        }
        case OBD_POLL_JLR_OIL_PRESSURE: {
            const uint8_t pat[3] = {0x62, 0x04, 0x15};
            int idx = find_seq(bytes, n, pat, 3);
            if (idx < 0 || (size_t)idx + 5 > n) return false;
            uint16_t kpa = (uint16_t)(((uint16_t)bytes[idx + 3] << 8) | bytes[idx + 4]);
            telem->metrics[METRIC_OIL_PRESSURE_PSI] = (float)kpa * 0.14503774f;
            telem->metric_valid[METRIC_OIL_PRESSURE_PSI] = true;
            return true;
        }
        case OBD_POLL_JLR_TRANS_TEMP: {
            const uint8_t pat[3] = {0x62, 0x1E, 0x69};
            int idx = find_seq(bytes, n, pat, 3);
            if (idx < 0 || (size_t)idx + 4 > n) return false;
            float deg_c = (float)bytes[idx + 3] - 40.0f;
            telem->metrics[METRIC_TRANS_TEMP_F] = c_to_f(deg_c);
            telem->metric_valid[METRIC_TRANS_TEMP_F] = true;
            return true;
        }
        case OBD_POLL_JLR_TQ_CONV_TEMP: {
            const uint8_t pat[3] = {0x62, 0x1F, 0x12};
            int idx = find_seq(bytes, n, pat, 3);
            if (idx < 0 || (size_t)idx + 4 > n) return false;
            float deg_c = ((float)bytes[idx + 3] * 2.0f) - 40.0f;
            telem->metrics[METRIC_TQ_CONV_TEMP_F] = c_to_f(deg_c);
            telem->metric_valid[METRIC_TQ_CONV_TEMP_F] = true;
            return true;
        }
        case OBD_POLL_JLR_MHEV_SOC: {
            const uint8_t pat[3] = {0x62, 0xF4, 0x5B};
            int idx = find_seq(bytes, n, pat, 3);
            if (idx < 0 || (size_t)idx + 4 > n) return false;
            float soc = ((float)bytes[idx + 3] * 100.0f) / 255.0f;
            telem->metrics[METRIC_MHEV_SOC_PCT] = soc;
            telem->metric_valid[METRIC_MHEV_SOC_PCT] = true;
            return true;
        }
        default:
            return false;
    }
}

static int find_did(const uint8_t *bytes, size_t n, uint8_t d0, uint8_t d1, size_t payload_len) {
    const uint8_t pat[3] = {0x62, d0, d1};
    int idx = find_seq(bytes, n, pat, 3);
    if (idx < 0 || (size_t)idx + 3u + payload_len > n) return -1;
    return idx + 3;
}

bool obd_parse_ext_poll_response(obd_ext_poll_slot_t slot,
                                 const char *raw_resp,
                                 defender_telemetry_t *telem) {
    if (!raw_resp || !telem) return false;
    uint8_t bytes[64];
    size_t n = extract_hex_bytes(raw_resp, bytes, sizeof(bytes), true);
    if (n < 4) return false;

    int p = -1;
    switch (slot) {
        case OBD_EXT_ENGINE_TORQUE:
            p = find_did(bytes, n, 0x1E, 0x00, 2);
            if (p < 0) return false;
            telem->engine_torque_lbft =
                ((float)(int16_t)(((uint16_t)bytes[p] << 8) | bytes[p + 1]) / 10.0f) * 0.737562f;
            telem->engine_torque_valid = true;
            return true;

        case OBD_EXT_GEAR_ENGAGED:
            p = find_did(bytes, n, 0x1E, 0x1F, 1);
            if (p < 0) return false;
            telem->gear_raw = bytes[p];
            telem->gear_valid = true;
            return true;

        case OBD_EXT_TCASE_RANGE:
            p = find_did(bytes, n, 0x20, 0x1C, 1);
            if (p < 0) return false;
            telem->tcase_high_range =
                ((((size_t)p + 1u < n) ? bytes[p + 1] : bytes[p]) & 0x01u) != 0u;
            telem->tcase_valid = true;
            return true;

        case OBD_EXT_AIR_SPRING_FR:
        case OBD_EXT_AIR_SPRING_FL:
        case OBD_EXT_AIR_SPRING_RR:
        case OBD_EXT_AIR_SPRING_RL: {
            static const uint8_t kDidLo[4] = {0x03, 0x04, 0x05, 0x06};
            static const uint8_t kCorner[4] = {1, 0, 3, 2}; /* FR, FL, RR, RL -> FL=0,FR=1,RL=2,RR=3 */
            unsigned k = (unsigned)(slot - OBD_EXT_AIR_SPRING_FR);
            p = find_did(bytes, n, 0x3B, kDidLo[k], 2);
            if (p < 0) return false;
            telem->air_spring_psi[kCorner[k]] = (float)bytes[p + 1] / 5.0f;
            telem->air_spring_valid[kCorner[k]] = true;
            return true;
        }

        case OBD_EXT_SUSP_HEIGHT:
            p = find_did(bytes, n, 0x3B, 0x3C, 1);
            if (p < 0) return false;
            telem->susp_height_raw = bytes[p];
            telem->susp_height_valid = true;
            return true;

        case OBD_EXT_TERRAIN_MODE:
            p = find_did(bytes, n, 0x3B, 0x4D, 1);
            if (p < 0) return false;
            telem->terrain_mode_raw = bytes[p];
            telem->terrain_mode_valid = true;
            return true;

        case OBD_EXT_WHEEL_SPEEDS:
            p = find_did(bytes, n, 0x28, 0x08, 8);
            if (p < 0) return false;
            for (int c = 0; c < 4; c++) {
                uint16_t raw = (uint16_t)(((uint16_t)bytes[p + c * 2] << 8) | bytes[p + c * 2 + 1]);
                telem->wheel_speed_mph[c] = (float)raw * (16313.0f / 250000.0f) * 0.621371f;
            }
            telem->wheel_speed_valid = true;
            return true;

        case OBD_EXT_TPMS_FL:
        case OBD_EXT_TPMS_FR:
        case OBD_EXT_TPMS_RR:
        case OBD_EXT_TPMS_RL: {
            static const uint8_t kDidLo[4] = {0x76, 0x77, 0x78, 0x79};
            static const uint8_t kCorner[4] = {0, 1, 3, 2}; /* FL, FR, RR, RL -> FL=0,FR=1,RL=2,RR=3 */
            unsigned k = (unsigned)(slot - OBD_EXT_TPMS_FL);
            p = find_did(bytes, n, 0x20, kDidLo[k], 2);
            if (p < 0) return false;
            uint16_t raw = (uint16_t)(((uint16_t)bytes[p] << 8) | bytes[p + 1]);
            telem->tire_psi[kCorner[k]] = (float)raw * 0.01373f * 14.503774f;
            telem->tire_psi_valid[kCorner[k]] = true;
            return true;
        }

        case OBD_EXT_TPMS_SPARE: {
            p = find_did(bytes, n, 0x20, 0x7A, 2);
            if (p < 0) return false;
            uint16_t raw = (uint16_t)(((uint16_t)bytes[p] << 8) | bytes[p + 1]);
            float psi = (float)raw * 0.01373f * 14.503774f;
            telem->spare_tire_psi = psi;
            telem->spare_tire_valid = (psi > 0.1f);
            return true;
        }

        case OBD_EXT_TIRE_TEMP_FL:
        case OBD_EXT_TIRE_TEMP_FR:
        case OBD_EXT_TIRE_TEMP_RL:
        case OBD_EXT_TIRE_TEMP_RR: {
            unsigned k = (unsigned)(slot - OBD_EXT_TIRE_TEMP_FL);
            p = find_did(bytes, n, 0x2A, (uint8_t)(0x0Au + k), 1);
            if (p < 0) return false;
            telem->tire_temp_f[k] = c_to_f((float)bytes[p] - 50.0f);
            telem->tire_temp_valid[k] = true;
            return true;
        }

        case OBD_EXT_MHEV_PACK_V: {
            p = find_did(bytes, n, 0x49, 0x0F, 2);
            if (p < 0) return false;
            uint16_t raw = (uint16_t)(((uint16_t)bytes[p] << 8) | bytes[p + 1]);
            telem->mhev_pack_v = (float)raw / 100.0f;
            telem->mhev_pack_v_valid = true;
            return true;
        }

        case OBD_EXT_MHEV_CELL_MAX:
            p = find_did(bytes, n, 0x49, 0x03, 2);
            if (p < 0) return false;
            telem->mhev_cell_max_mv = (uint16_t)(((uint16_t)bytes[p] << 8) | bytes[p + 1]);
            telem->mhev_cells_valid = (telem->mhev_cell_max_mv > 0u && telem->mhev_cell_min_mv > 0u);
            return true;

        case OBD_EXT_MHEV_CELL_MIN:
            p = find_did(bytes, n, 0x49, 0x04, 2);
            if (p < 0) return false;
            telem->mhev_cell_min_mv = (uint16_t)(((uint16_t)bytes[p] << 8) | bytes[p + 1]);
            telem->mhev_cells_valid = (telem->mhev_cell_max_mv > 0u && telem->mhev_cell_min_mv > 0u);
            return true;

        case OBD_EXT_MHEV_TEMP_MAX: {
            p = find_did(bytes, n, 0x49, 0x05, 1);
            if (p < 0) return false;
            float tf = c_to_f((float)bytes[p] - 40.0f);
            if (!telem->mhev_temp_valid) telem->mhev_temp_min_f = tf;
            telem->mhev_temp_max_f = tf;
            telem->mhev_temp_valid = true;
            return true;
        }

        case OBD_EXT_MHEV_TEMP_MIN: {
            p = find_did(bytes, n, 0x49, 0x06, 1);
            if (p < 0) return false;
            float tf = c_to_f((float)bytes[p] - 40.0f);
            if (!telem->mhev_temp_valid) telem->mhev_temp_max_f = tf;
            telem->mhev_temp_min_f = tf;
            telem->mhev_temp_valid = true;
            return true;
        }

        default:
            return false;
    }
}

bool obd_decode_dtc_bytes(uint8_t b0, uint8_t b1, char out_code[8]) {
    if (!out_code) return false;
    if (b0 == 0x00 && b1 == 0x00) return false;
    static const char kPrefix[4] = {'P', 'C', 'B', 'U'};
    char p = kPrefix[(b0 >> 6) & 0x03];
    unsigned d1 = (b0 >> 4) & 0x03;
    unsigned d2 = b0 & 0x0F;
    unsigned d3 = (b1 >> 4) & 0x0F;
    unsigned d4 = b1 & 0x0F;
    snprintf(out_code, 8, "%c%u%X%X%X", p, d1, d2, d3, d4);
    return true;
}

const char *obd_lookup_dtc_description(const char *code) {
    if (!code) return "Diagnostic Trouble Code";
    typedef struct { const char *code; const char *desc; } dtc_entry_t;
    static const dtc_entry_t kKnown[] = {
        { "P0118", "Engine Coolant Temp Sensor High" },
        { "P0128", "Coolant Thermostat Below Regulating Temp" },
        { "P0171", "System Too Lean (Bank 1)" },
        { "P0174", "System Too Lean (Bank 2)" },
        { "P0217", "Engine Coolant Over-Temperature Condition" },
        { "P0218", "Transmission Fluid Over-Temperature" },
        { "P0299", "Turbo/Supercharger Underboost Condition" },
        { "P0300", "Random/Multiple Cylinder Misfire Detected" },
        { "P0562", "System Voltage Low" },
        { "P0563", "System Voltage High" },
        { "P0711", "Trans Fluid Temp Sensor Range/Performance" },
        { "P0A7F", "48V MHEV Hybrid Battery Pack Deterioration" },
        { "U0100", "Lost Communication With ECM/PCM" },
        { "U0101", "Lost Communication With TCM (ZF 8HP)" },
        { "U0121", "Lost Communication With ABS Control Module" }
    };
    for (size_t i = 0; i < sizeof(kKnown) / sizeof(kKnown[0]); i++) {
        if (strcmp(code, kKnown[i].code) == 0) return kKnown[i].desc;
    }
    return "Active ECU Fault Code";
}

static bool parse_dtc_frame_bytes(const uint8_t *bytes, size_t n, defender_telemetry_t *telem) {
    if (n == 0 || is_uds_response_pending(bytes, n) || is_uds_negative_response(bytes, n)) return false;

    const uint8_t pat[1] = {0x43};
    int idx = find_seq(bytes, n, pat, 1);
    if (idx < 0) return false;

    size_t pos = (size_t)idx + 1;
    /* ISO 15765-4 CAN Mode 03 format: 43 <num_dtcs> <hi1> <lo1> <hi2> <lo2> ...
       If remaining bytes count is odd, first byte after 0x43 is the DTC count byte. */
    if (pos < n && ((n - pos) % 2 == 1)) {
        pos++;
    }

    while (pos + 1 < n && telem->dtc_count < DEFENDER_MAX_DTCS) {
        char code[8];
        if (obd_decode_dtc_bytes(bytes[pos], bytes[pos + 1], code)) {
            bool dup = false;
            for (uint8_t i = 0; i < telem->dtc_count; i++) {
                if (strcmp(telem->dtc_codes[i], code) == 0) {
                    dup = true;
                    break;
                }
            }
            if (!dup) {
                uint8_t k = telem->dtc_count++;
                snprintf(telem->dtc_codes[k], sizeof(telem->dtc_codes[k]), "%s", code);
                snprintf(telem->dtc_descs[k], sizeof(telem->dtc_descs[k]), "%s",
                         obd_lookup_dtc_description(code));
            }
        }
        pos += 2;
    }
    return true;
}

bool obd_parse_dtc_response(const char *raw_resp, defender_telemetry_t *telem) {
    if (!raw_resp || !telem) return false;
    if (strstr(raw_resp, "NO DATA") || strstr(raw_resp, "ERROR") ||
        strstr(raw_resp, "UNABLE") || strstr(raw_resp, "STOPPED")) {
        return false;
    }

    /* Multi-frame ISO-TP replies use line-leading "<hex>:" prefixes (not "BUS INIT: OK") */
    if (has_isotp_frame_prefix(raw_resp)) {
        uint8_t bytes[64];
        size_t n = extract_hex_bytes(raw_resp, bytes, sizeof(bytes), false);
        telem->dtc_count = 0;
        if (!parse_dtc_frame_bytes(bytes, n, telem)) return false;
        telem->dtc_scan_in_progress = false;
        return true;
    }

    /* Single-frame or multi-ECU (multiple 43 ... lines) replies: parse each ECU line independently */
    telem->dtc_count = 0;
    bool any_valid = false;
    const char *p = raw_resp;
    while (*p != '\0') {
        const char *eol = p;
        while (*eol != '\0' && *eol != '\r' && *eol != '\n') eol++;
        uint8_t bytes[64];
        size_t n = extract_line_hex_bytes(p, (size_t)(eol - p), bytes, sizeof(bytes));
        if (parse_dtc_frame_bytes(bytes, n, telem)) {
            any_valid = true;
        }
        p = (*eol != '\0') ? (eol + 1) : eol;
    }
    if (!any_valid) return false;
    telem->dtc_scan_in_progress = false;
    return true;
}
