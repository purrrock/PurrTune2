/**
 * purr_export.cpp — the firmware composer path, exported for the browser.
 *
 * Same order of calls as Core/Src/main.c with AUDIO_SOURCE_COMPOSER:
 *   Synth_Init, LivePlayer_Init, LivePlayer_Produce, LivePlayer_Start,
 *   and for every block of 128 frames: LivePlayer_Produce, LivePlayer_Render,
 *   Synth_Render. The log is drained with the same formatters as USART1.
 *
 * Nothing here composes or synthesizes; it only drives Composer/, Music/ and Synth/.
 */
#include <cstring>
#include <stdint.h>

#include "composer.h"
#include "live_player.h"
#include "music_log.h"
#include "synth_adapter.h"

namespace {

constexpr uint32_t kBlock = 128;
constexpr uint32_t kMaxFrames = 4096;

int16_t pcm[kBlock * 2];
float interleaved[kMaxFrames * 2];

char log_buf[8192];
size_t log_len = 0;
char published[8192];

uint8_t harmony = 1;
uint8_t bass = 1;
uint8_t arpeggio = 2;
uint8_t violin = 1;
uint8_t drums = 1;
uint8_t volume = SYNTH_DEFAULT_VOLUME;
int started = 0;

void AppendLine(const char *line)
{
    const size_t n = std::strlen(line);
    if (log_len + n + 2 >= sizeof log_buf)
    {
        size_t drop = sizeof log_buf / 2;
        while (drop < log_len && log_buf[drop] != '\n')
        {
            drop++;
        }
        if (drop < log_len)
        {
            drop++;
        }
        std::memmove(log_buf, log_buf + drop, log_len - drop);
        log_len -= drop;
    }
    if (log_len + n + 2 >= sizeof log_buf)
    {
        return;
    }
    std::memcpy(log_buf + log_len, line, n);
    log_len += n;
    log_buf[log_len++] = '\n';
}

void OnBar(void *ctx, uint32_t bar, const Composer_BarInfo *info)
{
    char line[MUSIC_LOG_LINE_MAX];
    (void)ctx;
    (void)MusicLog_FormatBar(line, sizeof line, bar, info);
    AppendLine(line);
}

void OnEvent(void *ctx, const Sequencer_EventInfo *info)
{
    char line[MUSIC_LOG_LINE_MAX];
    (void)ctx;
    (void)MusicLog_FormatEvent(line, sizeof line, info);
    AppendLine(line);
}

void OnHarmony(void *ctx, const Sequencer_HarmonyInfo *info)
{
    char line[MUSIC_LOG_LINE_MAX];
    (void)ctx;
    (void)MusicLog_FormatHarmony(line, sizeof line, info);
    AppendLine(line);
}

void OnBass(void *ctx, const Sequencer_BassInfo *info)
{
    char line[MUSIC_LOG_LINE_MAX];
    (void)ctx;
    (void)MusicLog_FormatBass(line, sizeof line, info);
    AppendLine(line);
}

void OnArpeggio(void *ctx, const Sequencer_ArpeggioInfo *info)
{
    char line[MUSIC_LOG_LINE_MAX];
    (void)ctx;
    (void)MusicLog_FormatArpeggio(line, sizeof line, info);
    AppendLine(line);
}

const Sequencer_Sink log_sink = {
    OnBar, OnEvent, nullptr, nullptr, nullptr, OnHarmony, nullptr, nullptr, OnBass, OnArpeggio};

const LivePlayer_Engine engine = {Synth_NoteOn, Synth_NoteOff, Synth_AllNotesOff, Synth_ViolinNoteOn,
                                  Synth_ViolinNoteOff, Synth_DrumNoteOn, Synth_SetViolinLead};

void ApplyParts()
{
    LivePlayer_SetHarmony(harmony);
    LivePlayer_SetBass(bass);
    LivePlayer_SetArpeggio(arpeggio);
    LivePlayer_SetViolin(violin);
    LivePlayer_SetDrums(drums);
    Synth_SetVolume(volume);
}

}  // namespace

extern "C" {

/* harmony/bass: 0 or 1. arpeggio: 0 off, 1 sparse, 2 normal. volume: MIDI CC 7, 0..127. */
void purr_init(uint32_t seed, int harmony_on, int bass_on, int arpeggio_density, int volume_cc)
{
    harmony = (harmony_on != 0) ? 1u : 0u;
    bass = (bass_on != 0) ? 1u : 0u;
    arpeggio = (arpeggio_density < 0) ? 0u : (arpeggio_density > 2) ? 2u : (uint8_t)arpeggio_density;
    volume = (volume_cc < 0) ? 0u : (volume_cc > 127) ? 127u : (uint8_t)volume_cc;
    log_len = 0;
    log_buf[0] = '\0';
    Synth_Init();
    LivePlayer_Init(seed, &engine);
    ApplyParts();
    LivePlayer_Produce();
    LivePlayer_Start();
    started = 1;
}

void purr_set_harmony(int on)
{
    harmony = (on != 0) ? 1u : 0u;
    if (started)
    {
        LivePlayer_SetHarmony(harmony);
    }
}

void purr_set_bass(int on)
{
    bass = (on != 0) ? 1u : 0u;
    if (started)
    {
        LivePlayer_SetBass(bass);
    }
}

void purr_set_arpeggio(int density)
{
    arpeggio = (density < 0) ? 0u : (density > 2) ? 2u : (uint8_t)density;
    if (started)
    {
        LivePlayer_SetArpeggio(arpeggio);
    }
}

/* 0 or 1; heard from the bars composed from now on; kept over purr_init */
void purr_set_violin(int on)
{
    violin = (on != 0) ? 1u : 0u;
    if (started)
    {
        LivePlayer_SetViolin(violin);
    }
}

void purr_set_drums(int on)
{
    drums = (on != 0) ? 1u : 0u;
    if (started)
    {
        LivePlayer_SetDrums(drums);
    }
}

void purr_set_volume(int value)
{
    volume = (value < 0) ? 0u : (value > 127) ? 127u : (uint8_t)value;
    if (started)
    {
        Synth_SetVolume(volume);
    }
}

/* Render `frames` at 48 kHz, in the firmware's blocks of 128. Returns the frame count written. */
int purr_render(int frames)
{
    if (!started)
    {
        purr_init(COMPOSER_SEED, 1, 1, 2, SYNTH_DEFAULT_VOLUME);
    }
    if (frames < 0)
    {
        frames = 0;
    }
    if ((uint32_t)frames > kMaxFrames)
    {
        frames = (int)kMaxFrames;
    }
    int done = 0;
    while (done < frames)
    {
        uint32_t n = (uint32_t)(frames - done);
        if (n > kBlock)
        {
            n = kBlock;
        }
        LivePlayer_Produce();
        LivePlayer_Render(n);
        Synth_Render(pcm, n);
        (void)LivePlayer_DrainLog(&log_sink);
        for (uint32_t i = 0; i < n * 2u; i++)
        {
            interleaved[(size_t)done * 2u + i] = (float)pcm[i] * (1.0f / 32768.0f);
        }
        done += (int)n;
    }
    return done;
}

float *purr_samples(void)
{
    return interleaved;
}

/* Lines produced since the previous take, then cleared. Empty string if none. */
const char *purr_log_take(void)
{
    if (log_len >= sizeof published)
    {
        log_len = sizeof published - 1;
    }
    std::memcpy(published, log_buf, log_len);
    published[log_len] = '\0';
    log_len = 0;
    log_buf[0] = '\0';
    return published;
}

uint32_t purr_time_ms(void)
{
    LivePlayer_Stats stats;
    if (!started)
    {
        return 0;
    }
    LivePlayer_GetStats(&stats);
    return stats.time_ms;
}

uint32_t purr_underruns(void)
{
    LivePlayer_Stats stats;
    if (!started)
    {
        return 0;
    }
    LivePlayer_GetStats(&stats);
    return stats.underruns;
}

uint32_t purr_voices(void)
{
    return started ? Synth_GetActiveVoices() : 0u;
}

uint32_t purr_bars(void)
{
    LivePlayer_Stats stats;
    if (!started)
    {
        return 0;
    }
    LivePlayer_GetStats(&stats);
    return stats.bars_produced;
}

uint32_t purr_dropped(void)
{
    return started ? Synth_GetDroppedEvents() : 0u;
}

}  // extern "C"
