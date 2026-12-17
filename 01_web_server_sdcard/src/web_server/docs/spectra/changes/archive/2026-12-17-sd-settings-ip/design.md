## Context

SoftAP 位址目前是 ESP-IDF 建立預設 AP 網路介面時給的 `192.168.4.1`，程式沒有設定它。`settings.txt` 目前讀第 1 行（SSID）與第 2 行（channel），由 `main/main.c` 的 `load_ap_settings` 處理，採「先填預設值、驗證通過才覆蓋」。`wifi_ap_start` 在 `components/wifi_ap` 內建立網路介面、初始化 WiFi 並啟動。

沿用先前 change `sd-settings-file` 的決定：讀檔邏輯留在 `main.c`、預設值用 `DEFAULT_*` 常數、驗證拆成不依賴檔案系統的純函式。

## Goals / Non-Goals

**Goals:**

- 以 `settings.txt` 第 3 行決定 IP 第三段（0–255），位址為 `192.168.N.1`。
- 缺檔、缺行、值不合法時退回 `192.168.4.1`，開機不中斷，SSID 與 channel 不受影響。

**Non-Goals:**

- 不開放其他三段位址、遮罩、DHCP 範圍自訂。
- 不改 `max_connections`，不處理 SD 卡網頁內容中寫死的 `192.168.4.1`。
- 不阻擋 HTTP 對 `settings.txt` 的存取（沿用 `sd-settings-file` 的 Non-Goal）。

## Decisions

### 位址在 wifi_ap_start 內套用

在 `esp_netif_create_default_wifi_ap()` 之後、`esp_wifi_start()` 之前：停止 DHCP 伺服器（`esp_netif_dhcps_stop`）、以 `esp_netif_set_ip_info` 設定 ip=`192.168.N.1`、netmask=`255.255.255.0`、gw=ip，再啟動 DHCP 伺服器（`esp_netif_dhcps_start`）。DHCP 發放範圍由 ESP-IDF 依新位址自動推算。

替代方案：用 sdkconfig 的 `CONFIG_LWIP_AP_IP`（編譯期固定，無法由 SD 卡設定）；放在 `main.c` 自行操作 netif（會洩漏網路細節到 main，且需要取得 netif 句柄）。皆不採用。

### 設定結構新增 ip_third_octet 欄位

`wifi_ap_settings_t` 新增 `uint8_t ip_third_octet`。`uint8_t` 天然限制 0–255，沒有越界問題。`main.c` 一律明確填值（預設常數 `DEFAULT_AP_IP_THIRD_OCTET` = 4），所以結構未初始化為 0 不會意外變成 `192.168.0.1`。

替代方案：傳整個 IPv4 位址（過度彈性，目前只需要改一段）。不採用。

### 第 3 行解析函式 settings_parse_ip_octet

新增 `static const char *settings_parse_ip_octet(char *line, uint8_t *out)`，與 `settings_parse_channel` 同型：去尾端空白、拒絕空字串與非數字、逐位累加並在超過 255 時提前結束（長數字串不溢位）、成功回傳 NULL 並寫入 `*out`，失敗回傳原因字串（`empty`、`not a number`、`out of range`）。允許 0 與 255，前導 0 視為十進位（`05` = 5）。

替代方案：把 channel 與 IP 的解析合併為一個帶上下限的通用函式。兩者目前只有三行重複，且各自原因字串不同，合併不值得；不採用。

### 第 3 行無效時只退回 IP

`load_ap_settings` 改為輸出 SSID、channel、IP 第三段三個欄位，三者互不影響，各自記錄退回原因。第 3 行缺少、過長、不合法都視為退回預設 4。這是在你要求的「缺檔、缺行」之外，採用與 SSID、channel 相同的防呆規則。

### 缺檔與 SD 卡未掛載的預設

沿用既有結構：`load_ap_settings` 開頭就填入預設值，開檔失敗直接回傳；SD 卡掛載失敗時不呼叫它，`app_main` 的預設值初始化已包含 IP 第三段。

## Implementation Contract

**Behavior**
- 開機後熱點位址為 `192.168.N.1`，N 取自 `settings.txt` 第 3 行；缺檔、缺行或值不合法時為 `192.168.4.1`。
- 連上的用戶端經 DHCP 取得 `192.168.N.x`，並可連到 `192.168.N.1` 的 HTTP 伺服器。

**Interface**
- `wifi_ap_settings_t` 新增 `uint8_t ip_third_octet`；`wifi_ap.h` 的註解更新為「位址 192.168.<ip_third_octet>.1」。
- `load_ap_settings(char *ssid_out, size_t ssid_cap, uint8_t *channel_out, uint8_t *ip_third_octet_out)`。
- `static const char *settings_parse_ip_octet(char *line, uint8_t *out)`。

**Failure modes**
- 第 3 行缺少、空白、含非數字、超過 255 或過長：退回 4，記錄 `ESP_LOGW`，欄位名稱 `ip`，並寫明原因與實際使用值。
- `esp_netif_dhcps_stop` / `esp_netif_set_ip_info` / `esp_netif_dhcps_start` 失敗：`wifi_ap_start` 回傳該錯誤，不啟動熱點（`ESP_ERR_ESP_NETIF_DHCP_ALREADY_STOPPED` 視為可接受）。

**Acceptance criteria**
- 主機端對 `settings_parse_ip_octet` 的測試涵蓋 spec 範例表（`0`、`5`、`05`、`255`、`256`、`-1`、`5a`、空字串、尾端空白、超長數字串）。
- 實機：第 3 行為 `5` 時，連上後 `ipconfig` 顯示 `192.168.5.x`，瀏覽器可開 `http://192.168.5.1/`；移除第 3 行或刪除 `settings.txt` 後回到 `192.168.4.1`。

**Scope**
- In：`main/main.c`、`components/wifi_ap` 的標頭與實作、兩份 spec。
- Out：HTTP 伺服器邏輯、SD 卡元件、SD 卡上的網頁內容。

## Risks / Trade-offs

- [使用者把 N 設成與上游網路衝突的值（例如與電腦既有網卡同網段）] → 本裝置僅作獨立熱點，無上游網路；使用者可改 N 解決，不另做偵測。
- [`192.168.255.1` 的廣播位址為 `192.168.255.255`，雖然合法但少見] → 依需求允許，spec 範例明列。
- [DHCP 伺服器重啟順序錯誤會使用戶端取得舊網段位址] → 一定要在 `esp_wifi_start` 之前完成停止、設定、啟動三步，並以實機驗證。
- [SD 卡網頁若寫死 `192.168.4.1` 會失效] → 列為 Non-Goal，並在最終說明提醒使用者檢查。
