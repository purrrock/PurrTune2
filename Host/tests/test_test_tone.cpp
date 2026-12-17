// Тест тестового тона (Audio/test_tone.c, шаг A3): ровно 440 Гц, без шва на границе буфера
// (иначе циклический DMA щёлкал бы каждые 25 мс), без постоянной составляющей, уровень -12 dBFS.
#include <cmath>
#include <cstdint>
#include <vector>

#include "check.h"
#include "test_tone.h"

namespace {

std::vector<int16_t> Make() {
    std::vector<int16_t> buf(2 * TEST_TONE_FRAMES, 12345);  // заведомо не ноль
    TestTone_Fill(buf.data());
    return buf;
}

// Оба канала одинаковы, старт с нуля (нет ступеньки), амплитуда как заказано.
void test_shape() {
    const auto b = Make();
    CHECK(b[0] == 0 && b[1] == 0);
    int peak = 0;
    for (unsigned n = 0; n < TEST_TONE_FRAMES; ++n) {
        CHECK(b[2 * n] == b[2 * n + 1]);
        peak = std::max(peak, std::abs((int)b[2 * n]));
    }
    CHECK(peak >= TEST_TONE_AMPLITUDE - 1 && peak <= TEST_TONE_AMPLITUDE);
}

// Ровно 11 периодов: 11 переходов через ноль снизу вверх, в буфере нет лишней постоянной составляющей.
void test_frequency_and_dc() {
    const auto b = Make();
    int rising = 0;
    long sum = 0;
    for (unsigned n = 0; n < TEST_TONE_FRAMES; ++n) {
        const int cur = b[2 * n];
        const int prev = b[2 * ((n + TEST_TONE_FRAMES - 1) % TEST_TONE_FRAMES)];  // по кругу
        if (prev < 0 && cur >= 0) ++rising;
        sum += cur;
    }
    CHECK(rising == (int)TEST_TONE_CYCLES);
    CHECK(std::labs(sum) < 16);
    // 11 периодов за 25 мс = 440 Гц
    CHECK((double)TEST_TONE_CYCLES * TEST_TONE_SAMPLE_RATE / TEST_TONE_FRAMES == 440.0);
}

// Шов: переход от последнего отсчёта к первому не больше обычного шага между соседними отсчётами.
void test_no_seam() {
    const auto b = Make();
    int max_step = 0;
    for (unsigned n = 1; n < TEST_TONE_FRAMES; ++n) {
        max_step = std::max(max_step, std::abs(b[2 * n] - b[2 * (n - 1)]));
    }
    const int seam = std::abs(b[0] - b[2 * (TEST_TONE_FRAMES - 1)]);
    CHECK(seam <= max_step);
}

// Точность формы: отклонение от идеальной синусоиды не больше 1 младшего разряда.
void test_accuracy() {
    const auto b = Make();
    double worst = 0;
    for (unsigned n = 0; n < TEST_TONE_FRAMES; ++n) {
        const double ideal = TEST_TONE_AMPLITUDE * std::sin(2.0 * M_PI * 440.0 * n / 48000.0);
        worst = std::max(worst, std::fabs(b[2 * n] - ideal));
    }
    CHECK(worst <= 1.0);
}

// Рендер для движка: блоки любого размера стыкуются без ступеньки и повторяют таблицу по кругу.
void test_render_blocks() {
    const auto ref = Make();
    for (uint32_t block : {128u, 100u, 37u, 1200u, 1u}) {
        TestTone_Init();
        std::vector<int16_t> out(2 * block);
        uint32_t frame = 0;
        bool ok = true;
        for (int i = 0; i < 3000 && ok; ++i) {
            TestTone_Render(out.data(), block);
            for (uint32_t n = 0; n < block; ++n, ++frame) {
                const uint32_t k = frame % TEST_TONE_FRAMES;
                ok = ok && out[2 * n] == ref[2 * k] && out[2 * n + 1] == ref[2 * k + 1];
            }
        }
        CHECK(ok);
    }
    // Init начинает с фазы 0
    TestTone_Init();
    std::vector<int16_t> a(2 * 50);
    TestTone_Render(a.data(), 50);
    TestTone_Init();
    std::vector<int16_t> b(2 * 50);
    TestTone_Render(b.data(), 50);
    CHECK(a == b && a[0] == 0);
}

}  // namespace

int main() {
    test_shape();
    test_frequency_and_dc();
    test_no_seam();
    test_accuracy();
    test_render_blocks();
    return purrmidi_test::Finish("test_test_tone");
}
