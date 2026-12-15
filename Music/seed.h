/**
  ******************************************************************************
  * @file    seed.h
  * @brief   Composer seed: constant in Debug, random in Release
  ******************************************************************************
  */
#ifndef __SEED_H__
#define __SEED_H__

#include <stdint.h>

/* In Release call after MX_ADC1_Init() */
uint32_t Seed_Get(void);

#endif /* __SEED_H__ */
