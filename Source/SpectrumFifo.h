#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <vector>

// Cola sin bloqueos (un productor: hilo de audio / un consumidor: interfaz)
// que transporta una mezcla mono de la señal hacia el analizador de espectro.
class SpectrumFifo
{
public:
    SpectrumFifo() : data ((size_t) capacity, 0.0f) {}

    void push (const juce::AudioBuffer<float>& buffer, int numChannels, int numSamples) noexcept
    {
        if (numChannels <= 0 || ! enabled.load (std::memory_order_relaxed))
            return;

        int s1, n1, s2, n2;
        fifo.prepareToWrite (numSamples, s1, n1, s2, n2);
        const float scale = 1.0f / (float) numChannels;

        auto write = [&] (int destStart, int count, int srcOffset)
        {
            for (int i = 0; i < count; ++i)
            {
                float sum = 0.0f;
                for (int ch = 0; ch < numChannels; ++ch)
                    sum += buffer.getSample (ch, srcOffset + i);
                data[(size_t) (destStart + i)] = sum * scale;
            }
        };

        write (s1, n1, 0);
        write (s2, n2, n1);
        fifo.finishedWrite (n1 + n2);
    }

    int pull (float* dest, int maxSamples) noexcept
    {
        int s1, n1, s2, n2;
        fifo.prepareToRead (maxSamples, s1, n1, s2, n2);
        std::copy (data.begin() + s1, data.begin() + s1 + n1, dest);
        std::copy (data.begin() + s2, data.begin() + s2 + n2, dest + n1);
        fifo.finishedRead (n1 + n2);
        return n1 + n2;
    }

    std::atomic<bool> enabled { true };

private:
    static constexpr int capacity = 1 << 15;
    juce::AbstractFifo fifo { capacity };
    std::vector<float> data;
};
