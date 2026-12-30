/*
 * 微處理機與介面實驗 Lab 8 - 進階題：序列埠密碼鎖
 * 硬體：LED1~8 接於 P0 (0 = 亮)；UART 12MHz, 1200 bps
 */
#include <regx51.h>

#define PASSWORD "123456789"        // 9 碼預設示範密碼

// Timer 0 1ms 定時初值 (12 MHz)
#define TH0_INIT 0xFC
#define TL0_INIT 0x18

volatile bit rx_flag = 0;           // 收到字元旗標
volatile char rx_data;              // 收到的字元
volatile bit tx_busy = 0;           // 傳送忙碌旗標

unsigned char input_buf[9];         // 密碼輸入緩衝區
unsigned char input_idx = 0;        // 目前已輸入字元數
bit locked = 0;                     // 密碼正確後鎖定旗標

volatile unsigned char led_mode = 0;       // 0 = 跑馬燈, 1 = 全亮全滅閃爍
volatile unsigned char marquee_val = 0xFE; // 跑馬燈初始樣式 (11111110)

void uart_init(void)
{
    SCON = 0x50;                    // Mode 1，允許接收
    TMOD = (TMOD & 0x0F) | 0x20;    // Timer 1 Mode 2
    TH1  = 0xE6;                    // 1200 bps
    TL1  = 0xE6;
    TR1  = 1;
}

void uart_putc(char c)
{
    while (tx_busy);
    tx_busy = 1;
    SBUF = c;
}

void uart_puts(char *s)
{
    while (*s != '\0')
    {
        uart_putc(*s);
        s++;
    }
}

/* Timer 0 中斷（每 1 ms）：控制 LED 跑馬燈與閃爍動畫 */
void timer0_isr(void) interrupt 1
{
    static unsigned int tick = 0;

    TH0 = TH0_INIT;                 // 重載 1 ms 初值
    TL0 = TL0_INIT;
    tick++;

    if (led_mode == 0)              // 模式 0：跑馬燈（每 150 ms 移一位）
    {
        if (tick >= 150)
        {
            tick = 0;
            P0 = marquee_val;
            marquee_val = (marquee_val << 1) | (marquee_val >> 7); // 循環左移
        }
    }
    else                            // 模式 1：持續閃爍（每 300 ms 切換）
    {
        if (tick >= 300)
        {
            tick = 0;
            P0 = ~P0;
        }
    }
}

/* UART 序列埠中斷 */
void uart_isr(void) interrupt 4
{
    if (RI)
    {
        RI = 0;
        rx_data = SBUF;
        rx_flag = 1;
    }
    if (TI)
    {
        TI = 0;
        tx_busy = 0;
    }
}

void main(void)
{
    unsigned char i;
    bit match;

    P0 = 0xFF;
    uart_init();

    TMOD = (TMOD & 0xF0) | 0x01;    // Timer 0 Mode 1（16-bit）
    TH0 = TH0_INIT;
    TL0 = TL0_INIT;
    TR0 = 1;

    ES = 1;                         // 開啟 UART 中斷
    ET0 = 1;                        // 開啟 Timer 0 中斷
    EA = 1;                         // 開啟總中斷

    while (1)
    {
        if (rx_flag)
        {
            rx_flag = 0;
            if (locked) continue;   // 已解鎖則不再接受輸入

            // 1. 處理 Backspace（終端機可能送出 '\b' 或 DEL 0x7F）
            if (rx_data == '\b' || rx_data == 0x7F)
            {
                if (input_idx > 0)
                {
                    input_idx--;
                    uart_puts("\b \b"); // 退格 -> 印空白覆蓋 -> 再退格
                }
            }
            // 2. 處理一般可視字元
            else if (rx_data >= ' ' && rx_data <= '~')
            {
                if (input_idx < 9)
                {
                    input_buf[input_idx++] = rx_data;
                    uart_putc('*');     // 以星號隱蔽回顯
                }
            }

            // 3. 滿 9 碼自動比對
            if (input_idx == 9)
            {
                match = 1;
                for (i = 0; i < 9; i++)
                {
                    if (input_buf[i] != PASSWORD[i])
                    {
                        match = 0;
                        break;
                    }
                }

                if (match)
                {
                    uart_puts("\r\ncorrect!\r\n");
                    P0 = 0x00;          // LED 全亮，作為閃爍模式起始狀態
                    led_mode = 1;       // 切換為閃爍模式
                    locked = 1;         // 鎖定系統
                }
                else
                {
                    uart_puts("\r\nwrong...\r\n");
                    input_idx = 0;      // 重置索引，準備下一輪
                }
            }
        }
    }
}
