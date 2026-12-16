/**
 * diag.h - диагностика: счётчик тактов DWT и вывод текста в USART1 (TX, PA9).
 *
 * Diag_Printf блокирующий и предназначен только для главного цикла и инициализации.
 * Из PendSV и обработчиков прерываний его вызывать нельзя.
 */
#ifndef DIAG_H
#define DIAG_H

#include <stdint.h>
#include "stm32f4xx.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Включает счётчик тактов DWT->CYCCNT (Cortex-M4, разблокировка не требуется). */
void Diag_Init(void);

/** Текущее значение счётчика тактов. Переполняется примерно раз в 43 с при 100 МГц. */
static inline uint32_t Diag_Cycles(void)
{
    return DWT->CYCCNT;
}

/** Разность двух значений счётчика с учётом переполнения (uint32_t). */
static inline uint32_t Diag_CyclesSince(uint32_t start)
{
    return DWT->CYCCNT - start;
}

/**
 * Форматированный вывод в USART1 (блокирующий, строка не длиннее 127 символов, лишнее обрезается).
 * Целые числа форматируются штатно; вывод float не поддерживается (используется newlib-nano).
 */
void Diag_Printf(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

#ifdef __cplusplus
}
#endif

#endif /* DIAG_H */
