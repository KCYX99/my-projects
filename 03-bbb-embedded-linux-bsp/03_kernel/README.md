# 03_kernel — Linux Kernel 5.10 與 Device Tree

本目錄記錄從 `beagleboard/linux`（`5.10` 分支）編譯 BeagleBone Black 專用的 `uImage`、Device Tree（`am335x-boneblack.dtb`）以及 U-Boot 開機腳本 `boot.scr` 的完整流程。

---

## 一、 取得核心原始碼與載入設定

```bash
git clone -b 5.10 --depth 1 https://github.com/beagleboard/linux.git
cd linux
make ARCH=arm CROSS_COMPILE=arm-linux-gnueabi- bb.org_defconfig
```

---

## 二、 編譯除錯：關閉 SELinux

在預設 `bb.org_defconfig` 與最小化 BusyBox 根檔案系統搭配時，需關閉 SELinux 以避免編譯或開機相容性問題：

```bash
sed -i 's/CONFIG_SECURITY_SELINUX=y/# CONFIG_SECURITY_SELINUX is not set/' .config
```

---

## 三、 編譯 `uImage` 與 `dtbs`

```bash
make ARCH=arm CROSS_COMPILE=arm-linux-gnueabi- LOADADDR=0x80008000 uImage -j$(nproc)
make ARCH=arm CROSS_COMPILE=arm-linux-gnueabi- dtbs -j$(nproc)
```

產出位置：
- 核心映像：`arch/arm/boot/uImage`
- 設備樹：`arch/arm/boot/dts/am335x-boneblack.dtb`

> 若需提供後續外部驅動模組（LKM）編譯使用，建議保留本核心原始碼樹與編譯產物。

---

## 四、 封裝 U-Boot 開機腳本 `boot.scr`

本目錄中的 [`boot.cmd`](boot.cmd) 內容如下：

```text
setenv bootargs 'console=ttyS0,115200 root=/dev/mmcblk0p2 rw init=/linuxrc'
fatload mmc 0:1 0x80008000 uImage
fatload mmc 0:1 0x80f00000 am335x-boneblack.dtb
bootm 0x80008000 - 0x80f00000
```

使用 `mkimage`（來自 `u-boot-tools`）將 `boot.cmd` 封裝為 `boot.scr`：

```bash
mkimage -A arm -T script -C none -n "beaglebone boot script" -d boot.cmd boot.scr
```

### 記憶體載入位址說明
- `0x80008000`：`uImage` 載入位址（對應 `LOADADDR=0x80008000`）
- `0x80f00000`：`am335x-boneblack.dtb` 設備樹載入位址
- `bootargs`：
  - `console=ttyS0,115200`：序列埠主控台與鮑率
  - `root=/dev/mmcblk0p2 rw`：以可讀寫方式掛載 SD 卡第二分割區為根檔案系統
  - `init=/linuxrc`：啟動 BusyBox `init`

---

## 五、 部署至 SD 卡 `boot` 分割區

```bash
sudo mount /dev/sdb1 /mnt/boot
sudo cp <linux-src>/arch/arm/boot/uImage /mnt/boot/
sudo cp <linux-src>/arch/arm/boot/dts/am335x-boneblack.dtb /mnt/boot/
sudo cp boot.scr /mnt/boot/
sync
sudo umount /mnt/boot
```
