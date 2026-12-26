#include "midi_writer.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MIDI_PPQN        500u     /* with 120 BPM one tick is one millisecond */
#define MIDI_TEMPO_US    500000u  /* microseconds per quarter note at 120 BPM */
#define MIDI_PROGRAM     4u       /* Electric Piano 1 */
#define MIDI_CHANNELS    4u       /* channels 0..3 get the program: melody, harmony, bass, arpeggio */

typedef enum { EV_NOTE_ON, EV_NOTE_OFF, EV_MARKER } EventType;

typedef struct
{
    uint32_t time;
    EventType type;
    uint8_t channel;
    uint8_t note;
    uint8_t velocity;
    char *text;
} MidiEvent;

struct MidiWriter
{
    MidiEvent *events;
    size_t count;
    size_t capacity;
};

MidiWriter *Midi_Create(void)
{
    return (MidiWriter *)calloc(1, sizeof(MidiWriter));
}

void Midi_Free(MidiWriter *writer)
{
    if (writer == NULL) {
        return;
    }
    for (size_t i = 0; i < writer->count; i++) {
        free(writer->events[i].text);
    }
    free(writer->events);
    free(writer);
}

static MidiEvent *Append(MidiWriter *writer)
{
    if (writer->count == writer->capacity) {
        size_t capacity = (writer->capacity != 0) ? writer->capacity * 2 : 1024;
        MidiEvent *grown = (MidiEvent *)realloc(writer->events, capacity * sizeof(MidiEvent));

        if (grown == NULL) {
            return NULL;
        }
        writer->events = grown;
        writer->capacity = capacity;
    }
    MidiEvent *event = &writer->events[writer->count++];

    memset(event, 0, sizeof *event);
    return event;
}

void Midi_NoteOn(MidiWriter *writer, uint32_t time_ms, uint8_t channel, uint8_t note, uint8_t velocity)
{
    MidiEvent *event = Append(writer);

    if (event != NULL) {
        event->time = time_ms;
        event->type = EV_NOTE_ON;
        event->channel = channel;
        event->note = note;
        event->velocity = velocity;
    }
}

void Midi_NoteOff(MidiWriter *writer, uint32_t time_ms, uint8_t channel, uint8_t note)
{
    MidiEvent *event = Append(writer);

    if (event != NULL) {
        event->time = time_ms;
        event->type = EV_NOTE_OFF;
        event->channel = channel;
        event->note = note;
    }
}

void Midi_Marker(MidiWriter *writer, uint32_t time_ms, const char *text)
{
    MidiEvent *event = Append(writer);

    if (event != NULL) {
        event->time = time_ms;
        event->type = EV_MARKER;
        event->text = (char *)malloc(strlen(text) + 1);
        if (event->text != NULL) {
            strcpy(event->text, text);
        }
    }
}

/* Bytes of the track are collected in memory because the chunk length goes first */
typedef struct
{
    uint8_t *data;
    size_t size;
    size_t capacity;
    int failed;
} Buffer;

static void Put(Buffer *buffer, uint8_t byte)
{
    if (buffer->size == buffer->capacity) {
        size_t capacity = (buffer->capacity != 0) ? buffer->capacity * 2 : 4096;
        uint8_t *grown = (uint8_t *)realloc(buffer->data, capacity);

        if (grown == NULL) {
            buffer->failed = 1;
            return;
        }
        buffer->data = grown;
        buffer->capacity = capacity;
    }
    buffer->data[buffer->size++] = byte;
}

static void PutVlq(Buffer *buffer, uint32_t value)
{
    uint8_t bytes[5];
    int n = 0;

    bytes[n++] = (uint8_t)(value & 0x7Fu);
    while ((value >>= 7) != 0u) {
        bytes[n++] = (uint8_t)((value & 0x7Fu) | 0x80u);
    }
    while (n > 0) {
        Put(buffer, bytes[--n]);
    }
}

static void PutMeta(Buffer *buffer, uint32_t delta, uint8_t type, const char *text, size_t length)
{
    PutVlq(buffer, delta);
    Put(buffer, 0xFF);
    Put(buffer, type);
    PutVlq(buffer, (uint32_t)length);
    for (size_t i = 0; i < length; i++) {
        Put(buffer, (uint8_t)text[i]);
    }
}

int Midi_Save(MidiWriter *writer, const char *path, uint32_t end_ms, const char *track_name)
{
    Buffer track = {0};
    uint32_t previous = 0;

    MidiEvent *sorted = (MidiEvent *)malloc((writer->count + 1) * sizeof(MidiEvent));

    if (sorted == NULL) {
        return 1;
    }
    memcpy(sorted, writer->events, writer->count * sizeof(MidiEvent));
    /* Insertion sort is stable (equal times keep their order) and fast enough,
       because the events arrive almost sorted */
    for (size_t i = 1; i < writer->count; i++) {
        MidiEvent key = sorted[i];
        size_t j = i;

        while ((j > 0) && (sorted[j - 1].time > key.time)) {
            sorted[j] = sorted[j - 1];
            j--;
        }
        sorted[j] = key;
    }

    PutMeta(&track, 0, 0x03, track_name, strlen(track_name));
    PutVlq(&track, 0);  /* tempo: 120 BPM */
    Put(&track, 0xFF);
    Put(&track, 0x51);
    Put(&track, 0x03);
    Put(&track, (uint8_t)(MIDI_TEMPO_US >> 16));
    Put(&track, (uint8_t)(MIDI_TEMPO_US >> 8));
    Put(&track, (uint8_t)MIDI_TEMPO_US);
    for (uint8_t channel = 0; channel < MIDI_CHANNELS; channel++) {
        PutVlq(&track, 0);  /* program */
        Put(&track, (uint8_t)(0xC0u | channel));
        Put(&track, MIDI_PROGRAM);
    }
    PutVlq(&track, 0);  /* channel 4: Violin */
    Put(&track, 0xC4u);
    Put(&track, 40u);

    for (size_t i = 0; i < writer->count; i++) {
        const MidiEvent *event = &sorted[i];

        if (event->type == EV_MARKER) {
            const char *text = (event->text != NULL) ? event->text : "";

            PutMeta(&track, event->time - previous, 0x06, text, strlen(text));
        } else {
            PutVlq(&track, event->time - previous);
            Put(&track, (uint8_t)(((event->type == EV_NOTE_ON) ? 0x90u : 0x80u) | (event->channel & 0x0Fu)));
            Put(&track, event->note & 0x7Fu);
            Put(&track, (event->type == EV_NOTE_ON) ? (event->velocity & 0x7Fu) : 0x40u);
        }
        previous = event->time;
    }
    if (end_ms < previous) {
        end_ms = previous;
    }
    PutVlq(&track, end_ms - previous);
    Put(&track, 0xFF);
    Put(&track, 0x2F);
    Put(&track, 0x00);
    free(sorted);

    if (track.failed) {
        free(track.data);
        return 1;
    }

    FILE *file = fopen(path, "wb");

    if (file == NULL) {
        free(track.data);
        return 1;
    }
    const uint8_t header[14] = {
        'M', 'T', 'h', 'd', 0, 0, 0, 6,
        0, 0,                                        /* format 0 */
        0, 1,                                        /* one track */
        (uint8_t)(MIDI_PPQN >> 8), (uint8_t)MIDI_PPQN
    };
    const uint8_t chunk[8] = {
        'M', 'T', 'r', 'k',
        (uint8_t)(track.size >> 24), (uint8_t)(track.size >> 16),
        (uint8_t)(track.size >> 8), (uint8_t)track.size
    };
    int ok = (fwrite(header, 1, sizeof header, file) == sizeof header) &&
             (fwrite(chunk, 1, sizeof chunk, file) == sizeof chunk) &&
             (fwrite(track.data, 1, track.size, file) == track.size);

    ok = (fclose(file) == 0) && ok;
    free(track.data);
    return ok ? 0 : 1;
}
