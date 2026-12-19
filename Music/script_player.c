/**
  ******************************************************************************
  * @file    script_player.c
  * @brief   Plays a scripted list of note events, see script_player.h
  ******************************************************************************
  */
#include <stddef.h>
#include "script_player.h"

#define FRAMES_PER_MS  48U   /* 48 kHz */

void ScriptPlayer_Init(ScriptPlayer *player, const ScriptDescription *script, const ScriptSink *sink)
{
  player->script = script;
  player->sink = *sink;
  player->position = 0U;
  player->next_event = 0U;
  player->loops = 0U;
}

static void Fire(const ScriptSink *sink, const ScriptEvent *e)
{
  switch (e->type)
  {
    case SCRIPT_NOTE_ON:
      if (sink->note_on != NULL)
      {
        sink->note_on(e->note, e->velocity);
      }
      break;
    case SCRIPT_NOTE_OFF:
      if (sink->note_off != NULL)
      {
        sink->note_off(e->note);
      }
      break;
    default:
      if (sink->all_notes_off != NULL)
      {
        sink->all_notes_off();
      }
      break;
  }
}

void ScriptPlayer_Update(ScriptPlayer *player, uint32_t frames)
{
  const uint32_t loop_frames = player->script->loop_ms * FRAMES_PER_MS;
  ScriptEvent e;

  /* The events that are due at the start of this block */
  while (player->next_event < player->script->event_count)
  {
    player->script->get_event(player->next_event, &e);
    if (e.at_ms * FRAMES_PER_MS > player->position)
    {
      break;
    }
    Fire(&player->sink, &e);
    player->next_event++;
  }

  player->position += frames;
  if (player->position >= loop_frames)
  {
    /* The pause at the end holds no events, so nothing is left to play before the next pass */
    player->position -= loop_frames;
    player->next_event = 0U;
    player->loops++;
  }
}
