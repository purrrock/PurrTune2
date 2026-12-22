/* Step D5: no sustained semitone clashes, the melody and the bass notes are untouched */
#include <cstring>
#include "check.h"
#include "composer.h"
#include "balance.h"

static bool Rubs(const Music_Bar &m, int note, int start, int end, int limit)
{
    int step = 0;
    for (int i = 0; i < m.count; i++) {
        const Music_Event &e = m.events[i];
        const int from = step, to = step + e.steps;
        step = to;
        const int overlap = (to < end ? to : end) - (from > start ? from : start);
        if (e.note == MUSIC_REST || overlap < limit) continue;
        const int tones = (e.flags & MUSIC_ARPEGGIO) ? 3 : 1;
        for (int t = 0; t < tones; t++) {
            const int d = (t ? e.arpeggio[t - 1] : e.note) - note;
            if (d == 1 || d == -1 || d == 13 || d == -13) return true;
        }
    }
    return false;
}

int main()
{
    long thinned = 0, accents = 0;

    for (uint32_t seed = 1; seed <= 50; seed++) {
        Composer_Init(seed);
        Harmony_Init();
        Bass_Init();
        for (int b = 0; b < 400; b++) {
            Music_Bar m{};
            m.count = Composer_NextBar(m.events);
            Composer_GetBarInfo(&m.info);
            m.harmony_count = Harmony_PlanBar(&m.info, m.harmony);
            m.bass_count = Bass_PlanBar(&m.info, m.bass);
            m.arpeggio_count = Arpeggio_PlanBar(&m.info, ARPEGGIO_DENSITY_NORMAL, m.arpeggio);
            m.arpeggio_count = Arpeggio_AvoidMelody(m.arpeggio, m.arpeggio_count, m.events, m.count);
            const Music_Bar before = m;

            Balance_Apply(&m);

            CHECK(m.count == before.count && std::memcmp(m.events, before.events, sizeof(m.events)) == 0);
            CHECK(m.harmony_count == before.harmony_count && m.bass_count == before.bass_count);
            for (int i = 0; i < m.harmony_count; i++) {
                const Harmony_Event &h = m.harmony[i];
                CHECK(h.note_count >= 1 && h.note_count <= before.harmony[i].note_count);
                if (h.note_count < before.harmony[i].note_count) thinned++;
                for (int n = 0; n < h.note_count; n++)
                    CHECK(h.note_count == 1 || !Rubs(m, h.notes[n], h.at_step, h.at_step + h.steps, 4));
                CHECK(h.velocity <= HARMONY_MAX_VELOCITY);
                if (h.velocity > before.harmony[i].velocity) accents++;
            }
            for (int i = 0; i < m.bass_count; i++) {
                CHECK(m.bass[i].notes[0] == before.bass[i].notes[0]);
                CHECK(m.bass[i].velocity <= BASS_MAX_VELOCITY);
            }
            for (int i = 0; i < m.arpeggio_count; i++) {
                const Arpeggio_Event &a = m.arpeggio[i];
                CHECK(!Rubs(m, a.notes[0], a.at_step, a.at_step + a.steps, 2));
            }
        }
    }
    CHECK(thinned > 0);
    CHECK(accents > 0);
    return purrmidi_test::Finish("test_balance");
}
