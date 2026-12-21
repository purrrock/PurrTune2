/**
  ******************************************************************************
  * @file    bar_queue.c
  * @brief   Bars composed in advance, see bar_queue.h
  ******************************************************************************
  */
#include <stdatomic.h>
#include "bar_queue.h"

static Music_Bar slots[BAR_QUEUE_SLOTS];
static atomic_uint head;   /* written only by the producer: bars pushed since the start */
static atomic_uint tail;   /* written only by the consumer: bars popped since the start */

void BarQueue_Init(void)
{
  atomic_store(&head, 0U);
  atomic_store(&tail, 0U);
}

uint32_t BarQueue_Free(void)
{
  unsigned h = atomic_load_explicit(&head, memory_order_relaxed);
  unsigned t = atomic_load_explicit(&tail, memory_order_acquire);

  return BAR_QUEUE_SLOTS - (h - t);
}

uint8_t BarQueue_Push(const Music_Bar *bar)
{
  unsigned h = atomic_load_explicit(&head, memory_order_relaxed);
  unsigned t = atomic_load_explicit(&tail, memory_order_acquire);

  if (((h - t) >= BAR_QUEUE_SLOTS) || (bar->count == 0U) || (bar->count > COMPOSER_MAX_EVENTS) ||
      (bar->harmony_count > HARMONY_MAX_EVENTS) || (bar->bass_count > BASS_MAX_EVENTS) ||
      (bar->arpeggio_count > ARPEGGIO_MAX_EVENTS))
  {
    return 0U;
  }
  slots[h % BAR_QUEUE_SLOTS] = *bar;
  atomic_store_explicit(&head, h + 1U, memory_order_release);  /* publishes the slot */
  return 1U;
}

uint8_t BarQueue_Pop(Music_Bar *bar)
{
  unsigned t = atomic_load_explicit(&tail, memory_order_relaxed);
  unsigned h = atomic_load_explicit(&head, memory_order_acquire);

  if (h == t)
  {
    return 0U;
  }
  *bar = slots[t % BAR_QUEUE_SLOTS];
  atomic_store_explicit(&tail, t + 1U, memory_order_release);  /* gives the slot back */
  return 1U;
}
