# Lab 06：外部中斷（INT0 / INT1）與 5 段變速乒乓跑馬燈

- **開發語言**：8051 Assembly
- **核心晶片**：AT89S51 / 8051（12 MHz，1 機器週期 = 1 µs）

## 實驗目標與硬體規格

- **硬體接腳**：
  - `P2`：8 顆共陽極 LED（`0` 為亮、`1` 為暗）。
  - `P3.2`（`INT0`）：Basic 觸發跑馬燈模式；Advance 為 **加速**（最高 Level 5）。
  - `P3.3`（`INT1`）：Advance 為 **減速**（最低 Level 1）。
- **Basic 觸發比較**：分別設定 `SETB IT0`（負緣觸發）與 `CLR IT0`（低準位觸發），主迴圈維持 8 顆 LED 同步閃爍，觸發 `INT0` 後進入 ISR 跑 3 圈跑馬燈（24 次位移），結束後返回被打斷處繼續閃爍。
- **Advance 速度表**：每步延遲 = `N × DELAY_UNIT`（`DELAY_UNIT` ≈ `51 ms`），預設 **Level 3**，方向向左（`P2.0 → P2.7`），碰壁反彈。

| 速度等級 | 倍率 `N`（`SPEED_TABLE`） | 約略每步延遲 |
| :---: | :---: | :---: |
| Level 1（最慢） | `10` | ~0.51 s |
| Level 2 | `7` | ~0.36 s |
| Level 3（預設） | `4` | ~0.20 s |
| Level 4 | `2` | ~0.10 s |
| Level 5（最快） | `1` | ~0.05 s |

## 檔案說明

| 檔案 | 類型 | 功能與技術重點 |
| :--- | :---: | :--- |
| [basic1_int0_falling_edge.asm](./basic1_int0_falling_edge.asm) | Basic 1 | **INT0 負緣觸發（`SETB IT0`）**：ISR 內透過 `PUSH PSW`／`PUSH ACC` 備份現場並切換至 Register Bank 1（`SETB RS0`），保護主程式暫存器，完成 3 圈跑馬燈後 `POP` 復原並以 `RETI` 返回。 |
| [basic2_int0_low_level.asm](./basic2_int0_low_level.asm) | Basic 2 | **INT0 低準位觸發（`CLR IT0`）**：與 Basic 1 相同的 ISR 邏輯，差異在改為低準位觸發，用於觀察按住不放時持續觸發的特性。 |
| [advance_5speed_pingpong.asm](./advance_5speed_pingpong.asm) | Advance | **雙外部中斷 5 段變速乒乓跑馬燈**：以 RAM 配置 `SPEED (20H)`、`DIRECTION (21H)`、`LED_PAT (22H)`，透過 `MOVC` 查表調整延遲；ISR 內含防彈跳、等待放開，並手動清除 `IE0`／`IE1` 防止雜訊誤觸發。 |
