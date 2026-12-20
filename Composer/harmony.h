/**
  ******************************************************************************
  * @file    harmony.h
  * @brief   The harmony part: a triad of the chord of the bar, played under the melody
  *
  *          For every bar the composer has composed, this part plans the chord
  *          events: which notes, when in the bar, for how long and how loud. The
  *          melody is not touched (its random numbers are not used here), so the
  *          melody is the same with and without the harmony.
  *
  *          Rules:
  *            - the chord is the chord of the bar (Am, F, Dm, E; the long ending
  *              plays E and then Am);
  *            - the voicing is a triad in HARMONY_NOTE_LOW .. HARMONY_NOTE_HIGH,
  *              entirely below the melody (the lowest melody note is A3 = 57),
  *              so the two never play the same note; among the possible voicings
  *              the one that moves the least from the previous chord is taken;
  *            - velocity 34..50, always below the soft melody (64) and below
  *              the knee of the soft limiter of the E-Piano (see Plan.md, B3);
  *            - the rhythm is a whole-bar chord, or two half-bar chords in the
  *              part B and sometimes elsewhere, chosen from the position of the
  *              bar in the composition (the same bar gives the same rhythm).
  *
  *          Pure C, no hardware.
  ******************************************************************************
  */
#ifndef HARMONY_H
#define HARMONY_H

#include <stdint.h>
#include "composer.h"

#ifdef __cplusplus
extern "C" {
#endif

#define HARMONY_MAX_EVENTS    2U    /* chords in a bar */
#define HARMONY_MAX_NOTES     3U    /* a triad: the harmony budget of the voice manager */
#define HARMONY_NOTE_LOW      45U   /* A2 */
#define HARMONY_NOTE_HIGH     56U   /* G#3: one semitone below the lowest note of the melody */
#define HARMONY_MAX_VELOCITY  50U

typedef struct
{
  uint8_t at_step;      /* start in the bar, in steps 0..15 */
  uint8_t steps;        /* length in steps; the chord ends at its end (less a short gap) */
  uint8_t velocity;
  uint8_t note_count;   /* 3 */
  uint8_t notes[HARMONY_MAX_NOTES];   /* ascending */
} Harmony_Event;

/* Forget the previous chord (voice leading starts afresh) */
void Harmony_Init(void);

/* Plan the chords of the bar described by `info`. Returns the number of events (0 for a pause). */
uint8_t Harmony_PlanBar(const Composer_BarInfo *info, Harmony_Event *events);

#ifdef __cplusplus
}
#endif

#endif /* HARMONY_H */
