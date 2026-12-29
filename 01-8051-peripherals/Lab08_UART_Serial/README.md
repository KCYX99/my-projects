# Lab 08：UART 序列埠通訊與終端機密碼鎖

- **開發語言**：Keil C51
- **核心晶片**：AT89S51 / 8051（12 MHz）

## 實驗目標與硬體規格

- **通訊與 PuTTY 設定**：
  - UART Mode 1，`1200 bps`（Timer 1 Mode 2，`TH1 = TL1 = 0xE6`），`8N1`，Flow control = `None`。
  - **Basic**：Local echo = `Force on`、Local line editing = `Force off`。
  - **Advance**：Local echo 與 Local line editing 皆設為 `Force off`。
- **硬體接腳**：
  - `P0`：LED1～LED8（共陽極，低態點亮）。
  - `P3.0`／`P3.1`：保留給 UART（`RXD`／`TXD`）；`P1`、`P2` 預設關閉。
- **實驗規格**：
  - **Basic**：輸入字元後 LED 以二進位反相顯示 ASCII 碼；收到 `q` 回傳 ` -> correct\r\n`，其餘回傳 ` -> wrong\r\n`。
  - **Advance**：預設 9 碼示範密碼 `123456789`，平常執行 LED 跑馬燈，輸入以 `*` 回顯並支援 Backspace 刪除，滿 9 碼自動比對（不需 Enter）；猜對回傳 `correct!` 並改為閃爍且鎖定輸入，猜錯回傳 `wrong...` 並清空緩衝區。

## 檔案說明

| 檔案 | 類型 | 功能與技術重點 |
| :--- | :---: | :--- |
| [basic_uart_polling.c](./basic_uart_polling.c) | Basic (1) | **UART 輪詢版**：直接輪詢 `RI`／`TI` 旗標進行收發，並附開機全亮 0.5 秒與傳送完成點亮 `P0.7` 的診斷燈號。 |
| [basic_uart_interrupt.c](./basic_uart_interrupt.c) | Basic (2) | **UART 中斷版（`interrupt 4`）**：透過 `rx_flag`／`tx_busy` 旗標與中斷服務常式解耦主迴圈與序列埠收發。 |
| [advance_password_lock.c](./advance_password_lock.c) | Advance | **9 碼終端機密碼鎖**：結合 UART 中斷與 Timer 0 Mode 1（1 ms 節拍，150 ms 跑馬燈／300 ms 閃爍），支援 `\b` 與 `0x7F` 退格清除（`\b \b`）、星號遮蔽回顯與自動比對鎖定。 |
