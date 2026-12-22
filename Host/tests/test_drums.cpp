/* The drum kit and its test pattern */
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include "check.h"
#include "drum_synth.h"
#include "synth_adapter.h"
#include "test_drums.h"

static int Peak(const int16_t *b, int n)
{
  int p = 0;
  for (int i = 0; i < n; i++) p = std::max(p, std::abs((int)b[i]));
  return p;
}

int main()
{
  const uint8_t kit[] = {DRUM_KICK, DRUM_SNARE, DRUM_HAT_CLOSED, DRUM_HAT_OPEN};
  static int16_t buf[2 * 48000];

  for (uint8_t note : kit)
  {
    DrumSynth_Init();
    std::memset(buf, 0, sizeof buf);
    DrumSynth_NoteOn(note, 127);
    DrumSynth_Mix(buf, 48000, 1.0f);
    CHECK(Peak(buf, 9600) > 1000);                  /* audible */
    CHECK(Peak(buf, 9600) < 20000);                 /* headroom */
    CHECK(Peak(buf + 2 * 43200, 9600) == 0);        /* dies away */
    CHECK(DrumSynth_IsActive() == 0U);              /* and costs nothing afterwards */
  }

  /* A silent kit leaves the buffer untouched */
  {
    DrumSynth_Init();
    for (int i = 0; i < 256; i++) buf[i] = (int16_t)(i - 100);
    DrumSynth_Mix(buf, 128, 1.0f);
    for (int i = 0; i < 256; i++) CHECK(buf[i] == (int16_t)(i - 100));
  }

  /* Ensemble limits of this build: 4 E-Piano voices, 2 new notes per block */
  {
    int16_t blk[256];
    Synth_Init();
    for (uint8_t n = 0; n < 4; n++) Synth_NoteOn((uint8_t)(48 + n), 80);
    Synth_Render(blk, 128);
    CHECK(Synth_GetActiveVoices() == 2U);
    Synth_Render(blk, 128);
    CHECK(Synth_GetActiveVoices() == 4U);
    for (uint8_t n = 0; n < 4; n++) Synth_NoteOn((uint8_t)(60 + n), 80);   /* a second chord over the first */
    for (int b = 0; b < 4; b++)
    {
      Synth_Render(blk, 128);
      CHECK(Synth_GetActiveVoices() <= 4U);
    }
    CHECK(Synth_GetDroppedEvents() == 0U);
  }

  const TestDrums_Sink sink = {Synth_NoteOn, Synth_NoteOff, Synth_ViolinNoteOn, Synth_ViolinNoteOff,
                               Synth_DrumNoteOn, Synth_AllNotesOff};
  Synth_Init();
  TestDrums_Init(&sink);
  CHECK(TestDrums_GetOverflow() == 0U);
  int clipped = 0;
  uint32_t seen = 0U;
  uint32_t most_voices = 0U;
  for (uint32_t f = 0; f < 2U * TEST_DRUMS_LOOP_MS * 48U; f += 128U)
  {
    int16_t block[256];
    TestDrums_Update(128U);
    Synth_Render(block, 128U);
    seen |= 1U << TestDrums_GetSection();
    most_voices = std::max(most_voices, Synth_GetActiveVoices());
    if (Peak(block, 256) >= 32767) clipped++;
  }
  CHECK(clipped == 0);
  CHECK(most_voices == 4U);                          /* the limit is reached and never exceeded */
  CHECK(seen == 0x7EU);
  CHECK(TestDrums_GetLoops() >= 1U);
  CHECK(Synth_GetDroppedEvents() == 0U);
  return purrmidi_test::Finish("test_drums");
}
