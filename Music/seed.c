/**
  ******************************************************************************
  * @file    seed.c
  * @brief   Composer seed
  *
  *          Release: the noisy low bits of the internal temperature sensor,
  *          mixed with the unique device ID. Good enough for music, not for
  *          cryptography.
  ******************************************************************************
  */
#include "seed.h"
#include "composer.h"

#ifdef DEBUG

uint32_t Seed_Get(void)
{
  return COMPOSER_SEED;
}

#else

#include "main.h"

#ifndef HAL_ADC_MODULE_ENABLED
#error "Release needs ADC1 with the Temperature Sensor Channel: enable it in CubeMX"
#endif

#include "adc.h"

#define SEED_SAMPLES  64U
#define FNV_PRIME     16777619U

static uint32_t Mix(uint32_t hash, uint32_t value)
{
  return (hash ^ value) * FNV_PRIME;
}

uint32_t Seed_Get(void)
{
  uint32_t hash = 2166136261U;

  hash = Mix(hash, HAL_GetUIDw0());
  hash = Mix(hash, HAL_GetUIDw1());
  hash = Mix(hash, HAL_GetUIDw2());

  if (HAL_ADCEx_Calibration_Start(&hadc1) != HAL_OK)
  {
    Error_Handler();
  }

  for (uint32_t i = 0U; i < SEED_SAMPLES; i++)
  {
    if ((HAL_ADC_Start(&hadc1) != HAL_OK) ||
        (HAL_ADC_PollForConversion(&hadc1, 2U) != HAL_OK))
    {
      Error_Handler();
    }
    hash = Mix(hash, HAL_ADC_GetValue(&hadc1));
  }
  (void)HAL_ADC_Stop(&hadc1);

  return hash;
}

#endif /* DEBUG */
