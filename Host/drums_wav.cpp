/* purrtune_drums_wav out.wav: one pass of the drum test pattern, rendered as in the firmware */
#include <cstdio>
#include <cstdint>
#include <cstdlib>
#include <vector>
#include "synth_adapter.h"
#include "test_drums.h"

int main(int argc, char **argv)
{
  if (argc < 2) { std::puts("usage: purrtune_drums_wav out.wav"); return 1; }
  const TestDrums_Sink sink = {Synth_NoteOn, Synth_NoteOff, Synth_ViolinNoteOn, Synth_ViolinNoteOff,
                               Synth_DrumNoteOn, Synth_AllNotesOff};
  Synth_Init();
  TestDrums_Init(&sink);
  std::vector<int16_t> pcm;
  int peak = 0, clipped = 0;
  for (uint32_t f = 0; f < TEST_DRUMS_LOOP_MS * 48U; f += 128U)
  {
    int16_t block[256];
    TestDrums_Update(128U);
    Synth_Render(block, 128U);
    for (int16_t s : block)
    {
      const int a = std::abs((int)s);
      if (a > peak) peak = a;
      if (a >= 32767) clipped++;
      pcm.push_back(s);
    }
  }
  FILE *out = std::fopen(argv[1], "wb");
  if (out == nullptr) return 1;
  const uint32_t data = (uint32_t)(pcm.size() * 2U);
  auto u32 = [out](uint32_t v) { std::fwrite(&v, 4, 1, out); };
  auto u16 = [out](uint16_t v) { std::fwrite(&v, 2, 1, out); };
  std::fputs("RIFF", out); u32(36U + data); std::fputs("WAVEfmt ", out);
  u32(16U); u16(1U); u16(2U); u32(48000U); u32(192000U); u16(4U); u16(16U);
  std::fputs("data", out); u32(data);
  std::fwrite(pcm.data(), 2, pcm.size(), out);
  std::fclose(out);
  std::printf("peak=%d clipped=%d dropped=%u overflow=%u\n", peak, clipped,
              (unsigned)Synth_GetDroppedEvents(), (unsigned)TestDrums_GetOverflow());
  return 0;
}
