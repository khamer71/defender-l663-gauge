#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "driver/i2c_master.h"
#include "esp_err.h"
#include "telemetry.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Initializes shared I2C_NUM_0 (GPIO7 SDA, GPIO8 SCL) and probes:
   - 8-DSI-TOUCH-A backlight controller (0x45)
   - VEML7700 ambient light sensor (0x10)
   - BNO085 9-DOF IMU (0x4A)
   - u-blox NEO-M9N GPS module (0x42) */
esp_err_t sensors_i2c_init(void);

i2c_master_bus_handle_t sensors_get_i2c_bus(void);

/* Sets Waveshare 8-DSI-TOUCH-A I2C backlight (0x45 reg 0x86), clamped 5..100%. */
void sensors_set_backlight_pct(uint8_t pct);

/* Polls VEML7700 ambient lux and writes telem->ambient_lux. */
bool sensors_poll_lux(defender_telemetry_t *telem);

/* Polls BNO085 SHTP Rotation Vector (0x05) and updates pitch, roll, heading, accuracy, imu_valid. */
bool sensors_poll_imu(defender_telemetry_t *telem);

/* Polls u-blox NEO-M9N DDC register (0xFD/0xFE/0xFF) and feeds NMEA stream into telemetry. */
bool sensors_poll_gps(defender_telemetry_t *telem);

/* BNO085 SH-2 Dynamic Magnetometer Calibration controls (Diagnostics modal). */
void sensors_imu_start_compass_cal(void);
void sensors_imu_save_compass_cal(void);

#ifdef __cplusplus
}
#endif
