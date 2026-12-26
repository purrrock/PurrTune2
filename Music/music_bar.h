/**
  ******************************************************************************
  * @file    music_bar.h
  * @brief   One composed bar with all its parts
  ******************************************************************************
  */
#ifndef MUSIC_BAR_H
#define MUSIC_BAR_H

#include <stdint.h>
#include "arpeggio.h"
#include "bass.h"
#include "composer.h"
#include "drums.h"
#include "harmony.h"
#include "music_event.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct
{
  Music_Event events[COMPOSER_MAX_EVENTS];   /* the melody */
  uint8_t count;                             /* number of melody events, 1..COMPOSER_MAX_EVENTS */
  Composer_BarInfo info;
  Harmony_Event harmony[HARMONY_MAX_EVENTS]; /* the chords of the bar */
  uint8_t harmony_count;                     /* 0: none */
  Bass_Event bass[BASS_MAX_EVENTS];          /* the bass notes of the bar */
  uint8_t bass_count;                        /* 0: none */
  Arpeggio_Event arpeggio[ARPEGGIO_MAX_EVENTS]; /* the high chord tones of the bar */
  uint8_t arpeggio_count;                    /* 0: none */
  Drum_Event drums[DRUMS_MAX_EVENTS];        /* the drum hits of the bar */
  uint8_t drum_count;                        /* 0: none */
} Music_Bar;

#ifdef __cplusplus
}
#endif

#endif /* MUSIC_BAR_H */
