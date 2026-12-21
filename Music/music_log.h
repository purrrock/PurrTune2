/**
  ******************************************************************************
  * @file    music_log.h
  * @brief   Text description of what the sequencer plays
  *
  *          Only formats lines into a buffer, no output of its own: the
  *          firmware sends them to the UART, the PC program prints them.
  ******************************************************************************
  */
#ifndef MUSIC_LOG_H
#define MUSIC_LOG_H

#include <stddef.h>
#include <stdint.h>
#include "sequencer.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Longest line the formatters produce, with the terminating zero */
#define MUSIC_LOG_LINE_MAX  112U

/* "A4", "C#5", ... ; the buffer must hold 5 bytes. Returns the buffer. */
char *MusicLog_NoteName(uint8_t note, char *buffer);

/* "--- bar 5 | composition 2 | part 2/4 A | bar 1/4 | chord Am | tempo 92%" (no line end) */
size_t MusicLog_FormatBar(char *buffer, size_t size, uint32_t bar, const Composer_BarInfo *info);

/* "[ 12.450] step  4 | A4 (69)  4 st v100 | ACC STAC ARP C5 E5" (no line end) */
size_t MusicLog_FormatEvent(char *buffer, size_t size, const Sequencer_EventInfo *info);

/* "[ 12.450] step  0 | harmony A2 C3 F3  16 st v40" (no line end) */
size_t MusicLog_FormatHarmony(char *buffer, size_t size, const Sequencer_HarmonyInfo *info);

/* "[ 12.450] step  0 | bass A1  8 st v44" (no line end) */
size_t MusicLog_FormatBass(char *buffer, size_t size, const Sequencer_BassInfo *info);

/* "[ 12.450] step  0 | arp C6 E6 A6 every 2 st v36" (no line end) */
size_t MusicLog_FormatArpeggio(char *buffer, size_t size, const Sequencer_ArpeggioInfo *info);

#ifdef __cplusplus
}
#endif

#endif /* MUSIC_LOG_H */
