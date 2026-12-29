#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include <curand_kernel.h>


#define M_PI 3.14159265358979323846


// ==============================================================
// 模擬環境與物理參數設定
// ==============================================================
#define L 3.0f              // 管道長度
#define H 1.0f              // 管道高度
#define CFL 0.25f           // 安全係數 CFL
#define NF 1000            // PFM: 每個網格內生成的虛擬通量粒子數


// 系統全域指標：用於儲存 CPU 端的流場資料
float *rho, *u, *v, *p, *q0, *q1, *q2, *q3;
// 系統全域指標：用於儲存 GPU (Device) 端的流場資料
float *d_rho, *d_u, *d_v, *d_p, *d_q0, *d_q1, *d_q2, *d_q3;
// cuRAND 亂數產生器狀態陣列 (每個網格分配一個獨立狀態)
curandState *d_state;
// 指向 GPU 上儲存全域最小時間步長的變數
float *d_min_dt;

// ==============================================================
// CUDA 底層工具函數
// ==============================================================

// CUDA 原生不支援對 float 型別執行 atomicMin，因此自定義原子比較寫入函數
// 確保在計算全局最小 dt 時，多個 Thread 不會發生 Data Race
__device__ __forceinline__ float atomicMinFloat(float* address, float val) {
    int* address_as_i = (int*)address;
    int old = *address_as_i, assumed;
    do {
        assumed = old;
        old = atomicCAS(address_as_i, assumed,
                        __float_as_int(fminf(val, __int_as_float(assumed))));
    } while (assumed != old);
    return __int_as_float(old);
}


void Allocate_Memory(size_t num_cells) {
    cudaError_t err; // HIP error type
    // Allocate host (CPU) memory
    // 動態分配流場狀態陣列記憶體
    size_t size = num_cells * sizeof(float);
    rho = (float*)malloc(size);
    u   = (float*)malloc(size);
    v   = (float*)malloc(size);
    p   = (float*)malloc(size);
    q0  = (float*)malloc(size);
    q1  = (float*)malloc(size);
    q2  = (float*)malloc(size);
    q3  = (float*)malloc(size);
    // Allocate device memory
    err = cudaMalloc(&d_rho, size); 
    if (err != cudaSuccess) printf("cudaMalloc Error %s (d_rho)\n", cudaGetErrorString(err));
    err = cudaMalloc(&d_u, size);
    if (err != cudaSuccess) printf("cudaMalloc Error %s (d_u)\n", cudaGetErrorString(err));
    err = cudaMalloc(&d_v, size);
    if (err != cudaSuccess) printf("cudaMalloc Error %s (d_v)\n", cudaGetErrorString(err));
    err = cudaMalloc(&d_p, size);
    if (err != cudaSuccess) printf("cudaMalloc Error %s (d_p)\n", cudaGetErrorString(err));
    err = cudaMalloc(&d_q0, size);
    if (err != cudaSuccess) printf("cudaMalloc Error %s (d_q0)\n", cudaGetErrorString(err));
    err = cudaMalloc(&d_q1, size);
    if (err != cudaSuccess) printf("cudaMalloc Error %s (d_q1)\n", cudaGetErrorString(err));
    err = cudaMalloc(&d_q2, size);
    if (err != cudaSuccess) printf("cudaMalloc Error %s (d_q2)\n", cudaGetErrorString(err));
    err = cudaMalloc(&d_q3, size);
    if (err != cudaSuccess) printf("cudaMalloc Error %s (d_q3)\n", cudaGetErrorString(err));
    err = cudaMalloc(&d_state, num_cells * sizeof(curandState));
    if (err != cudaSuccess) printf("cudaMalloc Error %s (d_state)\n", cudaGetErrorString(err));
    err = cudaMalloc(&d_min_dt, sizeof(float));
    if (err != cudaSuccess) printf("cudaMalloc Error %s (d_min_dt)\n", cudaGetErrorString(err));
}



void Free_Memory(size_t num_cells) {
    free(rho);
    free(u);
    free(v);
    free(p);
    free(q0);
    free(q1);
    free(q2);
    free(q3);
    cudaFree(d_rho);
    cudaFree(d_u);
    cudaFree(d_v);
    cudaFree(d_p);
    cudaFree(d_q0);
    cudaFree(d_q1);
    cudaFree(d_q2);
    cudaFree(d_q3);
    cudaFree(d_state);
    cudaFree(d_min_dt);
}

void Send_To_Device(size_t num_cells) {
    // Size of data to send
    size_t size = num_cells * sizeof(float);
    // Send A to the GPU
    cudaMemcpy(d_rho, rho, size, cudaMemcpyHostToDevice);
    cudaMemcpy(d_u, u, size, cudaMemcpyHostToDevice);
    cudaMemcpy(d_v, v, size, cudaMemcpyHostToDevice);
    cudaMemcpy(d_p, p, size, cudaMemcpyHostToDevice);
    cudaMemcpy(d_q0, q0, size, cudaMemcpyHostToDevice);
    cudaMemcpy(d_q1, q1, size, cudaMemcpyHostToDevice);
    cudaMemcpy(d_q2, q2, size, cudaMemcpyHostToDevice);
    cudaMemcpy(d_q3, q3, size, cudaMemcpyHostToDevice);
}

void Get_From_Device(size_t num_cells) {
    // Size of data to send
    size_t size = num_cells * sizeof(float);
    // Send d_a to the host variable h_a
    cudaMemcpy(rho, d_rho, size, cudaMemcpyDeviceToHost);
    cudaMemcpy(u, d_u, size, cudaMemcpyDeviceToHost);
    cudaMemcpy(v, d_v, size, cudaMemcpyDeviceToHost);
    cudaMemcpy(p, d_p, size, cudaMemcpyDeviceToHost);
}

// 將目前的計算網格數值輸出儲存至文字檔中 (使用 float)
void save_results(const char *filename, int NX, int NY, int istep, int jstep, float dx, float dy, float *rho, float *u, float *v, float *p) {
    FILE *f = fopen(filename, "w");
    if (!f) {
        printf("Error: Failed to create or write to file %s\n", filename);
        return;
    }
    // 第一行寫入 X 與 Y 的總單元數，便於後續 Python 讀取重塑矩陣
    fprintf(f, "%d %d\n", NX, NY);
    for (int j = 1; j <= NY; j++) {
        for (int i = 1; i <= NX; i++) {
            float x = (i - 0.5f) * dx; // 單元中心 x 座標
            float y = (j - 0.5f) * dy; // 單元中心 y 座標
            int idx = j * (NX + 2) + i; // 1D 陣列對應的二維索引 (包含 ghost cells 偏置)
            
            // 判斷該單元是否位於固體台階內部
            if (i > istep && j <= jstep) {
                // 如果在台階內部，輸出數值皆為 0（非流體區）
                fprintf(f, "%d %d %.6f %.6f %.6f %.6f %.6f %.6f\n", i, j, x, y, 0.0f, 0.0f, 0.0f, 0.0f);
            } else {
                // 如果是流體單元，輸出真實物理量值
                fprintf(f, "%d %d %.6f %.6f %.6f %.6f %.6f %.6f\n", i, j, x, y, rho[idx], u[idx], v[idx], p[idx]);
            }
        }
    }
    fclose(f);
}

// 粒子通量法 (PFM) 核心函數 (Monte-Carlo Particle Flux Method)
// 透過隨機生成虛擬通量粒子，模擬粒子帶著熱速度跨越網格邊界的行為來計算通量
__device__ void compute_half_flux_pfm(float rho, float un, float ut, float p, float sign, float d_length, float dt, int Nf, 
                           float *f_mass, float *f_normal_mom, float *f_tang_mom, float *f_energy, curandState *state, int state_idx) {
   
    curandState local_state = state[state_idx];
    
    float T = p / rho;        // 計算溫度 (這裡假設氣體常數 R = 1.0f)
    float cm = sqrtf(T);      // 熱速度的標準差 (sigma = sqrt(RT))
    float mp = (rho * d_length) / Nf; // 單個虛擬粒子代表的質量
    
    float sum_mass = 0.0f;
    float sum_nmom = 0.0f;
    float sum_tmom = 0.0f;
    float sum_ener = 0.0f;
    
    // 每個網格生成 Nf 個粒子進行統計抽樣
    for (int k = 0; k < Nf; k++) {
        // 使用 Box-Muller 轉換生成常態分佈的隨機熱速度 cx (標準常態分佈)
        float u1 = curand_uniform(&local_state); 
        float u2 = curand_uniform(&local_state);
        float cx = sqrtf(-2.0f * logf(u1)) * cosf(2.0f * (float)M_PI * u2);
        
        // 粒子的實際法向速度 = 平均流速 + 隨機熱速度
        float vn = un + cm * cx;
        
        // 粒子的初始空間位置 (均勻分佈在當前網格長度 d_length 內)
        float xp = curand_uniform(&local_state) * d_length;
        
        // 經過 dt 時間後的位移
        float d_pos = vn * dt;
        
        // 判斷粒子是否飛越邊界
        int crosses = 0;
        if (sign > 0.0f && xp + d_pos > d_length) crosses = 1; // 往右/上飛越邊界
        if (sign < 0.0f && xp + d_pos < 0.0f) crosses = 1;     // 往左/下飛越邊界
        
        // 如果粒子成功跨越邊界，將它的質量、動量、能量累加進通量統計中
        if (crosses) {
            // 單一粒子的能量 = 動能 (法向 + 切向) + 內部自由度熱能 (雙原子氣體為 2.0 * T)
            float ep = 0.5f * (vn * vn + ut * ut) + 2.0f * T; 
            
            sum_mass += mp;
            sum_nmom += mp * vn;
            sum_tmom += mp * ut;
            sum_ener += mp * ep;
        }
    }
    
    // 將累積的總交換量除以 dt 轉換為通量 (Flux = 量 / 時間)
    // 若 sign < 0，代表通量方向是反向的 (從右至左)，為了配合外層 q_L -= flux 的邏輯，這裡補上一個負號
    float sign_mult = (sign > 0.0f) ? 1.0f : -1.0f;
    *f_mass       = sign_mult * sum_mass / dt;
    *f_normal_mom = sign_mult * sum_nmom / dt;
    *f_tang_mom   = sign_mult * sum_tmom / dt;
    *f_energy     = sign_mult * sum_ener / dt;

    state[state_idx] = local_state;
}

// ==============================================================
// 模組化函數定義
// ==============================================================

void init_grid(int NX, int NY, int istep, int jstep, float *rho, float *u, float *v, float *p, float *q0, float *q1, float *q2, float *q3) {
    for (int j = 1; j <= NY; j++) {
        for (int i = 1; i <= NX; i++) {
            int idx = j * (NX + 2) + i;
            if (i > istep && j <= jstep) {
                // 台階區域：固體壁面，初始化為 0
                rho[idx] = 0.0f;
                u[idx] = 0.0f;
                v[idx] = 0.0f;
                p[idx] = 0.0f;
            } else {
                // 正常的流體通道：流入初值 (密度 1.4, x速度 3.0, y速度 0.0, 壓力 1.0)
                rho[idx] = 1.4f;
                u[idx] = 3.0f;
                v[idx] = 0.0f;
                p[idx] = 1.0f;
            }
            // 計算初始的守恆物理量
            q0[idx] = rho[idx];
            q1[idx] = rho[idx] * u[idx];
            q2[idx] = rho[idx] * v[idx];
            float ke = 0.5f * (u[idx] * u[idx] + v[idx] * v[idx]); // 動能
            float ie = p[idx] / (0.4f * rho[idx]);                 // 內能 (比熱比 gamma = 1.4)
            q3[idx] = rho[idx] * (ke + ie);                       // 總能量
        }
    }
}
__global__ void init_curand_kernel(curandState *state, unsigned long long seed, int num_cells) {
    int idx = blockIdx.x * blockDim.x + threadIdx.x;
    if (idx < num_cells) {
        // 參數：(全域種子, 每個 Thread 獨立的序列號, offset, 儲存狀態的指標)
        // 這裡把 idx 傳進去，確保每個 Thread 抽出的亂數序列都不一樣！
        curand_init(seed, idx, 0, &state[idx]);
    }
}

__global__ void compute_dt(int NX, int NY, int istep, int jstep, float DX, float DY, float *rho, float *u, float *v, float *p, float *d_min_dt) {
    int xcell = blockDim.x * blockIdx.x + threadIdx.x;
    int ycell = blockDim.y * blockIdx.y + threadIdx.y;
    if (xcell < 1 || xcell > NX || ycell < 1 || ycell > NY) return;
    if (xcell > istep && ycell <= jstep) return; // 跳過固體台階內部
    int idx = ycell * (NX + 2) + xcell;
    float a = sqrtf(1.4f * p[idx] / rho[idx]); // 當前單元聲速
    float dt_x = DX / (fabsf(u[idx]) + a);     // X 方向波傳播時間
    float dt_y = DY / (fabsf(v[idx]) + a);     // Y 方向波傳播時間
    float dt_cell = (dt_x < dt_y) ? dt_x : dt_y;
    atomicMinFloat(d_min_dt, dt_cell);
}


__global__ void apply_bcs_x(int NX, int NY, int istep, int jstep, float *rho, float *u, float *v, float *p) {
    int ycell = blockDim.y * blockIdx.y + threadIdx.y;
    if (ycell < 1 || ycell > NY) return;
    
    // 左側邊界 (i=0) - Mach 3 流入
    int idx_L0 = ycell * (NX + 2) + 0;
    rho[idx_L0] = 1.4f; u[idx_L0] = 3.0f; v[idx_L0] = 0.0f; p[idx_L0] = 1.0f;
    
    // 右側邊界 (i=NX+1) - 零梯度自由流出
    int idx_RNX = ycell * (NX + 2) + NX;
    int idx_RNX_ghost = ycell * (NX + 2) + (NX + 1);
    rho[idx_RNX_ghost] = rho[idx_RNX];
    u[idx_RNX_ghost] = u[idx_RNX];
    v[idx_RNX_ghost] = v[idx_RNX];
    p[idx_RNX_ghost] = p[idx_RNX];
    
    // 台階垂直壁面 (i=istep+1, j<=jstep) - 反射牆 (x速度反轉)
    if (ycell <= jstep) {
        int idx_step_fluid = ycell * (NX + 2) + istep;
        int idx_step_ghost = ycell * (NX + 2) + (istep + 1);
        rho[idx_step_ghost] = rho[idx_step_fluid];
        u[idx_step_ghost] = -u[idx_step_fluid];
        v[idx_step_ghost] = v[idx_step_fluid];
        p[idx_step_ghost] = p[idx_step_fluid];
    }
}


__global__ void apply_bcs_y(int NX, int NY, int istep, int jstep, float *rho, float *u, float *v, float *p) {
    int xcell = blockDim.x * blockIdx.x + threadIdx.x;
    if (xcell < 1 || xcell > NX) return;
    
    // 下側邊界 (ycell=0) - 台階前的底部反射牆
    if (xcell <= istep) {
        int idx_fluid = 1 * (NX + 2) + xcell;
        int idx_ghost = 0 * (NX + 2) + xcell;
        rho[idx_ghost] = rho[idx_fluid];
        u[idx_ghost] = u[idx_fluid];
        v[idx_ghost] = -v[idx_fluid];
        p[idx_ghost] = p[idx_fluid];
    } else {
        // 台階水平壁面 (ycell=jstep, xcell>istep) - 水平反射牆
        int idx_fluid = (jstep + 1) * (NX + 2) + xcell;
        int idx_ghost = jstep * (NX + 2) + xcell;
        rho[idx_ghost] = rho[idx_fluid];
        u[idx_ghost] = u[idx_fluid];
        v[idx_ghost] = -v[idx_fluid];
        p[idx_ghost] = p[idx_fluid];
    }
    
    // 上側邊界 (ycell=NY+1) - 頂部反射牆
    int idx_T_fluid = NY * (NX + 2) + xcell;
    int idx_T_ghost = (NY + 1) * (NX + 2) + xcell;
    rho[idx_T_ghost] = rho[idx_T_fluid];
    u[idx_T_ghost] = u[idx_T_fluid];
    v[idx_T_ghost] = -v[idx_T_fluid];
    p[idx_T_ghost] = p[idx_T_fluid];
}


__global__ void update_x_flux(int NX, int NY, int istep, int jstep, float DX, float dt, float *rho, float *u, float *v, float *p, float *q0, float *q1, float *q2, float *q3, curandState *state) {
    int xcell = blockDim.x * blockIdx.x + threadIdx.x;
    int ycell = blockDim.y * blockIdx.y + threadIdx.y;
    if (ycell < 1 || ycell > NY || xcell > NX) return;
    if (xcell >= istep + 1 && ycell <= jstep) return;
            
    int idx_L = ycell * (NX + 2) + xcell;
    int idx_R = ycell * (NX + 2) + (xcell + 1);
            
    float r_L = rho[idx_L], u_L = u[idx_L], v_L = v[idx_L], p_L = p[idx_L];
    float r_R = rho[idx_R], u_R = u[idx_R], v_R = v[idx_R], p_R = p[idx_R];
            
    // PFM 粒子通量計算
    float fm_mass_L, fm_normal_L, fm_tang_L, fm_energy_L;
    float fm_mass_R, fm_normal_R, fm_tang_R, fm_energy_R;
    
    int state_idx = ycell * (NX + 2) + xcell;
            
    compute_half_flux_pfm(r_L, u_L, v_L, p_L,  1.0f, DX, dt, NF, &fm_mass_L, &fm_normal_L, &fm_tang_L, &fm_energy_L, state, state_idx);
    compute_half_flux_pfm(r_R, u_R, v_R, p_R, -1.0f, DX, dt, NF, &fm_mass_R, &fm_normal_R, &fm_tang_R, &fm_energy_R, state, state_idx);
            
    // 兩半通量相加得到介面上的淨通量
    float f_mass   = fm_mass_L   + fm_mass_R;
    float f_x_mom  = fm_normal_L + fm_normal_R;
    float f_y_mom  = fm_tang_L   + fm_tang_R;
    float f_energy = fm_energy_L + fm_energy_R;
            
    // 更新左側的活流體單元
    if (xcell >= 1) {
        int idx_L = ycell * (NX + 2) + xcell;
        atomicAdd(&q0[idx_L], -dt / DX * f_mass);
        atomicAdd(&q1[idx_L], -dt / DX * f_x_mom);
        atomicAdd(&q2[idx_L], -dt / DX * f_y_mom);
        atomicAdd(&q3[idx_L], -dt / DX * f_energy);
    }
    // 更新右側的活流體單元
    if (xcell + 1 <= NX && !(xcell + 1 > istep && ycell <= jstep)) {
        int idx_R = ycell * (NX + 2) + (xcell + 1);
        atomicAdd(&q0[idx_R], dt / DX * f_mass);
        atomicAdd(&q1[idx_R], dt / DX * f_x_mom);
        atomicAdd(&q2[idx_R], dt / DX * f_y_mom);
        atomicAdd(&q3[idx_R], dt / DX * f_energy);
    }
}


__global__ void update_y_flux(int NX, int NY, int istep, int jstep, float DY, float dt, float *rho, float *u, float *v, float *p, float *q0, float *q1, float *q2, float *q3, curandState *state) {
    int xcell = blockDim.x * blockIdx.x + threadIdx.x;
    int ycell = blockDim.y * blockIdx.y + threadIdx.y;
    if (xcell < 1 || xcell > NX || ycell > NY) return;
           // 如果介面兩端完全位於台階內部，跳過計算
    if (xcell > istep && ycell < jstep) return;
            
    int idx_B = ycell * (NX + 2) + xcell;
    int idx_T = (ycell + 1) * (NX + 2) + xcell;
            
    float r_B = rho[idx_B], u_B = u[idx_B], v_B = v[idx_B], p_B = p[idx_B];
    float r_T = rho[idx_T], u_T = u[idx_T], v_T = v[idx_T], p_T = p[idx_T];
            
    // PFM 粒子通量計算 (注意：這裡的法向是 Y 速度 v，切向是 X 速度 u)
    float gm_mass_B, gm_normal_B, gm_tang_B, gm_energy_B;
    float gm_mass_T, gm_normal_T, gm_tang_T, gm_energy_T;
    
    int state_idx = ycell * (NX + 2) + xcell;
            
    compute_half_flux_pfm(r_B, v_B, u_B, p_B,  1.0f, DY, dt, NF, &gm_mass_B, &gm_normal_B, &gm_tang_B, &gm_energy_B, state, state_idx);
    compute_half_flux_pfm(r_T, v_T, u_T, p_T, -1.0f, DY, dt, NF, &gm_mass_T, &gm_normal_T, &gm_tang_T, &gm_energy_T, state, state_idx);
            
    float g_mass   = gm_mass_B   + gm_mass_T;
    float g_y_mom  = gm_normal_B + gm_normal_T; // 法向動量即為 Y 方向動量
    float g_x_mom  = gm_tang_B   + gm_tang_T;   // 切向動量即為 X 方向動量
    float g_energy = gm_energy_B + gm_energy_T;
            
    // 更新下側活流體單元
    if (ycell >= 1 && !(xcell > istep && ycell <= jstep)) {
        int idx_B = ycell * (NX + 2) + xcell;
        atomicAdd(&q0[idx_B], -dt / DY * g_mass);
        atomicAdd(&q1[idx_B], -dt / DY * g_x_mom);
        atomicAdd(&q2[idx_B], -dt / DY * g_y_mom);
        atomicAdd(&q3[idx_B], -dt / DY * g_energy);
    }
    // 更新上側活流體單元
    if (ycell + 1 <= NY) {
        int idx_T = (ycell + 1) * (NX + 2) + xcell;
        atomicAdd(&q0[idx_T], dt / DY * g_mass);
        atomicAdd(&q1[idx_T], dt / DY * g_x_mom);
        atomicAdd(&q2[idx_T], dt / DY * g_y_mom);
        atomicAdd(&q3[idx_T], dt / DY * g_energy);
    }
}

__global__ void update_primitives(int NX, int NY, int istep, int jstep, float *rho, float *u, float *v, float *p, float *q0, float *q1, float *q2, float *q3) {
    int xcell = blockDim.x * blockIdx.x + threadIdx.x;
    int ycell = blockDim.y * blockIdx.y + threadIdx.y;
    if (xcell < 1 || xcell > NX || ycell < 1 || ycell > NY) return;
    if (xcell > istep && ycell <= jstep) return; // 排除固體台階內部
    int idx = ycell * (NX + 2) + xcell;
            
    // 從守恆量解碼回基本變量
    rho[idx] = q0[idx];
    u[idx] = q1[idx] / rho[idx];
    v[idx] = q2[idx] / rho[idx];
    float ke = 0.5f * (u[idx] * u[idx] + v[idx] * v[idx]);
    float total_e = q3[idx] / rho[idx];
    float ie = total_e - ke;
    p[idx] = 0.4f * rho[idx] * ie; // p = (gamma-1) * rho * e
            
    // 數值安全防護機制：避免密度或壓力產生負值，確保穩定性
    if (rho[idx] < 1e-6f) rho[idx] = 1e-6f;
    if (p[idx] < 1e-6f) p[idx] = 1e-6f;
            
    // 如果觸發防護，重新同步守恆變量數值
    q0[idx] = rho[idx];
    q1[idx] = rho[idx] * u[idx];
    q2[idx] = rho[idx] * v[idx];
    q3[idx] = rho[idx] * (ke + p[idx] / (0.4f * rho[idx]));
}

// ==============================================================
// 主程式 (Main Routine)
// ==============================================================
int main(int argc, char **argv) {
    // 命令列參數檢查
    if (argc != 4) {
        printf("Usage: %s <NX> <NY> <t_max>\n", argv[0]);
        return 1;
    }
    
    int NX = atoi(argv[1]);             // X 方向單元數
    int NY = atoi(argv[2]);             // Y 方向單元數
    float T_MAX = (float)atof(argv[3]); // 模擬終止時間
    
    // 數值範疇有效性驗證
    if (NX <= 10 || NX >= 5000 || NY <= 10 || NY >= 5000) {
        printf("Error: Grid sizes NX and NY must be larger than 10 and less than 5000\n");
        return 1;
    }
    if (T_MAX <= 0.0f || T_MAX >= 5.0f) {
        printf("Error: Max time must be larger than 0 and less than 5.0\n");
        return 1;
    }
    
    float DX = L / NX; // X 方向單元網格大小
    float DY = H / NY; // Y 方向單元網格大小
    
    // 根據物理邊界設定台階的格點邊界索引
    int istep = (int)(0.2f * NX + 0.5f); // 台階的 X 軸起始格點索引
    int jstep = (int)(0.2f * NY + 0.5f); // 台階的 Y 軸高度格點索引
    size_t num_cells = (NX + 2) * (NY + 2);
    
    printf("Grid Size: %d x %d\n", NX, NY);
    printf("Step location index: istep=%d, jstep=%d\n", istep, jstep);
    printf("Simulating to time: %.2f\n", T_MAX);
    printf("NF = %d\n", NF);
    

    Allocate_Memory(num_cells);
    int no_threads_x = 16;   // No. threads in the X direction
    int no_threads_y = 16;   // No. threads in the Y direction
    dim3 Thread(no_threads_x, no_threads_y);
    dim3 Grid_2D((NX + 2 + Thread.x - 1)/Thread.x, (NY + 2 + Thread.y - 1)/Thread.y);
    
    // 1. 初始化網格狀態
    init_grid(NX, NY, istep, jstep, rho, u, v, p, q0, q1, q2, q3);
    
    int threadsPerBlock = 256;
    int blocksPerGrid = (num_cells + threadsPerBlock - 1) / threadsPerBlock;
    init_curand_kernel<<<blocksPerGrid, threadsPerBlock>>>(d_state, 1234ULL, num_cells);
    Send_To_Device(num_cells);

    float t = 0.0f; // 模擬時間起點
    
    // 確保不會再使用到舊的 srand，改由 cuRAND 負責亂數產生
    // srand(42);
    
    // ==========================================
    // 主要時間疊代迴圈
    // ==========================================
    while (t < T_MAX) {
        // 2. 計算時間步長 dt
        float h_min_dt = 1e10f;
        cudaMemcpy(d_min_dt, &h_min_dt, sizeof(float), cudaMemcpyHostToDevice);
        compute_dt<<<Grid_2D, Thread>>>(NX, NY, istep, jstep, DX, DY, d_rho, d_u, d_v, d_p, d_min_dt);
        cudaMemcpy(&h_min_dt, d_min_dt, sizeof(float), cudaMemcpyDeviceToHost);
        float dt = CFL * h_min_dt;
        
        // 限制最後一步以精確降落到 T_MAX
        if (t + dt > T_MAX) {
            dt = T_MAX - t;
        }
        
        // 3. 準備 X 邊界條件並計算 X 方向通量
        apply_bcs_x<<<Grid_2D, Thread>>>(NX, NY, istep, jstep, d_rho, d_u, d_v, d_p);
        update_x_flux<<<Grid_2D, Thread>>>(NX, NY, istep, jstep, DX, dt, d_rho, d_u, d_v, d_p, d_q0, d_q1, d_q2, d_q3, d_state);
        
        // 4. 準備 Y 邊界條件並計算 Y 方向通量
        apply_bcs_y<<<Grid_2D, Thread>>>(NX, NY, istep, jstep, d_rho, d_u, d_v, d_p);
        update_y_flux<<<Grid_2D, Thread>>>(NX, NY, istep, jstep, DY, dt, d_rho, d_u, d_v, d_p, d_q0, d_q1, d_q2, d_q3, d_state);
        
        // 5. 將守恆量轉換為物理變量
        update_primitives<<<Grid_2D, Thread>>>(NX, NY, istep, jstep, d_rho, d_u, d_v, d_p, d_q0, d_q1, d_q2, d_q3);
        
        t += dt; // 時間步長推進
    }
    Get_From_Device(num_cells);
    // 模擬結束後，輸出最終的計算結果至 results.txt
    save_results("results.txt", NX, NY, istep, jstep, DX, DY, rho, u, v, p);
    printf("Final simulation data successfully saved to results.txt\n");
    
    Free_Memory(num_cells);
    return 0;
}
