/**
  ******************************************************************************
  * @file    drums.h
  * @brief   The drum part of one bar
  *
  *          Every composition gets one of three grooves. The softer A keeps only
  *          the kick and the hats, B opens the hat at the end of the bar, the
  *          fourth bar of a part ends with a small fill, the long ending closes
  *          with one hit and the pause is silent. Nothing here uses the random
  *          generator of the composer. Pure C, no hardware.
  ******************************************************************************
  */
#ifndef DRUMS_H
#define DRUMS_H

#include <stdint.h>
#include "composer.h"

#ifdef __cplusplus
extern "C" {
#endif

/* General MIDI note numbers, as in drum_synth.h */
#define DRUMS_KICK        36U
#define DRUMS_SNARE       38U
#define DRUMS_HAT_CLOSED  42U
#define DRUMS_HAT_OPEN    46U

#define DRUMS_MAX_EVENTS  20U
#define DRUMS_STYLES      3U

typedef struct
{
  uint8_t at_step;   /* 0..15, events are in the order of the time */
  uint8_t note;
  uint8_t velocity;
} Drum_Event;

/* Fill the drum events of the bar and return their number (0..DRUMS_MAX_EVENTS) */
uint8_t Drums_PlanBar(const Composer_BarInfo *info, Drum_Event *events);

#ifdef __cplusplus
}
#endif

#endif /* DRUMS_H */
