/**
  ******************************************************************************
  * @file    key.c
  * @brief   Keys of the INFINITE mode, see key.h
  ******************************************************************************
  */
#include "key.h"

uint8_t Key_Note(uint8_t note, uint8_t key)
{
  switch (key)
  {
    case KEY_A_MAJOR:
      /* C -> C#, F -> F# */
      return (uint8_t)(note + (((note % 12U) == 0U) || ((note % 12U) == 5U) ? 1U : 0U));
    case KEY_D_MINOR:
      return (uint8_t)(note + 5U);
    case KEY_E_MINOR:
      return (uint8_t)(note + 7U);
    default:
      return note;
  }
}

const char *Key_Name(uint8_t key)
{
  static const char *const names[KEY_COUNT] = {"A minor", "A major", "D minor", "E minor"};

  return names[(key < KEY_COUNT) ? key : KEY_A_MINOR];
}
