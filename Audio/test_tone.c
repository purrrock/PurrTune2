/**
  ******************************************************************************
  * @file    test_tone.c
  * @brief   440 Hz test tone, see test_tone.h
  ******************************************************************************
  */
#include <math.h>
#include "test_tone.h"

_Static_assert((uint32_t)TEST_TONE_FRAMES * TEST_TONE_FREQ_HZ ==
               (uint32_t)TEST_TONE_CYCLES * TEST_TONE_SAMPLE_RATE,
               "the buffer must hold a whole number of periods");

void TestTone_Fill(int16_t *stereo)
{
  const float two_pi = 6.2831853f;

  for (uint32_t n = 0U; n < TEST_TONE_FRAMES; n++)
  {
    /* The phase in whole units is reduced with integers first: no float drift */
    uint32_t units = (n * TEST_TONE_CYCLES) % TEST_TONE_FRAMES;
    float value = sinf(two_pi * (float)units / (float)TEST_TONE_FRAMES) * (float)TEST_TONE_AMPLITUDE;
    int16_t sample = (int16_t)((value >= 0.0f) ? (value + 0.5f) : (value - 0.5f));

    stereo[2U * n] = sample;
    stereo[2U * n + 1U] = sample;
  }
}

static int16_t table[2U * TEST_TONE_FRAMES];
static uint32_t position;  /* frame of the table to play next */

void TestTone_Init(void)
{
  TestTone_Fill(table);
  position = 0U;
}

void TestTone_Render(int16_t *stereo, uint32_t frames)
{
  for (uint32_t n = 0U; n < frames; n++)
  {
    stereo[2U * n] = table[2U * position];
    stereo[2U * n + 1U] = table[2U * position + 1U];
    if (++position >= TEST_TONE_FRAMES)
    {
      position = 0U;
    }
  }
}
