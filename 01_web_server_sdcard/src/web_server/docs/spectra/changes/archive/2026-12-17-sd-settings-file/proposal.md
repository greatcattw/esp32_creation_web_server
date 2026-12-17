## Why

目前 SoftAP 的 SSID 與 channel 寫死在 `main/main.c` 的常數，要換名稱或頻道就得重新編譯並燒錄。現場有多台裝置或附近頻道擁擠時，這很不方便。改成從 SD 卡上的 `settings.txt` 讀取，只要用電腦編輯檔案即可調整，不必重新燒錄。

## What Changes

- 開機時，在啟動 WiFi 熱點之前，從 `/sdcard/settings.txt` 讀取兩行設定：第 1 行是 SSID，第 2 行是 channel。
- 每一行獨立驗證，無效時只有該欄位退回預設值（逐欄位退回，不是整組退回）：
  - 找不到 `settings.txt`（或 SD 卡掛載失敗）：兩個欄位都用預設值。
  - 第 1 行不存在、清理後為空、或超過 32 位元組：SSID 用預設值 `gcat32s3`。
  - 第 2 行不存在、不是純數字、或不在 1–13 之間：channel 用預設值 `1`。
- 讀取前先去掉行尾的 `\r`、`\n` 與空白，讓 Windows 編輯的檔案也能正確解析。
- 每次退回預設值時，在序列埠記錄是哪個欄位、原因、以及實際採用的值。
- `main/main.c` 最上方的 `AP_SSID`、`AP_CHANNEL` 改為「預設值」（備援用），不再是唯一設定來源。
- 修改 wifi-softap 規格中「SSID、channel 為 main.c 常數」的要求。

## Non-Goals (optional)

- 不新增 WiFi 密碼，熱點仍是開放的（沿用 sdcard-web-server 變更的決定：不設密碼、不做 HTTPS、不做使用者驗證）。
- 不改 `max_connections`（維持 1），也不從 `settings.txt` 讀取。
- 不擋掉 `http://192.168.4.1/settings.txt`：目前檔案只含 SSID 與 channel，公開影響不大。若日後把密碼等機敏資料放進此檔，再另開變更處理。
- 不新增獨立元件；讀檔與解析邏輯放在 `main/main.c`，解析部分做成獨立函式以便日後搬移或測試。
- 不支援執行中重新載入設定；設定只在開機時讀取一次。

## Capabilities

### New Capabilities

- `device-settings-file`: 開機時從 SD 卡 `settings.txt` 讀取 SSID（第 1 行）與 channel（第 2 行），逐欄位驗證，無效或缺少時退回預設值並記錄原因。

### Modified Capabilities

- `wifi-softap`: 「開機啟動熱點」的要求由「SSID、channel 固定為常數」改為「使用 settings.txt 的有效值，否則用預設值 `gcat32s3` 與 channel 1」；預設值仍定義於 `main/main.c` 最上方。

## Impact

- `main/main.c`：新增讀取與解析 `settings.txt` 的函式，`app_main` 在 `wifi_ap_start` 之前呼叫；`AP_SSID`、`AP_CHANNEL` 改名或改註解為預設值。
- `components/wifi_ap/`：不需修改（已會拒絕空或過長的 SSID）。
- `components/sdcard/`：不需修改（沿用 `SDCARD_MOUNT_POINT`）。
- `docs/spectra/specs/wifi-softap/spec.md`：以 delta spec 修改。
- 使用者需要在 SD 卡根目錄放置 `settings.txt`；沒有此檔時行為與現在完全相同。
