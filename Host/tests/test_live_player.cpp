// Тесты живого плеера (шаги C3 и C4): часы по аудиокадрам, очередь тактов и журнал событий (один производитель,
// один потребитель, в том числе в двух потоках), полное совпадение с прямым секвенсором, опоздание событий не
// больше блока за 30 минут музыки, защита от пустой очереди, и композитор на E-Piano: ничего не залипает,
// события не теряются, уровень ниже порога лимитера.
#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>
#include <vector>

#include "bar_queue.h"
#include "check.h"
#include "composer.h"
#include "live_player.h"
#include "music_clock.h"
#include "music_log.h"
#include "rhythm.h"
#include "seq_log.h"
#include "sequencer.h"
#include "synth_adapter.h"
#include "voice_manager.h"

namespace {

// ---------- часы ----------

void test_clock() {
    MusicClock c;
    MusicClock_Init(&c);
    CHECK(c.ms == 0 && c.remainder == 0);
    // 48 кадров ровно 1 мс, при любом размере блока
    for (uint32_t block : {1u, 37u, 48u, 128u, 1000u}) {
        MusicClock_Init(&c);
        uint64_t frames = 0;
        bool ok = true;
        for (int i = 0; i < 200000 && ok; ++i) {
            MusicClock_Advance(&c, block);
            frames += block;
            ok = c.ms == (uint32_t)(frames / 48) && c.remainder == (uint32_t)(frames % 48);
        }
        CHECK(ok);
    }
    // 30 минут блоками по 128 кадров: 1 800 000 мс без накопленной ошибки
    MusicClock_Init(&c);
    for (uint32_t i = 0; i < 675000; ++i) MusicClock_Advance(&c, 128);   // 675000 * 128 / 48 = 1 800 000
    CHECK(c.ms == 1800000 && c.remainder == 0);
    // переполнение счётчика мс не ломает остаток
    MusicClock_Init(&c);
    c.ms = 0xFFFFFFFFu - 1;
    MusicClock_Advance(&c, 48 * 3 + 7);
    CHECK(c.ms == 1 && c.remainder == 7);                                // обернулся, как счётчик тиков
}

// ---------- очередь тактов ----------

Music_Event MakeEvent(uint8_t note) {
    Music_Event e{};
    e.note = note;
    e.steps = 4;
    e.stretch = 100;
    return e;
}

void test_bar_queue() {
    BarQueue_Init();
    Music_Event out[COMPOSER_MAX_EVENTS];
    Composer_BarInfo info{};
    CHECK(BarQueue_Pop(out, &info) == 0);                                // пустая
    CHECK(BarQueue_Free() == BAR_QUEUE_SLOTS);
    for (unsigned i = 0; i < BAR_QUEUE_SLOTS; ++i) {
        Music_Event e[2] = {MakeEvent((uint8_t)(60 + i)), MakeEvent((uint8_t)(70 + i))};
        Composer_BarInfo bi{};
        bi.composition = i + 1;
        CHECK(BarQueue_Push(e, 2, &bi) == 1);
    }
    CHECK(BarQueue_Free() == 0);
    Music_Event e[1] = {MakeEvent(1)};
    Composer_BarInfo bi{};
    CHECK(BarQueue_Push(e, 1, &bi) == 0);                                // полная: отказ, ничего не затёрто
    CHECK(BarQueue_Push(e, 0, &bi) == 0);                                // пустой такт не принимается
    for (unsigned i = 0; i < BAR_QUEUE_SLOTS; ++i) {
        CHECK(BarQueue_Pop(out, &info) == 2);
        CHECK(out[0].note == 60 + i && out[1].note == 70 + i && info.composition == i + 1);   // по порядку
    }
    CHECK(BarQueue_Pop(out, &info) == 0);
    // кольцо работает на многих оборотах
    for (unsigned i = 0; i < 1000; ++i) {
        Music_Event one[1] = {MakeEvent((uint8_t)(i & 0x7F))};
        CHECK(BarQueue_Push(one, 1, &bi) == 1);
        CHECK(BarQueue_Pop(out, &info) == 1 && out[0].note == (i & 0x7F));
    }
    // слишком много событий в такте
    Music_Event many[COMPOSER_MAX_EVENTS + 1];
    std::memset(many, 0, sizeof many);
    CHECK(BarQueue_Push(many, COMPOSER_MAX_EVENTS + 1, &bi) == 0);
}

// Два потока: производитель кладёт такты с номерами, потребитель забирает; порядок и целостность сохранены.
void test_bar_queue_threads() {
    BarQueue_Init();
    constexpr int kBars = 20000;
    std::atomic<bool> bad{false};
    std::thread producer([&]() {
        for (int i = 0; i < kBars;) {
            Music_Event e[3];
            for (int k = 0; k < 3; ++k) e[k] = MakeEvent((uint8_t)((i + k) & 0x7F));
            Composer_BarInfo bi{};
            bi.composition = (uint32_t)i;
            if (BarQueue_Push(e, 3, &bi)) ++i;
            else std::this_thread::yield();
        }
    });
    std::thread consumer([&]() {
        for (int i = 0; i < kBars;) {
            Music_Event out[COMPOSER_MAX_EVENTS];
            Composer_BarInfo bi;
            const uint8_t n = BarQueue_Pop(out, &bi);
            if (n == 0) { std::this_thread::yield(); continue; }
            if (n != 3 || bi.composition != (uint32_t)i) bad = true;
            for (int k = 0; k < 3; ++k) if (out[k].note != ((i + k) & 0x7F)) bad = true;
            ++i;
        }
    });
    producer.join();
    consumer.join();
    CHECK(!bad);
}

// ---------- журнал событий ----------

struct LogCollector {
    std::vector<std::string> lines;
};

void CollectBar(void *ctx, uint32_t bar, const Composer_BarInfo *info) {
    char line[MUSIC_LOG_LINE_MAX];
    MusicLog_FormatBar(line, sizeof line, bar, info);
    static_cast<LogCollector *>(ctx)->lines.push_back(line);
}

void CollectEvent(void *ctx, const Sequencer_EventInfo *info) {
    char line[MUSIC_LOG_LINE_MAX];
    MusicLog_FormatEvent(line, sizeof line, info);
    static_cast<LogCollector *>(ctx)->lines.push_back(line);
}

// Что положено в журнал, то и воспроизводится: те же строки, что дал бы прямой вывод; переполнение считается.
void test_seq_log() {
    SeqLog_Init();
    const Sequencer_Sink *sink = SeqLog_GetSink();
    Composer_BarInfo bi{};
    bi.kind = COMPOSER_BAR_NORMAL; bi.composition = 3; bi.part = 1; bi.bar = 2; bi.chord = 1; bi.tempo = 92;
    sink->bar_start(nullptr, 7, &bi);
    Music_Event ev = MakeEvent(69);
    ev.flags = MUSIC_ACCENT | MUSIC_STACCATO;
    Sequencer_EventInfo ei{};
    ei.time = 12450; ei.bar = 7; ei.step = 4; ei.step_ms = 150; ei.velocity = 100; ei.event = &ev;
    sink->event_start(nullptr, &ei);
    ev.note = 0;                                       // буфер источника меняется после вызова: запись должна быть копией
    LogCollector direct, replay;
    CollectBar(&direct, 7, &bi);
    ev.note = 69;
    CollectEvent(&direct, &ei);
    const Sequencer_Sink out{CollectBar, CollectEvent, nullptr, nullptr, &replay};
    CHECK(SeqLog_Drain(&out) == 2);
    CHECK(replay.lines == direct.lines);
    CHECK(SeqLog_Drain(&out) == 0);                    // уже выбрано
    // переполнение: SEQ_LOG_SLOTS записей влезает, остальные теряются и считаются
    SeqLog_Init();
    for (unsigned i = 0; i < SEQ_LOG_SLOTS + 5; ++i) sink->event_start(nullptr, &ei);
    CHECK(SeqLog_GetDropped() == 5);
    LogCollector rep2;
    const Sequencer_Sink out2{CollectBar, CollectEvent, nullptr, nullptr, &rep2};
    CHECK(SeqLog_Drain(&out2) == SEQ_LOG_SLOTS);
    for (unsigned i = 0; i < SEQ_LOG_SLOTS; ++i) sink->event_start(nullptr, &ei);   // после выборки места снова есть
    CHECK(SeqLog_GetDropped() == 5);
}

// Два потока: производитель кладёт события, потребитель выводит; ни потерь при достаточной скорости, ни порчи.
void test_seq_log_threads() {
    SeqLog_Init();
    const Sequencer_Sink *sink = SeqLog_GetSink();
    constexpr int kCount = 20000;
    std::atomic<bool> bad{false};
    std::atomic<int> produced{0};
    std::thread producer([&]() {
        for (int i = 0; i < kCount;) {
            Music_Event ev = MakeEvent((uint8_t)(i & 0x7F));
            Sequencer_EventInfo ei{};
            ei.time = (uint32_t)i; ei.event = &ev;
            const uint32_t before = SeqLog_GetDropped();
            sink->event_start(nullptr, &ei);
            if (SeqLog_GetDropped() == before) ++i;     // записано, иначе повторить
            else std::this_thread::yield();
            produced = i;
        }
    });
    int expected = 0;
    struct Ctx { int *expected; std::atomic<bool> *bad; } ctx{&expected, &bad};
    const Sequencer_Sink out{nullptr, [](void *c, const Sequencer_EventInfo *info) {
        Ctx *x = static_cast<Ctx *>(c);
        if (info->time != (uint32_t)*x->expected || info->event->note != (*x->expected & 0x7F)) *x->bad = true;
        ++*x->expected;
    }, nullptr, nullptr, &ctx};
    while (expected < kCount) {
        if (SeqLog_Drain(&out) == 0) std::this_thread::yield();
    }
    producer.join();
    CHECK(!bad);
}

// ---------- плеер против прямого секвенсора ----------

struct NoteRec {
    char kind;            // 'n' note on, 'f' note off
    uint8_t note, vel;
};

struct EvRec {
    uint32_t time, bar, step_ms;
    uint8_t step, velocity, note, flags, steps, stretch, a0, a1;
    uint32_t seen_ms;     // время музыкальных часов, когда событие реально сыграно
    bool operator==(const EvRec &o) const {
        return time == o.time && bar == o.bar && step_ms == o.step_ms && step == o.step && velocity == o.velocity &&
               note == o.note && flags == o.flags && steps == o.steps && stretch == o.stretch && a0 == o.a0 && a1 == o.a1;
    }
};

struct Trace {
    std::vector<EvRec> events;
    std::vector<NoteRec> notes;
    uint32_t now_ms = 0;
    LivePlayer_Stats stats{};
    uint32_t log_lines = 0;
    int active = 0, max_active = 0, bad_off = 0;
    bool sounding[128] = {};
};

Trace *g_trace;

void TEvent(void *, const Sequencer_EventInfo *i) {
    const Music_Event &e = *i->event;
    g_trace->events.push_back({i->time, i->bar, i->step_ms, i->step, i->velocity, e.note, e.flags, e.steps, e.stretch,
                               e.arpeggio[0], e.arpeggio[1], g_trace->now_ms});
}
void TOn(uint8_t n, uint8_t v) {
    Trace *t = g_trace;
    t->notes.push_back({'n', n, v});
    t->sounding[n] = true;
    t->max_active = std::max(t->max_active, ++t->active);
}
void TOff(uint8_t n) {
    Trace *t = g_trace;
    t->notes.push_back({'f', n, 0});
    if (!t->sounding[n]) ++t->bad_off;
    t->sounding[n] = false;
    --t->active;
}
void TSOn(void *, uint8_t n, uint8_t v) { TOn(n, v); }
void TSOff(void *, uint8_t n) { TOff(n); }

constexpr uint32_t kSeed = COMPOSER_SEED;

// Прямой секвенсор с композитором, часы 1 мс (эталон)
Trace RunDirect(uint32_t seconds) {
    Trace t;
    g_trace = &t;
    const Sequencer_Sink sink{nullptr, TEvent, TSOn, TSOff, nullptr};
    Sequencer_Init(kSeed, &sink);
    Sequencer_Start(0);
    for (uint32_t ms = 0; ms < seconds * 1000; ++ms) {
        t.now_ms = ms;
        Sequencer_Update(ms);
    }
    Sequencer_AllNotesOff();
    return t;
}

// Плеер: главный цикл компонует и печатает журнал, PendSV играет блоками по `block` кадров.
// События берутся из журнала, как их получила бы консоль; seen_ms - время блока, в котором событие сыграно.
Trace RunLive(uint32_t seconds, uint32_t block = 128) {
    Trace t;
    g_trace = &t;
    const LivePlayer_Engine engine{TOn, TOff, nullptr};
    LivePlayer_Init(kSeed, &engine);
    LivePlayer_Produce();
    LivePlayer_Start();
    const uint32_t blocks = (uint32_t)((uint64_t)seconds * 48000 / block);
    MusicClock shadow;                                   // те же часы, чтобы знать время блока
    MusicClock_Init(&shadow);
    const Sequencer_Sink log_sink{nullptr, TEvent, nullptr, nullptr, nullptr};
    for (uint32_t b = 0; b < blocks; ++b) {
        LivePlayer_Produce();
        t.now_ms = shadow.ms;
        LivePlayer_Render(block);
        t.log_lines += LivePlayer_DrainLog(&log_sink);
        MusicClock_Advance(&shadow, block);
    }
    LivePlayer_GetStats(&t.stats);
    LivePlayer_AllNotesOff();
    return t;
}

void test_live_equals_direct() {
    const uint32_t seconds = 600;                        // 10 минут: десятки тактов, разные части формы
    const Trace direct = RunDirect(seconds);
    const Trace live = RunLive(seconds);
    CHECK(direct.events.size() > 500);
    // плеер доигрывает чуть меньше: сравниваем общую часть
    const size_t n = std::min(direct.events.size(), live.events.size());
    CHECK(n > 500);
    CHECK(std::abs((long)direct.events.size() - (long)live.events.size()) <= 2);
    bool same = true;
    for (size_t i = 0; i < n && same; ++i) same = (direct.events[i] == live.events[i]);
    CHECK(same);                                         // те же события в том же порядке с теми же плановыми временами
    // ноты: тот же порядок, высота и сила
    const size_t m = std::min(direct.notes.size(), live.notes.size());
    CHECK(m > 500);
    bool same_notes = true;
    for (size_t i = 0; i < m && same_notes; ++i)
        same_notes = direct.notes[i].kind == live.notes[i].kind && direct.notes[i].note == live.notes[i].note &&
                     direct.notes[i].vel == live.notes[i].vel;
    CHECK(same_notes);
    CHECK(live.bad_off == 0 && live.active == 0);
}

// Темп 30 минут: каждое событие сыграно не раньше планового времени и не позже чем на 3 мс (блок 2,67 мс и мс-округление),
// без накопления; очередь не пустеет, журнал не теряет.
void test_tempo_30_minutes() {
    const Trace live = RunLive(1800);
    uint32_t max_late = 0, min_late = 0xFFFFFFFFu;
    for (const EvRec &e : live.events) {
        const uint32_t late = e.seen_ms - e.time;       // без знака: сыграно раньше плана дало бы огромное число
        max_late = std::max(max_late, late);
        min_late = std::min(min_late, late);
    }
    CHECK(live.events.size() > 3000);                   // 738 тактов, около 3500 событий
    CHECK(live.log_lines > live.events.size());         // события и начала тактов
    CHECK(min_late < 3);                                // обычно сыграно в первом же блоке после планового времени
    CHECK(max_late <= 3);                               // и никогда позже блока: нет дрейфа за 30 минут
    CHECK(live.stats.underruns == 0);
    CHECK(live.stats.log_dropped == 0);
    CHECK(live.stats.time_ms == 1800000);
    CHECK(live.stats.bars_produced > 700);
    CHECK(live.bad_off == 0 && live.active == 0);
    CHECK(live.max_active <= (int)VOICEMGR_BUDGET_MELODY);
}

// Пустая очередь: плеер не зависает и не ломает ноты, играет такт тишины, считает, потом музыка возвращается.
void test_underrun() {
    Trace t;
    g_trace = &t;
    const LivePlayer_Engine engine{TOn, TOff, nullptr};
    LivePlayer_Init(kSeed, &engine);
    LivePlayer_Start();                                  // очередь не наполнена
    const uint32_t bar_frames = 16 * 150 * 48;           // такт тишины: 16 шагов по 150 мс
    uint32_t frames = 0;
    for (; frames < 3 * bar_frames + 1000; frames += 128) LivePlayer_Render(128);
    LivePlayer_Stats st;
    LivePlayer_GetStats(&st);
    CHECK(st.underruns == 4);                            // такты в 0, 2,4, 4,8 и 7,2 с
    CHECK(t.notes.empty());                              // тишина
    uint32_t silent_events = 0;
    const Sequencer_Sink count_sink{nullptr, [](void *c, const Sequencer_EventInfo *) { ++*static_cast<uint32_t *>(c); },
                                    nullptr, nullptr, &silent_events};
    LivePlayer_DrainLog(&count_sink);
    CHECK(silent_events == 4);
    for (frames = 0; frames < 20 * 48000; frames += 128) {
        LivePlayer_Produce();                            // главный цикл ожил и работает в каждом проходе
        LivePlayer_Render(128);
    }
    LivePlayer_GetStats(&st);
    CHECK(st.underruns == 4);                            // новых провалов нет
    CHECK(t.notes.size() > 20);                          // музыка пошла
    LivePlayer_AllNotesOff();
    CHECK(t.bad_off == 0 && t.active == 0);
}

// ---------- композитор на E-Piano ----------

void SynOn(uint8_t n, uint8_t v) { Synth_NoteOn(n, v); }
void SynOff(uint8_t n) { Synth_NoteOff(n); }
void SynAll() { Synth_AllNotesOff(); }

void test_with_synth() {
    const LivePlayer_Engine engine{SynOn, SynOff, SynAll};
    Synth_Init();
    LivePlayer_Init(kSeed, &engine);
    LivePlayer_Produce();
    LivePlayer_Start();
    const uint32_t seconds = 240;
    const uint32_t blocks = seconds * 375;
    int peak = 0;
    int max_voices = 0;
    double sum_sq = 0;
    uint64_t samples = 0;
    int16_t block[256];
    for (uint32_t b = 0; b < blocks; ++b) {
        LivePlayer_Produce();
        LivePlayer_Render(128);
        Synth_Render(block, 128);
        for (int i = 0; i < 256; ++i) {
            peak = std::max(peak, std::abs((int)block[i]));
            sum_sq += (double)block[i] * block[i];
        }
        samples += 256;
        max_voices = std::max(max_voices, (int)Synth_GetActiveVoices());
    }
    LivePlayer_Stats st;
    LivePlayer_GetStats(&st);
    CHECK(st.underruns == 0);
    CHECK(Synth_GetDroppedEvents() == 0);
    CHECK(max_voices >= 2 && max_voices <= 8);           // голоса движка с хвостами релиза; нот одновременно не больше 3 (см. выше)
    CHECK(peak > 3000);                                  // музыка звучит
    CHECK(peak < 19660);                                 // ниже порога лимитера: без его искажений
    CHECK(std::sqrt(sum_sq / (double)samples) > 300.0);
    // после All Notes Off ничего не звучит
    LivePlayer_AllNotesOff();
    for (int i = 0; i < 48000 * 4 / 128; ++i) Synth_Render(block, 128);
    CHECK(Synth_GetActiveVoices() == 0);
}

}  // namespace

int main() {
    test_clock();
    test_bar_queue();
    test_bar_queue_threads();
    test_seq_log();
    test_seq_log_threads();
    test_live_equals_direct();
    test_tempo_30_minutes();
    test_underrun();
    test_with_synth();
    return purrmidi_test::Finish("test_live_player");
}
