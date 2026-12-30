#include "display_dsi.h"

#include "board_config.h"
#include "esp_check.h"
#include "esp_lcd_jd9365_8.h"
#include "esp_lcd_mipi_dsi.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_touch_gt911.h"
#include "esp_ldo_regulator.h"
#include "esp_log.h"
#include "esp_lvgl_port.h"

static const char *TAG = "display_dsi";

esp_err_t display_dsi_init(i2c_master_bus_handle_t shared_i2c_bus, lv_display_t **out_disp) {
    /* 1. Power MIPI-DSI PHY via internal LDO channel 3 @ 2.5V */
    esp_ldo_channel_handle_t phy_ldo = NULL;
    esp_ldo_channel_config_t ldo_cfg = {
        .chan_id    = BOARD_LCD_LDO_CHAN,
        .voltage_mv = BOARD_LCD_LDO_MV,
    };
    ESP_RETURN_ON_ERROR(esp_ldo_acquire_channel(&ldo_cfg, &phy_ldo), TAG, "MIPI-DSI LDO failed");

    /* 2. Create 2-lane MIPI-DSI bus */
    esp_lcd_dsi_bus_handle_t dsi_bus = NULL;
    esp_lcd_dsi_bus_config_t bus_cfg = {
        .bus_id             = 0,
        .num_data_lanes     = BOARD_LCD_DSI_LANES,
        .phy_clk_src        = MIPI_DSI_PHY_CLK_SRC_DEFAULT,
        .lane_bit_rate_mbps = BOARD_LCD_DSI_LANE_MBPS,
    };
    ESP_RETURN_ON_ERROR(esp_lcd_new_dsi_bus(&bus_cfg, &dsi_bus), TAG, "DSI bus init failed");

    /* 3. Create DBI command IO for JD9365 panel init */
    esp_lcd_panel_io_handle_t dbi_io = NULL;
    esp_lcd_dbi_io_config_t dbi_cfg = {
        .virtual_channel = 0,
        .lcd_cmd_bits    = 8,
        .lcd_param_bits  = 8,
    };
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_io_dbi(dsi_bus, &dbi_cfg, &dbi_io), TAG, "DBI IO failed");

    /* 4. Create Waveshare 8-DSI-TOUCH-A JD9365 DPI panel (800x1280 native portrait) */
    esp_lcd_dpi_panel_config_t dpi_cfg = JD9365_8_800_1280_PANEL_60HZ_DPI_CONFIG(LCD_COLOR_PIXEL_FORMAT_RGB565);
    dpi_cfg.num_fbs = 2; /* PSRAM double framebuffer for smooth tear-free 60 FPS gauge sweep */

    jd9365_8_vendor_config_t vendor_cfg = {
        .flags = {
            .use_mipi_interface = 1,
        },
        .mipi_config = {
            .dsi_bus    = dsi_bus,
            .dpi_config = &dpi_cfg,
            .lane_num   = BOARD_LCD_DSI_LANES,
        },
    };
    esp_lcd_panel_dev_config_t panel_cfg = {
        .reset_gpio_num = BOARD_LCD_RST_GPIO,
        .rgb_ele_order  = LCD_RGB_ELEMENT_ORDER_RGB,
        .bits_per_pixel = 16,
        .vendor_config  = &vendor_cfg,
    };
    esp_lcd_panel_handle_t panel = NULL;
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_jd9365_8(dbi_io, &panel_cfg, &panel), TAG, "JD9365 panel failed");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_reset(panel), TAG, "Panel reset failed");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_init(panel), TAG, "Panel init failed");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_disp_on_off(panel, true), TAG, "Panel disp_on failed");

    /* 5. Start esp_lvgl_port task and bind 1280x800 landscape display (90 deg SW rotation) */
    lvgl_port_cfg_t lvgl_cfg = ESP_LVGL_PORT_INIT_CONFIG();
    lvgl_cfg.task_stack = 8192;
    ESP_RETURN_ON_ERROR(lvgl_port_init(&lvgl_cfg), TAG, "lvgl_port_init failed");

    const lvgl_port_display_cfg_t disp_cfg = {
        .io_handle     = dbi_io,
        .panel_handle  = panel,
        .buffer_size   = BOARD_LCD_NATIVE_W * 80,
        .double_buffer = true,
        .hres          = BOARD_LCD_NATIVE_W,
        .vres          = BOARD_LCD_NATIVE_H,
        .monochrome    = false,
        .color_format  = LV_COLOR_FORMAT_RGB565,
        .rotation = {
            .swap_xy  = false,
            .mirror_x = false,
            .mirror_y = false,
        },
        .flags = {
            .buff_spiram = true,
            .sw_rotate   = true,
        },
    };
    /* avoid_tearing requires full-frame DPI mode and is incompatible with sw_rotate partial buffers */
    const lvgl_port_display_dsi_cfg_t dsi_port_cfg = {
        .flags = {
            .avoid_tearing = false,
        },
    };
    lv_display_t *disp = lvgl_port_add_disp_dsi(&disp_cfg, &dsi_port_cfg);
    if (!disp) return ESP_FAIL;

    if (lvgl_port_lock(0)) {
        lv_display_set_rotation(disp, LV_DISPLAY_ROTATION_90);
        lvgl_port_unlock();
    }

    /* 6. Bind GT911 capacitive touch on shared I2C_NUM_0 (probe primary 0x5D and backup 0x14) */
    uint16_t gt911_addr = 0;
    if (shared_i2c_bus) {
        if (i2c_master_probe(shared_i2c_bus, BOARD_I2C_ADDR_GT911, 50) == ESP_OK) {
            gt911_addr = BOARD_I2C_ADDR_GT911;
        } else if (i2c_master_probe(shared_i2c_bus, ESP_LCD_TOUCH_IO_I2C_GT911_ADDRESS_BACKUP, 50) == ESP_OK) {
            gt911_addr = ESP_LCD_TOUCH_IO_I2C_GT911_ADDRESS_BACKUP;
        }
    }

    if (gt911_addr != 0) {
        esp_lcd_panel_io_handle_t tp_io = NULL;
        esp_lcd_panel_io_i2c_config_t tp_io_cfg = ESP_LCD_TOUCH_IO_I2C_GT911_CONFIG();
        tp_io_cfg.dev_addr = gt911_addr;
        tp_io_cfg.scl_speed_hz = BOARD_I2C_FREQ_HZ;
        if (esp_lcd_new_panel_io_i2c(shared_i2c_bus, &tp_io_cfg, &tp_io) == ESP_OK) {
            /* Keep raw portrait coordinates; lv_display_set_rotation(90) rotates touch once in LVGL */
            esp_lcd_touch_config_t tp_cfg = {
                .x_max        = BOARD_LCD_NATIVE_W,
                .y_max        = BOARD_LCD_NATIVE_H,
                .rst_gpio_num = BOARD_TOUCH_RST_GPIO,
                .int_gpio_num = BOARD_TOUCH_INT_GPIO,
                .flags = {
                    .swap_xy  = 0,
                    .mirror_x = 0,
                    .mirror_y = 0,
                },
            };
            esp_lcd_touch_handle_t tp = NULL;
            if (esp_lcd_touch_new_i2c_gt911(tp_io, &tp_cfg, &tp) == ESP_OK) {
                const lvgl_port_touch_cfg_t lv_touch_cfg = {
                    .disp   = disp,
                    .handle = tp,
                };
                lvgl_port_add_touch(&lv_touch_cfg);
                ESP_LOGI(TAG, "GT911 10-pt capacitive touch bound at 0x%02X (1280x800 landscape)", gt911_addr);
            } else {
                ESP_LOGW(TAG, "GT911 driver init failed at 0x%02X", gt911_addr);
                esp_lcd_panel_io_del(tp_io);
            }
        }
    } else {
        ESP_LOGW(TAG, "GT911 touch (0x%02X/0x%02X) not detected; display running without touch input",
                 BOARD_I2C_ADDR_GT911, ESP_LCD_TOUCH_IO_I2C_GT911_ADDRESS_BACKUP);
    }

    if (out_disp) *out_disp = disp;
    ESP_LOGI(TAG, "Waveshare 8-DSI-TOUCH-A display initialized (1280x800 landscape)");
    return ESP_OK;
}
