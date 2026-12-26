/**
  ******************************************************************************
  * @file    synth_adapter.h
  * @brief   One interface to the sound engine (E-Piano now)
  *
  *          The composer and the sequencer know only these functions, so the
  *          engine can be replaced (step G) without touching them.
  *
  *          Contexts: Synth_Init, Synth_NoteOn, Synth_NoteOff and
  *          Synth_AllNotesOff are called from ONE context (the events go to the
  *          engine through a lock-free queue made for a single producer).
  *          Synth_Render is called from PendSV (see audio.h).
  ******************************************************************************
  */
#ifndef SYNTH_ADAPTER_H
#define SYNTH_ADAPTER_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Output level after Synth_Init, as MIDI CC 7 (0..127, linear: 48 is 0.38, -8.4 dB). Chosen so that the loud
 * chord of the test melody (4 notes, velocity 100: 1.17 of the full scale before the limiter at full volume)
 * stays below the knee of the soft limiter (0.6) and is not distorted by it, see Plan.md, step B3. */
#define SYNTH_DEFAULT_VOLUME  48U

/* Reverb (step B5), from PurrMidi (Synth/PurrMidi/reverb.h). Built in only with SYNTH_REVERB_ENABLE=1 (CMake option
 * PURRTUNE_REVERB): it takes 38 KB of RAM and a third of the time of a block (87k of 267k cycles, step B5), so it
 * is off in the firmware by decision. Without it all the reverb functions do nothing.
 * Level 0..127 is the MIDI CC 91 curve of PurrMidi: wet gain = 0.8 * (level / 127) ^ 1.25; 0 switches the effect
 * off (the output is the same, bit by bit, as without it). */
#ifndef SYNTH_REVERB_ENABLE
#define SYNTH_REVERB_ENABLE  0
#endif
#ifndef SYNTH_REVERB_DEFAULT_LEVEL
#define SYNTH_REVERB_DEFAULT_LEVEL  20U   /* "a little" (PurrMidi default) */
#endif

/* Violin for the melody (Synth/Violin), mixed over the E-Piano. Built in only with SYNTH_VIOLIN_ENABLE=1
 * (audio source 4, the measurement melody); without it these functions do nothing. */
#ifndef SYNTH_VIOLIN_ENABLE
#define SYNTH_VIOLIN_ENABLE  0
#endif
/* Level of the violin in the mix: about the loudness of the E-Piano melody at SYNTH_DEFAULT_VOLUME */
#ifndef SYNTH_VIOLIN_EPIANO_VOICES
#define SYNTH_VIOLIN_EPIANO_VOICES  4U
#endif
#ifndef SYNTH_VIOLIN_LEVEL
#define SYNTH_VIOLIN_LEVEL  0.36f
#endif

/* Synthesized drums (Synth/Drums), mixed over everything else. Built in only with SYNTH_DRUMS_ENABLE=1
 * (audio source 5); without it Synth_DrumNoteOn does nothing. */
#ifndef SYNTH_DRUMS_ENABLE
#define SYNTH_DRUMS_ENABLE  0
#endif
#ifndef SYNTH_DRUMS_LEVEL
#define SYNTH_DRUMS_LEVEL  0.64f
#endif

typedef struct
{
  uint8_t enabled;          /* the reverb is built in */
  uint8_t level;            /* 0..127 */
  uint8_t shed;             /* the load guard has switched the effect off now */
  uint32_t blocks;          /* blocks processed by the reverb (level > 0) */
  uint32_t max_cycles;      /* longest reverb time in a block, CPU cycles (needs Synth_SetClock) */
  uint32_t avg_cycles;      /* average reverb time in a block */
  uint32_t shed_blocks;     /* blocks where the guard kept the effect off */
} Synth_ReverbStats;

/* Clock for the reverb load guard and the statistics: a free-running CPU cycle counter and the cycles of
 * one block of 128 frames. Without it the guard never switches the reverb off. */
void Synth_SetClock(uint32_t (*cycles)(void), uint32_t block_budget_cycles);

/* Reverb depth 0..127, from the context of the notes. Does nothing without SYNTH_REVERB_ENABLE. */
void Synth_SetReverb(uint8_t level);

void Synth_GetReverbStats(Synth_ReverbStats *out);

/* Start the engine at SYNTH_DEFAULT_VOLUME; nothing sounds. Call before the audio starts. */
void Synth_Init(void);

/* velocity 1..127; velocity 0 is a note off */
void Synth_NoteOn(uint8_t note, uint8_t velocity);
void Synth_NoteOff(uint8_t note);

/* Output level, MIDI CC 7: 0..127 (127 is full level, which is 2.6 times louder than the default) */
void Synth_SetVolume(uint8_t value);

/* The violin: one voice. A new note over a sounding one, or within VIOLIN_HOLD_MS (160 ms) of its note off, is
 * legato; after a longer pause it is a new bow stroke. Same context as Synth_NoteOn. */
void Synth_ViolinNoteOn(uint8_t note, uint8_t velocity);
void Synth_ViolinNoteOff(uint8_t note);

/* A drum hit (General MIDI note, see drum_synth.h). From the RENDER context only: the drums have no queue. */
void Synth_DrumNoteOn(uint8_t note, uint8_t velocity);

/* The violin leads (1) or not (0): under the violin the E-Piano takes new notes with SYNTH_VIOLIN_EPIANO_VOICES
 * voices only, which keeps the block inside the time budget (measured with 4, Logs/G3.log). RENDER context. */
void Synth_SetViolinLead(uint8_t violin);

/* Release every note (MIDI All Notes Off): the notes fade out with their release, no click */
void Synth_AllNotesOff(void);

/* Audio render callback (Audio_RenderFn): `frames` frames of interleaved L, R 16-bit samples */
void Synth_Render(int16_t *stereo, uint32_t frames);

/* Diagnostics: events lost because the queue was full; voices that sound now */
uint32_t Synth_GetDroppedEvents(void);
uint32_t Synth_GetActiveVoices(void);

#ifdef __cplusplus
}
#endif

#endif /* SYNTH_ADAPTER_H */
