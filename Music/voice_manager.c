/**
  ******************************************************************************
  * @file    voice_manager.c
  * @brief   Voice budget of the parts, see voice_manager.h
  ******************************************************************************
  */
#include <string.h>
#include "voice_manager.h"

#define NO_OWNER  0U  /* owner[] holds part + 1, so the zeroed state means "free" */

_Static_assert((VOICEMGR_BUDGET_BASS + VOICEMGR_BUDGET_MELODY +
                VOICEMGR_BUDGET_HARMONY + VOICEMGR_BUDGET_ARPEGGIO) <= VOICEMGR_ENGINE_VOICES,
               "the default budgets exceed the voices of the engine");

static uint8_t budget[VOICE_PART_COUNT] =
{
  [VOICE_PART_BASS] = VOICEMGR_BUDGET_BASS,
  [VOICE_PART_MELODY] = VOICEMGR_BUDGET_MELODY,
  [VOICE_PART_HARMONY] = VOICEMGR_BUDGET_HARMONY,
  [VOICE_PART_ARPEGGIO] = VOICEMGR_BUDGET_ARPEGGIO
};
static uint8_t active_in[VOICE_PART_COUNT];
static uint8_t active_total;
static uint8_t owner[128];  /* part + 1 of the part that holds the MIDI note, NO_OWNER if free */
static VoiceMgr_Stats stats;

static void SetDefaultBudgets(void)
{
  budget[VOICE_PART_BASS] = VOICEMGR_BUDGET_BASS;
  budget[VOICE_PART_MELODY] = VOICEMGR_BUDGET_MELODY;
  budget[VOICE_PART_HARMONY] = VOICEMGR_BUDGET_HARMONY;
  budget[VOICE_PART_ARPEGGIO] = VOICEMGR_BUDGET_ARPEGGIO;
}

void VoiceMgr_Reset(void)
{
  memset(owner, NO_OWNER, sizeof owner);
  memset(active_in, 0, sizeof active_in);
  active_total = 0U;
}

void VoiceMgr_Init(void)
{
  SetDefaultBudgets();
  VoiceMgr_Reset();
  memset(&stats, 0, sizeof stats);
}

uint8_t VoiceMgr_SetBudget(Voice_Part part, uint8_t voices)
{
  uint32_t sum = voices;

  if ((unsigned)part >= (unsigned)VOICE_PART_COUNT)
  {
    return 0U;
  }
  for (unsigned i = 0U; i < (unsigned)VOICE_PART_COUNT; i++)
  {
    if (i != (unsigned)part)
    {
      sum += budget[i];
    }
  }
  if (sum > VOICEMGR_ENGINE_VOICES)
  {
    return 0U;
  }
  budget[part] = voices;
  return 1U;
}

uint8_t VoiceMgr_GetBudget(Voice_Part part)
{
  return ((unsigned)part < (unsigned)VOICE_PART_COUNT) ? budget[part] : 0U;
}

uint8_t VoiceMgr_NoteOn(Voice_Part part, uint8_t note)
{
  if (((unsigned)part >= (unsigned)VOICE_PART_COUNT) || (note > 127U))
  {
    return 0U;
  }
  if (owner[note] != NO_OWNER)
  {
    stats.refused_duplicate++;
    return 0U;
  }
  /* The second condition cannot fail while the budgets are valid; it keeps the
   * limit of the engine true even if a budget was lowered below the notes that
   * were already sounding and then raised again. */
  if ((active_in[part] >= budget[part]) || (active_total >= VOICEMGR_ENGINE_VOICES))
  {
    stats.refused_budget[part]++;
    return 0U;
  }

  owner[note] = (uint8_t)(part + 1);
  active_in[part]++;
  active_total++;
  stats.granted[part]++;
  if (active_in[part] > stats.max_active_part[part])
  {
    stats.max_active_part[part] = active_in[part];
  }
  if (active_total > stats.max_active)
  {
    stats.max_active = active_total;
  }
  return 1U;
}

uint8_t VoiceMgr_NoteOff(Voice_Part part, uint8_t note)
{
  if (((unsigned)part >= (unsigned)VOICE_PART_COUNT) || (note > 127U) ||
      (owner[note] != (uint8_t)(part + 1)))
  {
    return 0U;
  }
  owner[note] = NO_OWNER;
  active_in[part]--;
  active_total--;
  return 1U;
}

uint8_t VoiceMgr_Free(Voice_Part part)
{
  uint8_t own;
  uint8_t engine;

  if ((unsigned)part >= (unsigned)VOICE_PART_COUNT)
  {
    return 0U;
  }
  own = (budget[part] > active_in[part]) ? (uint8_t)(budget[part] - active_in[part]) : 0U;
  engine = (VOICEMGR_ENGINE_VOICES > active_total)
             ? (uint8_t)(VOICEMGR_ENGINE_VOICES - active_total) : 0U;
  return (own < engine) ? own : engine;
}

uint8_t VoiceMgr_Active(void)
{
  return active_total;
}

uint8_t VoiceMgr_ActiveIn(Voice_Part part)
{
  return ((unsigned)part < (unsigned)VOICE_PART_COUNT) ? active_in[part] : 0U;
}

const VoiceMgr_Stats *VoiceMgr_GetStats(void)
{
  return &stats;
}
