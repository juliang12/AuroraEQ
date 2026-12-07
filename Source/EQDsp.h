#pragma once

// Núcleo DSP del ecualizador: diseño de filtros (RBJ cookbook + Butterworth en
// cascada para los cortes) y procesamiento con biquads en forma directa II
// transpuesta. No depende de JUCE, así se puede usar igual en el hilo de audio
// y en la interfaz (para dibujar la curva).

#include <array>
#include <cmath>
#include <complex>
#include <algorithm>

namespace eq
{
inline constexpr int numBands = 8;
inline constexpr int maxSections = 4;            // 4 biquads = 48 dB/oct
inline constexpr double pi = 3.14159265358979323846;

enum class FilterType
{
    Bell = 0,
    LowShelf,
    HighShelf,
    LowCut,
    HighCut,
    Notch,
    BandPass
};
inline constexpr int numTypes = 7;

// Pendientes disponibles para los filtros de corte (dB/oct) y su orden.
inline constexpr int numSlopes = 6;
inline constexpr int slopeDbPerOct[numSlopes] = { 6, 12, 18, 24, 36, 48 };
inline constexpr int slopeOrder[numSlopes]    = { 1, 2, 3, 4, 6, 8 };

inline bool typeUsesGain (FilterType t)
{
    return t == FilterType::Bell || t == FilterType::LowShelf || t == FilterType::HighShelf;
}

inline bool typeUsesSlope (FilterType t)
{
    return t == FilterType::LowCut || t == FilterType::HighCut;
}

struct BandParams
{
    bool enabled = false;
    FilterType type = FilterType::Bell;
    double freq = 1000.0;
    double gainDb = 0.0;
    double q = 1.0;
    int slopeIndex = 1;
};

struct Coeffs
{
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;

    // Respuesta compleja en la frecuencia angular normalizada w (rad/muestra).
    std::complex<double> response (double w) const
    {
        const auto z1 = std::polar (1.0, -w);
        const auto z2 = z1 * z1;
        return (b0 + b1 * z1 + b2 * z2) / (1.0 + a1 * z1 + a2 * z2);
    }
};

struct Design
{
    std::array<Coeffs, maxSections> sections {};
    int numSections = 0;

    double magnitudeDb (double freq, double sampleRate) const
    {
        const double w = 2.0 * pi * freq / sampleRate;
        double mag = 1.0;
        for (int i = 0; i < numSections; ++i)
            mag *= std::abs (sections[(size_t) i].response (w));
        return 20.0 * std::log10 (std::max (mag, 1.0e-9));
    }
};

namespace detail
{
    inline Coeffs norm (double b0, double b1, double b2, double a0, double a1, double a2)
    {
        return { b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0 };
    }

    inline Coeffs lowPass2 (double w0, double q)
    {
        const double c = std::cos (w0), a = std::sin (w0) / (2.0 * q);
        return norm ((1 - c) * 0.5, 1 - c, (1 - c) * 0.5, 1 + a, -2 * c, 1 - a);
    }

    inline Coeffs highPass2 (double w0, double q)
    {
        const double c = std::cos (w0), a = std::sin (w0) / (2.0 * q);
        return norm ((1 + c) * 0.5, -(1 + c), (1 + c) * 0.5, 1 + a, -2 * c, 1 - a);
    }

    inline Coeffs lowPass1 (double w0)
    {
        const double k = std::tan (w0 * 0.5);
        return { k / (k + 1), k / (k + 1), 0.0, (k - 1) / (k + 1), 0.0 };
    }

    inline Coeffs highPass1 (double w0)
    {
        const double k = std::tan (w0 * 0.5);
        return { 1 / (k + 1), -1 / (k + 1), 0.0, (k - 1) / (k + 1), 0.0 };
    }
}

// Diseña los coeficientes de una banda completa.
inline Design designBand (const BandParams& p, double sampleRate)
{
    using namespace detail;
    Design d;

    const double f  = std::clamp (p.freq, 10.0, sampleRate * 0.49);
    const double w0 = 2.0 * pi * f / sampleRate;
    const double q  = std::max (p.q, 0.025);
    const double c  = std::cos (w0);
    const double s  = std::sin (w0);
    const double alpha = s / (2.0 * q);
    const double A  = std::pow (10.0, p.gainDb / 40.0);
    const double sqA = std::sqrt (A);

    switch (p.type)
    {
        case FilterType::Bell:
            d.sections[0] = norm (1 + alpha * A, -2 * c, 1 - alpha * A,
                                  1 + alpha / A, -2 * c, 1 - alpha / A);
            d.numSections = 1;
            break;

        case FilterType::LowShelf:
            d.sections[0] = norm (A * ((A + 1) - (A - 1) * c + 2 * sqA * alpha),
                                  2 * A * ((A - 1) - (A + 1) * c),
                                  A * ((A + 1) - (A - 1) * c - 2 * sqA * alpha),
                                  (A + 1) + (A - 1) * c + 2 * sqA * alpha,
                                  -2 * ((A - 1) + (A + 1) * c),
                                  (A + 1) + (A - 1) * c - 2 * sqA * alpha);
            d.numSections = 1;
            break;

        case FilterType::HighShelf:
            d.sections[0] = norm (A * ((A + 1) + (A - 1) * c + 2 * sqA * alpha),
                                  -2 * A * ((A - 1) + (A + 1) * c),
                                  A * ((A + 1) + (A - 1) * c - 2 * sqA * alpha),
                                  (A + 1) - (A - 1) * c + 2 * sqA * alpha,
                                  2 * ((A - 1) - (A + 1) * c),
                                  (A + 1) - (A - 1) * c - 2 * sqA * alpha);
            d.numSections = 1;
            break;

        case FilterType::Notch:
            d.sections[0] = norm (1, -2 * c, 1, 1 + alpha, -2 * c, 1 - alpha);
            d.numSections = 1;
            break;

        case FilterType::BandPass:
            d.sections[0] = norm (alpha, 0, -alpha, 1 + alpha, -2 * c, 1 - alpha);
            d.numSections = 1;
            break;

        case FilterType::LowCut:
        case FilterType::HighCut:
        {
            // Butterworth de orden N en cascada. El Q del usuario escala la
            // sección más resonante (Q = 0.707 => Butterworth "plano").
            const bool isHigh = p.type == FilterType::LowCut; // low cut = pasa altos
            const int order = slopeOrder[std::clamp (p.slopeIndex, 0, numSlopes - 1)];
            const int numBiquads = order / 2;
            const double resonance = q / 0.70710678118;

            int n = 0;
            for (int k = 0; k < numBiquads; ++k)
            {
                const double theta = pi * (2 * k + 1) / (2.0 * order);
                double sq = 1.0 / (2.0 * std::sin (theta));
                if (k == 0)
                    sq *= resonance;
                d.sections[(size_t) n++] = isHigh ? highPass2 (w0, sq) : lowPass2 (w0, sq);
            }
            if (order % 2 == 1)
                d.sections[(size_t) n++] = isHigh ? highPass1 (w0) : lowPass1 (w0);

            d.numSections = n;
            break;
        }
    }

    return d;
}

// Estado de un biquad (forma directa II transpuesta, en double para estabilidad
// en graves con frecuencias de muestreo altas).
struct BiquadState
{
    double z1 = 0, z2 = 0;

    inline double process (const Coeffs& k, double x) noexcept
    {
        const double y = k.b0 * x + z1;
        z1 = k.b1 * x - k.a1 * y + z2;
        z2 = k.b2 * x - k.a2 * y;
        return y;
    }

    void reset() noexcept { z1 = z2 = 0; }
};

} // namespace eq
