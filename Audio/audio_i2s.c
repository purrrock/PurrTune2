/**
  ******************************************************************************
  * @file    audio_i2s.c
  * @brief   I2S2 + DMA output to the PCM5102A, see audio_i2s.h
  ******************************************************************************
  */
#include "audio_i2s.h"
#include "audio.h"
#include "i2s.h"

static volatile uint32_t error_count;

uint8_t AudioI2S_Start(int16_t *buffer, uint32_t values)
{
  /* For 16-bit data the size is counted in 16-bit values: both channels of every frame */
  return (HAL_I2S_Transmit_DMA(&hi2s2, (uint16_t *)buffer, (uint16_t)values) == HAL_OK) ? 0U : 1U;
}

uint32_t AudioI2S_GetSampleRate(void)
{
  uint32_t prescaler = SPI2->I2SPR;
  uint32_t divider = prescaler & SPI_I2SPR_I2SDIV;
  uint32_t odd = (prescaler & SPI_I2SPR_ODD) >> SPI_I2SPR_ODD_Pos;
  uint32_t clock = HAL_RCCEx_GetPeriphCLKFreq(RCC_PERIPHCLK_I2S);
  uint32_t denominator = 32U * (2U * divider + odd);  /* 16-bit data in a 16-bit channel, no MCLK */

  if ((denominator == 0U) || ((SPI2->I2SCFGR & SPI_I2SCFGR_I2SE) == 0U))
  {
    return 0U;
  }
  return (clock + denominator / 2U) / denominator;
}

uint32_t AudioI2S_GetErrorCount(void)
{
  return error_count;
}

/* DMA interrupt (priority 0): tell the engine which half was played, render in PendSV.
 * Half transfer -> the first half is free; transfer complete -> the second one. */
static void RequestHalf(unsigned half)
{
  Audio_OnHalfDone(half);
  SCB->ICSR = SCB_ICSR_PENDSVSET_Msk;
  __DSB();
}

void HAL_I2S_TxHalfCpltCallback(I2S_HandleTypeDef *hi2s)
{
  if (hi2s->Instance == SPI2)
  {
    RequestHalf(0U);
  }
}

void HAL_I2S_TxCpltCallback(I2S_HandleTypeDef *hi2s)
{
  if (hi2s->Instance == SPI2)
  {
    RequestHalf(1U);
  }
}

void HAL_I2S_ErrorCallback(I2S_HandleTypeDef *hi2s)
{
  (void)hi2s;
  error_count++;
}
