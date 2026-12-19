/**
  ******************************************************************************
  * @file    test_melody.h
  * @brief   Test melody for checking the sound engine without the composer
  *
  *          A fixed script of Note On / Note Off events in A minor that goes
  *          round in a loop (TEST_MELODY_LOOP_MS). The time is counted in the
  *          rendered frames, not in the system timer: TestMelody_Update() is
  *          called before every block is rendered, so the events fall on the
  *          block boundaries and the melody keeps the time of the audio even
  *          if the main loop is busy.
  *
  *          What the script covers, in order:
  *            1. the A minor scale, A3..A4 (Note On / Note Off);
  *            2. one note A4 struck softly, medium and hard (velocity);
  *            3. a chord Am of 4 notes, mezzo piano, held and released;
  *            4. the same chord rolled up note by note (1, 2, 3, 4 voices);
  *            5. a bass, a 3-note pad and a melody with overlapping notes
  *               (6 voices at most);
  *            6. a chord Am of 4 notes, forte (the headroom test: it must not
  *               be distorted by the limiter), and All Notes Off.
  *
  *          Pure C, no hardware. The caller gives the functions that play the
  *          notes (the synth adapter), so the script is tested on the PC.
  ******************************************************************************
  */
#ifndef TEST_MELODY_H
#define TEST_MELODY_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The loop is one pass of the script plus a pause; the sound is silent at its end */
#define TEST_MELODY_LOOP_MS  24000U

/* Most notes that sound at once in the script (below the 8 voices of the engine) */
#define TEST_MELODY_MAX_NOTES  6U

typedef struct
{
  void (*note_on)(uint8_t note, uint8_t velocity);
  void (*note_off)(uint8_t note);
  void (*all_notes_off)(void);
} TestMelody_Sink;

/* Start from the beginning of the script. The sink is copied. */
void TestMelody_Init(const TestMelody_Sink *sink);

/* Call before rendering a block of `frames` frames (48 kHz): plays the events that are due.
 * Blocks of any size are fine. */
void TestMelody_Update(uint32_t frames);

/* Completed passes of the script */
uint32_t TestMelody_GetLoops(void);

/* The script itself (for the tests): number of events and the time of an event in ms */
uint32_t TestMelody_GetEventCount(void);
uint32_t TestMelody_GetEventTimeMs(uint32_t index);

#ifdef __cplusplus
}
#endif

#endif /* TEST_MELODY_H */
