/**
  ******************************************************************************
  * @file    test_drums.c
  * @brief   See test_drums.h. The script is built once into a table.
  ******************************************************************************
  */
#include "script_player.h"
#include "test_drums.h"

#define VIOLIN      0x80U  /* bit of the note number: the event is for the violin */
#define DRUM        0x80U  /* bit of the velocity: the event is for the drums */
#define MAX_EVENTS  900U

#define KICK   36U
#define SNARE  38U
#define CHH    42U
#define OHH    46U

static ScriptEvent events[MAX_EVENTS];
static uint32_t event_count;
static uint32_t overflow;
static TestDrums_Sink out_sink;
static ScriptPlayer player;
static ScriptDescription description;

/* Insert keeping the order of the time; at the same moment the note offs come first */
static void Add(uint32_t at_ms, uint8_t type, uint8_t note, uint8_t velocity)
{
  uint32_t i = event_count;

  if (event_count >= MAX_EVENTS) { overflow++; return; }
  while (i > 0U && (events[i - 1U].at_ms > at_ms ||
         (events[i - 1U].at_ms == at_ms && type == SCRIPT_NOTE_OFF && events[i - 1U].type == SCRIPT_NOTE_ON)))
  {
    events[i] = events[i - 1U];
    i--;
  }
  events[i].at_ms = at_ms;
  events[i].type = type;
  events[i].note = note;
  events[i].velocity = velocity;
  event_count++;
}

static void Note(uint32_t at, uint32_t len, uint8_t note, uint8_t velocity)
{
  Add(at, SCRIPT_NOTE_ON, note, velocity);
  Add(at + len, SCRIPT_NOTE_OFF, note, 0U);
}

static void Hit(uint32_t at, uint8_t note, uint8_t velocity)
{
  Add(at, SCRIPT_NOTE_ON, note, (uint8_t)(velocity | DRUM));
}

/* One bar of the beat: kick on 1 and 3 (and a pickup), snare on 2 and 4, hats in eighths */
static void DrumBar(uint32_t at, int dense)
{
  for (uint32_t step = 0U; step < 16U; step++)
  {
    const uint32_t t = at + step * TEST_DRUMS_STEP_MS;
    if (step == 0U || step == 8U || step == 10U || (dense && step == 6U)) Hit(t, KICK, step == 10U ? 70U : 100U);
    if (step == 4U || step == 12U) Hit(t, SNARE, 90U);
    if (step == 14U) Hit(t, OHH, 60U);
    else if (dense || (step % 2U) == 0U) Hit(t, CHH, (step % 4U) == 0U ? 70U : 45U);
  }
}

/* Am F Dm E: bass and three chord notes, `hits` times a bar */
static void ChordBar(uint32_t at, uint32_t bar, uint32_t hits)
{
  static const uint8_t chords[4][4] = { {33U, 45U, 48U, 52U}, {41U, 45U, 48U, 53U},
                                        {38U, 45U, 50U, 53U}, {40U, 47U, 52U, 56U} };
  const uint32_t len = 16U * TEST_DRUMS_STEP_MS / hits;

  for (uint32_t h = 0U; h < hits; h++)
    for (uint32_t n = 0U; n < 4U; n++)
      Note(at + h * len, len - 40U, chords[bar][n], n == 0U ? 44U : 40U);
}

static void ViolinBar(uint32_t at, uint32_t bar, uint32_t notes)
{
  static const uint8_t lines[4][4] = { {76U, 72U, 69U, 72U}, {77U, 72U, 69U, 77U},
                                       {74U, 77U, 81U, 74U}, {76U, 80U, 71U, 76U} };
  const uint32_t len = 16U * TEST_DRUMS_STEP_MS / notes;

  /* a new note starts 10 ms before the end of the previous one: legato */
  for (uint32_t n = 0U; n < notes; n++)
    Note(at + n * len, len + 10U, (uint8_t)(lines[bar][n % 4U] | VIOLIN), 82U);
}

static void Build(void)
{
  static const uint8_t kit[4] = { KICK, SNARE, CHH, OHH };

  event_count = 0U;
  overflow = 0U;
  for (uint32_t i = 0U; i < 16U; i++) Hit(i * 4U * TEST_DRUMS_STEP_MS, kit[i / 4U], 100U);

  for (uint32_t section = 1U; section < TEST_DRUMS_SECTIONS; section++)
  {
    for (uint32_t bar = 0U; bar < 4U; bar++)
    {
      const uint32_t at = section * TEST_DRUMS_SECTION_MS + bar * 16U * TEST_DRUMS_STEP_MS;
      const int worst = section >= 4U;
      if (section != 5U) DrumBar(at, worst);
      if (section >= 2U) ChordBar(at, bar, worst ? 2U : 1U);
      if (section >= 3U) ViolinBar(at, bar, worst ? 8U : 4U);
    }
  }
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

void TestDrums_Init(const TestDrums_Sink *sink)
{
  const ScriptSink script_sink = { NoteOn, NoteOff, AllNotesOff };

  out_sink = *sink;
  Build();
  description.get_event = GetEvent;
  description.event_count = event_count;
  description.loop_ms = TEST_DRUMS_LOOP_MS;
  ScriptPlayer_Init(&player, &description, &script_sink);
}

void TestDrums_Update(uint32_t frames) { ScriptPlayer_Update(&player, frames); }

uint32_t TestDrums_GetSection(void)
{
  const uint32_t section = player.position / 48U / TEST_DRUMS_SECTION_MS;
  return (section < TEST_DRUMS_SECTIONS ? section : TEST_DRUMS_SECTIONS - 1U) + 1U;
}

uint32_t TestDrums_GetLoops(void) { return player.loops; }
uint32_t TestDrums_GetOverflow(void) { return overflow; }
