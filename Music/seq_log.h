/**
  ******************************************************************************
  * @file    seq_log.h
  * @brief   Hands the "what is played" events from PendSV to the main loop
  *
  *          Printing to the UART blocks, so it cannot be done where the notes
  *          are started. This sink (in PendSV) copies the bar and event
  *          descriptions into a ring; the main loop drains it into any other
  *          sink, e.g. the text log. One producer, one consumer, lock free. If
  *          the main loop is too slow, the newest records are dropped and
  *          counted: the music never waits for the log. Pure C.
  ******************************************************************************
  */
#ifndef SEQ_LOG_H
#define SEQ_LOG_H

#include <stdint.h>
#include "sequencer.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SEQ_LOG_SLOTS  16U

void SeqLog_Init(void);

/* Sink for the sequencer (producer side). Only bar_start, event_start, harmony_start, bass_start and
 * arpeggio_start are used. */
const Sequencer_Sink *SeqLog_GetSink(void);

/* Consumer (main loop): replays every record into `out` (bar_start, event_start, harmony_start, bass_start,
 * arpeggio_start), returns how many */
uint32_t SeqLog_Drain(const Sequencer_Sink *out);

/* Records lost because the ring was full */
uint32_t SeqLog_GetDropped(void);

#ifdef __cplusplus
}
#endif

#endif /* SEQ_LOG_H */
