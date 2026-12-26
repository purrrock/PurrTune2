/**
 * purrtune_host.c - runs the composer and the sequencer on the PC.
 *
 * The same sources as in the firmware are used; time is a virtual clock that
 * runs faster than real time (or at real speed with --realtime). The result is
 * a text log of what is played and, optionally, a MIDI file.
 */
#define _POSIX_C_SOURCE 200809L

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
#else
#include <time.h>
#endif

#include "composer.h"
#include "midi_writer.h"
#include "music_log.h"
#include "sequencer.h"
#include "voice_manager.h"

typedef struct
{
    uint32_t max_bars;
    int show_notes;
    int quiet;
    int harmony;
    int bass;
    int arpeggio;
    int violin;
    int drums;
    MidiWriter *midi;
    int stopped;
    uint32_t stop_time;
} Context;

static void OnBar(void *ctx, uint32_t bar, const Composer_BarInfo *info)
{
    Context *c = (Context *)ctx;
    char line[MUSIC_LOG_LINE_MAX];

    if (bar > c->max_bars) {
        c->stopped = 1;
        return;
    }
    (void)MusicLog_FormatBar(line, sizeof line, bar, info);
    if (!c->quiet) {
        puts(line);
    }
}

static void OnEvent(void *ctx, const Sequencer_EventInfo *info)
{
    Context *c = (Context *)ctx;
    char line[MUSIC_LOG_LINE_MAX];

    if (c->stopped) {
        if (c->stop_time == 0) {
            c->stop_time = info->time;
        }
        return;
    }
    if (c->midi != NULL && info->step == 0) {
        char marker[24];

        (void)snprintf(marker, sizeof marker, "bar %lu", (unsigned long)info->bar);
        Midi_Marker(c->midi, info->time, marker);
    }
    (void)MusicLog_FormatEvent(line, sizeof line, info);
    if (!c->quiet) {
        puts(line);
    }
}

/* The clock of the note_on/off callbacks is the clock of the main loop */
static uint32_t now_ms;

/* Every part has its own MIDI channel: the melody 0, the harmony 1, the bass 2, the arpeggio 3 */
static uint8_t ChannelOf(uint8_t part)
{
    if (part == SEQ_PART_BASS) {
        return 2u;
    }
    if (part == SEQ_PART_ARPEGGIO) {
        return 3u;
    }
    return (part == SEQ_PART_HARMONY) ? 1u : 0u;
}

static const char *PartName(uint8_t part)
{
    if (part == SEQ_PART_BASS) {
        return "bass";
    }
    if (part == SEQ_PART_ARPEGGIO) {
        return "arp";
    }
    return (part == SEQ_PART_HARMONY) ? "harm" : "melo";
}

static void OnNoteOn(void *ctx, uint8_t part, uint8_t note, uint8_t velocity)
{
    Context *c = (Context *)ctx;
    char name[5];

    if (c->stopped) {
        return;
    }
    if (c->show_notes && !c->quiet) {
        printf("[%3lu.%03lu]            on  %-3s v%u  %s\n", (unsigned long)(now_ms / 1000u),
               (unsigned long)(now_ms % 1000u), MusicLog_NoteName(note, name), (unsigned)velocity, PartName(part));
    }
    if (c->midi != NULL) {
        Midi_NoteOn(c->midi, now_ms, ChannelOf(part), note, velocity);
    }
}

static void OnNoteOff(void *ctx, uint8_t part, uint8_t note)
{
    Context *c = (Context *)ctx;
    char name[5];

    if (c->show_notes && !c->quiet) {
        printf("[%3lu.%03lu]            off %-3s      %s\n", (unsigned long)(now_ms / 1000u),
               (unsigned long)(now_ms % 1000u), MusicLog_NoteName(note, name), PartName(part));
    }
    if (c->midi != NULL) {
        Midi_NoteOff(c->midi, now_ms, ChannelOf(part), note);
    }
}

/* The violin is on channel 4, the drums on channel 9 (the drum channel of General MIDI) */
static void OnViolinOn(void *ctx, uint8_t note, uint8_t velocity)
{
    Context *c = (Context *)ctx;

    if (!c->stopped && c->midi != NULL) {
        Midi_NoteOn(c->midi, now_ms, 4u, note, velocity);
    }
}

static void OnViolinOff(void *ctx, uint8_t note)
{
    Context *c = (Context *)ctx;

    if (c->midi != NULL) {
        Midi_NoteOff(c->midi, now_ms, 4u, note);
    }
}

static void OnDrum(void *ctx, uint8_t note, uint8_t velocity)
{
    Context *c = (Context *)ctx;

    if (!c->stopped && c->midi != NULL) {
        Midi_NoteOn(c->midi, now_ms, 9u, note, velocity);
        Midi_NoteOff(c->midi, now_ms + 50u, 9u, note);
    }
}

static void OnHarmony(void *ctx, const Sequencer_HarmonyInfo *info)
{
    Context *c = (Context *)ctx;
    char line[MUSIC_LOG_LINE_MAX];

    if (c->stopped) {
        return;
    }
    (void)MusicLog_FormatHarmony(line, sizeof line, info);
    if (!c->quiet) {
        puts(line);
    }
}

static void OnBass(void *ctx, const Sequencer_BassInfo *info)
{
    Context *c = (Context *)ctx;
    char line[MUSIC_LOG_LINE_MAX];

    if (c->stopped) {
        return;
    }
    (void)MusicLog_FormatBass(line, sizeof line, info);
    if (!c->quiet) {
        puts(line);
    }
}

static void OnArpeggio(void *ctx, const Sequencer_ArpeggioInfo *info)
{
    Context *c = (Context *)ctx;
    char line[MUSIC_LOG_LINE_MAX];

    if (c->stopped) {
        return;
    }
    (void)MusicLog_FormatArpeggio(line, sizeof line, info);
    if (!c->quiet) {
        puts(line);
    }
}

static void SleepOneMs(void)
{
#ifdef _WIN32
    Sleep(1);
#else
    struct timespec ts = {0, 1000000L};

    nanosleep(&ts, NULL);
#endif
}

static void Usage(const char *program)
{
    fprintf(stderr,
            "Usage: %s [--seed N] [--bars N] [--midi FILE] [--notes] [--quiet] [--realtime] [--no-harmony] [--no-bass] [--arpeggio 0|1|2] [--no-violin] [--no-drums] [--infinite]\n"
            "  --seed N     composer seed, decimal or 0x..., default 0x%08X\n"
            "  --bars N     number of bars to play, default 64\n"
            "  --midi FILE  write a Standard MIDI File (1 tick = 1 ms)\n"
            "  --notes      also print every note on / note off\n"
            "  --quiet      no text output (useful with --midi)\n"
            "  --realtime   run at real speed instead of as fast as possible\n"
            "  --no-harmony no chords under the melody (by default they are played)\n"
            "  --no-bass    no bass line (by default it is played)\n"
            "  --arpeggio N arpeggio density: 0 off, 1 sparse, 2 normal (default)\n"
            "  --no-violin  the E-Piano leads every composition\n"
            "  --no-drums   no drum part\n"
            "  --infinite   continuous music with modulations (by default separate compositions)\n",
            program, (unsigned)COMPOSER_SEED);
}

int main(int argc, char **argv)
{
    uint32_t seed = COMPOSER_SEED;
    const char *midi_path = NULL;
    int realtime = 0;
    int infinite = 0;
    Context context;

    memset(&context, 0, sizeof context);
    context.harmony = 1;
    context.bass = 1;
    context.arpeggio = 2;
    context.violin = 1;
    context.drums = 1;
    context.max_bars = 64;

    for (int i = 1; i < argc; i++) {
        if ((strcmp(argv[i], "--seed") == 0) && (i + 1 < argc)) {
            seed = (uint32_t)strtoul(argv[++i], NULL, 0);
        } else if ((strcmp(argv[i], "--bars") == 0) && (i + 1 < argc)) {
            context.max_bars = (uint32_t)strtoul(argv[++i], NULL, 0);
        } else if ((strcmp(argv[i], "--midi") == 0) && (i + 1 < argc)) {
            midi_path = argv[++i];
        } else if (strcmp(argv[i], "--infinite") == 0) {
            infinite = 1;
        } else if (strcmp(argv[i], "--notes") == 0) {
            context.show_notes = 1;
        } else if (strcmp(argv[i], "--no-harmony") == 0) {
            context.harmony = 0;
        } else if (strcmp(argv[i], "--no-bass") == 0) {
            context.bass = 0;
        } else if ((strcmp(argv[i], "--arpeggio") == 0) && (i + 1 < argc)) {
            context.arpeggio = (int)strtoul(argv[++i], NULL, 0);
        } else if (strcmp(argv[i], "--no-violin") == 0) {
            context.violin = 0;
        } else if (strcmp(argv[i], "--no-drums") == 0) {
            context.drums = 0;
        } else if (strcmp(argv[i], "--quiet") == 0) {
            context.quiet = 1;
        } else if (strcmp(argv[i], "--realtime") == 0) {
            realtime = 1;
        } else {
            Usage(argv[0]);
            return 2;
        }
    }
    if (midi_path != NULL) {
        context.midi = Midi_Create();
        if (context.midi == NULL) {
            fprintf(stderr, "out of memory\n");
            return 1;
        }
    }

    Sequencer_Sink sink = {OnBar, OnEvent, NULL, NULL, &context, OnHarmony, OnNoteOn, OnNoteOff, OnBass, OnArpeggio,
                           NULL, NULL, OnDrum};
    if (context.violin) {
        sink.violin_on = OnViolinOn;
        sink.violin_off = OnViolinOff;
    }

    if (!context.quiet) {
        printf("PurrTune2 host, seed 0x%08lX, %lu bars\n", (unsigned long)seed,
               (unsigned long)context.max_bars);
    }
    Sequencer_Init(seed, &sink);
    Composer_SetMode(infinite ? COMPOSER_MODE_INFINITE : COMPOSER_MODE_TRACK);
    Sequencer_SetHarmony((uint8_t)context.harmony);
    Sequencer_SetBass((uint8_t)context.bass);
    Sequencer_SetArpeggio((uint8_t)context.arpeggio);
    Sequencer_SetDrums((uint8_t)context.drums);
    Sequencer_Start(0);

    while (!context.stopped) {
        Sequencer_Update(now_ms);
        if (realtime) {
            SleepOneMs();
        }
        now_ms++;
    }
    Sequencer_AllNotesOff();

    if (!context.quiet) {
        const VoiceMgr_Stats *voices = VoiceMgr_GetStats();
        unsigned long dropped = (unsigned long)voices->refused_duplicate;

        for (unsigned p = 0; p < (unsigned)VOICE_PART_COUNT; p++) {
            dropped += voices->refused_budget[p];
        }
        printf("voices: max %u of %u at once, %lu notes dropped\n", (unsigned)voices->max_active,
               (unsigned)VOICEMGR_ENGINE_VOICES, dropped);
    }

    if (context.midi != NULL) {
        char name[48];

        (void)snprintf(name, sizeof name, "PurrTune2 seed 0x%08lX", (unsigned long)seed);
        if (Midi_Save(context.midi, midi_path, context.stop_time, name) != 0) {
            fprintf(stderr, "cannot write %s\n", midi_path);
            Midi_Free(context.midi);
            return 1;
        }
        if (!context.quiet) {
            printf("MIDI written to %s\n", midi_path);
        }
        Midi_Free(context.midi);
    }
    return 0;
}
