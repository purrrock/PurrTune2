/**
  ******************************************************************************
  * @file    live_player.h
  * @brief   The composer playing on the sound engine, in three contexts
  *
  *          Ties the pieces together so that nothing waits for anything:
  *            main loop  LivePlayer_Produce()   composes bars ahead into the
  *                                              bar queue; LivePlayer_DrainLog()
  *                                              prints what was played
  *            PendSV     LivePlayer_Render()    the sequencer starts and stops
  *                                              the notes of the block that is
  *                                              about to be rendered
  *          The time is the audio time (music_clock.h): the notes start on a
  *          block boundary (2.67 ms at 128 frames) and the tempo cannot drift
  *          against the sound. Pure C: the engine is given as three functions.
  ******************************************************************************
  */
#ifndef LIVE_PLAYER_H
#define LIVE_PLAYER_H

#include <stdint.h>
#include "sequencer.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The harmony part (chords under the melody): on by default; -DLIVE_PLAYER_HARMONY=0 or LivePlayer_SetHarmony() */
#ifndef LIVE_PLAYER_HARMONY
#define LIVE_PLAYER_HARMONY  1
#endif

/* The bass part (one low note under the chords): on by default; -DLIVE_PLAYER_BASS=0 or LivePlayer_SetBass() */
#ifndef LIVE_PLAYER_BASS
#define LIVE_PLAYER_BASS  1
#endif

/* The arpeggio part (high chord tones): density 0 off, 1 sparse, 2 normal (default) */
#ifndef LIVE_PLAYER_ARPEGGIO
#define LIVE_PLAYER_ARPEGGIO  2
#endif

/* The violin leads some of the compositions (needs violin_on of the engine): on by default */
#ifndef LIVE_PLAYER_VIOLIN
#define LIVE_PLAYER_VIOLIN  1
#endif

/* The drum part (needs drum_on of the engine): on by default */
#ifndef LIVE_PLAYER_DRUMS
#define LIVE_PLAYER_DRUMS  1
#endif

/* 0: TRACK, separate compositions (default here); 1: INFINITE (the firmware and the web demo) */
#ifndef LIVE_PLAYER_INFINITE
#define LIVE_PLAYER_INFINITE  0
#endif

typedef struct
{
  void (*note_on)(uint8_t note, uint8_t velocity);
  void (*note_off)(uint8_t note);
  void (*all_notes_off)(void);   /* may be NULL */
  /* The rest may be NULL: without them the E-Piano always leads and there are no drums */
  void (*violin_on)(uint8_t note, uint8_t velocity);
  void (*violin_off)(uint8_t note);
  void (*drum_on)(uint8_t note, uint8_t velocity);   /* called from LivePlayer_Render */
  void (*set_lead)(uint8_t violin);                  /* before the first note of a bar, from LivePlayer_Render */
} LivePlayer_Engine;

typedef struct
{
  uint32_t bars_produced;   /* bars composed so far */
  uint32_t queued_bars;     /* bars waiting for the sequencer */
  uint32_t underruns;       /* bars of silence: the main loop did not compose in time (must stay 0) */
  uint32_t log_dropped;     /* log records lost because the main loop did not print in time */
  uint32_t time_ms;         /* music time */
} LivePlayer_Stats;

/* Seed the composer, reset the queue, the log, the clock and the sequencer. Nothing plays yet. */
void LivePlayer_Init(uint32_t seed, const LivePlayer_Engine *engine);

/* Main loop: compose bars until the queue is full. Call before LivePlayer_Start() and then in every pass. */
void LivePlayer_Produce(void);

/* Harmony on or off for the bars composed from now on (the bars already in the queue keep theirs). Main loop. */
void LivePlayer_SetHarmony(uint8_t enabled);

/* Bass on or off for the bars composed from now on (the bars already in the queue keep theirs). Main loop. */
void LivePlayer_SetBass(uint8_t enabled);

/* Arpeggio density (ARPEGGIO_DENSITY_*) for the bars composed from now on. Main loop. */
void LivePlayer_SetArpeggio(uint8_t density);

/* Violin compositions and drums on or off for the bars composed from now on. Main loop. */
void LivePlayer_SetViolin(uint8_t enabled);
void LivePlayer_SetDrums(uint8_t enabled);

/* COMPOSER_MODE_*: call right after LivePlayer_Init(), before the first LivePlayer_Produce() */
void LivePlayer_SetMode(uint8_t mode);

/* Start the music clock: the first bar starts with the first rendered block */
void LivePlayer_Start(void);

/* PendSV, before the engine renders a block of `frames` frames: play the events that are due */
void LivePlayer_Render(uint32_t frames);

/* Release every sounding note (a stop, a track change) */
void LivePlayer_AllNotesOff(void);

/* Main loop: replay the played bars and events into `out` (the text log). Returns the number of records. */
uint32_t LivePlayer_DrainLog(const Sequencer_Sink *out);

void LivePlayer_GetStats(LivePlayer_Stats *stats);

#ifdef __cplusplus
}
#endif

#endif /* LIVE_PLAYER_H */
