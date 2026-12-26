#!/bin/sh
# Build the browser module from the same sources as the firmware composer.
# Needs Emscripten (emcc). Result: docs/purrtune.js (wasm embedded)
set -eu
ROOT=$(CDPATH= cd -- "$(dirname "$0")/.." && pwd)
OUT="$ROOT/docs"
mkdir -p "$OUT"

if ! command -v emcc >/dev/null 2>&1; then
    if [ -f /opt/emsdk/emsdk_env.sh ]; then
        # shellcheck disable=SC1091
        . /opt/emsdk/emsdk_env.sh
    elif [ -f "$HOME/emsdk/emsdk_env.sh" ]; then
        # shellcheck disable=SC1091
        . "$HOME/emsdk/emsdk_env.sh"
    else
        echo "emcc not found. Install Emscripten: https://emscripten.org/docs/getting_started/downloads.html" >&2
        exit 1
    fi
fi

emcc -O2 -fno-math-errno \
    "$ROOT/Web/purr_export.cpp" \
    "$ROOT/Composer/composer.c" \
    "$ROOT/Composer/key.c" \
    "$ROOT/Composer/harmony.c" \
    "$ROOT/Composer/bass.c" \
    "$ROOT/Composer/arpeggio.c" \
    "$ROOT/Composer/balance.c" \
    "$ROOT/Composer/motif.c" \
    "$ROOT/Composer/drums.c" \
    "$ROOT/Music/rhythm.c" \
    "$ROOT/Music/sequencer.c" \
    "$ROOT/Music/voice_manager.c" \
    "$ROOT/Music/music_log.c" \
    "$ROOT/Music/music_clock.c" \
    "$ROOT/Music/bar_queue.c" \
    "$ROOT/Music/seq_log.c" \
    "$ROOT/Music/live_player.c" \
    "$ROOT/Synth/synth_adapter.cpp" \
    "$ROOT/Synth/PurrMidi/epiano_synth.cpp" \
    "$ROOT/Synth/Violin/violin_synth.cpp" \
    "$ROOT/Synth/Drums/drum_synth.c" \
    -DSYNTH_VIOLIN_ENABLE=1 \
    -DSYNTH_DRUMS_ENABLE=1 \
    -DLIVE_PLAYER_INFINITE=1 \
    -DEPIANO_MAX_NOTE_ON_PER_BLOCK=2 \
    -I "$ROOT/Composer" \
    -I "$ROOT/Music" \
    -I "$ROOT/Synth" \
    -I "$ROOT/Synth/PurrMidi" \
    -I "$ROOT/Synth/Violin" \
    -I "$ROOT/Synth/Drums" \
    -o "$OUT/purrtune.js" \
    -s MODULARIZE=1 \
    -s EXPORT_NAME=createPurrTune \
    -s ENVIRONMENT=web,node \
    -s EXPORTED_FUNCTIONS='["_purr_init","_purr_render","_purr_samples","_purr_log_take","_purr_set_harmony","_purr_set_bass","_purr_set_arpeggio","_purr_set_volume","_purr_set_violin","_purr_set_drums","_purr_time_ms","_purr_underruns","_purr_voices","_purr_bars","_purr_dropped"]' \
    -s EXPORTED_RUNTIME_METHODS='["UTF8ToString","HEAPF32"]' \
    -s ALLOW_MEMORY_GROWTH=1 \
    -s INITIAL_MEMORY=8388608 \
    -s STACK_SIZE=1048576 \
    -s FILESYSTEM=0 \
    -s NO_EXIT_RUNTIME=1 \
    -s ASSERTIONS=0 \
    -s SINGLE_FILE=1

echo "wrote $OUT/purrtune.js"
