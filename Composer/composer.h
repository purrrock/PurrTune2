/**
  ******************************************************************************
  * @file    composer.h
  * @brief   Rule-based melody generator, A harmonic minor, AABA form
  ******************************************************************************
  */
#ifndef __COMPOSER_H__
#define __COMPOSER_H__

#include "music.h"

#define COMPOSER_SEED           0x50555252U  /* any non-zero value */
#define COMPOSER_OCTAVE_SHIFT   0U           /* 0: A3-A5, 1: A4-A6 */
#define COMPOSER_MAX_EVENTS     8U           /* per bar */

void Composer_Init(uint32_t seed);

/* Fill one bar (16 steps) and return the number of events */
uint8_t Composer_NextBar(Music_Event *events);

#endif /* __COMPOSER_H__ */
