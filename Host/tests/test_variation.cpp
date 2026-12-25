// Вариации и развитие (шаг E2): преобразования мотива и правила каденций из docs/FORM.md.
#include <cstdint>
#include <cstdio>
#include <initializer_list>

#include "check.h"
#include "composer.h"

namespace {

Motif_Half Half(std::initializer_list<int> degrees, std::initializer_list<int> steps) {
    Motif_Half half;
    Motif_Clear(&half);
    auto s = steps.begin();
    for (int d : degrees) Motif_Add(&half, (int8_t)d, (uint8_t)*s++, 0);
    return half;
}

bool Is(const Motif_Half &h, std::initializer_list<int> degrees, std::initializer_list<int> steps) {
    if (h.count != degrees.size()) return false;
    auto d = degrees.begin();
    auto s = steps.begin();
    for (uint8_t i = 0; i < h.count; ++i) {
        if (h.degree[i] != *d++ || h.steps[i] != *s++) return false;
    }
    return true;
}

void test_transforms() {
    Motif_Half out;

    const Motif_Half figure = Half({7, 9, MOTIF_REST}, {2, 2, 4});
    Motif_Transpose(&figure, &out, -2);
    CHECK(Is(out, {5, 7, MOTIF_REST}, {2, 2, 4}));
    // выше A5 нельзя: вся фигура уходит на октаву, контур сохраняется
    const Motif_Half high = Half({12, 14}, {4, 4});
    Motif_Transpose(&high, &out, 2);
    CHECK(Is(out, {7, 9}, {4, 4}));
    const Motif_Half low = Half({0, 2}, {4, 4});
    Motif_Transpose(&low, &out, -1);
    CHECK(Is(out, {6, 8}, {4, 4}));

    const Motif_Half wave = Half({7, 9, 8}, {4, 2, 2});
    Motif_Invert(&wave, &out);
    CHECK(Is(out, {7, 5, 6}, {4, 2, 2}));

    // дробление: проходящая нота в сторону следующей
    const Motif_Half falling = Half({9, 7}, {4, 4});
    CHECK(Motif_Split(&falling, &out) == 1);
    CHECK(Is(out, {9, 8, 7}, {2, 2, 4}));
    const Motif_Half top = Half({14}, {8});
    CHECK(Motif_Split(&top, &out) == 1);
    CHECK(Is(out, {14, 13}, {4, 4}));
    const Motif_Half full = Half({7, 8, 9, 10}, {2, 2, 2, 2});
    CHECK(Motif_Split(&full, &out) == 0);
    CHECK(Is(out, {7, 8, 9, 10}, {2, 2, 2, 2}));

    // объединение: только равные соседние ноты на своей доле
    CHECK(Motif_Merge(&full, &out) == 1);
    CHECK(Is(out, {7, 9, 10}, {4, 2, 2}));
    const Motif_Half odd = Half({7, 8, 9}, {4, 2, 2});
    CHECK(Motif_Merge(&odd, &out) == 1);
    CHECK(Is(out, {7, 8}, {4, 4}));
    const Motif_Half none = Half({7, 9}, {6, 2});
    CHECK(Motif_Merge(&none, &out) == 0);
    CHECK(Is(out, {7, 9}, {6, 2}));
}

int ClassOf(uint8_t midi) { return midi % 12; }

// Вопрос (такт 2 части) кончается на E, B или D; B кончается на E, G# или B;
// композиция кончается на A.
void test_cadences() {
    long questions = 0, answered = 0, dominants = 0, dominant_ok = 0, finals = 0;
    long sequences = 0, b_parts = 0;
    for (uint32_t seed = 1; seed <= 500; ++seed) {
        Composer_Init(seed);
        uint8_t first_b[COMPOSER_MAX_EVENTS] = {};
        uint8_t first_b_count = 0;
        for (int b = 0; b < 200; ++b) {
            Music_Event events[COMPOSER_MAX_EVENTS];
            Composer_BarInfo info;
            const uint8_t n = Composer_NextBar(events);
            Composer_GetBarInfo(&info);
            if (info.kind != COMPOSER_BAR_NORMAL) continue;

            int last = -1;
            for (uint8_t i = 0; i < n; ++i) {
                if (events[i].note != MUSIC_REST) last = events[i].note;
            }
            if (info.bar == 1) {
                ++questions;
                const int c = ClassOf((uint8_t)last);
                if (c == 4 || c == 11 || c == 2) ++answered;
            }
            if (info.part == 2 && info.bar == 3) {
                ++dominants;
                const int c = ClassOf((uint8_t)last);
                if (c == 4 || c == 8 || c == 11) ++dominant_ok;
            }
            if (info.part == 3 && info.bar == 3) {
                ++finals;
                CHECK(ClassOf((uint8_t)last) == 9);
            }
            // секвенция B: тот же ритм, что в первом такте B
            if (info.part == 2 && info.bar == 0) {
                first_b_count = n;
                for (uint8_t i = 0; i < n; ++i) first_b[i] = events[i].steps;
            }
            if (info.part == 2 && info.bar == 1) {
                ++b_parts;
                bool same = n == first_b_count;
                for (uint8_t i = 0; same && i < n; ++i) same = events[i].steps == first_b[i];
                if (same) ++sequences;
            }
        }
    }
    std::printf("half cadence: %ld of %ld, B on dominant: %ld of %ld, B sequences: %ld of %ld\n",
                answered, questions, dominant_ok, dominants, sequences, b_parts);
    CHECK(finals > 1000);
    CHECK(answered * 100 >= questions * 97);
    CHECK(dominant_ok * 100 >= dominants * 97);
    CHECK(sequences * 100 >= b_parts * 70);
}

}  // namespace

int main() {
    test_transforms();
    test_cadences();
    return purrmidi_test::Finish("test_variation");
}
