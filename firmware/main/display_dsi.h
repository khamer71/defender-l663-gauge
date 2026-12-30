#pragma once

#include "driver/i2c_master.h"
#include "esp_err.h"
#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Brings up Waveshare 8-DSI-TOUCH-A (JD9365 800x1280 MIPI-DSI, rotated 90 deg -> 1280x800)
   plus GT911 capacitive touch on the shared I2C bus and initializes esp_lvgl_port. */
esp_err_t display_dsi_init(i2c_master_bus_handle_t shared_i2c_bus, lv_display_t **out_disp);

#ifdef __cplusplus
}
#endif
