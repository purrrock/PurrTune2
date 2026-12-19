/**
  ******************************************************************************
  * @file    bar_queue.c
  * @brief   Bars composed in advance, see bar_queue.h
  ******************************************************************************
  */
#include <stdatomic.h>
#include <string.h>
#include "bar_queue.h"

typedef struct
{
  Music_Event events[COMPOSER_MAX_EVENTS];
  Composer_BarInfo info;
  uint8_t count;
} Slot;

static Slot slots[BAR_QUEUE_SLOTS];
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

uint8_t BarQueue_Push(const Music_Event *events, uint8_t count, const Composer_BarInfo *info)
{
  unsigned h = atomic_load_explicit(&head, memory_order_relaxed);
  unsigned t = atomic_load_explicit(&tail, memory_order_acquire);
  Slot *slot;

  if (((h - t) >= BAR_QUEUE_SLOTS) || (count == 0U) || (count > COMPOSER_MAX_EVENTS))
  {
    return 0U;
  }
  slot = &slots[h % BAR_QUEUE_SLOTS];
  memcpy(slot->events, events, (size_t)count * sizeof(Music_Event));
  slot->count = count;
  slot->info = *info;
  atomic_store_explicit(&head, h + 1U, memory_order_release);  /* publishes the slot */
  return 1U;
}

uint8_t BarQueue_Pop(Music_Event *events, Composer_BarInfo *info)
{
  unsigned t = atomic_load_explicit(&tail, memory_order_relaxed);
  unsigned h = atomic_load_explicit(&head, memory_order_acquire);
  const Slot *slot;
  uint8_t count;

  if (h == t)
  {
    return 0U;
  }
  slot = &slots[t % BAR_QUEUE_SLOTS];
  count = slot->count;
  memcpy(events, slot->events, (size_t)count * sizeof(Music_Event));
  *info = slot->info;
  atomic_store_explicit(&tail, t + 1U, memory_order_release);  /* gives the slot back */
  return count;
}
