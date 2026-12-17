/**
  ******************************************************************************
  * @file    music.h
  * @brief   Non-blocking music sequencer
  ******************************************************************************
  */
#ifndef __MUSIC_H__
#define __MUSIC_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "buzzer.h"

#define MUSIC_NOTE_GAP_MS     20U  /* silence at the end of each note */

/* Play loud even off a strong beat (syncopation) */
#define MUSIC_ACCENT          0x01U
#define MUSIC_STACCATO        0x02U  /* sounds for less than half */
#define MUSIC_ARPEGGIO        0x04U  /* cycles frequency and arpeggio[] */
#define MUSIC_GLIDE           0x08U  /* slides from the previous pitch */
#define MUSIC_MEOW            0x10U
#define MUSIC_PAUSE           0x20U  /* silence between compositions */
#define MUSIC_PIANO           0x40U  /* loud only on accents */
#define MUSIC_FORTE           0x80U  /* always loud */

typedef struct
{
  uint16_t frequency;    /* Hz, 0 = rest */
  uint16_t arpeggio[2];  /* upper chord tones for MUSIC_ARPEGGIO */
  uint8_t steps;         /* duration in 1/16 steps, at least 1 */
  uint8_t flags;         /* MUSIC_... bits */
  uint8_t stretch;       /* step length, % of RHYTHM_STEP_MS: tempo and rit. */
} Music_Event;

/* Reset the sequence to the beginning */
void Music_Init(uint32_t seed);

/* Call at the beginning of every 1/16 step: switches to the next event */
void Music_Step(uint32_t time, uint8_t step);

/* Call from the main loop: ends notes before the next one. Never blocks. */
void Music_Update(uint32_t now);

/* 1 while the pause between two compositions is running */
uint8_t Music_IsPause(void);

#ifdef __cplusplus
}
#endif

#endif /* __MUSIC_H__ */
