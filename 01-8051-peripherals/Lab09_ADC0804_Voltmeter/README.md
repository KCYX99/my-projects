# Lab 09：ADC0804 類比轉數位與雙模式數位電壓表

- **開發語言**：Keil C51
- **核心晶片**：AT89S51 / 8051（12 MHz）

## 實驗目標與硬體規格

- **硬體接腳**：
  - `P1`：ADC0804 資料匯流排 `DB0`～`DB7`（設為輸入）。
  - `P0`：LED1～LED8（共陽極，低態點亮）。
  - `P3.2`：`INTR`（轉換完成時拉低，Advance/Basic 2 可作為 `INT0`）。
  - `P3.4`：`WR`（上升緣啟動轉換）。
  - `P3.5`：`RD`（低電位允許資料輸出並將 `INTR` 拉回 1）。
  - `CS`：接地（`GND`）。
- **Basic 門檻**：輸入電壓達 `2.5 V`（數位值 `≥ 128`）時 LED 全亮，否則全滅。
- **Advance 通訊與取樣規格**：
  - UART：`4800 bps`（`SMOD = 1`，`TH1 = TL1 = 0xF3`），`8N1`，Local echo / Local line editing 皆 `Force off`。
  - Timer 0 Mode 1：`TH0 = 0x3C`、`TL0 = 0xB0`，每 `50 ms`（20 Hz）觸發一次。
  - 按 `A`/`a` 切換自動（`A`）／手動（`M`）；手動模式下按空白鍵取樣。
  - PuTTY 以 `\r` 同行覆蓋更新毫伏特讀值（如 `A 1.152 V`）；LED 依 `v × 9 / 256` 點亮 0～8 顆。

## 檔案說明

| 檔案 | 類型 | 功能與技術重點 |
| :--- | :---: | :--- |
| [basic_adc_polling.c](./basic_adc_polling.c) | Basic (1) | **Polling `INTR` 電壓門檻偵測**：以 `WR` 脈衝啟動轉換並輪詢等待 `ADC_INTR == 0`，讀取 `P1` 後判斷是否 `≥ 128`。 |
| [basic_adc_int0.c](./basic_adc_int0.c) | Basic (2) | **`INT0` 外部中斷讀取 ADC**：設定 `IT0 = 1` 負緣觸發 `interrupt 0`，透過 `adc_done` 旗標通知主迴圈讀取並立即啟動下一次轉換。 |
| [advance_dual_mode_voltmeter.c](./advance_dual_mode_voltmeter.c) | Advance | **自動／手動雙模式 UART 電壓表**：整合 Timer 0（50 ms 自動取樣）、UART 單字元命令切換、整數毫伏特換算（避免浮點數負擔）與 LED 9 段長條顯示。 |
