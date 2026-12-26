// Тесты партии гармонии (Composer/harmony.c и её проигрывание в секвенсоре, шаг D2): аккорд такта, диапазон ниже мелодии,
// скрипка ведения голосов, ритм, мелодия не меняется от включения гармонии, аккорды стартуют вместе с событием мелодии и
// заканчиваются в срок, бюджет голосов, текстовое описание.
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "check.h"
#include "composer.h"
#include "harmony.h"
#include "music_log.h"
#include "sequencer.h"
#include "voice_manager.h"

namespace {

constexpr uint32_t kSeed = COMPOSER_SEED;
constexpr int kMelodyLowest = 57;       // нижняя нота мелодии (A3)

// Высотные классы аккордов композитора: Am, F, Dm, E
const int kPitchClass[4][3] = {{9, 0, 4}, {5, 9, 0}, {2, 5, 9}, {4, 8, 11}};

Composer_BarInfo Info(Composer_BarKind kind, uint32_t composition, uint8_t part, uint8_t bar, uint8_t chord) {
    Composer_BarInfo i{};
    i.kind = kind; i.composition = composition; i.part = part; i.bar = bar; i.chord = chord; i.tempo = 100;
    return i;
}

bool HasPitchClasses(const Harmony_Event &e, int chord) {
    std::set<int> have, want;
    for (int n = 0; n < 3; ++n) {
        have.insert(e.notes[n] % 12);
        want.insert(kPitchClass[chord][n]);
    }
    return have == want;
}

// Для каждого из четырёх аккордов трезвучие верное, по возрастанию, внутри диапазона и целиком ниже мелодии.
void test_voicings() {
    const uint8_t expected[4][3] = {{45, 48, 52}, {45, 48, 53}, {45, 50, 53}, {47, 52, 56}};   // Am, F, Dm, E
    for (int chord = 0; chord < 4; ++chord) {
        Harmony_Init();
        Harmony_Event ev[HARMONY_MAX_EVENTS];
        const Composer_BarInfo info = Info(COMPOSER_BAR_NORMAL, 1, 0, 0, (uint8_t)chord);
        const uint8_t n = Harmony_PlanBar(&info, ev);
        CHECK(n >= 1);
        CHECK(ev[0].note_count == 3);
        CHECK(HasPitchClasses(ev[0], chord));
        for (int k = 0; k < 3; ++k) {
            CHECK(ev[0].notes[k] == expected[chord][k]);
            CHECK(ev[0].notes[k] >= HARMONY_NOTE_LOW && ev[0].notes[k] <= HARMONY_NOTE_HIGH);
            CHECK((int)ev[0].notes[k] < kMelodyLowest);                  // никогда не та же нота, что у мелодии
            if (k > 0) CHECK(ev[0].notes[k] > ev[0].notes[k - 1]);
        }
    }
}

// Паузы и такты без аккорда молчат; в долгой концовке играют E (доминанта) и Am.
void test_bar_kinds() {
    Harmony_Event ev[HARMONY_MAX_EVENTS];
    Harmony_Init();
    Composer_BarInfo pause = Info(COMPOSER_BAR_PAUSE, 0, COMPOSER_NONE, COMPOSER_NONE, COMPOSER_NONE);
    CHECK(Harmony_PlanBar(&pause, ev) == 0);
    Composer_BarInfo none = Info(COMPOSER_BAR_NORMAL, 3, 0, 1, COMPOSER_NONE);
    CHECK(Harmony_PlanBar(&none, ev) == 0);
    Composer_BarInfo e1 = Info(COMPOSER_BAR_ENDING_1, 3, COMPOSER_NONE, COMPOSER_NONE, COMPOSER_NONE);
    CHECK(Harmony_PlanBar(&e1, ev) == 1 && ev[0].steps == 16 && HasPitchClasses(ev[0], 3));
    Composer_BarInfo e2 = Info(COMPOSER_BAR_ENDING_2, 3, COMPOSER_NONE, COMPOSER_NONE, COMPOSER_NONE);
    CHECK(Harmony_PlanBar(&e2, ev) == 1 && ev[0].steps == 16 && HasPitchClasses(ev[0], 0));
    CHECK(ev[0].velocity == HARMONY_MAX_VELOCITY);                       // последний аккорд forte
}

// Ритм и громкость: события в пределах такта, по порядку, тише мягкой мелодии и в линейной части лимитера.
void test_rhythm_and_velocity() {
    int halves_in_a = 0, bars_in_a = 0;
    for (uint32_t comp = 1; comp <= 200; ++comp) {
        Harmony_Init();
        for (uint8_t part = 0; part < 4; ++part) {
            for (uint8_t bar = 0; bar < 4; ++bar) {
                Harmony_Event ev[HARMONY_MAX_EVENTS];
                const Composer_BarInfo info = Info(COMPOSER_BAR_NORMAL, comp, part, bar, (uint8_t)bar);
                const uint8_t n = Harmony_PlanBar(&info, ev);
                CHECK(n == 1 || n == 2);
                uint32_t end = 0;
                for (uint8_t k = 0; k < n; ++k) {
                    CHECK(ev[k].at_step >= end);                          // по порядку, без перекрытия
                    CHECK(ev[k].steps >= 4 && ev[k].at_step + ev[k].steps <= 16);
                    end = (uint32_t)ev[k].at_step + ev[k].steps;
                    CHECK(ev[k].velocity >= 20 && ev[k].velocity <= HARMONY_MAX_VELOCITY);
                    CHECK(ev[k].velocity < SEQ_VELOCITY_LOUD);           // тише сильной доли мелодии
                }
                if (n == 1) CHECK(ev[0].at_step == 0 && ev[0].steps == 16);
                if (n == 2) CHECK(ev[0].at_step == 0 && ev[1].at_step == 8 && ev[0].steps == 8 && ev[1].steps == 8 &&
                                  ev[1].velocity < ev[0].velocity);      // второй удар тише
                if (part == 2) CHECK(n == 2);                             // часть B движется всегда
                if (part == 3 && bar == 3) CHECK(n == 1);                 // последний такт покоится на аккорде
                if (part == 0 || part == 1) { ++bars_in_a; if (n == 2) ++halves_in_a; }
            }
        }
    }
    // в частях A примерно четверть тактов с двумя аккордами: разнообразие есть, но не доминирует
    CHECK(halves_in_a > bars_in_a / 8 && halves_in_a < bars_in_a / 2);
    // одно и то же положение в сочинении даёт один и тот же ритм
    Harmony_Event a[HARMONY_MAX_EVENTS], b[HARMONY_MAX_EVENTS];
    const Composer_BarInfo info = Info(COMPOSER_BAR_NORMAL, 17, 1, 2, 2);
    Harmony_Init();
    const uint8_t na = Harmony_PlanBar(&info, a);
    Harmony_Init();
    const uint8_t nb = Harmony_PlanBar(&info, b);
    CHECK(na == nb && std::memcmp(a, b, sizeof(Harmony_Event) * na) == 0);
    // громкость следует за частью: B громче A
    Harmony_Init();
    const Composer_BarInfo part_a = Info(COMPOSER_BAR_NORMAL, 5, 0, 0, 0), part_b = Info(COMPOSER_BAR_NORMAL, 5, 2, 0, 0);
    Harmony_Event ea[HARMONY_MAX_EVENTS], eb[HARMONY_MAX_EVENTS];
    Harmony_PlanBar(&part_a, ea);
    Harmony_PlanBar(&part_b, eb);
    CHECK(eb[0].velocity > ea[0].velocity);
}

// Мелодия не зависит от гармонии: композитор даёт те же такты, вызываем ли мы гармонию между ними или нет.
void test_melody_unaffected() {
    auto run = [](bool with_harmony) {
        Composer_Init(kSeed);
        Harmony_Init();
        std::vector<uint8_t> bytes;
        for (int bar = 0; bar < 600; ++bar) {
            Music_Event ev[COMPOSER_MAX_EVENTS];
            const uint8_t n = Composer_NextBar(ev);
            Composer_BarInfo info;
            Composer_GetBarInfo(&info);
            if (with_harmony) {
                Harmony_Event h[HARMONY_MAX_EVENTS];
                Harmony_PlanBar(&info, h);
            }
            for (uint8_t k = 0; k < n; ++k) {
                bytes.push_back(ev[k].note); bytes.push_back(ev[k].steps); bytes.push_back(ev[k].flags);
                bytes.push_back(ev[k].arpeggio[0]); bytes.push_back(ev[k].arpeggio[1]); bytes.push_back(ev[k].stretch);
            }
        }
        return bytes;
    };
    CHECK(run(false) == run(true));
}

// ---------- проигрывание в секвенсоре ----------

struct Rec {
    struct Note { char kind; uint8_t part, note, vel; uint32_t ms; };
    std::vector<Note> notes;
    struct Chord { uint32_t time, bar; uint8_t step, steps, velocity, count; uint32_t step_ms; uint8_t n[3]; };
    std::vector<Chord> chords;
    std::map<uint32_t, std::set<uint8_t>> event_steps;     // такт -> шаги, на которых начинаются события мелодии
    std::map<uint32_t, uint32_t> event_time;               // (такт*100 + шаг) -> время события
    uint32_t now = 0;
    int melody_active = 0, harmony_active = 0, melody_max = 0, harmony_max = 0, harmony_start_active = 0;
    int bad = 0;
    int bass_events = 0;
    bool sounding[128] = {};
};

Rec *g_rec;

void RBar(void *, uint32_t, const Composer_BarInfo *) {}
void REvent(void *, const Sequencer_EventInfo *i) {
    g_rec->event_steps[i->bar].insert(i->step);
    g_rec->event_time[i->bar * 100 + i->step] = i->time;
}
void RBass(void *, const Sequencer_BassInfo *) { ++g_rec->bass_events; }
void RHarmony(void *, const Sequencer_HarmonyInfo *i) {
    g_rec->chords.push_back({i->time, i->bar, i->step, i->steps, i->velocity, i->note_count, i->step_ms,
                             {i->notes[0], i->notes[1], i->notes[2]}});
}
void ROn(void *, uint8_t part, uint8_t n, uint8_t v) {
    Rec *r = g_rec;
    r->notes.push_back({'n', part, n, v, r->now});
    if (r->sounding[n]) ++r->bad;
    r->sounding[n] = true;
    if (part == SEQ_PART_HARMONY) {
        if (r->harmony_active == 0) r->harmony_start_active = 0;
        r->harmony_max = std::max(r->harmony_max, ++r->harmony_active);
    } else {
        r->melody_max = std::max(r->melody_max, ++r->melody_active);
    }
}
void ROff(void *, uint8_t part, uint8_t n) {
    Rec *r = g_rec;
    r->notes.push_back({'f', part, n, 0, r->now});
    if (!r->sounding[n]) ++r->bad;
    r->sounding[n] = false;
    if (part == SEQ_PART_HARMONY) --r->harmony_active; else --r->melody_active;
}

Rec Play(bool harmony, uint32_t seconds, int harmony_budget = -1, uint32_t stride = 1) {
    Rec r;
    g_rec = &r;
    const Sequencer_Sink sink{RBar, REvent, nullptr, nullptr, nullptr, RHarmony, ROn, ROff, RBass, nullptr, nullptr, nullptr, nullptr};
    Sequencer_Init(kSeed, &sink);
    Sequencer_SetHarmony(harmony ? 1 : 0);
    if (harmony_budget >= 0) CHECK(VoiceMgr_SetBudget(VOICE_PART_HARMONY, (uint8_t)harmony_budget) == 1);
    Sequencer_Start(0);
    for (uint32_t ms = 0; ms < seconds * 1000; ms += stride) {
        r.now = ms;
        Sequencer_Update(ms);
    }
    Sequencer_AllNotesOff();
    return r;
}

// Включение гармонии не меняет ни одной ноты мелодии (в том числе моменты и силу); выключенная гармония молчит.
void test_melody_same_with_harmony() {
    const Rec off = Play(false, 900);
    const Rec on = Play(true, 900);
    CHECK(off.chords.empty());
    CHECK(on.chords.size() > 350);
    std::vector<Rec::Note> m_off, m_on;
    for (const auto &n : off.notes) m_off.push_back(n);
    for (const auto &n : on.notes) if (n.part == SEQ_PART_MELODY) m_on.push_back(n);
    CHECK(m_off.size() == m_on.size() && m_off.size() > 1000);
    bool same = m_off.size() == m_on.size();
    for (size_t i = 0; i < m_off.size() && same; ++i)
        same = m_off[i].kind == m_on[i].kind && m_off[i].note == m_on[i].note && m_off[i].vel == m_on[i].vel &&
               m_off[i].ms == m_on[i].ms;
    CHECK(same);
}

// 15 минут музыки: ноты не залипают, трезвучие звучит целиком, мелодия и аккорд не делят голоса и ноты.
void test_playback_rules() {
    const Rec r = Play(true, 900);
    CHECK(r.bad == 0);
    CHECK(r.melody_active == 0 && r.harmony_active == 0);
    CHECK(r.harmony_max == 3);                                          // весь аккорд звучит
    CHECK(r.melody_max <= (int)VOICEMGR_BUDGET_MELODY);
    CHECK(r.melody_max + r.harmony_max <= (int)VOICEMGR_ENGINE_VOICES);
    const VoiceMgr_Stats *st = VoiceMgr_GetStats();
    CHECK(st->refused_budget[VOICE_PART_HARMONY] == 0);                 // ни одна нота аккорда не отброшена
    CHECK(st->refused_duplicate == 0);                                  // и ни одна не совпала с нотой мелодии
    CHECK(st->max_active_part[VOICE_PART_HARMONY] == 3);
    int lowest_melody = 127, highest_chord = 0;
    for (const auto &n : r.notes) {
        if (n.kind != 'n') continue;
        if (n.part == SEQ_PART_MELODY) lowest_melody = std::min<int>(lowest_melody, n.note);
        else highest_chord = std::max<int>(highest_chord, n.note);
    }
    CHECK(lowest_melody >= kMelodyLowest && highest_chord <= (int)HARMONY_NOTE_HIGH && highest_chord < lowest_melody);

    // каждый аккорд начинается в тот шаг, где начинается событие мелодии этого же такта, и в то же время
    bool on_grid = true;
    for (const auto &c : r.chords) {
        const auto it = r.event_steps.find(c.bar);
        on_grid = on_grid && it != r.event_steps.end() && it->second.count(c.step) != 0;
        const auto t = r.event_time.find(c.bar * 100 + c.step);
        on_grid = on_grid && t != r.event_time.end() && t->second == c.time;
    }
    CHECK(on_grid);

    // длина звучания: шаги x длина шага минус зазор 20 мс (с точностью до такта опроса 1 мс); перед новым аккордом предыдущий выключен
    std::map<uint32_t, std::vector<Rec::Note>> by_start;
    for (const auto &n : r.notes) if (n.part == SEQ_PART_HARMONY && n.kind == 'n') by_start[n.ms].push_back(n);
    bool lengths_ok = true;
    size_t checked = 0;
    size_t counted = 0;
    for (const auto &c : r.chords) {
        const uint32_t expected = c.steps * c.step_ms - SEQ_NOTE_GAP_MS;
        if (c.time + expected >= 900u * 1000u - 5) continue;               // последний аккорд обрывает конец прогона
        ++counted;
        for (const auto &n : r.notes) {
            if (n.part != SEQ_PART_HARMONY || n.kind != 'f' || n.note != c.n[0] || n.ms < c.time) continue;
            const uint32_t length = n.ms - c.time;
            lengths_ok = lengths_ok && (length + 1 >= expected) && (length <= expected + 1);
            ++checked;
            break;
        }
    }
    CHECK(checked == counted && counted + 1 >= r.chords.size() && lengths_ok);
}

// Нехватка голосов: бюджет гармонии 2 - аккорд редеет до двух нот, ничего не залипает, отказы считаются.
void test_thinner_chord() {
    const Rec r = Play(true, 300, 2);
    CHECK(r.harmony_max == 2);
    CHECK(r.bad == 0 && r.harmony_active == 0 && r.melody_active == 0);
    CHECK(VoiceMgr_GetStats()->refused_budget[VOICE_PART_HARMONY] > 100);
    const Rec none = Play(true, 120, 0);                                // бюджет 0: гармония молчит, мелодия как была
    CHECK(none.harmony_max == 0 && none.melody_max > 0 && none.bad == 0);
}

// Опоздавшие вызовы (главный цикл «задумался», такты обрабатываются пачкой): предыдущий аккорд выключается перед новым,
// ничего не залипает и не звучит дважды.
void test_late_ticks() {
    for (uint32_t stride : {7u, 40u, 250u, 500u}) {
        const Rec r = Play(true, 600, -1, stride);
        CHECK(r.bad == 0);
        CHECK(r.melody_active == 0 && r.harmony_active == 0);
        CHECK(r.harmony_max <= 3 && r.chords.size() > 100);
        CHECK(VoiceMgr_GetStats()->refused_duplicate == 0);
    }
}

// Текстовое описание аккорда для лога.
void test_log_line() {
    Sequencer_HarmonyInfo i{};
    i.time = 12450; i.step = 0; i.steps = 16; i.velocity = 40; i.note_count = 3;
    i.notes[0] = 45; i.notes[1] = 48; i.notes[2] = 53;
    char line[MUSIC_LOG_LINE_MAX];
    const size_t n = MusicLog_FormatHarmony(line, sizeof line, &i);
    CHECK(std::string(line) == "[ 12.450] step  0 | harmony A2 C3 F3 16 st v40");
    CHECK(n == std::strlen(line));
    char tiny[12];
    CHECK(MusicLog_FormatHarmony(tiny, sizeof tiny, &i) < sizeof tiny);   // обрезается, не переполняя буфер
}

}  // namespace

int main() {
    test_voicings();
    test_bar_kinds();
    test_rhythm_and_velocity();
    test_melody_unaffected();
    test_melody_same_with_harmony();
    test_playback_rules();
    test_thinner_chord();
    test_late_ticks();
    test_log_line();
    return purrmidi_test::Finish("test_harmony");
}
