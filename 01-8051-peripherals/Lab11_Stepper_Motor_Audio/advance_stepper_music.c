/*
 * 實驗十一 進階題：讓步進馬達發出聲音（播放 C4~C5 音階）
 * ------------------------------------------------------------
 * 硬體：AT89S51 (12 MHz)，P1.0~P1.3 經 74LS04 + TIP102 驅動 28BYJ-48
 * 原理：每秒走 f 步 → 連續的「喀」聲即為 f Hz，每步間隔 T = 1/f (µs)
 * 功能：按下 RESET 後依序播放 C4 D4 E4 F4 G4 A4 B4 C5（各約 0.5 秒）
 */

#include <regx51.h>

#define NOTE_NUM 8      // 音符數量：C4 ~ C5 共 8 個

void wait_us(unsigned int t);
void step_once(void);

/* 2 相驅動訊號表（扭矩較大，高音較不易失步） */
code unsigned char two_phase[] = {0x0C, 0x06, 0x03, 0x09};

/* 各音符「每步間隔」(µs) = 1,000,000 / 頻率
 *               C4    D4    E4    F4    G4    A4    B4    C5   */
code unsigned int note_period[NOTE_NUM] =
                {3822, 3405, 3034, 2863, 2551, 2273, 2025, 1911};

/* 各音符「步數」= 頻率 × 0.5 秒（約 0.5 秒長）
 *               C4    D4    E4    F4    G4    A4    B4    C5   */
code unsigned int note_steps[NOTE_NUM] =
                { 131,  147,  165,  175,  196,  220,  247,  262};

unsigned char phase;    // 目前輸出到 two_phase[] 的索引 (0~3)

void main()
{
    unsigned char n;    // 目前播放第幾個音
    unsigned int  s;    // 當前音符已走的步數

    TMOD  = 0x01;       // Timer0 mode 1（16-bit 計時器）
    phase = 0;

    /* 歸零對齊：先輸出第一組訊號停 50 ms，避免第一步異音或失步 */
    P1 = two_phase[0];
    wait_us(50000);

    /* 依序播放 8 個音符 */
    for (n = 0; n < NOTE_NUM; n++)
    {
        for (s = 0; s < note_steps[n]; s++)
        {
            step_once();                 // 走一步 → 發出一聲「喀」
            wait_us(note_period[n]);     // 等待 T 微秒以決定音高
        }
    }

    /* 播完關閉所有線圈（避免馬達與 TIP102 長時間通電發熱），等待 RESET */
    P1 = 0x00;
    while (1);
}

/* 走一步：phase 跨音符連續遞增，換音時不會跳格失步 */
void step_once(void)
{
    phase = (phase + 1) & 0x03;   // 0->1->2->3->0 循環（等同 % 4）
    P1 = two_phase[phase];
}

/* 延遲 t 微秒（12 MHz：Timer0 每計數一次 = 1 µs） */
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
