/*
 * 實驗十 進階題：LCD 百分比進度條（含 CGRAM 自訂字元）
 */
#include <regx51.h>

void write(char, int);
void delay(unsigned int);
void load_cgram(void);
void show(void);

unsigned char BAR[5] = {0x10, 0x18, 0x1C, 0x1E, 0x1F}; // 字元碼 1~5：分別亮 1~5 欄

int percent = 0;                    // 目前百分比 (0~100)
int counter = 0;                    // Timer 0 中斷次數計數
bit tick = 0;                       // 每 1 秒設為 1

void main()
{
    // LCD 初始化：0x0C = 開顯示、不顯示游標
    write(0x38, 0);
    write(0x0C, 0);
    write(0x06, 0);
    write(0x01, 0);
    delay(200);                     // 清除螢幕需約 1.52 ms

    load_cgram();                   // 載入 5 個進度條自訂字元至 CGRAM
    show();                         // 顯示開機畫面 (0%)

    // Timer 0：Mode 2 自動重載，12 MHz 下每 250 us 中斷一次
    TMOD = 0x02;
    TH0 = 256 - 250;
    TL0 = 256 - 250;
    ET0 = 1;
    EA = 1;
    TR0 = 1;

    P3_2 = 1;                       // 設為輸入模式

    while (1)
    {
        if (tick)                   // 每秒執行一次
        {
            tick = 0;

            if (P3_2 == 0)          // 按住：+10%
                percent += 10;
            else                    // 放開：-5%
                percent -= 5;

            if (percent > 100) percent = 100;
            if (percent < 0)   percent = 0;

            show();
        }
    }
}

/* Timer 0 中斷：累計 4000 次 = 1 秒 */
void timer0_interrupt(void) interrupt 1
{
    counter++;
    if (counter == 4000)
    {
        counter = 0;
        tick = 1;
    }
}

/* 將 5 種欄寬的圖案寫入 LCD 的 CGRAM（字元碼 1~5） */
void load_cgram(void)
{
    unsigned char ch, row;
    write(0x40 + 8, 0);             // 從 CGRAM 字元碼 1 位址開始寫入（每字元佔 8 bytes）
    for (ch = 0; ch < 5; ch++)
    {
        for (row = 0; row < 8; row++)
            write(BAR[ch], 1);      // 該字元的 8 列填入相同欄寬
    }
}

/* 重畫第一行（百分比）與第二行（進度條） */
void show(void)
{
    unsigned char i, full, rem;
    int cols;

    // 第一行：最左邊 4 格，靠右對齊
    write(0x80, 0);
    if (percent == 100)
        write('1', 1);
    else
        write(' ', 1);

    if (percent >= 10)
        write('0' + (percent / 10) % 10, 1);
    else
        write(' ', 1);

    write('0' + percent % 10, 1);
    write('%', 1);

    // 第二行：16 格進度條
    cols = percent * 4 / 5;         // 使用 int 避免 100 * 4 = 400 溢位
    full = cols / 5;                // 全滿格數（字元碼 5）
    rem  = cols % 5;                // 最後一格亮幾欄（字元碼 1~4）

    write(0xC0, 0);                 // 移動游標至第二行開頭
    for (i = 0; i < 16; i++)
    {
        if (i < full)
            write(5, 1);            // 全亮 5 欄
        else if (i == full && rem != 0)
            write(rem, 1);          // 部分亮 rem 欄
        else
            write(' ', 1);          // 空白格
    }
}

void write(char cmd, int rs_value)
{
    P1 = cmd;
    P3_0 = rs_value;
    P3_1 = 1;
    delay(100);
    P3_1 = 0;
}

void delay(unsigned int i)
{
    while (i--);
}
