/**
 * midi_writer.h - Standard MIDI File (format 0) writer for the PC program.
 *
 * One tick is one millisecond (500 ticks per quarter note at 120 BPM), so the
 * file has exactly the timing the sequencer produced, including ritardandi.
 */
#ifndef MIDI_WRITER_H
#define MIDI_WRITER_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct MidiWriter MidiWriter;

MidiWriter *Midi_Create(void);
void Midi_Free(MidiWriter *writer);

/* channel 0..15: every part of the music has its own, so a sequencer shows the parts as separate lanes */
void Midi_NoteOn(MidiWriter *writer, uint32_t time_ms, uint8_t channel, uint8_t note, uint8_t velocity);
void Midi_NoteOff(MidiWriter *writer, uint32_t time_ms, uint8_t channel, uint8_t note);

/* A marker shown by sequencers at the given time, for example "bar 5" */
void Midi_Marker(MidiWriter *writer, uint32_t time_ms, const char *text);

/* Writes the file; end_ms is the time of the end-of-track event. Returns 0 on success. */
int Midi_Save(MidiWriter *writer, const char *path, uint32_t end_ms, const char *track_name);

#ifdef __cplusplus
}
#endif

#endif /* MIDI_WRITER_H */
