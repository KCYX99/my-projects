/*
 * 實驗九 基礎題 (1)：電壓門檻偵測 — 交握式，輪詢 INTR
 */
#include <regx51.h>

#define ADC_INTR P3_2
#define ADC_WR   P3_4
#define ADC_RD   P3_5

void main(void)
{
    unsigned char v;

    P1 = 0xFF;                      // P1 設為輸入
    ADC_RD = 1;                     // 閒置時資料線為高阻抗
    ADC_INTR = 1;                   // P3.2 設為輸入

    while (1)
    {
        ADC_WR = 0;                 // 重置 ADC，INTR 回到 1
        ADC_WR = 1;                 // WR 上升緣啟動轉換
        while (ADC_INTR == 1);      // 輪詢等待轉換完成 (INTR = 0)

        ADC_RD = 0;                 // 允許資料輸出
        v = P1;                     // 讀取 8-bit 轉換值
        ADC_RD = 1;

        if (v >= 128)               // 達到 2.5 V (量程的一半)
            P0 = 0x00;              // LED 全亮
        else
            P0 = 0xFF;              // LED 全滅
    }
}
