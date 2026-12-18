// Тесты аудиодвижка (Audio/audio.c, шаг A4) с поддельными часами: учёт времени рендера, пороги 80% и 100%,
// защита главного цикла (тишина после перегрузки), замена опоздавшей половины тишиной, согласованная
// статистика. DMA имитируется вызовами Audio_OnHalfDone, PendSV - вызовами Audio_ProcessPending.
#include <cstdint>
#include <cstring>
#include <vector>

#include "audio.h"
#include "check.h"

namespace {

constexpr uint32_t kCyclesPerFrame = 2083;                       // 100 МГц / 48 кГц
constexpr uint32_t kBudget = kCyclesPerFrame * AUDIO_HALF_FRAMES;  // 266 624 такта на блок
constexpr unsigned kHalfValues = 2 * AUDIO_HALF_FRAMES;

uint32_t g_clock;               // поддельный счётчик тактов
uint32_t g_cost;                // сколько тактов "занимает" следующий рендер
int g_render_calls;
int16_t g_marker;               // чем рендер заполняет половину
int g_class = -1;               // класс нагрузки, который рендер сообщает движку (-1: не сообщает)
int16_t *g_last_dst;
uint32_t g_last_frames;

uint32_t Clock() { return g_clock; }

void Render(int16_t *stereo, uint32_t frames) {
    ++g_render_calls;
    g_last_dst = stereo;
    g_last_frames = frames;
    for (uint32_t i = 0; i < 2 * frames; ++i) stereo[i] = g_marker;
    g_clock += g_cost;
    if (g_class >= 0) Audio_SetLoadClass((uint32_t)g_class);
}

void Setup(Audio_RenderFn render = Render) {
    g_clock = 1000;
    g_cost = 1000;
    g_render_calls = 0;
    g_marker = 7;
    g_class = -1;
    const Audio_Config cfg{Clock, kCyclesPerFrame, render};
    Audio_Init(&cfg);
}

// Одна смена половины: DMA доиграл половину half, PendSV её заполнил.
void Tick(unsigned half) {
    Audio_OnHalfDone(half);
    Audio_ProcessPending();
}

bool HalfIs(unsigned half, int16_t value) {
    const int16_t *p = Audio_GetBuffer() + half * kHalfValues;
    for (unsigned i = 0; i < kHalfValues; ++i) if (p[i] != value) return false;
    return true;
}

Audio_Stats Stats() {
    Audio_Stats s;
    Audio_GetStats(&s);
    return s;
}

void test_init_is_silent() {
    Setup();
    const int16_t *b = Audio_GetBuffer();
    for (unsigned i = 0; i < AUDIO_BUFFER_VALUES; ++i) CHECK(b[i] == 0);
    const Audio_Stats s = Stats();
    CHECK(s.blocks == 0 && s.rendered == 0 && s.silent == 0 && s.late == 0 && s.max_cycles == 0);
    CHECK(s.budget_cycles == kBudget);
    CHECK(AUDIO_BUFFER_VALUES == 512 && AUDIO_HALF_FRAMES == 128);
}

// Рендер получает свою половину буфера и ровно один блок кадров; половины чередуются.
void test_render_target() {
    Setup();
    int16_t *base = Audio_GetBuffer();
    Tick(0);
    CHECK(g_last_dst == base && g_last_frames == AUDIO_HALF_FRAMES);
    CHECK(HalfIs(0, 7) && HalfIs(1, 0));
    g_marker = 9;
    Tick(1);
    CHECK(g_last_dst == base + kHalfValues && g_last_frames == AUDIO_HALF_FRAMES);
    CHECK(HalfIs(0, 7) && HalfIs(1, 9));
}

// Обычный ход: 1000 блоков по очереди, ни опозданий, ни тишины; максимум, среднее и последнее верны.
void test_normal_run() {
    Setup();
    uint64_t sum = 0;
    uint32_t max = 0;
    for (int i = 0; i < 1000; ++i) {
        g_cost = 50000 + (uint32_t)(i % 7) * 1000;   // около 19-25% бюджета
        sum += g_cost;
        if (g_cost > max) max = g_cost;
        Tick(i % 2);
    }
    const Audio_Stats s = Stats();
    CHECK(s.blocks == 1000 && s.rendered == 1000 && s.silent == 0);
    CHECK(s.late == 0 && s.stale == 0 && s.shed == 0);
    CHECK(s.max_cycles == max);
    CHECK(s.avg_cycles == (uint32_t)(sum / 1000));
    CHECK(s.last_cycles == 50000 + (999 % 7) * 1000u);
    CHECK(s.over80 == 0 && s.over100 == 0);
    CHECK(g_render_calls == 1000);
}

// Пороги: ровно 80% и ровно 100% бюджета ещё не превышение; на такт больше - превышение.
void test_thresholds() {
    Setup();
    const uint32_t p80 = kBudget - kBudget / 5;
    g_cost = p80;
    Tick(0);
    CHECK(Stats().over80 == 0);
    g_cost = p80 + 1;
    Tick(1);
    CHECK(Stats().over80 == 1 && Stats().over100 == 0);
    g_cost = kBudget;
    Tick(0);
    CHECK(Stats().over80 == 2 && Stats().over100 == 0 && Stats().shed == 0);
    g_cost = kBudget + 1;
    Tick(1);
    CHECK(Stats().over80 == 3 && Stats().over100 == 1);
    CHECK(Stats().max_cycles == kBudget + 1);
}

// Защита главного цикла: рендер в 2,5 бюджета -> следующие 2 блока тишина без вызова рендера, потом звук снова.
void test_overload_sheds_blocks() {
    Setup();
    g_cost = kBudget * 5 / 2;
    Tick(0);                                  // перегрузка
    CHECK(Stats().over100 == 1 && Stats().rendered == 1 && g_render_calls == 1);
    g_cost = 1000;
    g_marker = 5;
    Tick(1);                                  // тишина 1
    CHECK(g_render_calls == 1 && HalfIs(1, 0));
    Tick(0);                                  // тишина 2
    CHECK(g_render_calls == 1 && HalfIs(0, 0));
    CHECK(Stats().shed == 2 && Stats().silent == 2);
    Tick(1);                                  // восстановились
    CHECK(g_render_calls == 2 && HalfIs(1, 5));
    const Audio_Stats s = Stats();
    CHECK(s.blocks == 4 && s.rendered == 2 && s.silent == 2 && s.shed == 2 && s.stale == 0);
    // среднее считается по отрендеренным блокам: тихие блоки его не разбавляют
    CHECK(s.avg_cycles == (kBudget * 5 / 2 + 1000) / 2);
    // перегрузка в 100..199% даёт ровно 1 тихий блок
    g_cost = kBudget + 10;
    Tick(0);
    g_cost = 1000;
    Tick(1);
    CHECK(Stats().shed == 3);
    Tick(0);
    CHECK(Stats().shed == 3 && Stats().rendered == 4);
}

// Опоздание: обе половины ждут (DMA дважды прерывал, пока PendSV не успел). Старая половина уже играется:
// она заливается тишиной, новая рендерится; опоздание сосчитано.
void test_stale_half_is_silenced() {
    Setup();
    g_marker = 3;
    Tick(0);
    Tick(1);
    CHECK(HalfIs(0, 3) && HalfIs(1, 3));
    g_marker = 8;
    Audio_OnHalfDone(0);                      // половина 0 освободилась...
    Audio_OnHalfDone(1);                      // ...а PendSV всё ещё не отработал, освободилась и 1
    Audio_ProcessPending();
    // последней запрошена половина 1, значит старая - половина 0
    CHECK(HalfIs(0, 0));
    CHECK(HalfIs(1, 8));
    const Audio_Stats s = Stats();
    CHECK(s.late == 1 && s.stale == 1 && s.silent == 1);
    CHECK(s.blocks == 4 && s.rendered == 3);
    CHECK(g_render_calls == 3);
}

// Без рендера или без часов: тишина, ничего не падает.
void test_no_render() {
    Setup(nullptr);
    std::memset(Audio_GetBuffer(), 0x55, AUDIO_BUFFER_VALUES * sizeof(int16_t));
    Tick(0);
    CHECK(HalfIs(0, 0));
    CHECK(Stats().silent == 1 && Stats().rendered == 0 && Stats().blocks == 1);
    Audio_SetRender(Render);
    Tick(1);
    CHECK(HalfIs(1, 7) && g_render_calls == 1);
    Audio_SetRender(nullptr);
    Tick(0);
    CHECK(HalfIs(0, 0));
}

// Статистика согласована при любом порядке событий: blocks = rendered + silent, silent = stale + shed.
void test_stats_consistency() {
    Setup();
    uint32_t rng = 99;
    auto next = [&rng]() { rng = rng * 1664525u + 1013904223u; return rng >> 8; };
    unsigned half = 0;
    for (int i = 0; i < 20000; ++i) {
        const unsigned r = next() % 100;
        g_cost = (r < 90) ? 30000 + next() % 100000 : kBudget + next() % (3 * kBudget);
        if (r % 13 == 0) {                    // опоздание: две половины подряд
            Audio_OnHalfDone(half);
            half ^= 1;
        }
        Audio_OnHalfDone(half);
        half ^= 1;
        Audio_ProcessPending();
        const Audio_Stats s = Stats();
        if (s.blocks != s.rendered + s.silent || s.silent != s.stale + s.shed) { CHECK(false); return; }
    }
    const Audio_Stats s = Stats();
    CHECK(s.over100 > 0 && s.shed >= s.over100 && s.stale > 0 && s.late >= s.stale);
    CHECK(s.max_cycles <= 4 * kBudget);
    CHECK(s.over80 >= s.over100);
}

// Классы нагрузки: время рендера считается отдельно для 0, 1, ... 8 голосов; тихие блоки не в счёте.
void test_load_classes() {
    Setup();
    // без сообщения о классе всё идёт в класс 0
    g_cost = 10000;
    Tick(0);
    CHECK(Stats().class_blocks[0] == 1 && Stats().class_max_cycles[0] == 10000);
    // голоса 2: 20000 и 40000 тактов; голоса 4: 100000; класс больше 8 считается как 8
    g_class = 2;
    g_cost = 20000;
    Tick(1);
    g_cost = 40000;
    Tick(0);
    g_class = 4;
    g_cost = 100000;
    Tick(1);
    g_class = 50;
    g_cost = 120000;
    Tick(0);
    Audio_Stats s = Stats();
    CHECK(s.class_blocks[0] == 1 && s.class_blocks[2] == 2 && s.class_blocks[4] == 1);
    CHECK(s.class_blocks[8] == 1 && s.class_blocks[1] == 0);
    CHECK(s.class_max_cycles[2] == 40000 && s.class_avg_cycles[2] == 30000);
    CHECK(s.class_max_cycles[4] == 100000 && s.class_avg_cycles[4] == 100000);
    CHECK(s.class_max_cycles[8] == 120000 && s.class_avg_cycles[8] == 120000);
    CHECK(s.class_avg_cycles[1] == 0 && s.class_max_cycles[1] == 0);
    // сумма по классам = число рендеров; тишина (опоздание, перегрузка) в классы не попадает
    g_class = 3;
    g_cost = kBudget * 2;                       // перегрузка: этот блок считается, два следующих - тишина
    Tick(1);
    g_cost = 1000;
    Tick(0);
    Tick(1);
    Audio_OnHalfDone(0);
    Audio_OnHalfDone(1);                        // опоздание: одна половина тишина
    Audio_ProcessPending();
    s = Stats();
    uint32_t total = 0;
    for (uint32_t c = 0; c < AUDIO_LOAD_CLASSES; ++c) total += s.class_blocks[c];
    CHECK(total == s.rendered);
    CHECK(s.silent == 3 && s.class_blocks[3] == 2);   // блок с перегрузкой и последний блок после опоздания
    CHECK(s.class_max_cycles[3] == kBudget * 2);
}

}  // namespace

int main() {
    test_init_is_silent();
    test_render_target();
    test_normal_run();
    test_thresholds();
    test_overload_sheds_blocks();
    test_stale_half_is_silenced();
    test_no_render();
    test_stats_consistency();
    test_load_classes();
    return purrmidi_test::Finish("test_audio");
}
