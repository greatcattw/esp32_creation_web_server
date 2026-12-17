#pragma once

#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"
#include "driver/gpio.h"
#include "esp_vfs_fat.h"
#include "sd_protocol_types.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Mount point of the SD card in the VFS. */
#define SDCARD_MOUNT_POINT "/sdcard"

/** SPI wiring of the SD card (SPI2_HOST). */
#define SDCARD_PIN_CS   GPIO_NUM_10
#define SDCARD_PIN_MOSI GPIO_NUM_11
#define SDCARD_PIN_SCLK GPIO_NUM_12
#define SDCARD_PIN_MISO GPIO_NUM_13

/** Size of the path buffer used while walking the tree (bytes, incl. NUL). */
#define SDCARD_PATH_MAX 512

/** Deepest directory level that is still descended into (root children are level 1). */
#define SDCARD_MAX_DEPTH 16

/**
 * Initialise SPI2, enable pull-ups on MISO/CS and mount the card at SDCARD_MOUNT_POINT.
 * Never formats the card. On failure the SPI bus is released.
 */
esp_err_t sdcard_mount(sdmmc_card_t **out_card);

/** Unmount the card and free the SPI bus. */
esp_err_t sdcard_unmount(sdmmc_card_t *card);

/** Read-only view of the FAT mount configuration used by sdcard_mount(). */
const esp_vfs_fat_mount_config_t *sdcard_mount_config(void);

/** Receives one output line (without trailing newline). */
typedef void (*sdcard_line_fn)(const char *line, void *ctx);

typedef struct {
    uint32_t files;
    uint32_t dirs;
    uint64_t bytes;
    uint32_t errors;
} sdcard_list_stats_t;

/**
 * Walk `root` depth-first and emit "[FILE] <path> <size>", "[DIR ] <path>" and
 * "[ERR ] <path> <reason>" lines through `out`. `stats` is reset and filled.
 *
 * @return ESP_OK when the walk ran (even with [ERR ] lines),
 *         ESP_FAIL when `root` itself cannot be opened,
 *         ESP_ERR_INVALID_ARG for NULL arguments.
 */
esp_err_t sdcard_list_tree(const char *root, sdcard_line_fn out, void *ctx,
                           sdcard_list_stats_t *stats);

/** Most bytes of a text file that sdcard_print_text_file() prints. */
#define SDCARD_TEXT_MAX_BYTES 1024

/**
 * Read `path` (read-only) and emit its text through `out`:
 *   "[TEXT] BEGIN <path> <size> bytes", one line per text line, an optional
 *   "[TEXT] TRUNCATED showing 1024 of <size> bytes" and "[TEXT] END".
 * At most SDCARD_TEXT_MAX_BYTES bytes are shown. Lines split at '\n', a trailing '\r'
 * is dropped, NUL bytes are shown as '.'. The file is read completely before the first
 * line is emitted, so a failure never leaves half a listing.
 * Not reentrant: it uses one shared static buffer.
 *
 * @return ESP_OK when the text was emitted,
 *         ESP_FAIL after emitting one "[ERR ] <path> <reason>" line (reason is
 *         "open failed", "stat failed" or "read failed"),
 *         ESP_ERR_INVALID_ARG for NULL arguments (nothing emitted).
 */
esp_err_t sdcard_print_text_file(const char *path, sdcard_line_fn out, void *ctx);

/** Format "SUMMARY files=<n> dirs=<n> bytes=<n>" into `buf`. */
void sdcard_format_summary(const sdcard_list_stats_t *stats, char *buf, size_t len);

#ifdef __cplusplus
}
#endif
