/* INFINITE mode (step E3): an hour of music per seed, all the parts */
#include <set>
#include <string>

#include "arpeggio.h"
#include "bass.h"
#include "check.h"
#include "composer.h"
#include "harmony.h"
#include "rhythm.h"

namespace {

/* Bit n = pitch class n (C = 0) belongs to the key */
uint32_t Scale(uint8_t key)
{
    uint32_t mask = 0;
    for (int pc : {9, 11, 0, 2, 4, 5, 8}) {
        mask |= 1u << (Key_Note((uint8_t)(60 + pc), key) % 12);
    }
    return mask;
}

bool InKey(uint8_t note, uint8_t key) { return ((Scale(key) >> (note % 12)) & 1u) != 0; }

}  // namespace

int main()
{
    std::set<uint8_t> keys_seen;
    long majors = 0, bars = 0;
    int away = 0;  /* modulations that do not pass through home */

    for (uint32_t seed = 1; seed <= 20; ++seed) {
        Composer_Init(seed * 2654435761u);
        Composer_SetMode(COMPOSER_MODE_INFINITE);
        Harmony_Init();
        Bass_Init();

        std::set<std::string> compositions;
        std::string current;
        uint32_t number = 1;
        uint8_t key = KEY_A_MINOR, tempo = 0;
        double ms = 0;

        while (ms < 60.0 * 60.0 * 1000.0) {
            Music_Event events[COMPOSER_MAX_EVENTS];
            Composer_BarInfo info;
            const uint8_t count = Composer_NextBar(events);
            Composer_GetBarInfo(&info);

            /* never silent, never stopping */
            CHECK(info.kind == COMPOSER_BAR_NORMAL || info.kind == COMPOSER_BAR_BRIDGE);
            keys_seen.insert(info.key);
            majors += Key_IsMajor(info.key);
            ++bars;
            if (info.kind == COMPOSER_BAR_BRIDGE) {
                CHECK(info.key != key);
                {
                    /* related keys only: signatures (in fifths) differ by one at most, or parallel */
                    static const int fifths[KEY_COUNT] = {0, 3, -1, 1, 0, 2, -1, 1};
                    CHECK(std::abs(fifths[info.key] - fifths[key]) <= 1 || Key_Offset(info.key) == Key_Offset(key));
                }
                if (key != KEY_A_MINOR && info.key != KEY_A_MINOR) {
                    ++away;
                }
                key = info.key;
            } else {
                CHECK(info.key == key);  /* a key changes only through a bridge */
                if (info.composition != number) {
                    CHECK(compositions.insert(current).second);  /* no composition twice */
                    current.clear();
                    number = info.composition;
                    /* one tempo step at a time: at most 10 points */
                    CHECK(tempo == 0 || std::abs((int)info.tempo - (int)tempo) <= 10);
                }
                if (info.part == 0 && info.bar == 0) {
                    tempo = info.tempo;
                }
            }

            uint32_t steps = 0;
            for (uint8_t i = 0; i < count; ++i) {
                const Music_Event &e = events[i];
                steps += e.steps;
                ms += (double)e.steps * RHYTHM_STEP_MS * e.stretch / 100.0;
                current += std::to_string(e.note) + ":" + std::to_string(e.steps) + " ";
                if (e.note == MUSIC_REST) {
                    continue;
                }
                CHECK(InKey(e.note, info.key));
                CHECK(e.note >= 57 && e.note <= 81);
                if ((e.flags & MUSIC_ARPEGGIO) != 0) {
                    for (uint8_t tone : e.arpeggio) {
                        CHECK(InKey(tone, info.key));
                        CHECK(tone <= 90);
                    }
                }
            }
            CHECK(steps == 16);

            Harmony_Event harmony[HARMONY_MAX_EVENTS];
            const uint8_t chords = Harmony_PlanBar(&info, harmony);
            CHECK(chords > 0);
            for (uint8_t i = 0; i < chords; ++i) {
                for (uint8_t n = 0; n < harmony[i].note_count; ++n) {
                    CHECK(InKey(harmony[i].notes[n], info.key));
                    CHECK(harmony[i].notes[n] >= HARMONY_NOTE_LOW && harmony[i].notes[n] <= HARMONY_NOTE_HIGH);
                }
            }
            Bass_Event bass[BASS_MAX_EVENTS];
            const uint8_t basses = Bass_PlanBar(&info, bass);
            CHECK(basses > 0);
            for (uint8_t i = 0; i < basses; ++i) {
                CHECK(InKey(bass[i].notes[0], info.key));
                CHECK(bass[i].notes[0] >= BASS_NOTE_LOW && bass[i].notes[0] <= BASS_NOTE_HIGH);
            }
            Arpeggio_Event arpeggio[ARPEGGIO_MAX_EVENTS];
            const uint8_t tones = Arpeggio_PlanBar(&info, ARPEGGIO_DENSITY_NORMAL, arpeggio);
            for (uint8_t i = 0; i < tones; ++i) {
                CHECK(InKey(arpeggio[i].notes[0], info.key));
                CHECK(arpeggio[i].notes[0] >= ARPEGGIO_NOTE_LOW && arpeggio[i].notes[0] <= ARPEGGIO_NOTE_HIGH);
            }
        }
        CHECK(compositions.size() > 60);
    }
    CHECK(keys_seen.size() == KEY_COUNT);
    CHECK(away > 0);
    CHECK(majors * 2 > bars);  /* more major than minor */
    std::printf("major bars: %ld %%\n", majors * 100 / bars);

    /* the scales themselves: bit n = pitch class n, C = 0 */
    const auto set = [](std::initializer_list<int> pcs) {
        uint32_t mask = 0;
        for (int pc : pcs) mask |= 1u << pc;
        return mask;
    };
    CHECK(Scale(KEY_C_MAJOR) == set({0, 2, 4, 5, 7, 9, 11}));
    CHECK(Scale(KEY_G_MAJOR) == set({7, 9, 11, 0, 2, 4, 6}));
    CHECK(Scale(KEY_F_MAJOR) == set({5, 7, 9, 10, 0, 2, 4}));
    CHECK(Scale(KEY_D_MAJOR) == set({2, 4, 6, 7, 9, 11, 1}));
    CHECK(Scale(KEY_A_MAJOR) == set({9, 11, 1, 2, 4, 6, 8}));
    return purrmidi_test::Finish("test_infinite");
}
