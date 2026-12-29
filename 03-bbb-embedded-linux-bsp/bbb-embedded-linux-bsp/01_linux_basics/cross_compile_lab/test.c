/*
 * Cross-compilation verification lab (ARM vs x86-64):
 *   arm-linux-gnueabi-gcc test.c -o test_arm
 *   gcc test.c -o test_x86
 *   file test_arm test_x86
 *
 * Expected architecture comparison:
 *   test_arm: ELF 32-bit LSB executable, ARM, EABI5 version 1 (SYSV)
 *   test_x86: ELF 64-bit LSB pie executable, x86-64, version 1 (SYSV)
 */
#include <stdio.h>

int main(void)
{
    printf("Hey world\n");
    return 0;
}
