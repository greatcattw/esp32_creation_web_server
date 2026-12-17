## Why

ESP32-S3 需要在沒有外部網路的環境下，讓手機或電腦直接連上裝置並用瀏覽器看到網頁。網頁內容（HTML 與圖片）放在 SD 卡上，換內容只需要換卡片檔案，不必重新燒錄韌體。

這個 change 記錄目前專案**已實作並在實機驗證過**的功能，補上規格，之後修改時才有依據可比對。

## What Changes

- 開機後以 SoftAP（裝置自己當無線基地台）開啟熱點：名稱 `gcat32s3`、不設密碼、頻道 1、同一時間只允許 1 個裝置連線，位址為 ESP-IDF 預設的 `192.168.4.1`。
- 啟動 HTTP 伺服器（port 80），依網址從 SD 卡讀檔回傳：`/` 對應 `index.html`，`/1.jpg` 對應 `1.jpg`，依副檔名回傳正確的內容類型（例如 `.jpg` 為 `image/jpeg`）。檔案不存在時回 404。
- 以 SPI 介面讀取 FAT 格式的 SD 卡，腳位為 CS=GPIO10、MOSI=GPIO11、SCLK=GPIO12、MISO=GPIO13；掛載失敗時不得格式化卡片。
- 程式拆成兩個元件：`components/sdcard`（SD 卡掛載，沿用先前驗證過的 `ref/example_spi_sdcard_read_file`）與 `components/wifi_ap`（熱點啟動）。
- 熱點名稱、頻道、連線上限、HTTP port 寫成 `main/main.c` 開頭的常數。

## Non-Goals (optional)

- 不設 WiFi 密碼、不做 HTTPS、不做使用者驗證（使用者明確要求開放熱點）。
- 不支援上傳、寫入或刪除 SD 卡檔案，伺服器只回應 GET。
- 不支援同時多個裝置連線（連線上限固定為 1）。
- 不提供目錄列表，也不處理 `index.html` 以外的預設頁面。
- 不在這個 change 中修改 `ref/` 內的參考範例。

## Capabilities

### New Capabilities

- `wifi-softap`: 開機後以開放式 SoftAP 提供熱點，包含名稱、頻道、連線上限與預設位址。
- `sdcard-storage`: 以 SPI 介面掛載 FAT 格式 SD 卡，包含腳位、掛載失敗時的行為與不格式化卡片的保護。
- `sdcard-http-server`: HTTP 伺服器（port 80）從 SD 卡提供靜態檔，包含 `/` 對應 `index.html`、內容類型判斷、分段傳送、404 與路徑安全限制。

### Modified Capabilities

（無，專案目前沒有任何既有規格。）

## Impact

- 程式碼：`main/main.c`、`main/CMakeLists.txt`、`components/sdcard/`、`components/wifi_ap/`。
- 相依的 ESP-IDF 元件：`esp_wifi`、`esp_netif`、`esp_event`、`esp_http_server`、`nvs_flash`、`fatfs`、`sdmmc`、`esp_driver_sdspi`、`esp_driver_spi`、`esp_driver_gpio`。
- 硬體：ESP32-S3（USB-JTAG 連接）、SPI 介面 SD 卡（FAT）。
- 使用者需在 SD 卡根目錄放 `index.html` 與其引用的檔案（例如約 5 KB 的 `1.jpg`，此大小為使用者提供，非量測值）。
