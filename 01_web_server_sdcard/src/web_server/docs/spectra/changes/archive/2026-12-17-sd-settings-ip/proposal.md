## Why

SoftAP 的位址目前固定為 ESP-IDF 預設的 `192.168.4.1`。現場若同時使用多台裝置，或手機/電腦已連在同為 `192.168.4.x` 的網路，位址會衝突。希望和 SSID、channel 一樣，改用 SD 卡 `settings.txt` 設定，不必重新編譯或燒錄。

## What Changes

- `settings.txt` 新增第 3 行：IP 的第三段數字（0–255）。例如 `5` 表示 `192.168.5.1`，`6` 表示 `192.168.6.1`。
- 找不到 `settings.txt`、SD 卡未掛載、找不到第 3 行，或第 3 行不是 0–255 的純數字時，使用預設 `192.168.4.1`，且不影響 SSID 與 channel。
- 子網路遮罩固定為 `255.255.255.0`，閘道等於 AP 自己的位址，DHCP 發放範圍隨位址自動對應。
- `wifi_ap_settings_t` 新增欄位 `ip_third_octet`；`wifi_ap_start` 在 WiFi 啟動前套用該位址。
- 序列埠 log 的 settings 行加上實際使用的 IP；退回預設時記錄欄位名稱與原因。

## Non-Goals

- 不開放設定 IP 的其他三段（固定 `192.168.x.1`）。
- 不改遮罩、DHCP 範圍的自訂、`max_connections`。
- 不處理 SD 卡網頁內容（例如 `index.html` 中若寫死 `192.168.4.1`，需使用者自行確認）。
- 不阻擋 HTTP 對 `settings.txt` 的存取（沿用 `sd-settings-file` 的決定）。

## Capabilities

### New Capabilities

（無）

### Modified Capabilities

- `device-settings-file`: 新增第 3 行（IP 第三段）的格式、驗證、預設值與 log 要求。
- `wifi-softap`: 預設位址要求改為「由設定值決定，預設 192.168.4.1」，並要求 `wifi_ap_start` 套用該位址與 DHCP。

## Impact

- `main/main.c`：新增第 3 行解析函式、`DEFAULT_AP_IP_THIRD_OCTET` 常數，擴充 `load_ap_settings`。
- `components/wifi_ap/include/wifi_ap.h`、`components/wifi_ap/wifi_ap.c`：新增欄位，並在 WiFi 啟動前設定網路介面 IP 與 DHCP 伺服器。
- 文件：`docs/spectra/specs/device-settings-file/spec.md`、`docs/spectra/specs/wifi-softap/spec.md`（透過 delta spec 更新）。
