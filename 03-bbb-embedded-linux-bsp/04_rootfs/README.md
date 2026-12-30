# 04_rootfs — BusyBox 1_35_stable 靜態根檔案系統

本目錄提供以 BusyBox `1_35_stable` 建置最小化根檔案系統（RootFS）所需的 `/etc` 組態檔與建置步驟。

---

## 一、 下載與設定 BusyBox

```bash
git clone -b 1_35_stable --depth 1 https://git.busybox.net/busybox
cd busybox
make menuconfig
```

於 `menuconfig` 中設定以下兩項：
1. **靜態連結**：`Settings` → `[*] Build static binary (no shared libs)`
2. **交叉編譯前綴**：`Settings` → `Cross compiler prefix` → 填入 `arm-linux-gnueabi-`

儲存後執行編譯與安裝至 `_install/`：

```bash
make -j$(nproc)
make install
```

---

## 二、 建立根檔案系統目錄結構與裝置節點

進入 BusyBox 的 `_install/` 目錄，手動建立系統目錄並設定 `/tmp` 權限：

```bash
cd _install
mkdir -p root dev etc proc sys tmp lib
chmod 1777 tmp
```

建立開機必須的字元裝置節點（`console` 與 `null`）：

```bash
cd dev
sudo mknod console c 5 1
sudo mknod null c 1 3
cd ..
```

---

## 三、 複製 `/etc` 系統組態檔與權限設定

將本目錄 [`etc/`](etc/) 內的設定檔複製至 `_install/etc/`（以下指令仍在 `_install/` 內執行，`<repo-path>` 為本 repo 的絕對路徑）：

| 檔案 | 權限 | 說明 |
| :--- | :--- | :--- |
| [`etc/inittab`](etc/inittab) | `644` | 指定 `sysinit` 執行 `/etc/init.d/rcS`，並透過 `console::askfirst:-/bin/sh` 啟動 Shell |
| [`etc/init.d/rcS`](etc/init.d/rcS) | `755` | 開機初始化腳本，執行 `/bin/mount -a` |
| [`etc/fstab`](etc/fstab) | `644` | 自動掛載 `proc`（`/proc`）、`ramfs`（`/tmp`）、`sysfs`（`/sys`） |
| [`etc/passwd`](etc/passwd) | `644` | 定義 `root` 帳戶（無密碼，家目錄 `/root`，Shell `/bin/sh`） |
| [`etc/group`](etc/group) | `644` | 定義 `root` 群組（GID `0`） |

```bash
cp -r <repo-path>/03-bbb-embedded-linux-bsp/04_rootfs/etc/* etc/
chmod 644 etc/inittab etc/fstab etc/passwd etc/group
chmod 755 etc/init.d/rcS
```

---

## 四、 部署至 SD 卡 `rootfs` 分割區（ext4）

同樣在 `_install/` 內執行：

```bash
sudo mkdir -p /mnt/rootfs
sudo mount /dev/sdb2 /mnt/rootfs
sudo cp -a ./* /mnt/rootfs/
sync
sudo umount /mnt/rootfs
```

> **提示**：完成後插入 SD 卡開機，在序列埠中看到 `Please press Enter to activate this console.` 後按下 Enter，即可進入 BusyBox `root` Shell。
