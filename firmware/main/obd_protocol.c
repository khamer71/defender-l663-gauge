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

/* Candidate JLR Mode 22 PIDs for L663 P400 (Ingenium 3.0L I6 MHEV + ZF 8HP76):
   Verify on vehicle with tools/p400_pid_probe.py and adjust hex IDs here if needed. */
static const obd_poll_entry_t kPollTable[OBD_POLL_COUNT] = {
    [OBD_POLL_COOLANT]        = { OBD_POLL_COOLANT,        "7E0", "01051",  METRIC_COOLANT_F },
    [OBD_POLL_BARO]           = { OBD_POLL_BARO,           "7E0", "01331",  METRIC_BOOST_PSI },
    [OBD_POLL_MAP]            = { OBD_POLL_MAP,            "7E0", "010B1",  METRIC_BOOST_PSI },
    [OBD_POLL_IAT]            = { OBD_POLL_IAT,            "7E0", "010F1",  METRIC_IAT_F },
    [OBD_POLL_ENGINE_LOAD]    = { OBD_POLL_ENGINE_LOAD,    "7E0", "01041",  METRIC_ENGINE_LOAD_PCT },
    [OBD_POLL_BATT_12V]       = { OBD_POLL_BATT_12V,       "7E0", "01421",  METRIC_BATT_12V },
    [OBD_POLL_JLR_OIL_TEMP]   = { OBD_POLL_JLR_OIL_TEMP,   "7E0", "2203F4", METRIC_OIL_TEMP_F },
    [OBD_POLL_JLR_TRANS_TEMP] = { OBD_POLL_JLR_TRANS_TEMP, "7E1", "221E1C", METRIC_TRANS_TEMP_F },
    [OBD_POLL_JLR_MHEV_SOC]   = { OBD_POLL_JLR_MHEV_SOC,   "7E4", "224903", METRIC_MHEV_SOC_PCT }
};

void obd_parser_init(obd_parser_state_t *st) {
    if (!st) return;
    st->baro_kpa = 101.325f; /* Sea-level fallback until PID 0133 replies */
    st->baro_valid = false;
    st->active_header[0] = '\0';
}

const obd_poll_entry_t *obd_get_poll_entry(obd_poll_slot_t slot) {
    if (slot < 0 || slot >= OBD_POLL_COUNT) return &kPollTable[OBD_POLL_COOLANT];
    return &kPollTable[slot];
}

static int hex_nibble(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

/* Extracts contiguous hex bytes from an ASCII ELM327 reply, ignoring spaces/CR/LF/'>'
   and skipping negative/error replies like "NO DATA", "ERROR", "7F...". */
static size_t extract_hex_bytes(const char *raw, uint8_t *out, size_t max_bytes) {
    if (!raw || !out || max_bytes == 0) return 0;
    if (strstr(raw, "NO DATA") || strstr(raw, "ERROR") || strstr(raw, "UNABLE") || strstr(raw, "STOPPED")) {
        return 0;
    }

    char clean[256];
    size_t clen = 0;
    for (size_t i = 0; raw[i] != '\0' && clen + 1 < sizeof(clean); i++) {
        char ch = raw[i];
        if (ch == ' ' || ch == '\r' || ch == '\n' || ch == '>' || ch == '\t') continue;
        /* Ignore ISO-TP frame index prefixes like "0:" / "1:" */
        if (ch == ':' && clen > 0) {
            clen--;
            continue;
        }
        if (hex_nibble(ch) >= 0) {
            clean[clen++] = ch;
        }
    }
    clean[clen] = '\0';

    size_t count = 0;
    for (size_t i = 0; i + 1 < clen && count < max_bytes; i += 2) {
        int hi = hex_nibble(clean[i]);
        int lo = hex_nibble(clean[i + 1]);
        if (hi < 0 || lo < 0) break;
        out[count++] = (uint8_t)((hi << 4) | lo);
    }
    return count;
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
    size_t n = extract_hex_bytes(raw_resp, bytes, sizeof(bytes));
    if (n < 3) return false;
    if (bytes[0] == 0x7F) return false; /* UDS Negative Response */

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
            const uint8_t pat[3] = {0x62, 0x03, 0xF4};
            int idx = find_seq(bytes, n, pat, 3);
            if (idx < 0 || (size_t)idx + 4 > n) return false;
            /* Standard JLR/Bosch 1-byte or 2-byte oil temp: handle 1-byte (A-40) or 2-byte ((256*A+B)/10 - 40) */
            float deg_c;
            if ((size_t)idx + 5 <= n) {
                uint16_t raw16 = (uint16_t)(((uint16_t)bytes[idx + 3] << 8) | bytes[idx + 4]);
                deg_c = ((float)raw16 * 0.1f) - 40.0f;
            } else {
                deg_c = (float)bytes[idx + 3] - 40.0f;
            }
            telem->metrics[METRIC_OIL_TEMP_F] = c_to_f(deg_c);
            telem->metric_valid[METRIC_OIL_TEMP_F] = true;
            return true;
        }
        case OBD_POLL_JLR_TRANS_TEMP: {
            const uint8_t pat[3] = {0x62, 0x1E, 0x1C};
            int idx = find_seq(bytes, n, pat, 3);
            if (idx < 0 || (size_t)idx + 4 > n) return false;
            float deg_c = (float)bytes[idx + 3] - 40.0f;
            telem->metrics[METRIC_TRANS_TEMP_F] = c_to_f(deg_c);
            telem->metric_valid[METRIC_TRANS_TEMP_F] = true;
            return true;
        }
        case OBD_POLL_JLR_MHEV_SOC: {
            const uint8_t pat[3] = {0x62, 0x49, 0x03};
            int idx = find_seq(bytes, n, pat, 3);
            if (idx < 0 || (size_t)idx + 4 > n) return false;
            float soc = ((float)bytes[idx + 3] * 100.0f) / 255.0f;
            if (soc > 100.0f) soc = 100.0f;
            telem->metrics[METRIC_MHEV_SOC_PCT] = soc;
            telem->metric_valid[METRIC_MHEV_SOC_PCT] = true;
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

bool obd_parse_dtc_response(const char *raw_resp, defender_telemetry_t *telem) {
    if (!raw_resp || !telem) return false;
    uint8_t bytes[64];
    size_t n = extract_hex_bytes(raw_resp, bytes, sizeof(bytes));
    if (n == 0) return false;

    const uint8_t pat[1] = {0x43};
    int idx = find_seq(bytes, n, pat, 1);
    if (idx < 0) return false;

    telem->dtc_count = 0;
    size_t pos = (size_t)idx + 1;
    /* ISO 15765-4 CAN Mode 03 format: 43 <num_dtcs> <hi1> <lo1> <hi2> <lo2> ...
       If remaining bytes count is odd, first byte after 0x43 is the DTC count byte. */
    if (pos < n && ((n - pos) % 2 == 1)) {
        pos++;
    }

    while (pos + 1 < n && telem->dtc_count < DEFENDER_MAX_DTCS) {
        char code[8];
        if (obd_decode_dtc_bytes(bytes[pos], bytes[pos + 1], code)) {
            uint8_t k = telem->dtc_count++;
            snprintf(telem->dtc_codes[k], sizeof(telem->dtc_codes[k]), "%s", code);
            snprintf(telem->dtc_descs[k], sizeof(telem->dtc_descs[k]), "%s",
                     obd_lookup_dtc_description(code));
        }
        pos += 2;
    }
    telem->dtc_scan_in_progress = false;
    return true;
}
