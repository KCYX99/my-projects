/*
 * 微處理機與介面實驗 Lab 8 - 基礎題 (2) UART 中斷版（interrupt 4）
 * 功能與輪詢版相同，但改用序列埠中斷接收資料
 */
#include <regx51.h>

volatile bit rx_flag = 0;           // 收到資料旗標
volatile char rx_char;              // 暫存收到的字元
volatile bit tx_busy = 0;           // 傳送忙碌旗標

void uart_init(void)
{
    SCON = 0x50;                    // UART Mode 1，允許接收 (REN = 1)
    TMOD = (TMOD & 0x0F) | 0x20;    // Timer 1 Mode 2（8-bit 自動重載）
    TH1  = 0xE6;                    // 1200 bps
    TL1  = 0xE6;
    TR1  = 1;                       // 啟動 Timer 1

    ES = 1;                         // 開啟序列埠中斷
    EA = 1;                         // 開啟總中斷
}

/* UART 中斷服務常式（interrupt 4） */
void uart_isr(void) interrupt 4
{
    if (RI)                         // 若是接收中斷
    {
        RI = 0;                     // 清除接收旗標
        rx_char = SBUF;             // 讀取資料
        rx_flag = 1;                // 通知主迴圈處理
    }
    if (TI)                         // 若是傳送中斷
    {
        TI = 0;                     // 清除傳送旗標
        tx_busy = 0;                // 解除忙碌狀態
    }
}

void uart_putc(char c)
{
    while (tx_busy);                // 等待前一個字元送完
    tx_busy = 1;
    SBUF = c;                       // 開始傳送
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
    P0 = 0xFF;                      // LED 預設全滅
    P1 = 0xFF;
    P2 = 0xFF;
    P3 = 0xFF;

    uart_init();                    // 初始化 UART 與中斷

    while (1)
    {
        if (rx_flag)                // 主迴圈檢查是否有新資料
        {
            rx_flag = 0;
            P0 = ~rx_char;          // 在 LED 顯示 ASCII 二進位碼

            if (rx_char == 'q')
                uart_puts(" -> correct\r\n");
            else
                uart_puts(" -> wrong\r\n");
        }
    }
}
