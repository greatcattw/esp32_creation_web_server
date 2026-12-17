idf_component_register(SRCS "main.c"
                    INCLUDE_DIRS "."
                    REQUIRES sdcard wifi_ap esp_http_server nvs_flash)
