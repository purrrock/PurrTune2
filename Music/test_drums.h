/**
  ******************************************************************************
  * @file    test_drums.h
  * @brief   Listening and measurement pattern: drums, E-Piano chords and bass,
  *          violin melody
  *
  *          The E-Piano plays with 4 voices (chords and bass) and takes at most 2 new notes per block
  *          while the violin and the drums play (CMake PURRTUNE_ENSEMBLE_*).
  *
  *          Sections of 4 bars at 100 BPM (the load class in the UART log):
  *            1 single hits: kick, snare, closed hat, open hat (4 of each)
  *            2 drums alone              4 drums, chords, bass and violin
  *            3 drums, chords and bass   5 worst case: dense drums, chords twice a bar, fast violin
  *                                       6 the same as 5 without drums (reference)
  *          Pure C, no hardware.
  ******************************************************************************
  */
#ifndef TEST_DRUMS_H
#define TEST_DRUMS_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define TEST_DRUMS_STEP_MS     150U                        /* a sixteenth at 100 BPM */
#define TEST_DRUMS_SECTION_MS  (64U * TEST_DRUMS_STEP_MS)  /* 4 bars: 9.6 s */
#define TEST_DRUMS_SECTIONS    6U
#define TEST_DRUMS_LOOP_MS     (TEST_DRUMS_SECTIONS * TEST_DRUMS_SECTION_MS + 1500U)

typedef struct
{
  void (*note_on)(uint8_t note, uint8_t velocity);          /* E-Piano */
  void (*note_off)(uint8_t note);
  void (*violin_on)(uint8_t note, uint8_t velocity);
  void (*violin_off)(uint8_t note);
  void (*drum_on)(uint8_t note, uint8_t velocity);
  void (*all_notes_off)(void);
} TestDrums_Sink;

void TestDrums_Init(const TestDrums_Sink *sink);
/* Call before rendering a block of `frames` frames (48 kHz) */
void TestDrums_Update(uint32_t frames);
/* Section 1..6 of the block being rendered */
uint32_t TestDrums_GetSection(void);
uint32_t TestDrums_GetLoops(void);
/* Events that did not fit in the table (must be 0) */
uint32_t TestDrums_GetOverflow(void);

#ifdef __cplusplus
}
#endif

#endif /* TEST_DRUMS_H */
