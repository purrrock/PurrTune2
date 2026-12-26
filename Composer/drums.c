/**
  ******************************************************************************
  * @file    drums.c
  * @brief   The drum part, see drums.h
  ******************************************************************************
  */
#include "drums.h"

/* Bit n = a hit on step n of the bar */
typedef struct
{
  uint16_t kick;
  uint16_t snare;
  uint16_t hat;
} Groove;

#define S(n)  (1U << (n))
#define EIGHTHS   0x5555U
#define QUARTERS  0x1111U

static const Groove grooves[DRUMS_STYLES] =
{
  { S(0) | S(8),        S(4) | S(12), EIGHTHS },              /* straight */
  { S(0) | S(10),       S(8),         EIGHTHS },              /* half time */
  { S(0) | S(6) | S(8), S(4) | S(12), EIGHTHS },              /* push */
};

static uint8_t Add(Drum_Event *events, uint8_t count, uint8_t step, uint8_t note, uint8_t velocity)
{
  if (count < DRUMS_MAX_EVENTS)
  {
    events[count].at_step = step;
    events[count].note = note;
    events[count].velocity = velocity;
    count++;
  }
  return count;
}

uint8_t Drums_PlanBar(const Composer_BarInfo *info, Drum_Event *events)
{
  uint8_t count = 0U;

  if (info->kind == COMPOSER_BAR_PAUSE)
  {
    return 0U;
  }
  if (info->kind == COMPOSER_BAR_ENDING_2)
  {
    count = Add(events, count, 0U, DRUMS_KICK, 100U);
    return Add(events, count, 0U, DRUMS_HAT_OPEN, 80U);
  }

  const uint8_t ending = (info->kind == COMPOSER_BAR_ENDING_1);
  const uint8_t soft = (!ending && (info->part == 1U));    /* A' is piano */
  const uint8_t loud = (!ending && (info->part == 2U));    /* B is forte */
  const uint8_t fill = (!ending && ((info->bar == 3U) || (info->kind == COMPOSER_BAR_BRIDGE)));
  Groove g = grooves[info->style % DRUMS_STYLES];

  if (ending)
  {
    g.kick = S(0);
    g.snare = 0U;
    g.hat = QUARTERS;
  }
  if (soft)
  {
    g.snare = 0U;
    g.hat = QUARTERS;
  }

  for (uint8_t step = 0U; step < 16U; step++)
  {
    const uint32_t bit = S(step);

    if ((g.kick & bit) != 0U)
    {
      count = Add(events, count, step, DRUMS_KICK, soft ? 70U : ((step == 0U) ? 100U : 84U));
    }
    if (((g.snare & bit) != 0U) && !(fill && (step >= 12U)))
    {
      count = Add(events, count, step, DRUMS_SNARE, loud ? 96U : 80U);
    }
    if (fill && !soft && ((step == 12U) || (step == 14U) || (step == 15U)))
    {
      count = Add(events, count, step, DRUMS_SNARE, (step == 12U) ? 80U : ((step == 14U) ? 56U : 68U));
    }
    if ((g.hat & bit) != 0U)
    {
      if (loud && (step == 14U))
      {
        count = Add(events, count, step, DRUMS_HAT_OPEN, 64U);
      }
      else
      {
        const uint8_t level = ((step % 4U) == 0U) ? 64U : 42U;

        count = Add(events, count, step, DRUMS_HAT_CLOSED, soft ? 40U : level);
      }
    }
  }
  return count;
}
