/**
  ******************************************************************************
  * @file    drum_synth.h
  * @brief   Small synthesized drum kit: kick, snare, closed and open hi-hat
  *
  *          No samples, no tables, no queue: DrumSynth_NoteOn and DrumSynth_Mix
  *          must be called from ONE context (the render, PendSV). One voice per
  *          instrument: a new hit restarts it; the closed hat chokes the open one.
  *          Pure C, 48 kHz.
  ******************************************************************************
  */
#ifndef DRUM_SYNTH_H
#define DRUM_SYNTH_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* General MIDI note numbers; other notes are ignored */
#define DRUM_KICK        36U
#define DRUM_SNARE       38U
#define DRUM_HAT_CLOSED  42U
#define DRUM_HAT_OPEN    46U

void DrumSynth_Init(void);
void DrumSynth_NoteOn(uint8_t note, uint8_t velocity);
/* 1 while any instrument still sounds (a silent kit costs nothing in DrumSynth_Mix) */
uint32_t DrumSynth_IsActive(void);
/* Add the drums to interleaved stereo with saturation; level 1.0 is nominal */
void DrumSynth_Mix(int16_t *stereo, uint32_t frames, float level);

#ifdef __cplusplus
}
#endif

#endif /* DRUM_SYNTH_H */
