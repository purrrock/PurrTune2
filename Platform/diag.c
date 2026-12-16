#include "diag.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "usart.h"

#define DIAG_LINE_MAX 128u
#define DIAG_TX_TIMEOUT_MS 100u

void Diag_Init(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0u;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;
}

void Diag_Printf(const char *fmt, ...)
{
    char line[DIAG_LINE_MAX];
    va_list args;

    va_start(args, fmt);
    int n = vsnprintf(line, sizeof line, fmt, args);
    va_end(args);

    if (n <= 0) {
        return;
    }
    if ((size_t)n >= sizeof line) {
        n = (int)sizeof line - 1;
    }
    (void)HAL_UART_Transmit(&huart1, (uint8_t *)line, (uint16_t)n, DIAG_TX_TIMEOUT_MS);
}
