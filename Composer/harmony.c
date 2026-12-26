/**
  ******************************************************************************
  * @file    harmony.c
  * @brief   The harmony part, see harmony.h
  ******************************************************************************
  */
#include <stddef.h>
#include "harmony.h"

#define CHORD_COUNT  4U
#define CENTER_NOTE  50U   /* the voicing is centred here when there is no previous chord */

/* Pitch classes (MIDI note modulo 12) of the chords of the composer: Am, F, Dm, E */
static const uint8_t chord_pitch_class[CHORD_COUNT][HARMONY_MAX_NOTES] =
{
  { 9U, 0U, 4U },    /* Am: A C E  */
  { 5U, 9U, 0U },    /* F:  F A C  */
  { 2U, 5U, 9U },    /* Dm: D F A  */
  { 4U, 8U, 11U },   /* E:  E G# B */
};

/* Velocity of the chords by the part of the composition: A, A softer, B louder, A */
static const uint8_t part_velocity[4] = { 68U, 58U, 78U, 68U };

#define ENDING_1_VELOCITY  68U
#define ENDING_2_VELOCITY  HARMONY_MAX_VELOCITY   /* the last chord is forte, like the melody */
#define SECOND_HIT_DROP    8U

static uint8_t previous[HARMONY_MAX_NOTES];
static uint8_t previous_valid;

void Harmony_Init(void)
{
  previous_valid = 0U;
}

static uint32_t Hash(const Composer_BarInfo *info)
{
  uint32_t h = info->composition * 2654435761U;

  h ^= (uint32_t)info->part * 40503U + (uint32_t)info->bar * 9973U;
  h ^= h >> 15;
  h *= 2246822519U;
  h ^= h >> 13;
  return h >> 8;
}

static uint32_t Distance(uint8_t a, uint8_t b)
{
  return (a > b) ? (uint32_t)(a - b) : (uint32_t)(b - a);
}

/* The voicing of the chord: one note for every pitch class, inside the range, ascending. Of all of them the one
 * nearest to the previous chord (or to the centre of the range) is taken. */
static void Voice(uint8_t chord, uint8_t key, uint8_t *out)
{
  uint8_t candidates[HARMONY_MAX_NOTES][4];
  uint8_t counts[HARMONY_MAX_NOTES] = { 0U, 0U, 0U };
  uint32_t best_cost = 0xFFFFFFFFU;

  out[0] = 0U;
  out[1] = 0U;
  out[2] = 0U;

  for (uint8_t v = 0U; v < HARMONY_MAX_NOTES; v++)
  {
    for (uint8_t note = HARMONY_NOTE_LOW; note <= HARMONY_NOTE_HIGH; note++)
    {
      if ((note % 12U) == (Key_Note(chord_pitch_class[chord][v], key) % 12U))
      {
        if (counts[v] < 4U)
        {
          candidates[v][counts[v]++] = note;
        }
      }
    }
  }

  for (uint8_t a = 0U; a < counts[0]; a++)
  {
    for (uint8_t b = 0U; b < counts[1]; b++)
    {
      for (uint8_t c = 0U; c < counts[2]; c++)
      {
        uint8_t trio[HARMONY_MAX_NOTES] = { candidates[0][a], candidates[1][b], candidates[2][c] };
        uint32_t cost = 0U;

        /* ascending order */
        for (uint8_t i = 0U; i < HARMONY_MAX_NOTES; i++)
        {
          for (uint8_t j = (uint8_t)(i + 1U); j < HARMONY_MAX_NOTES; j++)
          {
            if (trio[j] < trio[i])
            {
              uint8_t t = trio[i];

              trio[i] = trio[j];
              trio[j] = t;
            }
          }
        }
        if (previous_valid != 0U)
        {
          for (uint8_t i = 0U; i < HARMONY_MAX_NOTES; i++)
          {
            cost += Distance(trio[i], previous[i]);
          }
        }
        else
        {
          cost = Distance((uint8_t)((trio[0] + trio[1] + trio[2]) / 3U), CENTER_NOTE);
        }
        if (cost < best_cost)
        {
          best_cost = cost;
          for (uint8_t i = 0U; i < HARMONY_MAX_NOTES; i++)
          {
            out[i] = trio[i];
          }
        }
      }
    }
  }
}

static void Fill(Harmony_Event *e, uint8_t at_step, uint8_t steps, uint8_t velocity, const uint8_t *notes)
{
  e->at_step = at_step;
  e->steps = steps;
  e->velocity = velocity;
  e->note_count = HARMONY_MAX_NOTES;
  for (uint8_t i = 0U; i < HARMONY_MAX_NOTES; i++)
  {
    e->notes[i] = notes[i];
  }
}

uint8_t Harmony_PlanBar(const Composer_BarInfo *info, Harmony_Event *events)
{
  uint8_t chord = info->chord;
  uint8_t velocity;
  uint8_t half = 0U;
  uint8_t notes[HARMONY_MAX_NOTES] = { 0U, 0U, 0U };

  switch (info->kind)
  {
    case COMPOSER_BAR_NORMAL:
      if (chord >= CHORD_COUNT)
      {
        previous_valid = 0U;
        return 0U;
      }
      velocity = (info->part < 4U) ? part_velocity[info->part] : part_velocity[0];
      /* Part B moves; the last bar of the composition rests on one chord; elsewhere a quarter of the bars move */
      if (info->part == 2U)
      {
        half = 1U;
      }
      else if (!((info->part == 3U) && (info->bar == 3U)))
      {
        half = ((Hash(info) % 4U) == 0U) ? 1U : 0U;
      }
      break;
    case COMPOSER_BAR_ENDING_1:
    case COMPOSER_BAR_BRIDGE:
      chord = 3U;   /* the composer has no chord here, the melody plays the dominant: E */
      velocity = ENDING_1_VELOCITY;
      break;
    case COMPOSER_BAR_ENDING_2:
      chord = 0U;   /* Am */
      velocity = ENDING_2_VELOCITY;
      break;
    default:
      previous_valid = 0U;   /* a pause: the next composition starts afresh */
      return 0U;
  }

  Voice(chord, info->key, notes);
  for (uint8_t i = 0U; i < HARMONY_MAX_NOTES; i++)
  {
    previous[i] = notes[i];
  }
  previous_valid = 1U;

  if (half != 0U)
  {
    Fill(&events[0], 0U, 8U, velocity, notes);
    Fill(&events[1], 8U, 8U, (velocity > SECOND_HIT_DROP + 20U) ? (uint8_t)(velocity - SECOND_HIT_DROP) : velocity, notes);
    return 2U;
  }
  Fill(&events[0], 0U, 16U, velocity, notes);
  return 1U;
}
