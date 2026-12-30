# -*- coding: utf-8 -*-
import os
import json
import time
import uuid
import threading
import urllib.request
import urllib.error
from collections import Counter, deque

import cv2
import numpy as np
import torch

from models.experimental import attempt_load
from utils.datasets import letterbox
from utils.general import check_img_size, non_max_suppression, scale_coords
from utils.torch_utils import select_device

# ==================== 可調參數 ====================
WEIGHTS = "yolov7-tiny.pt"
CAM_INDEX = 0
IMG_SIZE = 640          # 速度不夠可改 416（須為 32 倍數）
CONF_THRES = 0.45       # 提高門檻減少桌邊誤判
IOU_THRES = 0.45

ARMING_SEC = 10.0       # 流程圖：初始 10 秒偵測並拍基準照
MISSING_SEC = 4.0       # 流程圖：3-5 秒防抖判斷
BUZZER_SEC = 10.0       # 流程圖：蜂鳴器響 10 秒
MIN_PWD_LEN = 4

# 攝影機斷線偵測
CAMERA_LOST_SEC = 5.0          # 超過幾秒沒有新畫面視為斷線（須大於單幀推論時間）
CAMERA_RETRY_SEC = 2.0         # 斷線後每隔幾秒嘗試重新開啟攝影機

# 密碼防暴力破解設定
MAX_PWD_ATTEMPTS = 3    # 連續輸錯幾次觸發鎖定與警報
LOCKOUT_SEC = 30.0      # 鎖定輸入秒數

# ROI 監控區域最小拖曳尺寸（原圖像素）
MIN_ROI_SIZE = 40

# 流程模式開關
ALARM_DISPLAY_SEC = 3.0        # 警報／入侵照片於螢幕顯示幾秒後自動恢復即時監看
CONTINUE_AFTER_ALARM = True    # True=顯示完自動繼續監看（抓下一件/防密碼錯後停止）；False=停在 Alarm 等解鎖
UNLOCK_TO_EXIT = False         # True=解鎖直接結束程式；False=回 IDLE 方便重複 Demo（IDLE 按 q 退出）

# Discord 手機推播設定（未填寫 URL 時可改用環境變數 DISCORD_WEBHOOK_URL，未設定則自動略過）
DISCORD_ENABLED = True
DISCORD_WEBHOOK_URL = ""       # 請改用環境變數 DISCORD_WEBHOOK_URL 設定，避免將 Webhook 寫死於程式碼中
DISCORD_TIMEOUT_SEC = 10.0

# 要監控的 COCO 類別（排除 person）
WATCH_CLASSES = {
    "laptop", "cell phone", "backpack", "handbag",
    "bottle", "cup", "book", "keyboard", "mouse", "umbrella"
}

# 16x2 LCD 短名稱對照（防止超過 16 字元截斷）
SHORT_NAMES = {
    "cell phone": "phone",
    "backpack": "bag",
    "handbag": "bag",
    "keyboard": "kbd",
    "umbrella": "umbr",
}

# 硬體腳位設定（GPIO.BOARD 實體排針編號）
BUZZER_PIN = 37
BUZZER_ACTIVE_HIGH = True
LED_PIN = 35                   # 配合蜂鳴器發光的 LED 腳位
LED_ACTIVE_HIGH = True
LED_BLINK_AFTER_BUZZER = True  # 蜂鳴停止後若仍在 ALARM，LED 慢閃作無聲視覺提示

I2C_PORT = 1
I2C_ADDR = 0x27                # 若 i2cdetect 看到 0x3f 請改這裡

SAVE_DIR = "alerts"

# 蜂鳴器＋LED 音效節奏表：[(ON秒數, OFF秒數), ...]
PATTERNS = {
    "countdown_tick": [(0.08, 0.0)],
    "armed": [(0.45, 0.0)],
    "unlock": [(0.09, 0.08), (0.09, 0.0)],
    "wrong_pwd": [(0.07, 0.06), (0.07, 0.06), (0.07, 0.0)],
}
# ==================================================


def short_name(name):
    return SHORT_NAMES.get(name, name)


def format_items(counter):
    if not counter:
        return "none"
    parts = []
    for k, v in sorted(counter.items()):
        sn = short_name(k)
        parts.append("{}x{}".format(sn, v) if v > 1 else sn)
    return ",".join(parts)


def box_iou(b1, b2):
    """計算兩個 (x1, y1, x2, y2) 框的 IoU"""
    x1 = max(b1[0], b2[0])
    y1 = max(b1[1], b2[1])
    x2 = min(b1[2], b2[2])
    y2 = min(b1[3], b2[3])
    iw = max(0, x2 - x1)
    ih = max(0, y2 - y1)
    inter = iw * ih
    if inter == 0:
        return 0.0
    a1 = max(1, (b1[2] - b1[0]) * (b1[3] - b1[1]))
    a2 = max(1, (b2[2] - b2[0]) * (b2[3] - b2[1]))
    return float(inter) / float(a1 + a2 - inter)


def build_stable_baseline(samples):
    """對多幀結果取各類別中位數，過濾單幀閃爍"""
    if not samples:
        return Counter()
    all_keys = set()
    for c in samples:
        all_keys.update(c.keys())
    result = Counter()
    for k in all_keys:
        vals = sorted([c.get(k, 0) for c in samples])
        med = vals[len(vals) // 2]
        if med > 0:
            result[k] = med
    return result


def select_baseline_sample(arm_samples, target_counts):
    """
    從 ARMING 採樣中挑選最接近中位數基準的最後一幀，
    確保 baseline_counts、baseline_boxes 與 baseline_img 一致。
    """
    if not arm_samples:
        return [], None
    exact = [s for s in arm_samples if s[0] == target_counts]
    if exact:
        return exact[-1][1], exact[-1][2]

    def diff_score(counts):
        keys = set(counts.keys()) | set(target_counts.keys())
        return sum(abs(counts.get(k, 0) - target_counts.get(k, 0)) for k in keys)

    best = min(reversed(arm_samples), key=lambda s: diff_score(s[0]))
    return best[1], best[2]


def match_missing_boxes(baseline_boxes, current_boxes, missing_counter):
    """
    以類別為單位，透過 IoU（無重疊時改用中心點距離）配對基準框與當前框，
    回傳遺失物品的原始基準框清單：[(name, (x1, y1, x2, y2), conf), ...]
    """
    missing_boxes = []
    matched_baseline_indices = set()

    for cls_name, miss_cnt in sorted(missing_counter.items()):
        b_items = [(i, b) for i, b in enumerate(baseline_boxes) if b[0] == cls_name]
        c_items = [c for c in current_boxes if c[0] == cls_name]
        if not b_items:
            continue

        # 依重疊度／距離貪婪配對目前仍在場的物品
        pairs = []
        for bi, b in b_items:
            bx = 0.5 * (b[1][0] + b[1][2])
            by = 0.5 * (b[1][1] + b[1][3])
            for ci, c in enumerate(c_items):
                iou = box_iou(b[1], c[1])
                cx = 0.5 * (c[1][0] + c[1][2])
                cy = 0.5 * (c[1][1] + c[1][3])
                dist = ((bx - cx) ** 2 + (by - cy) ** 2) ** 0.5
                # IoU 越大越優先；皆為 0 時距離越近越優先
                pairs.append((iou, -dist, bi, ci))

        pairs.sort(reverse=True)
        used_b = set()
        used_c = set()
        for _, _, bi, ci in pairs:
            if bi in used_b or ci in used_c:
                continue
            used_b.add(bi)
            used_c.add(ci)

        unmatched = [(i, b) for i, b in b_items if i not in used_b]
        for i, b in unmatched[:miss_cnt]:
            missing_boxes.append(b)
            matched_baseline_indices.add(i)

    return missing_boxes, matched_baseline_indices


def draw_dashed_rect(img, pt1, pt2, color, thickness=2, dash_len=10, gap_len=6):
    """在 OpenCV 影像上繪製虛線矩形"""
    x1, y1 = int(pt1[0]), int(pt1[1])
    x2, y2 = int(pt2[0]), int(pt2[1])
    edges = [
        ((x1, y1), (x2, y1)),
        ((x2, y1), (x2, y2)),
        ((x2, y2), (x1, y2)),
        ((x1, y2), (x1, y1)),
    ]
    step = dash_len + gap_len
    for (sx, sy), (ex, ey) in edges:
        dx, dy = ex - sx, ey - sy
        length = int((dx * dx + dy * dy) ** 0.5)
        if length == 0:
            continue
        ux, uy = dx / float(length), dy / float(length)
        pos = 0
        while pos < length:
            end_pos = min(pos + dash_len, length)
            p_start = (int(sx + ux * pos), int(sy + uy * pos))
            p_end = (int(sx + ux * end_pos), int(sy + uy * end_pos))
            cv2.line(img, p_start, p_end, color, thickness)
            pos += step


def compute_canvas_fit(src_w, src_h, canvas_w=960, canvas_h=480):
    """計算影像等比例置中放入畫布後的縮放尺寸與偏移"""
    if src_w > canvas_w or src_h > canvas_h:
        scale = min(float(canvas_w) / src_w, float(canvas_h) / src_h)
        disp_w, disp_h = int(src_w * scale), int(src_h * scale)
    else:
        disp_w, disp_h = src_w, src_h
    x_off = (canvas_w - disp_w) // 2
    y_off = (canvas_h - disp_h) // 2
    return x_off, y_off, disp_w, disp_h


class HardwareIO:
    """封裝蜂鳴器、同步 LED（PIN 35）與 16x2 I2C LCD（未接自動降級為終端機列印）"""

    def __init__(self):
        self._last_lcd = ("", "")
        self._buzzer_state = None
        self._led_state = None
        self._pattern_queue = []   # [(state_bool, end_time), ...]
        self.gpio = None
        self.lcd = None

        try:
            import Jetson.GPIO as GPIO
            self.gpio = GPIO
            GPIO.setmode(GPIO.BOARD)
            buzz_off = GPIO.LOW if BUZZER_ACTIVE_HIGH else GPIO.HIGH
            GPIO.setup(BUZZER_PIN, GPIO.OUT, initial=buzz_off)
            print("[HW] GPIO buzzer ready (BOARD pin {})".format(BUZZER_PIN))

            led_off = GPIO.LOW if LED_ACTIVE_HIGH else GPIO.HIGH
            GPIO.setup(LED_PIN, GPIO.OUT, initial=led_off)
            print("[HW] GPIO LED ready (BOARD pin {})".format(LED_PIN))
        except Exception as e:
            self.gpio = None
            print("[HW] GPIO fallback (mock mode): {}".format(e))

        try:
            from RPLCD.i2c import CharLCD
            self.lcd = CharLCD(
                i2c_expander="PCF8574",
                address=I2C_ADDR,
                port=I2C_PORT,
                cols=16,
                rows=2
            )
            self.lcd.clear()
            print("[HW] I2C LCD ready (addr 0x{:02x})".format(I2C_ADDR))
        except Exception as e:
            print("[HW] LCD fallback (mock mode): {}".format(e))

    def set_lcd(self, line1, line2):
        l1 = str(line1)[:16].ljust(16)
        l2 = str(line2)[:16].ljust(16)
        if (l1, l2) == self._last_lcd:
            return
        self._last_lcd = (l1, l2)
        if self.lcd is not None:
            try:
                self.lcd.home()
                self.lcd.write_string(l1)
                self.lcd.cursor_pos = (1, 0)
                self.lcd.write_string(l2)
            except Exception as e:
                print("[LCD ERR] {}".format(e))
        else:
            print("[LCD] {} | {}".format(l1.strip(), l2.strip()))

    def set_buzzer(self, on):
        on = bool(on)
        if on == self._buzzer_state:
            return
        self._buzzer_state = on
        if self.gpio is not None:
            val = (self.gpio.HIGH if on else self.gpio.LOW) if BUZZER_ACTIVE_HIGH else (
                self.gpio.LOW if on else self.gpio.HIGH
            )
            self.gpio.output(BUZZER_PIN, val)
        else:
            print("[BUZZER] {}".format("ON" if on else "OFF"))

    def set_led(self, on):
        on = bool(on)
        if on == self._led_state:
            return
        self._led_state = on
        if self.gpio is not None:
            val = (self.gpio.HIGH if on else self.gpio.LOW) if LED_ACTIVE_HIGH else (
                self.gpio.LOW if on else self.gpio.HIGH
            )
            self.gpio.output(LED_PIN, val)
        else:
            print("[LED] {}".format("ON" if on else "OFF"))

    def play_pattern(self, name, now=None):
        """排入非阻塞音效＋LED 閃爍節奏（例如 countdown_tick / armed / unlock / wrong_pwd）"""
        steps = PATTERNS.get(name)
        if not steps:
            return
        t = time.time() if now is None else now
        queue = []
        for on_sec, off_sec in steps:
            if on_sec > 0:
                t += on_sec
                queue.append((True, t))
            if off_sec > 0:
                t += off_sec
                queue.append((False, t))
        self._pattern_queue = queue

    def clear_pattern(self):
        self._pattern_queue = []

    def update_indicators(self, now, alarm_mode="none"):
        """
        非阻塞更新蜂鳴器與 LED：
          1. 優先執行一次性音效節奏（蜂鳴器與 LED 同步）
          2. alarm_mode="buzz"  ：警報急促間歇鳴叫＋同步閃燈（0.25s ON / 0.15s OFF）
          3. alarm_mode="silent"：蜂鳴停止，依 LED_BLINK_AFTER_BUZZER 決定是否慢閃 LED
          4. alarm_mode="none"  ：全關
        """
        while self._pattern_queue and now >= self._pattern_queue[0][1]:
            self._pattern_queue.pop(0)

        if self._pattern_queue:
            state = self._pattern_queue[0][0]
            self.set_buzzer(state)
            self.set_led(state)
        elif alarm_mode == "buzz":
            # 0.25s ON + 0.15s OFF 急促警報節奏
            on = (now % 0.40) < 0.25
            self.set_buzzer(on)
            self.set_led(on)
        elif alarm_mode == "silent":
            self.set_buzzer(False)
            led_on = ((now % 1.0) < 0.5) if LED_BLINK_AFTER_BUZZER else False
            self.set_led(led_on)
        else:
            self.set_buzzer(False)
            self.set_led(False)

    def flush_pattern(self, max_wait=0.6):
        """結束程式前等待短暫提示音播完（例如 UNLOCK_TO_EXIT=True 的雙短嗶）"""
        deadline = time.time() + max_wait
        while self._pattern_queue and time.time() < deadline:
            self.update_indicators(time.time(), alarm_mode="none")
            time.sleep(0.015)

    def cleanup(self):
        self.clear_pattern()
        self.set_buzzer(False)
        self.set_led(False)
        if self.lcd is not None:
            try:
                self.lcd.clear()
            except Exception:
                pass
        if self.gpio is not None:
            try:
                self.gpio.cleanup()
            except Exception:
                pass


class VisionWorker(threading.Thread):
    """獨立執行緒常駐載入 YOLOv7-tiny，避免推論卡住鍵盤與倒數"""

    def __init__(self):
        super(VisionWorker, self).__init__()
        self.daemon = True
        self.lock = threading.Lock()
        self.running = True
        self.ready = False
        self.error = None
        self.frame_id = 0
        self.roi = None  # None=全畫面；否則為原圖座標 (x1, y1, x2, y2)
        self.latest_annotated = None
        self.latest_counts = Counter()
        self.latest_boxes = []
        self.last_update = time.monotonic()  # 最近一次更新畫面的時間（不受系統校時影響）

    @staticmethod
    def _open_camera():
        cap = cv2.VideoCapture(CAM_INDEX)
        cap.set(cv2.CAP_PROP_FRAME_WIDTH, 640)
        cap.set(cv2.CAP_PROP_FRAME_HEIGHT, 480)
        return cap

    def camera_lost(self):
        """推論執行緒已停止，或太久沒有新畫面時回傳 True"""
        if self.error is not None:
            return True
        with self.lock:
            return time.monotonic() - self.last_update > CAMERA_LOST_SEC

    def set_roi(self, roi):
        with self.lock:
            self.roi = None if roi is None else tuple(int(v) for v in roi)

    def run(self):
        cap = None
        try:
            device = select_device("")
            model = attempt_load(WEIGHTS, map_location=device)
            stride = int(model.stride.max())
            imgsz = check_img_size(IMG_SIZE, s=stride)
            half = device.type != "cpu"
            if half:
                model.half()
            names = model.module.names if hasattr(model, "module") else model.names

            cap = self._open_camera()
            if not cap.isOpened():
                self.error = "Cannot open camera index {}".format(CAM_INDEX)
                return

            # Warmup 1 幀
            ret, frame = cap.read()
            if not ret:
                self.error = "Camera read failed"
                return

            print("[VISION] Ready on {} (imgsz={}, half={})".format(device, imgsz, half))
            with self.lock:
                self.last_update = time.monotonic()
            self.ready = True

            last_read = time.monotonic()
            while self.running:
                ret, frame = cap.read()
                if not ret:
                    # 短暫讀取失敗先重試，持續失敗則重新開啟攝影機
                    if time.monotonic() - last_read >= CAMERA_RETRY_SEC:
                        print("[VISION] Camera read failed, reopening...")
                        cap.release()
                        cap = self._open_camera()
                        last_read = time.monotonic()
                    time.sleep(0.05)
                    continue
                last_read = time.monotonic()

                with self.lock:
                    cur_roi = self.roi

                img = letterbox(frame, imgsz, stride=stride)[0]
                img = img[:, :, ::-1].transpose(2, 0, 1)
                img = np.ascontiguousarray(img)
                tensor = torch.from_numpy(img).to(device)
                tensor = tensor.half() if half else tensor.float()
                tensor /= 255.0
                if tensor.ndimension() == 3:
                    tensor = tensor.unsqueeze(0)

                with torch.no_grad():
                    pred = model(tensor, augment=False)[0]
                pred = non_max_suppression(pred, CONF_THRES, IOU_THRES)[0]

                counts = Counter()
                boxes = []
                annotated = frame.copy()

                if cur_roi is not None:
                    rx1, ry1, rx2, ry2 = cur_roi
                    cv2.rectangle(annotated, (rx1, ry1), (rx2, ry2), (255, 220, 0), 2)
                    cv2.putText(
                        annotated, "ROI", (rx1 + 4, max(16, ry1 - 6)),
                        cv2.FONT_HERSHEY_SIMPLEX, 0.5, (255, 220, 0), 2
                    )

                if pred is not None and len(pred):
                    pred[:, :4] = scale_coords(tensor.shape[2:], pred[:, :4], frame.shape).round()
                    for row in pred.cpu().numpy():
                        x1, y1, x2, y2, conf, cls_id = row
                        name = names[int(cls_id)]
                        if name not in WATCH_CLASSES:
                            continue
                        ix1, iy1, ix2, iy2 = int(x1), int(y1), int(x2), int(y2)
                        cx, cy = 0.5 * (ix1 + ix2), 0.5 * (iy1 + iy2)
                        in_roi = (cur_roi is None) or (
                            cur_roi[0] <= cx <= cur_roi[2] and cur_roi[1] <= cy <= cur_roi[3]
                        )

                        if in_roi:
                            counts[name] += 1
                            boxes.append((name, (ix1, iy1, ix2, iy2), float(conf)))
                            cv2.rectangle(annotated, (ix1, iy1), (ix2, iy2), (0, 220, 0), 2)
                            cv2.putText(
                                annotated,
                                "{} {:.2f}".format(short_name(name), float(conf)),
                                (ix1, max(20, iy1 - 8)),
                                cv2.FONT_HERSHEY_SIMPLEX, 0.55, (0, 220, 0), 2
                            )
                        else:
                            # ROI 外物件以淡灰框標示，讓使用者確認已忽略
                            cv2.rectangle(annotated, (ix1, iy1), (ix2, iy2), (120, 120, 120), 1)
                            cv2.putText(
                                annotated,
                                "{} (out)".format(short_name(name)),
                                (ix1, max(20, iy1 - 6)),
                                cv2.FONT_HERSHEY_SIMPLEX, 0.45, (150, 150, 150), 1
                            )

                with self.lock:
                    self.frame_id += 1
                    self.latest_annotated = annotated
                    self.latest_counts = counts
                    self.latest_boxes = boxes
                    self.last_update = time.monotonic()
        except Exception as e:
            self.error = str(e)
        finally:
            if cap is not None:
                cap.release()

    def snapshot(self):
        with self.lock:
            frame = None if self.latest_annotated is None else self.latest_annotated.copy()
            return self.frame_id, frame, Counter(self.latest_counts), list(self.latest_boxes)

    def stop(self):
        self.running = False


def make_compare_image(before_img, before_time, after_img, after_time, lost_str, missing_boxes=None):
    half_w, half_h = 480, 360
    src_h, src_w = before_img.shape[:2]
    left = cv2.resize(before_img, (half_w, half_h))
    right = cv2.resize(after_img, (half_w, half_h))

    # 在右側 AFTER 圖標出遺失物品原本所在位置（紅色半透明遮罩 + 虛線框）
    if missing_boxes:
        sx = float(half_w) / float(src_w)
        sy = float(half_h) / float(src_h)
        overlay = right.copy()
        for name, (x1, y1, x2, y2), _ in missing_boxes:
            rx1 = max(0, min(half_w - 1, int(x1 * sx)))
            ry1 = max(0, min(half_h - 1, int(y1 * sy)))
            rx2 = max(0, min(half_w - 1, int(x2 * sx)))
            ry2 = max(0, min(half_h - 1, int(y2 * sy)))
            cv2.rectangle(overlay, (rx1, ry1), (rx2, ry2), (0, 0, 220), -1)
        cv2.addWeighted(overlay, 0.22, right, 0.78, 0, right)

        for name, (x1, y1, x2, y2), _ in missing_boxes:
            rx1 = max(0, min(half_w - 1, int(x1 * sx)))
            ry1 = max(0, min(half_h - 1, int(y1 * sy)))
            rx2 = max(0, min(half_w - 1, int(x2 * sx)))
            ry2 = max(0, min(half_h - 1, int(y2 * sy)))
            draw_dashed_rect(right, (rx1, ry1), (rx2, ry2), (0, 50, 255), thickness=2, dash_len=9, gap_len=5)
            label = "MISSING: {}".format(short_name(name))
            (tw, th), _ = cv2.getTextSize(label, cv2.FONT_HERSHEY_SIMPLEX, 0.48, 1)
            ly = max(th + 6, ry1 - 4)
            cv2.rectangle(right, (rx1, ly - th - 6), (min(half_w - 1, rx1 + tw + 8), ly + 2), (0, 0, 200), -1)
            cv2.putText(right, label, (rx1 + 4, ly - 3),
                        cv2.FONT_HERSHEY_SIMPLEX, 0.48, (255, 255, 255), 1)

    bar_h = 34
    left_bar = np.zeros((bar_h, half_w, 3), dtype=np.uint8)
    right_bar = np.zeros((bar_h, half_w, 3), dtype=np.uint8)
    cv2.putText(left_bar, "BEFORE ({})".format(before_time), (10, 24),
                cv2.FONT_HERSHEY_SIMPLEX, 0.6, (0, 255, 0), 2)
    cv2.putText(right_bar, "AFTER ({}) LOST: {}".format(after_time, lost_str)[:38], (10, 24),
                cv2.FONT_HERSHEY_SIMPLEX, 0.55, (0, 80, 255), 2)

    return cv2.hconcat([cv2.vconcat([left_bar, left]), cv2.vconcat([right_bar, right])])


def add_alert_banner(frame, text):
    """在影像上方加上紅底標題列"""
    bar = np.zeros((34, frame.shape[1], 3), dtype=np.uint8)
    bar[:] = (0, 0, 150)
    ts = time.strftime("%Y-%m-%d %H:%M:%S")
    cv2.putText(bar, "{} ({})".format(text, ts), (10, 24),
                cv2.FONT_HERSHEY_SIMPLEX, 0.58, (255, 255, 255), 2)
    return cv2.vconcat([bar, frame])


def save_intruder_photo(frame, save_dir, run_tag, intruder_idx, reason):
    out = add_alert_banner(frame, "INTRUDER! {}".format(reason))
    path = os.path.join(save_dir, "{}_intruder_{}.jpg".format(run_tag, intruder_idx))
    cv2.imwrite(path, out)
    return path, out


def _get_discord_webhook():
    url = DISCORD_WEBHOOK_URL.strip()
    if not url:
        url = os.environ.get("DISCORD_WEBHOOK_URL", "").strip()
    return url


def _build_discord_multipart(payload_dict, image_path=None):
    """組裝 Discord Webhook multipart/form-data 請求本文（僅使用內建標準函式庫）"""
    boundary = "----AntiTheftBoundary{}".format(uuid.uuid4().hex)
    parts = []

    payload_bytes = json.dumps(payload_dict, ensure_ascii=False).encode("utf-8")
    parts.append(
        "--{}\r\n"
        'Content-Disposition: form-data; name="payload_json"\r\n'
        "Content-Type: application/json; charset=utf-8\r\n\r\n"
        .format(boundary).encode("utf-8") + payload_bytes + b"\r\n"
    )

    if image_path and os.path.exists(image_path):
        filename = os.path.basename(image_path)
        with open(image_path, "rb") as f:
            file_bytes = f.read()
        ext = os.path.splitext(filename)[1].lower()
        content_type = "image/png" if ext == ".png" else "image/jpeg"
        parts.append(
            "--{}\r\n"
            'Content-Disposition: form-data; name="files[0]"; filename="{}"\r\n'
            "Content-Type: {}\r\n\r\n"
            .format(boundary, filename, content_type).encode("utf-8") + file_bytes + b"\r\n"
        )

    parts.append("--{}--\r\n".format(boundary).encode("utf-8"))
    body = b"".join(parts)
    headers = {
        "Content-Type": "multipart/form-data; boundary={}".format(boundary),
        "Content-Length": str(len(body)),
        "User-Agent": "DeskAntiTheftMonitor/2.0",
    }
    return body, headers


def send_discord_alert_async(title, description, fields, image_path=None, color=0xDC2626):
    """背景執行緒發送 Discord Webhook 推播與警報圖片，避免卡頓主畫面"""
    if not DISCORD_ENABLED:
        return
    webhook_url = _get_discord_webhook()
    if not webhook_url:
        return

    embed = {
        "title": title,
        "description": description,
        "color": int(color),
        "fields": [{"name": k, "value": str(v), "inline": True} for k, v in fields],
        "footer": {"text": "Desk Anti-Theft Monitor"},
    }
    if image_path and os.path.exists(image_path):
        embed["image"] = {"url": "attachment://{}".format(os.path.basename(image_path))}

    payload = {
        "username": "防盜監控機器人",
        "embeds": [embed],
    }

    def _worker():
        try:
            body, headers = _build_discord_multipart(payload, image_path)
            req = urllib.request.Request(webhook_url, data=body, headers=headers, method="POST")
            with urllib.request.urlopen(req, timeout=DISCORD_TIMEOUT_SEC) as resp:
                status = getattr(resp, "status", resp.getcode())
                print("[DISCORD] Sent {} (HTTP {})".format(
                    os.path.basename(image_path) if image_path else "alert", status
                ))
        except urllib.error.HTTPError as e:
            err_body = ""
            try:
                err_body = e.read().decode("utf-8", errors="replace")
            except Exception:
                pass
            print("[DISCORD] HTTP error {}: {} {}".format(e.code, e.reason, err_body))
        except Exception as e:
            print("[DISCORD] Send failed: {}".format(e))

    t = threading.Thread(target=_worker, daemon=True)
    t.start()


def render_ui(state, main_img, pwd_buf, status_line, detail_line, alert_color=False, lock_text=""):
    canvas_w, canvas_h = 960, 480
    canvas = np.zeros((canvas_h, canvas_w, 3), dtype=np.uint8)
    src_h, src_w = main_img.shape[:2]
    x_off, y_off, disp_w, disp_h = compute_canvas_fit(src_w, src_h, canvas_w, canvas_h)
    resized = main_img if (disp_w == src_w and disp_h == src_h) else cv2.resize(main_img, (disp_w, disp_h))
    canvas[y_off:y_off + disp_h, x_off:x_off + disp_w] = resized

    footer_h = 100
    footer = np.zeros((footer_h, canvas_w, 3), dtype=np.uint8)
    footer[:] = (20, 20, 120) if alert_color else (35, 35, 35)

    cv2.putText(footer, "[{}] {}".format(state, status_line), (16, 30),
                cv2.FONT_HERSHEY_SIMPLEX, 0.68, (255, 255, 255), 2)
    cv2.putText(footer, detail_line, (16, 60),
                cv2.FONT_HERSHEY_SIMPLEX, 0.53, (200, 220, 255), 1)
    pwd_line = "PWD: {}".format("*" * len(pwd_buf))
    if lock_text:
        pwd_line = "LOCKED: {}".format(lock_text)
    cv2.putText(footer, pwd_line, (16, 88),
                cv2.FONT_HERSHEY_SIMPLEX, 0.63, (0, 140, 255) if lock_text else (0, 255, 255), 2)

    transform = (x_off, y_off, disp_w, disp_h, src_w, src_h)
    return cv2.vconcat([canvas, footer]), transform


def main():
    if not os.path.exists(SAVE_DIR):
        os.makedirs(SAVE_DIR)

    run_tag = time.strftime("%Y%m%d_%H%M%S")
    hw = HardwareIO()
    if DISCORD_ENABLED and not _get_discord_webhook():
        print("[DISCORD] Disabled (set DISCORD_WEBHOOK_URL in code or env to enable mobile push)")
    elif DISCORD_ENABLED:
        print("[DISCORD] Webhook push ready")
    worker = VisionWorker()
    worker.start()

    print("[SYS] Loading model and camera...")
    hw.set_lcd("BOOTING...", "Please wait")
    while not worker.ready and worker.error is None:
        time.sleep(0.1)

    if worker.error is not None:
        print("[ERROR] {}".format(worker.error))
        hw.cleanup()
        return

    win_name = "Desk Anti-Theft Monitor"
    cv2.namedWindow(win_name, cv2.WINDOW_NORMAL)

    # ROI 拖曳互動狀態（僅於 IDLE 生效）
    roi_state = {
        "roi": None,
        "dragging": False,
        "start": None,
        "curr": None,
        "transform": (0, 0, 640, 480, 640, 480),
        "allow_edit": True,
        "msg": None,
    }

    def map_to_frame(mx, my):
        x_off, y_off, disp_w, disp_h, src_w, src_h = roi_state["transform"]
        if disp_w <= 0 or disp_h <= 0:
            return None
        lx = max(0, min(disp_w - 1, mx - x_off))
        ly = max(0, min(disp_h - 1, my - y_off))
        fx = int(lx * float(src_w) / float(disp_w))
        fy = int(ly * float(src_h) / float(disp_h))
        return (fx, fy)

    def on_mouse(event, x, y, flags, param):
        if not roi_state["allow_edit"]:
            roi_state["dragging"] = False
            return
        pt = map_to_frame(x, y)
        if pt is None:
            return
        if event == cv2.EVENT_LBUTTONDOWN:
            roi_state["dragging"] = True
            roi_state["start"] = pt
            roi_state["curr"] = pt
        elif event == cv2.EVENT_MOUSEMOVE and roi_state["dragging"]:
            roi_state["curr"] = pt
        elif event == cv2.EVENT_LBUTTONUP and roi_state["dragging"]:
            roi_state["dragging"] = False
            sx, sy = roi_state["start"]
            ex, ey = pt
            rx1, rx2 = min(sx, ex), max(sx, ex)
            ry1, ry2 = min(sy, ey), max(sy, ey)
            if (rx2 - rx1) >= MIN_ROI_SIZE and (ry2 - ry1) >= MIN_ROI_SIZE:
                roi_state["roi"] = (rx1, ry1, rx2, ry2)
                worker.set_roi(roi_state["roi"])
                roi_state["msg"] = "ROI set ({}x{})".format(rx2 - rx1, ry2 - ry1)
                print("[ROI] Set to {}".format(roi_state["roi"]))
            else:
                roi_state["start"] = None
                roi_state["curr"] = None

    cv2.setMouseCallback(win_name, on_mouse)

    state = "IDLE"
    saved_pwd = ""
    pwd_buf = ""
    msg_text = ""
    msg_until = 0.0

    wrong_attempts = 0
    lockout_until = 0.0
    intruder_idx = 0

    arm_start = 0.0
    arm_samples = deque(maxlen=25)  # 存放 (counts, boxes, frame)
    last_sampled_fid = -1
    last_countdown_beep = None

    baseline_counts = Counter()
    baseline_boxes = []
    baseline_img = None
    baseline_time = ""

    missing_since = None
    last_missing = Counter()

    buzzer_until = 0.0
    alarm_display_until = 0.0
    alarm_idx = 0
    alarm_reason = "MISSING"  # "MISSING" | "INTRUDER" | "CAMERA"
    compare_img = None
    alarm_view_img = None
    last_removed_idx = set()
    lost_time = ""
    lost_str = ""
    stolen_history = []
    all_lost = False

    def trigger_lockout(now, cur_frame):
        nonlocal wrong_attempts, lockout_until, intruder_idx, alarm_idx, alarm_display_until
        nonlocal lost_time, lost_str, compare_img, alarm_view_img, buzzer_until
        nonlocal state, alarm_reason, msg_text, msg_until, last_removed_idx
        wrong_attempts = 0
        lockout_until = now + LOCKOUT_SEC
        intruder_idx += 1
        shot_path, intruder_img = save_intruder_photo(
            cur_frame, SAVE_DIR, run_tag, intruder_idx,
            "WRONG_PWDx{}".format(MAX_PWD_ATTEMPTS)
        )
        lost_time = time.strftime("%H:%M:%S")
        msg_text = "LOCKED {:.0f}s! INTRUDER SAVED".format(LOCKOUT_SEC)
        msg_until = now + 3.0
        print("[LOCKOUT] Wrong password {}x! Saved {} (locked {}s)".format(
            MAX_PWD_ATTEMPTS, shot_path, int(LOCKOUT_SEC)
        ))

        send_discord_alert_async(
            title="🔐 入侵警告：密碼連續錯誤鎖定！",
            description="有人在桌面防盜系統連續輸入錯誤密碼，已自動拍照並鎖定鍵盤。",
            fields=[
                ("連續錯誤次數", "{} 次".format(MAX_PWD_ATTEMPTS)),
                ("觸發時間", lost_time),
                ("鎖定時間", "{} 秒".format(int(LOCKOUT_SEC))),
                ("系統動作", "顯示 {:.0f}s 後繼續監看".format(ALARM_DISPLAY_SEC) if CONTINUE_AFTER_ALARM else "停留警報畫面"),
            ],
            image_path=shot_path,
            color=0xEA580C,
        )

        buzzer_until = now + BUZZER_SEC
        alarm_display_until = now + ALARM_DISPLAY_SEC
        alarm_view_img = intruder_img
        if state == "GUARDING":
            alarm_idx += 1
            alarm_reason = "INTRUDER"
            lost_str = "PWD_ERRx{}".format(MAX_PWD_ATTEMPTS)
            last_removed_idx = set()
            compare_img = make_compare_image(
                baseline_img, baseline_time, cur_frame, lost_time, lost_str, missing_boxes=None
            )
            cmp_path = os.path.join(SAVE_DIR, "{}_compare_{}.jpg".format(run_tag, alarm_idx))
            cv2.imwrite(cmp_path, compare_img)
            state = "ALARM"

    def trigger_camera_alarm(now, last_frame):
        """看守期間攝影機斷線：保留基準，待畫面恢復後繼續看守"""
        nonlocal alarm_idx, alarm_reason, alarm_display_until, alarm_view_img
        nonlocal lost_time, lost_str, buzzer_until, state
        alarm_idx += 1
        alarm_reason = "CAMERA"
        lost_time = time.strftime("%H:%M:%S")
        lost_str = "CAMERA"
        alarm_view_img = add_alert_banner(last_frame, "CAMERA LOST - LAST FRAME")
        shot_path = os.path.join(SAVE_DIR, "{}_camera_lost_{}.jpg".format(run_tag, alarm_idx))
        cv2.imwrite(shot_path, alarm_view_img)
        buzzer_until = now + BUZZER_SEC
        alarm_display_until = now + ALARM_DISPLAY_SEC
        state = "ALARM"
        print("[ALARM #{}] {} CAMERA LOST ({})".format(
            alarm_idx, lost_time, worker.error or "no new frame"
        ))
        send_discord_alert_async(
            title="📷 桌面防盜警報：攝影機斷線！",
            description="超過 {:.0f} 秒沒有收到新畫面，附圖為斷線前的最後一張。".format(CAMERA_LOST_SEC),
            fields=[
                ("偵測時間", lost_time),
                ("警報編號", "#{}".format(alarm_idx)),
            ],
            image_path=shot_path,
            color=0xDC2626,
        )

    try:
        while True:
            now = time.time()
            fid, frame, counts, boxes = worker.snapshot()
            if frame is None:
                if worker.error is not None:
                    print("[ERROR] {}".format(worker.error))
                    break
                time.sleep(0.03)
                continue
            camera_lost = worker.camera_lost()

            roi_state["allow_edit"] = (state == "IDLE")
            if roi_state["msg"] is not None:
                msg_text = roi_state["msg"]
                msg_until = now + 2.0
                roi_state["msg"] = None

            is_locked = (now < lockout_until) and (state in ("GUARDING", "ALARM"))
            lock_text = "{:.0f}s left".format(max(0.0, lockout_until - now)) if is_locked else ""

            # 非阻塞讀取鍵盤（確保視窗保持焦點、輸入法切 En）
            key = cv2.waitKey(30) & 0xFF
            submitted_pwd = None

            if key != 255:
                if ord("0") <= key <= ord("9"):
                    if not is_locked and len(pwd_buf) < 8:
                        pwd_buf += chr(key)
                elif key in (8, 127):  # Backspace
                    if not is_locked:
                        pwd_buf = pwd_buf[:-1]
                elif key in (10, 13):  # Enter
                    if not is_locked:
                        submitted_pwd = pwd_buf
                        pwd_buf = ""
                elif key == 27 and state == "ARMING":  # Esc 取消倒數
                    state = "IDLE"
                    last_countdown_beep = None
                    hw.clear_pattern()
                    msg_text = "Arming cancelled"
                    msg_until = now + 2.0
                elif key == ord("r") and state == "IDLE":  # r 重設 ROI 為全畫面
                    roi_state["roi"] = None
                    roi_state["dragging"] = False
                    worker.set_roi(None)
                    msg_text = "ROI reset (full frame)"
                    msg_until = now + 2.0
                    print("[ROI] Reset to full frame")
                elif key == ord("q") and state == "IDLE":
                    break

            alarm_mode = "none"

            # ---------- 狀態機 ----------
            if state == "IDLE":
                # 顯示拖曳中的 ROI 預覽框
                if roi_state["dragging"] and roi_state["start"] and roi_state["curr"]:
                    sx, sy = roi_state["start"]
                    ex, ey = roi_state["curr"]
                    draw_dashed_rect(frame, (min(sx, ex), min(sy, ey)),
                                     (max(sx, ex), max(sy, ey)), (0, 255, 255), thickness=2)

                hw.set_lcd("IDLE", "Set PWD to start")
                if submitted_pwd is not None:
                    if camera_lost:
                        hw.play_pattern("wrong_pwd", now)
                        msg_text = "Camera lost, cannot arm"
                        msg_until = now + 2.0
                    elif len(submitted_pwd) >= MIN_PWD_LEN:
                        saved_pwd = submitted_pwd
                        arm_start = now
                        arm_samples.clear()
                        last_sampled_fid = -1
                        last_countdown_beep = None
                        stolen_history = []
                        all_lost = False
                        alarm_idx = 0
                        wrong_attempts = 0
                        lockout_until = 0.0
                        buzzer_until = 0.0
                        alarm_display_until = 0.0
                        roi_state["dragging"] = False
                        state = "ARMING"
                    else:
                        hw.play_pattern("wrong_pwd", now)
                        msg_text = "PWD must be >= {} digits".format(MIN_PWD_LEN)
                        msg_until = now + 2.0

                roi_tag = "ROI:ON" if roi_state["roi"] is not None else "ROI:FULL"
                if now < msg_until:
                    status = msg_text
                elif camera_lost:
                    status = "CAMERA LOST (check connection)"
                else:
                    status = "Enter {}+ PWD + Enter (q=quit)".format(MIN_PWD_LEN)
                detail = "Detected: {} | {} (drag=set, r=reset)".format(format_items(counts), roi_tag)
                view, transform = render_ui("IDLE", frame, pwd_buf, status, detail)
                roi_state["transform"] = transform

            elif state == "ARMING":
                rem = max(0.0, ARMING_SEC - (now - arm_start))
                rem_int = int(rem + 0.99)
                hw.set_lcd("Arming ({}s)".format(rem_int), "Clear your hand")

                # 最後 3 秒每秒「嗶＋閃燈」一次
                if rem_int in (1, 2, 3) and rem_int != last_countdown_beep:
                    hw.play_pattern("countdown_tick", now)
                    last_countdown_beep = rem_int

                # 最後 2.5 秒收集多幀穩定結果（數量＋框座標＋影像）作為基準
                if rem <= 2.5 and fid != last_sampled_fid:
                    arm_samples.append((counts, boxes, frame.copy()))
                    last_sampled_fid = fid

                if camera_lost:
                    hw.clear_pattern()
                    hw.play_pattern("wrong_pwd", now)
                    last_countdown_beep = None
                    msg_text = "Camera lost, arming cancelled"
                    msg_until = now + 2.5
                    state = "IDLE"
                elif now - arm_start >= ARMING_SEC:
                    count_samples = [s[0] for s in arm_samples] if arm_samples else [counts]
                    baseline_counts = build_stable_baseline(count_samples)
                    if sum(baseline_counts.values()) == 0:
                        hw.play_pattern("wrong_pwd", now)
                        msg_text = "No target items found! Retry."
                        msg_until = now + 2.5
                        state = "IDLE"
                    else:
                        sel_boxes, sel_img = select_baseline_sample(arm_samples, baseline_counts)
                        baseline_boxes = sel_boxes if sel_img is not None else boxes
                        baseline_img = sel_img if sel_img is not None else frame.copy()
                        baseline_time = time.strftime("%H:%M:%S")
                        base_path = os.path.join(SAVE_DIR, "{}_snap_0_baseline.jpg".format(run_tag))
                        cv2.imwrite(base_path, baseline_img)
                        missing_since = None
                        last_missing = Counter()
                        wrong_attempts = 0
                        lockout_until = 0.0
                        hw.play_pattern("armed", now)
                        print("[BASELINE] {} -> {} ({} boxes)".format(
                            baseline_time, dict(baseline_counts), len(baseline_boxes)
                        ))
                        state = "GUARDING"

                status = "Leave desk in {}s (Esc=cancel)".format(rem_int)
                detail = "Current: {} | Samples: {}".format(format_items(counts), len(arm_samples))
                view, transform = render_ui("Arming", frame, pwd_buf, status, detail)
                roi_state["transform"] = transform

            elif state == "GUARDING":
                alarm_mode = "buzz" if (now < buzzer_until) else "none"

                if submitted_pwd is not None:
                    if submitted_pwd == saved_pwd:
                        wrong_attempts = 0
                        lockout_until = 0.0
                        buzzer_until = 0.0
                        alarm_display_until = 0.0
                        hw.clear_pattern()
                        hw.play_pattern("unlock", now)
                        alarm_mode = "none"
                        print("[UNLOCK] User returned, stopped monitoring.")
                        if UNLOCK_TO_EXIT:
                            hw.flush_pattern(0.6)
                            break
                        state = "IDLE"
                        msg_text = "Unlocked"
                        msg_until = now + 2.0
                    else:
                        wrong_attempts += 1
                        hw.play_pattern("wrong_pwd", now)
                        if wrong_attempts >= MAX_PWD_ATTEMPTS:
                            trigger_lockout(now, frame)
                        else:
                            msg_text = "WRONG PWD! ({}/{})".format(wrong_attempts, MAX_PWD_ATTEMPTS)
                            msg_until = now + 2.0

                if state == "GUARDING" and camera_lost:
                    trigger_camera_alarm(now, frame)
                    alarm_mode = "buzz"
                elif state == "GUARDING":
                    missing = baseline_counts - counts
                    if missing:
                        if missing_since is None:
                            missing_since = now
                        last_missing = missing
                        elapsed = now - missing_since
                        if elapsed >= MISSING_SEC:
                            # 觸發 Alarm：計算遺失位置紅框、截圖、LCD 時間、蜂鳴器＋LED、比對圖、Discord 推播
                            alarm_idx += 1
                            alarm_reason = "MISSING"
                            lost_time = time.strftime("%H:%M:%S")
                            lost_str = format_items(last_missing)
                            missing_boxes, removed_idx = match_missing_boxes(baseline_boxes, boxes, last_missing)
                            last_removed_idx = removed_idx
                            after_path = os.path.join(
                                SAVE_DIR, "{}_snap_{}.jpg".format(run_tag, alarm_idx)
                            )
                            cv2.imwrite(after_path, frame)
                            compare_img = make_compare_image(
                                baseline_img, baseline_time, frame, lost_time, lost_str,
                                missing_boxes=missing_boxes
                            )
                            cmp_path = os.path.join(
                                SAVE_DIR, "{}_compare_{}.jpg".format(run_tag, alarm_idx)
                            )
                            cv2.imwrite(cmp_path, compare_img)
                            alarm_view_img = compare_img
                            stolen_history.append((lost_time, lost_str))
                            buzzer_until = now + BUZZER_SEC
                            alarm_display_until = now + ALARM_DISPLAY_SEC
                            alarm_mode = "buzz"
                            rem_after = sum((baseline_counts - last_missing).values())
                            print("[ALARM #{}] {} LOST: {} ({} box marked)".format(
                                alarm_idx, lost_time, lost_str, len(missing_boxes)
                            ))
                            send_discord_alert_async(
                                title="🚨 桌面防盜警報：物品遺失！",
                                description="監控區域內的物品連續消失超過 {:.0f} 秒，已拍下前後比對圖。".format(MISSING_SEC),
                                fields=[
                                    ("遺失物品", lost_str),
                                    ("偵測時間", lost_time),
                                    ("警報編號", "#{}".format(alarm_idx)),
                                    ("剩餘監控", "{} 件".format(rem_after)),
                                ],
                                image_path=cmp_path,
                                color=0xDC2626,
                            )
                            state = "ALARM"
                    else:
                        missing_since = None

                # LCD 顯示
                if state == "GUARDING":
                    if is_locked:
                        hw.set_lcd("LOCKED! {}s".format(int(max(0.0, lockout_until - now) + 0.99)), "Too many errors")
                    elif now < msg_until:
                        hw.set_lcd("Guarding", msg_text)
                    elif stolen_history:
                        idx = int(now // 2) % len(stolen_history)
                        t_rec, it_rec = stolen_history[idx]
                        hw.set_lcd("Guarding [{}]".format(sum(baseline_counts.values())),
                                   "{} {}".format(t_rec[-5:], it_rec))
                    else:
                        line2 = "Check {:.1f}s".format(now - missing_since) if missing_since else "All items OK"
                        hw.set_lcd("Guarding [{}]".format(sum(baseline_counts.values())), line2)

                    if now < msg_until:
                        status = msg_text
                    elif now < buzzer_until:
                        status = "Monitoring | Buzzer: {:.0f}s (PWD to stop)".format(max(0.0, buzzer_until - now))
                    else:
                        status = "Enter PWD + Enter to unlock"
                    detail = "Base: {} | Now: {}".format(format_items(baseline_counts), format_items(counts))
                    view, transform = render_ui("Guarding", frame, pwd_buf, status, detail, lock_text=lock_text)
                    roi_state["transform"] = transform

            elif state == "ALARM":
                alarm_mode = "buzz" if (now < buzzer_until) else "silent"

                if submitted_pwd is not None:
                    if submitted_pwd == saved_pwd:
                        wrong_attempts = 0
                        lockout_until = 0.0
                        buzzer_until = 0.0
                        alarm_display_until = 0.0
                        hw.clear_pattern()
                        hw.play_pattern("unlock", now)
                        alarm_mode = "none"
                        print("[UNLOCK] Alarm cleared by user.")
                        if UNLOCK_TO_EXIT:
                            hw.flush_pattern(0.6)
                            break
                        state = "IDLE"
                        msg_text = "Alarm cleared & unlocked"
                        msg_until = now + 2.0
                    else:
                        wrong_attempts += 1
                        hw.play_pattern("wrong_pwd", now)
                        if wrong_attempts >= MAX_PWD_ATTEMPTS:
                            trigger_lockout(now, frame)
                        else:
                            msg_text = "WRONG PWD! ({}/{})".format(wrong_attempts, MAX_PWD_ATTEMPTS)
                            msg_until = now + 2.0

                # 照片於螢幕顯示 ALARM_DISPLAY_SEC (3秒) 後自動切回即時畫面繼續監看
                # 蜂鳴器＋LED 仍會在 GUARDING 背景繼續響完剩餘的 BUZZER_SEC 秒數
                waiting_camera = alarm_reason == "CAMERA" and camera_lost
                if (state == "ALARM" and CONTINUE_AFTER_ALARM and not all_lost
                        and not waiting_camera and now >= alarm_display_until):
                    if alarm_reason == "CAMERA":
                        missing_since = None
                        last_missing = Counter()
                        state = "GUARDING"
                        msg_text = "Camera back, guarding"
                        msg_until = now + 2.0
                        print("[REBASE] Camera recovered, resumed guarding baseline.")
                    elif alarm_reason == "INTRUDER":
                        missing_since = None
                        last_missing = Counter()
                        last_removed_idx = set()
                        state = "GUARDING"
                        msg_text = "Resumed guarding (baseline kept)"
                        msg_until = now + 2.0
                        print("[REBASE] Intruder photo shown {:.0f}s, resumed guarding baseline.".format(ALARM_DISPLAY_SEC))
                    else:
                        remaining = baseline_counts - last_missing
                        if sum(remaining.values()) > 0:
                            baseline_counts = remaining
                            baseline_boxes = [b for i, b in enumerate(baseline_boxes) if i not in last_removed_idx]
                            baseline_img = frame.copy()
                            baseline_time = time.strftime("%H:%M:%S")
                            missing_since = None
                            last_missing = Counter()
                            last_removed_idx = set()
                            state = "GUARDING"
                            msg_text = "Resumed guarding ({} left)".format(sum(baseline_counts.values()))
                            msg_until = now + 2.0
                            print("[REBASE] Compare photo shown {:.0f}s, continue guarding: {}".format(
                                ALARM_DISPLAY_SEC, dict(baseline_counts)
                            ))
                        else:
                            all_lost = True
                            print("[ALL LOST] Waiting for user unlock.")

                if state == "ALARM":
                    if is_locked:
                        hw.set_lcd("Alarm! LOCKED", "Wait {}s".format(int(max(0.0, lockout_until - now) + 0.99)))
                    elif all_lost:
                        hw.set_lcd("ALL LOST", lost_time)
                    elif now < msg_until:
                        hw.set_lcd("Alarm! {}".format(lost_time), msg_text)
                    else:
                        hw.set_lcd("Alarm! {}".format(lost_time), "LOST: {}".format(lost_str))

                    buzz_rem = max(0.0, buzzer_until - now)
                    disp_rem = max(0.0, alarm_display_until - now)
                    if now < msg_until:
                        status = msg_text
                    elif waiting_camera:
                        status = "CAMERA LOST at {} | Reconnecting | Buzzer: {:.0f}s".format(lost_time, buzz_rem)
                    elif CONTINUE_AFTER_ALARM and not all_lost:
                        status = "LOST {} at {} | Resume: {:.0f}s | Buzzer: {:.0f}s".format(
                            lost_str, lost_time, disp_rem, buzz_rem
                        )
                    else:
                        status = "LOST {} at {} | Buzzer: {:.0f}s".format(
                            lost_str, lost_time, buzz_rem
                        )
                    detail = "Enter PWD + Enter to unlock & stop (saved in {}/)".format(SAVE_DIR)
                    display_img = alarm_view_img if alarm_view_img is not None else compare_img
                    view, transform = render_ui(
                        "Alarm", display_img, pwd_buf, status, detail, alert_color=True, lock_text=lock_text
                    )
                    roi_state["transform"] = transform

            # 每迴圈統一驅動蜂鳴器與同步 LED（PIN 35）
            hw.update_indicators(now, alarm_mode=alarm_mode)
            cv2.imshow(win_name, view)

    except KeyboardInterrupt:
        print("\n[SYS] Interrupted by Ctrl+C")
    finally:
        worker.stop()
        worker.join(timeout=2.0)
        hw.cleanup()
        cv2.destroyAllWindows()
        print("[SYS] Exited cleanly.")


if __name__ == "__main__":
    main()
