/**
  ******************************************************************************
  * @file    motif.h
  * @brief   Motif memory: the themes of a composition (step E1)
  *
  *          A theme is what the melody of a part really played: scale degrees,
  *          rhythm and articulation, four bars of two halves. The composer
  *          records the theme at its first statement and plays it back when the
  *          part returns. Dynamics and tempo belong to the part, not to the
  *          theme. Static memory only.
  ******************************************************************************
  */
#ifndef MOTIF_H
#define MOTIF_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define MOTIF_HALF_NOTES  4U    /* notes and rests in half a bar, at most */
#define MOTIF_BARS        4U
#define MOTIF_REST        (-1)  /* degree of a rest */
#define MOTIF_TOP         14    /* highest degree, A5 */

typedef struct
{
  int8_t degree[MOTIF_HALF_NOTES];  /* scale step, 0 = A3, 7 = A4; MOTIF_REST */
  uint8_t steps[MOTIF_HALF_NOTES];  /* rhythm, 1/16 steps */
  uint8_t flags[MOTIF_HALF_NOTES];  /* MUSIC_ACCENT, STACCATO, ARPEGGIO */
  uint8_t count;
} Motif_Half;

typedef struct
{
  Motif_Half half[2];
} Motif_Bar;

typedef struct
{
  Motif_Bar bar[MOTIF_BARS];
} Motif_Theme;

void Motif_Clear(Motif_Half *half);

/* Ignored when the half bar is full */
void Motif_Add(Motif_Half *half, int8_t degree, uint8_t steps, uint8_t flags);

/* Transformations of half a bar (step E2). "dst" may not be "src". The result
   stays in the scale and in 0..MOTIF_TOP; fitting it to the chord is the job of
   the composer. */

/* Every note moved by "shift" scale steps (a diatonic sequence). If any note
   would leave the range, the whole figure moves by an octave. */
void Motif_Transpose(const Motif_Half *src, Motif_Half *dst, int8_t shift);

/* The contour mirrored around the first note */
void Motif_Invert(const Motif_Half *src, Motif_Half *dst);

/* Diminution: the first longest note of 4 steps or more becomes two, the second
   one a passing or neighbouring note. Returns 0 (dst = src) if impossible. */
uint8_t Motif_Split(const Motif_Half *src, Motif_Half *dst);

/* Augmentation: two neighbouring notes become one, without moving a note off its
   beat. Returns 0 (dst = src) if impossible. */
uint8_t Motif_Merge(const Motif_Half *src, Motif_Half *dst);

/* Contour of a bar: the intervals in scale steps between neighbouring sounding
   notes. Returns how many were written, at most "max". */
uint8_t Motif_Contour(const Motif_Bar *bar, int8_t *intervals, uint8_t max);

#ifdef __cplusplus
}
#endif

#endif /* MOTIF_H */
