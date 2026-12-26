/**
  ******************************************************************************
  * @file    key.c
  * @brief   Keys of the INFINITE mode, see key.h
  ******************************************************************************
  */
#include "key.h"

static const struct
{
  uint8_t offset;  /* semitones above A */
  uint8_t major;
} keys[KEY_COUNT] =
{
  [KEY_A_MINOR] = {0U, 0U},
  [KEY_A_MAJOR] = {0U, 1U},
  [KEY_D_MINOR] = {5U, 0U},
  [KEY_E_MINOR] = {7U, 0U},
  [KEY_C_MAJOR] = {3U, 1U},
  [KEY_D_MAJOR] = {5U, 1U},
  [KEY_F_MAJOR] = {8U, 1U},
  [KEY_G_MAJOR] = {10U, 1U},
};

uint8_t Key_IsMajor(uint8_t key)
{
  return (key < KEY_COUNT) ? keys[key].major : 0U;
}

uint8_t Key_Offset(uint8_t key)
{
  return (key < KEY_COUNT) ? keys[key].offset : 0U;
}

uint8_t Key_Note(uint8_t note, uint8_t key)
{
  /* Major: C -> C#, F -> F# before the transposition */
  if (Key_IsMajor(key) && (((note % 12U) == 0U) || ((note % 12U) == 5U)))
  {
    note++;
  }
  return (uint8_t)(note + Key_Offset(key));
}

const char *Key_Name(uint8_t key)
{
  static const char *const names[KEY_COUNT] =
  {
    "A minor", "A major", "D minor", "E minor", "C major", "D major", "F major", "G major"
  };

  return names[(key < KEY_COUNT) ? key : KEY_A_MINOR];
}
