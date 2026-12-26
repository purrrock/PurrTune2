// Тесты партии баса (Composer/bass.c и её проигрывание в секвенсоре, шаг D3): корень аккорда в нижнем регистре, диапазон
// ниже гармонии, ритм только на шагах 0 и 8, мелодия и гармония не меняются, бас стартует вместе с событием мелодии
// и заканчивается в срок, одна нота за раз, текстовое описание.
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "bass.h"
#include "check.h"
#include "composer.h"
#include "harmony.h"
#include "music_log.h"
#include "sequencer.h"
#include "voice_manager.h"

namespace {

constexpr uint32_t kSeed = COMPOSER_SEED;
const int kRoot[4] = {9, 5, 2, 4};        // A, F, D, E
const int kFifth[4] = {4, 0, 9, 11};      // E, C, A, B
const uint8_t kExpectedRoot[4] = {33, 41, 38, 40};    // A1, F2, D2, E2
const uint8_t kExpectedFifth[4] = {40, 36, 33, 35};   // E2, C2, A1, B1

Composer_BarInfo Info(Composer_BarKind kind, uint32_t composition, uint8_t part, uint8_t bar, uint8_t chord) {
    Composer_BarInfo i{};
    i.kind = kind; i.composition = composition; i.part = part; i.bar = bar; i.chord = chord; i.tempo = 100;
    return i;
}

// Корень каждого аккорда в диапазоне, целиком ниже гармонии, и бас никогда не играет ноту аккорда.
void test_roots() {
    for (int chord = 0; chord < 4; ++chord) {
        Bass_Init();
        Bass_Event ev[BASS_MAX_EVENTS];
        const Composer_BarInfo info = Info(COMPOSER_BAR_NORMAL, 1, 0, 0, (uint8_t)chord);
        const uint8_t n = Bass_PlanBar(&info, ev);
        CHECK(n >= 1);
        CHECK(ev[0].note_count == 1 && ev[0].at_step == 0);
        CHECK(ev[0].notes[0] == kExpectedRoot[chord]);
        CHECK(ev[0].notes[0] % 12 == kRoot[chord]);
        CHECK(ev[0].notes[0] >= BASS_NOTE_LOW && ev[0].notes[0] <= BASS_NOTE_HIGH);
        CHECK(ev[0].notes[0] < HARMONY_NOTE_LOW);                    // ни одной общей ноты с аккордом
        Harmony_Init();
        Harmony_Event h[HARMONY_MAX_EVENTS];
        Harmony_PlanBar(&info, h);
        for (int k = 0; k < 3; ++k) CHECK(ev[0].notes[0] != h[0].notes[k]);
        // корень баса - корень аккорда: его высотный класс есть в трезвучии
        bool in_chord = false;
        for (int k = 0; k < 3; ++k) in_chord = in_chord || (h[0].notes[k] % 12 == ev[0].notes[0] % 12);
        CHECK(in_chord);
    }
}

// Паузы и такты без аккорда молчат; в концовке E и A; последняя нота forte.
void test_bar_kinds() {
    Bass_Event ev[BASS_MAX_EVENTS];
    Bass_Init();
    Composer_BarInfo pause = Info(COMPOSER_BAR_PAUSE, 0, COMPOSER_NONE, COMPOSER_NONE, COMPOSER_NONE);
    CHECK(Bass_PlanBar(&pause, ev) == 0);
    Composer_BarInfo none = Info(COMPOSER_BAR_NORMAL, 3, 0, 1, COMPOSER_NONE);
    CHECK(Bass_PlanBar(&none, ev) == 0);
    Composer_BarInfo e1 = Info(COMPOSER_BAR_ENDING_1, 3, COMPOSER_NONE, COMPOSER_NONE, COMPOSER_NONE);
    CHECK(Bass_PlanBar(&e1, ev) == 1 && ev[0].steps == 16 && ev[0].notes[0] == 40);
    Composer_BarInfo e2 = Info(COMPOSER_BAR_ENDING_2, 3, COMPOSER_NONE, COMPOSER_NONE, COMPOSER_NONE);
    CHECK(Bass_PlanBar(&e2, ev) == 1 && ev[0].steps == 16 && ev[0].notes[0] == 33);
    CHECK(ev[0].velocity == BASS_MAX_VELOCITY);
}

// Ритм: события только на шагах 0 и 8 (там всегда начинаются события мелодии), по порядку, в пределах такта;
// одна нота за раз; нужные узоры встречаются; часть B движется; последний такт покоится.
void test_rhythm() {
    std::map<std::string, int> seen;
    int total = 0;
    for (uint32_t comp = 1; comp <= 400; ++comp) {
        Bass_Init();
        for (uint8_t part = 0; part < 4; ++part) {
            for (uint8_t bar = 0; bar < 4; ++bar) {
                Bass_Event ev[BASS_MAX_EVENTS];
                const uint8_t chord = bar;
                const Composer_BarInfo info = Info(COMPOSER_BAR_NORMAL, comp, part, bar, chord);
                const uint8_t n = Bass_PlanBar(&info, ev);
                CHECK(n == 1 || n == 2);
                uint32_t end = 0;
                for (uint8_t k = 0; k < n; ++k) {
                    CHECK(ev[k].at_step == 0 || ev[k].at_step == 8);
                    CHECK(ev[k].at_step >= end);
                    CHECK(ev[k].at_step + ev[k].steps <= 16 && ev[k].steps >= 8);
                    end = (uint32_t)ev[k].at_step + ev[k].steps;
                    CHECK(ev[k].note_count == 1);
                    CHECK(ev[k].velocity >= 34 && ev[k].velocity <= BASS_MAX_VELOCITY);
                    CHECK(ev[k].notes[0] >= BASS_NOTE_LOW && ev[k].notes[0] <= BASS_NOTE_HIGH);
                }
                std::string pattern;
                if (n == 1) pattern = ev[0].steps == 16 ? "whole" : "breath";
                else pattern = ev[1].notes[0] == ev[0].notes[0] ? "halves" : "root-fifth";
                if (n == 1 && ev[0].steps != 16) CHECK(ev[0].steps == 12);
                if (n == 2) CHECK(ev[0].at_step == 0 && ev[1].at_step == 8 && ev[1].velocity < ev[0].velocity);
                if (n == 2 && pattern == "root-fifth") {
                    CHECK(ev[0].notes[0] == kExpectedRoot[chord] && ev[1].notes[0] == kExpectedFifth[chord]);
                    CHECK(ev[1].notes[0] % 12 == kFifth[chord]);
                }
                if (part == 2) CHECK(n == 2);                          // часть B движется
                if (part == 3 && bar == 3) CHECK(pattern == "whole");  // последний такт покоится на корне
                ++seen[pattern];
                ++total;
            }
        }
    }
    for (const char *name : {"whole", "halves", "root-fifth", "breath"}) CHECK(seen[name] > total / 20);
    CHECK(seen["whole"] > seen["breath"]);                              // спокойный узор главный
    // одно и то же положение в сочинении даёт один и тот же ритм
    Bass_Event a[BASS_MAX_EVENTS], b[BASS_MAX_EVENTS];
    const Composer_BarInfo info = Info(COMPOSER_BAR_NORMAL, 17, 1, 2, 2);
    Bass_Init();
    const uint8_t na = Bass_PlanBar(&info, a);
    Bass_Init();
    const uint8_t nb = Bass_PlanBar(&info, b);
    CHECK(na == nb && std::memcmp(a, b, sizeof(Bass_Event) * na) == 0);
}

// Мелодия и гармония не зависят от баса.
void test_others_unaffected() {
    auto run = [](bool with_bass) {
        Composer_Init(kSeed);
        Harmony_Init();
        Bass_Init();
        std::vector<uint8_t> bytes;
        for (int bar = 0; bar < 600; ++bar) {
            Music_Event ev[COMPOSER_MAX_EVENTS];
            const uint8_t n = Composer_NextBar(ev);
            Composer_BarInfo info;
            Composer_GetBarInfo(&info);
            Harmony_Event h[HARMONY_MAX_EVENTS];
            const uint8_t hn = Harmony_PlanBar(&info, h);
            if (with_bass) {
                Bass_Event b[BASS_MAX_EVENTS];
                Bass_PlanBar(&info, b);
            }
            for (uint8_t k = 0; k < n; ++k) {
                bytes.push_back(ev[k].note); bytes.push_back(ev[k].steps); bytes.push_back(ev[k].flags);
                bytes.push_back(ev[k].arpeggio[0]); bytes.push_back(ev[k].arpeggio[1]);
            }
            for (uint8_t k = 0; k < hn; ++k)
                for (int q = 0; q < 3; ++q) bytes.push_back(h[k].notes[q]);
        }
        return bytes;
    };
    CHECK(run(false) == run(true));
}

// ---------- проигрывание в секвенсоре ----------

struct Rec {
    struct Note { char kind; uint8_t part, note, vel; uint32_t ms; };
    std::vector<Note> notes;
    struct Bass { uint32_t time, bar; uint8_t step, steps, velocity; uint32_t step_ms; uint8_t note; };
    std::vector<Bass> basses;
    int harmony_events = 0;
    std::map<uint32_t, uint32_t> event_time;               // (такт*100 + шаг) -> время события мелодии
    uint32_t now = 0;
    int active[3] = {0, 0, 0}, max_active[3] = {0, 0, 0};
    int bad = 0;
    bool sounding[128] = {};
};

Rec *g_rec;

void RBar(void *, uint32_t, const Composer_BarInfo *) {}
void REvent(void *, const Sequencer_EventInfo *i) { g_rec->event_time[i->bar * 100 + i->step] = i->time; }
void RHarmony(void *, const Sequencer_HarmonyInfo *) { ++g_rec->harmony_events; }
void RBass(void *, const Sequencer_BassInfo *i) {
    g_rec->basses.push_back({i->time, i->bar, i->step, i->steps, i->velocity, i->step_ms, i->notes[0]});
}
int Slot(uint8_t part) { return part == SEQ_PART_BASS ? 0 : part == SEQ_PART_HARMONY ? 2 : 1; }
void ROn(void *, uint8_t part, uint8_t n, uint8_t v) {
    Rec *r = g_rec;
    r->notes.push_back({'n', part, n, v, r->now});
    if (r->sounding[n]) ++r->bad;
    r->sounding[n] = true;
    const int s = Slot(part);
    r->max_active[s] = std::max(r->max_active[s], ++r->active[s]);
}
void ROff(void *, uint8_t part, uint8_t n) {
    Rec *r = g_rec;
    r->notes.push_back({'f', part, n, 0, r->now});
    if (!r->sounding[n]) ++r->bad;
    r->sounding[n] = false;
    --r->active[Slot(part)];
}

Rec Play(bool bass, uint32_t seconds, int bass_budget = -1, uint32_t stride = 1) {
    Rec r;
    g_rec = &r;
    const Sequencer_Sink sink{RBar, REvent, nullptr, nullptr, nullptr, RHarmony, ROn, ROff, RBass, nullptr, nullptr, nullptr, nullptr};
    Sequencer_Init(kSeed, &sink);
    Sequencer_SetHarmony(1);
    Sequencer_SetBass(bass ? 1 : 0);
    if (bass_budget >= 0) CHECK(VoiceMgr_SetBudget(VOICE_PART_BASS, (uint8_t)bass_budget) == 1);
    Sequencer_Start(0);
    for (uint32_t ms = 0; ms < seconds * 1000; ms += stride) {
        r.now = ms;
        Sequencer_Update(ms);
    }
    Sequencer_AllNotesOff();
    return r;
}

// Бас не меняет ни одной ноты мелодии и гармонии (моменты и сила тоже).
void test_other_parts_same_with_bass() {
    const Rec off = Play(false, 900);
    const Rec on = Play(true, 900);
    CHECK(off.basses.empty());
    CHECK(on.basses.size() > 350);
    for (uint8_t part : {SEQ_PART_MELODY, SEQ_PART_HARMONY}) {
        std::vector<Rec::Note> a, b;
        for (const auto &n : off.notes) if (n.part == part) a.push_back(n);
        for (const auto &n : on.notes) if (n.part == part) b.push_back(n);
        CHECK(a.size() > 1000 && a.size() == b.size());
        bool same = a.size() == b.size();
        for (size_t i = 0; i < a.size() && same; ++i)
            same = a[i].kind == b[i].kind && a[i].note == b[i].note && a[i].vel == b[i].vel && a[i].ms == b[i].ms;
        CHECK(same);
    }
}

// 15 минут музыки: ничего не залипает, одна басовая нота за раз, менеджер голосов бас не отбрасывает,
// бас стартует вместе с событием мелодии и играет ровно свою длину.
void test_playback_rules() {
    const Rec r = Play(true, 900);
    CHECK(r.bad == 0);
    CHECK(r.active[0] == 0 && r.active[1] == 0 && r.active[2] == 0);
    CHECK(r.max_active[0] == 1);                                        // одна нота баса за раз
    CHECK(r.max_active[0] + r.max_active[1] + r.max_active[2] <= (int)VOICEMGR_ENGINE_VOICES);
    const VoiceMgr_Stats *st = VoiceMgr_GetStats();
    CHECK(st->refused_budget[VOICE_PART_BASS] == 0);
    CHECK(st->refused_duplicate == 0);
    CHECK(st->max_active_part[VOICE_PART_BASS] == 1);
    int lowest = 127, highest = 0;
    for (const auto &n : r.notes) if (n.part == SEQ_PART_BASS && n.kind == 'n') {
        lowest = std::min<int>(lowest, n.note);
        highest = std::max<int>(highest, n.note);
        CHECK(n.vel <= BASS_MAX_VELOCITY);
    }
    CHECK(lowest >= (int)BASS_NOTE_LOW && highest <= (int)BASS_NOTE_HIGH);

    bool on_grid = true;
    for (const auto &b : r.basses) {
        const auto t = r.event_time.find(b.bar * 100 + b.step);
        on_grid = on_grid && t != r.event_time.end() && t->second == b.time;
    }
    CHECK(on_grid);

    size_t checked = 0, counted = 0;
    bool lengths_ok = true;
    for (const auto &b : r.basses) {
        const uint32_t expected = b.steps * b.step_ms - SEQ_NOTE_GAP_MS;
        if (b.time + expected >= 900u * 1000u - 5) continue;
        ++counted;
        for (const auto &n : r.notes) {
            if (n.part != SEQ_PART_BASS || n.kind != 'f' || n.note != b.note || n.ms < b.time) continue;
            const uint32_t length = n.ms - b.time;
            lengths_ok = lengths_ok && (length + 1 >= expected) && (length <= expected + 1);
            ++checked;
            break;
        }
    }
    CHECK(checked == counted && lengths_ok && counted > 350);
}

// Опоздавшие вызовы: бас не залипает и не звучит дважды.
void test_late_ticks() {
    for (uint32_t stride : {7u, 40u, 250u, 500u}) {
        const Rec r = Play(true, 600, -1, stride);
        CHECK(r.bad == 0);
        CHECK(r.active[0] == 0 && r.active[1] == 0 && r.active[2] == 0);
        CHECK(r.max_active[0] <= 1 && r.basses.size() > 100);
        CHECK(VoiceMgr_GetStats()->refused_duplicate == 0);
    }
}

// Бюджет баса 0: бас молчит, остальные партии играют как были.
void test_no_voice_for_bass() {
    const Rec r = Play(true, 120, 0);
    CHECK(r.max_active[0] == 0 && r.max_active[1] > 0 && r.max_active[2] == 3 && r.bad == 0);
    CHECK(VoiceMgr_GetStats()->refused_budget[VOICE_PART_BASS] > 50);
}

void test_log_line() {
    Sequencer_BassInfo i{};
    i.time = 12450; i.step = 8; i.steps = 8; i.velocity = 44; i.note_count = 1; i.notes[0] = 33;
    char line[MUSIC_LOG_LINE_MAX];
    const size_t n = MusicLog_FormatBass(line, sizeof line, &i);
    CHECK(std::string(line) == "[ 12.450] step  8 | bass A1  8 st v44");
    CHECK(n == std::strlen(line));
    char tiny[10];
    CHECK(MusicLog_FormatBass(tiny, sizeof tiny, &i) < sizeof tiny);
}

}  // namespace

int main() {
    test_roots();
    test_bar_kinds();
    test_rhythm();
    test_others_unaffected();
    test_other_parts_same_with_bass();
    test_playback_rules();
    test_late_ticks();
    test_no_voice_for_bass();
    test_log_line();
    return purrmidi_test::Finish("test_bass");
}
