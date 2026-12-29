/*
 * 微處理機與介面實驗 Lab 8 - 基礎題 (1) UART 輪詢版（含診斷燈號）
 * 診斷功能：
 *   1. 開機 8 顆 LED 全亮 0.5 秒 -> 確認 8051 正常開機/重啟
 *   2. 傳送完字串後點亮 LED8 (P0.7) -> 確認傳送流程有走完
 */
#include <regx51.h>

void delay_ms(unsigned int ms)      // 粗略軟體延遲（視覺觀察用）
{
    unsigned int i;
    while (ms--)
        for (i = 0; i < 120; i++);
}

void uart_init(void)
{
    SCON = 0x50;                    // UART Mode 1，允許接收 (REN = 1)
    TMOD = (TMOD & 0x0F) | 0x20;    // Timer 1 Mode 2（8-bit 自動重載）
    TH1  = 0xE6;                    // 12 MHz 下 1200 bps 重載值
    TL1  = 0xE6;
    TR1  = 1;                       // 啟動 Timer 1
}

void uart_putc(char c)
{
    SBUF = c;                       // 寫入緩衝器，開始傳送
    while (TI == 0);                // 輪詢等待傳送完成
    TI = 0;                         // 清除傳送中斷旗標
}

void uart_puts(char *s)
{
    while (*s != '\0')
    {
        uart_putc(*s);
        s++;
    }
}

void main(void)
{
    char c;

    P1 = 0xFF;                      // 關閉七段顯示器
    P2 = 0xFF;                      // 關閉按鍵矩陣
    P3 = 0xFF;                      // 關閉 9012 電晶體；P3.0/P3.1 保留給 UART

    P0 = 0x00;                      // 診斷 (1)：開機全亮
    delay_ms(500);
    P0 = 0xFF;                      // 全滅

    uart_init();                    // 初始化 UART

    while (1)
    {
        while (RI == 0);            // 輪詢等待接收資料
        RI = 0;                     // 清除接收中斷旗標
        c = SBUF;                   // 讀出字元

        P0 = ~c;                    // 低態點亮：顯示 ASCII 二進位碼

        if (c == 'q')
            uart_puts(" -> correct\r\n");
        else
            uart_puts(" -> wrong\r\n");

        P0_7 = 0;                   // 診斷 (2)：傳送完成，點亮 LED8
    }
}
