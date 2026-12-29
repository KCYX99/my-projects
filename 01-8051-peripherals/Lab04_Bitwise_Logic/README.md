# Lab 04：算術運算與七段顯示器位元邏輯運算

- **開發語言**：8051 Assembly
- **核心晶片**：AT89S51 / 8051（12 MHz）

## 實驗目標與硬體規格

- **Basic**：熟悉 8051 基礎算術指令（`ADD`、`SUBB`、`MUL AB`、`DIV AB`）與暫存器結果驗證。
- **Advance**：結合 4×4 矩陣鍵盤（`P2`，低電位掃描）與共陽極七段顯示器（`P1`），直接對顯示字型執行位元邏輯運算：
  - **按鍵定義**：`0`～`9` 為數字輸入、`A` = AND、`B` = OR、`C` = NOT、`E` = `=`（執行計算）；`D`、`F` 忽略。
  - **內部 RAM 配置**：`CURRENT_PAT (30H)` 存放運算元 1／結果、`OP2_PAT (31H)` 存放運算元 2、`OP_MODE (32H)` 記錄模式（`0`=無、`1`=AND、`2`=OR、`3`=NOT）。
  - **共陽極視覺邏輯對應**：因共陽極為 `0` 亮、`1` 暗：
    - 視覺 **AND**（交集：兩者皆亮才亮）→ 實作 `ORL A, OP2_PAT`
    - 視覺 **OR**（聯集：任一亮即亮）→ 實作 `ANL A, OP2_PAT`
    - 視覺 **NOT**（反相：含小數點 `DP` 皆反轉）→ 實作 `CPL A`

## 檔案說明

| 檔案 | 類型 | 功能與技術重點 |
| :--- | :---: | :--- |
| [basic_arithmetic.asm](./basic_arithmetic.asm) | Basic | **算式運算**：計算 `(32H - 6H) * 7H`（結果 `R6 = 01H`、`R7 = 34H`）與 `(64H + DH) / 6H`（商數 `A = 12H`、餘數 `B = 05H`），並修正原筆記中餘數的筆誤說明。 |
| [advance_7seg_logic_ops.asm](./advance_7seg_logic_ops.asm) | Advance | **七段顯示器 AND / OR / NOT 實作**：含 25 ms 防彈跳、等待按鍵放開（`WAIT_RELEASE`）避免連觸，並支援將結果存回 `CURRENT_PAT` 以進行連續運算。 |
