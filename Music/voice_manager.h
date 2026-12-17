/**
  ******************************************************************************
  * @file    voice_manager.h
  * @brief   Voice budget of the parts: who may sound at the same time
  *
  *          The sound engine has a fixed number of voices (E-Piano: 8). When
  *          they run out, the engine steals a voice, and the stolen note is
  *          cut off at random. The voice manager prevents that: every part
  *          (bass, melody, harmony, arpeggio) owns a budget of voices, and a
  *          note that does not fit is not started at all. The composer asks
  *          VoiceMgr_Free() before it writes a chord and thins the chord out
  *          instead of waiting for the engine to steal.
  *
  *          Priorities are guaranteed voices: the budgets never overlap (their
  *          sum may not exceed VOICEMGR_ENGINE_VOICES), so the bass and the
  *          melody always have their voices whatever the harmony is doing.
  *
  *          Pure C, no hardware and no allocation. Not thread safe: the
  *          sequencer (the only writer) and the composer, which only reads
  *          VoiceMgr_Free(), run in different contexts on the board, so a
  *          value read by the composer is advisory and may be one note old.
  ******************************************************************************
  */
#ifndef VOICE_MANAGER_H
#define VOICE_MANAGER_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Voices of the sound engine; keep equal to EPIANO_NUM_VOICES (step B4 may lower it) */
#define VOICEMGR_ENGINE_VOICES    8U

/* Default budgets; their sum must not exceed VOICEMGR_ENGINE_VOICES */
#define VOICEMGR_BUDGET_BASS      1U
#define VOICEMGR_BUDGET_MELODY    3U  /* a note and the two chord tones of its arpeggio */
#define VOICEMGR_BUDGET_HARMONY   3U  /* a triad */
#define VOICEMGR_BUDGET_ARPEGGIO  1U

typedef enum
{
  VOICE_PART_BASS = 0,
  VOICE_PART_MELODY,
  VOICE_PART_HARMONY,
  VOICE_PART_ARPEGGIO,
  VOICE_PART_COUNT
} Voice_Part;

/* What happened to the notes since VoiceMgr_Init() */
typedef struct
{
  uint32_t granted[VOICE_PART_COUNT];         /* notes that were started */
  uint32_t refused_budget[VOICE_PART_COUNT];  /* no free voice in the budget of the part */
  uint32_t refused_duplicate;                 /* the note already sounds (in any part) */
  uint8_t max_active;                         /* most notes sounding at once */
  uint8_t max_active_part[VOICE_PART_COUNT];  /* the same for every part */
} VoiceMgr_Stats;

/* Default budgets, nothing sounds, statistics cleared */
void VoiceMgr_Init(void);

/* Forget every sounding note (after the sequencer released them all). Budgets stay. */
void VoiceMgr_Reset(void);

/* Change a budget, e.g. when a style uses fewer parts. Returns 0 and changes
 * nothing if the sum of all budgets would exceed VOICEMGR_ENGINE_VOICES. A
 * budget below the number of sounding notes of the part takes effect when
 * they end: nothing is cut off. */
uint8_t VoiceMgr_SetBudget(Voice_Part part, uint8_t voices);
uint8_t VoiceMgr_GetBudget(Voice_Part part);

/* Ask for a voice. Returns 1 if the note may start (the caller then sends it
 * to the engine) and 0 if it must be dropped. A note that already sounds in any
 * part is refused: the engine addresses notes by number. */
uint8_t VoiceMgr_NoteOn(Voice_Part part, uint8_t note);

/* Give the voice back. Returns 0 if the part did not hold the note. */
uint8_t VoiceMgr_NoteOff(Voice_Part part, uint8_t note);

/* Number of notes the part may start right now */
uint8_t VoiceMgr_Free(Voice_Part part);

uint8_t VoiceMgr_Active(void);
uint8_t VoiceMgr_ActiveIn(Voice_Part part);

const VoiceMgr_Stats *VoiceMgr_GetStats(void);

#ifdef __cplusplus
}
#endif

#endif /* VOICE_MANAGER_H */
