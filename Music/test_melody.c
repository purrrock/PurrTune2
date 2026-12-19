/**
  ******************************************************************************
  * @file    test_melody.c
  * @brief   Test melody, see test_melody.h
  ******************************************************************************
  */
#include "script_player.h"
#include "test_melody.h"

typedef struct
{
  uint16_t at_ms;
  uint8_t type;
  uint8_t note;
  uint8_t velocity;
} Event;

#define ON(ms, note, vel)  { (ms), SCRIPT_NOTE_ON, (note), (vel) }
#define OFF(ms, note)      { (ms), SCRIPT_NOTE_OFF, (note), 0U }
#define ALL_OFF(ms)        { (ms), SCRIPT_ALL_NOTES_OFF, 0U, 0U }

/* MIDI notes: A2 45, A3 57, B3 59, C4 60, D4 62, E4 64, F4 65, G4 67, A4 69, B4 71, C5 72, E5 76.
 * The soft limiter of the E-Piano is linear up to 0.6 of the full scale and distorts above it (the
 * residual is -26 dB on the forte chord at full volume). With SYNTH_DEFAULT_VOLUME the 4-note chord
 * reaches the knee at velocity ~120 and the 6-note section at ~100. The forte chord (velocity 100) is
 * the loudest test of the headroom: it must stay clean. */
/* The events MUST be in the order of their time: the player stops at the first one that is not due */
static const Event script[] =
{
  /* 1. A minor scale up, A3..A4, 400 ms per note */
  ON(0, 57, 80),    OFF(340, 57),
  ON(400, 59, 80),  OFF(740, 59),
  ON(800, 60, 80),  OFF(1140, 60),
  ON(1200, 62, 80), OFF(1540, 62),
  ON(1600, 64, 80), OFF(1940, 64),
  ON(2000, 65, 80), OFF(2340, 65),
  ON(2400, 67, 80), OFF(2740, 67),
  ON(2800, 69, 80), OFF(3140, 69),

  /* 2. velocity: A4 soft, medium, hard */
  ON(4000, 69, 25),  OFF(4600, 69),
  ON(5000, 69, 70),  OFF(5600, 69),
  ON(6000, 69, 120), OFF(6600, 69),

  /* 3. chord Am (A3 C4 E4 A4), mezzo piano, 4 voices */
  ON(8000, 57, 55), ON(8000, 60, 55), ON(8000, 64, 55), ON(8000, 69, 55),
  OFF(10500, 57),   OFF(10500, 60),   OFF(10500, 64),   OFF(10500, 69),

  /* 4. the same chord rolled up: 1, 2, 3, 4 voices */
  ON(11500, 57, 50), ON(11700, 60, 50), ON(11900, 64, 50), ON(12100, 69, 50),
  OFF(13600, 57),    OFF(13600, 60),    OFF(13600, 64),    OFF(13600, 69),

  /* 5. bass A2, pad Am, melody with overlapping notes: 6 voices at most */
  ON(14500, 45, 55), ON(14500, 57, 35), ON(14500, 60, 35), ON(14500, 64, 35), ON(14500, 76, 60),
  ON(15300, 72, 60), OFF(15400, 76),
  ON(16100, 71, 60), OFF(16200, 72),
  ON(16900, 69, 60), OFF(17000, 71),
  ON(17700, 72, 60), OFF(17800, 69),
  OFF(19000, 72),
  OFF(19500, 45),    OFF(19500, 57),    OFF(19500, 60),    OFF(19500, 64),

  /* 6. chord Am, forte, 4 voices (the headroom test); All Notes Off instead of the separate Note Offs */
  ON(20500, 57, 100), ON(20500, 60, 100), ON(20500, 64, 100), ON(20500, 69, 100),
  ALL_OFF(22500)
};

#define EVENT_COUNT  (sizeof script / sizeof script[0])

static void GetEvent(uint32_t index, ScriptEvent *out)
{
  out->at_ms = script[index].at_ms;
  out->type = script[index].type;
  out->note = script[index].note;
  out->velocity = script[index].velocity;
}

static const ScriptDescription description =
{
  GetEvent, (uint32_t)EVENT_COUNT, TEST_MELODY_LOOP_MS
};

static ScriptPlayer player;

void TestMelody_Init(const TestMelody_Sink *sink)
{
  const ScriptSink script_sink = { sink->note_on, sink->note_off, sink->all_notes_off };

  ScriptPlayer_Init(&player, &description, &script_sink);
}

void TestMelody_Update(uint32_t frames)
{
  ScriptPlayer_Update(&player, frames);
}

uint32_t TestMelody_GetLoops(void)
{
  return player.loops;
}

uint32_t TestMelody_GetEventCount(void)
{
  return (uint32_t)EVENT_COUNT;
}

uint32_t TestMelody_GetEventTimeMs(uint32_t index)
{
  return (index < EVENT_COUNT) ? script[index].at_ms : 0U;
}
