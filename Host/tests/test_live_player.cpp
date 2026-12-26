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

Music_Bar MakeBar(unsigned seed, uint8_t events, uint8_t chords) {
    Music_Bar bar{};
    bar.arpeggio_count = (uint8_t)(seed % 5);
    for (uint8_t k = 0; k < bar.arpeggio_count; ++k) {
        bar.arpeggio[k].at_step = (uint8_t)(2 * k);
        bar.arpeggio[k].steps = 2;
        bar.arpeggio[k].velocity = 30;
        bar.arpeggio[k].note_count = 1;
        bar.arpeggio[k].notes[0] = (uint8_t)(82 + seed % 12);
    }
    bar.bass_count = (uint8_t)(seed % 3);
    for (uint8_t k = 0; k < bar.bass_count; ++k) {
        bar.bass[k].at_step = (uint8_t)(8 * k);
        bar.bass[k].steps = 8;
        bar.bass[k].velocity = (uint8_t)(40 + k);
        bar.bass[k].note_count = 1;
        bar.bass[k].notes[0] = (uint8_t)(33 + seed % 12);
    }
    bar.count = events;
    for (uint8_t k = 0; k < events; ++k) bar.events[k] = MakeEvent((uint8_t)((seed + k) & 0x7F));
    bar.info.composition = seed;
    bar.harmony_count = chords;
    for (uint8_t k = 0; k < chords; ++k) {
        bar.harmony[k].at_step = (uint8_t)(8 * k);
        bar.harmony[k].steps = 8;
        bar.harmony[k].velocity = (uint8_t)(30 + k);
        bar.harmony[k].note_count = 3;
        for (uint8_t n = 0; n < 3; ++n) bar.harmony[k].notes[n] = (uint8_t)(45 + n + seed % 5);
    }
    return bar;
}

void test_bar_queue() {
    BarQueue_Init();
    Music_Bar out{};
    CHECK(BarQueue_Pop(&out) == 0);                                      // пустая
    CHECK(BarQueue_Free() == BAR_QUEUE_SLOTS);
    for (unsigned i = 0; i < BAR_QUEUE_SLOTS; ++i) {
        const Music_Bar bar = MakeBar(i + 1, 2, 2);
        CHECK(BarQueue_Push(&bar) == 1);
    }
    CHECK(BarQueue_Free() == 0);
    Music_Bar extra = MakeBar(99, 1, 0);
    CHECK(BarQueue_Push(&extra) == 0);                                   // полная: отказ, ничего не затёрто
    for (unsigned i = 0; i < BAR_QUEUE_SLOTS; ++i) {
        CHECK(BarQueue_Pop(&out) == 1);
        const Music_Bar want = MakeBar(i + 1, 2, 2);
        CHECK(out.count == 2 && out.info.composition == i + 1);          // по порядку
        CHECK(out.events[0].note == want.events[0].note && out.events[1].note == want.events[1].note);
        CHECK(out.harmony_count == 2 && out.harmony[1].at_step == 8 && out.harmony[1].velocity == 31 &&
              out.harmony[0].notes[2] == want.harmony[0].notes[2]);      // аккорды едут вместе с тактом
        CHECK(out.bass_count == want.bass_count);                         // и бас
        CHECK(out.arpeggio_count == want.arpeggio_count);                 // и арпеджио
        for (uint8_t k = 0; k < want.arpeggio_count; ++k) CHECK(out.arpeggio[k].notes[0] == want.arpeggio[k].notes[0]);
        for (uint8_t k = 0; k < want.bass_count; ++k)
            CHECK(out.bass[k].notes[0] == want.bass[k].notes[0] && out.bass[k].velocity == want.bass[k].velocity);
    }
    CHECK(BarQueue_Pop(&out) == 0);
    // кольцо работает на многих оборотах
    for (unsigned i = 0; i < 1000; ++i) {
        const Music_Bar one = MakeBar(i, 1, i % 3 > 1 ? 0 : (uint8_t)(i % 3));
        CHECK(BarQueue_Push(&one) == 1);
        CHECK(BarQueue_Pop(&out) == 1 && out.events[0].note == (i & 0x7F) && out.harmony_count == one.harmony_count);
    }
    // неверные такты не принимаются: пустой, слишком много событий, слишком много аккордов
    Music_Bar bad = MakeBar(1, 1, 0);
    bad.count = 0;
    CHECK(BarQueue_Push(&bad) == 0);
    bad.count = COMPOSER_MAX_EVENTS + 1;
    CHECK(BarQueue_Push(&bad) == 0);
    bad = MakeBar(1, 1, 0);
    bad.harmony_count = HARMONY_MAX_EVENTS + 1;
    CHECK(BarQueue_Push(&bad) == 0);
    bad = MakeBar(1, 1, 0);
    bad.arpeggio_count = ARPEGGIO_MAX_EVENTS + 1;
    CHECK(BarQueue_Push(&bad) == 0);
    bad.arpeggio_count = 0;
    bad.bass_count = BASS_MAX_EVENTS + 1;
    CHECK(BarQueue_Push(&bad) == 0);
}

// Два потока: производитель кладёт такты с номерами, потребитель забирает; порядок и целостность сохранены.
void test_bar_queue_threads() {
    BarQueue_Init();
    constexpr int kBars = 20000;
    std::atomic<bool> bad{false};
    std::thread producer([&]() {
        for (int i = 0; i < kBars;) {
            const Music_Bar bar = MakeBar((unsigned)i, 3, (uint8_t)(i % 3));
            if (BarQueue_Push(&bar)) ++i;
            else std::this_thread::yield();
        }
    });
    std::thread consumer([&]() {
        for (int i = 0; i < kBars;) {
            Music_Bar out;
            if (BarQueue_Pop(&out) == 0) { std::this_thread::yield(); continue; }
            const Music_Bar want = MakeBar((unsigned)i, 3, (uint8_t)(i % 3));
            if (out.count != 3 || out.info.composition != (uint32_t)i || out.harmony_count != want.harmony_count ||
                out.bass_count != want.bass_count) bad = true;
            for (int k = 0; k < want.bass_count; ++k) if (out.bass[k].notes[0] != want.bass[k].notes[0]) bad = true;
            for (int k = 0; k < 3; ++k) if (out.events[k].note != want.events[k].note) bad = true;
            for (int k = 0; k < want.harmony_count; ++k) if (out.harmony[k].notes[2] != want.harmony[k].notes[2]) bad = true;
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

void CollectBass(void *ctx, const Sequencer_BassInfo *info) {
    char line[MUSIC_LOG_LINE_MAX];
    MusicLog_FormatBass(line, sizeof line, info);
    static_cast<LogCollector *>(ctx)->lines.push_back(line);
}

void CollectHarmony(void *ctx, const Sequencer_HarmonyInfo *info) {
    char line[MUSIC_LOG_LINE_MAX];
    MusicLog_FormatHarmony(line, sizeof line, info);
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
    const Sequencer_Sink out{CollectBar, CollectEvent, nullptr, nullptr, &replay, CollectHarmony, nullptr, nullptr, CollectBass, nullptr, nullptr, nullptr, nullptr};
    Sequencer_HarmonyInfo hi{};
    hi.time = 12450; hi.bar = 7; hi.step = 0; hi.step_ms = 150; hi.velocity = 40; hi.steps = 16; hi.note_count = 3;
    hi.notes[0] = 45; hi.notes[1] = 48; hi.notes[2] = 53;
    sink->harmony_start(nullptr, &hi);
    CollectHarmony(&direct, &hi);
    Sequencer_BassInfo bi2{};
    bi2.time = 12450; bi2.bar = 7; bi2.step = 8; bi2.step_ms = 150; bi2.velocity = 44; bi2.steps = 8; bi2.note_count = 1;
    bi2.notes[0] = 33;
    sink->bass_start(nullptr, &bi2);
    CollectBass(&direct, &bi2);
    CHECK(SeqLog_Drain(&out) == 4);
    CHECK(replay.lines == direct.lines);
    CHECK(replay.lines[2].find("harmony A2 C3 F3") != std::string::npos);
    CHECK(replay.lines[3].find("bass A1") != std::string::npos);
    CHECK(SeqLog_Drain(&out) == 0);                    // уже выбрано
    // переполнение: SEQ_LOG_SLOTS записей влезает, остальные теряются и считаются
    SeqLog_Init();
    for (unsigned i = 0; i < SEQ_LOG_SLOTS + 5; ++i) sink->event_start(nullptr, &ei);
    CHECK(SeqLog_GetDropped() == 5);
    LogCollector rep2;
    const Sequencer_Sink out2{CollectBar, CollectEvent, nullptr, nullptr, &rep2, CollectHarmony, nullptr, nullptr, CollectBass, nullptr, nullptr, nullptr, nullptr};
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
    }, nullptr, nullptr, &ctx, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr};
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

struct HarmRec {
    uint32_t time, bar;
    uint8_t step, velocity, steps, n0, n1, n2;
    uint32_t seen_ms;
};

struct Trace {
    std::vector<HarmRec> basses;           // записи басовых нот (n0 - нота)
    std::vector<NoteRec> bass_notes;
    int bass_active = 0, bass_max_active = 0;
    std::vector<HarmRec> harmonies;
    std::vector<EvRec> events;
    std::vector<NoteRec> notes;            // мелодия
    std::vector<NoteRec> harmony_notes;    // аккорды: ноты не выше HARMONY_NOTE_HIGH, мелодия всегда выше
    uint32_t now_ms = 0;
    LivePlayer_Stats stats{};
    uint32_t log_lines = 0;
    int active = 0, max_active = 0, bad_off = 0;
    int harmony_active = 0, harmony_max_active = 0;
    bool sounding[128] = {};
};

Trace *g_trace;

void TEvent(void *, const Sequencer_EventInfo *i) {
    const Music_Event &e = *i->event;
    g_trace->events.push_back({i->time, i->bar, i->step_ms, i->step, i->velocity, e.note, e.flags, e.steps, e.stretch,
                               e.arpeggio[0], e.arpeggio[1], g_trace->now_ms});
}
// Партии различаются по высоте: бас не выше BASS_NOTE_HIGH, аккорды не выше HARMONY_NOTE_HIGH, мелодия выше
void TOn(uint8_t n, uint8_t v) {
    Trace *t = g_trace;
    const bool bass = n <= BASS_NOTE_HIGH;
    const bool chord = !bass && n <= HARMONY_NOTE_HIGH;
    (bass ? t->bass_notes : chord ? t->harmony_notes : t->notes).push_back({'n', n, v});
    if (t->sounding[n]) ++t->bad_off;                      // нота уже звучит
    t->sounding[n] = true;
    t->max_active = std::max(t->max_active, ++t->active);
    if (chord) t->harmony_max_active = std::max(t->harmony_max_active, ++t->harmony_active);
    if (bass) t->bass_max_active = std::max(t->bass_max_active, ++t->bass_active);
}
void TOff(uint8_t n) {
    Trace *t = g_trace;
    const bool bass = n <= BASS_NOTE_HIGH;
    const bool chord = !bass && n <= HARMONY_NOTE_HIGH;
    (bass ? t->bass_notes : chord ? t->harmony_notes : t->notes).push_back({'f', n, 0});
    if (!t->sounding[n]) ++t->bad_off;
    t->sounding[n] = false;
    --t->active;
    if (chord) --t->harmony_active;
    if (bass) --t->bass_active;
}
void TBass(void *, const Sequencer_BassInfo *i) {
    g_trace->basses.push_back({i->time, i->bar, i->step, i->velocity, i->steps, i->notes[0], 0, 0, g_trace->now_ms});
}
void THarmony(void *, const Sequencer_HarmonyInfo *i) {
    g_trace->harmonies.push_back({i->time, i->bar, i->step, i->velocity, i->steps, i->notes[0], i->notes[1], i->notes[2], g_trace->now_ms});
}
void TSOn(void *, uint8_t n, uint8_t v) { TOn(n, v); }
void TSOff(void *, uint8_t n) { TOff(n); }

constexpr uint32_t kSeed = COMPOSER_SEED;

// Прямой секвенсор с композитором, часы 1 мс (эталон)
Trace RunDirect(uint32_t seconds) {
    Trace t;
    g_trace = &t;
    const Sequencer_Sink sink{nullptr, TEvent, TSOn, TSOff, nullptr, THarmony, nullptr, nullptr, TBass, nullptr, nullptr, nullptr, nullptr};
    Sequencer_Init(kSeed, &sink);
    Sequencer_SetHarmony(1);
    Sequencer_SetBass(1);
    Sequencer_SetArpeggio(2);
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
    const LivePlayer_Engine engine{TOn, TOff, nullptr, nullptr, nullptr, nullptr, nullptr};
    LivePlayer_Init(kSeed, &engine);
    LivePlayer_Produce();
    LivePlayer_Start();
    const uint32_t blocks = (uint32_t)((uint64_t)seconds * 48000 / block);
    MusicClock shadow;                                   // те же часы, чтобы знать время блока
    MusicClock_Init(&shadow);
    const Sequencer_Sink log_sink{nullptr, TEvent, nullptr, nullptr, nullptr, THarmony, nullptr, nullptr, TBass, nullptr, nullptr, nullptr, nullptr};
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
    // ноты каждой партии: тот же порядок, высота и сила
    auto same_sequence = [](const std::vector<NoteRec> &x, const std::vector<NoteRec> &y) {
        const size_t k = std::min(x.size(), y.size());
        bool ok = k > 100;
        for (size_t i = 0; i < k && ok; ++i) ok = x[i].kind == y[i].kind && x[i].note == y[i].note && x[i].vel == y[i].vel;
        return ok && std::abs((long)x.size() - (long)y.size()) <= 8;
    };
    CHECK(same_sequence(direct.notes, live.notes));
    CHECK(same_sequence(direct.harmony_notes, live.harmony_notes));
    CHECK(same_sequence(direct.bass_notes, live.bass_notes));
    const size_t bn = std::min(direct.basses.size(), live.basses.size());
    CHECK(bn > 100 && std::abs((long)direct.basses.size() - (long)live.basses.size()) <= 2);
    bool same_bass = true;
    for (size_t i = 0; i < bn && same_bass; ++i) {
        const HarmRec &x = direct.basses[i], &y = live.basses[i];
        same_bass = x.time == y.time && x.bar == y.bar && x.step == y.step && x.velocity == y.velocity &&
                    x.steps == y.steps && x.n0 == y.n0;
    }
    CHECK(same_bass);
    // аккорды: те же события с теми же плановыми временами
    const size_t h = std::min(direct.harmonies.size(), live.harmonies.size());
    CHECK(h > 100);
    CHECK(std::abs((long)direct.harmonies.size() - (long)live.harmonies.size()) <= 2);
    bool same_chords = true;
    for (size_t i = 0; i < h && same_chords; ++i) {
        const HarmRec &x = direct.harmonies[i], &y = live.harmonies[i];
        same_chords = x.time == y.time && x.bar == y.bar && x.step == y.step && x.velocity == y.velocity &&
                      x.steps == y.steps && x.n0 == y.n0 && x.n1 == y.n1 && x.n2 == y.n2;
    }
    CHECK(same_chords);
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
    CHECK(live.max_active <= (int)(VOICEMGR_BUDGET_MELODY + VOICEMGR_BUDGET_HARMONY + VOICEMGR_BUDGET_BASS + VOICEMGR_BUDGET_ARPEGGIO));
    CHECK(live.bass_max_active == (int)VOICEMGR_BUDGET_BASS);       // одна басовая нота за раз
    CHECK(live.bass_notes.size() > 1500 && live.basses.size() > 700);
    uint32_t bass_late = 0;
    for (const HarmRec &br : live.basses) bass_late = std::max(bass_late, br.seen_ms - br.time);
    CHECK(bass_late <= 3);
    CHECK(live.harmony_max_active == (int)HARMONY_MAX_NOTES);       // аккорды звучат полным трезвучием
    CHECK(live.harmony_notes.size() > 2000);
    CHECK(live.harmonies.size() > 800);                 // около 738 тактов, часть с двумя аккордами
    uint32_t harmony_late = 0;
    for (const HarmRec &hr : live.harmonies) harmony_late = std::max(harmony_late, hr.seen_ms - hr.time);
    CHECK(harmony_late <= 3);
}

// Пустая очередь: плеер не зависает и не ломает ноты, играет такт тишины, считает, потом музыка возвращается.
void test_underrun() {
    Trace t;
    g_trace = &t;
    const LivePlayer_Engine engine{TOn, TOff, nullptr, nullptr, nullptr, nullptr, nullptr};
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
                                    nullptr, nullptr, &silent_events, nullptr, nullptr, nullptr, nullptr, nullptr,
                                    nullptr, nullptr, nullptr};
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
    const LivePlayer_Engine engine{SynOn, SynOff, SynAll, nullptr, nullptr, nullptr, nullptr};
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

// Запас по громкости: все три партии (мелодия, аккорды, бас) на десяти разных сочинениях по 5 минут остаются
// ниже порога лимитера (0,6 шкалы): его искажения не слышны, события не теряются.
void test_level_headroom() {
    const LivePlayer_Engine engine{SynOn, SynOff, SynAll, nullptr, nullptr, nullptr, nullptr};
    int worst = 0;
    for (uint32_t seed : {1u, 2u, 3u, 7u, 42u, 12345u, 99999u, 0xdeadbeefu, 0x50555252u, 1000003u}) {
        Synth_Init();
        LivePlayer_Init(seed, &engine);
        LivePlayer_SetHarmony(1);
        LivePlayer_SetBass(1);
        LivePlayer_Produce();
        LivePlayer_Start();
        int16_t block[256];
        for (uint32_t b = 0; b < 300 * 375; ++b) {
            LivePlayer_Produce();
            LivePlayer_Render(128);
            Synth_Render(block, 128);
            for (int i = 0; i < 256; ++i) worst = std::max(worst, std::abs((int)block[i]));
        }
        CHECK(Synth_GetDroppedEvents() == 0);
        LivePlayer_Stats st;
        LivePlayer_GetStats(&st);
        CHECK(st.underruns == 0);
    }
    CHECK(worst > 10000);                                // музыка звучит
    CHECK(worst < 19660);                                // и без искажений лимитера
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
    test_level_headroom();
    return purrmidi_test::Finish("test_live_player");
}
