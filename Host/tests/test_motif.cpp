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

// Номер первого события половины такта (0, 1; 2 - конец такта)
uint8_t HalfStart(const Bar &bar, int half) {
    unsigned position = 0;
    uint8_t i = 0;
    while (i < bar.count && position < 8u * half) position += bar.events[i++].steps;
    return i;
}

void test_theme_returns() {
    long notes = 0, same = 0;
    for (uint32_t seed = 1; seed <= 200; ++seed) {
        Composer_Init(seed);
        for (int c = 0; c < 5; ++c) {
            Bar bars[16];
            NextComposition(bars);
            // Половины, которые по правилам docs/FORM.md повторяются без преобразований:
            // такт повтора, такт темы, половины (1 - первая, 2 - вторая, 3 - обе)
            const int repeats[][3] = {{4, 0, 3}, {5, 1, 1}, {6, 2, 1}, {7, 3, 3},
                                      {12, 0, 3}, {13, 1, 2}, {14, 2, 1}};
            for (const auto &r : repeats) {
                const Bar &again = bars[r[0]], &first = bars[r[1]];
                for (int half = 0; half < 2; ++half) {
                    if ((r[2] & (1 << half)) == 0) continue;
                    uint8_t i = HalfStart(again, half), j = HalfStart(first, half);
                    const uint8_t end = HalfStart(again, half + 1);
                    for (; i < end && j < first.count; ++i, ++j) {
                        CHECK(again.events[i].steps == first.events[j].steps);  // ритм тот же
                        ++notes;
                        if (SameEvent(again.events[i], first.events[j])) ++same;
                    }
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
