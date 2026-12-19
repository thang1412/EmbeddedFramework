/**
 * @file    retarget.c
 * @brief   ARMClang/microlib stdio retarget for the platform runtime.
 * @ingroup platform_runtime
 *
 * The platform links with microlib. The weak put-character hook discards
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
