# Сборка на ПК: композитор, секвенсор, утилита purrtune_host и хост-тесты.
# Прошивка собирается отдельно (корневой CMakeLists.txt). Пример:
#   cmake -S Host -B build/host -G Ninja
#   cmake --build build/host
#   ctest --test-dir build/host --output-on-failure
#   build/host/purrtune_host --seed 0x50555252 --bars 32 --midi out.mid
cmake_minimum_required(VERSION 3.20)
project(PurrTune2Host C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()

set(ROOT ${CMAKE_CURRENT_SOURCE_DIR}/..)

if(MSVC)
    add_compile_options(/W4)
else()
    add_compile_options(-Wall -Wextra)
endif()

# Музыка: тот же код, что и в прошивке
add_library(purrtune_music STATIC
    ${ROOT}/Composer/composer.c
    ${ROOT}/Composer/key.c
    ${ROOT}/Composer/harmony.c
    ${ROOT}/Composer/bass.c
    ${ROOT}/Composer/arpeggio.c
    ${ROOT}/Composer/balance.c
    ${ROOT}/Composer/motif.c
    ${ROOT}/Composer/drums.c
    ${ROOT}/Music/rhythm.c
    ${ROOT}/Music/sequencer.c
    ${ROOT}/Music/voice_manager.c
    ${ROOT}/Music/music_log.c
    ${ROOT}/Music/music_clock.c
    ${ROOT}/Music/bar_queue.c
    ${ROOT}/Music/seq_log.c
    ${ROOT}/Music/live_player.c
)
target_include_directories(purrtune_music PUBLIC ${ROOT}/Composer ${ROOT}/Music)

add_executable(purrtune_host purrtune_host.c midi_writer.c)
target_link_libraries(purrtune_host PRIVATE purrtune_music)

add_library(purrtune_test_tone STATIC ${ROOT}/Audio/test_tone.c)
target_include_directories(purrtune_test_tone PUBLIC ${ROOT}/Audio)

# Планировщик половин аудиобуфера и E-Piano из PurrMidi (копии без изменений)
add_library(purrtune_audio_halves STATIC ${ROOT}/Audio/audio_halves.c)
target_include_directories(purrtune_audio_halves PUBLIC ${ROOT}/Audio)

# Аудиодвижок: половины буфера, рендер, защита от перегрузки
add_library(purrtune_audio STATIC ${ROOT}/Audio/audio.c)
target_link_libraries(purrtune_audio PUBLIC purrtune_audio_halves)

add_library(purrtune_epiano STATIC ${ROOT}/Synth/PurrMidi/epiano_synth.cpp)
target_include_directories(purrtune_epiano PUBLIC ${ROOT}/Synth/PurrMidi)
if(NOT MSVC)
    target_compile_options(purrtune_epiano PRIVATE -O2 -fno-math-errno)
endif()

# Адаптер синтезатора
add_library(purrtune_synth STATIC ${ROOT}/Synth/synth_adapter.cpp)
target_include_directories(purrtune_synth PUBLIC ${ROOT}/Synth)
target_link_libraries(purrtune_synth PUBLIC purrtune_epiano)

# Адаптер с ревербом (шаг B5): тот же файл, другая сборка (SYNTH_REVERB_ENABLE=1)
add_library(purrtune_synth_reverb STATIC ${ROOT}/Synth/synth_adapter.cpp)
target_include_directories(purrtune_synth_reverb PUBLIC ${ROOT}/Synth)
target_compile_definitions(purrtune_synth_reverb PUBLIC SYNTH_REVERB_ENABLE=1)
target_link_libraries(purrtune_synth_reverb PUBLIC purrtune_epiano)

# Тестовая мелодия (шаг B3)
add_library(purrtune_test_melody STATIC ${ROOT}/Music/test_melody.c ${ROOT}/Music/test_stress.c ${ROOT}/Music/script_player.c)
target_include_directories(purrtune_test_melody PUBLIC ${ROOT}/Music)
target_link_libraries(purrtune_test_melody PUBLIC purrtune_synth)

# Скрипка и её замерочная мелодия (шаг G): адаптер, собранный с SYNTH_VIOLIN_ENABLE=1
add_library(purrtune_test_violin STATIC ${ROOT}/Synth/Violin/violin_synth.cpp ${ROOT}/Synth/synth_adapter.cpp
            ${ROOT}/Music/test_violin.c ${ROOT}/Music/script_player.c)
target_include_directories(purrtune_test_violin PUBLIC ${ROOT}/Synth ${ROOT}/Synth/Violin ${ROOT}/Music)
target_compile_definitions(purrtune_test_violin PUBLIC SYNTH_VIOLIN_ENABLE=1)
target_link_libraries(purrtune_test_violin PUBLIC purrtune_epiano)

# Ударные (шаг G): адаптер со скрипкой и ударными, тестовый ритм, запись в WAV
# с собственным E-Piano на 4 голоса и 2 новые ноты за блок, как в прошивке с источником 5
add_library(purrtune_test_drums STATIC ${ROOT}/Synth/Drums/drum_synth.c ${ROOT}/Synth/Violin/violin_synth.cpp
            ${ROOT}/Synth/PurrMidi/epiano_synth.cpp
            ${ROOT}/Synth/synth_adapter.cpp ${ROOT}/Music/test_drums.c ${ROOT}/Music/script_player.c)
target_include_directories(purrtune_test_drums PUBLIC ${ROOT}/Synth ${ROOT}/Synth/Violin ${ROOT}/Synth/Drums ${ROOT}/Music)
target_include_directories(purrtune_test_drums PUBLIC ${ROOT}/Synth/PurrMidi)
target_compile_definitions(purrtune_test_drums PUBLIC SYNTH_VIOLIN_ENABLE=1 SYNTH_DRUMS_ENABLE=1
                           EPIANO_NUM_VOICES=4 EPIANO_MAX_NOTE_ON_PER_BLOCK=2)
if(NOT MSVC)
    target_compile_options(purrtune_test_drums PRIVATE -O2 -fno-math-errno)
endif()
add_executable(purrtune_drums_wav drums_wav.cpp)
target_link_libraries(purrtune_drums_wav PRIVATE purrtune_test_drums)

# Ансамбль композитора, как в прошивке с источником 2: 8 голосов E-Piano, скрипка и ударные
add_library(purrtune_ensemble STATIC ${ROOT}/Synth/Drums/drum_synth.c ${ROOT}/Synth/Violin/violin_synth.cpp
            ${ROOT}/Synth/PurrMidi/epiano_synth.cpp ${ROOT}/Synth/synth_adapter.cpp)
target_include_directories(purrtune_ensemble PUBLIC ${ROOT}/Synth ${ROOT}/Synth/PurrMidi ${ROOT}/Synth/Violin
                           ${ROOT}/Synth/Drums)
target_compile_definitions(purrtune_ensemble PUBLIC SYNTH_VIOLIN_ENABLE=1 SYNTH_DRUMS_ENABLE=1
                           EPIANO_MAX_NOTE_ON_PER_BLOCK=2)
if(NOT MSVC)
    target_compile_options(purrtune_ensemble PRIVATE -O2 -fno-math-errno)
endif()

find_package(Threads REQUIRED)
enable_testing()

function(purrtune_test name)
    add_executable(${name} tests/${name}.cpp)
    target_include_directories(${name} PRIVATE tests)
    target_link_libraries(${name} PRIVATE ${ARGN})
    add_test(NAME ${name} COMMAND ${name})
endfunction()

purrtune_test(test_composer purrtune_music)
purrtune_test(test_motif purrtune_music)
purrtune_test(test_infinite purrtune_music)
purrtune_test(test_variation purrtune_music)
purrtune_test(test_sequencer purrtune_music)
purrtune_test(test_voice_manager purrtune_music)
purrtune_test(test_harmony purrtune_music)
purrtune_test(test_bass purrtune_music)
purrtune_test(test_arpeggio purrtune_music purrtune_synth)
purrtune_test(test_balance purrtune_music)
purrtune_test(test_live_player purrtune_music purrtune_synth Threads::Threads)
purrtune_test(test_test_tone purrtune_test_tone)
purrtune_test(test_audio purrtune_audio)
purrtune_test(test_audio_halves purrtune_audio_halves Threads::Threads)
purrtune_test(test_epiano_host purrtune_epiano)
purrtune_test(test_synth_adapter purrtune_synth)
purrtune_test(test_synth_reverb purrtune_synth_reverb)
purrtune_test(test_test_melody purrtune_test_melody)
purrtune_test(test_test_stress purrtune_test_melody)
purrtune_test(test_violin purrtune_test_violin)
purrtune_test(test_drums purrtune_test_drums)
purrtune_test(test_ensemble purrtune_music purrtune_ensemble)

# Тестовая мелодия на E-Piano в WAV, чтобы послушать на ПК: purrtune_melody_wav out.wav [кругов]
add_executable(purrtune_melody_wav melody_wav.cpp)
target_link_libraries(purrtune_melody_wav PRIVATE purrtune_test_melody)
