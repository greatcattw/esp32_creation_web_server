#include <inttypes.h>
#include <stdio.h>

#include "esp_err.h"
#include "sdcard.h"

#define INDEX_HTML_PATH SDCARD_MOUNT_POINT "/index.html"

static void print_line(const char *line, void *ctx)
{
    (void)ctx;
    printf("%s\n", line);
}

void app_main(void)
{
    sdmmc_card_t *card = NULL;
    esp_err_t err = sdcard_mount(&card);
    if (err != ESP_OK) {
        printf("SD card mount failed: %s\n", esp_err_to_name(err));
        return;
    }
    printf("SD card mounted: %s\n", card->cid.name);

    sdcard_print_text_file(INDEX_HTML_PATH, print_line, NULL);

    err = sdcard_unmount(card);
    printf(err == ESP_OK ? "SD card unmounted\n" : "SD card unmount failed: %s\n", esp_err_to_name(err));
}
