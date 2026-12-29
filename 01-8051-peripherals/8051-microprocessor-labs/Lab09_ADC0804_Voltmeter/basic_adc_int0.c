/*
 * 實驗九 基礎題 (2)：電壓門檻偵測 — 交握式，使用 INT0 (P3.2) 中斷
 */
#include <regx51.h>

#define ADC_WR   P3_4
#define ADC_RD   P3_5

volatile bit adc_done = 0;          // 轉換完成旗標

/* INT0 外部中斷：當 ADC 將 INTR (P3.2) 拉低時觸發 */
void int0_isr(void) interrupt 0
{
    adc_done = 1;                   // 標記轉換完成
}

void main(void)
{
    unsigned char v;

    P1 = 0xFF;                      // P1 設為輸入
    P0 = 0xFF;                      // LED 預設全滅
    ADC_RD = 1;
    ADC_WR = 1;

    IT0 = 1;                        // INT0 設為負緣觸發（INTR 由 1 變 0）
    EX0 = 1;                        // 開啟 INT0 外部中斷
    EA  = 1;                        // 開啟總中斷

    // 啟動第一次轉換
    ADC_WR = 0;
    ADC_WR = 1;

    while (1)
    {
        if (adc_done)               // 等待中斷通知轉換完成
        {
            adc_done = 0;

            ADC_RD = 0;             // 讀取資料（同時會將 INTR 拉回 1）
            v = P1;
            ADC_RD = 1;

            if (v >= 128)
                P0 = 0x00;          // LED 全亮
            else
                P0 = 0xFF;          // LED 全滅

            // 啟動下一次轉換
            ADC_WR = 0;
            ADC_WR = 1;
        }
    }
}
