// Тесты менеджера голосов (Music/voice_manager.c) и его подключения к секвенсору:
// бюджеты частей не превышаются, общий лимит движка (8 голосов) не превышается никогда,
// одинаковые ноты в разных партиях не допускаются, а секвенсор при нехватке голосов
// отбрасывает ноты, не оставляя зависших. Шаг D1 плана.
#include <cstdint>
#include <cstdio>
#include <vector>

#include "check.h"
#include "composer.h"
#include "sequencer.h"
#include "voice_manager.h"

namespace {

const uint32_t kSeeds[] = {1, 2, 3, 0x50555252u, 12345, 99999, 0xdeadbeefu, 7, 42, 1000003};

constexpr int kParts = VOICE_PART_COUNT;
const Voice_Part kAllParts[kParts] = {VOICE_PART_BASS, VOICE_PART_MELODY, VOICE_PART_HARMONY,
                                      VOICE_PART_ARPEGGIO};

unsigned BudgetSum() {
    unsigned sum = 0;
    for (Voice_Part p : kAllParts) sum += VoiceMgr_GetBudget(p);
    return sum;
}

// Бюджеты по умолчанию укладываются в голоса движка, Free() равен бюджету.
void test_defaults() {
    VoiceMgr_Init();
    CHECK(BudgetSum() <= VOICEMGR_ENGINE_VOICES);
    CHECK(VoiceMgr_GetBudget(VOICE_PART_BASS) == VOICEMGR_BUDGET_BASS);
    CHECK(VoiceMgr_GetBudget(VOICE_PART_MELODY) == VOICEMGR_BUDGET_MELODY);
    CHECK(VoiceMgr_GetBudget(VOICE_PART_HARMONY) == VOICEMGR_BUDGET_HARMONY);
    CHECK(VoiceMgr_GetBudget(VOICE_PART_ARPEGGIO) == VOICEMGR_BUDGET_ARPEGGIO);
    CHECK(VoiceMgr_Active() == 0);
    for (Voice_Part p : kAllParts) {
        CHECK(VoiceMgr_ActiveIn(p) == 0);
        CHECK(VoiceMgr_Free(p) == VoiceMgr_GetBudget(p));
    }
    // неверная часть не ломает модуль
    CHECK(VoiceMgr_GetBudget(VOICE_PART_COUNT) == 0);
    CHECK(VoiceMgr_Free(VOICE_PART_COUNT) == 0);
    CHECK(VoiceMgr_NoteOn(VOICE_PART_COUNT, 60) == 0);
    CHECK(VoiceMgr_NoteOff(VOICE_PART_COUNT, 60) == 0);
    CHECK(VoiceMgr_NoteOn(VOICE_PART_MELODY, 128) == 0);
    CHECK(VoiceMgr_Active() == 0);
}

// Каждая часть получает ровно свой бюджет, лишняя нота отказана; все части вместе = 8 голосов.
void test_budgets_fill_exactly() {
    VoiceMgr_Init();
    uint8_t note = 30;
    for (Voice_Part p : kAllParts) {
        for (unsigned i = 0; i < VoiceMgr_GetBudget(p); ++i) CHECK(VoiceMgr_NoteOn(p, note++) == 1);
        CHECK(VoiceMgr_Free(p) == 0);
        CHECK(VoiceMgr_NoteOn(p, note++) == 0);  // сверх бюджета
        CHECK(VoiceMgr_ActiveIn(p) == VoiceMgr_GetBudget(p));
    }
    CHECK(VoiceMgr_Active() == BudgetSum());
    CHECK(VoiceMgr_Active() <= VOICEMGR_ENGINE_VOICES);
    const VoiceMgr_Stats *st = VoiceMgr_GetStats();
    CHECK(st->max_active == VoiceMgr_Active());
    for (Voice_Part p : kAllParts) {
        CHECK(st->granted[p] == VoiceMgr_GetBudget(p));
        CHECK(st->refused_budget[p] == 1);
        CHECK(st->max_active_part[p] == VoiceMgr_GetBudget(p));
    }
}

// Освобождённый голос можно занять снова; чужая часть и неизвестная нота ничего не освобождают.
void test_note_off() {
    VoiceMgr_Init();
    CHECK(VoiceMgr_NoteOn(VOICE_PART_HARMONY, 57) == 1);
    CHECK(VoiceMgr_NoteOff(VOICE_PART_BASS, 57) == 0);      // нота чужой части
    CHECK(VoiceMgr_NoteOff(VOICE_PART_HARMONY, 58) == 0);   // этой ноты нет
    CHECK(VoiceMgr_ActiveIn(VOICE_PART_HARMONY) == 1);
    CHECK(VoiceMgr_NoteOff(VOICE_PART_HARMONY, 57) == 1);
    CHECK(VoiceMgr_NoteOff(VOICE_PART_HARMONY, 57) == 0);   // второй раз
    CHECK(VoiceMgr_Active() == 0);
    for (unsigned i = 0; i < VoiceMgr_GetBudget(VOICE_PART_HARMONY); ++i)
        CHECK(VoiceMgr_NoteOn(VOICE_PART_HARMONY, (uint8_t)(50 + i)) == 1);
    CHECK(VoiceMgr_NoteOn(VOICE_PART_HARMONY, 60) == 0);
    CHECK(VoiceMgr_NoteOff(VOICE_PART_HARMONY, 50) == 1);
    CHECK(VoiceMgr_Free(VOICE_PART_HARMONY) == 1);
    CHECK(VoiceMgr_NoteOn(VOICE_PART_HARMONY, 60) == 1);
}

// Нота, которая уже звучит, отказана - в любой партии, в том числе в своей (движок адресует ноты по номеру).
void test_duplicates() {
    VoiceMgr_Init();
    CHECK(VoiceMgr_NoteOn(VOICE_PART_BASS, 45) == 1);
    CHECK(VoiceMgr_NoteOn(VOICE_PART_HARMONY, 45) == 0);
    CHECK(VoiceMgr_NoteOn(VOICE_PART_BASS, 45) == 0);
    CHECK(VoiceMgr_GetStats()->refused_duplicate == 2);
    CHECK(VoiceMgr_GetStats()->refused_budget[VOICE_PART_BASS] == 0);
    CHECK(VoiceMgr_Active() == 1);
    CHECK(VoiceMgr_NoteOff(VOICE_PART_BASS, 45) == 1);
    CHECK(VoiceMgr_NoteOn(VOICE_PART_HARMONY, 45) == 1);  // освободилась - можно в другой партии
}

// SetBudget: сумма не выше 8, неверная часть отклоняется, урезание ниже звучащего ничего не обрывает.
void test_set_budget() {
    VoiceMgr_Init();
    CHECK(VoiceMgr_SetBudget(VOICE_PART_HARMONY, 4) == 0);  // 1+3+4+1 = 9 > 8
    CHECK(VoiceMgr_GetBudget(VOICE_PART_HARMONY) == VOICEMGR_BUDGET_HARMONY);
    CHECK(VoiceMgr_SetBudget(VOICE_PART_COUNT, 1) == 0);
    CHECK(VoiceMgr_SetBudget(VOICE_PART_ARPEGGIO, 0) == 1);
    CHECK(VoiceMgr_SetBudget(VOICE_PART_HARMONY, 4) == 1);  // освободили голос арпеджио
    CHECK(BudgetSum() == VOICEMGR_ENGINE_VOICES);
    CHECK(VoiceMgr_NoteOn(VOICE_PART_ARPEGGIO, 70) == 0);   // бюджет 0
    for (uint8_t n = 50; n < 54; ++n) CHECK(VoiceMgr_NoteOn(VOICE_PART_HARMONY, n) == 1);
    CHECK(VoiceMgr_SetBudget(VOICE_PART_HARMONY, 2) == 1);  // звучат 4, бюджет 2
    CHECK(VoiceMgr_ActiveIn(VOICE_PART_HARMONY) == 4);      // ничего не оборвано
    CHECK(VoiceMgr_Free(VOICE_PART_HARMONY) == 0);
    CHECK(VoiceMgr_NoteOff(VOICE_PART_HARMONY, 50) == 1);
    CHECK(VoiceMgr_NoteOff(VOICE_PART_HARMONY, 51) == 1);
    CHECK(VoiceMgr_Free(VOICE_PART_HARMONY) == 0);          // 2 звучат при бюджете 2
    CHECK(VoiceMgr_NoteOn(VOICE_PART_HARMONY, 60) == 0);
    CHECK(VoiceMgr_NoteOff(VOICE_PART_HARMONY, 52) == 1);
    CHECK(VoiceMgr_Free(VOICE_PART_HARMONY) == 1);
    // Reset: все ноты забыты, бюджеты остаются
    VoiceMgr_Reset();
    CHECK(VoiceMgr_Active() == 0);
    CHECK(VoiceMgr_GetBudget(VOICE_PART_HARMONY) == 2);
    // Init возвращает значения по умолчанию
    VoiceMgr_Init();
    CHECK(VoiceMgr_GetBudget(VOICE_PART_HARMONY) == VOICEMGR_BUDGET_HARMONY);
    CHECK(VoiceMgr_GetBudget(VOICE_PART_ARPEGGIO) == VOICEMGR_BUDGET_ARPEGGIO);
}

// Случайные запросы всех частей (в том числе с урезанием бюджетов) против простой модели:
// решения совпадают с моделью, лимиты не нарушаются ни на одном шаге.
void test_random_stress() {
    VoiceMgr_Init();
    uint32_t rng = 0x12345678u;
    auto next = [&rng]() { rng = rng * 1664525u + 1013904223u; return rng >> 8; };

    int owner[128];                    // модель: -1 свободна, иначе номер части
    for (int &o : owner) o = -1;
    unsigned budget[kParts] = {VOICEMGR_BUDGET_BASS, VOICEMGR_BUDGET_MELODY, VOICEMGR_BUDGET_HARMONY,
                               VOICEMGR_BUDGET_ARPEGGIO};
    unsigned active[kParts] = {};
    unsigned total = 0;
    unsigned model_max = 0;
    long mismatches = 0;

    for (long i = 0; i < 2000000; ++i) {
        const unsigned op = next() % 100;
        const Voice_Part part = kAllParts[next() % kParts];
        const uint8_t note = (uint8_t)(36 + next() % 48);   // узкий диапазон: часто попадаются дубликаты
        if (op < 50) {
            const bool expect = owner[note] < 0 && active[part] < budget[part] && total < VOICEMGR_ENGINE_VOICES;
            const bool got = VoiceMgr_NoteOn(part, note) != 0;
            if (got != expect) ++mismatches;
            if (expect) {
                owner[note] = (int)part;
                ++active[part];
                ++total;
                if (total > model_max) model_max = total;
            }
        } else if (op < 98) {
            const bool expect = owner[note] == (int)part;
            const bool got = VoiceMgr_NoteOff(part, note) != 0;
            if (got != expect) ++mismatches;
            if (expect) {
                owner[note] = -1;
                --active[part];
                --total;
            }
        } else {
            // изменить бюджет: принимается только если сумма не выше лимита
            const unsigned want = next() % 5;
            unsigned sum = want;
            for (int q = 0; q < kParts; ++q) if (q != (int)part) sum += budget[q];
            const bool expect = sum <= VOICEMGR_ENGINE_VOICES;
            const bool got = VoiceMgr_SetBudget(part, (uint8_t)want) != 0;
            if (got != expect) ++mismatches;
            if (expect) budget[part] = want;
        }
        // инварианты
        if (VoiceMgr_Active() != total || VoiceMgr_Active() > VOICEMGR_ENGINE_VOICES) ++mismatches;
        for (int q = 0; q < kParts; ++q) {
            if (VoiceMgr_ActiveIn(kAllParts[q]) != active[q]) ++mismatches;
            if (VoiceMgr_Free(kAllParts[q]) > VOICEMGR_ENGINE_VOICES - total) ++mismatches;
        }
    }
    CHECK(mismatches == 0);
    CHECK(VoiceMgr_GetStats()->max_active == model_max);
    CHECK(VoiceMgr_GetStats()->max_active <= VOICEMGR_ENGINE_VOICES);
}

// ---- секвенсор через менеджер голосов ----

struct Run {
    int active = 0;
    int max_active = 0;
    int on_count = 0;
    int off_count = 0;
    int bad_off = 0;
    int events_with_note = 0;
    int events_with_arpeggio = 0;
    bool sounding[128] = {};
    uint32_t bars = 0;
};

void OnBar(void *ctx, uint32_t bar, const Composer_BarInfo *) { static_cast<Run *>(ctx)->bars = bar; }

void OnEvent(void *ctx, const Sequencer_EventInfo *info) {
    Run *r = static_cast<Run *>(ctx);
    if (info->event->note != MUSIC_REST && (info->event->flags & MUSIC_PAUSE) == 0) {
        ++r->events_with_note;
        if (info->event->flags & MUSIC_ARPEGGIO) ++r->events_with_arpeggio;
    }
}

void OnNoteOn(void *ctx, uint8_t note, uint8_t) {
    Run *r = static_cast<Run *>(ctx);
    ++r->on_count;
    ++r->active;
    if (r->active > r->max_active) r->max_active = r->active;
    r->sounding[note] = true;
}

void OnNoteOff(void *ctx, uint8_t note) {
    Run *r = static_cast<Run *>(ctx);
    ++r->off_count;
    if (!r->sounding[note]) ++r->bad_off;
    r->sounding[note] = false;
    --r->active;
}

// melody_budget < 0 - бюджеты по умолчанию
void Play(Run &r, uint32_t seed, uint32_t bars, int melody_budget, uint32_t jitter = 0) {
    const Sequencer_Sink sink{OnBar, OnEvent, OnNoteOn, OnNoteOff, &r, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr};
    Sequencer_Init(seed, &sink);
    if (melody_budget >= 0) {
        REQUIRE(VoiceMgr_SetBudget(VOICE_PART_MELODY, (uint8_t)melody_budget) == 1);
    }
    uint32_t now = 0;
    uint32_t rng = 777;
    Sequencer_Start(now);
    while (r.bars <= bars) {
        Sequencer_Update(now);
        rng = rng * 1664525u + 1013904223u;
        now += (jitter == 0) ? 1 : 1 + (rng >> 16) % jitter;
        // инвариант на каждом вызове: голосов не больше лимита, согласовано с приёмником
        REQUIRE(VoiceMgr_Active() <= VOICEMGR_ENGINE_VOICES);
        REQUIRE(VoiceMgr_Active() == (uint8_t)r.active);
    }
    Sequencer_AllNotesOff();
}

// Критерий D1: 1000 тактов на разных seed не превышают лимит одновременных нот.
// Нынешний композитор (только мелодия) целиком укладывается в бюджет: ничего не отбрасывается.
void test_sequencer_within_limit() {
    for (uint32_t seed : kSeeds) {
        for (uint32_t jitter : {0u, 7u}) {
            Run r;
            Play(r, seed, 1000, -1, jitter);
            const VoiceMgr_Stats *st = VoiceMgr_GetStats();
            CHECK(r.bars > 1000);
            CHECK(r.on_count > 2000);
            CHECK(r.max_active <= (int)VOICEMGR_ENGINE_VOICES);
            CHECK(r.max_active <= (int)VOICEMGR_BUDGET_MELODY);
            CHECK(st->max_active <= VOICEMGR_ENGINE_VOICES);
            CHECK(st->max_active_part[VOICE_PART_MELODY] <= VOICEMGR_BUDGET_MELODY);
            CHECK(st->max_active_part[VOICE_PART_BASS] == 0);
            CHECK(st->max_active_part[VOICE_PART_HARMONY] == 0);
            CHECK(r.on_count == r.off_count);
            CHECK(r.bad_off == 0);
            CHECK(r.active == 0);
            CHECK(VoiceMgr_Active() == 0);
            CHECK(st->refused_budget[VOICE_PART_MELODY] == 0);
            CHECK(st->refused_duplicate == 0);
            CHECK(st->granted[VOICE_PART_MELODY] == (uint32_t)r.on_count);
        }
    }
}

// Нехватка голосов: при бюджете мелодии 1 тоны арпеджио отбрасываются, главные ноты звучат все,
// ничего не зависает, приёмник не получает note_off для отброшенных нот.
void test_sequencer_drops_when_short() {
    for (uint32_t seed : kSeeds) {
        Run r;
        Play(r, seed, 1000, 1);
        const VoiceMgr_Stats *st = VoiceMgr_GetStats();
        CHECK(r.events_with_arpeggio > 0);
        CHECK(r.max_active == 1);
        CHECK(r.on_count == r.events_with_note);        // каждая главная нота прозвучала ровно один раз
        CHECK(st->refused_budget[VOICE_PART_MELODY] > 0);
        CHECK(r.on_count == r.off_count);
        CHECK(r.bad_off == 0);
        CHECK(r.active == 0);
        CHECK(VoiceMgr_Active() == 0);
    }
    // бюджет 2: главная нота и один тон арпеджио
    Run r2;
    Play(r2, 0x50555252u, 1000, 2);
    CHECK(r2.max_active == 2);
    CHECK(r2.on_count == r2.off_count && r2.bad_off == 0 && r2.active == 0);
    // бюджет 0: ничего не звучит, ничего не падает
    Run r0;
    Play(r0, 0x50555252u, 200, 0);
    CHECK(r0.on_count == 0 && r0.off_count == 0 && r0.active == 0);
    CHECK(VoiceMgr_GetStats()->refused_budget[VOICE_PART_MELODY] > 0);
}

// Sequencer_Init возвращает бюджеты по умолчанию и сбрасывает статистику.
void test_sequencer_init_resets() {
    Run r;
    Play(r, 5, 50, 1);
    CHECK(VoiceMgr_GetBudget(VOICE_PART_MELODY) == 1);
    Run r2;
    Play(r2, 5, 50, -1);
    CHECK(VoiceMgr_GetBudget(VOICE_PART_MELODY) == VOICEMGR_BUDGET_MELODY);
    CHECK(VoiceMgr_GetStats()->refused_budget[VOICE_PART_MELODY] == 0);
}

}  // namespace

int main() {
    test_defaults();
    test_budgets_fill_exactly();
    test_note_off();
    test_duplicates();
    test_set_budget();
    test_random_stress();
    test_sequencer_within_limit();
    test_sequencer_drops_when_short();
    test_sequencer_init_resets();
    return purrmidi_test::Finish("test_voice_manager");
}
