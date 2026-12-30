#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Reversible Wi-Fi 6 OTA update server (always starts OFF at boot for driving safety).
   When enabled from Diagnostics:
   - Connects STA to DEFENDER_OTA_WIFI_SSID (from secrets.h) if configured, OR
   - Starts a local WPA2 SoftAP ("Defender-L663-OTA") at http://192.168.4.1/ota.
   When disabled, cleanly stops HTTP server and Wi-Fi radio. */
esp_err_t wifi_ota_set_enabled(bool enabled);

bool wifi_ota_is_active(void);

/* Copies current OTA URL (e.g. "http://192.168.1.42/ota" or "http://192.168.4.1/ota") into out. */
void wifi_ota_get_url(char *out, size_t out_size);

#ifdef __cplusplus
}
#endif
