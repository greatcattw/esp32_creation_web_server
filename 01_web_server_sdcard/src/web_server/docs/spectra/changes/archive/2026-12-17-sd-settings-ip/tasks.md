## 1. WiFi AP 元件：套用可設定的位址

- [x] 1.1 依「設定結構新增 ip_third_octet 欄位」，在 `components/wifi_ap/include/wifi_ap.h` 的 `wifi_ap_settings_t` 新增 `uint8_t ip_third_octet`（供 Open SoftAP hotspot at boot 使用），並更新註解為位址 `192.168.<ip_third_octet>.1`；驗證：agent 內容審查標頭，且 `idf.py build` 通過。
- [x] 1.2 [after: 1.1] 在 `components/wifi_ap/wifi_ap.c` 的 `wifi_ap_start` 中，於 `esp_wifi_start` 之前依「位址在 wifi_ap_start 內套用」與 Default AP address and DHCP 要求停止 DHCP 伺服器、設定 ip=`192.168.N.1`、netmask=`255.255.255.0`、gw=ip，再啟動 DHCP 伺服器；任何一步失敗（`ESP_ERR_ESP_NETIF_DHCP_ALREADY_STOPPED` 除外）就回傳該錯誤且不啟動熱點，成功時 log 顯示實際位址；驗證：agent 內容審查加 `idf.py build`，實機行為由 3.1 驗收。

## 2. settings.txt 第 3 行

- [x] 2.1 在 `main/main.c` 新增 `DEFAULT_AP_IP_THIRD_OCTET`（值 4）與「第 3 行解析函式 settings_parse_ip_octet」，行為：全數字且 0–255 才接受，前導 0 視為十進位，長數字串不溢位，失敗回傳 `empty`、`not a number` 或 `out of range`；驗證：以臨時的主機端 gcc 測試程式（不納入版本控制）跑過 spec「IP third number validation and fallback」範例表的全部列，並回報結果。
- [x] 2.2 [after: 2.1] 依 Settings file location and format 擴充 `load_ap_settings` 讀取第 3 行，讓第 3 行缺少、過長或不合法時只讓 IP 退回預設 4，不影響 SSID 與 channel（第 3 行無效時只退回 IP），並依「Fallback is logged」記錄欄位 `ip`、原因與實際位址，成功時在 settings log 行加上 `ip=192.168.N.1`；驗證：agent 內容審查與 `idf.py build`，實機 log 由 3.1 驗收。
- [x] 2.3 [after: 2.2, 1.2] 在 `app_main` 初始化 IP 預設值（涵蓋缺檔與 SD 卡未掛載，參見 Missing settings file uses defaults），呼叫新的 `load_ap_settings`，並把結果填入 `wifi_ap_settings_t.ip_third_octet` 後呼叫 `wifi_ap_start`；SD 卡掛載失敗時的 log 也列出 IP；驗證：agent 內容審查與 `idf.py build` 通過。

## 3. 實機驗收（使用者執行）

- [x] 3.1 [after: 2.3] 使用者燒錄後依序測試並回報結果：(a) 第 3 行為 `5`，連線後 `ipconfig` 顯示 `192.168.5.x` 且 `http://192.168.5.1/` 可開；(b) 改為 `6` 得到 `192.168.6.1`；(c) 刪除第 3 行得到 `192.168.4.1`；(d) 刪除 `settings.txt` 得到 `192.168.4.1`；(e) 第 3 行填 `256` 或 `abc` 得到 `192.168.4.1` 且序列埠 log 有 `ip` 退回訊息；驗證：以上各項的觀察結果與序列埠 log。
- [x] 3.2 [after: 3.1] 使用者確認 SD 卡上的網頁沒有寫死 `192.168.4.1`；驗證：使用者以文字搜尋 SD 卡網頁檔後回報無相符內容或已修正。
