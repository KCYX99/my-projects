# 8051-microprocessor-labs

微處理機與介面實驗（AT89S51 / 8051）課程實作作品集，完整涵蓋從底層 **8051 Assembly**（Lab 02～06）到 **Keil C51** 嵌入式開發（Lab 07～12）的 11 個單元、共 24 支完整原始碼。

---

## 硬體平台與工具鏈

| 項目 | 規格 |
| :--- | :--- |
| **核心微控制器** | AT89S51 / 8051（12 MHz 石英震盪器，1 機器週期 = 1 µs） |
| **開發語言** | 8051 Assembly（`.asm`，Lab 02～06）／ Keil C51（`.c`，Lab 07～12） |
| **序列埠終端機** | PuTTY（UART Mode 1，`8N1`，`1200 bps` / `4800 bps`） |
| **周邊模組** | 四位數共陽極七段顯示器、4×4 矩陣鍵盤、LED 陣列、外部按鍵（`INT0` / `INT1`）、ADC0804、16×2 LCD（HD44780 相容）、28BYJ-48 步進馬達（`74LS04` + `TIP102`）、`PC817` 光耦合器 + `S9013` + `BS-102B` 繼電器（含 `1N4001` 飛輪二極體） |

---

## 技術亮點摘要

- **8051 Assembly 底層控制（Lab 02～06）**：
  - 使用 `MOVC A, @A+DPTR` 查表驅動四位數七段顯示器動態掃描與防殘影（`P1 = 0FFH`），並實作 4×4 矩陣鍵盤低電位掃描與 25 ms 軟體防彈跳。
  - 利用共陽極邏輯反相特性，於七段顯示器上以 `ORL` / `ANL` / `CPL` 實作視覺 `AND` / `OR` / `NOT` 位元運算。
  - 操作堆疊指標 `SP` 與 SFR 直接位址（`P2 = 0A0H`）完成 `PUSH` / `POP` 狀態保存，並於外部中斷 ISR 透過 `PUSH PSW` / `PUSH ACC` 與切換 Register Bank 1（`SETB RS0`）保護主程式暫存器現場。
  - 比較 `INT0` 負緣觸發（`SETB IT0`）與低準位觸發（`CLR IT0`），並以雙外部中斷（`INT0` / `INT1`）實作 5 段變速乒乓跑馬燈。
- **Timer 狀態機與非同步中斷（Lab 07）**：
  - 透過 Timer 0 Mode 2（`250 µs` 自動重載）建立 `1 ms` 系統節拍，取代阻塞式 `delay` 迴圈。
  - 實作 `IDLE` / `TIMING` / `BLINK` 三態非阻塞有限狀態機，整合 200 ms 按鍵防彈跳倒數、間隔時間量測與 `INT1` 重置。
- **UART 序列通訊與 ADC0804 數位轉換（Lab 08～09）**：
  - 涵蓋 UART Polling（`RI`/`TI`）與 Interrupt（`interrupt 4`）兩種架構，並實作支援星號回顯、`Backspace` 退格清除（`\b \b`）與自動比對鎖定的 9 碼終端機密碼鎖。
  - 以交握式控制（`WR`/`RD`/`INTR`）分別透過 Polling 與 `INT0` 讀取 ADC0804，並整合 `4800 bps` UART（`SMOD = 1`）與 50 ms Timer 0 完成自動／手動雙模式數位電壓表（採整數毫伏特運算，避免浮點數開銷）。
- **人機介面、馬達驅動與高壓隔離控制（Lab 10～12）**：
  - 撰寫 16×2 LCD 8-bit 介面驅動，並寫入 CGRAM 自訂字元碼 `1~5` 實現 80 欄高解析度百分比進度條。
  - 比較步進馬達 1 相／2 相驅動，運用 Timer 0 Mode 1（1 µs 解析度）精準控制步進頻率以合成 `C4–C5` 八度音階，並維持相位連續避免跨音符失步。
  - 透過 `PC817` 光耦合器與 `S9013` 電晶體隔離驅動 `BS-102B` 繼電器（並聯 `1N4001` 飛輪二極體抑制反電動勢）。

---

## Lab 目錄導覽

| Lab | 主題 | 語言 | 核心周邊 / 技術 | 檔案數量 |
| :---: | :--- | :---: | :--- | :---: |
| Lab 02 | [Lab02_7Segment_Display](./Lab02_7Segment_Display/) | Assembly | 四位數共陽極七段顯示器、動態掃描、查表、防殘影跑馬燈 | 2 `.asm` |
| Lab 03 | [Lab03_Keypad_7Segment](./Lab03_Keypad_7Segment/) | Assembly | 4×4 矩陣鍵盤低電位掃描、軟體防彈跳、`0~F` 十六進位顯示 | 2 `.asm` |
| Lab 04 | [Lab04_Bitwise_Logic](./Lab04_Bitwise_Logic/) | Assembly | `ADD`/`SUBB`/`MUL`/`DIV` 運算、七段顯示器 `AND`/`OR`/`NOT` | 2 `.asm` |
| Lab 05 | [Lab05_LED_Stack](./Lab05_LED_Stack/) | Assembly | LED 跑馬燈、`SP` 初始化、`PUSH`/`POP`/`RL` 堆疊狀態保存 | 2 `.asm` |
| Lab 06 | [Lab06_External_Interrupt](./Lab06_External_Interrupt/) | Assembly | `INT0` 負緣/低準位觸發、Register Bank 切換、`INT0`/`INT1` 5 段變速乒乓跑馬燈 | 3 `.asm` |
| Lab 07 | [Lab07_Timer_Interrupt_FSM](./Lab07_Timer_Interrupt_FSM/) | Keil C51 | Timer 0 Mode 2 vs. 軟體 `delay`、非阻塞按鈕間隔計時狀態機 | 2 `.c` |
| Lab 08 | [Lab08_UART_Serial](./Lab08_UART_Serial/) | Keil C51 | UART Polling / `interrupt 4`（1200 bps）、9 碼 PuTTY 終端機密碼鎖 | 3 `.c` |
| Lab 09 | [Lab09_ADC0804_Voltmeter](./Lab09_ADC0804_Voltmeter/) | Keil C51 | ADC0804 Polling / `INT0` 讀取、自動/手動雙模式 UART 電壓表（4800 bps） | 3 `.c` |
| Lab 10 | [Lab10_LCD1602_CGRAM](./Lab10_LCD1602_CGRAM/) | Keil C51 | 16×2 LCD 驅動、CGRAM 自訂字元 80 欄百分比進度條 | 2 `.c` |
| Lab 11 | [Lab11_Stepper_Motor_Audio](./Lab11_Stepper_Motor_Audio/) | Keil C51 | 28BYJ-48 1 相/2 相正反轉、Timer 0 微秒級步進頻率播放 `C4–C5` 音階 | 2 `.c` |
| Lab 12 | [Lab12_Optocoupler_Relay](./Lab12_Optocoupler_Relay/) | Keil C51 | `PC817` 光耦合器隔離、`S9013` 電晶體驅動 `BS-102B` 繼電器 | 1 `.c` |

---

## 編譯與執行說明

- **Lab 02～06（`.asm`）**：使用 8051 Assembler（如 Keil µVision A51、ASEM-51 等）組譯並燒錄至 AT89S51（目標頻率 `12 MHz`）。
- **Lab 07～12（`.c`）**：使用 Keil C51 建立專案並引入 `<regx51.h>`，設定 XTAL = `12 MHz` 後編譯產出 `.hex` 燒錄執行；Lab 08、Lab 09 另需搭配 PuTTY 依各資料夾 `README.md` 設定鮑率與終端選項。
