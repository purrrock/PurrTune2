// Тесты тестовой мелодии (Music/test_melody.c, шаг B3): порядок и время событий, баланс Note On/Off,
// независимость от размера блока, повтор по кругу, и вместе с E-Piano (Synth/synth_adapter): нет клиппинга,
// все аккорды, в том числе forte, в линейной части лимитера, отпускание без скачка, тишина в конце круга.
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <set>
#include <vector>

#include "check.h"
#include "synth_adapter.h"
#include "test_melody.h"

namespace {

constexpr uint32_t kFramesPerMs = 48;
constexpr uint32_t kLoopFrames = TEST_MELODY_LOOP_MS * kFramesPerMs;
constexpr int kKnee = 19660;                        // 0,6 полной шкалы: до него лимитер E-Piano линеен

struct Ev {
    uint64_t frame;     // начало блока, в котором событие сыграно (от начала первого круга)
    char type;          // 'n' Note On, 'f' Note Off, 'a' All Notes Off
    int note, vel;
    bool operator==(const Ev &o) const {
        return frame == o.frame && type == o.type && note == o.note && vel == o.vel;
    }
};

std::vector<Ev> g_events;
uint64_t g_block_start;

void RecOn(uint8_t n, uint8_t v) { g_events.push_back({g_block_start, 'n', n, v}); }
void RecOff(uint8_t n) { g_events.push_back({g_block_start, 'f', n, 0}); }
void RecAll() { g_events.push_back({g_block_start, 'a', 0, 0}); }

const TestMelody_Sink kRecordSink{RecOn, RecOff, RecAll};

// Проиграть `loops` кругов блоками по `block` кадров, записать события.
std::vector<Ev> Play(uint32_t block, int loops) {
    g_events.clear();
    TestMelody_Init(&kRecordSink);
    g_block_start = 0;
    const uint64_t total = (uint64_t)kLoopFrames * loops;
    for (; g_block_start < total; g_block_start += block) TestMelody_Update(block);
    return g_events;
}

// Баланс и одновременность: считаем звучащие ноты по событиям.
void test_script_is_sane() {
    const auto ev = Play(128, 1);
    CHECK(ev.size() > 40);
    std::set<int> active;
    size_t max_active = 0;
    int distinct_velocities_on_a4 = 0;
    std::set<int> a4_vel;
    uint64_t last = 0;
    bool balanced = true, ordered = true;
    for (const Ev &e : ev) {
        if (e.frame < last) ordered = false;
        last = e.frame;
        if (e.type == 'n') {
            if (active.count(e.note)) balanced = false;     // нота уже звучит
            active.insert(e.note);
            CHECK(e.vel >= 1 && e.vel <= 127 && e.note >= 36 && e.note <= 96);
            if (e.note == 69) a4_vel.insert(e.vel);
        } else if (e.type == 'f') {
            if (!active.count(e.note)) balanced = false;    // Note Off без Note On
            active.erase(e.note);
        } else {
            active.clear();
        }
        max_active = std::max(max_active, active.size());
    }
    // Каждый из шести разделов скрипта начинается с чистого листа: иначе какая-то нота "залипла" бы
    // до All Notes Off (начала разделов - как в Music/test_melody.c)
    bool sections_start_clean = true;
    std::set<int> held;
    size_t k = 0;
    for (uint32_t section_ms : {0u, 4000u, 8000u, 11500u, 14500u, 20500u}) {
        for (; k < ev.size() && ev[k].frame < (uint64_t)section_ms * kFramesPerMs; ++k) {
            if (ev[k].type == 'n') held.insert(ev[k].note);
            else if (ev[k].type == 'f') held.erase(ev[k].note);
            else held.clear();
        }
        if (!held.empty()) sections_start_clean = false;
    }
    CHECK(sections_start_clean);
    distinct_velocities_on_a4 = (int)a4_vel.size();
    CHECK(ordered);
    CHECK(balanced);
    CHECK(active.empty());                                  // к концу круга ничего не удержано
    CHECK(max_active == TEST_MELODY_MAX_NOTES);
    CHECK(max_active <= 8);
    CHECK(distinct_velocities_on_a4 >= 4);                  // мягко, средне, сильно и в гамме
    CHECK(ev.back().type == 'a');                           // круг кончается All Notes Off
}

// Событие играется в первом блоке, который начинается не раньше его времени: не позже чем на блок.
void test_event_times() {
    const auto ref = Play(1, 1);                            // блок в 1 кадр: время ровно номинальное
    CHECK(ref.front().frame == 0);
    // скрипт упорядочен по времени, и каждое событие сыграно ровно в своё время (ничто не задержано)
    CHECK(ref.size() == TestMelody_GetEventCount());
    bool exact = ref.size() == TestMelody_GetEventCount();
    for (uint32_t i = 0; exact && i < TestMelody_GetEventCount(); ++i) {
        exact = ref[i].frame == (uint64_t)TestMelody_GetEventTimeMs(i) * kFramesPerMs;
        if (i > 0) exact = exact && TestMelody_GetEventTimeMs(i) >= TestMelody_GetEventTimeMs(i - 1);
    }
    CHECK(exact);
    CHECK(TestMelody_GetEventTimeMs(TestMelody_GetEventCount() - 1) + 1000 < TEST_MELODY_LOOP_MS);
    for (uint32_t block : {37u, 128u, 1000u}) {
        const auto ev = Play(block, 1);
        CHECK(ev.size() == ref.size());
        bool ok = ev.size() == ref.size();
        for (size_t i = 0; ok && i < ev.size(); ++i) {
            ok = ev[i].type == ref[i].type && ev[i].note == ref[i].note && ev[i].vel == ref[i].vel &&
                 ev[i].frame >= ref[i].frame && ev[i].frame < ref[i].frame + block;
        }
        CHECK(ok);
    }
}

// Круги повторяются одинаково и считаются.
void test_loops() {
    const auto ev = Play(128, 3);
    CHECK(TestMelody_GetLoops() == 3);
    const auto one = Play(128, 1);
    CHECK(ev.size() == 3 * one.size());
    bool same = true;
    for (int l = 1; l < 3; ++l)
        for (size_t i = 0; i < one.size(); ++i) {
            const Ev &a = ev[(size_t)l * one.size() + i];
            const Ev &b = one[i];
            // второй и третий круги сдвинуты ровно на длину круга, с точностью до границы блока
            same = same && a.type == b.type && a.note == b.note && a.vel == b.vel &&
                   a.frame >= b.frame + (uint64_t)l * kLoopFrames - 128 &&
                   a.frame <= b.frame + (uint64_t)l * kLoopFrames + 128;
        }
    CHECK(same);
}

// ---- с E-Piano ----

std::vector<int16_t> g_audio;       // стерео, весь рендер
int g_max_voices;

void SynOn(uint8_t n, uint8_t v) { Synth_NoteOn(n, v); }
void SynOff(uint8_t n) { Synth_NoteOff(n); }
void SynAll() { Synth_AllNotesOff(); }

// Как в прошивке: события перед каждым блоком, рендер синтезатора (PendSV).
void RenderLoops(int loops) {
    const TestMelody_Sink sink{SynOn, SynOff, SynAll};
    Synth_Init();
    TestMelody_Init(&sink);
    const uint32_t block = 128;
    g_audio.assign((size_t)2 * kLoopFrames * loops, 0);
    g_max_voices = 0;
    for (uint64_t f = 0; f < (uint64_t)kLoopFrames * loops; f += block) {
        TestMelody_Update(block);
        Synth_Render(&g_audio[2 * f], block);
        g_max_voices = std::max(g_max_voices, (int)Synth_GetActiveVoices());
    }
}

int Peak(uint32_t from_ms, uint32_t to_ms, uint32_t loop = 0) {
    int p = 0;
    for (uint64_t i = (uint64_t)loop * kLoopFrames + (uint64_t)from_ms * kFramesPerMs;
         i < (uint64_t)loop * kLoopFrames + (uint64_t)to_ms * kFramesPerMs; ++i)
        p = std::max({p, std::abs((int)g_audio[2 * i]), std::abs((int)g_audio[2 * i + 1])});
    return p;
}

int MaxStep(uint32_t from_ms, uint32_t to_ms, uint32_t loop = 0) {
    int p = 0;
    for (uint64_t i = (uint64_t)loop * kLoopFrames + (uint64_t)from_ms * kFramesPerMs + 1;
         i < (uint64_t)loop * kLoopFrames + (uint64_t)to_ms * kFramesPerMs; ++i)
        p = std::max(p, std::abs((int)g_audio[2 * i] - g_audio[2 * (i - 1)]));
    return p;
}

void test_with_synth() {
    RenderLoops(2);
    CHECK(Synth_GetDroppedEvents() == 0);
    CHECK(g_max_voices == (int)TEST_MELODY_MAX_NOTES);
    CHECK(Synth_GetActiveVoices() == 0);

    // Звук есть во всех разделах, а в паузах нет
    for (uint32_t t : {0u, 4000u, 6000u, 8000u, 11500u, 14500u, 20500u}) CHECK(Peak(t + 100, t + 500) > 300);
    CHECK(Peak(23000, 24000) < 8);       // хвост после All Notes Off затух до тишины
    CHECK(Peak(3700, 3990) < 300);       // между гаммой и velocity
    CHECK(Peak(7500, 7990) < 8);         // пауза перед аккордом

    // Никакого жёсткого клиппинга ни на одном участке
    CHECK(Peak(0, TEST_MELODY_LOOP_MS) < 32000);

    // Аккорд из 4 нот (mp) и раздел 5 остаются в линейной части лимитера
    CHECK(Peak(8000, 10500) < kKnee);
    CHECK(Peak(12100, 13600) < kKnee);
    CHECK(Peak(14500, 19500) < kKnee);
    // Громкие одиночные ноты тоже
    CHECK(Peak(6000, 6600) < kKnee);
    // Аккорд forte (4 ноты, velocity 100) при громкости по умолчанию тоже ниже порога лимитера: без искажений.
    // (При полной громкости пик до лимитера 1,17 шкалы, остаток лимитера -26 дБ: это слышно как искажение.)
    CHECK(Peak(20500, 22500) < kKnee);
    CHECK(Peak(20500, 22500) > 8000);                   // и при этом не тихий

    // Одиночные удары: чем сильнее, тем громче
    const int soft = Peak(4000, 4500), mid = Peak(5000, 5500), hard = Peak(6000, 6500);
    CHECK(soft < mid && mid < hard);

    // Второй круг звучит так же, как первый (тот же Init, те же события)
    CHECK(std::abs(Peak(8000, 10500, 1) - Peak(8000, 10500, 0)) < 400);
}

// Отпускание без скачка: сразу после Note Off / All Notes Off шаг между соседними отсчётами не больше,
// чем в предыдущие 20 мс (огибающая релиза плавная, щелчка нет).
void test_releases_are_smooth() {
    RenderLoops(1);
    for (uint32_t t : {3140u, 10500u, 13600u, 19500u, 22500u}) {
        const int before = MaxStep(t - 20, t);
        const int after = MaxStep(t, t + 20);
        CHECK(before > 0);
        CHECK(after <= before + before / 20 + 10);
    }
}

}  // namespace

int main() {
    test_script_is_sane();
    test_event_times();
    test_loops();
    test_with_synth();
    test_releases_are_smooth();
    return purrmidi_test::Finish("test_test_melody");
}
