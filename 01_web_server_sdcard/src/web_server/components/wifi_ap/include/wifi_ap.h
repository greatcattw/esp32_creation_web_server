#pragma once

#include <stdint.h>
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/** SoftAP settings. The AP is open (no password). */
typedef struct {
    const char *ssid;          /**< network name, max 32 chars */
    uint8_t channel;           /**< WiFi channel */
    uint8_t max_connections;   /**< simultaneous clients allowed */
    uint8_t ip_third_octet;    /**< AP address is 192.168.<ip_third_octet>.1 (0..255); always set it
                                    explicitly, 4 gives the ESP-IDF default 192.168.4.1 */
} wifi_ap_settings_t;

/**
 * Start a SoftAP at 192.168.<ip_third_octet>.1 (netmask 255.255.255.0, gateway = AP address)
 * with a DHCP server on that network.
 * Initialises esp_netif and the default event loop, and the WiFi driver.
 * NVS must already be initialised by the caller (required by the WiFi driver).
 * Call once.
 *
 * @return ESP_OK, ESP_ERR_INVALID_ARG for a NULL/empty/too long ssid,
 *         or the error of the failing esp-idf call.
 */
esp_err_t wifi_ap_start(const wifi_ap_settings_t *settings);

#ifdef __cplusplus
}
#endif
