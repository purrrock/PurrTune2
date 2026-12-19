/**
  ******************************************************************************
  * @file    synth_adapter.cpp
  * @brief   Adapter to the E-Piano engine from PurrMidi, see synth_adapter.h
  ******************************************************************************
  */
#include "synth_adapter.h"
#include "epiano_synth.h"
#include "synth_common.h"

namespace {
constexpr uint8_t kCcVolume = 7U;
constexpr uint8_t kCcAllNotesOff = 123U;
}

extern "C" {

void Synth_Init(void)
{
  synth::EnableFlushToZero();
  EPianoSynth_Init();
  Synth_SetVolume(SYNTH_DEFAULT_VOLUME);
}

void Synth_SetVolume(uint8_t value)
{
  EPianoSynth_ControlChange(kCcVolume, (value > 127U) ? 127U : value);
}

void Synth_NoteOn(uint8_t note, uint8_t velocity)
{
  EPianoSynth_NoteOn(note, velocity);
}

void Synth_NoteOff(uint8_t note)
{
  EPianoSynth_NoteOff(note);
}

void Synth_AllNotesOff(void)
{
  EPianoSynth_ControlChange(kCcAllNotesOff, 0U);
}

void Synth_Render(int16_t *stereo, uint32_t frames)
{
  /* The flag lives in the FPU state of the context that renders (PendSV), so it is set
   * for every block, as PurrMidi does: the fading tails of the voices would otherwise
   * slow the FPU down a lot (denormals). */
  synth::EnableFlushToZero();
  EPianoSynth_FillStereoBuffer(stereo, frames);
}

uint32_t Synth_GetDroppedEvents(void)
{
  return EPianoSynth_GetDroppedEventCount();
}

uint32_t Synth_GetActiveVoices(void)
{
  return EPianoSynth_GetActiveVoiceCount();
}

}  // extern "C"
