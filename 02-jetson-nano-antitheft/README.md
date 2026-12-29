# Jetson Nano 智慧離座防盜系統（Jetson Nano / YOLOv7-tiny）

基於 **NVIDIA Jetson Nano** 邊緣運算平台與 **YOLOv7-tiny** 即時物件偵測模型，設計並實作整合式多執行緒桌面防盜監控系統。透過非同步推論執行緒解耦影像辨識與使用者介面，結合 **多幀中位數基準防誤報**、**IoU 遺失物定位追蹤**、**滑鼠拖曳 ROI 空間過濾** 與 **四狀態有限狀態機（FSM）**，並整合 Jetson GPIO 聲光警報、16×2 I2C LCD 狀態顯示及 Discord Webhook 雲端圖文推播，實現低延遲、高可靠度的即時邊緣安全防護。

---

## 系統規格與開發環境
- **開發語言與框架**：Python 3、PyTorch、OpenCV（`960×580` 即時監控介面與滑鼠 ROI 互動）、NumPy、`threading` 多執行緒架構。
- **邊緣硬體與週邊整合**：NVIDIA Jetson（支援 CUDA FP16 半精度加速）、USB/V4L2 攝影機（`640×480` BGR）、GPIO 蜂鳴器（`BOARD Pin 37`）、同步警報 LED（`BOARD Pin 35`）與 `16×2` I2C LCD（位址 `0x27`、`PCF8574` 擴展晶片）。
- **推論與系統限制**：預設採用 `yolov7-tiny.pt`（支援 `640×640` 或 `416×416` 輸入解析度、`CONF_THRES = 0.45`、`IOU_THRES = 0.45`），鎖定 10 類常見個人隨身物品（排除 `person` 類別以防止人員經過誤判）。

---

## 核心實作模組

### 1. 多執行緒非同步視覺推論與 ROI 空間過濾（Edge Vision Pipeline）
- **推論與 UI 解耦架構**：實作 `VisionWorker(threading.Thread)` 背景常駐執行緒持續執行影像擷取、Letterbox 前處理、YOLOv7-tiny 推論與 NMS 後處理，透過 `threading.Lock` 提供原子化的 `snapshot()` 介面給主執行緒輪詢（30 ms），避免模型推論延遲阻塞鍵盤密碼輸入、滑鼠拖曳或聲光計時。
- **CUDA FP16 自動加速**：啟動時透過 `select_device("")` 自動偵測運算裝置，於 GPU 環境自動啟用半精度浮點數（`half=True`）提升推論吞吐量，並支援無 GPU 環境之 CPU 降級執行。
- **動態 ROI 區域框選與座標反算**：支援於待機模式（`IDLE`）以滑鼠左鍵拖曳設定監控範圍（最小 `40×40 px` 防止誤觸），透過 `compute_canvas_fit()` 精確將視窗座標反算至原圖解析度；推論時以物件框中心點 `(cx, cy)` 判定是否位於 ROI 內，框外物件以淡灰框 `(out)` 標示並自動排除計數。

### 2. 四狀態機控制與智慧防誤報機制（State Machine & Anti-False-Alarm）
- **四狀態有限狀態機（`BOOTING → IDLE → ARMING → GUARDING ↔ ALARM`）**：串接密碼設定（`≥ 4` 碼）、離席倒數（10 秒）、即時比對監控與警報觸發流程。支援 `CONTINUE_AFTER_ALARM` 自動續監看機制：觸發警報並於螢幕顯示證據圖 **3 秒** 後，自動切回 `GUARDING` 即時畫面並保留背景 10 秒聲光警報，確保能連續偵測後續失竊事件。
- **多幀中位數基準與 4 秒防抖動**：於 `ARMING` 倒數最後 2.5 秒內收集最多 25 幀快照，透過 `build_stable_baseline()` 逐類別計算中位數以過濾單幀閃爍雜訊，再由 `select_baseline_sample()` 選定與中位數完全吻合的基準影格與邊界框。警戒期間物品須連續短少滿 **4.0 秒**（`MISSING_SEC`）才觸發警報，且新增物品不會造成誤報。
- **IoU 遺失物定位與前後比對圖生成**：實作 `match_missing_boxes()` 以 **IoU（交併比）** 貪婪配對演算法（IoU 為 0 時改比對中心距離），於多件同類物品中精準鎖定被取走的目標索引（`last_removed_idx`），並透過 `make_compare_image()` 生成 `960×394` 左右並排前後比對圖（附加 22% 紅色遮罩與虛線框標記）。

### 3. 非阻塞硬體控制、安全防護與雲端推播（Hardware IO & Cloud Alert）
- **HardwareIO 抽象層與雙模式容錯**：封裝 `Jetson.GPIO` 與 `RPLCD` 控制邏輯，內建非阻塞 `_pattern_queue` 節奏引擎，同步驅動蜂鳴器與 LED 執行 5 種提示／警報波形（倒數 `0.08s`、布防 `0.45s`、解鎖雙短音、密碼錯誤三短音、警報 `0.25s ON / 0.15s OFF` 急促節奏及靜音期 `1Hz` LED 慢閃）。當偵測不到 GPIO 或 I2C 硬體時，自動降級為終端機 Mock 模擬模式確保系統不中斷。
- **密碼防暴力破解鎖定**：連續輸入錯誤密碼達 3 次（`MAX_PWD_ATTEMPTS`）即觸發 `trigger_lockout()`，強制鎖定鍵盤輸入 30 秒（`LOCKOUT_SEC`）、自動拍攝並儲存入侵者現場照（加蓋紅底時間條），且鎖定期間仍維持桌面物品防盜偵測。
- **零外部依賴 Discord 非同步圖文推播**：僅使用 Python 內建 `urllib.request` 與 `uuid` 組裝 `multipart/form-data` 請求，於背景 Daemon 執行緒發送 Discord Webhook Embed 警報訊息，即時將紅框比對圖或入侵者照片推播至使用者手機端。

---

## 核心機制與異常容錯設計對比

| 系統模組 / 設計項目 | 核心策略與技術實現 | 解決痛點與工程效益 |
| :--- | :--- | :--- |
| **影像推論管線** | `VisionWorker` 背景執行緒 + CUDA FP16 + `Lock` 快照 | 消除 YOLO 推論延遲對 UI 按鍵與聲光計時的阻塞 |
| **基準建立與遺失判定** | 末 2.5s 多幀中位數基準 + 4.0s 防抖 + IoU 貪婪配對 | 過濾單幀偵測閃爍，精準定位多件同類物品中的失竊目標 |
| **硬體聲光與顯示** | `_pattern_queue` 非阻塞節奏佇列 + 狀態去重 + Mock 自動降級 | 支援蜂鳴器與 LED 同步波形，無硬體環境亦可完整測試 |
| **雲端警報推播** | Python 內建 `urllib` + Daemon 執行緒傳送 Webhook Embed | 零第三方套件依賴，傳送圖片時完全不卡頓本機監控畫面 |
| **安全與異常防護** | 3 次錯誤鎖定 30s + 入侵拍照 + `finally` 硬體資源安全釋放 | 防止暴力破解密碼，確保程式中斷時自動關閉蜂鳴器與釋放相機 |

---

## 環境安裝與執行方式

> 本程式依賴 [YOLOv7](https://github.com/WongKinYiu/yolov7) 的 `models/`、`utils/` 模組與權重檔 `yolov7-tiny.pt`（未隨本 repo 提交）。請將 `antitheft/anti_theft.py` 置於 YOLOv7 專案根目錄（或設定 `PYTHONPATH`）後執行：

```bash
pip install -r requirements.txt

# 選用：啟用 Discord Webhook 手機推播（未設定時自動略過推播）
export DISCORD_WEBHOOK_URL="https://discord.com/api/webhooks/<your-id>/<your-token>"

python3 anti_theft.py
```

- 在非 Jetson 或無 GPIO / I2C 硬體的環境下，程式會自動降級為 **Mock 模擬模式**，仍可完整測試影像偵測、ROI 框選與密碼狀態機流程。

---

## 實機展示與警報畫面

### 1. 硬體接線架構圖

```mermaid
flowchart LR
    CAM["USB / V4L2 攝影機 (640x480)"] --> JN["NVIDIA Jetson Nano"]
    JN -->|"BOARD Pin 37 (Active-High)"| BZ["蜂鳴器 (Buzzer)"]
    JN -->|"BOARD Pin 35 (Active-High)"| LED["同步警報 LED"]
    JN -->|"I2C Port 1 (0x27, PCF8574)"| LCD["16x2 字元 LCD"]
    JN -->|"HTTPS multipart/form-data"| DC["Discord Webhook 手機推播"]
```

| 週邊模組 | Jetson Nano 介面 / 腳位 | 備註 |
| :--- | :--- | :--- |
| **蜂鳴器** | `BOARD Pin 37` | `BUZZER_ACTIVE_HIGH = True` |
| **同步警報 LED** | `BOARD Pin 35` | `LED_ACTIVE_HIGH = True`（靜音期 `1Hz` 慢閃） |
| **16×2 字元 LCD** | `I2C Port 1`（位址 `0x27`） | `PCF8574` 轉接板（若為 `0x3f` 可於程式設定修改） |
| **攝影機** | USB / V4L2（`CAM_INDEX = 0`） | `640×480` BGR 輸入 |

### 2. 物品遺失與密碼錯誤警報
<img src="./item_missing_alert.jpg" alt="物品被偷警告" width="420" />
<img src="./password_error_alert.jpg" alt="密碼輸入錯誤警告" width="420" />

---

## 核心技術關鍵字
- **邊緣 AI 與電腦視覺**：NVIDIA Jetson Nano、YOLOv7-tiny（FP16）、OpenCV、ROI Spatial Filtering、IoU Object Matching、Multi-Frame Median Baseline
- **系統架構與並行處理**：Python Multi-threading（Thread-Safe Snapshot）、Finite State Machine（FSM）、Non-blocking Event Loop、Mock Hardware Fallback
- **嵌入式硬體與雲端整合**：Jetson.GPIO（Buzzer / Sync LED）、I2C `16×2` Character LCD（`PCF8574`）、Discord Webhook（`multipart/form-data`）
