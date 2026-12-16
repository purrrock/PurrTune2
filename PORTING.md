# PORTING.md

Источники файлов, импортированных в PurrTune2.

| Проект   | Коммит                                     |
| -------- | ------------------------------------------ |
| PurrMidi | a6c006cb9f7af0e5bde6f884a789cdc1363cd235   |
| PurrTune | 1298e376d495dce6f4275c52826ccabc6b25adfd   |

Оба проекта принадлежат автору PurrTune2 (лицензия MIT), прав на копирование между ними достаточно.

## Из PurrMidi (без изменений)

| Исходный файл                       | Здесь                                  |
| ----------------------------------- | -------------------------------------- |
| `Engine/synth/epiano_synth.cpp/.h`  | `Synth/PurrMidi/`                      |
| `Engine/synth/synth_common.h`       | `Synth/PurrMidi/`                      |
| `Engine/synth/reverb.h`             | `Synth/PurrMidi/`                      |
| `Engine/audio/audio_halves.c/.h`    | `Audio/`                               |
| `tests/check.h`, `test_audio_halves.cpp`, `test_epiano_host.cpp` | `Host/tests/` |

Проверка: все перечисленные файлы побайтно совпадают с исходниками на указанных коммитах; `test_audio_halves` и `test_epiano_host` собираются и проходят на ПК.

## Из PurrTune

| Исходный файл                      | Здесь                       | Статус                                                        |
| ---------------------------------- | --------------------------- | ------------------------------------------------------------- |
| `Core/Src/composer.c`              | `Composer/composer.c`       | без изменений                                                 |
| `Core/Inc/composer.h`              | `Composer/composer.h`       | подключает `music.h`, а он `buzzer.h`: нужно разорвать (C1)   |
| `Core/Src/rhythm.c`, `Inc/rhythm.h`| `Music/`                    | без изменений                                                 |
| `Core/Inc/music.h`                 | `Music/music.h`             | вынести `Music_Event` без зависимости от `buzzer.h` (C1)      |
| `Core/Src/music.c`                 | `Music/music.c`             | привязан к буззеру и `effects`; будет переписан (C3)          |
| `Core/Src/seed.c`, `Inc/seed.h`    | `Music/`                    | использует HAL АЦП от STM32F1; адаптировать под F4 (F2)       |
| `AGENTS.md`, `.gitignore`          | корень                      | `AGENTS.md` переписан под PurrTune2                           |
| `TODO.md`                          | `docs/PurrTune_TODO.md`     | справка                                                       |

## Результаты сборки E-Piano под Cortex-M4F

Флаги: `-mcpu=cortex-m4 -mfpu=fpv4-sp-d16 -mfloat-abi=hard -O2 -fno-math-errno -fno-exceptions -fno-rtti -fno-threadsafe-statics -std=c++17`.

- `epiano_synth.cpp`: `.text` 4312 Б, `.bss` 9206 Б (из них 8 КБ — таблица синуса).
- Вызовов `double` (`__aeabi_d*`) нет; из libm используются `sinf`, `expf`, `exp2f`.
- Измерения на плате (нагрузка CPU, реверб) — шаг B4/B5, результаты вносить сюда.

## Известные ограничения копий

- `EPIANO_SAMPLE_RATE = 48000` задан константой в `epiano_synth.cpp` и в `reverb.h`; смена частоты потребует правки наших копий (записывать здесь).
