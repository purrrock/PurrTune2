/**
  ******************************************************************************
  * @file    seq_log.c
  * @brief   Hands the "what is played" events from PendSV to the main loop
  ******************************************************************************
  */
#include <stdatomic.h>
#include <stddef.h>
#include "seq_log.h"

typedef enum { RECORD_BAR = 0, RECORD_EVENT, RECORD_HARMONY, RECORD_BASS, RECORD_ARPEGGIO } RecordKind;

typedef struct
{
  uint8_t kind;
  uint32_t bar;
  Composer_BarInfo bar_info;
  Sequencer_HarmonyInfo harmony_info;
  Sequencer_EventInfo event_info;
  Music_Event event;           /* the event_info.event of the producer points into a buffer that changes */
} Record;

static Record ring[SEQ_LOG_SLOTS];
static atomic_uint head;
static atomic_uint tail;
static atomic_uint dropped;

static Record *Reserve(unsigned *h_out)
{
  unsigned h = atomic_load_explicit(&head, memory_order_relaxed);
  unsigned t = atomic_load_explicit(&tail, memory_order_acquire);

  if ((h - t) >= SEQ_LOG_SLOTS)
  {
    atomic_fetch_add(&dropped, 1U);
    return NULL;
  }
  *h_out = h;
  return &ring[h % SEQ_LOG_SLOTS];
}

static void OnBar(void *ctx, uint32_t bar, const Composer_BarInfo *info)
{
  unsigned h;
  Record *r = Reserve(&h);

  (void)ctx;
  if (r == NULL)
  {
    return;
  }
  r->kind = RECORD_BAR;
  r->bar = bar;
  r->bar_info = *info;
  atomic_store_explicit(&head, h + 1U, memory_order_release);
}

static void OnEvent(void *ctx, const Sequencer_EventInfo *info)
{
  unsigned h;
  Record *r = Reserve(&h);

  (void)ctx;
  if (r == NULL)
  {
    return;
  }
  r->kind = RECORD_EVENT;
  r->event_info = *info;
  r->event = *info->event;
  atomic_store_explicit(&head, h + 1U, memory_order_release);
}

static void OnHarmony(void *ctx, const Sequencer_HarmonyInfo *info)
{
  unsigned h;
  Record *r = Reserve(&h);

  (void)ctx;
  if (r == NULL)
  {
    return;
  }
  r->kind = RECORD_HARMONY;
  r->harmony_info = *info;
  atomic_store_explicit(&head, h + 1U, memory_order_release);
}

static void OnBass(void *ctx, const Sequencer_BassInfo *info)
{
  unsigned h;
  Record *r = Reserve(&h);

  (void)ctx;
  if (r == NULL)
  {
    return;
  }
  r->kind = RECORD_BASS;
  r->harmony_info = *info;
  atomic_store_explicit(&head, h + 1U, memory_order_release);
}

static void OnArpeggio(void *ctx, const Sequencer_ArpeggioInfo *info)
{
  unsigned h;
  Record *r = Reserve(&h);

  (void)ctx;
  if (r == NULL)
  {
    return;
  }
  r->kind = RECORD_ARPEGGIO;
  r->harmony_info = *info;
  atomic_store_explicit(&head, h + 1U, memory_order_release);
}

static const Sequencer_Sink producer_sink = { OnBar, OnEvent, NULL, NULL, NULL, OnHarmony, NULL, NULL, OnBass, OnArpeggio, NULL, NULL, NULL };

void SeqLog_Init(void)
{
  atomic_store(&head, 0U);
  atomic_store(&tail, 0U);
  atomic_store(&dropped, 0U);
}

const Sequencer_Sink *SeqLog_GetSink(void)
{
  return &producer_sink;
}

uint32_t SeqLog_Drain(const Sequencer_Sink *out)
{
  uint32_t count = 0U;

  for (;;)
  {
    unsigned t = atomic_load_explicit(&tail, memory_order_relaxed);
    unsigned h = atomic_load_explicit(&head, memory_order_acquire);
    Record copy;

    if (h == t)
    {
      break;
    }
    copy = ring[t % SEQ_LOG_SLOTS];
    atomic_store_explicit(&tail, t + 1U, memory_order_release);  /* the slot is free: print from the copy */
    count++;
    if (copy.kind == RECORD_BAR)
    {
      if (out->bar_start != NULL)
      {
        out->bar_start(out->ctx, copy.bar, &copy.bar_info);
      }
    }
    else if (copy.kind == RECORD_BASS)
    {
      if (out->bass_start != NULL)
      {
        out->bass_start(out->ctx, &copy.harmony_info);
      }
    }
    else if (copy.kind == RECORD_ARPEGGIO)
    {
      if (out->arpeggio_start != NULL)
      {
        out->arpeggio_start(out->ctx, &copy.harmony_info);
      }
    }
    else if (copy.kind == RECORD_HARMONY)
    {
      if (out->harmony_start != NULL)
      {
        out->harmony_start(out->ctx, &copy.harmony_info);
      }
    }
    else if (out->event_start != NULL)
    {
      copy.event_info.event = &copy.event;
      out->event_start(out->ctx, &copy.event_info);
    }
  }
  return count;
}

uint32_t SeqLog_GetDropped(void)
{
  return atomic_load(&dropped);
}
