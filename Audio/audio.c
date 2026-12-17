/**
  ******************************************************************************
  * @file    audio.c
  * @brief   Audio engine, see audio.h
  ******************************************************************************
  */
#include <stdbool.h>
#include <string.h>
#include "audio.h"
#include "audio_halves.h"

#define HALF_VALUES  (2U * AUDIO_HALF_FRAMES)

static int16_t buffer[AUDIO_BUFFER_VALUES];
static AudioHalves halves;
static Audio_Config config;

/* Statistics are written only in PendSV. The main loop reads them with a
 * sequence counter (odd while PendSV is writing), see Audio_GetStats(). */
static volatile uint32_t sequence;
static volatile Audio_Stats stats;
static volatile uint64_t sum_cycles;
static volatile uint32_t shed_blocks;   /* halves still to be output as silence */

static void UpdateBegin(void)
{
  sequence++;
}

static void UpdateEnd(void)
{
  sequence++;
}

void Audio_Init(const Audio_Config *new_config)
{
  config = *new_config;
  memset(buffer, 0, sizeof buffer);
  AudioHalves_Init(&halves);
  memset((void *)&stats, 0, sizeof stats);
  stats.budget_cycles = config.cycles_per_frame * AUDIO_HALF_FRAMES;
  sum_cycles = 0U;
  shed_blocks = 0U;
  sequence = 0U;
}

void Audio_SetRender(Audio_RenderFn render)
{
  config.render = render;
}

int16_t *Audio_GetBuffer(void)
{
  return buffer;
}

void Audio_OnHalfDone(unsigned half)
{
  (void)AudioHalves_Request(&halves, half);
}

/* Fills one half and measures the time it took */
static void FillHalf(int16_t *dst)
{
  uint32_t t0;
  uint32_t dt;

  if (shed_blocks != 0U)
  {
    shed_blocks--;
    memset(dst, 0, HALF_VALUES * sizeof(int16_t));
    UpdateBegin();
    stats.shed++;
    stats.silent++;
    UpdateEnd();
    return;
  }

  if ((config.render == NULL) || (config.cycles == NULL))
  {
    memset(dst, 0, HALF_VALUES * sizeof(int16_t));
    UpdateBegin();
    stats.silent++;
    UpdateEnd();
    return;
  }

  t0 = config.cycles();
  config.render(dst, AUDIO_HALF_FRAMES);
  dt = config.cycles() - t0;

  UpdateBegin();
  stats.rendered++;
  stats.last_cycles = dt;
  if (dt > stats.max_cycles)
  {
    stats.max_cycles = dt;
  }
  sum_cycles += dt;
  if (dt > (stats.budget_cycles - stats.budget_cycles / 5U))
  {
    stats.over80++;
  }
  if (dt > stats.budget_cycles)
  {
    stats.over100++;
    /* 1 block for 100..199% of the budget, 2 for 200..299%, ... */
    shed_blocks = dt / stats.budget_cycles;
  }
  UpdateEnd();
}

void Audio_ProcessPending(void)
{
  unsigned half;
  bool stale;

  while (AudioHalves_Next(&halves, &half, &stale))
  {
    int16_t *dst = &buffer[half * HALF_VALUES];

    if (stale)
    {
      /* Both halves were waiting: the older one missed its deadline and the DMA
       * is playing it right now. Silence is better than a repeat of old sound. */
      memset(dst, 0, HALF_VALUES * sizeof(int16_t));
      UpdateBegin();
      stats.stale++;
      stats.silent++;
      UpdateEnd();
    }
    else
    {
      FillHalf(dst);
    }
    UpdateBegin();
    stats.blocks++;
    UpdateEnd();
    AudioHalves_Done(&halves, half);
  }
}

void Audio_GetStats(Audio_Stats *out)
{
  uint32_t before;
  uint32_t rendered;
  uint64_t sum;

  /* PendSV preempts the main loop and never the other way round, so the retry ends */
  do
  {
    before = sequence;
    memcpy(out, (const void *)&stats, sizeof *out);
    sum = sum_cycles;
    rendered = out->rendered;
  } while (((before & 1U) != 0U) || (before != sequence));

  out->late = AudioHalves_LateCount(&halves);
  out->avg_cycles = (rendered != 0U) ? (uint32_t)(sum / rendered) : 0U;
}
