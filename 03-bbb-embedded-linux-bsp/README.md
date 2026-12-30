# BeagleBone Black 嵌入式 Linux 系統建置與驅動開發

在 BeagleBone Black（TI AM335x，Cortex-A8）上，自行編譯 bootloader、kernel 與 root filesystem，做成可開機的 SD 卡，並撰寫字元裝置驅動。目的是實際走過一次嵌入式 Linux 從上電到 user space 的流程。

U-Boot、Linux 與 BusyBox 都使用官方原始碼與現成的板級設定，本 repo 只收錄自己撰寫的程式、設定檔、相容性修補與建置步驟。

## 開機流程

```text
ROM Code
  └─ 從 SD 卡 FAT32 分割區載入 MLO
MLO（SPL，在內部 SRAM 執行）
  └─ 初始化 DDR3，載入 u-boot.img
U-Boot
  └─ 執行 boot.scr：設定 bootargs，載入 uImage 與 am335x-boneblack.dtb
Linux 5.10
  └─ 掛載 ext4 rootfs，執行 /linuxrc
BusyBox init
  └─ /etc/inittab → rcS → mount -a → shell
```

## 實作內容

| 目錄 | 內容 |
| :--- | :--- |
| [`01_linux_basics`](./01_linux_basics/) | Makefile、shell script 與交叉編譯練習 |
| [`02_bootloader`](./02_bootloader/) | 以 `am335x_boneblack_defconfig` 編譯 U-Boot v2015.07，並補上 GCC 11 所需的 `compiler-gcc11.h`；規劃 SD 卡分割區 |
| [`03_kernel`](./03_kernel/) | 以 `bb.org_defconfig` 編譯 Linux 5.10 與 device tree，關閉 SELinux；撰寫 `boot.cmd` 並封裝成 `boot.scr` |
| [`04_rootfs`](./04_rootfs/) | 靜態編譯 BusyBox 1.35，建立目錄、裝置節點與 `/etc` 設定檔 |
| [`05_device_drivers`](./05_device_drivers/) | 核心模組與字元裝置驅動 |

## 字元裝置驅動

[`demo_driver.c`](./05_device_drivers/char_demo_driver/demo_driver.c) 註冊 major number 60 的字元裝置，實作 `open`、`read`、`write`、`unlocked_ioctl` 與 `release`，其中 `ioctl` 會反轉驅動內的字串。

- 以 `copy_from_user()` / `copy_to_user()` 在 user space 與 kernel space 之間傳遞資料。
- 搭配 [`user_application.c`](./05_device_drivers/char_demo_driver/user_application.c) 在板子上測試讀寫與 `ioctl`。
- 分別以外部模組（`insmod`）與編入 kernel（修改 `Kconfig`、`Makefile`）兩種方式載入，步驟見 [`builtin_kernel_patch`](./05_device_drivers/builtin_kernel_patch/)。

## 開發環境

Ubuntu 22.04、`arm-linux-gnueabi-gcc` 11、`mkimage`、C-Kermit（115200 bps）、sparse
