/**
  ******************************************************************************
  * @file    music_clock.c
  * @brief   Music time counted in the rendered audio frames, see music_clock.h
  ******************************************************************************
  */
#include "music_clock.h"

void MusicClock_Init(MusicClock *clock)
{
  clock->ms = 0U;
  clock->remainder = 0U;
}

void MusicClock_Advance(MusicClock *clock, uint32_t frames)
{
  /* The remainder is below 48, so the sum cannot overflow for any realistic block */
  uint32_t total = clock->remainder + frames;

  clock->ms += total / MUSIC_CLOCK_FRAMES_PER_MS;
  clock->remainder = total % MUSIC_CLOCK_FRAMES_PER_MS;
}
