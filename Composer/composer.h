/**
  ******************************************************************************
  * @file    composer.h
  * @brief   Rule-based melody generator, A harmonic minor, AABA form
  ******************************************************************************
  */
#ifndef __COMPOSER_H__
#define __COMPOSER_H__

#include "key.h"
#include "motif.h"
#include "music_event.h"

#ifdef __cplusplus
extern "C" {
#endif


#define COMPOSER_SEED           0x50555252U  /* any non-zero value */
#define COMPOSER_OCTAVE_SHIFT   0U           /* 0: A3-A5, 1: A4-A6 (in MIDI: +12 per step) */
#define COMPOSER_MAX_EVENTS     8U           /* per bar */
#define COMPOSER_PAUSE_STRETCH  50U          /* step length of the pause bar, %: 16 steps = 1.2 s */

#define COMPOSER_NONE           0xFFU        /* no part, bar or chord */

/* Who plays the melody of a composition */
#define COMPOSER_LEAD_EPIANO    0U
#define COMPOSER_LEAD_VIOLIN    1U

/* How compositions follow each other (step E3) */
#define COMPOSER_MODE_TRACK     0U  /* separate compositions: endings and pauses, always A minor */
#define COMPOSER_MODE_INFINITE  1U  /* no stops: modulations, a gently changing tempo */

typedef enum
{
  COMPOSER_BAR_NORMAL = 0,  /* part of a composition */
  COMPOSER_BAR_ENDING_1,    /* long ending, bar 1 of 2 */
  COMPOSER_BAR_ENDING_2,    /* long ending, bar 2 of 2: the final arpeggio */
  COMPOSER_BAR_PAUSE,       /* silence between compositions */
  COMPOSER_BAR_BRIDGE       /* INFINITE: the dominant of the next key */
} Composer_BarKind;

/* What the last Composer_NextBar() call produced; for the log and for the harmony parts */
typedef struct
{
  Composer_BarKind kind;
  uint32_t composition;  /* from 1 */
  uint8_t part;          /* 0..3 = A A B A, COMPOSER_NONE outside normal bars */
  uint8_t bar;           /* 0..3 in the part, COMPOSER_NONE outside normal bars */
  uint8_t chord;         /* 0 Am, 1 F, 2 Dm, 3 E, COMPOSER_NONE if there is none */
  uint8_t tempo;         /* step length, % of RHYTHM_STEP_MS, at the start of the bar */
  uint8_t lead;          /* COMPOSER_LEAD_*, the same for the whole composition */
  uint8_t style;         /* number that picks the drum groove, the same for the whole composition */
  uint8_t key;           /* Key of the bar; chord is the function in it (0 i, 1 VI, 2 iv, 3 V) */
} Composer_BarInfo;

void Composer_Init(uint32_t seed);

/* COMPOSER_MODE_*; Composer_Init() selects TRACK. Call it before the first bar. */
void Composer_SetMode(uint8_t mode);

/* Fill one bar (16 steps) and return the number of events */
uint8_t Composer_NextBar(Music_Event *events);

/* Description of the bar returned by the last Composer_NextBar() */
void Composer_GetBarInfo(Composer_BarInfo *info);

#define COMPOSER_THEME_A        0U
#define COMPOSER_THEME_B        1U

/* The remembered theme of the running composition: A is complete after its
   first four bars, B after bar 12. Read it from the composer's context. */
const Motif_Theme *Composer_GetTheme(uint8_t section);

/* "Am", "F", "Dm", "E" or "-" */
const char *Composer_ChordName(uint8_t chord);

/* The name of the same chord function in a key, e.g. "F#m" */
const char *Composer_ChordNameInKey(uint8_t chord, uint8_t key);

#ifdef __cplusplus
}
#endif

#endif /* __COMPOSER_H__ */
