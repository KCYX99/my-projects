/*
 * 實驗十 基礎題：在 16x2 LCD 顯示 "Hello, world!"
 * 接腳：D0~D7 = P1, RS = P3.0, E = P3.1, R/W = GND
 */
#include <regx51.h>

void print_msg(char *);
void write(char, int);
void delay(unsigned int);

void main()
{
    write(0x38, 0);                 // 8 位元介面、雙行顯示、5x8 點矩陣
    write(0x0F, 0);                 // 開顯示、開游標、游標閃爍
    write(0x06, 0);                 // 寫入後游標自動右移
    write(0x01, 0);                 // 清除螢幕
    write(0x80, 0);                 // 設定游標至第一行第 1 格
    print_msg("Hello, world!");
    while (1);                      // 停留在原地
}

/* 逐字輸出字串 */
void print_msg(char *msg)
{
    for (; *msg != '\0'; msg++)
        write(*msg, 1);             // rs_value = 1 代表寫入顯示資料
}

/* 寫入指令或資料至 LCD */
void write(char cmd, int rs_value)
{
    P1 = cmd;                       // 將資料/指令放上資料匯流排
    P3_0 = rs_value;                // RS = 0 指令, RS = 1 資料
    P3_1 = 1;                       // E 拉高
    delay(100);
    P3_1 = 0;                       // E 下降緣觸發 LCD 鎖存資料
}

void delay(unsigned int i)
{
    while (i--);
}
