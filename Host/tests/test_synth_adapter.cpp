// Тесты адаптера синтезатора (Synth/synth_adapter.cpp, шаг B2): тишина без нот, нота звучит и затухает,
// velocity, All Notes Off, счётчики, блоки любого размера, повторный Init возвращает тишину.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <vector>

#include "check.h"
#include "synth_adapter.h"

namespace {

std::vector<int16_t> Render(uint32_t frames) {
    std::vector<int16_t> b(2 * (size_t)frames, 0x1234);   // заведомо не ноль: рендер обязан всё перезаписать
    Synth_Render(b.data(), frames);
    return b;
}

int Peak(const std::vector<int16_t> &b) {
    int p = 0;
    for (int16_t v : b) p = std::max(p, std::abs((int)v));
    return p;
}

double Rms(const std::vector<int16_t> &b) {
    double s = 0;
    for (int16_t v : b) s += (double)v * v;
    return std::sqrt(s / (double)b.size());
}

void test_silence_without_notes() {
    Synth_Init();
    const auto b = Render(4800);
    CHECK(Peak(b) == 0);
    CHECK(Synth_GetActiveVoices() == 0);
    CHECK(Synth_GetDroppedEvents() == 0);
}

// Нота звучит, пока удерживается, и затухает после Note Off; голос освобождается.
void test_note_on_off() {
    Synth_Init();
    Synth_NoteOn(69, 100);
    const auto on = Render(4800);                       // 0,1 с
    CHECK(Peak(on) > 500);
    CHECK(Synth_GetActiveVoices() == 1);
    Synth_NoteOff(69);
    Render(48000 * 3);                                  // хвост
    const auto tail = Render(4800);
    CHECK(Peak(tail) == 0);
    CHECK(Synth_GetActiveVoices() == 0);
}

// Velocity: сильнее удар - громче; velocity 0 равно Note Off.
void test_velocity() {
    Synth_Init();
    Synth_NoteOn(60, 30);
    const double soft = Rms(Render(2400));
    Synth_Init();
    Synth_NoteOn(60, 120);
    const double hard = Rms(Render(2400));
    CHECK(soft > 0 && hard > 2.0 * soft);
    Synth_Init();
    Synth_NoteOn(60, 100);
    Render(2400);
    Synth_NoteOn(60, 0);
    Render(48000 * 3);
    CHECK(Synth_GetActiveVoices() == 0);
}

// All Notes Off отпускает все ноты: звук затихает, голоса освобождаются.
void test_all_notes_off() {
    Synth_Init();
    for (uint8_t n : {57, 60, 64, 69}) Synth_NoteOn(n, 90);
    Render(2400);
    CHECK(Synth_GetActiveVoices() == 4);
    Synth_AllNotesOff();
    CHECK(Peak(Render(480)) > 0);                       // ноты отпущены, а не оборваны: релиз ещё звучит
    Render(48000 * 3);
    CHECK(Synth_GetActiveVoices() == 0);
    CHECK(Peak(Render(4800)) == 0);
    CHECK(Synth_GetDroppedEvents() == 0);
}

// Блоки по 128 кадров дают тот же звук, что один большой рендер; события применяются на границах блоков.
void test_block_sizes() {
    Synth_Init();
    Synth_NoteOn(64, 100);
    const auto whole = Render(128 * 40);
    Synth_Init();
    Synth_NoteOn(64, 100);
    std::vector<int16_t> pieces;
    for (int i = 0; i < 40; ++i) {
        const auto b = Render(128);
        pieces.insert(pieces.end(), b.begin(), b.end());
    }
    CHECK(whole == pieces);
}

// Повторный Init возвращает чистое состояние: тот же звук, что при первом запуске.
void test_init_resets() {
    Synth_Init();
    Synth_NoteOn(48, 100);
    const auto first = Render(4800);
    Synth_NoteOn(55, 100);
    Render(4800);
    Synth_Init();
    CHECK(Synth_GetActiveVoices() == 0);
    Synth_NoteOn(48, 100);
    CHECK(Render(4800) == first);
}

// Восемь одновременных нот (столько голосов у движка) не бросают ничего в очередь событий и не рвут звук в клиппинг.
void test_eight_voices() {
    Synth_Init();
    for (int i = 0; i < 8; ++i) Synth_NoteOn((uint8_t)(48 + 4 * i), 110);
    const auto b = Render(9600);
    CHECK(Synth_GetActiveVoices() == 8);
    CHECK(Synth_GetDroppedEvents() == 0);
    CHECK(Peak(b) < 32767);
}

// Громкость: по умолчанию аккорд из 4 нот forte остаётся в линейной части лимитера (0,6 шкалы), на полной
// громкости (CC 7 = 127) лимитер уже сжимает; SetVolume масштабирует линейно, 0 даёт тишину.
void test_volume() {
    auto chord_peak = [](int volume) {
        Synth_Init();
        if (volume >= 0) Synth_SetVolume((uint8_t)volume);
        for (uint8_t n : {57, 60, 64, 69}) Synth_NoteOn(n, 100);
        return Peak(Render(24000));
    };
    constexpr int kKnee = 19660;
    const int by_default = chord_peak(-1);
    CHECK(by_default < kKnee && by_default > 8000);
    CHECK(chord_peak(127) > kKnee);                       // полная громкость: лимитер работает
    CHECK(chord_peak(SYNTH_DEFAULT_VOLUME) == by_default);
    CHECK(chord_peak(0) == 0);
    // линейность ниже порога: вдвое меньший CC даёт вдвое меньший пик (с точностью до округления)
    const int half = chord_peak(SYNTH_DEFAULT_VOLUME / 2);
    CHECK(std::abs(half * 2 - by_default) <= 8);
    CHECK(chord_peak(200) == chord_peak(127));            // выше 127 обрезается
}

}  // namespace

int main() {
    test_silence_without_notes();
    test_note_on_off();
    test_velocity();
    test_all_notes_off();
    test_block_sizes();
    test_init_resets();
    test_eight_voices();
    test_volume();
    return purrmidi_test::Finish("test_synth_adapter");
}
