/**
  ******************************************************************************
  * @file    test_tone.h
  * @brief   Test tone for the DAC: 440 Hz sine, stereo, 16 bit, 48 kHz
  *
  *          48000 / 440 is not a whole number of samples, so the buffer holds
  *          11 whole periods in 1200 frames (25 ms): the tone is exactly 440 Hz
  *          and repeats without a seam, so a circular DMA buffer plays it
  *          without clicks. Pure C, no hardware: tested on the PC.
  ******************************************************************************
  */
#ifndef TEST_TONE_H
#define TEST_TONE_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define TEST_TONE_SAMPLE_RATE  48000U
#define TEST_TONE_FREQ_HZ      440U
#define TEST_TONE_CYCLES       11U
#define TEST_TONE_FRAMES       1200U   /* TEST_TONE_CYCLES whole periods */
#define TEST_TONE_AMPLITUDE    8192    /* peak, 1/4 of full scale = -12 dBFS: safe for speakers */


/* Fill TEST_TONE_FRAMES frames of interleaved L, R samples (2 * TEST_TONE_FRAMES values).
 * The first sample is 0, so the start of playback has no step. */
void TestTone_Fill(int16_t *stereo);

/* Fill the internal table once and restart the tone from phase 0 */
void TestTone_Init(void);

/* Audio render callback (see audio.h): the next `frames` frames of the tone, in blocks of any
 * size. The blocks join without a step. Call TestTone_Init() first. */
void TestTone_Render(int16_t *stereo, uint32_t frames);

#ifdef __cplusplus
}
#endif

#endif /* TEST_TONE_H */
