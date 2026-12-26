/**
  ******************************************************************************
  * @file    sequencer.h
  * @brief   Turns the composed bars into note on / note off events in time
  *
  *          The sequencer does not know any sound engine. It reports what
  *          happens through the callbacks of a Sequencer_Sink: the synthesizer
  *          adapter, the text log and the MIDI file writer are all sinks.
  *          Time is counted in milliseconds (the unit of rhythm.c); the
  *          caller passes the current time to Sequencer_Update().
  *
  *          Every note goes through the voice manager (voice_manager.h) first:
  *          a note without a free voice in the budget of its part is dropped,
  *          and the sink gets no note_on (and later no note_off) for it.
  ******************************************************************************
  */
#ifndef SEQUENCER_H
#define SEQUENCER_H

#include <stdint.h>
#include "bass.h"
#include "composer.h"
#include "harmony.h"
#include "music_bar.h"
#include "music_event.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SEQ_VELOCITY_SOFT             64U   /* weak beats */
#define SEQ_VELOCITY_LOUD             100U  /* strong beats, accents, forte */
#define SEQ_ARPEGGIO_LOUD_VELOCITY    80U   /* a loud arpeggio is three notes on top of each other */
#define SEQ_ARPEGGIO_VELOCITY_DROP    12U   /* upper chord tones are softer */
#define SEQ_VIOLIN_VELOCITY_SOFT      76U   /* the violin has a narrower range: the bow of 64 is weak */
#define SEQ_VIOLIN_VELOCITY_LOUD      92U
#define SEQ_NOTE_GAP_MS               20U   /* silence at the end of each note */
#define SEQ_STACCATO_PERCENT          65U   /* sounding part of a staccato note */
#define SEQ_ARPEGGIO_SPACING_PERCENT  50U   /* between chord tones, % of the step */
#define SEQ_MAX_CATCH_UP_STEPS        4U    /* steps handled by one Sequencer_Update() */

/* Describes the event that starts now */
typedef struct
{
  uint32_t time;              /* planned start time, ms */
  uint32_t bar;               /* number of the bar from the start, from 1 */
  uint8_t step;               /* position in the bar, 0..15 */
  uint32_t step_ms;           /* length of one step in this event, ms */
  uint8_t velocity;           /* of the main note */
  const Music_Event *event;
} Sequencer_EventInfo;

/* Describes the chord (harmony part) or the bass note that starts now */
typedef struct
{
  uint32_t time;              /* start time, ms */
  uint32_t bar;               /* number of the bar from the start, from 1 */
  uint8_t step;               /* position in the bar, 0..15 */
  uint32_t step_ms;           /* length of one step at the start of the chord, ms */
  uint8_t velocity;
  uint8_t steps;              /* planned length in steps */
  uint8_t note_count;
  uint8_t notes[PART_MAX_NOTES];
} Sequencer_HarmonyInfo;

/* The bass note is described the same way: note_count is 1 */
typedef Sequencer_HarmonyInfo Sequencer_BassInfo;
/* The arpeggio too, see arpeggio_start below */
typedef Sequencer_HarmonyInfo Sequencer_ArpeggioInfo;

/* The part that plays a note: the same numbers as Voice_Part of the voice manager */
#define SEQ_PART_BASS     0U
#define SEQ_PART_MELODY   1U
#define SEQ_PART_HARMONY  2U
#define SEQ_PART_ARPEGGIO 3U

/* Any callback may be NULL */
typedef struct
{
  /* The first event of a new bar is about to start */
  void (*bar_start)(void *ctx, uint32_t bar, const Composer_BarInfo *info);
  /* An event (a note, a rest or a pause) starts; called before its note_on */
  void (*event_start)(void *ctx, const Sequencer_EventInfo *info);
  void (*note_on)(void *ctx, uint8_t note, uint8_t velocity);
  void (*note_off)(void *ctx, uint8_t note);
  void *ctx;
  /* A chord of the harmony part starts; called before its note_on calls */
  void (*harmony_start)(void *ctx, const Sequencer_HarmonyInfo *info);
  /* Like note_on / note_off, but with the part (SEQ_PART_*). If these are set they are used for ALL notes
   * instead of note_on / note_off: e.g. the MIDI file puts every part on its own channel. */
  void (*note_on_part)(void *ctx, uint8_t part, uint8_t note, uint8_t velocity);
  void (*note_off_part)(void *ctx, uint8_t part, uint8_t note);
  /* A bass note starts; called before its note_on call */
  void (*bass_start)(void *ctx, const Sequencer_BassInfo *info);
  /* The arpeggio of a bar starts: called once per bar, before its first note_on. notes[] are the different tones
   * of the figure, steps is the spacing of the notes (one line in the log instead of up to eight). */
  void (*arpeggio_start)(void *ctx, const Sequencer_ArpeggioInfo *info);
  /* The second melody instrument: if violin_on is set, the melody of a COMPOSER_LEAD_VIOLIN bar goes to these
   * instead of note_on / note_on_part. It does not use the voices of the voice manager. */
  void (*violin_on)(void *ctx, uint8_t note, uint8_t velocity);
  void (*violin_off)(void *ctx, uint8_t note);
  /* A drum hit (General MIDI note); called from the context of Sequencer_Update. There is no note off. */
  void (*drum_on)(void *ctx, uint8_t note, uint8_t velocity);
} Sequencer_Sink;

/* Where the bars come from. Fills `bar` (the melody events, the info of the bar and its chords) and returns 1, or 0
 * if there is no bar ready (the queue of the main loop ran dry). The default source is the composer itself. */
typedef uint8_t (*Sequencer_BarSource)(Music_Bar *bar);

/* Reset the composer with the seed, set the sink (copied) and reset the voice
 * manager (default budgets, statistics cleared). The bar source is the composer. */
void Sequencer_Init(uint32_t seed, const Sequencer_Sink *sink);

/* Take the bars from `source` instead of the composer (NULL: back to the composer). Call after Sequencer_Init().
 * If the source has no bar when one is due, the sequencer plays one bar of silence and counts it
 * (Sequencer_GetUnderruns): it never waits and never leaves a note hanging. */
void Sequencer_SetBarSource(Sequencer_BarSource source);

/* The harmony part (chords under the melody) for the bars that the sequencer takes from the composer itself; with a
 * bar source the source decides. Off by default. Call after Sequencer_Init(). */
void Sequencer_SetHarmony(uint8_t enabled);

/* The bass part, the same way as the harmony: for the bars of the composer itself, off by default. */
void Sequencer_SetBass(uint8_t enabled);

/* The arpeggio part (ARPEGGIO_DENSITY_*), the same way: for the bars of the composer itself, off by default. */
void Sequencer_SetArpeggio(uint8_t density);

/* The drum part, the same way: for the bars of the composer itself, off by default. */
void Sequencer_SetDrums(uint8_t enabled);

/* Bars of silence played because the source had no bar ready */
uint32_t Sequencer_GetUnderruns(void);

/* Start the step clock; the first event starts at the next Sequencer_Update() */
void Sequencer_Start(uint32_t now);

/* Call often (the main loop or a timer tick). Never blocks. */
void Sequencer_Update(uint32_t now);

/* Release every sounding note */
void Sequencer_AllNotesOff(void);

/* 1 while the pause between two compositions is running */
uint8_t Sequencer_IsPause(void);

#ifdef __cplusplus
}
#endif

#endif /* SEQUENCER_H */
