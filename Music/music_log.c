/**
  ******************************************************************************
  * @file    music_log.c
  * @brief   Text description of what the sequencer plays
  ******************************************************************************
  */
#include "music_log.h"

#include <stdio.h>

static const char *const note_names[12] =
{
  "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"
};

char *MusicLog_NoteName(uint8_t note, char *buffer)
{
  int octave = (int)(note / 12U) - 1;

  (void)snprintf(buffer, 5U, "%s%d", note_names[note % 12U], octave);
  return buffer;
}

size_t MusicLog_FormatBar(char *buffer, size_t size, uint32_t bar, const Composer_BarInfo *info)
{
  int n;

  switch (info->kind)
  {
    case COMPOSER_BAR_NORMAL:
    {
      static const char part_letter[4] = {'A', 'A', 'B', 'A'};
      char letter = (info->part < 4U) ? part_letter[info->part] : '?';

      n = snprintf(buffer, size,
                   "--- bar %lu | composition %lu | part %u/4 %c | bar %u/4 | chord %s | tempo %u%%",
                   (unsigned long)bar, (unsigned long)info->composition,
                   (unsigned)info->part + 1U, letter, (unsigned)info->bar + 1U,
                   Composer_ChordNameInKey(info->chord, info->key), (unsigned)info->tempo);
      break;
    }
    case COMPOSER_BAR_ENDING_1:
    case COMPOSER_BAR_ENDING_2:
      n = snprintf(buffer, size, "--- bar %lu | composition %lu | long ending %u/2 | chord %s | tempo %u%%",
                   (unsigned long)bar, (unsigned long)info->composition,
                   (info->kind == COMPOSER_BAR_ENDING_1) ? 1U : 2U,
                   Composer_ChordName(info->chord), (unsigned)info->tempo);
      break;
    case COMPOSER_BAR_BRIDGE:
      n = snprintf(buffer, size, "--- bar %lu | composition %lu | modulation | chord %s | tempo %u%%",
                   (unsigned long)bar, (unsigned long)info->composition,
                   Composer_ChordNameInKey(info->chord, info->key), (unsigned)info->tempo);
      break;
    default:
      n = snprintf(buffer, size, "--- bar %lu | pause", (unsigned long)bar);
      break;
  }
  /* The home key is not printed */
  if ((info->key != KEY_A_MINOR) && (n > 0) && ((size_t)n < size))
  {
    n += snprintf(buffer + n, size - (size_t)n, " | key %s", Key_Name(info->key));
  }
  if ((info->kind != COMPOSER_BAR_PAUSE) && (info->lead == COMPOSER_LEAD_VIOLIN) && (n > 0) && ((size_t)n < size))
  {
    n += snprintf(buffer + n, size - (size_t)n, " | violin");
  }
  return (n > 0) ? (size_t)n : 0U;
}

size_t MusicLog_FormatEvent(char *buffer, size_t size, const Sequencer_EventInfo *info)
{
  const Music_Event *event = info->event;
  char name[5];
  char chord1[5];
  char chord2[5];
  int n;

  n = snprintf(buffer, size, "[%3lu.%03lu] step %2u | ",
               (unsigned long)(info->time / 1000U), (unsigned long)(info->time % 1000U),
               (unsigned)info->step);
  if ((n < 0) || ((size_t)n >= size))
  {
    return 0U;
  }

  if ((event->flags & MUSIC_PAUSE) != 0U)
  {
    n += snprintf(buffer + n, size - (size_t)n, "pause %u st", (unsigned)event->steps);
  }
  else if (event->note == MUSIC_REST)
  {
    n += snprintf(buffer + n, size - (size_t)n, "rest %u st", (unsigned)event->steps);
  }
  else
  {
    n += snprintf(buffer + n, size - (size_t)n, "%-3s (%u) %2u st v%u",
                  MusicLog_NoteName(event->note, name), (unsigned)event->note,
                  (unsigned)event->steps, (unsigned)info->velocity);
    if ((size_t)n < size)
    {
      n += snprintf(buffer + n, size - (size_t)n, " |%s%s%s%s",
                    ((event->flags & MUSIC_ACCENT) != 0U) ? " ACC" : "",
                    ((event->flags & MUSIC_STACCATO) != 0U) ? " STAC" : "",
                    ((event->flags & MUSIC_GLIDE) != 0U) ? " GLIDE" : "",
                    ((event->flags & MUSIC_FORTE) != 0U) ? " f" :
                    (((event->flags & MUSIC_PIANO) != 0U) ? " p" : ""));
    }
    if (((event->flags & MUSIC_ARPEGGIO) != 0U) && ((size_t)n < size))
    {
      n += snprintf(buffer + n, size - (size_t)n, " ARP %s %s",
                    MusicLog_NoteName(event->arpeggio[0], chord1),
                    MusicLog_NoteName(event->arpeggio[1], chord2));
    }
  }
  if (n < 0)
  {
    return 0U;
  }
  return ((size_t)n < size) ? (size_t)n : (size - 1U);
}

size_t MusicLog_FormatHarmony(char *buffer, size_t size, const Sequencer_HarmonyInfo *info)
{
  char names[HARMONY_MAX_NOTES][5];
  int n;

  n = snprintf(buffer, size, "[%3lu.%03lu] step %2u | harmony",
               (unsigned long)(info->time / 1000U), (unsigned long)(info->time % 1000U),
               (unsigned)info->step);
  for (uint8_t i = 0U; (i < info->note_count) && (i < HARMONY_MAX_NOTES) && (n > 0) && ((size_t)n < size); i++)
  {
    n += snprintf(buffer + n, size - (size_t)n, " %s", MusicLog_NoteName(info->notes[i], names[i]));
  }
  if ((n > 0) && ((size_t)n < size))
  {
    n += snprintf(buffer + n, size - (size_t)n, " %2u st v%u", (unsigned)info->steps, (unsigned)info->velocity);
  }
  if (n < 0)
  {
    return 0U;
  }
  return ((size_t)n < size) ? (size_t)n : (size - 1U);
}

size_t MusicLog_FormatBass(char *buffer, size_t size, const Sequencer_BassInfo *info)
{
  char name[5];
  int n = snprintf(buffer, size, "[%3lu.%03lu] step %2u | bass %s %2u st v%u",
                   (unsigned long)(info->time / 1000U), (unsigned long)(info->time % 1000U), (unsigned)info->step,
                   MusicLog_NoteName(info->notes[0], name), (unsigned)info->steps, (unsigned)info->velocity);

  if (n < 0)
  {
    return 0U;
  }
  return ((size_t)n < size) ? (size_t)n : (size - 1U);
}

size_t MusicLog_FormatArpeggio(char *buffer, size_t size, const Sequencer_ArpeggioInfo *info)
{
  char name[5];
  int n;

  n = snprintf(buffer, size, "[%3lu.%03lu] step %2u | arp",
               (unsigned long)(info->time / 1000U), (unsigned long)(info->time % 1000U), (unsigned)info->step);
  for (uint8_t i = 0U; (i < info->note_count) && (i < PART_MAX_NOTES) && (n > 0) && ((size_t)n < size); i++)
  {
    n += snprintf(buffer + n, size - (size_t)n, " %s", MusicLog_NoteName(info->notes[i], name));
  }
  if ((n > 0) && ((size_t)n < size))
  {
    n += snprintf(buffer + n, size - (size_t)n, " every %u st v%u", (unsigned)info->steps, (unsigned)info->velocity);
  }
  if (n < 0)
  {
    return 0U;
  }
  return ((size_t)n < size) ? (size_t)n : (size - 1U);
}
