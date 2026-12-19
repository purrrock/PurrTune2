/**
  ******************************************************************************
  * @file    bar_queue.h
  * @brief   Bars composed in advance: main loop -> sequencer (PendSV)
  *
  *          The composer thinks for a while, the sequencer must never wait. The
  *          main loop composes bars ahead and puts them here; the sequencer, in
  *          PendSV, takes them. One producer and one consumer, lock free: the
  *          producer only moves the write index, the consumer only the read
  *          index. Pure C, one queue.
  ******************************************************************************
  */
#ifndef BAR_QUEUE_H
#define BAR_QUEUE_H

#include <stdint.h>
#include "composer.h"
#include "music_event.h"

#ifdef __cplusplus
extern "C" {
#endif

#define BAR_QUEUE_SLOTS  4U   /* bars (about 10 s of music) the main loop may run ahead */

void BarQueue_Init(void);

/* Producer (main loop): add a bar. Returns 0 if the queue is full. 1 <= count <= COMPOSER_MAX_EVENTS. */
uint8_t BarQueue_Push(const Music_Event *events, uint8_t count, const Composer_BarInfo *info);

/* Producer: free places in the queue */
uint32_t BarQueue_Free(void);

/* Consumer (sequencer): take the oldest bar. Returns its event count, 0 if the queue is empty. */
uint8_t BarQueue_Pop(Music_Event *events, Composer_BarInfo *info);

#ifdef __cplusplus
}
#endif

#endif /* BAR_QUEUE_H */
