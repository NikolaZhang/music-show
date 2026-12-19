#pragma once

#include <JuceHeader.h>
#include <vector>
#include <cmath>

namespace ms
{

/**
 * 简单 BPM 估算：基于 bass 能量历史做自相关。
 * 每帧喂入 bass 值，经过一段时间（默认 5s）给出 BPM。
 */
class BpmEstimator
{
public:
    BpmEstimator()
    {
        history.reserve (sampleRate * historySeconds);
    }

    void reset()
    {
        history.clear();
        estimatedBpm = 0.0f;
        lastEstimateTime = 0.0;
    }

    /** 每帧喂入 bass 能量（0~1）与当前时间。 */
    void feed (float bass, double timeSeconds)
    {
        history.push_back (bass);

        while (history.size() > (size_t) (sampleRate * historySeconds))
            history.erase (history.begin());

        // 每 1 秒重新估算一次
        if (timeSeconds - lastEstimateTime >= 1.0 && history.size() >= sampleRate)
        {
            lastEstimateTime = timeSeconds;
            estimateBpm();
        }
    }

    float getEstimatedBpm() const noexcept { return estimatedBpm; }

private:
    void estimateBpm()
    {
        if (history.size() < 100)
            return;

        // 去均值
        std::vector<float> signal;
        signal.reserve (history.size());

        float mean = 0.0f;

        for (auto v : history)
            mean += v;

        mean /= (float) history.size();

        for (auto v : history)
            signal.push_back (v - mean);

        // 自相关：对延迟在 0.3s ~ 1.5s 范围（BPM 40~200）找峰值
        const auto minLag = (size_t) (0.3 * sampleRate);
        const auto maxLag = (size_t) (1.5 * sampleRate);

        if (maxLag >= signal.size())
            return;

        float bestCorrelation = -1.0f;
        size_t bestLag = 0;

        for (size_t lag = minLag; lag <= maxLag; ++lag)
        {
            float sum = 0.0f;

            for (size_t i = 0; i + lag < signal.size(); ++i)
                sum += signal[i] * signal[i + lag];

            sum /= (float) (signal.size() - lag);

            if (sum > bestCorrelation)
            {
                bestCorrelation = sum;
                bestLag = lag;
            }
        }

        if (bestLag == 0)
            return;

        const auto period = (double) bestLag / sampleRate;
        auto bpm = (float) (60.0 / period);

        // 归一化到常见范围
        while (bpm < 70.0f)
            bpm *= 2.0f;

        while (bpm > 180.0f)
            bpm /= 2.0f;

        estimatedBpm = bpm;
    }

    static constexpr int sampleRate = 60;      // 每秒 60 帧
    static constexpr double historySeconds = 5.0;

    std::vector<float> history;
    float estimatedBpm = 0.0f;
    double lastEstimateTime = 0.0;
};

} // namespace ms
