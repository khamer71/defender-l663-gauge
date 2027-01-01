#include "wifi_ota.h"

#include <stdio.h>
#include <string.h>

#include "board_config.h"
#include "esp_event.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_ota_ops.h"
#include "esp_system.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

static const char *TAG = "wifi_ota";

#define OTA_MAX_TIMEOUT_RETRIES 5
#define OTA_AP_URL              "http://192.168.4.1/ota"
#define OTA_AP_CHANNEL          1

/* Microsecond-only state mutex (never held across blocking Wi-Fi / HTTPD calls,
   so 20 Hz sensors_task reads never stall). */
static SemaphoreHandle_t s_state_mtx = NULL;
static TaskHandle_t s_worker_task = NULL;
static bool s_desired_enabled = false;
static bool s_active = false;
static bool s_ota_in_progress = false;
static char s_ota_ssid[33] = "";
static char s_ota_url[48] = "";

/* Owned exclusively by the single serialized wifi_ota_ctl worker task */
static bool s_netif_inited = false;
static httpd_handle_t s_httpd = NULL;
static esp_netif_t *s_netif_ap = NULL;

static const char *kOtaHtmlPage =
    "<!doctype html><html><head><meta charset=utf-8>"
    "<title>Defender L663 Gauge OTA</title>"
    "<style>body{background:#121412;color:#e8ece6;font-family:sans-serif;max-width:520px;margin:40px auto;padding:20px}"
    "button{background:#3a7d44;color:#fff;border:0;padding:12px 24px;font-size:16px;border-radius:6px;cursor:pointer}"
    "button:disabled{opacity:.5;cursor:not-allowed}"
    "input{margin:16px 0;display:block;color:#fff}</style></head>"
    "<body><h2>Defender L663 Gauge — Wi-Fi 6 OTA</h2>"
    "<p>Select compiled <code>defender_l663_gauge.bin</code> firmware image (parked only):</p>"
    "<input id=f type=file accept='.bin'>"
    "<button id=b onclick='go()'>Upload & Flash</button><p id=s></p>"
    "<script>async function go(){const f=document.getElementById('f').files[0];if(!f)return;"
    "const b=document.getElementById('b'),s=document.getElementById('s');b.disabled=true;s.textContent='Flashing...';"
    "try{const r=await fetch('/ota',{method:'POST',headers:{'X-OTA-Confirm':'defender-l663'},body:f});"
    "s.textContent=await r.text();if(!r.ok)b.disabled=false;}"
    "catch(e){s.textContent='Upload failed: '+e;b.disabled=false;}}</script></body></html>";

static void ensure_state_mutex(void) {
    if (!s_state_mtx) {
        s_state_mtx = xSemaphoreCreateMutex();
    }
}

static void set_ota_in_progress(bool in_progress) {
    ensure_state_mutex();
    if (s_state_mtx) {
        xSemaphoreTake(s_state_mtx, portMAX_DELAY);
        s_ota_in_progress = in_progress;
        xSemaphoreGive(s_state_mtx);
    }
}

static esp_err_t ota_get_handler(httpd_req_t *req) {
    httpd_resp_set_type(req, "text/html");
    return httpd_resp_send(req, kOtaHtmlPage, HTTPD_RESP_USE_STRLEN);
}

static void reboot_task(void *arg) {
    (void)arg;
    vTaskDelay(pdMS_TO_TICKS(1500));
    esp_restart();
}

static esp_err_t ota_post_handler(httpd_req_t *req) {
    /* Require custom header to block cross-origin browser no-cors CSRF POSTs */
    char hdr[32] = { 0 };
    if (httpd_req_get_hdr_value_str(req, "X-OTA-Confirm", hdr, sizeof(hdr)) != ESP_OK ||
        strcmp(hdr, "defender-l663") != 0) {
        httpd_resp_send_err(req, HTTPD_403_FORBIDDEN, "Missing X-OTA-Confirm header");
        return ESP_FAIL;
    }

    const esp_partition_t *update_part = esp_ota_get_next_update_partition(NULL);
    if (!update_part) {
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "No OTA partition");
        return ESP_FAIL;
    }
    if (req->content_len <= 0 || (size_t)req->content_len > update_part->size) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "Invalid firmware image size");
        return ESP_FAIL;
    }

    ensure_state_mutex();
    if (!s_state_mtx || xSemaphoreTake(s_state_mtx, pdMS_TO_TICKS(200)) != pdTRUE) {
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "OTA lock busy");
        return ESP_FAIL;
    }
    if (s_ota_in_progress) {
        xSemaphoreGive(s_state_mtx);
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "OTA already in progress");
        return ESP_FAIL;
    }
    s_ota_in_progress = true;
    xSemaphoreGive(s_state_mtx);

    esp_ota_handle_t ota_handle = 0;
    esp_err_t err = esp_ota_begin(update_part, (size_t)req->content_len, &ota_handle);
    if (err != ESP_OK) {
        set_ota_in_progress(false);
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "esp_ota_begin failed");
        return err;
    }

    char buf[2048];
    int remaining = req->content_len;
    int timeout_retries = 0;
    while (remaining > 0) {
        int to_read = remaining > (int)sizeof(buf) ? (int)sizeof(buf) : remaining;
        int n = httpd_req_recv(req, buf, to_read);
        if (n <= 0) {
            if (n == HTTPD_SOCK_ERR_TIMEOUT && ++timeout_retries <= OTA_MAX_TIMEOUT_RETRIES) {
                continue;
            }
            esp_ota_abort(ota_handle);
            set_ota_in_progress(false);
            httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Receive timed out or aborted");
            return ESP_FAIL;
        }
        timeout_retries = 0;
        err = esp_ota_write(ota_handle, buf, (size_t)n);
        if (err != ESP_OK) {
            esp_ota_abort(ota_handle);
            set_ota_in_progress(false);
            httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "esp_ota_write failed");
            return err;
        }
        remaining -= n;
    }

    err = esp_ota_end(ota_handle);
    if (err == ESP_OK) {
        err = esp_ota_set_boot_partition(update_part);
    }
    if (err != ESP_OK) {
        set_ota_in_progress(false);
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "OTA image verification failed");
        return err;
    }

    /* Keep s_ota_in_progress = true through reboot so concurrent OFF/POST cannot race response */
    httpd_resp_sendstr(req, "OTA flash complete! Rebooting Defender Gauge...");
    ESP_LOGI(TAG, "OTA update written to %s; rebooting...", update_part->label);
    if (xTaskCreate(reboot_task, "ota_reboot", 2048, NULL, 5, NULL) != pdPASS) {
        esp_restart();
    }
    return ESP_OK;
}

static esp_err_t start_httpd(void) {
    httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
    cfg.stack_size = 8192;
    esp_err_t err = httpd_start(&s_httpd, &cfg);
    if (err != ESP_OK) return err;

    const httpd_uri_t uri_root = { .uri = "/",    .method = HTTP_GET,  .handler = ota_get_handler };
    const httpd_uri_t uri_get  = { .uri = "/ota", .method = HTTP_GET,  .handler = ota_get_handler };
    const httpd_uri_t uri_post = { .uri = "/ota", .method = HTTP_POST, .handler = ota_post_handler };
    if (httpd_register_uri_handler(s_httpd, &uri_root) != ESP_OK ||
        httpd_register_uri_handler(s_httpd, &uri_get)  != ESP_OK ||
        httpd_register_uri_handler(s_httpd, &uri_post) != ESP_OK) {
        httpd_stop(s_httpd);
        s_httpd = NULL;
        return ESP_FAIL;
    }
    return ESP_OK;
}

static void publish_state(bool active, const char *ssid, const char *url) {
    if (s_state_mtx) {
        xSemaphoreTake(s_state_mtx, portMAX_DELAY);
        s_active = active;
        snprintf(s_ota_ssid, sizeof(s_ota_ssid), "%s", ssid ? ssid : "");
        snprintf(s_ota_url, sizeof(s_ota_url), "%s", url ? url : "");
        xSemaphoreGive(s_state_mtx);
    }
}

static void apply_wifi_ota_state(bool enabled) {
    bool cur_active = false;
    bool in_progress = false;
    xSemaphoreTake(s_state_mtx, portMAX_DELAY);
    cur_active = s_active;
    in_progress = s_ota_in_progress;
    xSemaphoreGive(s_state_mtx);

    if (enabled == cur_active) {
        return;
    }

    if (!enabled) {
        if (in_progress) {
            ESP_LOGW(TAG, "Refusing to stop Wi-Fi OTA while flash is in progress");
            return;
        }
        if (s_httpd) {
            httpd_stop(s_httpd);
            s_httpd = NULL;
        }
        esp_err_t stop_err = esp_wifi_stop();
        if (stop_err != ESP_OK && stop_err != ESP_ERR_WIFI_NOT_INIT && stop_err != ESP_ERR_WIFI_NOT_STARTED) {
            ESP_LOGW(TAG, "esp_wifi_stop returned %s", esp_err_to_name(stop_err));
        }
        publish_state(false, "", "");
        ESP_LOGI(TAG, "Wi-Fi 6 OTA hotspot stopped (radio OFF)");
        return;
    }

    esp_err_t ret;
    if (!s_netif_inited) {
        ret = esp_netif_init();
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "esp_netif_init failed");
            goto fail;
        }
        esp_err_t ev = esp_event_loop_create_default();
        if (ev != ESP_OK && ev != ESP_ERR_INVALID_STATE) {
            ret = ev;
            goto fail;
        }
        if (!s_netif_ap) {
            s_netif_ap = esp_netif_create_default_wifi_ap();
            if (!s_netif_ap) {
                ESP_LOGE(TAG, "create_default_wifi_ap failed");
                ret = ESP_ERR_NO_MEM;
                goto fail;
            }
        }
        wifi_init_config_t wcfg = WIFI_INIT_CONFIG_DEFAULT();
        ret = esp_wifi_init(&wcfg);
        if (ret != ESP_OK) {
            ESP_LOGE(TAG, "esp_wifi_init failed");
            goto fail;
        }
        s_netif_inited = true;
    }

    wifi_config_t ap_cfg = { 0 };
    size_t ssid_len = strnlen(DEFENDER_OTA_AP_SSID, sizeof(ap_cfg.ap.ssid));
    memcpy(ap_cfg.ap.ssid, DEFENDER_OTA_AP_SSID, ssid_len);
    ap_cfg.ap.ssid_len = (uint8_t)ssid_len;

    size_t pass_len = strlen(DEFENDER_OTA_AP_PASS);
    // cppcheck-suppress knownConditionTrueFalse
    if (pass_len == 0) {
        ap_cfg.ap.authmode = WIFI_AUTH_OPEN;
    // cppcheck-suppress knownConditionTrueFalse
    } else if (pass_len >= 8 && pass_len < sizeof(ap_cfg.ap.password)) {
        memcpy(ap_cfg.ap.password, DEFENDER_OTA_AP_PASS, pass_len);
        ap_cfg.ap.authmode = WIFI_AUTH_WPA2_PSK;
    } else {
        ESP_LOGE(TAG, "DEFENDER_OTA_AP_PASS must be empty (open) or 8..63 chars (got %u)", (unsigned)pass_len);
        ret = ESP_ERR_INVALID_ARG;
        goto fail;
    }

    ap_cfg.ap.channel = OTA_AP_CHANNEL;
    ap_cfg.ap.max_connection = 2;
    ap_cfg.ap.pmf_cfg.capable = true;
    ap_cfg.ap.pmf_cfg.required = false;

    ret = esp_wifi_set_mode(WIFI_MODE_AP);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "wifi_set_mode AP failed");
        goto fail;
    }
    ret = esp_wifi_set_config(WIFI_IF_AP, &ap_cfg);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "wifi_set_config AP failed");
        goto fail;
    }
    ret = esp_wifi_start();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "wifi_start AP failed");
        goto fail;
    }
    ret = start_httpd();
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "httpd_start failed");
        goto fail_wifi;
    }

    char active_ssid[33];
    memcpy(active_ssid, ap_cfg.ap.ssid, ssid_len);
    active_ssid[ssid_len] = '\0';
    publish_state(true, active_ssid, OTA_AP_URL);
    ESP_LOGI(TAG, "Wi-Fi 6 OTA hotspot active: SSID=%s URL=%s", active_ssid, OTA_AP_URL);
    return;

fail_wifi:
    esp_wifi_stop();
fail:
    ESP_LOGE(TAG, "Wi-Fi 6 OTA hotspot start failed: %s", esp_err_to_name(ret));
    publish_state(false, "", "Wi-Fi Init Error");
}

static void wifi_ota_worker_task(void *arg) {
    (void)arg;
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        for (;;) {
            bool target = false;
            bool cur_active = false;
            bool in_progress = false;
            xSemaphoreTake(s_state_mtx, portMAX_DELAY);
            target = s_desired_enabled;
            cur_active = s_active;
            in_progress = s_ota_in_progress;
            xSemaphoreGive(s_state_mtx);

            if (target == cur_active || (!target && in_progress)) {
                break;
            }
            apply_wifi_ota_state(target);
            /* Loop again only if desired state changed while apply_wifi_ota_state()
               was running; otherwise stop (even if startup failed, wait for next toggle). */
            xSemaphoreTake(s_state_mtx, portMAX_DELAY);
            bool desired_changed = (s_desired_enabled != target);
            xSemaphoreGive(s_state_mtx);
            if (!desired_changed) {
                break;
            }
        }
    }
}

esp_err_t wifi_ota_set_enabled(bool enabled) {
    ensure_state_mutex();
    if (!s_state_mtx) {
        return ESP_ERR_NO_MEM;
    }

    xSemaphoreTake(s_state_mtx, portMAX_DELAY);
    s_desired_enabled = enabled;
    if (!s_worker_task) {
        if (xTaskCreate(wifi_ota_worker_task, "wifi_ota_ctl", 6144, NULL, 4, &s_worker_task) != pdPASS) {
            s_worker_task = NULL;
            xSemaphoreGive(s_state_mtx);
            ESP_LOGE(TAG, "Failed to spawn wifi_ota_ctl task");
            return ESP_ERR_NO_MEM;
        }
    }
    TaskHandle_t worker = s_worker_task;
    xSemaphoreGive(s_state_mtx);

    xTaskNotifyGive(worker);
    return ESP_OK;
}

bool wifi_ota_is_active(void) {
    bool active = false;
    if (s_state_mtx && xSemaphoreTake(s_state_mtx, pdMS_TO_TICKS(20)) == pdTRUE) {
        active = s_active;
        xSemaphoreGive(s_state_mtx);
    }
    return active;
}

void wifi_ota_get_ssid(char *out, size_t out_size) {
    if (!out || out_size == 0) return;
    out[0] = '\0';
    if (s_state_mtx && xSemaphoreTake(s_state_mtx, pdMS_TO_TICKS(20)) == pdTRUE) {
        snprintf(out, out_size, "%s", s_ota_ssid);
        xSemaphoreGive(s_state_mtx);
    }
}

void wifi_ota_get_url(char *out, size_t out_size) {
    if (!out || out_size == 0) return;
    out[0] = '\0';
    if (s_state_mtx && xSemaphoreTake(s_state_mtx, pdMS_TO_TICKS(20)) == pdTRUE) {
        snprintf(out, out_size, "%s", s_ota_url);
        xSemaphoreGive(s_state_mtx);
    }
}
