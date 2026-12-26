/**
  ******************************************************************************
  * @file    synth_adapter.cpp
  * @brief   Adapter to the E-Piano engine from PurrMidi, see synth_adapter.h
  ******************************************************************************
  */
#include <atomic>
#include <cmath>
#include <cstring>

#include "synth_adapter.h"
#include "epiano_synth.h"
#include "synth_common.h"
#if SYNTH_VIOLIN_ENABLE
#include "violin_synth.h"
#endif

#if SYNTH_DRUMS_ENABLE
#include "drum_synth.h"
#endif

#if SYNTH_REVERB_ENABLE
#include "reverb.h"
#endif

namespace {

constexpr uint8_t kCcVolume = 7U;
constexpr uint8_t kCcAllNotesOff = 123U;

uint32_t (*g_clock)(void) = nullptr;
uint32_t g_block_budget = 0U;   /* CPU cycles in a block of 128 frames; 0: no clock */

inline uint32_t Clock() { return (g_clock != nullptr) ? g_clock() : 0U; }

#if SYNTH_REVERB_ENABLE
/* The values of PurrMidi (Engine/synth/synth_engine.h): the guard switches the effect off when the engine alone
 * takes more than 70% of the block for 2 blocks in a row, and back on after 128 blocks (0.34 s) below 55%. */
#ifndef SYNTH_REVERB_SHED_PCT
#define SYNTH_REVERB_SHED_PCT 70
#endif
#ifndef SYNTH_REVERB_RESTORE_PCT
#define SYNTH_REVERB_RESTORE_PCT 55
#endif
#ifndef SYNTH_REVERB_RESTORE_BLOCKS
#define SYNTH_REVERB_RESTORE_BLOCKS 128
#endif
#ifndef SYNTH_REVERB_MAX_WET
#define SYNTH_REVERB_MAX_WET 0.8f
#endif

synth::Reverb g_reverb;
synth::ReverbLoadGuard g_guard{SYNTH_REVERB_SHED_PCT, SYNTH_REVERB_RESTORE_PCT, 2U, SYNTH_REVERB_RESTORE_BLOCKS};
volatile uint8_t g_level = 0U;
volatile uint8_t g_shed = 0U;
/* Written in the render context, read by the main loop: plain 32-bit values */
volatile uint32_t g_blocks = 0U;
volatile uint32_t g_max_cycles = 0U;
volatile uint32_t g_shed_blocks = 0U;
uint64_t g_sum_cycles = 0U;

/* Level 0..127 -> gain of the wet signal: MAX * n^1.25 (n^1.25 = n * sqrt(sqrt(n)), the same curve as PurrMidi) */
float LevelToWet(uint8_t level)
{
  if (level == 0U)
  {
    return 0.0f;
  }
  const float n = (float)level * (1.0f / 127.0f);
  return SYNTH_REVERB_MAX_WET * n * std::sqrt(std::sqrt(n));
}
#endif

}  // namespace

extern "C" {

void Synth_SetClock(uint32_t (*cycles)(void), uint32_t block_budget_cycles)
{
  g_clock = cycles;
  g_block_budget = block_budget_cycles;
}

void Synth_Init(void)
{
  synth::EnableFlushToZero();
  EPianoSynth_Init();
#if SYNTH_VIOLIN_ENABLE
  ViolinSynth_Init();
#endif
#if SYNTH_DRUMS_ENABLE
  DrumSynth_Init();
#endif
  Synth_SetVolume(SYNTH_DEFAULT_VOLUME);
#if SYNTH_REVERB_ENABLE
  g_reverb.Init();
  g_guard.Reset();
  g_level = (uint8_t)SYNTH_REVERB_DEFAULT_LEVEL;
  g_shed = 0U;
  g_blocks = 0U;
  g_max_cycles = 0U;
  g_shed_blocks = 0U;
  g_sum_cycles = 0U;
#endif
}

void Synth_SetVolume(uint8_t value)
{
  EPianoSynth_ControlChange(kCcVolume, (value > 127U) ? 127U : value);
}

void Synth_SetReverb(uint8_t level)
{
#if SYNTH_REVERB_ENABLE
  g_level = (level > 127U) ? 127U : level;
#else
  (void)level;
#endif
}

void Synth_NoteOn(uint8_t note, uint8_t velocity)
{
  EPianoSynth_NoteOn(note, velocity);
}

void Synth_NoteOff(uint8_t note)
{
  EPianoSynth_NoteOff(note);
}

void Synth_ViolinNoteOn(uint8_t note, uint8_t velocity)
{
#if SYNTH_VIOLIN_ENABLE
  ViolinSynth_NoteOn(note, velocity);
#else
  (void)note;
  (void)velocity;
#endif
}

void Synth_ViolinNoteOff(uint8_t note)
{
#if SYNTH_VIOLIN_ENABLE
  ViolinSynth_NoteOff(note);
#else
  (void)note;
#endif
}

void Synth_DrumNoteOn(uint8_t note, uint8_t velocity)
{
#if SYNTH_DRUMS_ENABLE
  DrumSynth_NoteOn(note, velocity);
#else
  (void)note;
  (void)velocity;
#endif
}

void Synth_SetViolinLead(uint8_t violin)
{
  EPianoSynth_SetVoiceLimit((violin != 0U) ? SYNTH_VIOLIN_EPIANO_VOICES : 0xFFFFFFFFU);
}

void Synth_AllNotesOff(void)
{
#if SYNTH_VIOLIN_ENABLE
  ViolinSynth_ControlChange(120U, 0U);   /* All Sound Off: the string dies in 20 ms */
#endif
  EPianoSynth_ControlChange(kCcAllNotesOff, 0U);
}

void Synth_Render(int16_t *stereo, uint32_t frames)
{
  /* The flag lives in the FPU state of the context that renders (PendSV), so it is set
   * for every block, as PurrMidi does: the fading tails of the voices would otherwise
   * slow the FPU down a lot (denormals). */
  synth::EnableFlushToZero();
#if SYNTH_REVERB_ENABLE
  /* The guard looks at the time of the engine alone, so that the effect does not rock its own decision */
  const uint32_t t0 = Clock();
  EPianoSynth_FillStereoBuffer(stereo, frames);
#if SYNTH_VIOLIN_ENABLE
  ViolinSynth_Mix(stereo, frames, SYNTH_VIOLIN_LEVEL);
#endif
#if SYNTH_DRUMS_ENABLE
  DrumSynth_Mix(stereo, frames, SYNTH_DRUMS_LEVEL);
#endif
  const uint32_t engine_cycles = Clock() - t0;
  const uint32_t budget = (uint32_t)(((uint64_t)g_block_budget * frames) / 128U);
  const bool allowed = g_guard.Update(engine_cycles, budget);
  g_shed = allowed ? 0U : 1U;

  const uint8_t level = g_level;
  const uint32_t t1 = Clock();
  g_reverb.Process(stereo, frames, allowed ? LevelToWet(level) : 0.0f);
  const uint32_t reverb_cycles = Clock() - t1;
  if (level != 0U)
  {
    g_blocks = g_blocks + 1U;
    if (!allowed)
    {
      g_shed_blocks = g_shed_blocks + 1U;
    }
    else
    {
      g_sum_cycles += reverb_cycles;
      if (reverb_cycles > g_max_cycles)
      {
        g_max_cycles = reverb_cycles;
      }
    }
  }
#else
  EPianoSynth_FillStereoBuffer(stereo, frames);
#if SYNTH_VIOLIN_ENABLE
  ViolinSynth_Mix(stereo, frames, SYNTH_VIOLIN_LEVEL);
#endif
#if SYNTH_DRUMS_ENABLE
  DrumSynth_Mix(stereo, frames, SYNTH_DRUMS_LEVEL);
#endif
#endif
}

void Synth_GetReverbStats(Synth_ReverbStats *out)
{
  std::memset(out, 0, sizeof *out);
#if SYNTH_REVERB_ENABLE
  uint32_t blocks;
  uint32_t shed_blocks;
  uint32_t max_cycles;
  uint64_t sum;

  /* The render (PendSV) preempts the caller and never the other way round; a 64-bit sum is read in two
   * parts, so the read is repeated if a block was processed meanwhile. */
  do
  {
    blocks = g_blocks;
    shed_blocks = g_shed_blocks;
    max_cycles = g_max_cycles;
    sum = g_sum_cycles;
  } while (blocks != g_blocks);

  out->enabled = 1U;
  out->level = g_level;
  out->shed = g_shed;
  out->blocks = blocks;
  out->max_cycles = max_cycles;
  out->shed_blocks = shed_blocks;
  const uint32_t counted = blocks - shed_blocks;   /* blocks where the reverb really ran */
  out->avg_cycles = (counted != 0U) ? (uint32_t)(sum / counted) : 0U;
#endif
}

uint32_t Synth_GetDroppedEvents(void)
{
#if SYNTH_VIOLIN_ENABLE
  return EPianoSynth_GetDroppedEventCount() + ViolinSynth_GetDroppedEventsCount();
#else
  return EPianoSynth_GetDroppedEventCount();
#endif
}

uint32_t Synth_GetActiveVoices(void)
{
  return EPianoSynth_GetActiveVoiceCount();
}

}  // extern "C"
