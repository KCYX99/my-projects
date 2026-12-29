/*
 * 微處理機與介面實驗 Lab 7 - 基礎題
 * 功能說明：
 *   LED1 (P0.0)：使用軟體 delay 函式控制閃爍
 *   LED2 (P0.1)：使用 Timer 0 中斷控制閃爍
 *   LED 為共陽極接法（接 5V），P0 輸出 0 點亮、1 熄滅
 *   七段顯示器 (P1 & P3.4~P3.7) 預設關閉
 */
#include <regx51.h>

#define TH0_init 0x06               // 256 - 250 = 6 -> 每 250 us 溢位中斷一次
#define TL0_init 0x06
#define Timer0_int_exe_time 2000    // 250 us * 2000 = 0.5 秒
#define DELAY_COUNT 51100           // 軟體延遲迴圈次數（調整至約 0.5 秒）

void delay(unsigned int t);
unsigned int counter = 0;           // Timer 0 中斷次數計數器

void main(void)
{
    P0 = 0xFF;                      // 關閉所有 LED（共陽極：1 = 滅）
    P1 = 0xFF;                      // 關閉七段顯示器資料線
    P3 = 0xFF;                      // P3.4~P3.7 = 1，關閉 9012 PNP 電晶體

    TMOD = 0x02;                    // Timer 0 設為 Mode 2（8-bit 自動重載）
    IP   = 0x02;                    // 設定 Timer 0 中斷優先權為高 (PT0 = 1)
    IE   = 0x82;                    // 開啟總中斷 (EA = 1) 與 Timer 0 中斷 (ET0 = 1)
    TL0  = TL0_init;                // 載入初始值
    TH0  = TH0_init;                // 載入自動重載值
    TCON = 0x10;                    // 啟動 Timer 0 (TR0 = 1)

    while (1)
    {
        delay(DELAY_COUNT);         // 阻塞式軟體延遲約 0.5 秒
        P0_0 = ~P0_0;               // 切換 LED1 狀態
    }
}

/* Timer 0 中斷服務常式（interrupt 1） */
void timer0_interrupt(void) interrupt 1
{
    counter++;
    if (counter == Timer0_int_exe_time) // 滿 2000 次（0.5 秒）
    {
        P0_1 = ~P0_1;                   // 獨立切換 LED2 狀態
        counter = 0;                    // 重置計數器
    }
}

/* 軟體延遲函式：使用 unsigned int 最大可到 65535 */
void delay(unsigned int t)
{
    while (t--);                        // 空轉消耗 CPU 時間
}
