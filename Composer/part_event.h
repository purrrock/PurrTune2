/**
  ******************************************************************************
  * @file    part_event.h
  * @brief   One event of a part that plays under the melody (harmony, bass)
  ******************************************************************************
  */
#ifndef PART_EVENT_H
#define PART_EVENT_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PART_MAX_NOTES  3U   /* a triad: the harmony budget of the voice manager */

typedef struct
{
  uint8_t at_step;      /* start in the bar, in steps 0..15 */
  uint8_t steps;        /* length in steps; the notes end at its end (less a short gap) */
  uint8_t velocity;
  uint8_t note_count;   /* 1..PART_MAX_NOTES: a chord has 3, a bass note 1 */
  uint8_t notes[PART_MAX_NOTES];   /* ascending */
} Part_Event;

#ifdef __cplusplus
}
#endif

#endif /* PART_EVENT_H */
