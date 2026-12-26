/**
  ******************************************************************************
  * @file    live_player.c
  * @brief   The composer playing on the sound engine, see live_player.h
  ******************************************************************************
  */
#include <stddef.h>
#include "live_player.h"
#include "balance.h"
#include "arpeggio.h"
#include "bar_queue.h"
#include "composer.h"
#include "bass.h"
#include "harmony.h"
#include "music_bar.h"
#include "music_clock.h"
#include "seq_log.h"

static LivePlayer_Engine engine;
static MusicClock clock_state;
static volatile uint32_t bars_produced;
static uint8_t harmony_enabled = LIVE_PLAYER_HARMONY;
static uint8_t bass_enabled = LIVE_PLAYER_BASS;
static uint8_t arpeggio_density = LIVE_PLAYER_ARPEGGIO;
static uint8_t violin_enabled = LIVE_PLAYER_VIOLIN;
static uint8_t drums_enabled = LIVE_PLAYER_DRUMS;

static void OnBar(void *ctx, uint32_t bar, const Composer_BarInfo *info)
{
  const Sequencer_Sink *log = SeqLog_GetSink();

  (void)ctx;
  if ((engine.set_lead != NULL) && (info->kind != COMPOSER_BAR_PAUSE))
  {
    engine.set_lead((info->lead == COMPOSER_LEAD_VIOLIN) ? 1U : 0U);
  }
  log->bar_start(log->ctx, bar, info);
}

static void OnEvent(void *ctx, const Sequencer_EventInfo *info)
{
  const Sequencer_Sink *log = SeqLog_GetSink();

  (void)ctx;
  log->event_start(log->ctx, info);
}

static void OnHarmony(void *ctx, const Sequencer_HarmonyInfo *info)
{
  const Sequencer_Sink *log = SeqLog_GetSink();

  (void)ctx;
  log->harmony_start(log->ctx, info);
}

static void OnBass(void *ctx, const Sequencer_BassInfo *info)
{
  const Sequencer_Sink *log = SeqLog_GetSink();

  (void)ctx;
  log->bass_start(log->ctx, info);
}

static void OnArpeggio(void *ctx, const Sequencer_ArpeggioInfo *info)
{
  const Sequencer_Sink *log = SeqLog_GetSink();

  (void)ctx;
  log->arpeggio_start(log->ctx, info);
}

static void OnNoteOn(void *ctx, uint8_t note, uint8_t velocity)
{
  (void)ctx;
  engine.note_on(note, velocity);
}

static void OnNoteOff(void *ctx, uint8_t note)
{
  (void)ctx;
  engine.note_off(note);
}

static void OnViolinOn(void *ctx, uint8_t note, uint8_t velocity)
{
  (void)ctx;
  engine.violin_on(note, velocity);
}

static void OnViolinOff(void *ctx, uint8_t note)
{
  (void)ctx;
  engine.violin_off(note);
}

static void OnDrum(void *ctx, uint8_t note, uint8_t velocity)
{
  (void)ctx;
  engine.drum_on(note, velocity);
}

static Sequencer_Sink sink = { .bar_start = OnBar, .event_start = OnEvent, .note_on = OnNoteOn, .note_off = OnNoteOff,
                               .harmony_start = OnHarmony, .bass_start = OnBass, .arpeggio_start = OnArpeggio };

void LivePlayer_Init(uint32_t seed, const LivePlayer_Engine *new_engine)
{
  engine = *new_engine;
  const uint8_t has_violin = (engine.violin_on != NULL) && (engine.violin_off != NULL);
  sink.violin_on = has_violin ? OnViolinOn : NULL;
  sink.violin_off = has_violin ? OnViolinOff : NULL;
  sink.drum_on = (engine.drum_on != NULL) ? OnDrum : NULL;
  violin_enabled = LIVE_PLAYER_VIOLIN;
  drums_enabled = LIVE_PLAYER_DRUMS;
  BarQueue_Init();
  SeqLog_Init();
  MusicClock_Init(&clock_state);
  bars_produced = 0U;
  harmony_enabled = LIVE_PLAYER_HARMONY;
  bass_enabled = LIVE_PLAYER_BASS;
  arpeggio_density = LIVE_PLAYER_ARPEGGIO;
  Sequencer_Init(seed, &sink);   /* seeds the composer, which now works for the main loop only; resets the harmony */
  Sequencer_SetBarSource(BarQueue_Pop);
  Composer_SetMode((LIVE_PLAYER_INFINITE != 0) ? COMPOSER_MODE_INFINITE : COMPOSER_MODE_TRACK);
}

void LivePlayer_SetHarmony(uint8_t enabled)
{
  harmony_enabled = (enabled != 0U) ? 1U : 0U;
}

void LivePlayer_SetBass(uint8_t enabled)
{
  bass_enabled = (enabled != 0U) ? 1U : 0U;
}

void LivePlayer_SetArpeggio(uint8_t density)
{
  arpeggio_density = density;
}

void LivePlayer_SetViolin(uint8_t enabled)
{
  violin_enabled = (enabled != 0U) ? 1U : 0U;
}

void LivePlayer_SetDrums(uint8_t enabled)
{
  drums_enabled = (enabled != 0U) ? 1U : 0U;
}

void LivePlayer_Produce(void)
{
  static Music_Bar bar;   /* the producer works in one context; this keeps ~130 bytes off the stack */

  while (BarQueue_Free() != 0U)
  {
    bar.count = Composer_NextBar(bar.events);
    Composer_GetBarInfo(&bar.info);
    bar.harmony_count = (harmony_enabled != 0U) ? Harmony_PlanBar(&bar.info, bar.harmony) : 0U;
    bar.bass_count = (bass_enabled != 0U) ? Bass_PlanBar(&bar.info, bar.bass) : 0U;
    bar.arpeggio_count = Arpeggio_PlanBar(&bar.info, arpeggio_density, bar.arpeggio);
    bar.arpeggio_count = Arpeggio_AvoidMelody(bar.arpeggio, bar.arpeggio_count, bar.events, bar.count);
    bar.drum_count = ((drums_enabled != 0U) && (engine.drum_on != NULL)) ? Drums_PlanBar(&bar.info, bar.drums) : 0U;
    if ((violin_enabled == 0U) || (sink.violin_on == NULL))
    {
      bar.info.lead = COMPOSER_LEAD_EPIANO;
    }
    else if (bar.info.lead == COMPOSER_LEAD_VIOLIN)
    {
      bar.arpeggio_count = 0U;  /* the E-Piano has four voices under the violin: bass and triad */
    }
    Balance_Apply(&bar);
    if (BarQueue_Push(&bar) == 0U)
    {
      break;  /* cannot happen: the queue has a free place and the producer is alone */
    }
    bars_produced++;
  }
}

void LivePlayer_SetMode(uint8_t mode)
{
  Composer_SetMode(mode);
}

void LivePlayer_Start(void)
{
  Sequencer_Start(clock_state.ms);
}

void LivePlayer_Render(uint32_t frames)
{
  /* The events of this block are due at the time the block starts; the block adds its frames afterwards */
  Sequencer_Update(clock_state.ms);
  MusicClock_Advance(&clock_state, frames);
}

void LivePlayer_AllNotesOff(void)
{
  Sequencer_AllNotesOff();
  if (engine.all_notes_off != NULL)
  {
    engine.all_notes_off();
  }
}

uint32_t LivePlayer_DrainLog(const Sequencer_Sink *out)
{
  return SeqLog_Drain(out);
}

void LivePlayer_GetStats(LivePlayer_Stats *stats)
{
  stats->bars_produced = bars_produced;
  stats->queued_bars = BAR_QUEUE_SLOTS - BarQueue_Free();
  stats->underruns = Sequencer_GetUnderruns();
  stats->log_dropped = SeqLog_GetDropped();
  stats->time_ms = clock_state.ms;
}
