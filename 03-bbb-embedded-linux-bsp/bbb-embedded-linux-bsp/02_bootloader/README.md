# 02_bootloader — U-Boot 移植與 SD 卡分割規劃

本目錄記錄 **U-Boot `v2015.07`** 在 Ubuntu 22.04 LTS（GCC 11.4.0）環境下的交叉編譯修補與 BeagleBone Black 雙分割區 SD 卡建置步驟。

---

## 一、 三階段開機架構

AM335x 處理器內部 SRAM 容量小於 **128 KB**，無法直接將體積超過 **400 KB** 的完整版 U-Boot（`u-boot.img`）一次載入執行，因此採用三階段開機流程：

```text
ROM Code (IPL)  --->  MLO / SPL (內部 SRAM < 128 KB)  --->  u-boot.img (> 400 KB, DDR3)
```

1. **ROM Code（IPL, Initial Program Loader）**：固化於 AM335x 晶片內部唯讀記憶體，負責基礎硬體初始化並從開機裝置讀取 FAT32 分割區內的 `MLO`。
2. **MLO / SPL（Secondary Program Loader）**：體積精簡，可載入內部 SRAM 執行，負責初始化外部 DDR3 DRAM 與時脈，接著載入 `u-boot.img` 至 DDR3。
3. **U-Boot（`u-boot.img`）**：完整版 Bootloader，負責執行 `boot.scr`、載入 Linux Kernel（`uImage`）與 Device Tree（`am335x-boneblack.dtb`）並移交控制權。

---

## 二、 SD 卡雙分割區規劃

> **警告**：分割與格式化前請務必確認目標裝置代號（如 `/dev/sdX` 或 Windows 磁碟編號），避免誤清系統碟。

### 1. 分割表規格

| 分割區 | 大小 | 型態代碼 | 檔案系統 | 標籤 (Label) | 旗標 | 用途 |
| :--- | :--- | :--- | :--- | :--- | :--- | :--- |
| Partition 1 | `64 MiB` | `c`（W95 FAT32 LBA） | FAT32 | `boot` | `a`（Bootable） | 存放 `MLO`、`u-boot.img`、`uImage`、`am335x-boneblack.dtb`、`boot.scr` |
| Partition 2 | 剩餘空間 | `83`（Linux） | ext4 | `rootfs` | - | 存放 BusyBox 靜態根檔案系統 |

### 2. Windows `diskpart` 前置清除（選用）

若 SD 卡曾有舊分割表，可先於 Windows 命令提示字元以系統管理員身分清除：

```cmd
diskpart
list disk
select disk <N>
clean
exit
```

### 3. Ubuntu `fdisk` 與 `mkfs` 實作

```bash
# 確認 SD 卡裝置名稱（假設為 /dev/sdb）
lsblk

sudo fdisk /dev/sdb
# 於 fdisk 互動介面依序輸入：
#   o                -> 建立新的 DOS 分割表
#   n -> p -> 1 -> (Enter) -> +64M   -> 建立 Partition 1 (64 MiB)
#   t -> c                           -> 設為 W95 FAT32 (LBA)
#   a -> 1                           -> 開啟 Partition 1 開機旗標
#   n -> p -> 2 -> (Enter) -> (Enter)-> 建立 Partition 2 (剩餘空間, 預設 83)
#   p                                -> 確認分割表無誤
#   w                                -> 寫入並離開

# 格式化並設定標籤
sudo mkfs.vfat -F 32 -n boot /dev/sdb1
sudo mkfs.ext4 -L rootfs /dev/sdb2
```

---

## 三、 U-Boot 編譯與部署

### 1. 套用 GCC 11 相容修補檔

U-Boot `v2015.07` 原始碼中缺少 GCC 11 對應的標頭檔，編譯前請將本目錄的 [`patches/compiler-gcc11.h`](patches/compiler-gcc11.h) 複製至原始碼樹：

```bash
cp patches/compiler-gcc11.h <u-boot-src>/include/linux/compiler-gcc11.h
```

### 2. 設定與編譯 `MLO` 與 `u-boot.img`

```bash
cd <u-boot-src>
make ARCH=arm CROSS_COMPILE=arm-linux-gnueabi- distclean
make ARCH=arm CROSS_COMPILE=arm-linux-gnueabi- am335x_boneblack_defconfig
make ARCH=arm CROSS_COMPILE=arm-linux-gnueabi- -j$(nproc)
```

編譯完成後於原始碼根目錄確認產出 `MLO` 與 `u-boot.img`。

### 3. 複製至 SD 卡 `boot` 分割區

```bash
sudo mkdir -p /mnt/boot
sudo mount /dev/sdb1 /mnt/boot
sudo cp MLO u-boot.img /mnt/boot/
sync
sudo umount /mnt/boot
```

> **序列埠驗證**：將 SD 卡插入 BeagleBone Black 並使用 `c-kermit` 連線 `/dev/ttyUSB0`（`115200 bps`），上電後應可看到 SPL 與 U-Boot 提示字元 `=>`。
