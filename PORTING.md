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

| Исходный файл                       | Здесь                              | Статус                                                                  |
| ----------------------------------- | ---------------------------------- | ----------------------------------------------------------------------- |
| `Core/Src/composer.c`               | `Composer/composer.c`              | переведён на MIDI-ноты, убран MEOW, добавлены `Composer_GetBarInfo`/`ChordName`, `#include <stddef.h>` |
| `Core/Inc/composer.h`               | `Composer/composer.h`              | подключает `music_event.h`, добавлены описания такта и `extern "C"`      |
| `Core/Src/rhythm.c`, `Inc/rhythm.h` | `Music/`                           | без изменений (в `rhythm.h` добавлен `extern "C"`)                       |
| `Core/Inc/music.h` (тип события)    | `Music/music_event.h`              | новый тип с нотами MIDI, без зависимости от буззера                      |
| `Core/Src/music.c`, `Inc/music.h`   | `docs/legacy/music_buzzer.c/.h`    | справка; логика перенесена в `Music/sequencer.c`                         |
| `Core/Src/seed.c`, `Inc/seed.h`     | `Music/`                           | не в сборке: HAL АЦП от STM32F1, адаптировать под F4 (шаг F2)            |
| `AGENTS.md`, `.gitignore`           | корень                             | `AGENTS.md` переписан под PurrTune2                                      |
| `TODO.md`                           | `docs/PurrTune_TODO.md`            | справка                                                                  |

Эквивалентность композитора: перед заменой герц на MIDI-ноты выход нового и старого композитора сравнён на seed 1, 2, 3, 0x50555252, 12345, 99999, 0xdeadbeef, 7, 42, 1000003 по 400 тактов (18 588 событий): после пересчёта герц в ближайшую ноту расхождений 0. Затем намеренно убран MEOW (меняет последовательность случайных чисел), поэтому текущие «отпечатки» в `test_composer.cpp` уже относятся к новой версии.

## Наши файлы, построенные на копиях

| Файл                        | Назначение                                                                 |
| --------------------------- | -------------------------------------------------------------------------- |
| `Synth/synth_adapter.h/.cpp` | единый интерфейс движка (`Synth_Init/NoteOn/NoteOff/AllNotesOff/Render`, счётчики); сейчас E-Piano |
| `Music/script_player.h/.c`, `test_melody.c`, `test_stress.c` | тестовые источники звука: проигрыватель сценариев по кадрам, тестовая мелодия (B3), нагрузка для бенчмарка (B4) |
| `Audio/audio.h/.c`          | аудиодвижок: половины буфера, PendSV, защита от перегрузки; опирается на `audio_halves` из PurrMidi |

Громкость: `Synth_Init` ставит CC 7 = 60 (`SYNTH_DEFAULT_VOLUME`), чтобы аккорды forte не доходили до порога мягкого лимитера E-Piano (0,6 полной шкалы) и не искажались им; это штатный вход движка, копия не изменена. Подробности и измерения - `Plan.md`, шаг B3.

Отличие от PurrMidi: `EnableFlushToZero()` вызывается в каждом блоке `Synth_Render` (как в `SynthEngine_FillStereoBuffer` PurrMidi), а не один раз при инициализации: бит FZ живёт в состоянии FPU контекста, который рендерит (PendSV), и при входе в исключение он берётся из FPDSCR. Один вызов в `Synth_Init` оставлен для контекста инициализации.

## Результаты сборки E-Piano под Cortex-M4F

Флаги: `-mcpu=cortex-m4 -mfpu=fpv4-sp-d16 -mfloat-abi=hard -O2 -fno-math-errno -fno-exceptions -fno-rtti -fno-threadsafe-statics -std=c++17`. Файлы собираются проектом (`CMakeLists.txt`, список `PURRTUNE_HOT_SOURCES` даёт `-O2` и в Debug, и в Release), без предупреждений.

Размеры объектных файлов в сборке проекта:

| Файл                | `.text` | `.data` | `.bss` |
| ------------------- | ------: | ------: | -----: |
| `epiano_synth.cpp`  | 4312 Б  | 16 Б    | 9206 Б (из них 8 КБ - таблица синуса) |
| `synth_adapter.cpp` | 56 Б    | 0       | 0      |
| `audio.c`           | 636 Б   | 0       | 1112 Б (буфер DMA 1 КБ + статистика) |
| `audio_halves.c`    | 192 Б   | 0       | 0      |

Прошивка целиком, Release: с E-Piano и тестовой мелодией (`PURRTUNE_AUDIO_SOURCE=1`, по умолчанию) Flash 26 668 Б (5,1%), RAM 12 912 Б (9,8%); с логом композитора (`=2`) Flash 30 384 Б, RAM 13 192 Б; с тестовым тоном (`=0`) синтезатор линкером выбрасывается: Flash 19 160 Б, RAM 8 808 Б.

- Вызовов `double` (`__aeabi_d*`) нет; из libm используются `sinf`, `expf`, `exp2f`.
- Измерения на плате (нагрузка CPU, реверб) - шаг B4/B5, результаты вносить сюда.

## Известные ограничения копий

- `EPIANO_SAMPLE_RATE = 48000` задан константой в `epiano_synth.cpp` и в `reverb.h`; смена частоты потребует правки наших копий (записывать здесь).
