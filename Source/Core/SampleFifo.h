#pragma once

#include <JuceHeader.h>
#include <vector>

namespace ms
{

/** 单生产者 / 单消费者无锁采样 FIFO，将音频线程的数据交给 UI 线程分析。 */
class SampleFifo
{
public:
    explicit SampleFifo (int capacitySamples = 192000);

    void pushInterleaved (const float* data, int numSamples, int numChannels);
    void pushPlanar (const juce::AudioBuffer<float>& buffer, int startSample, int numSamples);
    int pop (float* dest, int maxSamples);
    void clear();

private:
    juce::AbstractFifo fifo;
    std::vector<float> buffer;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SampleFifo)
};

} // namespace ms
