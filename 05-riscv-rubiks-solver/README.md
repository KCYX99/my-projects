# RISC-V 2×2×2 魔術方塊求解器

在 RV32I（沒有乘除法指令）上求出 2×2×2 魔術方塊的最短解，先以 C 實作，再改寫成組合語言，在 Ripes 模擬器上執行。

課程限制：靜態資料不超過 128 KiB、執行指令數不超過 5,000 萬、不可使用遞迴。

## 做法

**狀態表示**
固定一個角塊後，其餘 7 個角塊共有 7! × 3⁶ = 3,674,160 個狀態。排列與方向分開編號，每次轉動各查一次表即可得到新狀態。

**以 IDA\* 取代 BFS**
課程範本使用 BFS，記錄整個狀態空間約需 17.5 MiB，遠超過 128 KiB。改用 IDA\* 後，搜尋時只需要深度 12 的固定堆疊，並以迴圈取代遞迴。啟發函數取排列與方向兩張 pattern database 的較大值。

**記憶體分配**

| 資料 | 大小 |
| :--- | ---: |
| 排列轉移表（5,040 × 9 × 2 bytes） | 88.6 KiB |
| 方向轉移表（729 × 9 × 2 bytes） | 12.8 KiB |
| 兩張 pattern database | 5.6 KiB |
| 合計 | 107.0 KiB |

曾評估以 4-bit 壓縮 pattern database，但每次讀取都要解包，因此改用可直接索引的表格。

**針對 RV32I 的調整**
- 乘以 9 改為位移加法，除以 3 改為查表，避免呼叫軟體乘除法。
- 以算術右移產生遮罩計算 `max()`，減少一個難以預測的分支。
- 組合語言版將各表格與堆疊陣列的位址固定放在暫存器，迴圈內不必重複載入。

## 驗證與結果

- 以與 `solver.c` 相同的搜尋演算法求解全部 3,674,160 個狀態，皆得到不超過 11 步的解，最長為 11 步（`make test`）。
- 組合語言版執行三組測試，解出後會把步驟套回初始狀態，確認方塊已還原。三組共執行約 1,413 萬個指令，低於 5,000 萬的限制。

以課程指定的 Distance-11 測資，比較手寫組合語言與 GCC 的輸出：

| 版本 | 執行指令數 | 搜尋函式大小 |
| :--- | ---: | ---: |
| 手寫組合語言（`solver.s`） | 13,141,427 | 552 bytes |
| GCC `-O2` 參考輸出（`solver_O2_reference.s`） | 13,725,712 | 492 bytes |
| `solver.c`，GCC 13.2 `-O2` | 12,399,992 | 480 bytes |

手寫版與編譯器的結果在同一個量級：指令數比參考輸出少約 4%，比 GCC 13.2 多約 6%，程式碼則略大。能符合限制，主要是靠演算法與資料配置，而不是指令層級的微調。

<sub>指令數以 `qemu-riscv32` 逐指令計數，手寫版關閉繪圖（`RENDER = 0`），並包含驗證解答的少量指令。搜尋函式指 `bounded_dfs`，不含資料表。</sub>

## 檔案

程式位於 [`minirubik/`](./minirubik/)，以課程提供的 C99 BFS 範本為起點。

| 類別 | 檔案 |
| :--- | :--- |
| 個人實作 | `solver.c`、`solver.s`、`build_pdb.c`、`gate_test.c`（全狀態驗證）、`Makefile` |
| 工具產生 | `pdb.h`（由 `build_pdb.c` 產生）、`solver_O2_reference.s`（GCC 輸出，供比較） |
| 課程提供 | `solver_origin.c`、`mini.c`、`tests/`、`README.md`、`report.md`、`LICENSE` |

`minirubik/README.md` 與 `report.md` 說明的是課程原始的 BFS 範本，其中的 `make check`、`make prove` 不適用於這裡的 Makefile。

## 執行

```bash
cd minirubik
make host-run      # 在 PC 上編譯並求解一組測資
make test          # 驗證全部狀態，需要數分鐘
make rv-run        # 交叉編譯，以 qemu-riscv32 執行
make asm-baremetal # 產生裸機版組合語言
```

在 Ripes 中可直接載入 `solver.s`。`RENDER` 設為 1 時，每組測試通過後會在 35×25 的 LED Matrix 畫出還原後的展開圖，需先在 Ripes 加入 LED Matrix；設為 0 則不繪圖。
