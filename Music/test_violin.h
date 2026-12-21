/**
  ******************************************************************************
  * @file    test_violin.h
  * @brief   Measurement melody of the violin over the E-Piano (step G)
  *
  *          Sections (the load class in the UART log):
  *            1 violin alone, separate notes     4 violin + chord and bass
  *            2 violin alone, legato scale       5 worst case: 4 E-Piano notes re-struck, fast violin
  *            3 violin alone, short notes        6 E-Piano chord and bass alone (reference)
  *          Pure C, no hardware.
  ******************************************************************************
  */
#ifndef TEST_VIOLIN_H
#define TEST_VIOLIN_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define TEST_VIOLIN_LOOP_MS  41760U

typedef struct
{
  void (*note_on)(uint8_t note, uint8_t velocity);          /* E-Piano */
  void (*note_off)(uint8_t note);
  void (*violin_on)(uint8_t note, uint8_t velocity);
  void (*violin_off)(uint8_t note);
  void (*all_notes_off)(void);
} TestViolin_Sink;

void TestViolin_Init(const TestViolin_Sink *sink);
/* Call before rendering a block of `frames` frames (48 kHz) */
void TestViolin_Update(uint32_t frames);
/* Section 1..6 of the block being rendered */
uint32_t TestViolin_GetSection(void);
uint32_t TestViolin_GetLoops(void);

#ifdef __cplusplus
}
#endif

#endif /* TEST_VIOLIN_H */
