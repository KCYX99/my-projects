# Lab 07：Timer 0 計時器與非阻塞狀態機

- **開發語言**：Keil C51
- **核心晶片**：AT89S51 / 8051（12 MHz）

## 實驗目標與硬體規格

- **硬體接腳**：
  - `P0`：LED1～LED8（共陽極，輸出 `0` 點亮、`1` 熄滅）。
  - `P1`、`P3.4`～`P3.7`：七段顯示器與 9012 電晶體預設關閉（寫入 `0xFF`）。
  - `P3.2`（`INT0`）：Advance 計時開始／結束按鈕（負緣觸發）。
  - `P3.3`（`INT1`）：Advance 系統重置按鈕（負緣觸發）。
- **Timer 0 設定**：Mode 2（8-bit 自動重載），`TH0 = TL0 = 0x06`（`256 - 250 = 6`），每 `250 µs` 溢位中斷一次。

## 檔案說明

| 檔案 | 類型 | 功能與技術重點 |
| :--- | :---: | :--- |
| [basic_timer_vs_delay.c](./basic_timer_vs_delay.c) | Basic | **阻塞 `delay` 與 Timer 0 閃爍比較**：`P0.0` 使用軟體空迴圈 `delay(51100)`；`P0.1` 使用 Timer 0 中斷累計 2000 次（`250 µs × 2000 = 0.5 s`），兩顆 LED 皆約每 0.5 秒切換一次。 |
| [advance_interval_blink_fsm.c](./advance_interval_blink_fsm.c) | Advance | **按鈕間隔計時閃爍（非阻塞狀態機）**：以 `IDLE`／`TIMING`／`BLINK` 三狀態搭配 Timer 0（`4 × 250 µs = 1 ms` 節拍）處理 200 ms 按鍵防彈跳倒數、間隔毫秒量測（上限 `65535 ms`）與 LED 週期切換；閃爍中再按 `INT0` 重新計時，按 `INT1` 強制重置回全暗待機。 |
