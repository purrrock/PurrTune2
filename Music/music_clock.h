/**
  ******************************************************************************
  * @file    music_clock.h
  * @brief   Music time counted in the rendered audio frames
  *
  *          The sequencer works in milliseconds. In the firmware these
  *          milliseconds come from the audio itself, not from the system
  *          timer: every rendered block adds its frames. The tempo is then tied
  *          to the sound by construction, cannot drift against it and does not
  *          depend on how busy the main loop is. 48 frames are exactly 1 ms at
  *          48 kHz, so the conversion is a division by 48 with a remainder, no
  *          rounding error ever builds up. Pure C.
  ******************************************************************************
  */
#ifndef MUSIC_CLOCK_H
#define MUSIC_CLOCK_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define MUSIC_CLOCK_FRAMES_PER_MS  48U   /* AUDIO_SAMPLE_RATE / 1000 */

typedef struct
{
  uint32_t ms;         /* whole milliseconds since the start (wraps after 49 days, like a tick counter) */
  uint32_t remainder;  /* frames of the millisecond that is not complete yet, 0..47 */
} MusicClock;

void MusicClock_Init(MusicClock *clock);

/* A block of `frames` frames has been rendered */
void MusicClock_Advance(MusicClock *clock, uint32_t frames);

#ifdef __cplusplus
}
#endif

#endif /* MUSIC_CLOCK_H */
