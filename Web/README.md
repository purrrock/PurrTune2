# Демо в браузере

Страница в [`docs/`](../docs/) играет автономный композитор через WebAssembly. Это не отдельная реализация музыки: `purr_export.cpp` вызывает те же функции, что прошивка при `PURRTUNE_AUDIO_SOURCE=2`.

Порядок как в `Core/Src/main.c`:

1. `Synth_Init`, `LivePlayer_Init` (движок — `Synth_NoteOn` / `Synth_NoteOff` / `Synth_AllNotesOff`).
2. Перед стартом `LivePlayer_Produce` заполняет очередь тактов.
3. На каждый блок в 128 кадров (48 кГц): `LivePlayer_Produce`, `LivePlayer_Render`, `Synth_Render`.
4. Текст лога — `LivePlayer_DrainLog` и форматтеры из `Music/music_log.c`, те же строки, что USART1.

В сборку входят `Composer/`, нужные файлы `Music/` и E-Piano (`Synth/synth_adapter.cpp`, `Synth/PurrMidi/epiano_synth.cpp`). Скрипка, ударные и реверб не включены: в обычной прошивке их тоже нет.

## Сборка

Нужен Emscripten (`emcc` в `PATH`):

```
sh Web/build.sh
```

Результат: `docs/purrtune.js`. Модуль WebAssembly встроен в этот файл (`SINGLE_FILE`), отдельный `.wasm` не нужен. Файл не хранится в репозитории: его собирает GitHub Actions.

Проверка собранного модуля: `node Web/smoke_test.js`.

Чтобы посмотреть страницу на своём ПК, после сборки запустите `python -m http.server -d docs` и откройте `http://localhost:8000`.

## Публикация

Workflow [`.github/workflows/pages.yml`](../.github/workflows/pages.yml) при каждом push в `main` собирает модуль (Emscripten 4.0.9), проверяет его и публикует каталог `docs/` на GitHub Pages. Его можно запустить и вручную: **Actions → Web demo → Run workflow**. Для pull request выполняются только сборка и проверка.

Один раз: **Settings → Pages → Build and deployment → Source: GitHub Actions**.

Сайт открывается по адресу `https://<user>.github.io/purrtune2/`.
