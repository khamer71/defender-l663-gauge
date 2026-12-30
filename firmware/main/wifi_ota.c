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
#include "freertos/task.h"

static const char *TAG = "wifi_ota";

static bool s_netif_inited = false;
static bool s_active = false;
static httpd_handle_t s_httpd = NULL;
static esp_netif_t *s_netif_sta = NULL;
static esp_netif_t *s_netif_ap = NULL;
static char s_ota_url[48] = "";

static const char *kOtaHtmlPage =
    "<!doctype html><html><head><meta charset=utf-8>"
    "<title>Defender L663 Gauge OTA</title>"
    "<style>body{background:#121412;color:#e8ece6;font-family:sans-serif;max-width:520px;margin:40px auto;padding:20px}"
    "button{background:#3a7d44;color:#fff;border:0;padding:12px 24px;font-size:16px;border-radius:6px;cursor:pointer}"
    "input{margin:16px 0;display:block;color:#fff}</style></head>"
    "<body><h2>Defender L663 Gauge — Wi-Fi 6 OTA</h2>"
    "<p>Select compiled <code>defender_l663_gauge.bin</code> firmware image (parked only):</p>"
    "<input id=f type=file accept='.bin'>"
    "<button onclick='go()'>Upload & Flash</button><p id=s></p>"
    "<script>async function go(){const f=document.getElementById('f').files[0];if(!f)return;"
    "const s=document.getElementById('s');s.textContent='Flashing...';"
    "const r=await fetch('/ota',{method:'POST',body:f});"
    "s.textContent=await r.text();}</script></body></html>";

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
    const esp_partition_t *update_part = esp_ota_get_next_update_partition(NULL);
    if (!update_part) {
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "No OTA partition");
        return ESP_FAIL;
    }

    esp_ota_handle_t ota_handle = 0;
    esp_err_t err = esp_ota_begin(update_part, OTA_SIZE_UNKNOWN, &ota_handle);
    if (err != ESP_OK) {
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "esp_ota_begin failed");
        return err;
    }

    char buf[2048];
    int remaining = req->content_len;
    while (remaining > 0) {
        int to_read = remaining > (int)sizeof(buf) ? (int)sizeof(buf) : remaining;
        int n = httpd_req_recv(req, buf, to_read);
        if (n <= 0) {
            if (n == HTTPD_SOCK_ERR_TIMEOUT) continue;
            esp_ota_abort(ota_handle);
            httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Receive failed");
            return ESP_FAIL;
        }
        err = esp_ota_write(ota_handle, buf, (size_t)n);
        if (err != ESP_OK) {
            esp_ota_abort(ota_handle);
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
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "OTA image verification failed");
        return err;
    }

    httpd_resp_sendstr(req, "OTA flash complete! Rebooting Defender Gauge...");
    ESP_LOGI(TAG, "OTA update written to %s; rebooting...", update_part->label);
    xTaskCreate(reboot_task, "ota_reboot", 2048, NULL, 5, NULL);
    return ESP_OK;
}

static void on_got_ip(void *arg, esp_event_base_t base, int32_t id, void *data) {
    (void)arg;
    (void)base;
    (void)id;
    ip_event_got_ip_t *evt = (ip_event_got_ip_t *)data;
    snprintf(s_ota_url, sizeof(s_ota_url), "http://" IPSTR "/ota", IP2STR(&evt->ip_info.ip));
    ESP_LOGI(TAG, "Wi-Fi 6 OTA STA ready at %s", s_ota_url);
}

static esp_err_t start_httpd(void) {
    httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
    cfg.stack_size = 8192;
    esp_err_t err = httpd_start(&s_httpd, &cfg);
    if (err != ESP_OK) return err;

    const httpd_uri_t uri_root = { .uri = "/",    .method = HTTP_GET,  .handler = ota_get_handler };
    const httpd_uri_t uri_get  = { .uri = "/ota", .method = HTTP_GET,  .handler = ota_get_handler };
    const httpd_uri_t uri_post = { .uri = "/ota", .method = HTTP_POST, .handler = ota_post_handler };
    httpd_register_uri_handler(s_httpd, &uri_root);
    httpd_register_uri_handler(s_httpd, &uri_get);
    httpd_register_uri_handler(s_httpd, &uri_post);
    return ESP_OK;
}

esp_err_t wifi_ota_set_enabled(bool enabled) {
    if (enabled == s_active) return ESP_OK;

    if (!enabled) {
        if (s_httpd) {
            httpd_stop(s_httpd);
            s_httpd = NULL;
        }
        esp_wifi_stop();
        s_active = false;
        s_ota_url[0] = '\0';
        ESP_LOGI(TAG, "Wi-Fi 6 OTA stopped (radio OFF)");
        return ESP_OK;
    }

    if (!s_netif_inited) {
        ESP_ERROR_CHECK(esp_netif_init());
        esp_err_t ev = esp_event_loop_create_default();
        if (ev != ESP_OK && ev != ESP_ERR_INVALID_STATE) return ev;
        s_netif_sta = esp_netif_create_default_wifi_sta();
        s_netif_ap  = esp_netif_create_default_wifi_ap();
        wifi_init_config_t wcfg = WIFI_INIT_CONFIG_DEFAULT();
        ESP_ERROR_CHECK(esp_wifi_init(&wcfg));
        ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &on_got_ip, NULL));
        s_netif_inited = true;
    }

    if (strlen(DEFENDER_OTA_WIFI_SSID) > 0) {
        wifi_config_t sta_cfg = { 0 };
        snprintf((char *)sta_cfg.sta.ssid, sizeof(sta_cfg.sta.ssid), "%s", DEFENDER_OTA_WIFI_SSID);
        snprintf((char *)sta_cfg.sta.password, sizeof(sta_cfg.sta.password), "%s", DEFENDER_OTA_WIFI_PASS);
        ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
        ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &sta_cfg));
        ESP_ERROR_CHECK(esp_wifi_start());
        esp_wifi_connect();
        snprintf(s_ota_url, sizeof(s_ota_url), "Connecting %s...", DEFENDER_OTA_WIFI_SSID);
    } else {
        wifi_config_t ap_cfg = { 0 };
        snprintf((char *)ap_cfg.ap.ssid, sizeof(ap_cfg.ap.ssid), "%s", DEFENDER_OTA_AP_SSID);
        snprintf((char *)ap_cfg.ap.password, sizeof(ap_cfg.ap.password), "%s", DEFENDER_OTA_AP_PASS);
        ap_cfg.ap.ssid_len = (uint8_t)strlen(DEFENDER_OTA_AP_SSID);
        ap_cfg.ap.max_connection = 2;
        ap_cfg.ap.authmode = WIFI_AUTH_WPA2_PSK;
        ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
        ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &ap_cfg));
        ESP_ERROR_CHECK(esp_wifi_start());
        snprintf(s_ota_url, sizeof(s_ota_url), "http://192.168.4.1/ota");
    }

    esp_err_t err = start_httpd();
    if (err != ESP_OK) {
        esp_wifi_stop();
        return err;
    }

    s_active = true;
    ESP_LOGI(TAG, "Wi-Fi 6 OTA enabled (%s)", s_ota_url);
    return ESP_OK;
}

bool wifi_ota_is_active(void) {
    return s_active;
}

void wifi_ota_get_url(char *out, size_t out_size) {
    if (!out || out_size == 0) return;
    snprintf(out, out_size, "%s", s_ota_url);
}
