#pragma once

#include <JuceHeader.h>
#include <vector>

namespace ms
{

/** 一帧可视化所需的音频分析数据。 */
struct AnalysisFrame
{
    std::vector<float> spectrum;   // 归一化频谱，0..1
    std::vector<float> waveform;   // 最近一段波形，-1..1
    float level = 0.0f;            // 整体电平，0..1
    float bass = 0.0f;
    float mid = 0.0f;
    float treble = 0.0f;
    double timeSeconds = 0.0;
    float deltaSeconds = 1.0f / 60.0f;

    bool isEmpty() const { return spectrum.empty(); }
};

} // namespace ms
