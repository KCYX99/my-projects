/*
 * 實驗十一 基本題：步進馬達正反轉
 * ------------------------------------------------------------
 * 硬體：AT89S51 (12 MHz)，P1.0~P1.3 經 74LS04 + TIP102 驅動 28BYJ-48
 *       LED1~LED4 會跟著 P1.0~P1.3 的訊號依序變化
 *
 * 功能：
 *   dir = 1：1 相驅動，順時針轉一圈
 *   dir = 0：2 相驅動，逆時針轉一圈
 *   每轉滿一圈就切換 dir，不斷重複
 *
 * 一圈步數：28BYJ-48 輸出軸轉一圈約 2048 步
 *   turn() 一次走 4 步 → 呼叫 512 次 = 2048 步 = 一圈
 */

#include <regx51.h>

void wait_us(unsigned int t);
void turn(void);

/* 1 相驅動：一次只磁化一個線圈 A -> B -> A' -> B'（順時針） */
code char one_phase[] = {0x01, 0x02, 0x04, 0x08};

/* 2 相驅動：一次磁化兩個線圈，扭矩較大（此順序為逆時針） */
code char two_phase[] = {0x0C, 0x06, 0x03, 0x09};

int dir;                    // 1 = 1相順時針，0 = 2相逆時針
unsigned int delay_time;    // 每一步的間隔時間 (µs)

void main()
{
    int i;

    TMOD = 0x01;            // Timer0 mode 1（16-bit 計時器）
    delay_time = 3000;      // 每步 3 ms（太快容易失步）
    dir = 1;                // 一開始先 1 相順時針

    while (1)
    {
        for (i = 0; i < 512; i++)   // 512 × 4 步 = 2048 步 = 一圈
            turn();
        dir = !dir;                 // 轉完一圈，切換方向與驅動方式
    }
}

/* 依照 dir 輸出 4 步 */
void turn(void)
{
    int x;
    if (dir == 1)                   // 1 相驅動，順時針
    {
        for (x = 0; x < 4; x++)
        {
            P1 = one_phase[x];      // 輸出一步的訊號（LED 同步亮）
            wait_us(delay_time);    // 等待轉子到位
        }
    }
    else                            // 2 相驅動，逆時針
    {
        for (x = 0; x < 4; x++)
        {
            P1 = two_phase[x];
            wait_us(delay_time);
        }
    }
}

/* 延遲 t 微秒（12 MHz：Timer0 每計數一次 = 1 µs）
 * 做法：從 65536 - t 開始往上數，數 t 次後溢位 TF0 = 1 */
void wait_us(unsigned int t)
{
    unsigned int start = 65536 - t;  // 起始值，溢位前剛好數 t 次
    TH0 = start >> 8;                // 寫入高位元組
    TL0 = start & 0xFF;              // 寫入低位元組
    TF0 = 0;                         // 清除溢位旗標
    TR0 = 1;                         // 啟動 Timer0
    while (!TF0);                    // 等待計時完成
    TR0 = 0;                         // 停止 Timer0
    TF0 = 0;                         // 清除溢位旗標
}
