#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/stat.h>

#include "esp_err.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "nvs_flash.h"

#include "sdcard.h"
#include "wifi_ap.h"

/* ---- settings ------------------------------------------------------------- */
/* Fallback values: used whenever /sdcard/settings.txt is missing or a line is invalid. */
#define DEFAULT_AP_SSID     "gcat32s3"
#define DEFAULT_AP_CHANNEL  1
#define DEFAULT_AP_IP_THIRD_OCTET 4   /* 192.168.4.1 */
#define AP_MAX_CONNECTIONS  1       /* only one client at a time */
#define HTTP_SERVER_PORT    80
#define INDEX_FILE_NAME     "/index.html"   /* served for "/" */
#define SEND_CHUNK_SIZE     1024
#define REQ_PATH_MAX        128             /* longest accepted URI path */

#define SETTINGS_FILE_PATH  SDCARD_MOUNT_POINT "/settings.txt"
#define SETTINGS_LINE_MAX   64      /* line buffer: longest SSID (32) + "\r\n" fits with room */
#define AP_SSID_MAX_LEN     32      /* WiFi limit, bytes */
#define AP_CHANNEL_MIN      1
#define AP_CHANNEL_MAX      13
#define AP_IP_OCTET_MAX     255

static const char *TAG = "gcat";

/* ---- settings.txt (line 1 = SSID, line 2 = channel, line 3 = IP third number) --- */

/* Remove trailing '\r', '\n' and spaces in place. */
static void trim_trailing(char *s)
{
    size_t len = strlen(s);
    while (len > 0 && (s[len - 1] == '\r' || s[len - 1] == '\n' || s[len - 1] == ' ')) {
        s[--len] = '\0';
    }
}

/* Check line 1. Trims `line` in place (and drops a UTF-8 BOM).
 * Returns NULL when it is a usable SSID (1..32 bytes), else the reason. */
static const char *settings_parse_ssid(char *line)
{
    if ((unsigned char)line[0] == 0xEF && (unsigned char)line[1] == 0xBB &&
        (unsigned char)line[2] == 0xBF) {
        memmove(line, line + 3, strlen(line + 3) + 1);
    }
    trim_trailing(line);
    size_t len = strlen(line);
    if (len == 0) {
        return "empty";
    }
    if (len > AP_SSID_MAX_LEN) {
        return "too long";
    }
    return NULL;
}

/* Check line 2. Trims `line` in place.
 * Returns NULL and sets *out when it is decimal digits only and 1..13, else the reason. */
static const char *settings_parse_channel(char *line, uint8_t *out)
{
    trim_trailing(line);
    if (line[0] == '\0') {
        return "empty";
    }
    for (const char *p = line; *p != '\0'; p++) {
        if (*p < '0' || *p > '9') {
            return "not a number";
        }
    }
    unsigned value = 0;
    for (const char *p = line; *p != '\0'; p++) {
        value = value * 10 + (unsigned)(*p - '0');
        if (value > (unsigned)AP_CHANNEL_MAX) {
            return "out of range";      /* stops early: no overflow on long digit strings */
        }
    }
    if (value < (unsigned)AP_CHANNEL_MIN) {
        return "out of range";
    }
    *out = (uint8_t)value;
    return NULL;
}

/* Check line 3. Trims `line` in place.
 * Returns NULL and sets *out when it is decimal digits only and 0..255, else the reason. */
static const char *settings_parse_ip_octet(char *line, uint8_t *out)
{
    trim_trailing(line);
    if (line[0] == '\0') {
        return "empty";
    }
    for (const char *p = line; *p != '\0'; p++) {
        if (*p < '0' || *p > '9') {
            return "not a number";
        }
    }
    unsigned value = 0;
    for (const char *p = line; *p != '\0'; p++) {
        value = value * 10 + (unsigned)(*p - '0');
        if (value > (unsigned)AP_IP_OCTET_MAX) {
            return "out of range";      /* stops early: no overflow on long digit strings */
        }
    }
    *out = (uint8_t)value;
    return NULL;
}

typedef enum { LINE_OK, LINE_MISSING, LINE_TOO_LONG } line_status_t;

/* Read one line into buf. A line that does not fit is reported as LINE_TOO_LONG and
 * the rest of it is skipped, so the next call starts at the following line. */
static line_status_t read_line(FILE *f, char *buf, size_t cap)
{
    if (fgets(buf, (int)cap, f) == NULL) {
        buf[0] = '\0';
        return LINE_MISSING;
    }
    size_t len = strlen(buf);
    if ((len > 0 && buf[len - 1] == '\n') || feof(f)) {
        return LINE_OK;
    }
    int c;
    while ((c = fgetc(f)) != EOF && c != '\n') {
    }
    return LINE_TOO_LONG;
}

/* Fill ssid_out (capacity >= AP_SSID_MAX_LEN + 1), channel_out and ip_octet_out from
 * settings.txt. Every field starts at its default and is only replaced by a valid value, so
 * the result is always usable; each fallback is logged with its reason. */
static void load_ap_settings(char *ssid_out, size_t ssid_cap, uint8_t *channel_out,
                             uint8_t *ip_octet_out)
{
    snprintf(ssid_out, ssid_cap, "%s", DEFAULT_AP_SSID);
    *channel_out = DEFAULT_AP_CHANNEL;
    *ip_octet_out = DEFAULT_AP_IP_THIRD_OCTET;

    FILE *f = fopen(SETTINGS_FILE_PATH, "rb");
    if (f == NULL) {
        ESP_LOGW(TAG, "settings: ssid falls back to \"%s\" (file missing)", ssid_out);
        ESP_LOGW(TAG, "settings: channel falls back to %u (file missing)", (unsigned)*channel_out);
        ESP_LOGW(TAG, "settings: ip falls back to 192.168.%u.1 (file missing)",
                 (unsigned)*ip_octet_out);
        return;
    }

    char line[SETTINGS_LINE_MAX];

    const char *why;
    line_status_t st = read_line(f, line, sizeof(line));
    if (st == LINE_MISSING) {
        why = "line missing";
    } else if (st == LINE_TOO_LONG) {
        why = "too long";
    } else {
        why = settings_parse_ssid(line);
    }
    if (why == NULL) {
        snprintf(ssid_out, ssid_cap, "%s", line);
    } else {
        ESP_LOGW(TAG, "settings: ssid falls back to \"%s\" (%s)", ssid_out, why);
    }

    uint8_t channel = DEFAULT_AP_CHANNEL;
    st = read_line(f, line, sizeof(line));
    if (st == LINE_MISSING) {
        why = "line missing";
    } else if (st == LINE_TOO_LONG) {
        why = "too long";
    } else {
        why = settings_parse_channel(line, &channel);
    }
    if (why == NULL) {
        *channel_out = channel;
    } else {
        ESP_LOGW(TAG, "settings: channel falls back to %u (%s)", (unsigned)*channel_out, why);
    }

    uint8_t octet = DEFAULT_AP_IP_THIRD_OCTET;
    st = read_line(f, line, sizeof(line));
    if (st == LINE_MISSING) {
        why = "line missing";
    } else if (st == LINE_TOO_LONG) {
        why = "too long";
    } else {
        why = settings_parse_ip_octet(line, &octet);
    }
    if (why == NULL) {
        *ip_octet_out = octet;
    } else {
        ESP_LOGW(TAG, "settings: ip falls back to 192.168.%u.1 (%s)",
                 (unsigned)*ip_octet_out, why);
    }
    fclose(f);

    ESP_LOGI(TAG, "settings: ssid=\"%s\" channel=%u ip=192.168.%u.1",
             ssid_out, (unsigned)*channel_out, (unsigned)*ip_octet_out);
}

/* ---- HTTP ----------------------------------------------------------------- */

static const struct {
    const char *ext;
    const char *type;
} s_mime[] = {
    { ".html", "text/html" },
    { ".htm",  "text/html" },
    { ".css",  "text/css" },
    { ".js",   "application/javascript" },
    { ".txt",  "text/plain" },
    { ".jpg",  "image/jpeg" },
    { ".jpeg", "image/jpeg" },
    { ".png",  "image/png" },
    { ".gif",  "image/gif" },
    { ".ico",  "image/x-icon" },
};

static const char *mime_for(const char *path)
{
    const char *dot = strrchr(path, '.');
    if (dot != NULL) {
        for (size_t i = 0; i < sizeof(s_mime) / sizeof(s_mime[0]); i++) {
            if (strcasecmp(dot, s_mime[i].ext) == 0) {
                return s_mime[i].type;
            }
        }
    }
    return "application/octet-stream";
}

static esp_err_t send_not_found(httpd_req_t *req, const char *what)
{
    ESP_LOGW(TAG, "404: %s", what);
    httpd_resp_set_status(req, "404 Not Found");
    httpd_resp_set_type(req, "text/plain");
    return httpd_resp_sendstr(req, "Not found");
}

/* GET /<file> : stream /sdcard/<file> to the browser ("/" -> index.html). */
static esp_err_t file_get_handler(httpd_req_t *req)
{
    /* URI without query string; reject anything that could leave the card root. */
    char uri[REQ_PATH_MAX];
    const char *q = strchr(req->uri, '?');
    size_t len = q != NULL ? (size_t)(q - req->uri) : strlen(req->uri);
    if (len == 0 || len >= sizeof(uri)) {
        return send_not_found(req, "bad uri length");
    }
    memcpy(uri, req->uri, len);
    uri[len] = '\0';
    if (strstr(uri, "..") != NULL || uri[0] != '/') {
        return send_not_found(req, uri);
    }
    if (strcmp(uri, "/") == 0) {
        strcpy(uri, INDEX_FILE_NAME);
    }

    char path[sizeof(SDCARD_MOUNT_POINT) + REQ_PATH_MAX];
    snprintf(path, sizeof(path), "%s%s", SDCARD_MOUNT_POINT, uri);

    FILE *f = fopen(path, "rb");
    if (f == NULL) {
        return send_not_found(req, path);
    }

    char *buf = malloc(SEND_CHUNK_SIZE);
    if (buf == NULL) {
        fclose(f);
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "out of memory");
    }

    httpd_resp_set_type(req, mime_for(path));
    esp_err_t err = ESP_OK;
    size_t n;
    while ((n = fread(buf, 1, SEND_CHUNK_SIZE, f)) > 0) {
        err = httpd_resp_send_chunk(req, buf, (ssize_t)n);
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "send aborted: %s", esp_err_to_name(err));
            break;
        }
    }
    if (err == ESP_OK) {
        err = httpd_resp_send_chunk(req, NULL, 0);   /* end of response */
    }
    free(buf);
    fclose(f);
    return err;
}

static void start_webserver(void)
{
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.server_port = HTTP_SERVER_PORT;
    config.uri_match_fn = httpd_uri_match_wildcard;   /* wildcard: one handler for every path */

    httpd_handle_t server = NULL;
    ESP_ERROR_CHECK(httpd_start(&server, &config));

    static const httpd_uri_t file_uri = {
        .uri = "/*",
        .method = HTTP_GET,
        .handler = file_get_handler,
    };
    ESP_ERROR_CHECK(httpd_register_uri_handler(server, &file_uri));
    ESP_LOGI(TAG, "HTTP server started on port %d", HTTP_SERVER_PORT);
}

/* ---- entry ---------------------------------------------------------------- */

void app_main(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);

    /* The card stays mounted for the lifetime of the HTTP server. */
    sdmmc_card_t *card = NULL;
    char ssid[AP_SSID_MAX_LEN + 1] = DEFAULT_AP_SSID;
    uint8_t channel = DEFAULT_AP_CHANNEL;
    uint8_t ip_octet = DEFAULT_AP_IP_THIRD_OCTET;
    err = sdcard_mount(&card);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "SD card mount failed: %s (pages will return 404)", esp_err_to_name(err));
        ESP_LOGW(TAG, "settings: using defaults ssid=\"%s\" channel=%u ip=192.168.%u.1 "
                 "(SD card not mounted)", ssid, (unsigned)channel, (unsigned)ip_octet);
    } else {
        ESP_LOGI(TAG, "SD card mounted: %s", card->cid.name);
        load_ap_settings(ssid, sizeof(ssid), &channel, &ip_octet);
    }

    const wifi_ap_settings_t ap = {
        .ssid = ssid,
        .channel = channel,
        .max_connections = AP_MAX_CONNECTIONS,
        .ip_third_octet = ip_octet,
    };
    ESP_ERROR_CHECK(wifi_ap_start(&ap));
    start_webserver();
}
