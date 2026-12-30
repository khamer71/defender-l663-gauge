#pragma once

/*
 * Hardware Pinout & Addresses:
 *   MCU:     Waveshare ESP32-P4-WIFI6-DB-M (ESP32-P4 + ESP32-C5 Dual-Band Wi-Fi 6 / BLE 5 over SDIO)
 *   Display: Waveshare 8-DSI-TOUCH-A (8.0" 800x1280 IPS, JD9365, rotated 90 deg -> 1280x800)
 *   Touch:   GT911 capacitive touch on shared I2C_NUM_0
 *   Sensors: SparkFun VEML7700 (0x10), Adafruit BNO085 (0x4A), SparkFun u-blox NEO-M9N SMA (0x42)
 *   OBD-II:  OBDLink CX (BLE 5.1 GATT 0xFFF0 / 0xFFF1 / 0xFFF2, 247B MTU)
 */

#include "driver/gpio.h"
#include "driver/i2c_master.h"

/* Optional local credentials (gitignored). Copy secrets.h.example -> secrets.h */
#if __has_include("secrets.h")
#include "secrets.h"
#endif

#ifndef DEFENDER_OTA_WIFI_SSID
#define DEFENDER_OTA_WIFI_SSID      ""
#endif
#ifndef DEFENDER_OTA_WIFI_PASS
#define DEFENDER_OTA_WIFI_PASS      ""
#endif
#ifndef DEFENDER_OTA_AP_SSID
#define DEFENDER_OTA_AP_SSID        "Defender-L663-OTA"
#endif
#ifndef DEFENDER_OTA_AP_PASS
#define DEFENDER_OTA_AP_PASS        "defender110"
#endif
#ifndef DEFENDER_UTC_OFFSET_HOURS
#define DEFENDER_UTC_OFFSET_HOURS   (-8) /* Default PST; adjust in secrets.h */
#endif

/* Shared I2C Bus (ESP32-P4-WIFI6-DB-M MIPI-DSI connector + Qwiic breakout) */
#define BOARD_I2C_PORT              I2C_NUM_0
#define BOARD_I2C_SDA_GPIO          GPIO_NUM_7
#define BOARD_I2C_SCL_GPIO          GPIO_NUM_8
#define BOARD_I2C_FREQ_HZ           400000

/* I2C Device 7-bit Addresses */
#define BOARD_I2C_ADDR_VEML7700     0x10
#define BOARD_I2C_ADDR_LCD_BK       0x45 /* 8-DSI-TOUCH-A MCU backlight controller */
#define BOARD_LCD_BK_REG            0x86 /* Backlight brightness 0x00..0xFF */
#define BOARD_I2C_ADDR_BNO085       0x4A
#define BOARD_I2C_ADDR_UBLOX_M10    0x42
#define BOARD_I2C_ADDR_GT911        0x5D

/* Waveshare 8-DSI-TOUCH-A MIPI-DSI Configuration */
#define BOARD_LCD_NATIVE_W          800
#define BOARD_LCD_NATIVE_H          1280
#define BOARD_LCD_DSI_LANES         2
#define BOARD_LCD_DSI_LANE_MBPS     1000
#define BOARD_LCD_LDO_CHAN          3
#define BOARD_LCD_LDO_MV            2500
#define BOARD_LCD_RST_GPIO          GPIO_NUM_NC
#define BOARD_TOUCH_RST_GPIO        GPIO_NUM_NC
#define BOARD_TOUCH_INT_GPIO        GPIO_NUM_NC

/* OBDLink CX BLE GATT Constants */
#define OBD_BLE_NAME_PREFIX         "OBDLink"
#define OBD_BLE_SVC_UUID16          0xFFF0
#define OBD_BLE_CHR_NOTIFY_UUID16   0xFFF1
#define OBD_BLE_CHR_WRITE_UUID16    0xFFF2
#define OBD_BLE_PREFERRED_MTU       247
