cmake_minimum_required(VERSION 3.22)

#
# This file is generated only once,
# and is not re-generated if converter is called multiple times.
#
# User is free to modify the file as much as necessary
#

# Setup compiler settings
set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)


# Define the build type
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE "Debug")
endif()

# Set the project name
set(CMAKE_PROJECT_NAME PurrTune2)

# Enable compile command to ease indexing with e.g. clangd
set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)

# Core project settings
project(${CMAKE_PROJECT_NAME})
message("Build type: " ${CMAKE_BUILD_TYPE})

# Enable CMake support for C, C++ and ASM languages
enable_language(C CXX ASM)

# Create an executable object type
add_executable(${CMAKE_PROJECT_NAME})

# Add STM32CubeMX generated sources
add_subdirectory(cmake/stm32cubemx)

# Link directories setup
target_link_directories(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined library search paths
)

# Add sources to executable
target_sources(${CMAKE_PROJECT_NAME} PRIVATE
    Platform/diag.c
    Platform/music_console.c
    Composer/composer.c
    Composer/key.c
    Composer/harmony.c
    Composer/bass.c
    Composer/arpeggio.c
    Composer/balance.c
    Composer/motif.c
    Composer/drums.c
    Music/rhythm.c
    Music/sequencer.c
    Music/music_clock.c
    Music/bar_queue.c
    Music/seq_log.c
    Music/live_player.c
    Music/voice_manager.c
    Music/script_player.c
    Music/test_melody.c
    Music/test_stress.c
    Audio/audio.c
    Audio/audio_halves.c
    Audio/audio_i2s.c
    Audio/test_tone.c
    Synth/PurrMidi/epiano_synth.cpp
    Synth/synth_adapter.cpp
    Music/music_log.c
    # Следующие шаги плана добавляют сюда:
)

# Add include paths
target_include_directories(${CMAKE_PROJECT_NAME} PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/Platform
    ${CMAKE_CURRENT_SOURCE_DIR}/Audio
    ${CMAKE_CURRENT_SOURCE_DIR}/Synth
    ${CMAKE_CURRENT_SOURCE_DIR}/Synth/PurrMidi
    ${CMAKE_CURRENT_SOURCE_DIR}/Synth/Violin
    ${CMAKE_CURRENT_SOURCE_DIR}/Synth/Drums
    ${CMAKE_CURRENT_SOURCE_DIR}/Composer
    ${CMAKE_CURRENT_SOURCE_DIR}/Music
)

# What the firmware plays: 0 test tone, 1 test melody on the E-Piano, 2 composer (default)
# (see Audio/audio_i2s.h). Example: cmake --preset Release -DPURRTUNE_AUDIO_SOURCE=0
set(PURRTUNE_AUDIO_SOURCE 2 CACHE STRING "Audio source: 0 tone, 1 test melody, 2 composer, 3 stress, 4 violin test, 5 drums test, 6 solo parts")

# E-Piano voices and new notes per block (the 4-voice ensemble limit): only the drums test source (5) uses
# them, all the other sources keep the 8 voices of PurrMidi. 0 notes per block means no limit.
set(PURRTUNE_ENSEMBLE_VOICES 4 CACHE STRING "E-Piano voices while the violin and the drums play (source 5)")
set(PURRTUNE_ENSEMBLE_NOTE_ON_PER_BLOCK 2 CACHE STRING "New E-Piano notes per block of 128 frames (source 5), 0: no limit")
set(PURRTUNE_EPIANO_VOICES 8)
set(PURRTUNE_EPIANO_NOTE_ON_PER_BLOCK 0)

# The composer (source 2): the violin leads some of the compositions, and the drums play. 0 switches them off.
set(PURRTUNE_LEAD_VIOLIN 1 CACHE STRING "Violin as the lead of some compositions: 0 off, 1 on")
set(PURRTUNE_DRUM_PART 1 CACHE STRING "Drum part: 0 off, 1 on")

# The violin and the drums are built into the adapter only for the sources that play them
set(PURRTUNE_VIOLIN 0)
set(PURRTUNE_DRUMS 0)
if(PURRTUNE_AUDIO_SOURCE EQUAL 2)
    set(PURRTUNE_VIOLIN 1)
    set(PURRTUNE_DRUMS 1)
    # as measured with the ensemble (Logs/G3.log)
    set(PURRTUNE_EPIANO_NOTE_ON_PER_BLOCK ${PURRTUNE_ENSEMBLE_NOTE_ON_PER_BLOCK})
    target_sources(${CMAKE_PROJECT_NAME} PRIVATE Synth/Violin/violin_synth.cpp Synth/Drums/drum_synth.c)
elseif(PURRTUNE_AUDIO_SOURCE EQUAL 4)
    set(PURRTUNE_VIOLIN 1)
    target_sources(${CMAKE_PROJECT_NAME} PRIVATE Music/test_violin.c Synth/Violin/violin_synth.cpp)
elseif(PURRTUNE_AUDIO_SOURCE EQUAL 5)
    set(PURRTUNE_VIOLIN 1)
    set(PURRTUNE_DRUMS 1)
    set(PURRTUNE_EPIANO_VOICES ${PURRTUNE_ENSEMBLE_VOICES})
    set(PURRTUNE_EPIANO_NOTE_ON_PER_BLOCK ${PURRTUNE_ENSEMBLE_NOTE_ON_PER_BLOCK})
    target_sources(${CMAKE_PROJECT_NAME} PRIVATE Music/test_drums.c Synth/Violin/violin_synth.cpp Synth/Drums/drum_synth.c)
elseif(PURRTUNE_AUDIO_SOURCE EQUAL 6)
    set(PURRTUNE_VIOLIN 1)
    set(PURRTUNE_DRUMS 1)
    target_sources(${CMAKE_PROJECT_NAME} PRIVATE Music/test_solo.c Synth/Violin/violin_synth.cpp Synth/Drums/drum_synth.c)
endif()

# Reverb from PurrMidi (step B5): 0 off (the decision: it takes a third of the time budget, 87k cycles of
# a 267k block, and the worst case with it is 100.7%), 1 built in (+38 KB RAM).
# PURRTUNE_REVERB_LEVEL is its depth 0..127 (20 = "a little"). CMake keeps the values in its cache. Example:
#   cmake --preset Release -DPURRTUNE_REVERB=1 -DPURRTUNE_REVERB_LEVEL=30
set(PURRTUNE_REVERB 0 CACHE STRING "Reverb: 0 off, 1 on")
set(PURRTUNE_REVERB_LEVEL 20 CACHE STRING "Reverb depth 0..127")

# Small reverb of the violin alone (Synth/Violin/violin_room.h): 1 on (default), 0 off. Off by itself
# with PURRTUNE_REVERB=1.
set(PURRTUNE_VIOLIN_ROOM 1 CACHE STRING "Violin reverb: 0 off, 1 on")

# The harmony part (chords under the melody, step D2): 1 on (default), 0 melody only
set(PURRTUNE_HARMONY 1 CACHE STRING "Harmony part: 0 off, 1 on")

# The bass part (one low note under the chords, step D3): 1 on (default), 0 off
set(PURRTUNE_BASS 1 CACHE STRING "Bass part: 0 off, 1 on")

# The arpeggio part (high chord tones, step D4): 0 off, 1 sparse, 2 normal (default)
set(PURRTUNE_ARPEGGIO 2 CACHE STRING "Arpeggio density: 0 off, 1 sparse, 2 normal")

# How compositions follow each other (step E3): 1 INFINITE (default), 0 TRACK (endings and pauses)
set(PURRTUNE_INFINITE 1 CACHE STRING "Mode: 0 TRACK, 1 INFINITE")

# Add project symbols (macros)
target_compile_definitions(${CMAKE_PROJECT_NAME} PRIVATE
    # Add user defined symbols
    AUDIO_SOURCE=${PURRTUNE_AUDIO_SOURCE}
    SYNTH_VIOLIN_ENABLE=${PURRTUNE_VIOLIN}
    VIOLIN_ROOM_ENABLE=${PURRTUNE_VIOLIN_ROOM}
    SYNTH_DRUMS_ENABLE=${PURRTUNE_DRUMS}
    EPIANO_NUM_VOICES=${PURRTUNE_EPIANO_VOICES}
    EPIANO_MAX_NOTE_ON_PER_BLOCK=${PURRTUNE_EPIANO_NOTE_ON_PER_BLOCK}
    SYNTH_REVERB_ENABLE=${PURRTUNE_REVERB}
    SYNTH_REVERB_DEFAULT_LEVEL=${PURRTUNE_REVERB_LEVEL}U
    LIVE_PLAYER_HARMONY=${PURRTUNE_HARMONY}
    LIVE_PLAYER_BASS=${PURRTUNE_BASS}
    LIVE_PLAYER_ARPEGGIO=${PURRTUNE_ARPEGGIO}
    LIVE_PLAYER_VIOLIN=${PURRTUNE_LEAD_VIOLIN}
    LIVE_PLAYER_DRUMS=${PURRTUNE_DRUM_PART}
    LIVE_PLAYER_INFINITE=${PURRTUNE_INFINITE}
)

# Горячий аудио-код (рендер синтезатора, реверб, адаптер, аудиодвижок) собираем с -O2 -fno-math-errno
# и в Debug, и в Release: общий Release у проекта -Os, а Debug -O0, на которых нагрузку не измерить.
# Источниковое COMPILE_OPTIONS идёт после CMAKE_<LANG>_FLAGS_<CONFIG>, поэтому -O2 перекрывает -Os/-O0.
# Реверб (шаг E5) добавится сюда же.
set(PURRTUNE_HOT_SOURCES
    ${CMAKE_CURRENT_SOURCE_DIR}/Audio/audio.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Audio/audio_halves.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Synth/PurrMidi/epiano_synth.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Synth/Violin/violin_synth.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/Synth/Drums/drum_synth.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Synth/synth_adapter.cpp
    # The sequencer runs in PendSV before every block
    ${CMAKE_CURRENT_SOURCE_DIR}/Music/sequencer.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Music/rhythm.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Music/voice_manager.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Music/music_clock.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Music/bar_queue.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Music/seq_log.c
    ${CMAKE_CURRENT_SOURCE_DIR}/Music/live_player.c
)
if(PURRTUNE_HOT_SOURCES)
    set_source_files_properties(${PURRTUNE_HOT_SOURCES}
        PROPERTIES COMPILE_OPTIONS "-O2;-fno-math-errno")
endif()

# Remove wrong libob.a library dependency when using cpp files
list(REMOVE_ITEM CMAKE_C_IMPLICIT_LINK_LIBRARIES ob)

# Add linked libraries
target_link_libraries(${CMAKE_PROJECT_NAME}
    stm32cubemx

    # Add user defined libraries
)
