/**
  ******************************************************************************
  * @file    motif.c
  * @brief   Motif memory: recording and contour (step E1)
  ******************************************************************************
  */
#include "motif.h"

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
