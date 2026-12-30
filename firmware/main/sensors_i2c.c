#include "sensors_i2c.h"

#include <string.h>

#include "board_config.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "imu_math.h"
#include "nmea_parser.h"

static const char *TAG = "sensors_i2c";

static i2c_master_bus_handle_t s_bus = NULL;
static i2c_master_dev_handle_t s_dev_bk = NULL;
static i2c_master_dev_handle_t s_dev_veml = NULL;
static i2c_master_dev_handle_t s_dev_bno = NULL;
static i2c_master_dev_handle_t s_dev_gps = NULL;

static SemaphoreHandle_t s_i2c_mtx = NULL;
static uint8_t s_bno_seq_ctrl = 0;
static uint8_t s_bno_cmd_seq = 0;
static volatile bool s_req_cal_start = false;
static volatile bool s_req_cal_save = false;

static uint8_t s_i2c_err_streak = 0;
static int64_t s_last_imu_ok_us = 0;
static int64_t s_last_gps_ok_us = 0;
static nmea_parser_t s_nmea;

#define I2C_ERR_RECOVERY_THRESHOLD 8
#define IMU_STALE_TIMEOUT_US       (2000LL * 1000LL)
#define GPS_STALE_TIMEOUT_US       (5000LL * 1000LL)

static bool probe_and_add(uint16_t addr, const char *name, i2c_master_dev_handle_t *out) {
    if (i2c_master_probe(s_bus, addr, 50) != ESP_OK) {
        ESP_LOGW(TAG, "%s (0x%02X) not detected on I2C_NUM_0 (running degraded)", name, addr);
        *out = NULL;
        return false;
    }
    i2c_device_config_t cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address  = addr,
        .scl_speed_hz    = BOARD_I2C_FREQ_HZ
    };
    if (i2c_master_bus_add_device(s_bus, &cfg, out) != ESP_OK) {
        ESP_LOGE(TAG, "Failed to register %s (0x%02X)", name, addr);
        *out = NULL;
        return false;
    }
    ESP_LOGI(TAG, "Detected %s at 0x%02X", name, addr);
    return true;
}

static void veml7700_configure_locked(void) {
    if (!s_dev_veml) return;
    /* ALS_CONF (reg 0x00): Gain = 1/8 (bits 12:11 = 10 -> 0x1000), IT = 100ms (0x0000), Power ON (bit 0 = 0).
       Linear resolution = 0.4608 lux/count (accurate below ~1,000 lx; sufficient for 80 lx night / 400 lx dim). */
    const uint8_t cmd[3] = { 0x00, 0x00, 0x10 };
    if (i2c_master_transmit(s_dev_veml, cmd, sizeof(cmd), 50) != ESP_OK) {
        ESP_LOGW(TAG, "VEML7700 configure write failed");
    }
}

static bool bno085_send_shtp_control_locked(const uint8_t *payload, uint16_t payload_len) {
    if (!s_dev_bno || payload_len > 32) return false;
    uint8_t pkt[4 + 32];
    uint16_t total = (uint16_t)(4 + payload_len);
    pkt[0] = (uint8_t)(total & 0xFF);
    pkt[1] = (uint8_t)((total >> 8) & 0xFF);
    pkt[2] = 0x02; /* SHTP Channel 2: SH-2 Control */
    pkt[3] = s_bno_seq_ctrl++;
    memcpy(&pkt[4], payload, payload_len);
    return i2c_master_transmit(s_dev_bno, pkt, total, 50) == ESP_OK;
}

static void bno085_enable_rotation_vector_locked(uint32_t interval_us) {
    /* SH-2 Set Feature Command (0xFD) for Report ID 0x05 (Rotation Vector) */
    uint8_t cmd[17] = { 0 };
    cmd[0] = 0xFD;
    cmd[1] = 0x05; /* Rotation Vector (9-DOF fused Pitch/Roll/Mag Heading) */
    cmd[5] = (uint8_t)(interval_us & 0xFF);
    cmd[6] = (uint8_t)((interval_us >> 8) & 0xFF);
    cmd[7] = (uint8_t)((interval_us >> 16) & 0xFF);
    cmd[8] = (uint8_t)((interval_us >> 24) & 0xFF);
    if (!bno085_send_shtp_control_locked(cmd, sizeof(cmd))) {
        ESP_LOGW(TAG, "BNO085 Set Feature (0x05) write failed");
    }
}

static void bno085_drain_startup_locked(void) {
    if (!s_dev_bno) return;
    /* Drain initial SHTP advertisement & Channel 1 reset-complete packets */
    uint8_t drain[64];
    for (int i = 0; i < 6; i++) {
        if (i2c_master_receive(s_dev_bno, drain, sizeof(drain), 30) != ESP_OK) break;
        uint16_t len = (uint16_t)((drain[0] | ((uint16_t)drain[1] << 8)) & 0x7FFF);
        if (len == 0 || len == 0x7FFF) break;
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}

static void record_i2c_result_locked(bool ok) {
    if (ok) {
        s_i2c_err_streak = 0;
        return;
    }
    if (++s_i2c_err_streak >= I2C_ERR_RECOVERY_THRESHOLD && s_bus) {
        ESP_LOGW(TAG, "Repeated I2C NACK/timeout (%u); resetting I2C_NUM_0 bus", s_i2c_err_streak);
        s_i2c_err_streak = 0;
        if (i2c_master_bus_reset(s_bus) == ESP_OK) {
            veml7700_configure_locked();
            if (s_dev_bno) bno085_enable_rotation_vector_locked(50000);
        }
    }
}

static void bno085_process_pending_cal_locked(void) {
    if (!s_dev_bno) return;
    if (s_req_cal_start) {
        s_req_cal_start = false;
        /* SH-2 Command Request (0xF2), Command 0x07 (ME Calibration: Accel+Gyro+Mag) */
        uint8_t cmd[12] = { 0xF2, s_bno_cmd_seq++, 0x07, 0x01, 0x01, 0x01, 0x00, 0x00, 0, 0, 0, 0 };
        if (bno085_send_shtp_control_locked(cmd, sizeof(cmd))) {
            ESP_LOGI(TAG, "BNO085 dynamic magnetometer calibration started");
        }
    }
    if (s_req_cal_save) {
        s_req_cal_save = false;
        /* SH-2 Command Request (0xF2), Command 0x06 (Save DCD to BNO085 flash) */
        uint8_t cmd[12] = { 0xF2, s_bno_cmd_seq++, 0x06, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
        if (bno085_send_shtp_control_locked(cmd, sizeof(cmd))) {
            ESP_LOGI(TAG, "BNO085 calibration DCD saved to flash");
        }
    }
}

esp_err_t sensors_i2c_init(void) {
    nmea_parser_init(&s_nmea, DEFENDER_UTC_OFFSET_HOURS);
    s_i2c_mtx = xSemaphoreCreateMutex();
    if (!s_i2c_mtx) return ESP_ERR_NO_MEM;

    i2c_master_bus_config_t bus_cfg = {
        .i2c_port = BOARD_I2C_PORT,
        .sda_io_num = BOARD_I2C_SDA_GPIO,
        .scl_io_num = BOARD_I2C_SCL_GPIO,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true
    };
    esp_err_t err = i2c_new_master_bus(&bus_cfg, &s_bus);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to create I2C master bus: %s", esp_err_to_name(err));
        return err;
    }

    probe_and_add(BOARD_I2C_ADDR_LCD_BK,    "8-DSI-TOUCH-A Backlight", &s_dev_bk);
    probe_and_add(BOARD_I2C_ADDR_VEML7700,  "VEML7700 Ambient Lux",    &s_dev_veml);
    probe_and_add(BOARD_I2C_ADDR_BNO085,    "BNO085 9-DOF IMU",        &s_dev_bno);
    probe_and_add(BOARD_I2C_ADDR_UBLOX_GPS, "u-blox NEO-M9N GPS",      &s_dev_gps);

    veml7700_configure_locked();
    if (s_dev_bno) {
        vTaskDelay(pdMS_TO_TICKS(100));
        bno085_drain_startup_locked();
        bno085_enable_rotation_vector_locked(50000); /* 20 Hz */
    }
    sensors_set_backlight_pct(85);
    return ESP_OK;
}

i2c_master_bus_handle_t sensors_get_i2c_bus(void) {
    return s_bus;
}

void sensors_set_backlight_pct(uint8_t pct) {
    if (!s_dev_bk || !s_i2c_mtx) return;
    if (pct < 5) pct = 5;
    if (pct > 100) pct = 100;
    uint8_t raw = (uint8_t)((pct * 255U) / 100U);
    const uint8_t buf[2] = { BOARD_LCD_BK_REG, raw };
    if (xSemaphoreTake(s_i2c_mtx, pdMS_TO_TICKS(50)) == pdTRUE) {
        if (i2c_master_transmit(s_dev_bk, buf, sizeof(buf), 30) != ESP_OK) {
            ESP_LOGW(TAG, "Backlight I2C write failed (pct=%u)", pct);
        }
        xSemaphoreGive(s_i2c_mtx);
    }
}

bool sensors_poll_lux(defender_telemetry_t *telem) {
    if (!s_dev_veml || !telem || !s_i2c_mtx) return false;
    uint8_t reg = 0x04; /* ALS data register */
    uint8_t rx[2] = { 0 };
    esp_err_t err = ESP_FAIL;
    if (xSemaphoreTake(s_i2c_mtx, pdMS_TO_TICKS(50)) == pdTRUE) {
        err = i2c_master_transmit_receive(s_dev_veml, &reg, 1, rx, 2, 30);
        record_i2c_result_locked(err == ESP_OK);
        xSemaphoreGive(s_i2c_mtx);
    }
    if (err != ESP_OK) return false;
    uint16_t raw = (uint16_t)rx[0] | ((uint16_t)rx[1] << 8);
    telem->ambient_lux = (float)raw * 0.4608f;
    return true;
}

bool sensors_poll_imu(defender_telemetry_t *telem) {
    if (!s_dev_bno || !telem || !s_i2c_mtx) return false;
    int64_t now_us = esp_timer_get_time();

    uint8_t pkt[128] = { 0 };
    esp_err_t err = ESP_FAIL;
    if (xSemaphoreTake(s_i2c_mtx, pdMS_TO_TICKS(50)) == pdTRUE) {
        bno085_process_pending_cal_locked();
        err = i2c_master_receive(s_dev_bno, pkt, sizeof(pkt), 30);
        record_i2c_result_locked(err == ESP_OK);
        if (err == ESP_OK) {
            uint16_t total_len = (uint16_t)((pkt[0] | ((uint16_t)pkt[1] << 8)) & 0x7FFF);
            uint8_t channel = pkt[2];
            /* Channel 1 Executable Reset Complete (payload[0] == 0x01): re-enable Rotation Vector */
            if (channel == 0x01 && total_len >= 5 && pkt[4] == 0x01) {
                ESP_LOGW(TAG, "BNO085 reset detected mid-drive; re-enabling Rotation Vector");
                bno085_enable_rotation_vector_locked(50000);
            }
        }
        xSemaphoreGive(s_i2c_mtx);
    }
    if (err != ESP_OK) {
        if (s_last_imu_ok_us > 0 && (now_us - s_last_imu_ok_us) > IMU_STALE_TIMEOUT_US) {
            telem->imu_valid = false;
        }
        return false;
    }

    uint16_t total_len = (uint16_t)((pkt[0] | ((uint16_t)pkt[1] << 8)) & 0x7FFF);
    uint8_t channel = pkt[2];
    if (total_len >= 16 && channel == 0x03) {
        if (total_len > sizeof(pkt)) total_len = sizeof(pkt);
        /* Walk SH-2 reports inside SHTP cargo, skipping 5-byte 0xFB base timestamp / 0xFA rebase */
        uint16_t off = 4;
        while (off < total_len) {
            uint8_t rid = pkt[off];
            if ((rid == 0xFB || rid == 0xFA) && off + 5 <= total_len) {
                off += 5;
                continue;
            }
            if (rid == 0x05 && off + 12 <= total_len) {
                imu_attitude_t att;
                if (imu_parse_bno085_rotvec_report(&pkt[off], (uint16_t)(total_len - off), &att)) {
                    telem->pitch_deg        = att.pitch_deg;
                    telem->roll_deg         = att.roll_deg;
                    telem->heading_deg      = att.heading_deg;
                    telem->mag_cal_accuracy = att.accuracy;
                    telem->imu_valid        = true;
                    s_last_imu_ok_us        = now_us;
                    return true;
                }
            }
            break; /* Unknown report length; stop scanning this packet */
        }
    }

    if (s_last_imu_ok_us > 0 && (now_us - s_last_imu_ok_us) > IMU_STALE_TIMEOUT_US) {
        telem->imu_valid = false;
    }
    return false;
}

void sensors_imu_start_compass_cal(void) {
    s_req_cal_start = true;
}

void sensors_imu_save_compass_cal(void) {
    s_req_cal_save = true;
}

bool sensors_poll_gps(defender_telemetry_t *telem) {
    if (!s_dev_gps || !telem || !s_i2c_mtx) return false;
    int64_t now_us = esp_timer_get_time();

    /* u-blox DDC: read 2-byte big-endian available count from register 0xFD */
    uint8_t reg_avail = 0xFD;
    uint8_t avail_buf[2] = { 0 };
    esp_err_t err = ESP_FAIL;
    if (xSemaphoreTake(s_i2c_mtx, pdMS_TO_TICKS(50)) == pdTRUE) {
        err = i2c_master_transmit_receive(s_dev_gps, &reg_avail, 1, avail_buf, 2, 30);
        record_i2c_result_locked(err == ESP_OK);
        xSemaphoreGive(s_i2c_mtx);
    }
    if (err != ESP_OK) {
        if (s_last_gps_ok_us > 0 && (now_us - s_last_gps_ok_us) > GPS_STALE_TIMEOUT_US) {
            telem->gps_fix_valid = false;
            telem->metric_valid[METRIC_GPS_SPEED_MPH] = false;
            telem->metric_valid[METRIC_GPS_HEADING_DEG] = false;
        }
        return false;
    }

    uint16_t avail = (uint16_t)(((uint16_t)avail_buf[0] << 8) | avail_buf[1]);
    if (avail == 0 || avail == 0xFFFF) {
        if (s_last_gps_ok_us > 0 && (now_us - s_last_gps_ok_us) > GPS_STALE_TIMEOUT_US) {
            telem->gps_fix_valid = false;
            telem->metric_valid[METRIC_GPS_SPEED_MPH] = false;
            telem->metric_valid[METRIC_GPS_HEADING_DEG] = false;
        }
        return false;
    }

    uint8_t reg_stream = 0xFF;
    uint8_t rx[128];
    int total_parsed = 0;
    /* Drain up to 2048 B per 2 Hz poll to prevent u-blox NEO-M9N 4 KB FIFO overflow */
    uint16_t remaining = avail > 2048 ? 2048 : avail;

    while (remaining > 0) {
        uint16_t chunk = remaining > sizeof(rx) ? sizeof(rx) : remaining;
        esp_err_t rerr = ESP_FAIL;
        if (xSemaphoreTake(s_i2c_mtx, pdMS_TO_TICKS(50)) == pdTRUE) {
            rerr = i2c_master_transmit_receive(s_dev_gps, &reg_stream, 1, rx, chunk, 40);
            record_i2c_result_locked(rerr == ESP_OK);
            xSemaphoreGive(s_i2c_mtx);
        }
        if (rerr != ESP_OK) break;
        total_parsed += nmea_feed_bytes(&s_nmea, rx, chunk, telem);
        remaining = (uint16_t)(remaining - chunk);
    }

    if (total_parsed > 0) {
        s_last_gps_ok_us = now_us;
        return true;
    }
    return false;
}
