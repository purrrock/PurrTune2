/**
  ******************************************************************************
  * @file    drum_synth.c
  * @brief   See drum_synth.h
  ******************************************************************************
  */
#include "drum_synth.h"

#define RATE  48000.0f
/* An envelope below this is silence (-72 dB): the voice stops and costs nothing */
#define SILENT  0.00025f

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
      kick_env = v;
      kick_phase = 0.0f;
      kick_sweep = 1.0f;
      break;
    case DRUM_SNARE:
      snare_env = v;
      snare_tone_env = v;
      snare_phase = 0.0f;
      break;
    case DRUM_HAT_CLOSED:
      hat_env = v;
      hat_decay = 0.99850f;   /* 14 ms */
      break;
    case DRUM_HAT_OPEN:
      hat_env = v;
      hat_decay = 0.99980f;   /* 104 ms */
      break;
    default:
      break;
  }
}

void DrumSynth_Mix(int16_t *stereo, uint32_t frames, float level)
{
  const float scale = level * 32767.0f;

  if (kick_env < SILENT && snare_env < SILENT && snare_tone_env < SILENT && hat_env < SILENT) return;

  for (uint32_t i = 0U; i < frames; i++)
  {
    float s = 0.0f;

    if (kick_env >= SILENT)
    {
      /* a sine that falls from 160 to 50 Hz */
      kick_phase += (50.0f + 110.0f * kick_sweep) * (1.0f / RATE);
      if (kick_phase >= 1.0f) kick_phase -= 1.0f;
      s += 0.34f * kick_env * Sine(kick_phase);
      kick_sweep *= 0.99861f;   /* 15 ms */
      kick_env *= 0.99977f;     /* 90 ms */
    }
    if (snare_env >= SILENT || snare_tone_env >= SILENT)
    {
      const float n = Noise();
      snare_lp += 0.25f * (n - snare_lp);
      snare_phase += 185.0f * (1.0f / RATE);
      if (snare_phase >= 1.0f) snare_phase -= 1.0f;
      s += 0.13f * snare_env * (n - snare_lp) + 0.11f * snare_tone_env * Sine(snare_phase);
      snare_env *= 0.99972f;       /* 74 ms */
      snare_tone_env *= 0.99930f;  /* 30 ms */
    }
    if (hat_env >= SILENT)
    {
      /* second difference of the noise: only the top of the spectrum is left */
      const float n = Noise();
      s += 0.035f * hat_env * (n - 2.0f * hat_x1 + hat_x2);
      hat_x2 = hat_x1;
      hat_x1 = n;
      hat_env *= hat_decay;
    }

    const int32_t d = (int32_t)(s * scale);
    for (int ch = 0; ch < 2; ch++)
    {
      int32_t sum = (int32_t)*stereo + d;
      if (sum > 32767) sum = 32767;
      if (sum < -32768) sum = -32768;
      *stereo++ = (int16_t)sum;
    }
  }
}
