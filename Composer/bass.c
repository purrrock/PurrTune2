/**
  ******************************************************************************
  * @file    bass.c
  * @brief   The bass part, see bass.h
  ******************************************************************************
  */
#include "bass.h"

#define CHORD_COUNT  4U

/* Root and fifth (pitch class, MIDI note modulo 12) of the chords of the composer: Am, F, Dm, E */
static const uint8_t root_pitch_class[CHORD_COUNT] = { 9U, 5U, 2U, 4U };
static const uint8_t fifth_pitch_class[CHORD_COUNT] = { 4U, 0U, 9U, 11U };

/* Velocity by the part of the composition: A, A softer, B louder, A */
static const uint8_t part_velocity[4] = { 80U, 70U, 90U, 80U };

#define ENDING_1_VELOCITY  80U
#define ENDING_2_VELOCITY  BASS_MAX_VELOCITY   /* the last note is forte, like the melody and the chord */
#define SECOND_HIT_DROP    4U

static uint8_t previous_note;
static uint8_t previous_valid;

void Bass_Init(void)
{
  previous_valid = 0U;
}

static uint32_t Distance(uint8_t a, uint8_t b)
{
  return (a > b) ? (uint32_t)(a - b) : (uint32_t)(b - a);
}

/* The note of the pitch class inside the range; with several, the one nearest to the previous bass note */
static uint8_t Place(uint8_t pitch_class)
{
  uint8_t best = BASS_NOTE_LOW;
  uint32_t best_cost = 0xFFFFFFFFU;

  for (uint8_t note = BASS_NOTE_LOW; note <= BASS_NOTE_HIGH; note++)
  {
    if ((note % 12U) == pitch_class)
    {
      uint32_t cost = (previous_valid != 0U) ? Distance(note, previous_note) : 0U;

      if (cost < best_cost)
      {
        best_cost = cost;
        best = note;
      }
    }
  }
  return best;
}

static uint32_t Hash(const Composer_BarInfo *info)
{
  uint32_t h = info->composition * 2246822519U;

  h ^= (uint32_t)info->part * 3266489917U + (uint32_t)info->bar * 668265263U;
  h ^= h >> 16;
  h *= 2654435761U;
  h ^= h >> 15;
  return h >> 8;
}

static void Fill(Bass_Event *e, uint8_t at_step, uint8_t steps, uint8_t velocity, uint8_t note)
{
  e->at_step = at_step;
  e->steps = steps;
  e->velocity = velocity;
  e->note_count = 1U;
  e->notes[0] = note;
  e->notes[1] = 0U;
  e->notes[2] = 0U;
}

typedef enum { PATTERN_WHOLE, PATTERN_HALVES, PATTERN_ROOT_FIFTH, PATTERN_BREATH } Pattern;

uint8_t Bass_PlanBar(const Composer_BarInfo *info, Bass_Event *events)
{
  uint8_t chord = info->chord;
  uint8_t velocity;
  Pattern pattern = PATTERN_WHOLE;
  uint8_t root;
  uint8_t fifth;
  uint8_t second_velocity;

  switch (info->kind)
  {
    case COMPOSER_BAR_NORMAL:
      if (chord >= CHORD_COUNT)
      {
        previous_valid = 0U;
        return 0U;
      }
      velocity = (info->part < 4U) ? part_velocity[info->part] : part_velocity[0];
      if (info->part == 2U)
      {
        /* Part B moves: the bass walks root-fifth or strikes twice */
        pattern = ((Hash(info) % 2U) == 0U) ? PATTERN_ROOT_FIFTH : PATTERN_HALVES;
      }
      else if (!((info->part == 3U) && (info->bar == 3U)))
      {
        switch (Hash(info) % 8U)
        {
          case 0U:
          case 1U:
            pattern = PATTERN_HALVES;
            break;
          case 2U:
            pattern = PATTERN_ROOT_FIFTH;
            break;
          case 3U:
            pattern = PATTERN_BREATH;
            break;
          default:
            pattern = PATTERN_WHOLE;
            break;
        }
      }
      break;
    case COMPOSER_BAR_ENDING_1:
    case COMPOSER_BAR_BRIDGE:
      chord = 3U;   /* the dominant, like the harmony */
      velocity = ENDING_1_VELOCITY;
      break;
    case COMPOSER_BAR_ENDING_2:
      chord = 0U;   /* Am */
      velocity = ENDING_2_VELOCITY;
      break;
    default:
      previous_valid = 0U;
      return 0U;
  }

  root = Place((uint8_t)(Key_Note(root_pitch_class[chord], info->key) % 12U));
  fifth = Place((uint8_t)(Key_Note(fifth_pitch_class[chord], info->key) % 12U));
  previous_note = root;
  previous_valid = 1U;
  second_velocity = (velocity > SECOND_HIT_DROP + 20U) ? (uint8_t)(velocity - SECOND_HIT_DROP) : velocity;

  switch (pattern)
  {
    case PATTERN_HALVES:
      Fill(&events[0], 0U, 8U, velocity, root);
      Fill(&events[1], 8U, 8U, second_velocity, root);
      return 2U;
    case PATTERN_ROOT_FIFTH:
      Fill(&events[0], 0U, 8U, velocity, root);
      Fill(&events[1], 8U, 8U, second_velocity, fifth);
      return 2U;
    case PATTERN_BREATH:
      Fill(&events[0], 0U, 12U, velocity, root);
      return 1U;
    default:
      Fill(&events[0], 0U, 16U, velocity, root);
      return 1U;
  }
}
