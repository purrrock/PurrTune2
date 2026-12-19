/**
  ******************************************************************************
  * @file    test_stress.h
  * @brief   Worst-case load for the sound engine (step B4)
  *
  *          A script that makes the E-Piano work as hard as it can, in a loop
  *          (TEST_STRESS_LOOP_MS), to measure the render time of a block:
  *            1. 8 new notes at the same moment, held: 8 voices sustained;
  *            2. all 8 released together: 8 voices fading out (the tails);
  *            3. 8 notes of another set start while the tails still sound
  *               (all voices busy: the engine takes the quietest released);
  *            4. a storm: every 120 ms the 8 notes sounding are released and
  *               8 other notes start (16 events in one block, 40 times);
  *            5. All Notes Off and the tails die away before the next pass.
  *
  *          The velocity is moderate: the cost of a block does not depend on
  *          it and the speakers stay at a sane level (turn the volume of the
  *          speakers down anyway for the first run). Pure C, no hardware.
  ******************************************************************************
  */
#ifndef TEST_STRESS_H
#define TEST_STRESS_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif


#define TEST_STRESS_LOOP_MS  16000U
#define TEST_STRESS_NOTES    8U      /* notes of a set = voices of the engine */

typedef struct
{
  void (*note_on)(uint8_t note, uint8_t velocity);
  void (*note_off)(uint8_t note);
  void (*all_notes_off)(void);
} TestStress_Sink;

/* Start from the beginning of the script. The sink is copied. */
void TestStress_Init(const TestStress_Sink *sink);

/* Call before rendering a block of `frames` frames (48 kHz) */
void TestStress_Update(uint32_t frames);

/* Completed passes of the script */
uint32_t TestStress_GetLoops(void);

/* The script itself (for the tests) */
uint32_t TestStress_GetEventCount(void);
uint32_t TestStress_GetEventTimeMs(uint32_t index);

#ifdef __cplusplus
}
#endif

#endif /* TEST_STRESS_H */
