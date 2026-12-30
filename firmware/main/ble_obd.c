#include "ble_obd.h"

#include <stdio.h>
#include <string.h>

#include "board_config.h"
#include "esp_log.h"
#include "freertos/task.h"
#include "host/ble_hs.h"
#include "host/util/util.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "obd_protocol.h"
#include "services/gap/ble_svc_gap.h"

static const char *TAG = "ble_obd";

static defender_telemetry_t *s_telem = NULL;
static SemaphoreHandle_t s_telem_mtx = NULL;

static volatile uint16_t s_conn_handle = BLE_HS_CONN_HANDLE_NONE;
static volatile uint16_t s_svc_start_handle = 0;
static volatile uint16_t s_svc_end_handle = 0;
static volatile uint16_t s_chr_notify_val_handle = 0;
static volatile uint16_t s_chr_write_val_handle = 0;
static volatile bool s_gatt_ready = false;

static volatile bool s_req_dtc_scan = false;
static volatile bool s_req_dtc_clear = false;

static SemaphoreHandle_t s_rx_sem = NULL;
static portMUX_TYPE s_rx_spinlock = portMUX_INITIALIZER_UNLOCKED;
static char s_rx_buf[256];
static size_t s_rx_len = 0;

static void start_scan(void);

static void reset_rx_buffer(void) {
    portENTER_CRITICAL(&s_rx_spinlock);
    s_rx_len = 0;
    s_rx_buf[0] = '\0';
    portEXIT_CRITICAL(&s_rx_spinlock);
    xSemaphoreTake(s_rx_sem, 0);
}

static bool send_obd_command(const char *cmd, char *resp_out, size_t resp_size, uint32_t timeout_ms) {
    if (!s_gatt_ready || s_conn_handle == BLE_HS_CONN_HANDLE_NONE || s_chr_write_val_handle == 0) {
        return false;
    }

    char wire[64];
    int n = snprintf(wire, sizeof(wire), "%s\r", cmd);
    if (n <= 0 || n >= (int)sizeof(wire)) return false;

    reset_rx_buffer();
    int rc = ble_gattc_write_no_rsp_flat(s_conn_handle, s_chr_write_val_handle, wire, (uint16_t)n);
    if (rc != 0) {
        /* Fallback to write-with-response if characteristic requires it */
        rc = ble_gattc_write_flat(s_conn_handle, s_chr_write_val_handle, wire, (uint16_t)n, NULL, NULL);
        if (rc != 0) return false;
    }

    if (xSemaphoreTake(s_rx_sem, pdMS_TO_TICKS(timeout_ms)) != pdTRUE) {
        return false;
    }

    portENTER_CRITICAL(&s_rx_spinlock);
    size_t copy_len = s_rx_len < resp_size - 1 ? s_rx_len : resp_size - 1;
    memcpy(resp_out, s_rx_buf, copy_len);
    resp_out[copy_len] = '\0';
    portEXIT_CRITICAL(&s_rx_spinlock);
    return true;
}

static int on_dsc_disc(uint16_t conn_handle, const struct ble_gatt_error *error,
                       uint16_t chr_val_handle, const struct ble_gatt_dsc *dsc, void *arg) {
    (void)chr_val_handle;
    (void)arg;
    if (error->status == 0 && dsc != NULL) {
        if (ble_uuid_u16(&dsc->uuid.u) == BLE_GATT_DSC_CLT_CFG_UUID16) {
            uint8_t val[2] = { 0x01, 0x00 }; /* Enable GATT Notifications */
            ble_gattc_write_flat(conn_handle, dsc->handle, val, sizeof(val), NULL, NULL);
            s_gatt_ready = true;
            ESP_LOGI(TAG, "Subscribed to OBDLink CX notify CCCD (handle 0x%04X)", dsc->handle);
        }
    }
    return 0;
}

static int on_chr_disc(uint16_t conn_handle, const struct ble_gatt_error *error,
                       const struct ble_gatt_chr *chr, void *arg) {
    (void)arg;
    if (error->status == 0 && chr != NULL) {
        uint16_t u16 = ble_uuid_u16(&chr->uuid.u);
        if (u16 == OBD_BLE_CHR_NOTIFY_UUID16) {
            s_chr_notify_val_handle = chr->val_handle;
        } else if (u16 == OBD_BLE_CHR_WRITE_UUID16) {
            s_chr_write_val_handle = chr->val_handle;
        }
    } else if (error->status == BLE_HS_EDONE) {
        if (s_chr_notify_val_handle && s_chr_write_val_handle) {
            ble_gattc_disc_all_dscs(conn_handle, s_chr_notify_val_handle, s_svc_end_handle, on_dsc_disc, NULL);
        } else {
            ESP_LOGW(TAG, "OBD GATT characteristics 0xFFF1/0xFFF2 missing; disconnecting");
            ble_gap_terminate(conn_handle, BLE_ERR_REM_USER_CONN_TERM);
        }
    }
    return 0;
}

static int on_svc_disc(uint16_t conn_handle, const struct ble_gatt_error *error,
                       const struct ble_gatt_svc *service, void *arg) {
    (void)arg;
    if (error->status == 0 && service != NULL) {
        s_svc_start_handle = service->start_handle;
        s_svc_end_handle = service->end_handle;
    } else if (error->status == BLE_HS_EDONE) {
        if (s_svc_start_handle != 0) {
            ble_gattc_disc_all_chrs(conn_handle, s_svc_start_handle, s_svc_end_handle, on_chr_disc, NULL);
        } else {
            ESP_LOGW(TAG, "Service 0xFFF0 not found; disconnecting");
            ble_gap_terminate(conn_handle, BLE_ERR_REM_USER_CONN_TERM);
        }
    }
    return 0;
}

static bool adv_matches_obdlink(const struct ble_gap_disc_desc *disc) {
    struct ble_hs_adv_fields fields;
    if (ble_hs_adv_parse_fields(&fields, disc->data, disc->length_data) != 0) return false;

    for (int i = 0; i < fields.num_uuids16; i++) {
        if (ble_uuid_u16(&fields.uuids16[i].u) == OBD_BLE_SVC_UUID16) {
            return true;
        }
    }
    if (fields.name != NULL && fields.name_len >= strlen(OBD_BLE_NAME_PREFIX)) {
        if (memcmp(fields.name, OBD_BLE_NAME_PREFIX, strlen(OBD_BLE_NAME_PREFIX)) == 0) {
            return true;
        }
    }
    return false;
}

static int gap_event_cb(struct ble_gap_event *event, void *arg) {
    (void)arg;
    switch (event->type) {
        case BLE_GAP_EVENT_DISC:
            if (adv_matches_obdlink(&event->disc)) {
                ESP_LOGI(TAG, "Found OBDLink CX / ELM327 BLE adapter, connecting...");
                ble_gap_disc_cancel();
                uint8_t own_addr_type;
                ble_hs_id_infer_auto(0, &own_addr_type);
                ble_gap_connect(own_addr_type, &event->disc.addr, 15000, NULL, gap_event_cb, NULL);
            }
            return 0;

        case BLE_GAP_EVENT_CONNECT:
            if (event->connect.status == 0) {
                s_conn_handle = event->connect.conn_handle;
                s_gatt_ready = false;
                s_svc_start_handle = s_svc_end_handle = 0;
                s_chr_notify_val_handle = s_chr_write_val_handle = 0;
                ESP_LOGI(TAG, "Connected (handle=%u), requesting MTU %d + bonding",
                         s_conn_handle, OBD_BLE_PREFERRED_MTU);
                ble_att_set_preferred_mtu(OBD_BLE_PREFERRED_MTU);
                ble_gattc_exchange_mtu(s_conn_handle, NULL, NULL);
                ble_gap_security_initiate(s_conn_handle);
                ble_uuid16_t svc_uuid = BLE_UUID16_INIT(OBD_BLE_SVC_UUID16);
                ble_gattc_disc_svc_by_uuid(s_conn_handle, &svc_uuid.u, on_svc_disc, NULL);
            } else {
                ESP_LOGW(TAG, "Connect failed (status=%d), resuming scan", event->connect.status);
                start_scan();
            }
            return 0;

        case BLE_GAP_EVENT_DISCONNECT:
            ESP_LOGW(TAG, "OBDLink CX disconnected (reason=%d)", event->disconnect.reason);
            s_conn_handle = BLE_HS_CONN_HANDLE_NONE;
            s_gatt_ready = false;
            if (xSemaphoreTake(s_telem_mtx, pdMS_TO_TICKS(50)) == pdTRUE) {
                s_telem->obd_connected = false;
                for (int m = 0; m < METRIC_GPS_SPEED_MPH; m++) {
                    s_telem->metric_valid[m] = false;
                }
                xSemaphoreGive(s_telem_mtx);
            }
            start_scan();
            return 0;

        case BLE_GAP_EVENT_NOTIFY_RX: {
            uint16_t len = OS_MBUF_PKTLEN(event->notify_rx.om);
            uint8_t tmp[256];
            if (len > sizeof(tmp)) len = sizeof(tmp);
            os_mbuf_copydata(event->notify_rx.om, 0, len, tmp);

            bool prompt_seen = false;
            portENTER_CRITICAL(&s_rx_spinlock);
            for (uint16_t i = 0; i < len; i++) {
                char c = (char)tmp[i];
                if (s_rx_len + 1 < sizeof(s_rx_buf)) {
                    s_rx_buf[s_rx_len++] = c;
                    s_rx_buf[s_rx_len] = '\0';
                }
                if (c == '>') prompt_seen = true;
            }
            portEXIT_CRITICAL(&s_rx_spinlock);

            if (prompt_seen) {
                xSemaphoreGive(s_rx_sem);
            }
            return 0;
        }

        case BLE_GAP_EVENT_DISC_COMPLETE:
            if (s_conn_handle == BLE_HS_CONN_HANDLE_NONE) {
                start_scan();
            }
            return 0;

        default:
            return 0;
    }
}

static void start_scan(void) {
    uint8_t own_addr_type;
    if (ble_hs_id_infer_auto(0, &own_addr_type) != 0) return;

    struct ble_gap_disc_params params = { 0 };
    params.passive = 0;
    params.filter_duplicates = 1;
    params.itvl = 0x0060;
    params.window = 0x0030;
    ble_gap_disc(own_addr_type, 10000, &params, gap_event_cb, NULL);
}

static void on_nimble_sync(void) {
    ble_hs_util_ensure_addr(0);
    ESP_LOGI(TAG, "NimBLE host synced; scanning for OBDLink CX (0x%04X)", OBD_BLE_SVC_UUID16);
    start_scan();
}

static void nimble_host_task(void *param) {
    (void)param;
    nimble_port_run();
    nimble_port_freertos_deinit();
}

static void obd_poll_task(void *param) {
    (void)param;
    obd_parser_state_t parser;
    obd_parser_init(&parser);
    char resp[256];
    bool initialized = false;
    uint32_t baro_cycle = 0;

    while (1) {
        if (!s_gatt_ready) {
            initialized = false;
            vTaskDelay(pdMS_TO_TICKS(250));
            continue;
        }

        if (!initialized) {
            bool ok = true;
            for (size_t i = 0; i < DEFENDER_OBD_INIT_CMD_COUNT; i++) {
                uint32_t wait_ms = (i == 0) ? 1500 : 600; /* ATZ takes slightly longer */
                if (!send_obd_command(DEFENDER_OBD_INIT_CMDS[i], resp, sizeof(resp), wait_ms)) {
                    ok = false;
                    break;
                }
            }
            if (ok) {
                initialized = true;
                parser.active_header[0] = '\0';
                if (xSemaphoreTake(s_telem_mtx, pdMS_TO_TICKS(50)) == pdTRUE) {
                    s_telem->obd_connected = true;
                    xSemaphoreGive(s_telem_mtx);
                }
                ESP_LOGI(TAG, "OBDLink CX initialized (ISO 15765-4 11-bit 500k CAN)");
            } else {
                vTaskDelay(pdMS_TO_TICKS(500));
                continue;
            }
        }

        /* Priority 1: Async Mode 03 DTC scan */
        if (s_req_dtc_scan) {
            s_req_dtc_scan = false;
            send_obd_command("ATSH7DF", resp, sizeof(resp), 400);
            parser.active_header[0] = '\0';
            if (send_obd_command("03", resp, sizeof(resp), 2500)) {
                if (xSemaphoreTake(s_telem_mtx, pdMS_TO_TICKS(50)) == pdTRUE) {
                    obd_parse_dtc_response(resp, s_telem);
                    xSemaphoreGive(s_telem_mtx);
                }
            } else if (xSemaphoreTake(s_telem_mtx, pdMS_TO_TICKS(50)) == pdTRUE) {
                s_telem->dtc_scan_in_progress = false;
                xSemaphoreGive(s_telem_mtx);
            }
        }

        /* Priority 2: Async Mode 04 DTC clear */
        if (s_req_dtc_clear) {
            s_req_dtc_clear = false;
            send_obd_command("ATSH7DF", resp, sizeof(resp), 400);
            parser.active_header[0] = '\0';
            if (send_obd_command("04", resp, sizeof(resp), 2000)) {
                if (xSemaphoreTake(s_telem_mtx, pdMS_TO_TICKS(50)) == pdTRUE) {
                    s_telem->dtc_count = 0;
                    xSemaphoreGive(s_telem_mtx);
                }
                ESP_LOGI(TAG, "Mode 04 DTC clear acknowledged");
            }
        }

        /* Priority 3: Round-robin Mode 01 + JLR Mode 22 telemetry polling */
        for (int s = 0; s < OBD_POLL_COUNT && s_gatt_ready; s++) {
            obd_poll_slot_t slot = (obd_poll_slot_t)s;
            /* Barometric pressure only needs refresh every 20 cycles */
            if (slot == OBD_POLL_BARO && parser.baro_valid && (baro_cycle % 20 != 0)) {
                continue;
            }

            const obd_poll_entry_t *e = obd_get_poll_entry(slot);
            if (strcmp(parser.active_header, e->can_header) != 0) {
                char hdr_cmd[16];
                snprintf(hdr_cmd, sizeof(hdr_cmd), "ATSH%s", e->can_header);
                if (send_obd_command(hdr_cmd, resp, sizeof(resp), 400)) {
                    snprintf(parser.active_header, sizeof(parser.active_header), "%s", e->can_header);
                }
            }

            if (send_obd_command(e->command, resp, sizeof(resp), 500)) {
                if (xSemaphoreTake(s_telem_mtx, pdMS_TO_TICKS(50)) == pdTRUE) {
                    obd_parse_poll_response(&parser, slot, resp, s_telem);
                    xSemaphoreGive(s_telem_mtx);
                }
            }
        }
        baro_cycle++;
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}

esp_err_t ble_obd_start(defender_telemetry_t *shared_telem, SemaphoreHandle_t telem_mutex) {
    s_telem = shared_telem;
    s_telem_mtx = telem_mutex;
    s_rx_sem = xSemaphoreCreateBinary();
    if (!s_rx_sem) return ESP_ERR_NO_MEM;

    esp_err_t err = nimble_port_init();
    if (err != ESP_OK) return err;

    ble_hs_cfg.sync_cb = on_nimble_sync;
    ble_hs_cfg.sm_bonding = 1;
    ble_hs_cfg.sm_mitm = 0;
    ble_hs_cfg.sm_sc = 1;
    ble_hs_cfg.sm_io_cap = BLE_SM_IO_CAP_NO_IO;
    ble_hs_cfg.store_status_cb = ble_store_util_status_rr;
    ble_svc_gap_device_name_set("Defender-L663-Gauge");

    nimble_port_freertos_init(nimble_host_task);
    xTaskCreate(obd_poll_task, "obd_poll", 4096, NULL, 5, NULL);
    return ESP_OK;
}

void ble_obd_request_dtc_scan(void) {
    if (xSemaphoreTake(s_telem_mtx, pdMS_TO_TICKS(50)) == pdTRUE) {
        s_telem->dtc_scan_in_progress = true;
        xSemaphoreGive(s_telem_mtx);
    }
    s_req_dtc_scan = true;
}

void ble_obd_request_dtc_clear(void) {
    s_req_dtc_clear = true;
}
