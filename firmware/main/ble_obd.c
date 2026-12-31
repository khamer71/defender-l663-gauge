#include "ble_obd.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "board_config.h"
#include "esp_log.h"
#include "freertos/task.h"
#include "host/ble_hs.h"
#include "host/util/util.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "obd_protocol.h"

/* Provided by ESP-IDF NimBLE store_config component when CONFIG_BT_NIMBLE_NVS_PERSIST=y */
void ble_store_config_init(void);

static const char *TAG = "ble_obd";

static defender_telemetry_t *s_telem = NULL;
static SemaphoreHandle_t s_telem_mtx = NULL;

static uint16_t s_conn_handle = BLE_HS_CONN_HANDLE_NONE;
static uint16_t s_svc_start_handle = 0;
static uint16_t s_svc_end_handle = 0;
static uint16_t s_chr_notify_val_handle = 0;
static uint16_t s_chr_write_val_handle = 0;
static bool s_gatt_ready = false;
static bool s_disc_started = false;
static bool s_cccd_found = false;

static volatile bool s_req_dtc_scan = false;
static volatile bool s_req_dtc_clear = false;
static volatile bool s_req_forget_ble = false;

static SemaphoreHandle_t s_rx_sem = NULL;
static portMUX_TYPE s_rx_spinlock = portMUX_INITIALIZER_UNLOCKED;
static char s_rx_buf[256];
static size_t s_rx_len = 0;

static void start_scan(void);
static void clear_obd_metrics_locked(void);

static void reset_rx_buffer(void) {
    portENTER_CRITICAL(&s_rx_spinlock);
    s_rx_len = 0;
    s_rx_buf[0] = '\0';
    portEXIT_CRITICAL(&s_rx_spinlock);
    xSemaphoreTake(s_rx_sem, 0);
}

static bool get_gatt_snapshot(uint16_t *out_conn, uint16_t *out_write_hdl) {
    bool ready;
    portENTER_CRITICAL(&s_rx_spinlock);
    ready = s_gatt_ready && s_conn_handle != BLE_HS_CONN_HANDLE_NONE && s_chr_write_val_handle != 0;
    if (out_conn) *out_conn = s_conn_handle;
    if (out_write_hdl) *out_write_hdl = s_chr_write_val_handle;
    portEXIT_CRITICAL(&s_rx_spinlock);
    return ready;
}

static bool send_obd_command(const char *cmd, char *resp_out, size_t resp_size, uint32_t timeout_ms) {
    uint16_t conn_hdl = BLE_HS_CONN_HANDLE_NONE;
    uint16_t write_hdl = 0;
    if (!get_gatt_snapshot(&conn_hdl, &write_hdl)) {
        return false;
    }

    char wire[64];
    int n = snprintf(wire, sizeof(wire), "%s\r", cmd);
    if (n <= 0 || n >= (int)sizeof(wire)) return false;

    reset_rx_buffer();
    int rc = ble_gattc_write_no_rsp_flat(conn_hdl, write_hdl, wire, (uint16_t)n);
    if (rc != 0) {
        /* Fallback to write-with-response if characteristic requires it */
        rc = ble_gattc_write_flat(conn_hdl, write_hdl, wire, (uint16_t)n, NULL, NULL);
        if (rc != 0) return false;
    }

    if (xSemaphoreTake(s_rx_sem, pdMS_TO_TICKS(timeout_ms)) != pdTRUE) {
        return false;
    }

    if (!get_gatt_snapshot(NULL, NULL)) {
        return false; /* Woken by disconnect */
    }

    portENTER_CRITICAL(&s_rx_spinlock);
    size_t copy_len = s_rx_len < resp_size - 1 ? s_rx_len : resp_size - 1;
    memcpy(resp_out, s_rx_buf, copy_len);
    resp_out[copy_len] = '\0';
    portEXIT_CRITICAL(&s_rx_spinlock);
    return true;
}

static int on_cccd_write(uint16_t conn_handle, const struct ble_gatt_error *error,
                         struct ble_gatt_attr *attr, void *arg) {
    (void)attr;
    (void)arg;
    if (error->status == 0) {
        portENTER_CRITICAL(&s_rx_spinlock);
        if (s_conn_handle == conn_handle) {
            s_gatt_ready = true;
        }
        portEXIT_CRITICAL(&s_rx_spinlock);
        ESP_LOGI(TAG, "Subscribed to OBDLink CX notify CCCD; GATT ready");
    } else {
        ESP_LOGW(TAG, "CCCD write failed (status=%d); disconnecting", error->status);
        ble_gap_terminate(conn_handle, BLE_ERR_REM_USER_CONN_TERM);
    }
    return 0;
}

static int on_dsc_disc(uint16_t conn_handle, const struct ble_gatt_error *error,
                       uint16_t chr_val_handle, const struct ble_gatt_dsc *dsc, void *arg) {
    (void)chr_val_handle;
    (void)arg;
    if (error->status == 0 && dsc != NULL) {
        if (ble_uuid_u16(&dsc->uuid.u) == BLE_GATT_DSC_CLT_CFG_UUID16) {
            s_cccd_found = true;
            const uint8_t val[2] = { 0x01, 0x00 }; /* Enable GATT Notifications */
            int rc = ble_gattc_write_flat(conn_handle, dsc->handle, val, sizeof(val), on_cccd_write, NULL);
            if (rc != 0) {
                ESP_LOGW(TAG, "CCCD write dispatch failed (rc=%d); disconnecting", rc);
                ble_gap_terminate(conn_handle, BLE_ERR_REM_USER_CONN_TERM);
            }
        }
    } else if (error->status == BLE_HS_EDONE) {
        if (!s_cccd_found) {
            ESP_LOGW(TAG, "Notify CCCD (0x2902) not found; disconnecting");
            ble_gap_terminate(conn_handle, BLE_ERR_REM_USER_CONN_TERM);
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
            portENTER_CRITICAL(&s_rx_spinlock);
            s_chr_write_val_handle = chr->val_handle;
            portEXIT_CRITICAL(&s_rx_spinlock);
        }
    } else if (error->status == BLE_HS_EDONE) {
        if (s_chr_notify_val_handle && s_chr_write_val_handle) {
            s_cccd_found = false;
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

static int on_mtu_exchange(uint16_t conn_handle, const struct ble_gatt_error *error,
                           uint16_t mtu, void *arg) {
    (void)arg;
    ESP_LOGI(TAG, "MTU exchange complete (status=%d, mtu=%u); discovering 0x%04X",
             error ? error->status : 0, mtu, OBD_BLE_SVC_UUID16);
    ble_uuid16_t svc_uuid = BLE_UUID16_INIT(OBD_BLE_SVC_UUID16);
    int rc = ble_gattc_disc_svc_by_uuid(conn_handle, &svc_uuid.u, on_svc_disc, NULL);
    if (rc != 0) {
        ESP_LOGW(TAG, "Service discovery dispatch failed (rc=%d)", rc);
        ble_gap_terminate(conn_handle, BLE_ERR_REM_USER_CONN_TERM);
    }
    return 0;
}

static void begin_mtu_and_discovery(uint16_t conn_handle) {
    if (s_disc_started) return;
    s_disc_started = true;
    ble_att_set_preferred_mtu(OBD_BLE_PREFERRED_MTU);
    int rc = ble_gattc_exchange_mtu(conn_handle, on_mtu_exchange, NULL);
    if (rc != 0) {
        /* Proceed directly to service discovery if MTU exchange cannot start */
        on_mtu_exchange(conn_handle, NULL, 23, NULL);
    }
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

static void clear_obd_metrics_locked(void) {
    if (!s_telem) return;
    for (int s = 0; s < OBD_POLL_COUNT; s++) {
        const obd_poll_entry_t *e = obd_get_poll_entry((obd_poll_slot_t)s);
        if ((unsigned)e->target_metric < METRIC_COUNT) {
            s_telem->metric_valid[e->target_metric] = false;
        }
    }
    for (int c = 0; c < 4; c++) {
        s_telem->tire_psi_valid[c] = false;
        s_telem->tire_temp_valid[c] = false;
        s_telem->air_spring_valid[c] = false;
    }
    s_telem->susp_height_valid = false;
    s_telem->terrain_mode_valid = false;
    s_telem->gear_valid = false;
    s_telem->tcase_valid = false;
    s_telem->engine_torque_valid = false;
    s_telem->wheel_speed_valid = false;
    s_telem->mhev_pack_v_valid = false;
    s_telem->mhev_cells_valid = false;
    s_telem->mhev_temp_valid = false;
}

static int gap_event_cb(struct ble_gap_event *event, void *arg) {
    (void)arg;
    switch (event->type) {
        case BLE_GAP_EVENT_DISC:
            if (adv_matches_obdlink(&event->disc)) {
                ESP_LOGI(TAG, "Found OBDLink CX / ELM327 BLE adapter, connecting...");
                ble_gap_disc_cancel();
                uint8_t own_addr_type = 0;
                int rc = ble_hs_id_infer_auto(0, &own_addr_type);
                if (rc == 0) {
                    rc = ble_gap_connect(own_addr_type, &event->disc.addr, 15000, NULL, gap_event_cb, NULL);
                }
                if (rc != 0) {
                    ESP_LOGW(TAG, "ble_gap_connect failed (rc=%d), resuming scan", rc);
                    start_scan();
                }
            }
            return 0;

        case BLE_GAP_EVENT_CONNECT:
            if (event->connect.status == 0) {
                portENTER_CRITICAL(&s_rx_spinlock);
                s_conn_handle = event->connect.conn_handle;
                s_gatt_ready = false;
                s_chr_write_val_handle = 0;
                portEXIT_CRITICAL(&s_rx_spinlock);
                s_svc_start_handle = s_svc_end_handle = 0;
                s_chr_notify_val_handle = 0;
                s_disc_started = false;
                s_cccd_found = false;

                ESP_LOGI(TAG, "Connected (handle=%u), initiating BLE security/bonding",
                         event->connect.conn_handle);
                int sec_rc = ble_gap_security_initiate(event->connect.conn_handle);
                if (sec_rc != 0) {
                    /* Adapter may not require bonding or already encrypted; proceed to MTU/discovery */
                    begin_mtu_and_discovery(event->connect.conn_handle);
                }
            } else {
                ESP_LOGW(TAG, "Connect failed (status=%d), resuming scan", event->connect.status);
                start_scan();
            }
            return 0;

        case BLE_GAP_EVENT_ENC_CHANGE:
            ESP_LOGI(TAG, "Encryption change (status=%d)", event->enc_change.status);
            begin_mtu_and_discovery(event->enc_change.conn_handle);
            return 0;

        case BLE_GAP_EVENT_REPEAT_PAIRING: {
            /* Delete stale bond and retry pairing automatically */
            struct ble_gap_conn_desc desc;
            if (ble_gap_conn_find(event->repeat_pairing.conn_handle, &desc) == 0) {
                ble_store_util_delete_peer(&desc.peer_id_addr);
            }
            return BLE_GAP_REPEAT_PAIRING_RETRY;
        }

        case BLE_GAP_EVENT_PASSKEY_ACTION: {
            /* OBDLink CX normally uses Just Works, with fixed fallback passkey 123456 */
            struct ble_sm_io pkey = { 0 };
            pkey.action = event->passkey.params.action;
            if (pkey.action == BLE_SM_IOACT_INPUT) {
                pkey.passkey = 123456;
                ble_sm_inject_io(event->passkey.conn_handle, &pkey);
            } else if (pkey.action == BLE_SM_IOACT_NUMCMP) {
                pkey.numcmp_accept = 1;
                ble_sm_inject_io(event->passkey.conn_handle, &pkey);
            }
            return 0;
        }

        case BLE_GAP_EVENT_DISCONNECT:
            ESP_LOGW(TAG, "OBDLink CX disconnected (reason=%d)", event->disconnect.reason);
            portENTER_CRITICAL(&s_rx_spinlock);
            s_conn_handle = BLE_HS_CONN_HANDLE_NONE;
            s_gatt_ready = false;
            s_chr_write_val_handle = 0;
            portEXIT_CRITICAL(&s_rx_spinlock);
            /* Wake obd_poll_task immediately so it doesn't stall waiting for a reply */
            xSemaphoreGive(s_rx_sem);
            if (s_telem_mtx && xSemaphoreTake(s_telem_mtx, pdMS_TO_TICKS(100)) == pdTRUE) {
                s_telem->obd_connected = false;
                s_telem->dtc_scan_in_progress = false;
                clear_obd_metrics_locked();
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

        case BLE_GAP_EVENT_DISC_COMPLETE: {
            uint16_t cur_conn;
            portENTER_CRITICAL(&s_rx_spinlock);
            cur_conn = s_conn_handle;
            portEXIT_CRITICAL(&s_rx_spinlock);
            if (cur_conn == BLE_HS_CONN_HANDLE_NONE) {
                start_scan();
            }
            return 0;
        }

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

static bool set_can_header(obd_parser_state_t *parser, const char *hdr, char *resp, size_t resp_sz) {
    if (strcmp(parser->active_header, hdr) == 0) return true;
    char hdr_cmd[16];
    snprintf(hdr_cmd, sizeof(hdr_cmd), "ATSH%s", hdr);
    if (send_obd_command(hdr_cmd, resp, resp_sz, 400) && strstr(resp, "OK") != NULL) {
        bool cra_ok;
        if (strcmp(hdr, "7DF") == 0) {
            cra_ok = send_obd_command("ATCRA", resp, resp_sz, 400) && strstr(resp, "OK") != NULL;
        } else {
            unsigned long tx = strtoul(hdr, NULL, 16);
            char cra_cmd[16];
            snprintf(cra_cmd, sizeof(cra_cmd), "ATCRA%03lX", (tx + 8UL) & 0x7FFUL);
            cra_ok = send_obd_command(cra_cmd, resp, resp_sz, 400) && strstr(resp, "OK") != NULL;
        }
        if (cra_ok) {
            snprintf(parser->active_header, sizeof(parser->active_header), "%s", hdr);
            return true;
        }
    }
    parser->active_header[0] = '\0';
    return false;
}

static void obd_poll_task(void *param) {
    (void)param;
    obd_parser_state_t parser;
    obd_parser_init(&parser);
    char resp[256];
    bool initialized = false;
    uint32_t baro_cycle = 0;
    uint8_t consecutive_failures = 0;

    while (1) {
        if (s_req_forget_ble) {
            s_req_forget_ble = false;
            initialized = false;
            consecutive_failures = 0;
            uint16_t cur_conn = BLE_HS_CONN_HANDLE_NONE;
            portENTER_CRITICAL(&s_rx_spinlock);
            cur_conn = s_conn_handle;
            s_gatt_ready = false;
            portEXIT_CRITICAL(&s_rx_spinlock);

            ble_gap_disc_cancel();
            if (cur_conn != BLE_HS_CONN_HANDLE_NONE) {
                ble_gap_terminate(cur_conn, BLE_ERR_REM_USER_CONN_TERM);
                vTaskDelay(pdMS_TO_TICKS(150));
            }
            int rc = ble_store_clear();
            ESP_LOGI(TAG, "Cleared NimBLE NVS bond store (rc=%d); restarting OBDLink scan", rc);
            start_scan();
            vTaskDelay(pdMS_TO_TICKS(250));
            continue;
        }

        if (!get_gatt_snapshot(NULL, NULL)) {
            initialized = false;
            consecutive_failures = 0;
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
                consecutive_failures = 0;
                parser.active_header[0] = '\0';
                if (s_telem_mtx && xSemaphoreTake(s_telem_mtx, pdMS_TO_TICKS(50)) == pdTRUE) {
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
            bool ok = set_can_header(&parser, "7DF", resp, sizeof(resp)) &&
                      send_obd_command("03", resp, sizeof(resp), 2500);
            parser.active_header[0] = '\0';
            if (s_telem_mtx && xSemaphoreTake(s_telem_mtx, pdMS_TO_TICKS(100)) == pdTRUE) {
                if (ok) {
                    obd_parse_dtc_response(resp, s_telem);
                }
                s_telem->dtc_scan_in_progress = false;
                xSemaphoreGive(s_telem_mtx);
            }
        }

        /* Priority 2: Async Mode 04 DTC clear */
        if (s_req_dtc_clear) {
            s_req_dtc_clear = false;
            bool ok = set_can_header(&parser, "7DF", resp, sizeof(resp)) &&
                      send_obd_command("04", resp, sizeof(resp), 2000);
            parser.active_header[0] = '\0';
            if (ok) {
                if (s_telem_mtx && xSemaphoreTake(s_telem_mtx, pdMS_TO_TICKS(100)) == pdTRUE) {
                    s_telem->dtc_count = 0;
                    xSemaphoreGive(s_telem_mtx);
                }
                ESP_LOGI(TAG, "Mode 04 DTC clear acknowledged");
            }
        }

        /* Priority 3: Round-robin Mode 01 + JLR Mode 22 telemetry polling */
        int cycle_hits = 0;
        for (int s = 0; s < OBD_POLL_COUNT && get_gatt_snapshot(NULL, NULL); s++) {
            obd_poll_slot_t slot = (obd_poll_slot_t)s;
            /* Barometric pressure only needs refresh every 20 cycles */
            if (slot == OBD_POLL_BARO && parser.baro_valid && (baro_cycle % 20 != 0)) {
                continue;
            }

            const obd_poll_entry_t *e = obd_get_poll_entry(slot);
            if (!set_can_header(&parser, e->can_header, resp, sizeof(resp))) {
                consecutive_failures++;
                continue;
            }

            if (send_obd_command(e->command, resp, sizeof(resp), 500)) {
                if (s_telem_mtx && xSemaphoreTake(s_telem_mtx, pdMS_TO_TICKS(50)) == pdTRUE) {
                    if (obd_parse_poll_response(&parser, slot, resp, s_telem)) {
                        consecutive_failures = 0;
                        cycle_hits++;
                    } else {
                        consecutive_failures++;
                    }
                    xSemaphoreGive(s_telem_mtx);
                }
            } else {
                consecutive_failures++;
            }

            if (consecutive_failures >= 18) {
                ESP_LOGW(TAG, "OBD ECU unresponsive (%u failures; ignition off?); clearing stale metrics",
                         consecutive_failures);
                if (s_telem_mtx && xSemaphoreTake(s_telem_mtx, pdMS_TO_TICKS(100)) == pdTRUE) {
                    clear_obd_metrics_locked();
                    xSemaphoreGive(s_telem_mtx);
                }
                initialized = false;
                consecutive_failures = 0;
                break;
            }
        }

        /* Priority 4: Tiered extended Chassis & 48V MHEV Health polling
           (skipped if fast cycle had 0 hits so IGN OFF doesn't stall on 23 sleeping DIDs) */
        if (initialized && cycle_hits > 0 && get_gatt_snapshot(NULL, NULL)) {
            bool run_med  = (baro_cycle == 0 || (baro_cycle % 4 == 0));
            bool run_slow = (baro_cycle == 0 || (baro_cycle % 10 == 0));
            for (int e_idx = 0; e_idx < OBD_EXT_POLL_COUNT && get_gatt_snapshot(NULL, NULL); e_idx++) {
                const obd_ext_poll_entry_t *ex = obd_get_ext_poll_entry((obd_ext_poll_slot_t)e_idx);
                if ((ex->tier == 1 && !run_med) || (ex->tier == 2 && !run_slow)) continue;
                if (!set_can_header(&parser, ex->can_header, resp, sizeof(resp))) continue;
                if (send_obd_command(ex->command, resp, sizeof(resp), 600)) {
                    if (s_telem_mtx && xSemaphoreTake(s_telem_mtx, pdMS_TO_TICKS(50)) == pdTRUE) {
                        obd_parse_ext_poll_response(ex->slot, resp, s_telem);
                        xSemaphoreGive(s_telem_mtx);
                    }
                }
            }
        }
        baro_cycle++;
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}

esp_err_t ble_obd_start(defender_telemetry_t *shared_telem, SemaphoreHandle_t telem_mutex) {
    if (!shared_telem || !telem_mutex) return ESP_ERR_INVALID_ARG;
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
    ble_store_config_init();

    nimble_port_freertos_init(nimble_host_task);
    if (xTaskCreate(obd_poll_task, "obd_poll", 6144, NULL, 5, NULL) != pdPASS) {
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}

void ble_obd_request_dtc_scan(void) {
    if (s_telem_mtx && xSemaphoreTake(s_telem_mtx, pdMS_TO_TICKS(50)) == pdTRUE) {
        s_telem->dtc_scan_in_progress = true;
        xSemaphoreGive(s_telem_mtx);
    }
    s_req_dtc_scan = true;
}

void ble_obd_request_dtc_clear(void) {
    if (s_telem_mtx && xSemaphoreTake(s_telem_mtx, pdMS_TO_TICKS(50)) == pdTRUE) {
        s_telem->dtc_count = 0;
        xSemaphoreGive(s_telem_mtx);
    }
    s_req_dtc_clear = true;
}

void ble_obd_forget_bonds_and_repair(void) {
    if (s_telem_mtx && xSemaphoreTake(s_telem_mtx, pdMS_TO_TICKS(100)) == pdTRUE) {
        s_telem->obd_connected = false;
        s_telem->dtc_scan_in_progress = false;
        clear_obd_metrics_locked();
        xSemaphoreGive(s_telem_mtx);
    }
    s_req_forget_ble = true;
    if (s_rx_sem) {
        xSemaphoreGive(s_rx_sem);
    }
}
