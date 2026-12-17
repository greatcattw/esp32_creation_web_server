#include "sdcard.h"

#include <dirent.h>
#include <inttypes.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "driver/sdspi_host.h"
#include "driver/spi_common.h"
#include "sdkconfig.h"

#define SDCARD_SPI_HOST SPI2_HOST

/* format_if_mount_failed MUST stay false: the card holds user data and a
 * failed mount must never wipe it. */
static const esp_vfs_fat_mount_config_t s_mount_config = {
    .format_if_mount_failed = false,
    .max_files = 4,
    .allocation_unit_size = 0,
};

const esp_vfs_fat_mount_config_t *sdcard_mount_config(void)
{
    return &s_mount_config;
}

esp_err_t sdcard_mount(sdmmc_card_t **out_card)
{
    if (out_card == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    *out_card = NULL;

    /* Weak internal pull-ups (~45 kOhm) only as a fallback; 10 kOhm external
     * pull-ups on MISO and CS are still recommended. */
    gpio_set_pull_mode(SDCARD_PIN_MISO, GPIO_PULLUP_ONLY);
    gpio_set_pull_mode(SDCARD_PIN_CS, GPIO_PULLUP_ONLY);

    const spi_bus_config_t bus_cfg = {
        .mosi_io_num = SDCARD_PIN_MOSI,
        .miso_io_num = SDCARD_PIN_MISO,
        .sclk_io_num = SDCARD_PIN_SCLK,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = 4000,
    };
    esp_err_t err = spi_bus_initialize(SDCARD_SPI_HOST, &bus_cfg, SPI_DMA_CH_AUTO);
    if (err != ESP_OK) {
        return err;
    }

    sdmmc_host_t host = SDSPI_HOST_DEFAULT();
    host.slot = SDCARD_SPI_HOST;
    host.max_freq_khz = CONFIG_SDCARD_SPI_FREQ_KHZ;

    sdspi_device_config_t slot = SDSPI_DEVICE_CONFIG_DEFAULT();
    slot.host_id = SDCARD_SPI_HOST;
    slot.gpio_cs = SDCARD_PIN_CS;

    err = esp_vfs_fat_sdspi_mount(SDCARD_MOUNT_POINT, &host, &slot, &s_mount_config, out_card);
    if (err != ESP_OK) {
        *out_card = NULL;
        spi_bus_free(SDCARD_SPI_HOST);
    }
    return err;
}

esp_err_t sdcard_unmount(sdmmc_card_t *card)
{
    if (card == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    esp_err_t err = esp_vfs_fat_sdcard_unmount(SDCARD_MOUNT_POINT, card);
    esp_err_t bus_err = spi_bus_free(SDCARD_SPI_HOST);
    return err != ESP_OK ? err : bus_err;
}

/* ---- directory walk ---------------------------------------------------- */

/* State shared by every recursion level: one path buffer that grows by
 * "/<name>" when descending and is truncated again on the way back. */
typedef struct {
    sdcard_line_fn out;
    void *ctx;
    sdcard_list_stats_t *stats;
    char path[SDCARD_PATH_MAX];
    char line[SDCARD_PATH_MAX + 64];
} walk_t;

static void emit(walk_t *w, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(w->line, sizeof(w->line), fmt, ap);
    va_end(ap);
    w->out(w->line, w->ctx);
}

static bool entry_is_dir(walk_t *w, const struct dirent *e)
{
    if (e->d_type == DT_DIR) {
        return true;
    }
    if (e->d_type != DT_UNKNOWN) {
        return false;
    }
    struct stat st;
    return stat(w->path, &st) == 0 && S_ISDIR(st.st_mode);
}

static void report_error(walk_t *w, const char *path, const char *reason)
{
    emit(w, "[ERR ] %s %s", path, reason);
    w->stats->errors++;
}

/* Walk the directory currently held in w->path (length `len`); its entries are
 * at `level` (children of the root are level 1). Returns false when the
 * directory itself cannot be opened. */
static bool walk_dir(walk_t *w, size_t len, int level)
{
    DIR *dir = opendir(w->path);
    if (dir == NULL) {
        report_error(w, w->path, "open failed, contents not read");
        return false;
    }

    struct dirent *e;
    while ((e = readdir(dir)) != NULL) {
        if (strcmp(e->d_name, ".") == 0 || strcmp(e->d_name, "..") == 0) {
            continue;
        }
        size_t name_len = strlen(e->d_name);
        size_t child_len = len + 1 + name_len;
        if (child_len >= sizeof(w->path)) {
            /* w->path still holds the parent directory here */
            report_error(w, w->path, "path too long");
            continue;
        }
        w->path[len] = '/';
        memcpy(&w->path[len + 1], e->d_name, name_len + 1);

        if (entry_is_dir(w, e)) {
            if (level > SDCARD_MAX_DEPTH) {
                report_error(w, w->path, "max depth reached, not descended");
            } else {
                emit(w, "[DIR ] %s", w->path);
                w->stats->dirs++;
                walk_dir(w, child_len, level + 1);
            }
        } else {
            struct stat st;
            if (stat(w->path, &st) == 0) {
                emit(w, "[FILE] %s %lld", w->path, (long long)st.st_size);
                w->stats->files++;
                w->stats->bytes += (uint64_t)st.st_size;
            } else {
                report_error(w, w->path, "stat failed");
            }
        }
        w->path[len] = '\0';
    }
    closedir(dir);
    return true;
}

esp_err_t sdcard_list_tree(const char *root, sdcard_line_fn out, void *ctx,
                           sdcard_list_stats_t *stats)
{
    if (root == NULL || out == NULL || stats == NULL) {
        return ESP_ERR_INVALID_ARG;
    }
    memset(stats, 0, sizeof(*stats));

    size_t root_len = strlen(root);
    if (root_len >= SDCARD_PATH_MAX) {
        return ESP_ERR_INVALID_ARG;
    }

    /* ~1 KB of buffers: keep them off the caller's stack. */
    walk_t *w = calloc(1, sizeof(*w));
    if (w == NULL) {
        return ESP_ERR_NO_MEM;
    }
    w->out = out;
    w->ctx = ctx;
    w->stats = stats;
    memcpy(w->path, root, root_len + 1);

    bool opened = walk_dir(w, root_len, 1);
    free(w);
    return opened ? ESP_OK : ESP_FAIL;
}

/* ---- Text file printing --------------------------------------------------- */

/* Shared static storage keeps about 1.6 KB off the caller's stack; hence not reentrant. */
static char s_text_buf[SDCARD_TEXT_MAX_BYTES + 1];
static char s_text_msg[SDCARD_PATH_MAX + 64];

static void text_err(const char *path, const char *reason, sdcard_line_fn out, void *ctx)
{
    snprintf(s_text_msg, sizeof(s_text_msg), "[ERR ] %s %s", path, reason);
    out(s_text_msg, ctx);
}

esp_err_t sdcard_print_text_file(const char *path, sdcard_line_fn out, void *ctx)
{
    if (path == NULL || out == NULL) {
        return ESP_ERR_INVALID_ARG;
    }

    FILE *f = fopen(path, "rb");
    if (f == NULL) {
        text_err(path, "open failed", out, ctx);
        return ESP_FAIL;
    }
    struct stat st;
    if (stat(path, &st) != 0) {
        fclose(f);
        text_err(path, "stat failed", out, ctx);
        return ESP_FAIL;
    }

    const uint64_t size = (uint64_t)st.st_size;
    const size_t to_read = size > SDCARD_TEXT_MAX_BYTES ? SDCARD_TEXT_MAX_BYTES : (size_t)size;
    const size_t got = to_read > 0 ? fread(s_text_buf, 1, to_read, f) : 0;
    const bool read_failed = got != to_read || ferror(f);
    fclose(f);
    if (read_failed) {
        text_err(path, "read failed", out, ctx);
        return ESP_FAIL;
    }

    snprintf(s_text_msg, sizeof(s_text_msg), "[TEXT] BEGIN %s %" PRIu64 " bytes", path, size);
    out(s_text_msg, ctx);

    /* A NUL would cut the line when it is handed on as a C string. */
    char *const end = s_text_buf + to_read;
    for (char *c = s_text_buf; c < end; c++) {
        if (*c == '\0') {
            *c = '.';
        }
    }
    *end = '\0';

    char *p = s_text_buf;
    while (p < end) {
        char *nl = memchr(p, '\n', (size_t)(end - p));
        char *line_end = nl != NULL ? nl : end;
        char *next = nl != NULL ? nl + 1 : end;
        if (line_end > p && line_end[-1] == '\r') {
            line_end--;
        }
        *line_end = '\0';
        out(p, ctx);
        p = next;
    }

    if (size > SDCARD_TEXT_MAX_BYTES) {
        snprintf(s_text_msg, sizeof(s_text_msg), "[TEXT] TRUNCATED showing %d of %" PRIu64 " bytes",
                 SDCARD_TEXT_MAX_BYTES, size);
        out(s_text_msg, ctx);
    }
    out("[TEXT] END", ctx);
    return ESP_OK;
}

void sdcard_format_summary(const sdcard_list_stats_t *stats, char *buf, size_t len)
{
    if (buf == NULL || len == 0) {
        return;
    }
    if (stats == NULL) {
        buf[0] = '\0';
        return;
    }
    snprintf(buf, len, "SUMMARY files=%" PRIu32 " dirs=%" PRIu32 " bytes=%" PRIu64,
             stats->files, stats->dirs, stats->bytes);
}
