/**
  ******************************************************************************
  * @file    motif.c
  * @brief   Motif memory: recording and contour (step E1)
  ******************************************************************************
  */
#include "motif.h"
#include "music_event.h"

void Motif_Clear(Motif_Half *half)
{
  half->count = 0U;
}

void Motif_Add(Motif_Half *half, int8_t degree, uint8_t steps, uint8_t flags)
{
  if (half->count >= MOTIF_HALF_NOTES)
  {
    return;
  }
  half->degree[half->count] = degree;
  half->steps[half->count] = steps;
  half->flags[half->count] = flags;
  half->count++;
}

/* A degree brought into the range by octaves */
static int8_t Fold(int32_t degree)
{
  while (degree < 0)
  {
    degree += 7;
  }
  while (degree > MOTIF_TOP)
  {
    degree -= 7;
  }
  return (int8_t)degree;
}

void Motif_Transpose(const Motif_Half *src, Motif_Half *dst, int8_t shift)
{
  int32_t low = MOTIF_TOP;
  int32_t high = 0;

  *dst = *src;
  for (uint8_t i = 0U; i < src->count; i++)
  {
    if (src->degree[i] == MOTIF_REST)
    {
      continue;
    }
    low = (src->degree[i] < low) ? src->degree[i] : low;
    high = (src->degree[i] > high) ? src->degree[i] : high;
  }

  /* The whole figure moves by an octave, so that its contour is kept */
  int32_t move = shift;
  if (high + move > MOTIF_TOP)
  {
    move -= 7;
  }
  else if (low + move < 0)
  {
    move += 7;
  }

  for (uint8_t i = 0U; i < src->count; i++)
  {
    if (src->degree[i] != MOTIF_REST)
    {
      dst->degree[i] = Fold(src->degree[i] + move);
    }
  }
}

void Motif_Invert(const Motif_Half *src, Motif_Half *dst)
{
  int32_t axis = MOTIF_REST;

  *dst = *src;
  for (uint8_t i = 0U; i < src->count; i++)
  {
    if (src->degree[i] == MOTIF_REST)
    {
      continue;
    }
    if (axis == MOTIF_REST)
    {
      axis = src->degree[i];
    }
    dst->degree[i] = Fold(2 * axis - src->degree[i]);
  }
}

/* The next sounding note after position "from", or MOTIF_REST */
static int8_t NextDegree(const Motif_Half *half, uint8_t from)
{
  for (uint8_t i = (uint8_t)(from + 1U); i < half->count; i++)
  {
    if (half->degree[i] != MOTIF_REST)
    {
      return half->degree[i];
    }
  }
  return MOTIF_REST;
}

uint8_t Motif_Split(const Motif_Half *src, Motif_Half *dst)
{
  uint8_t best = MOTIF_HALF_NOTES;
  uint8_t longest = 3U;

  *dst = *src;
  if (src->count >= MOTIF_HALF_NOTES)
  {
    return 0U;
  }
  for (uint8_t i = 0U; i < src->count; i++)
  {
    if ((src->degree[i] != MOTIF_REST) && (src->steps[i] > longest) &&
        ((src->steps[i] % 2U) == 0U))
    {
      best = i;
      longest = src->steps[i];
    }
  }
  if (best == MOTIF_HALF_NOTES)
  {
    return 0U;
  }

  for (uint8_t i = src->count; i > (uint8_t)(best + 1U); i--)
  {
    dst->degree[i] = src->degree[i - 1U];
    dst->steps[i] = src->steps[i - 1U];
    dst->flags[i] = src->flags[i - 1U];
  }
  dst->count++;

  int8_t degree = src->degree[best];
  int8_t next = NextDegree(src, best);
  int8_t added;

  if ((next != MOTIF_REST) && (next < degree))
  {
    added = (int8_t)(degree - 1);  /* passing note on the way down */
  }
  else
  {
    added = (degree < MOTIF_TOP) ? (int8_t)(degree + 1) : (int8_t)(degree - 1);
  }

  uint8_t half_length = (uint8_t)(src->steps[best] / 2U);
  uint8_t flags = (uint8_t)(src->flags[best] & (uint8_t)~(MUSIC_ARPEGGIO | MUSIC_ACCENT));

  dst->steps[best] = half_length;
  dst->flags[best] = (uint8_t)(src->flags[best] & (uint8_t)~MUSIC_ARPEGGIO);
  dst->degree[best + 1U] = added;
  dst->steps[best + 1U] = half_length;
  dst->flags[best + 1U] = flags;
  return 1U;
}

uint8_t Motif_Merge(const Motif_Half *src, Motif_Half *dst)
{
  uint32_t position = 0U;

  *dst = *src;
  for (uint8_t i = 0U; (uint32_t)i + 1U < src->count; i++)
  {
    uint32_t sum = (uint32_t)src->steps[i] + src->steps[i + 1U];

    /* Equal notes on a boundary of their joint length */
    if ((src->degree[i] != MOTIF_REST) && (src->degree[i + 1U] != MOTIF_REST) &&
        (src->steps[i] == src->steps[i + 1U]) && ((position % sum) == 0U))
    {
      dst->steps[i] = (uint8_t)sum;
      dst->flags[i] = (uint8_t)(src->flags[i] & (uint8_t)~MUSIC_STACCATO);
      for (uint8_t k = (uint8_t)(i + 1U); (uint32_t)k + 1U < src->count; k++)
      {
        dst->degree[k] = src->degree[k + 1U];
        dst->steps[k] = src->steps[k + 1U];
        dst->flags[k] = src->flags[k + 1U];
      }
      dst->count--;
      return 1U;
    }
    position += src->steps[i];
  }
  return 0U;
}

uint8_t Motif_Contour(const Motif_Bar *bar, int8_t *intervals, uint8_t max)
{
  uint8_t count = 0U;
  int8_t previous = MOTIF_REST;

  for (uint8_t h = 0U; h < 2U; h++)
  {
    const Motif_Half *half = &bar->half[h];

    for (uint8_t i = 0U; i < half->count; i++)
    {
      int8_t degree = half->degree[i];

      if (degree == MOTIF_REST)
      {
        continue;
      }
      if ((previous != MOTIF_REST) && (count < max))
      {
        intervals[count++] = (int8_t)(degree - previous);
      }
      previous = degree;
    }
  }
  return count;
}
