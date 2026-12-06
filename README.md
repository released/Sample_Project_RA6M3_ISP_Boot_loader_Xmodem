# Sample_Project_RA6M3_ISP_Boot_loader_Xmodem

[繁體中文](README.md) | [English](README.en.md)

EK-RA6M3 的 Xmodem ISP Boot 範例，使用配對的 A3V1 映像與既有 ISP 封包。

- MCU／EVB：R7FA6M3AH3CFC／EK-RA6M3 v1。
- IDE／SDK：e² studio、FSP 6.7.0、LLVM Embedded Toolchain for Arm 22.1.0。
- 預設連線：115200 baud，8-N-1。PC 透過 MCU Host Bridge 與裝置通訊。

## 建置與操作

1. 在 e² studio 匯入此工程，確認 FSP 6.7.0，執行 **Project → Build Project**。
2. 初次安裝使用版載 J-Link／SWD 下載配對 Boot 的 ELF／HEX。
3. 開啟 Tool，執行 **Open + Probe Host**，再選 **XMODEM-CRC → Discover Target**。
4. 已在 App 時，執行一次 **Enter Boot**，再確認 live 狀態為 Boot。
5. 載入配對 App 的 `Debug/Sample_Project_RA6M3_ISP_Boot_loader_Xmodem_app_update.bin`，確認識別與連線條件，再執行 **Start Device Update**。
6. 以 END／EOT、APP_READY 與完整 256-byte installed metadata 確認結果。

App 由配對 Boot 啟動。App 的 HEX／BIN 僅涵蓋 App 區域，Boot 使用自己的 programmer 映像。

## 完整指南

[Markdown](docs/PROJECT_GUIDE.md) · [離線 HTML](docs/PROJECT_GUIDE.html) · [PDF](docs/PROJECT_GUIDE.pdf)

- [接線與供電](docs/PROJECT_GUIDE.html#接線與供電)
- [Boot mode 與版載 J-Link](docs/PROJECT_GUIDE.html#Boot-mode-與版載-J-Link)
- [機制與原始碼](docs/PROJECT_GUIDE.html#機制與原始碼)

配對工程：`Sample_Project_RA6M3_ISP_Boot_loader_Xmodem`、`Sample_Project_RA6M3_ISP_Boot_loader_Xmodem_app`。獨立傳輸工程：`Sample_Project_RA6M3_Xmodem_Transfer`。

J16 保持開路以執行使用者 Flash。J10 DEBUG USB 提供版載 J-Link／SWD 燒錄。
SCI7 Log 使用 J23 上的獨立 3.3 V 相容 USB-UART，與除錯連線分開。

## Boot 啟動與 RAM 執行

- Reset 先執行位於 Boot Flash 的 `__wrap_SystemInit()`。
- `Ra6m3BootCopyWords()` 在 `SystemInit()` 初始化 C 資料前，先載入 FSP 的 RAM-code section。此複製不使用未初始化的狀態或 libc helpers。
- 接著由 FSP 繼續正常啟動。Flash busy 期間的 IRQ handlers 與完整執行鏈維持在 RAM，App 與 Transfer 保留正常 FSP startup。
- 一般 Boot 建置會檢查實際 linked startup 順序。SCI7 開機與逐頁診斷文字由 `RA6M3_BOOT_LOG_ENABLE` 控制。
- Boot 切換至 App stack 前，先解除自己的 MSP/PSP stack monitor。
- App 的 FSP `SystemInit()` 會設定並啟用自己的 stack-monitor 範圍。

## Boot 診斷 Log

- 在 e² studio 建置並下載本工程的 `Debug/Sample_Project_RA6M3_ISP_Boot_loader_Xmodem.elf`。
- `src/isp_project_config.h` 的 `RA6M3_BOOT_LOG_ENABLE` 預設為 `0`，關閉 Boot 開機、START、逐頁與錯誤文字。設為 `1` 並重新建置此工程即可啟用診斷。
- 啟用 Boot Log 時，SCI7 在 ISP 初始化前輸出 `RA6 XBOOT | Xmodem Boot`，並在 START 回覆完成後輸出 `XSTART`。
- 啟用 Boot Log 時，每次 128-byte Flash program 成功後輸出 `RA6 PAGE`、頁號、地址、耗時與 Device UART 計數，然後才回覆該區塊 ACK。
- 串流中止與 Flash 失敗保留首次診斷內容。Log 失敗不會重試 Flash 或改變協定結果。
- 啟用時的開機標記包含 `faci=atomic1`。Log 開關保留 FACI 對策、CRC、協定回覆與重置條件。
- Code Flash 指令送出期間保存中斷狀態，在 D0 之後、等待完成之前還原。
- `FLASH_CMD` 記錄首次觀察到錯誤的階段：0 指令前、1 E8、2 字數、3 資料、4 D0、5 等待完成。內容包含 FCMDR 與 FSADDR。`FLASH_CURSOR` 記錄驅動程式的來源、目的地址與剩餘字數。
- 階段 255 表示只有最後的錯誤檢查捕捉到異常，未觀察到較早的指令階段。
- 逐頁文字會增加更新時間。Boot 的週期 ALIVE 與 terminal reset 指令維持關閉。

## 資料 UART 啟動

- `IspProjectInit()` 在 installed-image CRC 檢查前，先透過 `Ra6m3BusInit()` 開啟 SCI8。
- FSP 在依映像大小耗時的驗證前，先建立 TX idle-high 狀態。協定初始化完成前，RX 中斷僅將資料排入佇列。
- UART 初始化失敗時，ISP 維持不可用，並在映像驗證、Flash 操作或 reset 要求前返回。
- 完整回覆後才重置、映像驗證及 App-ready 的判定條件維持原樣。

## 角色與啟動流程

- 角色：Boot。
- [RA6M3／Xmodem Boot／App 流程與平台差異](https://released.github.io/slide_boot_loader_for_RA6/architecture.html#boot-flow-ra6m3-xmodem)。
- Transfer 使用自己的 programmer HEX，不進入 Flash 更新路徑。
- Boot 與 App 維持配對的映像及 IRQ 契約。
- [實板驗證範圍、耗時與結果限制](https://released.github.io/slide_boot_loader_for_RA6/experiments.html#ra6m3-xmodem-update-measurements).

## XMODEM 流程

- EK-RA6M3 v1 使用 SCI8 傳送 XMODEM-CRC128 資料，SCI7 獨立輸出 Log。
- Standalone Transfer 以 command `0x24` 與 RAM sink 執行 PING／ECHO／counters 及 CRC128 串流。不需要 App BIN，也不擦寫 Flash。
- 配對 Boot／App 支援正式 App，以及 64、128、256、512、1024、1952 KiB 更新映像。
- 完成條件包含 END／EOT 回覆、完整映像 CRC、APP_READY 與全部 256-byte installed metadata。
- `RA6M3_BOOT_LOG_ENABLE` 控制 Boot 文字，預設為 `0`。目前耗時表使用關閉 Boot Log 的設定，逐頁 Log 開啟的量測另外保留。
- Host counter assessment 維持 `UNAVAILABLE`。Bridge UART counters 與 Device lifetime snapshot 保留各自的計數範圍。
- [更新耗時與來源報告](https://released.github.io/slide_boot_loader_for_RA6/experiments.html#ra6m3-xmodem-update-measurements)。
- 來源碼：[Transfer](https://github.com/released/Sample_Project_RA6M3_Xmodem_Transfer)／[Boot](https://github.com/released/Sample_Project_RA6M3_ISP_Boot_loader_Xmodem)／[App](https://github.com/released/Sample_Project_RA6M3_ISP_Boot_loader_Xmodem_app)。
