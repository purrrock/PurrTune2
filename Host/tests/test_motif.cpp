// Память мотивов (шаг E1): тема запоминается при первом изложении и повторяется, всё задаётся seed.
#include <cstdint>
#include <cstdio>
#include <cstring>

#include "check.h"
#include "composer.h"

namespace {

struct Bar {
    Music_Event events[COMPOSER_MAX_EVENTS];
    uint8_t count;
};

// Первые 16 тактов следующей композиции (такты окончания и паузы пропускаются)
void NextComposition(Bar (&bars)[16]) {
    Composer_BarInfo info;
    int n = 0;
    while (n < 16) {
        bars[n].count = Composer_NextBar(bars[n].events);
        Composer_GetBarInfo(&info);
        if (info.kind == COMPOSER_BAR_NORMAL) ++n;
    }
}

// Высоты, ритм и артикуляция; громкость, темп и скольжение принадлежат части, а не теме
bool SameEvent(const Music_Event &a, const Music_Event &b) {
    const uint8_t mask = MUSIC_ACCENT | MUSIC_STACCATO;
    return a.note == b.note && a.steps == b.steps && (a.flags & mask) == (b.flags & mask);
}

void test_add_and_contour() {
    Motif_Bar bar;
    Motif_Clear(&bar.half[0]);
    Motif_Clear(&bar.half[1]);
    Motif_Add(&bar.half[0], 7, 4, 0);
    Motif_Add(&bar.half[0], MOTIF_REST, 4, 0);
    Motif_Add(&bar.half[1], 9, 2, 0);
    Motif_Add(&bar.half[1], 8, 6, 0);
    int8_t intervals[4];
    CHECK(Motif_Contour(&bar, intervals, 4) == 2);
    CHECK(intervals[0] == 2 && intervals[1] == -1);
    CHECK(Motif_Contour(&bar, intervals, 1) == 1);
    for (int i = 0; i < 10; ++i) Motif_Add(&bar.half[0], 1, 1, 0);
    CHECK(bar.half[0].count == MOTIF_HALF_NOTES);
}

void test_theme_returns() {
    long notes = 0, same = 0;
    for (uint32_t seed = 1; seed <= 200; ++seed) {
        Composer_Init(seed);
        for (int c = 0; c < 5; ++c) {
            Bar bars[16];
            NextComposition(bars);
            // A' (такты 4..7) и последнее A (12..14) против первого A; изменённые половины не считаются
            const int repeats[][2] = {{4, 0}, {5, 1}, {6, 2}, {7, 3}, {12, 0}, {13, 1}, {14, 2}};
            for (const auto &r : repeats) {
                const Bar &again = bars[r[0]], &first = bars[r[1]];
                const bool half_varied = r[0] == 5 || r[0] == 14;
                unsigned position = 0;
                for (uint8_t i = 0; i < again.count && i < first.count; ++i) {
                    if (half_varied && position >= 8) break;
                    position += again.events[i].steps;
                    CHECK(again.events[i].steps == first.events[i].steps);  // ритм всегда тот же
                    ++notes;
                    if (SameEvent(again.events[i], first.events[i])) ++same;
                }
            }
        }
    }
    std::printf("theme repeated note for note: %ld of %ld (%.2f%%)\n", same, notes, 100.0 * same / notes);
    CHECK(same * 100 >= notes * 93);
}

void test_theme_from_seed() {
    Motif_Theme first[2];
    Bar bars[16];
    Composer_Init(1234);
    NextComposition(bars);
    first[0] = *Composer_GetTheme(COMPOSER_THEME_A);
    first[1] = *Composer_GetTheme(COMPOSER_THEME_B);
    for (int s = 0; s < 2; ++s) {
        for (int b = 0; b < 4; ++b) {
            unsigned steps = 0;
            for (const Motif_Half &half : first[s].bar[b].half) {
                for (uint8_t i = 0; i < half.count; ++i) steps += half.steps[i];
            }
            CHECK(steps == 16);
        }
    }
    Composer_Init(99);
    NextComposition(bars);
    Composer_Init(1234);
    NextComposition(bars);
    for (uint8_t s = 0; s < 2; ++s) {
        const Motif_Theme *again = Composer_GetTheme(s);
        for (int b = 0; b < 4; ++b) {
            for (int h = 0; h < 2; ++h) {
                const Motif_Half &x = first[s].bar[b].half[h], &y = again->bar[b].half[h];
                CHECK(x.count == y.count);
                CHECK(std::memcmp(x.degree, y.degree, x.count) == 0);
                CHECK(std::memcmp(x.steps, y.steps, x.count) == 0);
                CHECK(std::memcmp(x.flags, y.flags, x.count) == 0);
            }
        }
    }
}

}  // namespace

int main() {
    test_add_and_contour();
    test_theme_returns();
    test_theme_from_seed();
    return purrmidi_test::Finish("test_motif");
}
