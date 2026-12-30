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
    OBD_POLL_JLR_OIL_PRESSURE,/* JLR Mode 22 ECM (7E0) 220415 Engine Oil Pressure */
    OBD_POLL_JLR_TRANS_TEMP,  /* JLR Mode 22 TCM (7E1) 221E69 ZF 8HP Fluid Temp */
    OBD_POLL_JLR_TQ_CONV_TEMP,/* JLR Mode 22 TCM (7E1) 221F12 ZF 8HP Torque Converter Temp */
    OBD_POLL_JLR_MHEV_SOC,    /* JLR Mode 22 BECM (7E4) 22F45B 48V MHEV SOC */
    OBD_POLL_COUNT
} obd_poll_slot_t;

typedef struct {
    obd_poll_slot_t slot;
    const char *can_header;   /* e.g. "7E0", "7E1", "7E4" */
    const char *command;      /* e.g. "01051", "220415" */
    defender_metric_id_t target_metric;
} obd_poll_entry_t;

/* Extended Chassis & 48V MHEV Health polling slots (tiered lower cadence) */
typedef enum {
    OBD_EXT_ENGINE_TORQUE = 0,/* 7E0 221E00 Calculated Engine Torque (Nm -> lb-ft) */
    OBD_EXT_GEAR_ENGAGED,     /* 7E1 221E1F ZF 8HP Gear Engaged */
    OBD_EXT_TCASE_RANGE,      /* 7E1 22201C Transfer Case Range (High/Low) */
    OBD_EXT_AIR_SPRING_FR,    /* 710 223B03 Front-Right Air Spring Pressure */
    OBD_EXT_AIR_SPRING_FL,    /* 710 223B04 Front-Left Air Spring Pressure */
    OBD_EXT_AIR_SPRING_RR,    /* 710 223B05 Rear-Right Air Spring Pressure */
    OBD_EXT_AIR_SPRING_RL,    /* 710 223B06 Rear-Left Air Spring Pressure */
    OBD_EXT_SUSP_HEIGHT,      /* 710 223B3C Air Suspension Ride Height */
    OBD_EXT_TERRAIN_MODE,     /* 710 223B4D Terrain Response Mode */
    OBD_EXT_WHEEL_SPEEDS,     /* 7E6 222808 4-Corner Wheel Speeds (ISO-TP multi-frame) */
    OBD_EXT_TPMS_FL,          /* 751 222076 Front-Left Tire Pressure */
    OBD_EXT_TPMS_FR,          /* 751 222077 Front-Right Tire Pressure */
    OBD_EXT_TPMS_RR,          /* 751 222078 Rear-Right Tire Pressure */
    OBD_EXT_TPMS_RL,          /* 751 222079 Rear-Left Tire Pressure */
    OBD_EXT_TPMS_SPARE,       /* 751 22207A Spare Tire Pressure */
    OBD_EXT_TIRE_TEMP_FL,     /* 751 222A0A Front-Left Tire Temp */
    OBD_EXT_TIRE_TEMP_FR,     /* 751 222A0B Front-Right Tire Temp */
    OBD_EXT_TIRE_TEMP_RL,     /* 751 222A0C Rear-Left Tire Temp */
    OBD_EXT_TIRE_TEMP_RR,     /* 751 222A0D Rear-Right Tire Temp */
    OBD_EXT_MHEV_PACK_V,      /* 7E4 22490F 48V Pack Voltage */
    OBD_EXT_MHEV_CELL_MAX,    /* 7E4 224903 48V Max Cell Voltage (mV) */
    OBD_EXT_MHEV_CELL_MIN,    /* 7E4 224904 48V Min Cell Voltage (mV) */
    OBD_EXT_MHEV_TEMP_MAX,    /* 7E4 224905 48V Max Pack Temp */
    OBD_EXT_MHEV_TEMP_MIN,    /* 7E4 224906 48V Min Pack Temp */
    OBD_EXT_POLL_COUNT
} obd_ext_poll_slot_t;

typedef struct {
    obd_ext_poll_slot_t slot;
    const char *can_header;
    const char *command;
    uint8_t tier;             /* 1 = medium (every 4 cycles), 2 = slow (every 10 cycles) */
} obd_ext_poll_entry_t;

typedef struct {
    float baro_kpa;
    bool  baro_valid;
    char  active_header[8];
} obd_parser_state_t;

void obd_parser_init(obd_parser_state_t *st);

const obd_poll_entry_t *obd_get_poll_entry(obd_poll_slot_t slot);
const obd_ext_poll_entry_t *obd_get_ext_poll_entry(obd_ext_poll_slot_t slot);

/* Parses a raw ASCII ELM327/STN2120 response string into telemetry.
   Returns true if a valid numeric response was decoded. */
bool obd_parse_poll_response(obd_parser_state_t *st,
                             obd_poll_slot_t slot,
                             const char *raw_resp,
                             defender_telemetry_t *telem);

/* Parses an extended Chassis or 48V MHEV Health Mode 22 response into telemetry. */
bool obd_parse_ext_poll_response(obd_ext_poll_slot_t slot,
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
