/**
  ******************************************************************************
  * @file    audio_i2s.c
  * @brief   I2S2 + DMA output to the PCM5102A, see audio_i2s.h
  ******************************************************************************
  */
#include "audio_i2s.h"
#include "i2s.h"
#include "test_tone.h"

/* 2 * 1200 16-bit values: 4800 bytes in the ordinary SRAM */
static int16_t tone_buffer[2U * TEST_TONE_FRAMES];
static volatile uint32_t dma_count;
static volatile uint32_t error_count;

uint8_t AudioI2S_StartTestTone(void)
{
  TestTone_Fill(tone_buffer);
  /* For 16-bit data the size is counted in 16-bit values: both channels of every frame */
  return (HAL_I2S_Transmit_DMA(&hi2s2, (uint16_t *)tone_buffer, 2U * TEST_TONE_FRAMES) == HAL_OK)
           ? 0U : 1U;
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

uint32_t AudioI2S_GetDmaCount(void)
{
  return dma_count;
}

uint32_t AudioI2S_GetErrorCount(void)
{
  return error_count;
}

/* The callbacks run in the DMA interrupt: they only count */
void HAL_I2S_TxHalfCpltCallback(I2S_HandleTypeDef *hi2s)
{
  (void)hi2s;
  dma_count++;
}

void HAL_I2S_TxCpltCallback(I2S_HandleTypeDef *hi2s)
{
  (void)hi2s;
  dma_count++;
}

void HAL_I2S_ErrorCallback(I2S_HandleTypeDef *hi2s)
{
  (void)hi2s;
  error_count++;
}
