#pragma once

#include <stdbool.h>

#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "telemetry.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Starts the NimBLE GATT central client for OBDLink CX (0xFFF0 / 0xFFF1 / 0xFFF2,
   247-byte MTU, bonding) and spawns the background Mode 01 + JLR Mode 22 polling task. */
esp_err_t ble_obd_start(defender_telemetry_t *shared_telem, SemaphoreHandle_t telem_mutex);

/* Triggers an asynchronous Mode 03 DTC scan on the polling loop. */
void ble_obd_request_dtc_scan(void);

/* Triggers an asynchronous Mode 04 DTC clear on the polling loop. */
void ble_obd_request_dtc_clear(void);

/* Disconnects any active OBDLink CX session, clears all stored NimBLE NVS bond keys,
   and restarts BLE scanning to pair cleanly with a new or reset adapter. */
void ble_obd_forget_bonds_and_repair(void);

#ifdef __cplusplus
}
#endif
