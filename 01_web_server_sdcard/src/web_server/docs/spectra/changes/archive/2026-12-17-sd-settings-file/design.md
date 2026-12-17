## Context

`main/main.c` 目前用 `AP_SSID`、`AP_CHANNEL` 兩個常數啟動熱點。`app_main` 的順序已經是：初始化 NVS、掛載 SD 卡（失敗只記錄、不中止）、啟動熱點、啟動 HTTP 伺服器。`wifi_ap_start` 會對空的或超過 32 字元的 SSID 回傳 `ESP_ERR_INVALID_ARG`，而 `main.c` 用 `ESP_ERROR_CHECK` 呼叫它，所以任何未驗證的 SSID 都可能讓裝置開機後當機重開。

## Goals / Non-Goals

**Goals:**

- 開機時從 `/sdcard/settings.txt` 取得 SSID（第 1 行）與 channel（第 2 行）。
- 任何情況下都不能因為設定檔內容而讓裝置無法開機或無法啟動熱點。
- 無效欄位退回預設值，並在序列埠說明原因。

**Non-Goals:**

- 不加 WiFi 密碼，不改 `max_connections`，不支援執行中重新載入。
- 不擋掉 HTTP 對 `settings.txt` 的存取（目前檔案內容不敏感；日後放入密碼時再另開變更）。
- 不新增元件，不修改 `components/wifi_ap`、`components/sdcard`。

## Decisions

### 逐欄位退回預設值

SSID 與 channel 各自驗證，一個無效只影響它自己。理由：使用者一行打錯時，另一行的設定仍然生效，序列埠 log 能直接指出是哪一行有問題。替代方案「整組退回」會讓現場看到的 SSID 與設定檔毫無關係，較難除錯，已被使用者否決（對話中選擇 A）。

### 讀檔邏輯放在 main.c

新增 `static` 函式 `load_ap_settings(char *ssid_out, size_t ssid_cap, uint8_t *channel_out)`，只有 `main.c` 一個使用者，不另外建元件（避免只有一個轉接點的過度設計）。驗證邏輯再拆成不依賴檔案系統的純函式：`static bool settings_parse_ssid(char *line)`（就地去尾端空白與 BOM 並檢查 1–32 位元組）、`static bool settings_parse_channel(const char *line, uint8_t *out)`（全數字且 1–13）。純函式可以在主機上直接編譯測試，日後要搬進元件也只需移動檔案。

### 以有界緩衝區逐行讀取

用 `fgets` 搭配固定大小的行緩衝區（64 位元組）。若一行沒有在緩衝區內遇到 `\n` 且尚未到檔尾，視為「過長」並繼續讀掉該行剩餘內容，再讀下一行，這樣第 1 行很長時第 2 行仍能正確解析。32 位元組的 SSID 加上 `\r\n` 最多 34 位元組，64 位元組足夠，且不使用堆積記憶體。

### 預設值保留為常數並作為退回依據

`AP_SSID`、`AP_CHANNEL` 改名為 `DEFAULT_AP_SSID`、`DEFAULT_AP_CHANNEL`。`load_ap_settings` 一開始就把輸出填成預設值，之後只有驗證通過的欄位才覆蓋，因此「找不到檔案」「SD 卡未掛載」這類情況不需要特別分支：直接回傳預設值即可。呼叫時機在 `app_main` 掛載 SD 卡之後、`wifi_ap_start` 之前；SD 卡掛載失敗時不呼叫讀檔函式。

## Implementation Contract

**行為**

- 開機後熱點的 SSID 與 channel 依 `device-settings-file` 規格決定；沒有 `settings.txt` 時與目前行為完全相同（`gcat32s3`、channel 1）。
- 不論檔案內容為何，`wifi_ap_start` 收到的 SSID 一定是 1–32 位元組、channel 一定是 1–13，不會觸發 `ESP_ERR_INVALID_ARG`。

**介面與資料形狀**

- 檔案：`/sdcard/settings.txt`（即 `SDCARD_MOUNT_POINT "/settings.txt"`），純文字，第 1 行 SSID，第 2 行 channel，第 3 行起忽略。
- 函式：`load_ap_settings(char *ssid_out, size_t ssid_cap, uint8_t *channel_out)`，`ssid_cap` 至少為 33；回傳值為 void，結果一定有效。

**失敗模式與記錄**

- 每個退回預設值的欄位輸出一行 `ESP_LOGW`，含欄位名稱、原因（file missing / line missing / empty / too long / not a number / out of range）與實際採用的值。
- 讀取成功時輸出一行 `ESP_LOGI`，顯示採用的 SSID 與 channel。
- 讀檔失敗（開不了檔、讀取錯誤）視同檔案不存在，使用預設值，不中止開機。

**驗收標準**

- 專案以 `idf.py build` 編譯成功。
- 純函式驗證：SSID 邊界（空、全空白、1、32、33 位元組）與 channel 邊界（`1`、`13`、`0`、`14`、`6abc`、`-3`、空、`6 `）與規格中的 Example 表格一致。
- 實機：依規格情境放入不同 `settings.txt`，用手機掃描 WiFi 與序列埠 log 確認結果。

**範圍**

- 範圍內：`main/main.c` 的設定讀取與解析、預設值常數改名、`wifi-softap` 規格修改、新增 `device-settings-file` 規格。
- 範圍外：WiFi 密碼、HTTP 存取控制、執行中重新載入、新元件、`wifi_ap` 與 `sdcard` 元件的變動。

## Risks / Trade-offs

- [使用者用 Windows 記事本存檔，會多出 `\r` 或 UTF-8 BOM，SSID 結尾或開頭帶不可見字元] → 去掉尾端 `\r`、`\n`、空白，並忽略第 1 行開頭的 BOM。
- [SSID 含多位元組字元（例如中文），位元組長度比字元數大] → 以位元組計算 32 的上限，超過時退回預設值並記錄 too long。
- [channel 12、13 在部分地區不合法] → 依使用者要求允許 1–13，法規責任由使用者承擔；不在本次變更處理。
- [`/settings.txt` 可由網頁讀取] → 目前內容不敏感，已列為 Non-Goal；日後加入密碼時必須先處理。

## Open Questions

（無）
