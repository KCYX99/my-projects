# Lab 05：LED 跑馬燈與堆疊（Stack）狀態保存

- **開發語言**：8051 Assembly
- **核心晶片**：AT89S51 / 8051（12 MHz）

## 實驗目標與硬體規格

- **硬體接腳**：
  - `P2`：8 顆共陽極 LED（`0` 為亮、`1` 為暗）。
  - `P1`：按鍵輸入（低電位觸發）：
    - `P1.0`：Basic 為啟動跑馬燈按鈕；Advance 為 **PUSH**。
    - `P1.1`：Advance 為 **POP**。
    - `P1.2`：Advance 為 **RL**（左旋一格）。
- **堆疊初始化**：Advance 將 `SP` 設為 `#30H`，並以 SFR 直接位址 `0A0H` 存取 `P2` 狀態進行 `PUSH`／`POP`。

## 檔案說明

| 檔案 | 類型 | 功能與技術重點 |
| :--- | :---: | :--- |
| [basic_led_marquee.asm](./basic_led_marquee.asm) | Basic | **按鍵啟動 LED 跑馬燈**：偵測 `P1.0` 按下後執行 8 顆 LED 單圈左移跑馬燈（三層延遲迴圈），並等待按鍵放開避免長按重複觸發。 |
| [advance_stack_push_pop_rl.asm](./advance_stack_push_pop_rl.asm) | Advance | **PUSH / POP / RL 堆疊操作**：`PUSH` 先壓入當前 `P2` 再以 `RL` + `ANL` 向左多亮一顆（全亮後重置回 `11111110B`）；`POP` 檢查 `SP != 30H` 後彈出復原畫面避免堆疊下溢；`RL` 整體向左旋轉一格。含雙層防彈跳與按鍵放開等待。 |
