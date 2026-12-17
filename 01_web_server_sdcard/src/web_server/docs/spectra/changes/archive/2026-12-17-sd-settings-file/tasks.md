## 1. 設定解析（main/main.c）

- [x] 1.1 「預設值保留為常數並作為退回依據」：`AP_SSID`、`AP_CHANNEL` 改名為 `DEFAULT_AP_SSID`（`gcat32s3`）、`DEFAULT_AP_CHANNEL`（1），註解說明它們是備援值；觀察到的行為：沒有 settings.txt 時熱點仍是 `gcat32s3`、channel 1；驗證：agent 內容審查常數與 `wifi_ap_settings_t` 的使用處，並以 `idf.py build` 確認編譯成功。
- [x] 1.2 [after: 1.1] 「讀檔邏輯放在 main.c」：新增 `settings_parse_ssid` 與 `settings_parse_channel` 兩個不碰檔案系統的純函式，實現 SSID validation and fallback（1–32 位元組、空白或過長為無效）與 Channel validation and fallback（全數字且 1–13）；驗證：agent 內容審查，逐列對照兩份規格 Example 表格（SSID：空、全空白、`A`、32、33 位元組；channel：`1`、`13`、`0`、`14`、`6abc`、`-3`、空、`6 `）的預期結果。
  - spectra-exclude: device-settings-file / SSID too long / SSID boundary cases | 本機沒有能執行的 C 編譯器（esp-clang 只產生 ESP32 目標程式，主機上無法執行），執行輸出無從觀察；改由實機驗收 3.3 觀察
  - spectra-exclude: device-settings-file / Empty first line | 本機沒有能執行的 C 編譯器，執行輸出無從觀察；改由實機驗收 3.3 觀察
  - spectra-exclude: device-settings-file / SSID too long | 本機沒有能執行的 C 編譯器，執行輸出無從觀察；改由實機驗收 3.3 觀察
  - spectra-exclude: device-settings-file / Channel out of range | 本機沒有能執行的 C 編譯器，執行輸出無從觀察；改由實機驗收 3.3 觀察
  - spectra-exclude: device-settings-file / Second line missing | 本機沒有能執行的 C 編譯器，執行輸出無從觀察；改由實機驗收 3.3 觀察
  - spectra-exclude: device-settings-file / Second line missing / channel boundary cases | 本機沒有能執行的 C 編譯器，執行輸出無從觀察；改由實機驗收 3.3 觀察
- [x] 1.3 [after: 1.2] 「以有界緩衝區逐行讀取」：新增 `load_ap_settings`，以 64 位元組行緩衝區 `fgets` 讀取，實現 Settings file location and format（第 1 行 SSID、第 2 行 channel、第 3 行起忽略、去除尾端 `\r`/`\n`/空白、忽略 UTF-8 BOM、過長的行被視為無效並讀掉剩餘內容）；驗證：agent 內容審查，確認第 1 行超過 64 位元組時第 2 行仍被正確讀取，且不使用堆積記憶體。
  - spectra-exclude: device-settings-file / Valid file is applied | 本機沒有能執行的 C 編譯器，執行輸出無從觀察；改由實機驗收 3.2 觀察
  - spectra-exclude: device-settings-file / Windows line endings | 本機沒有能執行的 C 編譯器，執行輸出無從觀察；改由實機驗收 3.2 觀察
  - spectra-exclude: device-settings-file / Byte order mark | 本機沒有能執行的 C 編譯器，執行輸出無從觀察；BOM 情境未列入實機驗收，結果維持未驗證
- [x] 1.4 [after: 1.3] 「逐欄位退回預設值」與 Missing settings file uses defaults：`load_ap_settings` 先填入預設值，只有驗證通過的欄位才覆蓋；檔案不存在或開不了時兩個欄位都是預設值；驗證：agent 內容審查，確認 SSID 無效時 channel 不受影響、channel 無效時 SSID 不受影響。
  - spectra-exclude: device-settings-file / No settings file | 本機沒有能執行的 C 編譯器，執行輸出無從觀察；改由實機驗收 3.1 觀察
  - spectra-exclude: device-settings-file / SD card not mounted | 本機沒有能執行的 C 編譯器，執行輸出無從觀察；拔掉 SD 卡的情境未列入實機驗收，結果維持未驗證
- [x] 1.5 [after: 1.4] Fallback is logged：每個退回預設值的欄位輸出一行 `ESP_LOGW`（欄位名稱、原因 file missing / line missing / empty / too long / not a number / out of range、實際採用的值），成功時輸出一行 `ESP_LOGI` 顯示 SSID 與 channel；驗證：agent 內容審查每個退回路徑都有對應的 log 行。
  - spectra-exclude: device-settings-file / Out-of-range channel is logged | 本機沒有能執行的 C 編譯器，執行輸出無從觀察；改由實機驗收 3.3 觀察序列埠 log

## 2. 接上開機流程（main/main.c）

- [x] 2.1 [after: 1.5] Open SoftAP hotspot at boot：`app_main` 在 SD 卡掛載成功後、`wifi_ap_start` 之前呼叫 `load_ap_settings`，掛載失敗則直接使用預設值；`wifi_ap_start` 收到的 SSID 與 channel 一定有效，不會觸發 `ESP_ERR_INVALID_ARG`；驗證：agent 內容審查 `app_main` 流程，並以 `idf.py build`（目標 esp32s3）編譯成功。
  - spectra-exclude: wifi-softap / Hotspot is visible after boot without a settings file | 需要實機與 WiFi 掃描才能觀察，本機沒有可執行的測試環境；改由實機驗收 3.1 觀察
  - spectra-exclude: wifi-softap / Hotspot uses values from the settings file | 需要實機與 WiFi 掃描才能觀察，本機沒有可執行的測試環境；改由實機驗收 3.2 觀察
  - spectra-exclude: wifi-softap / Second client is rejected | 既有行為（`max_connections` 未更動），需要兩台實機裝置才能觀察，本機沒有可執行的測試環境；本次未列入實機驗收

## 3. 實機驗收（使用者）

- [x] 3.1 [after: 2.1] 使用者燒錄新韌體到 COM9，SD 卡根目錄不放 settings.txt；驗證：序列埠出現 file missing 的退回 log，手機看到 `gcat32s3` 且為開放網路，`http://192.168.4.1/` 仍可開啟 index.html。
- [x] 3.2 [after: 3.1] 使用者在 SD 卡放入 settings.txt，內容兩行 `MyDevice` 與 `6`（先用 Windows 記事本存檔，換行為 `\r\n`）；驗證：手機看到 `MyDevice`，序列埠 log 顯示 SSID `MyDevice` 與 channel 6。
- [x] 3.3 [after: 3.2] 使用者分別測試：第 1 行為空、第 2 行為 `99`、只有一行、第 1 行超過 32 個英文字母；驗證：每種情況序列埠都有對應原因的退回 log，另一個欄位的設定仍生效，裝置沒有重開機。
