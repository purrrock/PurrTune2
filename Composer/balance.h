/**
  ******************************************************************************
  * @file    balance.h
  * @brief   Balance of the parts of one bar (step D5)
  *
  *          Runs after every part of the bar is planned; the melody is never
  *          changed.
  *            - a harmony tone a semitone (or a minor ninth) from a melody note
  *              that sounds with it for BALANCE_HARMONY_CLASH_STEPS or more is
  *              left out of the chord (at least one tone stays). Shorter
  *              meetings are passing notes and stay;
  *            - the same for an arpeggio note, from
  *              BALANCE_ARPEGGIO_CLASH_STEPS: the sparkle is free to drop;
  *            - the first bar of every part gets a slightly louder first chord
  *              and bass note.
  *
  *          Pure C, no hardware.
  ******************************************************************************
  */
#ifndef BALANCE_H
#define BALANCE_H

#include "music_bar.h"

#ifdef __cplusplus
extern "C" {
#endif

#define BALANCE_HARMONY_CLASH_STEPS   4U  /* a quarter note */
#define BALANCE_ARPEGGIO_CLASH_STEPS  2U  /* an eighth */
#define BALANCE_ACCENT                4U  /* added to velocity on the first bar of a part */

void Balance_Apply(Music_Bar *bar);

#ifdef __cplusplus
}
#endif

#endif /* BALANCE_H */
