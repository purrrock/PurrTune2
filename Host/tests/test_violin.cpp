// Скрипка и замерочная мелодия: строй после легато, нет щелчков и клиппинга, тишина не трогает буфер.
// test_violin out.wav - дополнительно записать один круг мелодии в WAV.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <vector>
#include "check.h"
#include "synth_adapter.h"
#include "test_violin.h"
#include "violin_synth.h"

static std::vector<int16_t> Render(uint32_t blocks)
{
    std::vector<int16_t> out(blocks * 256U, 0);
    for (uint32_t i = 0; i < blocks; ++i) ViolinSynth_Mix(&out[i * 256U], 128U, 1.0f);
    return out;
}

// Период по минимуму средней разности около ожидаемого, ошибка в центах
static double CentsError(const std::vector<int16_t> &pcm, int note)
{
    const double expected = 48000.0 / (440.0 * std::pow(2.0, (note - 69) / 12.0));
    const size_t n = 4096, start = pcm.size() / 2 - n - 2048;
    const int lo = (int)(expected * 0.94), hi = (int)(expected * 1.06) + 2;
    std::vector<double> d;
    for (int lag = lo; lag <= hi; ++lag) {
        double s = 0;
        for (size_t i = 0; i < n; ++i) s += std::pow((double)pcm[2 * (start + i)] - pcm[2 * (start + i + lag)], 2);
        d.push_back(s);
    }
    size_t m = 1;
    for (size_t i = 1; i + 1 < d.size(); ++i) if (d[i] < d[m]) m = i;
    const double shift = 0.5 * (d[m - 1] - d[m + 1]) / (d[m - 1] - 2 * d[m] + d[m + 1]);
    return 1200.0 * std::log2(expected / (lo + (double)m + shift));
}

int main(int argc, char **argv)
{
    // Молчащая скрипка не меняет буфер
    ViolinSynth_Init();
    std::vector<int16_t> buf(256, 1234);
    ViolinSynth_Mix(buf.data(), 128U, 1.0f);
    for (int16_t s : buf) CHECK(s == 1234);

    // Легато по всей мелодии: каждая нота берётся поверх предыдущей и должна прийти в свой строй
    const int notes[] = { 57, 64, 69, 76, 81, 77, 68, 60, 55, 72, 84 };
    ViolinSynth_Init();
    int prev = -1;
    for (int note : notes) {
        ViolinSynth_NoteOn((uint8_t)note, 80);
        if (prev >= 0) ViolinSynth_NoteOff((uint8_t)prev);
        prev = note;
        const std::vector<int16_t> pcm = Render(225);            // 0,6 с
        const double cents = CentsError(pcm, note);
        std::printf("note %d: %+.1f cents\n", note, cents);
        CHECK(std::fabs(cents) < 25.0);                          // вибрато до ±10 центов плюс погрешность модели
        CHECK(ViolinSynth_IsNoteActive((uint8_t)note));
    }
    ViolinSynth_NoteOff((uint8_t)prev);
    Render(1500);
    CHECK(!ViolinSynth_IsNoteActive((uint8_t)prev));

    // Связная игра: после Note Off смычок ещё держится, потом снимается, хвост реверберации дозвучивает и смолкает
    ViolinSynth_Init();
    ViolinSynth_NoteOn(69, 90);
    Render(100);
    ViolinSynth_NoteOff(69);
    Render(20);                                                  // 53 мс: смычок на струне
    ViolinSynth_NoteOn(72, 90);
    CHECK(std::fabs(CentsError(Render(225), 72)) < 25.0);
    ViolinSynth_NoteOff(72);
    Render(1500);
    CHECK(!ViolinSynth_IsNoteActive(72));
    Render(800);                                                 // хвост 1,8 с закончился
    std::vector<int16_t> quiet(256, 1234);
    ViolinSynth_Mix(quiet.data(), 128U, 1.0f);
    for (int16_t s : quiet) CHECK(s == 1234);

    // Note Off во время гашения звенящей струны не теряется (нота не залипает)
    ViolinSynth_Init();
    ViolinSynth_NoteOn(64, 90);
    Render(100);
    ViolinSynth_NoteOff(64);
    Render(100);                                                 // смычок снят, струна ещё звенит
    ViolinSynth_NoteOn(67, 90);
    ViolinSynth_NoteOff(67);
    Render(1500);
    CHECK(!ViolinSynth_IsNoteActive(67));

    // Замерочная мелодия целиком
    const TestViolin_Sink sink = { Synth_NoteOn, Synth_NoteOff, Synth_ViolinNoteOn, Synth_ViolinNoteOff,
                                   Synth_AllNotesOff };
    Synth_Init();
    TestViolin_Init(&sink);
    std::vector<int16_t> all;
    int peak[7] = { 0 };
    while (TestViolin_GetLoops() == 0U) {
        int16_t block[256];
        TestViolin_Update(128U);
        const uint32_t sec = TestViolin_GetSection();
        Synth_Render(block, 128U);
        for (int16_t s : block) if (std::abs((int)s) > peak[sec]) peak[sec] = std::abs((int)s);
        all.insert(all.end(), block, block + 256);
    }
    for (int i = 1; i <= 6; ++i) {
        std::printf("section %d: peak %d\n", i, peak[i]);
        CHECK(peak[i] > 1000 && peak[i] < 30000);
    }
    CHECK(Synth_GetDroppedEvents() == 0U);

    if (argc > 1) {
        const uint32_t sz = (uint32_t)(all.size() * 2U);
        const uint32_t h[11] = { 0x46464952, 36 + sz, 0x45564157, 0x20746d66, 16, 0x00020001, 48000, 192000,
                                 0x00100004, 0x61746164, sz };
        FILE *f = std::fopen(argv[1], "wb");
        std::fwrite(h, 4, 11, f);
        std::fwrite(all.data(), 2, all.size(), f);
        std::fclose(f);
    }
    return 0;
}
