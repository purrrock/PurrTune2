/**
  ******************************************************************************
  * @file    rhythm.h
  * @brief   4/4 step clock shared by the music engine and the LED controller
  ******************************************************************************
  */
#ifndef __RHYTHM_H__
#define __RHYTHM_H__

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif


#define RHYTHM_BPM             100U
#define RHYTHM_STEPS_PER_BEAT  4U
#define RHYTHM_STEPS_PER_BAR   16U
#define RHYTHM_STEP_MS         (60000U / RHYTHM_BPM / RHYTHM_STEPS_PER_BEAT)  /* 150 ms */

/* RHYTHM_BPM is the nominal tempo. The composer changes the real tempo by
 * stretching the step: 100 = nominal, 120 = 20 % longer (slower), 84 = faster. */

/* Restart the grid: the next Rhythm_Update() reports step 0 of a bar */
void Rhythm_Start(uint32_t now);

/* Length of one step as a percentage of RHYTHM_STEP_MS. It applies from the
 * step that is running now: the composer sets it when a note starts. */
void Rhythm_SetStretch(uint8_t percent);

/* Length of the current step, ms */
uint32_t Rhythm_GetStepMs(void);

/* Returns 1 once at the beginning of every 1/16 step */
uint8_t Rhythm_Update(uint32_t now);

/* Position in the bar, 0..15 */
uint8_t Rhythm_GetStep(void);

/* Planned start time of the current step, ms */
uint32_t Rhythm_GetStepTime(void);

static inline uint8_t Rhythm_IsBeat(uint8_t step)
{
  return (step % RHYTHM_STEPS_PER_BEAT) == 0U;
}

static inline uint8_t Rhythm_IsBarStart(uint8_t step)
{
  return step == 0U;
}

/* In 4/4 beats 1 and 3 are strong, beats 2 and 4 are weak */
static inline uint8_t Rhythm_IsStrongBeat(uint8_t step)
{
  return (step % (RHYTHM_STEPS_PER_BAR / 2U)) == 0U;
}

#ifdef __cplusplus
}
#endif

#endif /* __RHYTHM_H__ */
