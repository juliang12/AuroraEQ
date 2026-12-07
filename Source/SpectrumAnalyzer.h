#pragma once

#include <juce_dsp/juce_dsp.h>
#include "SpectrumFifo.h"

// Analizador FFT (lado interfaz). Toma muestras de la cola, calcula el espectro
// con ventana Hann y lo suaviza con ataque rápido / caída lenta.
class SpectrumAnalyzer
{
public:
    static constexpr int fftOrder = 12;
    static constexpr int fftSize = 1 << fftOrder;   // 4096
    static constexpr int numBins = fftSize / 2 + 1;

    SpectrumAnalyzer()
        : fft (fftOrder),
          window ((size_t) fftSize, juce::dsp::WindowingFunction<float>::hann, false),
          history ((size_t) fftSize, 0.0f),
          fftData ((size_t) fftSize * 2, 0.0f),
          levels ((size_t) numBins, -120.0f)
    {
    }

    void update (SpectrumFifo& fifo)
    {
        float tmp[2048];
        int total = 0;
        for (;;)
        {
            const int n = fifo.pull (tmp, (int) std::size (tmp));
            if (n == 0)
                break;
            append (tmp, n);
            total += n;
        }

        if (total == 0)
        {
            // Sin audio (transporte detenido): hacemos que el espectro se apague.
            if (++idleFrames < 4)
                return;
            std::fill (std::begin (tmp), std::begin (tmp) + 1024, 0.0f);
            append (tmp, 1024);
        }
        else
        {
            idleFrames = 0;
        }

        compute();
    }

    // Nivel (dB) para un rango de frecuencias: interpola si el rango es menor a
    // un bin, o toma el máximo si abarca varios bins.
    float getLevel (double f1, double f2, double sampleRate) const
    {
        const double binLo = f1 * fftSize / sampleRate;
        const double binHi = f2 * fftSize / sampleRate;

        if (binHi - binLo < 1.0)
        {
            const double pos = juce::jlimit (0.0, (double) numBins - 2.0, (binLo + binHi) * 0.5);
            const int i = (int) pos;
            const float frac = (float) (pos - i);
            return levels[(size_t) i] + (levels[(size_t) i + 1] - levels[(size_t) i]) * frac;
        }

        const int a = juce::jlimit (0, numBins - 1, (int) std::floor (binLo));
        const int b = juce::jlimit (0, numBins - 1, (int) std::ceil (binHi));
        float m = -200.0f;
        for (int i = a; i <= b; ++i)
            m = juce::jmax (m, levels[(size_t) i]);
        return m;
    }

private:
    void append (const float* src, int n)
    {
        if (n >= fftSize)
        {
            std::copy (src + n - fftSize, src + n, history.begin());
            return;
        }
        std::move (history.begin() + n, history.end(), history.begin());
        std::copy (src, src + n, history.end() - n);
    }

    void compute()
    {
        std::fill (fftData.begin(), fftData.end(), 0.0f);
        std::copy (history.begin(), history.end(), fftData.begin());
        window.multiplyWithWindowingTable (fftData.data(), (size_t) fftSize);
        fft.performFrequencyOnlyForwardTransform (fftData.data());

        const float norm = 4.0f / (float) fftSize;   // seno de amplitud 1 => 0 dB
        for (int i = 0; i < numBins; ++i)
        {
            const float db = juce::Decibels::gainToDecibels (fftData[(size_t) i] * norm, -120.0f);
            auto& l = levels[(size_t) i];
            l = db > l ? l + (db - l) * 0.6f : l + (db - l) * 0.12f;
        }
    }

    juce::dsp::FFT fft;
    juce::dsp::WindowingFunction<float> window;
    std::vector<float> history, fftData, levels;
    int idleFrames = 0;
};
