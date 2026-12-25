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

Результат: `docs/purrtune.js`. Модуль WebAssembly встроен в этот файл (`SINGLE_FILE`), отдельный `.wasm` не нужен: так страница работает и на GitHub Pages, и там, где сервер не отдаёт тип `application/wasm`. Файл нужно коммитить вместе со страницей — Pages сам C++ не собирает.

## Публикация

**Settings → Pages → Deploy from a branch → `main` → `/docs`.**

Сайт откроется по адресу `https://<user>.github.io/purrtune2/`. Ссылки в странице относительные, поэтому каталог `/docs` подходит и для проектного сайта, и для корня домена.

Файл `docs/.nojekyll` нужен, чтобы Jekyll не трогал выдачу.
