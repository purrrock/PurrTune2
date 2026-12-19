// Тесты реверба в адаптере синтезатора (Synth/synth_adapter.cpp с SYNTH_REVERB_ENABLE=1, шаг B5):
// нулевая глубина не меняет звук ни на бит, хвост есть и затухает, глубина работает монотонно, звук устойчив,
// защита по нагрузке отключает эффект и возвращает его, статистика времени.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <vector>

#include "check.h"
#include "epiano_synth.h"
#include "synth_adapter.h"

namespace {

constexpr int kKnee = 19660;

std::vector<int16_t> RenderFrames(uint32_t frames, uint32_t block = 128) {
    std::vector<int16_t> out(2 * (size_t)frames);
    for (uint32_t f = 0; f + block <= frames; f += block) Synth_Render(&out[2 * f], block);
    return out;
}

double Rms(const std::vector<int16_t> &b, uint32_t from, uint32_t to) {
    double s = 0;
    for (uint32_t i = 2 * from; i < 2 * to; ++i) s += (double)b[i] * b[i];
    return std::sqrt(s / (2.0 * (to - from)));
}

int Peak(const std::vector<int16_t> &b) {
    int p = 0;
    for (int16_t v : b) p = std::max(p, std::abs((int)v));
    return p;
}

// Реверб в сборке, по умолчанию уровень 20 (как в PurrMidi), статистика доступна.
void test_enabled_and_default() {
    Synth_Init();
    Synth_ReverbStats st;
    Synth_GetReverbStats(&st);
    CHECK(st.enabled == 1 && st.level == SYNTH_REVERB_DEFAULT_LEVEL && st.shed == 0 && st.blocks == 0);
}

// Нулевая глубина: звук бит-в-бит такой же, как у движка без реверба (сравнение с прямым вызовом движка).
void test_zero_level_is_transparent() {
    Synth_Init();
    Synth_SetReverb(0);
    for (uint8_t n : {57, 60, 64, 69}) Synth_NoteOn(n, 100);
    const auto with_reverb_off = RenderFrames(48000);

    EPianoSynth_Init();
    EPianoSynth_ControlChange(7, SYNTH_DEFAULT_VOLUME);
    for (uint8_t n : {57, 60, 64, 69}) EPianoSynth_NoteOn(n, 100);
    std::vector<int16_t> direct(2 * 48000);
    for (uint32_t f = 0; f < 48000; f += 128) EPianoSynth_FillStereoBuffer(&direct[2 * f], 128);
    CHECK(with_reverb_off == direct);
    Synth_ReverbStats st;
    Synth_GetReverbStats(&st);
    CHECK(st.blocks == 0);                              // при нулевой глубине эффект не работает
}

// Хвост: после Note Off звук с ревербом держится заметно дольше, чем без; потом затухает в тишину.
void test_tail_and_decay() {
    auto run = [](uint8_t level) {
        Synth_Init();
        Synth_SetReverb(level);
        Synth_NoteOn(64, 100);
        Synth_NoteOn(69, 100);
        RenderFrames(24000);                            // 0,5 с звучат
        Synth_NoteOff(64);
        Synth_NoteOff(69);
        return RenderFrames(48000 * 12);
    };
    const auto dry = run(0);
    const auto wet = run(60);
    // окно 0,5..1 с после отпускания: у сухого движка уже тишина, у реверба хвост слышен (RT60 1,8 с)
    const double dry_tail = Rms(dry, 24000, 48000);
    const double wet_tail = Rms(wet, 24000, 48000);
    CHECK(dry_tail < 2.0);
    CHECK(wet_tail > 100.0 * std::max(dry_tail, 0.5));
    // хвост убывает по ходу и к концу полностью затухает
    CHECK(Rms(wet, 48000, 72000) < Rms(wet, 24000, 48000));
    CHECK(Rms(wet, 48000 * 10, 48000 * 12) < 1.0);
}

// Глубина работает монотонно: чем больше уровень, тем больше энергии хвоста.
void test_level_is_monotonic() {
    double prev = -1.0;
    for (uint8_t level : {0, 20, 50, 90, 127}) {
        Synth_Init();
        Synth_SetReverb(level);
        Synth_NoteOn(60, 100);
        RenderFrames(12000);
        Synth_NoteOff(60);
        const auto b = RenderFrames(48000 * 2);
        const double tail = Rms(b, 9600, 48000);          // 0,2..1 с после отпускания
        CHECK(tail > prev);                              // строго: каждая ступень глубины слышна
        prev = tail;
    }
    CHECK(prev > 500.0);
    Synth_SetReverb(200);                               // выше 127 обрезается
    Synth_ReverbStats st;
    Synth_GetReverbStats(&st);
    CHECK(st.level == 127);
}

// Устойчивость: самые тяжёлые условия (8 нот, шторм, полная глубина) - без клиппинга и без неограниченного роста.
void test_stable_under_load() {
    Synth_Init();
    Synth_SetReverb(127);
    int peak = 0;
    for (int step = 0; step < 100; ++step) {
        for (int i = 0; i < 8; ++i) Synth_NoteOff((uint8_t)(40 + 5 * i + (step % 2)));
        for (int i = 0; i < 8; ++i) Synth_NoteOn((uint8_t)(40 + 5 * i + ((step + 1) % 2)), 127);
        const auto b = RenderFrames(5760);              // 120 мс
        peak = std::max(peak, Peak(b));
    }
    CHECK(peak < 32767);
    Synth_AllNotesOff();
    const auto tail = RenderFrames(48000 * 14);
    CHECK(Rms(tail, 48000 * 12, 48000 * 14) < 1.0);
    CHECK(Synth_GetDroppedEvents() == 0);
}

// ---- защита по нагрузке (поддельные часы) ----
uint32_t g_now;
uint32_t g_engine_cost, g_reverb_cost;
int g_call;

// Адаптер читает часы 4 раза за блок: до и после движка, до и после реверба.
uint32_t FakeClock() {
    const int c = g_call++ % 4;                          // 0 = старт движка, 1 = конец, 2 = старт реверба, 3 = конец
    if (c == 1) g_now += g_engine_cost;
    if (c == 3) g_now += g_reverb_cost;
    return g_now;
}

constexpr uint32_t kBudget = 266624;

std::vector<int16_t> g_recorded;

void Tick() {
    int16_t block[256];
    Synth_Render(block, 128);
    g_recorded.insert(g_recorded.end(), block, block + 256);
}

void test_load_guard() {
    Synth_Init();
    g_now = 1000; g_call = 0; g_engine_cost = 100000; g_reverb_cost = 20000;
    Synth_SetClock(FakeClock, kBudget);
    Synth_SetReverb(40);
    Synth_NoteOn(60, 100);
    Synth_ReverbStats st;
    for (int i = 0; i < 300; ++i) Tick();                // движок 37%: реверб работает
    Synth_GetReverbStats(&st);
    CHECK(st.shed == 0 && st.blocks == 300 && st.shed_blocks == 0);
    CHECK(st.max_cycles == 20000 && st.avg_cycles == 20000);

    g_engine_cost = kBudget * 71 / 100;                  // движок один выше 70% бюджета
    Tick();
    Synth_GetReverbStats(&st);
    CHECK(st.shed == 0);                                 // один блок ещё не повод: нужно два подряд
    Tick();
    Synth_GetReverbStats(&st);
    CHECK(st.shed == 1);                                 // два подряд: эффект выключен
    for (int i = 0; i < 50; ++i) Tick();
    Synth_GetReverbStats(&st);
    CHECK(st.shed == 1 && st.shed_blocks >= 50);
    // пока защита держит эффект выключенным, хвоста нет: после Note Off окно 0,5..1 с тихое, как у сухого движка
    Synth_NoteOff(60);
    g_recorded.clear();
    for (int i = 0; i < 375; ++i) Tick();            // 1 с
    CHECK(Rms(g_recorded, 24000, 48000) < 2.0);
    Synth_NoteOn(60, 100);

    g_engine_cost = kBudget * 60 / 100;                  // 60% - ещё выше порога возврата 55%: эффект остаётся выключенным
    for (int i = 0; i < 300; ++i) Tick();
    Synth_GetReverbStats(&st);
    CHECK(st.shed == 1);

    g_engine_cost = kBudget * 50 / 100;                  // ниже 55% и держится 128 блоков: возвращается
    for (int i = 0; i < 127; ++i) Tick();
    Synth_GetReverbStats(&st);
    CHECK(st.shed == 1);
    for (int i = 0; i < 3; ++i) Tick();
    Synth_GetReverbStats(&st);
    CHECK(st.shed == 0);
    // время реверба считается только по блокам, где он работал: пропущенные защитой среднее не разбавляют
    CHECK(st.max_cycles == 20000 && st.avg_cycles == 20000);
    Synth_SetClock(nullptr, 0);
}

// Без часов защита не выключает эффект никогда, статистика времени нулевая.
void test_no_clock() {
    Synth_Init();
    Synth_SetClock(nullptr, 0);
    Synth_SetReverb(40);
    Synth_NoteOn(60, 100);
    for (int i = 0; i < 500; ++i) Tick();
    Synth_ReverbStats st;
    Synth_GetReverbStats(&st);
    CHECK(st.shed == 0 && st.blocks == 500 && st.max_cycles == 0 && st.avg_cycles == 0);
}

}  // namespace

int main() {
    test_enabled_and_default();
    test_zero_level_is_transparent();
    test_tail_and_decay();
    test_level_is_monotonic();
    test_stable_under_load();
    test_load_guard();
    test_no_clock();
    return purrmidi_test::Finish("test_synth_reverb");
}
