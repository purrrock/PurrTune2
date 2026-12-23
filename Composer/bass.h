/**
  ******************************************************************************
  * @file    bass.h
  * @brief   The bass part: the root of the chord (sometimes its fifth) in the low register
  *
  *          For every bar the composer has composed, this part plans the bass
  *          notes. The melody and the harmony are not touched.
  *
  *          Rules:
  *            - the root of the chord of the bar (A, F, D, E); in the long ending
  *              E and then A, like the harmony;
  *            - the range is BASS_NOTE_LOW .. BASS_NOTE_HIGH (A1..G#2), entirely
  *              below the harmony (its lowest note is A2 = 45), so the bass and
  *              the chords never play the same note;
  *            - one note at a time (the bass budget of the voice manager is 1);
  *            - the rhythm uses only the steps 0 and 8 of the bar, where the
  *              melody events always begin: a whole-bar note, two half-bar
  *              notes, root then fifth, or a note that leaves a breath at the
  *              end of the bar; the choice follows the position of the bar in
  *              the composition (the same bar gives the same rhythm);
  *            - velocity 66..100: the ear hears the low register badly.
  *
  *          Pure C, no hardware.
  ******************************************************************************
  */
#ifndef BASS_H
#define BASS_H

#include <stdint.h>
#include "composer.h"
#include "part_event.h"

#ifdef __cplusplus
extern "C" {
#endif

#define BASS_MAX_EVENTS    2U    /* notes in a bar */
#define BASS_NOTE_LOW      33U   /* A1 */
#define BASS_NOTE_HIGH     44U   /* G#2: one semitone below the lowest note of the harmony */
#define BASS_MAX_VELOCITY  100U

typedef Part_Event Bass_Event;   /* note_count is 1 */

/* Forget the previous note (the next one is chosen without regard to it) */
void Bass_Init(void);

/* Plan the bass of the bar described by `info`. Returns the number of events (0 for a pause). */
uint8_t Bass_PlanBar(const Composer_BarInfo *info, Bass_Event *events);

#ifdef __cplusplus
}
#endif

#endif /* BASS_H */
