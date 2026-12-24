# RISC-V 組合語言魔術方塊求解器與 MMIO 視覺化

以手寫 RISC-V 組合語言實作 IDA* 求解演算法，並在 Ripes 模擬器上透過記憶體映射 I/O（MMIO）驅動 LED Matrix 進行視覺化。

## 開發環境
- **架構**：RISC-V（32-bit）
- **工具**：Ripes Simulator、GCC Cross Compiler

## 實作亮點
- **組語演算法實作**：以手寫 RISC-V 組合語言完整實作 IDA* 搜尋演算法與狀態轉移邏輯。
- **MMIO 視覺化與編譯期開關**：透過 `RENDER` 組譯開關控制 LED Matrix 畫面更新，並針對渲染迴圈進行迴圈展開（Loop Unrolling）最佳化。

## 效能與程式碼體積分析
比較手寫組合語言與 `GCC -O2` 編譯輸出之記憶體佔用：

| 實作方式 | `.text` (Code Size) | `.data` | `.bss` |
| :--- | :---: | :---: | :---: |
| **Handwritten RISC-V Assembly** | **91,460 bytes** | 18,999 bytes | - |
| GCC `-O2` Output | 110,475 bytes | 36 bytes | 108 bytes |

- 手寫組語之程式碼體積（`.text`）較 `GCC -O2` 縮減約 **17.2%**。