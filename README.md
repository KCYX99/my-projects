# My Projects

嵌入式系統、微處理器控制、平行運算與底層架構的實作專案整理。  
目前就讀於 **國立成功大學工程科學研究所（資訊工程組）**，預計於 **2027 年 8 月** 畢業。

---

## 專案總覽

| # | 專案名稱 | 核心技術 / 平台 | 重點摘要 |
| :---: | :--- | :--- | :--- |
| 01 | [8051 微處理器周邊介面與底層驅動實作](./01-8051-peripherals/) | `8051 Assembly` `Keil C51` `UART` `Timer` `ADC0804` | 實作七段顯示器/矩陣鍵盤掃描、外部與 Timer 中斷、UART 序列埠密碼鎖、ADC 電壓表、LCD CGRAM 進度條與步進馬達/繼電器控制。 |
| 02 | [Jetson Nano 智慧離座防盜系統](./02-jetson-nano-antitheft/) | `Python` `Jetson Nano` `GPIO` `I2C` `CV` | 結合影像偵測與密碼鎖狀態機（`IDLE` / `Arming` / `Guarding` / `Alarm`），完成感測器整合與硬體除錯。 |
| 03 | [BeagleBone Black 嵌入式 Linux 系統建置與驅動開發](./03-bbb-embedded-linux-bsp/) | `C` `U-Boot` `Linux Kernel` `Device Tree` `BusyBox` | 從零移植 U-Boot（SPL/MLO）、編譯 Linux 5.10 核心與 `.dtb`，建置 BusyBox RootFS 並實作動態/靜態字元裝置驅動（`ioctl`）。 |
| 04 | [超音速流場模擬與 CPU / GPU 平行加速（OpenMP & CUDA）](./04-parallel-cfd-openmp-cuda/) | `C` `OpenMP` `CUDA` `cuRAND` `Python` | 實作 Mach 3 粒子通量法求解器，OpenMP（`__thread` + `rand_r`）8 執行緒加速 **7.45×**，CUDA（`atomicCAS` 自定義 `atomicMinFloat`）於 RTX 2080S 達 **265×** 加速。 |
| 05 | [RISC-V 組合語言魔術方塊求解器與 MMIO 視覺化](./05-riscv-rubiks-solver/) | `RISC-V Assembly` `IDA*` `MMIO` | 以 RV32I 組語實作非遞迴求解器與 LED Matrix 視覺化，程式碼體積較 `GCC -O2` 縮減約 17.2%。 |

---

## 技術棧
- **語言**：C / C++、Python、8051 Assembly、RISC-V Assembly
- **平台與系統**：Linux（Kernel / Driver / BusyBox / U-Boot）、BeagleBone Black、Jetson Nano、8051、CUDA（GPU）、OpenMP
- **周邊與協定**：UART、I2C、GPIO、Timer / External Interrupt、ADC、Device Tree、MMIO

---

## 聯絡方式
- **Name**：許凱丞
- **Email**：derrick021014@gmail.com
