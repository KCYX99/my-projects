# BeagleBone Black Linux Bring-Up (`beaglebone-black-linux-bringup`)

記錄從零建置 **BeagleBone Black（ARM AM335x）** 嵌入式 Linux 系統的完整流程，涵蓋交叉編譯環境、U-Boot 多階段開機引導、Linux Kernel 5.10 與 Device Tree 編譯、BusyBox 靜態根檔案系統，以及動態/靜態字元裝置驅動程式開發。

> **注意**：本 Repository **不包含** 體積龐大的完整第三方原始碼樹（`u-boot/`、`linux/`、`busybox/`），僅收錄自寫程式碼、開機腳本、系統組態檔、核心修補/設定紀錄與建置說明文件。

---

## 一、 目標硬體與開發環境

| 項目 | 規格 / 版本 |
| :--- | :--- |
| 目標開發板 | BeagleBone Black（TI AM335x, ARM Cortex-A8） |
| Host 作業系統 | VMware Workstation + Ubuntu 22.04 LTS（x86-64） |
| Host 編譯器與編輯器 | GCC 11.4.0、Vim 8.2 |
| Cross Toolchain | `gcc-arm-linux-gnueabi`（前綴 `arm-linux-gnueabi-`） |
| 儲存媒體規劃 | 雙分割區 SD 卡（`boot` FAT32 開機旗標 + `rootfs` ext4） |
| 序列埠工具與參數 | `c-kermit`（`/dev/ttyUSB0`，`115200 bps`） |

---

## 二、 完整開機流程架構圖

```text
+----------------------------------------------------------------------+
|  Stage 1: ROM Code (IPL)                                             |
|  - 燒錄於 AM335x 晶片內部唯讀記憶體                                  |
|  - 初始化基礎硬體並讀取 SD 卡 FAT32 (boot 分割區) 載入 MLO           |
+----------------------------------+-----------------------------------+
                                   |
                                   v
+----------------------------------------------------------------------+
|  Stage 2: MLO / SPL (Secondary Program Loader)                       |
|  - 載入於內部 SRAM (< 128 KB)                                        |
|  - 初始化外部 DDR3 記憶體與時脈                                      |
|  - 載入完整版 u-boot.img (> 400 KB) 至 DDR3                          |
+----------------------------------+-----------------------------------+
                                   |
                                   v
+----------------------------------------------------------------------+
|  Stage 3: U-Boot (u-boot.img) + boot.scr                             |
|  - 執行 boot.scr 設定 bootargs:                                      |
|    console=ttyS0,115200 root=/dev/mmcblk0p2 rw init=/linuxrc         |
|  - fatload mmc 0:1 0x80008000 uImage                                 |
|  - fatload mmc 0:1 0x80f00000 am335x-boneblack.dtb                   |
|  - bootm 0x80008000 - 0x80f00000                                     |
+----------------------------------+-----------------------------------+
                                   |
                                   v
+----------------------------------------------------------------------+
|  Stage 4: Linux Kernel 5.10 + Device Tree                            |
|  - 解析 am335x-boneblack.dtb 硬體描述                                |
|  - 掛載根檔案系統 (/dev/mmcblk0p2, ext4)                             |
|  - 啟動 /linuxrc (BusyBox init)                                      |
+----------------------------------+-----------------------------------+
                                   |
                                   v
+----------------------------------------------------------------------+
|  Stage 5: BusyBox RootFS (Init & User Space)                         |
|  - 讀取 /etc/inittab -> 執行 /etc/init.d/rcS (/bin/mount -a)         |
|  - 依 /etc/fstab 掛載 proc (/proc)、ramfs (/tmp)、sysfs (/sys)       |
|  - console::askfirst:-/bin/sh 開啟互動式 Shell                       |
+----------------------------------------------------------------------+
```

---

## 三、 環境建置前置需求

在 Ubuntu 22.04 LTS Host 端安裝必要套件：

```bash
sudo apt update
sudo apt install -y \
    build-essential \
    gcc-arm-linux-gnueabi \
    u-boot-tools \
    bison flex libssl-dev libncurses5-dev \
    bc sparse c-kermit git vim
```

序列埠連線設定（`~/.kermrc` 參考）：

```text
set line /dev/ttyUSB0
set speed 115200
set carrier-watch off
set handshake none
set flow-control none
robust
set file type bin
set file name lit
set rec pack 1000
set send pack 1000
set window 5
connect
```

---

## 四、 模組快速導覽

| 目錄 | 對應章節 / 主題 | 說明 |
| :--- | :--- | :--- |
| [`01_linux_basics/`](01_linux_basics/) | CH2–CH4/CH5 基礎環境 | 多檔案模組化 C 與 Makefile、全域 Bash 指令 `bmi`、ARM/x86 交叉編譯驗證 |
| [`02_bootloader/`](02_bootloader/) | U-Boot 移植與分割 | GCC 11 修補標頭檔 `compiler-gcc11.h`、SD 卡雙分割規劃、`MLO` 與 `u-boot.img` 建置 |
| [`03_kernel/`](03_kernel/) | Linux Kernel 5.10 | `bb.org_defconfig`、關閉 SELinux、`uImage`/`dtbs` 編譯與 `boot.cmd` / `boot.scr` 封裝 |
| [`04_rootfs/`](04_rootfs/) | CH7 BusyBox RootFS | 靜態編譯 BusyBox `1_35_stable`、`etc/` 初始化設定檔與 `console`/`null` 節點建立 |
| [`05_device_drivers/`](05_device_drivers/) | LKM 與字元裝置驅動 | `hello_module`（含 `sparse` 檢查）、`char_demo_driver` 互動測試、靜態編譯進核心修補紀錄 |
| [`docs/`](docs/) | 驗證紀錄與截圖 | 手動放置結報 PNG 截圖與序列埠開機 log 紀錄 |

---

