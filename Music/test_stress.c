/**
  ******************************************************************************
  * @file    test_stress.c
  * @brief   Worst-case load script, see test_stress.h
  ******************************************************************************
  */
#include "script_player.h"
#include "test_stress.h"

#define VELOCITY       64U
#define STORM_START    6000U
#define STORM_STEP     120U
#define STORM_STEPS    40U
#define SET_B_ON_MS    5800U   /* a little before the storm: set B sounds, the tails of set A still fade */
#define SET_A_OFF_MS   2500U
#define ALL_OFF_MS     (STORM_START + STORM_STEPS * STORM_STEP)

/* Two sets of 8 notes, all different, spread over the range of the instrument */
static const uint8_t set_a[TEST_STRESS_NOTES] = { 40, 47, 52, 59, 64, 67, 71, 76 };
static const uint8_t set_b[TEST_STRESS_NOTES] = { 43, 50, 55, 57, 62, 69, 72, 79 };

/* Events, in the order of the time:
 *   0..7     set A on at 0
 *   8..15    set A off at SET_A_OFF_MS
 *   16..23   set B on at SET_B_ON_MS
 *   24..663  storm: 40 steps of 16 events (8 off of the set that sounds, then 8 on of the other)
 *   664      All Notes Off at ALL_OFF_MS */
#define STORM_FIRST    24U
#define EVENT_COUNT    (STORM_FIRST + STORM_STEPS * 2U * TEST_STRESS_NOTES + 1U)

static void GetEvent(uint32_t index, ScriptEvent *out)
{
  out->velocity = 0U;
  if (index < TEST_STRESS_NOTES)
  {
    out->at_ms = 0U;
    out->type = SCRIPT_NOTE_ON;
    out->note = set_a[index];
    out->velocity = VELOCITY;
  }
  else if (index < 2U * TEST_STRESS_NOTES)
  {
    out->at_ms = SET_A_OFF_MS;
    out->type = SCRIPT_NOTE_OFF;
    out->note = set_a[index - TEST_STRESS_NOTES];
  }
  else if (index < STORM_FIRST)
  {
    out->at_ms = SET_B_ON_MS;
    out->type = SCRIPT_NOTE_ON;
    out->note = set_b[index - 2U * TEST_STRESS_NOTES];
    out->velocity = VELOCITY;
  }
  else if (index < EVENT_COUNT - 1U)
  {
    const uint32_t offset = index - STORM_FIRST;
    const uint32_t step = offset / (2U * TEST_STRESS_NOTES);
    const uint32_t k = offset % (2U * TEST_STRESS_NOTES);
    /* Even steps start set A (set B sounds before), odd steps start set B */
    const uint8_t *starting = ((step & 1U) == 0U) ? set_a : set_b;
    const uint8_t *ending = ((step & 1U) == 0U) ? set_b : set_a;

    out->at_ms = STORM_START + step * STORM_STEP;
    if (k < TEST_STRESS_NOTES)
    {
      out->type = SCRIPT_NOTE_OFF;
      out->note = ending[k];
    }
    else
    {
      out->type = SCRIPT_NOTE_ON;
      out->note = starting[k - TEST_STRESS_NOTES];
      out->velocity = VELOCITY;
    }
  }
  else
  {
    out->at_ms = ALL_OFF_MS;
    out->type = SCRIPT_ALL_NOTES_OFF;
    out->note = 0U;
  }
}

static const ScriptDescription description =
{
  GetEvent, EVENT_COUNT, TEST_STRESS_LOOP_MS
};

static ScriptPlayer player;

void TestStress_Init(const TestStress_Sink *sink)
{
  const ScriptSink script_sink = { sink->note_on, sink->note_off, sink->all_notes_off };

  ScriptPlayer_Init(&player, &description, &script_sink);
}

void TestStress_Update(uint32_t frames)
{
  ScriptPlayer_Update(&player, frames);
}

uint32_t TestStress_GetLoops(void)
{
  return player.loops;
}

uint32_t TestStress_GetEventCount(void)
{
  return EVENT_COUNT;
}

uint32_t TestStress_GetEventTimeMs(uint32_t index)
{
  ScriptEvent e;

  GetEvent(index, &e);
  return e.at_ms;
}
