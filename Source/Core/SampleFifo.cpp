#include "SampleFifo.h"

namespace ms
{

SampleFifo::SampleFifo (int capacitySamples)
    : fifo (juce::jmax (1, capacitySamples)),
      buffer ((size_t) juce::jmax (1, capacitySamples))
{
}

void SampleFifo::pushInterleaved (const float* data, int numSamples, int numChannels)
{
    if (data == nullptr || numSamples <= 0 || numChannels <= 0)
        return;

    int start1 = 0, size1 = 0, start2 = 0, size2 = 0;
    fifo.prepareToWrite (numSamples, start1, size1, start2, size2);

    auto writeRange = [&] (int destStart, int count, int sourceOffset)
    {
        const auto invChannels = 1.0f / (float) numChannels;

        for (int i = 0; i < count; ++i)
        {
            float sum = 0.0f;
            const auto* frame = data + (size_t) (sourceOffset + i) * (size_t) numChannels;

            for (int ch = 0; ch < numChannels; ++ch)
                sum += frame[ch];

            buffer[(size_t) (destStart + i)] = sum * invChannels;
        }
    };

    writeRange (start1, size1, 0);
    writeRange (start2, size2, size1);
    fifo.finishedWrite (size1 + size2);
}

void SampleFifo::pushPlanar (const juce::AudioBuffer<float>& source, int startSample, int numSamples)
{
    const auto numChannels = source.getNumChannels();

    if (numChannels <= 0 || numSamples <= 0)
        return;

    int start1 = 0, size1 = 0, start2 = 0, size2 = 0;
    fifo.prepareToWrite (numSamples, start1, size1, start2, size2);

    auto writeRange = [&] (int destStart, int count, int sourceOffset)
    {
        const auto invChannels = 1.0f / (float) numChannels;

        for (int i = 0; i < count; ++i)
        {
            float sum = 0.0f;

            for (int ch = 0; ch < numChannels; ++ch)
                sum += source.getReadPointer (ch)[startSample + sourceOffset + i];

            buffer[(size_t) (destStart + i)] = sum * invChannels;
        }
    };

    writeRange (start1, size1, 0);
    writeRange (start2, size2, size1);
    fifo.finishedWrite (size1 + size2);
}

int SampleFifo::pop (float* dest, int maxSamples)
{
    if (dest == nullptr || maxSamples <= 0)
        return 0;

    int start1 = 0, size1 = 0, start2 = 0, size2 = 0;
    fifo.prepareToRead (maxSamples, start1, size1, start2, size2);

    if (size1 > 0)
        std::copy (buffer.begin() + start1, buffer.begin() + start1 + size1, dest);

    if (size2 > 0)
        std::copy (buffer.begin() + start2, buffer.begin() + start2 + size2, dest + size1);

    fifo.finishedRead (size1 + size2);
    return size1 + size2;
}

void SampleFifo::clear()
{
    fifo.reset();
}

} // namespace ms
