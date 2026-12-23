/**
  ******************************************************************************
  * @file    drum_synth.c
  * @brief   See drum_synth.h
  *
  *          Cost: every sounding instrument is rendered by its own tight loop into a mono
  *          block, and a voice is switched off for good when its envelope falls below
  *          DRUM_FLOOR (about -64 dB), so a pause costs nothing.
  ******************************************************************************
  */
#include "drum_synth.h"

#define RATE         48000.0f
#define CHUNK        128U       /* frames per pass: the mono block lives on the stack (512 bytes) */
/* Absolute amplitude (before the output level) under which a voice is off: -64 dB, inaudible under the mix */
#define DRUM_FLOOR   0.0006f

static float kick_env, kick_phase, kick_sweep;
static float snare_env, snare_tone_env, snare_phase, snare_lp;
static float hat_env, hat_decay, hat_x1, hat_x2;
static uint32_t noise_state;

/* Sine of a phase 0..1, parabolic approximation (error below 0.1 %) */
static inline float Sine(float phase)
{
  const float x = 2.0f * phase - 1.0f;
  float y = 4.0f * x * (1.0f - (x < 0.0f ? -x : x));
  y += 0.225f * (y * (y < 0.0f ? -y : y) - y);
  return -y;
}

/* White noise -1..1 (xorshift32) */
static inline float Noise(void)
{
  noise_state ^= noise_state << 13;
  noise_state ^= noise_state >> 17;
  noise_state ^= noise_state << 5;
  return (float)(int32_t)noise_state * (1.0f / 2147483648.0f);
}

void DrumSynth_Init(void)
{
  kick_env = snare_env = snare_tone_env = hat_env = 0.0f;
  kick_phase = kick_sweep = snare_phase = snare_lp = 0.0f;
  hat_decay = hat_x1 = hat_x2 = 0.0f;
  noise_state = 0x2545F491U;
}

void DrumSynth_NoteOn(uint8_t note, uint8_t velocity)
{
  const float v = (float)(velocity > 127U ? 127U : velocity) * (1.0f / 127.0f);

  if (velocity == 0U) return;
  switch (note)
  {
    case DRUM_KICK:
      kick_env = 0.60f * v;
      kick_phase = 0.0f;
      kick_sweep = 1.0f;
      break;
    case DRUM_SNARE:
      snare_env = 0.24f * v;
      snare_tone_env = 0.18f * v;
      snare_phase = 0.0f;
      break;
    case DRUM_HAT_CLOSED:
      hat_env = 0.090f * v;
      hat_decay = 0.99850f;   /* 14 ms */
      break;
    case DRUM_HAT_OPEN:
      hat_env = 0.090f * v;
      hat_decay = 0.99974f;   /* 80 ms */
      break;
    default:
      break;
  }
}

uint32_t DrumSynth_IsActive(void)
{
  return (kick_env >= DRUM_FLOOR || snare_env >= DRUM_FLOOR || snare_tone_env >= DRUM_FLOOR ||
          hat_env >= DRUM_FLOOR) ? 1U : 0U;
}

/* Add one chunk of a kick to the mono block */
static void RenderKick(float *m, uint32_t n)
{
  float env = kick_env, ph = kick_phase, sw = kick_sweep;

  for (uint32_t i = 0U; i < n; i++)
  {
    /* a sine that falls from 160 to 50 Hz */
    ph += (50.0f + 110.0f * sw) * (1.0f / RATE);
    if (ph >= 1.0f) ph -= 1.0f;
    m[i] += env * Sine(ph);
    sw *= 0.99861f;     /* 15 ms */
    env *= 0.99965f;    /* 60 ms */
  }
  kick_env = (env >= DRUM_FLOOR) ? env : 0.0f;
  kick_phase = ph;
  kick_sweep = sw;
}

/* A burst of high-passed noise and a short tone at 185 Hz */
static void RenderSnare(float *m, uint32_t n)
{
  float env = snare_env, tone = snare_tone_env, ph = snare_phase, lp = snare_lp;

  for (uint32_t i = 0U; i < n; i++)
  {
    const float x = Noise();
    lp += 0.25f * (x - lp);
    ph += 185.0f * (1.0f / RATE);
    if (ph >= 1.0f) ph -= 1.0f;
    m[i] += env * (x - lp) + tone * Sine(ph);
    env *= 0.99962f;    /* 55 ms */
    tone *= 0.99930f;   /* 30 ms */
  }
  snare_env = (env >= DRUM_FLOOR) ? env : 0.0f;
  snare_tone_env = (tone >= DRUM_FLOOR) ? tone : 0.0f;
  snare_phase = ph;
  snare_lp = lp;
}

/* Second difference of the noise: only the top of the spectrum is left */
static void RenderHat(float *m, uint32_t n)
{
  float env = hat_env, x1 = hat_x1, x2 = hat_x2;
  const float decay = hat_decay;

  for (uint32_t i = 0U; i < n; i++)
  {
    const float x = Noise();
    m[i] += env * (x - 2.0f * x1 + x2);
    x2 = x1;
    x1 = x;
    env *= decay;
  }
  hat_env = (env >= DRUM_FLOOR) ? env : 0.0f;
  hat_x1 = x1;
  hat_x2 = x2;
}

void DrumSynth_Mix(int16_t *stereo, uint32_t frames, float level)
{
  const float scale = level * 32767.0f;
  float m[CHUNK];

  while (frames != 0U)
  {
    const uint32_t n = (frames < CHUNK) ? frames : CHUNK;

    if (!DrumSynth_IsActive()) return;
    for (uint32_t i = 0U; i < n; i++) m[i] = 0.0f;
    if (kick_env >= DRUM_FLOOR) RenderKick(m, n);
    if (snare_env >= DRUM_FLOOR || snare_tone_env >= DRUM_FLOOR) RenderSnare(m, n);
    if (hat_env >= DRUM_FLOOR) RenderHat(m, n);

    for (uint32_t i = 0U; i < n; i++)
    {
      const int32_t d = (int32_t)(m[i] * scale);
      int32_t l = (int32_t)stereo[2U * i] + d;
      int32_t r = (int32_t)stereo[2U * i + 1U] + d;
      if (l > 32767) l = 32767;
      if (l < -32768) l = -32768;
      if (r > 32767) r = 32767;
      if (r < -32768) r = -32768;
      stereo[2U * i] = (int16_t)l;
      stereo[2U * i + 1U] = (int16_t)r;
    }
    stereo += 2U * n;
    frames -= n;
  }
}
