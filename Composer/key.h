/**
  ******************************************************************************
  * @file    key.h
  * @brief   Keys of the INFINITE mode (step E3)
  *
  *          The composer and the parts think in A harmonic minor. Another key
  *          is applied to the pitches on the way out: the parallel major raises
  *          C and F (the scale degrees and the chord functions stay), D and E
  *          minor transpose everything. Every part folds the result back into
  *          its own range.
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
  KEY_A_MINOR = 0,  /* home */
  KEY_A_MAJOR,      /* parallel major: A B C# D E F# G# */
  KEY_D_MINOR,      /* subdominant, harmonic */
  KEY_E_MINOR,      /* dominant, harmonic */
  KEY_COUNT
} Key;

/* The note (or pitch class) of A harmonic minor in another key, not folded into any range */
uint8_t Key_Note(uint8_t note, uint8_t key);

/* "A minor", "A major", "D minor", "E minor" */
const char *Key_Name(uint8_t key);

#ifdef __cplusplus
}
#endif

#endif /* KEY_H */
