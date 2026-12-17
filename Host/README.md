# Сборка на ПК

Композитор, секвенсор и лог собираются на ПК из тех же исходников, что и прошивка.

```
cmake -S Host -B build/host -G Ninja
cmake --build build/host
ctest --test-dir build/host --output-on-failure
```

Утилита `purrtune_host` (на Windows `purrtune_host.exe`):

```
build/host/purrtune_host --seed 0x50555252 --bars 32 --midi out.mid
build/host/purrtune_host --seed 7 --bars 8 --notes
build/host/purrtune_host --bars 100 --midi out.mid --quiet
build/host/purrtune_host --realtime        # в реальном времени, как на плате
```

- `--seed N` — seed композитора (десятичное или `0x...`), по умолчанию `COMPOSER_SEED`.
- `--bars N` — сколько тактов играть (по умолчанию 64).
- `--midi файл` — записать Standard MIDI File (формат 0, один тик = одна миллисекунда).
- `--notes` — печатать каждый note on / note off.
- `--quiet` — без текстового вывода.
- `--realtime` — выполнять в реальном времени.

Текстовый лог совпадает с тем, что прошивка выводит в USART1.

## Тесты

| Тест                | Что проверяет                                                                       |
| ------------------- | ----------------------------------------------------------------------------------- |
| `test_composer`     | структура тактов, лад и диапазон, детерминированность, форма A A B A, «отпечатки» выхода |
| `test_sequencer`    | баланс note on/off, точность времени, арпеджио, устойчивость к jitter и переполнению часов, формат лога |
| `test_voice_manager` | бюджеты частей и лимит 8 голосов (в том числе случайными запросами против модели), дубликаты нот, 1000 тактов через секвенсор, отбрасывание нот при нехватке голосов |
| `test_test_tone`    | тестовый тон 440 Гц: ровно 11 периодов, нет шва, уровень, точность формы |
| `test_audio_halves` | планировщик половин DMA-буфера (из PurrMidi)                                        |
| `test_epiano_host`  | копия E-Piano из PurrMidi                                                           |

Если музыка в композиторе меняется намеренно, `test_composer` напечатает новые «отпечатки» для `kGolden`.
