#ifndef VIOLIN_SYNTH_H
#define VIOLIN_SYNTH_H

#include <stdint.h>
#include <stdbool.h>

/**
 * @file    violin_synth.h
 * @brief   Одноголосная скрипка: волновод смычковой струны и резонансы деки (из PurrMidi, см. PORTING.md).
 *
 * NoteOn / NoteOff / ControlChange - из одного контекста (производитель очереди), Mix - из контекста рендера.
 * Новая нота при звучащем голосе берётся легато на той же струне. Диапазон G1..C8, выход моно в оба канала.
 */

#ifdef __cplusplus
extern "C" {
#endif

/** Число голосов. */
#define VIOLIN_VOICES 1

/** Инициализация или сброс: тишина, параметры по умолчанию. */
void ViolinSynth_Init(void);

/**
 * @brief Нажатие ноты (Note On).
 * @param midi_note Номер MIDI-ноты (0..127).
 * @param velocity  Сила нажатия (1..127; 0 трактуется как Note Off).
 */
void ViolinSynth_NoteOn(uint8_t midi_note, uint8_t velocity);

/** @brief Отпускание ноты (Note Off): смычок снимается со струны, струна затухает. */
void ViolinSynth_NoteOff(uint8_t midi_note);

/** @brief MIDI Control Change (список контроллеров — в описании файла). */
void ViolinSynth_ControlChange(uint8_t control, uint8_t value);

/** @brief Колесо высоты тона: bend = -8192..+8191 (0 — центр), диапазон ±2 полутона. */
void ViolinSynth_PitchBend(int16_t bend);

/** @brief Channel Pressure (aftertouch), 0..127: усиливает смычок звучащих нот. */
void ViolinSynth_ChannelPressure(uint8_t pressure);

/**
 * @brief Добавляет скрипку (48 кГц, L R L R ...) к содержимому буфера с насыщением.
 * @param level Громкость в смеси, 1.0 - как в PurrMidi. Без звучащей ноты и хвоста деки буфер не трогается.
 */
void ViolinSynth_Mix(int16_t *buffer, uint32_t num_frames, float level);

/** @brief Звучит ли сейчас нота (включая затухание после отпускания). Безопасно, если арена чужая (вернёт false). */
bool ViolinSynth_IsNoteActive(uint8_t midi_note);

/** @brief Сколько событий Note On отброшено из-за переполнения очереди (для диагностики и тестов). */
uint32_t ViolinSynth_GetDroppedEventsCount(void);

#ifdef __cplusplus
}
#endif

#endif /* VIOLIN_SYNTH_H */
