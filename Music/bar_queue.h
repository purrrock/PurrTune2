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
#include "music_bar.h"

#ifdef __cplusplus
extern "C" {
#endif

#define BAR_QUEUE_SLOTS  4U   /* bars (about 10 s of music) the main loop may run ahead */

void BarQueue_Init(void);

/* Producer (main loop): add a bar. Returns 0 if the queue is full or the bar is not valid
 * (1 <= count <= COMPOSER_MAX_EVENTS, harmony_count <= HARMONY_MAX_EVENTS, bass_count <= BASS_MAX_EVENTS,
 * arpeggio_count <= ARPEGGIO_MAX_EVENTS). */
uint8_t BarQueue_Push(const Music_Bar *bar);

/* Producer: free places in the queue */
uint32_t BarQueue_Free(void);

/* Consumer (sequencer): take the oldest bar. Returns 1, or 0 if the queue is empty. */
uint8_t BarQueue_Pop(Music_Bar *bar);

#ifdef __cplusplus
}
#endif

#endif /* BAR_QUEUE_H */
