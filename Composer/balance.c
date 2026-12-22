/**
  ******************************************************************************
  * @file    balance.c
  * @brief   Balance of the parts, see balance.h
  ******************************************************************************
  */
#include "balance.h"

/* 1 if `note`, sounding on the steps [start, end), rubs against the melody for at least `limit` steps */
static uint8_t Clashes(const Music_Bar *bar, uint8_t note, uint32_t start, uint32_t end, uint32_t limit)
{
  uint32_t step = 0U;

  for (uint8_t i = 0U; i < bar->count; i++)
  {
    const Music_Event *e = &bar->events[i];
    const uint32_t from = step;
    const uint32_t to = step + e->steps;
    const uint8_t tones = ((e->flags & MUSIC_ARPEGGIO) != 0U) ? 3U : 1U;
    const uint32_t lo = (from > start) ? from : start;
    const uint32_t hi = (to < end) ? to : end;

    step = to;
    if ((e->note == MUSIC_REST) || (hi < lo + limit))
    {
      continue;
    }
    for (uint8_t t = 0U; t < tones; t++)
    {
      const uint8_t melody = (t == 0U) ? e->note : e->arpeggio[t - 1U];
      const uint8_t interval = (melody > note) ? (uint8_t)(melody - note) : (uint8_t)(note - melody);

      if ((interval == 1U) || (interval == 13U))
      {
        return 1U;
      }
    }
  }
  return 0U;
}

static void ThinHarmony(Music_Bar *bar)
{
  for (uint8_t i = 0U; i < bar->harmony_count; i++)
  {
    Harmony_Event *h = &bar->harmony[i];
    const uint32_t end = (uint32_t)h->at_step + h->steps;
    uint8_t kept = 0U;

    for (uint8_t n = 0U; n < h->note_count; n++)
    {
      const uint8_t last_one = ((kept == 0U) && (n + 1U == h->note_count)) ? 1U : 0U;

      if ((last_one != 0U) || (Clashes(bar, h->notes[n], h->at_step, end, BALANCE_HARMONY_CLASH_STEPS) == 0U))
      {
        h->notes[kept++] = h->notes[n];
      }
    }
    h->note_count = kept;
    while (kept < PART_MAX_NOTES)
    {
      h->notes[kept++] = 0U;
    }
  }
}

static void ThinArpeggio(Music_Bar *bar)
{
  uint8_t kept = 0U;

  for (uint8_t i = 0U; i < bar->arpeggio_count; i++)
  {
    const Arpeggio_Event *a = &bar->arpeggio[i];
    const uint32_t end = (uint32_t)a->at_step + a->steps;

    if (Clashes(bar, a->notes[0], a->at_step, end, BALANCE_ARPEGGIO_CLASH_STEPS) == 0U)
    {
      bar->arpeggio[kept++] = *a;
    }
  }
  bar->arpeggio_count = kept;
}

static void Accent(Part_Event *e, uint8_t maximum)
{
  const uint32_t louder = (uint32_t)e->velocity + BALANCE_ACCENT;

  e->velocity = (louder > maximum) ? maximum : (uint8_t)louder;
}

void Balance_Apply(Music_Bar *bar)
{
  ThinHarmony(bar);
  ThinArpeggio(bar);
  if ((bar->info.kind == COMPOSER_BAR_NORMAL) && (bar->info.bar == 0U))
  {
    if (bar->harmony_count > 0U)
    {
      Accent(&bar->harmony[0], HARMONY_MAX_VELOCITY);
    }
    if (bar->bass_count > 0U)
    {
      Accent(&bar->bass[0], BASS_MAX_VELOCITY);
    }
  }
}
