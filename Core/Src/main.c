/* USER CODE BEGIN Header */
/**
  ******************************************************************************
  * @file           : main.c
  * @brief          : Main program body
  ******************************************************************************
  * @attention
  *
  * Copyright (c) 2026 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* USER CODE END Header */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include "adc.h"
#include "dma.h"
#include "i2s.h"
#include "usart.h"
#include "gpio.h"

/* Private includes ----------------------------------------------------------*/
/* USER CODE BEGIN Includes */
#include <stdint.h>
#include "audio.h"
#include "audio_i2s.h"
#include "diag.h"
#include "synth_adapter.h"
#include "test_melody.h"
#include "test_stress.h"
#include "test_tone.h"
#include "test_violin.h"
#include "test_drums.h"
#include "test_solo.h"
#include "composer.h"
#include "live_player.h"
#include "music_console.h"
#include "sequencer.h"
#include "voice_manager.h"
/* USER CODE END Includes */

/* Private typedef -----------------------------------------------------------*/
/* USER CODE BEGIN PTD */

/* USER CODE END PTD */

/* Private define ------------------------------------------------------------*/
/* USER CODE BEGIN PD */
#if AUDIO_SOURCE == AUDIO_SOURCE_VIOLIN || AUDIO_SOURCE == AUDIO_SOURCE_DRUMS || AUDIO_SOURCE == AUDIO_SOURCE_SOLO
#define LOAD_CLASS_NAME  "section"
#else
#define LOAD_CLASS_NAME  "voices"
#endif

/* USER CODE END PD */

/* Private macro -------------------------------------------------------------*/
/* USER CODE BEGIN PM */

/* USER CODE END PM */

/* Private variables ---------------------------------------------------------*/

/* USER CODE BEGIN PV */

/* USER CODE END PV */

/* Private function prototypes -----------------------------------------------*/
void SystemClock_Config(void);
/* USER CODE BEGIN PFP */

/* USER CODE END PFP */

/* Private user code ---------------------------------------------------------*/
/* USER CODE BEGIN 0 */

/* Cycle counter for the audio engine: it measures the render time with it */
static uint32_t AudioCycles(void)
{
  return Diag_Cycles();
}

/* Render callbacks of the audio engine. They run in PendSV, next to Synth_Render: the notes and the render
 * are in the same context. After the render they tell the engine how many voices sound (load class). */
#if AUDIO_SOURCE != AUDIO_SOURCE_TONE && AUDIO_SOURCE != AUDIO_SOURCE_VIOLIN && AUDIO_SOURCE != AUDIO_SOURCE_DRUMS && AUDIO_SOURCE != AUDIO_SOURCE_SOLO
static void SynthRender(int16_t *stereo, uint32_t frames)
{
  Synth_Render(stereo, frames);
  Audio_SetLoadClass(Synth_GetActiveVoices());
}
#endif

#if AUDIO_SOURCE == AUDIO_SOURCE_TEST_MELODY
static void MelodyRender(int16_t *stereo, uint32_t frames)
{
  TestMelody_Update(frames);  /* the events of the script, counted in rendered frames */
  SynthRender(stereo, frames);
}
#endif

#if AUDIO_SOURCE == AUDIO_SOURCE_COMPOSER
static void ComposerRender(int16_t *stereo, uint32_t frames)
{
  LivePlayer_Render(frames);  /* the sequencer starts and stops the notes of this block (time = audio frames) */
  SynthRender(stereo, frames);
}
#endif

#if AUDIO_SOURCE == AUDIO_SOURCE_STRESS
static void StressRender(int16_t *stereo, uint32_t frames)
{
  TestStress_Update(frames);
  SynthRender(stereo, frames);
}
#endif

#if AUDIO_SOURCE == AUDIO_SOURCE_VIOLIN
static void ViolinRender(int16_t *stereo, uint32_t frames)
{
  TestViolin_Update(frames);
  Synth_Render(stereo, frames);
  Audio_SetLoadClass(TestViolin_GetSection());  /* here the load is measured by section, not by voices */
}
#endif

#if AUDIO_SOURCE == AUDIO_SOURCE_DRUMS
static void DrumsRender(int16_t *stereo, uint32_t frames)
{
  TestDrums_Update(frames);
  Synth_Render(stereo, frames);
  Audio_SetLoadClass(TestDrums_GetSection());  /* the load is measured by section */
}
#endif

#if AUDIO_SOURCE == AUDIO_SOURCE_SOLO
static void SoloRender(int16_t *stereo, uint32_t frames)
{
  TestSolo_Update(frames);
  Synth_Render(stereo, frames);
  Audio_SetLoadClass(TestSolo_GetSection());  /* the load is measured by section */
}
#endif

/* USER CODE END 0 */

/**
  * @brief  The application entry point.
  * @retval int
  */
int main(void)
{

  /* USER CODE BEGIN 1 */
  uint32_t last_blink_ms = 0u;
  uint32_t last_report_ms = 0u;
  uint32_t last_report_cycles = 0u;
  /* USER CODE END 1 */

  /* MCU Configuration--------------------------------------------------------*/

  /* Reset of all peripherals, Initializes the Flash interface and the Systick. */
  HAL_Init();

  /* USER CODE BEGIN Init */

  /* USER CODE END Init */

  /* Configure the system clock */
  SystemClock_Config();

  /* USER CODE BEGIN SysInit */

  /* USER CODE END SysInit */

  /* Initialize all configured peripherals */
  MX_GPIO_Init();
  MX_DMA_Init();
  MX_I2S2_Init();
  MX_USART1_UART_Init();
  MX_ADC1_Init();
  /* USER CODE BEGIN 2 */
  Diag_Init();
  Diag_Printf("\r\nPurrTune2 boot, SYSCLK=%lu Hz, seed 0x%08lX\r\n",
              (unsigned long)SystemCoreClock, (unsigned long)COMPOSER_SEED);
  {
    /* Audio engine. The render depends on AUDIO_SOURCE (see audio_i2s.h) */
#if AUDIO_SOURCE == AUDIO_SOURCE_TONE
    TestTone_Init();
    const Audio_Config audio_config = {AudioCycles, SystemCoreClock / AUDIO_SAMPLE_RATE, TestTone_Render};
#elif AUDIO_SOURCE == AUDIO_SOURCE_TEST_MELODY
    const TestMelody_Sink melody_sink = {Synth_NoteOn, Synth_NoteOff, Synth_AllNotesOff};
    Synth_Init();
    TestMelody_Init(&melody_sink);
    const Audio_Config audio_config = {AudioCycles, SystemCoreClock / AUDIO_SAMPLE_RATE, MelodyRender};
#elif AUDIO_SOURCE == AUDIO_SOURCE_VIOLIN
    const TestViolin_Sink violin_sink = {Synth_NoteOn, Synth_NoteOff, Synth_ViolinNoteOn, Synth_ViolinNoteOff,
                                         Synth_AllNotesOff};
    Synth_Init();
    TestViolin_Init(&violin_sink);
    const Audio_Config audio_config = {AudioCycles, SystemCoreClock / AUDIO_SAMPLE_RATE, ViolinRender};
#elif AUDIO_SOURCE == AUDIO_SOURCE_DRUMS
    const TestDrums_Sink drums_sink = {Synth_NoteOn, Synth_NoteOff, Synth_ViolinNoteOn, Synth_ViolinNoteOff,
                                       Synth_DrumNoteOn, Synth_AllNotesOff};
    Synth_Init();
    TestDrums_Init(&drums_sink);
    const Audio_Config audio_config = {AudioCycles, SystemCoreClock / AUDIO_SAMPLE_RATE, DrumsRender};
#elif AUDIO_SOURCE == AUDIO_SOURCE_SOLO
    const TestSolo_Sink solo_sink = {Synth_NoteOn, Synth_NoteOff, Synth_ViolinNoteOn, Synth_ViolinNoteOff,
                                     Synth_DrumNoteOn, Synth_AllNotesOff};
    Synth_Init();
    TestSolo_Init(COMPOSER_SEED, &solo_sink);
    const Audio_Config audio_config = {AudioCycles, SystemCoreClock / AUDIO_SAMPLE_RATE, SoloRender};
#elif AUDIO_SOURCE == AUDIO_SOURCE_STRESS
    const TestStress_Sink stress_sink = {Synth_NoteOn, Synth_NoteOff, Synth_AllNotesOff};
    Synth_Init();
    TestStress_Init(&stress_sink);
    const Audio_Config audio_config = {AudioCycles, SystemCoreClock / AUDIO_SAMPLE_RATE, StressRender};
#else
    /* The composer plays on the E-Piano, the violin and the drums: bars are composed here in the main loop and
     * played from PendSV */
    const LivePlayer_Engine live_engine = {Synth_NoteOn, Synth_NoteOff, Synth_AllNotesOff,
                                           Synth_ViolinNoteOn, Synth_ViolinNoteOff, Synth_DrumNoteOn,
                                           Synth_SetViolinLead};
    Synth_Init();
    LivePlayer_Init(COMPOSER_SEED, &live_engine);
    LivePlayer_Produce();  /* the queue is full before the first block is played */
    LivePlayer_Start();
    const Audio_Config audio_config = {AudioCycles, SystemCoreClock / AUDIO_SAMPLE_RATE, ComposerRender};
#endif
#if AUDIO_SOURCE != AUDIO_SOURCE_TONE
    /* The clock lets the synthesizer time its reverb and switch it off if the engine takes too long */
    Synth_SetClock(AudioCycles, (SystemCoreClock / AUDIO_SAMPLE_RATE) * AUDIO_HALF_FRAMES);
#endif
    Audio_Init(&audio_config);
    if (AudioI2S_Start(Audio_GetBuffer(), AUDIO_BUFFER_VALUES) != 0u) {
      Diag_Printf("I2S DMA start failed\r\n");
      Error_Handler();
    }
    Diag_Printf("Audio started: sample rate %lu Hz, block %u frames, budget %lu cycles\r\n",
                (unsigned long)AudioI2S_GetSampleRate(), (unsigned)AUDIO_HALF_FRAMES,
                (unsigned long)(audio_config.cycles_per_frame * AUDIO_HALF_FRAMES));
  }
  last_report_ms = HAL_GetTick();
  last_report_cycles = Diag_Cycles();
  /* USER CODE END 2 */

  /* Infinite loop */
  /* USER CODE BEGIN WHILE */
  while (1)
  {
    /* USER CODE END WHILE */

    /* USER CODE BEGIN 3 */
    uint32_t now_ms = HAL_GetTick();

#if AUDIO_SOURCE == AUDIO_SOURCE_COMPOSER
    LivePlayer_Produce();                                /* compose bars ahead */
    (void)LivePlayer_DrainLog(MusicConsole_GetSink());   /* print what was played (blocks on the UART) */
#endif

#if AUDIO_SOURCE == AUDIO_SOURCE_SOLO
    {
      static uint32_t shown;  /* the section named in the log last */
      const uint32_t section = TestSolo_GetSection();
      if (section != shown) {
        shown = section;
        Diag_Printf("> solo %lu: %s\r\n", (unsigned long)section, TestSolo_GetName(section));
      }
    }
#endif

    if ((now_ms - last_blink_ms) >= 500u) {
      last_blink_ms = now_ms;
      HAL_GPIO_TogglePin(LED_GPIO_Port, LED_Pin);
    }

    if ((now_ms - last_report_ms) >= 10000u) {
      uint32_t cycles = Diag_Cycles();
      uint32_t dt_ms = now_ms - last_report_ms;
      /* такты за миллисекунду = кГц; при SYSCLK 100 МГц ожидается около 100000 */
      uint32_t cpu_khz = (cycles - last_report_cycles) / dt_ms;
      int button_pressed = (HAL_GPIO_ReadPin(BUTTON_GPIO_Port, BUTTON_Pin) == GPIO_PIN_RESET);
      last_report_ms = now_ms;
      last_report_cycles = cycles;
#if AUDIO_SOURCE == AUDIO_SOURCE_COMPOSER
      /* The voice manager (step D1) works for the sequencer only: the test sources bypass it */
      const VoiceMgr_Stats *voices = VoiceMgr_GetStats();
      unsigned long dropped = (unsigned long)voices->refused_duplicate;
      for (unsigned p = 0u; p < (unsigned)VOICE_PART_COUNT; p++) {
        dropped += voices->refused_budget[p];
      }
      Diag_Printf("# t=%lu s, cpu=%lu kHz, button=%d, voices max=%u/%u dropped=%lu\r\n",
                  (unsigned long)(now_ms / 1000u), (unsigned long)cpu_khz, button_pressed,
                  (unsigned)voices->max_active, (unsigned)VOICEMGR_ENGINE_VOICES, dropped);
#else
      Diag_Printf("# t=%lu s, cpu=%lu kHz, button=%d\r\n",
                  (unsigned long)(now_ms / 1000u), (unsigned long)cpu_khz, button_pressed);
#endif
      Audio_Stats audio;
      Audio_GetStats(&audio);
      Diag_Printf("@ audio: blocks=%lu late=%lu silent=%lu (stale=%lu shed=%lu) err=%lu\r\n",
                  (unsigned long)audio.blocks, (unsigned long)audio.late, (unsigned long)audio.silent,
                  (unsigned long)audio.stale, (unsigned long)audio.shed,
                  (unsigned long)AudioI2S_GetErrorCount());
      Diag_Printf("@ render: max=%lu cyc (%lu%%) avg=%lu cyc (%lu%%) >80%%=%lu >100%%=%lu\r\n",
                  (unsigned long)audio.max_cycles,
                  (unsigned long)(audio.max_cycles / (audio.budget_cycles / 100u)),
                  (unsigned long)audio.avg_cycles,
                  (unsigned long)(audio.avg_cycles / (audio.budget_cycles / 100u)),
                  (unsigned long)audio.over80, (unsigned long)audio.over100);
      /* Render time by the number of sounding voices (step B4): only the classes that occurred */
      for (unsigned c = 0u; c < AUDIO_LOAD_CLASSES; c++) {
        if (audio.class_blocks[c] != 0u) {
          Diag_Printf("@ " LOAD_CLASS_NAME "=%u: blocks=%lu max=%lu cyc (%lu%%) avg=%lu cyc (%lu%%)\r\n", c,
                      (unsigned long)audio.class_blocks[c], (unsigned long)audio.class_max_cycles[c],
                      (unsigned long)(audio.class_max_cycles[c] / (audio.budget_cycles / 100u)),
                      (unsigned long)audio.class_avg_cycles[c],
                      (unsigned long)(audio.class_avg_cycles[c] / (audio.budget_cycles / 100u)));
        }
      }
#if AUDIO_SOURCE != AUDIO_SOURCE_TONE
      Diag_Printf("@ synth: active voices=%lu, events dropped=%lu\r\n",
                  (unsigned long)Synth_GetActiveVoices(), (unsigned long)Synth_GetDroppedEvents());
#endif
#if SYNTH_REVERB_ENABLE && (AUDIO_SOURCE != AUDIO_SOURCE_TONE)
      Synth_ReverbStats reverb;
      Synth_GetReverbStats(&reverb);
      Diag_Printf("@ reverb: level=%u shed=%u blocks=%lu shed_blocks=%lu max=%lu cyc (%lu%%) avg=%lu cyc (%lu%%)\r\n",
                  (unsigned)reverb.level, (unsigned)reverb.shed, (unsigned long)reverb.blocks,
                  (unsigned long)reverb.shed_blocks, (unsigned long)reverb.max_cycles,
                  (unsigned long)(reverb.max_cycles / (audio.budget_cycles / 100u)),
                  (unsigned long)reverb.avg_cycles,
                  (unsigned long)(reverb.avg_cycles / (audio.budget_cycles / 100u)));
#endif
#if AUDIO_SOURCE == AUDIO_SOURCE_TEST_MELODY
      Diag_Printf("@ melody: loops=%lu\r\n", (unsigned long)TestMelody_GetLoops());
#endif
#if AUDIO_SOURCE == AUDIO_SOURCE_COMPOSER
      LivePlayer_Stats live;
      LivePlayer_GetStats(&live);
      Diag_Printf("@ composer: bars=%lu queued=%lu underruns=%lu log_dropped=%lu music_time=%lu ms\r\n",
                  (unsigned long)live.bars_produced, (unsigned long)live.queued_bars,
                  (unsigned long)live.underruns, (unsigned long)live.log_dropped,
                  (unsigned long)live.time_ms);
#endif
#if AUDIO_SOURCE == AUDIO_SOURCE_VIOLIN
      Diag_Printf("@ violin: loops=%lu\r\n", (unsigned long)TestViolin_GetLoops());
#endif
#if AUDIO_SOURCE == AUDIO_SOURCE_DRUMS
      Diag_Printf("@ drums: loops=%lu overflow=%lu\r\n", (unsigned long)TestDrums_GetLoops(),
                  (unsigned long)TestDrums_GetOverflow());
#endif
#if AUDIO_SOURCE == AUDIO_SOURCE_SOLO
      Diag_Printf("@ solo: loops=%lu overflow=%lu\r\n", (unsigned long)TestSolo_GetLoops(),
                  (unsigned long)TestSolo_GetOverflow());
#endif
#if AUDIO_SOURCE == AUDIO_SOURCE_STRESS
      Diag_Printf("@ stress: loops=%lu\r\n", (unsigned long)TestStress_GetLoops());
#endif
    }
  }
  /* USER CODE END 3 */
}

/**
  * @brief System Clock Configuration
  * @retval None
  */
void SystemClock_Config(void)
{
  RCC_OscInitTypeDef RCC_OscInitStruct = {0};
  RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

  /** Configure the main internal regulator output voltage
  */
  __HAL_RCC_PWR_CLK_ENABLE();
  __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

  /** Initializes the RCC Oscillators according to the specified parameters
  * in the RCC_OscInitTypeDef structure.
  */
  RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
  RCC_OscInitStruct.HSEState = RCC_HSE_ON;
  RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
  RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
  RCC_OscInitStruct.PLL.PLLM = 25;
  RCC_OscInitStruct.PLL.PLLN = 200;
  RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
  RCC_OscInitStruct.PLL.PLLQ = 4;
  if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK)
  {
    Error_Handler();
  }

  /** Initializes the CPU, AHB and APB buses clocks
  */
  RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_SYSCLK
                              |RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
  RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
  RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
  RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV2;
  RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;

  if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_3) != HAL_OK)
  {
    Error_Handler();
  }
}

/* USER CODE BEGIN 4 */

/* USER CODE END 4 */

/**
  * @brief  This function is executed in case of error occurrence.
  * @retval None
  */
void Error_Handler(void)
{
  /* USER CODE BEGIN Error_Handler_Debug */
  /* User can add his own implementation to report the HAL error return state */
  __disable_irq();
  while (1)
  {
  }
  /* USER CODE END Error_Handler_Debug */
}
#ifdef USE_FULL_ASSERT
/**
  * @brief  Reports the name of the source file and the source line number
  *         where the assert_param error has occurred.
  * @param  file: pointer to the source file name
  * @param  line: assert_param error line source number
  * @retval None
  */
void assert_failed(uint8_t *file, uint32_t line)
{
  /* USER CODE BEGIN 6 */
  /* User can add his own implementation to report the file name and line number,
     ex: printf("Wrong parameters value: file %s on line %d\r\n", file, line) */
  /* USER CODE END 6 */
}
#endif /* USE_FULL_ASSERT */
