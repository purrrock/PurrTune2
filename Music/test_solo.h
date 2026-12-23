/**
  ******************************************************************************
  * @file    test_solo.h
  * @brief   Listening test: the parts one after another, each alone
  *
  *          Sections: 1 melody (E-Piano), 2 chords, 3 bass, 4 arpeggio,
  *          5 violin, 6 drums. Sections 1..4 are the first TEST_SOLO_BARS bars
  *          of the composer: the same notes and velocities as in the full mix,
  *          the other parts are only muted. The violin plays the melody of
  *          section 1. The drums play single hits, then a beat.
  *          The script is built once by running the sequencer on a virtual
  *          clock, so call TestSolo_Init() before the audio starts.
  *          Pure C, no hardware.
  ******************************************************************************
  */
#ifndef TEST_SOLO_H
#define TEST_SOLO_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define TEST_SOLO_BARS      16U
#define TEST_SOLO_SECTIONS  6U
#define TEST_SOLO_GAP_MS    2000U  /* silence after each section: the tails die out */

typedef struct
{
  void (*note_on)(uint8_t note, uint8_t velocity);          /* E-Piano */
  void (*note_off)(uint8_t note);
  void (*violin_on)(uint8_t note, uint8_t velocity);
  void (*violin_off)(uint8_t note);
  void (*drum_on)(uint8_t note, uint8_t velocity);
  void (*all_notes_off)(void);
} TestSolo_Sink;

/* Uses the sequencer and the composer: nothing else may use them */
void TestSolo_Init(uint32_t seed, const TestSolo_Sink *sink);
/* Call before rendering a block of `frames` frames (48 kHz) */
void TestSolo_Update(uint32_t frames);
/* Section 1..6 of the block being rendered, and its name */
uint32_t TestSolo_GetSection(void);
const char *TestSolo_GetName(uint32_t section);
uint32_t TestSolo_GetLoops(void);
/* Events that did not fit in the table (must be 0) */
uint32_t TestSolo_GetOverflow(void);

#ifdef __cplusplus
}
#endif

#endif /* TEST_SOLO_H */
