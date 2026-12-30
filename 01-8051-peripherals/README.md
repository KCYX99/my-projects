# 8051 周邊驅動實作

以 8051 組合語言與 Keil C51 完成的 11 個微處理機實驗，從 GPIO 掃描、中斷、Timer 一路做到 UART、ADC、LCD 與馬達控制。每個 Lab 都有基礎題與進階題（Lab 12 只有基礎題），接線、暫存器設定與規格寫在各資料夾的 README。

## 環境

- MCU：AT89S51，12 MHz（1 個機器週期 = 1 µs）
- 工具：Keil C51、8051 Assembler、PuTTY

## 代表性實作

**[Lab 07：按鍵間隔計時](./Lab07_Timer_Interrupt_FSM/)**
量測兩次按鍵的時間間隔，再以該間隔閃爍 LED。Timer 0 每 250 µs 中斷一次並累計成 1 ms 節拍，防彈跳、計時與閃爍都在同一個三狀態的狀態機內完成，不使用阻塞式 delay。

**[Lab 08：UART 密碼鎖](./Lab08_UART_Serial/)**
先後以輪詢與中斷實作 UART 收發，再做成 9 碼密碼鎖。輸入以 `*` 回顯並支援 Backspace，同時由 Timer 0 維持 LED 動畫。

**[Lab 09：雙模式電壓表](./Lab09_ADC0804_Voltmeter/)**
控制 ADC0804 的 `WR` / `INTR` / `RD` 交握，自動模式每 50 ms 取樣一次，手動模式由按鍵觸發。以整數換算毫伏特，避免使用浮點數。

**[Lab 06：外部中斷](./Lab06_External_Interrupt/)**
比較負緣與低準位觸發的差異，並在 ISR 中保存 `PSW` / `ACC`、切換 Register Bank，避免破壞主程式的暫存器。

## 目錄

| Lab | 主題 | 語言 |
| :---: | :--- | :---: |
| [02](./Lab02_7Segment_Display/) | 四位數七段顯示器動態掃描、跑馬燈 | Assembly |
| [03](./Lab03_Keypad_7Segment/) | 4×4 矩陣鍵盤掃描與防彈跳 | Assembly |
| [04](./Lab04_Bitwise_Logic/) | 算術運算、七段顯示器位元邏輯運算 | Assembly |
| [05](./Lab05_LED_Stack/) | LED 跑馬燈、以堆疊保存與復原狀態 | Assembly |
| [06](./Lab06_External_Interrupt/) | INT0 / INT1、五段變速跑馬燈 | Assembly |
| [07](./Lab07_Timer_Interrupt_FSM/) | Timer 0 中斷、非阻塞狀態機 | C51 |
| [08](./Lab08_UART_Serial/) | UART 輪詢與中斷、密碼鎖 | C51 |
| [09](./Lab09_ADC0804_Voltmeter/) | ADC0804、UART 電壓表 | C51 |
| [10](./Lab10_LCD1602_CGRAM/) | 16×2 LCD、CGRAM 自訂字元進度條 | C51 |
| [11](./Lab11_Stepper_Motor_Audio/) | 28BYJ-48 步進馬達正反轉、以步進頻率播放音階 | C51 |
| [12](./Lab12_Optocoupler_Relay/) | PC817 光耦合器隔離、繼電器控制 | C51 |

## 編譯

- Lab 02～06（`.asm`）：以 Keil A51 等 8051 組譯器組譯後燒錄。
- Lab 07～12（`.c`）：在 Keil C51 建立專案，XTAL 設為 12 MHz，編譯出 `.hex` 後燒錄。Lab 08、09 需搭配 PuTTY，鮑率見各資料夾 README。
