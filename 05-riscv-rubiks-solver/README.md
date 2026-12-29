# RISC-V 組合語言魔術方塊求解器與 MMIO 視覺化

於純 **RV32I** 架構（無硬體乘除法指令 `M` extension）與 **128 KiB** 靜態記憶體限制下，設計並實作非遞迴 **IDA\*** 魔術方塊（2×2×2）求解器。透過群論狀態壓縮、查表轉移架構、微架構友善 C 語言重構與組合語言暫存器配置最佳化，將最差情況（Distance-11）執行指令數壓制在 **1,412 萬條**以內，並於 Ripes 模擬器整合 LED Matrix MMIO 視覺化。

---

## 開發環境與平台限制
- **目標架構**：RISC-V 32-bit（RV32I，無硬體 `mul` / `div` / `rem`）
- **模擬與驗證工具**：Ripes Simulator（`RV32_ISS` 與 `5-stage` 管線處理器）、`riscv64-unknown-elf-gcc`
- **硬體資源限制**：靜態資料記憶體上限 **128 KiB**、退役指令數上限 **5 × 10⁷**、禁止遞迴呼叫

---

## 核心實作模組

### 1. 狀態空間建模與記憶體－時間權衡（Algorithm & Memory Trade-off）
- **群論狀態壓縮**：固定單一角塊（消除 24 種旋轉對稱）後，將剩餘 7 個可動角塊編碼為 **排列（7! = 5,040）× 方向（3⁶ = 729）= 3,674,160** 個合法狀態，並滿足模 3 方向不變量（`Σoᵢ ≡ 0 mod 3`）。
- **捨棄 BFS 與動態佇列**：實測 Ripes 稀疏記憶體模型（`unordered_map`）膨脹率達 **148 host-bytes / guest-byte**，傳統 BFS（17.55 MiB）會直接爆記憶體且建表耗時約 10⁹ 條指令；故改採空間複雜度 `O(D)` 之**非遞迴 IDA\***（於 `.bss` 配置固定長度 12 之靜態堆疊）。
- **架構轉向（Transition Tables）**：經實測評估，原本規劃的 4-bit Nibble-Packed Combined PDB（74.75 KiB）雖能減少節點，但解包與動態狀態轉移開銷過高；最終將 128 KiB 預算配置為 **O(1) 查表轉移架構**（總計約 **109.5 KiB**）：
  - Permutation Transition Table：`≈ 90.7 KiB`
  - Orientation Transition Table：`≈ 13.1 KiB`
  - Independent PDBs（Permutation & Orientation）：`≈ 5.7 KiB`

### 2. 微架構友善 C 語言最佳化（Microarchitecture-Friendly C）
- **消除軟體乘除法**：利用 `if (sum >= 3) sum -= 3;` 取代 `% 3`；以 9-byte 查表 `MOVE_TO_FACE[m]` 取代 `m / 3`；以 **Shift-Add（`(perm << 3) + perm + m`）** 取代二維陣列 `perm * 9 + m` 索引乘法，避免觸發軟體 `__mulsi3` / `__divsi3`。
- **無分支（Branchless）計算**：以算術右移 `srai` 產生符號遮罩（`mask = diff >> 31`）實作 `max(h_p, h_o)`，以固定 4 條指令消除管線處理器上不可預測分支造成的 Flush Penalty。
- **全領域正確性驗證（Host）**：通過可採納性（`h(s) ≤ h*(s)`）、表格完整性與全狀態空間搜尋驗證（成功求解全部 **3,674,160** 個狀態，最長步數 11，Host x86-64 耗時 319.627 秒）。

### 3. RV32I 組合語言與管線最佳化
- **暫存器釘選（Register Pinning）與零堆疊開銷**：將 4 張核心表格基底位址常駐於 Callee-Saved 暫存器（`s0`–`s3`），並將搜尋指標與深度上限綁定於 `s4`–`s11`，消除內層 DFS 迴圈中的 `lw`/`sw` 堆疊存取與函式呼叫框架開銷。
- **MMIO 視覺化與隔離**：依據公式 `Base + (y × Width + x) × 4` 與 Ripes 內建符號（`LED_MATRIX_0_BASE`）驅動 35×25 LED Matrix；並以 `.equ RENDER, 0` 搭配 `beqz` 隔離 GUI 繪圖流程，兼顧純 CLI 基準測試效能與展示需求。
- **自動驗證與管線分析**：於 `_start` 內建自驗測試套件，求解完成後將步序代回轉移表驗證是否歸零（`0, 0`）；並追蹤 5-stage 管線中 `slli` / `add` / `lhu` 的 **EX-to-EX Forwarding** 與控制訊號行為。

---

## 效能與程式碼體積對比（RV32I 組合語言 vs. GCC `-O2`）

| 測試項目 / 指標 | GCC `-O2` 參考 | RV32I 組合語言實作 | 改善幅度 |
| :--- | :---: | :---: | :---: |
| **`.text` 程式碼體積 (Bytes)** | `110,475` | **`91,460`** | **↓ 17.21%** |
| **Solved State (指令數)** | `~340` | **`24`** | **↓ >90%** |
| **Short Scramble (指令數)** | `~5,200` | **`210`** | **↓ >90%** |
| **Distance-11 Vector (獨立測試)** | `986,364,019` (DNF) | **`14,125,104`** | **↓ >98.5%** |
| **完整 3-Test Suite (循序測試)** | Timeout / Crash | **`14,125,338`** | **Pass (< 50M)** |

---

## 目錄結構與個人實作範圍

本專案以課程提供的 `minirubik` C99 BFS 範本為起點，重新設計為適用於 RV32I（128 KiB 靜態記憶體限制）的非遞迴 **IDA\*** 求解器與手寫組合語言版本：

| 類別 | 檔案（位於 [`./minirubik/`](./minirubik/)） | 說明 |
| :--- | :--- | :--- |
| **個人實作 / 最佳化** | `solver.c`、`build_pdb.c`、`pdb.h`、`solver.s`、`solver_O2_reference.s`、`Makefile` | 轉移表與 PDB 生成、無分支／Shift-Add C 重構、手寫 RV32I 組合語言與 LED Matrix MMIO 視覺化、雙模式編譯（CLI / `-DBARE_METAL`） |
| **課程原始範本 / 參考** | `solver_origin.c`、`mini.c`、`gate_test.c`、`tests/`、`README.md`、`report.md`、`LICENSE` | 原始 C99 BFS 參考實作、驗證測資與 MIT 授權（Copyright © 2026 NCKU） |

### 建置與執行方式
```bash
cd minirubik
make table         # [Host] 產生 pdb.h
make test          # [Host] 執行全領域測試
make host-run      # [Host] 以 CLI 模式編譯並執行 solver.c
make rv-run        # [QEMU] 交叉編譯並於 qemu-riscv32 執行
make asm-baremetal # [RV32I] 以 -DBARE_METAL 產生 Ripes 裸機參考組語
```
> 若要於 **Ripes** 模擬器直接展示手寫最佳化版與 LED Matrix 視覺化，請直接載入 [`minirubik/solver.s`](./minirubik/solver.s)（檔案頂端 `.equ RENDER, 1` 可切換繪圖／純效能測試模式）。

---

## 核心技術關鍵字
- **架構與語言**：RISC-V（RV32I Assembly）、C、Bare-Metal 開發、5-stage Pipeline（EX-to-EX Forwarding / Hazard Mitigation）
- **演算法與最佳化**：Non-recursive IDA\*、Pattern Database（PDB）、Transition Table、Branchless Arithmetic、Shift-Add Elimination、Register Pinning
- **硬體與驗證**：Ripes Simulator、MMIO（LED Matrix）、Memory Budget Analysis（< 128 KiB）
