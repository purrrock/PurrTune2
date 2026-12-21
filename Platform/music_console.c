#include "music_console.h"

#include <stddef.h>

#include "diag.h"
#include "music_log.h"

static void OnBar(void *ctx, uint32_t bar, const Composer_BarInfo *info)
{
    char line[MUSIC_LOG_LINE_MAX];

    (void)ctx;
    (void)MusicLog_FormatBar(line, sizeof line, bar, info);
    Diag_Printf("%s\r\n", line);
}

static void OnEvent(void *ctx, const Sequencer_EventInfo *info)
{
    char line[MUSIC_LOG_LINE_MAX];

    (void)ctx;
    (void)MusicLog_FormatEvent(line, sizeof line, info);
    Diag_Printf("%s\r\n", line);
}

static void OnHarmony(void *ctx, const Sequencer_HarmonyInfo *info)
{
    char line[MUSIC_LOG_LINE_MAX];

    (void)ctx;
    (void)MusicLog_FormatHarmony(line, sizeof line, info);
    Diag_Printf("%s\r\n", line);
}

static void OnBass(void *ctx, const Sequencer_BassInfo *info)
{
    char line[MUSIC_LOG_LINE_MAX];

    (void)ctx;
    (void)MusicLog_FormatBass(line, sizeof line, info);
    Diag_Printf("%s\r\n", line);
}

static void OnArpeggio(void *ctx, const Sequencer_ArpeggioInfo *info)
{
    char line[MUSIC_LOG_LINE_MAX];

    (void)ctx;
    (void)MusicLog_FormatArpeggio(line, sizeof line, info);
    Diag_Printf("%s\r\n", line);
}

/* Note on / off are not printed: the event line already says what sounds */
static const Sequencer_Sink console_sink =
{
    OnBar,
    OnEvent,
    NULL,
    NULL,
    NULL,
    OnHarmony,
    NULL,
    NULL,
    OnBass,
    OnArpeggio
};

const Sequencer_Sink *MusicConsole_GetSink(void)
{
    return &console_sink;
}
