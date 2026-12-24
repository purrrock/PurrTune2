#ifndef VIOLIN_ROOM_H
#define VIOLIN_ROOM_H

/**
 * @file    violin_room.h
 * @brief   Дешёвая реверберация только для скрипки (вместо общей synth::Reverb из PurrMidi).
 *
 * Общий реверб PurrMidi на F411 занимает треть бюджета блока и поэтому выключен, а без него смычковая струна
 * звучит сухо и грубо. Здесь та же схема в уменьшенном виде: FDN из 4 линий (вместо 8), считается на 24 кГц,
 * вход и выход моно. Время затухания как в PurrMidi (RT60 1,8 с). ОЗУ около 11 КБ.
 */

#include <cmath>
#include <cstdint>
#include <cstring>

class ViolinRoom {
public:
    void Init()
    {
        for (uint32_t i = 0; i < kLines; ++i) {
            gain_[i] = std::pow(10.0f, -3.0f * (float)kLen[i] / (kRate * kRt60Seconds));
        }
        Reset();
    }

    void Reset()
    {
        std::memset(line_, 0, sizeof(line_));
        std::memset(ap1_, 0, sizeof(ap1_));
        std::memset(ap2_, 0, sizeof(ap2_));
        std::memset(pos_, 0, sizeof(pos_));
        std::memset(lp_, 0, sizeof(lp_));
        ap1_pos_ = ap2_pos_ = 0U;
        hold_ = prev_ = cur_ = 0.0f;
        odd_ = false;
        kill_left_ = 0U;
    }

    /** All Sound Off: хвост уходит в ноль за 20 мс, затем состояние очищается. */
    void Kill() { kill_left_ = kKillSamples; }

    /** Один отсчёт 48 кГц: возвращает только отражения (без прямого сигнала) с усилением wet. */
    inline float Process(float x, float wet)
    {
        float y;
        if (!odd_) {
            hold_ = x;
            y = 0.5f * (prev_ + cur_);          /* интерполяция 24 -> 48 кГц */
        } else {
            y = cur_;
            prev_ = cur_;
            cur_ = Tick(0.5f * (hold_ + x));    /* прореживание 48 -> 24 кГц */
        }
        odd_ = !odd_;

        if (kill_left_ != 0U) {
            wet *= (float)kill_left_ * (1.0f / (float)kKillSamples);
            if (--kill_left_ == 0U) Reset();
        }
        return y * wet;
    }

private:
    static constexpr uint32_t kLines = 4U;
    static constexpr uint32_t kLen[kLines] = {523U, 619U, 739U, 877U};   /* 22...37 мс при 24 кГц */
    static constexpr uint32_t kTotal = 523U + 619U + 739U + 877U;
    static constexpr uint32_t kAp1Len = 73U;
    static constexpr uint32_t kAp2Len = 59U;
    static constexpr uint32_t kKillSamples = 960U;
    static constexpr float kRate = 24000.0f;
    static constexpr float kRt60Seconds = 1.8f;
    static constexpr float kDamping = 0.12f;     /* 0,35^2: те же потери верхов, что в PurrMidi на 48 кГц */
    static constexpr float kApGain = 0.6f;

    static inline float Allpass(float *buf, uint32_t len, uint32_t &pos, float in)
    {
        const float d = buf[pos];
        const float v = in - kApGain * d;
        buf[pos] = v;
        if (++pos >= len) pos = 0U;
        return d + kApGain * v;
    }

    inline float Tick(float in)
    {
        const float x = Allpass(ap2_, kAp2Len, ap2_pos_, Allpass(ap1_, kAp1Len, ap1_pos_, in));

        float o[kLines];
        float sum = 0.0f;
        uint32_t off = 0U;
        for (uint32_t i = 0; i < kLines; ++i) {
            lp_[i] += (1.0f - kDamping) * (line_[off + pos_[i]] - lp_[i]);
            o[i] = lp_[i] * gain_[i];
            sum += o[i];
            off += kLen[i];
        }

        const float k = sum * 0.5f;              /* Хаусхолдер 4x4: y = o - (2/N) * sum(o) */
        const float half = 0.5f * x;
        off = 0U;
        for (uint32_t i = 0; i < kLines; ++i) {
            line_[off + pos_[i]] = (o[i] - k) + ((i == 1U) ? -half : half);
            if (++pos_[i] >= kLen[i]) pos_[i] = 0U;
            off += kLen[i];
        }
        return o[0] - o[1] + o[2] - o[3];
    }

    float    line_[kTotal];
    float    ap1_[kAp1Len];
    float    ap2_[kAp2Len];
    float    lp_[kLines];
    float    gain_[kLines];
    uint32_t pos_[kLines];
    uint32_t ap1_pos_, ap2_pos_;
    float    hold_, prev_, cur_;
    bool     odd_;
    uint32_t kill_left_;
};

#endif /* VIOLIN_ROOM_H */
