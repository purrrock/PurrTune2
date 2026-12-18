/**
  ******************************************************************************
  * @file    audio.h
  * @brief   Audio engine: two half buffers for the DMA, render in PendSV
  *
  *          The DMA plays a circular buffer of two halves (AUDIO_HALF_FRAMES
  *          frames each, 2.67 ms at 48 kHz). When a half has been played, the
  *          DMA interrupt only marks it free (Audio_OnHalfDone) and pends
  *          PendSV. PendSV has the lowest priority, so every other interrupt
  *          preempts it; there Audio_ProcessPending() renders the free half
  *          through the render callback.
  *
  *          Protection of the main loop: PendSV preempts it, so a render that
  *          takes longer than one block would leave it no CPU time at all. A
  *          render over the budget makes the next blocks silent (the sound
  *          drops out, the main loop gets its time and can recover). A half
  *          that missed its deadline is replaced with silence, not repeated.
  *
  *          No HAL here: the clock and the render are given by the caller, so
  *          the logic is tested on the PC with a fake clock.
  ******************************************************************************
  */
#ifndef AUDIO_H
#define AUDIO_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define AUDIO_SAMPLE_RATE    48000U
#define AUDIO_HALF_FRAMES    128U                          /* one block: 2.67 ms */
#define AUDIO_BUFFER_FRAMES  (2U * AUDIO_HALF_FRAMES)
#define AUDIO_BUFFER_VALUES  (2U * AUDIO_BUFFER_FRAMES)    /* interleaved L, R: what the DMA counts */

/* Render time is also counted per load class: the render tells how many voices sound
 * (Audio_SetLoadClass), so the log shows the cost of 0, 1, 2 ... 8 voices (step B4) */
#define AUDIO_LOAD_CLASSES   9U

/* Renders `frames` frames of interleaved L, R 16-bit samples into `stereo` */
typedef void (*Audio_RenderFn)(int16_t *stereo, uint32_t frames);

typedef struct
{
  uint32_t (*cycles)(void);    /* free-running CPU cycle counter (DWT->CYCCNT) */
  uint32_t cycles_per_frame;   /* CPU clock / AUDIO_SAMPLE_RATE */
  Audio_RenderFn render;       /* NULL: silence */
} Audio_Config;

typedef struct
{
  uint32_t blocks;         /* halves handed to the DMA: rendered + silent */
  uint32_t rendered;       /* halves rendered by the callback */
  uint32_t silent;         /* halves output as silence: stale + shed */
  uint32_t stale;          /* halves that missed their deadline (replaced with silence) */
  uint32_t shed;           /* halves silenced to protect the main loop after an overrun */
  uint32_t late;           /* DMA interrupts that found the previous half still waiting */
  uint32_t last_cycles;    /* last render, CPU cycles */
  uint32_t max_cycles;     /* longest render */
  uint32_t avg_cycles;     /* average render */
  uint32_t over80;         /* renders that used more than 80% of the budget */
  uint32_t over100;        /* renders that used more than the budget: each one costs silent blocks */
  uint32_t budget_cycles;  /* CPU cycles in one block */
  uint32_t class_blocks[AUDIO_LOAD_CLASSES];       /* renders per load class */
  uint32_t class_max_cycles[AUDIO_LOAD_CLASSES];   /* longest render per load class */
  uint32_t class_avg_cycles[AUDIO_LOAD_CLASSES];   /* average render per load class */
} Audio_Stats;

/* Clear the buffer (silence from the first DMA cycle), the scheduler and the statistics */
void Audio_Init(const Audio_Config *config);

/* Called by the render callback: the load class (e.g. the number of sounding voices) of the block that it
 * has just rendered. Values above AUDIO_LOAD_CLASSES - 1 count as the last class. */
void Audio_SetLoadClass(uint32_t load_class);

/* Change the render (the synthesizer, once it exists). Call from the main loop. */
void Audio_SetRender(Audio_RenderFn render);

/* The DMA buffer: AUDIO_BUFFER_VALUES values */
int16_t *Audio_GetBuffer(void);

/* DMA interrupt: half 0 (first) or 1 (second) has just been played. The caller then pends PendSV. */
void Audio_OnHalfDone(unsigned half);

/* PendSV: renders every half that is waiting */
void Audio_ProcessPending(void);

/* Consistent copy of the statistics; safe to call from the main loop while PendSV renders */
void Audio_GetStats(Audio_Stats *out);

#ifdef __cplusplus
}
#endif

#endif /* AUDIO_H */
