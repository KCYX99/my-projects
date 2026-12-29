# BeagleBone Black 嵌入式 Linux 系統建置與驅動開發

於 Ubuntu Linux 開發環境建置 ARM 交叉編譯工具鏈，從零完成 **BeagleBone Black**（AM335x）開發板之多階段開機引導（U-Boot）、Linux 核心編譯與設備樹（Device Tree）部署、BusyBox 根檔案系統建置，以及動態與靜態字元裝置驅動程式（Character Device Driver）開發與整合除錯。

---

## 開發環境與硬體平台
- **目標硬體**：BeagleBone Black（ARM Cortex-A8，TI AM335x）
- **主機環境**：Ubuntu 22.04 LTS（x86-64 Host）
- **開發與除錯工具**：`arm-linux-gnueabi-gcc`（GCC 11）、`u-boot-tools`（`mkimage`）、`c-kermit`（UART 序列埠終端機，115200 bps）、`sparse`（核心靜態檢查）、Git

---

## 核心實作模組

### 1. 多階段 Bootloader 移植與 SD 卡部署（U-Boot）
- **交叉編譯環境與儲存規劃**：部署 `arm-linux-gnueabi`（GCC 11）交叉編譯工具鏈，建立 Host 編譯、Target 執行的跨平台開發流程；於 Linux 使用 `fdisk`、`mkfs.vfat` 與 `mkfs.ext4` 規劃雙分割區架構（啟用開機旗標之 FAT32 `boot` 區與 ext4 `rootfs` 區）。
- **三階段開機引導與版本相容性修補**：取得 U-Boot（`v2015.07`）原始碼，針對 GCC 11 編譯環境手動補齊 `compiler-gcc11.h` 標頭檔後交叉編譯產出 **MLO（SPL）** 與 **u-boot.img**，克服處理器內部 RAM 容量限制（ROM Code → MLO → U-Boot）；透過 `c-kermit` 序列埠連線驗證成功進入 U-Boot 命令列。

### 2. Linux Kernel 客製化編譯與 Device Tree 啟動設定
- **核心映像檔與設備樹編譯**：取得 BeagleBone Linux Kernel（`5.10`）原始碼，載入 `bb.org_defconfig` 組態並處理 SELinux 組態衝突，交叉編譯產出指定載入位址（`0x80008000`）的 `uImage` 與硬體描述檔 Device Tree Blob（`am335x-boneblack.dtb`）。
- **自動化開機腳本**：撰寫 `boot.cmd` 設定核心啟動參數 `bootargs`（指定序列埠主控台 `ttyS0,115200`、根檔案系統 `mmcblk0p2` 及初始程序 `/linuxrc`），透過 `fatload` 載入 `uImage` 與 `.dtb` 並以 `bootm` 啟動，最後使用 `mkimage` 封裝為 `boot.scr` 完成自動化開機流程。

### 3. BusyBox 客製化 Root File System 建置
- **靜態連結 BusyBox 編譯**：取得 BusyBox（`1_35_stable`）原始碼，透過 `menuconfig` 啟用 **Static Binary（no shared libs）** 並指定 `arm-linux-gnueabi-` 交叉編譯產出系統指令集與 `/linuxrc` 連結。
- **系統初始化與裝置節點配置**：手動建立標準 Linux 目錄樹（`/dev`、`/etc`、`/proc`、`/sys`、`/tmp`、`/lib`）並以 `mknod` 建立 `console`（`5, 1`）與 `null`（`1, 3`）裝置節點；撰寫 `/etc/inittab`、`/etc/init.d/rcS` 開機腳本、`/etc/fstab`（掛載 `proc`、`ramfs`、`sysfs`）及 `passwd` / `group` 帳戶權限檔，完成可獨立開機的輕量級根檔案系統。

### 4. Linux 核心模組與字元裝置驅動開發（LKM & Device Driver）
- **核心模組（LKM）開發與靜態檢查**：撰寫基礎核心模組（`module_init` / `module_exit`、`printk`、`MODULE_LICENSE("GPL")`）與外部 `Makefile`，搭配 `sparse`（`C=2`）進行靜態程式碼檢查，並於開發板透過 `insmod`、`lsmod`、`rmmod` 動態載入與卸載 `.ko` 模組。
- **User / Kernel Space 字元裝置驅動實作**：實作 `demo_driver.c` 註冊字元裝置（Major Number `60`），透過 `file_operations` 映射 `open`、`read`、`write`、`unlocked_ioctl` 與 `release` 系統呼叫，並利用 `copy_from_user()` 與 `copy_to_user()` 確保核心與使用者空間的記憶體安全搬移；搭配靜態編譯的 `user_application.c` 與 `mknod /dev/demo c 60 0`，驗證裝置讀寫及 `ioctl` 字串反轉控制功能。
- **Built-in 靜態驅動整合**：將驅動程式整合至核心原始碼樹（`drivers/char/`），修改 `Kconfig` 與 `Makefile` 並於 `menuconfig` 將驅動編譯為核心內建模組，重新編譯 `uImage` 驗證開機自動註冊機制。

---

> **注意**：本目錄**不包含**體積龐大的完整第三方原始碼樹（`u-boot/`、`linux/`、`busybox/`），僅收錄自寫程式碼、開機腳本、系統組態檔、核心修補/設定紀錄與建置說明文件。

---

## 完整開機流程架構圖

```text
Stage 1: ROM Code (IPL)
  └─ 讀取 SD 卡 FAT32 (boot 分割區) 載入 MLO
Stage 2: MLO / SPL (內部 SRAM < 128 KB)
  └─ 初始化 DDR3 記憶體與時脈，載入 u-boot.img
Stage 3: U-Boot (u-boot.img) + boot.scr
  └─ 設定 bootargs (ttyS0,115200 / root=/dev/mmcblk0p2 / init=/linuxrc)
  └─ fatload uImage (0x80008000) 與 am335x-boneblack.dtb (0x80f00000) → bootm
Stage 4: Linux Kernel 5.10 + Device Tree
  └─ 解析 .dtb、掛載 ext4 RootFS、啟動 /linuxrc
Stage 5: BusyBox RootFS (Init & User Space)
  └─ /etc/inittab → /etc/init.d/rcS → /etc/fstab (proc/ramfs/sysfs) → /bin/sh
```

---

## 模組快速導覽

| 目錄 | 對應主題 | 說明 |
| :--- | :--- | :--- |
| [`01_linux_basics/`](./01_linux_basics/) | 基礎環境與交叉編譯 | 多檔案模組化 C 與 Makefile、Bash 指令 `bmi`、ARM/x86 交叉編譯驗證 |
| [`02_bootloader/`](./02_bootloader/) | U-Boot 移植與分割 | GCC 11 修補標頭檔 `compiler-gcc11.h`、SD 卡雙分割規劃、`MLO` 與 `u-boot.img` 建置 |
| [`03_kernel/`](./03_kernel/) | Linux Kernel 5.10 | `bb.org_defconfig`、關閉 SELinux、`uImage`/`dtbs` 編譯與 `boot.cmd` / `boot.scr` 封裝 |
| [`04_rootfs/`](./04_rootfs/) | BusyBox RootFS | 靜態編譯 BusyBox `1_35_stable`、`etc/` 初始化設定檔與 `console`/`null` 節點建立 |
| [`05_device_drivers/`](./05_device_drivers/) | LKM 與字元裝置驅動 | `hello_module`（含 `sparse` 檢查）、`char_demo_driver` 互動測試、Built-in 整合修補紀錄 |

---

## 核心技術關鍵字
- **工具鏈與除錯**：C、GNU Toolchain（`arm-linux-gnueabi-gcc`、`make`）、`mkimage`、`c-kermit`、`sparse`、Git
- **系統建置與開機**：U-Boot（SPL / MLO）、Linux Kernel 5.10（`uImage`、`menuconfig`）、Device Tree（`.dtb`）、BusyBox RootFS（`inittab`、`fstab`、`rcS`）
- **核心與驅動開發**：Linux Kernel Module（`insmod` / `rmmod` / `lsmod`）、Character Device Driver（`file_operations`、`ioctl`、Major/Minor Number、`mknod`）、User/Kernel Space 記憶體隔離（`copy_from_user` / `copy_to_user`）、Built-in 靜態驅動整合
