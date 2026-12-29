/*
 * 微處理機與介面實驗 Lab 7 - 進階題
 * 功能說明：量測兩次按下按鈕的時間間隔，並以該間隔讓 LED 持續閃爍
 *
 * 硬體接腳：
 *   按鈕 SW (INT0, P3.2)：第 1 次按下開始計時，第 2 次停止計時並開始閃爍
 *   按鈕 SW (INT1, P3.3)：重置系統，回到全暗初始狀態
 *   LED1~LED8 (P0.0~P0.7)：共陽極，0 = 亮、1 = 滅
 *
 * 計時機制：Timer 0 Mode 2，每 250 us 中斷一次，累計 4 次 = 1 ms
 */
#include <regx51.h>

#define TH0_init     0x06       // 256 - 250 = 6 -> 250 us 中斷
#define TL0_init     0x06
#define DEBOUNCE_MS  200        // 按鍵放開後 200 ms 內忽略彈跳訊號

#define IDLE    0               // 狀態 0：初始待機（LED 全暗）
#define TIMING  1               // 狀態 1：正在計時
#define BLINK   2               // 狀態 2：依量測間隔閃爍 LED

volatile unsigned char state = IDLE;
volatile unsigned char tick4 = 0;          // 250 us 計數器，滿 4 次 = 1 ms
volatile unsigned char debounce0 = 0;      // INT0 防彈跳倒數計時 (ms)
volatile unsigned char debounce1 = 0;      // INT1 防彈跳倒數計時 (ms)
volatile unsigned int  elapsed_ms = 0;     // 已量測經過的毫秒數
volatile unsigned int  period_ms = 0;      // 閃爍半週期（亮/暗各自時間）
volatile unsigned int  blink_ms = 0;       // 閃爍計時器 (ms)
bit led_on = 0;                            // 目前 LED 狀態（1 = 亮, 0 = 滅）

/* 同時控制 8 顆 LED 全亮或全滅 */
void leds(bit on)
{
    led_on = on;
    P0 = on ? 0x00 : 0xFF;      // 共陽極：0x00 全亮，0xFF 全滅
}

void main(void)
{
    P0 = 0xFF;                  // 關閉所有 LED
    P1 = 0xFF;                  // 關閉七段顯示器
    P3 = 0xFF;                  // 關閉 9012 電晶體，並將 P3.2/P3.3 設為輸入

    TMOD = 0x02;                // Timer 0 Mode 2（8-bit 自動重載）
    TH0  = TH0_init;
    TL0  = TL0_init;

    IT0 = 1;                    // INT0 設為負緣觸發（按下瞬間觸發）
    IT1 = 1;                    // INT1 設為負緣觸發
    EX0 = 1;                    // 開啟 INT0 外部中斷
    EX1 = 1;                    // 開啟 INT1 外部中斷
    ET0 = 1;                    // 開啟 Timer 0 中斷
    EA  = 1;                    // 開啟總中斷
    TR0 = 1;                    // 啟動 Timer 0

    while (1)
    {
        // 所有工作皆由中斷非同步處理
    }
}

/* Timer 0 中斷：每 250 us 觸發，累計 4 次（1 ms）執行一次邏輯 */
void timer0_isr(void) interrupt 1
{
    if (++tick4 < 4) return;
    tick4 = 0;

    // 防彈跳倒數：按住期間重設，放開後開始倒數
    if (P3_2 == 0) debounce0 = DEBOUNCE_MS;
    else if (debounce0) debounce0--;

    if (P3_3 == 0) debounce1 = DEBOUNCE_MS;
    else if (debounce1) debounce1--;

    // 狀態機處理
    if (state == TIMING)
    {
        if (elapsed_ms < 65535) elapsed_ms++;   // 上限約 65 秒，防止溢位
    }
    else if (state == BLINK)
    {
        if (++blink_ms >= period_ms)            // 達到閃爍半週期
        {
            blink_ms = 0;
            leds(!led_on);                      // 切換 LED 亮滅狀態
        }
    }
}

/* INT0 外部中斷：開始或停止計時 */
void int0_isr(void) interrupt 0
{
    if (debounce0) return;          // 仍在防彈跳冷卻時間內，忽略此次觸發
    debounce0 = DEBOUNCE_MS;

    if (state == TIMING)
    {
        // 第 2 次按下：結束計時並開始閃爍
        period_ms = elapsed_ms;     // 記錄間隔時間
        blink_ms = 0;
        leds(1);                    // 立即點亮 LED，開始第一個週期
        state = BLINK;
    }
    else
    {
        // 第 1 次按下（或閃爍中重按）：重新開始計時
        leds(0);                    // 計時期間 LED 熄滅
        elapsed_ms = 0;
        state = TIMING;
    }
}

/* INT1 外部中斷：強制重置回初始待機狀態 */
void int1_isr(void) interrupt 2
{
    if (debounce1) return;
    debounce1 = DEBOUNCE_MS;

    state = IDLE;
    leds(0);
}
