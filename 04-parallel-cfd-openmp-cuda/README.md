# 超音速流場模擬平行化（OpenMP / CUDA）

模擬 Mach 3 氣流通過前向台階的二維流場（Woodward–Colella 測試問題），並將同一個求解器分別寫成單核 C、OpenMP 與 CUDA 三個版本，比較平行化的方式與效能。

求解器使用粒子通量法：每個網格介面都要抽樣大量虛擬粒子來計算通量，計算量大，而且各介面可以獨立計算，適合平行化。

![CUDA 版密度圖](./density.png)

## 效能

測試環境：Intel i7-9700（8 核心）、NVIDIA RTX 2080 SUPER、WSL2、gcc 15.2 `-O3`、nvcc 13.1 `-O3`
測試條件：網格 300×100、`t_max = 0.2`、每次抽樣 `NF = 128` 個粒子

| 版本 | 時間（秒） | 相對單核版 | 平均密度 |
| :--- | ---: | ---: | ---: |
| 單核 C | 144.423 | 1.00× | 1.467 |
| OpenMP，4 執行緒 | 31.109 | 4.64× | 1.466 |
| OpenMP，8 執行緒 | 18.782 | 7.69× | 1.466 |
| CUDA | 0.545 | 265× | 1.469 |

- OpenMP 與 CUDA 的時間為 3 次執行的平均。
- 單核版使用 `rand()`，OpenMP 版改用 `rand_r()`，因此相對單核版的倍率同時包含多執行緒與亂數函式的差異，這也是 4 執行緒會超過 4 倍的主要原因。
- 與 8 執行緒的 OpenMP 版相比，CUDA 版約快 34.5 倍。
- 三個版本的亂數序列不同，結果不會逐點相同，因此以平均密度確認彼此一致。

## 平行化方式

**OpenMP**
在時間迴圈外只建立一次平行區域，網格迴圈以 `omp for` 分配，時間步長的計算與更新放在 `omp single`。每個執行緒有自己的亂數種子（`__thread` 搭配 `rand_r()`），避免爭用 `rand()` 的全域狀態。

**CUDA**
- 流場資料全程留在 GPU，計算結束才複製回主機；每個時間步只傳遞時間步長。
- 相鄰介面會更新同一個網格，因此以 `atomicAdd` 累加通量。
- 全域最小時間步長以 `atomicCAS` 實作的 `atomicMinFloat` 求得。
- 每個網格各有一個 cuRAND 狀態，使用不同的亂數序列。

## 編譯與執行

參數為 `<NX> <NY> <t_max>`：

```bash
cd CPU && make && ./solver 300 100 0.2 && python3 plot_contours.py
cd ../OpenMP && make && ./solver 300 100 0.2 && python3 plot_contours.py
cd ../GPU && make ARCH=sm_75 && ./solver 300 100 0.2 && python3 plot_contours.py
```

- `ARCH` 需依顯示卡設定，例如 RTX 20 系列為 `sm_75`、RTX 30 系列為 `sm_86`；預設為 `sm_120`。
- 粒子數 `NF` 與執行緒數 `NP` 定義在原始碼開頭。三個版本的 `NF` 預設值分別為 128、100、1000，重現上表時需統一改為 128。

## 參考文獻

- M. N. Macrossan, M. V. Metchnik, P. A. Pinto, "Hypersonic Flow over a Wedge with a Particle Flux Method"
- P. Woodward, P. Colella, "The Numerical Simulation of Two-Dimensional Fluid Flow with Strong Shocks", *Journal of Computational Physics*, 54, 115–173, 1984
