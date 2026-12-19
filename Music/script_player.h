/**
  ******************************************************************************
  * @file    script_player.h
  * @brief   Plays a scripted list of note events in time, in a loop
  *
  *          The base of the test sources (test_melody.c, test_stress.c). The
  *          time is counted in the rendered frames, not in the system timer:
  *          ScriptPlayer_Update() is called before every block is rendered, so
  *          the events fall on the block boundaries and keep the time of the
  *          audio even if the main loop is busy.
  *
  *          Pure C, no hardware. The events come from a callback (a table or a
  *          generator) and must be in the order of their time: the player
  *          stops at the first event that is not due.
  ******************************************************************************
  */
#ifndef SCRIPT_PLAYER_H
#define SCRIPT_PLAYER_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum { SCRIPT_NOTE_ON = 0, SCRIPT_NOTE_OFF, SCRIPT_ALL_NOTES_OFF } ScriptEventType;

typedef struct
{
  uint32_t at_ms;      /* from the start of the pass */
  uint8_t type;        /* ScriptEventType */
  uint8_t note;
  uint8_t velocity;
} ScriptEvent;

typedef struct
{
  void (*note_on)(uint8_t note, uint8_t velocity);
  void (*note_off)(uint8_t note);
  void (*all_notes_off)(void);
} ScriptSink;

typedef struct
{
  void (*get_event)(uint32_t index, ScriptEvent *out);  /* the index-th event of the script */
  uint32_t event_count;
  uint32_t loop_ms;                                     /* length of the pass; later than the last event */
} ScriptDescription;

typedef struct
{
  const ScriptDescription *script;
  ScriptSink sink;
  uint32_t position;     /* frames since the start of the pass */
  uint32_t next_event;
  uint32_t loops;
} ScriptPlayer;

/* Start from the beginning of the script. The sink is copied; the description must stay valid. */
void ScriptPlayer_Init(ScriptPlayer *player, const ScriptDescription *script, const ScriptSink *sink);

/* Call before rendering a block of `frames` frames (48 kHz): plays the events that are due. Blocks of
 * any size up to the pause at the end of the pass are fine. */
void ScriptPlayer_Update(ScriptPlayer *player, uint32_t frames);

#ifdef __cplusplus
}
#endif

#endif /* SCRIPT_PLAYER_H */
