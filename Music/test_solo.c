/**
  ******************************************************************************
  * @file    test_solo.c
  * @brief   See test_solo.h
  ******************************************************************************
  */
#include <string.h>
#include "arpeggio.h"
#include "script_player.h"
#include "sequencer.h"
#include "test_solo.h"

#define VIOLIN        0x80U  /* bit of the note number: the event is for the violin */
#define DRUM          0x80U  /* bit of the velocity: the event is for the drums */
#define MAX_EVENTS    1500U
#define DRUM_STEP_MS  150U   /* a sixteenth at 100 BPM */

static ScriptEvent events[MAX_EVENTS];
static uint32_t event_count;
static uint32_t overflow;
static uint32_t section_start[TEST_SOLO_SECTIONS];
static TestSolo_Sink out_sink;
static ScriptPlayer player;
static ScriptDescription description;

/* State of the recording of one section */
static struct
{
  uint8_t part;       /* SEQ_PART_* that is heard */
  uint8_t mark;       /* 0 or VIOLIN */
  uint8_t stopped;
  uint32_t offset;    /* start of the section in the script, ms */
  uint32_t now;       /* virtual clock, ms */
  uint8_t held[128];  /* notes of this part whose note on is in the script */
} rec;

/* The events must be added in the order of their time */
static void Add(uint32_t at_ms, uint8_t type, uint8_t note, uint8_t velocity)
{
  if (event_count >= MAX_EVENTS) { overflow++; return; }
  events[event_count].at_ms = at_ms;
  events[event_count].type = type;
  events[event_count].note = note;
  events[event_count].velocity = velocity;
  event_count++;
}

static void RecBar(void *ctx, uint32_t bar, const Composer_BarInfo *info)
{
  (void)ctx;
  (void)info;
  if (bar > TEST_SOLO_BARS) rec.stopped = 1U;
}

static void RecOn(void *ctx, uint8_t part, uint8_t note, uint8_t velocity)
{
  (void)ctx;
  if (rec.stopped == 0U && part == rec.part)
  {
    rec.held[note & 0x7FU] = 1U;
    Add(rec.offset + rec.now, SCRIPT_NOTE_ON, (uint8_t)(note | rec.mark), velocity);
  }
}

static void RecOff(void *ctx, uint8_t part, uint8_t note)
{
  (void)ctx;
  /* the notes of the first bar after the section are not in the script, nor are their note offs */
  if (part == rec.part && rec.held[note & 0x7FU] != 0U)
  {
    rec.held[note & 0x7FU] = 0U;
    Add(rec.offset + rec.now, SCRIPT_NOTE_OFF, (uint8_t)(note | rec.mark), 0U);
  }
}

/* Run the composer from its start and keep one part. Returns the length of the section, ms. */
static uint32_t RecordPart(uint32_t seed, uint32_t offset, uint8_t part, uint8_t mark)
{
  static const Sequencer_Sink sink = { .bar_start = RecBar, .note_on_part = RecOn, .note_off_part = RecOff };

  rec.part = part;
  rec.mark = mark;
  rec.stopped = 0U;
  rec.offset = offset;
  rec.now = 0U;
  memset(rec.held, 0, sizeof(rec.held));
  Sequencer_Init(seed, &sink);
  /* all parts play, as in the mix: they share the voices and are balanced together */
  Sequencer_SetHarmony(1U);
  Sequencer_SetBass(1U);
  Sequencer_SetArpeggio(ARPEGGIO_DENSITY_NORMAL);
  Sequencer_Start(0U);
  while (rec.stopped == 0U)
  {
    Sequencer_Update(rec.now);
    if (rec.stopped == 0U) rec.now++;
  }
  Sequencer_AllNotesOff();
  return rec.now;
}

/* 4 bars of single hits (kick, snare, closed hat, open hat), then 4 bars of a beat */
static uint32_t RecordDrums(uint32_t offset)
{
  static const uint8_t kit[4] = { 36U, 38U, 42U, 46U };

  for (uint32_t i = 0U; i < 16U; i++)
    Add(offset + i * 4U * DRUM_STEP_MS, SCRIPT_NOTE_ON, kit[i / 4U], (uint8_t)(100U | DRUM));
  for (uint32_t step = 0U; step < 64U; step++)
  {
    const uint32_t t = offset + (64U + step) * DRUM_STEP_MS;
    const uint32_t s = step % 16U;

    if (s == 0U || s == 8U || s == 10U) Add(t, SCRIPT_NOTE_ON, 36U, (uint8_t)(100U | DRUM));
    if (s == 4U || s == 12U) Add(t, SCRIPT_NOTE_ON, 38U, (uint8_t)(90U | DRUM));
    if (s == 14U) Add(t, SCRIPT_NOTE_ON, 46U, (uint8_t)(60U | DRUM));
    else if ((s % 2U) == 0U) Add(t, SCRIPT_NOTE_ON, 42U, (uint8_t)(((s % 4U) == 0U ? 70U : 45U) | DRUM));
  }
  return 128U * DRUM_STEP_MS;
}

static void GetEvent(uint32_t index, ScriptEvent *out) { *out = events[index]; }

static void NoteOn(uint8_t note, uint8_t velocity)
{
  if ((velocity & DRUM) != 0U) out_sink.drum_on(note, (uint8_t)(velocity & 0x7FU));
  else if ((note & VIOLIN) != 0U) out_sink.violin_on((uint8_t)(note & 0x7FU), velocity);
  else out_sink.note_on(note, velocity);
}

static void NoteOff(uint8_t note)
{
  if ((note & VIOLIN) != 0U) out_sink.violin_off((uint8_t)(note & 0x7FU));
  else out_sink.note_off(note);
}

static void AllNotesOff(void) { out_sink.all_notes_off(); }

void TestSolo_Init(uint32_t seed, const TestSolo_Sink *sink)
{
  static const uint8_t parts[5] = { SEQ_PART_MELODY, SEQ_PART_HARMONY, SEQ_PART_BASS,
                                    SEQ_PART_ARPEGGIO, SEQ_PART_MELODY };
  const ScriptSink script_sink = { NoteOn, NoteOff, AllNotesOff };
  uint32_t at = 0U;

  out_sink = *sink;
  event_count = 0U;
  overflow = 0U;
  for (uint32_t i = 0U; i < TEST_SOLO_SECTIONS; i++)
  {
    section_start[i] = at;
    at += (i < 5U) ? RecordPart(seed, at, parts[i], (i == 4U) ? VIOLIN : 0U) : RecordDrums(at);
    at += TEST_SOLO_GAP_MS;
  }
  description.get_event = GetEvent;
  description.event_count = event_count;
  description.loop_ms = at;
  ScriptPlayer_Init(&player, &description, &script_sink);
}

void TestSolo_Update(uint32_t frames) { ScriptPlayer_Update(&player, frames); }

uint32_t TestSolo_GetSection(void)
{
  const uint32_t ms = player.position / 48U;
  uint32_t i = TEST_SOLO_SECTIONS - 1U;

  while (i > 0U && ms < section_start[i]) i--;
  return i + 1U;
}

const char *TestSolo_GetName(uint32_t section)
{
  static const char *const names[TEST_SOLO_SECTIONS] =
    { "melody", "chords", "bass", "arpeggio", "violin", "drums" };

  return (section >= 1U && section <= TEST_SOLO_SECTIONS) ? names[section - 1U] : "?";
}

uint32_t TestSolo_GetLoops(void) { return player.loops; }
uint32_t TestSolo_GetOverflow(void) { return overflow; }
