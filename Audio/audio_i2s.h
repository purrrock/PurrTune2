/**
  ******************************************************************************
  * @file    audio_i2s.h
  * @brief   I2S2 + DMA output to the PCM5102A
  *
  *          Step A3: plays the test tone from a circular DMA buffer. The DMA
  *          callbacks only count; nothing is processed in the interrupt. Step
  *          A4 replaces the tone with the audio engine (two half buffers
  *          rendered in PendSV).
  ******************************************************************************
  */
#ifndef AUDIO_I2S_H
#define AUDIO_I2S_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* 1: main() plays only the test tone (step A3); 0: the composer log, as before.
 * Override with -DAUDIO_TEST_TONE=0 */
#ifndef AUDIO_TEST_TONE
#define AUDIO_TEST_TONE  1
#endif

/* Fill the buffer and start the circular DMA. Returns 0 on success. */
uint8_t AudioI2S_StartTestTone(void);

/* Real sample rate from the I2S clock and the prescaler registers, Hz (0 if the I2S is off) */
uint32_t AudioI2S_GetSampleRate(void);

/* Half and full DMA transfers since the start: 80 per second at 48 kHz */
uint32_t AudioI2S_GetDmaCount(void);

/* HAL I2S errors (DMA error, overrun) since the start; must stay 0 */
uint32_t AudioI2S_GetErrorCount(void);

#ifdef __cplusplus
}
#endif

#endif /* AUDIO_I2S_H */
