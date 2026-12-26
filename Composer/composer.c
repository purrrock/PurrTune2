/**
  ******************************************************************************
  * @file    composer.c
  * @brief   Rule-based melody generator
  *
  *          A composition has four parts of four bars: A A B A.
  *          In every part bar 1 and 3 share a motif, bar 4 is a cadence.
  *          A part is a question and an answer: bar 2 ends on an unfinished
  *          note (E, B or D), bar 4 of A comes to rest on the tonic.
  *          The tempo is chosen for each composition. The last notes slow
  *          down, then a short pause follows before the next composition.
  *          The parts differ in dynamics: A, then A softer, B louder, A.
  *          The notes of the first A and of B are kept as themes (motif.h); a
  *          returning A plays its theme from memory with variations, and B
  *          develops its own first bar. The form, the cadences and the allowed
  *          transformations are described in docs/FORM.md.
  *          In the INFINITE mode there are no endings and pauses: compositions
  *          follow each other, and a bridge bar leads into a new key (key.h).
  *          Pitches are indexes of the scale: 0 = A3, 7 = A4, 14 = A5.
  ******************************************************************************
  */
#include <stddef.h>
#include "composer.h"
#include "rhythm.h"

#define ARRAY_SIZE(a)  (sizeof(a) / sizeof((a)[0]))

#define TOP_NOTE    14
#define MAX_LEAP    4      /* scale steps between neighbouring notes */
#define CLASS_B     1
#define CLASS_D     3
#define CLASS_E     4
#define CLASS_F     5
#define CLASS_GS    6
#define ANCHOR_A    7      /* A4 */
#define ANCHOR_B    11     /* E5: part B sits higher */

enum { CH_AM, CH_F, CH_DM, CH_E };

/* MIDI notes of the scale: A3 B3 C4 D4 E4 F4 G#4, A4 B4 C5 D5 E5 F5 G#5, A5 */
static const uint8_t scale_midi[TOP_NOTE + 1] =
{
  57, 59, 60, 62, 64, 65, 68,
  69, 71, 72, 74, 76, 77, 80,
  81
};

/* Bit n = scale class n (A B C D E F G#) belongs to the chord */
static const uint8_t chord_mask[] =
{
  (1U << 0) | (1U << 2) | (1U << 4),  /* Am: A C E  */
  (1U << 5) | (1U << 0) | (1U << 2),  /* F:  F A C  */
  (1U << 3) | (1U << 5) | (1U << 0),  /* Dm: D F A  */
  (1U << 4) | (1U << 6) | (1U << 1),  /* E:  E G# B */
};

static const uint8_t progressions_a[][4] =
{
  {CH_AM, CH_F,  CH_DM, CH_E},
  {CH_AM, CH_DM, CH_E,  CH_AM},
  {CH_AM, CH_F,  CH_E,  CH_AM},
};

static const uint8_t progressions_b[][4] =
{
  {CH_DM, CH_AM, CH_DM, CH_E},
  {CH_F,  CH_DM, CH_F,  CH_E},
  {CH_AM, CH_E,  CH_AM, CH_E},
};

/* Half-bar rhythm cells, 8 steps each. Negative = rest, 0 = end. */
static const int8_t cells_a[][4] =  /* ordered from sparse to dense */
{
  {4, 4}, {2, 2, 4}, {4, 2, 2}, {3, 3, 2}, {2, 2, 2, -2}, {2, 2, 2, 2},
};
#define DENSITY_LEVELS  3U  /* each level picks from 4 neighbouring cells */
#define DENSITY_CELLS   4U

static const int8_t cells_b[][4] =
{
  {4, 4}, {8}, {6, 2}, {4, 2, 2}, {4, -2, 2},
};

static const int8_t cell_half_end[4] = {6, -2};   /* ends on E: take a breath */
static const int8_t cell_pickup[4]   = {6, 1, 1};  /* short run into the next part */
static const int8_t cell_hold[4]     = {8};        /* one long note */

/* The cells that finish an A part on the tonic */
static const int8_t *const landings[] = {cell_hold, cell_pickup, cell_half_end};

/* Step length, % of the nominal one: 84 is about 119 BPM, 118 about 85 BPM */
static const uint8_t tempos[] = {84, 92, 100, 108, 118};

/* AddCell modes */
#define CELL_FORCE_ANCHOR  0x01U  /* the first note is exactly the anchor */
#define CELL_QUESTION      0x02U  /* the last note stays unfinished */
#define CELL_DOMINANT      0x04U  /* the last note belongs to E: it leads back to A */

/* Bit n = scale class n: where a half cadence may stop */
#define QUESTION_CLASSES   ((1U << CLASS_E) | (1U << CLASS_B) | (1U << CLASS_D))
#define DOMINANT_CLASSES   ((1U << CLASS_E) | (1U << CLASS_B) | (1U << CLASS_GS))

/* Final cadences: the two notes before the tonic, in scale steps from it */
static const int8_t cadences[][2] =
{
  {-3, -1},  /* E G# A */
  { 1, -1},  /* B G# A */
  { 2,  1},  /* C B A  */
};

/* Melodic movement in scale steps: runs, zigzags and arches */
static const int8_t contours[][8] =
{
  { 1,  1,  1,  1,  1,  1,  1,  1},
  {-1, -1, -1, -1, -1, -1, -1, -1},
  { 2, -1,  2, -1,  2, -1,  2, -1},
  { 1, -1,  2, -2,  1, -1,  2, -2},
  { 2,  2, -1, -1, -2,  1,  1, -1},
  {-2,  1, -2,  1,  2,  1, -1, -1},
};

typedef struct
{
  uint8_t cell[2];
  uint8_t contour;
  uint8_t staccato;
} MotifPlan;   /* how a new motif is composed */

static uint32_t rng;
static MotifPlan motif_a[2];
static MotifPlan motif_b[2];
static Motif_Theme themes[2];    /* what A and B really played */
static uint8_t variation[2];     /* replacement cells for repeats of A */
static uint8_t merge_first;      /* A': 1 = augment the rhythm, 0 = diminish */
static uint8_t b_sequence;       /* B bar 2 repeats bar 1 at another pitch */
static uint8_t b_invert;         /* B bar 3 mirrors the contour of bar 1 */
static uint8_t cadence;          /* index in cadences[] */
static uint8_t prog_a;
static uint8_t prog_b;
static uint8_t long_ending;
static uint8_t part;             /* 0..3 = A A B A */
static uint8_t bar;              /* 0..3 */
static uint8_t tail;             /* 1, 2: long ending, 3: pause */
static uint8_t tempo_pct;        /* step length of this composition, % */
static uint8_t cur_stretch;      /* step length for the next events, % */
static uint8_t dynamics;         /* MUSIC_PIANO / MUSIC_FORTE for the next events */
static uint8_t no_leading_tone;  /* 1: no G# in this bar, so a question can end on E, B or D */
static int8_t last;              /* previous note */
static uint32_t composition;     /* number of the running composition, from 1 */
static uint32_t base_seed;       /* for the choices that must not disturb rng */
static Composer_BarInfo bar_info;
static uint8_t mode_infinite;
static uint8_t key;              /* Key of the running composition */
static uint8_t tempo_index;      /* of tempos[] */
static int8_t key_shift;         /* semitones: the octave of the melody of the last bar */

/* The highest tone of a melody arpeggio that is not moved down an octave */
#define ARPEGGIO_TOP_MIDI  90

/* A number that depends only on the seed and the composition: the choice of
   the instrument and of the groove does not change the notes of a seed */
static uint32_t Mix(uint32_t value)
{
  value ^= value >> 16;
  value *= 0x7FEB352DU;
  value ^= value >> 15;
  value *= 0x846CA68BU;
  value ^= value >> 16;
  return value;
}

static void SetBarInfo(Composer_BarKind kind, uint8_t chord)
{
  bar_info.kind = kind;
  bar_info.composition = composition;
  bar_info.part = (kind == COMPOSER_BAR_NORMAL) ? part : COMPOSER_NONE;
  bar_info.bar = (kind == COMPOSER_BAR_NORMAL) ? bar : COMPOSER_NONE;
  bar_info.chord = chord;
  bar_info.tempo = (kind == COMPOSER_BAR_PAUSE) ? 100U : cur_stretch;

  uint32_t choice = Mix(base_seed + composition * 0x9E3779B9U);
  bar_info.lead = (kind == COMPOSER_BAR_PAUSE) ? COMPOSER_LEAD_EPIANO : (uint8_t)(choice & 1U);
  bar_info.style = (uint8_t)(choice >> 8);
  bar_info.key = key;
}

/* xorshift32 */
static uint32_t Random(uint32_t n)
{
  rng ^= rng << 13;
  rng ^= rng >> 17;
  rng ^= rng << 5;
  return rng % n;
}

static uint8_t NoteMidi(int32_t note)
{
  uint32_t midi = (note > TOP_NOTE) ? 12U + scale_midi[note - 7] : scale_midi[note];

  return (uint8_t)(midi + 12U * COMPOSER_OCTAVE_SHIFT);
}

/* Returns the new event, or NULL if the bar buffer is full */
static Music_Event *AddEvent(Music_Event *events, uint8_t *count, int8_t note,
                             uint8_t steps, uint8_t flags)
{
  if (*count >= COMPOSER_MAX_EVENTS)
  {
    return NULL;
  }

  Music_Event *event = &events[(*count)++];

  event->note = MUSIC_REST;
  if (note >= 0)
  {
    event->note = NoteMidi(note);
    last = note;
  }
  event->arpeggio[0] = 0U;
  event->arpeggio[1] = 0U;
  event->steps = steps;
  event->flags = (uint8_t)(flags | dynamics);
  event->stretch = cur_stretch;
  return event;
}

/* Tempo of this composition made slower by the given percentage, for a rit. */
static uint8_t Slower(uint32_t percent)
{
  uint32_t value = (uint32_t)tempo_pct * percent / 100U;
  return (uint8_t)((value > 255U) ? 255U : value);
}

/* A: the closest one to the last note */
static int8_t NearestTonic(void)
{
  return (last >= 11) ? TOP_NOTE : ANCHOR_A;
}

static void StartPause(void)
{
  (void)Random(3U);  /* was the length of the pause; kept so that a seed plays the same notes */
  tail = 3U;
}

/* Turn a long note into a fast arpeggio over the chord tones above it */
static void MakeArpeggio(Music_Event *event, int8_t note, uint8_t chord)
{
  uint8_t found = 0U;

  if (event == NULL)
  {
    return;
  }
  for (int32_t n = note + 1; (n < note + 7) && (found < 2U); n++)
  {
    if ((chord_mask[chord] & (1U << (n % 7))) != 0U)
    {
      event->arpeggio[found++] = NoteMidi(n);
    }
  }
  if (found == 2U)
  {
    event->flags |= MUSIC_ARPEGGIO;
  }
}

static uint8_t Allowed(int32_t note, uint8_t chord, uint8_t strong, uint8_t aug_ok)
{
  if ((note < 0) || (note > TOP_NOTE) ||
      (note - last > MAX_LEAP) || (last - note > MAX_LEAP))
  {
    return 0U;
  }

  uint8_t from = (uint8_t)(last % 7);
  uint8_t to = (uint8_t)(note % 7);

  /* G# must go up to A, which is not a question */
  if (no_leading_tone && (to == CLASS_GS))
  {
    return 0U;
  }

  if (strong && ((chord_mask[chord] & (1U << to)) == 0U))
  {
    return 0U;
  }
  /* G# resolves up to A, unless the chord of a strong beat has no A */
  if ((from == CLASS_GS) && (!strong || (chord_mask[chord] & 1U)) &&
      (note != last + 1))
  {
    return 0U;
  }
  /* The augmented second F - G# is a rare colour */
  if (!aug_ok && (((from == CLASS_F) && (to == CLASS_GS)) ||
                  ((from == CLASS_GS) && (to == CLASS_F))))
  {
    return 0U;
  }
  return 1U;
}

/* The allowed note closest to the target */
static int8_t PickNote(int32_t target, uint8_t chord, uint8_t strong)
{
  uint8_t aug_ok = (Random(8U) == 0U);

  for (int32_t d = 0; d <= TOP_NOTE; d++)
  {
    if (Allowed(target + d, chord, strong, aug_ok))
    {
      return (int8_t)(target + d);
    }
    if (Allowed(target - d, chord, strong, aug_ok))
    {
      return (int8_t)(target - d);
    }
  }
  return last;
}

/* The allowed note of one of the classes closest to the target: the end of a
   half cadence */
static int8_t PickCadence(int32_t target, uint8_t chord, uint8_t strong, uint8_t classes)
{
  for (int32_t d = 0; d <= TOP_NOTE; d++)
  {
    for (int32_t sign = -1; sign <= 1; sign += 2)
    {
      int32_t note = target + sign * d;
      if (Allowed(note, chord, strong, 0U) && ((classes & (1U << (note % 7))) != 0U))
      {
        return (int8_t)note;
      }
    }
  }
  return PickNote(target, chord, strong);  /* nothing fits: a normal note */
}

/* The classes the last note of this half must belong to, 0 = any */
static uint8_t CadenceClasses(uint8_t mode)
{
  if ((mode & CELL_QUESTION) != 0U)
  {
    return QUESTION_CLASSES;
  }
  return ((mode & CELL_DOMINANT) != 0U) ? DOMINANT_CLASSES : 0U;
}

/* Half a bar of melody. anchor >= 0 sets the target of the first note. */
static void AddCell(Music_Event *events, uint8_t *count, const int8_t *cell,
                    uint8_t position, uint8_t chord, const int8_t *contour,
                    uint8_t *note_number, int8_t anchor, uint8_t staccato,
                    uint8_t mode, Motif_Half *memory)
{
  Motif_Clear(memory);

  uint8_t last_sounding = 0U;
  for (uint8_t i = 0U; (i < 4U) && (cell[i] != 0); i++)
  {
    if (cell[i] > 0)
    {
      last_sounding = i;
    }
  }

  for (uint8_t i = 0U; (i < 4U) && (cell[i] != 0); i++)
  {
    if (cell[i] < 0)
    {
      AddEvent(events, count, -1, (uint8_t)(-cell[i]), 0U);
      Motif_Add(memory, MOTIF_REST, (uint8_t)(-cell[i]), 0U);
      position += (uint8_t)(-cell[i]);
      continue;
    }

    /* A dominant ending: G# only as the very last note, else it has to go to A */
    if ((mode & CELL_DOMINANT) != 0U)
    {
      no_leading_tone = (uint8_t)(i < last_sounding);
    }

    int8_t move = contour[*note_number % 8U];
    int32_t target = ((i == 0U) && (anchor >= 0)) ? anchor : last + move;

    if ((target < 0) || (target > TOP_NOTE))
    {
      target = last - move;  /* turn back at the edge of the range */
    }

    /* The second note of 3+3+2 is a syncopated accent */
    uint8_t flags = ((cell[0] == 3) && (i == 1U)) ? MUSIC_ACCENT : 0U;

    if (staccato && (cell[i] <= 2))
    {
      flags |= MUSIC_STACCATO;
    }

    uint8_t strong = Rhythm_IsStrongBeat(position);
    int8_t note;
    if ((i == 0U) && (anchor >= 0) && ((mode & CELL_FORCE_ANCHOR) != 0U))
    {
      note = anchor;
    }
    else if ((CadenceClasses(mode) != 0U) && (i == last_sounding))
    {
      note = PickCadence(target, chord, strong, CadenceClasses(mode));
    }
    else
    {
      note = PickNote(target, chord, strong);
    }
    Music_Event *event = AddEvent(events, count, note, (uint8_t)cell[i], flags);

    /* Half of the very long notes become arpeggios, the rest get vibrato */
    if ((cell[i] >= 8) && (Random(2U) == 0U))
    {
      MakeArpeggio(event, note, chord);
      if ((event != NULL) && ((event->flags & MUSIC_ARPEGGIO) != 0U))
      {
        flags |= MUSIC_ARPEGGIO;
      }
    }
    Motif_Add(memory, note, (uint8_t)cell[i], flags);
    position += (uint8_t)cell[i];
    (*note_number)++;
  }
}

/* Half a bar from memory, as it is or transformed. A note that does not fit
   (the chord has changed, it is too far from the previous note, or it does not
   end the half cadence) is replaced by the closest one that does; mode is the
   same as in AddCell(). "record" (may be NULL, not "memory") receives what was
   really played. */
static void RecallCell(Music_Event *events, uint8_t *count, const Motif_Half *memory,
                       uint8_t position, uint8_t chord, uint8_t *note_number,
                       int8_t anchor, uint8_t mode, Motif_Half *record)
{
  uint8_t classes = CadenceClasses(mode);
  uint8_t last_sounding = 0U;
  for (uint8_t i = 0U; i < memory->count; i++)
  {
    if (memory->degree[i] != MOTIF_REST)
    {
      last_sounding = i;
    }
  }

  if (record != NULL)
  {
    Motif_Clear(record);
  }

  for (uint8_t i = 0U; i < memory->count; i++)
  {
    uint8_t steps = memory->steps[i];
    int8_t note = memory->degree[i];

    /* A dominant ending: G# only as the very last note, else it has to go to A */
    if ((mode & CELL_DOMINANT) != 0U)
    {
      no_leading_tone = (uint8_t)(i < last_sounding);
    }

    if (note == MOTIF_REST)
    {
      AddEvent(events, count, -1, steps, 0U);
      if (record != NULL)
      {
        Motif_Add(record, MOTIF_REST, steps, 0U);
      }
      position += steps;
      continue;
    }

    uint8_t strong = Rhythm_IsStrongBeat(position);

    /* The landing must stay on an A, possibly in another octave */
    if ((i == 0U) && ((mode & CELL_FORCE_ANCHOR) != 0U))
    {
      if (!Allowed(note, chord, strong, 1U))
      {
        note = anchor;
      }
    }
    else if ((classes != 0U) && (i == last_sounding))
    {
      if (!Allowed(note, chord, strong, 1U) || ((classes & (1U << (note % 7))) == 0U))
      {
        note = PickCadence(note, chord, strong, classes);
      }
    }
    else if (!Allowed(note, chord, strong, 1U))
    {
      note = PickNote(note, chord, strong);
    }

    uint8_t flags = memory->flags[i];
    Music_Event *event = AddEvent(events, count, note, steps,
                                  (uint8_t)(flags & (uint8_t)~MUSIC_ARPEGGIO));

    if ((flags & MUSIC_ARPEGGIO) != 0U)
    {
      MakeArpeggio(event, note, chord);
    }
    if (record != NULL)
    {
      Motif_Add(record, note, steps, flags);
    }
    position += steps;
    (*note_number)++;
  }
}

/* Shift in scale steps that carries a figure from one chord to another: the
   distance between their roots, the shorter way. The same chord: one step down. */
static int8_t SequenceShift(uint8_t from, uint8_t to)
{
  static const int8_t root[] = {0, 5, 3, 4};  /* A F D E */
  int8_t shift = (int8_t)(root[to] - root[from]);

  if (shift > 3)
  {
    shift -= 7;
  }
  else if (shift < -3)
  {
    shift += 7;
  }
  return (shift != 0) ? shift : -1;
}

/* A': diminution or augmentation; whichever fits, the preferred one first */
static void VaryRhythm(const Motif_Half *src, Motif_Half *dst)
{
  uint8_t done = merge_first ? Motif_Merge(src, dst) : Motif_Split(src, dst);

  if (!done)
  {
    (void)(merge_first ? Motif_Split(src, dst) : Motif_Merge(src, dst));
  }
}

static MotifPlan RandomMotif(uint32_t cell_count)
{
  MotifPlan motif;

  motif.cell[0] = (uint8_t)Random(cell_count);
  motif.cell[1] = (uint8_t)Random(cell_count);
  motif.contour = (uint8_t)Random(ARRAY_SIZE(contours));
  motif.staccato = (Random(5U) == 0U);
  return motif;
}

static void NewComposition(void)
{
  composition++;
  uint32_t density = Random(DENSITY_LEVELS);

  for (uint8_t i = 0U; i < 2U; i++)
  {
    motif_a[i] = RandomMotif(DENSITY_CELLS);
    motif_a[i].cell[0] += (uint8_t)density;
    motif_a[i].cell[1] += (uint8_t)density;
    motif_b[i] = RandomMotif(ARRAY_SIZE(cells_b));
    variation[i] = (uint8_t)(density + Random(DENSITY_CELLS));
  }
  prog_a = (uint8_t)Random(ARRAY_SIZE(progressions_a));
  prog_b = (uint8_t)Random(ARRAY_SIZE(progressions_b));
  merge_first = (uint8_t)Random(2U);
  b_sequence = (Random(4U) != 0U);
  b_invert = (uint8_t)Random(2U);
  cadence = (uint8_t)Random(ARRAY_SIZE(cadences));
  long_ending = (Random(3U) == 0U);
  uint8_t drawn = (uint8_t)Random(ARRAY_SIZE(tempos));

  /* Continuous music does not jump: one tempo step at a time */
  if (mode_infinite && (composition > 1U))
  {
    drawn = (drawn > tempo_index) ? (uint8_t)(tempo_index + 1U)
            : ((drawn < tempo_index) ? (uint8_t)(tempo_index - 1U) : drawn);
  }
  tempo_index = drawn;
  tempo_pct = tempos[tempo_index];
}

/* The next key is this one or a closely related one (a signature that differs
   by one accidental at most, or the parallel key): there is no need to come
   home in between. Major is drawn more often than minor. A separate hash: the
   choice of the key does not disturb the notes. */
#define MAJOR_EIGHTHS  5U   /* chance of a major key, in eighths */

static uint8_t NextKey(void)
{
#define K(k)  (1U << KEY_##k)
  static const uint8_t related[KEY_COUNT] =  /* bit n: key n; includes "stay" */
  {
    [KEY_A_MINOR] = K(A_MINOR) | K(E_MINOR) | K(D_MINOR) | K(C_MAJOR) | K(G_MAJOR) | K(F_MAJOR) | K(A_MAJOR),
    [KEY_C_MAJOR] = K(C_MAJOR) | K(G_MAJOR) | K(F_MAJOR) | K(A_MINOR) | K(E_MINOR) | K(D_MINOR),
    [KEY_G_MAJOR] = K(G_MAJOR) | K(C_MAJOR) | K(D_MAJOR) | K(A_MINOR) | K(E_MINOR),
    [KEY_F_MAJOR] = K(F_MAJOR) | K(C_MAJOR) | K(A_MINOR) | K(D_MINOR),
    [KEY_D_MINOR] = K(D_MINOR) | K(A_MINOR) | K(F_MAJOR) | K(C_MAJOR) | K(D_MAJOR),
    [KEY_E_MINOR] = K(E_MINOR) | K(A_MINOR) | K(G_MAJOR) | K(C_MAJOR) | K(D_MAJOR),
    [KEY_D_MAJOR] = K(D_MAJOR) | K(G_MAJOR) | K(A_MAJOR) | K(E_MINOR) | K(D_MINOR),
    [KEY_A_MAJOR] = K(A_MAJOR) | K(D_MAJOR) | K(A_MINOR),
  };
#undef K

  uint32_t hash = Mix((base_seed ^ 0xA5C3965AU) + composition * 0x9E3779B9U);
  uint8_t major = ((hash % 8U) < MAJOR_EIGHTHS);
  uint8_t choices[KEY_COUNT];
  uint8_t count = 0U;

  /* every row of the table has keys of both kinds */
  for (uint8_t k = 0U; k < KEY_COUNT; k++)
  {
    if (((related[key] & (1U << k)) != 0U) && (Key_IsMajor(k) == major))
    {
      choices[count++] = k;
    }
  }
  return choices[(hash >> 8) % count];
}

/* A pitch of the melody in a key, before the choice of the octave */
static int32_t InKey(uint8_t note, uint8_t bar_key, int32_t shift)
{
  return (int32_t)Key_Note(note, bar_key) - (int32_t)Key_Offset(bar_key) + shift;
}

/* How many notes of the bar leave the melody range when moved by "shift" */
static uint32_t Outside(const Music_Event *events, uint8_t count, uint8_t bar_key, int32_t shift)
{
  uint32_t outside = 0U;

  for (uint8_t i = 0U; i < count; i++)
  {
    int32_t note = InKey(events[i].note, bar_key, shift);

    if ((events[i].note != MUSIC_REST) &&
        ((note < (int32_t)NoteMidi(0)) || (note > (int32_t)NoteMidi(TOP_NOTE))))
    {
      outside++;
    }
  }
  return outside;
}

/* Move the melody of a bar into its key, inside the range A3..A5. A transposed
   bar moves as a whole, up or down: where fewer notes leave the range, else
   closest to the previous bar. Only a note that still does not fit changes its
   octave. */
static void ApplyKey(Music_Event *events, uint8_t count, uint8_t bar_key)
{
  int32_t shift = 0;

  if (Key_Offset(bar_key) != 0U)
  {
    int32_t up = Key_Offset(bar_key);
    int32_t down = up - 12;
    uint32_t up_outside = Outside(events, count, bar_key, up);
    uint32_t down_outside = Outside(events, count, bar_key, down);

    if (up_outside != down_outside)
    {
      shift = (up_outside < down_outside) ? up : down;
    }
    else
    {
      shift = ((up - key_shift) <= (key_shift - down)) ? up : down;
    }
  }
  key_shift = (int8_t)shift;

  for (uint8_t i = 0U; i < count; i++)
  {
    Music_Event *e = &events[i];

    if (e->note == MUSIC_REST)
    {
      continue;
    }

    int32_t note = InKey(e->note, bar_key, shift);

    if (note < (int32_t)NoteMidi(0))
    {
      note += 12;
    }
    else if (note > (int32_t)NoteMidi(TOP_NOTE))
    {
      note -= 12;
    }
    e->note = (uint8_t)note;

    if ((e->flags & MUSIC_ARPEGGIO) != 0U)
    {
      for (uint8_t t = 0U; t < 2U; t++)
      {
        int32_t tone = InKey(e->arpeggio[t], bar_key, shift);

        if (tone > ARPEGGIO_TOP_MIDI)
        {
          tone -= 12;
        }
        e->arpeggio[t] = (uint8_t)tone;
      }
    }
  }
}

void Composer_Init(uint32_t seed)
{
  rng = (seed != 0U) ? seed : 1U;  /* xorshift must not start from 0 */
  base_seed = rng;
  part = 0U;
  bar = 0U;
  tail = 0U;
  tempo_pct = 100U;
  cur_stretch = 100U;
  dynamics = 0U;
  no_leading_tone = 0U;
  last = ANCHOR_A;
  composition = 0U;
  mode_infinite = 0U;
  key = KEY_A_MINOR;
  tempo_index = 0U;
  key_shift = 0;
  for (uint8_t s = 0U; s < 2U; s++)
  {
    for (uint8_t b = 0U; b < MOTIF_BARS; b++)
    {
      Motif_Clear(&themes[s].bar[b].half[0]);
      Motif_Clear(&themes[s].bar[b].half[1]);
    }
  }
  SetBarInfo(COMPOSER_BAR_PAUSE, COMPOSER_NONE);
}

void Composer_SetMode(uint8_t mode)
{
  mode_infinite = (mode == COMPOSER_MODE_INFINITE) ? 1U : 0U;
}

void Composer_GetBarInfo(Composer_BarInfo *info)
{
  *info = bar_info;
}

const char *Composer_ChordName(uint8_t chord)
{
  static const char *const names[] = {"Am", "F", "Dm", "E"};

  return (chord < ARRAY_SIZE(names)) ? names[chord] : "-";
}

const char *Composer_ChordNameInKey(uint8_t chord, uint8_t chord_key)
{
  static const char *const names[KEY_COUNT][4] =
  {
    {"Am", "F", "Dm", "E"},
    {"A", "F#m", "D", "E"},
    {"Dm", "Bb", "Gm", "A"},
    {"Em", "C", "Am", "B"},
    {"C", "Am", "F", "G"},
    {"D", "Bm", "G", "A"},
    {"F", "Dm", "Bb", "C"},
    {"G", "Em", "C", "D"},
  };

  return ((chord < 4U) && (chord_key < KEY_COUNT)) ? names[chord_key][chord] : "-";
}

const Motif_Theme *Composer_GetTheme(uint8_t section)
{
  return &themes[(section == COMPOSER_THEME_B) ? 1U : 0U];
}

/* One bar in A harmonic minor */
static uint8_t ComposeBar(Music_Event *events)
{
  uint8_t count = 0U;

  dynamics = 0U;
  cur_stretch = 100U;
  no_leading_tone = 0U;

  /* Long ending: a whole bar of E, then a whole bar of A. It slows down. */
  if (tail == 1U)
  {
    cur_stretch = Slower(110U);
    AddEvent(events, &count, 8, 4U, 0U);   /* B4  */
    cur_stretch = Slower(120U);
    AddEvent(events, &count, 6, 4U, 0U);   /* G#4 */
    cur_stretch = Slower(130U);
    AddEvent(events, &count, 4, 4U, 0U);   /* E4  */
    cur_stretch = Slower(140U);
    AddEvent(events, &count, 6, 4U, 0U);   /* G#4 */
    tail = 2U;
    SetBarInfo(COMPOSER_BAR_ENDING_1, COMPOSER_NONE);
    return count;
  }

  if (tail == 2U)
  {
    cur_stretch = Slower(150U);
    dynamics = MUSIC_FORTE;
    MakeArpeggio(AddEvent(events, &count, ANCHOR_A, 16U, 0U), ANCHOR_A, CH_AM);
    SetBarInfo(COMPOSER_BAR_ENDING_2, CH_AM);
    StartPause();
    return count;
  }

  /* A short pause between two compositions: one bar at double speed */
  if (tail == 3U)
  {
    cur_stretch = COMPOSER_PAUSE_STRETCH;
    AddEvent(events, &count, -1, 16U, MUSIC_PAUSE);
    SetBarInfo(COMPOSER_BAR_PAUSE, COMPOSER_NONE);
    tail = 0U;
    return count;
  }

  /* INFINITE: the dominant of the new key, rising into its tonic */
  if (tail == 4U)
  {
    cur_stretch = tempo_pct;
    AddEvent(events, &count, 4, 4U, 0U);   /* E4  */
    AddEvent(events, &count, 6, 4U, 0U);   /* G#4 */
    AddEvent(events, &count, 8, 4U, 0U);   /* B4  */
    AddEvent(events, &count, 6, 4U, 0U);   /* G#4 */
    tail = 0U;
    SetBarInfo(COMPOSER_BAR_BRIDGE, CH_E);
    return count;
  }

  if ((part == 0U) && (bar == 0U))
  {
    NewComposition();
  }

  /* Tempo of the composition; the parts differ in dynamics: A, A softer, B louder, A */
  cur_stretch = tempo_pct;
  no_leading_tone = (bar == 1U);
  dynamics = (part == 1U) ? MUSIC_PIANO : ((part == 2U) ? MUSIC_FORTE : 0U);

  uint8_t is_b = (part == 2U);
  uint8_t is_final = (part == 3U);
  uint8_t chord = is_b ? progressions_b[prog_b][bar] : progressions_a[prog_a][bar];

  if (is_final && (bar >= 2U))
  {
    chord = (bar == 2U) ? CH_E : CH_AM;  /* V - i */
  }

  if (is_final && (bar == 3U))
  {
    /* A cadence of cadences[] into the closest tonic; after G# just hold the A.
       Without a long ending the last notes slow down and the A is loud. */
    int8_t tonic = NearestTonic();
    uint8_t slow = !long_ending && !mode_infinite;
    /* A formula from above would leave the range over the high A */
    const int8_t *formula = cadences[((cadences[cadence][0] > 0) && (tonic == TOP_NOTE))
                                     ? 0U : cadence];

    if ((last % 7) != CLASS_GS)
    {
      cur_stretch = slow ? Slower(115U) : tempo_pct;
      AddEvent(events, &count, (int8_t)(tonic + formula[0]), 4U, 0U);
      cur_stretch = slow ? Slower(130U) : tempo_pct;
      AddEvent(events, &count, (int8_t)(tonic + formula[1]), 4U, 0U);
      cur_stretch = slow ? Slower(160U) : tempo_pct;
      dynamics = slow ? MUSIC_FORTE : 0U;
      AddEvent(events, &count, tonic, 8U, 0U);
    }
    else
    {
      cur_stretch = slow ? Slower(150U) : tempo_pct;
      dynamics = slow ? MUSIC_FORTE : 0U;
      AddEvent(events, &count, (int8_t)(last + 1), 16U, 0U);
    }
  }
  else
  {
    /* Bars 1 and 3 use motif 0, bars 2 and 4 use motif 1 */
    const MotifPlan *motif = is_b ? &motif_b[bar % 2U] : &motif_a[bar % 2U];
    const int8_t (*cells)[4] = is_b ? cells_b : cells_a;
    const int8_t *first = cells[motif->cell[0]];
    const int8_t *second = cells[motif->cell[1]];
    const int8_t *contour = contours[motif->contour];
    int8_t anchor = ((bar % 2U) == 0U) ? (is_b ? ANCHOR_B : ANCHOR_A) : -1;
    uint8_t note_number = 0U;

    /* The form, see docs/FORM.md. The first A and the start of B are composed
       and remembered. A returning A comes from memory with variations, B
       develops its own first bar. */
    Motif_Bar *theme = &themes[is_b].bar[bar];
    Motif_Half scratch;     /* a variation does not overwrite the theme */
    Motif_Half changed;     /* a transformed half */
    uint8_t recall = !is_b && (part != 0U);
    uint8_t landing = (bar == 3U) && !is_b;
    uint8_t second_chord = landing ? (uint8_t)CH_AM : chord;
    /* B bar 2 is a sequence of bar 1, B bar 3 its inversion */
    uint8_t derived = is_b && (((bar == 1U) && b_sequence) || ((bar == 2U) && b_invert));

    /* New material in a returning A */
    uint8_t fresh = recall && (((part == 1U) && (bar == 1U)) || (is_final && (bar == 2U)));
    if (fresh)
    {
      second = cells_a[variation[is_final]];
    }
    if (bar == 3U)
    {
      /* B: a breath or a run back into A. A finishes on the tonic. */
      second = (Random(2U) == 0U) ? cell_pickup : cell_half_end;
    }

    /* First half */
    if (recall)
    {
      const Motif_Half *source = &theme->half[0];

      /* The last A decorates the answer of the theme */
      if (is_final && (bar == 1U))
      {
        (void)Motif_Split(source, &changed);
        source = &changed;
      }
      RecallCell(events, &count, source, 0U, chord, &note_number, anchor, 0U, NULL);
    }
    else if (derived)
    {
      const Motif_Half *source = &themes[1].bar[0].half[0];

      if (bar == 1U)
      {
        Motif_Transpose(source, &changed,
                        SequenceShift(progressions_b[prog_b][0], chord));
      }
      else
      {
        Motif_Invert(source, &changed);
      }
      RecallCell(events, &count, &changed, 0U, chord, &note_number, -1, 0U, &theme->half[0]);
    }
    else
    {
      AddCell(events, &count, first, 0U, chord, contour, &note_number, anchor,
              motif->staccato, 0U, &theme->half[0]);
    }

    /* Slide into part B and into the last return of A */
    if ((bar == 0U) && (part >= 2U) && (events[0].note != MUSIC_REST))
    {
      events[0].flags |= MUSIC_GLIDE;
    }

    /* Second half. The answer comes to rest on the nearest A (Am arpeggio); the
       question, bar 2, ends on an unfinished note; B ends on the dominant. */
    int8_t second_anchor = landing ? NearestTonic() : -1;
    uint8_t mode = landing ? CELL_FORCE_ANCHOR
                   : ((bar == 1U) ? CELL_QUESTION
                      : ((is_b && (bar == 3U)) ? CELL_DOMINANT : 0U));

    if (recall && !fresh)
    {
      const Motif_Half *source = &theme->half[1];

      /* A' varies the rhythm of bar 3 */
      if ((part == 1U) && (bar == 2U))
      {
        VaryRhythm(source, &changed);
        source = &changed;
      }
      RecallCell(events, &count, source, 8U, second_chord, &note_number,
                 second_anchor, mode, NULL);
    }
    else if (derived)
    {
      const Motif_Half *source = &themes[1].bar[0].half[1];

      if (bar == 1U)
      {
        Motif_Transpose(source, &changed,
                        SequenceShift(progressions_b[prog_b][0], chord));
      }
      else
      {
        Motif_Invert(source, &changed);
      }
      RecallCell(events, &count, &changed, 8U, chord, &note_number, -1, mode,
                 &theme->half[1]);
    }
    else
    {
      if (landing)
      {
        second = landings[Random(ARRAY_SIZE(landings))];
      }
      AddCell(events, &count, second, 8U, second_chord, contour, &note_number,
              second_anchor, motif->staccato, mode,
              recall ? &scratch : &theme->half[1]);
    }
  }

  SetBarInfo(COMPOSER_BAR_NORMAL, chord);
  bar++;
  if (bar == 4U)
  {
    bar = 0U;
    part++;
    if (part == 4U)
    {
      part = 0U;
      if (mode_infinite)
      {
        uint8_t next = NextKey();

        if (next != key)
        {
          key = next;
          tail = 4U;
        }
      }
      else if (long_ending)
      {
        tail = 1U;
      }
      else
      {
        StartPause();
      }
    }
  }
  return count;
}

uint8_t Composer_NextBar(Music_Event *events)
{
  uint8_t count = ComposeBar(events);

  ApplyKey(events, count, bar_info.key);
  return count;
}
