#include "sensors_i2c.h"

#include <string.h>

#include "board_config.h"
#include "esp_log.h"
#include "imu_math.h"
#include "nmea_parser.h"

static const char *TAG = "sensors_i2c";

static i2c_master_bus_handle_t s_bus = NULL;
static i2c_master_dev_handle_t s_dev_bk = NULL;
static i2c_master_dev_handle_t s_dev_veml = NULL;
static i2c_master_dev_handle_t s_dev_bno = NULL;
static i2c_master_dev_handle_t s_dev_gps = NULL;

static uint8_t s_bno_seq_ctrl = 0;
static nmea_parser_t s_nmea;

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

static void veml7700_configure(void) {
    if (!s_dev_veml) return;
    /* ALS_CONF (reg 0x00): Gain = 1/8 (bits 12:11 = 10 -> 0x1000), IT = 100ms (0x0000), Power ON (bit 0 = 0).
       Resolution at Gain 1/8, 100ms = 0.4608 lux/count (covers up to ~30,000 lx sunlight). */
    uint8_t cmd[3] = { 0x00, 0x00, 0x10 };
    i2c_master_transmit(s_dev_veml, cmd, sizeof(cmd), 50);
}

static void bno085_send_shtp_control(const uint8_t *payload, uint16_t payload_len) {
    if (!s_dev_bno || payload_len > 32) return;
    uint8_t pkt[4 + 32];
    uint16_t total = (uint16_t)(4 + payload_len);
    pkt[0] = (uint8_t)(total & 0xFF);
    pkt[1] = (uint8_t)((total >> 8) & 0xFF);
    pkt[2] = 0x02; /* SHTP Channel 2: SH-2 Control */
    pkt[3] = s_bno_seq_ctrl++;
    memcpy(&pkt[4], payload, payload_len);
    i2c_master_transmit(s_dev_bno, pkt, total, 50);
}

static void bno085_enable_rotation_vector(uint32_t interval_us) {
    /* SH-2 Set Feature Command (0xFD) for Report ID 0x05 (Rotation Vector) */
    uint8_t cmd[17] = { 0 };
    cmd[0] = 0xFD;
    cmd[1] = 0x05; /* Rotation Vector (9-DOF fused Pitch/Roll/Mag Heading) */
    cmd[5] = (uint8_t)(interval_us & 0xFF);
    cmd[6] = (uint8_t)((interval_us >> 8) & 0xFF);
    cmd[7] = (uint8_t)((interval_us >> 16) & 0xFF);
    cmd[8] = (uint8_t)((interval_us >> 24) & 0xFF);
    bno085_send_shtp_control(cmd, sizeof(cmd));
}

esp_err_t sensors_i2c_init(void) {
    nmea_parser_init(&s_nmea, DEFENDER_UTC_OFFSET_HOURS);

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
    probe_and_add(BOARD_I2C_ADDR_UBLOX_M10, "u-blox M10 GPS",          &s_dev_gps);

    veml7700_configure();
    if (s_dev_bno) {
        bno085_enable_rotation_vector(50000); /* 20 Hz */
    }
    sensors_set_backlight_pct(85);
    return ESP_OK;
}

i2c_master_bus_handle_t sensors_get_i2c_bus(void) {
    return s_bus;
}

void sensors_set_backlight_pct(uint8_t pct) {
    if (!s_dev_bk) return;
    if (pct < 5) pct = 5;
    if (pct > 100) pct = 100;
    uint8_t raw = (uint8_t)((pct * 255U) / 100U);
    uint8_t buf[2] = { BOARD_LCD_BK_REG, raw };
    i2c_master_transmit(s_dev_bk, buf, sizeof(buf), 30);
}

bool sensors_poll_lux(defender_telemetry_t *telem) {
    if (!s_dev_veml || !telem) return false;
    uint8_t reg = 0x04; /* ALS data register */
    uint8_t rx[2] = { 0 };
    if (i2c_master_transmit_receive(s_dev_veml, &reg, 1, rx, 2, 30) != ESP_OK) {
        return false;
    }
    uint16_t raw = (uint16_t)rx[0] | ((uint16_t)rx[1] << 8);
    telem->ambient_lux = (float)raw * 0.4608f;
    return true;
}

bool sensors_poll_imu(defender_telemetry_t *telem) {
    if (!s_dev_bno || !telem) return false;

    /* Read up to 64 bytes of SHTP packet from BNO085 */
    uint8_t pkt[64] = { 0 };
    if (i2c_master_receive(s_dev_bno, pkt, sizeof(pkt), 30) != ESP_OK) {
        return false;
    }
    uint16_t total_len = (uint16_t)((pkt[0] | ((uint16_t)pkt[1] << 8)) & 0x7FFF);
    uint8_t channel = pkt[2];
    if (total_len < 16 || channel != 0x03) {
        return false; /* Not an input sensor report packet */
    }
    if (total_len > sizeof(pkt)) total_len = sizeof(pkt);

    /* Scan payload past 4-byte SHTP header (and optional 5-byte base timestamp 0xFB) */
    uint16_t off = 4;
    if (off + 5 < total_len && pkt[off] == 0xFB) {
        off += 5;
    }
    imu_attitude_t att;
    if (off + 12 <= total_len && imu_parse_bno085_rotvec_report(&pkt[off], (uint16_t)(total_len - off), &att)) {
        telem->pitch_deg        = att.pitch_deg;
        telem->roll_deg         = att.roll_deg;
        telem->heading_deg      = att.heading_deg;
        telem->mag_cal_accuracy = att.accuracy;
        telem->imu_valid        = true;
        return true;
    }
    return false;
}

void sensors_imu_start_compass_cal(void) {
    if (!s_dev_bno) return;
    /* SH-2 Command Request (0xF2), Command 0x07 (ME Calibration):
       P0=1 (Accel), P1=1 (Gyro), P2=1 (Mag), P3=0 (Configure), P4=0 (Planar Accel) */
    uint8_t cmd[12] = { 0xF2, s_bno_seq_ctrl, 0x07, 0x01, 0x01, 0x01, 0x00, 0x00, 0, 0, 0, 0 };
    bno085_send_shtp_control(cmd, sizeof(cmd));
    ESP_LOGI(TAG, "BNO085 dynamic magnetometer calibration started");
}

void sensors_imu_save_compass_cal(void) {
    if (!s_dev_bno) return;
    /* SH-2 Command Request (0xF2), Command 0x06 (Save DCD to BNO085 flash) */
    uint8_t cmd[12] = { 0xF2, s_bno_seq_ctrl, 0x06, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
    bno085_send_shtp_control(cmd, sizeof(cmd));
    ESP_LOGI(TAG, "BNO085 calibration DCD saved to flash");
}

bool sensors_poll_gps(defender_telemetry_t *telem) {
    if (!s_dev_gps || !telem) return false;
    /* u-blox DDC: read 2-byte big-endian available count from register 0xFD */
    uint8_t reg_avail = 0xFD;
    uint8_t avail_buf[2] = { 0 };
    if (i2c_master_transmit_receive(s_dev_gps, &reg_avail, 1, avail_buf, 2, 30) != ESP_OK) {
        return false;
    }
    uint16_t avail = (uint16_t)(((uint16_t)avail_buf[0] << 8) | avail_buf[1]);
    if (avail == 0 || avail == 0xFFFF) return false;

    uint8_t reg_stream = 0xFF;
    uint8_t rx[128];
    int total_parsed = 0;
    uint16_t remaining = avail > 512 ? 512 : avail;

    while (remaining > 0) {
        uint16_t chunk = remaining > sizeof(rx) ? sizeof(rx) : remaining;
        if (i2c_master_transmit_receive(s_dev_gps, &reg_stream, 1, rx, chunk, 40) != ESP_OK) {
            break;
        }
        total_parsed += nmea_feed_bytes(&s_nmea, rx, chunk, telem);
        remaining = (uint16_t)(remaining - chunk);
    }
    return total_parsed > 0;
}
