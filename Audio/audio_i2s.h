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

/* What the firmware plays (main.c). Set with the CMake option PURRTUNE_AUDIO_SOURCE, e.g.
 * cmake --preset Release -DPURRTUNE_AUDIO_SOURCE=0, or edit the default here. */
#define AUDIO_SOURCE_TONE         0  /* 440 Hz sine: the check of the I2S path (steps A3, A4) */
#define AUDIO_SOURCE_TEST_MELODY  1  /* the test melody on the E-Piano, no composer (step B3) */
#define AUDIO_SOURCE_COMPOSER     2  /* the composer log in the main loop; the E-Piano is silent until step C4 */
#define AUDIO_SOURCE_STRESS       3  /* worst-case load for the E-Piano: 8 voices, tails, a storm of new notes (step B4) */
#define AUDIO_SOURCE_VIOLIN       4  /* violin melody over E-Piano chords and bass, to measure the load (step G) */
#define AUDIO_SOURCE_DRUMS        5  /* synthesized drums, E-Piano chords and bass, violin melody (step G) */
#define AUDIO_SOURCE_SOLO         6  /* the parts one after another, each alone (test_solo.h) */
#ifndef AUDIO_SOURCE
#define AUDIO_SOURCE  AUDIO_SOURCE_TEST_MELODY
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
