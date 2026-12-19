// Тесты нагрузочного сценария (Music/test_stress.c, шаг B4): порядок и баланс событий, 8 нот одновременно,
// шторм из 16 событий в блоке, и вместе с E-Piano: все 8 голосов заняты, события не теряются,
// звук без клиппинга, хвосты затухают до тишины к концу круга.
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <map>
#include <set>
#include <vector>

#include "check.h"
#include "synth_adapter.h"
#include "test_stress.h"

namespace {

constexpr uint32_t kFramesPerMs = 48;
constexpr uint32_t kLoopFrames = TEST_STRESS_LOOP_MS * kFramesPerMs;

struct Ev {
    uint64_t frame;
    char type;
    int note;
};

std::vector<Ev> g_events;
uint64_t g_block_start;

void RecOn(uint8_t n, uint8_t) { g_events.push_back({g_block_start, 'n', n}); }
void RecOff(uint8_t n) { g_events.push_back({g_block_start, 'f', n}); }
void RecAll() { g_events.push_back({g_block_start, 'a', 0}); }

std::vector<Ev> Play(uint32_t block, int loops) {
    g_events.clear();
    const TestStress_Sink sink{RecOn, RecOff, RecAll};
    TestStress_Init(&sink);
    g_block_start = 0;
    const uint64_t total = (uint64_t)kLoopFrames * loops;
    for (; g_block_start < total; g_block_start += block) TestStress_Update(block);
    return g_events;
}

// Порядок по времени, ровно в своё время, баланс нот, не больше 8 одновременно и ровно 8 в пике.
void test_script() {
    const auto ev = Play(1, 1);
    CHECK(ev.size() == TestStress_GetEventCount());
    bool exact = ev.size() == TestStress_GetEventCount();
    for (uint32_t i = 0; exact && i < TestStress_GetEventCount(); ++i) {
        exact = ev[i].frame == (uint64_t)TestStress_GetEventTimeMs(i) * kFramesPerMs;
        if (i > 0) exact = exact && TestStress_GetEventTimeMs(i) >= TestStress_GetEventTimeMs(i - 1);
    }
    CHECK(exact);
    CHECK(TestStress_GetEventTimeMs(TestStress_GetEventCount() - 1) + 3000 < TEST_STRESS_LOOP_MS);   // хвосты затухают

    std::set<int> active;
    size_t max_active = 0;
    bool balanced = true;
    std::map<uint64_t, int> ons_per_instant;
    for (const Ev &e : ev) {
        if (e.type == 'n') {
            if (active.count(e.note)) balanced = false;          // нота уже звучит
            active.insert(e.note);
            ++ons_per_instant[e.frame];
        } else if (e.type == 'f') {
            if (!active.count(e.note)) balanced = false;         // Note Off без Note On
            active.erase(e.note);
        } else {
            active.clear();
        }
        max_active = std::max(max_active, active.size());
    }
    CHECK(balanced);
    CHECK(active.empty());
    CHECK(max_active == TEST_STRESS_NOTES);                      // ровно 8 одновременно, не больше
    int most_ons = 0;
    for (const auto &kv : ons_per_instant) most_ons = std::max(most_ons, kv.second);
    CHECK(most_ons == (int)TEST_STRESS_NOTES);                   // 8 новых нот в один момент
    std::set<int> distinct;
    for (const Ev &e : ev) if (e.type == 'n') distinct.insert(e.note);
    CHECK(distinct.size() == 2 * TEST_STRESS_NOTES);             // два набора по 8 разных нот: повтор той же ноты не облегчает работу

    // шторм: 40 шагов, на каждом 8 Note On и 8 Note Off в одном блоке по 128 кадров
    const auto blocks = Play(128, 1);
    std::map<uint64_t, int> events_per_block;
    for (const Ev &e : blocks) ++events_per_block[e.frame];
    int storm_blocks = 0;
    for (const auto &kv : events_per_block) if (kv.second == 16) ++storm_blocks;
    CHECK(storm_blocks == 40);
}

// Размер блока не меняет порядок событий; круги повторяются.
void test_blocks_and_loops() {
    const auto ref = Play(1, 1);
    for (uint32_t block : {37u, 128u, 1000u}) {
        const auto ev = Play(block, 1);
        bool ok = ev.size() == ref.size();
        for (size_t i = 0; ok && i < ev.size(); ++i)
            ok = ev[i].type == ref[i].type && ev[i].note == ref[i].note && ev[i].frame >= ref[i].frame &&
                 ev[i].frame < ref[i].frame + block;
        CHECK(ok);
    }
    Play(128, 3);
    CHECK(TestStress_GetLoops() == 3);
    CHECK(Play(128, 3).size() == 3 * ref.size());
}

// Вместе с E-Piano: все 8 голосов заняты, события не теряются, нет клиппинга, тишина к концу круга.
void SynOn(uint8_t n, uint8_t v) { Synth_NoteOn(n, v); }
void SynOff(uint8_t n) { Synth_NoteOff(n); }
void SynAll() { Synth_AllNotesOff(); }

void test_with_synth() {
    const TestStress_Sink sink{SynOn, SynOff, SynAll};
    Synth_Init();
    TestStress_Init(&sink);
    const int loops = 2;
    std::vector<int16_t> audio((size_t)2 * kLoopFrames * loops);
    int max_voices = 0;
    int blocks_with_8 = 0;
    for (uint64_t f = 0; f < (uint64_t)kLoopFrames * loops; f += 128) {
        TestStress_Update(128);
        Synth_Render(&audio[2 * f], 128);
        max_voices = std::max(max_voices, (int)Synth_GetActiveVoices());
        if (Synth_GetActiveVoices() == 8) ++blocks_with_8;
    }
    CHECK(max_voices == 8);
    CHECK(blocks_with_8 > 2 * 600);                    // долгая нагрузка на все голоса, а не одно касание
    CHECK(Synth_GetDroppedEvents() == 0);              // 16 событий в блоке очередь движка держит
    int peak = 0;
    for (int16_t v : audio) peak = std::max(peak, std::abs((int)v));
    CHECK(peak < 32000);
    int tail = 0;                                      // последняя секунда каждого круга: тишина
    for (int l = 0; l < loops; ++l)
        for (uint64_t i = (uint64_t)(l + 1) * kLoopFrames - kFramesPerMs * 1000; i < (uint64_t)(l + 1) * kLoopFrames; ++i)
            tail = std::max(tail, std::abs((int)audio[2 * i]));
    CHECK(tail < 8);
    CHECK(Synth_GetActiveVoices() == 0);
}

}  // namespace

int main() {
    test_script();
    test_blocks_and_loops();
    test_with_synth();
    return purrmidi_test::Finish("test_test_stress");
}
