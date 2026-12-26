/**
  ******************************************************************************
  * @file    arpeggio.c
  * @brief   The arpeggio part, see arpeggio.h
  ******************************************************************************
  */
#include "arpeggio.h"

#define CHORD_COUNT  4U
#define TONES        3U

/* Am: C6 E6 A6, F: C6 F6 A6, Dm: D6 F6 A6, E: B5 E6 G#6 */
static const uint8_t chord_tones[CHORD_COUNT][TONES] =
{
  { 84U, 88U, 93U },
  { 84U, 89U, 93U },
  { 86U, 89U, 93U },
  { 83U, 88U, 92U }
};

/* By the part of the composition: A (silent), A softer, B louder, A */
static const uint8_t part_velocity[4] = { 0U, 52U, 62U, 56U };
static const uint8_t part_notes_sparse[4] = { 0U, 2U, 4U, 2U };

#define ENDING_1_VELOCITY  52U
#define OFFBEAT_DROP       4U

typedef enum { SHAPE_UP = 0, SHAPE_DOWN, SHAPE_UP_DOWN, SHAPE_COUNT } Shape;

static uint32_t Hash(const Composer_BarInfo *info)
{
  uint32_t h = info->composition * 3266489917U;

  h ^= (uint32_t)info->part * 668265263U + (uint32_t)info->bar * 2246822519U;
  h ^= h >> 16;
  h *= 2654435761U;
  h ^= h >> 15;
  return h >> 8;
}

static uint8_t ToneIndex(Shape shape, uint8_t position)
{
  static const uint8_t up_down[4] = { 0U, 1U, 2U, 1U };

  switch (shape)
  {
    case SHAPE_DOWN:
      return (uint8_t)(TONES - 1U - (position % TONES));
    case SHAPE_UP_DOWN:
      return up_down[position % 4U];
    default:
      return (uint8_t)(position % TONES);
  }
}

static void Fill(Arpeggio_Event *e, uint8_t at_step, uint8_t steps, uint8_t velocity, uint8_t note)
{
  e->at_step = at_step;
  e->steps = steps;
  e->velocity = velocity;
  e->note_count = 1U;
  e->notes[0] = note;
  e->notes[1] = 0U;
  e->notes[2] = 0U;
}

/* `count` notes (2, 4 or 8) spread evenly; two notes sit on the beats 2 and 4, under the melody's strong beats */
static uint8_t Figure(Arpeggio_Event *events, const uint8_t *tones, Shape shape, uint8_t count, uint8_t velocity)
{
  uint8_t spacing = (uint8_t)(16U / count);
  uint8_t first = (count == 2U) ? 4U : 0U;
  uint8_t length = (count == 2U) ? 4U : spacing;

  for (uint8_t i = 0U; i < count; i++)
  {
    uint8_t level = ((i % 2U) == 0U) ? velocity : (uint8_t)(velocity - OFFBEAT_DROP);

    Fill(&events[i], (uint8_t)(first + i * spacing), length, level, tones[ToneIndex(shape, i)]);
  }
  return count;
}

/* The tones of a chord in a key: folded into the range of the part, ascending */
static void KeyTones(uint8_t chord, uint8_t key, uint8_t *tones)
{
  for (uint8_t i = 0U; i < TONES; i++)
  {
    uint8_t note = Key_Note(chord_tones[chord][i], key);

    while (note > ARPEGGIO_NOTE_HIGH)
    {
      note = (uint8_t)(note - 12U);
    }

    uint8_t j = i;
    for (; (j > 0U) && (tones[j - 1U] > note); j--)
    {
      tones[j] = tones[j - 1U];
    }
    tones[j] = note;
  }
}

uint8_t Arpeggio_PlanBar(const Composer_BarInfo *info, uint8_t density, Arpeggio_Event *events)
{
  uint8_t count;
  uint8_t tones[TONES];

  if (density == ARPEGGIO_DENSITY_OFF)
  {
    return 0U;
  }

  switch (info->kind)
  {
    case COMPOSER_BAR_NORMAL:
      if ((info->chord >= CHORD_COUNT) || (info->part >= 4U) || (part_notes_sparse[info->part] == 0U))
      {
        return 0U;
      }
      count = part_notes_sparse[info->part];
      if (density >= ARPEGGIO_DENSITY_NORMAL)
      {
        count = (uint8_t)(count * 2U);
      }
      KeyTones(info->chord, info->key, tones);
      return Figure(events, tones, (Shape)(Hash(info) % (uint32_t)SHAPE_COUNT), count,
                    part_velocity[info->part]);
    case COMPOSER_BAR_ENDING_1:
    case COMPOSER_BAR_BRIDGE:
      KeyTones(3U, info->key, tones);
      return Figure(events, tones, SHAPE_DOWN, 2U, ENDING_1_VELOCITY);   /* E, like the harmony */
      /* The last bar (ENDING_2) is silent: the melody itself rolls the final chord there */
    default:
      return 0U;
  }
}

uint8_t Arpeggio_AvoidMelody(Arpeggio_Event *events, uint8_t count, const Music_Event *melody, uint8_t melody_count)
{
  uint8_t kept = 0U;

  for (uint8_t i = 0U; i < count; i++)
  {
    uint8_t start = 0U;   /* of the melody event, in steps */
    uint8_t clash = 0U;

    for (uint8_t k = 0U; k < melody_count; k++)
    {
      uint8_t end = (uint8_t)(start + melody[k].steps);

      if (((melody[k].flags & MUSIC_ARPEGGIO) != 0U) && (events[i].at_step < end) &&
          ((events[i].at_step + events[i].steps) > start))
      {
        clash = 1U;
      }
      start = end;
    }
    if (clash == 0U)
    {
      events[kept++] = events[i];
    }
  }
  return kept;
}
