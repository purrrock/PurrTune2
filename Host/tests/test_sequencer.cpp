// Тесты секвенсора (Music/sequencer.c) и формата лога (Music/music_log.c) на виртуальных часах:
// каждый note_on имеет note_off, нет зависших нот, время событий не плывёт и не зависит от
// неравномерных вызовов Sequencer_Update(), корректна работа вблизи переполнения часов.
#include <cstdint>
#include <cstdio>
#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

#include "check.h"
#include "composer.h"
#include "music_log.h"
#include "rhythm.h"
#include "sequencer.h"

namespace {

struct EventRecord {
    uint32_t time;
    uint32_t bar;
    uint8_t step;
    uint32_t step_ms;
    uint8_t velocity;
    Music_Event event;
};

struct Recorder {
    uint32_t now = 0;
    std::vector<EventRecord> events;
    std::vector<uint32_t> bars;
    int active = 0;
    int max_active = 0;
    int on_count = 0;
    int off_count = 0;
    int bad_off = 0;
    int hanging_at_event_start = 0;
    bool sounding[128] = {};
    std::vector<uint32_t> on_times;
    std::vector<uint32_t> on_notes;
    // note_on / note_off с номером события, к которому они относятся, и временем вызова
    struct NoteLog { size_t event; uint32_t time; uint8_t note; };
    std::vector<NoteLog> on_log;
    std::vector<NoteLog> off_log;
};

void OnBar(void *ctx, uint32_t bar, const Composer_BarInfo *) {
    static_cast<Recorder *>(ctx)->bars.push_back(bar);
}

void OnEvent(void *ctx, const Sequencer_EventInfo *info) {
    Recorder *r = static_cast<Recorder *>(ctx);
    if (r->active != 0) {
        ++r->hanging_at_event_start;
    }
    r->events.push_back({info->time, info->bar, info->step, info->step_ms, info->velocity, *info->event});
}

void OnNoteOn(void *ctx, uint8_t note, uint8_t) {
    Recorder *r = static_cast<Recorder *>(ctx);
    ++r->on_count;
    ++r->active;
    if (r->active > r->max_active) r->max_active = r->active;
    r->sounding[note] = true;
    r->on_times.push_back(r->now);
    r->on_notes.push_back(note);
    r->on_log.push_back({r->events.size() - 1, r->now, note});
}

void OnNoteOff(void *ctx, uint8_t note) {
    Recorder *r = static_cast<Recorder *>(ctx);
    ++r->off_count;
    if (!r->sounding[note]) ++r->bad_off;
    r->sounding[note] = false;
    --r->active;
    r->off_log.push_back({r->events.size() - 1, r->now, note});
}

Sequencer_Sink MakeSink(Recorder *r) {
    return Sequencer_Sink{OnBar, OnEvent, OnNoteOn, OnNoteOff, r, nullptr, nullptr, nullptr, nullptr, nullptr,
                          nullptr, nullptr, nullptr};
}

// Проигрывает bars тактов; jitter != 0 - вызовы Update() идут через случайные интервалы до jitter мс.
void Run(Recorder &r, uint32_t seed, uint32_t start, uint32_t bars, uint32_t jitter) {
    const Sequencer_Sink sink = MakeSink(&r);
    Sequencer_Init(seed, &sink);
    r.now = start;
    Sequencer_Start(start);
    uint32_t rng = 12345;
    while (r.bars.size() <= bars) {
        Sequencer_Update(r.now);
        if (jitter == 0) {
            r.now += 1;
        } else {
            rng = rng * 1664525u + 1013904223u;
            r.now += 1 + (rng >> 16) % jitter;
        }
    }
    Sequencer_AllNotesOff();
}

const uint32_t kSeeds[] = {1, 2, 0x50555252u, 99999, 0xdeadbeefu};

// Каждая нота выключается, ничего не висит, не больше 3 нот сразу (нота + 2 тона арпеджио).
void test_notes_balance() {
    for (uint32_t seed : kSeeds) {
        Recorder r;
        Run(r, seed, 0, 80, 0);
        CHECK(r.on_count > 100);
        CHECK(r.on_count == r.off_count);
        CHECK(r.active == 0);
        CHECK(r.bad_off == 0);
        CHECK(r.max_active <= 3);
        CHECK(r.hanging_at_event_start == 0);
    }
}

// Время старта событий: следующее событие стартует ровно через steps * step_ms - без накопления ошибки.
void test_event_timing_exact() {
    for (uint32_t seed : kSeeds) {
        Recorder r;
        Run(r, seed, 0, 80, 0);
        CHECK(r.events.size() > 100);
        CHECK(r.events[0].time == 0);
        for (size_t i = 1; i < r.events.size(); ++i) {
            const EventRecord &prev = r.events[i - 1];
            CHECK(r.events[i].time == prev.time + prev.event.steps * prev.step_ms);
        }
    }
}

// Неравномерные вызовы Update() не меняют запланированное время и порядок событий и нот.
void test_jitter_does_not_change_plan() {
    for (uint32_t seed : kSeeds) {
        Recorder exact, jittery;
        Run(exact, seed, 0, 60, 0);
        Run(jittery, seed, 0, 60, 30);  // до 30 мс между вызовами, меньше шага (126+ мс)
        const size_t n = std::min(exact.events.size(), jittery.events.size()) - 4;  // последние события могут отличаться обрезкой
        CHECK(n > 100);
        for (size_t i = 0; i < n; ++i) {
            CHECK(exact.events[i].time == jittery.events[i].time);
            CHECK(exact.events[i].event.note == jittery.events[i].event.note);
            CHECK(exact.events[i].event.steps == jittery.events[i].event.steps);
            CHECK(exact.events[i].velocity == jittery.events[i].velocity);
        }
        CHECK(jittery.on_count == jittery.off_count);
        CHECK(jittery.active == 0);
    }
}

// Часы (мс) переполняются каждые ~49 суток: проигрывание через границу даёт ту же музыку.
void test_clock_wrap() {
    for (uint32_t seed : kSeeds) {
        Recorder base, wrapped;
        Run(base, seed, 0, 40, 0);
        Run(wrapped, seed, 0xFFFFFF00u, 40, 0);  // переполнение через 256 мс после старта
        CHECK(base.events.size() == wrapped.events.size());
        const size_t n = std::min(base.events.size(), wrapped.events.size());
        for (size_t i = 0; i < n; ++i) {
            CHECK(wrapped.events[i].time - 0xFFFFFF00u == base.events[i].time);
            CHECK(base.events[i].event.note == wrapped.events[i].event.note);
        }
        CHECK(wrapped.on_count == wrapped.off_count);
    }
}

// Громкость: сильная доля и акцент - громко, слабая - тихо, FORTE - всегда громко, PIANO - только акцент;
// громкое арпеджио (три ноты друг на друге) берётся тише.
void test_velocity_rules() {
    for (uint32_t seed : kSeeds) {
        Recorder r;
        Run(r, seed, 0, 80, 0);
        for (const EventRecord &e : r.events) {
            const bool accent = (e.event.flags & MUSIC_ACCENT) != 0;
            bool loud = Rhythm_IsStrongBeat(e.step) || accent;
            if (e.event.flags & MUSIC_FORTE) loud = true;
            else if (e.event.flags & MUSIC_PIANO) loud = accent;
            const int loud_level = (e.event.flags & MUSIC_ARPEGGIO) ? SEQ_ARPEGGIO_LOUD_VELOCITY : SEQ_VELOCITY_LOUD;
            CHECK(e.velocity == (loud ? loud_level : SEQ_VELOCITY_SOFT));
        }
    }
}

// Длина звучания и старт тонов арпеджио: при вызовах каждую миллисекунду времена точные.
// Обычная нота звучит steps * step_ms - 20 мс, стаккато - 65%, тоны арпеджио стартуют через полшага.
void test_note_lengths_and_arpeggio_timing() {
    int checked_notes = 0, checked_staccato = 0, checked_arpeggio = 0;
    for (uint32_t seed : kSeeds) {
        Recorder r;
        Run(r, seed, 0, 120, 0);
        for (size_t i = 0; i + 1 < r.events.size(); ++i) {  // последнее событие обрезано остановкой
            const EventRecord &e = r.events[i];
            if ((e.event.flags & MUSIC_PAUSE) != 0 || e.event.note == MUSIC_REST) continue;

            const uint32_t length = e.event.steps * e.step_ms;
            const uint32_t sounding_ms = (e.event.flags & MUSIC_STACCATO) ? length * SEQ_STACCATO_PERCENT / 100
                                                                           : length - SEQ_NOTE_GAP_MS;
            const uint32_t spacing = e.step_ms * SEQ_ARPEGGIO_SPACING_PERCENT / 100;
            const size_t tones = (e.event.flags & MUSIC_ARPEGGIO) ? 3 : 1;
            const uint8_t expected[3] = {e.event.note, e.event.arpeggio[0], e.event.arpeggio[1]};

            size_t on_found = 0, off_found = 0;
            for (const auto &on : r.on_log) {
                if (on.event != i) continue;
                CHECK(on_found < tones);
                CHECK(on.note == expected[on_found]);
                CHECK(on.time == e.time + on_found * spacing);
                ++on_found;
            }
            for (const auto &off : r.off_log) {
                if (off.event != i) continue;
                CHECK(off.time == e.time + sounding_ms);
                ++off_found;
            }
            CHECK(on_found == tones);
            CHECK(off_found == tones);
            ++checked_notes;
            if (e.event.flags & MUSIC_STACCATO) ++checked_staccato;
            if (e.event.flags & MUSIC_ARPEGGIO) ++checked_arpeggio;
        }
    }
    CHECK(checked_notes > 500);
    CHECK(checked_staccato > 50);
    CHECK(checked_arpeggio > 5);
}

// Паузы и ноты отдыха ничего не играют; арпеджио - три ноты, стартующие друг за другом.
void test_pause_and_arpeggio() {
    bool saw_pause = false, saw_arpeggio = false;
    for (uint32_t seed : kSeeds) {
        Recorder r;
        Run(r, seed, 0, 120, 0);
        size_t expected_on = 0;
        for (const EventRecord &e : r.events) {
            if ((e.event.flags & MUSIC_PAUSE) != 0 || e.event.note == MUSIC_REST) {
                saw_pause = saw_pause || (e.event.flags & MUSIC_PAUSE) != 0;
                continue;
            }
            expected_on += (e.event.flags & MUSIC_ARPEGGIO) ? 3 : 1;
            saw_arpeggio = saw_arpeggio || (e.event.flags & MUSIC_ARPEGGIO) != 0;
        }
        // Последнее событие может быть обрезано остановкой
        CHECK(r.on_notes.size() + 3 >= expected_on - 3 && r.on_notes.size() <= expected_on);
    }
    CHECK(saw_pause);
    CHECK(saw_arpeggio);
}

// Повторный Sequencer_Init с другим seed начинает всё сначала и не оставляет звучащих нот.
void test_reinit() {
    Recorder a;
    Run(a, 5, 0, 10, 0);
    Recorder b;
    const Sequencer_Sink sink = MakeSink(&b);
    Sequencer_Init(5, &sink);
    Sequencer_Start(0);
    for (b.now = 0; b.now < 500; ++b.now) Sequencer_Update(b.now);
    CHECK(b.active > 0 || b.on_count > 0);
    Sequencer_Init(6, &sink);  // посреди ноты
    CHECK(b.active == 0);
    CHECK(b.on_count == b.off_count);
}

void test_log_format() {
    char name[5];
    CHECK(std::string(MusicLog_NoteName(69, name)) == "A4");
    CHECK(std::string(MusicLog_NoteName(57, name)) == "A3");
    CHECK(std::string(MusicLog_NoteName(80, name)) == "G#5");
    CHECK(std::string(MusicLog_NoteName(60, name)) == "C4");

    Music_Event e = {};
    e.note = 72;
    e.steps = 4;
    e.flags = MUSIC_ACCENT | MUSIC_STACCATO | MUSIC_ARPEGGIO;
    e.arpeggio[0] = 76;
    e.arpeggio[1] = 79;
    e.stretch = 100;
    Sequencer_EventInfo info = {12450, 7, 4, 150, 100, &e};
    char line[MUSIC_LOG_LINE_MAX];
    MusicLog_FormatEvent(line, sizeof line, &info);
    CHECK(std::string(line) == "[ 12.450] step  4 | C5  (72)  4 st v100 | ACC STAC ARP E5 G5");

    e.note = MUSIC_REST;
    e.flags = 0;
    MusicLog_FormatEvent(line, sizeof line, &info);
    CHECK(std::string(line) == "[ 12.450] step  4 | rest 4 st");
    e.flags = MUSIC_PAUSE;
    MusicLog_FormatEvent(line, sizeof line, &info);
    CHECK(std::string(line) == "[ 12.450] step  4 | pause 4 st");

    // Короткий буфер не приводит к переполнению и завершается нулём
    char small[10];
    std::memset(small, 'x', sizeof small);
    MusicLog_FormatEvent(small, sizeof small, &info);
    CHECK(std::strlen(small) < sizeof small);

    Composer_BarInfo bar = {COMPOSER_BAR_NORMAL, 2, 1, 0, 0, 92, COMPOSER_LEAD_EPIANO, 0, KEY_A_MINOR};
    MusicLog_FormatBar(line, sizeof line, 5, &bar);
    CHECK(std::string(line) == "--- bar 5 | composition 2 | part 2/4 A | bar 1/4 | chord Am | tempo 92%");
    bar = {COMPOSER_BAR_PAUSE, 2, COMPOSER_NONE, COMPOSER_NONE, COMPOSER_NONE, 100, COMPOSER_LEAD_EPIANO, 0, KEY_A_MINOR};
    MusicLog_FormatBar(line, sizeof line, 19, &bar);
    CHECK(std::string(line) == "--- bar 19 | pause");
    bar = {COMPOSER_BAR_NORMAL, 2, 1, 0, 0, 92, COMPOSER_LEAD_VIOLIN, 0, KEY_A_MINOR};
    MusicLog_FormatBar(line, sizeof line, 5, &bar);
    CHECK(std::string(line) == "--- bar 5 | composition 2 | part 2/4 A | bar 1/4 | chord Am | tempo 92% | violin");

    // Самые длинные строки помещаются в MUSIC_LOG_LINE_MAX
    for (uint32_t seed : kSeeds) {
        Recorder r;
        Run(r, seed, 4000000000u, 80, 0);
        for (const EventRecord &rec : r.events) {
            Music_Event copy = rec.event;
            Sequencer_EventInfo i2 = {rec.time, rec.bar, rec.step, rec.step_ms, rec.velocity, &copy};
            const size_t n = MusicLog_FormatEvent(line, sizeof line, &i2);
            CHECK(n > 0 && n < sizeof line - 1);
        }
    }
}

}  // namespace

int main() {
    test_notes_balance();
    test_event_timing_exact();
    test_jitter_does_not_change_plan();
    test_clock_wrap();
    test_velocity_rules();
    test_note_lengths_and_arpeggio_timing();
    test_pause_and_arpeggio();
    test_reinit();
    test_log_format();
    return purrmidi_test::Finish("test_sequencer");
}
