#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <string.h>
#include <omp.h>

#define NP 4
#define M_PI 3.14159265358979323846


// ==============================================================
// 模擬環境與物理參數設定
// ==============================================================
#define L 3.0f              // 管道長度
#define H 1.0f              // 管道高度
#define CFL 0.25f           // 安全係數 
#define NF 100               // PFM: 每個網格內生成的虛擬通量粒子數

// 將目前的計算網格數值輸出儲存至文字檔中
void save_results(const char *filename, int NX, int NY, int istep, int jstep, float dx, float dy, float *rho, float *u, float *v, float *p) {
    FILE *f = fopen(filename, "w");
    if (!f) {
        printf("Error: Failed to create or write to file %s\n", filename);
        return;
    }
    // 第一行寫入 X 與 Y 的總數
    fprintf(f, "%d %d\n", NX, NY);
    for (int j = 1; j <= NY; j++) {
        for (int i = 1; i <= NX; i++) {
            float x = (i - 0.5f) * dx; // Cell 中心 x 座標
            float y = (j - 0.5f) * dy; // Cell 中心 y 座標
            int idx = j * (NX + 2) + i; // 1D 陣列對應的2D index
            
            // 是否位於固體台階內部
            if (i > istep && j <= jstep) {
                // 如果在台階內部，輸出數值皆為 0
                fprintf(f, "%d %d %.6f %.6f %.6f %.6f %.6f %.6f\n", i, j, x, y, 0.0f, 0.0f, 0.0f, 0.0f);
            } else {
                // 如果是流體Cell，輸出真實物理量值
                fprintf(f, "%d %d %.6f %.6f %.6f %.6f %.6f %.6f\n", i, j, x, y, rho[idx], u[idx], v[idx], p[idx]);
            }
        }
    }
    fclose(f);
}

// 粒子通量法 (PFM) 核心函數 (Monte-Carlo Particle Flux Method)
// 透過隨機生成虛擬通量粒子，模擬粒子帶著熱速度跨越網格邊界的行為來計算通量
void compute_half_flux_pfm(float rho, float un, float ut, float p, float sign, float d_length, float dt, int Nf, 
                           float *f_mass, float *f_normal_mom, float *f_tang_mom, float *f_energy) {

    // 每個執行緒專屬的 Thread-Local Seed
    static __thread unsigned int seed = 0;
    static __thread int initialized = 0;
    if (!initialized) {
        seed = 42 + omp_get_thread_num(); // 確保每個thread拿到不同的種子
        initialized = 1;
    }

    float T = p / rho;        // 計算溫度 (氣體常數 R = 1.0f)
    float cm = sqrtf(T);      // 熱速度的標準差 (sigma = sqrt(RT))
    float mp = (rho * d_length) / Nf; // 單個虛擬粒子代表的質量
    
    float sum_mass = 0.0f;
    float sum_nmom = 0.0f;
    float sum_tmom = 0.0f;
    float sum_ener = 0.0f;
    
    // 每個網格生成 Nf 個粒子進行統計抽樣
    for (int k = 0; k < Nf; k++) {
        // 使用 Box-Muller 轉換生成常態分佈的隨機熱速度 cx
        float u1 = ((float)rand_r(&seed) + 1.0f) / ((float)RAND_MAX + 2.0f);
        float u2 = ((float)rand_r(&seed) + 1.0f) / ((float)RAND_MAX + 2.0f);
        float cx = sqrtf(-2.0f * logf(u1)) * cosf(2.0f * (float)M_PI * u2);
        
        // 粒子的實際法向速度 = 平均流速 + 隨機熱速度
        float vn = un + cm * cx;
        
        // 粒子的初始空間位置 (均勻分佈在當前網格長度 d_length 內)
        float xp = ((float)rand_r(&seed) / RAND_MAX) * d_length;
        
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

float compute_dt(int NX, int NY, int istep, int jstep, float DX, float DY, float *rho, float *u, float *v, float *p) {
    float min_dt = 1e10f;
    for (int j = 1; j <= NY; j++) {
        for (int i = 1; i <= NX; i++) {
            if (i > istep && j <= jstep) continue; // 跳過固體台階內部
            int idx = j * (NX + 2) + i;
            float a = sqrtf(1.4f * p[idx] / rho[idx]); // 當前單元聲速
            float dt_x = DX / (fabsf(u[idx]) + a);     // X 方向波傳播時間
            float dt_y = DY / (fabsf(v[idx]) + a);     // Y 方向波傳播時間
            float dt_cell = (dt_x < dt_y) ? dt_x : dt_y;
            if (dt_cell < min_dt) {
                min_dt = dt_cell;
            }
        }
    }
    return CFL * min_dt;
}

void apply_bcs_x(int NX, int NY, int istep, int jstep, float *rho, float *u, float *v, float *p, int j) {
        // 左側邊界 (i=0) - Mach 3 流入
        int idx_L0 = j * (NX + 2) + 0;
        rho[idx_L0] = 1.4f; u[idx_L0] = 3.0f; v[idx_L0] = 0.0f; p[idx_L0] = 1.0f;
        
        // 右側邊界 (i=NX+1) - 零梯度自由流出
        int idx_RNX = j * (NX + 2) + NX;
        int idx_RNX_ghost = j * (NX + 2) + (NX + 1);
        rho[idx_RNX_ghost] = rho[idx_RNX];
        u[idx_RNX_ghost] = u[idx_RNX];
        v[idx_RNX_ghost] = v[idx_RNX];
        p[idx_RNX_ghost] = p[idx_RNX];
        
        // 台階垂直壁面 (i=istep+1, j<=jstep) - 反射牆 (x速度反轉)
        if (j <= jstep) {
            int idx_step_fluid = j * (NX + 2) + istep;
            int idx_step_ghost = j * (NX + 2) + (istep + 1);
            rho[idx_step_ghost] = rho[idx_step_fluid];
            u[idx_step_ghost] = -u[idx_step_fluid];
            v[idx_step_ghost] = v[idx_step_fluid];
            p[idx_step_ghost] = p[idx_step_fluid];
        }
}


void apply_bcs_y(int NX, int NY, int istep, int jstep, float *rho, float *u, float *v, float *p, int i) {
        // 下側邊界 (j=0) - 台階前的底部反射牆
        if (i <= istep) {
            int idx_fluid = 1 * (NX + 2) + i;
            int idx_ghost = 0 * (NX + 2) + i;
            rho[idx_ghost] = rho[idx_fluid];
            u[idx_ghost] = u[idx_fluid];
            v[idx_ghost] = -v[idx_fluid];
            p[idx_ghost] = p[idx_fluid];
        } else {
            // 台階水平壁面 (j=jstep, i>istep) - 水平反射牆
            int idx_fluid = (jstep + 1) * (NX + 2) + i;
            int idx_ghost = jstep * (NX + 2) + i;
            rho[idx_ghost] = rho[idx_fluid];
            u[idx_ghost] = u[idx_fluid];
            v[idx_ghost] = -v[idx_fluid];
            p[idx_ghost] = p[idx_fluid];
        }
        
        // 上側邊界 (j=NY+1) - 頂部反射牆
        int idx_T_fluid = NY * (NX + 2) + i;
        int idx_T_ghost = (NY + 1) * (NX + 2) + i;
        rho[idx_T_ghost] = rho[idx_T_fluid];
        u[idx_T_ghost] = u[idx_T_fluid];
        v[idx_T_ghost] = -v[idx_T_fluid];
        p[idx_T_ghost] = p[idx_T_fluid];
}

void update_x_flux(int NX, int NY, int istep, int jstep, float DX, float dt, float *rho, float *u, float *v, float *p, float *q0, float *q1, float *q2, float *q3, int i, int j) {
            // 如果介面兩端完全位於台階內部，則無需計算通量
            if (i >= istep + 1 && j <= jstep) return;
            
            int idx_L = j * (NX + 2) + i;
            int idx_R = j * (NX + 2) + (i + 1);
            
            float r_L = rho[idx_L], u_L = u[idx_L], v_L = v[idx_L], p_L = p[idx_L];
            float r_R = rho[idx_R], u_R = u[idx_R], v_R = v[idx_R], p_R = p[idx_R];
            
            // PFM 粒子通量計算
            float fm_mass_L, fm_normal_L, fm_tang_L, fm_energy_L;
            float fm_mass_R, fm_normal_R, fm_tang_R, fm_energy_R;
            
            compute_half_flux_pfm(r_L, u_L, v_L, p_L,  1.0f, DX, dt, NF, &fm_mass_L, &fm_normal_L, &fm_tang_L, &fm_energy_L);
            compute_half_flux_pfm(r_R, u_R, v_R, p_R, -1.0f, DX, dt, NF, &fm_mass_R, &fm_normal_R, &fm_tang_R, &fm_energy_R);
            
            // 兩半通量相加得到介面上的淨通量
            float f_mass   = fm_mass_L   + fm_mass_R;
            float f_x_mom  = fm_normal_L + fm_normal_R;
            float f_y_mom  = fm_tang_L   + fm_tang_R;
            float f_energy = fm_energy_L + fm_energy_R;
            
            // 更新左側的活流體單元
            if (i >= 1) {
                int idx_L = j * (NX + 2) + i;
                q0[idx_L] -= dt / DX * f_mass;
                q1[idx_L] -= dt / DX * f_x_mom;
                q2[idx_L] -= dt / DX * f_y_mom;
                q3[idx_L] -= dt / DX * f_energy;
            }
            // 更新右側的活流體單元
            if (i + 1 <= NX && !(i + 1 > istep && j <= jstep)) {
                int idx_R = j * (NX + 2) + (i + 1);
                q0[idx_R] += dt / DX * f_mass;
                q1[idx_R] += dt / DX * f_x_mom;
                q2[idx_R] += dt / DX * f_y_mom;
                q3[idx_R] += dt / DX * f_energy;
            }
        }


void update_y_flux(int NX, int NY, int istep, int jstep, float DY, float dt, float *rho, float *u, float *v, float *p, float *q0, float *q1, float *q2, float *q3, int i, int j) {

            // 如果介面兩端完全位於台階內部，跳過計算
            if (i > istep && j < jstep) return;
            
            int idx_B = j * (NX + 2) + i;
            int idx_T = (j + 1) * (NX + 2) + i;
            
            float r_B = rho[idx_B], u_B = u[idx_B], v_B = v[idx_B], p_B = p[idx_B];
            float r_T = rho[idx_T], u_T = u[idx_T], v_T = v[idx_T], p_T = p[idx_T];
            
            // PFM 粒子通量計算 (注意：這裡的法向是 Y 速度 v，切向是 X 速度 u)
            float gm_mass_B, gm_normal_B, gm_tang_B, gm_energy_B;
            float gm_mass_T, gm_normal_T, gm_tang_T, gm_energy_T;
            
            compute_half_flux_pfm(r_B, v_B, u_B, p_B,  1.0f, DY, dt, NF, &gm_mass_B, &gm_normal_B, &gm_tang_B, &gm_energy_B);
            compute_half_flux_pfm(r_T, v_T, u_T, p_T, -1.0f, DY, dt, NF, &gm_mass_T, &gm_normal_T, &gm_tang_T, &gm_energy_T);
            
            float g_mass   = gm_mass_B   + gm_mass_T;
            float g_y_mom  = gm_normal_B + gm_normal_T; // 法向動量即為 Y 方向動量
            float g_x_mom  = gm_tang_B   + gm_tang_T;   // 切向動量即為 X 方向動量
            float g_energy = gm_energy_B + gm_energy_T;
            
            // 更新下側活流體單元
            if (j >= 1 && !(i > istep && j <= jstep)) {
                int idx_B = j * (NX + 2) + i;
                q0[idx_B] -= dt / DY * g_mass;
                q1[idx_B] -= dt / DY * g_x_mom;
                q2[idx_B] -= dt / DY * g_y_mom;
                q3[idx_B] -= dt / DY * g_energy;
            }
            // 更新上側活流體單元
            if (j + 1 <= NY) {
                int idx_T = (j + 1) * (NX + 2) + i;
                q0[idx_T] += dt / DY * g_mass;
                q1[idx_T] += dt / DY * g_x_mom;
                q2[idx_T] += dt / DY * g_y_mom;
                q3[idx_T] += dt / DY * g_energy;
            }
        }


void update_primitives(int NX, int NY, int istep, int jstep, float *rho, float *u, float *v, float *p, float *q0, float *q1, float *q2, float *q3, int i, int j) {
            if (i > istep && j <= jstep) return; // 排除固體台階內部
            int idx = j * (NX + 2) + i;
            
            // 從守恆量 decode 回基本變量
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
    
    // 數值範圍有效性檢查
    if (NX <= 10 || NX >= 5000 || NY <= 10 || NY >= 5000) {
        printf("Error: Grid sizes NX and NY must be larger than 10 and less than 5000\n");
        return 1;
    }
    if (T_MAX <= 0.0f || T_MAX >= 5.0f) {
        printf("Error: Max time must be larger than 0 and less than 5.0\n");
        return 1;
    }
    
    float DX = L / NX; // X 方向Cell網格大小
    float DY = H / NY; // Y 方向Cell網格大小
    
    // 根據物理邊界設定台階的Cell邊界索引
    int istep = (int)(0.2f * NX + 0.5f); // 台階的 X 軸起始Cell index
    int jstep = (int)(0.2f * NY + 0.5f); // 台階的 Y 軸高度Cell index
    
    printf("Grid Size: %d x %d\n", NX, NY);
    printf("Step location index: istep=%d, jstep=%d\n", istep, jstep);
    printf("Simulating to time: %.2f\n", T_MAX);
    printf("NF = %d\n", NF);
    
    // 動態分配流場狀態陣列記憶體
    size_t num_cells = (NX + 2) * (NY + 2);
    float *rho = malloc(num_cells * sizeof(float));
    float *u   = malloc(num_cells * sizeof(float));
    float *v   = malloc(num_cells * sizeof(float));
    float *p   = malloc(num_cells * sizeof(float));
    float *q0  = malloc(num_cells * sizeof(float));
    float *q1  = malloc(num_cells * sizeof(float));
    float *q2  = malloc(num_cells * sizeof(float));
    float *q3  = malloc(num_cells * sizeof(float));
    
    if (!rho || !u || !v || !p || !q0 || !q1 || !q2 || !q3) {
        printf("Error: Memory allocation failed\n");
        return 1;
    }

    float t = 0.0f; // 模擬時間起點

    float dt;// 時間步長 
    
    // 1. 初始化網格狀態
    omp_set_num_threads(NP);
    #pragma omp parallel 
    {//Create threads
    #pragma omp for
    for (int j = 1; j <= NY; j++) {
        for (int i = 1; i <= NX; i++) {
            init_grid(NX, NY, istep, jstep, rho, u, v, p, q0, q1, q2, q3);
        }
    }
    // 主要時間疊代迴圈
    while (t < T_MAX) {
    // 2. 計算時間步長 dt
        #pragma omp single
        {
        dt = compute_dt(NX, NY, istep, jstep, DX, DY, rho, u, v, p);
        
        // 限制最後一步以精確降落到 T_MAX
        if (t + dt > T_MAX) {
            dt = T_MAX - t;
        }
        }
        // 3. 準備 X 邊界條件並計算 X 方向通量
        #pragma omp for
        for (int j = 1; j <= NY; j++) {
            apply_bcs_x(NX, NY, istep, jstep, rho, u, v, p, j);
        }
        #pragma omp for
        for (int j = 1; j <= NY; j++) {
            for (int i = 0; i <= NX; i++) {
                update_x_flux(NX, NY, istep, jstep, DX, dt, rho, u, v, p, q0, q1, q2, q3, i, j);
            }
        }
        // 4. 準備 Y 邊界條件並計算 Y 方向通量
        #pragma omp for
        for (int i = 1; i <= NX; i++) {
            apply_bcs_y(NX, NY, istep, jstep, rho, u, v, p, i);
        }
        #pragma omp for 
        for (int i = 1; i <= NX; i++) {
            for (int j = 0; j <= NY; j++) {
                update_y_flux(NX, NY, istep, jstep, DY, dt, rho, u, v, p, q0, q1, q2, q3, i, j);
            }
        }
        // 5. 將守恆量轉換為物理變量
        #pragma omp for
        for (int j = 1; j <= NY; j++) {
            for (int i = 1; i <= NX; i++) {
                update_primitives(NX, NY, istep, jstep, rho, u, v, p, q0, q1, q2, q3, i, j);
            }
        }
        #pragma omp single
        {
        t += dt; // 時間步長推進
        }
    }
    }//Kill thread
    // 模擬結束後，輸出最終的計算結果至 results.txt
    save_results("results.txt", NX, NY, istep, jstep, DX, DY, rho, u, v, p);
    printf("Final simulation data successfully saved to results.txt\n");
    // 釋放記憶體
    free(rho); free(u); free(v); free(p);
    free(q0); free(q1); free(q2); free(q3);
    
    return 0;
}