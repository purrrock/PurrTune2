/**
  ******************************************************************************
  * @file    arpeggio.h
  * @brief   The arpeggio part: single high chord tones above the melody (step D4)
  *
  *          Rules:
  *            - the three tones of the chord of the bar (Am, F, Dm, E) in
  *              ARPEGGIO_NOTE_LOW .. ARPEGGIO_NOTE_HIGH (A#5..A6), above the
  *              main notes of the melody (the highest is A5 = 81);
  *            - the rolled chords of the melody reach F6 = 89, so the part is
  *              silent while the melody plays one (Arpeggio_AvoidMelody): the
  *              arpeggio never takes a note that the melody wants;
  *            - one note at a time (the arpeggio budget of the voice manager);
  *            - velocity 26..38: a quiet sparkle;
  *            - density (ARPEGGIO_DENSITY_*) sets how many notes a bar gets:
  *                                part A  A soft   B    A
  *                SPARSE             -      2      4    2
  *                NORMAL             -      4      8    4
  *              the first part of a composition states the theme without it;
  *              the first bar of the long ending has a sparse figure; the last
  *              bar (the melody rolls the final chord) and pauses are silent;
  *            - the direction (up, down, up-down) follows the position of the
  *              bar in the composition (the same bar gives the same figure).
  *
  *          Pure C, no hardware.
  ******************************************************************************
  */
#ifndef ARPEGGIO_H
#define ARPEGGIO_H

#include <stdint.h>
#include "composer.h"
#include "music_event.h"
#include "part_event.h"

#ifdef __cplusplus
extern "C" {
#endif

#define ARPEGGIO_MAX_EVENTS      8U    /* notes in a bar: eighths at most */
#define ARPEGGIO_NOTE_LOW        82U   /* A#5: one semitone above the highest main note of the melody */
#define ARPEGGIO_NOTE_HIGH       93U   /* A6 */
#define ARPEGGIO_MAX_VELOCITY    38U

#define ARPEGGIO_DENSITY_OFF     0U
#define ARPEGGIO_DENSITY_SPARSE  1U
#define ARPEGGIO_DENSITY_NORMAL  2U

typedef Part_Event Arpeggio_Event;   /* note_count is 1 */

/* Plan the arpeggio of the bar described by `info`. Returns the number of events (0: silent). */
uint8_t Arpeggio_PlanBar(const Composer_BarInfo *info, uint8_t density, Arpeggio_Event *events);

/* Drop the notes that would sound during a melody event with MUSIC_ARPEGGIO. Returns the new number of events. */
uint8_t Arpeggio_AvoidMelody(Arpeggio_Event *events, uint8_t count, const Music_Event *melody, uint8_t melody_count);

#ifdef __cplusplus
}
#endif

#endif /* ARPEGGIO_H */
