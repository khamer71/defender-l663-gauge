#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "telemetry.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ELM327 / STN2120 initialization commands for L663 CAN (ISO 15765-4 11-bit 500k) */
extern const char * const DEFENDER_OBD_INIT_CMDS[];
extern const size_t DEFENDER_OBD_INIT_CMD_COUNT;

typedef enum {
    OBD_POLL_COOLANT = 0,     /* Mode 01 PID 05 (ECM) */
    OBD_POLL_BARO,            /* Mode 01 PID 33 (ECM, cached for boost) */
    OBD_POLL_MAP,             /* Mode 01 PID 0B (ECM -> Boost PSI = MAP - Baro) */
    OBD_POLL_IAT,             /* Mode 01 PID 0F (ECM) */
    OBD_POLL_ENGINE_LOAD,     /* Mode 01 PID 04 (ECM) */
    OBD_POLL_BATT_12V,        /* Mode 01 PID 42 (ECM control module voltage) */
    OBD_POLL_JLR_OIL_TEMP,    /* Mode 01 PID 5C (ECM 7E0) Engine Oil Temp */
    OBD_POLL_JLR_TRANS_TEMP,  /* JLR Mode 22 TCM (7E1) 221E69 ZF 8HP Fluid Temp */
    OBD_POLL_JLR_TQ_CONV_TEMP,/* JLR Mode 22 TCM (7E1) 221F12 ZF 8HP Torque Converter Temp */
    OBD_POLL_JLR_MHEV_SOC,    /* JLR Mode 22 BECM (7E4) 22F45B 48V MHEV SOC */
    OBD_POLL_COUNT
} obd_poll_slot_t;

typedef struct {
    obd_poll_slot_t slot;
    const char *can_header;   /* e.g. "7E0", "7E1", "7E4" */
    const char *command;      /* e.g. "0105", "2203F4" */
    defender_metric_id_t target_metric;
} obd_poll_entry_t;

typedef struct {
    float baro_kpa;
    bool  baro_valid;
    char  active_header[8];
} obd_parser_state_t;

void obd_parser_init(obd_parser_state_t *st);

const obd_poll_entry_t *obd_get_poll_entry(obd_poll_slot_t slot);

/* Parses a raw ASCII ELM327/STN2120 response string into telemetry.
   Returns true if a valid numeric response was decoded. */
bool obd_parse_poll_response(obd_parser_state_t *st,
                             obd_poll_slot_t slot,
                             const char *raw_resp,
                             defender_telemetry_t *telem);

/* Parses a Mode 03 response (e.g. "43 02 99 C1 00") and fills telem->dtc_codes/dtc_descs/dtc_count.
   Returns true if a valid Mode 03 frame was decoded (including 0 DTCs). */
bool obd_parse_dtc_response(const char *raw_resp, defender_telemetry_t *telem);

/* Decodes a 2-byte OBD-II DTC (b0, b1) into "P0299" / "U0100" etc. Returns false for 0x0000. */
bool obd_decode_dtc_bytes(uint8_t b0, uint8_t b1, char out_code[8]);

/* Looks up a concise human-readable description for common Defender L663 / generic OBD-II DTCs. */
const char *obd_lookup_dtc_description(const char *code);

#ifdef __cplusplus
}
#endif
