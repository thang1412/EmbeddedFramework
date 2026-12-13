/**
 * @file    retarget.c
 * @brief   Minimal ARMClang/microlib stdio retarget for the M1 baseline.
 *
 * The baseline links with microlib. The weak put-character hook discards
 * characters by default; a product may override Platform_ConsolePutChar()
 * with an ITM or USART implementation. Driver-level USART traffic does not
 * use printf and is unaffected.
 */

#include <stdio.h>

int Platform_ConsolePutChar(int ch);

__attribute__((weak)) int Platform_ConsolePutChar(int ch)
{
    return ch;
}

int fputc(int ch, FILE *stream)
{
    (void)stream;
    return Platform_ConsolePutChar(ch);
}
