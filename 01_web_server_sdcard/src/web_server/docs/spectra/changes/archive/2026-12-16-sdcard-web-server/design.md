## Context

專案是 ESP-IDF v6.1.1 的 ESP32-S3 韌體（透過 USB-JTAG 燒錄，序列埠 COM9）。目標是開機後自己當 WiFi 基地台，並把 SD 卡上的網頁檔案用 HTTP 提供給瀏覽器。

這份設計記錄**已完成並在實機驗證過的實作**（瀏覽器可正常顯示 `index.html` 與 `1.jpg`），不是新的開發計畫。SD 卡驅動沿用先前驗證過的 `ref/example_spi_sdcard_read_file`。

## Goals / Non-Goals

**Goals:**

- 開機後無需任何操作就提供熱點與網頁。
- 換網頁內容只需要換 SD 卡上的檔案，不需重新燒錄。
- 熱點與伺服器設定集中在 `main/main.c` 開頭的常數。
- SD 卡與 WiFi 各自是獨立元件，之後可重用。

**Non-Goals:**

- 不設 WiFi 密碼、不做 HTTPS 或使用者驗證。
- 不支援上傳、寫入、刪除檔案，也不提供目錄列表。
- 不支援多個裝置同時連線。
- 不修改 `ref/` 內的參考範例。

## Decisions

### 萬用網址處理：一個處理函式服務所有路徑

用 `httpd_uri_match_wildcard` 註冊單一 `/*` 處理函式，依網址對應 `/sdcard/<路徑>`，`/` 轉為 `/index.html`。

替代方案：每個檔案各註冊一個路由。缺點是 SD 卡上多一個檔案（例如 `1.jpg`）就要改程式並重新燒錄，違背「換內容不需重燒」的目標，所以不採用。

### 分段讀取傳送：每次 1024 bytes

用 `httpd_resp_send_chunk` 搭配 1024 bytes 緩衝區（以 malloc 配置，不放在 stack）。替代方案是一次讀完整個檔案再送出，但檔案大小不固定，會有記憶體不足的風險。

### 路徑安全：拒絕上層目錄與過長路徑

網址含 `..`、不以 `/` 開頭、為空或長度達 128 字元時一律回 404，避免讀到 `/sdcard` 以外的檔案。因為不支援目錄列表，也不需要處理子目錄的預設頁面。

### 內容類型：依副檔名查表

以副檔名（不分大小寫）查表回傳內容類型，未知類型回 `application/octet-stream`。瀏覽器需要正確的 `image/jpeg` 才會顯示圖片。

### 元件切分：`sdcard` 與 `wifi_ap`

`components/sdcard` 直接複製已驗證的範例；`components/wifi_ap` 只對外提供 `wifi_ap_start(const wifi_ap_settings_t *)`。型別命名為 `wifi_ap_settings_t`，是為了避免和 ESP-IDF 內建的 `wifi_ap_config_t` 衝突。NVS 初始化留在 `main.c`，因為 WiFi 驅動需要它，其他功能之後也可能用到。

### SD 卡掛載失敗仍繼續開機

掛載失敗只記錄錯誤，熱點與伺服器照常啟動，要求檔案時回 404。這樣即使沒插卡也能從網路連上裝置確認狀態，並且不會讓裝置反覆重開機。

## Implementation Contract

**Behavior:**

- 開機後出現開放熱點 `gcat32s3`（頻道 1、最多 1 個連線），位址 `192.168.4.1`。
- `GET /` 回傳 `/sdcard/index.html`；`GET /1.jpg` 回傳 `/sdcard/1.jpg`，內容類型為 `image/jpeg`。
- 檔案不存在或路徑不安全時回 404；緩衝區配置失敗回 500。

**Interface:**

- `esp_err_t wifi_ap_start(const wifi_ap_settings_t *settings)`，設定包含 `ssid`、`channel`、`max_connections`。
- `esp_err_t sdcard_mount(sdmmc_card_t **out_card)`，掛載點 `/sdcard`，不格式化卡片。
- `main/main.c` 常數：`AP_SSID`、`AP_CHANNEL`、`AP_MAX_CONNECTIONS`、`HTTP_SERVER_PORT`。

**Failure modes:**

- `wifi_ap_start` 對 NULL、空字串或超過 32 字元的 SSID 回傳 `ESP_ERR_INVALID_ARG`。
- SD 卡掛載失敗：記錄錯誤、釋放 SPI bus、系統繼續啟動。

**Acceptance criteria:**

- `idf.py build` 成功，無錯誤。
- 開機序列埠 log 依序出現：SD 卡掛載成功與卡片名稱、`SoftAP "gcat32s3" started, channel 1, max 1 client(s)`、`HTTP server started on port 80`。
- 手機或電腦連上 `gcat32s3` 後，瀏覽器開啟 `http://192.168.4.1/` 顯示 Hello world 文字與圖片（需人工確認）。
- 開啟 `http://192.168.4.1/missing.html` 得到 404。

**Scope boundaries:**

- 範圍內：`main/`、`components/sdcard/`、`components/wifi_ap/`。
- 範圍外：`ref/` 目錄、上傳或寫入功能、HTTPS、WiFi 密碼。

## Risks / Trade-offs

- [開放熱點沒有密碼，附近任何人都能連上並讀取 SD 卡上的網頁檔案] → 這是需求指定的行為；SD 卡不得存放敏感資料。若日後需要保護，另開 change 加入密碼。
- [連線上限 1，瀏覽器為載入圖片可能同時開多個 TCP 連線] → 上限針對 WiFi 裝置數，不是 TCP 連線數；`index.html` 加 `1.jpg` 已在實機驗證可正常顯示。
- [`sdcard_print_text_file` 使用共用的 static 緩衝區，不可重入] → 目前 HTTP 路徑不呼叫它，若日後呼叫需自行序列化。
- [SPI 時脈預設 20 MHz，接線過長或缺少上拉電阻時可能讀取錯誤] → 可用 Kconfig `SDCARD_SPI_FREQ_KHZ` 降低時脈。
- [`index.html` 內引用的檔名大小寫需與 SD 卡一致] → 檔案放在卡片時一律使用小寫檔名。
