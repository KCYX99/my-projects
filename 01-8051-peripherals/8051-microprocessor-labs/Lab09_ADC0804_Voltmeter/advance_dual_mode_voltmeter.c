/*
 * 微處理機與介面實驗九 進階題：自動／手動取樣數位電壓表
 * UART：4800 bps, 8N1, Local echo/Line editing = Force off
 */
#include <regx51.h>

#define ADC_INTR P3_2
#define ADC_WR   P3_4
#define ADC_RD   P3_5

// Timer 0 Mode 1 定時 50 ms (65536 - 50000 = 15536 = 0x3CB0)
#define T0_HIGH  0x3C
#define T0_LOW   0xB0

bit tick50ms = 0;                       // 每滿 50 ms 設為 1

void timer0_isr(void) interrupt 1
{
    TH0 = T0_HIGH;                      // 手動重載初值
    TL0 = T0_LOW;
    tick50ms = 1;
}

void uart_putc(unsigned char c)
{
    SBUF = c;
    while (TI == 0);
    TI = 0;
}

unsigned char adc_read(void)
{
    unsigned char v;

    ADC_WR = 0;
    ADC_WR = 1;                         // 上升緣啟動轉換
    while (ADC_INTR == 1);              // 等待轉換完成

    ADC_RD = 0;
    v = P1;                             // 讀入數位值 (0~255)
    ADC_RD = 1;
    return v;
}

void led_update(unsigned char v)
{
    unsigned char n;
    n = (unsigned char)(((unsigned int)v * 9) / 256); // 換算為 0~8 顆
    P0 = (unsigned char)(0xFF << n);                  // 低位補 0 點亮 n 顆
}

void show(bit autoMode, unsigned char v)
{
    unsigned int mv;
    mv = (unsigned int)(((unsigned long)v * 5000) / 256); // 轉成毫伏特 (0~4980 mV)

    uart_putc('\r');                    // 回到行首覆蓋顯示
    uart_putc(autoMode ? 'A' : 'M');
    uart_putc(' ');
    uart_putc('0' + mv / 1000);         // 個位數
    uart_putc('.');
    uart_putc('0' + (mv / 100) % 10);   // 小數第一位
    uart_putc('0' + (mv / 10) % 10);    // 小數第二位
    uart_putc('0' + mv % 10);           // 小數第三位
    uart_putc(' ');
    uart_putc('V');
}

void sample(bit autoMode, unsigned char *last)
{
    *last = adc_read();
    led_update(*last);
    show(autoMode, *last);
}

void main(void)
{
    bit autoMode = 1;                   // 預設自動模式
    unsigned char v = 0;
    unsigned char c;

    P1 = 0xFF;
    P0 = 0xFF;
    ADC_RD = 1;
    ADC_WR = 1;
    ADC_INTR = 1;

    // UART 初始化：4800 bps @ 12 MHz (SMOD = 1, TH1 = 0xF3)
    SCON = 0x50;
    PCON |= 0x80;
    TMOD = 0x21;                        // Timer 1 Mode 2, Timer 0 Mode 1
    TH1  = 0xF3;
    TL1  = 0xF3;
    TR1  = 1;

    TH0 = T0_HIGH;
    TL0 = T0_LOW;
    ET0 = 1;
    EA  = 1;
    TR0 = 1;

    sample(autoMode, &v);               // 開機先取樣一次

    while (1)
    {
        if (RI)
        {
            c = SBUF;
            RI = 0;

            if (c == 'A' || c == 'a')
            {
                autoMode = !autoMode;   // 切換自動/手動
                tick50ms = 0;
                show(autoMode, v);      // 僅刷新開頭 A/M 字元
            }
            else if (c == ' ' && !autoMode)
            {
                sample(autoMode, &v);   // 手動模式按空白鍵取樣
            }
        }

        if (tick50ms)
        {
            tick50ms = 0;
            if (autoMode)
                sample(autoMode, &v);
        }
    }
}
