// Arpeggio part (step D4): high chord tones above the melody, density, notes on the 1/16 grid also under a long
// melody note, the other parts unchanged, one voice, log line, level and voices on the E-Piano.
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "arpeggio.h"
#include "check.h"
#include "composer.h"
#include "music_log.h"
#include "sequencer.h"
#include "synth_adapter.h"
#include "voice_manager.h"

namespace {

Composer_BarInfo Info(Composer_BarKind kind, uint32_t composition, uint8_t part, uint8_t bar, uint8_t chord) {
    Composer_BarInfo i{};
    i.kind = kind; i.composition = composition; i.part = part; i.bar = bar; i.chord = chord; i.tempo = 100;
    return i;
}

// Tones of the chord, range, density, rhythm.
void test_plan() {
    const int pcs[4][3] = {{9, 0, 4}, {5, 9, 0}, {2, 5, 9}, {4, 8, 11}};
    const int sparse[4] = {0, 2, 4, 2};
    Arpeggio_Event ev[ARPEGGIO_MAX_EVENTS];
    for (uint32_t comp = 1; comp <= 100; ++comp)
        for (uint8_t part = 0; part < 4; ++part)
            for (uint8_t chord = 0; chord < 4; ++chord)
                for (uint8_t density = 0; density <= 2; ++density) {
                    const Composer_BarInfo info = Info(COMPOSER_BAR_NORMAL, comp, part, chord, chord);
                    const uint8_t n = Arpeggio_PlanBar(&info, density, ev);
                    CHECK(n == sparse[part] * density);
                    uint32_t end = 0;
                    for (uint8_t k = 0; k < n; ++k) {
                        CHECK(ev[k].note_count == 1);
                        CHECK(ev[k].notes[0] >= ARPEGGIO_NOTE_LOW && ev[k].notes[0] <= ARPEGGIO_NOTE_HIGH);
                        const int pc = ev[k].notes[0] % 12;
                        CHECK(pc == pcs[chord][0] || pc == pcs[chord][1] || pc == pcs[chord][2]);
                        CHECK(ev[k].velocity >= 26 && ev[k].velocity <= ARPEGGIO_MAX_VELOCITY);
                        CHECK(ev[k].at_step >= end && ev[k].at_step + ev[k].steps <= 16);
                        end = (uint32_t)ev[k].at_step + ev[k].steps;
                    }
                }
    const Composer_BarInfo pause = Info(COMPOSER_BAR_PAUSE, 0, COMPOSER_NONE, COMPOSER_NONE, COMPOSER_NONE);
    CHECK(Arpeggio_PlanBar(&pause, 2, ev) == 0);
    const Composer_BarInfo last = Info(COMPOSER_BAR_ENDING_2, 3, COMPOSER_NONE, COMPOSER_NONE, COMPOSER_NONE);
    CHECK(Arpeggio_PlanBar(&last, 2, ev) == 0);   // the melody rolls the final chord itself
}

struct Rec {
    struct Note { bool on; uint8_t part, note, vel; uint32_t ms; };
    std::vector<Note> notes;
    std::vector<Sequencer_ArpeggioInfo> infos;
    uint32_t now = 0;
    int bad = 0, active = 0, max_active = 0;
    bool sounding[128] = {};
} *g_rec;

void On(void *, uint8_t part, uint8_t n, uint8_t v) {
    g_rec->notes.push_back({true, part, n, v, g_rec->now});
    if (g_rec->sounding[n]) ++g_rec->bad;
    g_rec->sounding[n] = true;
    if (part == SEQ_PART_ARPEGGIO) g_rec->max_active = std::max(g_rec->max_active, ++g_rec->active);
}
void Off(void *, uint8_t part, uint8_t n) {
    g_rec->notes.push_back({false, part, n, 0, g_rec->now});
    if (!g_rec->sounding[n]) ++g_rec->bad;
    g_rec->sounding[n] = false;
    if (part == SEQ_PART_ARPEGGIO) --g_rec->active;
}
void OnArp(void *, const Sequencer_ArpeggioInfo *i) { g_rec->infos.push_back(*i); }

Rec Play(uint32_t seed, uint8_t density, uint32_t seconds, uint32_t stride = 1) {
    Rec r;
    g_rec = &r;
    Sequencer_Sink sink{};
    sink.note_on_part = On;
    sink.note_off_part = Off;
    sink.arpeggio_start = OnArp;
    Sequencer_Init(seed, &sink);
    Sequencer_SetHarmony(1);
    Sequencer_SetBass(1);
    Sequencer_SetArpeggio(density);
    Sequencer_Start(0);
    for (uint32_t ms = 0; ms < seconds * 1000; ms += stride) {
        r.now = ms;
        Sequencer_Update(ms);
    }
    Sequencer_AllNotesOff();
    return r;
}

void test_playback() {
    const Rec off = Play(COMPOSER_SEED, 0, 900);
    const Rec on = Play(COMPOSER_SEED, 2, 900);
    std::vector<Rec::Note> others, arps;
    for (const auto &n : on.notes) (n.part == SEQ_PART_ARPEGGIO ? arps : others).push_back(n);
    CHECK(others.size() == off.notes.size());
    bool same = others.size() == off.notes.size();
    for (size_t i = 0; i < others.size() && same; ++i)
        same = others[i].on == off.notes[i].on && others[i].note == off.notes[i].note && others[i].ms == off.notes[i].ms;
    CHECK(same);                                        // melody, harmony and bass are untouched
    CHECK(on.bad == 0 && on.active == 0 && on.max_active == 1);
    CHECK(arps.size() > 1000);   // on and off events
    const VoiceMgr_Stats *st = VoiceMgr_GetStats();
    CHECK(st->refused_budget[VOICE_PART_ARPEGGIO] == 0 && st->refused_duplicate == 0);
    // the figure is even: inside a bar the notes come at the note spacing, never bunched under a long melody note
    uint32_t last = 0, smallest = 100000;
    for (const auto &n : arps) if (n.on) {
        if (last != 0) smallest = std::min(smallest, n.ms - last);
        last = n.ms;
    }
    CHECK(smallest >= 200);
    CHECK(on.infos.size() > 200);
    CHECK(off.infos.empty());
}

// Notes that would sound during a rolled chord of the melody are dropped, the others stay.
void test_avoid() {
    Music_Event m[3]{};
    m[0].steps = 4; m[1].steps = 8; m[1].flags = MUSIC_ARPEGGIO; m[2].steps = 4;
    Arpeggio_Event ev[ARPEGGIO_MAX_EVENTS];
    const Composer_BarInfo info = Info(COMPOSER_BAR_NORMAL, 1, 2, 0, 0);
    const uint8_t n = Arpeggio_PlanBar(&info, 2, ev);
    CHECK(n == 8);
    CHECK(Arpeggio_AvoidMelody(ev, n, m, 3) == 4);
    CHECK(ev[0].at_step == 0 && ev[1].at_step == 2 && ev[2].at_step == 12 && ev[3].at_step == 14);
}

void test_late_ticks() {
    for (uint32_t stride : {7u, 40u, 250u, 500u}) {
        const Rec r = Play(COMPOSER_SEED, 2, 600, stride);
        CHECK(r.bad == 0 && r.active == 0 && r.max_active <= 1);
    }
}

void test_log_line() {
    Sequencer_ArpeggioInfo i{};
    i.time = 12450; i.steps = 2; i.velocity = 36; i.note_count = 3;
    i.notes[0] = 84; i.notes[1] = 88; i.notes[2] = 93;
    char line[MUSIC_LOG_LINE_MAX];
    const size_t n = MusicLog_FormatArpeggio(line, sizeof line, &i);
    CHECK(std::string(line) == "[ 12.450] step  0 | arp C6 E6 A6 every 2 st v36");
    CHECK(n == std::strlen(line));
}

// All four parts on the E-Piano: peak level and how often all 8 voices are busy.
struct Level { int peak = 0; uint32_t blocks = 0, full = 0; uint32_t dropped = 0; };

void SOn(void *, uint8_t n, uint8_t v) { Synth_NoteOn(n, v); }
void SOff(void *, uint8_t n) { Synth_NoteOff(n); }

Level Render(uint32_t seed, uint8_t density, uint32_t seconds) {
    Level l;
    Sequencer_Sink sink{};
    sink.note_on = SOn;
    sink.note_off = SOff;
    Synth_Init();
    Sequencer_Init(seed, &sink);
    Sequencer_SetHarmony(1);
    Sequencer_SetBass(1);
    Sequencer_SetArpeggio(density);
    Sequencer_Start(0);
    int16_t buf[96];   // 48 frames = 1 ms
    for (uint32_t ms = 0; ms < seconds * 1000; ++ms) {
        Sequencer_Update(ms);
        Synth_Render(buf, 48);
        for (int16_t s : buf) l.peak = std::max(l.peak, std::abs((int)s));
        ++l.blocks;
        if (Synth_GetActiveVoices() >= 8) ++l.full;
    }
    l.dropped = Synth_GetDroppedEvents();
    return l;
}

void test_level() {
    int peak = 0;
    for (uint32_t seed = 1; seed <= 10; ++seed) {
        const Level l = Render(seed, 2, 300);
        peak = std::max(peak, l.peak);
        CHECK(l.dropped == 0);
    }
    const Level a = Render(COMPOSER_SEED, 0, 900), b = Render(COMPOSER_SEED, 2, 900), c = Render(COMPOSER_SEED, 1, 900);
    std::printf("sparse: 8 voices %.1f%%, peak %d\n", 100.0 * c.full / c.blocks, c.peak);
    std::printf("peak of 10 seeds %d; 8 voices: %.1f%% without, %.1f%% with arpeggio; peak %d / %d\n", peak,
                100.0 * a.full / a.blocks, 100.0 * b.full / b.blocks, a.peak, b.peak);
    CHECK(peak < 19660);   // below the knee of the soft limiter
}

}  // namespace

int main() {
    test_plan();
    test_avoid();
    test_playback();
    test_late_ticks();
    test_log_line();
    test_level();
    return purrmidi_test::Finish("test_arpeggio");
}
