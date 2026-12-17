/**
 * music_console.h - sink of the sequencer that prints what is played to the UART.
 *
 * Uses Diag_Printf (blocking), so it belongs to the main loop only.
 */
#ifndef MUSIC_CONSOLE_H
#define MUSIC_CONSOLE_H

#include "sequencer.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Prints one line per bar and one line per event (note, rest, pause) */
const Sequencer_Sink *MusicConsole_GetSink(void);

#ifdef __cplusplus
}
#endif

#endif /* MUSIC_CONSOLE_H */
