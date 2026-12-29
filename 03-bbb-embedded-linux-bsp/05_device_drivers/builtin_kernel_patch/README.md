# 05_device_drivers — `demo_driver` 動態掛載與靜態編譯驗證

本目錄記錄將 [`char_demo_driver/demo_driver.c`](../char_demo_driver/demo_driver.c) 以 **動態核心模組（LKM）** 掛載，以及 **靜態編譯進 Linux Kernel（`uImage`）** 的整合與驗證流程。

---

## 一、 動態掛載驗證（LKM `.ko`）

### 1. Host 端交叉編譯

```bash
# 編譯核心模組 demo_driver.ko
cd 05_device_drivers/char_demo_driver
make KDIR=<linux-src>

# 靜態編譯 User Space 測試程式
arm-linux-gnueabi-gcc user_application.c -o user_application -static
```

將 `demo_driver.ko` 與 `user_application` 複製至 SD 卡 `rootfs` 分割區（例如 `/root/`）。

### 2. BeagleBone Black 端載入與測試

```sh
# 載入模組
insmod demo_driver.ko

# 確認字元裝置已註冊（應可見 "60 demo"）
cat /proc/devices

# 建立裝置節點（Major=60, Minor=0）
mknod /dev/demo c 60 0

# 執行互動式測試程式（<1>write <2>read <3>ioctl <4>exit）
./user_application

# 移除模組
rmmod demo_driver
```

---

## 二、 靜態編譯進 Kernel（Built-in `uImage`）

### 1. 複製驅動與修改 `Kconfig` / `Makefile`

```bash
cp 05_device_drivers/char_demo_driver/demo_driver.c <linux-src>/drivers/char/
```

1. 參考 [`Kconfig.snippet`](Kconfig.snippet)，在 `<linux-src>/drivers/char/Kconfig` 的 `endmenu` 前加入 `config DEMO`（`tristate "DEMO driver for beaglebone"`，`default n`）。
2. 參考 [`Makefile.snippet`](Makefile.snippet)，在 `<linux-src>/drivers/char/Makefile` 加入 `obj-$(CONFIG_DEMO) += demo_driver.o`。

### 2. 透過 `menuconfig` 選取 `<*>` 並重新編譯 `uImage`

```bash
cd <linux-src>
make ARCH=arm CROSS_COMPILE=arm-linux-gnueabi- menuconfig
# 路徑：Device Drivers ---> Character devices ---> <*> DEMO driver for beaglebone

make ARCH=arm CROSS_COMPILE=arm-linux-gnueabi- LOADADDR=0x80008000 uImage -j$(nproc)
```

將新產出的 `arch/arm/boot/uImage` 複製回 SD 卡 `boot` 分割區覆蓋舊檔。

### 3. 開機驗證

BeagleBone Black 開機後無需執行 `insmod`，直接確認裝置已內建註冊並測試：

```sh
cat /proc/devices | grep demo    # 應可見 "60 demo"
mknod /dev/demo c 60 0           # 若尚未建立節點
./user_application
```
