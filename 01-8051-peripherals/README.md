# 8051 微處理器周邊介面與底層驅動實作

使用 **8051 組合語言** 與 **Keil C51** 實作一系列微處理器底層周邊驅動、硬體中斷管理、序列通訊與機電控制模組，涵蓋暫存器操作、時序控制、狀態機設計與軟硬體整合除錯。

---

## 開發環境與硬體平台
- **核心晶片**：AT89S51 / 8051 系列（12 MHz 石英震盪器，1 Machine Cycle = 1 µs）
- **開發工具**：Keil C51、8051 Assembler、PuTTY（序列埠終端機）
- **周邊模組**：七段顯示器、4×4 矩陣鍵盤、ADC0804、16×2 LCD、28BYJ-48 步進馬達（74LS04 + TIP102）、PC817 光耦合器 + S9013 + BS-102B 繼電器

---

## 核心實作模組

### 1. 顯示介面與輸入掃描（Assembly）
- **動態掃描與防殘影（七段顯示器）**：以 `MOVC A, @A+DPTR` 查表驅動共陽極顯示器，實作視覺暫留動態掃描與字元平滑跑馬燈（切換位元前先全暗防殘影）。
- **矩陣鍵盤掃描與邏輯運算**：實作 4×4 Active-Low 行列掃描、25 ms 軟體防彈跳（Debounce）與放開等待防連發機制；結合顯示器完成視覺化位元 `AND` / `OR` / `NOT` 運算（針對共陽極低態點亮特性，以 `ORL` 達成交集、`ANL` 達成聯集）。
- **堆疊（Stack）狀態保存**：透過初始化 `SP` 與 `PUSH`/`POP` 將 P2 埠（`0xA0`）燈號狀態壓入堆疊，支援歷史狀態依序復原與空堆疊防護。

### 2. 硬體中斷與計時排程（Assembly & C51）
- **外部中斷（INT0 / INT1）與現場保護**：實作負緣觸發與低準位觸發切換；ISR 內完整保存 `PSW`/`ACC`，並透過 `RS0` 切換 **Register Bank 1** 避免覆蓋主程式暫存器。完成 5 段變速乒乓跑馬燈（含 `CLR IE0/IE1` 雜訊防護）。
- **Timer 0 中斷與非阻塞狀態機**：比較阻塞式 `delay` 與 **Timer 0 Mode 2（8-bit 自動重載）** 精準度差異；實作 `IDLE` / `TIMING` / `BLINK` 狀態機，搭配 1 ms tick 與 200 ms 非阻塞防彈跳，依兩次按鍵間隔自動控制 LED 閃爍週期。

### 3. 通訊協定與感測轉換（C51）
- **UART 序列埠通訊與終端機密碼鎖**：配置 Mode 1（1200 bps, `8N1`, `TH1=TL1=0xE6`），分別完成 **Polling** 與 **Interrupt（`interrupt 4`）** 收發架構。進階實作 9 碼密碼鎖，支援 `*` 隱蔽回顯、`Backspace` 同步退格擦除、滿碼自動比對與狀態切換。
- **ADC0804 數位電壓表**：以 Polling（`INTR`）與外部中斷 `INT0` 兩種交握方式讀取 8-bit 數位值。進階實作自動/手動雙模式電壓表（UART 4800 bps, `SMOD=1`）：自動模式每 50 ms 取樣（Timer 0 Mode 1）、手動模式按鍵觸發，透過 `\r` 同行覆蓋更新電壓（`0.000–4.980 V`）並以 LED 顯示 9 段電壓條。

### 4. LCD 自訂字元與機電控制（C51）
- **16×2 LCD 與 CGRAM 進度條**：驅動 HD44780 相容 8-bit LCD，將 5 種欄寬圖案寫入 **CGRAM（字元碼 1–5）**，結合 Timer 0 週期性偵測按鍵輸入，動態繪製 80 欄平滑百分比進度條。
- **步進馬達精準控制與發聲**：利用 `Timer 0` 達成微秒級（`wait_us`）脈衝計時，實作 **1 相驅動（順時針）** 與 **2 相驅動（逆時針）** 切換（2048 步/圈）；進階利用步進頻率（$T = 1/f$）精準控制馬達播放 **C4–C5 八度音階**，跨音符保持相位連續並於結束後斷電防過熱。
- **光耦合器與繼電器隔離控制**：透過 `P2.0` → `PC817` 光耦隔離 → `S9013` NPN 驅動 `BS-102B`（5VDC）繼電器控制外部負載週期性切換。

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

---

## 核心技術關鍵字
- **語言**：8051 Assembly、Keil C51（`volatile`、`bit`、`code` 關鍵字、ISR 撰寫）
- **除錯與時序**：防殘影、機械防彈跳（軟體/非阻塞計時）、中斷旗標清除、共陽極邏輯反相、Timer 自動重載、精準微秒延遲
- **介面與協定**：UART（Polling / Interrupt）、ADC 交握控制、8-bit Parallel LCD + CGRAM、GPIO 矩陣掃描
