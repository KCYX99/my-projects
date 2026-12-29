import sys
import os
import numpy as np
import matplotlib.pyplot as plt
import matplotlib.patches as patches

def main():
    # 預設讀取的模擬輸出資料檔與儲存的圖片名稱
    input_file = "results.txt"
    if len(sys.argv) > 1:
        input_file = sys.argv[1] # 如果有命令列參數，使用傳入的檔名
    
    # 檢查輸入檔案是否存在
    if not os.path.exists(input_file):
        print(f"Error: Input file '{input_file}' not found.")
        sys.exit(1)
        
    output_file = "density.png" # 輸出的等值線圖名稱
         
    print(f"Loading data from {input_file}...")
    
    # 從檔案第一行 header 讀取網格大小 (NX 與 NY)
    with open(input_file, "r") as f:
        header = f.readline().strip().split()
        NX = int(header[0])
        NY = int(header[1])
        
    # 載入所有單元的格點資料 (自動跳過第一行 header)
    data = np.loadtxt(input_file, skiprows=1)
    
    # 提取我們需要的數據欄位 (第3、4欄為 x, y 座標，第5欄為密度 rho)
    x = data[:, 2]
    y = data[:, 3]
    rho = data[:, 4]
    
    # 將一維資料陣列重塑為二維的網格矩陣格式 (大小為 NY x NX)
    X = x.reshape((NY, NX))
    Y = y.reshape((NY, NX))
    RHO = rho.reshape((NY, NX))
    
    # 遮蔽固體台階內部區域：不使用 np.nan (會導致 matplotlib 邊界插值產生垂直斷層假影)
    # 而是將流體的數值往台階內部延伸，讓等值線平滑過渡，最後再由灰色矩形完美蓋住
    istep = int(0.2 * NX + 0.5)
    jstep = int(0.2 * NY + 0.5)
    
    for j in range(jstep):
        # 將 X=0.6 邊界左側的流體數值水平延伸進台階內部
        RHO[j, istep:] = RHO[j, istep-1]
    for j in range(jstep):
        for i in range(istep, NX):
            # 再將台階頂部 Y=0.2 上方的流體數值往下混合，確保轉角插值完美平滑
            RHO[j, i] = (RHO[j, i] + RHO[jstep, i]) * 0.5
    
    # 設定畫布大小與解析度 (DPI=300 可以輸出印刷級的高清圖片)
    plt.figure(figsize=(12, 4.5), dpi=300)
    plt.rcParams['font.family'] = 'sans-serif'
    # 優先選用系統常見的中英文字體以防止中文亂碼或符號遺失
    plt.rcParams['font.sans-serif'] = ['DejaVu Sans', 'Arial', 'Helvetica', 'Liberation Sans']
    
    # 設定密度的等值線分佈範圍：通常 Mach 3 撞擊台階後，密度會從 1.4 上升至接近 6.0 的高密區
    levels = np.linspace(0.1, 6.5, 80)
    
    # 使用 contourf 繪製填色等值線，'jet' 漸層色板 (藍-綠-黃-紅) 非常適合呈現超音速激波的強弱變化
    cp = plt.contourf(X, Y, RHO, levels=levels, cmap='jet', extend='both')
    
    # 側邊加入漸層色條，標記數值與顏色的對應關係
    cbar = plt.colorbar(cp, fraction=0.015, pad=0.04)
    cbar.set_label('Density ($\\rho$)', fontsize=10, fontweight='bold')
    
    # 繪製台階實體形狀：在 x=0.6 處，覆蓋一個寬度為 2.4、高度為 0.2 的灰色矩形以代表台階
    step_rect = patches.Rectangle((0.6, 0.0), 2.4, 0.2, facecolor='#7f7f7f', edgecolor='black', linewidth=1.5, zorder=5)
    plt.gca().add_patch(step_rect)
    
    # Setup plot title and labels in English
    plt.title("Density Contours - Supersonic Flow Over Step (Single thread)", fontsize=12, fontweight='bold', pad=10)
    plt.xlabel("X (m)", fontsize=10, fontweight='bold')
    plt.ylabel("Y (m)", fontsize=10, fontweight='bold')
    plt.xlim(0.0, 3.0)
    plt.ylim(0.0, 1.0)
    
    # 強制設定 X 與 Y 的物理比例為 1:1，以避免流場變形
    plt.gca().set_aspect('equal', adjustable='box')
    plt.tight_layout()
    
    # 存檔並自動修剪邊界邊距
    plt.savefig(output_file, bbox_inches='tight', dpi=300)
    plt.close()
    print(f"Density contour plot successfully saved to '{output_file}'")

if __name__ == "__main__":
    main()
