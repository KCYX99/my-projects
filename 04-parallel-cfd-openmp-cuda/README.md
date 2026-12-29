# 超音速前向台階流場模擬與 CPU / GPU 平行加速（Particle Flux Method）

基於 Macrossan 粒子通量法（Monte-Carlo Particle Flux Method, PFM），設計並實作二維可壓縮無黏性超音速（Mach 3）前向台階流場（Woodward-Colella Forward-Facing Step）數值求解器。專案從單核 CPU C 語言基準實作出發，依序透過 **OpenMP** 共享記憶體多執行緒與 **CUDA GPU** 大規模平行架構進行計算加速，解決跨網格邊界粒子蒙地卡羅抽樣之高度運算瓶頸，並結合 Python `matplotlib` 繪製密度等值線圖（`density.png`）進行流場震波結構視覺化。

---

## 模擬規格與物理環境設定
- **開發語言與工具鏈**：C（單核 CPU / OpenMP）、CUDA C（NVIDIA GPU）、Python（`matplotlib` 數值後處理與等值線視覺化）、Makefile 自動化建置。
- **物理模型與幾何邊界**：二維矩形流道（長 $L = 3.0$、高 $H = 1.0$），於 $x = 0.6$ 處配置高 $0.2$ 之固體前向台階；假設理想可壓縮無黏性氣體（$R = 1.0$、比熱比 $\gamma = 1.4$），入口為 Mach 3 超音速流入（$\rho = 1.4, u = 3.0, v = 0.0, p = 1.0$），出口採零梯度自由流出（Supersonic Outflow），上下壁面與台階表面皆為無摩擦反射對稱邊界。
- **網格與參數限制**：採用包含 Ghost Cells 之 $(NX+2) \times (NY+2)$ 笛卡兒網格，支援命令列動態傳入解析度與模擬時間（`./solver <NX> <NY> <t_max>`，限制 $10 < NX, NY < 5000$、$0 < t_{\max} < 5.0$），並以安全係數 $\text{CFL} = 0.25$ 動態控制時間步長。

---

## 核心實作模組

### 1. 粒子通量法求解器與數值穩定性設計（CPU Baseline）
- **守恆律與 PFM 蒙地卡羅通量計算**：建立質量、$X/Y$ 動量與總能量守恆變數（$q_0, q_1, q_2, q_3$）。於每個網格介面生成 $N_F$ 個虛擬通量粒子（CPU 版 $N_F = 128$），透過 Box-Muller 轉換生成常態分佈熱速度並結合均勻空間抽樣，統計跨越網格邊界的粒子質量、法向/切向動量與動能及雙原子氣體內能（$2.0 \cdot T$），藉此計算淨數值通量。
- **自適應 CFL 步長與物理防護機制**：於每個時間步掃描全流場計算聲速 $a = \sqrt{\gamma p / \rho}$ 與波傳播時間，取全域最小步長乘以 CFL 係數以維持數值穩定；於守恆量解碼回基本物理量（$\rho, u, v, p$）時加入下限保護（$\ge 10^{-6}$）並同步回寫守恆量，防止強震波區域出現負密度或負壓力導致發散。

### 2. OpenMP 共享記憶體多執行緒平行化（CPU Multi-Threading）
- **執行緒池與迴圈平行展開**：配置 `omp_set_num_threads(NP)`（`NP = 4`）建立單一平行區域（`#pragma omp parallel`），將網格初始化、$X/Y$ 邊界條件設定、通量更新與基本變數解碼以 `#pragma omp for` 平行化，並利用 `#pragma omp single` 同步全域最小 `dt` 計算與時間推進。
- **Thread-Local 亂數消除鎖競爭**：針對傳統 `rand()` 在多執行緒環境下的全域鎖競爭與資料競爭問題，改採執行緒區域變數（`static __thread unsigned int seed`）搭配 `omp_get_thread_num()` 初始化獨立種子，並以可重入函式 `rand_r(&seed)` 進行無鎖平行抽樣。

### 3. CUDA GPU 大規模平行加速架構（SIMT Architecture）
- **二維執行緒映射與記憶體駐留最佳化**：採用 `16 × 16` 二維 Thread Block 與動態計算之 2D Grid 映射流場網格；於計算開始前一次性配置裝置端記憶體並將資料傳送至 GPU（`d_rho`、`d_u`、`d_v`、`d_p`、`d_q0`–`d_q3`），整個時間疊代迴圈皆於 GPU 端完成，僅於模擬結束時將結果傳回主機端輸出，大幅降低 PCIe 傳輸開銷。
- **裝置端平行亂數（cuRAND）**：為每個網格配置獨立 `curandState`（`d_state`），透過 `init_curand_kernel` 以執行緒索引進行獨立序列初始化，並於 `__device__ compute_half_flux_pfm` 內呼叫 `curand_uniform` 進行高吞吐量熱速度抽樣。
- **原子操作消除資料競爭（Race-Free Synchronization）**：
  - 針對 CUDA 原生不支援 `float` 型別 `atomicMin` 的限制，實作基於 `atomicCAS` 的自定義 `__device__ atomicMinFloat` 函式，平行歸約全場最小時間步長 `d_min_dt`。
  - 於 $X/Y$ 方向通量更新 Kernel 中，對相鄰流體單元的守恆變數（`q0`–`q3`）採用 `atomicAdd` 進行累積更新，確保多執行緒同時寫入共用網格介面時的數值正確性。

---

## 架構設計對比（CPU vs. OpenMP vs. CUDA）

| 實作版本 | 平行運算模型 | 預設抽樣粒子數 ($N_F$) | 亂數產生策略 | 同步與資料競爭防護 |
| :--- | :--- | :---: | :--- | :--- |
| **CPU 單核基準版** | 循序執行（Single-Core） | `128` | 標準 `rand()` | 無需同步 |
| **OpenMP 多執行緒版** | 共享記憶體多執行緒（`NP = 4`） | `100` | `__thread` 區域種子 + `rand_r()` | `#pragma omp for / single` 屏障同步 |
| **CUDA GPU 加速版** | SIMT 大規模平行（`16×16` 2D Block） | `1000` | 獨立 `curandState` + `curand_uniform()` | `atomicCAS`（自定義 `atomicMinFloat`）與 `atomicAdd` |

> *註：上表列出各版本原始碼預設的 `NF` 參數；下方效能基準測試皆已統一網格解析度、模擬時間與 `NF` 後於相同硬體環境實測。*

---

## 效能基準測試與加速倍率（實測）

- **測試環境**：WSL2 Ubuntu 26.04、`gcc 15.2.0 (-O3)`、`nvcc 13.1 (-O3, sm_75)`
- **硬體規格**：Intel Core i7-9700（8 cores @ 3.00 GHz）、NVIDIA GeForce RTX 2080 SUPER（8 GB VRAM, Compute Capability 7.5）
- **統一測試條件**：網格 `300 × 100`（`25,200` 個流體單元）、模擬時間 `t_max = 0.2`、粒子數 `NF = 128`（檔案輸出耗時約 `0.9 ms`，佔比 `< 0.2%`）

| 實作版本 | 執行設定 | 執行時間（秒） | 相對 CPU 加速倍率 | 流場平均密度 ($\bar{\rho}$) | 最大密度 ($\rho_{\max}$) |
| :--- | :--- | :---: | :---: | :---: | :---: |
| **CPU 單核基準版** | `1 Thread`, `rand()` | `144.423` | `1.00×` | `1.467` | `6.487` |
| **OpenMP 多執行緒版** | `NP = 4`, `__thread` + `rand_r()` | `31.842` | **`4.54×`** | `1.466` | `6.730` |
| **OpenMP 多執行緒版** | `NP = 8`, `__thread` + `rand_r()` | `19.393` | **`7.45×`** | `1.466` | `7.115` |
| **CUDA GPU 加速版** | `16×16` Block, `cuRAND`（3 次平均） | **`0.545`** | **`265.0×`** | `1.469` | `6.890` |

> **觀察重點**：
> 1. **OpenMP 4 執行緒出現超線性加速（`4.54×`）**：除了多核展開外，將 glibc 帶有全域鎖的 `rand()` 改為無鎖 `__thread` + `rand_r()` 也大幅降低了亂數呼叫開銷。
> 2. **CUDA 高粒子數擴展性（`300 × 100`, `NF = 1000`）**：粒子數提升 **`7.81×`**（`128 → 1000`）後，GPU 於 `t_max = 0.2` 僅耗時 **`1.186 s`**（約 `2.18×` 時間），`t_max = 0.5` 耗時 **`2.635 s`**，並使蒙地卡羅震波峰值雜訊明顯收斂（$\rho_{\max} = 5.933$）。
> 3. **物理一致性**：三個版本在相同時間點的流場平均密度高度一致（`1.466–1.469`）。

*(CUDA `NF = 128` 三次實測值：`0.5446 s`、`0.5375 s`、`0.5530 s`。)*

---

## 編譯與執行方式

```bash
# CPU 單核基準版
cd CPU && make
./solver 300 100 0.2 && python3 plot_contours.py

# OpenMP 多執行緒版（預設 NP = 4）
cd ../OpenMP && make
./solver 300 100 0.2 && python3 plot_contours.py

# CUDA GPU 加速版（預設 Blackwell sm_120，可依顯卡覆寫 ARCH，如 RTX 2080S 為 sm_75、RTX 30 為 sm_86）
cd ../GPU && make ARCH=sm_75
./solver 300 100 0.5 && python3 plot_contours.py
```

---

## 模擬結果視覺化
- **CUDA 版流場密度等值線圖**（可清楚觀察弓形震波、反射震波與馬赫桿結構）：  
  ![Density Contour](./density.png)
- CPU 與 OpenMP 版本之密度等值線圖亦分別收錄於 [CPU/density.png](./CPU/density.png) 與 [OpenMP/density.png](./OpenMP/density.png)。

---

## 參考文獻
- M. N. Macrossan, M. V. Metchnik, and P. A. Pinto, *"Hypersonic Flow over a Wedge with a Particle Flux Method"*, Centre for Hypersonics (University of Queensland) & Steward Observatory (University of Arizona).
- P. Woodward and P. Colella, *"The Numerical Simulation of Two-Dimensional Fluid Flow with Strong Shocks"*, Journal of Computational Physics, Vol. 54, pp. 115–173, 1984.

---

## 核心技術關鍵字
- **平行運算與架構**：CUDA C、OpenMP、SIMT 2D Grid/Block Mapping、Thread-Local Storage、Atomic Operations（`atomicCAS` / `atomicAdd`）、cuRAND
- **計算流體力學與演算法**：Particle Flux Method（PFM）、2D Euler Equations、Supersonic Forward-Facing Step（Mach 3）、Monte-Carlo Sampling、Box-Muller Transform、CFL Condition
- **工程與視覺化工具**：C / Makefile、Linux CLI Benchmarking、Python（`matplotlib` Density Contours）
