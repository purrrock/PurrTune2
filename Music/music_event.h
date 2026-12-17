/**
  ******************************************************************************
  * @file    music_event.h
  * @brief   One event of a composed bar: a note, a rest or a pause
  *
  *          The type does not depend on any hardware or synthesizer. Pitches
  *          are MIDI note numbers (A4 = 69), so any sound engine can play them.
  ******************************************************************************
  */
#ifndef MUSIC_EVENT_H
#define MUSIC_EVENT_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Play loud even off a strong beat (syncopation) */
#define MUSIC_ACCENT          0x01U
#define MUSIC_STACCATO        0x02U  /* sounds for less than half */
#define MUSIC_ARPEGGIO        0x04U  /* chord tones from arpeggio[] roll up after the note */
#define MUSIC_GLIDE           0x08U  /* slides from the previous pitch (pitch bend, later) */
/* 0x10U was MUSIC_MEOW in PurrTune; it is not generated any more */
#define MUSIC_PAUSE           0x20U  /* silence between compositions */
#define MUSIC_PIANO           0x40U  /* loud only on accents */
#define MUSIC_FORTE           0x80U  /* always loud */

#define MUSIC_REST            0U     /* Music_Event.note of a rest */

typedef struct
{
  uint8_t note;          /* MIDI note number, MUSIC_REST = rest */
  uint8_t arpeggio[2];   /* MIDI notes of the upper chord tones for MUSIC_ARPEGGIO */
  uint8_t steps;         /* duration in 1/16 steps, at least 1 */
  uint8_t flags;         /* MUSIC_... bits */
  uint8_t stretch;       /* step length, % of RHYTHM_STEP_MS: tempo and rit. */
} Music_Event;

#ifdef __cplusplus
}
#endif

#endif /* MUSIC_EVENT_H */
