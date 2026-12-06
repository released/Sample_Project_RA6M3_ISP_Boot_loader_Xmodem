# Sample_Project_RA6M3_ISP_Boot_loader_Xmodem

[繁體中文](README.md) | [English](README.en.md)

Xmodem ISP Boot example for EK-RA6M3, using the paired A3V1 image and existing ISP packets.

- Board/MCU: EK-RA6M3 v1 / R7FA6M3AH3CFC.
- IDE/SDK: e² studio, FSP 6.7.0, LLVM Embedded Toolchain for Arm 22.1.0.
- Default data link: 115200 baud, 8-N-1.

## Build and operation

1. Import this project in e² studio, select FSP 6.7.0 and use **Project → Build Project**.
2. Install the paired Boot ELF/HEX through the onboard J-Link/SWD.
3. Use **Open + Probe Host**, then **XMODEM-CRC → Discover Target** in the Tool.
4. For a discovered App, send **Enter Boot** once and confirm the live Boot state.
5. Load `Debug/Sample_Project_RA6M3_ISP_Boot_loader_Xmodem_app_update.bin`, check identity/link compatibility and run **Start Device Update**.
6. Confirm END/EOT, APP_READY and all 256 installed metadata bytes.

The paired Boot starts the App. App HEX/BIN files contain only the App area. Boot has its own programmer image.

## Detailed guide

The detailed guide is in Traditional Chinese: [Markdown](docs/PROJECT_GUIDE.md), [offline HTML](docs/PROJECT_GUIDE.html), [PDF](docs/PROJECT_GUIDE.pdf).

- [Wiring and power](docs/PROJECT_GUIDE.html#接線與供電)
- [Boot mode and onboard J-Link](docs/PROJECT_GUIDE.html#Boot-mode-與版載-J-Link)
- [Mechanisms and source](docs/PROJECT_GUIDE.html#機制與原始碼)

Paired projects: `Sample_Project_RA6M3_ISP_Boot_loader_Xmodem` and `Sample_Project_RA6M3_ISP_Boot_loader_Xmodem_app`. Standalone example: `Sample_Project_RA6M3_Xmodem_Transfer`.

Keep J16 open for normal Flash execution. J10 DEBUG USB provides onboard J-Link/SWD programming.
SCI7 Log uses a separate 3.3-V-compatible USB-UART adapter on J23; it is independent of the debug connection.

## Boot startup and RAM execution

- Reset first executes `__wrap_SystemInit()` from Boot Flash.
- `Ra6m3BootCopyWords()` loads the FSP RAM-code section before `SystemInit()` initializes C data. This copy uses no uninitialized state or libc helpers.
- FSP then continues its normal startup. Flash-busy IRQ handlers and their complete execution chain remain in RAM. App and Transfer keep their normal FSP startup.
- The normal Boot build audits the linked startup order. `RA6M3_BOOT_LOG_ENABLE` controls SCI7 startup and per-page diagnostic text.
- Boot releases its MSP/PSP stack monitors before switching to the App stack.
- The App's FSP `SystemInit()` installs and enables its own stack-monitor bounds.

## Boot diagnostic Log

- Build and download this project's `Debug/Sample_Project_RA6M3_ISP_Boot_loader_Xmodem.elf` in e² studio.
- `RA6M3_BOOT_LOG_ENABLE` in `src/isp_project_config.h` defaults to `0`: Boot startup, START, page and failure text are disabled. Set it to `1` and rebuild this project to enable diagnostics.
- With Boot Log enabled, SCI7 prints `RA6 XBOOT | Xmodem Boot` before ISP initialization and `XSTART` after START acknowledgement.
- With Boot Log enabled, each successful 128-byte Flash program prints `RA6 PAGE`, its number, address, duration and Device UART counters before its block ACK.
- Abort and Flash failures retain their first diagnostic context. Log failure does not retry Flash or change the protocol result.
- The enabled startup marker includes `faci=atomic1`. The Log switch leaves FACI protection, CRC, protocol replies and reset gates unchanged.
- Code Flash command issuance saves the interrupt state and restores it after D0, before the completion wait.
- `FLASH_CMD` records the first observed error stage: 0 before the command, 1 E8, 2 word count, 3 data, 4 D0, or 5 completion. It includes FCMDR and FSADDR; `FLASH_CURSOR` records the driver's source, destination and remaining words.
- Stage 255 means only the final error checker captured the fault; no earlier command stage was observed.
- Per-page text increases update time. Periodic ALIVE and terminal reset commands remain disabled in Boot.

## Data UART startup

- `IspProjectInit()` opens SCI8 through `Ra6m3BusInit()` before the installed-image CRC check.
- FSP establishes the TX idle-high state before the size-dependent validation. RX interrupts only queue bytes until protocol initialization is complete.
- A failed UART initialization leaves ISP unavailable and returns before image validation, Flash operations or a reset request.
- The complete-reply reset gate, image validation and App-ready criteria remain unchanged.

## Role and startup flow

- Role: Boot.
- [RA6M3 / Xmodem Boot/App flow and platform differences](https://released.github.io/slide_boot_loader_for_RA6/architecture.html#boot-flow-ra6m3-xmodem).
- Transfer uses its own programmer HEX and has no Flash-update path.
- Boot and App must retain matching image and IRQ contracts.
- [Board-evidence scope, timings and result limits](https://released.github.io/slide_boot_loader_for_RA6/experiments.html#ra6m3-xmodem-update-measurements).

## XMODEM workflow

- EK-RA6M3 v1 uses SCI8 for XMODEM-CRC128 data and independent SCI7 for Log.
- Standalone Transfer uses command `0x24` with a RAM sink for PING/ECHO/counters and CRC128 streaming. It requires no App BIN and writes no Flash.
- The paired Boot/App supports the formal App and 64, 128, 256, 512, 1024 and 1952 KiB update images.
- Completion requires END/EOT acknowledgement, full-image CRC, APP_READY and all 256 installed metadata bytes.
- `RA6M3_BOOT_LOG_ENABLE` controls Boot text and defaults to `0`. Current measurements use Boot Log disabled. Measurements with per-page Log enabled remain separately identified.
- Host counter assessment remains `UNAVAILABLE`; Bridge UART counters and Device lifetime snapshots retain their separate scope.
- [Update timings and source reports](https://released.github.io/slide_boot_loader_for_RA6/experiments.html#ra6m3-xmodem-update-measurements).
- Source repositories: [Transfer](https://github.com/released/Sample_Project_RA6M3_Xmodem_Transfer) / [Boot](https://github.com/released/Sample_Project_RA6M3_ISP_Boot_loader_Xmodem) / [App](https://github.com/released/Sample_Project_RA6M3_ISP_Boot_loader_Xmodem_app).
