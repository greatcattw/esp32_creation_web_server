#include "wifi_ap.h"

#include <string.h>

#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_wifi.h"

static const char *TAG = "wifi_ap";

static void wifi_event_handler(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (id == WIFI_EVENT_AP_STACONNECTED) {
        const wifi_event_ap_staconnected_t *e = data;
        ESP_LOGI(TAG, "station connected, aid=%d", e->aid);
    } else if (id == WIFI_EVENT_AP_STADISCONNECTED) {
        const wifi_event_ap_stadisconnected_t *e = data;
        ESP_LOGI(TAG, "station disconnected, aid=%d", e->aid);
    }
}

esp_err_t wifi_ap_start(const wifi_ap_settings_t *settings)
{
    if (settings == NULL || settings->ssid == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    size_t ssid_len = strlen(settings->ssid);
    if (ssid_len == 0 || ssid_len > sizeof(((wifi_config_t *)0)->ap.ssid)) {
        return ESP_ERR_INVALID_ARG;
    }

    esp_err_t err = esp_netif_init();
    if (err != ESP_OK) return err;
    err = esp_event_loop_create_default();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) return err;  /* already created is fine */
    esp_netif_t *netif = esp_netif_create_default_wifi_ap();
    if (netif == NULL) return ESP_FAIL;

    /* Address 192.168.<n>.1/24, gateway = itself. The DHCP server must be stopped while the
     * address changes and restarted before the WiFi driver starts, so clients get leases
     * from the new network. */
    esp_netif_ip_info_t ip_info = { 0 };
    esp_netif_set_ip4_addr(&ip_info.ip, 192, 168, settings->ip_third_octet, 1);
    esp_netif_set_ip4_addr(&ip_info.gw, 192, 168, settings->ip_third_octet, 1);
    esp_netif_set_ip4_addr(&ip_info.netmask, 255, 255, 255, 0);
    err = esp_netif_dhcps_stop(netif);
    if (err != ESP_OK && err != ESP_ERR_ESP_NETIF_DHCP_ALREADY_STOPPED) return err;
    err = esp_netif_set_ip_info(netif, &ip_info);
    if (err != ESP_OK) return err;
    err = esp_netif_dhcps_start(netif);
    if (err != ESP_OK) return err;

    wifi_init_config_t init_cfg = WIFI_INIT_CONFIG_DEFAULT();
    err = esp_wifi_init(&init_cfg);
    if (err != ESP_OK) return err;
    err = esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, wifi_event_handler, NULL);
    if (err != ESP_OK) return err;

    wifi_config_t cfg = { 0 };
    memcpy(cfg.ap.ssid, settings->ssid, ssid_len);
    cfg.ap.ssid_len = (uint8_t)ssid_len;
    cfg.ap.channel = settings->channel;
    cfg.ap.max_connection = settings->max_connections;
    cfg.ap.authmode = WIFI_AUTH_OPEN;

    err = esp_wifi_set_mode(WIFI_MODE_AP);
    if (err != ESP_OK) return err;
    err = esp_wifi_set_config(WIFI_IF_AP, &cfg);
    if (err != ESP_OK) return err;
    err = esp_wifi_start();
    if (err != ESP_OK) return err;

    ESP_LOGI(TAG, "SoftAP \"%s\" started, channel %d, max %d client(s), address 192.168.%u.1",
             settings->ssid, settings->channel, settings->max_connections,
             (unsigned)settings->ip_third_octet);
    return ESP_OK;
}
