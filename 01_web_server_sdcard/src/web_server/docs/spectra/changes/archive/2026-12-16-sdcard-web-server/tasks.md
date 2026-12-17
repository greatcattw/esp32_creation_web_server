## 1. SD 卡元件（components/sdcard）

- [x] 1.1 沿用 `ref/example_spi_sdcard_read_file` 的元件，滿足 SPI wiring and mount point：SPI2_HOST、CS=GPIO10、MOSI=GPIO11、SCLK=GPIO12、MISO=GPIO13，掛載到 `/sdcard`；驗證：`idf.py build` 成功，開機 log 出現 `SD card mounted` 與卡片名稱（已於實機 log 確認）。
- [x] 1.2 Mount failure never formats the card：掛載失敗時不格式化、釋放 SPI bus、回傳錯誤碼；驗證：agent 內容審查 `sdcard_mount` 的 `format_if_mount_failed = false` 與失敗時的 `spi_bus_free` 路徑。
- [x] 1.3 Configurable SPI clock：Kconfig 選項 `SDCARD_SPI_FREQ_KHZ`，預設 20000、範圍 400 到 20000；驗證：`idf.py build` 成功，agent 內容審查 Kconfig 的預設值與範圍。

## 2. WiFi 熱點元件（components/wifi_ap）

- [x] 2.1 元件切分：`sdcard` 與 `wifi_ap`：`wifi_ap_start(const wifi_ap_settings_t *)` 提供 Open SoftAP hotspot at boot（開放驗證、指定 SSID、頻道、連線上限）以及 Default AP address and DHCP（預設位址 `192.168.4.1`）；驗證：開機 log 出現 `SoftAP "gcat32s3" started, channel 1, max 1 client(s)` 與 `DHCP server started ... 192.168.4.1`（已於實機 log 確認）。
- [x] 2.2 Invalid settings are rejected：NULL 設定、NULL 或空字串 SSID、超過 32 字元的 SSID 回傳 `ESP_ERR_INVALID_ARG` 且不啟動熱點；驗證：agent 內容審查 `wifi_ap_start` 開頭的參數檢查。
- [x] 2.3 Client connection logging：裝置連線與離線時，序列埠 log 各出現一行含 association id 的訊息；驗證：agent 內容審查 `wifi_event_handler`。

## 3. HTTP 伺服器與主程式（main/main.c）

- [x] 3.1 HTTP server on port 80：`main/main.c` 常數 `AP_SSID`、`AP_CHANNEL`、`AP_MAX_CONNECTIONS`、`HTTP_SERVER_PORT` 設定熱點與伺服器，開機後啟動 port 80；驗證：開機 log 出現 `HTTP server started on port 80`（已於實機 log 確認）。
- [x] 3.2 「萬用網址處理：一個處理函式服務所有路徑」：以 `httpd_uri_match_wildcard` 註冊單一處理函式，實現 Root maps to index.html 與 Files are served by request path（含忽略 `?` 之後的查詢字串）；驗證：`idf.py build` 成功，agent 內容審查路徑對應邏輯。
- [x] 3.3 「內容類型：依副檔名查表」：Content type by file extension，`.jpg` 回 `image/jpeg`、`.html` 回 `text/html`，未知類型回 `application/octet-stream`；驗證：agent 內容審查對照表與規格中的 Example 表格一致。
- [x] 3.4 「分段讀取傳送：每次 1024 bytes」：Chunked file transfer，以 malloc 配置的 1024 bytes 緩衝區分段送出；Out-of-memory returns 500 在配置失敗時回 500 並關閉檔案；驗證：agent 內容審查迴圈與錯誤路徑。
- [x] 3.5 「路徑安全：拒絕上層目錄與過長路徑」：Missing or unsafe paths return 404，涵蓋檔案不存在、含 `..`、不以 `/` 開頭、空路徑、128 字元以上；驗證：agent 內容審查檢查順序，且每個條件都在 `fopen` 之前。
- [x] 3.6 「SD 卡掛載失敗仍繼續開機」：Mount failure does not stop the system，掛載失敗只記錄錯誤，熱點與伺服器照常啟動；驗證：agent 內容審查 `app_main` 的流程。
- [x] 3.7 `idf.py build` 以 esp32s3 為目標編譯整個專案；驗證：編譯成功，韌體大小低於 app 分區（目前剩餘約 11%）。

## 4. 實機驗收（使用者）

- [x] 4.1 燒錄含 `1.jpg` 支援的最新韌體到 COM9；驗證：`idf.py -p COM9 flash` 顯示 `Hash of data verified`，開機 log 出現 SD 卡、熱點、HTTP 伺服器三行成功訊息。燒錄時 COM9 被 `idf_monitor` 佔用，需先關閉 Monitor。
- [x] 4.2 [after: 4.1] 在 SD 卡根目錄放 `index.html` 與約 5 KB 的 `1.jpg`，用手機或電腦連上 `gcat32s3`，開啟 `http://192.168.4.1/`；驗證：畫面顯示 Hello world 文字與圖片。
- [x] 4.3 [after: 4.1] 開啟 `http://192.168.4.1/missing.html`；驗證：瀏覽器顯示 Not found（404）。
