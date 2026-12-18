// Записывает тестовую мелодию (Music/test_melody.c) на E-Piano в WAV: 48 кГц, 16 бит, стерео.
// Тот же код и тот же порядок вызовов, что в прошивке: события перед каждым блоком в 128 кадров, затем рендер.
//   purrtune_melody_wav out.wav [кругов]
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>

#include "synth_adapter.h"
#include "test_melody.h"

namespace {

void WriteLe(FILE *f, uint32_t value, int bytes) {
    for (int i = 0; i < bytes; ++i) fputc((int)((value >> (8 * i)) & 0xFF), f);
}

}  // namespace

int main(int argc, char **argv) {
    if (argc < 2) {
        std::fprintf(stderr, "usage: %s out.wav [loops]\n", argv[0]);
        return 2;
    }
    const int loops = (argc > 2) ? std::atoi(argv[2]) : 1;
    if (loops < 1 || loops > 100) {
        std::fprintf(stderr, "loops must be 1..100\n");
        return 2;
    }

    const TestMelody_Sink sink{Synth_NoteOn, Synth_NoteOff, Synth_AllNotesOff};
    Synth_Init();
    TestMelody_Init(&sink);

    const uint32_t block = 128;
    const uint32_t frames = (uint32_t)TEST_MELODY_LOOP_MS * 48u * (uint32_t)loops;
    std::vector<int16_t> audio((size_t)2 * frames);
    for (uint32_t f = 0; f + block <= frames; f += block) {
        TestMelody_Update(block);
        Synth_Render(&audio[(size_t)2 * f], block);
    }

    FILE *f = std::fopen(argv[1], "wb");
    if (f == nullptr) {
        std::perror(argv[1]);
        return 1;
    }
    const uint32_t data_bytes = frames * 4;
    std::fwrite("RIFF", 1, 4, f);
    WriteLe(f, 36 + data_bytes, 4);
    std::fwrite("WAVEfmt ", 1, 8, f);
    WriteLe(f, 16, 4);        // размер блока fmt
    WriteLe(f, 1, 2);         // PCM
    WriteLe(f, 2, 2);         // каналов
    WriteLe(f, 48000, 4);     // частота
    WriteLe(f, 48000 * 4, 4); // байт в секунду
    WriteLe(f, 4, 2);         // байт на кадр
    WriteLe(f, 16, 2);        // бит
    std::fwrite("data", 1, 4, f);
    WriteLe(f, data_bytes, 4);
    for (int16_t v : audio) WriteLe(f, (uint16_t)v, 2);
    std::fclose(f);

    std::printf("%s: %d loop(s), %.1f s\n", argv[1], loops, frames / 48000.0);
    return 0;
}
