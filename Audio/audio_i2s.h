/**
  ******************************************************************************
  * @file    audio_i2s.h
  * @brief   I2S2 + DMA output to the PCM5102A
  *
  *          Starts the circular DMA over the buffer of the audio engine
  *          (audio.h). The DMA callbacks only tell the engine which half was
  *          played and pend PendSV: nothing is rendered in the interrupt.
  ******************************************************************************
  */
#ifndef AUDIO_I2S_H
#define AUDIO_I2S_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* 1: main() runs only the audio test (the render is the 440 Hz tone) and no composer;
 * 0: the composer log runs in the main loop too, a load for the audio. Override with -DAUDIO_TEST_TONE=0 */
#ifndef AUDIO_TEST_TONE
#define AUDIO_TEST_TONE  1
#endif

/* Start the circular DMA over `values` 16-bit values (both channels counted). Returns 0 on success. */
uint8_t AudioI2S_Start(int16_t *buffer, uint32_t values);

/* Real sample rate from the I2S clock and the prescaler registers, Hz (0 if the I2S is off) */
uint32_t AudioI2S_GetSampleRate(void);

/* HAL I2S errors (DMA error, overrun) since the start; must stay 0 */
uint32_t AudioI2S_GetErrorCount(void);

#ifdef __cplusplus
}
#endif

#endif /* AUDIO_I2S_H */
