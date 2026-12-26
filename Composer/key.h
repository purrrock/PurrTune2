/**
  ******************************************************************************
  * @file    key.h
  * @brief   Keys of the INFINITE mode (step E3)
  *
  *          The composer and the parts think in A harmonic minor. Another key
  *          is applied to the pitches on the way out: a minor key transposes
  *          everything, a major one first raises C and F (A major: the scale
  *          degrees and the chord functions stay) and then transposes. Every
  *          part folds the result back into its own range.
  ******************************************************************************
  */
#ifndef KEY_H
#define KEY_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum
{
  KEY_A_MINOR = 0,  /* home; the minor keys are harmonic */
  KEY_A_MAJOR,
  KEY_D_MINOR,
  KEY_E_MINOR,
  KEY_C_MAJOR,
  KEY_D_MAJOR,
  KEY_F_MAJOR,
  KEY_G_MAJOR,
  KEY_COUNT
} Key;

uint8_t Key_IsMajor(uint8_t key);

/* Semitones the key is above A: 0..11 */
uint8_t Key_Offset(uint8_t key);

/* The note (or pitch class) of A harmonic minor in another key, not folded into any range */
uint8_t Key_Note(uint8_t note, uint8_t key);

/* "A minor", "C major", ... */
const char *Key_Name(uint8_t key);

#ifdef __cplusplus
}
#endif

#endif /* KEY_H */
