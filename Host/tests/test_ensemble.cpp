// Ансамбль композитора: выбор ведущего инструмента, партия ударных, короткая пауза и живой звук.
#include <algorithm>
#include <cstdlib>
#include <set>

#include "check.h"
#include "composer.h"
#include "drums.h"
#include "live_player.h"
#include "rhythm.h"
#include "synth_adapter.h"

namespace {

// Один инструмент на всё произведение; встречаются оба; такты паузы занимают 1,2 с.
void test_lead_and_pause() {
    Composer_Init(COMPOSER_SEED);
    std::set<uint8_t> leads;
    uint32_t composition = 0;
    uint8_t lead = 0;
    bool previous_pause = false;
    for (int b = 0; b < 2000; ++b) {
        Music_Event events[COMPOSER_MAX_EVENTS];
        (void)Composer_NextBar(events);
        Composer_BarInfo info;
        Composer_GetBarInfo(&info);
        if (info.kind == COMPOSER_BAR_PAUSE) {
            CHECK(!previous_pause);  // пауза - один такт
            CHECK(RHYTHM_STEP_MS * events[0].stretch / 100 * events[0].steps == 1200);
            previous_pause = true;
            continue;
        }
        previous_pause = false;
        if (info.composition != composition) {
            composition = info.composition;
            lead = info.lead;
            leads.insert(lead);
        }
        CHECK(info.lead == lead);
    }
    CHECK(leads.size() == 2);
}

void test_drum_plan() {
    for (uint8_t style = 0; style < DRUMS_STYLES; ++style) {
        for (uint8_t part = 0; part < 4; ++part) {
            for (uint8_t bar = 0; bar < 4; ++bar) {
                Composer_BarInfo info{};
                info.kind = COMPOSER_BAR_NORMAL;
                info.part = part;
                info.bar = bar;
                info.style = style;
                Drum_Event e[DRUMS_MAX_EVENTS];
                const uint8_t n = Drums_PlanBar(&info, e);
                CHECK(n > 0 && n < DRUMS_MAX_EVENTS);
                for (uint8_t i = 0; i < n; ++i) {
                    CHECK(e[i].at_step < 16);
                    CHECK(e[i].velocity > 0 && e[i].velocity <= 127);
                    CHECK(i == 0 || e[i - 1].at_step <= e[i].at_step);
                }
            }
        }
    }
    Composer_BarInfo pause{};
    pause.kind = COMPOSER_BAR_PAUSE;
    Drum_Event e[DRUMS_MAX_EVENTS];
    CHECK(Drums_PlanBar(&pause, e) == 0);
}

int g_violin_on, g_drum_on, g_violin_leads;
std::set<uint8_t> g_violin_sounding;

void ViolinOn(uint8_t note, uint8_t velocity) {
    ++g_violin_on;
    g_violin_sounding.insert(note);
    Synth_ViolinNoteOn(note, velocity);
}
void ViolinOff(uint8_t note) {
    g_violin_sounding.erase(note);
    Synth_ViolinNoteOff(note);
}
void DrumOn(uint8_t note, uint8_t velocity) {
    ++g_drum_on;
    Synth_DrumNoteOn(note, velocity);
}
void SetLead(uint8_t violin) {
    g_violin_leads += violin;
    Synth_SetViolinLead(violin);
}

// 10 минут живой игры со звуком: играют все инструменты, ничего не теряется, не зависает и не клиппирует.
void test_live_ensemble() {
    const LivePlayer_Engine engine{Synth_NoteOn, Synth_NoteOff, Synth_AllNotesOff, ViolinOn, ViolinOff, DrumOn, SetLead};
    Synth_Init();
    LivePlayer_Init(COMPOSER_SEED, &engine);
    LivePlayer_Produce();
    LivePlayer_Start();

    int16_t block[256];
    int peak = 0;
    uint32_t voices_under_violin = 0;
    size_t violin_notes_max = 0;
    for (uint32_t b = 0; b < 600u * 375u; ++b) {
        LivePlayer_Produce();
        LivePlayer_Render(128);
        Synth_Render(block, 128);
        for (int16_t v : block) peak = std::max(peak, std::abs(static_cast<int>(v)));
        violin_notes_max = std::max(violin_notes_max, g_violin_sounding.size());
        if (!g_violin_sounding.empty()) voices_under_violin = std::max(voices_under_violin, Synth_GetActiveVoices());
    }
    std::printf("peak %d, violin notes %d, drum hits %d, voices under the violin %u\n", peak, g_violin_on, g_drum_on,
                static_cast<unsigned>(voices_under_violin));
    CHECK(g_violin_on > 0);
    CHECK(g_drum_on > 0);
    CHECK(g_violin_leads > 0);
    CHECK(violin_notes_max <= 3);  // нота и два тона арпеджио
    CHECK(peak > 3000);
    CHECK(peak < 32767);
    CHECK(Synth_GetDroppedEvents() == 0);
    LivePlayer_Stats stats;
    LivePlayer_GetStats(&stats);
    CHECK(stats.underruns == 0);
    LivePlayer_AllNotesOff();
    CHECK(g_violin_sounding.empty());
}

}  // namespace

int main() {
    test_lead_and_pause();
    test_drum_plan();
    test_live_ensemble();
    return purrmidi_test::Finish("test_ensemble");
}
