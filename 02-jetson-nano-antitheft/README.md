# Jetson Nano 桌面防盜系統

離開座位時，用攝影機看守桌上的物品。系統以 YOLOv7-tiny 偵測手機、筆電、水壺等 10 類物品，發現有東西被拿走就啟動蜂鳴器與 LED，並把前後比對圖推播到 Discord。

| 物品遺失 | 密碼連續錯誤 |
| :---: | :---: |
| <img src="./item_missing_alert.jpg" alt="物品遺失警報" width="380" /> | <img src="./password_error_alert.jpg" alt="密碼錯誤警報" width="380" /> |

## 運作流程

```mermaid
stateDiagram-v2
    [*] --> IDLE
    IDLE --> ARMING: 設定密碼
    ARMING --> GUARDING: 倒數 10 秒，建立基準
    ARMING --> IDLE: 按 Esc 或未偵測到物品
    GUARDING --> ALARM: 物品消失滿 4 秒、密碼錯 3 次或攝影機斷線
    ALARM --> GUARDING: 顯示 3 秒後繼續看守
    GUARDING --> IDLE: 密碼正確
    ALARM --> IDLE: 密碼正確
```

若所有物品都已遺失，系統會停在 `ALARM`，等待輸入密碼。攝影機斷線時則會等畫面恢復，再沿用原本的基準繼續看守。

## 設計重點

**推論不能卡住操作介面**
推論放在獨立執行緒，主迴圈透過 lock 取得最新的畫面與偵測結果。蜂鳴器與 LED 的節奏也以時間戳記推進，不使用 `sleep`，因此推論期間仍可輸入密碼。

**單幀漏偵測會造成誤報**
倒數的最後 2.5 秒收集最多 25 幀，取各類別數量的中位數作為基準。看守期間物品必須連續消失 4 秒才會觸發警報。

**同類物品有多件時，要知道是哪一件不見**
以 IoU 配對基準與目前的偵測框，沒有重疊時改比中心距離，未配對到的就是遺失物品，並在比對圖上標示位置。

**攝影機被拔掉時不能當作一切正常**
超過 5 秒沒有新畫面（斷線、讀取卡住或推論執行緒停止）就觸發警報，推播斷線前的最後一張畫面，並持續嘗試重新開啟攝影機。

**只看守自己的桌面**
待機時可用滑鼠框選監控範圍，中心點在範圍外的物品不列入計算。

**沒有硬體也能開發**
找不到 GPIO 或 LCD 時會改為在終端機輸出，可在一般電腦上測試偵測與狀態機。

## 硬體

| 元件 | 介面 |
| :--- | :--- |
| 蜂鳴器 | BOARD Pin 37 |
| LED | BOARD Pin 35 |
| 16×2 LCD（PCF8574） | I2C Port 1，位址 `0x27` |
| USB 攝影機 | V4L2，640×480 |

## 執行

程式會用到 [YOLOv7](https://github.com/WongKinYiu/yolov7) 的 `models/`、`utils/` 與權重檔 `yolov7-tiny.pt`，這些檔案沒有收錄在本 repo。請把 `antitheft/anti_theft.py` 放到 YOLOv7 專案根目錄後執行：

```bash
pip install -r requirements.txt

# 選用：設定後才會推播到 Discord
export DISCORD_WEBHOOK_URL="https://discord.com/api/webhooks/<your-id>/<your-token>"

python3 anti_theft.py
```

Jetson Nano 上的 PyTorch 需安裝 NVIDIA 提供、與 JetPack 版本相符的 wheel。操作方式與參數說明見[使用手冊](./antitheft/anti_theft_guide.pdf)。
