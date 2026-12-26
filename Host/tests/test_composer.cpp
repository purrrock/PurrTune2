// Тесты композитора (Composer/composer.c): структура тактов, лад и диапазон, детерминированность,
// описание тактов (Composer_GetBarInfo) и "отпечатки" выхода для фиксированных seed.
//
// Отпечатки (kGolden) защищают от случайных изменений музыки. Если композитор изменён намеренно,
// запустите тест: он напечатает новые значения, их нужно вписать в kGolden.
#include <cstdint>
#include <cstdio>
#include <string>

#include "check.h"
#include "composer.h"

namespace {

const uint32_t kSeeds[] = {1, 2, 3, 0x50555252u, 12345, 99999, 0xdeadbeefu, 7, 42, 1000003};
constexpr int kBars = 400;

// Ступени A гармонического минора: A B C D E F G#
bool InScale(unsigned note) {
    switch (note % 12) {
        case 9: case 11: case 0: case 2: case 4: case 5: case 8: return true;
        default: return false;
    }
}

uint32_t Fnv(uint32_t hash, uint32_t value) {
    for (int i = 0; i < 4; ++i) {
        hash ^= (value >> (8 * i)) & 0xFFu;
        hash *= 16777619u;
    }
    return hash;
}

uint32_t Fingerprint(uint32_t seed, int bars) {
    uint32_t hash = 2166136261u;
    Composer_Init(seed);
    for (int b = 0; b < bars; ++b) {
        Music_Event events[COMPOSER_MAX_EVENTS];
        const uint8_t n = Composer_NextBar(events);
        hash = Fnv(hash, n);
        for (uint8_t i = 0; i < n; ++i) {
            hash = Fnv(hash, events[i].note);
            hash = Fnv(hash, events[i].arpeggio[0]);
            hash = Fnv(hash, events[i].arpeggio[1]);
            hash = Fnv(hash, events[i].steps);
            hash = Fnv(hash, events[i].flags);
            hash = Fnv(hash, events[i].stretch);
        }
    }
    return hash;
}

// Каждый такт: 1..8 событий, ровно 16 шагов, ноты из лада и диапазона, без MEOW.
void test_bar_structure() {
    for (uint32_t seed : kSeeds) {
        Composer_Init(seed);
        for (int b = 0; b < kBars; ++b) {
            Music_Event events[COMPOSER_MAX_EVENTS];
            const uint8_t n = Composer_NextBar(events);
            CHECK(n >= 1 && n <= COMPOSER_MAX_EVENTS);

            unsigned steps = 0;
            for (uint8_t i = 0; i < n; ++i) {
                const Music_Event &e = events[i];
                steps += e.steps;
                CHECK(e.steps >= 1);
                if ((e.flags & MUSIC_PAUSE) != 0) {
                    CHECK(e.stretch == COMPOSER_PAUSE_STRETCH);
                } else {
                    CHECK(e.stretch >= 80 && e.stretch <= 200);
                }
                CHECK((e.flags & 0x10u) == 0);  // бывший MUSIC_MEOW не генерируется

                if (e.note != MUSIC_REST) {
                    CHECK(e.note >= 57 && e.note <= 81);
                    CHECK(InScale(e.note));
                    CHECK((e.flags & MUSIC_PAUSE) == 0);
                }
                if ((e.flags & MUSIC_ARPEGGIO) != 0) {
                    CHECK(e.note != MUSIC_REST);
                    CHECK(e.arpeggio[0] > e.note && e.arpeggio[1] > e.arpeggio[0]);
                    CHECK(InScale(e.arpeggio[0]) && InScale(e.arpeggio[1]));
                    CHECK(e.arpeggio[1] <= 93);
                }
            }
            CHECK(steps == 16);
        }
    }
}

// Один seed - один результат, разные seed - разные результаты.
void test_determinism() {
    CHECK(Fingerprint(0x50555252u, 200) == Fingerprint(0x50555252u, 200));
    CHECK(Fingerprint(1, 200) != Fingerprint(2, 200));
    // Повторная инициализация полностью сбрасывает состояние
    const uint32_t first = Fingerprint(77, 50);
    (void)Fingerprint(88, 300);
    CHECK(Fingerprint(77, 50) == first);
    // seed 0 допустим (заменяется единицей) и не зависает
    CHECK(Fingerprint(0, 20) == Fingerprint(1, 20));
}

// Описание такта: произведение A A B A по 4 такта, затем окончание/пауза, нумерация композиций.
void test_bar_info() {
    for (uint32_t seed : kSeeds) {
        Composer_Init(seed);
        uint32_t composition = 0;
        uint8_t expected_part = 0, expected_bar = 0;
        bool in_tail = false;
        int normal_bars_in_composition = 0;
        int compositions_seen = 0;

        for (int b = 0; b < kBars; ++b) {
            Music_Event events[COMPOSER_MAX_EVENTS];
            Composer_BarInfo info;
            (void)Composer_NextBar(events);
            Composer_GetBarInfo(&info);

            if (info.kind == COMPOSER_BAR_NORMAL) {
                if (in_tail) {  // после паузы начинается новая композиция
                    in_tail = false;
                    expected_part = 0;
                    expected_bar = 0;
                    normal_bars_in_composition = 0;
                }
                if (expected_part == 0 && expected_bar == 0) {
                    ++composition;
                    ++compositions_seen;
                }
                CHECK(info.composition == composition);
                CHECK(info.part == expected_part);
                CHECK(info.bar == expected_bar);
                CHECK(info.chord <= 3);
                CHECK(info.tempo >= 80);
                ++normal_bars_in_composition;
                if (++expected_bar == 4) {
                    expected_bar = 0;
                    ++expected_part;
                }
            } else {
                // окончание или пауза идут только после всех 16 тактов композиции
                if (!in_tail) {
                    CHECK(normal_bars_in_composition == 16);
                    CHECK(expected_part == 4);
                }
                in_tail = true;
                CHECK(info.part == COMPOSER_NONE && info.bar == COMPOSER_NONE);
                CHECK(info.composition == composition);
            }
        }
        CHECK(compositions_seen >= 5);
    }
}

void test_chord_names() {
    CHECK(std::string(Composer_ChordName(0)) == "Am");
    CHECK(std::string(Composer_ChordName(1)) == "F");
    CHECK(std::string(Composer_ChordName(2)) == "Dm");
    CHECK(std::string(Composer_ChordName(3)) == "E");
    CHECK(std::string(Composer_ChordName(COMPOSER_NONE)) == "-");
}

struct Golden {
    uint32_t seed;
    uint32_t hash;
};

// Отпечатки первых 200 тактов (см. комментарий в начале файла)
const Golden kGolden[] = {
    {1, 0xB9FA7235u}, {2, 0x70FCA033u}, {3, 0x7B6FDC05u},
    {0x50555252u, 0x0A7C5E4Au}, {12345, 0x90A89D71u}, {0xdeadbeefu, 0x459DF429u},
};

void test_golden() {
    for (const Golden &g : kGolden) {
        const uint32_t actual = Fingerprint(g.seed, 200);
        if (actual != g.hash) {
            std::fprintf(stderr, "golden seed 0x%08X: expected 0x%08X, actual 0x%08X\n", g.seed, g.hash, actual);
        }
        CHECK(actual == g.hash);
    }
}

}  // namespace

int main() {
    test_bar_structure();
    test_determinism();
    test_bar_info();
    test_chord_names();
    test_golden();
    return purrmidi_test::Finish("test_composer");
}
