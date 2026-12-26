/**
  ******************************************************************************
  * @file    sequencer.c
  * @brief   Non-blocking sequencer for the composed bars
  *
  *          Ported from the music engine of PurrTune: the same rules for loud
  *          and soft notes, staccato and the gap between notes. The buzzer
  *          effects are gone: an arpeggio is rolled as chord tones that start
  *          one after another and sound until the end of the event.
  ******************************************************************************
  */
#include <stddef.h>
#include "sequencer.h"
#include "balance.h"
#include "rhythm.h"
#include "voice_manager.h"

#define MAX_NOTES_PER_EVENT  3U  /* the note and two chord tones */

_Static_assert((unsigned)SEQ_PART_MELODY == (unsigned)VOICE_PART_MELODY, "part numbers of the sink and of the voice manager");
_Static_assert((unsigned)SEQ_PART_HARMONY == (unsigned)VOICE_PART_HARMONY, "part numbers of the sink and of the voice manager");
_Static_assert((unsigned)SEQ_PART_ARPEGGIO == (unsigned)VOICE_PART_ARPEGGIO, "part numbers of the sink and of the voice manager");
_Static_assert((unsigned)SEQ_PART_BASS == (unsigned)VOICE_PART_BASS, "part numbers of the sink and of the voice manager");

static Sequencer_Sink sink;
static Music_Bar bar;            /* current bar: the melody events and the chords */
static Music_Event *const events = bar.events;
static uint8_t event_count;
static uint8_t event_index;      /* next event */
static uint8_t steps_left;       /* of the current event */
static uint32_t bar_number;
static uint8_t running;

static uint32_t event_start_time;
static uint32_t note_length;     /* sounding time, ms */
static uint32_t arpeggio_spacing;
static uint8_t notes[MAX_NOTES_PER_EVENT];
static uint8_t note_count;
static uint8_t notes_started;
static uint8_t sounding;         /* bit n: notes[n] is on */
static uint8_t velocity;
static uint8_t in_pause;
static Sequencer_BarSource bar_source;   /* NULL: the composer */
static uint8_t harmony_enabled;          /* for the bars of the composer itself */
static uint8_t bass_enabled;
static uint8_t arpeggio_density;
static uint8_t drums_enabled;            /* for the bars of the composer itself */
static uint8_t drum_next;                /* next drum hit of the bar */
static uint8_t on_violin;                /* the notes of the current event are played by the violin */
static uint32_t underruns;

/* The other parts (harmony, bass, arpeggio) have their own events on the 1/16 grid of the bar */
static uint8_t bar_step;                 /* position of the current step in the bar */
static uint32_t part_step_ms;            /* length of a step of the current melody event */

typedef struct
{
  uint8_t sink_part;                     /* SEQ_PART_* */
  uint8_t next;                          /* next event of the bar */
  uint8_t note_count;
  uint8_t sounding;                      /* bit n: notes[n] is on */
  uint8_t notes[PART_MAX_NOTES];
  uint32_t start_time;
  uint32_t length;                       /* sounding time, ms */
} PartState;

#define PART_HARMONY  0U
#define PART_BASS     1U
#define PART_ARPEGGIO 2U
#define PART_COUNT    3U

static PartState parts[PART_COUNT] =
{
  [PART_HARMONY] = { .sink_part = SEQ_PART_HARMONY },
  [PART_BASS] = { .sink_part = SEQ_PART_BASS },
  [PART_ARPEGGIO] = { .sink_part = SEQ_PART_ARPEGGIO }
};

/* One bar of silence for an empty source: a rest of 16 steps at the nominal tempo */
static uint8_t SilentBar(Music_Bar *out)
{
  out->events[0].note = MUSIC_REST;
  out->events[0].arpeggio[0] = 0U;
  out->events[0].arpeggio[1] = 0U;
  out->events[0].steps = 16U;
  out->events[0].flags = 0U;
  out->events[0].stretch = 100U;
  out->count = 1U;
  out->harmony_count = 0U;
  out->bass_count = 0U;
  out->arpeggio_count = 0U;
  out->drum_count = 0U;
  out->info.lead = COMPOSER_LEAD_EPIANO;
  out->info.style = 0U;
  out->info.key = KEY_A_MINOR;
  out->info.kind = COMPOSER_BAR_PAUSE;
  out->info.composition = 0U;
  out->info.part = COMPOSER_NONE;
  out->info.bar = COMPOSER_NONE;
  out->info.chord = COMPOSER_NONE;
  out->info.tempo = 100U;
  underruns++;
  return 1U;
}

static uint8_t NextBar(Music_Bar *out)
{
  if (bar_source == NULL)
  {
    out->count = Composer_NextBar(out->events);
    Composer_GetBarInfo(&out->info);
    out->harmony_count = (harmony_enabled != 0U) ? Harmony_PlanBar(&out->info, out->harmony) : 0U;
    out->bass_count = (bass_enabled != 0U) ? Bass_PlanBar(&out->info, out->bass) : 0U;
    out->arpeggio_count = Arpeggio_PlanBar(&out->info, arpeggio_density, out->arpeggio);
    out->arpeggio_count = Arpeggio_AvoidMelody(out->arpeggio, out->arpeggio_count, out->events, out->count);
    out->drum_count = (drums_enabled != 0U) ? Drums_PlanBar(&out->info, out->drums) : 0U;
    if (sink.violin_on == NULL)
    {
      out->info.lead = COMPOSER_LEAD_EPIANO;
    }
    else if (out->info.lead == COMPOSER_LEAD_VIOLIN)
    {
      out->arpeggio_count = 0U;  /* four E-Piano voices: bass and triad */
    }
    Balance_Apply(out);
    return out->count;
  }
  if (bar_source(out) == 0U)
  {
    return SilentBar(out);
  }
  return out->count;
}

static void EmitNoteOn(uint8_t part, uint8_t note, uint8_t level)
{
  if (sink.note_on_part != NULL)
  {
    sink.note_on_part(sink.ctx, part, note, level);
  }
  else if (sink.note_on != NULL)
  {
    sink.note_on(sink.ctx, note, level);
  }
}

static void EmitNoteOff(uint8_t part, uint8_t note)
{
  if (sink.note_off_part != NULL)
  {
    sink.note_off_part(sink.ctx, part, note);
  }
  else if (sink.note_off != NULL)
  {
    sink.note_off(sink.ctx, note);
  }
}

static void StartNote(uint8_t index)
{
  uint8_t level = velocity;

  if (index > 0U)
  {
    level = (velocity > SEQ_ARPEGGIO_VELOCITY_DROP + 1U)
              ? (uint8_t)(velocity - SEQ_ARPEGGIO_VELOCITY_DROP) : 1U;
  }
  /* The notes of an event belong to the melody part. A note that does not fit
   * into the voice budget is dropped here, so the engine never has to steal. */
  if (on_violin != 0U)
  {
    sounding |= (uint8_t)(1U << index);
    sink.violin_on(sink.ctx, notes[index], level);
    return;
  }
  if (VoiceMgr_NoteOn(VOICE_PART_MELODY, notes[index]) == 0U)
  {
    return;
  }
  sounding |= (uint8_t)(1U << index);
  EmitNoteOn(SEQ_PART_MELODY, notes[index], level);
}

static void ReleaseAll(void)
{
  for (uint8_t i = 0U; i < MAX_NOTES_PER_EVENT; i++)
  {
    if (((sounding >> i) & 1U) != 0U)
    {
      if (on_violin != 0U)
      {
        if (sink.violin_off != NULL)
        {
          sink.violin_off(sink.ctx, notes[i]);
        }
      }
      else
      {
        (void)VoiceMgr_NoteOff(VOICE_PART_MELODY, notes[i]);
        EmitNoteOff(SEQ_PART_MELODY, notes[i]);
      }
    }
  }
  sounding = 0U;
  notes_started = note_count;  /* chord tones that did not start yet are cancelled */
}

static void ReleasePart(PartState *part)
{
  for (uint8_t i = 0U; i < PART_MAX_NOTES; i++)
  {
    if (((part->sounding >> i) & 1U) != 0U)
    {
      (void)VoiceMgr_NoteOff(part->sink_part, part->notes[i]);   /* the numbers of the parts are the same */
      EmitNoteOff(part->sink_part, part->notes[i]);
    }
  }
  part->sounding = 0U;
}

/* One description of the whole arpeggio of the bar: its different tones in ascending order and the note spacing */
static void DescribeArpeggio(Sequencer_HarmonyInfo *info, const Part_Event *list, uint8_t count)
{
  uint8_t n = 0U;

  for (uint8_t note = ARPEGGIO_NOTE_LOW; (note <= ARPEGGIO_NOTE_HIGH) && (n < PART_MAX_NOTES); note++)
  {
    for (uint8_t i = 0U; i < count; i++)
    {
      if (list[i].notes[0] == note)
      {
        info->notes[n++] = note;
        break;
      }
    }
  }
  info->note_count = n;
  info->steps = list[0].steps;
  for (uint8_t i = 1U; i < count; i++)
  {
    uint8_t gap = (uint8_t)(list[i].at_step - list[i - 1U].at_step);

    if ((i == 1U) || (gap < info->steps))
    {
      info->steps = gap;   /* the smallest gap: notes may be missing under a rolled chord of the melody */
    }
  }
  while (n < PART_MAX_NOTES)
  {
    info->notes[n++] = 0U;
  }
}

/* Start the events of a part that are due at this step of the bar */
static void StartPart(PartState *part, const Part_Event *list, uint8_t count, uint32_t time, uint8_t step, uint32_t step_ms)
{
  while ((part->next < count) && (list[part->next].at_step <= bar_step))
  {
    const Part_Event *e = &list[part->next++];
    uint32_t length = e->steps * step_ms;
    void (*start)(void *, const Sequencer_HarmonyInfo *) =
      (part->sink_part == SEQ_PART_BASS) ? sink.bass_start : sink.harmony_start;

    if (part->sink_part == SEQ_PART_ARPEGGIO)
    {
      start = (part->next == 1U) ? sink.arpeggio_start : NULL;  /* once per bar */
    }

    ReleasePart(part);  /* the previous event ends where the next begins */
    part->note_count = e->note_count;
    part->start_time = time;
    part->length = (length > SEQ_NOTE_GAP_MS) ? (length - SEQ_NOTE_GAP_MS) : length;

    if (start != NULL)
    {
      Sequencer_HarmonyInfo info;

      info.time = time;
      info.bar = bar_number;
      info.step = step;
      info.step_ms = step_ms;
      info.velocity = e->velocity;
      info.steps = e->steps;
      info.note_count = e->note_count;
      for (uint8_t i = 0U; i < PART_MAX_NOTES; i++)
      {
        info.notes[i] = e->notes[i];
      }
      if (part->sink_part == SEQ_PART_ARPEGGIO)
      {
        DescribeArpeggio(&info, list, count);
      }
      start(sink.ctx, &info);
    }
    for (uint8_t i = 0U; (i < e->note_count) && (i < PART_MAX_NOTES); i++)
    {
      part->notes[i] = e->notes[i];
      /* A note that does not fit into the budget of its part is dropped: a chord gets thinner */
      if (VoiceMgr_NoteOn(part->sink_part, e->notes[i]) != 0U)
      {
        part->sounding |= (uint8_t)(1U << i);
        EmitNoteOn(part->sink_part, e->notes[i], e->velocity);
      }
    }
  }
}

void Sequencer_Init(uint32_t seed, const Sequencer_Sink *new_sink)
{
  Sequencer_AllNotesOff();
  sink = *new_sink;
  VoiceMgr_Init();  /* every note was released above; budgets and statistics start afresh */
  Composer_Init(seed);
  event_count = 0U;
  event_index = 0U;
  steps_left = 0U;
  bar_number = 0U;
  note_count = 0U;
  notes_started = 0U;
  sounding = 0U;
  in_pause = 0U;
  running = 0U;
  bar_source = NULL;
  harmony_enabled = 0U;
  bass_enabled = 0U;
  arpeggio_density = ARPEGGIO_DENSITY_OFF;
  part_step_ms = 0U;
  drums_enabled = 0U;
  drum_next = 0U;
  on_violin = 0U;
  bar.drum_count = 0U;
  for (uint8_t i = 0U; i < PART_COUNT; i++)
  {
    parts[i].sounding = 0U;
    parts[i].next = 0U;
  }
  bar_step = 0U;
  bar.harmony_count = 0U;
  bar.bass_count = 0U;
  bar.arpeggio_count = 0U;
  Harmony_Init();
  Bass_Init();
  underruns = 0U;
}

void Sequencer_SetBass(uint8_t enabled)
{
  bass_enabled = (enabled != 0U) ? 1U : 0U;
}

void Sequencer_SetArpeggio(uint8_t density)
{
  arpeggio_density = density;
}

void Sequencer_SetDrums(uint8_t enabled)
{
  drums_enabled = (enabled != 0U) ? 1U : 0U;
}

void Sequencer_SetHarmony(uint8_t enabled)
{
  harmony_enabled = (enabled != 0U) ? 1U : 0U;
}

void Sequencer_SetBarSource(Sequencer_BarSource source)
{
  bar_source = source;
}

uint32_t Sequencer_GetUnderruns(void)
{
  return underruns;
}

void Sequencer_Start(uint32_t now)
{
  Rhythm_Start(now);
  running = 1U;
}

void Sequencer_AllNotesOff(void)
{
  ReleaseAll();
  for (uint8_t i = 0U; i < PART_COUNT; i++)
  {
    ReleasePart(&parts[i]);
  }
}

uint8_t Sequencer_IsPause(void)
{
  return in_pause;
}

/* The next melody event, if the current one is over */
static void StepMelody(uint32_t time, uint8_t step)
{
  if (steps_left > 0U)
  {
    steps_left--;
  }
  if (steps_left > 0U)
  {
    return;
  }

  if (event_index >= event_count)
  {
    event_count = NextBar(&bar);
    event_index = 0U;
    bar_number++;
    bar_step = 0U;
    drum_next = 0U;
    for (uint8_t i = 0U; i < PART_COUNT; i++)
    {
      parts[i].next = 0U;
    }
    if (sink.bar_start != NULL)
    {
      sink.bar_start(sink.ctx, bar_number, &bar.info);
    }
  }

  const Music_Event *event = &events[event_index++];
  uint8_t accent = ((event->flags & MUSIC_ACCENT) != 0U);
  uint8_t loud = Rhythm_IsStrongBeat(step) || accent;

  if ((event->flags & MUSIC_FORTE) != 0U)
  {
    loud = 1U;
  }
  else if ((event->flags & MUSIC_PIANO) != 0U)
  {
    loud = accent;
  }
  in_pause = ((event->flags & MUSIC_PAUSE) != 0U);

  /* Tempo and ritardando: the step lasts the same time during the whole event */
  Rhythm_SetStretch(event->stretch);
  uint32_t step_ms = Rhythm_GetStepMs();
  uint32_t length = event->steps * step_ms;

  ReleaseAll();  /* a late tick must never leave the previous note hanging */
  on_violin = ((bar.info.lead == COMPOSER_LEAD_VIOLIN) && (sink.violin_on != NULL)) ? 1U : 0U;

  steps_left = event->steps;
  event_start_time = time;
  velocity = loud ? SEQ_VELOCITY_LOUD : SEQ_VELOCITY_SOFT;
  note_length = ((event->flags & MUSIC_STACCATO) != 0U)
                  ? (length * SEQ_STACCATO_PERCENT / 100U)
                  : ((length > SEQ_NOTE_GAP_MS) ? (length - SEQ_NOTE_GAP_MS) : length);
  arpeggio_spacing = step_ms * SEQ_ARPEGGIO_SPACING_PERCENT / 100U;

  note_count = 0U;
  notes_started = 0U;
  if (event->note != MUSIC_REST)
  {
    notes[note_count++] = event->note;
    if ((event->flags & MUSIC_ARPEGGIO) != 0U)
    {
      notes[note_count++] = event->arpeggio[0];
      notes[note_count++] = event->arpeggio[1];
      if (loud)
      {
        velocity = SEQ_ARPEGGIO_LOUD_VELOCITY;
      }
    }
  }

  if ((on_violin != 0U) && (note_count > 0U))
  {
    velocity = loud ? SEQ_VIOLIN_VELOCITY_LOUD : SEQ_VIOLIN_VELOCITY_SOFT;
  }

  if (sink.event_start != NULL)
  {
    Sequencer_EventInfo info;

    info.time = time;
    info.bar = bar_number;
    info.step = step;
    info.step_ms = step_ms;
    info.velocity = velocity;
    info.event = event;
    sink.event_start(sink.ctx, &info);
  }

  if (note_count > 0U)
  {
    StartNote(0U);
    notes_started = 1U;
  }
  part_step_ms = step_ms;
}

/* Called at the beginning of every 1/16 step */
static void StepEvent(uint32_t time, uint8_t step)
{
  StepMelody(time, step);
  if (event_count == 0U)
  {
    return;
  }

  /* The other parts may start on any step, also in the middle of a long melody note */
  StartPart(&parts[PART_HARMONY], bar.harmony, bar.harmony_count, time, step, part_step_ms);
  StartPart(&parts[PART_BASS], bar.bass, bar.bass_count, time, step, part_step_ms);
  StartPart(&parts[PART_ARPEGGIO], bar.arpeggio, bar.arpeggio_count, time, step, part_step_ms);
  while ((drum_next < bar.drum_count) && (bar.drums[drum_next].at_step <= bar_step))
  {
    const Drum_Event *hit = &bar.drums[drum_next++];

    if (sink.drum_on != NULL)
    {
      sink.drum_on(sink.ctx, hit->note, hit->velocity);
    }
  }
  bar_step++;
}

void Sequencer_Update(uint32_t now)
{
  if (running == 0U)
  {
    return;
  }

  for (uint8_t i = 0U; (i < SEQ_MAX_CATCH_UP_STEPS) && (Rhythm_Update(now) != 0U); i++)
  {
    StepEvent(Rhythm_GetStepTime(), Rhythm_GetStep());
  }

  /* Unsigned subtraction stays correct when the time counter wraps */
  for (uint8_t i = 0U; i < PART_COUNT; i++)
  {
    if ((parts[i].sounding != 0U) && ((now - parts[i].start_time) >= parts[i].length))
    {
      ReleasePart(&parts[i]);
    }
  }

  if (note_count == 0U)
  {
    return;
  }

  uint32_t elapsed = now - event_start_time;

  while ((notes_started < note_count) &&
         (elapsed >= arpeggio_spacing * notes_started) && (elapsed < note_length))
  {
    StartNote(notes_started);
    notes_started++;
  }
  if ((sounding != 0U) && (elapsed >= note_length))
  {
    ReleaseAll();
  }
}
