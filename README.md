# 許凱丞｜嵌入式系統與底層軟體專案

國立成功大學工程科學研究所（資訊工程組）碩士生，預計 2027 年 8 月畢業。
這裡整理我在 MCU 韌體、嵌入式 Linux、組合語言與平行運算方面的實作。

## 專案

| 專案 | 內容 | 使用技術 |
| :--- | :--- | :--- |
| [BeagleBone Black 嵌入式 Linux](./03-bbb-embedded-linux-bsp/) | 編譯 U-Boot、Linux 5.10 與 BusyBox，從 SD 卡開機到 shell，並撰寫字元裝置驅動 | C、U-Boot、Linux Kernel、BusyBox |
| [RISC-V 2×2×2 魔術方塊求解器](./05-riscv-rubiks-solver/) | 在 RV32I、128 KiB 記憶體與不可遞迴的限制下，以 C 與組合語言實作 IDA\* 求解器；C 版已驗證全部 3,674,160 個狀態 | RISC-V Assembly、C、Ripes |
| [8051 周邊驅動實作](./01-8051-peripherals/) | 11 個 Lab，涵蓋鍵盤掃描、中斷、Timer、UART、ADC、LCD、步進馬達與繼電器 | 8051 Assembly、Keil C51 |
| [Jetson Nano 桌面防盜系統](./02-jetson-nano-antitheft/) | 以 YOLOv7-tiny 偵測桌面物品，被取走時觸發蜂鳴器、LED 與手機推播 | Python、YOLOv7、GPIO、I2C |
| [超音速流場模擬平行化](./04-parallel-cfd-openmp-cuda/) | 將同一個 CFD 求解器分別以單核 C、OpenMP 與 CUDA 實作並比較；RTX 2080 SUPER 的速度約為 8 執行緒 OpenMP 的 34.5 倍 | C、OpenMP、CUDA |

| 防盜系統：物品遺失推播 | CUDA 版流場密度圖 |
| :---: | :---: |
| <img src="./02-jetson-nano-antitheft/item_missing_alert.jpg" alt="物品遺失推播畫面" height="260" /> | <img src="./04-parallel-cfd-openmp-cuda/density.png" alt="Mach 3 前向台階流場密度圖" width="520" /> |

## 技術

- 語言：C、Python、8051 Assembly、RISC-V Assembly
- 嵌入式：8051、BeagleBone Black、Jetson Nano、Linux 核心模組與字元裝置驅動
- 周邊與介面：GPIO、Timer、外部中斷、UART、I2C、ADC
- 平行運算：OpenMP、CUDA

## 聯絡方式

許凱丞｜derrick021014@gmail.com
